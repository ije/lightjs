// The host API of a started script. Script code runs on the engine stack. A
// host call switches back to the stack of the embedder. It calls the callback of
// ljs_set_host_call there, or stays suspended until ljs_resume. A nested entry
// runs above the frames that wait.
#include "embed.h"
#include "debug.h"
#include "threads.h"
#include <math.h>
#ifdef _WIN32
#include "win32.h"
#include <malloc.h>
#else
#include <alloca.h>
#endif
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

#define MAX_ARGS 4096
#define MAX_DEPTH 16
#define MAX_VALUES (1 << 22)
#define AGAIN 3  // an event ran
enum { IDLE, ACTIVE, STOPPING };  // the state of the outermost entry

// Marshaled arrays.
struct block {
  struct block *next;
  ljs_value values[];
};

enum { WAITS, PAUSED, CALLS };  // for ljs_resume, for ljs_continue, or in the callback

struct frame {
  struct frame *up;
  ljs_script *realm;
  const ljs_value *args;
  size_t count;
  int kind;
  int status;            // of the callback
  struct block *blocks;  // of the arguments
  void *stack;           // free below here while the callback runs
  ljs_value answer;      // of the callback
};

// What an entry does. The host fills it, then the engine stack keeps a copy.
struct command {
  long (ENGINE_ABI *body)(ljs_script *, void *);
  ljs_script *script;
  const char *text, *name;
  size_t length;
  const ljs_code *code;  // of ljs_eval_code
  struct skeleton **skeleton;  // the result for ljs_skeleton
  const ljs_value *args;
  uint64_t value;  // of ljs_hold, the function of ljs_call_ref, or the frame of ljs_frame_eval
  uint64_t *record;  // of ljs_frame_eval
  struct command *outer;  // the ljs_frame_eval around it
  const struct names *locals;
  size_t mode;  // of the event loop
  int quiet;    // no result and no microtasks
  uint64_t previous;  // the last result, which the arguments can point into
};

struct host {
  void *outside, *inside;  // saved stack pointers
  struct frame *top;       // innermost host call or pause
  struct command *evals;   // innermost ljs_frame_eval that runs
  const struct command *command;
  const ljs_value *result;
  ljs_value *out;
  struct block *blocks;    // of *out
  struct block *spent;     // of values that the current entry can still read
  size_t taken;            // external values that have a buffer, of those to convert
  void **released;         // external memory that the collector gave up
  size_t release_count, release_capacity;
  int status, running, started;
  ljs_host_call call;      // or NULL
  void *context;           // of the callback
  int state;               // atomic
  pthread_mutex_t realms;  // guards the list of realms against ljs_interrupt
};

// The generation of a slot in HOST_HELD changes when its value is dropped.
struct refs {
  uint32_t count, capacity, free;  // free: index + 1 of the first free slot
  struct { uint32_t generation, next; } slots[];
};

extern ENGINE_ABI long js_enter(ljs_script *, long (ENGINE_ABI *)(ljs_script *, void *), void *);
extern ENGINE_ABI long js_begin(ljs_script *);
extern ENGINE_ABI uint64_t js_engine(ljs_script *, void (*)(void), uint64_t, uint64_t, uint64_t);
extern ENGINE_ABI void js_switch(void **, void *, void (ENGINE_ABI *)(void *), void *);
extern ENGINE_ABI void js_release_pages(ljs_script *, char *, char *);

extern ENGINE_ABI void js_outside(void **, void *, void (ENGINE_ABI *)(void *), void *);

#define ROUTINE(name) extern __attribute__((visibility("hidden"))) void js_op_##name(void)
ROUTINE(flat);
ROUTINE(alloc);
ROUTINE(text);
ROUTINE(seal);
ROUTINE(copy);
ROUTINE(call);
ROUTINE(eval);
ROUTINE(frame);
ROUTINE(get);
ROUTINE(json);
ROUTINE(raise);
ROUTINE(stop);
ROUTINE(throw);
ROUTINE(string);
ROUTINE(array);
ROUTINE(push);
ROUTINE(bytes);
ROUTINE(buffer);
ROUTINE(shared);
ROUTINE(wasm_memory);
ROUTINE(wasm_module);
ROUTINE(callable);
ROUTINE(drain);
ROUTINE(event);
ROUTINE(module);
ROUTINE(collect);
ROUTINE(slack);
ROUTINE(cancel);
ROUTINE(install);
#define ENGINE(s, name, a, b) js_engine(s, js_op_##name, a, b, 0)
// A constant string with its counts before the text.
#define STRING(text) ({ \
  static const struct { uint32_t bytes, units; char data[sizeof text]; } string = {sizeof text - 1, sizeof text - 1, text}; \
  StrTag | (uintptr_t)string.data; \
})

static struct host *host_of(ljs_script *s) {
  return (struct host *)WORD(ROOT(s), HOST_STATE);
}

static int stopped(ljs_script *s) {
  return __atomic_load_n((uint32_t *)((char *)s + INTERRUPT), __ATOMIC_RELAXED);
}

// Call this with the lock on the list.
static void set_interrupt(ljs_script *root, uint32_t value) {
  for (ljs_script *r = root; r; r = (void *)WORD(r, REALM_NEXT)) {
    __atomic_store_n((uint32_t *)((char *)r + INTERRUPT), value, __ATOMIC_RELAXED);
    js_limit_calls(r, WORD(root, STACK_TOP));
  }
}

static uint64_t number(double n) {
  uint64_t word = NaNValue;
  if (n == n) memcpy(&word, &n, sizeof word);
  return word;
}

// The slot of a live reference, or NULL.
static uint64_t *held(ljs_script *s, ljs_ref ref) {
  struct refs *r = (struct refs *)WORD(s, HOST_REFS);
  uint32_t index = (uint32_t)ref - 1;
  if (!r || index >= r->count || r->slots[index].generation != ref >> 32) return NULL;
  return (uint64_t *)WORD(POINTER(WORD(s, HOST_HELD)), ARR_ELEMENTS) + index;
}

static int is_string(uint64_t v) {
  return v >= StrTag && v < ArrTag;
}

static int is_shared(uint64_t v) {
  char *p = POINTER(v);
  uintptr_t kind = WORD(p, OBJ_KIND);
  return kind == SharedMarker || (kind != BufferMarker && WORD(POINTER(WORD(p, TYPED_BUFFER)), OBJ_KIND) == SharedMarker);
}

static struct block *new_block(struct block **list, size_t count) {
  struct block *b = malloc(sizeof *b + count * sizeof(ljs_value));
  if (!b) return NULL;
  b->next = *list;
  return *list = b;
}

static void move_blocks(struct block **to, struct block **from) {
  while (*to) to = &(*to)->next;
  *to = *from;
  *from = NULL;
}

static void free_blocks(struct block **list) {
  while (*list) {
    struct block *b = *list;
    *list = b->next;
    free(b);
  }
}

// With STRICT, return undefined for a text with invalid sequences.
static uint64_t text(ljs_script *s, const char *data, size_t length, int strict) {
  int broken = 0;
  if (length >= SCRIPT_BYTES - POOL_SPACE) ENGINE(s, raise, STRING(""), RangeErr);
  uint64_t counts = js_text_copy(NULL, data, length, &broken);
  size_t size = (uint32_t)counts;
  if (strict && broken) return Tag;
  if (size >= SCRIPT_BYTES - POOL_SPACE) ENGINE(s, raise, STRING(""), RangeErr);
  char *out = (char *)ENGINE(s, text, size + STR_HEAD + 1, 0) + STR_HEAD;
  WORD(out, STR_COUNTS) = counts;
  // Each U+0000 makes the text longer.
  if (size == length && !broken) memcpy(out, data, length);
  else js_text_copy(out, data, length, NULL);
  out[size] = 0;
  return StrTag | (uintptr_t)out;
}

// Walk the external values and give the ones after the first SKIP back to the
// host. Return how many of SKIP are left.
static size_t give_back(ljs_script *s, const ljs_value *v, size_t count, size_t skip) {
  for (; count; count--, v++) {
    if (v->type == LJS_ARRAY) skip = give_back(s, (const void *)v->data, v->length, skip);
    else if (v->type != LJS_EXTERNAL || !v->length) continue;
    else if (skip) skip--;
    else js_host_release(s, (void *)v->data);
  }
  return skip;
}

static int has_external(const ljs_value *v, size_t count) {
  for (; count; count--, v++) {
    if (v->type < LJS_ARRAY) continue;
    if (v->type == LJS_EXTERNAL || (v->type == LJS_ARRAY && has_external((const void *)v->data, v->length))) return 1;
  }
  return 0;
}

// Say if the host can pass these values to realm S.
static int valid(ljs_script *s, const ljs_value *v, size_t count, int depth) {
  if (count && !v) return 0;
  for (; count; count--, v++) {
    if (v->type < LJS_STRING) continue;
    if (v->type > LJS_SHARED || v->type == LJS_OBJECT || v->type == LJS_SCRIPT) return 0;
    if (v->type == LJS_REF) {
      if (!held(s, v->length)) return 0;
      continue;
    }
    if ((v->length || v->type == LJS_SHARED) && !v->data) return 0;
    if (v->type == LJS_ARRAY && (depth == MAX_DEPTH || !valid(s, (const void *)v->data, v->length, depth + 1))) return 0;
  }
  return 1;
}

// Run a later script.
static uint64_t evaluate(ljs_script *s, const char *name, const char *data, size_t length) {
  debug_of(s)->name = name;
  return ENGINE(s, eval, (uintptr_t)POINTER(text(s, data, length, 0)), 0);
}

// The result of ljs_skeleton.
struct skeleton {
  char version[8];
  uint64_t hash, length;  // of the text
  uint32_t data[];        // SKELETON_*
};

static uint64_t hash(const char *data, size_t length) {
  uint64_t h = length, w;
  for (; length >= 8; data += 8, length -= 8) {
    memcpy(&w, data, 8);
    h = (h ^ w) * 0x9e3779b97f4a7c15;
    h ^= h >> 32;
  }
  w = 0;
  memcpy(&w, data, length);
  h = (h ^ w) * 0x9e3779b97f4a7c15;
  return h ^ h >> 32;
}

static size_t skeleton_bytes(const uint32_t *data) {
  uint32_t count = HALF(data, SKELETON_COUNT);
  return SKELETON_LIST + count * (size_t)SKIP_SIZE + (count ? HALF(data, SKELETON_LIST + (count - 1) * (size_t)SKIP_SIZE + SKIP_NAMES) * (size_t)4 : 0);
}

// Run a later script in place if its skeleton fits. Debug code needs all functions.
static uint64_t evaluate_code(ljs_script *s, const ljs_code *c) {
  const struct skeleton *k = c->skeleton;
  if (!k || c->skeleton_length < sizeof *k + SKELETON_LIST || memcmp(k->version, "LJSFN" SKELETON_VERSION, 8) ||
      k->length != c->length || c->source[c->length] || WORD(s, DEBUG_STATE) || k->hash != hash(c->source, c->length) ||
      ((uintptr_t)c->source + c->length) >> 47 || ((uintptr_t)k + c->skeleton_length) >> 47 || (uintptr_t)k & 3 ||
      c->skeleton_length != sizeof *k + skeleton_bytes(k->data)) return evaluate(s, c->name, c->source, c->length);
  debug_of(s)->name = c->name;
  return ENGINE(s, eval, (uintptr_t)c->source, (uintptr_t)k->data);
}

// Convert a value that needs no cell: one before LJS_STRING.
static inline uint64_t immediate(const ljs_value *v) {
  if (v->type == LJS_NUMBER) return number(v->number);
  return v->type == LJS_UNDEFINED ? Tag : v->type == LJS_NULL ? Tag + 1 : Tag + 2 + (v->number != 0);
}

// These run below an entry, so they can throw through this frame. The
// collector finds the values on the stack.
static uint64_t to_script(ljs_script *s, const ljs_value *v) {
  if (v->type < LJS_STRING) return immediate(v);
  switch (v->type) {
    case LJS_STRING: return text(s, v->data, v->length, 0);
    case LJS_JSON: return ENGINE(s, json, (uintptr_t)POINTER(text(s, v->data, v->length, 0)), 0);
    case LJS_ERROR: return ENGINE(s, raise, text(s, v->data, v->length, 0), Error);
    case LJS_BYTES: {
      uint64_t array = ENGINE(s, bytes, number(v->length), 0);
      if (v->length) memcpy((void *)WORD(POINTER(array), TYPED_DATA), v->data, v->length);
      return array;
    }
    case LJS_ARRAY: {
      // No script runs before the last item is there, so nothing sees the holes or moves the items.
      uint64_t array = ENGINE(s, array, v->length, 0), *slots = (uint64_t *)WORD(POINTER(array), ARR_ELEMENTS);
      const ljs_value *items = (const void *)v->data;
      for (size_t i = 0; i < v->length; i++) slots[i] = items[i].type < LJS_STRING ? immediate(items + i) : to_script(s, items + i);
      return array;
    }
    case LJS_EXTERNAL: {
      uint64_t value = ENGINE(s, buffer, 0, 0);
      char *buffer = POINTER(value);
      if (v->length) {
        uintptr_t *map = v->length > BUFFER_MAX ? NULL : js_wasm_alloc(s, 16, MAP_EXTERNAL, v->length);
        if (!map) ENGINE(s, raise, STRING(""), RangeErr);
        host_of(s)->taken++;
        map[1] = (uintptr_t)v->data;
        js_buffer_lend(buffer, map);
      }
      WORD(buffer, TB_SIZE) = WORD(buffer, TB_MAX) = v->length;
      return value;
    }
    case LJS_SHARED: {
      int kind = js_shared_kind((ljs_shared *)v->data);
      if (kind == SHARED_MEMORY) return ENGINE(s, wasm_memory, (uintptr_t)v->data, 0);
      if (kind == SHARED_MODULE) return ENGINE(s, wasm_module, (uintptr_t)v->data, 0);
      uint64_t value = ENGINE(s, shared, 0, 0);
      js_shared_adopt(s, POINTER(value), (ljs_shared *)v->data);
      return value;
    }
    case LJS_REF: return *held(s, v->length);
    default: return Tag;
  }
}

// SLOTS has the first value last, with a free word after each.
struct conversion {
  const ljs_value *values;
  size_t count;
  uint64_t *slots;
};

static ENGINE_ABI long convert_all(ljs_script *s, void *data) {
  struct conversion *c = data;
  for (size_t i = 0; i < c->count; i++) c->slots[-2 * (ptrdiff_t)i] = to_script(s, c->values + i);
  return LJS_OK;
}

// If a value fails, the host gets the external memory of the later ones back.
static void convert(ljs_script *s, const ljs_value *values, size_t count, uint64_t *slots) {
  struct conversion c = {values, count, slots};
  if (!has_external(values, count)) {
    convert_all(s, &c);
    return;
  }
  struct host *h = host_of(s);
  h->taken = 0;
  long status = js_enter(s, convert_all, &c);
  if (!status) return;
  give_back(s, values, count, h->taken);
  if (status != LJS_THROWN) ENGINE(s, raise, STRING(""), RangeErr);
  uint64_t error = WORD(s, HOST_ERROR);
  WORD(s, HOST_ERROR) = 0;
  ENGINE(s, throw, error, 0);
}

// The other values.
static ljs_value to_host_cell(ljs_script *s, uint64_t v, struct block **blocks, size_t *budget, int depth);

static inline __attribute__((always_inline)) ljs_value to_host(ljs_script *s, uint64_t v, struct block **blocks, size_t *budget, int depth) {
  if (v < Tag) {
    ljs_value out = {.type = LJS_NUMBER};
    memcpy(&out.number, &v, sizeof v);
    return out;
  }
  if (v < Tag + 4) return (ljs_value){.type = v == Tag ? LJS_UNDEFINED : v == Tag + 1 ? LJS_NULL : LJS_BOOLEAN, .number = v == Tag + 3};
  return to_host_cell(s, v, blocks, budget, depth);
}

static ljs_value to_host_cell(ljs_script *s, uint64_t v, struct block **blocks, size_t *budget, int depth) {
  ljs_value out = {.type = LJS_OBJECT, .data = (const char *)v};
  char *p = POINTER(v);
  if (v >> 32 == IntTag >> 32) {
    out = (ljs_value){.type = LJS_NUMBER, .number = (int32_t)v};
  } else if (is_string(v)) {
    int node = v >> 47 & 1;
    p = (char *)(v & (CellBase - 1));
    if (node && !WORD(p, STR_DATA)) ENGINE(s, flat, v, 0);
    uint64_t counts = WORD(p, STR_COUNTS);
    out.type = LJS_STRING;
    out.data = node ? (const char *)WORD(p, STR_DATA) : p;
    out.length = (uint32_t)counts;
    if (out.length == (counts >> 32 & 0x1fffffff)) out.flags = LJS_ASCII;
  } else if (v >= ArrTag && v < ErrorTag) {
    size_t length = WORD(p, ARR_LENGTH), backing = WORD(p, ARR_BACKING);
    if (depth == MAX_DEPTH || length > *budget ||
        (backing && WORD(POINTER(backing), SPARSE_LENGTH) > length)) return out;
    const uint64_t *items = (const uint64_t *)WORD(p, ARR_ELEMENTS);
    for (size_t i = 0; i < length; i++) if (items[i] == Tag + ArrayHole) return out;
    struct block *b = new_block(blocks, length);
    if (!b) return out;
    *budget -= length;
    for (size_t i = 0; i < length; i++) b->values[i] = to_host(s, items[i], blocks, budget, depth + 1);
    out.type = LJS_ARRAY;
    out.data = (const char *)b->values;
    out.length = length;
  } else if (v >= ObjTag && v < BoxTag) {
    static const unsigned char sizes[] = {2, 1, 8, 8, 0, 1, 1, 2, 2, 4, 4, 4, 8};
    uintptr_t kind = WORD(p, OBJ_KIND);
    if (kind == BufferMarker || kind == SharedMarker) {
      out.type = LJS_BYTES;
      out.data = (const char *)WORD(p, TB_DATA);
      out.length = WORD(p, TB_SIZE);
    } else if (kind == TypedMarker || kind == ViewMarker) {
      out = (ljs_value){.type = LJS_BYTES};
      if (!p[TYPED_BAD]) {
        out.data = (const char *)WORD(p, TYPED_DATA);
        out.length = WORD(p, TYPED_COUNT) * sizes[WORD(p, TYPED_KIND) - Float16View];
      }
    }
#ifdef _WIN32
    if (out.type == LJS_BYTES) js_commit(out.data, out.length);
#endif
  }
  return out;
}

// The bodies of js_enter.

static ENGINE_ABI long run_routine(ljs_script *s, void *routine) {
  js_engine(s, *(void (**)(void))routine, 0, 0, 0);
  return LJS_OK;
}

static ENGINE_ABI long describe(ljs_script *s, void *error) {
  uint64_t value = *(uint64_t *)error;
  uint64_t message = ENGINE(s, flat, ENGINE(s, string, value, 0), 0);
  WORD(s, HOST_VALUE) = message;
  if (value < ArrTag) return LJS_OK;
  uint64_t stack = ENGINE(s, get, STRING("stack"), value);
  if (!is_string(stack)) return LJS_OK;
  stack = ENGINE(s, flat, stack, 0);
  size_t length = strlen(POINTER(message));
  // The engine's stack has the name of the error but not its message.
  const char *lines = strstr(POINTER(stack), "\n    at ");
  if (!strncmp(POINTER(stack), POINTER(message), length)) WORD(s, HOST_VALUE) = stack;
  else if (lines) {
    size_t size = strlen(lines) + 1;
    char *out = (char *)ENGINE(s, text, length + size + 8, 0) + 8;
    memcpy(out, POINTER(message), length);
    memcpy(out + length, lines, size);
    WORD(s, HOST_VALUE) = ENGINE(s, seal, (uintptr_t)out, 0);
  }
  return LJS_OK;
}

static ENGINE_ABI long call(ljs_script *s, void *data) {
  struct command *c = data;
  uint64_t *slots = alloca((c->length + 1) * 16), *pair = slots + 2 * c->length;
  memset(slots, 0, (c->length + 1) * 16);
  convert(s, c->args, c->length, pair - 2);
  if (!c->text) {
    pair[0] = c->value;
    pair[1] = Tag;
    if (!ENGINE(s, callable, c->value, 0)) ENGINE(s, raise, STRING("not a function"), TypeErr);
    WORD(s, HOST_VALUE) = ENGINE(s, call, c->length, (uintptr_t)slots);
    return LJS_OK;
  }
  // A getter on the path can suspend, and then the text of the host is gone.
  const char *path = POINTER(text(s, c->text, strlen(c->text), 0)), *name = path, *end;
  uint64_t f = ObjTag | ((uintptr_t)s + GLOBAL_THIS), receiver;
  do {
    receiver = f;
    end = strchr(name, '.');
    f = ENGINE(s, get, text(s, name, end ? (size_t)(end - name) : strlen(name), 0), receiver);
    if (end) name = end + 1;
  } while (end && f != Tag && f != Tag + 1);
  if (end || !ENGINE(s, callable, f, 0)) {
    char *message = (char *)ENGINE(s, text, strlen(path) + 28, 0) + 8;
    strcat(strcpy(message, path), " is not a function");
    ENGINE(s, raise, ENGINE(s, seal, (uintptr_t)message, 0), TypeErr);
  }
  pair[0] = f;
  pair[1] = strchr(path, '.') ? receiver : Tag;
  WORD(s, HOST_VALUE) = ENGINE(s, call, c->length, (uintptr_t)slots);
  return LJS_OK;
}

// Add the value to HOST_HELD.
static ENGINE_ABI long hold(ljs_script *s, void *data) {
  if (!WORD(s, HOST_HELD)) WORD(s, HOST_HELD) = ENGINE(s, array, 0, 0);
  ENGINE(s, push, ((struct command *)data)->value, WORD(s, HOST_HELD));
  return LJS_OK;
}

static ENGINE_ABI long eval(ljs_script *s, void *data) {
  struct command *c = data;
  WORD(s, HOST_VALUE) = evaluate(s, c->name, c->text, c->length);
  return LJS_OK;
}

static ENGINE_ABI long eval_code(ljs_script *s, void *data) {
  WORD(s, HOST_VALUE) = evaluate_code(s, ((struct command *)data)->code);
  return LJS_OK;
}

static ENGINE_ABI long make_skeleton(ljs_script *s, void *data) {
  struct command *c = data;
  static const uint32_t none[SKELETON_LIST / 4];
  // The parser of debug code finds the same functions.
  WORD(s, DEBUG_STATE) = 0;
  uint64_t list = ENGINE(s, eval, (uintptr_t)POINTER(text(s, c->text, c->length, 0)), SKELETON_ONLY);
  const uint32_t *from = list ? (const uint32_t *)list : none;
  size_t size = skeleton_bytes(from);
  struct skeleton *k = *c->skeleton = malloc(sizeof *k + size);
  if (!k) return LJS_LIMIT;
  *k = (struct skeleton){"LJSFN" SKELETON_VERSION, hash(c->text, c->length), c->length};
  memcpy(k->data, from, size);
  return LJS_OK;
}

static ENGINE_ABI long run_frame(ljs_script *s, void *data) {
  struct command *c = data;
  const char *source = POINTER(text(s, c->text, c->length, 0));
  if (c->locals) {
    // The registers of the frame are in a context of their own meanwhile.
    uint64_t *context = (uint64_t *)ENGINE(s, alloc, js_debug_locals(c->locals, 0, NULL, 0), 0);
    *context = WORD(c->value, FRAME_CONTEXT);
    js_debug_locals(c->locals, c->value, context, 0);
    WORD(c->value, FRAME_CONTEXT) = (uintptr_t)context;
  }
  WORD(s, HOST_VALUE) = js_engine(s, js_op_frame, (uintptr_t)source, (uintptr_t)c->record, c->value);
  return LJS_OK;
}

// Code of the debugger does not stop.
static ENGINE_ABI long eval_frame(ljs_script *s, void *data) {
  struct command c = *(struct command *)data;
  uintptr_t *context = &WORD(c.value, FRAME_CONTEXT), before = *context;
  struct host *h = host_of(s);
  c.outer = h->evals;
  h->evals = &c;
  debug_of(s)->muted++;
  long status = js_enter(s, run_frame, &c);
  debug_of(s)->muted--;
  if (*context != before) {
    js_debug_locals(c.locals, c.value, (uint64_t *)*context, 1);
    *context = before;
  }
  h->evals = c.outer;
  free((char *)c.record - SITE_HEAD);
  return status;
}

static ENGINE_ABI long poll_event(ljs_script *s, void *data) {
  (void)data;
  return ENGINE(s, event, 0, 0) ? AGAIN : stopped(s) ? LJS_INTERRUPTED : LJS_OK;
}

// ljs_drain has no work of its own: `execute` settles after it, also inside a host call.
static ENGINE_ABI long drain(ljs_script *s, void *data) {
  (void)s, (void)data;
  return LJS_OK;
}

static ENGINE_ABI long check_module(ljs_script *s, void *data) {
  (void)data;
  return ENGINE(s, module, 0, 0) ? LJS_PENDING : LJS_OK;
}

// Free the weak tables after a collection, which ended their epochs. Only the hints stay.
ENGINE_ABI void js_release_tables(ljs_script *s) {
  char *table = (char *)WORD(s, MEMBER_TABLE);
  struct host *h = host_of(s);
  if (!table || (h && h->top)) return;
  js_release_pages(s, table - NAME_ROW_OFFSET, table - SHAPE_HINT_OFFSET);
  js_release_pages(s, table - OWN_CACHE_OFFSET, table + CACHE_MAX * 64);
  WORD(s, CACHE_MASK) = CACHE_ROWS - 1;
  WORD(s, REGEXP_MASK) = REGEXP_ROWS - 1;
  WORD(s, TEXT_HASH_MASK) = TEXT_HASH_ROWS - 1;
}

static ENGINE_ABI long collect(ljs_script *s, void *data) {
  (void)data;
  ENGINE(s, collect, 0, 0);
  js_release_tables(s);
  return LJS_OK;
}

static ENGINE_ABI long install(ljs_script *s, void *data) {
  (void)data;
  ENGINE(s, install, 0, 0);
  return LJS_OK;
}

static ENGINE_ABI long cancel(ljs_script *s, void *data) {
  struct command *c = data;
  ENGINE(s, cancel, (uintptr_t)c->text, c->length);
  return LJS_OK;
}

static ENGINE_ABI long begin(ljs_script *s, void *data) {
  (void)data;
  WORD(s, HOST_VALUE) = Tag;
  return js_begin(s);
}

static ENGINE_ABI long reject(ljs_script *s, void *promise) {
  uint64_t slots[6] = {0};
  uintptr_t p = *(uintptr_t *)promise;
  slots[4] = ENGINE(s, get, STRING("__ljsUnhandledRejection"), ObjTag | ((uintptr_t)s + GLOBAL_THIS));
  if (!ENGINE(s, callable, slots[4], 0)) return LJS_OK;
  slots[5] = Tag;
  slots[2] = WORD(p, PROMISE_VALUE);
  slots[0] = ObjTag | p;
  ENGINE(s, call, 2, (uintptr_t)slots);
  return LJS_OK;
}

// Keep the first error of an entry and its text.
static void note(ljs_script *s, long status, long *first, uint64_t *value) {
  if (*first < 0) return;
  *first = status;
  if (status != LJS_THROWN) return;
  uint64_t error = WORD(s, HOST_ERROR);
  WORD(s, HOST_ERROR) = 0;
  *value = js_enter(s, describe, &error) ? STRING("uncaught exception") : WORD(s, HOST_VALUE);
}

// Run microtasks and report rejections until there are none left.
static void settle(ljs_script *root, long *status, uint64_t *value) {
  void (*drain)(void) = js_op_drain;
  // A job that throws leaves its context behind. The collector finds this one on the stack.
  volatile uint64_t context = WORD(root, TASK_CONTEXT);
  // Objects that a WeakRef returned live until here.
  WORD(root, WEAK_EPOCH)++;
  for (;;) {
    while (WORD(root, JOBS_HEAD)) {
      long error = js_enter(root, run_routine, &drain);
      if (error) note(root, error, status, value);
      WORD(root, TASK_CONTEXT) = context;
      if (stopped(root)) break;
    }
    if (stopped(root)) return;
    uintptr_t list = 0, next;
    for (uintptr_t p = WORD(root, REJECTIONS); p; p = next) {
      next = WORD(p, 0);
      WORD(p, 0) = list;
      list = p;
    }
    WORD(root, REJECTIONS) = 0;
    if (!list) return;
    for (; list; list = WORD(list, 0)) {
      uintptr_t promise = WORD(list, 8);
      if (!WORD(promise, PROMISE_TAIL)) continue;
      ljs_script *s = root;
      while (s && promise - (uintptr_t)s >= SCRIPT_BYTES) s = (void *)WORD(s, REALM_NEXT);
      long error = s ? js_enter(s, reject, &promise) : LJS_OK;
      if (error) note(s, error, status, value);
    }
  }
}

struct outcome {
  struct command *command;
  long status;
};

static ENGINE_ABI long execute(ljs_script *s, void *data) {
  struct outcome *o = data;
  struct command *c = o->command;
  ljs_script *root = ROOT(s);
  struct host *h = host_of(s);
  uint64_t value = Tag;
  long status;
  c->previous = WORD(s, HOST_VALUE);
  do {
    WORD(s, HOST_VALUE) = Tag;
    status = 0;
    note(s, c->body == begin ? begin(s, NULL) : js_enter(s, c->body, c), &status, &value);
    if (!status) value = WORD(s, HOST_VALUE);
    if (h->top && c->body != drain) break;
    settle(root, &status, &value);
    if (c->mode && status >= 0 && WORD(root, RUN_MODULE)) {
      long waits = js_enter(root, check_module, NULL);
      if (waits < 0) note(root, waits, &status, &value);
      else if (waits) status = status == AGAIN ? AGAIN : LJS_PENDING;
      else if (c->body == begin) status = LJS_OK;
      settle(root, &status, &value);
    }
  } while (status == AGAIN);
  o->status = status;
  if (h->out && (!status || status == LJS_THROWN)) {
    size_t budget = MAX_VALUES;
    WORD(s, HOST_VALUE) = value;
    *h->out = to_host(s, value, &h->blocks, &budget, 0);
  }
  return LJS_OK;
}

// Run a command on the engine stack.
static int perform(struct host *h) {
  struct command c = *h->command;
  ljs_script *root = ROOT(c.script);
  uintptr_t joins = WORD(root, JOIN_ACTIVE);
  struct outcome o = {&c, LJS_LIMIT};
  if (!h->top) WORD(root, RUN_MODE) = c.mode ? c.mode : RUN_POLL;
  long failed = c.quiet ? js_enter(c.script, c.body, &c) : js_enter(c.script, execute, &o);
  if (!h->top) {
    WORD(root, RUN_MODE) = 0;
    // An exit without an exception leaves the handlers of other realms behind.
    for (ljs_script *r = root; r; r = (void *)WORD(r, REALM_NEXT)) WORD(r, HANDLER) = 0;
    js_debug_idle(root);
  }
  WORD(root, JOIN_ACTIVE) = joins;
  int stop = stopped(root);
  // An interrupt skips the code that restores the context.
  if (stop && !h->top) WORD(root, TASK_CONTEXT) = 0;
  if (stop == INTERRUPTED || (stop && (failed || (!c.quiet && (o.status < 0 || WORD(root, JOBS_HEAD))))))
    return LJS_INTERRUPTED;
  return failed ? LJS_LIMIT : c.quiet ? LJS_OK : (int)o.status;
}

static ENGINE_ABI void launch(void *data) {
  struct host *h = data;
  h->status = perform(h);
  js_switch(&h->inside, h->outside, NULL, NULL);
}

// Leave the engine stack until the host resumes FRAME.
static inline void suspend(struct host *h, struct frame *frame, int status) {
  h->top = frame;
  h->status = status;
  js_switch(&h->inside, h->outside, NULL, NULL);
  while (h->command) {
    h->status = perform(h);
    js_switch(&h->inside, h->outside, NULL, NULL);
  }
  h->top = frame->up;
}

void js_host_pause(ljs_script *s, const uint64_t *error) {
  struct host *h = host_of(s);
  if (!h || !h->started) return;
  size_t budget = MAX_VALUES;
  ljs_value value;
  struct frame frame = {.up = h->top, .realm = s, .args = error ? &value : NULL, .count = error != NULL, .kind = PAUSED};
  if (error) value = to_host(s, *error, &frame.blocks, &budget, 0);
  const ljs_value *result = h->result;
  suspend(h, &frame, LJS_PAUSED);
  h->result = result;
  free_blocks(&frame.blocks);
  if (stopped(s)) ENGINE(s, stop, 0, 0);
}

// Say if the host can give this result to a call in realm S.
static int usable(ljs_script *s, const ljs_value *v) {
  if (v->type == LJS_SCRIPT) return !v->length || v->data;
  if (v->type == LJS_CODE) return v->data && ((const ljs_code *)v->data)->source;
  return valid(s, v, 1, 0);
}

// Convert the result of a host call, or throw its error.
static __attribute__((noinline)) uint64_t answered(ljs_script *s, const ljs_value *result, uintptr_t environment) {
  if (stopped(s)) {
    if (result) give_back(s, result, 1, 0);
    ENGINE(s, stop, 0, 0);
  }
  if (!result) return Tag;
  if (result->type == LJS_ERROR)
    js_engine(s, js_op_raise, text(s, result->data, result->length, 0), Error, environment);
  if (result->type == LJS_SCRIPT) return evaluate(s, NULL, result->data, result->length);
  if (result->type == LJS_CODE) return evaluate_code(s, (const ljs_code *)result->data);
  uint64_t value = Tag;
  convert(s, result, 1, &value);
  return value;
}

// Run the callback on the stack of the embedder. An entry from there finds the
// arguments of FRAME and starts on the free part of the engine stack.
static ENGINE_ABI void consult(void *data) {
  struct frame *frame = data;
  struct host *h = host_of(frame->realm);
  h->running = 0;
  frame->status = h->call(frame->realm, frame->args, frame->count, &frame->answer, h->context);
  h->running = 1;
}

// The result of the callback, if it needs more than `immediate`.
static __attribute__((noinline)) uint64_t given(ljs_script *s, const ljs_value *result, uintptr_t environment) {
  if (usable(s, result)) return answered(s, result, environment);
  if (stopped(s)) ENGINE(s, stop, 0, 0);
  return js_engine(s, js_op_raise, STRING("The host gave an invalid value"), TypeErr, environment);
}

// The other direction of js_switch. FIRST points at the first argument, and the
// others follow in steps of STEP words. ENVIRONMENT names the caller in the stack
// of an error.
#ifdef __x86_64__
__attribute__((force_align_arg_pointer))
#endif
__attribute__((visibility("hidden")))
ENGINE_ABI uint64_t js_host_call(ljs_script *s, const uint64_t *first, size_t count, uintptr_t environment, ptrdiff_t step) {
  struct host *h = host_of(s);
  struct frame frame;
  frame.up = h->top;
  frame.realm = s;
  frame.count = count;
  frame.blocks = NULL;
  ljs_value few[8], *args = few;
  if (count > sizeof few / sizeof *few) {
    struct block *b = new_block(&frame.blocks, count);
    if (!b) ENGINE(s, raise, STRING(""), RangeErr);
    args = b->values;
  }
  size_t budget = MAX_VALUES;
  for (size_t i = 0; i < count; i++) args[i] = to_host(s, first[step * (ptrdiff_t)i], &frame.blocks, &budget, 0);
  frame.args = args;
  if (h->call) {
    void *outside = h->outside;
    ljs_value *out = h->out;
    frame.kind = CALLS;
    frame.answer = (ljs_value){0};
    h->top = &frame;
    js_outside(&frame.stack, outside, consult, &frame);
    // An entry that still waits has its frames where this one goes on.
    if (h->top != &frame) abort();
    h->top = frame.up;
    h->outside = outside;
    h->out = out;
    if (frame.status != LJS_HOST) {
      if (frame.blocks) {
        free_blocks(&h->spent);
        h->spent = frame.blocks;
      }
      if (frame.answer.type < LJS_STRING && !stopped(s)) return immediate(&frame.answer);
      return given(s, &frame.answer, environment);
    }
  }
  frame.kind = WAITS;
  suspend(h, &frame, LJS_HOST);
  // The result can point into the arguments.
  if (frame.blocks) move_blocks(&h->spent, &frame.blocks);
  const ljs_value *result = h->result;
  if (result && result->type < LJS_STRING && !stopped(s)) return immediate(result);
  return answered(s, result, environment);
}

// The bodies of __ljsDecode and __ljsEncode. The arguments are below PAIR.
__attribute__((visibility("hidden")))
ENGINE_ABI uint64_t js_host_decode(ljs_script *s, const uint64_t *pair) {
  size_t budget = 0;
  ljs_value bytes = to_host(s, pair[-2], NULL, &budget, MAX_DEPTH);
  // Another thread can change shared memory between the two passes of text.
  if (bytes.type != LJS_BYTES || is_shared(pair[-2])) return Tag;
  return text(s, bytes.data, bytes.length, pair[-4] == Tag + 3);
}

__attribute__((visibility("hidden")))
ENGINE_ABI uint64_t js_host_encode(ljs_script *s, const uint64_t *pair) {
  size_t budget = 0;
  if (!is_string(pair[-2])) return Tag;
  ljs_value from = to_host(s, pair[-2], NULL, &budget, 0), to = to_host(s, pair[-4], NULL, &budget, MAX_DEPTH);
  // The result is never longer than the internal form.
  if (to.type != LJS_BYTES || from.length > to.length) return Tag;
  const char *p = from.data, *end = p + from.length;
  char *out = (char *)to.data;
  if (from.flags & LJS_ASCII) {
    memcpy(out, p, from.length);
    p = end;
    out += from.length;
  }
  while (p < end) {
    // U+0000 is C0 80, and a lone surrogate starts with ED A0 or higher.
    const char *zero = memchr(p, 0xc0, end - p), *stop = zero ? zero : end;
    const char *lone = memchr(p, 0xed, stop - p);
    if (lone) stop = lone;
    memcpy(out, p, stop - p);
    out += stop - p;
    p = stop;
    if (lone) {
      memcpy(out, (unsigned char)p[1] < 0xa0 ? p : "\xef\xbf\xbd", 3);
      out += 3;
      p += 3;
    } else if (zero) {
      *out++ = 0;
      p += 2;
    }
  }
  return number((double)(out - to.data));
}

// From here on, the code runs on the stack of the embedder.

// The engine left its stack. The entry can have collected the realm that it was for.
static int arrive(struct host *h, ljs_script *root) {
  h->running = 0;
  if (!h->top && __atomic_exchange_n(&h->state, IDLE, __ATOMIC_SEQ_CST) == STOPPING) {
    pthread_mutex_lock(&h->realms);
    set_interrupt(root, 0);
    pthread_mutex_unlock(&h->realms);
  }
  return h->status;
}

static int transfer(ljs_script *s, const struct command *c) {
  struct host *h = host_of(s);
  ljs_script *root = ROOT(s);
  if (!c || !c->quiet) {
    if (!h->top) __atomic_store_n(&h->state, ACTIVE, __ATOMIC_SEQ_CST);
    else if (c && stopped(s)) {
      if (c->args) give_back(s, c->args, c->length, 0);
      if (c->record) free((char *)c->record - SITE_HEAD);
      return LJS_INTERRUPTED;
    }
  }
  h->command = c;
  h->running = 1;
  if (h->top && h->top->kind == CALLS) js_switch(&h->outside, (char *)h->top->stack - 64, launch, h);
  else if (h->top) js_switch(&h->outside, h->inside, NULL, NULL);
  else js_switch(&h->outside, (void *)(WORD(root, STACK_TOP) - 64), launch, h);
  return arrive(h, root);
}

void ljs_interrupt(ljs_script *s) {
  struct host *h = s ? (struct host *)__atomic_load_n(&WORD(ROOT(s), HOST_STATE), __ATOMIC_ACQUIRE) : NULL;
  if (!h) return;
  pthread_mutex_lock(&h->realms);
  int active = ACTIVE;
  int stop = __atomic_compare_exchange_n(&h->state, &active, STOPPING, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
  if (stop) set_interrupt(ROOT(s), 1);
  pthread_mutex_unlock(&h->realms);
  if (stop) js_threads_wake(ROOT(s));
}

// Link a new realm, or keep the list stable while the collector frees realms.
void js_host_lock(ljs_script *s) {
  struct host *h = host_of(s);
  if (h) pthread_mutex_lock(&h->realms);
}

void js_host_unlock(ljs_script *s) {
  struct host *h = host_of(s);
  if (h) pthread_mutex_unlock(&h->realms);
}

// Set DEBUG_ARMED in all realms to ON, or if one of the BITS in ACTIVE is set.
void js_host_arm(ljs_script *s, uint32_t *active, uint32_t bits, int on) {
  js_host_lock(s);
  on |= (__atomic_load_n(active, __ATOMIC_RELAXED) & bits) != 0;
  // S can be a realm that is not in the list yet.
  __atomic_store_n(&HALF(s, DEBUG_ARMED), on, __ATOMIC_RELAXED);
  for (ljs_script *r = ROOT(s); r; r = (void *)WORD(r, REALM_NEXT))
    __atomic_store_n(&HALF(r, DEBUG_ARMED), on, __ATOMIC_RELAXED);
  js_host_unlock(s);
}

static inline void prepare(struct host *h, ljs_value *out) {
  h->out = out;
  // The values that the host passes can be those of the last entry, or *out.
  if (h->spent) free_blocks(&h->spent);
  h->spent = h->blocks;
  h->blocks = NULL;
}

// Only an entry that ends with a value or an error sets *out.
static inline int finish(struct host *h, ljs_value *out, int status) {
  h->out = NULL;
  if (out && status && status != LJS_THROWN) *out = (ljs_value){0};
  return status;
}

static int enter(ljs_script *s, ljs_value *out, const struct command *c) {
  struct host *h = host_of(s);
  prepare(h, out);
  return finish(h, out, transfer(s, c));
}

static int refuse(ljs_value *out, int status) {
  if (out) *out = (ljs_value){0};
  return status;
}

static int ready(ljs_script *s) {
  struct host *h = s ? host_of(s) : NULL;
  return h && h->started && !h->running;
}

// The innermost frame that waits for the host, or NULL.
static inline struct frame *waiting(ljs_script *s) {
  struct host *h = s ? host_of(s) : NULL;
  return h && !h->running ? h->top : NULL;
}

static struct host *host_create(ljs_script *s) {
  uintptr_t *slot = &WORD(ROOT(s), HOST_STATE);
  if (*slot) return (struct host *)*slot;
  // ljs_interrupt needs the thread group to end a wait.
  struct host *h = js_threads(s, 1) ? calloc(1, sizeof *h) : NULL;
  if (!h) return NULL;
  pthread_mutex_init(&h->realms, NULL);
  __atomic_store_n(slot, (uintptr_t)h, __ATOMIC_RELEASE);
  return h;
}

int js_host_started(ljs_script *s) {
  struct host *h = host_of(s);
  return h && h->started;
}

int js_host_poll(ljs_script *s, const char **result, size_t mode) {
  struct host *h = host_of(s);
  if (h->running || h->top || s != ROOT(s)) return LJS_INVALID;
  ljs_value out;
  int status = enter(s, &out, &(struct command){.body = poll_event, .script = s, .mode = mode});
  if (status == LJS_THROWN && result) *result = out.data;
  return status;
}

double ljs_next_event(ljs_script *s) {
  if (!s || s != ROOT(s)) return INFINITY;
  if (WORD(s, JOBS_HEAD)) return 0;
  double due = fmin(js_threads_due(s), js_idle_due(s));
  if (WORD(s, TIMERS_TAIL)) due = fmin(due, *(double *)(WORD(WORD(s, TIMERS_HEAD), 16) + TIMER_DUE));
  return fmax(0, due - js_monotonic_now());
}

static size_t realm_bytes(ljs_script *s) {
  uintptr_t linear = WORD(s, POOL_START) + POOL_SPACE;
  size_t bytes = WORD(s, POOL_LIVE) + WORD(s, POOL_USED) + js_wasm_bytes(s);
  if (WORD(s, HEAP_COPY)) bytes += WORD(s, GC_OPENED);
  return WORD(s, POOL_START) && WORD(s, HEAP) > linear ? bytes + WORD(s, HEAP) - linear : bytes;
}

void js_host_cancel(ljs_script *s) {
  if (ready(s)) transfer(s, &(struct command){.body = cancel, .script = ROOT(s), .text = (const char *)s,
                                              .length = realm_bytes(s) + REALM_CHARGE, .quiet = 1});
}

void js_host_free(ljs_script *s) {
  struct host *h = host_of(s);
  if (!h) return;
  // What still waits is on the engine stack.
  for (struct frame *f = h->top; f; f = f->up) free_blocks(&f->blocks);
  for (struct command *c = h->evals; c; c = c->outer) free((char *)c->record - SITE_HEAD);
  free_blocks(&h->blocks);
  free_blocks(&h->spent);
  pthread_mutex_destroy(&h->realms);
  free(h->released);
  free(h);
}

// The collector calls this when nothing can reach external memory any more.
void js_host_release(ljs_script *s, void *memory) {
  struct host *h = host_of(s);
  if (h->release_count == h->release_capacity) {
    size_t capacity = h->release_capacity ? h->release_capacity * 2 : 16;
    void **list = realloc(h->released, capacity * sizeof *list);
    if (!list) return;
    h->released = list;
    h->release_capacity = capacity;
  }
  h->released[h->release_count++] = memory;
}

void *ljs_released(ljs_script *s) {
  struct host *h = ready(s) ? host_of(s) : NULL;
  return h && h->release_count ? h->released[--h->release_count] : NULL;
}

ljs_ref ljs_hold(ljs_script *s, const ljs_value *value) {
  if (!ready(s) || !value || value->type != LJS_OBJECT || !value->data) return 0;
  struct refs *r = (struct refs *)WORD(s, HOST_REFS);
  uint64_t v = (uintptr_t)value->data;
  uint32_t index;
  if (r && r->free) {
    index = r->free - 1;
    r->free = r->slots[index].next;
    *((uint64_t *)WORD(POINTER(WORD(s, HOST_HELD)), ARR_ELEMENTS) + index) = v;
  } else {
    if (!r || r->count == r->capacity) {
      uint32_t capacity = r ? r->capacity * 2 : 16;
      struct refs *next = realloc(r, sizeof *r + capacity * sizeof *r->slots);
      if (!next) return 0;
      if (!r) memset(next, 0, sizeof *next);
      next->capacity = capacity;
      WORD(s, HOST_REFS) = (uintptr_t)(r = next);
    }
    if (transfer(s, &(struct command){.body = hold, .script = s, .value = v, .quiet = 1})) return 0;
    index = r->count++;
    r->slots[index].generation = 0;
  }
  return (ljs_ref)r->slots[index].generation << 32 | (index + 1);
}

void ljs_drop(ljs_script *s, ljs_ref ref) {
  uint64_t *slot = ready(s) ? held(s, ref) : NULL;
  if (!slot) return;
  struct refs *r = (struct refs *)WORD(s, HOST_REFS);
  uint32_t index = (uint32_t)ref - 1;
  *slot = Tag;
  r->slots[index].generation++;
  r->slots[index].next = r->free;
  r->free = index + 1;
}

void ljs_set_host(ljs_script *s, const char *name) {
  if (!s || !name || !*name || (s == ROOT(s) && js_host_started(s))) return;
  char *copy = strdup(name);
  if (!copy) return;
  free((void *)WORD(s, HOST_NAME));
  WORD(s, HOST_NAME) = (uintptr_t)copy;
  if (ready(s)) transfer(s, &(struct command){.body = install, .script = s, .quiet = 1});
}

int ljs_set_host_call(ljs_script *s, ljs_host_call call, void *context) {
  struct host *h = s ? host_create(s) : NULL;
  if (!h) return s ? LJS_LIMIT : LJS_INVALID;
  h->call = call;
  h->context = context;
  return LJS_OK;
}

size_t ljs_host_args(ljs_script *s, const ljs_value **args) {
  struct frame *f = waiting(s);
  if (args) *args = f ? f->args : NULL;
  return f ? f->count : 0;
}

ljs_script *ljs_host_realm(ljs_script *s) {
  struct frame *f = waiting(s);
  return f ? f->realm : NULL;
}

int ljs_start(ljs_script *s, ljs_value *out) {
  if (out) *out = (ljs_value){0};
  if (!s || s != ROOT(s) || WORD(s, RUN_MODE) || WORD(s, RUN_NAMES) || js_host_started(s)) return LJS_INVALID;
  struct host *h = host_create(s);
  if (!h) return LJS_LIMIT;
  h->started = 1;
  WORD(s, RUN_NAMES) = WORD(s, NEXT_NAME);
  WORD(s, RUN_MODULE) = 0;
  return enter(s, out, &(struct command){.body = begin, .script = s, .mode = RUN_POLL});
}

int ljs_resume(ljs_script *s, const ljs_value *result, ljs_value *out) {
  struct frame *f = waiting(s);
  if (!f || f->kind != WAITS) return refuse(out, LJS_INVALID);
  if (result && result->type >= LJS_STRING && !usable(f->realm, result)) return refuse(out, LJS_INVALID);
  struct host *h = host_of(s);
  ljs_script *root = ROOT(s);
  h->result = result;
  prepare(h, out);
  h->command = NULL;
  h->running = 1;
  js_switch(&h->outside, h->inside, NULL, NULL);
  if (h->status == LJS_HOST) {
    h->running = 0;
    return finish(h, out, LJS_HOST);
  }
  return finish(h, out, arrive(h, root));
}

int ljs_call(ljs_script *s, const char *function, const ljs_value *args, size_t count, ljs_value *out) {
  if (!ready(s) || !function || !valid(s, args, count, 0)) return refuse(out, LJS_INVALID);
  if (count > MAX_ARGS) return refuse(out, LJS_LIMIT);
  return enter(s, out, &(struct command){.body = call, .script = s, .text = function, .length = count, .args = args});
}

int ljs_call_ref(ljs_script *s, ljs_ref function, const ljs_value *args, size_t count, ljs_value *out) {
  uint64_t *slot = ready(s) ? held(s, function) : NULL;
  if (!slot || !valid(s, args, count, 0)) return refuse(out, LJS_INVALID);
  if (count > MAX_ARGS) return refuse(out, LJS_LIMIT);
  return enter(s, out, &(struct command){.body = call, .script = s, .length = count, .args = args, .value = *slot});
}

int ljs_eval(ljs_script *s, const char *name, const char *source, size_t length, ljs_value *out) {
  if (out) *out = (ljs_value){0};
  if (!ready(s) || (!source && length)) return LJS_INVALID;
  if (length > LJS_MAX_SOURCE) return LJS_LIMIT;
  return enter(s, out, &(struct command){.body = eval, .script = s, .text = source, .name = name, .length = length});
}

int ljs_eval_code(ljs_script *s, const ljs_code *code, ljs_value *out) {
  if (out) *out = (ljs_value){0};
  if (!ready(s) || !code || !code->source) return LJS_INVALID;
  if (code->length > LJS_MAX_SOURCE) return LJS_LIMIT;
  return enter(s, out, &(struct command){.body = eval_code, .script = s, .code = code});
}

void *ljs_skeleton(const char *source, size_t length, size_t *skeleton_length) {
  int broken = 0;
  // Only a text that needs no copy can stay in place.
  if (!source || length > LJS_MAX_SOURCE || (uint32_t)js_text_copy(NULL, source, length, &broken) != length || broken) return NULL;
  ljs_script *s;
  if (ljs_compile(&s, "", NULL)) return NULL;
  struct skeleton *k = NULL;
  if (!ljs_start(s, NULL))
    transfer(s, &(struct command){.body = make_skeleton, .script = s, .text = source, .length = length, .skeleton = &k, .quiet = 1});
  ljs_free(s);
  if (k) *skeleton_length = sizeof *k + skeleton_bytes(k->data);
  return k;
}

ljs_script *js_host_top(ljs_script *s, int *paused) {
  struct frame *f = waiting(s);
  if (f && paused) *paused = f->kind == PAUSED;
  return f ? f->realm : NULL;
}

int js_host_running(ljs_script *s) {
  return host_of(s)->running;
}

int js_host_collect(ljs_script *s) {
  return !ready(s) || transfer(s, &(struct command){.body = collect, .script = s, .quiet = 1});
}

int ljs_continue(ljs_script *s, int step, ljs_value *out) {
  if (out) *out = (ljs_value){0};
  int paused = 0;
  js_host_top(s, &paused);
  if (!paused || step < 0 || step > LJS_STEP_OUT) return LJS_INVALID;
  js_debug_step(s, step);
  return enter(s, out, NULL);
}

int ljs_frame_eval(ljs_script *s, size_t frame, const char *source, size_t length, ljs_value *out) {
  if (out) *out = (ljs_value){0};
  if (!ready(s) || (!source && length)) return LJS_INVALID;
  if (length > LJS_MAX_SOURCE) return LJS_LIMIT;
  uintptr_t k;
  const struct names *locals;
  uint64_t *record = js_debug_record(s, frame, &k, (struct names **)&locals);
  if (!record) return LJS_INVALID;
  return enter(s, out, &(struct command){.body = eval_frame, .script = js_host_top(s, NULL), .text = source,
                                         .length = length, .value = k, .record = record, .locals = locals});
}

void ljs_allow_wait(ljs_script *s, int on) {
  if (s) WORD(ROOT(s), MAY_BLOCK) = on != 0;
}

void ljs_fix_prototype(ljs_script *s) {
  if (s) WORD(s, GLOBAL_FIXED) = 1;
}

int ljs_drain(ljs_script *s, ljs_value *out) {
  if (out) *out = (ljs_value){0};
  if (!ready(s)) return LJS_INVALID;
  return enter(s, out, &(struct command){.body = drain, .script = ROOT(s)});
}

ljs_script *ljs_new_realm(ljs_script *s, const char *prelude) {
  if (!ready(s)) return NULL;
  ljs_script *realm = js_make_realm(s, prelude ? prelude : "", 1);
  if (!realm) return NULL;
  struct host *h = host_of(s);
  h->out = NULL;
  // The caller could not see a pause of the prelude.
  struct debug *d = debug_of(s);
  if (d) d->muted++;
  int status = transfer(s, &(struct command){.body = begin, .script = realm});
  if (d) d->muted--;
  if (!status) return realm;
  ljs_free(realm);
  return NULL;
}

void ljs_gc(ljs_script *s) {
  if (!ready(s)) return;
  // A collection can free other realms, so read the link after it.
  // A realm that was stopped before its first script ran has no pool.
  for (ljs_script *r = ROOT(s); r; r = (void *)WORD(r, REALM_NEXT))
    if (WORD(r, POOL_START)) transfer(s, &(struct command){.body = collect, .script = r, .quiet = 1});
  js_release_arenas(s);
}

static ENGINE_ABI long slack(ljs_script *s, void *data) {
  (void)data;
  ENGINE(s, slack, 0, 0);
  return LJS_OK;
}

int ljs_slack(ljs_script *s) {
  if (!ready(s)) return 0;
  int marked = 0;
  for (ljs_script *r = ROOT(s); r; r = (void *)WORD(r, REALM_NEXT)) {
    size_t used = js_opened(r);
    // Threads that mark a copy need no stop until they are done.
    if (WORD(r, HEAP_COPY) ? __atomic_load_n(&WORD(r, GC_COPY_AT), __ATOMIC_RELAXED) != 1
                           : used < GC_SLACK_LEAST || used < (WORD(r, POOL_LIVE) + WORD(r, POOL_CHARGED)) / 3) continue;
    transfer(s, &(struct command){.body = slack, .script = r, .quiet = 1});
    marked = 1;
  }
  return marked;
}

void ljs_charge(ljs_script *s, ptrdiff_t bytes) {
  if (!ready(s) || !WORD(s, POOL_START)) return;
  size_t *charged = &WORD(s, POOL_CHARGED);
  if (bytes < 0) {
    *charged = *charged > -(size_t)bytes ? *charged + bytes : 0;
    return;
  }
  if (bytes > POOL_BYTES) bytes = POOL_BYTES;
  *charged += bytes;
  WORD(s, POOL_USED) += bytes;
}

size_t ljs_heap_bytes(ljs_script *s) {
  size_t bytes = 0;
  for (ljs_script *r = s ? ROOT(s) : NULL; r; r = (void *)WORD(r, REALM_NEXT)) bytes += realm_bytes(r);
  return bytes;
}

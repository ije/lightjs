// CPU profiles and heap snapshots in the JSON formats of Chrome DevTools.
#ifndef __APPLE__
#define _GNU_SOURCE  // the registers of a signal
#endif
#include "debug.h"
#include "threads.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include "win32.h"
#else
#include <sys/mman.h>
#endif
#ifdef __APPLE__
#include <mach/mach.h>
#include <signal.h>
#elif !defined(_WIN32)
#include <errno.h>
#include <semaphore.h>
#include <signal.h>
#include <ucontext.h>
#endif
#ifndef MAP_NORESERVE
#define MAP_NORESERVE 0
#endif

// Text output. After a failure DATA is NULL and the rest is dropped.
struct out {
  char *data;
  size_t length, capacity;
};

static char *room(struct out *o, size_t size) {
  if (o->length + size > o->capacity) {
    size_t capacity = (o->length + size) * 2;
    char *data = o->capacity && !o->data ? NULL : realloc(o->data, capacity);
    if (!data) free(o->data);
    o->data = data;
    o->capacity = capacity;
    if (!data) o->length = 0;
  }
  return o->data ? o->data + o->length : NULL;
}

static void put(struct out *o, const char *text) {
  size_t size = strlen(text);
  char *p = room(o, size + 1);
  if (!p) return;
  memcpy(p, text, size + 1);
  o->length += size;
}

static void put_number(struct out *o, int64_t n, char after) {
  char digits[24], *p = digits + sizeof digits;
  uint64_t rest = n < 0 ? -(uint64_t)n : (uint64_t)n;
  *--p = 0;
  *--p = after;
  do *--p = '0' + rest % 10; while (rest /= 10);
  if (n < 0) *--p = '-';
  put(o, p);
}

// WTF-8 text as a JSON string. SIZE bytes of it can cut a character.
static void put_string(struct out *o, const char *text, size_t size) {
  const unsigned char *s = (const unsigned char *)text, *end = s + size;
  char *start = room(o, size * 6 + 3), *p = start;
  if (!p) return;
  *p++ = '"';
  while (s < end) {
    unsigned c = *s, n = c < 0x80 ? 1 : c < 0xe0 ? 2 : c < 0xf0 ? 3 : 4;
    if ((size_t)(end - s) < n) break;
    if (c == '"' || c == '\\') *p++ = '\\', *p++ = c;
    else if (c < 32 || c == 0xc0) p += sprintf(p, "\\u%04x", c < 32 ? c : 0);
    else if (c == 0xed && s[1] >= 0xa0) p += sprintf(p, "\\u%04x", 0xd000 | (s[1] & 63) << 6 | (s[2] & 63));
    else memcpy(p, s, n), p += n;
    s += n;
  }
  *p++ = '"';
  *p = 0;
  o->length += p - start;
}

static char *finish(struct out *o, size_t *length) {
  if (length) *length = o->length;
  return o->data;
}

static void *grow(void *list, size_t count, size_t *capacity, size_t size) {
  if (count < *capacity) return list;
  size_t next = *capacity ? *capacity * 2 : 256;
  void *larger = realloc(list, next * size);
  if (larger) *capacity = next;
  return larger;
}

// CPU profiles. A thread stops the script thread for a moment, walks its frames
// and lets it go on. Running code pays nothing for it.

#define MAX_FRAMES 256
#define NAME_BYTES 64
enum { ROOT_NODE, IDLE_NODE, PROGRAM_NODE };

struct function {
  uintptr_t key, text;  // descriptor and source
  ljs_script *realm;
  char name[NAME_BYTES];
  uint32_t source, line, column;  // from 1, or 0 if it is not known
};

struct call {
  uint32_t function, hits, parent, first, next;  // 0 ends a list
};

struct sample {
  uint32_t call, delta;
};

struct profile {
  ljs_script *script;
  pthread_t thread, target;
#ifdef _WIN32
  void *thread_handle;
  uintptr_t registers[2];  // S and K
#endif
  uint32_t interval;
  int stop, failed;
  struct function *functions;
  uint32_t *table;  // hash of functions, index + 1
  struct call *calls;
  struct sample *samples;
  size_t function_count, function_capacity, table_size, call_count, call_capacity, sample_count, sample_capacity;
  int64_t start, last;
  // One stack, innermost first. New functions are copied here while the thread stands still.
  uint32_t count, fresh;
  struct { uintptr_t key, text; uint32_t function; } stack[MAX_FRAMES];
  struct function found[MAX_FRAMES];
};

static int64_t now(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (int64_t)t.tv_sec * 1000000 + t.tv_nsec / 1000;
}

static uint32_t *lookup(struct profile *p, uintptr_t key, uintptr_t text) {
  size_t i = (key >> 3 ^ text) * 0x9e3779b97f4a7c15 >> 32;
  for (;; i++) {
    uint32_t *slot = p->table + (i & (p->table_size - 1));
    if (!*slot || (p->functions[*slot - 1].key == key && p->functions[*slot - 1].text == text)) return slot;
  }
}

// Copy the frames of the script thread, which stands still. This must not
// allocate, because the thread can hold any lock. S and K are its registers.
static void capture(struct profile *p, uintptr_t s, uintptr_t k) {
  ljs_script *root = p->script, *r = root;
  uintptr_t entry = WORD(root, ENTRY_FRAME);
  struct walk w;
  p->count = p->fresh = 0;
  if (!entry) return;
  while (r && (uintptr_t)r != s) r = (ljs_script *)WORD(r, REALM_NEXT);
  js_walk(&w, r ? r : (ljs_script *)WORD(entry, ENTRY_SCRIPT));
  uintptr_t top = w.frame;
  w.frame = k;
  // In C code K has any value, but INTERP_TOP is right.
  if (!r || !js_walk_valid(&w)) w.frame = top;
  for (; p->count < MAX_FRAMES && js_walk_valid(&w); js_walk_next(&w)) {
    uintptr_t f = WORD(WORD(w.frame, FRAME_CONSTS), CODE_HDR_DESC), text = WORD(f, FN_START);
    text = text >= StrTag ? (uintptr_t)POINTER(text) : text + WORD(w.script, SOURCE_COPY);
    uint32_t function = *lookup(p, f, text);
    p->stack[p->count].key = f;
    p->stack[p->count].text = text;
    p->stack[p->count++].function = function;
    if (function) continue;
    struct function *found = p->found + p->fresh++;
    *found = (struct function){.key = f, .text = text, .realm = w.script};
    uintptr_t name = WORD(f, FN_NAME);
    if (name - (uintptr_t)w.script < SCRIPT_BYTES - NAME_BYTES) strncpy(found->name, (char *)name, NAME_BYTES - 1);
  }
}

#ifdef _WIN32
int js_signal_stack(void) {
  return 1;
}
#else
// Handlers with SA_ONSTACK, like the one of the profiler, run on another stack, however
// deep the script is. It lasts as long as the thread. The host can have one already.
// Handlers without SA_ONSTACK are safe too, as no live data is below sp.
#define SIGNAL_STACK 0x10000
static pthread_key_t stack_key;
static int stack_key_error;

static void free_stack(void *stack) {
  stack_t current;
  if (!sigaltstack(NULL, &current) && current.ss_sp == stack) sigaltstack(&(stack_t){.ss_flags = SS_DISABLE}, NULL);
  free(stack);
}

static void create_stack_key(void) {
  stack_key_error = pthread_key_create(&stack_key, free_stack);
}

int js_signal_stack(void) {
  static pthread_once_t once = PTHREAD_ONCE_INIT;
  stack_t current;
  if (sigaltstack(NULL, &current)) return 0;
  if (!(current.ss_flags & SS_DISABLE)) return 1;
  pthread_once(&once, create_stack_key);
  if (stack_key_error) return 0;
  void *stack = pthread_getspecific(stack_key);
  if (!stack) {
    stack = malloc(SIGNAL_STACK);
    if (!stack || pthread_setspecific(stack_key, stack)) {
      free(stack);
      return 0;
    }
  }
  return !sigaltstack(&(stack_t){.ss_sp = stack, .ss_size = SIGNAL_STACK}, NULL);
}
#endif

#ifdef __APPLE__
static void sample(struct profile *p) {
  mach_port_t thread = pthread_mach_thread_np(p->target);
  p->count = p->fresh = 0;
  if (thread_suspend(thread)) return;
#ifdef __aarch64__
  arm_thread_state64_t t;
  mach_msg_type_number_t size = ARM_THREAD_STATE64_COUNT;
  if (!thread_get_state(thread, ARM_THREAD_STATE64, (thread_state_t)&t, &size)) capture(p, t.__x[22], t.__x[20]);
#else
  x86_thread_state64_t t;
  mach_msg_type_number_t size = x86_THREAD_STATE64_COUNT;
  if (!thread_get_state(thread, x86_THREAD_STATE64, (thread_state_t)&t, &size)) capture(p, t.__r15, t.__r13);
#endif
  thread_resume(thread);
}
#elif defined(_WIN32)
static void sample(struct profile *p) {
  p->count = p->fresh = 0;
  if (!js_thread_stop(p->thread_handle, p->registers)) return;
  capture(p, p->registers[0], p->registers[1]);
  js_thread_resume(p->thread_handle);
}
#else
// One sample at a time in the process, taken in a signal handler.
static pthread_mutex_t sampling = PTHREAD_MUTEX_INITIALIZER;
static struct profile *sampled;
static sem_t done;

static void on_signal(int signal, siginfo_t *info, void *context) {
  (void)signal, (void)info;
  struct profile *p = __atomic_exchange_n(&sampled, NULL, __ATOMIC_ACQ_REL);
  if (!p) return;
  int error = errno;
  mcontext_t *m = &((ucontext_t *)context)->uc_mcontext;
#ifdef __aarch64__
  capture(p, m->regs[22], m->regs[20]);
#else
  capture(p, m->gregs[REG_R15], m->gregs[REG_R13]);
#endif
  sem_post(&done);
  errno = error;
}

static void sample(struct profile *p) {
  static int ready;
  p->count = p->fresh = 0;
  pthread_mutex_lock(&sampling);
  if (!ready) {
    struct sigaction action = {.sa_sigaction = on_signal, .sa_flags = SA_SIGINFO | SA_RESTART | SA_ONSTACK};
    sem_init(&done, 0, 0);
    ready = !sigaction(SIGPROF, &action, NULL);
  }
  __atomic_store_n(&sampled, p, __ATOMIC_RELEASE);
  if (ready && !pthread_kill(p->target, SIGPROF)) {
    // The host can block the signal. Take the request back if nobody did.
    struct timespec limit;
    clock_gettime(CLOCK_REALTIME, &limit);
    limit.tv_sec++;
    int error;
    while ((error = sem_timedwait(&done, &limit)) && errno == EINTR) {}
    if (error && !__atomic_exchange_n(&sampled, NULL, __ATOMIC_ACQ_REL)) while (sem_wait(&done)) {}
  }
  pthread_mutex_unlock(&sampling);
}
#endif

static int add_functions(struct profile *p) {
  for (uint32_t i = 0; i < p->fresh; i++) {
    uint32_t *slot = lookup(p, p->found[i].key, p->found[i].text);
    if (*slot) continue;
    struct function *list = grow(p->functions, p->function_count, &p->function_capacity, sizeof *list);
    if (!list) return 0;
    p->functions = list;
    list[p->function_count++] = p->found[i];
    *slot = p->function_count;
    if (p->function_count * 2 <= p->table_size - MAX_FRAMES) continue;
    uint32_t *table = calloc(p->table_size * 2, sizeof *table);
    if (!table) return 0;
    free(p->table);
    p->table = table;
    p->table_size *= 2;
    for (size_t j = 0; j < p->function_count; j++) *lookup(p, list[j].key, list[j].text) = j + 1;
  }
  return 1;
}

static uint32_t child(struct profile *p, uint32_t parent, uint32_t function) {
  uint32_t i = p->calls[parent].first;
  while (i && p->calls[i].function != function) i = p->calls[i].next;
  if (i) return i;
  struct call *list = grow(p->calls, p->call_count, &p->call_capacity, sizeof *list);
  if (!list) return 0;
  p->calls = list;
  list[p->call_count] = (struct call){function, 0, parent, 0, list[parent].first};
  return list[parent].first = p->call_count++;
}

static void *run_profile(void *data) {
  struct profile *p = data;
#ifdef __APPLE__
  pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
#endif
#ifdef _WIN32
  void *timer = js_timer_new();
#else
  struct timespec pause = {p->interval / 1000000, p->interval % 1000000 * 1000};
#endif
  while (!p->failed) {
#ifdef _WIN32
    js_timer_wait(timer, p->interval);
#else
    nanosleep(&pause, NULL);
#endif
    if (__atomic_load_n(&p->stop, __ATOMIC_ACQUIRE)) break;
    int64_t time = now();
    uint32_t at = IDLE_NODE;
    if (js_host_running(p->script)) {
      sample(p);
      at = p->count ? ROOT_NODE : PROGRAM_NODE;
      p->failed = !add_functions(p);
      for (uint32_t i = p->count; i-- && !p->failed; ) {
        at = child(p, at, *lookup(p, p->stack[i].key, p->stack[i].text));
        p->failed = !at;
      }
    }
    struct sample *list = grow(p->samples, p->sample_count, &p->sample_capacity, sizeof *list);
    if (!list || p->failed) {
      p->failed = 1;
      break;
    }
    p->samples = list;
    p->calls[at].hits++;
    list[p->sample_count++] = (struct sample){at, time - p->last};
    p->last = time;
  }
#ifdef _WIN32
  js_timer_free(timer);
#endif
  return NULL;
}

int ljs_profile_start(ljs_script *s, uint32_t interval) {
  if (!s || s != ROOT(s) || !js_host_started(s) || debug_of(s)->profile) return LJS_INVALID;
#if !defined(__APPLE__) && !defined(_WIN32)
  sigset_t blocked;
  if (pthread_sigmask(SIG_SETMASK, NULL, &blocked) || sigismember(&blocked, SIGPROF)) return LJS_INVALID;
  if (!js_signal_stack()) return LJS_LIMIT;
#endif
#ifdef _WIN32
  if (!js_thread_stops()) return LJS_LIMIT;
#endif
  struct profile *p = calloc(1, sizeof *p);
  if (!p) return LJS_LIMIT;
  p->script = s;
  p->target = pthread_self();
#ifdef _WIN32
  p->thread_handle = pthread_gethandle(p->target);
#endif
  p->interval = interval ? interval : 1000;
  p->table_size = 2048;
  p->table = calloc(p->table_size, sizeof *p->table);
  p->calls = grow(NULL, 0, &p->call_capacity, sizeof *p->calls);
  p->start = p->last = now();
  p->call_count = 3;
  if (p->calls) {
    p->calls[ROOT_NODE] = (struct call){.first = IDLE_NODE};
    p->calls[IDLE_NODE] = (struct call){.next = PROGRAM_NODE};
    p->calls[PROGRAM_NODE] = (struct call){0};
  }
  debug_of(s)->profile = p;
  if (p->table && p->calls && !pthread_create(&p->thread, NULL, run_profile, p)) return LJS_OK;
  p->stop = 1;
  js_profile_free(s);
  return LJS_LIMIT;
}

static struct profile *halt(ljs_script *s) {
  struct profile *p = debug_of(s) ? debug_of(s)->profile : NULL;
  if (p && !p->stop) {
    __atomic_store_n(&p->stop, 1, __ATOMIC_RELEASE);
    pthread_join(p->thread, NULL);
  }
  return p;
}

void js_profile_free(ljs_script *s) {
  struct profile *p = halt(s);
  if (!p) return;
  debug_of(s)->profile = NULL;
  free(p->functions), free(p->table), free(p->calls), free(p->samples), free(p);
}

// Find the places of all functions once. They can have many nodes.
static void place_functions(struct profile *p) {
  struct debug *d = debug_of(p->script);
  for (size_t i = 0; i < p->function_count; i++) {
    struct function *f = p->functions + i;
    struct source *source = js_source_find(d, f->realm, f->text);
    if (!source) continue;
    f->source = source - d->sources + 1;
    f->line = js_source_line(source, f->text - (source->base ? source->base : WORD(f->realm, SOURCE_COPY)), &f->column);
  }
}

char *ljs_profile_stop(ljs_script *s, size_t *length) {
  if (length) *length = 0;
  struct profile *p = s && s == ROOT(s) ? halt(s) : NULL;
  if (!p) return NULL;
  static const char *const names[] = {"(root)", "(idle)", "(program)"};
  static const struct function none;
  struct out o = {0};
  place_functions(p);
  put(&o, "{\"nodes\":[");
  for (uint32_t i = 0; i < p->call_count; i++) {
    struct call *c = p->calls + i;
    const char *name = i <= PROGRAM_NODE ? names[i] : p->functions[c->function - 1].name;
    put(&o, i ? ",{\"id\":" : "{\"id\":");
    put_number(&o, i + 1, ',');
    put(&o, "\"callFrame\":{\"functionName\":");
    put_string(&o, name, strlen(name));
    const struct function *f = i > PROGRAM_NODE ? p->functions + c->function - 1 : &none;
    const char *url = f->source ? debug_of(s)->sources[f->source - 1].info.name : "";
    put(&o, ",\"scriptId\":\"");
    put_number(&o, f->source, '"');
    put(&o, ",\"url\":");
    put_string(&o, url, strlen(url));
    put(&o, ",\"lineNumber\":");
    put_number(&o, (int64_t)f->line - 1, ',');
    put(&o, "\"columnNumber\":");
    put_number(&o, (int64_t)f->column - 1, '}');
    put(&o, ",\"hitCount\":");
    put_number(&o, c->hits, ',');
    put(&o, "\"children\":[");
    for (uint32_t j = c->first; j; j = p->calls[j].next) put_number(&o, j + 1, p->calls[j].next ? ',' : ' ');
    put(&o, "]}");
  }
  put(&o, "],\"startTime\":");
  put_number(&o, p->start, ',');
  put(&o, "\"endTime\":");
  put_number(&o, now(), ',');
  put(&o, "\"samples\":[");
  for (size_t i = 0; i < p->sample_count; i++) put_number(&o, p->samples[i].call + 1, i + 1 < p->sample_count ? ',' : ' ');
  put(&o, "],\"timeDeltas\":[");
  for (size_t i = 0; i < p->sample_count; i++) put_number(&o, p->samples[i].delta, i + 1 < p->sample_count ? ',' : ' ');
  put(&o, "]}");
  js_profile_free(s);
  return finish(&o, length);
}

// Heap snapshots. The pool has a tag byte for the first word of each block, and
// the tag of a value says what it points to. Blocks that belong to one object
// count as part of it.

enum { HIDDEN, ARRAY, STRING, OBJECT, CODE, CLOSURE, REGEXP, NUMBER, NATIVE, SYNTHETIC, CONCAT, SLICED, SYMBOL, BIGINT };
enum { CONTEXT, ELEMENT, PROPERTY, INTERNAL, HIDDEN_EDGE };

struct vertex {
  uintptr_t at;    // the address in the value, or 0
  uint32_t block;  // index of its block + 1, or 0 outside the pool
  uint32_t type, name, edges;
  size_t size;
};

struct edge {
  uint32_t type, name, to;
};

struct edges {
  struct edge *list;
  size_t count, capacity;
};

struct heap {
  ljs_script *script;
  uintptr_t start;
  size_t blocks;               // words of the pool
  const unsigned char *tags;
  size_t swept;                // blocks before this have no mark bit
  uint32_t *index;             // node + 1 of an address in the realm
  struct vertex *nodes;
  size_t node_count, node_capacity;
  struct edges edges, loose;   // LOOSE has those of node 1
  struct out strings;
  uint32_t *table;             // hash of the strings: number + 1, offset
  size_t string_count, table_size;
  int failed;
};

static uint32_t name_of(struct heap *h, const char *text, size_t size) {
  if (size > 1024) size = 1024;
  uint64_t hash = 0xcbf29ce484222325;
  for (size_t i = 0; i < size; i++) hash = (hash ^ (unsigned char)text[i]) * 0x100000001b3;
  size_t before = h->strings.length;
  if (before) put(&h->strings, ",");
  size_t start = h->strings.length;
  put_string(&h->strings, text, size);
  size_t length = h->strings.length - start;
  if (!h->strings.data) {
    h->failed = 1;
    return 0;
  }
  for (size_t i = (uint32_t)hash;; i++) {
    uint32_t *slot = h->table + (i & (h->table_size - 1)) * 3;
    if (!slot[0]) {
      slot[0] = ++h->string_count;
      slot[1] = start;
      slot[2] = hash;
      break;
    }
    if (slot[2] == (uint32_t)hash && !strncmp(h->strings.data + slot[1], h->strings.data + start, length)) {
      h->strings.length = before;
      return slot[0] - 1;
    }
  }
  uint32_t name = h->string_count - 1;
  if (h->string_count * 2 > h->table_size) {
    uint32_t *table = calloc(h->table_size * 2, 12);
    if (!table) {
      h->failed = 1;
      return 0;
    }
    // The low half of the hash is enough to spread the entries again.
    for (size_t i = 0; i < h->table_size; i++) {
      uint32_t *old = h->table + i * 3;
      if (!old[0]) continue;
      size_t at = old[2];
      while (table[(at & (h->table_size * 2 - 1)) * 3]) at++;
      memcpy(table + (at & (h->table_size * 2 - 1)) * 3, old, 12);
    }
    free(h->table);
    h->table = table;
    h->table_size *= 2;
  }
  return name;
}

// The base of the realm with a tag is a constant of the engine and no value.
static int inside(struct heap *h, uintptr_t p) {
  return p > (uintptr_t)h->script && p - (uintptr_t)h->script < SCRIPT_BYTES && !(p & 7);
}

static int live(struct heap *h, size_t block) {
  return block < h->swept ? h->tags[block] != 0 : h->tags[block] >> 7;
}

static size_t words(struct heap *h, size_t block) {
  size_t size = h->tags[block] & 127;
  return size == 127 ? *(uint32_t *)(h->start + block * 8) : size;
}

// The block with address P, or -1.
static ptrdiff_t block_at(struct heap *h, uintptr_t p) {
  size_t i = (p - h->start) >> 3, block = i;
  if (p < h->start || i >= h->blocks) return -1;
  while (!h->tags[block] && block) block--;
  return live(h, block) && i - block < words(h, block) ? (ptrdiff_t)block : -1;
}

static uint32_t *slot_of(struct heap *h, uintptr_t p) {
  return h->index + ((p - (uintptr_t)h->script) >> 3);
}

static uint32_t add_node(struct heap *h, uintptr_t at, ptrdiff_t block, uint32_t type, const char *name, size_t length) {
  struct vertex *list = grow(h->nodes, h->node_count, &h->node_capacity, sizeof *list);
  if (!list) {
    h->failed = 1;
    return 0;
  }
  h->nodes = list;
  list[h->node_count] = (struct vertex){at, block + 1, type, name_of(h, name, length), 0, block < 0 ? 0 : words(h, block) * 8};
  return h->node_count++;
}

static void add_edge(struct heap *h, struct edges *edges, uint32_t type, uint32_t name, uint32_t to) {
  struct edge *list = grow(edges->list, edges->count, &edges->capacity, sizeof *list);
  if (!list) {
    h->failed = 1;
    return;
  }
  edges->list = list;
  list[edges->count++] = (struct edge){type, name, to};
}

// The own properties of an object in any of its layouts.
struct own {
  uintptr_t next;    // of the list
  uintptr_t keys, values;
  size_t count, step, value_step;
  uintptr_t record;  // the current one of the list, or 0
  uint64_t key, value, setter;
};

static void own_start(struct own *o, uintptr_t p, int function) {
  uintptr_t kind = function ? 0 : WORD(p, OBJ_KIND), shape = kind & 0xffffffffffff;
  uintptr_t tag = kind >> 48 & ~(uintptr_t)(ATTR_KIND - SHAPE_KIND);
  *o = (struct own){.next = WORD(p, OBJ_HEAD)};
  if (tag == SHAPE_KIND || tag == OUTLINE_KIND) {
    o->next = 0;
    if (!shape) return;
    o->count = WORD(shape, 0) / 8;
#ifdef __aarch64__
    if (o->count > MAX_SHAPE_FIELDS) shape = WORD(shape, 8);
#endif
    o->keys = shape + 8;
    o->values = tag == OUTLINE_KIND ? WORD(p, OBJ_HEADER) : p + OBJ_HEADER;
    o->step = o->value_step = 8;
  } else if (kind - INLINE_BASE <= INLINE_BYTES) {
    o->next = 0;
    o->count = (kind - INLINE_BASE) / 16;
    o->keys = p + OBJ_HEADER;
    o->values = p + OBJ_HEADER + 8;
    o->step = o->value_step = 16;
  } else if (kind >> 48) o->next = 0;
}

static int own_next(struct heap *h, struct own *o) {
  o->setter = o->record = 0;
  if (o->count) {
    o->key = WORD(o->keys, 0);
    o->value = WORD(o->values, 0);
    o->keys += o->step;
    o->values += o->value_step;
    o->count--;
    if (o->key < Tag && *(unsigned char *)o->key == ATTR_NAME) {
      int accessor = WORD(o->key, ATTR_FLAGS) & ACCESSOR;
      o->key = WORD(o->key, ATTR_BASE);
      if (accessor) {
        o->setter = WORD(o->values, 0);
        o->keys += o->step;
        o->values += o->value_step;
        o->count--;
      }
    }
    return 1;
  }
  uintptr_t p = o->next;
  if (!p || !inside(h, p)) return 0;
  uintptr_t flags = WORD(p, PROP_FLAGS);
  o->record = p;
  o->next = WORD(p, PROP_NEXT);
  o->key = WORD(p, PROP_KEY);
  o->value = WORD(p, PROP_VALUE);
  if (flags & ACCESSOR) o->setter = WORD(p, PROP_SETTER);
  else if (flags & GLOBAL_ALIAS && inside(h, WORD(p, PROP_ALIAS))) o->value = WORD(WORD(p, PROP_ALIAS), 0);
  return 1;
}

// The class name from the constructor of the prototype.
static const char *class_of(struct heap *h, uintptr_t p) {
  uint64_t proto = WORD(p, PROTO);
  if (proto < ObjTag || proto >= BoxTag || !inside(h, (uintptr_t)POINTER(proto))) return "Object";
  struct own o;
  own_start(&o, (uintptr_t)POINTER(proto), 0);
  while (own_next(h, &o)) {
    if (o.key >= Tag || strcmp((char *)o.key, "constructor")) continue;
    if (o.value < FnTag || !inside(h, (uintptr_t)POINTER(o.value))) break;
    const char *name = (char *)WORD(WORD(POINTER(o.value), 8), FN_NAME);
    return name && *name ? name : "Object";
  }
  return "Object";
}

static uint32_t new_node(struct heap *h, uint64_t v, uintptr_t p, ptrdiff_t block) {
  static const struct { uint32_t kind, type; const char *name; } kinds[] = {
    {BufferMarker, NATIVE, "ArrayBuffer"}, {SharedMarker, NATIVE, "SharedArrayBuffer"}, {TypedMarker, OBJECT, "TypedArray"},
    {ViewMarker, OBJECT, "DataView"}, {DateCtor, OBJECT, "Date"}, {MapCtor, OBJECT, "Map"}, {SetCtor, OBJECT, "Set"},
    {WeakMapCtor, OBJECT, "WeakMap"}, {WeakSetCtor, OBJECT, "WeakSet"}, {WeakRefCtor, OBJECT, "WeakRef"},
    {PromiseCtor, OBJECT, "Promise"}, {RegExpCtor, REGEXP, "RegExp"}, {Arguments, OBJECT, "Arguments"}, {ProxyCtor, OBJECT, "Proxy"},
  };
  uint32_t type = HIDDEN;
  const char *name = "system / Data";
  uint32_t length = 0;
  if (v >= FnTag) {
    type = CLOSURE;
    name = (char *)WORD(WORD(p, 8), FN_NAME);
    if (!name) name = "";
  } else if (v >= BoxTag) type = OBJECT, name = "Object";
  else if (v >= ErrorTag) {
    type = OBJECT;
    name = v < ObjTag ? "Error" : class_of(h, p);
    if (!strcmp(name, "Object"))
      for (size_t i = 0; i < sizeof kinds / sizeof *kinds; i++)
        if (WORD(p, OBJ_KIND) == kinds[i].kind) type = kinds[i].type, name = kinds[i].name;
  } else if (v >= ArrTag) type = OBJECT, name = "Array";
  else if (v >= StrTag) {
    int node = v >> 47 & 1;
    uint64_t counts = WORD(p, STR_COUNTS);
    type = !node ? STRING : counts >> 63 ? SLICED : CONCAT;
    name = node ? (char *)WORD(p, STR_DATA) : (char *)p;
    length = (uint32_t)counts < 1024 ? (uint32_t)counts : 1024;
    if (!name) name = "(concatenated string)", length = 0;
    else if (!length) return add_node(h, p, block, type, "", 0);
  } else if (v >= Tag) {
    type = v & SymbolCell ? SYMBOL : BIGINT;
    name = type == SYMBOL ? "symbol" : "bigint";
  }
  return add_node(h, p, block, type, name, length ? length : strlen(name));
}

// The node that a value or a raw pointer refers to, or 0.
static uint32_t node_at(struct heap *h, uint64_t v) {
  uintptr_t p = v & 0x7ffffffffff8;
  if (v < Tag ? v >> 47 : v < StrTag && !(v >> 47 & 1)) return 0;
  if (v >= FnTag && v < FnTag + 0x10000) return 0;
  if (!inside(h, p)) return 0;
  ptrdiff_t block = block_at(h, p);
  if (block < 0 && (v < ArrTag || (p >= h->start && p < h->start + POOL_BYTES))) return 0;
  uintptr_t start = block < 0 ? p : h->start + block * 8;
  uint32_t *slot = slot_of(h, start);
  if (*slot) return *slot == UINT32_MAX ? 0 : *slot - 1;
  // A value can point into a part of another object only through its tag.
  uint32_t node = new_node(h, v, p, block);
  *slot = node + 1;
  return node;
}

// Count the block at P as part of NODE.
static int absorb(struct heap *h, uint32_t node, uintptr_t p) {
  ptrdiff_t block = inside(h, p) ? block_at(h, p) : -1;
  if (block < 0) return 0;
  uint32_t *slot = slot_of(h, h->start + block * 8);
  if (*slot) return 0;
  *slot = UINT32_MAX;
  h->nodes[node].size += words(h, block) * 8;
  return 1;
}

static void link_value(struct heap *h, struct edges *edges, uint32_t type, uint32_t name, uint64_t v) {
  uint32_t to = node_at(h, v);
  if (to) add_edge(h, edges, type, name, to);
}

// Link the other words of a block. The edges from NAMED on have a name.
static void link_words(struct heap *h, struct edges *edges, uintptr_t from, uintptr_t end, uint32_t self, size_t named) {
  size_t last = edges->count;
  for (uintptr_t p = from; p < end; p += 8) {
    uint32_t to = node_at(h, WORD(p, 0));
    if (!to || to == self) continue;
    size_t i = named;
    while (i < last && edges->list[i].to != to) i++;
    if (i == last) add_edge(h, edges, HIDDEN_EDGE, (p - from) / 8, to);
  }
}

static uint32_t literal(struct heap *h, const char *text) {
  return name_of(h, text, strlen(text));
}

// The text of a property key. A private name in a layout has its description.
static const char *key_text(uint64_t key) {
  if (key >= Tag) return "<symbol>";
#ifdef __aarch64__
  if (*(unsigned char *)key == HIDDEN_NAME) return (char *)POINTER(WORD(key - PRIVATE_TEXT, 0));
#endif
  if (*(unsigned char *)key == SYMBOL_NAME) return "<symbol>";
  return (char *)key;
}

static void link_properties(struct heap *h, uint32_t node, uintptr_t p, int function) {
  struct own o;
  own_start(&o, p, function);
  if (o.values && o.values != p + OBJ_HEADER) absorb(h, node, o.values);
  // Take the records first, so that no edge leads to one.
  for (struct own r = o; own_next(h, &r); ) if (r.record) absorb(h, node, r.record);
  while (own_next(h, &o)) {
    const char *key = key_text(o.key);
    uint32_t to = node_at(h, o.value);
    if (to) add_edge(h, &h->edges, PROPERTY, literal(h, key), to);
    link_value(h, &h->edges, PROPERTY, o.setter ? literal(h, key) : 0, o.setter);
  }
  uint64_t fields = WORD(p, NONEXT);
  uintptr_t slots = fields & 0x7ffffffffff8;
  if (!function && fields >> 48 == SLOTS_MARK && absorb(h, node, slots)) {
    uintptr_t items = WORD(slots, ARR_ELEMENTS), base = WORD(slots, SLOTS_BASE);
    if (items != slots + SLOTS_HEADER) absorb(h, node, items);
    for (size_t i = 0; i < WORD(slots, ARR_LENGTH); i++)
      if (WORD(items, i * 8) != Tag + ArrayHole) link_value(h, &h->edges, ELEMENT, base + i, WORD(items, i * 8));
  }
  uintptr_t record = fields & 0x7ffffffffff8;
  if (fields >> 63 && absorb(h, node, record))
    for (uintptr_t q = record + PRIVATE_FIRST; q < record + WORD(record, PRIVATE_USED); q += PRIVATE_ENTRY)
      link_value(h, &h->edges, PROPERTY, literal(h, "<symbol>"), WORD(q, PRIVATE_VALUE));
}

static void link_node(struct heap *h, uint32_t node) {
  uintptr_t p = h->nodes[node].at;
  uint32_t type = h->nodes[node].type, block = h->nodes[node].block;
  if (!p || type == STRING) return;
  size_t first = h->edges.count;
  int array = type == OBJECT && h->nodes[node].name == literal(h, "Array") && block;
  uintptr_t from = block ? h->start + (block - 1) * 8 : 0, end = block ? from + h->nodes[node].size : 0;
  if (array) {
    uintptr_t items = WORD(p, ARR_ELEMENTS);
    size_t count = WORD(p, ARR_LENGTH), flags = WORD(p, ARR_CAPACITY);
    // The elements of an empty array can point behind its block.
    int own = items >= from && (items < end || (items == end && !count));
    if (own) end = items;
    if (own || absorb(h, node, items)) {
      if (!(flags & ELEMENT_KIND))
        for (size_t i = 0; i < count; i++) link_value(h, &h->edges, ELEMENT, i, WORD(items, i * 8));
    }
    uint64_t backing = WORD(p, ARR_BACKING) & 0x7ffffffffff8;
    if (backing) link_value(h, &h->edges, INTERNAL, literal(h, "properties"), ObjTag | backing);
    return;
  }
  if (type == OBJECT || type == CLOSURE || type == REGEXP || type == NATIVE) {
    link_properties(h, node, p, type == CLOSURE);
    link_value(h, &h->edges, PROPERTY, literal(h, "__proto__"), WORD(p, PROTO));
    if (type == CLOSURE) {
      uint32_t context = node_at(h, WORD(p, 32));
      if (context) {
        if (h->nodes[context].type == HIDDEN) h->nodes[context].name = literal(h, "system / Context");
        add_edge(h, &h->edges, INTERNAL, literal(h, "context"), context);
      }
    }
  }
  if (block) link_words(h, &h->edges, from, end, node, first);
}

static void drain(struct heap *h, size_t *done) {
  for (; *done < h->node_count && !h->failed; ++*done) {
    size_t before = h->edges.count;
    link_node(h, *done);
    h->nodes[*done].edges = h->edges.count - before;
  }
}

char *ljs_heap_snapshot(ljs_script *s, size_t *length) {
  if (length) *length = 0;
  if (!s || !js_host_started(s) || js_host_collect(s) || !WORD(s, POOL_START)) return NULL;
  struct heap h = {.script = s, .start = WORD(s, POOL_START), .tags = (void *)WORD(s, POOL_MARK), .table_size = 4096};
  uintptr_t end = WORD(s, POOL_FRESH), swept = WORD(s, POOL_SWEEP);
  h.blocks = end > h.start ? (end - h.start) / 8 : 0;
  h.swept = swept ? swept - (uintptr_t)h.tags : h.blocks;
  h.table = calloc(h.table_size, 12);
  h.index = mmap(NULL, SCRIPT_BYTES / 2, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0);
  h.failed = !h.table || h.index == MAP_FAILED;
  struct out o = {0};
  size_t done = 2;
  if (!h.failed) {
    add_node(&h, 0, -1, SYNTHETIC, "", 0);
    add_node(&h, 0, -1, SYNTHETIC, "(roots)", 7);
    // The variables of scripts come after those of the global object.
    uint32_t global = node_at(&h, ObjTag | ((uintptr_t)s + GLOBAL_THIS));
    h.nodes[global].name = literal(&h, "globalThis");
    for (uintptr_t r = (uintptr_t)s + SYMBOLS; r < WORD(s, NEXT_NAME); r += 40)
      link_value(&h, &h.loose, PROPERTY, name_of(&h, (char *)WORD(r, 0), WORD(r, 8)), WORD((uintptr_t)s + WORD(r, 24), 0));
    drain(&h, &done);
    link_words(&h, &h.loose, (uintptr_t)s, (uintptr_t)s + HEADER_BYTES, 0, h.loose.count);
    drain(&h, &done);
    // What only the stack, code or other realms use.
    for (size_t i = 0; i < h.blocks && !h.failed; i++) {
      if (!h.tags[i]) continue;
      if (live(&h, i) && !h.index[(h.start - (uintptr_t)s) / 8 + i]) {
        add_edge(&h, &h.loose, HIDDEN_EDGE, i, node_at(&h, h.start + i * 8));
        drain(&h, &done);
      }
      i += words(&h, i) - 1;
    }
    h.nodes[1].edges = h.loose.count;
    h.nodes[0].edges = 2;
    uint32_t element = literal(&h, "globalThis");
    put(&o, "{\"snapshot\":{\"meta\":{\"node_fields\":[\"type\",\"name\",\"id\",\"self_size\",\"edge_count\",\"trace_node_id\",\"detachedness\"],"
      "\"node_types\":[[\"hidden\",\"array\",\"string\",\"object\",\"code\",\"closure\",\"regexp\",\"number\",\"native\",\"synthetic\","
      "\"concatenated string\",\"sliced string\",\"symbol\",\"bigint\",\"object shape\"],\"string\",\"number\",\"number\",\"number\",\"number\",\"number\"],"
      "\"edge_fields\":[\"type\",\"name_or_index\",\"to_node\"],"
      "\"edge_types\":[[\"context\",\"element\",\"property\",\"internal\",\"hidden\",\"shortcut\",\"weak\"],\"string_or_number\",\"node\"],"
      "\"trace_function_info_fields\":[],\"trace_node_fields\":[],\"sample_fields\":[],\"location_fields\":[]},\"node_count\":");
    put_number(&o, h.node_count, ',');
    put(&o, "\"edge_count\":");
    put_number(&o, 2 + h.loose.count + h.edges.count, ',');
    put(&o, "\"trace_function_count\":0},\n\"nodes\":[");
    for (size_t i = 0; i < h.node_count; i++) {
      struct vertex *n = h.nodes + i;
      put_number(&o, n->type, ',');
      put_number(&o, n->name, ',');
      // Blocks never move, so the id of an object is the same in the next snapshot.
      put_number(&o, n->at ? (n->at - (uintptr_t)s) / 4 + 1 : i * 2 + 1, ',');
      put_number(&o, n->size, ',');
      put_number(&o, n->edges, ',');
      put(&o, i + 1 < h.node_count ? "0,0,\n" : "0,0");
    }
    put(&o, "],\n\"edges\":[");
    struct edge first[] = {{ELEMENT, 1, 1}, {PROPERTY, element, global}};
    struct edges lists[] = {{first, 2, 2}, h.loose, h.edges};
    for (int i = 0, comma = 0; i < 3; i++)
      for (size_t j = 0; j < lists[i].count; j++, comma = 1) {
        struct edge *e = lists[i].list + j;
        if (comma) put(&o, ",\n");
        put_number(&o, e->type, ',');
        put_number(&o, e->name, ',');
        put_number(&o, (int64_t)e->to * 7, ' ');
      }
    put(&o, "],\"trace_function_infos\":[],\"trace_tree\":[],\"samples\":[],\"locations\":[],\n\"strings\":[");
    if (h.strings.data) put(&o, h.strings.data);
    put(&o, "]}");
  }
  if (h.failed) free(o.data), o = (struct out){0};
  if (h.index != MAP_FAILED) munmap(h.index, SCRIPT_BYTES / 2);
  free(h.table), free(h.nodes), free(h.edges.list), free(h.loose.list), free(h.strings.data);
  return finish(&o, length);
}

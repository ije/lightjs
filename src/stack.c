// The stacks of errors. A new error keeps a pair of a function and a bytecode
// pc for each frame. The table behind the bytecode (see Lgen_place) gives the
// places when something reads them.
#include "debug.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_REALMS 64

extern const char js_interp_start[], js_interp_end[];

struct pair {
  uintptr_t function, pc;  // descriptor
};

// The cell of ERROR_FRAME
struct stack {
  uint64_t count, text;  // the string of the last read, or 0
  struct pair pairs[];   // one more than COUNT if it is not the last frame
};

struct place {
  const char *name, *file;
  uint64_t line, column, flags;
};

enum { CONSTRUCTOR = 1, ASYNC = 2, TOP = 4, EVAL = 8 };

static _Thread_local uint64_t scratch[(sizeof(struct stack) + (STACK_LIMIT + 1) * sizeof(struct pair)) / 8];

static uint32_t varint(const unsigned char **p) {
  uint32_t value = 0;
  for (int shift = 0;; shift += 7) {
    value |= (uint32_t)(**p & 127) << shift;
    if (*(*p)++ < 128) return value;
  }
}

// Find the last entry before the pc. AT is the start of its instruction.
static int64_t position(const struct pair *pair, uintptr_t *at) {
  uintptr_t code = WORD(pair->function, FNDESC_CODE), end = WORD(pair->function, FNDESC_CODE_END);
  int64_t place = 0, position = -1;
  *at = 0;
  if (pair->pc <= code || pair->pc > end) return 0;
  const unsigned char *p = (unsigned char *)end, *limit = (unsigned char *)WORD(pair->function, FNDESC_CONSTS) - 24;
  while (p < limit) {
    code += varint(&p) * 2;
    // The end can have one zero byte.
    if (code >= pair->pc || p == limit) break;
    uint32_t delta = varint(&p);
    position += (int32_t)(delta >> 1 ^ -(delta & 1));
    // The rest of the last word is zero.
    if (!delta) break;
    place = position;
    *at = code;
  }
  return place;
}

static int calls_super(const struct pair *pair) {
  if (WORD(pair->function, FLAGS) & DEFAULT_CTOR) return 1;
  uintptr_t at;
  position(pair, &at);
  uint16_t op = at ? *(uint16_t *)at : 0;
  return op == OP_SuperNew || op == OP_SuperSpread || op == OP_SuperForward || op == OP_SuperCall;
}

static int in_interpreter(uintptr_t address) {
  return address - (uintptr_t)js_interp_start < (uintptr_t)js_interp_end - (uintptr_t)js_interp_start;
}

// Find the pcs of a frame. Machine code does not write its pc. Its return
// address is right below the frame. EXACT says that the pc is no old one.
static size_t frame_pcs(const struct walk *w, uintptr_t f, int exact, uintptr_t *out, size_t limit) {
  uintptr_t code = WORD(f, FNDESC_CODE), end = WORD(f, FNDESC_CODE_END);
  uintptr_t top = WORD(w->frame, FRAME_SP), pc = w->pc;
  size_t count = 0;
  if (top > w->frame || top < w->low || top & 7) return 0;
#ifndef __aarch64__
  // The record of an entry is right above its frame. Another frame is a function
  // that the object tier runs in place.
  uintptr_t h = w->handler;
  while (h >= w->low && h <= w->high - 64 && !(h & 7) && (h < w->frame || WORD(h, 8) != (uintptr_t)js_op_caught)) {
    if (WORD(h, 0) <= h) break;
    h = WORD(h, 0);
  }
  struct walk outer = *w;
  outer.frame = h - 80;
  if (outer.frame > w->frame && js_walk_valid(&outer)) {
    count = js_vm_locate(w->script, WORD(top, -8), WORD(WORD(outer.frame, FRAME_CONSTS), CODE_HDR_DESC), 8, out, limit);
    if (count) return count;
  }
#else
  // The interpreter runs a getter or a function with an array of arguments for
  // this frame. It keeps the end of the frame there, and maybe the pc.
  if (exact && in_interpreter(pc)) {
    top = WORD(top, 0);
    if (top > w->frame || top < w->low || top & 7) return 0;
    pc = WORD(w->frame, FRAME_BCP);
    exact = 0;
  }
#endif
  if (!exact) {
    uintptr_t p = top - 8;
#ifdef __aarch64__
    uintptr_t low = top - 640;
#else
    uintptr_t low = p;
#endif
    for (; p >= low && !count; p -= 8) {
      uintptr_t word = WORD(p, 0);
      if (in_interpreter(word)) break;
      count = js_vm_locate(w->script, word, f, top - p, out, limit);
    }
  }
  if (!count && pc - code > end - code) count = js_vm_locate(w->script, pc & ~(uintptr_t)1, f, -1, out, limit);
  return count ? count : js_fuse_locate(f, pc, out, limit);
}

// Copy the frames of all realms on the stack from SP to SCRATCH, innermost
// first. With UNTIL, start behind the last call of that function. Return the size of the record.
ENTRY size_t js_stack_capture(ljs_script *s, size_t limit, uintptr_t sp, uintptr_t until) {
  struct stack *stack = (struct stack *)scratch;
  struct {
    struct walk w;
    int exact;
  } walks[MAX_REALMS], *at;
  size_t count = 0, realms = 0;
  if (until && (intptr_t)WORD(until, FNDESC_FUSED) >= 4096) until = WORD(until, FNDESC_FUSED);
  for (ljs_script *r = ROOT(s); r && realms < MAX_REALMS; r = (ljs_script *)WORD(r, REALM_NEXT)) {
    if (WORD(r, INTERP_TOP) < sp) continue;
    js_walk(&walks[realms].w, r);
    walks[realms].exact = 0;
    if (js_walk_valid(&walks[realms].w)) realms++;
  }
  while (realms && count <= limit) {
    at = walks;
    for (size_t i = 1; i < realms; i++) if (walks[i].w.frame < at->w.frame) at = walks + i;
    uintptr_t f = WORD(WORD(at->w.frame, FRAME_CONSTS), CODE_HDR_DESC);
    struct pair *pairs = stack->pairs + count;
    size_t found = frame_pcs(&at->w, f, at->exact, (uintptr_t *)pairs, limit + 1 - count), super = 0;
    // Leave out the constructors of a class of errors.
    while (!count && super < found && WORD(pairs[super].function, FLAGS) & DERIVED && calls_super(pairs + super)) super++;
    // Array methods that run as JavaScript are native for the reader.
    for (size_t i = super; i < found; i++)
      if (!(WORD(pairs[i].function, FLAGS) >> HOSTED_SHIFT & 1)) stack->pairs[count++] = pairs[i];
    if (until) {
      size_t i = 0;
      while (i < count && pairs[i].function != until) i++;
      if (i++ < count) until = 0;
      else i = count;
      count -= i;
      memmove(pairs, pairs + i, count * sizeof *pairs);
    }
#ifdef __aarch64__
    at->exact = WORD(at->w.frame, FRAME_RETURN) != 0;
#endif
    js_walk_next(&at->w);
    if (!js_walk_valid(&at->w)) *at = walks[--realms];
  }
  if (count <= limit) stack->pairs[count] = (struct pair){0, 0};
  stack->count = count < limit ? count : limit;
  stack->text = 0;
  return sizeof *stack + (stack->count + 1) * sizeof(struct pair);
}

ENTRY void js_stack_copy(struct stack *out) {
  const struct stack *stack = (struct stack *)scratch;
  memcpy(out, stack, sizeof *stack + (stack->count + 1) * sizeof(struct pair));
}

static int constructs(const struct pair *caller) {
  uintptr_t at;
  position(caller, &at);
  uint16_t op = at ? *(uint16_t *)at : 0;
  return op == OP_New || op == OP_SpreadNew || calls_super(caller);
}

static void index_lines(struct source *source, const char *text) {
  uint32_t count = 1, i = 0;
  const char *end = text + source->info.length;
  for (const char *p = text; p < end; p++) count += *p == '\n' || (*p == '\r' && p[1] != '\n');
  source->lines = malloc(count * sizeof *source->lines);
  if (!source->lines) return;
  source->line_count = count;
  source->lines[i++] = 0;
  for (const char *p = text; p < end; p++)
    if (*p == '\n' || (*p == '\r' && p[1] != '\n')) source->lines[i++] = p + 1 - text;
  // The last line "//# sourceURL=..." names the source.
  while (i--) {
    const char *line = text + source->lines[i];
    if (strncmp(line, "//# sourceURL=", 14)) continue;
    source->url = strndup(line + 14, strcspn(line + 14, "\r\n"));
    break;
  }
}

static void find(ljs_script *s, const char *text, struct place *place) {
  struct debug *d = debug_of(s);
  struct source *source = d ? js_source_find(d, s, (uintptr_t)text) : NULL;
  if (!source) return;
  const char *base = (const char *)(source->base ? source->base : WORD(s, SOURCE_COPY));
  size_t offset = text - base;
  if (!source->lines) index_lines(source, base);
  if (source->url && *source->url) place->file = source->url;
  else if (*source->info.name) place->file = source->info.name;
  else if (source->base) place->flags |= EVAL;
  if (!source->lines) return;
  uint32_t low = 0, high = source->line_count;
  while (high - low > 1) {
    uint32_t middle = (low + high) / 2;
    if (source->lines[middle] <= offset) low = middle;
    else high = middle;
  }
  place->line = low + 1;
  place->column = 1;
  // Count UTF-16 units.
  for (const char *p = base + source->lines[low]; p < text; p++)
    place->column += (*p & 0xc0) != 0x80 ? 1 + ((*p & 0xf8) == 0xf0) : 0;
}

// The realm that owns a descriptor
static ljs_script *owner(ljs_script *s, uintptr_t f) {
  for (ljs_script *r = ROOT(s); r; r = (ljs_script *)WORD(r, REALM_NEXT))
    if (f - (uintptr_t)r < SCRIPT_BYTES) return r;
  return NULL;
}

// Resolve frame INDEX of the stack. Return 0 behind the last one.
ENTRY long js_stack_place(ljs_script *s, const struct stack *stack, size_t index, struct place *place) {
  if (index >= stack->count) return 0;
  const struct pair *pair = stack->pairs + index;
  uintptr_t f = pair->function, flags = WORD(f, FLAGS), start = WORD(f, FN_START), at;
  *place = (struct place){(const char *)WORD(f, FN_NAME), "<anonymous>", 0, 0, 0};
  uintptr_t caller = pair[1].function;
  if (flags >> FIELD_SHIFT & 1)
    place->name = caller && WORD(caller, FLAGS) & IS_CLASS ? "<instance_members_initializer>" : "<static_initializer>";
  else if (flags & IS_CLASS || (caller && constructs(pair + 1))) place->flags |= CONSTRUCTOR;
  if (flags & ASYNC_BODY) place->flags |= ASYNC;
  ljs_script *realm = owner(s, f);
  if (!realm) return 1;
  if (flags >> SCRIPT_SHIFT & 1) place->flags |= TOP;
  int64_t offset = position(pair, &at);
  find(realm, (start >= StrTag ? POINTER(start) : (char *)WORD(realm, SOURCE_COPY) + start) + offset, place);
  if ((place->flags & (TOP | EVAL)) == (TOP | EVAL)) place->name = "eval";
  return 1;
}

// Write the lines of all frames to OUT, or return their length for OUT = NULL.
ENTRY size_t js_stack_text(ljs_script *s, const struct stack *stack, char *out, size_t size) {
  struct place place;
  size_t length = 0;
  if (out) *out = 0;
  for (size_t i = 0; js_stack_place(s, stack, i, &place); i++) {
    int named = *place.name != 0, construct = place.flags & CONSTRUCTOR;
    length += snprintf(out ? out + length : NULL, out ? size - length : 0, "\n    at %s%s%s%s", construct ? "new " : "",
      named ? place.name : construct ? "<anonymous>" : "", named || construct ? " (" : "", place.file);
    if (place.line)
      length += snprintf(out ? out + length : NULL, out ? size - length : 0, ":%u:%u", (unsigned)place.line, (unsigned)place.column);
    if (named || construct) {
      if (out && length + 1 < size) out[length] = ')', out[length + 1] = 0;
      length++;
    }
  }
  return length;
}

// The stacks of errors. A new error keeps a pair of a function and a bytecode
// pc for each frame. The table behind the bytecode (see Lgen_place) gives the
// places when something reads them.
#include "debug.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_REALMS 64

extern const char js_interp_start[], js_interp_end[];

// The cell of ERROR_FRAME. The pair of a syntax error has the file in the heap
// plus 1 and the column plus the line << 32.
struct stack {
  uint64_t count, text;  // the string of the last read, or 0
  struct pair pairs[];   // one more than COUNT if it is not the last frame
};

struct place {
  const char *name, *file;
  uint64_t line, column, flags;
};

enum { CONSTRUCTOR = 1, ASYNC = 2, TOP = 4, EVAL = 8, SYNTAX = 16 };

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
  const unsigned char *p = (unsigned char *)end, *limit = (unsigned char *)WORD(pair->function, FNDESC_CONSTS) - CODE_HDR_SIZE;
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
  return address - (uintptr_t)PLACED(js_interp_start) < (uintptr_t)js_interp_end - (uintptr_t)js_interp_start;
}

// Find the pcs of a frame. Machine code does not write its pc. Its return
// address is right below the frame. MACHINE tells the two apart.
size_t js_frame_pairs(const struct walk *w, struct pair *pairs, size_t limit, int *machine) {
  uintptr_t f = WORD(WORD(w->frame, FRAME_CONSTS), CODE_HDR_DESC), *out = (uintptr_t *)pairs;
  int exact = w->exact;
  *machine = 1;
  uintptr_t code = WORD(f, FNDESC_CODE), end = WORD(f, FNDESC_CODE_END);
  uintptr_t top = WORD(w->frame, FRAME_SP), pc = w->pc;
  size_t count = 0;
  if (top > w->frame || top < w->low || top & 7) return 0;
#ifndef __aarch64__
  // The record of an entry is right above its frame. Another frame is a function
  // that the object tier runs in place.
  uintptr_t h = w->handler;
  while (h >= w->low && h <= w->high - 64 && !(h & 7) && (h < w->frame || WORD(h, 8) != (uintptr_t)PLACED(js_op_caught))) {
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
  if (count) return count;
  *machine = 0;
  return js_fuse_locate(f, pc, out, limit);
}

// Copy the frames of all realms on the stack from SP to SCRATCH, innermost
// first. With UNTIL, start behind the last call of that function. Return the size of the record.
ENTRY size_t js_stack_capture(ljs_script *s, size_t limit, uintptr_t sp, uintptr_t until) {
  struct stack *stack = (struct stack *)scratch;
  struct walk walks[MAX_REALMS], *at;
  size_t count = 0, realms = 0;
  if (until && (intptr_t)WORD(until, FNDESC_FUSED) >= 4096) until = WORD(until, FNDESC_FUSED);
  for (ljs_script *r = ROOT(s); r && realms < MAX_REALMS; r = (ljs_script *)WORD(r, REALM_NEXT)) {
    if (WORD(r, INTERP_TOP) < sp) continue;
    js_walk(walks + realms, r);
    if (js_walk_valid(walks + realms)) realms++;
  }
  while (realms && count <= limit) {
    at = walks;
    for (size_t i = 1; i < realms; i++) if (walks[i].frame < at->frame) at = walks + i;
    int machine;
    struct pair *pairs = stack->pairs + count;
    size_t found = js_frame_pairs(at, pairs, limit + 1 - count, &machine), super = 0;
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
    js_walk_next(at);
    if (!js_walk_valid(at)) *at = walks[--realms];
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

// Count the UTF-16 units of WTF-8: one for each character, two for those of four bytes.
static uint32_t count_units(const char *p, const char *end) {
  const uint64_t ones = 0x0101010101010101;
  uint32_t count = 0;
  for (; end - p >= 8; p += 8) {
    uint64_t w;
    memcpy(&w, p, 8);
    uint64_t rest = w >> 7 & ~(w >> 6) & ones, pairs = w >> 7 & w >> 6 & w >> 5 & w >> 4 & ones;
    count += (uint32_t)(((ones ^ rest) + pairs) * ones >> 56);
  }
  for (; p < end; p++) count += (*p & 0xc0) != 0x80 ? 1 + ((*p & 0xf8) == 0xf0) : 0;
  return count;
}

static int is_ascii(const char *p, const char *end) {
  uint64_t all = 0, w;
  for (; end - p >= 8; p += 8) memcpy(&w, p, 8), all |= w;
  for (; p < end; p++) all |= (uint64_t)*p << 56;
  return !(all & 0x8080808080808080);
}

// The start of the next line, or NULL. RETURNS says that the text has a carriage return.
static const char *next_line(const char *p, const char *end, int returns) {
  if (!returns) return (p = memchr(p, '\n', end - p)) ? p + 1 : NULL;
  for (; p < end; p++) if (*p == '\n' || (*p == '\r' && p[1] != '\n')) return p + 1;
  return NULL;
}

#define UNIT_STEP 4096

static const char *text_of(const struct source *source) {
  return source->info.text ? source->info.text : (const char *)(source->base ? source->base : WORD(source->info.realm, SOURCE_COPY));
}

// The offsets where the LINE_COUNT lines of a source start, or NULL without memory.
const uint32_t *js_source_lines(struct source *source) {
  if (source->lines) return source->lines;
  const char *text = text_of(source), *end = text + source->info.length;
  int returns = memchr(text, '\r', end - text) != NULL;
  uint32_t count = 1, i = 0;
  for (const char *p = text; (p = next_line(p, end, returns)); ) count++;
  size_t blocks = is_ascii(text, end) ? 0 : source->info.length / UNIT_STEP + 1;
  uint32_t *lines = malloc((count + blocks) * sizeof *lines);
  if (!lines) return NULL;
  lines[i++] = 0;
  for (const char *p = text; (p = next_line(p, end, returns)); ) lines[i++] = p - text;
  if (blocks) source->units = lines + count;
  for (size_t block = 0, units = 0; block < blocks; block++) {
    const char *p = text + block * UNIT_STEP;
    source->units[block] = units;
    if (block + 1 < blocks) units += count_units(p, p + UNIT_STEP);
  }
  // The last line "//# sourceURL=..." names the source.
  while (i--) {
    const char *line = text + lines[i];
    if (strncmp(line, "//# sourceURL=", 14)) continue;
    source->url = strndup(line + 14, strcspn(line + 14, "\r\n"));
    break;
  }
  source->line_count = count;
  return source->lines = lines;
}

// Find a place in a source. Lines and columns start at 1, and columns count bytes.
// Return 0 without memory.
uint32_t js_source_line(struct source *source, size_t offset, uint32_t *column) {
  const uint32_t *lines = js_source_lines(source);
  *column = 0;
  if (!lines) return 0;
  uint32_t low = 0, high = source->line_count;
  while (high - low > 1) {
    uint32_t middle = (low + high) / 2;
    if (lines[middle] <= offset) low = middle;
    else high = middle;
  }
  *column = offset - lines[low] + 1;
  return low + 1;
}

// The UTF-16 units before OFFSET in a source with lines.
static uint32_t units_before(const struct source *source, size_t offset) {
  if (!source->units) return offset;
  const char *block = text_of(source) + offset / UNIT_STEP * UNIT_STEP;
  return source->units[offset / UNIT_STEP] + count_units(block, block + offset % UNIT_STEP);
}

static void find(ljs_script *s, const char *text, struct place *place) {
  struct debug *d = debug_of(s);
  struct source *source = d ? js_source_find(d, s, (uintptr_t)text) : NULL;
  if (!source) return;
  size_t offset = (uintptr_t)text - (source->base ? source->base : WORD(s, SOURCE_COPY));
  uint32_t column, line = js_source_line(source, offset, &column);
  // Strings of a script can have lines like a sourceURL comment, so the name of the host comes first.
  if (*source->info.name) place->file = source->info.name;
  else if (source->url && *source->url) place->file = source->url;
  else if (source->base) place->flags |= EVAL;
  if (!line) return;
  place->line = line;
  place->column = units_before(source, offset) - units_before(source, offset + 1 - column) + 1;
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
  if (pair->function & 1) {
    *place = (struct place){ENGINE_TEXT(empty), (char *)pair->function - 1, pair->pc >> 32, (uint32_t)pair->pc, TOP | SYNTAX};
    return 1;
  }
  uintptr_t f = pair->function, flags = WORD(f, FLAGS), start = WORD(f, FN_START), at;
  *place = (struct place){(const char *)WORD(f, FN_NAME), "<anonymous>", 0, 0, 0};
  uintptr_t caller = pair[1].function;
  if (flags >> FIELD_SHIFT & 1)
    place->name = caller && WORD(caller, FLAGS) & IS_CLASS ? ENGINE_TEXT(field_initializer) : ENGINE_TEXT(static_initializer);
  else if (flags & IS_CLASS || (caller && constructs(pair + 1))) place->flags |= CONSTRUCTOR;
  if (flags & ASYNC_BODY) place->flags |= ASYNC;
  ljs_script *realm = owner(s, f);
  if (!realm) return 1;
  if (flags >> SCRIPT_SHIFT & 1) place->flags |= TOP;
  int64_t offset = position(pair, &at);
  find(realm, (start >= StrTag ? POINTER(start) : (char *)WORD(realm, SOURCE_COPY) + start) + offset, place);
  if ((place->flags & (TOP | EVAL)) == (TOP | EVAL)) place->name = ENGINE_TEXT(eval);
  return 1;
}

// Find the place of the last syntax error. Return 0 without one.
ENTRY long js_stack_syntax(ljs_script *s, struct place *place) {
  *place = (struct place){"", "<anonymous>", 0, 0, 0};
  if (!WORD(s, SYNTAX_TEXT)) return 0;
  const char *text = (char *)WORD(s, SYNTAX_TEXT), *at = text + WORD(s, SYNTAX_AT);
  find(s, at, place);
  if (!place->line) {
    // The first script has not started.
    uintptr_t host = WORD(s, MODULE_HOST);
    if (host && text != *(char **)(host + HOST_PRELUDE)) place->file = (*(const ljs_module **)host)->name;
    place->line = 1;
    for (const char *p = text; p < at; p++)
      if (*p == '\n' || (*p == '\r' && p[1] != '\n')) place->line++, text = p + 1;
    place->column = count_units(text, at) + 1;
  }
  place->column |= place->line << 32;
  return place->line != 0;
}

static _Thread_local char kept[1024], compile_error[2048];

ENTRY char *js_stack_keep(ljs_script *s, const char *text, size_t size) {
  (void)s;
  return memcpy(kept, text, size < sizeof kept ? size : sizeof kept);
}

// Describe an error of the first script for ljs_compile_error.
ENTRY void js_stack_report(ljs_script *s, const char *message) {
  struct place place;
  int size = snprintf(compile_error, sizeof compile_error, "SyntaxError: %s", message);
  if (js_stack_syntax(s, &place) && (size_t)size < sizeof compile_error)
    snprintf(compile_error + size, sizeof compile_error - size, "\n    at %s:%u:%u", place.file, (unsigned)(place.column >> 32), (unsigned)place.column);
}

const char *ljs_compile_error(void) {
  return compile_error;
}

// Return the length of the lines of all frames for OUT = NULL. The next call then writes
// them to OUT.
ENTRY size_t js_stack_text(ljs_script *s, const struct stack *stack, char *out, size_t size) {
  static _Thread_local struct place places[STACK_LIMIT];
  size_t length = 0;
  if (out) *out = 0;
  for (size_t i = 0; i < stack->count; i++) {
    if (!out) js_stack_place(s, stack, i, places + i);
    struct place place = places[i];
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

// The expression of a message such as "a.b is not a function", printed as V8
// does: without white space, calls as (...) and most literals as
// (intermediate value).

struct printer {
  char *at, *end;
};

static void print(struct printer *out, const char *text, size_t size) {
  if (size > (size_t)(out->end - out->at)) size = out->end - out->at;
  memcpy(out->at, text, size);
  out->at += size;
}

static int is_word(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '$' || c == '#' || c == '\\' || c < 0;
}

static int is_space(char c) {
  return c == ' ' || (c >= '\t' && c <= '\r');
}

static const char *skip(const char *p) {
  for (;; p++) {
    if (*p == '/' && p[1] == '*') {
      p = strstr(p + 2, "*/");
      if (!p) return "";
      p++;
    } else if (*p == '/' && p[1] == '/') {
      p += strcspn(p, "\n");
      if (!*p) return p;
    } else if (!is_space(*p)) return p;
  }
}

static const char *skip_back(const char *start, const char *p) {
  for (;;) {
    while (p > start && is_space(p[-1])) p--;
    if (p - start < 4 || p[-1] != '/' || p[-2] != '*') return p;
    for (p -= 3; p > start && (p[-1] != '/' || *p != '*'); p--);
    if (p > start) p--;
  }
}

static int is_name(const char *p, const char *end, const char *names) {
  size_t size = end - p;
  for (; *names; names += strcspn(names, " "), names += *names == ' ')
    if (strcspn(names, " ") == size && !memcmp(p, names, size)) return 1;
  return 0;
}

// Find the end of a string or a bracket. Return NULL without one.
static const char *close(const char *p) {
  char open = *p++;
  if (open == '"' || open == '\'' || open == '`') {
    for (; *p != open; p++) if (!*p || (*p == '\\' && !*++p)) return NULL;
    return p + 1;
  }
  char end = open == '(' ? ')' : open == '[' ? ']' : '}';
  while ((p = skip(p)) && *p != end) {
    if (!*p) return NULL;
    if (strchr("\"'`([{", *p)) p = close(p);
    else p++;
    if (!p) return NULL;
  }
  return p ? p + 1 : NULL;
}

// The same from the character before END to the start.
static const char *open(const char *start, const char *end) {
  char last = *--end;
  if (last == '"' || last == '\'' || last == '`') {
    while (end-- > start) {
      const char *q = end;
      while (q > start && q[-1] == '\\') q--;
      if (*end == last && !((end - q) & 1)) return end;
    }
    return NULL;
  }
  char first = last == ')' ? '(' : last == ']' ? '[' : '{';
  while ((end = skip_back(start, end)) > start) {
    if (end[-1] == first) return end - 1;
    if (strchr("\"'`)]}", end[-1])) {
      end = open(start, end);
      if (!end) return NULL;
    } else end--;
  }
  return NULL;
}

#define KEYWORDS "return typeof void delete in instanceof case throw yield await else do of"

// Print the member expression at P, up to a call at LAST or without calls
// after new. Return its end, or NULL if it is something else.
static const char *member(struct printer *out, const char *p, const char *last, int construct) {
  static const char other[] = "(intermediate value)";
  const char *q = p;
  if (*p == '(') {
    q = close(p);
    if (!q) return NULL;
    struct printer inner = *out;
    const char *end = member(&inner, skip(p + 1), NULL, 0);
    if (end && *(end = skip(end)) == ')' && end + 1 == q) *out = inner;
    else print(out, other, sizeof other - 1);
  } else if (*p == '"' || *p == '\'' || *p == '`') {
    q = close(p);
    if (!q) return NULL;
    print(out, "\"", 1);
    print(out, p + 1, q - p - 2);
    print(out, "\"", 1);
  } else if (*p == '[' || *p == '/') {
    if (*p == '[') q = close(p);
    else {
      for (q = p + 1; *q != '/'; q++) if (!*q || *q == '\n' || (*q == '\\' && !*++q)) return NULL;
      for (q++; is_word(*q); q++);
    }
    if (!q) return NULL;
    for (const char *c = p; c < q; c++) if (!is_space(*c)) print(out, c, 1);
  } else {
    while (is_word(*q) || (*q == '.' && *p >= '0' && *p <= '9')) q++;
    if (q == p || is_name(p, q, KEYWORDS " function class async import")) return NULL;
    if (is_name(p, q, "new")) {
      struct printer callee = *out;
      q = member(&callee, skip(q), last, 1);
      if (!q) return NULL;
      const char *arguments = skip(q);
      if (*arguments == '(' && arguments != last) q = close(arguments);
      if (!q) return NULL;
      print(out, other, sizeof other - 1);
    } else if (is_name(p, q, "super")) print(out, other, sizeof other - 1);
    else print(out, p, q - p);
  }
  for (;;) {
    p = skip(q);
    if (p == last) return q;
    int optional = *p == '?' && p[1] == '.' && !(p[2] >= '0' && p[2] <= '9');
    const char *name = skip(p + (optional ? 2 : *p == '.'));
    if (name == last) return q;
    if (*name == '(' || *name == '`') {
      if (construct) return q;
      if (optional) print(out, "?.", 2);
      q = close(name);
      if (!q) return NULL;
      print(out, "(...)", 5);
    } else if (*name == '[') {
      const char *key = skip(name + 1);
      q = close(name);
      if (!q) return NULL;
      struct printer inner = *out;
      const char *end = strchr("\"'`", *key) ? close(key) : NULL;
      if (end && skip(end) + 1 == q) {
        print(out, optional ? "?." : ".", 1 + optional);
        print(out, key + 1, end - key - 2);
        continue;
      }
      print(&inner, optional ? "?.[" : "[", optional ? 3 : 1);
      end = member(&inner, key, NULL, 0);
      if (end && skip(end) + 1 == q) *out = inner;
      else {
        print(out, optional ? "?.[" : "[", optional ? 3 : 1);
        print(out, other, sizeof other - 1);
      }
      print(out, "]", 1);
    } else if (optional || *p == '.') {
      for (q = name; is_word(*q); q++);
      if (q == name) return NULL;
      print(out, optional ? "?." : ".", 1 + optional);
      print(out, name, q - name);
    } else return q;
  }
}

// Write the expression that gave the wrong value of the instruction that runs
// now: the callee, the iterable for WHAT = 1, or the name of a variable for 2.
// Return its size, or 0 if it is not known.
ENTRY size_t js_stack_subject(ljs_script *s, uintptr_t sp, char *out, size_t size, long what) {
  js_stack_capture(s, 1, sp, 0);
  const struct stack *stack = (struct stack *)scratch;
  struct debug *d = debug_of(s);
  if (!stack->count) return 0;
  uintptr_t f = stack->pairs[0].function, at;
  uint64_t start = WORD(f, FN_START);
  ljs_script *realm = owner(s, f);
  int64_t offset = position(stack->pairs, &at);
  if (!realm || !at || WORD(f, FLAGS) >> HOSTED_SHIFT & 1) return 0;
  const char *text = (start >= StrTag ? POINTER(start) : (char *)WORD(realm, SOURCE_COPY) + start), *p = text + offset, *last = NULL;
  struct source *source = d ? js_source_find(d, realm, (uintptr_t)p) : NULL;
  if (!source) return 0;
  text = (const char *)(source->base ? source->base : WORD(realm, SOURCE_COPY));
  struct printer printer = {out, out + size};
  const char *word = p;
  while (is_word(*word)) word++;
  if (what == 2) {
    // The operator of an assignment
    if (word == p) for (p = word = skip_back(text, p); p > text && is_word(p[-1]); p--);
    if (word == p || is_name(p, word, "let const class")) return 0;
    print(&printer, p, word - p);
    return printer.at - out;
  }
  int iterable = what;
  // A pattern and an array have the same start.
  if (iterable && *p == '[') return 0;
  if (!iterable && is_name(p, word, "new")) return member(&printer, skip(word), NULL, 1) ? printer.at - out : 0;
  // The place is that of the last name or the open parenthesis. Go back to the first name.
  int back = !iterable || word > p;
  if (!iterable) {
    last = skip(word);
    if (word > p) p = word;
    for (; *last == ')'; last = skip(last)) p = ++last;
    if (last[0] == '?' && last[1] == '.') last = skip(last + 2);
    if (*last != '(' && *last != '`') return 0;
    const char *optional = skip_back(text, p);
    if (optional - text > 2 && optional[-1] == '.' && optional[-2] == '?') p = optional - 2;
  } else if (word > p) p = word;
  while (back) {
    p = skip_back(text, p);
    if (p == text) return 0;
    if (strchr(")]\"'`", p[-1])) {
      char bracket = p[-1];
      p = open(text, p);
      if (!p) return 0;
      if (bracket == ')' || bracket == ']') {
        const char *before = skip_back(text, p), *name = before;
        while (name > text && is_word(name[-1])) name--;
        if (before > text && (name < before ? !is_name(name, before, KEYWORDS) : strchr(")]\"'`", before[-1]) != NULL)) {
          p = before;
          continue;
        }
        if (before - text > 1 && before[-1] == '.' && before[-2] == '?') {
          p = before - 2;
          continue;
        }
      }
    } else {
      const char *end = p;
      while (p > text && is_word(p[-1])) p--;
      if (p == end) return 0;
    }
    const char *before = skip_back(text, p);
    if (before == text || before[-1] != '.' || (before - text > 2 && before[-2] == '.')) break;
    p = before - 1;
    if (p > text && p[-1] == '?') p--;
  }
  // new a.b().c
  const char *before = skip_back(text, p), *name = before;
  while (name > text && is_word(name[-1])) name--;
  if (is_name(name, before, "new")) p = name;
  p = member(&printer, p, last, 0);
  if (!p) return 0;
  if (iterable) {
    if (!strchr(")],;}", *skip(p))) return 0;
    if (p[-1] == ')' && printer.at - out > 5 && !memcmp(printer.at - 5, "(...)", 5)) {
      printer.at -= 5;
      print(&printer, " is not a function or its return value", 38);
    }
  }
  return printer.at - out;
}

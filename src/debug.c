// The debugger. Code of a realm in debug mode has OP_Debug before each
// statement. Machine code leaves there while DEBUG_ARMED is set, so all stops
// are in the interpreter. A stop suspends the entry like a host call.
#include "debug.h"
#include <stdlib.h>
#include <string.h>

enum { FRESH = 1, REQUEST = 2, STEP = 4 };     // struct debug, active
enum { SITE_BREAK = 1, SITE_STATEMENT = 2 };   // struct debug, flags

struct with { struct names *names; uint32_t slot, hops; };  // the names around it

struct site {
  struct scope *scope;
  uint32_t source, position;
  struct with *withs;
  size_t with_count;
  struct names *names;  // the locals of the function here, see site_names
};

// A variable in a register
struct local { char *text; uint32_t hash, slot, kind; };

// What a direct eval sees of a scope, with the layout of NAMES_*. The records
// of ljs_frame_eval refer to it, and the code of nested evals keeps it.
struct names {
  struct names *parent;
  uint32_t count, up, mask, capacity;
  struct { char *text; uint32_t slot; uint16_t kind, where; } list[];
};

struct object { uint32_t hops, slot; };

struct scope {
  struct scope *next, *parent;
  const void *key, *own;    // this scope and that of the caller's variables, in the arena
  const void *function;
  struct names *names;      // or NULL without any
  struct local *locals;
  uint32_t local_count;
  uint32_t up;              // context hops to the function of the parent
  uint32_t hops;            // to the context of its own function
  uint32_t strict, target_hops, target_slot, flags;
  uint64_t declarations;
  uint32_t object_count;
  struct object objects[];  // the eval objects of the enclosing functions
};

struct point {
  char *name;
  uint32_t line, column;
};

static _Thread_local int debugging;

extern const unsigned char js_op_length[] __attribute__((visibility("hidden")));

void ljs_set_debug(int on) {
  debugging = on;
}

int js_debug_begin(ljs_script *s, ljs_script *owner) {
  if (owner) {
    WORD(s, DEBUG_STATE) = WORD(owner, DEBUG_STATE);
    return 1;
  }
  struct debug *d = calloc(1, sizeof *d);
  WORD(s, DEBUG_ROOT) = (uintptr_t)d;
  if (d && debugging) WORD(s, DEBUG_STATE) = (uintptr_t)d;
  return d != NULL;
}

// Set DEBUG_ARMED if anything can stop the script now.
static void arm(ljs_script *s, struct debug *d) {
  js_host_arm(s, &d->active, REQUEST | STEP, d->point_count || d->throws || d->statements);
}

static void *grow(void *list, size_t count, size_t *capacity, size_t size) {
  if (count < *capacity) return list;
  size_t next = *capacity ? *capacity * 2 : 16;
  list = realloc(list, next * size);
  if (list) *capacity = next;
  return list;
}

static void release(struct source *source) {
  free(source->url);
  free((void *)source->info.name);
  free((void *)source->info.text);
  free(source->lines);
}

// The last text that is_dead looked up, and the tag of its block.
struct last { const unsigned char *text, *tag; };

// Say if the text of a source is in the pool, where the collector can free it.
static int in_pool(const struct source *source) {
  uintptr_t s = (uintptr_t)source->info.realm, start = WORD(s, POOL_START);
  return source->base && !source->info.text && source->base >= start && source->base < WORD(s, POOL_FRESH);
}

// Say if the collector freed the text of a source in a pool. LAST has a lower text.
static int is_dead(const struct source *source, struct last *last) {
  uintptr_t s = (uintptr_t)source->info.realm, start = WORD(s, POOL_START), sweep = WORD(s, POOL_SWEEP);
  // The text can be inside of an allocation. Only its first word has a tag.
  // Free space has none, so stop at the last text.
  const unsigned char *first = (unsigned char *)WORD(s, POOL_MARK), *text = first + (source->base - start) / 8, *tag = text;
  const unsigned char *stop = last->text >= first && last->text <= text ? last->text : first;
  uint64_t tags;
  while (tag - stop >= 8 && !*tag && (memcpy(&tags, tag - 8, 8), !tags)) tag -= 8;
  while (tag > stop && !*tag) tag--;
  if (tag == last->text) tag = last->tag;
  *last = (struct last){text, tag};
  size_t size = *tag & 127;
  if (size == 127) size = HALF(start + (tag - first) * 8, 0);
  return (size_t)(text - tag) >= size || (sweep && (uintptr_t)tag >= sweep && !(*tag & 128));
}

static int by_address(const void *a, const void *b) {
  uintptr_t x = (*(struct source *const *)a)->base, y = (*(struct source *const *)b)->base;
  return (x > y) - (x < y);
}

// Look up the texts in the order of their addresses. Together the searches then
// read each tag at most once.
static void forget_dead(struct debug *d) {
  size_t count = 0;
  struct last last = {0};
  struct source **texts = malloc(d->source_count * sizeof *texts);
  if (!texts) return;
  for (size_t i = 0; i < d->source_count; i++) if (in_pool(d->sources + i)) texts[count++] = d->sources + i;
  qsort(texts, count, sizeof *texts, by_address);
  for (size_t i = 0; i < count; i++) if (is_dead(texts[i], &last)) {
    release(texts[i]);
    texts[i]->info.name = NULL;
  }
  free(texts);
  count = 0;
  for (size_t i = 0; i < d->source_count; i++) if (d->sources[i].info.name) d->sources[count++] = d->sources[i];
  d->source_count = count;
}

// The realm goes away. Debug code keeps the ids of its sources.
void js_debug_forget(ljs_script *s) {
  struct debug *d = debug_of(s);
  size_t count = 0;
  if (!d) return;
  for (size_t i = 0; i < d->source_count; i++) {
    struct source *source = d->sources + i;
    if (source->info.realm != s) d->sources[count++] = *source;
    else if (source->info.text) {
      source->info.realm = NULL;
      d->sources[count++] = *source;
    } else release(source);
  }
  d->source_count = count;
}

void js_debug_free(ljs_script *s) {
  struct debug *d = debug_of(s);
  if (!d) return;
  for (size_t i = 0; i < d->source_count; i++) release(d->sources + i);
  for (size_t i = 0; i < d->site_count; i++) free(d->sites[i].withs), free(d->sites[i].names);
  for (size_t i = 0; i < d->point_count; i++) free(d->points[i].name);
  for (struct scope *c = d->scopes, *next; c; c = next) {
    next = c->next;
    for (uint32_t i = 0; c->names && i < c->names->count; i++) free(c->names->list[i].text);
    for (uint32_t i = 0; i < c->local_count; i++) free(c->locals[i].text);
    free(c->names), free(c->locals), free(c);
  }
  free(d->flags), free(d->sources), free(d->sites), free(d->points);
  free(d->list), free(d->frames), free(d->variables), free(d);
}

// The compiler starts with the text at SOURCE. Errors, profiles and the debugger
// find the places of functions in it. Texts of eval have an empty name.
ENTRY void js_debug_source(ljs_script *s) {
  struct debug *d = debug_of(s);
  uintptr_t site = WORD(s, EVAL_SITE), module = WORD(s, MODULE_CURRENT), host = WORD(s, MODULE_HOST);
  uintptr_t debug = WORD(s, DEBUG_STATE);
  const char *text = (const char *)WORD(s, SOURCE), *name = "";
  WORD(s, PARSE_WITH) = 0;
  if (!d || !*text) return;
  if (site) {
    // A lazy function is part of a known text.
    if ((intptr_t)WORD(site, -16) == -5) return;
    if ((intptr_t)WORD(site, -16) == -3 && d->name) name = d->name;
  } else if (module) name = ((const ljs_module *)WORD(module, 8))->name;
  else if (host && text != *(const char **)(host + HOST_PRELUDE)) name = (*(const ljs_module **)host)->name;
  // Look for dead texts once after each collection, before new ones take their addresses.
  size_t collections = 0;
  for (ljs_script *r = ROOT(s); r; r = (ljs_script *)WORD(r, REALM_NEXT)) collections += WORD(r, GC_COUNT);
  if (collections != d->collections && !debug) forget_dead(d);
  d->collections = collections;
  struct source *list = grow(d->sources, d->source_count, &d->source_capacity, sizeof *list);
  char *copy = strdup(name), *whole = debug ? strdup(text) : NULL;
  if (list) d->sources = list;
  if (!list || !copy || (debug && !whole)) {
    free(copy), free(whole);
    return;
  }
  int main = (uintptr_t)text - (uintptr_t)s >= SCRIPT_BYTES;
  list[d->source_count++] = (struct source){{copy, whole, strlen(text), s}, main ? 0 : (uintptr_t)text, NULL, NULL, 0, NULL};
  if (debug) __atomic_or_fetch(&d->active, FRESH, __ATOMIC_RELAXED);
}

// The source with the text of a function, newest first.
struct source *js_source_find(struct debug *d, ljs_script *s, uintptr_t text) {
  for (size_t i = d->source_count; i--; ) {
    struct source *source = d->sources + i;
    if (source->info.realm != s) continue;  // S can be a freed realm of a profile
    if (text - (source->base ? source->base : WORD(s, SOURCE_COPY)) <= source->info.length) return source;
  }
  return NULL;
}

// Say if two functions of a realm have the same place in a script and its name.
ENTRY size_t js_source_same(ljs_script *s, uintptr_t text, uintptr_t other) {
  struct debug *d = debug_of(s);
  struct source *a = d ? js_source_find(d, s, text) : NULL, *b = a ? js_source_find(d, s, other) : NULL;
  return b && text - a->base == other - b->base && !strcmp(a->info.name, b->info.name);
}

// See Lgen_depth_fn. The target of eval declarations is not around the scopes
// outside it, but those have no sites.
static uint32_t depth(uintptr_t from, uintptr_t to) {
  uint32_t hops = 0;
  while (from) {
    hops += HALF(from, FUNC_NITER) != 0;
    if (from == to) return hops;
    hops += WORD(from, FUNC_NCONTEXT) != 0;
    from = WORD(from, FUNC_OUTER) & ~(uintptr_t)OUTER_ALL;
  }
  return 0;
}

// The innermost scope from C outwards that has names. HOPS leads there.
static struct scope *named(struct scope *c, uint32_t *hops) {
  *hops = 0;
  for (; c && !c->names; c = c->parent) *hops += c->up;
  if (c) *hops += c->hops;
  return c;
}

// Does eval need variable V? The same choice as if_eval_hidden.
static int visible(ljs_script *s, uintptr_t key, uintptr_t v) {
  uint32_t where = HALF(v, VAR_WHERE);
  if (where == WHERE_REGISTER || where == WHERE_EVAL || HALF(v, VAR_KIND) == VAR_SHADOW) return 0;
  return where != WHERE_GLOBAL || WORD(key, SCOPE_KIND) != SCOPE_SCRIPT || WORD(s, MODULE_CURRENT);
}

static size_t names_size(uint32_t count, uint32_t slots) {
  return sizeof(struct names) + count * sizeof *((struct names *)0)->list + slots * sizeof(uint32_t);
}

// Copy the names that the record of the running eval has for a scope.
static struct names *copy_names(const struct names *from) {
  size_t size = names_size(from->count, from->mask + 1);
  struct names *names = malloc(size);
  if (!names) return NULL;
  memcpy(names, from, size);
  for (names->count = 0; names->count < from->count; names->count++)
    if (!(names->list[names->count].text = strdup(from->list[names->count].text))) break;
  return names;
}

static struct names *new_names(uint32_t count) {
  uint32_t slots = 4;
  while (slots < count * 2) slots *= 2;
  struct names *names = calloc(1, names_size(count, slots));
  if (names) names->mask = slots - 1;
  return names;
}

static void add_name(struct names *names, uint32_t capacity, char *text, uint32_t hash, uint32_t slot, uint32_t kind, uint32_t where) {
  uint32_t *index = (uint32_t *)(names->list + capacity);
  uint32_t at = (hash * 0x9e3779b1ull >> 20) & names->mask, i = names->count++;
  while (index[at]) at = (at + 1) & names->mask;
  index[at] = i + 1;
  names->list[i].text = text;
  names->list[i].slot = slot;
  names->list[i].kind = kind;
  names->list[i].where = where;
}

// Write down the variables that the scope at KEY keeps in registers.
static void list_locals(struct scope *c, uintptr_t key) {
  uint32_t count = 0;
  for (uintptr_t v = WORD(key, SCOPE_VARS); v; v = WORD(v, VAR_NEXT)) count += HALF(v, VAR_WHERE) == WHERE_REGISTER;
  if (!count || !(c->locals = malloc(count * sizeof *c->locals))) return;
  for (uintptr_t v = WORD(key, SCOPE_VARS); v; v = WORD(v, VAR_NEXT)) {
    uint32_t kind = HALF(v, VAR_KIND);
    if (HALF(v, VAR_WHERE) != WHERE_REGISTER || kind == VAR_SHADOW) continue;
    if (kind == VAR_ARGUMENTS && !(WORD(WORD(v, VAR_FN), FUNC_FLAGS) & FUNC_FLAG_ARGUMENTS)) continue;
    uintptr_t name = WORD(v, VAR_NAME);
    char *text = strdup((char *)WORD(name, NAME_KEY));
    if (!text) break;
    // The code of the debugger is a scope of its own, so all are plain variables of it.
    if (kind != TOK_CONST && kind != VAR_SELF && kind != VAR_PRIVATE) kind = TOK_LET;
    c->locals[c->local_count++] = (struct local){text, HALF(name, NAME_HASH), WORD(v, VAR_SLOT), kind};
  }
}

// See Lgen_scope_list. Return NULL if there are no names or no memory.
static struct names *list_names(ljs_script *s, uintptr_t key) {
  uint32_t count = 0;
  for (uintptr_t v = WORD(key, SCOPE_VARS); v; v = WORD(v, VAR_NEXT)) count += visible(s, key, v);
  struct names *names = count ? new_names(count) : NULL;
  if (!names) return NULL;
  size_t scope_kind = WORD(key, SCOPE_KIND);
  for (uintptr_t v = WORD(key, SCOPE_VARS); v; v = WORD(v, VAR_NEXT)) {
    if (!visible(s, key, v)) continue;
    uint32_t where = HALF(v, VAR_WHERE), kind = HALF(v, VAR_KIND);
    uintptr_t home = WORD(v, VAR_FN), name = WORD(v, VAR_NAME);
    size_t slot = WORD(v, VAR_SLOT);
    if (where == WHERE_CONTEXT) slot += WORD(home, FUNC_ARG_PREFIX);
    else if (where != WHERE_ITER) slot >>= 3;
    if (scope_kind == SCOPE_BLOCK) {
      if (kind == TOK_FUNCTION) kind = TOK_LET;
    } else if (scope_kind == SCOPE_PARAMS) {
      if (kind != VAR_SELF) kind = TOK_LET;
    } else if (WORD(home, FUNC_DEFAULTS) && (!kind || kind == VAR_PARAM || kind == VAR_ARGUMENTS)) kind = VAR_OUTER;
    char *text = strdup((char *)WORD(name, NAME_KEY));
    if (!text) break;
    add_name(names, count, text, HALF(name, NAME_HASH), slot, kind, where);
  }
  return names;
}

// Write down the variables of the scope at KEY in the arena. The layout of
// all contexts is final during code generation.
static struct scope *scope_at(ljs_script *s, struct debug *d, uintptr_t key) {
  if (!key || WORD(key, SCOPE_CALLEE)) return (struct scope *)(key ? WORD(key, SCOPE_CALLEE) : 0);
  uintptr_t f = WORD(key, SCOPE_FN), parent = WORD(key, SCOPE_PARENT);
  struct scope *up = scope_at(s, d, parent);
  if (parent && !up) return NULL;
  uint32_t count = 0;
  for (uintptr_t p = f; p; p = WORD(p, FUNC_PARENT)) count += (WORD(p, FUNC_FLAGS) & FUNC_FLAG_EVAL_CALL) != 0;
  struct scope *c = calloc(1, sizeof *c + count * sizeof *c->objects);
  if (!c) return NULL;
  size_t flags = WORD(f, FUNC_FLAGS), outer;
  c->next = d->scopes;
  d->scopes = c;
  c->parent = up;
  c->key = (void *)key;
  c->function = (void *)f;
  list_locals(c, key);
  c->hops = HALF(f, FUNC_NITER) != 0;
  if (parent && WORD(parent, SCOPE_FN) != f)
    c->up = depth(f, WORD(parent, SCOPE_FN)) - (HALF(WORD(parent, SCOPE_FN), FUNC_NITER) != 0);
  c->strict = flags & FUNC_FLAG_STRICT;
  if (!c->strict) c->own = (void *)(flags & FUNC_FLAG_SCRIPT ? WORD(s, EVAL_VARS) : WORD(f, FUNC_SCOPE));
  c->declarations = -1;
  uintptr_t target = flags & FUNC_FLAG_EVAL_CALL ? f : WORD(s, EVAL_TARGET);
  if (!c->strict && target) c->declarations = (uint64_t)depth(f, target) << 32 | WORD(target, FUNC_EVAL_SLOT);
  uintptr_t owner = f;
  while (WORD(owner, FUNC_FLAGS) & FUNC_FLAG_ARROW) owner = WORD(owner, FUNC_PARENT);
  outer = WORD(owner, FUNC_FLAGS);
  if (outer & FUNC_FLAG_TARGET) {
    c->target_slot = WORD(owner, FUNC_NCONTEXT) - 1;
    c->target_hops = depth(f, owner);
  }
  c->flags = outer & (FUNC_FLAG_METHOD | FUNC_FLAG_FIELD | FUNC_FLAG_DERIVED);
  if (outer & FUNC_FLAG_CLASS) c->flags |= FUNC_FLAG_METHOD;
  if (c->flags && flags & FUNC_FLAG_ARROW) c->flags |= FUNC_FLAG_SUPER_ARROW;
  for (uintptr_t p = f; p; p = WORD(p, FUNC_PARENT))
    if (WORD(p, FUNC_FLAGS) & FUNC_FLAG_EVAL_CALL)
      c->objects[c->object_count++] = (struct object){depth(f, p), WORD(p, FUNC_EVAL_SLOT)};
  uintptr_t known = WORD(key, SCOPE_NAMES);
  c->names = known > 1 ? copy_names((struct names *)known) : list_names(s, key);
  uint32_t hops;
  struct scope *around = named(up, &hops);
  if (c->names) {
    c->names->parent = around ? around->names : NULL;
    c->names->up = around ? c->up + hops - c->hops : 0;
  }
  WORD(key, SCOPE_CALLEE) = (uintptr_t)c;
  return c;
}

// Return the number of a new site. Site 0 takes the ones without memory.
ENTRY size_t js_debug_site(ljs_script *s, uintptr_t node) {
  struct debug *d = debug_of(s);
  uintptr_t key = WORD(node, AST_B);
  struct scope *scope = scope_at(s, d, key);
  size_t capacity = d->site_capacity;
  struct site *sites = grow(d->sites, d->site_count, &capacity, sizeof *sites);
  if (sites) d->sites = sites;
  if (sites && capacity != d->site_capacity) {
    unsigned char *flags = realloc(d->flags, capacity);
    if (flags) {
      d->flags = flags;
      d->site_capacity = capacity;
    }
  }
  if (d->site_count >= d->site_capacity) return 0;
  struct site *site = d->sites + d->site_count;
  *site = (struct site){scope, d->source_count - 1, WORD(node, AST_A), NULL, 0, NULL};
  d->flags[d->site_count] = WORD(node, AST_C) ? SITE_STATEMENT : 0;
  if (WORD(node, AST_C) && !d->statements) {
    d->statements = 1;
    arm(s, d);
  }
  // The object environments of `with`, inside out.
  for (uintptr_t w = WORD(s, GEN_WITH); w; w = WORD(w, 0)) {
    struct with *list = realloc(site->withs, (site->with_count + 1) * sizeof *list);
    if (!list) break;
    uint32_t hops;
    struct scope *outer = named(scope_at(s, d, WORD(w, 8)), &hops);
    site->withs = list;
    list[site->with_count++] = (struct with){outer ? outer->names : NULL, WORD(w, 24) >> 3, -1 - WORD(w, 32)};
  }
  return d->site_count++;
}

// Frames

int js_walk_valid(struct walk *w) {
  uintptr_t k = w->frame, s = (uintptr_t)w->script;
  if (k < w->low || k > w->high - 80 || k & 7) return 0;
  uintptr_t consts = WORD(k, FRAME_CONSTS);
  if (consts - s - 64 >= SCRIPT_BYTES - 64 || consts & 7) return 0;
  uintptr_t f = WORD(consts, CODE_HDR_DESC);
  return f - s < SCRIPT_BYTES - FNDESC_SIZE && !(f & 7) && WORD(f, FNDESC_CONSTS) == consts;
}

void js_walk(struct walk *w, ljs_script *s) {
  w->script = s;
  w->frame = WORD(s, INTERP_TOP);
  w->pc = WORD(s, INTERP_PC);
  w->handler = WORD(s, HANDLER);
  w->high = WORD(ROOT(s), STACK_TOP);
  w->low = w->high - STACK_SPACE;
  w->exact = 0;
}

void js_walk_next(struct walk *w) {
#ifdef __aarch64__
  w->exact = WORD(w->frame, FRAME_RETURN) != 0;
  if (w->exact) {
    // Skip the dispatch frame of a derived constructor. It has no code.
    do {
      w->pc = WORD(w->frame, FRAME_RETURN);
      w->frame = WORD(w->frame, FRAME_CALLER);
    } while (w->frame >= w->low && w->frame <= w->high - 80 && !(w->frame & 7) &&
      !WORD(w->frame, FRAME_CONSTS) && WORD(w->frame, FRAME_RETURN));
    return;
  }
#endif
  // The exception record of its entry follows the caller's INTERP_TOP and INTERP_PC.
  // The records of a nested entry are below the frame.
  uintptr_t h = w->handler, below = w->frame;
  w->frame = 0;
  while (h >= w->low && h <= w->high - 64 && !(h & 7)) {
    uintptr_t next = WORD(h, 0);
    if (h > below && WORD(h, 8) == (uintptr_t)PLACED(js_op_caught)) {
      w->frame = WORD(h, 48);
      w->pc = WORD(h, 56);
      w->handler = next;
      return;
    }
    if (next <= h) return;
    h = next;
  }
}

// Add the variables in registers that the site can see to a set of the JIT.
ENTRY void js_debug_live(ljs_script *s, uint32_t index, uint64_t *set) {
  struct scope *top = ((struct debug *)WORD(s, DEBUG_STATE))->sites[index].scope;
  for (struct scope *c = top; c && c->function == top->function; c = c->parent)
    for (uint32_t i = 0; i < c->local_count; i++) set[c->locals[i].slot >> 6] |= 1ull << (c->locals[i].slot & 63);
}

// The last site before a pc.
static struct site *site_at(struct debug *d, struct pair at) {
  const char *p = (const char *)WORD(at.function, FNDESC_CODE), *end = (const char *)WORD(at.function, FNDESC_CODE_END);
  struct site *site = NULL;
  if ((uintptr_t)end > at.pc) end = (const char *)at.pc;
  while (p < end) {
    uint16_t op;
    uint32_t index;
    memcpy(&op, p, 2);
    memcpy(&index, p + 2, 4);
    if (op == OP_Debug && index < d->site_count) site = d->sites + index;
    p += 2 + (*PLACED(js_op_length))[op];
  }
  return site;
}

// The functions that run in a frame, innermost first. Leave out array methods.
#define MAX_INLINE 32
static size_t functions(const struct walk *w, struct pair *out, int *machine) {
  size_t found = js_frame_pairs(w, out, MAX_INLINE, machine), count = 0;
  if (!found) *machine = 0, out[found++] = (struct pair){WORD(WORD(w->frame, FRAME_CONSTS), CODE_HDR_DESC), w->pc};
  for (size_t i = 0; i < found; i++) if (!(WORD(out[i].function, FLAGS) >> HOSTED_SHIFT & 1)) out[count++] = out[i];
  return count;
}

size_t ljs_frames(ljs_script *s, const ljs_frame **frames) {
  ljs_script *realm = js_host_top(s, NULL);
  if (frames) *frames = NULL;
  if (!realm || !WORD(realm, DEBUG_STATE)) return 0;
  struct debug *d = debug_of(s);
  size_t count = 0, capacity = 0;
  struct walk w;
  struct pair pairs[MAX_INLINE];
  int machine;
  for (js_walk(&w, realm); js_walk_valid(&w); js_walk_next(&w)) {
    size_t found = functions(&w, pairs, &machine);
    if (count + found > capacity) {
      ljs_frame *list = realloc(d->frames, (capacity = (count + found) * 2) * sizeof *list);
      if (!list) return 0;
      d->frames = list;
    }
    for (size_t i = 0; i < found; i++) {
      struct site *site = site_at(d, pairs[i]);
      ljs_frame *f = d->frames + count++;
      *f = (ljs_frame){.function = (char *)WORD(pairs[i].function, FN_NAME)};
      if (!site) continue;
      f->source = site->source;
      f->line = js_source_line(d->sources + site->source, site->position, &f->column);
    }
  }
  if (frames) *frames = d->frames;
  return count;
}

// K is 0 for a frame of machine code, which has no variables to show.
static struct site *frame_site(ljs_script *s, size_t frame, uintptr_t *k) {
  ljs_script *realm = js_host_top(s, NULL);
  if (!realm || !WORD(realm, DEBUG_STATE)) return NULL;
  struct walk w;
  struct pair pairs[MAX_INLINE];
  int machine;
  for (js_walk(&w, realm); js_walk_valid(&w); js_walk_next(&w)) {
    size_t count = functions(&w, pairs, &machine);
    if (frame >= count) {
      frame -= count;
      continue;
    }
    *k = machine ? 0 : w.frame;
    return site_at(debug_of(s), pairs[frame]);
  }
  return NULL;
}

size_t ljs_frame_names(ljs_script *s, size_t frame, const ljs_name **names) {
  uintptr_t k = 0;
  struct site *site = frame_site(s, frame, &k);
  if (names) *names = NULL;
  if (!site || !k) return 0;
  struct debug *d = debug_of(s);
  size_t count = 0;
  for (struct scope *c = site->scope; c; c = c->parent) count += c->local_count + (c->names ? c->names->count : 0);
  ljs_name *list = realloc(d->variables, (count + 1) * sizeof *list);
  if (!list) return 0;
  d->variables = list;
  count = 0;
  uint32_t level = 0;
  for (struct scope *c = site->scope; c; c = c->parent, level++) {
    // Skip private names. Only the frame itself has registers.
    for (uint32_t i = 0; c->function == site->scope->function && i < c->local_count; i++)
      if (*c->locals[i].text != '#') list[count++] = (ljs_name){c->locals[i].text, level};
    for (uint32_t i = 0; c->names && i < c->names->count; i++)
      if (*c->names->list[i].text != '#') list[count++] = (ljs_name){c->names->list[i].text, level};
  }
  if (names) *names = list;
  return count;
}

static int has_name(const struct names *names, const char *text) {
  for (uint32_t i = 0; names && i < names->count; i++) if (!strcmp(names->list[i].text, text)) return 1;
  return 0;
}

// The variables in registers that code at the site can use. The debugger copies
// them to a context for the code that it runs there. The slots are those of the
// context, and the registers follow the index of the names.
static struct names *site_names(struct site *site) {
  uint32_t count = 0;
  const void *function = site->scope->function;
  for (struct scope *c = site->scope; c && c->function == function; c = c->parent) count += c->local_count;
  if (site->names || !count) return site->names;
  uint32_t slots = 4;
  while (slots < count * 2) slots *= 2;
  struct names *names = calloc(1, names_size(count, slots + count));
  if (!names) return NULL;
  names->mask = slots - 1;
  uint32_t *registers = (uint32_t *)(names->list + count) + slots;
  for (struct scope *c = site->scope; c && c->function == function; c = c->parent)
    for (uint32_t i = 0; i < c->local_count; i++) {
      struct local *v = c->locals + i;
      int hidden = has_name(names, v->text);
      for (struct scope *inner = site->scope; inner != c; inner = inner->parent) hidden |= has_name(inner->names, v->text);
      if (hidden) continue;
      registers[names->count] = v->slot;
      add_name(names, count, v->text, v->hash, names->count, v->kind, WHERE_CONTEXT);
    }
  names->capacity = count;
  return site->names = names;
}

// Copy the locals of frame K to the slots of a context, or back. Return the
// size of the context. CONTEXT can be NULL.
size_t js_debug_locals(const struct names *names, uintptr_t k, uint64_t *context, int store) {
  const uint32_t *registers = (uint32_t *)(names->list + names->capacity) + names->mask + 1;
  for (uint32_t i = 0; context && i < names->count; i++) {
    uint64_t *home = (uint64_t *)k - 1 - registers[i];
    if (store) *home = context[i + 1];
    else context[i + 1] = *home;
  }
  return (names->count + 1) * sizeof *context;
}

// Make the record that Lgen_snapshot makes for a direct eval in this frame.
// LOCALS are for js_debug_locals, or NULL.
uint64_t *js_debug_record(ljs_script *s, size_t frame, uintptr_t *k, struct names **locals) {
  static struct scope global = {.declarations = -1};
  struct site *site = frame_site(s, frame, k);
  if (!site || !site->scope) return NULL;
  struct scope *top = *k ? site->scope : &global;
  struct names *own = *k ? site_names(site) : NULL;
  size_t size = top->object_count * sizeof *top->objects, withs = *k ? site->with_count : 0, shift = own != NULL;
  char *memory = calloc(1, SITE_HEAD + SITE_LIST + size + withs * 24);
  if (!memory) return NULL;
  char *r = memory + SITE_HEAD, *out = r + SITE_LIST + size;
  uint32_t hops;
  struct scope *inner = named(top, &hops);
  WORD(r, SITE_STRICT) = top->strict;
  WORD(r, SITE_NAMES) = (uintptr_t)(own ? own : inner ? inner->names : NULL);
  WORD(r, SITE_TARGET) = top->declarations + (top->declarations + 1 ? (uint64_t)shift << 32 : 0);
  HALF(r, SITE_OBJECTS) = top->object_count;
  HALF(r, SITE_HOPS) = own ? 0 : hops;
  if (own) {
    own->parent = inner ? inner->names : NULL;
    own->up = inner ? hops + 1 : 0;
  }
  for (struct scope *c = inner; c && top->own; c = c->parent)
    if (c->key == top->own) WORD(r, SITE_OWN) = (uintptr_t)c->names;
  if (size) memcpy(r + SITE_LIST, top->objects, size);
  for (uint32_t i = 0; i < top->object_count; i++) ((struct object *)(r + SITE_LIST))[i].hops += shift;
  HALF(r, -48) = top->target_hops + shift;
  HALF(r, -32) = top->target_slot;
  HALF(r, -28) = top->flags;
  for (size_t i = 0; i < withs; i++, out += 24) {
    WORD(out, 0) = WORD(r, -56);
    WORD(r, -56) = (uintptr_t)out;
    WORD(out, 8) = (uintptr_t)site->withs[i].names;
    HALF(out, 16) = site->withs[i].slot;
    HALF(out, 20) = HALF(r, -44) = site->withs[i].hops + shift;
  }
  *locals = own;
  if (!*k) *k = (uintptr_t)js_host_top(s, NULL) + ROOT_ENV;
  return (uint64_t *)r;
}

// Stops

static void apply(struct debug *d) {
  for (size_t i = 0; i < d->site_count; i++) d->flags[i] &= ~SITE_BREAK;
  for (size_t i = 0; i < d->point_count; i++)
    for (size_t j = 0; j < d->source_count; j++)
      if (!strcmp(d->sources[j].info.name, d->points[i].name)) {
        const uint32_t *lines = js_source_lines(d->sources + j);
        if (!lines || d->points[i].line > d->sources[j].line_count) continue;
        size_t offset = lines[d->points[i].line - 1] + (d->points[i].column ? d->points[i].column - 1 : 0), best = SIZE_MAX;
        for (size_t n = 0; n < d->site_count; n++)
          if (d->sites[n].source == j && d->sites[n].position >= offset && d->sites[n].position < best)
            best = d->sites[n].position;
        // A statement can have several copies, as in finally blocks.
        for (size_t n = 0; n < d->site_count; n++)
          if (d->sites[n].source == j && d->sites[n].position == best) d->flags[n] |= SITE_BREAK;
      }
}

int ljs_set_breakpoint(ljs_script *s, const char *name, uint32_t line, uint32_t column, int on) {
  struct debug *d = s && WORD(ROOT(s), DEBUG_STATE) ? debug_of(s) : NULL;
  if (!d || !name || !line) return LJS_INVALID;
  size_t i = 0;
  while (i < d->point_count && (d->points[i].line != line || d->points[i].column != column || strcmp(d->points[i].name, name))) i++;
  if (i < d->point_count && !on) {
    free(d->points[i].name);
    d->points[i] = d->points[--d->point_count];
  } else if (i == d->point_count && on) {
    struct point *points = realloc(d->points, (i + 1) * sizeof *points);
    char *copy = strdup(name);
    if (points) d->points = points;
    if (!points || !copy) {
      free(copy);
      return LJS_LIMIT;
    }
    points[d->point_count++] = (struct point){copy, line, column};
  }
  apply(d);
  arm(s, d);
  return LJS_OK;
}

void ljs_pause_on_throw(ljs_script *s, int mode) {
  if (!s || !debug_of(s)) return;
  debug_of(s)->throws = mode;
  arm(s, debug_of(s));
}

void ljs_pause(ljs_script *s) {
  if (!s || !WORD(ROOT(s), DEBUG_STATE)) return;
  __atomic_or_fetch(&debug_of(s)->active, REQUEST, __ATOMIC_RELAXED);
  js_host_arm(s, &debug_of(s)->active, REQUEST, 1);
}

size_t ljs_sources(ljs_script *s, const ljs_source **sources) {
  struct debug *d = s ? debug_of(s) : NULL;
  if (sources) *sources = NULL;
  if (!d || !WORD(ROOT(s), DEBUG_STATE)) return 0;
  ljs_source *list = realloc(d->list, (d->source_count + 1) * sizeof *list);
  if (!list) return 0;
  d->list = list;
  for (size_t i = 0; i < d->source_count; i++) list[i] = d->sources[i].info;
  if (sources) *sources = list;
  return d->source_count;
}

int ljs_pause_reason(ljs_script *s) {
  int paused = 0;
  js_host_top(s, &paused);
  return paused ? debug_of(s)->reason : 0;
}

// The object of a generator or async function, whose frame moves.
static uintptr_t generator(uintptr_t k) {
  uintptr_t f = WORD(WORD(k, FRAME_CONSTS), CODE_HDR_DESC);
  return WORD(f, FLAGS) & (GENERATOR | ASYNC_BODY) ? WORD(k, FRAME_CALLER) : 0;
}

static void stop(ljs_script *s, struct debug *d, int reason, const uint64_t *error, uintptr_t k) {
  d->reason = reason;
  d->step = 0;
  d->base = k;
  d->generator = generator(k);
  __atomic_and_fetch(&d->active, ~(uint32_t)(REQUEST | STEP), __ATOMIC_RELAXED);
  js_host_pause(s, error);
}

ENTRY void js_debug_stop(ljs_script *s, uint32_t site, uintptr_t k) {
  struct debug *d = debug_of(s);
  uint32_t active = __atomic_load_n(&d->active, __ATOMIC_RELAXED);
  if (active & FRESH) {
    apply(d);
    __atomic_and_fetch(&d->active, ~(uint32_t)FRESH, __ATOMIC_RELAXED);
  }
  if (d->muted) return;
  int stepped = d->step == LJS_STEP_INTO || (d->step == LJS_STEP_OUT ? k > d->base :
    d->step == LJS_STEP_OVER && (k >= d->base || (d->generator && generator(k) == d->generator)));
  int reason = d->flags[site] & SITE_STATEMENT ? LJS_PAUSE_STATEMENT : d->flags[site] ? LJS_PAUSE_BREAKPOINT :
    active & REQUEST ? LJS_PAUSE_REQUEST : stepped ? LJS_PAUSE_STEP : 0;
  if (reason) stop(s, d, reason, NULL, k);
}

ENTRY void js_debug_throw(ljs_script *s, uint64_t error) {
  struct debug *d = debug_of(s);
  struct walk w;
  js_walk(&w, s);
  uintptr_t k = w.frame;
  if (d->muted || HALF(s, INTERRUPT) || !js_walk_valid(&w)) return;
  for (; d->throws == LJS_THROWS_UNCAUGHT && js_walk_valid(&w); js_walk_next(&w)) {
    uintptr_t consts = WORD(w.frame, FRAME_CONSTS);
    const int32_t *range = (const int32_t *)WORD(consts, CODE_HDR_HANDLERS);
    int64_t offset = w.pc - WORD(consts, CODE_HDR_CODE);
    for (; range && *range != -1; range += RANGE_SIZE / 4) if (offset > range[0] && offset <= range[1]) return;
  }
  stop(s, d, LJS_PAUSE_THROW, &error, k);
}

// The next step starts when the host continues.
void js_debug_step(ljs_script *s, int step) {
  struct debug *d = debug_of(s);
  d->step = step;
  if (step) __atomic_or_fetch(&d->active, STEP, __ATOMIC_RELAXED);
  arm(s, d);
}

// A step ends with the outermost entry.
void js_debug_idle(ljs_script *s) {
  struct debug *d = WORD(ROOT(s), DEBUG_STATE) ? debug_of(s) : NULL;
  if (!d || !(__atomic_load_n(&d->active, __ATOMIC_RELAXED) & STEP)) return;
  d->step = 0;
  __atomic_and_fetch(&d->active, ~(uint32_t)STEP, __ATOMIC_RELAXED);
  arm(s, d);
}

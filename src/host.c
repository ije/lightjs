#if defined(__linux__) && defined(__aarch64__)
#define _GNU_SOURCE  // sched_getaffinity
#endif
#include "lightjs.h"
#include "engine.h"
#include "threads.h"
#include "embed.h"
#include "debug.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <stdint.h>
#include <stddef.h>
#ifdef __aarch64__
#include <arm_neon.h>
#endif
#ifdef _WIN32
#include "win32.h"
#else
#include <unistd.h>
#include <sys/mman.h>
#include <sys/random.h>
#endif
#if defined(__linux__) && defined(__aarch64__)
#include <sched.h>
#include <signal.h>
#include <sys/auxv.h>
#include <asm/hwcap.h>
#endif
#if defined(__APPLE__) && defined(__aarch64__)
#include <dispatch/dispatch.h>
#include <libkern/OSCacheControl.h>
#include <mach/mach_init.h>
#include <mach/mach_vm.h>
#include <mach/vm_statistics.h>
#define JIT_THREAD_PROTECTION 1
#endif
// Most reserved pages stay unused. Do not count them against the RAM.
#ifndef MAP_NORESERVE
#define MAP_NORESERVE 0
#endif
#define MAP_FLAGS (MAP_PRIVATE | MAP_ANON | MAP_NORESERVE)

// Values hold addresses in 47 bits. Linux on ARM64 maps from the top of a
// larger space unless the hint names a free range, so walk hints below the limit.
// macOS and Windows map at low addresses and Linux on x64 at 0x7fff00000000. The
// collector takes small numbers for those and keeps what is dead.
static void *map_pages(size_t size, int prot, int flags) {
  static uintptr_t cursor;
  // Start at an address that follows the layout of the process.
  const uintptr_t low = ((uintptr_t)1 << 44) + (((uintptr_t)&cursor >> 12 & 0xfff) << 32);
  const uintptr_t high = (uintptr_t)1 << 47;
  uintptr_t step = (size + 0xffff) & ~(uintptr_t)0xffff;
  if (step < size || step > high - low) return MAP_FAILED;
  // Threads may race for a hint. The loser maps elsewhere and tries again.
  // Each miss doubles the stride, so a large foreign mapping costs few tries.
  for (uintptr_t tries = 0, skip = 0; tries < 256; tries++, skip = skip ? skip * 2 : step) {
    uintptr_t hint = __atomic_load_n(&cursor, __ATOMIC_RELAXED) + skip;
    if (hint < low || hint > high - step) hint = low, skip = 0;
    __atomic_store_n(&cursor, hint + step, __ATOMIC_RELAXED);
    char *p = mmap((void *)hint, size, prot, flags, -1, 0);
    if (p == MAP_FAILED || (uintptr_t)p + size <= high) return p;
    munmap(p, size);
  }
  return MAP_FAILED;
}

struct ljs_script {
  const char *source, *start;
};
_Static_assert(offsetof(ljs_script, source) == SOURCE && offsetof(ljs_script, start) == START, "script layout");

extern ENGINE_ABI int js_compile(ljs_script *);
extern ENGINE_ABI int js_compile_import(ljs_script *, const ljs_module *);
extern ENGINE_ABI int js_run(ljs_script *, const char **);
extern ENGINE_ABI int js_resume(ljs_script *, const char **);
extern ENGINE_ABI int js_wasm_parse(void *, const void *, size_t, const void *);

#ifdef JIT_THREAD_PROTECTION
static inline void jit_write_begin(void) {
  pthread_jit_write_protect_np(0);
}
#endif

// ARM64 cores predict indirect branches between generated code and the runtime
// best within 512 MiB, and often not at all between regions of 4 GiB. So walk
// hints up from the engine, first in small steps. Each try costs system calls, so
// go on where the last search ended, and look at released ranges again only after
// as many bytes as are needed came back.
#define CODE_STEP ((uintptr_t)1 << 24)
#define CODE_NEAR ((uintptr_t)1 << 29)
#define CODE_ALIGN 0xffff

static struct {
  pthread_mutex_t lock;
  uintptr_t next;           // where the next search starts
  uintptr_t hole;           // lowest released code
  size_t released, full;    // no range of FULL bytes was free from NEXT on
} near_code = {PTHREAD_MUTEX_INITIALIZER, 0, UINTPTR_MAX, 0, SIZE_MAX};

static int is_near(uintptr_t p) {
  return p >> 32 == (uintptr_t)PLACED(js_compile) >> 32;
}

static void *map_near(uintptr_t hint, size_t size, int prot, int flags) {
  while (is_near(hint + size)) {
    char *p = mmap((void *)hint, size, prot, flags, -1, 0);
    if (p == MAP_FAILED || is_near((uintptr_t)p)) return p;
    munmap(p, size);
    uintptr_t offset = hint - (uintptr_t)PLACED(js_compile);
    hint = (hint + (offset < CODE_NEAR ? CODE_STEP : offset / 4)) & ~(CODE_STEP - 1);
  }
  return MAP_FAILED;
}

static void *map_code(size_t size, int prot, int flags) {
  char *p = MAP_FAILED;
  pthread_mutex_lock(&near_code.lock);
  if (!near_code.next) near_code.next = ((uintptr_t)PLACED(js_compile) + CODE_STEP) & ~(CODE_STEP - 1);
  if (near_code.released >= size && (size >= near_code.full || near_code.next - (uintptr_t)PLACED(js_compile) > CODE_NEAR)) {
    near_code.next = near_code.hole;
    near_code.hole = UINTPTR_MAX;
    near_code.released = 0;
    near_code.full = SIZE_MAX;
  }
  if (size < near_code.full) {
    p = map_near(near_code.next, size, prot, flags);
    if (p == MAP_FAILED) near_code.full = size;
    else near_code.next = (uintptr_t)p + size;
  }
  pthread_mutex_unlock(&near_code.lock);
  return p == MAP_FAILED ? map_pages(size, prot, flags) : p;
}

// Unmap the end of code from USED on, or all of it. Return 0 on success.
static int release_code(char *code, size_t size, size_t used) {
  if (munmap(code + used, size - used)) return -1;
#ifdef _WIN32
  // The address space stays reserved until all of it goes.
  if (used) return 0;
#endif
  uintptr_t start = ((uintptr_t)code + used + CODE_ALIGN) & ~(uintptr_t)CODE_ALIGN;
  pthread_mutex_lock(&near_code.lock);
  if (near_code.next == (uintptr_t)code + size) near_code.next = start;
  else if (is_near(start)) {
    near_code.released += size - used;
    if (start < near_code.hole) near_code.hole = start;
  }
  pthread_mutex_unlock(&near_code.lock);
  return 0;
}

static inline char *jit_begin(size_t capacity) {
  int prot = PROT_READ | PROT_WRITE;
  int flags = MAP_FLAGS;
#ifdef JIT_THREAD_PROTECTION
  flags |= MAP_JIT;
  prot |= PROT_EXEC;
#endif
  char *code = map_code(capacity, prot, flags);
  if (code == MAP_FAILED) return NULL;
#ifdef JIT_THREAD_PROTECTION
  jit_write_begin();
#endif
  return code;
}

// Make [code, end) writable. Any page in it can hold published code.
// Publish from the returned page with jit_end.
static inline char *jit_append(char *code, char *end) {
#ifdef JIT_THREAD_PROTECTION
  (void)end;
  jit_write_begin();
  return code;
#else
  size_t page = sysconf(_SC_PAGESIZE);
  char *base = (char *)((uintptr_t)code & ~(page - 1));
  if (mprotect(base, end - base, PROT_READ | PROT_WRITE)) return NULL;
  return base;
#endif
}

static inline int jit_end(char *code, char *end, int status) {
#ifdef JIT_THREAD_PROTECTION
  pthread_jit_write_protect_np(1);
  if (!status && end > code) sys_icache_invalidate(code, end - code);
#else
  if (!status && end > code) {
    if (mprotect(code, end - code, PROT_READ | PROT_EXEC)) return LJS_LIMIT;
    __builtin___clear_cache(code, end);
  }
#endif
  return status;
}

// The same after an append to code in an area. A page can have older code, which must run
// again. If the system has no mapping left to split the area, protect all of it alike.
static int jit_end_append(char *page, char *end, char *base, size_t size) {
  return jit_end(page, end, LJS_OK) && jit_end(base, base + size, LJS_OK);
}

// Compiled regular expressions. The high half of used is the generation. It is
// unique in the process, so a word from an old area or another realm never
// matches. No attempt runs during a publication, so a full area starts again
// and patterns that are still in use compile again.
struct regexp_code {
  char *base;
  uint64_t used;
};

// Return the generation and the offset of the code, or zero.
#ifdef __x86_64__
__attribute__((force_align_arg_pointer))
#endif
ENGINE_ABI uint64_t js_publish_regexp(ljs_script *s, const char *bytes, size_t size) {
  static uint32_t generation;
  struct regexp_code *m = (void *)((char *)s + REGEXP_CODE);
  char *page = m->base;
  if (!page && !(page = jit_begin(REGEXP_BYTES))) return 0;
  int fresh = !m->base;
  m->base = page;
  if (fresh || size > REGEXP_BYTES - (uint32_t)m->used)
    m->used = (uint64_t)__atomic_add_fetch(&generation, 1, __ATOMIC_RELAXED) << 32;
  char *start = page + (uint32_t)m->used;
  if (!fresh && !(page = jit_append(start, start + size))) return 0;
  memcpy(start, bytes, size);
  if (jit_end_append(page, start + size, m->base, REGEXP_BYTES)) {
    release_code(m->base, REGEXP_BYTES, 0);
    *m = (struct regexp_code){0};
    return 0;
  }
  uint64_t code = m->used;
  m->used += size;
  return code;
}

struct vm_user {
  struct vm_user *next;
  struct vm_block *code;
  uint64_t keys;  // bits of the keys that matter to the code
};

struct vm_cell {
  struct vm_cell *next;
  uintptr_t object;  // raw prototype, tagged function literal or Tag if it was freed
  struct vm_user *users;
  struct vm_cell *chain;  // next in the hash bucket
  uint32_t changes;  // how often it cost its users their code
};

struct vm_table {
  uint32_t shift, count;
  struct vm_cell *buckets[];  // 1 << (32 - shift)
};

struct vm_plan {
  size_t valid, count;
  struct {
    uintptr_t object;
    uint64_t keys;
  } deps[JIT_MAX_DEPS];
};

// Use byte copies for the slot and counter. JmpLoop can leave both unaligned.
// On ARM64 Linterp_retire_block can restore a valid fallback in the same slot.
struct vm_block {
  struct vm_block *next, *fallback;
  char *start, *slot;  // slot is NULL after the collector freed the function
  unsigned size, live;
  char *counter;
  unsigned valid, count;
  unsigned exits, resume;  // resume keeps FNDESC_RESUME while newer code is installed
  uint64_t stamp;
  char *records;
  struct vm_places *places;
  struct vm_user users[];
};

// The bytecode of machine code, for the stacks of errors. The code of an
// instruction goes up to the next entry in DATA: the distance in the code, and
// the distance in the bytecode with a bit for a new frame, whose index follows.
struct vm_places {
  uint32_t frame_count, size;
  struct vm_frame {
    uintptr_t function;
    uint32_t parent, pc;  // the call in the function that it is part of
  } frames[];
};

_Static_assert(offsetof(struct vm_cell, object) == 8 && offsetof(struct vm_cell, users) == 16 &&
  offsetof(struct vm_cell, chain) == 24 && offsetof(struct vm_cell, changes) == PROTO_CELL_CHANGES &&
  offsetof(struct vm_user, keys) == PROTO_USER_KEYS && offsetof(struct vm_table, buckets) == 8 &&
  offsetof(struct vm_user, code) == 8 && offsetof(struct vm_block, fallback) == 8 &&
  offsetof(struct vm_block, start) == JIT_BLOCK_START &&
  offsetof(struct vm_block, slot) == JIT_BLOCK_SLOT &&
  offsetof(struct vm_block, live) == JIT_BLOCK_LIVE &&
  offsetof(struct vm_block, counter) == JIT_BLOCK_COUNTER &&
  offsetof(struct vm_block, exits) == JIT_BLOCK_EXITS && offsetof(struct vm_block, resume) == JIT_BLOCK_RESUME &&
  offsetof(struct vm_block, stamp) == JIT_BLOCK_STAMP &&
  offsetof(struct vm_block, records) == JIT_BLOCK_RECORDS &&
  offsetof(struct vm_block, valid) == JIT_BLOCK_VALID, "VM code layout");
_Static_assert(sizeof(((struct vm_block *)0)->valid) == 4,
  "VM block validity uses a 32-bit word");

struct vm_chunk {
  struct vm_chunk *next;
  struct vm_block *blocks;  // in descending address order
  char *base;
  size_t gap;  // upper bound on reusable space between live blocks
};

struct vm_code {
  struct vm_chunk *chunks;
  size_t published;
};

_Static_assert(offsetof(struct vm_code, chunks) == 0 && offsetof(struct vm_chunk, next) == 0 &&
  offsetof(struct vm_chunk, blocks) == 8 && offsetof(struct vm_block, next) == 0, "VM code roots");
_Static_assert(ARENA_CACHE + sizeof(void *) <= JIT_PROTO_CELLS &&
  JIT_PROTO_CELLS + sizeof(void *) <= JIT_CHUNKS &&
  JIT_CHUNKS + sizeof(struct vm_code) <= JIT_PROTO_TABLE &&
  JIT_PROTO_TABLE + sizeof(void *) <= REGEXP_CODE &&
  REGEXP_CODE + sizeof(struct regexp_code) <= THREAD_GROUP, "overlapping code caches");

static struct vm_cell **vm_bucket(struct vm_table *t, uintptr_t object) {
  return t->buckets + ((uint32_t)(object >> 4) * PROTO_HASH >> t->shift);
}

// Enter all cells of the list into an empty table.
static void vm_index(struct vm_table *t, struct vm_cell *cell) {
  for (t->count = 0; cell; cell = cell->next) {
    struct vm_cell **bucket = vm_bucket(t, cell->object);
    cell->chain = *bucket;
    *bucket = cell;
    t->count++;
  }
}

// What the compiler wrote down, see JIT_LOG
struct vm_log {
  uint32_t count, frame_count;
  struct vm_frame frames[JIT_LOG_FRAMES];
  struct {
    uint32_t main, cold, pc, frame;
  } items[];
};

static struct vm_block *vm_find(struct vm_code *m, uintptr_t pc) {
  for (struct vm_chunk *c = m->chunks; c; c = c->next) {
    if (pc - (uintptr_t)c->base >= JIT_CHUNK_SIZE) continue;
    for (struct vm_block *b = c->blocks; b; b = b->next)
      if (pc - (uintptr_t)b->start < b->size) return b;
    break;
  }
  return NULL;
}

#ifdef __x86_64__
static void vm_free_records(ljs_script *s, char *page) {
  char **head = (void *)((char *)s + FREE_RECORDS);
  while (page) {
    char *next = *(char **)page;
    *(char **)page = *head;
    *head = page;
    page = next;
  }
}
#endif

#ifdef __aarch64__
// What functions outside the script learned, with the tag index of the cell of each function.
struct function_records {
  size_t count, room;
  struct { size_t cell; void *data; } items[];
};

ENGINE_ABI void *js_function_record(ljs_script *s, size_t size, uintptr_t owner) {
  struct function_records **at = (void *)((char *)s + FUNCTION_RECORDS), *r = *at;
  if (!r || r->count == r->room) {
    size_t room = r ? 2 * r->room : 64;
    if (!(r = realloc(r, sizeof *r + room * sizeof *r->items))) return NULL;
    if (!*at) r->count = 0;
    r->room = room;
    *at = r;
  }
  void *data = calloc(1, size);
  if (!data) return NULL;
  const unsigned char *tags = *(void **)((char *)s + POOL_MARK);
  size_t cell = (owner - *(uintptr_t *)((char *)s + POOL_START)) / 8;
  for (uint64_t word; cell >= 8 && (memcpy(&word, tags + cell - 7, 8), !word); ) cell -= 8;
  while (!tags[cell]) cell--;
  r->items[r->count].cell = cell;
  r->items[r->count++].data = data;
  return data;
}

// A mark is complete. Free the records of dead functions. No code can use them any more.
ENGINE_ABI void js_forget_records(ljs_script *s) {
  struct function_records *r = *(void **)((char *)s + FUNCTION_RECORDS);
  const unsigned char *tags = *(void **)((char *)s + POOL_MARK);
  for (size_t i = r ? r->count : 0; i--; ) {
    if (tags[r->items[i].cell] & 128) continue;
    free(r->items[i].data);
    r->items[i] = r->items[--r->count];
  }
}

static void free_records(ljs_script *s) {
  struct function_records **at = (void *)((char *)s + FUNCTION_RECORDS);
  for (size_t i = 0; *at && i < (*at)->count; i++) free((*at)->items[i].data);
  free(*at);
  *at = NULL;
}
#endif

static void vm_mark(struct vm_block *b) {
  for (; b && !b->live; b = b->fallback) {
    b->live = 1;
    if (b->fallback && !b->fallback->valid) b->fallback = NULL;
  }
}

// Test if code of another realm depends on an object.
static int vm_other_users(ljs_script *s, uintptr_t object) {
  for (ljs_script *r = *(ljs_script **)((char *)s + REALM_ROOT); r; r = *(ljs_script **)((char *)r + REALM_NEXT)) {
    struct vm_table *t = r == s ? NULL : *(struct vm_table **)((char *)r + JIT_PROTO_TABLE);
    for (struct vm_cell *cell = t ? *vm_bucket(t, object) : NULL; cell; cell = cell->chain)
      if (cell->object == object && cell->users) return 1;
  }
  return 0;
}

// At publication, return addresses (including FRAME_RETURN with bit 0 set)
// keep invalidated code live. At run end we skip the stack and exclude
// eval slots at or above HEAP_START.
static void vm_sweep(ljs_script *s, const uintptr_t *sp, uintptr_t slot_limit) {
  struct vm_code *m = (void *)((char *)s + JIT_CHUNKS);
  if (sp) {
    // A new realm runs its setup on its own stack. Later calls into it stay
    // on the stack of the caller.
    const uintptr_t *top;
    ljs_script *r = *(ljs_script **)((char *)s + REALM_ROOT);
    do {
      if (!r) return;
      top = *(const uintptr_t **)((char *)r + STACK_TOP);
      r = *(ljs_script **)((char *)r + REALM_NEXT);
    } while ((uintptr_t)top - (uintptr_t)sp > STACK_SPACE);
    for (; sp < top; sp++) vm_mark(vm_find(m, *sp));
  }
  for (struct vm_chunk *c = m->chunks; c; c = c->next) {
    for (struct vm_block *b = c->blocks; b; b = b->next) {
      if (!b->slot || (uintptr_t)b->slot >= slot_limit || memcmp(b->slot, &b->start, sizeof b->start)) continue;
      // A new run creates new prototype objects, even at the same address.
      if (!sp && (b->count || (b->fallback && b->fallback->count))) {
        unsigned reset = 2;
        memset(b->slot, 0, sizeof b->start);
        memcpy(b->counter, &reset, sizeof reset);
      } else vm_mark(b);
    }
  }
  // Remove users before freeing code. An invalid frame may still return.
  struct vm_cell **cp = (void *)((char *)s + JIT_PROTO_CELLS);
  while (*cp) {
    struct vm_cell *cell = *cp;
    int literal = cell->object >> 48;
    struct vm_user **u = &cell->users;
    while (*u) {
      struct vm_block *b = (*u)->code;
      if (!sp) b->valid = 0;
      if (b->live && (b->valid || literal)) u = &(*u)->next;
      else *u = (*u)->next;
    }
    if (!cell->users && !literal && !vm_other_users(s, cell->object))
      *(uintptr_t *)(cell->object + NONEXT) &= ~(uintptr_t)PROTO_CELL;
    // Remember a prototype that keeps changing.
    if (cell->users || (sp && !literal && cell->changes)) cp = &cell->next;
    else {
      *cp = cell->next;
      free(cell);
    }
  }
  struct vm_table **tp = (void *)((char *)s + JIT_PROTO_TABLE), *t = *tp;
  cp = (void *)((char *)s + JIT_PROTO_CELLS);
  if (t && *cp) {
    memset(t->buckets, 0, sizeof *t->buckets << (32 - t->shift));
    vm_index(t, *cp);
  } else {
    free(t);
    *tp = NULL;
  }
  struct vm_chunk **link = &m->chunks;
  while (*link) {
    struct vm_chunk *c = *link;
    struct vm_block **at = &c->blocks;
    char *end = c->base + JIT_CHUNK_SIZE;
    c->gap = 0;
    while (*at) {
      struct vm_block *b = *at;
      if (!b->live) {
        *at = b->next;
#ifdef __x86_64__
        vm_free_records(s, b->records);
#endif
        free(b->places);
        free(b);
        continue;
      }
      size_t gap = end - (b->start + b->size);
      if (gap > c->gap) c->gap = gap;
      end = b->start;
      b->live = 0;
      at = &b->next;
    }
    if (c->blocks) {
      if ((size_t)(end - c->base) > c->gap) c->gap = end - c->base;
      link = &c->next;
    } else {
      *link = c->next;
      release_code(c->base, JIT_CHUNK_SIZE, 0);
      free(c);
    }
  }
  m->published = 0;
}

ENGINE_ABI char *js_vm_publish(ljs_script *s, const char *bytes, size_t size, char *slot, const uintptr_t *sp,
                    const struct vm_plan *plan, char *counter) {
  if (!size || size > JIT_CHUNK_SIZE || plan->count > JIT_MAX_DEPS ||
      (plan->count && !plan->valid) || plan->valid > size || size - plan->valid < sizeof(void *)) return NULL;
  struct vm_code *m = (void *)((char *)s + JIT_CHUNKS);
  // Start each block at a fetch boundary, so its speed does not depend on its neighbors.
  size_t room = (size + 63) & ~(size_t)63;
  if (m->published > JIT_CHUNK_SIZE - room) vm_sweep(s, sp, UINTPTR_MAX);
  char *previous;
  memcpy(&previous, slot, sizeof previous);
  struct vm_block *fallback = previous ? vm_find(m, (uintptr_t)previous) : NULL;
  if (previous && (!fallback || fallback->start != previous)) return NULL;
  struct vm_cell *cells[JIT_MAX_DEPS];
  struct vm_cell **head = (void *)((char *)s + JIT_PROTO_CELLS);
  struct vm_table **tp = (void *)((char *)s + JIT_PROTO_TABLE), *t = *tp;
  if (plan->count && (!t || t->count >> (32 - t->shift))) {
    uint32_t shift = t ? t->shift - 1 : 26;
    if (!(t = calloc(1, sizeof *t + (sizeof *t->buckets << (32 - shift))))) return NULL;
    t->shift = shift;
    vm_index(t, *head);
    free(*tp);
    *tp = t;
  }
  for (size_t i = 0; i < plan->count; i++) {
    uintptr_t object = plan->deps[i].object;
    struct vm_cell **bucket = vm_bucket(t, object), *cell = *bucket;
    while (cell && cell->object != object) cell = cell->chain;
    if (!cell) {
      cell = malloc(sizeof *cell);
      if (!cell) return NULL;
      *cell = (struct vm_cell){*head, object, NULL, *bucket, 0};
      *head = *bucket = cell;
      t->count++;
    }
    cells[i] = cell;
  }
  struct vm_block *b = malloc(sizeof *b + plan->count * sizeof(struct vm_user));
  if (!b) return NULL;
  struct vm_block **at;
  struct vm_chunk *c;
  char *page, *start;
  for (c = m->chunks; c; c = c->next) {
    char *end = c->base + JIT_CHUNK_SIZE;
    for (at = &c->blocks; ; at = &(*at)->next) {
      start = *at ? (*at)->start + (*at)->size : c->base;
      if (room <= (size_t)(end - start)) {
        page = jit_append(start, start + room);
        goto publish;
      }
      if (!*at || room > c->gap) break;
      end = (*at)->start;
    }
    if (room <= c->gap) c->gap = room - 1;
  }
  c = calloc(1, sizeof *c);
  if (!c || !(page = jit_begin(JIT_CHUNK_SIZE))) {
    free(c);
    free(b);
    return NULL;
  }
  start = c->base = page;
  at = &c->blocks;
  c->next = m->chunks;
  m->chunks = c;
publish:
  if (!page) {
    free(b);
    return NULL;
  }
  memcpy(start, bytes, size);
  if (plan->valid) {
    unsigned *valid = &b->valid;
    memcpy(start + plan->valid, &valid, sizeof valid);
  }
  if (jit_end_append(page, start + room, c->base, JIT_CHUNK_SIZE)) {
    free(b);
    return NULL;
  }
  *b = (struct vm_block){*at, fallback, start, slot, room, 0, counter, 1, plan->count, 1, 0, 0, NULL, NULL};
#ifdef __aarch64__
  if (fallback && slot - counter == FNDESC_JIT - FNDESC_COUNTER)
    memcpy(&fallback->resume, counter + FNDESC_RESUME - FNDESC_COUNTER, sizeof fallback->resume);
#endif
  for (size_t i = 0; i < plan->count; i++) {
    b->users[i] = (struct vm_user){cells[i]->users, b, plan->deps[i].keys};
    cells[i]->users = b->users + i;
    uintptr_t object = cells[i]->object;
    if (!(object >> 48)) *(uintptr_t *)(object + NONEXT) |= PROTO_CELL;
#ifdef __aarch64__
    if (object >> 48 == SHAPE_KIND) *(uintptr_t *)((object & ~SHAPE_TAG) + SHAPE_FACT) |= FACT_WATCHED;
#endif
  }
  // The JIT caller installs start in the slot after we link the block.
  *at = b;
  m->published += room;
  return start;
}

static unsigned char *vm_varint(unsigned char *p, uint32_t value) {
  for (; value > 127; value >>= 7) *p++ = value | 128;
  *p++ = value;
  return p;
}

static uint32_t vm_read(const unsigned char **p) {
  uint32_t value = 0;
  for (int shift = 0;; shift += 7) {
    value |= (uint32_t)(**p & 127) << shift;
    if (*(*p)++ < 128) return value;
  }
}

// Say if machine code can call out before END.
static int vm_calls(const char *p, const char *end) {
#ifdef __aarch64__
  for (; p < end; p += 4) {
    uint32_t w = *(uint32_t *)p;
    if ((w & 0xfffffc1f) == 0xd63f0000 || w >> 26 == 0x25 || (w & 0x9f000000) == 0x10000000) return 1;
  }
#else
  for (; p < end; p++) if (*p == (char)0xff || *p == (char)0xe8) return 1;
#endif
  return 0;
}

// Pack the places of SIZE bytes of code. Machine code at START has a cold
// part from MAIN on, and only its calls matter.
static size_t vm_pack(const struct vm_log *log, const char *start, size_t main, size_t size, char *out) {
  size_t head = sizeof(struct vm_places) + log->frame_count * sizeof *log->frames;
  memcpy(out + sizeof(struct vm_places), log->frames, head - sizeof(struct vm_places));
  unsigned char *p = (unsigned char *)out + head;
  uint32_t at = 0, pc = 0, frame = 0;
  for (int cold = 0; cold < (start ? 2 : 1); cold++) {
    for (size_t i = 0; i < log->count; i++) {
      int last = i + 1 == log->count;
      uint32_t from = cold ? main + log->items[i].cold : log->items[i].main;
      uint32_t to = cold ? last ? size : main + log->items[i + 1].cold : last ? main < size ? main : size : log->items[i + 1].main;
      if (from >= to || (start && !vm_calls(start + from, start + to))) continue;
      int32_t distance = log->items[i].pc - pc;
      int other = log->items[i].frame != frame;
      p = vm_varint(p, from - at);
      p = vm_varint(p, ((uint32_t)distance << 1 ^ distance >> 31) << 1 | other);
      if (other) p = vm_varint(p, frame = log->items[i].frame);
      at = from;
      pc = log->items[i].pc;
    }
  }
  *(struct vm_places *)out = (struct vm_places){log->frame_count, (char *)p - out};
  return (char *)p - out;
}

static size_t vm_bound(const struct vm_log *log) {
  return sizeof(struct vm_places) + log->frame_count * sizeof *log->frames + log->count * 2 * 15 + 8;
}

// Keep the places of new code.
ENTRY void js_vm_places(ljs_script *s, const struct vm_log *log, const char *start, size_t main) {
  struct vm_block *b = vm_find((void *)((char *)s + JIT_CHUNKS), (uintptr_t)start);
  char *out = b ? malloc(vm_bound(log)) : NULL;
  if (!out) return;
  char *fit = realloc(out, vm_pack(log, start, main, b->size, out));
  b->places = (void *)(fit ? fit : out);
}

// Write the places of a fused constructor to OUT. Return their size in whole
// words, or 0 without enough room.
ENTRY size_t js_fuse_places(const struct vm_log *log, size_t room, char *out, size_t size) {
  if (vm_bound(log) > room) return 0;
  return (vm_pack(log, NULL, size, size, out) + 7) & ~(size_t)7;
}

// Find the entry before OFFSET.
static int vm_place(const struct vm_places *places, uint32_t offset, uint32_t *at, uint32_t *pc, uint32_t *frame) {
  const unsigned char *p = (unsigned char *)(places->frames + places->frame_count);
  int found = 0;
  *at = *pc = *frame = 0;
  while (p < (unsigned char *)places + places->size) {
    uint32_t step = vm_read(&p);
    if (*at + step >= offset) break;
    uint32_t distance = vm_read(&p);
    if (distance & 1) *frame = vm_read(&p);
    distance >>= 1;
    *pc += distance >> 1 ^ -(distance & 1);
    *at += step;
    found = 1;
  }
  return found;
}

static size_t vm_chain(const struct vm_places *places, uint32_t pc, uint32_t frame, uintptr_t *out, size_t limit) {
  for (size_t count = 0;; frame = places->frames[frame].parent) {
    const struct vm_frame *f = places->frames + frame;
    uintptr_t code = *(uintptr_t *)(f->function + FNDESC_CODE) + pc + 2;
    count += js_fuse_locate(f->function, code, out + count * 2, limit - count);
    if (!frame || count == limit) return count;
    pc = f->pc;
  }
}

// Write a pair for each function that the pc of a function stands for: a
// fused constructor has the code of its parents.
size_t js_fuse_locate(uintptr_t function, uintptr_t pc, uintptr_t *out, size_t limit) {
  uintptr_t code = *(uintptr_t *)(function + FNDESC_CODE);
  uint32_t at, place, frame;
  if (!limit) return 0;
  if (*(intptr_t *)(function + FNDESC_FUSED) >= 4096) {
    const struct vm_places *places = (void *)((*(uintptr_t *)(function + FNDESC_CODE_END) + 7) & ~(uintptr_t)7);
    if (!vm_place(places, pc - code, &at, &place, &frame)) place = frame = 0;
    return vm_chain(places, place, frame, out, limit);
  }
  *out++ = function;
  *out = pc;
  return 1;
}

// Find the functions, innermost first, that run at an address in the code of
// FUNCTION. Write up to LIMIT pairs of a descriptor and a pc, and return
// their number, or 0 for another address. DEPTH is the distance from the end
// of the frame to the return address on the stack, or -1.
size_t js_vm_locate(ljs_script *s, uintptr_t address, uintptr_t function, intptr_t depth, uintptr_t *out, size_t limit) {
  struct vm_block *b = vm_find((void *)((char *)s + JIT_CHUNKS), address);
  if (!b || !b->places || b->places->frames[0].function != function) return 0;
  uint32_t at, pc, frame;
  if (!vm_place(b->places, address - (uintptr_t)b->start, &at, &pc, &frame)) return 0;
  if (depth >= 0) {
#ifdef __aarch64__
    // Follow the stack pointer up to the call. The callee keeps the return address in its frame.
    for (const uint32_t *w = (uint32_t *)(b->start + at), *end = (uint32_t *)address; w < end; w++) {
      if ((*w & 0xff8003ff) == 0xd10003ff) depth -= (*w >> 10 & 0xfff) << (*w >> 22 & 1) * 12;
      else if ((*w & 0xff8003ff) == 0x910003ff) depth += (*w >> 10 & 0xfff) << (*w >> 22 & 1) * 12;
      else if ((*w & 0x3fa007e0) == 0x380007e0) depth += (int32_t)(*w << 11) >> 23;            // [sp],n or [sp,n]!
      else if ((*w & 0x3e8003e0) == 0x288003e0) depth += ((int32_t)(*w << 10) >> 25) * (*w >> 31 || *w >> 30 & 1 ? 8 : 4);
    }
    if (depth <= 0 || depth > 256) return 0;
#else
    if (depth != 8) return 0;
#endif
  }
  return vm_chain(b->places, pc, frame, out, limit);
}

#ifdef LJS_VM_OPT_DEBUG
ENGINE_ABI int js_vm_opt_allow(void) {
  static unsigned count;
  const char *max = getenv("LJS_JIT_MAX");
  return !max || ++count <= strtoul(max, NULL, 10);
}

ENGINE_ABI void js_vm_opt_exit(unsigned id, unsigned pc, size_t offset, unsigned op) {
  fprintf(stderr, "tier 2 exit pc=%u op=%u node=%u source=%zu\n", pc, op, id, offset);
}

ENGINE_ABI void js_vm_try_code(size_t offset, size_t optimized) {
  fprintf(stderr, "%s try %s\n", optimized ? "tier 2" : "baseline", offset ? "loop" : "function");
}

ENGINE_ABI void js_vm_opt_fail(unsigned pc, unsigned op, unsigned count,
    const uint16_t *code, const uint16_t *end, const uint8_t *sizes, size_t inner, size_t offset) {
  fprintf(stderr, "tier 2 skipped pc=%u op=%u nodes=%u source=%zu", pc, op, count, offset);
  if (inner) fprintf(stderr, " callee=%zu", inner - 1);
  fputc('\n', stderr);
  if (!getenv("LJS_JIT_BYTECODE")) return;
  for (const uint16_t *p = code; p < end; ) {
    fprintf(stderr, "%5td  %u", (p - code) * 2, *p);
    unsigned len = sizes[*p++] / 2;
    for (unsigned i = 0; i < len && p < end; i++) fprintf(stderr, " %d", (int16_t)*p++);
    fputc('\n', stderr);
  }
}

ENGINE_ABI void js_vm_opt_dump(const uint32_t *nodes, unsigned id, const uint32_t *intervals, int loop,
    const uint32_t *code, const uint32_t *end, size_t offset) {
  fprintf(stderr, "tier 2 %s source=%zu\n", loop ? "loop" : "function", offset);
  if (getenv("LJS_JIT_CODE")) {
    for (; code < end; code++) fprintf(stderr, ".long 0x%08x\n", *code);
  }
  if (!getenv("LJS_JIT_DUMP")) return;
  for (; id; id = nodes[id * 8 + 7]) {
    const uint32_t *n = nodes + id * 8, *v = intervals + id * 4;
    fprintf(stderr, "%%%u op=%u rep=%u reg=%u (%u %u %u) imm=%x%08x snap=%u end=%u move=%u\n",
      id, n[0] & 255, n[0] >> 8 & 255, n[0] >> 24, n[1], n[2], n[3], n[5], n[4], n[6], v[0], v[1]);
  }
}
#endif

static void module_forget(ljs_script *s);

ENGINE_ABI intptr_t js_import_code(ljs_script *s, const ljs_module *module) {
  if (strlen(module->source) > LJS_MAX_SOURCE) return LJS_LIMIT;
  int status = PLACED(js_compile_import)(s, module);
  // The caller drops the new modules.
  if (status) module_forget(s);
  return status;
}

#define REALM_WORD(s, offset) (*(uintptr_t *)((char *)(s) + (offset)))

// Mappings of Wasm modules, instances, memories, tables and globals. The JS
// collector marks the ones in use (wasm_js_gc.inc) and frees the others.
struct wasm_map {
  size_t size, code_size;
  char *code;
  struct wasm_map *link;
  size_t charge;
  unsigned kind, live;
  _Alignas(16) unsigned char data[];
};

struct wasm_group {
  struct wasm_group *next;
  size_t id;
  struct wasm_group *more;
  unsigned bucket, first;
  unsigned count, size;
};

struct wasm_state {
  struct wasm_map **maps;
  size_t count, capacity;
  uintptr_t low, high;
  size_t charge, budget;
  struct wasm_group *groups;
  ljs_script *script;
};

_Static_assert(offsetof(struct wasm_map, data) == WASM_MAP_DATA &&
  offsetof(struct wasm_map, link) == WASM_MAP_DATA + MAP_LINK &&
  offsetof(struct wasm_map, kind) == WASM_MAP_DATA + MAP_KIND &&
  offsetof(struct wasm_map, live) == WASM_MAP_DATA + MAP_LIVE, "Wasm mapping layout");
_Static_assert(offsetof(struct wasm_state, maps) == MapItems && offsetof(struct wasm_state, count) == MapCount &&
  offsetof(struct wasm_state, low) == MapLow && offsetof(struct wasm_state, high) == MapHigh &&
  offsetof(struct wasm_state, charge) == MapCharge && offsetof(struct wasm_state, budget) == MapBudget &&
  offsetof(struct wasm_state, script) == WASM_POOL, "Wasm state layout");

// What a module was made from, for other scripts. The first two fields are the options.
struct wasm_source {
  size_t builtins;
  const char *strings;  // module name of the string constants, or NULL
  const unsigned char *bytes;
  size_t length;
};

#define WASM_BUDGET ((size_t)64 << 20)

static void *wasm_reserve(size_t size) {
  void *p = map_pages(size, PROT_READ | PROT_WRITE, MAP_FLAGS);
  return p == MAP_FAILED ? NULL : p;
}

// SCRATCH bytes come before the mapping.
static struct wasm_map *wasm_map(size_t size, size_t scratch) {
  char *p = wasm_reserve((size += sizeof(struct wasm_map)) + scratch);
  if (!p) return NULL;
  struct wasm_map *map = (void *)(p + scratch);
  map->size = size;
  return map;
}

static void wasm_release(struct wasm_map *map) {
  if (map->code_size) release_code(map->code, map->code_size, 0);
  munmap(map, map->size);
}

static struct wasm_state *wasm_state(ljs_script *s) {
  struct wasm_state **state = (void *)((char *)s + WASM_STATE);
  if (!*state && (*state = wasm_reserve(WASM_STATE_SIZE))) {
    (*state)->script = s;
    (*state)->budget = WASM_BUDGET;
  }
  return *state;
}

static void wasm_bounds(struct wasm_state *w) {
  struct wasm_map *last = w->count ? w->maps[w->count - 1] : NULL;
  w->low = last ? (uintptr_t)w->maps[0] : 0;
  w->high = last ? (uintptr_t)last + last->size : 0;
}

// Give the mapping to the script. BYTES is the memory it is likely to touch.
static void *wasm_own(struct wasm_state *w, struct wasm_map *map, unsigned kind, size_t bytes) {
  if (w->count == w->capacity) {
    size_t capacity = w->capacity ? w->capacity * 2 : 64;
    struct wasm_map **maps = realloc(w->maps, capacity * sizeof *maps);
    if (!maps) {
      wasm_release(map);
      return NULL;
    }
    w->maps = maps;
    w->capacity = capacity;
  }
  size_t low = 0, high = w->count;
  while (low < high) {
    size_t middle = (low + high) / 2;
    if (w->maps[middle] < map) low = middle + 1;
    else high = middle;
  }
  memmove(w->maps + low + 1, w->maps + low, (w->count++ - low) * sizeof *w->maps);
  w->maps[low] = map;
  wasm_bounds(w);
  map->kind = kind;
  // Address space is limited too, so count a small part of it.
  map->charge = bytes + (map->size >> 12);
  w->charge += map->charge;
  return map->data;
}

// Keep the module's new type groups. They outlive it because the ids in
// other modules depend on them.
static int wasm_publish(struct wasm_state *w, unsigned char *module) {
  char *root = (char *)w;
  for (struct wasm_group *g = *(struct wasm_group **)(module + TypeNew); g; g = g->more) {
    struct wasm_group *copy = malloc(g->size);
    if (!copy) return LJS_LIMIT;
    memcpy(copy, g, g->size);
    struct wasm_group **bucket = (void *)(root + g->bucket);
    copy->next = *bucket;
    *bucket = copy;
    copy->more = w->groups;
    w->groups = copy;
  }
  return LJS_OK;
}

// An access behind the code of a module must fault.
static int guard_page(char *p, size_t size) {
#ifdef __APPLE__
  return mmap(p, size, PROT_NONE, MAP_FLAGS | MAP_FIXED, -1, 0) != MAP_FAILED;
#else
  return !mprotect(p, size, PROT_NONE);
#endif
}

#define AT(base, field) (*(unsigned char **)((base) + (field)))
#define COUNT(module, field) ((size_t)*(const unsigned *)((module) + (field)))

// Entry counts and sizes of the sections by id. The parser rejects a section
// whose count is above its size or its limit before it stores any entry.
struct wasm_sections {
  size_t count[14], size[14];
};

static void wasm_scan(struct wasm_sections *s, const unsigned char *p, const unsigned char *end) {
  for (p += 8; p < end; ) {
    unsigned id = *p++;
    size_t n[2];
    const unsigned char *body = NULL;
    for (int i = 0; i < 2; i++) {
      n[i] = 0;
      for (unsigned shift = 0; p < end && shift < 35; shift += 7) {
        n[i] |= (size_t)(*p & 127) << shift;
        if (*p++ < 128) break;
      }
      if (!i) body = p;
    }
    if (id >= 14 || n[0] > (size_t)(end - body)) return;
    size_t count = n[1] < n[0] ? n[1] : n[0];
    if (count > WASM_MAX_COUNT) count = WASM_MAX_COUNT;
    if (count > s->count[id]) s->count[id] = count;
    if (n[0] > s->size[id]) s->size[id] = n[0];
    p = body + n[0];
  }
}

// Reserve SIZE bytes for the table whose address goes to FIELD of the header.
static size_t wasm_place(unsigned char *base, unsigned field, size_t at, size_t size) {
  if (base) AT(base, field) = base + at;
  return (at + size + 15) & -16;
}

// Place the tables of a module. Return the offset of its copy of the bytes.
static size_t wasm_module_layout(unsigned char *m, const struct wasm_sections *s) {
  // Recursion groups hold any number of types of at least two bytes.
  size_t types = s->size[1] / 2, imports = s->count[2];
  size_t globals = imports + s->count[6], at = VmTypes + 32 * types;
  at = wasm_place(m, AtFuncs, at, 32 * (imports + s->count[3]));
  at = wasm_place(m, AtTypeInfo, at, 8 * types);
  at = wasm_place(m, AtTypeIds, at, 8 * types);
  at = wasm_place(m, AtSupers, at, (size_t)types << SuperShift);
  at = wasm_place(m, AtStubs, at, StubSize * types);
  at = wasm_place(m, AtImports, at, 48 * imports);
  at = wasm_place(m, AtTables, at, 64 * (imports + s->count[4]));
  at = wasm_place(m, AtGlobals, at, 16 * globals);
  at = wasm_place(m, AtGlobalTypes, at, 8 * globals);
  at = wasm_place(m, AtTags, at, 8 * (imports + s->count[13]));
  at = wasm_place(m, AtExports, at, 8 * (s->count[7] + 1));
  // At most half the slots of this power of two are in use.
  at = wasm_place(m, AtNames, at, 64 * s->count[7]);
  at = wasm_place(m, AtElements, at, 32 * s->count[9]);
  at = wasm_place(m, AtSegments, at, 24 * s->count[11]);
  at = wasm_place(m, ElementPool, at, 8 * s->size[9]);
  if (m) AT(m, ElementEnd) = AT(m, ElementPool);
  return at;
}

// Place the tables of an instance. The guest stack comes last.
static size_t wasm_instance_layout(unsigned char *p, const unsigned char *m) {
  size_t globals = COUNT(m, ModuleGlobals), at = VmGlobals + 16 * globals;
  // Compiled code computes the address of a table from the number of globals.
  at = wasm_place(p, AtTables, at, 64 * COUNT(m, ModuleTables));
  at = wasm_place(p, AtBindings, at, ((size_t)COUNT(m, ModuleImports) << BindShift));
  at = wasm_place(p, AtMemories, at, 8 * COUNT(m, ModuleMemories));
  at = wasm_place(p, AtGlobalObjects, at, 8 * globals);
  at = wasm_place(p, AtTagObjects, at, 8 * COUNT(m, ModuleTags));
  at = wasm_place(p, AtElements, at, 32 * COUNT(m, ModuleElements));
  at = wasm_place(p, AtSegments, at, 16 * COUNT(m, ModuleData));
  at = wasm_place(p, AtFuncs, at, 32 * COUNT(m, ModuleFuncs));
  at = wasm_place(p, AtItems, at, (size_t)(AT(m, ElementEnd) - AT(m, ElementPool)));
  if (p) AT(p, AtStackLimit) = p + at + WASM_STACK;
  return wasm_place(p, AtStack, at, 0);
}

__attribute__((visibility("hidden")))
ENGINE_ABI int js_wasm_compile(ljs_script *s, const void *bytes, size_t length, void **out, const struct wasm_source *options) {
  if (length < 8) return LJS_INVALID;
  // Guest references can cross realms, so all realms share one type table.
  struct wasm_state *w = wasm_state(s), *types = wasm_state(*(ljs_script **)((char *)s + REALM_ROOT));
  struct wasm_sections sections = {0};
  wasm_scan(&sections, bytes, (const unsigned char *)bytes + length);
  // Type groups, constant expressions and catch clauses expand into aligned records.
  size_t at = wasm_module_layout(NULL, &sections), pool = (at + length + 15) & -16;
  size_t text = options->strings ? strlen(options->strings) + 1 : 0, end = pool + 32 * length;
  struct wasm_map *map = w && types ? wasm_map(end + sizeof(struct wasm_source) + text, WASM_SCRATCH) : NULL;
  if (!map) return LJS_LIMIT;
  unsigned char *module = map->data;
  wasm_module_layout(module, &sections);
  AT(module, TypePool) = module + pool;
  void *copy = memcpy(module + at, bytes, length);
  struct wasm_source *source = (void *)(module + end);
  *source = (struct wasm_source){options->builtins, NULL, copy, length};
  if (text) source->strings = memcpy(source + 1, options->strings, text);
  if (out) *(void **)(module + WASM_PREVIOUS) = types;
  size_t page = (size_t)sysconf(_SC_PAGESIZE);
  char *code = map->code = jit_begin(WASM_CODE_SIZE + page);
  int status = LJS_LIMIT;
  if (code) map->code_size = WASM_CODE_SIZE + page;
  if (code && guard_page(code + WASM_CODE_SIZE, page)) {
    *(char **)(module + WASM_POOL) = code;
    *(char **)(module + WASM_CODE_END) = code;
    status = PLACED(js_wasm_parse)(module, copy, length, source);
    char *end = *(char **)(module + WASM_CODE_END);
    status = jit_end(code, end, status);
    // Only parsing writes code. Return the unused address space.
    size_t used = (end - code + page - 1) & ~(page - 1);
    if (!status && !release_code(code, map->code_size, used)) map->code_size = used;
  }
  if (status || !out) {
    if (code) release_code(code, map->code_size, 0);
    munmap((char *)map - WASM_SCRATCH, WASM_SCRATCH + map->size);
    return status;
  }
  munmap((char *)map - WASM_SCRATCH, WASM_SCRATCH);
  status = wasm_publish(types, module);
  if (status) wasm_release(map);
  else if (!(*out = wasm_own(w, map, MAP_PLAIN, map->code_size + 8 * length + 0x10000))) status = LJS_LIMIT;
  return status;
}

__attribute__((visibility("hidden")))
ENGINE_ABI void *js_wasm_alloc(ljs_script *s, size_t size, unsigned kind, size_t bytes) {
  struct wasm_state *w = wasm_state(s);
  struct wasm_map *map = w ? wasm_map(size, 0) : NULL;
  return map ? wasm_own(w, map, kind, bytes + 0x10000) : NULL;
}

// The last mapping of W that starts below ADDRESS, or NULL.
static struct wasm_map *wasm_find(const struct wasm_state *w, uintptr_t address) {
  size_t low = 0, high = w ? w->count : 0;
  while (low < high) {
    size_t middle = (low + high) / 2;
    if ((uintptr_t)w->maps[middle] < address) low = middle + 1;
    else high = middle;
  }
  return low ? w->maps[low - 1] : NULL;
}

// Return the first word of the mapping that BUFFER owns, or NULL if its bytes
// are in its cell, belong to the host or came from another realm.
__attribute__((visibility("hidden")))
ENGINE_ABI void *js_buffer_map(ljs_script *s, char *buffer) {
  struct wasm_map *map = wasm_find(*(struct wasm_state **)((char *)s + WASM_STATE), REALM_WORD(buffer, TB_DATA));
  return map && map->kind == MAP_BUFFER && *(char **)map->data == buffer ? map->data : NULL;
}

// Let MAP, which has the address of host memory, belong to BUFFER. The cell of the
// buffer has room for one word of data that it does not use.
__attribute__((visibility("hidden")))
void js_buffer_lend(char *buffer, uintptr_t *map) {
  map[0] = (uintptr_t)buffer;
  REALM_WORD(buffer, TB_DATA) = map[1];
  REALM_WORD(buffer, TB_BYTES) = (uintptr_t)map;
}

// The same as js_buffer_map for a buffer over memory of the host. The word can be data
// of any other buffer, so it only counts if it is the address of a mapping.
__attribute__((visibility("hidden")))
ENGINE_ABI void *js_buffer_external(ljs_script *s, char *buffer) {
  uintptr_t word = REALM_WORD(buffer, TB_BYTES);
  struct wasm_map *map = wasm_find(*(struct wasm_state **)((char *)s + WASM_STATE), word);
  return map && (uintptr_t)map->data == word && map->kind == MAP_EXTERNAL && *(char **)map->data == buffer ?
    map->data : NULL;
}

__attribute__((visibility("hidden")))
ENGINE_ABI void *js_wasm_instance(ljs_script *s, unsigned char *module) {
  size_t used = wasm_instance_layout(NULL, module);
  unsigned char *p = js_wasm_alloc(s, used + WASM_STACK + WASM_STACK_MARGIN, MAP_INSTANCE, used);
  if (!p) return NULL;
  wasm_instance_layout(p, module);
  AT(p, VmNext) = AT(p, AtStack);
  AT(p, VmModule) = module;
  AT(p, VmSupers) = AT(module, AtSupers);
  *(ljs_script **)(p + WASM_POOL) = s;
  *(struct wasm_state **)(p + VmOwner) = wasm_state(s);
  return p;
}

// What scripts of several threads can use: the memory of a SharedArrayBuffer or of a
// Wasm memory, or the source of a Wasm module. Each script that has some of it, and
// the host, holds references.
struct ljs_shared {
  size_t refs, size;  // atomic
  size_t max;
  ljs_shared *owner;  // SHARED_VIEW: a SharedArrayBuffer over this Wasm memory
  int growable, kind;
  _Alignas(16) char data[];
};
_Static_assert(offsetof(struct ljs_shared, size) == SHARED_HEAD + SHARED_LENGTH &&
  offsetof(struct ljs_shared, data) <= SHARED_HEAD, "shared memory layout");
#define SHARED_DATA(m) ((char *)(m) + SHARED_HEAD)
#define SHARED_OF(data) ((ljs_shared *)((char *)(data) - SHARED_HEAD))

static void shared_drop(ljs_shared *m) {
  if (__atomic_sub_fetch(&m->refs, 1, __ATOMIC_ACQ_REL)) return;
  if (m->kind == SHARED_VIEW) shared_drop(m->owner);
  if (m->kind == SHARED_MEMORY) munmap(m, m->size);
  else free(m);
}

static ljs_shared *shared_new(int kind, size_t size, size_t max, size_t bytes) {
  ljs_shared *m = calloc(1, SHARED_HEAD + bytes);
  if (m) *m = (ljs_shared){.refs = 1, .size = size, .max = max, .kind = kind};
  return m;
}

int js_shared_kind(const ljs_shared *m) {
  return m->kind;
}

// Zeroed memory for the new BUFFER. The second word of the result is its address.
ENGINE_ABI void *js_shared_alloc(ljs_script *s, size_t max, char *buffer) {
  uintptr_t *map = js_wasm_alloc(s, 24, MAP_COMMON, max);
  if (!map) return NULL;
  // An empty map is not live, so the next collection frees it.
  ljs_shared *m = shared_new(SHARED_BUFFER, REALM_WORD(buffer, TB_SIZE), max, max);
  if (!m) return NULL;
  m->growable = REALM_WORD(buffer, TB_FLAGS) & 1;
  map[1] = (uintptr_t)SHARED_DATA(m);
  map[2] = (uintptr_t)m;
  return map;
}

// Replace the memory of a new BUFFER. SHARED gets one more reference.
void js_shared_adopt(ljs_script *s, char *buffer, ljs_shared *shared) {
  struct wasm_state *w = wasm_state(s);
  uintptr_t *at = (uintptr_t *)(buffer + TB_DATA);
  for (size_t i = 0; i < w->count; i++) {
    uintptr_t *map = (uintptr_t *)w->maps[i]->data;
    if (w->maps[i]->kind != MAP_COMMON || map[1] != *at) continue;
    shared_drop((ljs_shared *)map[2]);
    ljs_reshare(shared);
    map[1] = *at = (uintptr_t)(shared->kind == SHARED_VIEW ? SHARED_DATA(shared->owner) + MemBytes : SHARED_DATA(shared));
    map[2] = (uintptr_t)shared;
    w->maps[i]->charge += shared->max;
    w->charge += shared->max;
    REALM_WORD(buffer, TB_SIZE) = __atomic_load_n(&shared->size, __ATOMIC_ACQUIRE);
    REALM_WORD(buffer, TB_MAX) = shared->max;
    REALM_WORD(buffer, TB_FLAGS) = shared->growable;
    return;
  }
}

// A handle for the record in SHARED, or for a new shared memory with this descriptor.
__attribute__((visibility("hidden")))
ENGINE_ABI void *js_shared_memory(ljs_script *s, const char *spec, ljs_shared *shared) {
  if (shared) ljs_reshare(shared);
  else {
    size_t size = SHARED_HEAD + MemBytes + ((size_t)*(const uint32_t *)(spec + MaxPages) << 16);
    if (!(shared = wasm_reserve(size))) return NULL;
    *shared = (ljs_shared){.refs = 1, .size = size, .kind = SHARED_MEMORY};
    char *record = memcpy(SHARED_DATA(shared), spec, Memory);
    REALM_WORD(record, Memory) = (uintptr_t)record + MemBytes;
  }
  char *record = SHARED_DATA(shared);
  size_t pages = __atomic_load_n((uint32_t *)(record + Pages), __ATOMIC_ACQUIRE);
  char *handle = js_wasm_alloc(s, MemBytes, MAP_MEMORY, pages << 16);
  if (!handle) {
    shared_drop(shared);
    return NULL;
  }
  REALM_WORD(handle, MemState) = REALM_WORD(s, WASM_STATE);
  REALM_WORD(handle, MemRecord) = (uintptr_t)record;
  REALM_WORD(handle, MemShared) = (uintptr_t)shared;
  return handle;
}

// Compile the module again. Its code has type ids and addresses of one script.
__attribute__((visibility("hidden")))
ENGINE_ABI void *js_shared_module(ljs_script *s, ljs_shared *shared) {
  const struct wasm_source *source = (void *)SHARED_DATA(shared);
  void *module;
  return js_wasm_compile(s, source->bytes, source->length, &module, source) ? NULL : module;
}

#ifdef __x86_64__
__attribute__((force_align_arg_pointer))
#endif
ENGINE_ABI int js_shared_grow(void *data, size_t size) {
  ljs_shared *m = SHARED_OF(data);
  size_t now = __atomic_load_n(&m->size, __ATOMIC_ACQUIRE);
  while (now <= size)
    if (__atomic_compare_exchange_n(&m->size, &now, size, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) return 1;
  return 0;
}

static ljs_shared *share_module(const char *module) {
  const struct wasm_source *from = *(struct wasm_source **)(module + WASM_OPTIONS);
  size_t text = from->strings ? strlen(from->strings) + 1 : 0;
  ljs_shared *m = shared_new(SHARED_MODULE, 0, 0, sizeof *from + from->length + text);
  if (!m) return NULL;
  struct wasm_source *to = (void *)SHARED_DATA(m);
  *to = *from;
  to->bytes = memcpy(to + 1, from->bytes, from->length);
  if (text) to->strings = memcpy((char *)(to + 1) + from->length, from->strings, text);
  return m;
}

ljs_shared *ljs_share(ljs_script *s, const ljs_value *value) {
  if (!s || !value || !value->data) return NULL;
  if (value->type == LJS_OBJECT) {
    uintptr_t v = (uintptr_t)value->data;
    if (v < ObjTag || v >= BoxTag) return NULL;
    const char *cell = (const char *)(v & 0xffffffffffff);
    uintptr_t kind = REALM_WORD(cell, OBJ_KIND);
    if (kind != WasmModule && kind != WasmMemory) return NULL;
    const char *guest = (const char *)REALM_WORD(cell, WASM_POINTER);
    if (kind == WasmModule) return share_module(guest);
    ljs_shared *m = (ljs_shared *)REALM_WORD(guest, MemShared);
    if (m) ljs_reshare(m);
    return m;
  }
  if (value->type != LJS_BYTES) return NULL;
  for (ljs_script *r = (void *)REALM_WORD(s, REALM_ROOT); r; r = (void *)REALM_WORD(r, REALM_NEXT)) {
    struct wasm_state *w = (void *)REALM_WORD(r, WASM_STATE);
    for (size_t i = 0; w && i < w->count; i++) {
      uintptr_t *map = (uintptr_t *)w->maps[i]->data;
      ljs_shared *m = NULL;
      if (w->maps[i]->kind == MAP_COMMON && map[1] == (uintptr_t)value->data) {
        m = (ljs_shared *)map[2];
        if (m->kind == SHARED_VIEW && m->size != value->length) m = m->owner;
      } else if (w->maps[i]->kind == MAP_MEMORY && (m = (ljs_shared *)REALM_WORD(map, MemShared)) &&
          SHARED_DATA(m) + MemBytes != value->data) m = NULL;
      if (!m) continue;
      if (m->kind == SHARED_MEMORY) {
        // The buffer keeps its length when the memory grows.
        ljs_shared *view = shared_new(SHARED_VIEW, value->length, value->length, 0);
        if (!view) return NULL;
        view->owner = m;
        ljs_reshare(m);
        return view;
      }
      ljs_reshare(m);
      return m;
    }
  }
  return NULL;
}

void ljs_reshare(ljs_shared *shared) {
  __atomic_add_fetch(&shared->refs, 1, __ATOMIC_RELAXED);
}

void ljs_unshare(ljs_shared *shared) {
  if (shared) shared_drop(shared);
}

static void wasm_drop(ljs_script *s, struct wasm_map *map) {
  uintptr_t *data = (uintptr_t *)map->data;
  if (map->kind == MAP_EXTERNAL) js_host_release(s, (void *)data[1]);
  ljs_shared *shared = map->kind == MAP_COMMON ? (void *)data[2] :
    map->kind == MAP_MEMORY ? (void *)REALM_WORD(data, MemShared) : NULL;
  if (shared) shared_drop(shared);
  wasm_release(map);
}

// Free the mappings that the last mark did not reach.
#ifdef __x86_64__
__attribute__((force_align_arg_pointer))
#endif
__attribute__((visibility("hidden")))
ENGINE_ABI void js_wasm_release(struct wasm_state *w) {
  char **at = (void *)((char *)w + VmPrevious);
  while (*at) {
    struct wasm_map *map = (void *)(*at - WASM_MAP_DATA);
    if (map->live) at = (void *)(*at + VmPrevious);
    else *at = *(char **)(*at + VmPrevious);
  }
  size_t count = 0, charge = 0;
  for (size_t i = 0; i < w->count; i++) {
    struct wasm_map *map = w->maps[i];
    if (map->live || map->kind == MAP_HEAP) {
      map->live = 0;
      charge += map->charge;
      w->maps[count++] = map;
    } else {
      wasm_drop(w->script, map);
    }
  }
  w->count = count;
  wasm_bounds(w);
  w->charge = 0;
  w->budget = charge < WASM_BUDGET ? WASM_BUDGET : charge > WASM_BUDGET * 64 ? WASM_BUDGET * 64 : charge;
}

size_t js_wasm_bytes(ljs_script *s) {
  struct wasm_state *w = *(struct wasm_state **)((char *)s + WASM_STATE);
  size_t bytes = 0;
  for (size_t i = 0; w && i < w->count; i++) bytes += w->maps[i]->charge;
  return bytes;
}

#if POOL_COPY
__attribute__((visibility("hidden"))) void js_copy_drop(ljs_script *s);
#endif

static void free_code(ljs_script *s) {
#if POOL_COPY
  js_copy_drop(s);
#endif
#ifdef __aarch64__
  free_records(s);
#endif
#ifdef __x86_64__
  void **sites = (void *)((char *)s + CACHE_SITES);
  free(*sites);
  *sites = NULL;
#endif
  void **workspace = (void *)((char *)s + ARENA_CACHE);
  if (*workspace) {
    munmap(*workspace, ARENA_SIZE);
    *workspace = NULL;
  }
  struct wasm_state **state = (void *)((char *)s + WASM_STATE), *w = *state;
  if (!w) return;
  for (size_t i = 0; i < w->count; i++) {
    wasm_drop(s, w->maps[i]);
  }
  for (struct wasm_group *g = w->groups; g; ) {
    struct wasm_group *more = g->more;
    free(g);
    g = more;
  }
  free(w->maps);
  munmap(w, WASM_STATE_SIZE);
  *state = NULL;
}

#define REALM_SPAN SCRIPT_MAPPING
#define REALM_GIBS 4  // a realm reaches into this many GiB at most

// Say if the cell at tag I has no references.
static inline int is_leaf(const unsigned char *tags, size_t i) {
  return ((const uint64_t *)(tags + POOL_LEAF))[i >> 8] >> (i >> 2 & 63) & 1;
}

// A major mark does not scan the realms that scripts made up front. It scans one when it
// finds a word that points into it or its guests, and frees the ones that it never reached.
struct realm_trace {
  uintptr_t low, high;
  uintptr_t guest_low, guest_high;  // around the guests of waiting realms
  ljs_script *root;
  ljs_script *found;  // reached but not scanned, through REALM_LINK
  // Waiting realms by address in GiB. Two realms cannot start in the same GiB.
  ljs_script *map[1 << 17];
  // Realms of createRealm share objects. Caches and machine code of the others can
  // keep addresses of a dead one, so its range stays reserved.
  int crossing;
  uintptr_t *retired;
  size_t retired_count, retired_capacity;
  unsigned char seen[POOL_TAGS / 8];  // one bit for each block that was scanned
};

_Static_assert(REALM_SPAN > 1 << 30 && REALM_SPAN <= (size_t)(REALM_GIBS - 1) << 30, "realm map");
_Static_assert(REALM_TRACER + 8 <= ARENA_CACHE, "realm state");

// Find the waiting realm that WORD points into.
static inline ljs_script **realm_at(struct realm_trace *t, uintptr_t word) {
  word &= 0x7fffffffffff;
  if (word - t->low >= t->high - t->low) return NULL;
  for (size_t i = word >> 30, n = 0; n < REALM_GIBS && n <= i; n++)
    if (t->map[i - n] && word - (uintptr_t)t->map[i - n] < REALM_SPAN) return &t->map[i - n];
  return NULL;
}

static void realm_reach(struct realm_trace *t, ljs_script *r) {
  t->map[(uintptr_t)r >> 30] = NULL;
  REALM_WORD(r, REALM_STATE) = REALM_LIVE;
  REALM_WORD(r, REALM_LINK) = (uintptr_t)t->found;
  t->found = r;
}

// Reach the waiting realm with a guest at ADDRESS.
static void realm_guest(struct realm_trace *t, uintptr_t address) {
  for (ljs_script *r = t->root; r; r = (void *)REALM_WORD(r, REALM_NEXT)) {
    if (REALM_WORD(r, REALM_STATE) != REALM_WAITING) continue;
    struct wasm_map *map = wasm_find((void *)REALM_WORD(r, WASM_STATE), address + 1);
    if (map && address - (uintptr_t)map < map->size) realm_reach(t, r);
  }
}

static void realm_words(struct realm_trace *t, const char *p, const char *end, size_t step) {
  uintptr_t guests = t->guest_low, guest_span = t->guest_high - guests;
  for (; p + 8 <= end; p += step) {
    uintptr_t word;
    memcpy(&word, p, sizeof word);
    if (word - guests < guest_span) realm_guest(t, word);
    ljs_script **at = realm_at(t, word);
    if (at) realm_reach(t, *at);
  }
}

// The same areas as Lpool_roots, and Lrealm_roots without the cells of the pool. Then what
// can refer to the memory of a realm outside its pool: layouts have names of the code that
// added a field, and machine code watches prototypes.
static void realm_scan(struct realm_trace *t, ljs_script *s) {
  char *p = (char *)s, *start = (char *)REALM_WORD(s, POOL_START);
  // Skip the realm list, compiler state that can refer to an unmapped arena,
  // and POOL_TAG_BASE, which only looks like an address.
  static const unsigned spans[][2] = {
    {0, REALM_NEXT}, {REALM_NEXT + 8, ARENA}, {RT_DISPATCH, GEN_WITH}, {COMPILE_LAZY, ARENA_TOP},
    {ARENA_TOP + 8, PARSE_ARROWS}, {PARSE_ARROWS + 16, POOL_TAG_BASE}, {POOL_TAG_BASE + 8, HEADER_BYTES},
  };
  for (size_t i = 0; i < sizeof spans / sizeof *spans; i++) realm_words(t, p + spans[i][0], p + spans[i][1], 8);
  realm_words(t, p + SYMBOLS, (char *)REALM_WORD(s, NEXT_NAME), 8);
  realm_words(t, p + GLOBALS, p + GLOBALS + REALM_WORD(s, SLOTS) + 8, 8);
  // The first two words of the string area are its own bounds.
  realm_words(t, p + STRINGS + 16, (char *)REALM_WORD(s, STRINGS), 1);
  if (REALM_WORD(s, MODULE_HOST)) realm_words(t, p + COMPILED_START, (char *)REALM_WORD(s, COMPILED_END), 1);
  for (struct vm_cell *cell = (void *)REALM_WORD(s, JIT_PROTO_CELLS); cell; cell = cell->next)
    realm_words(t, (char *)&cell->object, (char *)(&cell->object + 1), 8);
  // A realm whose first script was stopped before it ran has no pool.
  if (!start) return;
  realm_words(t, (char *)REALM_WORD(s, SHAPE_BASE), (char *)REALM_WORD(s, SHAPE_NEXT), 8);
  realm_words(t, start + POOL_SPACE, (char *)REALM_WORD(s, HEAP), 1);
}

// Scan the blocks that the mark of S reached since the last call.
static void realm_blocks(struct realm_trace *t, ljs_script *s) {
  char *start = (char *)REALM_WORD(s, POOL_START);
  const unsigned char *tags = (void *)REALM_WORD(s, POOL_MARK);
  size_t count = (REALM_WORD(s, POOL_FRESH) - (uintptr_t)start) / 8;
  for (size_t i = 0; i < count; i += 8) {
    uint64_t marks;
    memcpy(&marks, tags + i, sizeof marks);
    marks &= 0x8080808080808080;
    if (!marks) continue;
    unsigned bits = marks * 0x0002040810204081 >> 56 & ~t->seen[i / 8];
    t->seen[i / 8] |= bits;
    for (; bits; bits &= bits - 1) {
      size_t block = i + __builtin_ctz(bits), size = tags[block] & 127;
      if (is_leaf(tags, block)) continue;
      char *p = start + block * 8;
      if (size == 127) size = *(uint32_t *)p;
      realm_words(t, p, p + size * 8, 8);
    }
  }
}

#ifdef __x86_64__
#define REALM_CALL ENGINE_ABI __attribute__((visibility("hidden"), force_align_arg_pointer))
#else
#define REALM_CALL ENGINE_ABI __attribute__((visibility("hidden")))
#endif

#ifdef __x86_64__
// Caches in bytecode that hold the property list of one object.
struct cache_sites {
  size_t count;
  uintptr_t at[0x10000];
};

// Clear these caches in all realms of the group. A mark of one frees the code of others.
REALM_CALL void js_forget_sites(ljs_script *s) {
  for (s = *(ljs_script **)((char *)s + REALM_ROOT); s; s = *(ljs_script **)((char *)s + REALM_NEXT)) {
    struct cache_sites *sites = *(void **)((char *)s + CACHE_SITES);
    if (!sites) continue;
    for (size_t i = 0; i < sites->count; i++) memset((char *)sites->at[i] + 16, 0, 32);
    sites->count = 0;
  }
}

REALM_CALL void js_cache_site(ljs_script *s, uintptr_t at) {
  struct cache_sites **sites = (void *)((char *)s + CACHE_SITES);
  if (!*sites && !(*sites = calloc(1, sizeof **sites))) return;
  // The caller still uses the entry at AT.
  if ((*sites)->count == sizeof (*sites)->at / sizeof *(*sites)->at) js_forget_sites(s);
  (*sites)->at[(*sites)->count++] = at;
}
#endif

// Set or clear the bits of POOL_LEAF for the cells from FROM to TO.
REALM_CALL void js_leaf(ljs_script *s, uintptr_t from, uintptr_t to, uintptr_t set) {
  uintptr_t start = REALM_WORD(s, POOL_START);
  uint64_t *map = (void *)(REALM_WORD(s, POOL_MARK) + POOL_LEAF);
  for (size_t i = (from - start) / 32, end = (to - start) / 32; i < end; i = (i | 63) + 1) {
    uint64_t bits = ~0ull << (i & 63);
    if (end - (i & ~63ull) < 64) bits &= (1ull << (end & 63)) - 1;
    map[i / 64] = set ? map[i / 64] | bits : map[i / 64] & ~bits;
  }
}

// See GC_SHARE. PAUSE is the time of the mark that found LIVE bytes.
REALM_CALL size_t js_gc_budget(ljs_script *s, size_t live, uint64_t pause) {
  size_t low = live / 4 + GC_MIN_BUDGET, high = live / 2 + GC_GROWTH;
  if (low > live * 4) low = live * 4;
  if (high > live * 4) high = live * 4;
  if (low < GC_MIN_BUDGET) low = GC_MIN_BUDGET;
  if (high < GC_MAX_BUDGET) high = GC_MAX_BUDGET;
  double work = (double)REALM_WORD(s, GC_OPENED) * pause / (REALM_WORD(s, GC_TICKS) + 1) * GC_SHARE;
  return work < low ? low : work < high ? (size_t)work : high;
}

#if POOL_COPY
// A copy-on-write copy of all realms of a group, which other threads mark for one
// of them. The assembly in gc_copy_arm64.inc uses the first fields.
struct copy_range { uintptr_t from, to; size_t bytes; };  // bytes: 1 for packed words
struct heap_copy {
  uintptr_t script, start, size, tags, data;
  struct copy_range *roots;
  size_t root_count;
  struct { uintptr_t object, slot; } *code;
  size_t code_count, live;
  uintptr_t weak;
  ljs_script *owner;
  uintptr_t *stack;
  size_t root_capacity, code_capacity, count;
  uint64_t ticks;
  dispatch_semaphore_t done;
  struct { uintptr_t from, to; } realms[];
};

_Static_assert(offsetof(struct heap_copy, tags) == COPY_TAGS && offsetof(struct heap_copy, data) == COPY_DATA &&
  offsetof(struct heap_copy, roots) == COPY_ROOTS && offsetof(struct heap_copy, code) == COPY_CODE &&
  offsetof(struct heap_copy, live) == COPY_LIVE && offsetof(struct heap_copy, weak) == COPY_WEAK, "heap copy layout");

// The tags, then the areas behind them that Lpool_roots and the workers use.
#define COPY_WORK POOL_AREAS

extern void js_copy_mark(struct heap_copy *c) __attribute__((visibility("hidden")));

static uint64_t ticks(void) {
  return __builtin_arm_rsr64("cntvct_el0");
}

static void copy_root(struct heap_copy *c, uintptr_t from, uintptr_t to, size_t bytes) {
  if (from >= to) return;
  if (c->root_count == c->root_capacity) {
    c->root_capacity = c->root_capacity ? c->root_capacity * 2 : 256;
    c->roots = realloc(c->roots, c->root_capacity * sizeof *c->roots);
    if (!c->roots) abort();
  }
  c->roots[c->root_count++] = (struct copy_range){from, to, bytes};
}

static void copy_code(struct heap_copy *c, uintptr_t object, uintptr_t slot) {
  if ((object & 0x7fffffffffff) - c->start >= c->size) return;
  if (c->code_count == c->code_capacity) {
    c->code_capacity = c->code_capacity ? c->code_capacity * 2 : 256;
    c->code = realloc(c->code, c->code_capacity * sizeof *c->code);
    if (!c->code) abort();
  }
  c->code[c->code_count].object = object;
  c->code[c->code_count++].slot = slot;
}

static void copy_words(struct heap_copy *c, uintptr_t from, size_t count) {
  for (; count--; from += 8) copy_code(c, REALM_WORD(from, 0), 0);
}

static void copy_table(struct heap_copy *c, uintptr_t table) {
  copy_words(c, table, 8);
  copy_words(c, REALM_WORD(table, TableData), REALM_WORD(table, TableSize));
}

// What a guest of Wasm refers to. A copy does not have its mapping. The same words as in Lwasm_mapping.
static void copy_guest(struct heap_copy *c, struct wasm_map *map) {
  uintptr_t p = (uintptr_t)map->data;
  if (map->kind == MAP_TABLE) copy_table(c, p);
  else if (map->kind == MAP_GLOBAL) copy_words(c, p, GLOBAL_BYTES / 8);
  else if (map->kind == MAP_MEMORY) copy_words(c, p + MemBuffer, (MemObject + 8 - MemBuffer) / 8);
  unsigned char *module = map->kind == MAP_INSTANCE ? (void *)REALM_WORD(p, VmModule) : NULL;
  if (!module) return;
  size_t imports = COUNT(module, ImportGlobals), tables = COUNT(module, ModuleTables), elements = COUNT(module, ModuleElements);
  copy_words(c, REALM_WORD(p, AtMemories), COUNT(module, ModuleMemories));
  copy_words(c, REALM_WORD(p, AtBindings), COUNT(module, ModuleImports) << (BindShift - 3));
  copy_words(c, p + VmGlobals, COUNT(module, ModuleGlobals) << (GlobalShift - 3));
  copy_words(c, REALM_WORD(p, AtGlobalObjects), COUNT(module, ModuleGlobals));
  copy_words(c, REALM_WORD(p, AtTagObjects), COUNT(module, ModuleTags));
  copy_words(c, REALM_WORD(p, AtFuncs), COUNT(module, ModuleFuncs) * 4);
  copy_words(c, p + VmAnchor, (VmException + 8 - VmAnchor) / 8);
  uintptr_t stack = REALM_WORD(p, AtStack), end = REALM_WORD(p, VmNext);
  if (stack < end) copy_words(c, stack, (end - stack) / 8);
  for (size_t i = 0; i < imports; i++) {
    uintptr_t slot = REALM_WORD(p, VmGlobals + (i << GlobalShift));
    if (slot) copy_words(c, slot, 1);
  }
  for (size_t i = 0; i < tables; i++) copy_table(c, REALM_WORD(p, AtTables) + i * 64);
  for (size_t i = 0; i < elements; i++) {
    uintptr_t element = REALM_WORD(p, AtElements) + i * 32;
    copy_words(c, REALM_WORD(element, 0), REALM_WORD(element, 8));
  }
}

static void copy_unmap(uintptr_t from, size_t size) {
  mach_vm_deallocate(mach_task_self(), from, size);
}

static void copy_free(void *data) {
  struct heap_copy *c = data;
  for (size_t i = 0; i < c->count; i++) copy_unmap(c->realms[i].to, SCRIPT_BYTES);
  munmap((void *)c->tags, COPY_WORK);
  dispatch_release(c->done);
  free(c->roots);
  free(c->code);
  free(c->stack);
  free(c);
}

// Add the live blocks of another realm. P is its copy and DELTA the way to it.
static void copy_pool(struct heap_copy *c, uintptr_t p, uintptr_t delta) {
  uintptr_t start = REALM_WORD(p, POOL_START) + delta, sweep = REALM_WORD(p, POOL_SWEEP), run = 0;
  const unsigned char *tags = (void *)(REALM_WORD(p, POOL_MARK) + delta);
  size_t count = (REALM_WORD(p, POOL_FRESH) + delta - start) / 8, swept = sweep ? sweep + delta - (uintptr_t)tags : count;
  size_t i = 0;
  while (i < count) {
    size_t size = tags[i] & 127;
    if (size && (tags[i] & 128 || i < swept) && !is_leaf(tags, i)) {
      if (!run) run = start + i * 8;
      i += size == 127 ? *(uint32_t *)(start + i * 8) : size;
      continue;
    }
    if (run) copy_root(c, run, start + i * 8, 8);
    run = 0;
    uint64_t word;
    if (!size && i + 8 <= count && (memcpy(&word, tags + i, 8), !word)) i += 8;
    else i++;
  }
  if (run) copy_root(c, run, start + i * 8, 8);
}

#define MERGE_STEP 0x100000

struct merge { uint8_t *tags; const uint8_t *marks; size_t count; };

static void copy_tags(void *data, size_t step) {
  struct merge *m = data;
  size_t i = step * MERGE_STEP;
  memcpy(m->tags + i, m->marks + i, m->count - i < MERGE_STEP ? m->count - i : MERGE_STEP);
}

// The same roots as Lpool_roots and Lwasm_roots.
static void copy_mark(void *data) {
  struct heap_copy *c = data;
  uint64_t from = ticks();
  uintptr_t tags = REALM_WORD(c->script, POOL_MARK) + c->script - (uintptr_t)c->owner;
  struct merge m = {(uint8_t *)c->tags, (uint8_t *)tags, c->size / 8};
  dispatch_apply_f((m.count + MERGE_STEP - 1) / MERGE_STEP, DISPATCH_APPLY_AUTO, &m, copy_tags);
  memcpy((char *)c->tags + POOL_LEAF, (char *)tags + POOL_LEAF, c->size / 256 + 8);
  // The script changes tags whenever it allocates. Let it have these pages again.
  uintptr_t page = getpagesize(), first = (tags + page - 1) & -page, end = (tags + c->size / 8) & -page;
  if (first < end) mmap((void *)first, end - first, PROT_NONE, MAP_FLAGS | MAP_FIXED, -1, 0);
  for (size_t i = 0; i < c->count; i++) {
    uintptr_t p = c->realms[i].to, delta = p - c->realms[i].from, names = REALM_WORD(p, STAGED_NAMES);
    if (names < REALM_WORD(p, NEXT_NAME)) names = REALM_WORD(p, NEXT_NAME);
    copy_root(c, p, p + HEADER_BYTES, 8);
    copy_root(c, p + GLOBALS, p + GLOBALS + REALM_WORD(p, SLOTS) + 8, 8);
    copy_root(c, p + SYMBOLS, names + delta, 8);
    copy_root(c, p + STRINGS, REALM_WORD(p, STRINGS) + delta, 1);
    if (REALM_WORD(p, MODULE_HOST)) copy_root(c, p + COMPILED_START, REALM_WORD(p, COMPILED_END) + delta, 1);
    uintptr_t start = REALM_WORD(p, POOL_START);
    if (!start) continue;
    copy_root(c, start + delta + POOL_SPACE, REALM_WORD(p, HEAP) + delta, 1);
    if (p != c->script && REALM_WORD(p, POOL_FREE) != UINTPTR_MAX) copy_pool(c, p, delta);
  }
  js_copy_mark(c);
  // Take the page faults of copy_merge.
  tags = REALM_WORD(c->script, POOL_MARK);
  for (size_t i = 0; i < c->size / 8; i += page) __atomic_fetch_or((char *)tags + i, 0, __ATOMIC_RELAXED);
  c->ticks = ticks() - from;
  // The next request for a run of the pool finishes the mark.
  __atomic_store_n(&REALM_WORD(c->owner, GC_COPY_AT), 1, __ATOMIC_RELAXED);
  dispatch_semaphore_signal(c->done);
}

// Say if the marks of a copy are enough for the pool of S: all realms are strong
// roots, and Wasm has no heap of its own.
static int copy_allowed(ljs_script *s) {
  for (ljs_script *r = (void *)REALM_WORD(s, REALM_ROOT); r; r = (void *)REALM_WORD(r, REALM_NEXT)) {
    if (REALM_WORD(r, REALM_STATE)) return 0;
    uintptr_t w = REALM_WORD(r, WASM_STATE);
    if (w && REALM_WORD(w, GcBase)) return 0;
  }
  return REALM_WORD(s, POOL_STATE) <= POOL_MARKED;
}

// How much the script can allocate until it waits for the mark. Free runs count too.
static size_t copy_room(ljs_script *s) {
  size_t room = (REALM_WORD(s, POOL_FRESH) - REALM_WORD(s, POOL_START)) / 2;
  size_t used = REALM_WORD(s, POOL_LIVE) + REALM_WORD(s, POOL_USED) + 4 * GC_RECLAIM;
  size_t rest = used < POOL_BYTES ? POOL_BYTES - used : 0;
  room = room < GC_MAX_BUDGET ? GC_MAX_BUDGET : room > GC_GROWTH ? GC_GROWTH : room;
  return room < rest ? room : rest;
}

// Say if a copy is worth its cost for a script that needs a mark after SPENT ticks. The first
// write to each page after the copy costs about 1 us. Let that take up to 3% of the time, or
// 12% if the script would stop for more than 20 ms.
static int copy_pays(ljs_script *s, uint64_t spent) {
  size_t live = REALM_WORD(s, POOL_LIVE), pages = (REALM_WORD(s, POOL_FRESH) - REALM_WORD(s, POOL_START)) / getpagesize();
  return live >= GC_COPY &&
    spent / (__builtin_arm_rsr64("cntfrq_el0") / 1000000) >= pages * (live < GC_PARALLEL ? 30 : 8);
}

REALM_CALL int js_copy_ready(ljs_script *s) {
  if (!copy_pays(s, ticks() - REALM_WORD(s, GC_CLOCK)) || copy_room(s) < GC_MAX_BUDGET) return 0;
  // Only a mark that stops the script frees cycles between realms.
  if (REALM_WORD(REALM_WORD(s, REALM_ROOT), REALM_NEXT) &&
      REALM_WORD(s, POOL_LIVE) > 2 * REALM_WORD(s, FULL_LIVE) + GC_MAX_BUDGET) return 0;
  return copy_allowed(s);
}

// After a mark: start the next one while the pool still has room for what the script does meanwhile.
REALM_CALL void js_copy_plan(ljs_script *s) {
  size_t at = 0, step = 0, used = REALM_WORD(s, POOL_USED);
  if (copy_pays(s, REALM_WORD(s, GC_TICKS))) {
    size_t live = REALM_WORD(s, POOL_LIVE), budget = REALM_WORD(s, POOL_BUDGET), opened = REALM_WORD(s, GC_COPY_OPENED);
    size_t rest = REALM_WORD(s, POOL_FRESH) - REALM_WORD(s, POOL_START) - live, most = POOL_BYTES - 8 * GC_RECLAIM - live;
    at = rest > budget ? rest : budget;
    if (at > most) at = most;
    opened += opened / 4 + 2 * GC_RECLAIM;
    at = at > opened + budget / 2 ? at - opened : budget / 2;
    // Complete the sweep, 1 MB for each step, in the first half of the time until then.
    if (at > used) step = (at - used) / 2 / ((rest + live) / 0x100000 + 1) + 1;
  }
  REALM_WORD(s, GC_COPY_AT) = at;
  REALM_WORD(s, GC_SWEEP_AT) = used + step;
  REALM_WORD(s, GC_SWEEP_STEP) = step;
}

REALM_CALL int js_copy_begin(ljs_script *s, const char *sp, const char *top) {
  ljs_script *root = (void *)REALM_WORD(s, REALM_ROOT);
  size_t count = 0;
  for (ljs_script *r = root; r; r = (void *)REALM_WORD(r, REALM_NEXT)) count++;
  struct heap_copy *c = calloc(1, sizeof *c + count * sizeof *c->realms);
  if (!c) return 0;
  c->owner = s;
  c->start = REALM_WORD(s, POOL_START);
  c->size = REALM_WORD(s, POOL_FRESH) - c->start;
  c->done = dispatch_semaphore_create(0);
  void *work = mmap(NULL, COPY_WORK, PROT_READ | PROT_WRITE, MAP_FLAGS, -1, 0);
  c->tags = work == MAP_FAILED ? 0 : (uintptr_t)work;
  c->stack = malloc(top - sp);
  if (!c->tags || !c->stack) goto fail;
  memcpy(c->stack, sp, top - sp);
  copy_root(c, (uintptr_t)c->stack, (uintptr_t)c->stack + (top - sp), 8);
  for (ljs_script *r = root; r; r = (void *)REALM_WORD(r, REALM_NEXT)) {
    mach_vm_address_t to = 0;
    vm_prot_t now, most;
    if (mach_vm_remap(mach_task_self(), &to, SCRIPT_BYTES, 0, VM_FLAGS_ANYWHERE, mach_task_self(),
                      (uintptr_t)r, 1, &now, &most, VM_INHERIT_NONE)) goto fail;
    c->realms[c->count].from = (uintptr_t)r;
    c->realms[c->count++].to = to;
    if (r == s) {
      c->script = to;
      c->data = c->start - (uintptr_t)r + to;
    }
    // Code outside the pool is live. The objects of other code wait for its function.
    struct vm_code *m = (void *)((char *)r + JIT_CHUNKS);
    for (struct vm_cell *cell = (void *)REALM_WORD(r, JIT_PROTO_CELLS); cell; cell = cell->next) {
      if ((cell->object & 0x7fffffffffff) - c->start >= c->size) continue;
      if (r != s) copy_code(c, cell->object, 0);
      for (struct vm_user *u = cell->users; r == s && u; u = u->next)
        copy_code(c, cell->object, (uintptr_t)u->code->slot - c->start < c->size ? (uintptr_t)u->code->slot : 0);
    }
    if (r != s)
      for (struct vm_chunk *chunk = m->chunks; chunk; chunk = chunk->next)
        for (struct vm_block *b = chunk->blocks; b; b = b->next) copy_code(c, (uintptr_t)b->slot, 0);
    struct wasm_state *w = (void *)REALM_WORD(r, WASM_STATE);
    for (size_t i = 0; w && i < w->count; i++) copy_guest(c, w->maps[i]);
  }
  // Free space must not keep the first cell in it.
  static const unsigned clear[] = {POOL_TOP, POOL_END, POOL_SMALL, POOL_LARGE, POOL_LARGE_END, TEXT_TOP, TEXT_END, POOL_COLD, POOL_SPARE, POOL_GAP, POOL_FREE, POOL_WEAK};
  for (size_t i = 0; i < sizeof clear / sizeof *clear; i++) REALM_WORD(c->script, clear[i]) = 0;
  REALM_WORD(c->script, WEAK_EPOCH) = REALM_WORD(root, WEAK_EPOCH);
  REALM_WORD(c->script, POOL_WAIT) = c->tags + WAIT_END;
  // Objects of code that is live for sure are roots.
  for (size_t i = 0; i < c->code_count; i++)
    if (!c->code[i].slot) copy_root(c, (uintptr_t)&c->code[i].object, (uintptr_t)(&c->code[i].object + 1), 8);
  uint64_t now = ticks();
  REALM_WORD(s, GC_TICKS) = now - REALM_WORD(s, GC_CLOCK);
  REALM_WORD(s, GC_CLOCK) = now;
  REALM_WORD(s, POOL_BUDGET) = copy_room(s);
  REALM_WORD(s, GC_COPY_AT) = REALM_WORD(s, POOL_BUDGET) / 4;
  REALM_WORD(s, GC_OPENED) = REALM_WORD(s, POOL_USED);
  REALM_WORD(s, POOL_USED) = 0;
  REALM_WORD(s, HEAP_COPY) = (uintptr_t)c;
  dispatch_async_f(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), c, copy_mark);
  return 1;
fail:
  copy_free(c);
  return 0;
}

// The script has opened a quarter of the room for this mark. Slow it down instead of a
// long stop at the end. Return 1 to finish the mark.
REALM_CALL int js_copy_pace(ljs_script *s) {
  struct heap_copy *c = (void *)REALM_WORD(s, HEAP_COPY);
  dispatch_time_t end = DISPATCH_TIME_FOREVER;
  // Spread the time of the mark, about 1 ns for 2 live bytes, over the other runs of 64 KB.
  if (REALM_WORD(s, POOL_USED) < REALM_WORD(s, POOL_BUDGET))
    end = dispatch_time(DISPATCH_TIME_NOW, (int64_t)(REALM_WORD(s, POOL_LIVE) / (REALM_WORD(s, POOL_BUDGET) >> 15) / 3));
  if (dispatch_semaphore_wait(c->done, end)) return 0;
  dispatch_semaphore_signal(c->done);
  return 1;
}

// Wait for the threads and drop their marks.
REALM_CALL void js_copy_drop(ljs_script *s) {
  struct heap_copy *c = (void *)REALM_WORD(s, HEAP_COPY);
  if (!c) return;
  dispatch_semaphore_wait(c->done, DISPATCH_TIME_FOREVER);
  REALM_WORD(s, HEAP_COPY) = 0;
  REALM_WORD(s, GC_COPY_AT) = 0;
  // The next mark takes the work since the last one into account.
  REALM_WORD(s, POOL_USED) += REALM_WORD(s, GC_OPENED);
  REALM_WORD(s, GC_CLOCK) -= REALM_WORD(s, GC_TICKS);
  dispatch_async_f(dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), c, copy_free);
}

// Move the marks of the copy to the pool. Also mark blocks that the copy does not have.
static void copy_merge(void *data, size_t step) {
  struct merge *m = data;
  size_t i = step * MERGE_STEP, end = i + MERGE_STEP < m->count ? i + MERGE_STEP : m->count;
  uint8x16_t bit = vdupq_n_u8(128);
  for (; i < end; i += 16) {
    uint8x16_t tags = vld1q_u8(m->tags + i), marks = vld1q_u8(m->marks + i);
    uint8x16_t fresh = vbicq_u8(vtstq_u8(tags, tags), vtstq_u8(marks, marks));
    uint8x16_t all = vorrq_u8(tags, vandq_u8(vorrq_u8(marks, fresh), bit));
    vst1q_u8(m->tags + i, all);
  }
}

// Move the marks of a finished copy to the pool of S. Return the live bytes, or 0 if the
// script has to stop for a new mark.
REALM_CALL size_t js_copy_end(ljs_script *s, const uintptr_t *sp, const uintptr_t *top) {
  struct heap_copy *c = (void *)REALM_WORD(s, HEAP_COPY);
  size_t used = REALM_WORD(s, POOL_FRESH) - c->start;
  dispatch_semaphore_wait(c->done, DISPATCH_TIME_FOREVER);
  if (!copy_allowed(s)) {
    dispatch_semaphore_signal(c->done);
    return 0;
  }
  uintptr_t delta = c->data - c->start;
  // The script can have read a weak reference after the copy.
  uint64_t *end = (void *)(c->tags + WAIT_END), *head = (void *)REALM_WORD(c->script, POOL_WAIT);
  for (uint64_t *seen = end; head != seen; ) {
    c->root_count = 0;
    for (uint64_t *k = head; k != seen; k += 2) {
      uintptr_t ref = c->data + *k * 8;
      if (!(*k >> 32) && REALM_WORD(ref - delta, 40) != REALM_WORD(ref, 40)) copy_root(c, ref - delta + 32, ref - delta + 40, 8);
    }
    seen = head;
    if (c->root_count) js_copy_mark(c);
    head = (void *)REALM_WORD(c->script, POOL_WAIT);
  }
  REALM_WORD(s, POOL_WAIT) = REALM_WORD(s, POOL_MARK) + WAIT_END - (end - head) * 8;
  memcpy((void *)REALM_WORD(s, POOL_WAIT), head, (end - head) * 8);
  struct merge m = {(uint8_t *)REALM_WORD(s, POOL_MARK), (uint8_t *)c->tags, used / 8};
  size_t steps = (m.count + MERGE_STEP - 1) / MERGE_STEP;
  if (steps > 2) dispatch_apply_f(steps, DISPATCH_APPLY_AUTO, &m, copy_merge);
  else for (size_t i = 0; i < steps; i++) copy_merge(&m, i);
  // Lcode_trace does this for other marks.
  struct vm_code *code = (void *)((char *)s + JIT_CHUNKS);
  for (struct vm_chunk *chunk = code->chunks; chunk; chunk = chunk->next)
    for (struct vm_block *b = chunk->blocks; b; b = b->next) {
      size_t at = ((uintptr_t)b->slot - c->start) / 8;
      if (at < m.count) {
        while (at && !m.tags[at]) at--;
        b->live = m.tags[at] >> 7;
      } else {
        b->live = 1;
      }
    }
  // A native function can still use the memory of a buffer that lost it. Only a mark that
  // stops the script frees guests.
  struct wasm_state *w = (void *)REALM_WORD(s, WASM_STATE);
  for (; w && w->count && sp < top; sp++) {
    if (*sp - w->low >= w->high - w->low) continue;
    struct wasm_map *map = wasm_find(w, *sp);
    if (map) map->live = 1;
  }
  for (size_t i = 0; w && i < w->count; i++)
    if (w->maps[i]->kind < MAP_BUFFER) w->maps[i]->live = 1;
  REALM_WORD(s, GC_CLOCK) = ticks() - c->ticks;
  REALM_WORD(s, HEAP_COPY) = 0;
  REALM_WORD(s, GC_COPY_AT) = 0;
  REALM_WORD(s, GC_COPY_OPENED) = REALM_WORD(s, POOL_USED);
  size_t live = c->live;
  dispatch_async_f(dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), c, copy_free);
  return live ? live : 8;
}
#endif

#if POOL_WORKERS && !POOL_COPY
// The number of CPUs that this process can use.
static size_t cpu_count(void) {
  cpu_set_t cpus;
  return sched_getaffinity(0, sizeof cpus, &cpus) ? 1 : CPU_COUNT(&cpus);
}

// Like dispatch_apply_f: call WORK once for each index below COUNT, in as many threads as
// there are CPUs. The threads end with the mark, which takes much longer than their start.
struct apply {
  void (*work)(void *, size_t);
  void *data;
  size_t count, next;
};

static void *apply_run(void *data) {
  struct apply *a = data;
  for (size_t i; (i = __atomic_fetch_add(&a->next, 1, __ATOMIC_RELAXED)) < a->count; ) a->work(a->data, i);
  return NULL;
}

REALM_CALL void js_apply(size_t count, void *data, void (*work)(void *, size_t)) {
  struct apply a = {work, data, count, 0};
  pthread_t threads[POOL_WORKERS - 1];
  size_t started = 0;
  size_t most = cpu_count();
  if (most > count) most = count;
  if (most > POOL_WORKERS) most = POOL_WORKERS;
  pthread_attr_t attr;
  if (most > 1 && !pthread_attr_init(&attr)) {
    pthread_attr_setstacksize(&attr, 0x40000);
    // The handlers of the host must not run in these threads.
    sigset_t all, old;
    sigfillset(&all);
    pthread_sigmask(SIG_SETMASK, &all, &old);
    while (started < most - 1 && !pthread_create(&threads[started], &attr, apply_run, &a)) started++;
    pthread_sigmask(SIG_SETMASK, &old, NULL);
    pthread_attr_destroy(&attr);
  }
  apply_run(&a);
  while (started) pthread_join(threads[--started], NULL);
}
#endif

#define REFS_STEP 0x80000 // tags that one call of refs_scan reads
#define REFS_BATCH 1024
#define REFS_WORD (UINTPTR_MAX >> 17)  // the address in a value. The bit above it marks ropes.

// The words in the pool of another realm that can refer to what a mark collects.
struct refs {
  const uint8_t *tags, *sweep;
  char *pool;
  size_t count;
  uintptr_t low, span, guests, guest_span;  // pools and guest mappings
  uintptr_t own;  // a realm whose addresses do not count, or 0
  struct realm_trace *trace;
  pthread_mutex_t lock;
  uintptr_t *found;  // the first word is the end
  size_t used, room;
  int failed;
};

static void refs_add(struct refs *r, const uintptr_t *words, size_t count) {
  pthread_mutex_lock(&r->lock);
  if (r->used + count > r->room) {
    size_t room = 2 * r->room + REFS_BATCH;
    uintptr_t *found = realloc(r->found, room * 8);
    if (found) r->found = found, r->room = room;
    else r->failed = 1;
  }
  if (!r->failed) {
    memcpy(r->found + r->used, words, count * 8);
    r->used += count;
  }
  pthread_mutex_unlock(&r->lock);
}

static int refs_begin(struct refs *r) {
  pthread_mutex_init(&r->lock, NULL);
  r->found = malloc(REFS_BATCH * 8);
  r->used = 1;
  r->room = REFS_BATCH;
  return r->found != NULL;
}

static uintptr_t *refs_end(struct refs *r) {
  pthread_mutex_destroy(&r->lock);
  if (r->failed) {
    free(r->found);
    return NULL;
  }
  *r->found = (uintptr_t)(r->found + r->used);
  return r->found;
}

static inline int refs_match(const struct refs *r, uintptr_t word) {
  uintptr_t address = word & REFS_WORD;
  if (r->own && address - r->own < REALM_SPAN) return 0;
  struct realm_trace *t = r->trace;
  return address - r->low < r->span || word - r->guests < r->guest_span ||
    (t && (word - t->guest_low < t->guest_high - t->guest_low || realm_at(t, word)));
}

// Only the first word of a block has a tag.
static void refs_scan(void *data, size_t step) {
  struct refs *r = data;
  uintptr_t batch[REFS_BATCH], seen[256] = {0};
#ifdef __aarch64__
  uintptr_t low = r->low, span = r->span, guests = r->guests, guest_span = r->guest_span;
  int slow = r->trace || r->own;
#endif
  size_t n = 0, i = step * REFS_STEP, end = i + REFS_STEP < r->count ? i + REFS_STEP : r->count;
  while (i < end) {
    uint8_t tag = r->tags[i];
    if (!tag) {
      uint64_t next;
      i++;
      while (i + 8 <= end && (memcpy(&next, r->tags + i, 8), !next)) i += 8;
      continue;
    }
    // Join the live cells up to the next gap. The sweep has not freed the dead cells from
    // its position on.
    const uintptr_t *p = (void *)(r->pool + i * 8), *stop = p;
    do {
      size_t size = tag & 127;
      if (size == 127) size = *(const uint32_t *)stop;
      int live = (tag & 128 || !r->sweep || r->tags + i < r->sweep) && !is_leaf(r->tags, i);
      i += size;
      if (!live) break;
      stop += size;
    } while (i < end && (tag = r->tags[i]));
    for (; p < stop; p++) {
#ifdef __aarch64__
      // Skip four words at a time.
      uint64x2_t mask = vdupq_n_u64(REFS_WORD), from = vdupq_n_u64(low), size = vdupq_n_u64(span);
      uint64x2_t from2 = vdupq_n_u64(guests), size2 = vdupq_n_u64(guest_span);
      for (; !slow && p + 4 <= stop; p += 4) {
        uint64x2_t a = vld1q_u64((const uint64_t *)p), b = vld1q_u64((const uint64_t *)p + 2);
        uint64x2_t hit = vorrq_u64(vcltq_u64(vsubq_u64(vandq_u64(a, mask), from), size), vcltq_u64(vsubq_u64(vandq_u64(b, mask), from), size));
        hit = vorrq_u64(hit, vorrq_u64(vcltq_u64(vsubq_u64(a, from2), size2), vcltq_u64(vsubq_u64(b, from2), size2)));
        if (vmaxvq_u32(vreinterpretq_u32_u64(hit))) break;
      }
      if (p == stop) break;
#endif
      uintptr_t word = *p;
      if (!refs_match(r, word) || seen[word >> 3 & 255] == word) continue;
      seen[word >> 3 & 255] = word;
      batch[n++] = word;
      if (n == REFS_BATCH) refs_add(r, batch, n), n = 0;
    }
  }
  if (n) refs_add(r, batch, n);
}

// List the words in the live cells of the pool of K that R asks for. The first word is the
// end of the list. The caller frees it. Return NULL if there is no memory.
static uintptr_t *refs_find(struct refs r, ljs_script *k) {
  uintptr_t start = REALM_WORD(k, POOL_START);
  r.tags = (void *)REALM_WORD(k, POOL_MARK);
  r.sweep = (void *)REALM_WORD(k, POOL_SWEEP);
  r.pool = (char *)start;
  r.count = (REALM_WORD(k, POOL_FRESH) - start) / 8;
  if (!refs_begin(&r)) return NULL;
  size_t steps = (r.count + REFS_STEP - 1) / REFS_STEP;
#if POOL_COPY
  if (steps > 1) dispatch_apply_f(steps, DISPATCH_APPLY_AUTO, &r, refs_scan);
  else
#elif POOL_WORKERS
  if (steps * REFS_STEP * 8 >= GC_PARALLEL) js_apply(steps, &r, refs_scan);
  else
#endif
  for (size_t i = 0; i < steps; i++) refs_scan(&r, i);
  return refs_end(&r);
}

// While ljs_gc marks one realm after another, it keeps the words of each pool that point
// out of its realm. Else each mark would scan all other pools again. The words of a pool
// only change when its own realm is marked, or when a job of another realm follows its last one.
struct realm_group {
  uintptr_t low, high, guest_low, guest_high;  // around all realms and their guests
  uintptr_t job;  // JOBS_TAIL at the last request
  size_t count, at;
  struct group_pool {
    ljs_script *realm;
    size_t collections;  // GC_COUNT at the scan
    uintptr_t *words;    // of refs_find by address, without duplicates
  } pools[];
};

static int by_address(const void *a, const void *b) {
  uintptr_t x = *(const uintptr_t *)a, y = *(const uintptr_t *)b, p = x & REFS_WORD, q = y & REFS_WORD;
  return p == q ? (x > y) - (x < y) : p > q ? 1 : -1;
}

static void group_sort(uintptr_t *list) {
  uintptr_t *words = list + 1;
  size_t count = (uintptr_t *)*list - words, used = 0;
  qsort(words, count, sizeof *words, by_address);
  for (size_t i = 0; i < count; i++) if (!used || words[i] != words[used - 1]) words[used++] = words[i];
  *list = (uintptr_t)(words + used);
}

static void group_drop(struct group_pool *p) {
  free(p->words);
  p->words = NULL;
}

// All words in the pool of K that point to other realms or to any guests, or NULL without
// a group or memory.
static const uintptr_t *group_words(ljs_script *s, ljs_script *k) {
  uintptr_t root = REALM_WORD(s, REALM_ROOT);
  struct realm_group *g = (void *)REALM_WORD(root, REALM_GROUP);
  if (!g) return NULL;
  if (g->job != REALM_WORD(root, JOBS_TAIL)) {
    for (size_t i = 0; i < g->count; i++) if (g->job - (uintptr_t)g->pools[i].realm < REALM_SPAN) group_drop(g->pools + i);
    g->job = REALM_WORD(root, JOBS_TAIL);
  }
  for (size_t n = 0; n < g->count; n++, g->at = (g->at + 1) % g->count) {
    struct group_pool *p = g->pools + g->at;
    if (p->realm != k) continue;
    if (p->words && p->collections == REALM_WORD(k, GC_COUNT)) return p->words;
    group_drop(p);
    p->collections = REALM_WORD(k, GC_COUNT);
    p->words = refs_find((struct refs){.low = g->low, .span = g->high - g->low, .own = (uintptr_t)k,
      .guests = g->guest_low, .guest_span = g->guest_high - g->guest_low}, k);
    if (p->words) group_sort(p->words);
    return p->words;
  }
  return NULL;
}

// The first word in [LOW, HIGH) that points to ADDRESS or behind it
static const uintptr_t *group_bound(const uintptr_t *low, const uintptr_t *high, uintptr_t address) {
  while (low < high) {
    const uintptr_t *middle = low + (high - low) / 2;
    if ((*middle & REFS_WORD) < address) low = middle + 1;
    else high = middle;
  }
  return low;
}

static void group_add(struct refs *r, const uintptr_t *list, uintptr_t from, size_t span) {
  const uintptr_t *end = (const uintptr_t *)*list, *low = group_bound(list + 1, end, from);
  refs_add(r, low, group_bound(low, end, from + span) - low);
}

// List the words in the live cells of K that can point to the pool of S, to the guests in
// its state record W or to a waiting realm and its guests, as refs_find does.
REALM_CALL uintptr_t *js_realm_refs(ljs_script *s, ljs_script *k, struct wasm_state *w) {
  struct refs r = {.low = REALM_WORD(s, POOL_START), .trace = (void *)REALM_WORD(s, REALM_TRACE)};
  r.span = REALM_WORD(s, POOL_FRESH) - r.low;
  if (w) r.guests = w->low, r.guest_span = w->high - w->low;
  const uintptr_t *all = group_words(s, k);
  if (!all) return refs_find(r, k);
  if (!refs_begin(&r)) return NULL;
  if (r.trace) {
    for (const uintptr_t *p = all + 1; p < (const uintptr_t *)*all; p++) if (refs_match(&r, *p)) refs_add(&r, p, 1);
  } else {
    group_add(&r, all, r.low, r.span);
    group_add(&r, all, r.guests, r.guest_span);
  }
  return refs_end(&r);
}

REALM_CALL void js_refs_free(ljs_script *s, void *found) {
  (void)s;
  free(found);
}

// Without memory each mark scans the pools itself.
void js_group_begin(ljs_script *root) {
  size_t count = 0;
  for (ljs_script *r = root; r; r = (void *)REALM_WORD(r, REALM_NEXT)) count++;
  struct realm_group *g = count > 2 ? calloc(1, sizeof *g + count * sizeof *g->pools) : NULL;
  if (!g) return;
  g->low = g->guest_low = UINTPTR_MAX;
  g->job = REALM_WORD(root, JOBS_TAIL);
  for (ljs_script *r = root; r; r = (void *)REALM_WORD(r, REALM_NEXT)) {
    g->pools[g->count++].realm = r;
    if ((uintptr_t)r < g->low) g->low = (uintptr_t)r;
    if ((uintptr_t)r + REALM_SPAN > g->high) g->high = (uintptr_t)r + REALM_SPAN;
    struct wasm_state *w = (void *)REALM_WORD(r, WASM_STATE);
    if (!w || !w->count) continue;
    if (w->low < g->guest_low) g->guest_low = w->low;
    if (w->high > g->guest_high) g->guest_high = w->high;
  }
  if (g->guest_low > g->guest_high) g->guest_low = g->guest_high;
  REALM_WORD(root, REALM_GROUP) = (uintptr_t)g;
}

void js_group_end(ljs_script *root) {
  struct realm_group *g = (void *)REALM_WORD(root, REALM_GROUP);
  REALM_WORD(root, REALM_GROUP) = 0;
  for (size_t i = 0; g && i < g->count; i++) group_drop(g->pools + i);
  free(g);
}

static void free_script(ljs_script *s);

// Start to look for dead realms in the major mark of S.
REALM_CALL void js_realm_begin(ljs_script *s, const char *sp, const char *top) {
  ljs_script *root = (void *)REALM_WORD(s, REALM_ROOT);
  struct realm_trace *t = (void *)REALM_WORD(root, REALM_TRACER);
  // The setup of a new realm has its own stack. The callers' frames are not on it.
  if (!t || REALM_WORD(root, STACK_TOP) - (uintptr_t)top > LAUNCH_SPACE) return;
  t->low = t->guest_low = UINTPTR_MAX;
  t->high = t->guest_high = 0;
  t->found = NULL;
  t->root = root;
  for (ljs_script *r = root; r; r = (void *)REALM_WORD(r, REALM_NEXT)) {
    if (r == s || !REALM_WORD(r, REALM_STATE)) continue;
    REALM_WORD(r, REALM_STATE) = REALM_WAITING;
    t->map[(uintptr_t)r >> 30] = r;
    if ((uintptr_t)r < t->low) t->low = (uintptr_t)r;
    if ((uintptr_t)r + REALM_SPAN > t->high) t->high = (uintptr_t)r + REALM_SPAN;
    struct wasm_state *w = (void *)REALM_WORD(r, WASM_STATE);
    if (!w || !w->count) continue;
    if (w->low < t->guest_low) t->guest_low = w->low;
    if (w->high > t->guest_high) t->guest_high = w->high;
  }
  if (!t->high) return;
  if (t->guest_low > t->guest_high) t->guest_low = t->guest_high;
  REALM_WORD(s, REALM_TRACE) = (uintptr_t)t;
  memset(t->seen, 0, (REALM_WORD(s, POOL_FRESH) - REALM_WORD(s, POOL_START)) / 64 + 1);
  realm_words(t, sp, top, 8);
  // Realms that already wait are scanned when they are reached.
  for (ljs_script *r = root; r; r = (void *)REALM_WORD(r, REALM_NEXT))
    if (r == s || !REALM_WORD(r, REALM_STATE)) realm_scan(t, r);
}

REALM_CALL void js_realm_words(ljs_script *s, const char *p, const char *end) {
  realm_words((void *)REALM_WORD(s, REALM_TRACE), p, end, 8);
}

// Return the next realm that the mark must scan, or NULL.
REALM_CALL ljs_script *js_realm_next(ljs_script *s) {
  struct realm_trace *t = (void *)REALM_WORD(s, REALM_TRACE);
  if (!t->found) realm_blocks(t, s);
  ljs_script *r = t->found;
  if (r) {
    t->found = (void *)REALM_WORD(r, REALM_LINK);
    realm_scan(t, r);
  }
  return r;
}

// Free the realms that still wait. Return the charge of the others.
REALM_CALL size_t js_realm_end(ljs_script *s) {
  struct realm_trace *t = (void *)REALM_WORD(s, REALM_TRACE);
  REALM_WORD(s, REALM_TRACE) = 0;
  // Take their buffers off the list of buffers with several views.
  uintptr_t *link = &REALM_WORD(REALM_WORD(s, REALM_ROOT), VIEW_BUFFERS), next;
  if (*link) {
    js_shared_lock(s);
    while ((next = (intptr_t)*link < 0 ? ~*link : *link)) {
      if (realm_at(t, next)) *link = REALM_WORD(next, TB_LINK);
      else link = &REALM_WORD(next, TB_LINK);
    }
    js_shared_unlock(s);
  }
  size_t live = 0;
  ljs_script *root = (void *)REALM_WORD(s, REALM_ROOT);
  uintptr_t *at = &REALM_WORD(root, REALM_NEXT);
  js_host_lock(root);
  while (*at) {
    ljs_script *r = (void *)*at;
    if (REALM_WORD(r, REALM_STATE) == REALM_WAITING) {
      t->map[(uintptr_t)r >> 30] = NULL;
      *at = REALM_WORD(r, REALM_NEXT);
      free_script(r);
      continue;
    }
    if (REALM_WORD(r, REALM_STATE)) live += REALM_CHARGE;
    at = &REALM_WORD(r, REALM_NEXT);
  }
  js_host_unlock(root);
  return live;
}

ENGINE_ABI void *js_vm_arena(size_t size);

static int realm_tracer(ljs_script *root) {
  uintptr_t *trace = &REALM_WORD(root, REALM_TRACER);
  if (!*trace) *trace = (uintptr_t)js_vm_arena(sizeof(struct realm_trace));
  return *trace != 0;
}

// Give the pages of a realm back but keep its addresses reserved. Stale reads give zeros.
static void retire(struct realm_trace *t, char *base, size_t size) {
#ifdef _WIN32
  js_discard(base, size);
#else
  mmap(base, size, PROT_READ | PROT_WRITE, MAP_FLAGS | MAP_FIXED, -1, 0);
#endif
  if (t->retired_count == t->retired_capacity) {
    size_t capacity = t->retired_capacity ? t->retired_capacity * 2 : 16;
    uintptr_t *list = realloc(t->retired, capacity * sizeof *list);
    if (!list) return;
    t->retired = list;
    t->retired_capacity = capacity;
  }
  t->retired[t->retired_count++] = (uintptr_t)base;
}

static size_t realm_mapping(void) {
  return SCRIPT_MAPPING + STACK_SPACE + 2 * (size_t)sysconf(_SC_PAGESIZE);
}

static void free_realms(ljs_script *s) {
  ljs_script **head = (void *)((char *)s + REALM_NEXT);
  while (*head) {
    ljs_script *child = *head;
    *head = *(ljs_script **)((char *)child + REALM_NEXT);
    free_script(child);
  }
  struct realm_trace *t = (void *)REALM_WORD(s, REALM_TRACER);
  if (!t) return;
  for (size_t i = 0; i < t->retired_count; i++) munmap((void *)t->retired[i], realm_mapping());
  free(t->retired);
  munmap(t, sizeof *t);
  REALM_WORD(s, REALM_TRACER) = 0;
}

static void free_script(ljs_script *s) {
  if (*(void **)((char *)s + THREAD_GROUP)) js_threads_close(s, 1);
  ljs_script *root = (void *)REALM_WORD(s, REALM_ROOT);
  int child = root != s;
  // Machine code can watch prototypes of the other realms.
  vm_sweep(s, NULL, 0);
  if (!child) {
    js_profile_free(s);
    free_realms(s);
  }
  free((void *)REALM_WORD(s, HOST_NAME));
  free((void *)REALM_WORD(s, HOST_REFS));
  free_code(s);
  if (child) js_debug_forget(s);
  else {
    js_debug_free(s);
    js_host_free(s);
  }
  module_forget(s);
  free(*(void **)((char *)s + MODULE_HOST));
  struct regexp_code *m = (void *)((char *)s + REGEXP_CODE);
  if (m->base) release_code(m->base, REGEXP_BYTES, 0);
  char *base = (char *)s - sysconf(_SC_PAGESIZE);
  struct realm_trace *t = child ? (void *)REALM_WORD(root, REALM_TRACER) : NULL;
  if (t && t->crossing) retire(t, base, realm_mapping());
  else munmap(base, realm_mapping());
}

void ljs_free(ljs_script *s) {
  if (!s) return;
  ljs_script *root = (void *)REALM_WORD(s, REALM_ROOT);
  if (root == s) free_script(s);
  else if (realm_tracer(root)) {
    // From now on it is collected like a shadow realm.
    REALM_WORD(s, HOST_HELD) = 0;
    free((void *)REALM_WORD(s, HOST_REFS));
    REALM_WORD(s, HOST_REFS) = 0;
    REALM_WORD(s, REALM_STATE) = REALM_LIVE;
    // This can collect the realm.
    js_host_cancel(s);
  }
}

struct module_host {
  const ljs_module *root;
  ljs_loader load;
  void *context;
  size_t as_module;
  void *first, *last;
  size_t slots;
  ljs_module input;
  const char *prelude;
  // Hash of the module records by name, up to LAST_FOUND in their list.
  char **index, *last_found;
  size_t index_size, index_count;
  char name[];
};
_Static_assert(offsetof(struct module_host, prelude) == HOST_PRELUDE, "module host layout");

// The compile arena of the bytecode pipeline. Pages are committed on use.
ENGINE_ABI void *js_vm_arena(size_t size) {
  void *p = map_pages(size, PROT_READ | PROT_WRITE, MAP_FLAGS);
  return p == MAP_FAILED ? NULL : p;
}

ENGINE_ABI void js_vm_release(void *p, size_t size) {
  munmap(p, size);
}

// Clear a range and give its whole pages back to the system. macOS only
// takes them back at once if a new mapping replaces them.
#ifdef __x86_64__
__attribute__((force_align_arg_pointer))
#endif
ENGINE_ABI void js_release_pages(ljs_script *s, char *from, char *to) {
  (void)s;
  uintptr_t page = sysconf(_SC_PAGESIZE);
  char *start = (char *)(((uintptr_t)from + page - 1) & ~(page - 1));
  char *end = (char *)((uintptr_t)to & ~(page - 1));
#ifdef __APPLE__
  if (start < end && mmap(start, end - start, PROT_READ | PROT_WRITE, MAP_FLAGS | MAP_FIXED, -1, 0) != MAP_FAILED) {
#else
  if (start < end && !madvise(start, end - start, MADV_DONTNEED)) {
#endif
    memset(from, 0, start - from);
    memset(end, 0, to - end);
    return;
  }
  memset(from, 0, to - from);
}

// Larger arenas go back to the system instead of staying committed.
#define ARENA_KEEP (4 << 20)

// Only names, AST nodes and bytecode rely on zeroed storage.
ENGINE_ABI void js_vm_recycle(ljs_script *s, char *p, char *end) {
  char **cache = (void *)(REALM_WORD(s, REALM_ROOT) + ARENA_CACHE);
  if (*cache || end - p > ARENA_KEEP) {
    munmap(p, ARENA_SIZE);
    return;
  }
  memset(p + ARENA_HEAD, 0, end - p - ARENA_HEAD);
  *cache = p;
}

// The work area of the bytecode JIT. A thread keeps one mapping and clears
// what a compile used: a fresh mapping would fault on every page again.
#ifdef __aarch64__
#define JIT_ARENA_SIZE 0x10000000
#else
#define JIT_ARENA_SIZE 0x1000000
#endif

static pthread_key_t jit_key;
static int jit_key_error;

static void jit_release(void *p) {
  munmap(p, JIT_ARENA_SIZE);
}

static void jit_init(void) {
  jit_key_error = pthread_key_create(&jit_key, jit_release);
}

ENGINE_ABI void *js_jit_arena(void) {
  static pthread_once_t once = PTHREAD_ONCE_INIT;
  pthread_once(&once, jit_init);
  void *p = jit_key_error ? NULL : pthread_getspecific(jit_key);
  if (p && !pthread_setspecific(jit_key, NULL)) return p;
  return js_vm_arena(JIT_ARENA_SIZE);
}

ENGINE_ABI void js_jit_recycle(char *p, size_t head, char *values, char *values_end, char *arena, char *arena_end) {
  if (values_end - values + (arena_end - arena) > ARENA_KEEP || jit_key_error ||
      pthread_getspecific(jit_key) || pthread_setspecific(jit_key, p)) {
    jit_release(p);
    return;
  }
  memset(p, 0, head);
  memset(values, 0, values_end - values);
  memset(arena, 0, arena_end - arena);
}

// Give the idle work areas of the compilers back to the system.
void js_release_arenas(ljs_script *s) {
  char **cache = (void *)(REALM_WORD(s, REALM_ROOT) + ARENA_CACHE);
  if (*cache) munmap(*cache, ARENA_SIZE);
  *cache = NULL;
  void *p = js_jit_arena();
  if (p) jit_release(p);
}

#define MODULE_WORD(m, offset) (*(char **)((m) + (offset)))

static const char *module_name(char *module) {
  return ((const ljs_module *)MODULE_WORD(module, MODREC_HOST))->name;
}

static size_t name_hash(const char *name) {
  uint64_t hash = 0xcbf29ce484222325;
  while (*name) hash = (hash ^ (unsigned char)*name++) * 0x100000001b3;
  return hash ^ hash >> 32;
}

static void module_forget(ljs_script *s) {
  struct module_host *host = *(struct module_host **)((char *)s + MODULE_HOST);
  if (!host) return;
  free(host->index);
  host->index = NULL;
  host->last_found = NULL;
  host->index_size = host->index_count = 0;
}

static void module_enter(struct module_host *host, char *module) {
  size_t i = name_hash(module_name(module));
  while (host->index[i & (host->index_size - 1)]) i++;
  host->index[i & (host->index_size - 1)] = module;
}

// Add the records that joined the list since the last call.
static int module_index(ljs_script *s, struct module_host *host) {
  for (;;) {
    char *next = host->last_found ? MODULE_WORD(host->last_found, 0) : MODULE_WORD((char *)s, MODULE_ROOT);
    if (!next) return 1;
    if (host->index_count * 2 >= host->index_size) {
      size_t size = host->index_size ? host->index_size * 2 : 64;
      char **index = calloc(size, sizeof *index);
      if (!index) return 0;
      free(host->index);
      host->index = index;
      host->index_size = size;
      char *m = MODULE_WORD((char *)s, MODULE_ROOT);
      for (size_t i = 0; i < host->index_count; i++, m = MODULE_WORD(m, 0)) module_enter(host, m);
    }
    module_enter(host, next);
    host->index_count++;
    host->last_found = next;
  }
}

// Return the module record with this name and type, or NULL.
ENGINE_ABI void *js_module_find(ljs_script *s, const char *name, size_t type) {
  struct module_host *host = *(struct module_host **)((char *)s + MODULE_HOST);
  if (!module_index(s, host)) {
    char *m = MODULE_WORD((char *)s, MODULE_ROOT);
    while (m && (*(size_t *)(m + MODREC_TYPE) != type || strcmp(module_name(m), name))) m = MODULE_WORD(m, 0);
    return m;
  }
  if (!host->index_size) return NULL;
  for (size_t i = name_hash(name);; i++) {
    char *m = host->index[i & (host->index_size - 1)];
    if (!m || (*(size_t *)(m + MODREC_TYPE) == type && !strcmp(module_name(m), name))) return m;
  }
}

ENGINE_ABI const ljs_module *js_module_load(struct module_host *host, const ljs_module *from, const char *specifier) {
  const ljs_module *m = host->load ? host->load(from->name, specifier, host->context) : NULL;
  return m && m->name ? m : NULL;
}

extern const char js_intl_english[] __attribute__((visibility("hidden")));
static const char *english[INTL_TABLE_COUNT], *loaded[INTL_TABLE_COUNT];
static const char **intl_tables = english;

// The offsets of the tables follow a header of 16 bytes.
static void find_tables(const char **tables, const char *data) {
  for (int i = 0; i < INTL_TABLE_COUNT; i++) {
    int32_t offset;
    memcpy(&offset, data + 16 + 4*i, 4);
    tables[i] = offset ? data + offset : NULL;
  }
}

static void intl_init(void) {
  find_tables(english, *PLACED(js_intl_english));
}

static const char **intl_begin(void) {
  static pthread_once_t once = PTHREAD_ONCE_INIT;
  pthread_once(&once, intl_init);
  return __atomic_load_n(&intl_tables, __ATOMIC_ACQUIRE);
}

#if defined(__linux__) && defined(__aarch64__)
#define IMAGE(name) \
  extern __attribute__((visibility("hidden"))) const char js_##name##_start[], js_##name##_end[]; \
  extern __attribute__((visibility("hidden"))) const int32_t js_##name##_branches[]
IMAGE(engine);
IMAGE(wasm);

uintptr_t js_engine_shift;

// The parts of the engine keep their distance in the copy, so only the branches
// to C change. Each function they reach gets a veneer behind the parts.
struct veneer { uint32_t load, branch; uint64_t target; };
#define MAX_VENEERS 256
#define LOAD_TARGET 0x58000050   // ldr x16,8
#define BRANCH_TARGET 0xd61f0200 // br x16
#define BRANCH_OFFSET 0x3ffffff  // words, signed

// Point the listed branches of the copy at veneers. Return 0 if they do not fit.
static int link_branches(const int32_t *list, const char *end, struct veneer *veneers) {
  for (; (const char *)list < end; list++) {
    const uint32_t *branch = (const void *)((const char *)list + *list);
    uint32_t *copy = (void *)((uintptr_t)branch + js_engine_shift);
    uint64_t target = (uintptr_t)(branch + ((int32_t)(*branch << 6) >> 6));
    if (target - (uintptr_t)js_engine_start < (uintptr_t)(js_engine_end - js_engine_start) ||
        target - (uintptr_t)js_wasm_start < (uintptr_t)(js_wasm_end - js_wasm_start)) continue;
    struct veneer *v = veneers;
    while (v < veneers + MAX_VENEERS && v->target && v->target != target) v++;
    if (v == veneers + MAX_VENEERS) return 0;
    *v = (struct veneer){LOAD_TARGET, BRANCH_TARGET, target};
    *copy = (*branch & ~BRANCH_OFFSET) | (((uint32_t *)v - copy) & BRANCH_OFFSET);
  }
  return 1;
}

// Values hold addresses in 47 bits, also those of static strings. Copy the engine
// to a region of 4 GiB that has room for generated code too.
static void place_engine(void) {
  if ((uintptr_t)js_compile >> 47) {
    uintptr_t start = (uintptr_t)js_engine_start, end = (uintptr_t)js_wasm_end;
    if ((uintptr_t)js_wasm_start < start) start = (uintptr_t)js_wasm_start, end = (uintptr_t)js_engine_end;
    start &= ~(uintptr_t)CODE_ALIGN;
    end = (end + 15) & ~(uintptr_t)15;
    size_t size = end - start + MAX_VENEERS * sizeof(struct veneer);
    uintptr_t hint = ((uintptr_t)1 << 43) + ((start >> 16 & 0xfff) << 32);
    char *copy = mmap((void *)hint, size, PROT_READ | PROT_WRITE, MAP_FLAGS, -1, 0);
    if (copy != MAP_FAILED && ((uintptr_t)copy + size) >> 47) {
      munmap(copy, size);
      copy = map_pages(size, PROT_READ | PROT_WRITE, MAP_FLAGS);
    }
    if (copy == MAP_FAILED) return;
    js_engine_shift = (uintptr_t)copy - start;
    memcpy((void *)PLACED(*js_engine_start), js_engine_start, js_engine_end - js_engine_start);
    memcpy((void *)PLACED(*js_wasm_start), js_wasm_start, js_wasm_end - js_wasm_start);
    struct veneer *veneers = (void *)(end + js_engine_shift);
    if (!link_branches(js_engine_branches, js_engine_end, veneers) ||
        !link_branches(js_wasm_branches, js_wasm_end, veneers) || jit_end(copy, copy + size, LJS_OK)) {
      munmap(copy, size);
      js_engine_shift = 0;
    }
  }
}
#endif

static int compile(ljs_script **out, const char *source, struct module_host *host,
                   ljs_script *owner, size_t *offset) {
  if (offset) *offset = 0;
  if (!out) return LJS_INVALID;
  *out = NULL;
  if (!source || (host && !host->root->name)) return LJS_INVALID;
  size_t length = strlen(source);
  if (length > LJS_MAX_SOURCE) return LJS_LIMIT;
  js_signal_ready();
#if defined(__linux__) && defined(__aarch64__)
  static pthread_once_t placed = PTHREAD_ONCE_INIT;
  pthread_once(&placed, place_engine);
  if ((uintptr_t)PLACED(js_compile) >> 47) return LJS_LIMIT;
#endif
  if (host && host->prelude) {
    size_t extra = strlen(host->prelude);
    if (extra > LJS_MAX_SOURCE) return LJS_LIMIT;
  }
  if (host && host->as_module) {
    source = "";
  }
  // The stack follows the script. A guard page comes before each of them.
  size_t guard = (size_t)sysconf(_SC_PAGESIZE);
  size_t size = realm_mapping();
  char *base = map_pages(size, PROT_READ | PROT_WRITE, MAP_FLAGS);
  if (base == MAP_FAILED) return LJS_LIMIT;
  ljs_script *s = (void *)(base + guard);
  if (mprotect(base, guard, PROT_NONE) || mprotect((char *)s + SCRIPT_MAPPING, guard, PROT_NONE)) {
    munmap(base, size);
    return LJS_LIMIT;
  }
#ifdef _WIN32
  // Windows reports a fault on the current stack, so that one cannot fault itself.
  if (!js_commit(base + size - STACK_SPACE, STACK_SPACE)) {
    munmap(base, size);
    return LJS_LIMIT;
  }
#endif
  *(ljs_script **)((char *)s + REALM_ROOT) = owner ? owner : s;
  *(char **)((char *)s + STACK_TOP) = base + size;
  uint64_t *seed = (void *)((char *)s + HASH_SEED);
  if (owner) {
    memcpy(seed, (char *)owner + HASH_SEED, 16);
  } else if (getentropy(seed, 16)) {
    munmap(base, size);
    return LJS_LIMIT;
  }
#if defined(__linux__) && defined(__aarch64__)
  *(uint32_t *)((char *)s + CPU_JCVT) = getauxval(AT_HWCAP) & HWCAP_JSCVT;
  // The marking threads need the atomic instructions of ARMv8.1.
  *(uint32_t *)((char *)s + MARK_THREADS) = getauxval(AT_HWCAP) & HWCAP_ATOMICS && cpu_count() > 1;
#endif
  // All realms of a script use the same tables.
  *(const char ***)((char *)s + INTL_TABLES) = owner ? *(const char ***)((char *)owner + INTL_TABLES) : intl_begin();
  s->source = s->start = source;
  if (!js_debug_begin(s, owner)) {
    free_script(s);
    return LJS_LIMIT;
  }
  if (host) {
    struct module_host *copy = malloc(sizeof(*host) + strlen(host->root->name) + 1);
    if (!copy) {
      free_script(s);
      return LJS_LIMIT;
    }
    *copy = *host;
    strcpy(copy->name, host->root->name);
    copy->input = (ljs_module){copy->name, host->root->source, 0};
    copy->root = &copy->input;
    *(struct module_host **)((char *)s + MODULE_HOST) = copy;
  }
  int status = PLACED(js_compile)(s);
  if (status) {
    if (offset) {
      // Modules parse a copy. Report syntax errors only in the requested source.
      void *root = *(void **)((char *)s + MODULE_ROOT);
      void *current = *(void **)((char *)s + MODULE_CURRENT);
      if (s->source == source || (status == LJS_INVALID && root && current == root))
        *offset = s->start - s->source;
    }
    free_script(s);
    return status;
  }
  s->source = s->start = NULL;
  *out = s;
  return LJS_OK;
}

int ljs_set_intl_data(const void *data, size_t length) {
  static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
  uint32_t sizes[2];
  if (!data || length < 16 + 4*INTL_TABLE_COUNT || memcmp(data, "LJSINTL" INTL_VERSION, 8)) return LJS_INVALID;
  memcpy(sizes, (const char *)data + 8, 8);
  if (sizes[0] != length || sizes[1] != INTL_TABLE_COUNT) return LJS_INVALID;
  pthread_mutex_lock(&lock);
  int status = intl_tables == loaded ? LJS_INVALID : LJS_OK;
  // Strings of scripts can point into the tables, and values hold 47-bit addresses.
  if (!status && ((uintptr_t)data + length) >> 47) {
    void *copy = map_pages(length, PROT_READ | PROT_WRITE, MAP_FLAGS);
    if (copy == MAP_FAILED) status = LJS_LIMIT;
    else data = memcpy(copy, data, length);
  }
  if (!status) {
    find_tables(loaded, data);
    __atomic_store_n(&intl_tables, loaded, __ATOMIC_RELEASE);
  }
  pthread_mutex_unlock(&lock);
  return status;
}

int ljs_compile(ljs_script **out, const char *source, size_t *offset) {
  return compile(out, source, NULL, NULL, offset);
}

int ljs_compile_script(ljs_script **out, const ljs_module *source, ljs_loader load,
                       void *context, size_t *offset) {
  return ljs_compile_script_with_prelude(out, source, NULL, load, context, offset);
}

int ljs_set_loader(ljs_script *s, ljs_loader load, void *context) {
  struct module_host *host = s ? *(struct module_host **)((char *)s + MODULE_HOST) : NULL;
  if (!host) return LJS_INVALID;
  host->load = load;
  host->context = context;
  return LJS_OK;
}

int ljs_compile_script_with_prelude(ljs_script **out, const ljs_module *source, const char *prelude,
                                    ljs_loader load, void *context, size_t *offset) {
  struct module_host host = { .root = source, .load = load, .context = context, .prelude = prelude };
  return compile(out, source ? source->source : NULL, &host, NULL, offset);
}

int ljs_compile_module(ljs_script **out, const ljs_module *module, const char *prelude,
                       ljs_loader load, void *context, size_t *offset) {
  struct module_host host = { .root = module, .load = load, .context = context,
                              .as_module = 1, .prelude = prelude };
  return compile(out, module ? module->source : NULL, &host, NULL, offset);
}

void ljs_set_realm_host(ljs_script *s, const char *setup) {
  if (s) *(const char **)((char *)s + REALM_SETUP) = setup;
}

void ljs_set_async_op(ljs_script *s, ljs_async_op callback, void *context) {
  if (!s || *(void **)((char *)s + RUN_NAMES)) return;
  *(ljs_async_op *)((char *)s + ASYNC_HANDLER) = callback;
  *(void **)((char *)s + ASYNC_CONTEXT) = context;
}

// Compile the first script of a new realm in the group of S. LOADER also
// gives it the module loader of S.
ljs_script *js_make_realm(ljs_script *s, const char *source, int loader) {
  ljs_script *owner = *(ljs_script **)((char *)s + REALM_ROOT);
  struct module_host *parent = *(struct module_host **)((char *)s + MODULE_HOST);
  struct module_host host = {0};
  if (loader && parent) {
    host.root = parent->root;
    host.load = parent->load;
    host.context = parent->context;
  }
  ljs_script *child;
  if (compile(&child, source, host.root ? &host : NULL, owner, NULL)) return NULL;
  js_host_lock(owner);
  *(uint32_t *)((char *)child + INTERRUPT) = *(uint32_t *)((char *)owner + INTERRUPT);
  *(uint32_t *)((char *)child + DEBUG_ARMED) = *(uint32_t *)((char *)owner + DEBUG_ARMED);
  ljs_script **head = (void *)((char *)owner + REALM_NEXT);
  *(ljs_script **)((char *)child + REALM_NEXT) = *head;
  *head = child;
  js_host_unlock(owner);
  return child;
}

ENGINE_ABI ljs_script *js_new_realm(ljs_script *s, int shadow) {
  ljs_script *owner = *(ljs_script **)((char *)s + REALM_ROOT);
  const char *setup = *(const char **)((char *)s + REALM_SETUP);
  if (!realm_tracer(owner)) return NULL;
  ljs_script *child = js_make_realm(s, shadow ? "" : setup, shadow);
  if (!child) return NULL;
  // A collection frees it when nothing refers to it, also after a failure.
  REALM_WORD(child, REALM_STATE) = REALM_LIVE;
  if (!shadow) {
    ((struct realm_trace *)REALM_WORD(owner, REALM_TRACER))->crossing = 1;
    ljs_set_realm_host(child, setup);
  }
  return PLACED(js_run)(child, NULL) ? NULL : child;
}

static int run(ljs_script *s, const char **result, size_t mode) {
  if (result) *result = NULL;
  if (!s) return LJS_INVALID;
  if (js_host_started(s)) return js_host_poll(s, result, mode);
  size_t *active = (void *)((char *)s + RUN_MODE);
  if (*active) return LJS_INVALID;
  *active = mode;
  js_signal_ready();
  void **names = (void *)((char *)s + RUN_NAMES);
  size_t *slots = (void *)((char *)s + RUN_SLOTS);
  int status;
  if (*names) {
    status = PLACED(js_resume)(s, result);
  } else {
    free_realms(s);
    module_forget(s);
    *names = *(void **)((char *)s + NEXT_NAME);
    *slots = *(size_t *)((char *)s + SLOTS);
    status = PLACED(js_run)(s, result);
  }
  *active = 0;
  if (status == LJS_PENDING) return status;
  if (*(void **)((char *)s + THREAD_GROUP)) js_threads_close(s, 0);
  if (*(void **)((char *)s + NEXT_NAME) != *names && *(size_t *)((char *)s + NAMES_INDEXED)) {
    // The next run gets other names in the same records.
    *(size_t *)((char *)s + NAMES_INDEXED) = 0;
    memset((char *)s + NAME_HEADS, 0, NAME_BUCKETS * 4);
  }
  *(void **)((char *)s + NEXT_NAME) = *names;
  *(size_t *)((char *)s + SLOTS) = *slots;
  *names = NULL;
  vm_sweep(s, NULL, *(uintptr_t *)((char *)s + HEAP_START));
  free_code(s);
  return status;
}

int ljs_poll(ljs_script *s, const char **result) {
  return run(s, result, RUN_POLL);
}

int ljs_run(ljs_script *s, const char **result) {
  return run(s, result, RUN_BLOCK);
}

void ljs_set_print(ljs_script *s, ljs_print print, void *context) {
  if (!s) return;
  *(ljs_print *)((char *)s + PRINT_HANDLER) = print;
  *(void **)((char *)s + PRINT_CONTEXT) = context;
}

ENGINE_ABI void js_print(const char *text, int last, ljs_script *s) {
  char *root = *(char **)((char *)s + REALM_ROOT);
  ljs_print print = *(ljs_print *)(root + PRINT_HANDLER);
  if (print) {
    print(text, last, *(void **)(root + PRINT_CONTEXT));
    return;
  }
  for (const char *p; (p = strstr(text, "\xc0\x80")); text = p + 2) {
    fwrite(text, 1, p - text, stdout);
    putchar(0);
  }
  fputs(text, stdout);
  putchar(last ? '\n' : ' ');
}

ENGINE_ABI long long js_now(void) {
  struct timespec ts;
  clock_gettime(CLOCK_REALTIME, &ts);
  return ts.tv_sec * 1000LL + ts.tv_nsec / 1000000;
}

#ifndef _WIN32
static uint32_t zone_word(const unsigned char *p) {
  return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

// POSIX offsets and transition times use signed hh[:mm[:ss]].
static int64_t zone_time(char **p) {
  int sign = **p == '-' ? -1 : 1;
  if (**p == '-' || **p == '+') (*p)++;
  int64_t ms = 0;
  for (int unit = 3600000; unit >= 1000; unit /= 60) {
    char *start = *p;
    long value = strtol(start, p, 10);
    if (*p == start || value < 0 || value > (unit == 3600000 ? 167 : 59)) return INT64_MAX;
    ms += value * unit;
    if (**p != ':' || unit == 1000) break;
    (*p)++;
  }
  return sign * ms;
}
#endif

// Decode the system TZif table into millisecond transition/offset pairs.
ENGINE_ABI size_t js_zone_file(int64_t *out, const char *name) {
  char path[256];
  if (!name) {
    // As in libc, a colon may come first and an empty TZ means UTC.
    name = getenv("TZ");
#ifdef _WIN32
    if (!name) name = js_zone_default(path, sizeof path) ? path : "UTC";
#else
    if (!name) name = "/etc/localtime";
#endif
    if (*name == ':') name++;
    if (!*name) name = "UTC";
#ifndef _WIN32
    if (*name == '/') {
      if (!strstr(name, "/zoneinfo/")) {
        ssize_t n = readlink(name, path, sizeof(path) - 1);
        if (n < 0) return 0;
        path[n] = 0;
        name = path;
      }
      name = strstr(name, "/zoneinfo/");
      if (!name) return 0;
      name += 10;
    }
#endif
    if (!strcmp(name, "Etc/UTC") || !strcmp(name, "Etc/GMT") || !strcmp(name, "GMT")) name = "UTC";
  }
  if (!*name || *name == '/' || strlen(name) >= 56 || strstr(name, "..") ||
      name[strspn(name, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_+-./")])
    return 0;
  char *id = (char *)(out + 2);
  strcpy(id, name);
#ifdef _WIN32
  size_t changes = js_zone_changes(id, out + 1, out + 10, ZONE_TRANSITIONS, out + 10 + 2*ZONE_TRANSITIONS);
  if (changes == SIZE_MAX) return 0;
  int64_t offset = changes ? out[9 + 2*changes] : out[1], *rules = out + 10 + 2*changes;
  out[0] = changes;
  out[9] = INT64_MAX;
  memmove(rules, out + 10 + 2*ZONE_TRANSITIONS, 10 * sizeof *rules);
  size_t size = 80 + 16*changes;
  if (!rules[0]) return size;
#else
  snprintf(path, sizeof path, "/usr/share/zoneinfo/%s", id);
  FILE *fp = fopen(path, "rb");
  if (!fp) return 0;
  unsigned char data[32769];
  size_t length = fread(data, 1, sizeof data - 1, fp);
  fclose(fp);
  data[length] = 0;
  if (length < 44 || memcmp(data, "TZif", 4)) return 0;
  size_t width = 4;
  unsigned char *header = data;
  if (data[4]) {
    size_t skip = 44 + zone_word(data+20) + (size_t)zone_word(data+24)
      + 8UL*zone_word(data+28) + 5UL*zone_word(data+32)
      + 6UL*zone_word(data+36) + zone_word(data+40);
    if (skip + 44 > length || memcmp(data + skip, "TZif", 4)) return 0;
    header += skip;
    width = 8;
  }
  size_t count = zone_word(header + 32), types = zone_word(header + 36);
  size_t end = (header - data) + 44 + count*(width + 1) + types*6;
  if (!types || count > ZONE_TRANSITIONS || end > length) return 0;
  unsigned char *stamp = header + 44, *index = stamp + width*count, *info = index + count;
  size_t changes = 0;
  int64_t offset = (int32_t)zone_word(info) * 1000LL;
  out[1] = offset;
  for (size_t i = 0; i < count; i++, stamp += width) {
    if (index[i] >= types) return 0;
    int64_t sec = (int32_t)zone_word(stamp);
    if (width == 8) sec = sec * 4294967296LL + zone_word(stamp + 4);
    if (sec > INT64_MAX / 1000) sec = INT64_MAX / 1000;
    if (sec < INT64_MIN / 1000) sec = INT64_MIN / 1000;
    int64_t next = (int32_t)zone_word(info + 6*index[i]) * 1000LL;
    if (next == offset) continue;
    out[10 + 2*changes] = sec * 1000;
    out[11 + 2*changes] = offset = next;
    changes++;
  }
  out[0] = changes;
  // Keep recurring rules after the explicit transitions. The assembly
  // builds a small window around the requested year on first use.
  size_t tail = end + (width + 4) * zone_word(header + 28) + zone_word(header + 20)
                + zone_word(header + 24) + zone_word(header + 40);
  size_t size = 80 + 16*changes;
  out[9] = INT64_MAX;
  if (tail >= length || data[tail] != '\n' || !strchr((char *)data + tail, ',')) return size;
  char *p = (char *)data + tail + 1;
  int64_t offsets[2];
  for (int i = 0; i < 2; i++) {
    if (*p == '<') {
      p = strchr(p, '>');
      if (!p) return size;
      p++;
    } else {
      p += strspn(p, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz");
    }
    offsets[i] = i && *p == ',' ? offsets[0] + 3600000 : -zone_time(&p);
    if (offsets[i] == -INT64_MAX) return size;
  }
  int64_t *rules = out + 10 + 2*changes;
  for (int i = 0; i < 2; i++) {
    int month, week, day, n;
    if (sscanf(p, ",M%2d.%1d.%1d%n", &month, &week, &day, &n) != 3 ||
        month < 1 || month > 12 || week < 1 || week > 5 || day > 6) return size;
    p += n;
    int64_t time = 7200000;
    if (*p == '/') {
      p++;
      time = zone_time(&p);
      if (time == INT64_MAX) return size;
    }
    int64_t *rule = rules + 5*i;
    if (i && month < rules[0]) {
      memcpy(rule, rules, 5 * sizeof(*rule));
      rule = rules;
    }
    // Week five means the last occurrence, starting seven days before next month.
    rule[0] = month + (week == 5);
    rule[1] = week == 5 ? -6 : 1 + 7*(week - 1);
    rule[2] = day;
    rule[3] = time - offsets[i];
    rule[4] = offsets[1-i];
  }
#endif
  out[9] = changes ? out[8 + 2*changes] : INT64_MIN;
  int64_t *window = rules + 10;
  window[1] = offset;
  window[2] = INT64_MIN;
  window[10] = out[9];
  window[11] = offset;
  return size + ZONE_RULE_BYTES;
}

static int local_offset(time_t t, long *offset) {
  struct tm local;
#ifdef _WIN32
  if (localtime_s(&local, &t)) return 0;
  *offset = (long)(_mkgmtime(&local) - t);
#else
  if (!localtime_r(&t, &local)) return 0;
  *offset = local.tm_gmtoff;
#endif
  return 1;
}

// For wall times, use the earlier offset in a repeated or skipped hour.
ENGINE_ABI long long js_timezone(long long ms, int wall) {
  time_t t = ms / 1000 - (ms % 1000 < 0);
  long offset, first, second;
  if (!local_offset(t, &offset)) return 0;
  if (wall && local_offset(t - 86400, &first) && local_offset(t - first, &second)) {
    offset = second;
    if (first < offset && local_offset(t - offset, &second) && second == first) offset = first;
  }
  return offset * 1000LL;
}

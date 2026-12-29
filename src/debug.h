#ifndef LIGHTJS_DEBUG_H
#define LIGHTJS_DEBUG_H

#include "embed.h"
#include "engine.h"

#define WORD(p, offset) (*(uintptr_t *)((char *)(p) + (offset)))
#define HALF(p, offset) (*(uint32_t *)((char *)(p) + (offset)))
#define ROOT(s) ((ljs_script *)WORD(s, REALM_ROOT))
#define POINTER(v) ((char *)((v) & 0xffffffffffff))

// The engine calls C with any stack alignment on x64.
#ifdef __x86_64__
#define ENTRY ENGINE_ABI __attribute__((visibility("hidden"), force_align_arg_pointer))
#else
#define ENTRY ENGINE_ABI __attribute__((visibility("hidden")))
#endif

#define HOST_PRELUDE 80  // struct module_host

// The text of a script. BASE is its copy in the realm, or 0 for the main
// script, whose copy is at SOURCE_COPY.
struct source {
  ljs_source info;  // info.text only in debug code
  uintptr_t base;
  uint32_t *lines;  // offsets where lines start, from the first error
  uint32_t line_count;
  uint32_t *units;  // UTF-16 units before each block of SOURCE_BLOCK bytes, behind the lines
  char *url;  // of a sourceURL comment, found with the lines
};

#define SOURCE_BLOCK 4096

struct names;

struct debug {
  unsigned char *flags;  // DEBUG_FLAGS
  uint32_t active;       // DEBUG_ACTIVE, atomic
  uint32_t throws;       // DEBUG_THROWS
  struct source *sources;
  size_t source_count, source_capacity;
  size_t collections;    // of all realms, when dead sources were last dropped
  const char *name;      // of the script that ljs_eval compiles
  struct site *sites;
  size_t site_count, site_capacity;
  int statements;        // there is a debugger statement
  struct scope *scopes;
  struct point *points;
  size_t point_count;
  ljs_source *list;
  ljs_frame *frames;
  ljs_name *variables;
  int muted, step, reason;
  uintptr_t base, generator;  // the frame that a step started in
  struct profile *profile;
};

_Static_assert(offsetof(struct debug, flags) == DEBUG_FLAGS && offsetof(struct debug, active) == DEBUG_ACTIVE &&
  offsetof(struct debug, throws) == DEBUG_THROWS, "debug state layout");

// Bytecode frames of a realm, innermost first. EXACT says that the pc is no old one.
struct walk {
  ljs_script *script;
  uintptr_t frame, pc, handler, low, high;
  int exact;
};

// A function and the pc in its bytecode
struct pair {
  uintptr_t function, pc;
};

// Where the realm has the text of a source
static inline uintptr_t source_base(const struct source *source) {
  return source->base ? source->base : WORD(source->info.realm, SOURCE_COPY);
}

static inline struct debug *debug_of(ljs_script *s) {
  return (struct debug *)WORD(ROOT(s), DEBUG_ROOT);
}

int js_debug_begin(ljs_script *s, ljs_script *owner);
void js_debug_forget(ljs_script *s);
void js_debug_free(ljs_script *s);
void js_debug_idle(ljs_script *s);
void js_debug_step(ljs_script *s, int step);
uint64_t *js_debug_record(ljs_script *s, size_t frame, uintptr_t *k, struct names **locals);
size_t js_debug_locals(const struct names *names, uintptr_t k, uint64_t *context, int store);
void js_walk(struct walk *w, ljs_script *s);
int js_walk_valid(struct walk *w);
void js_walk_next(struct walk *w);
struct source *js_source_find(struct debug *d, ljs_script *s, uintptr_t text);
size_t js_frame_pairs(const struct walk *w, struct pair *out, size_t limit, int *machine);
int js_source_place(struct source *source, size_t offset, uint32_t *line, uint32_t *column);
void js_line(const char *text, size_t offset, uint32_t *line, uint32_t *column);
void js_profile_free(ljs_script *s);

// host.c
extern __attribute__((visibility("hidden"))) void js_op_caught(void);
size_t js_vm_locate(ljs_script *s, uintptr_t address, uintptr_t function, intptr_t depth, uintptr_t *out, size_t limit);

size_t js_fuse_locate(uintptr_t function, uintptr_t pc, uintptr_t *out, size_t limit);

// embed.c
ljs_script *js_host_top(ljs_script *s, int *paused);
void js_host_pause(ljs_script *s, const uint64_t *error);
void js_host_arm(ljs_script *s, uint32_t *active, uint32_t bits, int on);
int js_host_running(ljs_script *s);
int js_host_started(ljs_script *s);
int js_host_collect(ljs_script *s);

#endif

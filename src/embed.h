#ifndef LIGHTJS_EMBED_H
#define LIGHTJS_EMBED_H

#include "lightjs.h"

// The assembly for x64 has the calling convention of System V on all systems.
#if defined(_WIN32) && defined(__x86_64__)
#define ENGINE_ABI __attribute__((sysv_abi))
#else
#define ENGINE_ABI
#endif

// Values hold addresses in 47 bits. Linux on ARM64 loads position-independent
// executables and libraries above them, and there place_engine in host.c runs a
// copy of the engine. C code reaches the engine only at the address of PLACED.
#if defined(__linux__) && defined(__aarch64__)
extern __attribute__((visibility("hidden"))) uintptr_t js_engine_shift;
#define PLACED(symbol) ((__typeof__(&(symbol)))((uintptr_t)&(symbol) + js_engine_shift))
#else
#define PLACED(symbol) (&(symbol))
#endif

// Static texts that C code passes as values. embed.inc has them.
#define ENGINE_TEXT(name) (*PLACED(js_text_##name))
#define DECLARE_TEXT(name) extern __attribute__((visibility("hidden"))) const char js_text_##name[]
DECLARE_TEXT(empty);
DECLARE_TEXT(eval);
DECLARE_TEXT(field_initializer);
DECLARE_TEXT(not_function);
DECLARE_TEXT(rejection);
DECLARE_TEXT(stack);
DECLARE_TEXT(static_initializer);
DECLARE_TEXT(uncaught);

int js_host_started(ljs_script *s);
int js_host_poll(ljs_script *s, const char **result, size_t mode);
void js_host_cancel(ljs_script *s);
void js_host_free(ljs_script *s);
void js_host_lock(ljs_script *s);
void js_host_unlock(ljs_script *s);
void js_host_release(ljs_script *s, void *memory);
void js_release_arenas(ljs_script *s);
int js_signal_stack(void);
// Before engine code runs on a thread
static inline void js_signal_ready(void) {
  static _Thread_local int ready;
  if (!ready) ready = js_signal_stack();
}
void js_group_begin(ljs_script *root);
void js_group_end(ljs_script *root);
ENGINE_ABI void *js_wasm_alloc(ljs_script *s, size_t size, unsigned kind, size_t bytes);
size_t js_wasm_bytes(ljs_script *s);
void js_buffer_lend(char *buffer, uintptr_t *map);
enum { SHARED_BUFFER, SHARED_VIEW, SHARED_MEMORY, SHARED_MODULE };
int js_shared_kind(const ljs_shared *shared);
void js_shared_adopt(ljs_script *s, char *buffer, ljs_shared *shared);
ljs_script *js_make_realm(ljs_script *s, const char *source, int loader);

#endif

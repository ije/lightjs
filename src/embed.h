#ifndef LIGHTJS_EMBED_H
#define LIGHTJS_EMBED_H

#include "lightjs.h"

// The assembly for x64 has the calling convention of System V on all systems.
#if defined(_WIN32) && defined(__x86_64__)
#define ENGINE_ABI __attribute__((sysv_abi))
#else
#define ENGINE_ABI
#endif

int js_host_started(ljs_script *s);
int js_host_poll(ljs_script *s, const char **result, size_t mode);
void js_host_cancel(ljs_script *s);
void js_host_free(ljs_script *s);
void js_host_lock(ljs_script *s);
void js_host_unlock(ljs_script *s);
void js_limit_calls(ljs_script *s, uintptr_t top);
void js_host_release(ljs_script *s, void *memory);
void js_release_arenas(ljs_script *s);
ENGINE_ABI uint64_t js_text_copy(char *out, const char *data, size_t length, int *invalid);
ENGINE_ABI void *js_wasm_alloc(ljs_script *s, size_t size, unsigned kind, size_t bytes);
size_t js_wasm_bytes(ljs_script *s);
size_t js_opened(ljs_script *s);
void js_buffer_lend(char *buffer, uintptr_t *map);
enum { SHARED_BUFFER, SHARED_VIEW, SHARED_MEMORY, SHARED_MODULE };
int js_shared_kind(const ljs_shared *shared);
void js_shared_adopt(ljs_script *s, char *buffer, ljs_shared *shared);
ljs_script *js_make_realm(ljs_script *s, const char *source, int loader);

#endif

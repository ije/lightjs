#ifndef LIGHTJS_H
#define LIGHTJS_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
  LJS_PENDING = 1,
  LJS_OK = 0,
  LJS_INVALID = -1,
  LJS_TRAP = -2,
  LJS_LIMIT = -3,
  LJS_REFERENCE = -4,
  LJS_TYPE = -5,
  LJS_RESOLUTION = -6
};

typedef struct ljs_script ljs_script;

#define LJS_MAX_SOURCE (8 * 1024 * 1024)

typedef struct {
  // A loader may return a named record with NULL source for an opaque
  // host module. Only import source and import.source() can load it.
  const char *name, *source;
  // For byte imports, zero uses strlen(source).
  size_t byte_length;
} ljs_module;

typedef const ljs_module *(*ljs_loader)(const char *referrer, const char *specifier, void *context);
typedef void (*ljs_async_op)(ljs_script *script, uint64_t request_id,
                             const char *operation, const char *argument, void *context);
typedef void (*ljs_print)(const char *text, int last, void *context);

// Source is NUL-terminated. On failure, compilation sets *script to NULL.
// The optional error offset counts bytes in the main source, or zero if unknown.
int ljs_compile(ljs_script **script, const char *source, size_t *error_offset);

// Return a canonical module name and source, or NULL for a missing module.
// Keep them valid until compilation or the current run ends, across polls.
// The loader and context must outlive the script.
int ljs_compile_script(ljs_script **script, const ljs_module *source, ljs_loader load,
                       void *context, size_t *error_offset);

// Compile the prelude with its own directives in the same global environment.
int ljs_compile_script_with_prelude(ljs_script **script, const ljs_module *source, const char *prelude,
                                    ljs_loader load, void *context, size_t *error_offset);

// The optional prelude runs as a script before the module graph.
int ljs_compile_module(ljs_script **script, const ljs_module *module, const char *prelude,
                       ljs_loader load, void *context, size_t *error_offset);

// Expose createRealm and evalScript. Child realms run setup first.
// Keep setup alive until the script is freed.
void ljs_set_realm_host(ljs_script *script, const char *setup);

// Receive each print argument during the call. A null callback restores stdout.
// Callback text and *result are NUL-terminated WTF-8: U+0000 is C0 80 and
// a lone surrogate is three bytes. Stdout gets real NUL bytes.
void ljs_set_print(ljs_script *script, ljs_print print, void *context);

// Install op(operation, argument = "") before a run. NULL disables it.
// Both arguments are NUL-free strings valid only during the callback.
// Start the work here and return promptly. The host owns all I/O.
void ljs_set_async_op(ljs_script *script, ljs_async_op callback, void *context);

// Complete a request once, from the callback or another thread. LightJS copies
// the UTF-8 text and fulfills with a string or rejects with an Error on the
// script thread. Invalid sequences become U+FFFD. Unknown, canceled or
// completed IDs return LJS_INVALID. Stop all host calls into the script
// before ljs_free.
int ljs_resolve(ljs_script *script, uint64_t request_id, const char *data, size_t length);
int ljs_reject(ljs_script *script, uint64_t request_id, const char *error);

// Both calls resume a pending run or start a fresh one. Pass NULL to skip
// conversion. On LJS_OK, *result belongs to the script until the next run
// or ljs_free. On any other status, *result is NULL.
//
// Poll without waiting. Process at most one ready event and drain microtasks
// after the script and each event. On LJS_PENDING, poll again later or call
// ljs_run to finish. Synchronous code runs to completion. Atomics.wait throws
// and Wasm atomic waits trap during a poll.
int ljs_poll(ljs_script *script, const char **result);
// Wait for pending events until idle. Clear intervals to finish.
int ljs_run(ljs_script *script, const char **result);
// Also cancels a pending run.
void ljs_free(ljs_script *script);

#ifdef __cplusplus
}
#endif

#endif

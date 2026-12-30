#ifndef LIGHTJS_H
#define LIGHTJS_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
  LJS_PAUSED = 4,
  LJS_HOST = 2,
  LJS_PENDING = 1,
  LJS_OK = 0,
  LJS_INVALID = -1,
  LJS_TRAP = -2,
  LJS_LIMIT = -3,
  LJS_REFERENCE = -4,
  LJS_TYPE = -5,
  LJS_RESOLUTION = -6,
  LJS_THROWN = -7,
  LJS_INTERRUPTED = -8
};

typedef struct ljs_script ljs_script;
typedef struct ljs_shared ljs_shared;

// Bytes of source in one script. The code of a script can reach the limit
// of the memory first, so a smaller one can give LJS_LIMIT too.
#define LJS_MAX_SOURCE (32 * 1024 * 1024)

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

// Give Intl the data of all languages, from the file lightjs-intl.bin of the same build.
// The library itself has only English, and no dictionary for the words of Chinese,
// Japanese and Thai. Scripts that are compiled later use the data. DATA must stay valid
// and unchanged until the process ends. Any thread can call this. LJS_INVALID for other
// data, a second call or a library without Intl.
int ljs_set_intl_data(const void *data, size_t length);

// Source is NUL-terminated. On failure, compilation sets *script to NULL.
// The optional error offset counts bytes in the main source, or zero if unknown.
int ljs_compile(ljs_script **script, const char *source, size_t *error_offset);
// "SyntaxError: message\n    at name:line:column" for the last compilation on this thread
// that returned LJS_INVALID or LJS_RESOLUTION. Valid until the next one.
const char *ljs_compile_error(void);

// Return a canonical module name and source, or NULL for a missing module.
// Keep them valid until compilation or the current run ends, across polls.
// The loader and context must outlive the script.
int ljs_compile_script(ljs_script **script, const ljs_module *source, ljs_loader load,
                       void *context, size_t *error_offset);

// Change the loader of a script or realm that has one, between entries. A new realm
// starts with the loader of its main script, and has its own modules.
int ljs_set_loader(ljs_script *script, ljs_loader load, void *context);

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
// Also cancels a pending run. A realm from ljs_new_realm loses its timers here
// and its memory in a later collection, once nothing refers to it.
void ljs_free(ljs_script *script);

// A long-lived realm. ljs_start replaces ljs_run and keeps the globals, heap
// and compiled code until ljs_free. The entries are ljs_start, ljs_call,
// ljs_eval, ljs_resume and, on a started script, ljs_poll and ljs_run.
// While the host function runs, each entry returns LJS_HOST. The host then
// reads the arguments and calls ljs_resume. With ljs_set_host_call, the engine
// calls the host instead.

enum {
  LJS_UNDEFINED,
  LJS_NULL,
  LJS_BOOLEAN,
  LJS_NUMBER,
  LJS_STRING,   // data, length: text
  LJS_BYTES,    // From script: the memory of an ArrayBuffer, SharedArrayBuffer, typed array or
                // DataView. From the host: bytes to copy into a new Uint8Array.
  LJS_ARRAY,    // data: ljs_value[length]. From script: a dense array, up to 16 levels.
  LJS_OBJECT,   // From script only: any other object, function, symbol, BigInt or sparse array.
                // Pass the value to ljs_hold to keep it.
  LJS_JSON,     // From the host only: JSON text. The script gets the value of JSON.parse.
  LJS_ERROR,    // From the host only: throw an Error with this message
  LJS_EXTERNAL, // From the host only: an ArrayBuffer over this memory without a copy. The memory must
                // stay valid and in place until ljs_released returns it or ljs_free of the main script.
                // An entry that throws takes it too. LJS_INVALID and LJS_LIMIT for too many arguments do not.
  LJS_REF,      // From the host only: the value that ljs_hold keeps. length: the ljs_ref
  LJS_SCRIPT,   // For ljs_resume only: a classic script. The host call runs it like
                // ljs_eval, and gives its value or throws its error.
  LJS_SHARED,   // From the host only: a new SharedArrayBuffer, WebAssembly.Memory or WebAssembly.Module
                // for the ljs_shared in data. The script takes a reference of its own.
  LJS_CODE      // For ljs_resume only: data is a const ljs_code *. Like LJS_SCRIPT, see ljs_eval_code.
};

// Text from script is WTF-8 with U+0000 as C0 80. It has no NUL at its end. Text
// from the host is UTF-8 of any bytes. Invalid sequences become U+FFFD.
#define LJS_ASCII 1  // The text only has the characters U+0001 to U+007F.
typedef struct ljs_value {
  uint32_t type, flags;  // From script: LJS_ASCII for text. The host can leave it out.
  double number;         // LJS_NUMBER, and 0 or 1 for LJS_BOOLEAN
  const char *data;
  size_t length;
} ljs_value;

// Take a reference to what the script passed, to give it to other scripts with
// LJS_SHARED, also on other threads: the memory of a SharedArrayBuffer (LJS_BYTES)
// or of a shared WebAssembly.Memory, or a copy of the source of a WebAssembly.Module
// (LJS_OBJECT), which each script compiles again. NULL for any other value. Call this
// before the next entry. It lives until all scripts and references dropped it.
ljs_shared *ljs_share(ljs_script *script, const ljs_value *value);
// Take one more reference, or drop one. Any thread can do it.
void ljs_reshare(ljs_shared *shared);
void ljs_unshare(ljs_shared *shared);

// With ON, Atomics.wait and the atomic waits of Wasm work in all entries of the
// realms of SCRIPT. Else they throw in all entries but ljs_run. Atomics.notify wakes
// the waiters of all scripts that share the memory.
void ljs_allow_wait(ljs_script *script, int on);
// Object.setPrototypeOf(globalThis) and the like fail from now on, as for window in browsers.
void ljs_fix_prototype(ljs_script *script);

// With a host function, a realm also has these globals. The host can delete them.
//   __ljsAsyncContext(context)  Set the async context and return the last one. An
//       object is a context, anything else is none. No argument only returns it.
//       Promise reactions, await and microtasks run in the context of their creation.
//   __ljsIsProxy(value)
//   __ljsClone(value)  Clone plain data as structuredClone does: primitives, arrays, ordinary
//       objects, maps, sets, dates and regular expressions of the realm. Return undefined
//       for all others before any getter or proxy trap runs.
//   __ljsDecode(bytes, fatal)  Return the text of UTF-8 in a buffer or a view. Return
//       undefined for shared memory, and with FATAL true also for invalid UTF-8.
//   __ljsEncode(text, bytes)  Write UTF-8 to a buffer or a view and return the number of
//       bytes. Return undefined and write nothing if the text may not fit.
//   __ljsWatchRef(ref, number)  Report the number once after a collection found the target of
//       this WeakRef dead. A WeakRef that is dead itself reports nothing.
//   __ljsWatchRef()  Take the next number to report, or undefined. This takes constant time.
//   __ljsStack(error, limit)  Return the frames of an error, innermost first, as arrays of
//       [function, file, line, column, flags], or undefined without a stack. Names can be "",
//       and line is 0 for an unknown place. Flags: 1 constructor, 2 async function, 4 top level,
//       8 in the text of an eval or new Function,
//       16 the place of a syntax error.
//   __ljsStack(undefined, limit, fn)  The same for the current stack. With a function, start
//       at its caller.
//   __ljsStack(null)  From now on, the errors of the realm have an own property "stack", as in
//       V8, and Error.prototype has none.
//   __ljsStack(fn)  Also call fn(error, frames) for the value of the property when something
//       reads it for the first time. The property is undefined during the call.
// A line "//# sourceURL=NAME" gives the file of a source without a name from the host,
// such as the text of an eval.
// A SyntaxError of a source has its own place as the first frame, without a function.
// If the realm has the function __ljsImport(specifier, referrer, type), import() of
// a module that the loader does not find gives its result, or waits for its promise.
// TYPE is undefined, "text", "json" or "bytes".

// Install the global function NAME. Call this before ljs_start, or at any time
// between entries for a realm from ljs_new_realm. Only a started script can
// call the function. During ljs_new_realm a call throws a TypeError.
void ljs_set_host(ljs_script *script, const char *name);

// Answer host calls in a callback instead: the entry does not return LJS_HOST, and the
// engine calls CALL on the stack of the thread that made the entry. This is much faster.
// It applies to all realms of SCRIPT, from the next host call on. NULL ends it.
//
// REALM made the call. ARGS and what they point to are valid until CALL returns. The
// host may write to LJS_BYTES arguments. *RESULT is undefined at first and takes the same
// values as ljs_resume, also LJS_ERROR to throw. The engine reads it as soon as CALL
// returned, so what it points to must stay valid until the next call of CALL or
// until the entry returns. Any other value throws a TypeError. Then its external
// memory stays with the host.
//
// CALL returns LJS_OK, or LJS_HOST to answer later. Then *RESULT is not used, the entry
// returns LJS_HOST, and the host goes on with ljs_resume as if there was no callback.
//
// CALL can make nested entries, which can call it again, and use all functions that are
// allowed while a host call waits, but not ljs_resume or ljs_continue for its own call.
// If a nested entry returns LJS_HOST or LJS_PAUSED, finish that entry before CALL returns:
// the process aborts otherwise. After ljs_interrupt the script stops once CALL returned.
// CALL must not free the main script and must not leave with longjmp or an exception.
typedef int (*ljs_host_call)(ljs_script *realm, const ljs_value *args, size_t count, ljs_value *result, void *context);
// Any time on the thread of the script. LJS_LIMIT without memory.
int ljs_set_host_call(ljs_script *script, ljs_host_call call, void *context);

// The arguments of the pending host call, or zero without one. They stay valid
// until the next entry. The host may write to LJS_BYTES arguments.
size_t ljs_host_args(ljs_script *script, const ljs_value **args);

// The realm that made the pending host call, or NULL.
ljs_script *ljs_host_realm(ljs_script *script);

// Give the pending host call its result and continue the innermost suspended
// entry. NULL means undefined. Returns what that entry returns:
//   LJS_OK       finished, *out holds its value
//   LJS_HOST     the next host call waits
//   LJS_PENDING  only for ljs_start, ljs_poll and ljs_run, see there
//   LJS_THROWN   uncaught exception, *out is the LJS_STRING String(error) and the stack
//   LJS_INVALID  wrong state or value, nothing ran. A host call that waits still waits.
//   LJS_LIMIT    engine limit that the script could not catch
//   LJS_INTERRUPTED  ljs_interrupt stopped it, see there
// The realm stays usable after every error. If live data fills the heap (1.4 GiB),
// drop some of it and call ljs_gc. OUT may be NULL. *out stays valid
// until the next entry, which can still take it or the arguments as its own values.
// It is undefined for all other statuses.
int ljs_resume(ljs_script *script, const ljs_value *result, ljs_value *out);

// Run the main script or module graph and its microtasks once. LJS_PENDING
// means that top-level await still waits. Poll until it settles. Timers do not
// make ljs_start pending.
int ljs_start(ljs_script *script, ljs_value *out);

// Call a function by its property path from globalThis, such as "f" or "a.f".
// The value before the last dot is the receiver. At most 4096 arguments.
//
// Allowed while idle and, nested, while a host call waits. Finish the nested
// entry before you resume the outer host call. Only an outermost entry drains
// microtasks at its end. A microtask that throws makes it return LJS_THROWN.
int ljs_call(ljs_script *script, const char *function, const ljs_value *args, size_t count, ljs_value *out);

// Keep an LJS_OBJECT that the script passed or returned, until ljs_drop. Use the
// realm that gave the value. The reference belongs to it, and ljs_free of the
// realm drops it. The value must still be valid: call this before the next
// entry. Arguments and *out stay valid. Returns 0 on failure.
typedef uint64_t ljs_ref;
ljs_ref ljs_hold(ljs_script *script, const ljs_value *value);
// Dropping 0 or an old reference does nothing.
void ljs_drop(ljs_script *script, ljs_ref ref);

// Like ljs_call, with a function from ljs_hold and an undefined receiver.
// Returns LJS_INVALID if the reference is not from this realm or was dropped.
int ljs_call_ref(ljs_script *script, ljs_ref function, const ljs_value *args, size_t count, ljs_value *out);

// Run SOURCE as a later classic script in the global scope. The debugger and
// profiles show NAME, which can be NULL. The same nesting rules apply.
int ljs_eval(ljs_script *script, const char *name, const char *source, size_t length, ljs_value *out);

// The skeleton of a classic script lists its functions. With it, the engine reads
// a function only when something calls it, and runs the text in place without a copy.
// Make it when you build your program. It depends on the version of the engine, not on
// the CPU. Returns NULL for a syntax error, invalid UTF-8 or a text with U+0000. Free
// the result with free().
void *ljs_skeleton(const char *source, size_t length, size_t *skeleton_length);

// A script with its skeleton. The source has a NUL byte behind its LENGTH bytes. Source and
// skeleton must stay valid and unchanged until ljs_free of the main script. They can be
// read-only, and all scripts and threads can share them. The skeleton is aligned to 4 bytes.
// If it is NULL or made from another text or by another version of the engine, this is
// the same as ljs_eval, which copies the source. The same applies to debug code.
typedef struct {
  const char *name, *source;
  size_t length;
  const void *skeleton;
  size_t skeleton_length;
} ljs_code;
int ljs_eval_code(ljs_script *script, const ljs_code *code, ljs_value *out);

// Stop the script that a started SCRIPT runs now. This is the only entry that any
// thread may call at any time before ljs_free. Pass the main script. Script code
// cannot catch the stop, and its finally blocks do not run. The outermost entry
// and all nested ones return LJS_INTERRUPTED. If a host call waits, resume it as
// usual: that returns LJS_INTERRUPTED too. Without a running or suspended entry,
// this does nothing. The realm stays usable. Microtasks that did not run stay
// queued for the next entry.
//
// Loops, calls, waits and regular expressions test for this. A long built-in
// without callbacks, such as fill() on a huge array, ends first.
void ljs_interrupt(ljs_script *script);

// Run the microtasks of all realms and report unhandled rejections now. Unlike
// the end of a nested entry, this also works while a host call waits, so a host
// function can offer a microtask checkpoint to its script.
int ljs_drain(ljs_script *script, ljs_value *out);

// On a started script, ljs_poll and ljs_run are for the main script while it is
// idle. They handle events of all its realms. ljs_poll handles at most one event
// and its microtasks. It returns LJS_PENDING while events remain or the main
// module still waits, else LJS_OK. ljs_run waits for all of them. Both can return
// LJS_HOST and LJS_THROWN, and *result is then NULL or the error text. After
// an error, call them again to go on. Atomics.wait throws in all entries but ljs_run.
//
// After the microtasks of an entry, a started script calls the function
// globalThis.__ljsUnhandledRejection(reason, promise), if there is one, for each
// promise that was rejected without a handler, in the realm of the promise.

// Milliseconds until ljs_poll has work for a started main script: 0 for now and
// INFINITY without timers, timeouts, jobs and events. Then it has work again only
// after an entry, a collection or a wake. A script that left garbage or free pages
// and then stays idle for five seconds is work too: ljs_poll collects and gives the
// free memory back to the system.
double ljs_next_event(ljs_script *script);
// Call WAKE when another thread adds an event, by Atomics.notify, ljs_resolve or
// ljs_reject. It runs on that thread under a lock, so it must not use this API.
void ljs_set_wake(ljs_script *script, void (*wake)(void *context), void *context);

// Add a realm with its own globals to a started script while it is idle or a
// host call waits. It shares the thread and event loop, and each entry above
// except ljs_start takes it. PRELUDE is optional and runs first. To let it use the host
// function or stop in the debugger, pass NULL, then use ljs_set_host and ljs_eval.
// NULL on failure.
// op() works only in the main realm.
ljs_script *ljs_new_realm(ljs_script *script, const char *prelude);

// Collect garbage in all realms, while idle or while a host call waits. The
// current arguments and *out stay valid.
void ljs_gc(ljs_script *script);
// Tell the engine that a stop of some milliseconds hurts nobody now: a frame was just
// shown, or the loop is about to wait. It then collects in the realms that opened
// enough memory since their last collection, so that fewer collections fall into a
// task. Costs a few compares if none is due. Same states as ljs_gc. Returns 1 if
// it collected.
int ljs_slack(ljs_script *script);
// Objects of this realm hold BYTES more of host memory. The next collection starts
// sooner, as if the script had allocated them. Give the same bytes back as a negative
// number once the host freed them, so that they no longer count as live.
void ljs_charge(ljs_script *script, ptrdiff_t bytes);
// Take one block of LJS_EXTERNAL memory that no script can reach any more, or
// NULL if there is none. The host can then reuse or free it. Each buffer returns
// its memory once, after a collection or after its script detached it. transfer() without
// a new length moves the memory to the new buffer. The engine
// also collects on its own, so check this from time to time without ljs_gc too.
void *ljs_released(ljs_script *script);
// Live bytes at the last collection plus the memory opened since then, for all
// realms. Wasm, external memory and buffers over 1 MiB are included. Compiled
// code is not.
size_t ljs_heap_bytes(ljs_script *script);

// Debugger, for started scripts.

// With ON, the main scripts that this thread compiles from now on have debug code,
// also in their modules, realms and later scripts. Such code can stop at statements
// and keeps its source text until ljs_free. It leaves the JIT only while it can stop:
// with a breakpoint, a pause on exceptions, a `debugger` statement, a step or ljs_pause.
void ljs_set_debug(int on);

// When debug code stops, the entry returns LJS_PAUSED. Until ljs_continue, the host
// can use the functions below and nested entries, as during a host call. After an
// exception, ljs_host_args gives the thrown value.
enum {
  LJS_PAUSE_BREAKPOINT = 1,
  LJS_PAUSE_STATEMENT,   // debugger;
  LJS_PAUSE_STEP,
  LJS_PAUSE_REQUEST,     // ljs_pause
  LJS_PAUSE_THROW
};
// One of these, or 0 if the script is not paused.
int ljs_pause_reason(ljs_script *script);

enum {
  LJS_STEP_NONE,  // run to the next stop
  LJS_STEP_INTO,  // stop at the next statement
  LJS_STEP_OVER,  // the same, but not in functions that this one calls
  LJS_STEP_OUT    // stop in the caller
};
// Leave the pause. Returns what ljs_resume returns, or LJS_PAUSED. A step ends
// with the outermost entry.
int ljs_continue(ljs_script *script, int step, ljs_value *out);

// Stop at the first statement at or after a place in each script with this name,
// now and later. Lines and columns start at 1, columns count bytes, and column 0 is
// the start of the line. The names are those of modules and of ljs_eval.
int ljs_set_breakpoint(ljs_script *script, const char *name, uint32_t line, uint32_t column, int on);

// Stop at the next statement. Any thread may call this before ljs_free.
void ljs_pause(ljs_script *script);

enum { LJS_THROWS_NONE, LJS_THROWS_UNCAUGHT, LJS_THROWS_ALL };
// Stop when an exception is thrown. Uncaught ones have no try statement around them
// in the running functions. A finally block counts as one until it ends.
void ljs_pause_on_throw(ljs_script *script, int mode);

// The scripts with debug code. A frame has the index of its script here. This and
// the lists below stay valid until the next call of the same function or entry.
typedef struct {
  const char *name, *text;
  size_t length;
  ljs_script *realm;  // NULL after ljs_free of the realm
} ljs_source;
size_t ljs_sources(ljs_script *script, const ljs_source **sources);

typedef struct {
  const char *function;
  uint32_t source, line, column;  // line is 0 in code without a place
} ljs_frame;
// The functions of the realm that is paused or waits in a host call, innermost first.
size_t ljs_frames(ljs_script *script, const ljs_frame **frames);

typedef struct {
  const char *name;
  uint32_t scope;  // 0 is the innermost
} ljs_name;
// The variables that a frame can use, without globals. An inner one hides outer
// ones with the same name. Read and write them with ljs_frame_eval.
size_t ljs_frame_names(ljs_script *script, size_t frame, const ljs_name **names);

// An entry that runs SOURCE like a direct eval at the place of the frame. It does
// not stop. New var declarations of the code become globals.
int ljs_frame_eval(ljs_script *script, size_t frame, const char *source, size_t length, ljs_value *out);

// Profiles and snapshots are JSON for Chrome DevTools. Release them with free().

// Sample the functions of a started main script each INTERVAL microseconds, or each
// millisecond for 0. Call this on the thread that runs the script. Running code
// does not get slower. A function that the JIT inlined counts as its caller.
// Linux uses SIGPROF. LJS_INVALID if this thread blocks it. LJS_LIMIT for x64 code
// on Windows for ARM64.
int ljs_profile_start(ljs_script *script, uint32_t interval);
// The text of a .cpuprofile file, or NULL without a profile.
char *ljs_profile_stop(ljs_script *script, size_t *length);

// Collect garbage and describe the objects of one realm, while idle or while a host
// call waits. The text of a .heapsnapshot file, or NULL on failure. Objects keep
// their ids, so DevTools can compare two snapshots.
char *ljs_heap_snapshot(ljs_script *script, size_t *length);

#ifdef __cplusplus
}
#endif

#endif

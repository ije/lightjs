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

// With MODULE, such as "react/jsx-runtime", the main scripts that this thread compiles
// from now on can use JSX in their modules, also in ones that load later. NULL, the
// default, turns it off. A module with JSX imports jsx, jsxs and Fragment from MODULE
// through the loader, as far as it uses them:
//   <a b="c" key={k}>{d}</a>  jsx("a", {b: "c", children: d}, k)
//   <A.B {...c}>d<e/></A.B>   jsxs(A.B, {...c, children: ["d", jsx("e", {})]})
//   <>d</>                    jsx(Fragment, {children: "d"})
// Scripts and eval code have no JSX. As in .tsx files, a generic arrow function in a
// module then needs <T,>(x) => x. Keep the string valid until the next call.
void ljs_set_jsx_runtime(const char *module);

// The source is TypeScript. All of its types are erased, also syntax that the type
// annotations proposal does not have: f<T>(x), <T>x, satisfies, declare and overloads.
#define LJS_ANALYZE_TYPESCRIPT 1
#define LJS_ANALYZE_JSX 2     // modules can have JSX
#define LJS_ANALYZE_ASSIGN 4  // erase class fields without a value in TypeScript
#define LJS_ANALYZE_MODULE 8  // only a module, or
#define LJS_ANALYZE_SCRIPT 16 // only a script. By default, a script if it is no valid module

// Offsets are bytes in the source.
typedef struct {
  uint32_t start, end;
  uint32_t next;  // with a statement or an assignment expression at this token: the index of the token after it
  uint8_t kind, flags;
} ljs_token;

enum {
  LJS_TOKEN_PUNCTUATOR, LJS_TOKEN_NAME /* or keyword */, LJS_TOKEN_NUMBER, LJS_TOKEN_STRING,
  LJS_TOKEN_TEMPLATE /* `a`, or `a${ of a template that ends at }b` */, LJS_TOKEN_REGEXP, LJS_TOKEN_PRIVATE /* #a */
};
#define LJS_TOKEN_NEWLINE 1   // first on its line
#define LJS_TOKEN_STATEMENT 2 // starts a statement
#define LJS_TOKEN_FUNCTION 4  // in a function

// An edge of the module graph.
typedef struct {
  const char *specifier;
  uint32_t start, end;                      // the statement or call
  uint32_t specifier_start, specifier_end;  // with the quotes
  uint8_t kind;
} ljs_request;

enum {
  LJS_REQUEST_IMPORT, LJS_REQUEST_DEFER, LJS_REQUEST_SOURCE,  // import, import defer, import source
  LJS_REQUEST_EXPORT, LJS_REQUEST_EXPORT_ALL,                 // export {a} from, export * from
  LJS_REQUEST_DYNAMIC, LJS_REQUEST_DYNAMIC_DEFER, LJS_REQUEST_DYNAMIC_SOURCE  // import("a")
};

typedef struct {
  char *code;             // the source with spaces for its types, at the same offsets
  ljs_request *requests;  // in source order, without types and unknown specifiers
  size_t request_count;
  ljs_token *tokens;      // of code
  size_t token_count;
  int module;      // has import or export statements, also only for types
  int script;      // is no valid module: a script, or a CommonJS file, which can use return
  int jsx;         // bits for the exports of the JSX runtime in use: jsx, jsxs and Fragment
  uint32_t field;  // with LJS_ANALYZE_ASSIGN: 1 + the offset of the first class member with a field that
                   // assigns after super() or has a computed name, or zero
} ljs_analysis;

// Read a source without running it, to build a module graph. On failure, *result is NULL,
// *error_offset is the place, and *message is a static text for TypeScript that would need
// generated code, such as enum, or NULL for other errors. Any thread can call this.
int ljs_analyze(ljs_analysis **result, const char *source, unsigned flags, size_t *error_offset, const char **message);
void ljs_free_analysis(ljs_analysis *analysis);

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
// reads the arguments and calls ljs_resume. No C callback is involved.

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
  LJS_SHARED    // From the host only: a new SharedArrayBuffer, WebAssembly.Memory or WebAssembly.Module
                // for the ljs_shared in data. The script takes a reference of its own.
};

// Text from script is WTF-8 with U+0000 as C0 80, and NUL-terminated. Text
// from the host is UTF-8 of any bytes. Invalid sequences become U+FFFD.
typedef struct ljs_value {
  uint32_t type, flags;  // flags are zero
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
// A SyntaxError of a source has its own place as the first frame, without a function.
// If the realm has the function __ljsImport(specifier, referrer, type), import() of
// a module that the loader does not find gives its result, or waits for its promise.
// TYPE is undefined, "text", "json" or "bytes".

// Install the global function NAME. Call this before ljs_start, or at any time
// between entries for a realm from ljs_new_realm. Only a started script can
// call the function. During ljs_new_realm a call throws a TypeError.
void ljs_set_host(ljs_script *script, const char *name);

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
// after an entry, a collection or a wake.
double ljs_next_event(ljs_script *script);
// Call WAKE when another thread adds an event, by Atomics.notify, ljs_resolve or
// ljs_reject. It runs on that thread under a lock, so it must not use this API.
void ljs_set_wake(ljs_script *script, void (*wake)(void *context), void *context);

// Add a realm with its own globals to a started script while it is idle or a
// host call waits. It shares the thread and event loop, and each entry above
// except ljs_start takes it. PRELUDE is optional and runs first. To let it use the host
// function, pass NULL, then use ljs_set_host and ljs_eval. NULL on failure.
// op() works only in the main realm.
ljs_script *ljs_new_realm(ljs_script *script, const char *prelude);

// Collect garbage in all realms, while idle or while a host call waits. The
// current arguments and *out stay valid.
void ljs_gc(ljs_script *script);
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
// also in their modules, realms and later scripts. Such code stops at statements,
// runs without the JIT, and keeps its variables and source text until ljs_free.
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
// Linux uses SIGPROF. LJS_INVALID if this thread blocks it.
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

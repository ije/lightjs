#ifdef __aarch64__
#include "asm_arm64.inc"
#ifndef __ARM_FEATURE_JCVT
// Machine code uses fjcvtzs where CPU_JCVT allows it.
.arch armv8.3-a
#endif
#else
#include "asm_x64.inc"
#endif

#include "engine.h"

.text
.p2align 4
#include "js_macros.inc"
Lengine_start:
#include "runtime_callable.inc"
#include "scope.inc"
#include "js_compile.inc"
#include "js_run.inc"
#include "parser.inc"
#include "ops.inc"
#include "native_place.inc"
#include "compile.inc"
#include "gen.inc"
#include "bigint.inc"
#ifdef __aarch64__
#include "interp_arm64.inc"
#include "jit_arm64.inc"
#else
#include "interp_x64.inc"
#ifndef LJS_VM_NOJIT
#include "jit_x64.inc"
#endif
#endif
#include "dynamic.inc"
#include "calendar.inc"
#include "scanner.inc"
#include "text.inc"
#include "string_append.inc"
#include "string_join.inc"
#include "class.inc"
#include "fuse.inc"
#include "private.inc"
#include "with.inc"
#include "runtime.inc"
#include "array.inc"
#include "functions.inc"
#include "coerce.inc"
#include "exception.inc"
#include "module.inc"
#include "iteration.inc"
#include "destructuring.inc"
#include "object.inc"
#include "object_facts.inc"
#include "realm.inc"
#include "gc.inc"
#include "object_methods.inc"
#ifdef __aarch64__
#include "object_copy_arm64.inc"
#endif
#include "json.inc"
// Conditional branches reach 1 MiB, so this is near the middle.
#include "exception_message.inc"
#include "builtin.inc"
#include "date.inc"
#include "symbol.inc"
#include "primitive.inc"
#include "number_methods.inc"
#include "decimal.inc"
#include "decimal_data.inc"
#include "generator.inc"
#include "collection.inc"
#include "promise.inc"
#include "shadow.inc"
#include "temporal.inc"
#ifndef LJS_NO_INTL
#include "intl.inc"
#else
#include "intl_none.inc"
#endif
#include "async.inc"
#include "interp_generator.inc"
#include "disposable.inc"
#include "reflect.inc"
#include "proxy.inc"
#include "array_methods.inc"
#if !defined(__aarch64__) && !defined(LJS_VM_NOJIT) && !defined(LJS_VM_NOOPT)
#include "array_flow_x64.inc"
#endif
#include "array_from.inc"
#include "iterator.inc"
#include "exception_sites.inc"
#include "typed_array.inc"
#include "buffer.inc"
#include "wasm_js.inc"
#include "atomics.inc"
#include "timers.inc"
#include "dom_exception.inc"
#include "structured_clone.inc"
#include "clone_plain.inc"
#ifdef LJS_TEST262
#include "test262_agents.inc"
#endif
#include "string_methods.inc"
#include "uri.inc"
#include "bytes.inc"
#include "regexp.inc"
#include "math.inc"
#ifdef __aarch64__
.set JIT_FAR,1
#include "opt.inc"
#endif
#include "embed.inc"
#ifndef LJS_NO_INTL
.p2align 3
#include "intl_locale_data.inc"
#include "intl_date_data.inc"
.p2align 1
#include "intl_zone_names.inc"
#include "intl_display_data.inc"
#include "intl_relative_data.inc"
.p2align 1
#include "intl_units.inc"
#include "intl_currency_blocks.inc"
#include "intl_words_data.inc"
#endif

Lengine_end:

#ifdef __ELF__
.section .note.GNU-stack,"",%progbits
#endif

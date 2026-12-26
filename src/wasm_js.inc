#include "wasm_layout.inc"
#include "wasm_opcodes.inc"

// Extra fields after the JS function descriptor.
#define WASM_INDEX 64
#define WASM_SIGNATURE 72
#define WASM_ANCHOR 80
#define WASM_OPAQUE 88 // nonzero if JS cannot call the function: v128 or exnref
#define WASM_STUBS 96  // converters of its type, or zero

Lwasm_key: .asciz "WebAssembly"
Lwasm_js_tag: .asciz "JSTag"
Lwasm_module_key: .asciz "module"
Lwasm_instance_key: .asciz "instance"
Lwasm_exports_key: .asciz "exports"
Lwasm_module_tag: .asciz "WebAssembly.Module"
Lwasm_instance_tag: .asciz "WebAssembly.Instance"
Lwasm_compile_name: .asciz "CompileError"
Lwasm_link_name: .asciz "LinkError"
Lwasm_runtime_name: .asciz "RuntimeError"
.p2align 2

// Operations are enumerable, interface objects are not.
.macro wasm_method key,op
  literal Tag+\op
  addr(B,\key)
  invoke(Ladd_property)
  imm(E,WRITABLE+ENUMERABLE+CONFIG)
  st(E,D,24)
.endm

// Add the built-ins listed in [G, H) to C.
Lwasm_rows:
  entry
1:
  ld(A,G,0)
  mask(A,65535)
  imm(B,Tag)
  bits(A,B)
  plus(G,5)
  mov B,G
  invoke(Ladd_property)
  ld(A,G,-5)
  mask(A,65535)
  imm(E,WRITABLE+CONFIG)
  cmp A,WasmValidate
  lo 2f
  imm(E,WRITABLE+ENUMERABLE+CONFIG)
2:
  st(E,D,24)
  invoke(Lskip_name)
  cmp G,H
  lo 1b
  leave

Lwasm_object:
  entry
  invoke(Lnew_object)
  mov R,A
  addr(G,Lwasm_builtins)
  addr(H,Lwasm_get_exports)
  invoke(Lwasm_rows)
  literal Tag+ToStringTagSymbol
  mov B,A
  addr(A,Lwasm_key)
  imm(E,StrTag)
  bits(A,E)
  invoke(Ladd_property)
  imm(E,CONFIG)
  st(E,D,24)
  // The JS exception tag carries one externref.
  imm(B,TAG_TYPES+8)
  invoke(Lmodule_alloc)
  mov B,A
  plus(B,TAG_TYPES)
  st(B,A,0)
  imm(B,1)
  st(B,A,8)
  st(B,A,16)
  imm(B,0x6f)
  st(B,A,TAG_TYPES)
  imm(B,0)
  st(B,A,TAG_INSTANCE)
  imm(B,WasmTag)
  invoke(Lwasm_wrap)
  mov C,R
  untag C
  addr(B,Lwasm_js_tag)
  invoke(Ladd_property)
  imm(E,CONFIG)
  st(E,D,24)
  mov A,R
  leave

Lwasm_proto:
  keep(G,H)
  cmp R,WasmModule
  ne 1f
  addr(G,Lwasm_get_exports)
  addr(H,Lwasm_methods)
  invoke(Lwasm_rows)
1:
  keep(C,R)
  invoke(Lnew_object)
  imm(A,Tag)
  plus(A,R)
  addr(B,Lconstructor_key)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
  cmp R,WasmTag
  ne 5f
  addr(G,Lwasm_tag_tag)
  jump 1f
5:
  cmp R,WasmException
  ne 6f
  wasm_method Lwasm_is_key,WasmExceptionIs
  wasm_method Lwasm_arg_key,WasmExceptionArg
  addr(G,Lwasm_exception_tag)
  jump 1f
6:
  cmp R,WasmTable
  ne 3f
  literal Tag+WasmTableLength
  addr(B,Llength_name)
  invoke(Ladd_property)
  imm(E,ACCESSOR+ENUMERABLE+CONFIG)
  st(E,D,24)
  wasm_method Lwasm_grow_key,WasmTableGrow
  wasm_method Lget_key,WasmTableGet
  wasm_method Lset_key,WasmTableSet
  addr(G,Lwasm_table_tag)
  jump 1f
3:
  cmp R,WasmGlobal
  ne 4f
  literal Tag+WasmGlobalGet
  addr(B,Ldata_key)
  invoke(Ladd_property)
  imm(E,ACCESSOR+ENUMERABLE+CONFIG)
  st(E,D,24)
  literal Tag+WasmGlobalSet
  st(A,D,32)
  wasm_method Lvalue_key,WasmGlobalValue
  addr(G,Lwasm_global_tag)
  jump 1f
4:
  cmp R,WasmMemory
  ne 2f
  literal Tag+WasmBuffer
  addr(B,Ltyped_buffer)
  invoke(Ladd_property)
  imm(E,ACCESSOR+ENUMERABLE+CONFIG)
  st(E,D,24)
  wasm_method Lwasm_grow_key,WasmGrow
  wasm_method Lwasm_fixed_key,WasmFixedBuffer
  wasm_method Lwasm_resizable_key,WasmResizableBuffer
  addr(G,Lwasm_memory_tag)
  jump 1f
2:
  addr(G,Lwasm_module_tag)
  cmp R,WasmInstance
  ne 1f
  addr(G,Lwasm_instance_tag)
  literal Tag+WasmExports
  addr(B,Lwasm_exports_key)
  invoke(Ladd_property)
  imm(E,ACCESSOR+ENUMERABLE+CONFIG)
  st(E,D,24)
1:
  literal Tag+ToStringTagSymbol
  mov B,A
  imm(A,StrTag)
  bits(A,G)
  invoke(Ladd_property)
  imm(E,CONFIG)
  st(E,D,24)
  imm(A,ObjTag)
  bits(A,C)
  take(C,R)
  take(G,H)
  jump Lnative_proto

Lwasm_construct:
  mov F,A
  mov C,D
  mov D,R
  invoke(Lwasm_load)
  mov D,R
  leave

Lwasm_method:
  cmp C,WasmValidate
  eq Lwasm_load
  entry
  cmp C,WasmModuleImports
  lo 1f
  cmp C,WasmCustomSections
  ls Lwasm_describe
  cmp C,WasmBuffer
  lo 1f
  cmp C,WasmTableLength
  lo Lwasm_memory_method
  cmp C,WasmGlobalGet
  lo Lwasm_table_method
  cmp C,WasmExceptionIs
  lo Lwasm_global_method
  cmp C,WasmExports
  lo Lwasm_exception_method
  invoke(Lrequire_object)
  untag A
  ld(B,A,8)
  cmp B,WasmInstance
  ne Lthrow_type_error
  ld(A,A,32)
  leave
1:
  keep(C,D)
  keep(F,F)
  invoke(Lpromise_new)
  mov R,A
  take(F,B)
  take(C,D)
  addr(A,Lwasm_reject)
  protect
  invoke(Lwasm_load)
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  mov C,R
  invoke(Lpromise_resolve)
  leave
Lwasm_reject:
  mov C,R
  imm(B,2)
  invoke(Lpromise_settle)
  leave

#include "wasm_js_compile.inc"
#include "wasm_js_imports.inc"
#include "wasm_js_instance.inc"
#include "wasm_js_call.inc"
#include "wasm_js_module.inc"
#include "wasm_js_tags.inc"
#include "wasm_js_callback.inc"
#include "wasm_js_strings.inc"
#include "wasm_js_objects.inc"
#include "wasm_js_values.inc"
#include "wasm_js_memory.inc"
#include "wasm_js_gc.inc"

// Call built-in functions through the table of native_table.

#include "native_table.inc"
#include "native_direct.inc"
#ifndef __aarch64__
#include "native_direct_x64.inc"
#endif

Lnative_call:
  cmp F,0
  ne 2f
  imm(E,Tag)
  keep(A,E)
  mov B,SP
  jump 3f
2:
  minus(F,1)
  ld(E,D,-16)
  st(A,D,-16)
  st(E,D,-8)
3:
  mov A,F
  jump Ltail_target

// Built-ins read flat strings. Flatten rope arguments and the receiver, unless the
// flags of the function say that it can read them.
// In: A = argument count, C = function, D = function and receiver pair
// Clobbers: E, F, G, H, T
// Preserves: A, B, C, D, P, K, J, S, R
Lflat_call:
  entry
  keep(A,B)
  keep(D,C)
  mov R,A
  imm(E,Tag)
  minus(C,E)
  imm(A,0)
  imm(E,NATIVE_COUNT)
  cmp C,E
  hs 1f
  native_address E,Lnative_flags
  plus(E,C)
  byte(a,E,0)
1:
  mov E,D
  mov C,A
  mask(A,KEEP_THIS)
  cmp A,0
  ne 1f
  ld(A,E,8)
  invoke(Lflatten)
  st(A,E,8)
1:
  mask(C,KEEP_ARGS)
  cmp C,0
  ne 2f
1:
  cmp R,0
  eq 2f
  minus(E,16)
  ld(A,E,0)
  invoke(Lflatten)
  st(A,E,0)
  minus(R,1)
  jump 1b
2:
  take(D,C)
  take(A,B)
  leave

// Run the built-in function C in the frame of Ldispatch. Its entry gets
//   A = receiver, B = last argument, C = id, D = function and receiver pair,
//   F = argument count, R = SP
// and goes to Ldispatch_done with the result in A.
Lnative_method:
  // Only a rope has bit 47 set in its value and needs a call.
  ld(E,D,8)
  mov G,D
  mov F,A
1:
  jz(F,2f)
  minus(G,16)
  ld(H,G,0)
  bits(E,H)
  minus(F,1)
  jump 1b
2:
#ifdef __aarch64__
  tbz E,47,3f
#else
  bt E,47
  jnc 3f
#endif
  invoke(Lflat_call)
3:
  mov F,A
  ld(A,D,8)
  imm(E,Tag)
  minus(C,E)
  imm(E,NATIVE_COUNT)
  cmp C,E
  hs 4f
  native_address E,Lnative_entries
#ifdef __aarch64__
  ldrsw G,[E,C,lsl 2]
#else
  movsxd G,dword ptr [E+C*4]
#endif
  plus(E,G)
  goto(E)
4:
  imm(E,Tag)
  plus(C,E)
  imm(E,ObjTag)
  cmp C,E
  lo Lthrow_not_callable
  untag C
  ld(E,C,8)
  imm(A,Tag)
  cmp E,FnPrototype
  eq Ldispatch_done
  cmp E,HostDDA
  ne Lthrow_not_callable
  plus(A,1)
  jump Ldispatch_done

// An entry that calls a routine with the registers of Lnative_method.
.macro native_routine label,target,ref=0
\label:
.if \ref
  minus(C,NativeRef)
.endif
  invoke(\target)
  jump Ldispatch_done
.endm
// The same for one that ends the call itself.
.macro native_ref label,target
\label:
  minus(C,NativeRef)
  jump \target
.endm
// Enter an operation of Lunary with the first argument, or with the count for COUNT.
.macro native_unary label,target,count=0
\label:
.if \count
  mov A,F
.else
  native_first
.endif
  invoke(992f)
  jump Ldispatch_done
992:
  entry
  mov R,C
  minus(R,NativeRef)
  jump \target
.endm
// Enter an operation of Lbinary with the first argument in B and the second in A.
.macro native_binary label,target
\label:
  invoke(992f)
  jump Ldispatch_done
992:
  entry
  mov R,C
  minus(R,NativeRef)
  native_first
  mov B,A
  imm(A,Tag)
  cmp F,2
  lo \target
  ld(A,D,-32)
  jump \target
.endm

  native_routine Lnative_new_error,Lerror_new
  native_routine Lnative_legacy,Lobject_legacy
  native_routine Lnative_array_method,Larray_methods
  native_routine Lnative_string_method,Lstring_methods
  native_routine Lnative_group,Lgroup_by
  native_routine Lnative_promise,Lpromise_method
  native_routine Lnative_async,Lasync_request
  native_routine Lnative_factory,Larray_factory
  native_routine Lnative_proxy,Lproxy_create,1
  native_routine Lnative_regexp,Lregexp_method,1
  native_routine Lnative_regexp_legacy,Lregexp_legacy,1
  native_routine Lnative_regexp_escape,Lregexp_escape_text,1
  native_routine Lnative_raw,Lstring_raw,1
  native_routine Lnative_aggregate,Laggregate_error,1
  native_routine Lnative_object_method,Lobject_methods,1
  native_routine Lnative_json,Ljson_method,1
  native_routine Lnative_reflect,Lreflect,1
  native_routine Lnative_uri,Luri_method,1
  native_routine Lnative_error_method,Lerror_method,1
  native_routine Lnative_bytes,Lbytes_method,1
  native_routine Lnative_suppressed,Lresource_new
  native_routine Lnative_resource,Lresource_method
  native_routine Lnative_random,Lrandom_method
  native_routine Lnative_iter_dispose,Lasync_iter_dispose
  native_routine Lnative_wasm,Lwasm_method
  native_routine Lnative_temporal,Ltemporal_method
  native_routine Lnative_intl,Lintl_method
  native_routine Lnative_clone,Lstructured_clone

  native_ref Lnative_needs_new,Lthrow_needs_new_ref
  native_ref Lnative_date_ref,Ldate_native
  native_ref Lnative_typed,Ltyped_method
  native_ref Lnative_array_next,Larray_iterator_next
  native_ref Lnative_buffer,Lbuffer_method
  native_ref Lnative_atomic,Latomic_method
  native_ref Lnative_iterator,Literator_method
  native_ref Lnative_typed_static,Ltyped_static

  native_unary Lnative_boolean,Lboolean
  native_unary Lnative_is_nan,Lis_nan
  native_unary Lnative_is_finite,Lis_finite
  native_unary Lnative_global_nan,Lglobal_is_nan
  native_unary Lnative_global_finite,Lglobal_is_finite
  native_unary Lnative_symbol,Lsymbol_make
  native_unary Lnative_bigint,Lto_bigint
  native_unary Lnative_is_array,Lis_array
  native_unary Lnative_object_unary,Lobject_unary
  native_unary Lnative_integer,Linteger_test
  native_unary Lnative_parse_float,Lparse_float
  native_unary Lnative_from_char,Lfrom_char,1
  native_unary Lnative_math,Lunary_number

  native_binary Lnative_is,Lequality
  native_binary Lnative_binary_math,Lbinary_number
  native_binary Lnative_create,Lobject_create
  native_binary Lnative_set_proto,Lset_proto
  native_binary Lnative_own_query,Lown_key_query
  native_binary Lnative_define_many,Ldefine_many
  native_binary Lnative_parse_int,Lparse_int

// Object.keys lists the names of an ordinary object without a call of the runtime.
Lnative_keys:
  jz(F,Lnative_object_unary)
  ld(A,D,-16)
  keep(C,D)
  keep(F,G)
  invoke(Lkey_list)
  take(F,G)
  take(C,D)
  eq Ldispatch_done
  jump Lnative_object_unary
Lnative_number:
  imm(A,0)
  cmp F,0
  eq Ldispatch_done
  jump Lnative_math
Lnative_string:
  cmp F,0
  eq 1f
  ld(A,D,-16)
  invoke(2f)
  jump Ldispatch_done
1:
  addr(A,Lempty)
  imm(B,StrTag)
  bits(A,B)
  jump Ldispatch_done
2:
  entry
  mov R,ToString
  jump Lto_string
Lnative_define:
  invoke(1f)
  jump Ldispatch_done
1:
  // E = object, B = key, A = descriptor
  entry
  native_first
  mov E,A
  imm(A,Tag)
  mov B,A
  cmp F,2
  lo Ldefine_property
  ld(B,D,-32)
  eq Ldefine_property
  ld(A,D,-48)
  jump Ldefine_property
Lnative_array:
  mov A,F
  invoke(1f)
  jump Ldispatch_done
1:
  entry
  mov R,C
  jump Lmake_array
Lnative_wrap:
  native_first
  imm(C,Wrap)
  invoke(Lunary)
  jump Ldispatch_done
Lnative_new_function:
  mov A,F
  invoke(Lfunction_constructor)
  jump Ldispatch_done
Lnative_special_function:
  mov A,F
  invoke(Lspecial_function_constructor)
  jump Ldispatch_done
Lnative_print:
  mov A,F
  invoke(Lprint_arguments)
  jump Ldispatch_done
Lnative_eval:
  imm(A,Tag)
  cmp F,0
  eq Ldispatch_done
  ld(A,D,-16)
  imm(B,0)
  invoke(Ldynamic_eval)
  jump Ldispatch_done
Lnative_undefined:
  // JavaScript modules do not expose a source-phase module object.
  imm(A,Tag)
  jump Ldispatch_done
Lnative_regexp_next:
  minus(C,NativeRef)
  invoke(Lregexp_iter_next)
  jump Lgenerator_result
Lnative_reflect_apply:
  cmp F,3
  lo Lthrow_array_like
  ld(A,D,-16)
  ld(B,D,-48)
  imm(C,Tag)
  minus(B,C)
  cmp B,1
  ls Lthrow_array_like
  minus(D,16)
  minus(F,1)
  jump Lfunction_apply
Lnative_has_instance:
  invoke(Lcallable)
  ne 2f
  cmp F,0
  eq 2f
  mov B,A
  ld(A,D,-16)
  invoke(Linstance)
  tagged B,2
  plus(A,B)
  jump Ldispatch_done
2:
  literal Tag+2
  jump Ldispatch_done
Lnative_date:
  imm(B,ObjTag)
  cmp A,B
  lo Lthrow_not_date
  mov B,A
  untag B
  ld(D,B,8)
  cmp D,DateCtor
  ne Lthrow_not_date
  cmp C,NativeDateText
  eq Lnative_text
  ld(A,B,32)
  jump Ldispatch_done
Lnative_function_text:
  invoke(Lcallable)
  ne Lthrow_this_function
  jump Lnative_text
Lnative_join:
  cmp F,0
  ne Lthrow_join
Lnative_text:
  invoke(Lto_text)
  imm(B,StrTag)
  bits(A,B)
  jump Ldispatch_done
Lnative_is_proto:
  mov B,A
  native_first
  imm(C,ArrTag)
  cmp A,C
  hs 3f
  invoke(Lcallable)
  ne 4f
3:
  imm(C,Tag)
  mov D,B
  minus(D,C)
  cmp D,1
  ls Lthrow_to_object
4:
  invoke(Lhas_proto)
  tagged B,2
  plus(A,B)
  jump Ldispatch_done
Lnative_own:
  mov B,A
  native_first
  imm(E,Tag)
  mov F,B
  minus(F,E)
  cmp F,1
  hi 8f
  imm(B,2)
  invoke(Lto_primitive)
  jump Lthrow_to_object
8:
  minus(C,NativeOwn)
  plus(C,HasOwn)
  cmp C,HasOwn
  eq 8f
  imm(C,Enumerable)
8:
  invoke(1f)
  jump Ldispatch_done
1:
  entry
  mov R,C
  jump Lown_key_query
Lnative_push:
  imm(B,ArrTag)
  cmp A,B
  lo Lthrow_receiver
  imm(B,ErrorTag)
  cmp A,B
  hs Lthrow_receiver
4:
  cmp F,0
  eq 5f
  minus(D,16)
  keep(D,F)
  mov B,A
  ld(A,D,0)
  imm(C,91)
  invoke(Lbinary)
  take(D,F)
  minus(F,1)
  jump 4b
5:
  untag A
  ld(A,A,0)
#ifdef __aarch64__
  ucvtf d0,A
#else
  cvtsi2sd xmm0,A
#endif
  fpout(A)
  jump Ldispatch_done
Lnative_hypot:
  minus(C,NativeRef)
Lnative_reduce:
  mov A,F
  shlq(A,16)
  bits(A,C)
  invoke(Lmath_reduce)
  jump Ldispatch_done
Lnative_minmax:
  minus(C,NativeRef)
#ifdef __aarch64__
  cmp F,2
  ne Lnative_reduce
  ldr E,[D,-16]
  ldr G,[D,-32]
  cmp E,JS_TAG
  ccmp G,JS_TAG,2,LO
  hs Lnative_reduce
  fmov d0,E
  fmov d1,G
  fcmp d0,d1
  b.vs Lnative_reduce
  cmp C,Min
  ne 1f
  fmin d0,d0,d1
  b 2f
1:
  fmax d0,d0,d1
2:
  fmov A,d0
  b Ldispatch_done
#else
  jump Lnative_reduce
#endif

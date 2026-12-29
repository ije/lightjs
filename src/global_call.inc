// Call built-in functions that need no receiver.

// First-class built-ins take the same arguments as a direct call.
Lglobal_call:
  // Most calls are of functions that only take a number.
  mov T,C
  minus(T,NativeRef+Abs)
  cmp T,GlobalFinite-Abs
  hi 1f
  minus(C,NativeRef)
  jump Lnative_argument
1:
  cmp C,BigIntN
  eq Lbigint_bits
  cmp C,BigUintN
  eq Lbigint_bits
  cmp C,NativeRef+Keys
  ne 1f
  minus(C,NativeRef)
  jz(F,Lnative_argument)
  ld(A,D,-16)
  keep(C,D)
  keep(F,G)
  invoke(Lkey_list)
  take(F,G)
  take(C,D)
  eq Ldispatch_done
  jump Lnative_argument
1:
  cmp C,WasmModule
  lo 1f
  cmp C,WasmExports
  hi 1f
  cmp C,WasmCompileError
  lo Lthrow_needs_new
  cmp C,WasmRuntimeError
  hi 2f
  invoke(Lerror_new)
  jump Ldispatch_done
2:
  invoke(Lwasm_method)
  jump Ldispatch_done
1:
  cmp C,AbstractModuleCtor
  eq Lthrow_needs_new
  cmp C,AbstractModuleTag
  ne 1f
  // JavaScript modules do not expose a source-phase module object.
  imm(A,Tag)
  jump Ldispatch_done
1:
  cmp C,AsyncIterSelf
  eq Ldispatch_done
  cmp C,AsyncIterDispose
  ne 1f
  invoke(Lasync_iter_dispose)
  jump Ldispatch_done
1:
  cmp C,MathHalf
  eq Lmath_half
  cmp C,MathSum
  eq Lmath_sum
  cmp C,NativeRef+ShadowCtor
  eq Lthrow_needs_new
  cmp C,ShadowEvaluate
  eq Lshadow_method
  cmp C,ShadowImport
  eq Lshadow_method
  cmp C,NativeRef+FinalCtor
  eq Lthrow_needs_new
  cmp C,FinalRegister
  eq Lfinal_method
  cmp C,FinalUnregister
  eq Lfinal_method
  cmp C,NativeHasInstance
  ne 1f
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
1:
  cmp C,NumberFixed
  lo 1f
  cmp C,MathRandom
  lo Lprimitive_methods
  ne 1f
  invoke(Lrandom_method)
  jump Ldispatch_done
1:
  cmp C,GenFnCtor
  lo 1f
  cmp C,AsyncGenFnCtor
  hi 1f
  mov A,F
  invoke(Lspecial_function_constructor)
  jump Ldispatch_done
1:
  cmp C,NativeObjectLocale
  lo 1f
  cmp C,LegacyGetSetter
  hi 1f
  invoke(Lobject_legacy)
  jump Ldispatch_done
1:
  cmp C,NativeNumberLocale
  eq Lprimitive_methods
  cmp C,NativeBigLocale
  eq Lprimitive_methods
  cmp C,BufferImmutable
  lo 1f
  cmp C,BufferTransferImmutable
  ls Lbuffer_method
1:
  cmp C,ArrayFromAsync
  eq 3f
  cmp C,NativeRef+ArrayFrom
  eq 3f
  cmp C,NativeRef+ArrayOf
  ne 1f
3:
  invoke(Larray_factory)
  jump Ldispatch_done
1:
  cmp C,DisposableCtor
  lo 1f
  cmp C,AsyncDisposeState
  hi 1f
  cmp C,SuppressedCtor
  lo Lthrow_needs_new
  ne 2f
  invoke(Lresource_new)
  jump Ldispatch_done
2:
  invoke(Lresource_method)
  jump Ldispatch_done
1:
  minus(C,NativeRef)
  cmp C,Print
  ne 1f
  mov A,F
  invoke(Lprint_arguments)
  jump Ldispatch_done
1:
  cmp C,DateCtor
  eq Ldate_native
  cmp C,DateNow
  lo 1f
  cmp C,DateLast
  ls Ldate_native
  cmp C,UriEncode
  lo 1f
  cmp C,UriUnescape
  ls 2f
  cmp C,BytesTo64
  hi 1f
  cmp C,BytesFromHex
  lo 3f
  invoke(Lbytes_method)
  jump Ldispatch_done
3:
  invoke(Lerror_method)
  jump Ldispatch_done
2:
  invoke(Luri_method)
  jump Ldispatch_done
1:
  cmp C,AggregateCtor
  ne 1f
  invoke(Laggregate_error)
  jump Ldispatch_done
1:
  cmp C,JsonParse
  lo 1f
  cmp C,JsonIsRaw
  hi 1f
  invoke(Ljson_method)
  jump Ldispatch_done
1:
  cmp C,ObjectAssign
  lo 1f
  cmp C,ObjectDescriptors
  hi 1f
  invoke(Lobject_methods)
  jump Ldispatch_done
1:
  cmp C,Function
  ne 1f
  mov A,F
  invoke(Lfunction_constructor)
  jump Ldispatch_done
1:
  cmp C,Eval
  ne 1f
  imm(A,Tag)
  cmp F,0
  eq Ldispatch_done
  ld(A,D,-16)
  imm(B,0)
  invoke(Ldynamic_eval)
  jump Ldispatch_done
1:
  cmp C,IteratorCtor
  lo 1f
  cmp C,IterDispose
  ls Literator_method
1:
  cmp C,RegExpCtor
  eq Lregexp_native
  cmp C,StringRaw
  ne 1f
  invoke(Lstring_raw)
  jump Ldispatch_done
1:
  cmp C,RegExpNext
  ne 1f
  invoke(Lregexp_iter_next)
  jump Lgenerator_result
1:
  cmp C,RegExpAll
  ne 1f
  invoke(Lregexp_method)
  jump Ldispatch_done
1:
  cmp C,RegExpCompile
  lo 1f
  cmp C,RegExpInput+13
  hi 1f
  invoke(Lregexp_legacy)
  jump Ldispatch_done
1:
  cmp C,438
  eq Ldispatch_done
  cmp C,437
  ne 1f
  invoke(Lregexp_escape_text)
  jump Ldispatch_done
1:
  cmp C,SetCtor
  lo 1f
  cmp C,PromiseCtor
  ls Lthrow_needs_new_ref
1:
  cmp C,TypedMethods
  lo 1f
  cmp C,ArrayNext
  eq Larray_iterator_next
  cmp C,364
  ls Ltyped_method
  cmp C,BufferMethods+7
  ls Lbuffer_method
  cmp C,AtomicPause
  ls Latomic_method
  cmp C,TypedOf
  lo 1f
  cmp C,TypedFrom
  ls Ltyped_static
  cmp C,TypedSubarray
  ls Ltyped_method
1:
  cmp C,ProxyCtor
  eq Lthrow_needs_new_ref
  cmp C,ProxyRevocable
  ne 1f
  invoke(Lproxy_create)
  jump Ldispatch_done
1:
  cmp C,RefApply
  lo 1f
  ne 2f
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
2:
  cmp C,RefSetProto
  hi Lthrow_not_callable
  invoke(Lreflect)
  jump Ldispatch_done
1:
  cmp C,Float16View
  hs Lthrow_needs_new_ref
  cmp C,FromChar
  eq 1f
  cmp C,FromPoint
  ne 2f
1:
  mov A,F
  invoke(Lunary)
  jump Ldispatch_done
2:
  cmp C,Hypot
  ne 2f
Lnative_reduce:
  mov A,F
  shlq(A,16)
  bits(A,C)
  invoke(Lmath_reduce)
  jump Ldispatch_done
2:
Lnative_argument:
  imm(A,Tag)
  cmp F,0
  ne 1f
  cmp C,ToString
  ne 3f
  addr(A,Lempty)
  imm(B,StrTag)
  bits(A,B)
  jump Ldispatch_done
3:
  cmp C,ToNumber
  ne 2f
  imm(A,0)
  jump Ldispatch_done
1:
  ld(A,D,-16)
2:
  cmp C,Define
  eq 3f
  cmp C,Throws
  eq 3f
  cmp C,Same
  lo 1f
  cmp C,Is
  ls 3f
1:
  cmp C,Pow
  eq 3f
  cmp C,ParseInt
  eq 3f
  cmp C,Atan2
  eq 3f
  cmp C,Imul
  eq 3f
  cmp C,Create
  lo 2f
  cmp C,DefineMany
  ls 3f
2:
Lnative_unary:
  invoke(Lunary)
  jump Ldispatch_done
3:
  mov B,A
  imm(A,Tag)
  cmp F,2
  lo 4f
  ld(A,D,-32)
4:
  cmp C,Define
  ne 5f
  mov E,B
  mov B,A
  imm(A,Tag)
  cmp F,3
  lo 5f
  ld(A,D,-48)
5:
  invoke(Lbinary)
  jump Ldispatch_done

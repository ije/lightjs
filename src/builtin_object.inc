// Materialize the property object of a built-in function.

// reg = slot of native function REG in NATIVE_TABLE, below its offset.
.macro native_slot reg
  mask(\reg,NATIVE_SLOTS-1)
  shlq(\reg,3)
  plus(\reg,S)
  plus(\reg,CACHE_PAGE)
.endm

// C is a native function or the Math namespace. Preserve the key and value.
// In: C = native function or Math
// Out: C = tagged property object
// Clobbers: D, E, F, G, H, T
// Preserves: A, B, P, K, J, S, R
Lnative_object:
  entry
  keep(A,B)
  mov R,C
  mov D,C
  native_slot D
  ld(C,D,NATIVE_TABLE-CACHE_PAGE)
  jz(C,1f)
  ld(A,C,OBJ_KIND)
  cmp A,R
  eq Lnative_tagged
1:
  mov A,R
  invoke(Lcallable)
  eq 1f
  literal Tag+MathObject
  cmp A,R
  ne Lthrow_native_object
1:
  ld(C,S,NATIVE_CACHE)
2:
  cmp C,0
  eq 3f
  ld(A,C,8)
  cmp A,R
  eq Lnative_ready
  ld(C,C,32)
  jump 2b
3:
  imm(B,56)
  invoke(Lallocate_object)
  imm(A,0)
  st(A,C,40)
  st(A,C,48)
  ld(A,S,NATIVE_CACHE)
  st(A,C,32)
  st(C,S,NATIVE_CACHE)
  st(R,C,8)
  imm(A,Tag)
  minus(R,A)
  cmp R,MathObject
  eq Lnative_globals
  mov A,S
  plus(A,FUNCTION_PROTO)
  imm(B,ObjTag)
  bits(A,B)
  st(A,C,PROTO)
  cmp R,HostRealm
  ne 1f
  addr(G,Lrealm_create_key)
  imm(H,0)
  jump Lnative_fields
1:
  cmp R,HostScript
  ne 1f
  addr(G,Lrealm_eval_key)
  imm(H,1)
  jump Lnative_fields
1:
  cmp R,HostGC
  ne 1f
  addr(G,Lrealm_gc_key)
  imm(H,0)
  jump Lnative_fields
1:
#ifdef LJS_TEST262
  cmp R,AgentStart
  lo 1f
  minus(R,AgentStart)
  addr(G,Lagent_names)
  jump 3f
1:
#endif
  cmp R,SetTimeout
  hs Lnative_globals
  cmp R,IntlLocale
  hs Lintl_native
  cmp R,TmDate
  hs Ltemporal_native
  cmp R,NativeRef+SharedMarker
  ls 1f
  cmp R,NativeRef+AtomicPause
  hi 1f
  minus(R,NativeRef+SharedMarker)
  addr(G,Lshared_names)
  cmp R,AtomicAdd-SharedMarker
  lo 3f
  addr(G,Latomic_names)
  jump 3f
1:
  cmp R,NativeRef+ViewMethods
  lo 1f
  cmp R,NativeRef+BufferMethods+7
  hi 1f
  minus(R,NativeRef+ViewMethods)
  addr(G,Lbuffer_names)
  jump 3f
1:
  cmp R,NativeRef+TypedMethods
  lo 1f
  cmp R,NativeRef+TypedMethods+37
  hs 1f
  minus(R,NativeRef+TypedMethods)
  addr(G,Larray_names)
  jump 3f
1:
  cmp R,ArrayMethods
  lo Lnative_globals
  cmp R,StringMethods+64
  hs 1f
  addr(G,Larray_names)
  minus(R,ArrayMethods)
  cmp R,64
  lo 3f
  minus(R,64)
  addr(G,Lstring_names)
  jump 3f
1:
  cmp R,NativeRef+RefApply
  lo Lnative_globals
  cmp R,NativeRef+RefSetProto
  hi Lnative_globals
  minus(R,NativeRef+RefApply)
  addr(G,Lreflect_arity)
  plus(G,R)
  byte(h,G,0)
  addr(G,Lreflect_names)
  jump 4f
3:
  byte(e,G,0)
  cmp E,255
  eq Lnative_ready
  byte(h,G,1)
  plus(G,2)
  cmp E,R
  eq Lnative_fields
  invoke(Lskip_name)
  jump 3b
4:
  cmp R,0
  eq Lnative_fields
  invoke(Lskip_name)
  minus(R,1)
  jump 4b

Lskip_name:
  byte(e,G,0)
  plus(G,1)
  cmp E,0
  ne Lskip_name
  ret

Lnative_globals:
  cmp R,NativeRef+ToNumber
  ne 1f
  addr(G,Lnumber_names)
  addr(H,Lnumber_constants)
  jump 2f
1:
  cmp R,MathObject
  ne 3f
  literal Tag+ToStringTagSymbol
  mov B,A
  addr(A,Lmath_key)
  imm(E,StrTag)
  bits(A,E)
  invoke(Ladd_property)
  imm(E,CONFIG)
  st(E,D,24)
  addr(G,Lmath_names)
  addr(H,Lmath_constants)
2:
  mov B,G
  ld(A,H,0)
  plus(H,8)
  invoke(Ladd_property)
  imm(E,0)
  st(E,D,24)
  invoke(Lskip_name)
  byte(e,G,0)
  cmp E,0
  ne 2b
3:
  addr(G,Lbuiltins)
  imm(H,0)
  keep(H,H)
1:
  ld(A,G,0)
  mov E,A
  mask(E,65535)
  cmp E,0
  eq 4f
  shrq(A,16)
  mask(A,65535)
  byte(h,G,4)
  plus(G,5)
  cmp E,R
  ne 2f
  st(G,SP,0)
  st(H,SP,8)
2:
  cmp A,R
  ne 3f
  imm(A,Tag)
  plus(A,E)
  mov B,G
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
3:
  invoke(Lskip_name)
  jump 1b
4:
  take(G,H)
  cmp G,0
  eq Lnative_ready
  cmp R,DomException
  ne 1f
  keep(G,H)
  invoke(Ldom_proto)
  take(G,H)
  jump Lnative_proto
1:
  cmp R,WasmModule
  lo 1f
  cmp R,WasmException
  ls Lwasm_proto
  cmp R,WasmRuntimeError
  ls Lnative_error
1:
  cmp R,AbstractModuleCtor
  ne 1f
  keep(G,H)
  keep(C,R)
  invoke(Lnew_object)
  proto_method Lconstructor_key,AbstractModuleCtor
  literal Tag+ToStringTagSymbol
  mov B,A
  literal Tag+AbstractModuleTag
  invoke(Ladd_property)
  imm(E,ACCESSOR+CONFIG)
  st(E,D,24)
  tag_object A,C
  take(C,R)
  take(G,H)
  jump 6f
1:
  cmp R,GenFnCtor
  lo 1f
  cmp R,AsyncGenFnCtor
  hi 1f
  literal Tag+NativeRef+Function
  st(A,C,PROTO)
  // Another realm can ask before this one has such a function.
  keep(G,H)
  keep(C,R)
  cmp R,GenFnCtor
  eq 2f
  mov E,R
  invoke(Lasync_fn_proto)
  jump 3f
2:
  invoke(Lgenerator_fn_proto)
3:
  take(C,R)
  take(G,H)
  jump 6f
1:
  cmp R,DisposableCtor
  lo 1f
  cmp R,SuppressedCtor
  ls Lresource_proto
1:
  cmp R,NativeRef+Function
  ne 1f
  mov A,S
  plus(A,FUNCTION_PROTO)
  imm(B,ObjTag)
  bits(A,B)
  jump 6f
1:
  cmp R,NativeRef+RegExpCtor
  ne 1f
  keep(G,H)
  invoke(Lregexp_legacy_init)
  literal Tag+NativeRef+438
  tagged B,65536
  plus(B,3)
  invoke(Ladd_property)
  imm(E,ACCESSOR+CONFIG)
  st(E,D,24)
  keep(C,R)
  invoke(Lregexp_proto)
  take(C,R)
  take(G,H)
  jump 6f
1:
  cmp R,NativeRef+IteratorCtor
  ne 1f
  keep(G,H)
  invoke(Literator_proto)
  take(G,H)
  jump 6f
1:
  cmp R,NativeRef+FinalCtor
  eq 8f
  cmp R,NativeRef+ShadowCtor
  eq 8f
  cmp R,NativeRef+SetCtor
  lo 9f
  cmp R,NativeRef+PromiseCtor
  hi 9f
8:
  keep(G,H)
  invoke(Lcollection_proto)
  take(G,H)
  jump 6f
9:
  cmp R,NativeRef+SharedMarker
  eq 8f
  cmp R,NativeRef+Float16View
  lo 9f
  cmp R,NativeRef+TypedBase
  hi 9f
8:
  keep(G,H)
  invoke(Ltyped_proto)
  take(G,H)
  jump 6f
9:
  cmp R,NativeRef+DateCtor
  eq 8f
  cmp R,Error
  eq 8f
  cmp R,NativeRef+AggregateCtor
  eq 1f
  cmp R,TypeErr
  lo 9f
  cmp R,UriErr
  hi 9f
1:
Lnative_error:
  literal Tag+Error
  st(A,C,PROTO)
8:
  keep(G,H)
  keep(C,R)
  invoke(Lnew_object)
  imm(A,Tag)
  plus(A,R)
  addr(B,Lconstructor_key)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
  cmp R,NativeRef+DateCtor
  ne 1f
  proto_method Lstring_key,NativeDateText
  proto_method Lvalue_key,NativeDateValue
  proto_method Ltime_key,NativeDateTime
  invoke(Ldate_init)
  jump 7f
1:
  mov A,G
  key_value A
  addr(B,Lname_key)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
  addr(A,Lempty)
  imm(B,StrTag)
  bits(A,B)
  addr(B,Lmessage_key)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
  cmp R,Error
  ne 1f
  proto_method Lstring_key,NativeRef+ErrorString
  literal Tag+NativeRef+ErrorStackGet
  addr(B,Lstack_key)
  invoke(Ladd_property)
  imm(E,ACCESSOR+CONFIG)
  st(E,D,24)
  literal Tag+NativeRef+ErrorStackSet
  st(A,D,32)
  keep(C,C)
  ld(C,SP,16)
  imm(A,0x4024000000000000)
  addr(B,Lstack_limit_key)
  invoke(Ladd_property)
  imm(E,WRITABLE+ENUMERABLE+CONFIG)
  st(E,D,24)
  take(C,D)
  jump 7f
1:
  keep(C,R)
  literal Tag+Error
  mov C,A
  string_key Lproto_key
  invoke(Llookup)
  take(C,R)
  st(A,C,PROTO)
7:
  tag_object A,C
  take(C,R)
  take(G,H)
  jump 6f
9:
  keep(G,H)
  keep(C,R)
  cmp R,NativeRef+ToNumber
  ne 1f
  invoke(Lnumber_proto)
  jump 3f
1:
  cmp R,NativeRef+ToBool
  ne 1f
  invoke(Lbool_proto)
  jump 3f
1:
  cmp R,NativeRef+Big
  ne 1f
  invoke(Lbigint_proto)
  jump 3f
1:
  take(C,R)
  take(G,H)
  cmp R,NativeRef+SymbolFn
  ne 9f
  keep(G,H)
  invoke(Lsymbol_constants)
  keep(C,R)
  invoke(Lsymbol_proto)
3:
  take(C,R)
  take(G,H)
  jump 6f
9:
  cmp R,Object
  ne 5f
  root_proto A,B
  jump 6f
5:
  cmp R,ArrayCtor
  ne 5f
  st(C,S,ARRAY_NATIVE)
  literal Tag+IteratorSymbol+2
  mov B,A
  literal Tag+CollectionSpecies
  invoke(Ladd_property)
  imm(E,ACCESSOR+CONFIG)
  st(E,D,24)
  jump 7f
5:
  cmp R,NativeRef+ToString
  ne Lnative_fields
7:
  keep(G,H)
  keep(C,R)
  imm(C,ArrayProto)
  cmp R,ArrayCtor
  eq 8f
  imm(C,StringProto)
8:
  invoke(Lunary)
  take(C,R)
  take(G,H)
6:
Lnative_proto:
  addr(B,Lproto_key)
  invoke(Ladd_property)
  imm(E,0)
  st(E,D,24)
Lnative_fields:
  st(G,C,48)
#ifdef __aarch64__
  ucvtf d0,H
#else
  cvtsi2sd xmm0,H
#endif
  fpout(A)
  addr(B,Llength_name)
  invoke(Ladd_property)
  imm(E,CONFIG)
  st(E,D,24)
  mov A,G
  key_value A
  addr(B,Lname_key)
  invoke(Ladd_property)
  imm(E,CONFIG)
  st(E,D,24)
  cmp R,NativeTypeThrow
  ne Lnative_ready
  imm(E,1)
  st(E,C,NONEXT)
  imm(E,0)
  st(E,D,24)
  ld(D,D,0)
  st(E,D,24)
Lnative_ready:
  ld(D,C,OBJ_KIND)
  native_slot D
  st(C,D,NATIVE_TABLE-CACHE_PAGE)
Lnative_tagged:
  imm(A,ObjTag)
  bits(C,A)
  take(A,B)
  leave

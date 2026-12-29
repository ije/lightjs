Lreflect_key: .asciz "Reflect"
Lreflect_names:
  .asciz "apply","construct","defineProperty","deleteProperty","get"
  .asciz "getOwnPropertyDescriptor","getPrototypeOf","has","isExtensible"
  .asciz "ownKeys","preventExtensions","set","setPrototypeOf"
// Offsets of the names above.
Ltrap_offsets:
  .byte 0,6,16,31,46,50,75,90,94,107,115,133,137
.p2align 2
Lreflect_object:
  entry
  mov C,S
  plus(C,REFLECT_THIS)
  ld(A,C,8)
  cmp A,0
  ne 3f
  imm(A,0)
  st(A,C,0)
  st(A,C,NONEXT)
  root_proto A,B
  st(A,C,PROTO)
  imm(R,RefApply)
  st(R,C,8)
  addr(B,Lreflect_names)
1:
  tagged A,NativeRef
  plus(A,R)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
  plus(R,1)
  cmp R,RefSetProto
  hi 4f
2:
  byte(e,B,0)
  plus(B,1)
  cmp E,0
  ne 2b
  jump 1b
4:
  tagged A,ToStringTagSymbol
  mov B,A
  addr(A,Lreflect_key)
  imm(D,StrTag)
  bits(A,D)
  invoke(Ladd_property)
  imm(E,CONFIG)
  st(E,D,24)
  mov R,C
  tag_object A,C
  mov C,S
  plus(C,GLOBAL_THIS)
  addr(B,Lreflect_key)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
  mov C,R
3:
  tag_object A,C
  leave

Lreflect:
  entry
  mov R,C
  cmp F,0
  eq Lthrow_reflect_receiver
  ld(A,D,-16)
  imm(B,Tag)
  mov E,B
  mov G,A
  cmp F,2
  lo 1f
  ld(B,D,-32)
  cmp F,3
  lo 1f
  ld(E,D,-48)
  cmp F,4
  lo 1f
  ld(G,D,-64)
1:
  cmp R,RefApply
  eq Lreflect_apply
  cmp R,RefConstruct
  eq Lreflect_construct
  cmp R,RefGet
  ne 1f
  cmp F,3
  lo 1f
  mov G,E
1:
Lreflect_operation:
  mov C,R
  if_proxy A,D,H,Lproxy_op
  imm(C,ArrTag)
  cmp A,C
  hs 1f
  keep(E,F)
  keep(G,R)
  mov C,A
  invoke(Lnative_object)
  take(G,R)
  take(E,F)
  cmp A,G
  ne 2f
  mov G,C
2:
  mov A,C
1:
  cmp R,RefGet
  eq Lreflect_get
  cmp R,RefSet
  eq Lreflect_set
  cmp R,RefHas
  ne 1f
  imm(C,InOp)
  invoke(Lbinary)
  leave
1:
  cmp R,RefDefine
  ne 1f
  mov C,A
  mov A,E
  jump Ldefine_object
1:
  cmp R,RefGetProto
  ne 1f
  imm(C,GetProto)
  invoke(Lunary)
  leave
1:
  cmp R,RefExtensible
  ne 1f
  imm(C,IsExtensible)
  invoke(Lunary)
  leave
1:
  cmp R,RefPrevent
  ne 1f
  imm(C,ObjTag)
  cmp A,C
  lo 2f
  mov C,A
  untag C
  ld(E,C,8)
  cmp E,TypedMarker
  ne 2f
  invoke(Ltyped_variable)
  ne Lreturn_false
2:
  imm(C,Prevent)
  invoke(Lunary)
  jump Lreturn_true
1:
  cmp R,RefKeys
  ne 1f
  imm(C,DefineMany)
  invoke(Lunary)
  leave
1:
  mov C,B
  mov B,A
  mov A,C
  cmp R,RefSetProto
  eq Lset_proto
  imm(C,Descriptor)
  cmp R,RefDelete
  ne 1f
  imm(C,Delete)
1:
  invoke(Lbinary)
  leave

Lreflect_get:
  cmp F,3
  lo 1f
  imm(D,ArrTag)
  cmp A,D
  lo 1f
  mov C,A
  mov A,G
  invoke(Llookup_receiver)
  leave
1:
  mov C,B
  mov B,A
  mov A,C
  imm(C,At)
  invoke(Lbinary)
  leave

Lreflect_set:
  mov R,G
  mov C,A
  mov A,E
  imm(D,ErrorTag)
  cmp C,D
  hs 1f
  cmp C,R
  ne 3f
  invoke(Lset_index_value)
  cmp D,-1
  eq Lreturn_false
  jump Lreturn_true
3:
  invoke(Lchain_value)
  jump 4f
1:
  imm(D,ObjTag)
  cmp C,D
  lo 1f
  mov D,C
  untag D
  ld(D,D,8)
  cmp D,ModuleMarker
  eq Lreturn_false
  cmp D,DeferredMarker
  eq Lreturn_false
  cmp D,TypedMarker
  ne 1f
  invoke(Ltyped_index)
  cmp D,0
  negv 1f
  mov E,C
  untag E
  typed_immutable E,G
  ne Lreturn_false
  cmp R,C
  eq 2f
  mov E,C
  untag E
  ld(E,E,40)
  cmp D,E
  hs Lreturn_true
  invoke(Lfind_own)
  jump Lreflect_receiver
2:
  untag C
  invoke(Ltyped_write)
  jump Lreturn_true
1:
  invoke(Lfind_property)
4:
  imm(F,ObjTag)
  cmp E,F
  hs Lproxy_reflect_chain
  cmp D,0
  ne 3f
  ld(F,E,8)
  cmp F,TypedMarker
  ne 2f
  typed_immutable E,F
  ne Lreturn_false
  imm(F,ObjTag)
  bits(E,F)
  cmp E,R
  ne Lreturn_true
  imm(F,StrTag)
  bits(B,F)
  mov C,R
  invoke(Ltyped_index)
  untag C
  invoke(Ltyped_write)
  jump Lreturn_true
3:
  ld(F,D,24)
  mask(F,ACCESSOR+WRITABLE)
  cmp F,0
  eq Lreturn_false
  cmp F,ACCESSOR
  ne 2f
  ld(F,D,32)
  imm(B,Tag)
  cmp F,B
  eq Lreturn_false
  invoke(Lcall_setter)
  jump Lreturn_true
2:
// OrdinarySet on a receiver that differs from the target: never walk the
// receiver's prototypes. Exotic receivers use their own descriptor.
Lreflect_receiver:
  if_proxy R,D,F,Lproxy_set_receiver
1:
  imm(D,ObjTag)
  cmp R,D
  lo 5f
  mov C,R
  untag C
  ld(D,C,8)
  cmp D,Arguments
  eq 6f
  cmp D,TypedMarker
  ne 3f
  imm(F,Tag)
  cmp B,F
  hs 3f
  imm(F,StrTag)
  bits(B,F)
  invoke(Ltyped_index)
  untag B
  cmp D,0
  negv 3f
  typed_immutable C,F
  ne Lreturn_false
  ld(F,C,TYPED_COUNT)
  cmp D,F
  hs Lreturn_false
  invoke(Ltyped_write)
  jump Lreturn_true
3:
  invoke(Lscan_own)
  cmp D,0
  eq 4f
  ld(F,D,24)
  mov G,F
  mask(G,MODULE_ALIAS)
  cmp G,0
  eq 3f
  ld(G,D,16)
  tagged H,ArrayHole
  cmp G,H
  eq Lthrow_uninitialized_property
  jump Lreturn_false
3:
  mask(F,ACCESSOR+WRITABLE)
  cmp F,WRITABLE
  ne Lreturn_false
  ld(F,D,24)
  mask(F,ARRAY_LENGTH_FLAG)
  jz(F,3f)
  invoke(Lset_prototype_length)
  jnz(D,Lreturn_false)
  jump Lreturn_true
3:
  invalidate_method_write C,D
  invalidate_iteration D,F
  st(A,D,16)
  jump Lreturn_true
4:
  sealed_object D,C
  ne Lreturn_false
  invoke(Ladd_property)
  jump Lreturn_true
5:
  imm(D,ArrTag)
  cmp R,D
  hs 6f
  keep(A,B)
  mov A,R
  invoke(Lcallable)
  take(A,B)
  ne Lreturn_false
  mov C,R
  invoke(Lnative_object)
  mov R,C
  jump 1b
6:
  imm(D,Tag)
  cmp B,D
  hs 7f
  imm(D,StrTag)
  bits(B,D)
7:
  keep(A,B)
  mov A,B
  mov B,R
  imm(C,Descriptor)
  invoke(Lbinary)
  imm(D,Tag)
  cmp A,D
  eq 8f
  drop_proto A,B,C
  mov C,A
  string_key Lwritable_key
  invoke(Llookup)
  invoke(Lis_truthy)
  cmp A,0
  take(A,B)
  eq Lreturn_false
  mov C,R
  invoke(Lset_index_value)
  cmp D,-1
  eq Lreturn_false
  jump Lreturn_true
8:
  take(A,B)
  mov C,R
  invoke(Lcreate_data_property)
  leave

// Validate both constructors before reading the argument list.
Lrequire_ctor:
  entry
  invoke(Lis_ctor)
  ne Lthrow_value_constructor
  leave
// Slot of a proxy: 1 if its target is a constructor. It outlives a revocation.
#define PROXY_CTOR 32

// In: A = value
// Out: EQ if it is a constructor
// Clobbers: D, H, T
// Preserves: A, B, C, E, F, G, P, K, J, S, R
Lis_ctor:
  mov H,A
3:
  imm(D,FnTag)
  cmp H,D
  lo 1f
  mov D,H
  untag D
  ld(T,D,8)
  addr(D,Lrealm_descriptor)
  cmp T,D
  ne 5f
  untag H
  ld(H,H,32)
  jump 3b
5:
  addr(D,Lproxy_marker)
  cmp T,D
  ne 5f
  untag H
  ld(D,H,PROXY_CTOR)
  cmp D,1
  ret
5:
  mov D,T
  ld(H,D,FLAGS)
  mask(H,BOUND)
  cmp H,0
  eq 4f
  ld(H,D,64)
  jump 3b
4:
  ld(D,D,FLAGS)
  imm(H,LEXICAL+METHOD)
  mask(D,H)
  cmp D,0
  ret
1:
  imm(D,Tag)
  xorq(D,H)
  cmp D,Object
  eq 2f
  cmp D,ArrayCtor
  eq 2f
  cmp D,DomException
  eq 2f
  cmp D,Error
  eq 2f
  cmp D,TypeErr
  lo 1f
  cmp D,UriErr
  ls 2f
1:
  cmp D,NativeRef+DateCtor
  eq 2f
  cmp D,NativeRef+Function
  eq 2f
  cmp D,NativeRef+Big
  eq 2f
  cmp D,NativeRef+SymbolFn
  eq 2f
  cmp D,GenFnCtor
  lo 1f
  cmp D,AsyncGenFnCtor
  ls 2f
1:
  cmp D,NativeRef+ProxyCtor
  eq 2f
  cmp D,DisposableCtor
  lo 1f
  cmp D,SuppressedCtor
  ls 2f
1:
  cmp D,NativeRef+IteratorCtor
  eq 2f
  cmp D,IntlLocale
  lo 1f
  cmp D,IntlSegmenter
  hi Lnot_ctor
  mask(D,63)
  cmp D,0
  eq 2f
  jump Lnot_ctor
1:
  cmp D,TmDate
  lo 1f
  cmp D,TmZoned
  hi Lnot_ctor
  mask(D,127)
  cmp D,0
  eq 2f
  jump Lnot_ctor
1:
  cmp D,NativeRef+RegExpCtor
  eq 2f
  cmp D,NativeRef+SharedMarker
  eq 2f
  cmp D,NativeRef+FinalCtor
  eq 2f
  cmp D,NativeRef+ShadowCtor
  eq 2f
  cmp D,AbstractModuleCtor
  eq 2f
  cmp D,WasmModule
  lo 1f
  cmp D,WasmRuntimeError
  ls 2f
1:
  cmp D,NativeRef+SetCtor
  lo 1f
  cmp D,NativeRef+AggregateCtor
  ls 2f
1:
  cmp D,NativeRef+Float16View
  lo 1f
  cmp D,NativeRef+TypedBase
  ls 2f
1:
  cmp D,NativeRef+ToNumber
  lo Lnot_ctor
  cmp D,NativeRef+ToBool
  hi Lnot_ctor
2:
  cmp D,D
  ret
Lnot_ctor:
  cmp S,0
  ret

Lreflect_derived_proto:
  entry
  mov R,B
  addr(A,Lproto_key)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  invoke(Lis_object)
  hs Lreturn_value
  if_proxy R,D,H,1f
  leave
1:
  untag R
  ld(D,R,56)
  cmp D,0
  eq Lthrow_revoked_target
  leave

// These constructors read the prototype of new.target first. The methods that
// fill a collection come from it. Construct like super() of a derived class.
// In: A = argument count, B = last argument, C = constructor, E = new.target,
//     R = constructor pair
Lreflect_prototype:
  cmp C,E
  eq 2f
  keep(A,B)
  tagged D,NativeRef+PromiseCtor
  cmp C,D
  ne 1f
  // Promise checks its executor before.
  cmp A,0
  eq 3f
  ld(A,R,-16)
  invoke(Lcallable)
  ne 3f
1:
  ld(B,R,8)
  invoke(Lreflect_derived_proto)
  invoke(Lis_object)
  lo 3f
  keep(A,A)
  invoke(Lnew_object)
  take(D,E)
  st(D,C,PROTO)
  ld(E,R,8)
  st(E,C,8)
  st(A,R,8)
  take(A,B)
  invoke(Linvoke_ctor)
  jump Lreflect_finish
3:
  take(A,B)
2:
  invoke(Lconstruct)
  jump Lreflect_finish

Lreflect_construct:
  invoke(Lrequire_ctor)
  cmp F,3
  hs 1f
  mov E,A
1:
  keep(A,B)
  mov A,E
  invoke(Lrequire_ctor)
  take(A,B)
  mov C,B
  mov B,E
  mov E,C
  jump Lreflect_args
Lreflect_apply:
  invoke(Lcallable)
  ne Lthrow_apply
Lreflect_args:
  keep(A,B)
  mov A,E
  invoke(Lis_object)
  take(A,B)
  lo Lthrow_array_like
  keep(F,F)
  keep(R,E)
  keep(A,B)
  mov R,SP
  mov B,E
  addr(A,Llength_name)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  invoke(Lto_number)
  imm(C,Tag)
  cmp A,C
  hs Lthrow_bigint_number
  mov D,A
  shlq(D,1)
  imm(C,0xffe0000000000000)
  cmp D,C
  hi 1f
  cmp A,0
  negv 1f
  argfp(A)
#ifdef __aarch64__
  fcvtzu A,d0
#else
  cvttsd2si A,xmm0
#endif
  jump 2f
1:
  imm(A,0)
2:
  st(A,R,40)
  imm(D,0)
3:
  cmp D,A
  hs 4f
  check_stack
#ifdef __aarch64__
  ucvtf d0,D
#else
  cvtsi2sd xmm0,D
#endif
  fpout(A)
  plus(D,1)
  st(D,R,32)
  ld(B,R,24)
  imm(C,At)
  invoke(Lbinary)
  keep(A,A)
  ld(D,R,32)
  ld(A,R,40)
  jump 3b
4:
  mov B,SP
  ld(C,R,16)
  cmp C,RefApply
  eq 5f
  ld(C,R,0)
  ld(E,R,8)
  imm(D,FnTag)
  cmp C,D
  lo 3f
  cmp C,E
  ne 31f
  // The same as new C(...list)
  imm(D,Tag)
  st(D,R,8)
  invoke(Lconstruct)
  jump Lreflect_finish
31:
  mov G,C
  untag G
  ld(G,G,8)
  addr(H,Lrealm_descriptor)
  cmp G,H
  ne Lreflect_local
3:
  cmp E,D
  lo Lreflect_local
  mov D,E
  untag D
  minus(D,S)
  cmp D,SCRIPT_SIZE
  hs Lrealm_reflect
Lreflect_local:
  imm(D,Tag)
  xorq(D,C)
  cmp D,NativeRef+Big
  eq Lthrow_not_constructor
  cmp D,NativeRef+SymbolFn
  eq Lthrow_not_constructor
  cmp D,NativeRef+FinalCtor
  eq 9f
  cmp D,NativeRef+ShadowCtor
  eq 9f
  cmp D,WasmModule
  lo 1f
  cmp D,WasmRuntimeError
  ls 9f
1:
  cmp D,GenFnCtor
  lo 1f
  cmp D,AsyncGenFnCtor
  ls 9f
1:
  cmp D,DomException
  eq 9f
  cmp D,Error
  eq Lreflect_prototype
  cmp D,TypeErr
  lo 1f
  cmp D,UriErr
  ls Lreflect_prototype
1:
  tagged D,DisposableCtor
  cmp C,D
  lo 1f
  plus(D,SuppressedCtor-DisposableCtor)
  cmp C,D
  ls Lreflect_prototype
1:
  tagged D,NativeRef+DateCtor
  cmp C,D
  eq 9f
  tagged D,NativeRef+Function
  cmp C,D
  eq 9f
  tagged D,NativeRef+DateCtor
  plus(D,RegExpCtor-DateCtor)
  cmp C,D
  ne 1f
  cmp C,E
  eq 9f
  mov F,A
  mov D,R
  mov C,E
  invoke(Lregexp_constructor)
  jump Lreflect_finish
9:
  invoke(Lconstruct)
  jump 8f
1:
  tagged D,TmDate
  cmp C,D
  lo 1f
  plus(D,IntlSegmenter-TmDate)
  cmp C,D
  hi 1f
  tagged D,IntlLocale
  cmp C,D
  lo 2f
  cmp C,E
  eq 2f
  // Read the new target's prototype before coercing constructor options.
  keep(A,B)
  mov B,E
  invoke(Lreflect_derived_proto)
  mov E,A
  ld(C,R,0)
  take(A,B)
  keep(E,R)
  invoke(Lconstruct)
  take(E,R)
  keep(A,B)
  mov A,E
  invoke(Lis_object)
  take(A,B)
  lo Lreflect_finish
  mov D,A
  untag D
  st(E,D,PROTO)
  jump Lreflect_finish
2:
  invoke(Lconstruct)
  jump 8f
1:
  tagged D,NativeRef+SetCtor
  cmp C,D
  lo 1f
  plus(D,AggregateCtor-SetCtor)
  cmp C,D
  hi 1f
  minus(D,AggregateCtor-WeakRefCtor)
  cmp C,D
  ne Lreflect_prototype
  invoke(Lconstruct)
  jump 8f
1:
  tagged D,NativeRef+ProxyCtor
  cmp C,D
  ne 1f
  invoke(Lconstruct)
  jump 6f
1:
  tagged D,NativeRef+SharedMarker
  cmp C,D
  eq 2f
  plus(D,BufferMarker-SharedMarker)
  cmp C,D
  ne 3f
2:
  mov G,E
  mov F,A
  mov D,A
  shlq(D,4)
  plus(D,B)
  tagged A,NativeRef
  minus(C,A)
  invoke(Ltyped_create_target)
  jump Lreflect_finish
3:
  minus(D,BufferMarker-Float16View)
  cmp C,D
  lo 1f
  plus(D,BufferMarker-Float16View)
  cmp C,D
  hi 1f
  minus(D,BufferMarker-ViewMarker)
  cmp C,D
  eq 2f
  cmp A,0
  eq 2f
  ld(D,R,-16)
  imm(H,ArrTag)
  cmp D,H
  lo 2f
  cmp C,E
  eq 2f
  keep(A,B)
  mov C,E
  string_key Lproto_key
  invoke(Llookup)
  mov E,A
  take(A,B)
  keep(E,E)
  invoke(Lconstruct)
  take(E,F)
  keep(A,B)
  mov A,E
  invoke(Lis_object)
  take(A,B)
  lo Lreflect_finish
  mov D,A
  untag D
  st(E,D,PROTO)
  jump Lreflect_finish
2:
  invoke(Lconstruct)
  jump 8f
1:
  tagged D,NativeRef+IteratorCtor
  cmp C,D
  ne 1f
  cmp C,E
  eq Lthrow_abstract
  jump 7f
1:
  imm(D,FnTag)
  cmp C,D
  hs 7f
  tagged D,Object
  cmp C,D
  ne 5f
  cmp C,E
  eq 5f
7:
  invoke(Lconstruct_target)
  jump 6f
5:
  invoke(Ldispatch)
  ld(C,R,16)
  cmp C,RefConstruct
  ne 6f
  ld(C,R,0)
  imm(D,Tag)
  xorq(C,D)
  cmp C,ArrayCtor
  eq 8f
  cmp C,NativeRef+ToNumber
  lo 6f
  cmp C,NativeRef+ToBool
  hi 6f
  imm(C,Box)
  invoke(Lunary)
8:
  ld(C,R,8)
  ld(D,R,0)
  cmp C,D
  eq 6f
  keep(A,R)
  string_key Lproto_key
  invoke(Llookup)
  ld(C,R,8)
  invoke(Lis_object)
  hs 3f
  if_proxy C,D,H,4f
  jump 3f
4:
  untag C
  ld(D,C,56)
  cmp D,0
  eq Lthrow_revoked_target
3:
  take(B,R)
  mov C,B
  imm(D,ErrorTag)
  cmp C,D
  hs 3f
  keep(B,A)
  invoke(Larray_backing)
  take(B,A)
3:
  untag C
  invoke(Lis_object)
  lo 2f
  st(A,C,PROTO)
2:
  ld(D,C,8)
  cmp D,ViewMarker
  ne 1f
  byte(d,C,TYPED_BAD)
  cmp D,0
  eq 1f
  ld(C,C,TYPED_BUFFER)
  untag C
  ld(D,C,TB_FLAGS)
  mask(D,2)
  cmp D,0
  ne Lthrow_detached
  jump Lthrow_view_bounds
1:
  mov A,B
6:
Lreflect_finish:
  mov SP,R
  plus(SP,48)
  leave

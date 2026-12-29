  js_text Lrealm_create_key,"createRealm"
  js_text Lrealm_eval_key,"evalScript"
  js_text Lrealm_gc_key,"gc"
  js_text Lmodule_ctor_key,"AbstractModuleSource"
  js_text Lrealm_dda_key,"IsHTMLDDA"
.p2align 3
// Native objects retain the ordinary function header when crossing a realm.
// The entry marker is never entered as guest code.
Lrealm_descriptor: .quad 0,0,32,0,0,0,0,0

Lrealm_init:
  entry
  mov C,S
  plus(C,GLOBAL_THIS)
  proto_method Lrealm_create_key,HostRealm
  proto_method Lrealm_eval_key,HostScript
  proto_method Lrealm_gc_key,HostGC
  proto_method Lmodule_ctor_key,AbstractModuleCtor
  keep(C,C)
  invoke(Lnew_object)
  imm(B,HostDDA)
  st(B,C,8)
  ld(D,S,REALM_ROOT)
  st(B,D,HAS_DDA)
  take(C,B)
  addr(B,Lrealm_dda_key)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
#ifdef LJS_TEST262
  invoke(Lagent_init)
#endif
  leave

Lhost_realm:
  // The address space of the realm counts as memory.
  imm(B,REALM_CHARGE)
  invoke(Lshadow_charge)
  mov A,S
  imm(B,0)
  system(js_new_realm)
  cmp A,0
  eq Lthrow_limit
  ld(A,A,COMPLETION)
  jump Ldispatch_done

Lhost_script:
  imm(A,Tag)
  cmp F,0
  eq 1f
  ld(A,D,-16)
1:
  invoke(Lto_text)
  imm(C,0)
  imm(B,-3)
  invoke(Lcompile_global_eval)
  jump Ldispatch_done

// Later scripts can bind names that were unresolved in earlier code.
Lscript_lookup:
  keep(B,C)
  imm(B,0)
  ld(A,S,NEXT_NAME)
  ld(C,R,16)
  untag C
  mov T,C
1:
  byte(d,T,0)
  plus(T,1)
  cmp D,0
  ne 1b
  minus(T,1)
  invoke(Lfind_global)
  take(B,C)
  cmp A,0
  eq Llate_object
  ld(G,A,16)
  cmp G,Let
  eq 2f
  cmp G,Const
  ne Llate_object
2:
  cmp C,5
  eq Lreturn_value
  ld(D,R,32)
  mask(D,255)
  cmp D,Delete
  eq Lreturn_false
  ld(D,A,24)
  plus(D,S)
  jump Llate_slot

// Find the arena owning an untagged heap address in B.
Lrealm_find:
  ld(E,S,REALM_ROOT)
1:
  mov F,B
  minus(F,E)
  cmp F,SCRIPT_SIZE
  lo 2f
  ld(E,E,REALM_NEXT)
  cmp E,0
  ne 1b
2:
  ret

Lrealm_value:
  entry
  imm(F,FnTag)
  cmp A,F
  lo 1f
  mov F,A
  untag F
  mov E,F
  minus(E,S)
  cmp E,SCRIPT_SIZE
  hs Lreturn_value
  ld(E,F,8)
  addr(G,Lrealm_descriptor)
  cmp E,G
  ne Lreturn_value
  ld(A,F,32)
  leave
1:
  imm(F,Tag)
  cmp A,F
  lo Lreturn_value
  imm(F,StrTag)
  cmp A,F
  hs Lreturn_value
  invoke(Lcallable)
  ne Lreturn_value
  invoke(Lrealm_find)
  cmp E,0
  eq Lreturn_value
  keep(S,S)
  mov S,E
  invoke(Lrealm_box)
  take(S,D)
  leave

Lrealm_array_proto:
  entry
  mov B,A
  untag B
  invoke(Lrealm_find)
  cmp E,0
  eq Lthrow_realm
  keep(S,K)
  mov S,E
  mov K,S
  plus(K,ROOT_ENV)
  imm(C,ArrayProto)
  invoke(Lunary)
  take(S,K)
  leave

// Only native immediates require a wrapper. Its identity is cached on the
// owning realm's intrinsic object and the property entries stay shared.
Lrealm_box:
  entry
  imm(F,Tag)
  cmp A,F
  lo Lreturn_value
  imm(F,StrTag)
  cmp A,F
  hs Lreturn_value
  invoke(Lcallable)
  ne Lreturn_value
  mov C,A
  invoke(Lnative_object)
  untag C
  ld(B,C,40)
  cmp B,0
  ne 1f
  mov R,C
  imm(B,48)
  invoke(Lmodule_alloc)
  ld(B,R,0)
  st(B,A,0)
  addr(B,Lrealm_descriptor)
  st(B,A,8)
  ld(B,R,PROTO)
  st(B,A,PROTO)
  ld(B,R,NONEXT)
  mask(B,1)
  st(B,A,NONEXT)
  ld(B,R,8)
  st(B,A,32)
  imm(B,FnTag)
  bits(B,A)
  st(B,R,40)
1:
  mov A,B
  leave

Lforeign_dispatch:
  ld(E,B,8)
  addr(F,Lproxy_marker)
  cmp E,F
  eq Lproxy_function
  cmp H,0
  eq 1f
  imm(H,0)
  jump 2f
1:
  imm(H,2)
2:
  invoke(Lrealm_invoke)
  jump Ldispatch_done

Lforeign_construct:
  mov D,C
  untag D
  ld(D,D,8)
  addr(E,Lproxy_marker)
  cmp D,E
  eq Lconstruct_local
  keep(A,C)
  mov A,C
  invoke(Lrequire_ctor)
  take(A,C)
  mov D,R
  imm(H,1)
  invoke(Lrealm_invoke)
  mov D,R
  leave

// A primitive newTarget.prototype selects the constructor's default
// intrinsic in the realm of newTarget, even through bound functions.
Lrealm_reflect:
  keep(A,B)
  mov C,E
  string_key Lproto_key
  invoke(Llookup)
  invoke(Lis_object)
  hs 4f
  ld(B,R,8)
1:
  imm(C,FnTag)
  cmp B,C
  lo 4f
  untag B
  ld(C,B,8)
  addr(E,Lproxy_marker)
  cmp C,E
  ne 2f
  ld(E,B,56)
  cmp E,0
  eq Lthrow_realm
  ld(B,B,48)
  jump 1b
2:
  ld(D,C,FLAGS)
  mask(D,BOUND)
  cmp D,0
  eq 3f
  ld(B,C,64)
  jump 1b
3:
  mov C,B
  minus(C,S)
  cmp C,SCRIPT_SIZE
  lo 4f
  ld(A,R,0)
  imm(C,FnTag)
  cmp A,C
  lo 5f
  untag A
  ld(A,A,32)
  tagged C,NativeRef+Function
  cmp A,C
  eq 3f
  tagged C,GenFnCtor
  cmp A,C
  lo 5f
  plus(C,AsyncGenFnCtor-GenFnCtor)
  cmp A,C
  hi 5f
3:
  // Function code and its own prototype belong to the active constructor.
  // Only the function object's parent follows the new target.
  keep(B,A)
  ld(A,SP,16)
  ld(B,SP,24)
  invoke(Lconstruct)
  take(B,C)
  st(A,SP,0)
  mov A,C
  invoke(Lrealm_value)
  mov C,A
  string_key Lproto_key
  invoke(Llookup)
  take(B,C)
  mov C,B
  untag C
  st(A,C,PROTO)
  mov A,B
  jump Lreflect_finish
5:
  tagged C,NativeRef+IteratorCtor
  cmp A,C
  ne 5f
  invoke(Lrealm_value)
  mov C,A
  string_key Lproto_key
  invoke(Llookup)
  st(A,SP,0)
  invoke(Lnew_object)
  take(B,D)
  st(B,C,PROTO)
  jump Lreflect_finish
5:
  invoke(Lrealm_value)
  st(A,R,0)
  take(A,B)
  invoke(Lconstruct)
  jump Lreflect_finish
4:
  take(A,B)
  ld(C,R,0)
  ld(E,R,8)
  jump Lreflect_local

// Switch both native and generated code to the callee's realm. Nest the
// foreign handler under a bridge so exceptions return to the caller's stack.
Lrealm_invoke:
  entry
  check_stack
  mov R,D
  keep(K,P)
  keep(S,H)
  keep(A,C)
  ld(A,R,8)
  invoke(Lrealm_box)
  st(A,R,8)
  mov P,R
  ld(K,SP,0)
1:
  cmp K,0
  eq 2f
  minus(P,16)
  ld(A,P,0)
  invoke(Lrealm_box)
  st(A,P,0)
  minus(K,1)
  jump 1b
2:
  ld(B,R,0)
  untag B
  invoke(Lrealm_find)
  cmp E,0
  eq Lthrow_realm
  ld(C,B,8)
  addr(F,Lrealm_descriptor)
  cmp C,F
  ne 3f
  ld(C,B,32)
  st(C,R,0)
3:
  mov S,E
  ld(C,S,HANDLER)
  keep(C,C)
  mov P,S
  plus(P,GLOBALS)
  mov K,S
  plus(K,ROOT_ENV)
  addr(A,Lrealm_catch)
  protect
  ld(A,SP,64)
  mov B,R
  mov D,A
  shlq(D,4)
  minus(B,D)
  ld(H,SP,88)
  ld(C,R,0)
  imm(E,Tag)
  minus(C,E)
  cmp H,0
  eq 7f
  cmp H,2
  ne 6f
  invoke(Ldispatch_new)
  jump Lrealm_return
6:
  cmp C,Object
  eq 7f
  cmp C,ArrayCtor
  eq 7f
  cmp C,NativeRef+ToNumber
  lo 6f
  cmp C,NativeRef+ToBool
  hi 6f
  invoke(Ldispatch)
  imm(C,Wrap)
  invoke(Lunary)
  jump Lrealm_return
6:
  invoke(Lconstruct)
  jump Lrealm_return
7:
  invoke(Ldispatch)
Lrealm_return:
  invoke(Lrealm_box)
  plus(SP,48)
  imm(F,0)
  jump 1f
Lrealm_catch:
  imm(F,1)
1:
Lrealm_resume:
  take(B,C)
  st(B,S,HANDLER)
  take(B,C)
  st(C,R,0)
  take(S,H)
  take(K,P)
  cmp F,RefErr
  eq Lthrow_this_missing
  cmp F,TypeErr
  eq Lthrow_derived_result
  cmp F,0
  ne Lraise
  leave

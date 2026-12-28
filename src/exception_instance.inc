// Find the prototype property of a constructor whose @@hasInstance is the
// built-in one: neither it nor a function it inherits from has its own.
// In: A = any value
// Out: G = its writable or fixed prototype property, or zero
// Clobbers: C, D, E, F, H, T
// Preserves: A, B, P, K, J, S, R
Lordinary_constructor:
  entry
  keep(A,B)
  mov C,A
  imm(G,0)
1:
  imm(D,FnTag)
  cmp C,D
  hs 2f
  mov A,C
  invoke(Lcallable)
  ne 8f
  imm(D,StrTag)
  cmp C,D
  hs 8f
  mov R,G
  invoke(Lnative_object)
  mov G,R
  untag C
  jump 3f
2:
  xorq(C,D)
  mov D,C
  minus(D,S)
  cmp D,SCRIPT_SIZE
  hs 8f
  ld(D,C,8)
  mov E,D
  minus(E,S)
  cmp E,STRINGS
  lo 8f
  cmp E,SCRIPT_SIZE
  hs 8f
  ld(D,D,FLAGS)
  mask(D,BOUND)
  cmp D,0
  ne 8f
3:
  addr(E,Lproto_key)
  tagged F,IteratorSymbol+3
  ld(D,C,OBJ_HEAD)
  mov T,G
4:
  cmp D,0
  eq 6f
  ld(H,D,PROP_KEY)
  cmp H,F
  eq 8f
  cmp H,E
  ne 5f
  cmp T,0
  ne 5f
  mov G,D
5:
  ld(D,D,PROP_NEXT)
  jump 4b
6:
  cmp G,0
  eq 9f
  ld(C,C,PROTO)
  mov D,S
  plus(D,FUNCTION_PROTO)
  imm(E,ObjTag)
  bits(D,E)
  cmp C,D
  ne 1b
  jump 9f
8:
  imm(G,0)
9:
  take(A,B)
  leave

#ifdef __aarch64__
Linstance_cache:
  entry
  mov R,InstanceOf
  b 2f
#endif
Linstanceof:
#ifdef __aarch64__
  mov x9,0
2:
#endif
#ifdef __aarch64__
  keep(x9,x9)
  bl Lordinary_constructor
  take(x9,x10)
  cbz G,1f
  cbz x9,3f
  ldr E,[S,MEMBER_EPOCH]
  stp A,E,[x9]
  str G,[x9,16]
3:
#else
  invoke(Lordinary_constructor)
  cmp G,0
  eq 1f
#endif
  ld(G,G,16)
  imm(D,ObjTag)
  cmp G,D
  lo 1f
  imm(D,ArrTag)
  cmp B,D
  hs 2f
  tagged D,3
  cmp B,D
  ls Lreturn_false
  imm(D,StrTag)
  cmp B,D
  hs Lreturn_false
  jump 1f
2:
  mov A,B
  mov B,G
  invoke(Lhas_proto)
  cmp A,0
  ne Lreturn_true
  jump Lreturn_false
1:
  imm(C,ArrTag)
  cmp A,C
  hs 1f
  invoke(Lcallable)
  ne Lthrow_instance_object
1:
  keep(B,A)
  mov B,A
  literal Tag+IteratorSymbol+3
  imm(C,At)
  invoke(Lbinary)
  tagged C,NativeHasInstance
  cmp A,C
  eq 2f
  mov C,A
  imm(D,Tag)
  minus(C,D)
  cmp C,1
  hi 3f
  ld(A,SP,8)
  invoke(Lcallable)
  ne Lthrow_instance_callable
2:
  take(A,B)
  invoke(Linstance)
  cmp A,0
  eq Lreturn_false
  jump Lreturn_true
3:
  invoke(Lcallable)
  ne Lthrow_callback
  take(C,B)
  keep(A,B)
  keep(C,C)
  mov B,SP
  imm(A,1)
  invoke(Ldispatch)
  plus(SP,32)
  jump Lboolean

// OrdinaryHasInstance delegates bound targets to the full instanceof
// operator, including any custom @@hasInstance they define.
Linstance:
  entry
  keep(A,B)
  mov A,B
  invoke(Lcallable)
  ne 3f
  imm(C,FnTag)
  cmp B,C
  lo 1f
  mov C,B
  untag C
  ld(C,C,8)
  ld(D,C,FLAGS)
  mask(D,BOUND)
  cmp D,0
  eq 1f
  ld(A,C,64)
  take(B,D)
  imm(C,InstanceOf)
  invoke(Lbinary)
  invoke(Lis_truthy)
  leave
1:
  ld(A,SP,0)
  imm(C,ArrTag)
  cmp A,C
  hs 2f
  invoke(Lcallable)
  ne 3f
2:
  mov C,B
  string_key Lproto_key
  invoke(Llookup)
  imm(C,ArrTag)
  cmp A,C
  hs 4f
  invoke(Lcallable)
  ne Lthrow_instance_prototype
4:
  mov B,A
  take(A,C)
  invoke(Lhas_proto)
  leave
3:
  plus(SP,16)
  imm(A,0)
  leave

3:
  imm(A,0)
  ret
4:
  imm(A,1)
  ret
Lhas_proto:
  imm(C,ArrTag)
  cmp A,C
  hs 2f
  entry
  invoke(Lcallable)
  ne 1f
  mov C,A
  invoke(Lnative_object)
  mov A,C
  invoke(Lhas_proto)
  leave
1:
  imm(A,0)
  leave
2:
  imm(C,ErrorTag)
  cmp A,C
  lo Lproxy_instance
  imm(C,ObjTag)
  cmp A,C
  lo 3b
1:
  if_proxy A,D,E,Lproxy_instance
  untag A
  ld(A,A,PROTO)
  cmp A,C
  lo Lhas_proto_parent
  cmp A,B
  ne 1b
  jump 4b
Lhas_proto_parent:
  cmp A,B
  eq 4b
  jump Lhas_proto

Lproxy_instance:
  entry
  check_stack
  keep(A,B)
  imm(C,GetProto)
  invoke(Lunary)
  take(C,B)
  cmp A,B
  ne 1f
  imm(A,1)
  leave
1:
  cmp A,C
  eq Lthrow_proto_value
  invoke(Lhas_proto)
  leave

#ifdef __aarch64__
// Use the capacity learned for prototype x15, or that of constructor [R].
// Return the size in B and the initial kind in D.
.macro fresh_layout
  shape_hint E,x15,F
  ldp F,G,[E]
  cmp F,x15
  eq 980f
  ldr F,[R]
  eor F,F,FUNCTION_TAG
  ldr G,[F,8]
  ldr C,[G,FLAGS]
  tst C,DERIVED
  ne 979f
  ldr G,[G,FNDESC_CTOR_FIELDS]
  tst C,IS_CLASS
  eq 978f
  ldr F,[F,INSTANCE_LIST]
  cmp F,0
  csel G,G,xzr,EQ
978:
  mov x16,x30
  bl Lsize_layout
  mov x30,x16
  lo 980f
979:
  mov B,32+SHAPE_FIELDS*8
  mov D,EMPTY_KIND
  b 981f
980:
  mov D,EMPTY_KIND
  ldr B,[G,-16]
  add B,B,32
  orr D,D,G
981:
.endm
#endif

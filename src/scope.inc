// Block locals expire here. Var declarations survive in their enclosing scope.
// A is the reference, B is the value for writes and C selects the operation.
Llate_binding:
  cmp C,6
  eq Lwith_capture
  ld(T,A,32)
  cmp T,WITH_REF
  lo Llate_plain
  entry
  mov R,A
  jump Lwith_runtime
Llate_plain:
#ifdef __aarch64__
  // A resolved global write needs no scope walk. An eval binding
  // selected before the right side ran still takes precedence.
  cmp T,STATIC_REF
  ne 2f
  cmp C,1
  eq 1f
  cmp C,8
  ccmp E,0,0,EQ
  ne 2f
1:
  ldp D,F,[A]
  cmp D,65536
  lo 2f
  cmp F,Const
  eq 2f
  ldr G,[D]
  add H,JS_TAG,ArrayHole
  ldr F,[S,APPEND_OPEN]
  cmp G,H
  eq 2f
  cmp G,F
  ne 1f
  str xzr,[S,APPEND_OPEN]
1:
  str B,[D]
  mov A,B
  ret
2:
#endif
  entry
  mov R,A
  ld(D,A,0)
  cmp C,8
  ne 1f
  imm(C,1)
  cmp E,0
  eq Llate_resolved
  ld(D,E,24)
  imm(G,EVAL_VAR)
  jump Llate_slot
1:
  ld(E,S,EVAL_BINDINGS)
  cmp E,0
  eq Llate_resolved
  ld(E,A,16)
  imm(F,StrTag)
  cmp E,F
  hs Leval_bindings
Llate_resolved:
  cmp C,7
  ne 1f
  imm(A,0)
  leave
1:
  cmp D,0
  eq Llate_global
  cmp C,5
  eq Lreturn_value
  ld(E,R,32)
  mask(E,-32769)
  cmp E,Delete
  ne 4f
  ld(E,R,8)
  cmp E,EVAL_VAR
  eq 4f
  cmp E,EVAL_PARAM
  ne Lreturn_false
4:
  mov E,D
  shrq(E,16)
  cmp E,0
  eq 3f
  ld(E,R,8)
  cmp E,MODULE_IMPORT
  ne 2f
  cmp C,0
  ne Lthrow_type_error
  ld(D,D,0)
  jump 2f
3:
  ld(E,A,16)
  imm(F,StrTag)
  cmp E,F
  lo 6f
  ld(E,A,24)
6:
  mov F,K
1:
  cmp E,0
  eq 1f
  ld(F,F,PARENT)
  cmp F,0
  eq Lthrow_reference_error
  minus(E,1)
  jump 1b
1:
  plus(D,F)
2:
  ld(G,R,8)
  cmp G,EVAL_VAR
  eq 1f
  cmp G,EVAL_PARAM
  ne Llate_slot
1:
  ld(E,R,32)
  mask(E,-32769)
  cmp E,Delete
  ne 2f
  literal Tag+ArrayHole
  st(A,D,0)
  jump Lreturn_true
2:
  cmp E,Typeof
  ne Llate_slot
  ld(E,D,0)
  literal Tag+ArrayHole
  cmp E,A
  eq Lreturn_undefined
Llate_slot:
  ld(E,D,0)
  literal Tag+ArrayHole
  cmp E,A
  eq Lthrow_reference_error
  ld(T,S,APPEND_OPEN)
  cmp T,E
  ne 4f
  imm(T,0)
  st(T,S,APPEND_OPEN)
4:
  mov A,E
  cmp C,0
  eq 3f
  cmp G,Const
  eq Lthrow_type_error
  mov A,B
  cmp G,SELF_NAME
  eq 3f
  st(A,D,0)
3:
  leave
Llate_global:
  ld(A,S,SCRIPT_BINDINGS)
  cmp A,0
  ne Lscript_lookup
  jump Llate_object
Leval_bindings:
  keep(B,C)
  ld(C,R,16)
  untag C
  mov T,C
1:
  byte(d,T,0)
  cmp D,0
  eq 2f
  plus(T,1)
  jump 1b
2:
  keep(P,K)
  mov P,K
  // Stop before the statically resolved binding. Names outside
  // that scope cannot shadow it.
  imm(K,-1)
  ld(D,R,0)
  cmp D,0
  eq 1f
  shrq(D,16)
  cmp D,0
  ne 1f
  ld(K,R,24)
  // An eval var of the function itself can hide its parameter or name.
  ld(D,R,8)
  cmp D,SELF_NAME
  eq 3f
  cmp D,HIDDEN_PARAM
  ne 1f
3:
  plus(K,1)
1:
  invoke(Leval_local)
  cmp A,0
  eq 3f
  mov F,A
  ld(D,A,24)
  ld(E,D,0)
  literal Tag+ArrayHole
  cmp E,A
  ne 5f
3:
  minus(K,1)
  cmp K,0
  eq 4f
  ld(P,P,PARENT)
  cmp P,0
  ne 1b
4:
  take(P,K)
  take(B,C)
  mov A,R
  ld(D,R,0)
  jump Llate_resolved
5:
  take(P,K)
  take(B,C)
  cmp C,7
  ne 1f
  mov A,F
  leave
1:
  cmp C,5
  eq Lreturn_value
  ld(E,R,32)
  mask(E,-32769)
  cmp E,Delete
  ne 6f
  st(A,D,0)
  jump Lreturn_true
6:
  imm(G,EVAL_VAR)
  jump Llate_slot
// In: B = name, C = global object
// Out: A = nonzero if the object or its prototypes have the property
// Preserves: P, K, J, S, R
Lglobal_has:
  entry
  invoke(Lfind_property)
  mov A,D
  imm(F,ObjTag)
  cmp E,F
  lo 1f
  mov A,E
  imm(C,RefHas)
  invoke(Lproxy_call)
  mask(A,1)
1:
  leave
Llate_object:
  cmp C,5
  ne 4f
  ld(B,R,16)
  ld(C,S,ROOT_ENV+RECEIVER)
  invoke(Lfind_property)
  imm(A,ObjTag)
  cmp E,A
  lo 5f
  mov A,E
  ld(B,R,16)
  imm(C,InOp)
  invoke(Lbinary)
  mask(A,1)
  leave
5:
  mov A,D
  leave
4:
  mov A,B
  ld(B,R,16)
  cmp C,0
  ld(C,S,ROOT_ENV+RECEIVER)
  eq 1f
  ld(D,R,32)
  mask(D,-32769)
  cmp D,0
  eq Lset_property
  keep(A,B)
  invoke(Lglobal_has)
  cmp A,0
  take(A,B)
  eq Lthrow_reference_error
  ld(C,S,ROOT_ENV+RECEIVER)
  invoke(Lset_index_value)
  cmp D,-1
  eq Lthrow_type_error
  leave
1:
  ld(D,R,32)
  mask(D,-32769)
  cmp D,Delete
  ne 1f
  mov A,B
  mov B,C
  imm(C,Delete)
  invoke(Lbinary)
  leave
1:
#ifdef __aarch64__
  // Only cache the global object's own data properties. Lexical and
  // dynamic bindings have already been checked above.
  member_bucket F,G,B,C,xzr
  ldp G,H,[F]
  cmp G,B
  ccmp H,C,0,EQ
  ne 1f
  ldr G,[F,24]
  ldr H,[S,MEMBER_EPOCH]
  cmp G,H
  ne 1f
  ldp D,H,[F,32]
  cbnz H,1f
  ldp A,H,[D,16]
  bic H,H,WRITABLE+ENUMERABLE+CONFIG
  cbz H,Lreturn_value
1:
#endif
  // A proxy in the prototype chain decides if the name exists.
  mov E,C
3:
  if_proxy E,F,G,5f
  imm(F,ObjTag)
  cmp E,F
  lo 6f
  untag E
  ld(E,E,PROTO)
  jump 3b
5:
  invoke(Lglobal_has)
  cmp A,0
  imm(A,Tag)
  eq 7f
  ld(B,R,16)
  ld(C,S,ROOT_ENV+RECEIVER)
6:
  invoke(Llookup)
  cmp D,0
  ne 2f
7:
  ld(D,R,32)
  mask(D,-32769)
  cmp D,Typeof
  ne Lthrow_reference_error
2:
  leave

// Call and construct any function value.

// Append a property to the block at D.
.macro argument_property
  mov E,D
  plus(D,PROP_SIZE)
#ifdef __aarch64__
  stp E,B,[D]
  mov E,WRITABLE+ENUMERABLE+CONFIG
  stp A,E,[D,16]
  str JS_TAG,[D,32]
#else
  st(E,D,PROP_NEXT)
  st(B,D,PROP_KEY)
  st(A,D,PROP_VALUE)
  imm(E,WRITABLE+ENUMERABLE+CONFIG)
  st(E,D,PROP_FLAGS)
  imm(E,Tag)
  st(E,D,PROP_SETTER)
#endif
.endm

// B points at the last argument. D points at the function and receiver.
// In: A = argument count, B = last argument, D = function and receiver pair
// Out: A = result; runs user code
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Ldispatch:
#ifdef __aarch64__
  cmp A,1
  ne 2f
  ldr C,[B,16]
  sub E,C,JS_TAG
  sub E,E,NativeRef+Abs
  cmp E,Exp-Abs
  hi 2f
  add D,B,16
  ldr A,[B]
Linvoke_math:
  cmp A,JS_TAG
  hs 1f
  sub C,C,JS_TAG
  sub C,C,NativeRef
  keep(D,x30)
  bl Lmath_number
  take(D,x30)
  ret
1:
  sub B,D,16
  mov A,1
2:
#endif
  imm(H,IS_CLASS)
  jump Ldispatch_entry
// In: same as Ldispatch, but class constructors are allowed
// Out: A = result
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Ldispatch_new:
  imm(H,0)
Ldispatch_entry:
  entry
  check_stack 1
  mov D,A
  shlq(D,4)
  plus(D,B)
  keep(K,D)
  mov R,SP
Ldispatch_target:
  ld(C,D,0)
  imm(E,FnTag)
  cmp C,E
  lo Lnative_method
  mov B,C
  untag B
  mov E,B
  minus(E,S)
  cmp E,SCRIPT_SIZE
  hs Lforeign_dispatch
  ld(E,B,8)
#ifdef __aarch64__
  // Bytecode copies arguments from D directly into its register frame.
  sub F,E,S
  cmp F,STRINGS
  lo 9f
  cmp F,SCRIPT_SIZE
  hs 9f
  ldr F,[E,ENTRY_PC]
  adr x9,Linterp_enter
  adr x10,Linterp_class_enter
  cmp F,x9
  ccmp F,x10,4,NE
  ne 9f
  ldr G,[E,FLAGS]
  mov T,BOUND+NEED_ARGS+NEED_TARGET+REST_PARAM
  movk T,FUSED_TARGET>>16,lsl 16
  orr T,T,H
  ldr x12,[B,32]
  ldr x13,[D,8]
  tbnz G,8,Ldispatch_super
  tst G,T
  ne 9f
  tbnz G,1,6f
  tbnz G,14,1f
  mov T,ArrTag
  cmp x13,T
  hs 1f
  mov T,Tag
  sub T,x13,T
  cmp T,1
  hi 9f
  ldr x13,[S,ROOT_ENV+RECEIVER]
  b 1f
6:
  ldr x13,[x12,RECEIVER]
1:
  mov x9,E
  bl Linterp_invoke
  b Ldispatch_done
// Unless an arrow can keep it, the frame of a derived constructor only has
// to hide its receiver and new.target. The register frame has the arguments.
Ldispatch_super:
  bic T,T,NEED_TARGET
  orr T,T,ESCAPES
  tst G,T
  ne 9f
  ldr F,[E,FRAME_SIZE]
  sub SP,SP,F
  mov K,SP
  add G,K,F
  eor x10,x13,OBJECT_TAG
  ldr x10,[x10,OBJ_KIND]
  ldr x9,[S,NEW_TARGET]
  cmp x10,JS_TAG
  csel x9,x9,x10,LO
  stp x9,x13,[G,-16]
  mov x13,JS_TAG
  stp x12,x13,[K]
  stp C,JS_TAG,[K,SELF]
  mov x9,E
  bl Linterp_invoke
  b Lderived_result
// Return cached plain data of B in A, or 0 in B.
Lmember_read:
  member_load 1f
  ret
1:
  mov B,0
  ret
#else
  // Ordinary local calls need only a stack environment. Preserve the
  // general path for boxing, lazy functions and rest parameters.
  mov F,E
  sub F,S
  cmp F,STRINGS
  jb 9f
  cmp F,SCRIPT_SIZE
  jae 9f
  // Bytecode entries take the original count and argument pointer in A and D.
  addr(F,Linterp_enter)
  cmp [E+ENTRY_PC],F
  jne Ldispatch_wasm
  mov G,[E+FLAGS]
  test G,ESCAPES+NEED_ARGS+BOUND+NEED_TARGET+IS_CLASS+DERIVED+REST_PARAM
  jne 9f
  mov F,[B+32]
  mov F,[F+RECEIVER]
  test G,LEXICAL
  jnz 1f
  mov F,[D+8]
  test G,STRICT_FN
  jnz 1f
  cmp dword ptr [D+12],ArrTag>>32
  jae 1f
  movabs T,-Tag
  add T,F
  cmp T,1
  ja 9f
  mov F,[S+ROOT_ENV+RECEIVER]
1:
  mov G,[E+FRAME_SIZE]
  sub SP,G
  mov K,SP
  mov B,[B+32]
  st(B,K,PARENT)
  st(F,K,RECEIVER)
  st(C,K,SELF)
  movabs B,Tag
  st(B,K,ARGS)
  call Linterp_run
  jmp Ldispatch_done
Ldispatch_wasm:
  addr(F,Lwasm_call)
  cmp [E+ENTRY_PC],F
  jne 9f
  test H,H
  jz 9f
  keep(A,B)
  keep(C,D)
  keep(E,H)
  mov F,[B+32]
  call Lwasm_fast_call
  mov F,B
  mov G,A
  take(E,H)
  take(C,D)
  take(A,B)
  test F,F
  jz 9f
  mov A,G
  jmp Ldispatch_done
#endif
9:
  addr(F,Lrealm_descriptor)
  cmp E,F
  ne 1f
  ld(C,B,32)
  jump Lnative_method
1:
  addr(F,Lshadow_descriptor)
  cmp E,F
  eq Lshadow_call
  mov F,S
  plus(F,REVOKER)
  cmp E,F
  eq Lproxy_revoke
  addr(F,Lproxy_marker)
  cmp E,F
  eq Lproxy_function
  jnz(H,1f)
  mov T,B
  ld(B,D,8)
  invoke(Ltarget_descriptor)
  mov B,T
1:
  ld(F,E,FRAME_SIZE)
  ld(G,E,FLAGS)
  mov T,G
  mask(T,BOUND)
  cmp T,0
  ne Lbound_dispatch
  mov T,H
  mask(H,G)
  cmp H,0
  ne Lthrow_class_call
  imm(H,ESCAPES+NEED_ARGS)
  mask(G,H)
  cmp G,0
  eq 1f
  keep(B,C)
  keep(D,F)
  mov B,F
  // The environment and the compact arguments vector share one allocation.
  ld(G,E,FLAGS)
  mask(G,NEED_ARGS)
  cmp G,0
  eq 8f
  mov B,A
  shlq(B,3)
  plus(B,F)
  plus(B,ARG_VALUES)
8:
  invoke(Lreserve)
  mov K,C
  take(D,F)
  take(B,C)
  jump 2f
1:
  minus(SP,F)
  mov K,SP
2:
  ld(B,B,32)
  st(B,K,PARENT)
  st(C,K,SELF)
  ld(G,E,FLAGS)
  mov H,G
  mask(G,LEXICAL)
  cmp G,0
  eq 3f
  ld(B,B,RECEIVER)
  jump 4f
3:
  ld(B,D,8)
  mask(H,STRICT_FN)
  cmp H,0
  ne 4f
  imm(H,ArrTag)
  cmp B,H
  hs 4f
  imm(H,Tag)
  mov G,B
  minus(G,H)
  cmp G,1
  hi 5f
  ld(B,S,ROOT_ENV+RECEIVER)
  jump 4f
5:
  cmp G,MathObject
  eq 4f
  keep(A,D)
  keep(E,T)
  mov A,B
  imm(C,Wrap)
  invoke(Lunary)
  mov B,A
  take(E,T)
  take(A,D)
4:
  st(B,K,RECEIVER)
  imm(B,Tag)
  st(B,K,ARGS)
  ld(F,E,FRAME_SIZE)
  plus(F,K)
  ld(G,E,FLAGS)
  imm32 H,TARGET_FLAGS
  mask(G,H)
  cmp G,0
  eq 1f
  minus(F,16)
  mov G,B
  cmp T,0
  ne 2f
  ld(G,D,8)
  untag G
  ld(G,G,8)
  // A shaped receiver has no room for new.target. It can also be a native
  // constructor, which has the lowest tag.
  imm(H,Tag)
  cmp G,H
  hs 2f
  ld(G,S,NEW_TARGET)
2:
  st(G,F,0)
1:
  mov G,K
  plus(G,FIRST_SLOT)
#ifndef __aarch64__
  // The interpreter reads parameters from the incoming argument pairs.
  // They would overwrite context slots here.
  addr(H,Linterp_enter)
  cmp [E+ENTRY_PC],H
  je 7f
  addr(H,Lcompile_lazy_entry)
  cmp [E+ENTRY_PC],H
  je 7f
#endif
  ld(H,E,ARITY)
  cmp H,A
  ls 5f
  mov H,A
5:
  mov C,D
  cmp H,0
  eq 7f
6:
  minus(C,16)
  ld(T,C,0)
  st(T,G,0)
  plus(G,8)
  minus(H,1)
  cmp H,0
  ne 6b
7:
  cmp G,F
  hs 8f
  st(B,G,0)
  plus(G,8)
  jump 7b
8:
  ld(C,E,FLAGS)
  mask(C,REST_PARAM)
  cmp C,0
  eq 8f
  keep(A,D)
  ld(G,E,ARITY)
  keep(E,G)
  mov B,A
  shlq(B,4)
  minus(D,B)
  mov B,D
  cmp A,G
  hs 1f
  mov A,G
1:
  minus(A,G)
  imm(C,ArrayOf)
  invoke(Lunary)
  take(E,G)
  shlq(G,3)
  plus(G,K)
  st(A,G,FIRST_SLOT)
  take(A,D)
8:
  ld(C,E,FLAGS)
  mask(C,NEED_ARGS)
  cmp C,0
  eq 3f
#ifdef __aarch64__
  ldr C,[E,FRAME_SIZE]
  add C,K,C
  mov B,Arguments
  stp xzr,B,[C]
  root_proto B,T
  stp B,xzr,[C,PROTO]
  orr B,C,OBJECT_TAG
  str B,[K,ARGS]
  ldr B,[R]
  ldp F,G,[B,SELF]
  stp F,G,[C,32]
  // The mapped prefix lives in the formal parameter slots. Only the
  // remaining arguments need copies of their original values.
  stp K,A,[C,ARG_FRAME]
  ldr F,[E,ARITY]
  ldr G,[E,FLAGS]
  mov H,STRICT_FN+UNMAPPED_ARGS+REST_PARAM
  tst G,H
  csel F,F,xzr,EQ
  str F,[C,ARG_MAPPED]
  add G,C,ARG_VALUES
1:
  cmp F,A
  hs 2f
  sub H,D,F,lsl 4
  ldur H,[H,-16]
  str H,[G,F,lsl 3]
  add F,F,1
  b 1b
2:
  b Ldispatch_body

#else
  ld(C,E,FRAME_SIZE)
  plus(C,K)
  invoke(Larguments_init)
  jump Ldispatch_body

// Fill a compact arguments object of ARG_VALUES + 8 * A bytes.
// In: A = argument count, C = raw cell, D = function and receiver pair,
//     E = function descriptor, K = environment, R = saved caller environment
// Out: K's ARGS field
// Clobbers: B, F, G, H
// Preserves: A, C, D, E, T, P, K, J, S, R
Larguments_init:
  ld(H,R,0)
  call Larguments_head
  mov G,F
  shlq(G,4)
  neg G
  plus(G,D)
1:
  cmp F,A
  jae 2f
  minus(G,16)
  ld(H,G,0)
  mov [C+F*8+ARG_VALUES],H
  plus(F,1)
  jmp 1b
2:
  ret

// Fill everything but the values of a compact arguments object.
// In: A, C, E, K as above, H = environment or frame of the caller
// Out: K's ARGS field, F = first argument that needs a value
// Clobbers: B
// Preserves: A, C, D, E, G, H, T, P, K, J, S, R
Larguments_head:
  imm(B,0)
  st(B,C,OBJ_HEAD)
  st(B,C,NONEXT)
  imm(B,Arguments)
  st(B,C,OBJ_KIND)
  root_proto B,F
  st(B,C,PROTO)
  tag_object B,C
  st(B,K,ARGS)
  ld(F,H,SELF)
  st(F,C,32)
  ld(F,H,ARGS)
  st(F,C,40)
  st(K,C,ARG_FRAME)
  st(A,C,ARG_COUNT)
  // The mapped prefix lives in the formal parameter slots.
  xor F,F
  test qword ptr [E+FLAGS],STRICT_FN+UNMAPPED_ARGS+REST_PARAM
  cmovz F,[E+ARITY]
  st(F,C,ARG_MAPPED)
  ret
#endif

// Property operations materialize ordinary descriptors once. Length,
// indexed reads and apply can use the compact representation directly.
// In: C = raw arguments object
// Out: its descriptors are linked
// Clobbers: D
// Preserves: A, B, C, E, F, G, H, T, P, K, J, S, R
Larguments_expand:
  ld(D,C,ARG_FRAME)
  jnz(D,1f)
  ret
1:
  entry
  keep(A,B)
  keep(C,K)
  keep(E,F)
  keep(G,H)
#ifdef __aarch64__
  keep(T,x9)
  keep(S,S)
#else
  keep(T,S)
#endif
  mov K,D
  mov R,C
  // The descriptor address determines the realm of intrinsic values,
  // including the throwing accessor on a strict arguments object.
  mov B,C
  minus(B,S)
  cmp B,SCRIPT_SIZE
  lo 1f
  mov B,C
  invoke(Lrealm_find)
  jz(E,Lthrow_realm)
  mov S,E
1:
  ld(A,R,ARG_COUNT)
  mov B,A
  shlq(B,2)
  plus(B,A)
  shlq(B,3)
  plus(B,3*PROP_SIZE)
  invoke(Lreserve)
  mov D,C
  mov C,R
  st(D,C,ARG_COUNT)
  ld(E,K,SELF)
  untag E
  ld(E,E,8)
  mov G,C
  plus(G,ARG_VALUES)
  keep(E,G)
  keep(A,R)
  invoke(Llength_number_value)
  addr(B,Llength_name)
#ifdef __aarch64__
  stp xzr,B,[D]
  mov E,WRITABLE+CONFIG
  stp A,E,[D,16]
  str JS_TAG,[D,32]
#else
  minus(D,PROP_SIZE)
  argument_property
  imm(E,0)
  st(E,D,PROP_NEXT)
  imm(E,WRITABLE+CONFIG)
  st(E,D,PROP_FLAGS)
#endif
  ld(B,SP,16)
  ld(B,B,FLAGS)
  imm(F,STRICT_FN+UNMAPPED_ARGS+REST_PARAM)
  mask(B,F)
  cmp B,0
  ne 1f
  ld(A,K,SELF)
  addr(B,Lcallee_name)
  argument_property
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
  ld(F,SP,16)
  ld(F,F,ARITY)
  jump 2f
1:
  literal Tag+NativeTypeThrow
  addr(B,Lcallee_name)
  argument_property
  imm(E,ACCESSOR)
  st(E,D,24)
  st(A,D,32)
  imm(F,0)
2:
  // Sloppy simple parameters share indexed data properties with their slots.
  ld(G,SP,24)
  imm(H,0)
4:
  ld(B,SP,0)
  cmp H,B
  hs 5f
  addr(B,Largument_keys)
  plus(B,H)
  plus(B,H)
  cmp H,10
  lo 7f
  keep(D,E)
  keep(F,G)
  keep(H,C)
  mov A,H
  invoke(Llength_number_value)
  invoke(Lto_text)
  invoke(Lpool_string)
  mov B,A
  take(H,C)
  take(F,G)
  take(D,E)
7:
#ifdef __aarch64__
  ldr A,[G,H,lsl 3]
  str xzr,[G,H,lsl 3]
#else
  xor eax,eax
  xchg A,[G+H*8]
#endif
  cmp H,F
  hs 8f
  mov E,H
  shlq(E,3)
  plus(E,K)
  ld(A,E,FIRST_SLOT)
8:
  argument_property
  cmp H,F
  hs 6f
  imm(E,GLOBAL_ALIAS+ARGUMENT_ALIAS+ENUMERABLE+CONFIG+WRITABLE)
  st(E,D,24)
  mov E,H
  shlq(E,3)
  plus(E,K)
  plus(E,FIRST_SLOT)
  st(E,D,32)
6:
  plus(H,1)
  jump 4b
5:
  literal Tag+IteratorSymbol
  mov B,A
  literal Tag+ArrayValues
  argument_property
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
  st(D,C,OBJ_HEAD)
  imm(E,0)
  st(E,C,ARG_FRAME)
  plus(SP,32)
#ifdef __aarch64__
  take(S,D)
  take(T,x9)
#else
  take(T,S)
#endif
  take(G,H)
  take(E,F)
  take(C,K)
  take(A,B)
  leave
3:
Ldispatch_body:
  ld(C,E,FLAGS)
  mask(C,DERIVED)
  cmp C,0
  ne Ldispatch_derived
  // A stays the argument count for entries that read the pair.
  ld(C,E,ENTRY_PC)
  indirect(C)
Ldispatch_done:
  mov SP,R
  take(K,D)
  leave
Ldispatch_derived:
  ld(T,E,ENTRY_PC)
  jump Lderived_body

// Function.prototype bind and apply.

// A bound closure stores the target, receiver and leading arguments after
// its descriptor. No environment points into the caller's argument stack.
Lbound_name: .asciz "bound "
.p2align 2
Lfunction_bind:
  invoke(Lcallable)
  ne Lthrow_type_error
  imm(C,Tag)
  cmp F,0
  eq 1f
  minus(D,16)
  ld(C,D,0)
  minus(F,1)
1:
  mov E,F
  shlq(E,3)
  plus(E,BOUND_ARGS)
  record_cell B,E
  st(A,B,64)
  st(C,B,72)
  st(F,B,80)
  imm(C,0)
  st(C,B,FRAME_SIZE)
  st(C,B,FAST_ONE)
  st(C,B,FN_START)
  st(C,B,FN_SIZE)
  st(C,B,ARITY)
  addr(A,Lbound_name)
  st(A,B,FN_NAME)
  imm(A,BOUND+LEXICAL)
  st(A,B,FLAGS)
  mov A,B
  plus(B,BOUND_ARGS)
4:
  cmp F,0
  eq 5f
  minus(D,16)
  ld(C,D,0)
  st(C,B,0)
  plus(B,8)
  minus(F,1)
  jump 4b
5:
  invoke(Lclosure)
  mov B,A
  untag B
  ld(C,B,8)
  ld(C,C,64)
  keep(A,C)
  mov A,C
  imm(C,GetProto)
  invoke(Lunary)
  ld(B,SP,0)
  untag B
  st(A,B,PROTO)
  ld(D,B,8)
  ld(D,D,80)
  addr(E,Lbound_name)
  ld(C,SP,8)
  invoke(Lfunction_labels)
  ld(C,SP,0)
  untag C
  ld(C,C,8)
  st(A,C,BOUND_NAME)
  st(B,C,BOUND_LENGTH)
  take(A,C)
  jump Ldispatch_done

// CopyNameAndLength for bound functions and ShadowRealm wrappers.
// In: C = target, D = number of bound arguments, E = prefix of the name
// Out: A = name, B = length
// Clobbers: C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lfunction_labels:
  entry
  keep(D,E)
  imm(A,0)
  keep(A,C)
  // Length is read only when it is an own property of the target.
  ld(B,SP,8)
  addr(A,Llength_name)
  imm(C,StrTag)
  bits(A,C)
  imm(C,HasOwn)
  invoke(Lbinary)
  tagged C,3
  cmp A,C
  ne 6f
  ld(C,SP,8)
  addr(B,Llength_name)
  imm(D,StrTag)
  bits(B,D)
  invoke(Llookup)
  imm(B,Inf)
  cmp A,B
  hi 6f
  argfp(A)
  system(trunc)
  ld(C,SP,16)
#ifdef __aarch64__
  ucvtf d1,C
  fsub d0,d0,d1
#else
  cvtsi2sd xmm1,C
  subsd xmm0,xmm1
#endif
  fpout(A)
  cmp A,0
  negv 6f
  st(A,SP,0)
6:
  ld(C,SP,8)
  addr(B,Lname_key)
  imm(D,StrTag)
  bits(B,D)
  invoke(Llookup)
  ld(B,SP,24)
  imm(C,StrTag)
  bits(B,C)
  cmp A,C
  lo 7f
  imm(C,ArrTag)
  cmp A,C
  hs 7f
  addr(C,Lempty)
  ld(E,SP,24)
  cmp C,E
  eq 8f
  imm(C,43)
  invoke(Lbinary)
8:
  mov B,A
7:
  mov A,B
  take(B,C)
  plus(SP,16)
  leave

Lbound_construct:
  mov D,R
  ld(B,H,64)
  cmp E,C
  ne 1f
  mov E,B
1:
  keep(B,E)
  mov E,H
  imm(H,1)
  jump Lbound_args
Lbound_dispatch:
  ld(B,E,64)
  ld(C,E,72)
  keep(B,C)
  imm(H,0)
Lbound_args:
  ld(F,E,80)
  plus(E,BOUND_ARGS)
  mov G,A
  plus(A,F)
  mov C,A
  shlq(C,4)
  mov B,SP
  minus(B,C)
  plus(B,STACK_BUDGET)
  cmp B,BP
  lo Lthrow_limit
1:
  cmp F,0
  eq 2f
  ld(B,E,0)
  keep(B,B)
  plus(E,8)
  minus(F,1)
  jump 1b
2:
  cmp G,0
  eq 3f
  minus(D,16)
  ld(B,D,0)
  keep(B,B)
  minus(G,1)
  jump 2b
3:
  cmp H,0
  eq Lcall_staged
  mov B,SP
  mov D,A
  shlq(D,4)
  plus(D,B)
  ld(C,D,0)
  ld(E,D,8)
  cmp E,C
  ne 4f
  invoke(Lconstruct)
  jump 5f
4:
  invoke(Lconstruct_target)
5:
  mov SP,D
  plus(SP,16)
  mov D,R
  leave

Lfunction_apply:
  invoke(Lcallable)
  ne Lthrow_type_error
  imm(C,Tag)
  cmp F,0
  eq 1f
  ld(C,D,-16)
1:
  keep(A,C)
  imm(A,0)
  cmp F,2
  lo Lcall_staged
  ld(E,D,-32)
  imm(C,Tag)
  mov B,E
  minus(B,C)
  cmp B,1
  ls Lcall_staged
  imm(B,ArrTag)
  cmp E,B
  hs 1f
  mov A,E
  invoke(Lcallable)
  ne Lthrow_type_error
  jump 4f
1:
  imm(B,ErrorTag)
  cmp E,B
  hs 4f
  mov B,E
  untag B
  ld(C,B,24)
  cmp C,0
  ne 4f
  ld(C,S,INDEXED_PROTO)
  cmp C,0
  ne 4f
  untag E
  ld(A,E,0)
  // Reserve space for each staged value and the dispatch frame.
  mov B,A
  shlq(B,4)
  mov H,SP
  mov C,H
  minus(C,B)
  plus(C,258048)
  cmp C,BP
  lo 6f
  minus(SP,B)
  jump 7f
6:
  // Large argument lists use the same dispatch layout in the script heap.
  mov C,B
  plus(C,16)
  record_cell H,C
  plus(H,B)
  ld(B,SP,0)
  ld(D,SP,8)
  st(B,H,0)
  st(D,H,8)
7:
  ld(E,E,16)
  mov F,A
  tagged G,ArrayHole
  cmp F,0
  eq 3f
9:
  ld(B,E,0)
  array_value B
  cmp B,G
  ne 2f
  imm(B,Tag)
2:
  minus(H,16)
  st(B,H,0)
  plus(E,8)
  minus(F,1)
  cmp F,0
  ne 9b
3:
  mov B,H
  jump Ltail_target
4:
#ifdef __aarch64__
  // Stage intact arguments without a generic length lookup. Check the
  // original length descriptor is still linked before using the copy.
  eor C,E,OBJECT_TAG
  sub F,C,S
  cmp F,SCRIPT_SIZE
  hs 4f
  ldp D,F,[C]
  cmp F,Arguments
  ne 4f
  ldp F,x9,[C,ARG_FRAME]
  cbz F,5f
  cmp x9,4096
  hi 4f
  check_stack
  mov A,x9
  ldr H,[C,ARG_MAPPED]
  add F,F,FIRST_SLOT
  add C,C,ARG_VALUES
  mov G,0
6:
  cmp G,A
  hs Lcall_staged
  cmp G,H
  csel B,F,C,LO
  ldr B,[B,G,lsl 3]
  keep(B,B)
  add G,G,1
  b 6b
5:
  cbz D,4f
  ldp B,F,[x9,16]
  cmp F,WRITABLE+CONFIG
  ne 4f
  fmov d0,B
  fcvtzu wa,d0
  cmp A,10
  hi 4f
  ucvtf d1,wa
  fcmp d0,d1
  ne 4f
  add B,A,A,lsl 2
  add B,x9,B,lsl 3
  sub B,D,B
  cmp B,80
  ne 4f
  check_stack
  mov H,sp
  sub sp,sp,A,lsl 4
  mov F,A
  adr G,Largument_keys
6:
  cbz F,9f
  sub F,F,1
  ldr D,[D]
  cbz D,7f
  ldp B,C,[D,8]
  add T,G,F,lsl 1
  cmp B,T
  ne 7f
  ldr B,[D,24]
  tbnz B,0,7f
  tbz B,7,8f
  ldr C,[D,32]
  ldr C,[C]
8:
  sub B,H,F,lsl 4
  str C,[B,-16]
  b 6b
9:
  ldr B,[D]
  sub F,B,x9
  cmp F,40
  ne 7f
  ldr B,[B]
  cmp B,x9
  eq Lcall_staged
7:
  mov sp,H
4:
#else
  // Stage intact arguments without a lookup for each value.
  imm(C,ObjTag)
  xorq(C,E)
  mov F,C
  minus(F,S)
  cmp F,SCRIPT_SIZE
  jae 4f
  cmp qword ptr [C+OBJ_KIND],Arguments
  jne 4f
  ld(F,C,ARG_FRAME)
  jz(F,4f)
  ld(D,C,ARG_COUNT)
  cmp D,4096
  ja 4f
  check_stack
  mov A,D
  xor G,G
6:
  cmp G,A
  jae Lcall_staged
  mov B,[C+G*8+ARG_VALUES]
  cmp G,[C+ARG_MAPPED]
  cmovb B,[F+G*8+FIRST_SLOT]
  keep(B,B)
  plus(G,1)
  jmp 6b
4:
#endif
  mov A,E
  keep(E,E)
  invoke(Larray_length)
  take(E,F)
  imm(F,0)
5:
  cmp F,A
  hs Lcall_staged
  check_stack
  keep(A,E)
  keep(F,F)
  mov A,F
  invoke(Llength_number_value)
  mov B,E
  imm(C,At)
  invoke(Lbinary)
  mov B,A
  take(F,G)
  take(A,E)
  keep(B,B)
  plus(F,1)
  jump 5b

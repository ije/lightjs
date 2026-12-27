// The record in F lists eval objects by context depth and slot. Counts
// -1 and -2 identify a with reference and a global declaration list.
// Mode 0 loads, 1 stores, 2 deletes, 3 declares a var and 4 a function.
// Mode 5 saves the owner in register r. Mode 6+r stores through it and
// mode 6+r+32768 loads.
Linterp_eval_var:
  st(J,S,INTERP_PC)
  ld16(t,J,2)
  ld(F,K,FRAME_CONSTS)
  shlq(T,3)
  plus(F,T)
  ld(F,F,0)
Linterp_eval_record:
  ld16(t,J,0)
  ld(G,F,8)
  cmp G,-3
  eq Linterp_eval_global_ref
  cmp G,0
  negv Linterp_with_var
  cmp T,6
  hs 10f
  mov H,F
  plus(H,16)
1:
  jz(G,5f)
  ld32(t,H,0)
  ld(D,K,FRAME_CONTEXT)
2:
  jz(T,3f)
  ld(D,D,0)
  minus(T,1)
  jump 2b
3:
  ld32(t,H,4)
  shlq(T,3)
  plus(D,T)
  ld(E,D,8)
  imm(B,Tag)
  cmp E,B
  ne 6f
  ld16(t,J,0)
  cmp T,3
  lo 4f
  cmp T,5
  eq 4f
  // Create a sloppy function's declaration object on its first use.
  keep(F,D)
  mov A,B
  imm(C,Object)
  invoke(Lunary)
  take(F,D)
  st(A,D,8)
  mov E,A
  jump 6f
4:
  minus(G,1)
  plus(H,8)
  jump 1b
5:
  ld16(t,J,0)
  cmp T,3
  lo 9f
  imm(E,Tag)
  cmp T,5
  eq 11f
  ld(E,S,ROOT_ENV+RECEIVER)
6:
  ld16(t,J,0)
  cmp T,4
  eq 8f
  keep(F,G)
  keep(H,E)
  mov B,E
  ld(A,F,0)
  imm(C,HasOwn)
  invoke(Lbinary)
  take(H,E)
  take(F,G)
  ld16(t,J,0)
  tagged B,3
  cmp T,3
  ne 7f
  // A var declaration keeps any existing binding.
  cmp A,B
  eq 9f
  imm(A,Tag)
  jump 81f
7:
  cmp A,B
  ne 4b
  cmp T,5
  eq 11f
72:
  // The dynamic binding wins. Skip the static access that follows.
  ld32(a,J,4)
  shlq(A,1)
  plus(J,A)
  cmp T,1
  eq 8f
  imm(C,At)
  jz(T,71f)
  imm(C,Delete)
71:
  mov B,E
  ld(A,F,0)
  invoke(Lbinary)
  mov R,A
  jump 9f
8:
  mov A,R
81:
  ld(B,F,0)
  mov C,E
  invoke(Lset_index_value)
9:
  plus(J,8)
  interp_next
10:
  minus(T,6)
  mov H,T
  shrq(H,15)
  mask(T,32767)
  shlq(T,3)
  mov D,K
  minus(D,T)
  ld(E,D,-8)
  imm(B,Tag)
  cmp E,B
  eq 9b
  imm(T,1)
  minus(T,H)
  jump 72b
11:
  ld32(t,J,4)
  shlq(T,3)
  mov D,K
  minus(D,T)
  st(E,D,-8)
  jump 9b

Linterp_eval_global_ref:
  cmp T,5
  ne 1f
  mov A,F
  imm(C,5)
  invoke(Llate_binding)
  mov E,A
  jump 11b
1:
  minus(T,6)
  mask(T,32767)
  shlq(T,3)
  mov D,K
  minus(D,T)
  ld(E,D,-8)
  jz(E,Lthrow_undefined_eval)
  jump 9b

Linterp_with_var:
  plus(G,1)
  jnz(G,Linterp_eval_globals)
  cmp T,6
  hs 1f
  keep(F,T)
  keep(R,R)
  mov R,F
  invoke(Lwith_resolve)
  take(R,D)
  take(F,T)
  mov E,A
  cmp T,5
  eq 11b
  mov H,B
  jump 2f
1:
  minus(T,6)
  mov H,T
  shrq(H,15)
  mask(T,32767)
  shlq(T,3)
  mov D,K
  minus(D,T)
  ld(E,D,-8)
  imm(T,1)
  minus(T,H)
2:
  imm(B,Tag)
  cmp E,B
  eq 9b
  ld(D,F,16)
  jz(D,4f)
  ld(C,H,16)
  jnz(C,4f)
  mov B,K
  minus(B,D)
  st(E,B,0)
4:
  ld32(a,J,4)
  shlq(A,1)
  plus(J,A)
  mov A,F
  mov B,E
  imm(C,3)
  cmp T,1
  ne 3f
  mov B,R
  imm(C,4)
3:
  invoke(Llate_binding)
  mov R,A
  jump 9b

Linterp_eval_globals:
  ld(B,F,0)
  mov A,F
  plus(A,16)
  keep(R,B)
  mov R,A
  imm(D,0)
  invoke(Lcheck_globals)
1:
  invoke(Lglobal_entry)
  jnz(D,2f)
  ld(B,R,0)
  imm(A,Tag)
  invoke(Ladd_property)
  jump 3f
2:
  // A configurable property becomes an ordinary data property before
  // the function is installed. A var preserves the existing descriptor.
  ld(A,R,16)
  cmp A,Function
  ne 3f
  ld(A,D,24)
  mask(A,CONFIG)
  jz(A,3f)
  imm(A,WRITABLE+ENUMERABLE+CONFIG)
  st(A,D,24)
  imm(A,Tag)
  st(A,D,16)
  st(A,D,32)
3:
  plus(R,40)
  ld(B,SP,8)
  cmp R,B
  lo 1b
  take(R,B)
  jump 9b

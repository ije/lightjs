// Stage the decorators in the same order as the shared class runtime.
Linterp_decorate:
  ld(B,G,-8)
  mov G,C
  shrq(G,5)
  mask(C,31)
  mov H,G
  shlq(H,8)
  bits(C,H)
  mov H,G
  shlq(H,4)
  mov T,SP
  plus(T,STACK_BUDGET)
  minus(T,H)
  cmp T,BP
  lo Lthrow_limit
  keep(E,F)
1:
  ld(E,D,-8)
  ld(F,D,0)
  keep(E,F)
  minus(D,16)
  minus(G,1)
  jnz(G,1b)
  keep(B,C)
  keep(A,A)
  mov B,SP
  invoke(Lclass_member)
  mov SP,D
  plus(SP,16)
  mov R,A
  interp_next

Linterp_super_base:
  ld(E,K,FRAME_CONSTS)
  ld(E,E,CODE_HDR_DESC)
  ld(A,E,FLAGS)
  mask(A,LEXICAL)
  jz(A,Lsuper_base)
  ld(E,E,FNDESC_SUPER)
  entry
  mov R,K
  mov A,E
  shrq(A,32)
  shlq(E,32)
  shrq(E,29)
  ld(C,K,FRAME_CONTEXT)
1:
  jz(A,2f)
  ld(C,C,0)
  minus(A,1)
  jump 1b
2:
  plus(C,E)
  ld(C,C,0)
  untag C
  ld(D,C,8)
  jump Lsuper_home

// In: K = frame, PC saved
// Out: C = prototype of the home object
Linterp_super_load:
  entry
  invoke(Linterp_super_base)
  leave

// Read a property of the prototype of the home object for this.
// In: A = tagged name, C = prototype, K = frame, PC saved
// Out: A = value
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Linterp_super_value:
  entry
  ld(B,K,FRAME_THIS)
  keep(C,B)
  keep(A,A)
  mov B,SP
  invoke(Lsuper_read)
  plus(SP,32)
  leave

Linterp_super_read:
  st(J,S,INTERP_PC)
  invoke(Linterp_super_base)
  imm(E,0)
  jump 1f
// A computed key or the right-hand side may change the prototype.
Linterp_super_ref:
  st(J,S,INTERP_PC)
  keep(E,E)
  invoke(Linterp_super_base)
  take(E,F)
  st(C,E,0)
  st(R,E,-8)
  ld16(d,J,0)
  plus(J,2)
  jz(D,Linterp_dispatch)
1:
  keep(E,E)
  keep(C,B)
  keep(R,R)
  mov B,SP
  invoke(Lsuper_read)
  take(B,C)
  plus(SP,16)
  take(E,F)
  jz(E,2f)
  st(B,E,-8)
2:
  mov R,A
  jump Linterp_dispatch

Linterp_super_set:
  st(J,S,INTERP_PC)
  ld(A,E,0)
  ld(B,E,-8)
  ld(G,K,FRAME_THIS)
  mov E,R
  invoke(Lsuper_set)
  ld16(c,J,0)
  plus(J,2)
  mask(C,D)
  jnz(C,Lthrow_type_error)
  jump Linterp_dispatch

#ifndef __aarch64__
// Lsuper_bind binds the hidden receiver on the constructor dispatch frame.
Linterp_super_call:
  st(J,S,INTERP_PC)
  keep(B,C)
  untag R
  ld(A,R,0)
  ld(D,R,16)
  mov E,SP
  plus(E,STACK_BUDGET)
  mov C,A
  shlq(C,4)
  minus(E,C)
  cmp E,BP
  lo Lthrow_limit
  mov C,A
  jz(C,2f)
1:
  ld(E,D,0)
  keep(E,E)
  plus(D,8)
  minus(C,1)
  jnz(C,1b)
2:
  mov B,SP
  invoke(Lsuper_bind)
  ld(D,K,FRAME_SP)
  mov SP,D
  mov R,A
  jump Linterp_dispatch
#endif

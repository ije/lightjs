// Set the zero flag while this has no value: undefined or a raw closure.
.macro this_unbound reg,tmp
  mov \tmp,\reg
  shrq(\tmp,48)
  cmp \tmp,0
  eq 979f
  imm(\tmp,Tag)
  cmp \reg,\tmp
979:
.endm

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

Linterp_super_read:
#ifdef __aarch64__
  // Methods read cached data without a call.
  ldr E,[K,FRAME_CONSTS]
  ldr E,[E,CODE_HDR_DESC]
  ldr A,[E,FLAGS]
  mov B,LEXICAL+IS_CLASS
  tst A,B
  b.NE 1f
  ldr C,[K,SELF]
  untag C
  ldr C,[C,HOME_OBJECT]
  cbz C,1f
  untag C
  ldr B,[C,PROTO]
  mov A,R
  member_load 1f
  mov R,A
  interp_next
1:
#endif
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

// Finish the instruction after a super().
// In: R = its result, E = this in the frame of that call
// Out: this is bound, R = this
Linterp_bind_this:
  mov A,R
  invoke(Lis_object)
  hs 2f
  mov A,E
  invoke(Lis_object)
  hs 2f
  st(J,S,INTERP_PC)
  cmp R,E
  eq Lthrow_reference_error
  imm(D,Tag)
  cmp R,D
  eq Lthrow_reference_error
  jump Lthrow_type_error
2:
  ld(D,K,FRAME_THIS)
  this_unbound D,E
  eq 3f
  st(J,S,INTERP_PC)
  jump Lthrow_reference_error
3:
  st(A,K,FRAME_THIS)
  mov R,A
  interp_next

Linterp_check_this:
  mov A,R
  invoke(Lis_object)
  lo 1f
  interp_next
1:
  st(J,S,INTERP_PC)
  jump Lthrow_reference_error

Linterp_super_homeless:
  st(J,S,INTERP_PC)
  jump Lthrow_reference_error

// Leave the only initializer function of the class in R, or run all of them.
Linterp_class_fields:
  ld(B,K,FRAME_CALLEE)
  untag B
  // Another construction can have fused the class of this frame.
  mov C,B
  fused_fields B,C,D
  imm(R,Tag)
  jz(B,2f)
  // A run of fields stores them itself.
  ld(C,B,0)
  ld(D,B,8)
  bits(C,D)
  ld(D,B,32)
  bits(C,D)
  jnz(C,1f)
  ld(C,B,24)
  mask(C,7)
  cmp C,4
  ne 1f
  ld(R,B,16)
  interp_next
1:
  st(J,S,INTERP_PC)
  ld(A,K,FRAME_THIS)
  invoke(Lclass_fields)
2:
  interp_next

// The prototype property of a class cannot change, but decorators can call
// a class before it has its CLASS_HOME.
// In: C = constructor
// Out: R = prototype of its prototype
Linterp_class_home:
  st(J,S,INTERP_PC)
  mov R,C
  addr(B,Lproto_key)
  imm(D,StrTag)
  bits(B,D)
  invoke(Llookup)
  untag A
  ld(R,A,PROTO)
  interp_next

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

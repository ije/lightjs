// Products, quotients and radix conversion pack two scratch words into one
// 64-bit limb. Sizes are in bytes, and low limbs come first.
#define LIMBS_SPLIT 40*8

// C:A = A * src
.macro wide_mul src
#ifdef __aarch64__
  umulh C,A,\src
  mul A,A,\src
#else
  mul \src
#endif
.endm
// hi:lo += src
.macro wide_add hi,lo,src
#ifdef __aarch64__
  adds \lo,\lo,\src
  cinc \hi,\hi,HS
#else
  add \lo,\src
  adc \hi,0
#endif
.endm
// Divide F:T by the normalized divisor G with its reciprocal in A. F < G.
// The quotient goes to H and the remainder to F. Clobbers A, C and T.
.macro wide_div
  wide_mul F
#ifdef __aarch64__
  adds A,A,T
  adc C,C,F
  add H,C,1
  msub F,H,G,T
  cmp F,A
  csel A,G,xzr,HI
  csel H,C,H,HI
  add F,F,A
  cmp F,G
  b.LO 990f
#else
  add A,T
  adc C,F
  mov F,C
  inc F
  mov H,F
  imul F,G
  sub T,F
  mov F,T
  lea T,[T+G]
  cmp A,F
  cmovb F,T
  cmovb H,C
  cmp F,G
  jb 990f
#endif
  minus(F,G)
  plus(H,1)
990:
.endm

// In: A = scratch words, E = their end, B = limbs, can equal A
// Out: B = C = end of the limbs
// Clobbers: A, D
Llimbs_pack:
  cmp A,E
  hs 1f
  ld(C,A,0)
  ld(D,A,8)
  shlq(D,32)
  bits(C,D)
  st(C,B,0)
  plus(A,16)
  plus(B,8)
  jump Llimbs_pack
1:
  mov C,B
  ret

// Expand limbs in place and clear the rest of the scratch buffer.
// In: A = limbs, C = their end
// Clobbers: B, C, D, E
Llimbs_unpack:
  mov D,C
  minus(D,A)
  plus(D,C)
  ld(B,S,BIG_N)
  plus(B,A)
  imm(E,0)
1:
  cmp B,D
  ls 2f
  minus(B,8)
  st(E,B,0)
  jump 1b
2:
  cmp C,A
  ls 3f
  minus(C,8)
  minus(D,16)
  ld(E,C,0)
  mov B,E
  low32 B
  shrq(E,32)
  st(B,D,0)
  st(E,D,8)
  jump 2b
3:
  ret

// B = A + F or A - F
// In: A, F = operands, B = target, E = size, not 0
// Out: A, F, B = ends, G = carry
// Clobbers: C, D, E
.macro limbs_loop op
  imm(G,0)
1:
  ld(C,A,0)
  ld(D,F,0)
#ifdef __aarch64__
  .ifc \op,add
  cmp G,1
  adcs C,C,D
  cset G,HS
  .else
  cmp xzr,G
  sbcs C,C,D
  cset G,LO
  .endif
#else
  shr G,1
  .ifc \op,add
  adc C,D
  .else
  sbb C,D
  .endif
  adc G,0
#endif
  st(C,B,0)
  plus(A,8)
  plus(F,8)
  plus(B,8)
  minus(E,8)
  jnz(E,1b)
  ret
.endm
Llimbs_add:
  limbs_loop add
Llimbs_sub:
  limbs_loop sub

// Add the product of B[0..D) and F to the limbs at H.
// Out: B = D, H = its end, G = carry
// Clobbers: A, C
Llimbs_row:
  imm(G,0)
1:
  ld(A,B,0)
  wide_mul F
  wide_add C,A,G
  ld(G,H,0)
  wide_add C,A,G
  st(A,H,0)
  mov G,C
  plus(B,8)
  plus(H,8)
  cmp B,D
  lo 1b
  ret

// Multiply the limbs from H to E by F and add T.
// Out: E = end, one limb later after a carry
// Clobbers: A, C, H, T
Llimbs_mad:
  cmp H,E
  hs 1f
  ld(A,H,0)
  wide_mul F
  wide_add C,A,T
  st(A,H,0)
  mov T,C
  plus(H,8)
  jump Llimbs_mad
1:
  jz(T,2f)
  st(T,E,0)
  plus(E,8)
2:
  ret

// Shift the limbs from A to B left by D < 64 bits into one more limb.
// Clobbers: B, C, F
Llimbs_shl:
  imm(C,0)
  st(C,B,0)
1:
  cmp B,A
  ls 2f
  ld(C,B,0)
  shl_d C
  ld(F,B,-8)
  shrq(F,1)
  xorq(D,63)
  shr_d F
  xorq(D,63)
  bits(C,F)
  st(C,B,0)
  minus(B,8)
  jump 1b
2:
  ld(C,A,0)
  shl_d C
  st(C,A,0)
  ret

// In: P = target, K, J = operands, R, E = their sizes, not 0
// Clobbers: A-H, T
Llimbs_school:
  entry
  mov D,K
  plus(D,R)
  plus(E,J)
  imm(A,0)
  mov B,P
  plus(R,P)
1:
  st(A,B,0)
  plus(B,8)
  cmp B,R
  lo 1b
  mov T,J
2:
  ld(F,T,0)
  mov B,K
  mov H,T
  minus(H,J)
  plus(H,P)
  invoke(Llimbs_row)
  st(G,H,0)
  plus(T,8)
  cmp T,E
  lo 2b
  leave

// Multiply operands of the same size with Karatsuba's algorithm.
// In: P = target, K, J = operands, R = size, T = scratch of twice the size
// Clobbers: A-H, T
Llimbs_karatsuba:
  mov E,R
  cmp R,LIMBS_SPLIT
  lo Llimbs_school
  entry
  keep(P,K)
  keep(J,T)
  mov A,R
  mask(A,8)
  jz(A,1f)
  // An odd top limb takes one row for each operand.
  minus(R,8)
  invoke(Llimbs_karatsuba)
  mov B,K
  mov D,K
  plus(D,R)
  mov F,J
  plus(F,R)
  ld(F,F,0)
  mov H,P
  plus(H,R)
  invoke(Llimbs_row)
  st(G,H,0)
  mov B,J
  mov D,J
  plus(D,R)
  plus(D,8)
  mov F,K
  plus(F,R)
  ld(F,F,0)
  mov H,P
  plus(H,R)
  invoke(Llimbs_row)
  st(G,H,0)
  jump 9f
1:
  shrq(R,1)
  // Multiply the differences of the halves in the scratch.
  mov A,K
  mov B,P
  invoke(Llimbs_distance)
  mov H,G
  mov A,J
  invoke(Llimbs_distance)
  xorq(H,G)
  keep(H,H)
  mov K,P
  mov J,P
  plus(J,R)
  mov P,T
  plus(T,R)
  plus(T,R)
  invoke(Llimbs_karatsuba)
  ld(J,SP,16)
  ld(T,SP,24)
  ld(P,SP,32)
  ld(K,SP,40)
  plus(T,R)
  plus(T,R)
  invoke(Llimbs_karatsuba)
  ld(T,SP,24)
  plus(T,R)
  plus(T,R)
  plus(P,R)
  plus(P,R)
  plus(K,R)
  plus(J,R)
  invoke(Llimbs_karatsuba)
  // Add the middle part: low + high - the product of the differences.
  take(H,A)
  ld(T,SP,8)
  ld(A,SP,16)
  mov F,T
  mov B,T
  shlq(R,1)
  mov E,R
  jz(H,2f)
  invoke(Llimbs_add)
  mov H,G
  jump 3f
2:
  invoke(Llimbs_sub)
  minus(H,G)
3:
  mov A,T
  mov B,T
  mov F,P
  mov E,R
  invoke(Llimbs_add)
  plus(H,G)
  shrq(R,1)
  mov A,P
  minus(A,R)
  mov B,A
  mov F,T
  mov E,R
  plus(E,R)
  invoke(Llimbs_add)
  plus(G,H)
4:
  jz(G,9f)
  ld(A,B,0)
  plus(A,G)
  st(A,B,0)
  plus(B,8)
  cmp A,G
  imm(G,1)
  lo 4b
9:
  take(J,T)
  take(P,K)
  leave

// Store the distance between the halves of A at B.
// In: A = operand, B = target, R = size of a half
// Out: B = end of the target, G = 1 if the low half is larger
// Clobbers: A, C-F. Preserves: H, T
Llimbs_distance:
  entry
  mov F,A
  plus(A,R)
  mov E,R
  invoke(Llimbs_sub)
  jz(G,1f)
  mov A,F
  minus(A,R)
  minus(B,R)
  mov E,R
  invoke(Llimbs_sub)
  imm(G,1)
1:
  leave

// In: P = target, K, J = operands, R, E = their sizes, T = scratch
// Clobbers: A-H, T
Llimbs_multiply:
  entry
  keep(P,K)
  keep(J,J)
  cmp R,E
  hs 1f
  mov A,K
  mov K,J
  mov J,A
  mov A,R
  mov R,E
  mov E,A
1:
  cmp E,LIMBS_SPLIT
  lo 2f
  // The scratch takes five times the smaller operand.
  mov A,E
  shlq(A,2)
  plus(A,E)
  plus(A,T)
  mov B,S
  plus(B,SCRIPT_SIZE)
  cmp A,B
  ls 3f
2:
  invoke(Llimbs_school)
  jump 9f
3:
  // Multiply blocks of the size of the smaller operand.
  mov A,P
  mov B,P
  plus(B,E)
  imm(C,0)
4:
  st(C,A,0)
  plus(A,8)
  cmp A,B
  lo 4b
  plus(R,K)
5:
  keep(K,R)
  keep(E,T)
  keep(P,P)
  mov D,R
  minus(D,K)
  mov R,E
  cmp D,E
  hs 7f
  // Pad the last block with zeros.
  mov A,T
  plus(A,E)
  plus(A,E)
  mov B,K
  mov K,A
6:
  imm(C,0)
  jz(D,61f)
  ld(C,B,0)
  plus(B,8)
  minus(D,8)
61:
  st(C,A,0)
  plus(A,8)
  minus(E,8)
  jnz(E,6b)
7:
  mov P,T
  plus(T,R)
  plus(T,R)
  plus(T,R)
  invoke(Llimbs_karatsuba)
  take(P,B)
  take(E,T)
  mov A,P
  mov B,P
  mov F,T
  keep(E,T)
  invoke(Llimbs_add)
  take(E,T)
  take(K,R)
  mov D,R
  minus(D,K)
  cmp D,E
  ls 8f
  mov D,E
8:
  ld(A,F,0)
  plus(A,G)
  st(A,B,0)
  cmp A,G
  imm(G,0)
  hs 81f
  plus(G,1)
81:
  plus(F,8)
  plus(B,8)
  minus(D,8)
  jnz(D,8b)
  plus(P,E)
  plus(K,E)
  cmp K,R
  lo 5b
9:
  take(J,T)
  take(P,K)
  leave

// In: G = divisor with its top bit set
// Out: A = floor((2^128 - 1) / G) - 2^64
// Clobbers: C, D, E, F, H, T
Llimbs_reciprocal:
#ifdef __aarch64__
  mvn C,G
  // Divide by 32 bits at a time and correct each estimate.
  mov A,0
  mov x10,2
  lsr D,G,32
  mov wt,wg
1:
  udiv E,C,D
  msub F,E,D,C
2:
  lsr H,E,32
  cbnz H,3f
  mul H,E,T
  lsl x9,F,32
  orr x9,x9,0xffffffff
  cmp H,x9
  b.LS 4f
3:
  sub E,E,1
  add F,F,D
  lsr H,F,32
  cbz H,2b
4:
  lsl C,C,32
  orr C,C,0xffffffff
  msub C,E,G,C
  add A,E,A,lsl 32
  subs x10,x10,1
  b.NE 1b
#else
  mov C,G
  not C
  mov A,-1
  div G
#endif
  ret

// Divide by Knuth's algorithm D.
// In: P, K = dividend and divisor, B, E = their sizes, B >= E, J = quotient
// Out: P = remainder of size E, J = quotient of size B - E + 8
// Clobbers: A-H, T. The divisor is shifted.
Llimbs_divide:
  entry
  mov R,B
  minus(R,E)
  mov D,K
  plus(D,E)
  ld(D,D,-8)
#ifdef __aarch64__
  clz D,D
#else
  bsr D,D
  xor D,63
#endif
  keep(E,D)
  plus(B,P)
  mov A,P
  invoke(Llimbs_shl)
  ld(B,SP,0)
  plus(B,K)
  mov A,K
  invoke(Llimbs_shl)
  ld(G,SP,0)
  plus(G,K)
  ld(G,G,-8)
  invoke(Llimbs_reciprocal)
  keep(A,G)
1:
  // Estimate a quotient limb from the top two limbs.
  ld(A,SP,0)
  ld(G,SP,8)
  ld(B,SP,16)
  mov E,P
  plus(E,R)
  plus(E,B)
  ld(F,E,0)
  ld(T,E,-8)
  cmp F,G
  lo 2f
  imm(H,-1)
  mov F,T
  plus(F,G)
  cmp F,G
  lo 4f
  jump 3f
2:
  wide_div
3:
  // The next limbs lower an estimate that is too large.
  cmp B,8
  eq 4f
  mov T,K
  plus(T,B)
  ld(A,T,-16)
  wide_mul H
  cmp C,F
  lo 4f
  ne 31f
  ld(T,E,-16)
  cmp A,T
  ls 4f
31:
  minus(H,1)
  plus(F,G)
  cmp F,G
  hs 3b
4:
  // Subtract the product, then add back if the estimate was too large.
  mov T,H
  mov F,H
  mov H,P
  plus(H,R)
  mov D,B
  plus(D,K)
  mov B,K
  imm(G,0)
5:
  ld(A,B,0)
  wide_mul F
  wide_add C,A,G
  ld(G,H,0)
#ifdef __aarch64__
  subs G,G,A
  cinc C,C,LO
#else
  sub G,A
  adc C,0
#endif
  st(G,H,0)
  mov G,C
  plus(B,8)
  plus(H,8)
  cmp B,D
  lo 5b
  ld(A,H,0)
  imm(B,0)
  st(B,H,0)
  cmp A,G
  hs 6f
  minus(T,1)
  mov A,P
  plus(A,R)
  mov B,A
  mov F,K
  ld(E,SP,16)
  invoke(Llimbs_add)
6:
  mov A,J
  plus(A,R)
  st(T,A,0)
  minus(R,8)
  cmp R,0
  negv 7f
  jump 1b
7:
  plus(SP,16)
  take(E,D)
  // Shift the remainder back.
  mov A,P
8:
  ld(C,A,0)
  shr_d C
  ld(F,A,8)
  shlq(F,1)
  xorq(D,63)
  shl_d F
  xorq(D,63)
  bits(C,F)
  st(C,A,0)
  plus(A,8)
  minus(E,8)
  jnz(E,8b)
  leave

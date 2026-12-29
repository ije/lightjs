Lbigint_unary_long:
  big_words C,A
  plus(C,2)
  keep(A,A)
  invoke(Lbigint_size)
  mov B,A
  take(A,C)
  keep(B,B)
  invoke(Lbigint_load_sized)
  ld(A,SP,0)
  cmp R,Inc
  eq 4f
  cmp R,Dec
  ne 6f
4:
  ld(B,S,BIG_N)
  plus(B,A)
  imm(C,1)
5:
  ld(D,A,0)
  cmp R,Inc
  ne 7f
  plus(D,C)
  mov C,D
  shrq(C,32)
  jump 8f
7:
  minus(D,C)
  mov C,D
  shrq(C,63)
8:
  low32 D
  st(D,A,0)
  cmp C,0
  eq 3f
  plus(A,8)
  cmp A,B
  lo 5b
  jump 3f
6:
  cmp R,45
  ne 1f
  invoke(Lbigint_negate)
  jump 3f
1:
  cmp R,126
  ne Lthrow_bigint_number
  ld(B,S,BIG_N)
  plus(B,A)
  imm(C,-1)
  low32 C
2:
  ld(D,A,0)
  xorq(D,C)
  st(D,A,0)
  plus(A,8)
  cmp A,B
  lo 2b
3:
  take(A,B)
  invoke(Lbigint_pack_sized)
  leave

// Combine the words from A to K with those at B, two at a time, and store them
// at C. Their count is even.
.macro logic_words insn,insn_x64
991:
#ifdef __aarch64__
  ldr q0,[A],16
  ldr q1,[B],16
  \insn v0.16b,v0.16b,v1.16b
  str q0,[C],16
#else
  movdqu xmm0,[A]
  movdqu xmm1,[B]
  \insn_x64 xmm0,xmm1
  movdqu [C],xmm0
  add A,16
  add B,16
  add C,16
#endif
  cmp A,K
  lo 991b
  jump Lbigint_finish
.endm

// B is the left operand and A the right. Size the scratch for the result.
Lbigint_long:
  cmp R,43
  eq Lbigint_sum
  cmp R,45
  eq Lbigint_sum
  keep(P,K)
  keep(J,R)
  big_words C,A
  big_words D,B
  // Every buffer also holds the larger operand.
  mov E,C
  cmp E,D
  hs 1f
  mov E,D
1:
  st(E,S,BIG_N)
  cmp R,Power
  eq Lbigint_power_size
  cmp R,LeftShift
  eq Lbigint_shift_size
  cmp R,RightShift
  eq Lbigint_shift_size
  cmp R,42
  ne Lbigint_sized
  // The magnitude of a negative power of two can need one more limb.
  plus(C,D)
  plus(C,2)
Lbigint_sized:
  ld(E,S,BIG_N)
  cmp C,E
  hs 1f
  mov C,E
1:
  // Two words of sign, or three for an even count
  plus(C,3)
  mask(C,-2)
  keep(A,B)
  invoke(Lbigint_size)
  mov P,A
  ld(C,S,BIG_N)
  mov K,P
  plus(K,C)
  mov J,K
  plus(J,C)
  ld(A,SP,0)
  mov B,K
  invoke(Lbigint_load_sized)
  take(B,A)
  mov B,P
  invoke(Lbigint_load_sized)
  cmp R,42
  eq Lbigint_times
  cmp R,47
  eq Lbigint_divide
  cmp R,37
  eq Lbigint_divide
  cmp R,Power
  eq Lbigint_power
  cmp R,LeftShift
  eq Lbigint_shift
  cmp R,RightShift
  eq Lbigint_shift
  mov A,P
  mov B,K
  mov C,J
  cmp R,38
  eq Lbigint_and
  cmp R,94
  eq Lbigint_xor
  cmp R,124
  ne Lthrow_bigint_shift
  logic_words orr,por
Lbigint_and:
  logic_words and,pand
Lbigint_xor:
  logic_words eor,pxor
Lbigint_finish:
  mov A,J
  invoke(Lbigint_pack_sized)
  take(J,R)
  take(P,K)
  leave

// Load two words at PTR as a limb and move on. Words from END on repeat
// SIGN. Clobbers TMP.
.macro sum_limb dst,ptr,end,sign,tmp
  mov \dst,\sign
  cmp \ptr,\end
  hs 992f
  mov \tmp,\end
  minus(\tmp,\ptr)
  shlq(\dst,32)
  cmp \tmp,8
  eq 991f
  ld(\dst,\ptr,8)
  shlq(\dst,32)
991:
  ld(\tmp,\ptr,0)
  bits(\dst,\tmp)
  plus(\ptr,16)
992:
.endm
// Load two words at PTR as a limb and move on. Clobbers TMP.
.macro full_limb dst,ptr,tmp
#ifdef __aarch64__
  ldp \tmp,\dst,[\ptr],16
  orr \dst,\tmp,\dst,lsl 32
#else
  mov \dst,[\ptr+8]
  shl \dst,32
  or \dst,[\ptr]
  add \ptr,16
#endif
.endm
// Add the limbs A and B, and store two words at J. G is the carry.
// Clobbers: A, B
.macro sum_store
#ifdef __aarch64__
  cmp G,1
  adcs A,A,B
  cset G,HS
  mov w1,w0
  lsr A,A,32
  stp B,A,[J],16
#else
  shr G,1
  adc A,B
  adc G,0
  mov esi,eax
  shr A,32
  mov [J],B
  mov [J+8],A
  add J,16
#endif
.endm

// Add or subtract directly from the words of the operands. A difference
// adds the complement and one.
// In: A = right operand, B = left operand, R = 43 or 45, entry frame open
Lbigint_sum:
  keep(P,K)
  keep(J,J)
  mov P,B
  cell_ptr P
  mov K,A
  cell_ptr K
  ld(C,P,0)
  ld(D,K,0)
  cmp C,D
  hs 1f
  mov C,D
1:
  // Leave room for a carry and the sign, in whole limbs.
  shrq(C,3)
  plus(C,3)
  mask(C,-2)
  invoke(Lbigint_size)
  mov J,A
  // The operands are P to C and K to D with the signs E and F.
  ld(C,P,0)
  ld(D,K,0)
  ld(E,P,8)
  ld(F,K,8)
  shlq(E,32)
  sarq(E,32)
  shlq(F,32)
  sarq(F,32)
  plus(P,16)
  plus(K,16)
  plus(C,P)
  plus(D,K)
  imm(G,0)
  imm(H,0)
  cmp R,45
  ne 1f
  imm(G,1)
  imm(H,-1)
1:
  // Both operands have the next limb.
  mov R,C
  minus(R,P)
  mov T,D
  minus(T,K)
  cmp R,T
  ls 11f
  mov R,T
11:
  shrq(R,4)
  jz(R,3f)
2:
  full_limb A,P,T
  full_limb B,K,T
  xorq(B,H)
  sum_store
  minus(R,1)
  jnz(R,2b)
3:
  // One limb can end within an operand.
  invoke(Lsum_step)
  mov R,C
  minus(R,P)
  cmp P,C
  lo 4f
  mov R,D
  minus(R,K)
  cmp K,D
  hs 6f
  shrq(R,4)
  jz(R,6f)
  // Only the right operand goes on.
31:
  full_limb B,K,T
  mov A,E
  xorq(B,H)
  sum_store
  minus(R,1)
  jnz(R,31b)
  jump 6f
4:
  shrq(R,4)
  jz(R,6f)
  // Only the left operand goes on.
5:
  full_limb A,P,T
  mov B,F
  xorq(B,H)
  sum_store
  minus(R,1)
  jnz(R,5b)
6:
  ld(R,S,HEAP)
  plus(R,7)
  mask(R,-8)
  ld(A,S,BIG_N)
  plus(R,A)
7:
  cmp J,R
  hs 8f
  invoke(Lsum_step)
  jump 7b
8:
  ld(A,S,BIG_N)
  minus(R,A)
  mov A,R
  invoke(Lbigint_pack_sized)
  take(J,T)
  take(P,K)
  leave

// Add the next limbs, which can lie behind the ends of the operands.
Lsum_step:
  sum_limb A,P,C,E,T
  sum_limb B,K,D,F,T
  xorq(B,H)
  sum_store
  ret

// Bound the result by the bit length of the base times the exponent.
// A base of 0, 1 or -1 allows any exponent.
Lbigint_power_size:
  mov E,A
  cell_ptr E
  ld(F,E,8)
  cmp F,0
  ne Lthrow_bigint_exponent
  ld(G,E,0)
  imm(H,0)
  cmp G,0
  eq 1f
  ld(H,E,16)
  cmp G,8
  ls 1f
  imm(H,-1)
1:
  mov E,B
  cell_ptr E
  ld(F,E,8)
  ld(G,E,0)
  // A product of single words needs both words of its limbs.
  imm(C,2)
  cmp G,0
  eq Lbigint_sized
  plus(E,G)
  ld(E,E,8)
  cmp F,0
  eq 2f
  xorq(E,F)
  plus(E,1)
2:
#ifdef __aarch64__
  clz E,E
  neg E,E
  add E,E,64
#else
  bsr E,E
  plus(E,1)
#endif
  shlq(G,2)
  minus(G,32)
  plus(G,E)
  cmp G,1
  eq Lbigint_sized
  mov C,H
  shrq(C,32)
  cmp C,0
  ne Lthrow_bigint_size
  mov C,G
  product C,H
  shrq(C,5)
  plus(C,2)
  jump Lbigint_sized

// A left shift grows by the shift amount. A zero left operand does not.
Lbigint_shift_size:
  mov E,A
  cell_ptr E
  ld(F,E,8)
  ld(G,E,0)
  mov H,F
  cmp G,0
  eq 1f
  ld(H,E,16)
1:
  mov C,D
  imm(E,LeftShift)
  cmp F,0
  eq 2f
  imm(E,RightShift)
  imm(T,1)
  shlq(T,32)
  minus(T,H)
  mov H,T
2:
  cmp R,E
  ne Lbigint_sized
  mov E,B
  cell_ptr E
  ld(T,E,0)
  ld(E,E,8)
  bits(T,E)
  cmp T,0
  eq Lbigint_sized
  cmp G,8
  hi Lthrow_bigint_size
  shrq(H,5)
  plus(C,H)
  plus(C,1)
  jump Lbigint_sized

Lbigint_compare:
  cell_ptr A
  cell_ptr B
  ld(C,A,0)
  plus(C,16)
  plus(C,A)
1:
  ld(D,A,0)
  ld(E,B,0)
  cmp D,E
  ne Lcompare_unequal
  plus(A,8)
  plus(B,8)
  cmp A,C
  lo 1b
  jump Lcompare_equal

// Unsigned multiplication of the magnitudes in A and B into C.
Lbigint_product:
  entry
  keep(P,K)
  keep(J,J)
  mov P,C
  mov R,B
  // The packed operands wait in the upper half of the result.
  invoke(Lbigint_len)
  ld(B,S,BIG_N)
  shrq(B,4)
  shlq(B,3)
  plus(B,P)
  mov K,B
  invoke(Llimbs_pack)
  mov J,C
  mov A,R
  invoke(Lbigint_len)
  mov B,J
  invoke(Llimbs_pack)
  mov E,C
  minus(E,J)
  mov R,J
  minus(R,K)
  mov C,P
  jz(E,1f)
  jz(R,1f)
  mov A,R
  bits(A,E)
  cmp A,8
  ne 2f
  ld(A,K,0)
  ld(B,J,0)
  wide_mul B
  st(A,P,0)
  st(C,P,8)
  mov C,P
  plus(C,16)
  jump 1f
2:
  plus(C,E)
  plus(C,R)
  keep(C,C)
  ld(T,S,HEAP)
  plus(T,7)
  mask(T,-8)
  ld(A,S,BIG_N)
  plus(T,A)
  plus(T,A)
  plus(T,A)
  invoke(Llimbs_multiply)
  take(C,D)
1:
  mov A,P
  invoke(Llimbs_unpack)
  take(J,T)
  take(P,K)
  leave

Lbigint_times:
  big_sign E,P
  big_sign F,K
  xorq(F,E)
  keep(F,R)
  cmp E,0
  eq 1f
  mov A,P
  invoke(Lbigint_negate)
1:
  big_sign E,K
  cmp E,0
  eq 2f
  mov A,K
  invoke(Lbigint_negate)
2:
  mov A,P
  mov B,K
  mov C,J
  invoke(Lbigint_product)
  take(E,R)
Lbigint_signed:
  cmp E,0
  eq Lbigint_finish
  mov A,J
  invoke(Lbigint_negate)
  jump Lbigint_finish

Lbigint_power:
  big_sign E,P
  ld(R,K,0)
  mov F,R
  mask(F,1)
  mask(E,F)
  keep(E,E)
  big_sign A,P
  cmp A,0
  eq 1f
  mov A,P
  invoke(Lbigint_negate)
1:
  // Only a base of 0, 1 or -1 reaches here with a larger exponent.
  mov A,K
  imm(B,0)
2:
  plus(A,8)
  cmp A,J
  eq 3f
  ld(C,A,0)
  cmp C,0
  eq 2b
  mov R,F
  bits(R,2)
  jump 2b
3:
  mov A,K
4:
  st(B,A,0)
  plus(A,8)
  cmp A,J
  lo 4b
  imm(A,1)
  st(A,K,0)
5:
  cmp R,0
  eq 7f
  mov A,R
  mask(A,1)
  cmp A,0
  eq 6f
  mov A,K
  mov B,P
  mov C,J
  invoke(Lbigint_product)
  mov A,J
  mov J,K
  mov K,A
6:
  shrq(R,1)
  cmp R,0
  eq 7f
  mov A,P
  mov B,P
  mov C,J
  invoke(Lbigint_product)
  mov A,J
  mov J,P
  mov P,A
  jump 5b
7:
  mov J,K
  take(E,F)
  jump Lbigint_signed

// Shift P into J by whole words and then by the bits left in D.
Lbigint_shift:
  big_sign A,K
  cmp A,0
  eq 1f
  mov A,K
  invoke(Lbigint_negate)
  xorq(R,1)
1:
  ld(D,S,BIG_N)
  mov F,D
  shlq(F,2)
  ld(C,K,0)
  ld(E,K,8)
  shlq(E,32)
  bits(C,E)
  mov A,K
  plus(A,16)
2:
  cmp A,J
  hs 3f
  ld(E,A,0)
  plus(A,8)
  cmp E,0
  eq 2b
  mov C,F
3:
  cmp C,F
  ls 3f
  mov C,F
3:
  mov E,C
  shrq(E,5)
  shlq(E,3)
  plus(D,J)
  mov G,J
  mov H,P
  mask(C,31)
  cmp R,RightShift
  eq 6f
  minus(H,E)
  mov E,D
  mov D,C
4:
  imm(A,0)
  cmp H,P
  lo 5f
  ld(A,H,0)
5:
  shlq(A,32)
  imm(F,0)
  minus(H,8)
  cmp H,P
  lo 5f
  ld(F,H,0)
5:
  plus(H,16)
  bits(A,F)
  shl_d A
  shrq(A,32)
  st(A,G,0)
  plus(G,8)
  cmp G,E
  lo 4b
  jump Lbigint_finish
6:
  plus(H,E)
  big_sign T,P
  mov E,D
  mov D,C
7:
  mov A,T
  cmp H,K
  hs 8f
  ld(A,H,0)
8:
  plus(H,8)
  mov F,T
  cmp H,K
  hs 8f
  ld(F,H,0)
8:
  shlq(F,32)
  bits(A,F)
  shr_d A
  low32 A
  st(A,G,0)
  plus(G,8)
  cmp G,E
  lo 7b
  jump Lbigint_finish

// Divide the magnitudes in P by K. Leave the quotient in J and the
// remainder in P.
Lbigint_divide:
  big_sign E,P
  big_sign F,K
  cmp R,37
  eq 1f
  xorq(E,F)
1:
  keep(E,R)
  big_sign A,P
  cmp A,0
  eq 2f
  mov A,P
  invoke(Lbigint_negate)
2:
  big_sign A,K
  cmp A,0
  eq 3f
  mov A,K
  invoke(Lbigint_negate)
3:
  mov A,K
  invoke(Lbigint_len)
  mov B,K
  invoke(Llimbs_pack)
  mov R,C
  minus(R,K)
  jz(R,Lthrow_bigint_zero)
  mov A,P
  invoke(Lbigint_len)
  mov B,P
  invoke(Llimbs_pack)
  minus(B,P)
  mov E,R
  // The end of the quotient goes to the stack.
  mov C,J
  cmp B,E
  lo 5f
  plus(C,B)
  minus(C,E)
  plus(C,8)
  cmp B,8
  ne 4f
  ld(A,P,0)
  ld(G,K,0)
#ifdef __aarch64__
  udiv D,A,G
  msub F,D,G,A
  mov A,D
#else
  mov F,C
  xor edx,edx
  div G
  xchg F,C
#endif
  st(A,J,0)
  st(F,P,0)
  jump 5f
4:
  keep(C,E)
  ld(T,S,BIG_N)
  mov A,T
  shlq(T,1)
  plus(T,A)
  plus(T,P)
  invoke(Llimbs_divide)
  take(C,B)
5:
  take(E,R)
  mov A,J
  cmp R,37
  ne 6f
  // The remainder has the size of the divisor or of a smaller dividend.
  mov J,P
  mov A,P
  plus(B,P)
  mov C,B
6:
  keep(E,E)
  invoke(Llimbs_unpack)
  take(E,D)
  jump Lbigint_signed

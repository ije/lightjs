// Round a number times a power of ten to an integer, with ties up, and write
// its digits. The number is M * 2^E in the frame of a format method.
#define FORMAT_VALUE 0
#define FORMAT_KIND 8
#define FORMAT_DIGITS 16 // of the fraction, or all for toPrecision
#define FORMAT_SIGN 24
#define FORMAT_M 32
#define FORMAT_E 40
#define FORMAT_POWER 48 // of ten
#define FORMAT_TEXT 56 // up to 121 digits
#define FORMAT_TEXT_END 184
#define FORMAT_RADIX FORMAT_TEXT_END
// The largest number has 16 limbs, and 5^424 for the smallest has 15 besides M.
#define FORMAT_LIMBS 24*8
#define FORMAT_X (FORMAT_RADIX+40)
#define FORMAT_Y (FORMAT_X+FORMAT_LIMBS)
#define FORMAT_Q (FORMAT_Y+FORMAT_LIMBS)
#define FORMAT_FRAME (FORMAT_Q+FORMAT_LIMBS)
// Largest power in Ldecimal_powers
#define POWER_MAX 324

// Write the digits of M * 2^E * 10^POWER.
// In: R = frame, FORMAT_M not 0
// Out: B = text, which ends at FORMAT_TEXT_END, C = number of digits
// Clobbers: A, D-H, T
// Preserves: P, K, J, S, R
Ldecimal_digits:
  entry
  invoke(Ldecimal_scale)
  jnz(D,1f)
  invoke(Ldecimal_cached)
  jnz(D,1f)
  invoke(Ldecimal_exact)
  jump 2f
1:
  mov B,R
  plus(B,FORMAT_TEXT_END)
  invoke(Lwrite_pairs)
2:
  mov C,R
  plus(C,FORMAT_TEXT_END)
  minus(C,B)
  leave

// Multiply or divide in 128 bits if that is exact.
// In: R = frame
// Out: A = rounded product, D = 0 if it is out of range
// Clobbers: B, C, E, F
Ldecimal_scale:
  imm(D,0)
  ld(E,R,FORMAT_POWER)
  addr(B,Ldecimal_tens)
  cmp E,0
  negv 3f
  cmp E,19
  hi 9f
  shlq(E,3)
  plus(B,E)
  // Shift right by D + 1. Keep one more bit to round.
  ld(E,R,FORMAT_E)
  imm(D,-1)
  minus(D,E)
  cmp D,126
  hi 8f
  ld(B,B,0)
  ld(A,R,FORMAT_M)
  wide_mul B
  cmp D,64
  hs 1f
  shr_d A
  mov F,C
  shr_d F
  jnz(F,8f)
  shlq(C,1)
  xorq(D,63)
  shl_d C
  bits(A,C)
  jump 2f
1:
  minus(D,64)
  mov A,C
  shr_d A
2:
  cmp A,0
  negv 8f
  plus(A,1)
  shrq(A,1)
  imm(D,1)
9:
  ret
3:
  // A large number is an integer after its fraction is dropped.
  ld(D,R,FORMAT_E)
  cmp D,11
  gev 8f
  ld(A,R,FORMAT_M)
  cmp D,0
  negv 4f
  shl_d A
  jump 5f
4:
  mov C,D
  imm(D,0)
  minus(D,C)
  shr_d A
5:
  shlq(E,3)
  minus(B,E)
  ld(B,B,0)
  mov C,B
  shrq(C,1)
  plus(A,C)
#ifdef __aarch64__
  udiv A,A,B
#else
  xor edx,edx
  div B
#endif
  imm(D,1)
  ret
8:
  imm(D,0)
  ret
.p2align 3
Ldecimal_tens:
  .quad 1,10,100,1000,10000,100000,1000000,10000000,100000000,1000000000
  .quad 10000000000,100000000000,1000000000000,10000000000000
  .quad 100000000000000,1000000000000000,10000000000000000
  .quad 100000000000000000,1000000000000000000,10000000000000000000
.p2align 2

// Multiply by the cached power of ten.
// In: R = frame
// Out: A = rounded product, D = 0 if it is out of range or can be a tie
// Clobbers: B, C, E, F, G, T
Ldecimal_cached:
  ld(E,R,FORMAT_POWER)
  imm(A,POWER_MAX)
  minus(A,E)
  cmp A,0
  negv 9f
  shlq(A,4)
  addr(B,Ldecimal_powers)
  plus(B,A)
  ld(G,R,FORMAT_M)
#ifdef __aarch64__
  clz D,G
#else
  bsr D,G
  xor D,63
#endif
  shl_d G
  ld(A,B,0)
  wide_mul G
  mov F,C
  ld(A,B,8)
  wide_mul G
  wide_add C,A,F
  // C:A * 2^(floor(POWER * log2(10)) + 1 - D + E) is the product. The rounded
  // table and the dropped limb change A by one at most. Shift right by E.
  mov B,E
  calendar_mul B,1741647
  sarq(B,19)
  minus(D,1)
  minus(D,B)
  ld(E,R,FORMAT_E)
  minus(D,E)
  mov E,D
  cmp E,2
  negv 9f
  cmp E,64
  hi 8f
  // This includes the half that rounds up.
  plus(A,2)
  cmp A,3
  ls 9f
  mov D,E
  minus(D,1)
  mov A,C
  shr_d A
  plus(A,1)
  shrq(A,1)
  imm(D,1)
  ret
8:
  imm(A,0)
  imm(D,1)
  ret
9:
  imm(D,0)
  ret

// Compute twice the product as an integer, then halve it.
// In: R = frame
// Out: B = text
// Clobbers: A, C-H, T
// Preserves: P, K, J, S, R
Ldecimal_exact:
  entry
  keep(P,K)
  keep(J,R)
  mov B,R
  plus(B,FORMAT_X)
  mov E,B
  plus(E,8)
  ld(A,R,FORMAT_M)
  st(A,B,0)
  ld(G,R,FORMAT_POWER)
  // J is the power of two that remains besides five.
  ld(J,R,FORMAT_E)
  plus(J,G)
  plus(J,1)
  cmp G,0
  negv 2f
  imm(D,5)
  invoke(Ldecimal_power)
  cmp J,0
  negv 1f
  imm(D,2)
  mov G,J
  invoke(Ldecimal_power)
  jump 4f
1:
  // Shift right by -J.
  imm(D,0)
  minus(D,J)
  imm(A,0)
  st(A,E,0)
  mov A,D
  shrq(A,6)
  shlq(A,3)
  plus(A,B)
  cmp A,E
  hs 5f
  mov B,A
  minus(E,A)
  mov K,E
  mask(D,63)
  invoke(Llimbs_shr)
  mov E,K
  plus(E,B)
  jump 4f
2:
  // Divide by five, with the power of two on the side that needs it.
  cmp J,0
  negv 3f
  imm(D,2)
  mov G,J
  invoke(Ldecimal_power)
  imm(J,0)
3:
  mov P,E
  mov B,R
  plus(B,FORMAT_Y)
  mov E,B
  plus(E,8)
  imm(A,1)
  st(A,B,0)
  ld(A,R,FORMAT_POWER)
  imm(G,0)
  minus(G,A)
  imm(D,5)
  invoke(Ldecimal_power)
  imm(D,2)
  imm(G,0)
  minus(G,J)
  invoke(Ldecimal_power)
  mov K,B
  minus(E,B)
  mov B,P
  mov P,R
  plus(P,FORMAT_X)
  minus(B,P)
  mov J,R
  plus(J,FORMAT_Q)
  mov R,B
  minus(R,E)
  plus(R,8)
  invoke(Llimbs_divide)
  mov B,J
  mov E,J
  plus(E,R)
4:
  // Add one and halve the limbs from B to E.
  imm(C,0)
  st(C,E,0)
  st(C,E,8)
  mov A,B
41:
  ld(C,A,0)
  plus(C,1)
  st(C,A,0)
  plus(A,8)
  jz(C,41b)
  // A carry can pass the end. Take one more limb and trim the zeros.
  plus(E,8)
  mov K,E
  minus(E,B)
  mov A,B
  imm(D,1)
  invoke(Llimbs_shr)
42:
  mov A,K
  minus(A,B)
  cmp A,8
  eq 6f
  ld(A,K,-8)
  jnz(A,6f)
  minus(K,8)
  jump 42b
5:
  // The product is below a half.
  imm(A,0)
  st(A,B,0)
  mov K,B
  plus(K,8)
6:
  ld(J,SP,8)
  mov P,J
  plus(P,FORMAT_TEXT_END)
  plus(J,FORMAT_RADIX)
  mov R,B
  imm(F,10)
  st(F,J,RADIX_BASE)
  invoke(Lradix_number)
  mov B,P
  take(J,A)
  take(P,K)
  leave

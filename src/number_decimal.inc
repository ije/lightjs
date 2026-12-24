// Read decimal text into the nearest double, with ties to even.
#define DECIMAL_TAIL 0     // nonzero digits after the first 19
#define DECIMAL_EXPONENT 8 // written after e
#define DECIMAL_HALF 16    // power of two of the halfway point
#define DECIMAL_BASE 24    // bits of the double without its significand
#define DECIMAL_LOW 32     // significand below the halfway point
#define DECIMAL_END 40
#define DECIMAL_SIGN 48
#define DECIMAL_X 64
#define DECIMAL_Y (DECIMAL_X+384)
#define DECIMAL_FRAME (DECIMAL_Y+384)
// A halfway point has at most 767 digits. After these, a digit can only
// break a tie.
#define DECIMAL_DIGITS 800

// In: A = text: a sign, digits with a point and an exponent, all optional
// Out: A = double, B = end of the number, or the text without digits
// Clobbers: C-H, T. Preserves: P, K, J, S, R
Lread_decimal:
  entry
  keep(P,K)
  keep(J,J)
  minus(SP,DECIMAL_FRAME)
  mov R,A
  mov P,A
  imm(J,0)
  byte(a,P,0)
  cmp A,43
  eq 1f
  cmp A,45
  ne 2f
  imm(J,0x8000000000000000)
1:
  plus(P,1)
2:
  mov K,P
  // G holds T digits, scaled by 10^E. F is 1 after the point and D
  // collects the digits that do not fit.
  imm(G,0)
  imm(T,0)
  imm(E,0)
  imm(F,0)
  imm(D,0)
  imm(C,10)
3:
  byte(a,P,0)
  minus(A,48)
  cmp A,9
  hi 5f
  plus(P,1)
  cmp T,19
  hs 4f
  minus(E,F)
  product G,C
  plus(G,A)
  jz(G,3b)
  plus(T,1)
  jump 3b
4:
  bits(D,A)
  xorq(F,1)
  plus(E,F)
  xorq(F,1)
  jump 3b
5:
  jnz(F,6f)
  cmp A,-2
  ne 6f
  imm(F,1)
  plus(P,1)
  jump 3b
6:
  st(D,SP,DECIMAL_TAIL)
  mov A,P
  minus(A,K)
  cmp A,F
  ne 1f
  mov P,R
  imm(A,0)
  jump Lread_decimal_end
1:
  // An exponent needs a digit. Stop counting far beyond any text length.
  imm(H,0)
  byte(a,P,0)
  bits(A,32)
  cmp A,101
  ne 5f
  mov B,P
  byte(f,B,1)
  cmp F,43
  eq 1f
  cmp F,45
  ne 2f
1:
  plus(B,1)
2:
  byte(a,B,1)
  minus(A,48)
  cmp A,9
  hi 5f
  mov D,H
  shrq(D,56)
  jnz(D,3f)
  product H,C
  plus(H,A)
3:
  plus(B,1)
  mov P,B
  plus(P,1)
  jump 2b
5:
  jz(H,1f)
  cmp F,45
  ne 1f
  imm(A,0)
  minus(A,H)
  mov H,A
1:
  st(H,SP,DECIMAL_EXPONENT)
  plus(E,H)
  mov A,G
  jz(A,Lread_decimal_end)
  // Up to 53 bits and a small power of ten are exact and round once.
  ld(D,SP,DECIMAL_TAIL)
  mov B,G
  shrq(B,53)
  bits(D,B)
  jnz(D,2f)
  mov D,E
  plus(D,18)
  cmp D,36
  hi 2f
  mov D,E
  cmp E,0
  negv 11f
  jump 12f
11:
  imm(D,0)
  minus(D,E)
12:
  shlq(D,3)
  addr(B,Ldecimal_tens)
  plus(B,D)
  ld(B,B,0)
#ifdef __aarch64__
  scvtf d0,G
  scvtf d1,B
  tbnz E,63,13f
  fmul d0,d0,d1
  b 14f
13:
  fdiv d0,d0,d1
#else
  cvtsi2sd xmm0,G
  cvtsi2sd xmm1,B
  test E,E
  js 13f
  mulsd xmm0,xmm1
  jmp 14f
13:
  divsd xmm0,xmm1
#endif
14:
  fpout(A)
  jump Lread_decimal_end
2:
  imm(A,Inf)
  cmp E,308
  negv 3f
  ne Lread_decimal_end
3:
  imm(A,0)
  mov D,E
  plus(D,342)
  cmp D,0
  negv Lread_decimal_end
  // T:G * 2^(B + 1 - D) is the number. The rounded table adds less than
  // one to G, and the dropped limb is less than one.
#ifdef __aarch64__
  clz D,G
#else
  bsr D,G
  xor D,63
#endif
  shl_d G
  addr(B,Ldecimal_powers)
  imm(A,324)
  minus(A,E)
  shlq(A,4)
  plus(B,A)
  ld(A,B,0)
  wide_mul G
  mov F,C
  ld(A,B,8)
  wide_mul G
  // B is floor(E * log2(10)).
  mov B,E
  calendar_mul B,1741647
#ifdef __aarch64__
  asr B,B,19
#else
  sar B,19
#endif
  wide_add C,A,F
  mov T,C
  mov G,A
  // F is the biased exponent and E the number of bits to drop from T.
  mov F,B
  minus(F,D)
  mov E,T
  shrq(E,63)
  plus(F,E)
  plus(F,1023+63)
  plus(E,10)
  imm(A,Inf)
  cmp F,2046
  negv 2f
  ne Lread_decimal_end
2:
  minus(F,1)
  cmp F,0
  negv 3f
  jump 4f
3:
  // A subnormal keeps fewer bits.
  minus(E,F)
  imm(F,0)
4:
  imm(A,0)
  cmp E,64
  hi Lread_decimal_end
  shlq(F,52)
  st(F,SP,DECIMAL_BASE)
  minus(B,D)
  plus(B,E)
  st(B,SP,DECIMAL_HALF)
  // The digits after the first 19 add at most H to T.
  imm(H,1)
  shl_d H
  plus(H,1)
  imm(A,0)
  st(A,SP,DECIMAL_LOW)
  cmp E,64
  eq Lread_decimal_slow
  // C is the significand and the bit that rounds it, B:G the bits below.
  mov D,E
  minus(D,1)
  mov C,T
  shr_d C
  mov B,C
  shl_d B
  xorq(B,T)
  mov A,C
  shrq(A,1)
  st(A,SP,DECIMAL_LOW)
  mov A,C
  plus(A,1)
  shrq(A,1)
  plus(A,F)
  mask(C,1)
  bits(G,B)
  jnz(G,5f)
  jnz(C,Lread_decimal_slow)
5:
  ld(G,SP,DECIMAL_TAIL)
  jz(G,Lread_decimal_end)
  jnz(C,Lread_decimal_end)
  plus(B,H)
  shr_d B
  jnz(B,Lread_decimal_slow)
Lread_decimal_end:
  mov B,P
  bits(A,J)
  plus(SP,DECIMAL_FRAME)
  take(J,C)
  take(P,K)
  leave

// Compare all digits with the halfway point (2 * low + 1) * 2^half.
Lread_decimal_slow:
  st(P,SP,DECIMAL_END)
  st(J,SP,DECIMAL_SIGN)
  mov P,K
  imm(K,DECIMAL_DIGITS)
  ld(R,SP,DECIMAL_EXPONENT)
  mov J,SP
  plus(J,DECIMAL_X)
  mov E,J
  imm(B,0)
  imm(D,0)
1:
  // Read 19 digits into T. K digits are left and R is the exponent.
  imm(T,0)
  imm(F,1)
  imm(G,19)
2:
  byte(a,P,0)
  plus(P,1)
  minus(A,48)
  cmp A,9
  hi 5f
  jz(K,4f)
  minus(R,B)
  imm(C,10)
  product T,C
  plus(T,A)
  product F,C
  // Leading zeros are free.
  cmp E,J
  ne 3f
  jz(T,2b)
3:
  minus(K,1)
  minus(G,1)
  jnz(G,2b)
  mov H,J
  invoke(Llimbs_mad)
  jump 1b
4:
  bits(D,A)
  jnz(B,2b)
  plus(R,1)
  jump 2b
5:
  jnz(B,6f)
  cmp A,-2
  ne 6f
  imm(B,1)
  jump 2b
6:
  st(D,SP,DECIMAL_TAIL)
  mov H,J
  invoke(Llimbs_mad)
  // Multiply both sides until they are integers with the same scale.
  mov K,SP
  plus(K,DECIMAL_Y)
  ld(A,SP,DECIMAL_LOW)
  shlq(A,1)
  plus(A,1)
  st(A,K,0)
  mov P,K
  plus(P,8)
  imm(D,5)
  mov G,R
  ld(B,SP,DECIMAL_HALF)
  minus(B,R)
  mov R,B
7:
  // Scale X by D^G, or Y by D^-G.
  cmp G,0
  negv 8f
  mov B,J
  invoke(Ldecimal_power)
  jump 9f
8:
  imm(A,0)
  minus(A,G)
  mov G,A
  mov B,K
  keep(E,E)
  mov E,P
  invoke(Ldecimal_power)
  mov P,E
  take(E,A)
9:
  cmp D,2
  eq 1f
  imm(D,2)
  imm(G,0)
  minus(G,R)
  jump 7b
1:
  // Compare the sizes, then the limbs from the top.
  mov A,E
  minus(A,J)
  mov B,P
  minus(B,K)
  cmp A,B
  ne 3f
2:
  minus(E,8)
  minus(P,8)
  ld(A,E,0)
  ld(B,P,0)
  cmp A,B
  ne 3f
  cmp E,J
  ne 2b
  // A later digit or an odd significand rounds a tie up.
  ld(A,SP,DECIMAL_LOW)
  mask(A,1)
  ld(B,SP,DECIMAL_TAIL)
  bits(A,B)
  imm(B,0)
  cmp A,B
3:
  ld(A,SP,DECIMAL_BASE)
  ld(B,SP,DECIMAL_LOW)
  ls 4f
  plus(B,1)
4:
  plus(A,B)
  ld(P,SP,DECIMAL_END)
  ld(J,SP,DECIMAL_SIGN)
  jump Lread_decimal_end

// Multiply the limbs from B to E by D^G. D is 2 or 5.
// Out: E = end
// Clobbers: A, C, F, G, H, T
Ldecimal_power:
  entry
1:
  jz(G,4f)
  // 5^27 fits in a limb.
  imm(F,1)
  imm(T,27)
2:
  product F,D
  minus(G,1)
  jz(G,3f)
  minus(T,1)
  jnz(T,2b)
3:
  imm(T,0)
  mov H,B
  invoke(Llimbs_mad)
  jump 1b
4:
  leave

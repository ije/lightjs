// The constants of a conversion.
#define RADIX_BASE 0
#define RADIX_DIGITS 8 // digits in a limb
#define RADIX_LIMB 16 // normalized power of the radix with these digits
#define RADIX_RECIPROCAL 24
#define RADIX_SHIFT 32
// A power of the radix with its limbs. Another limb follows for a shift.
#define POWER_NEXT 0 // smaller power or 0
#define POWER_BYTES 8
#define POWER_DIGITS 16
#define POWER_LIMBS 24
// The smallest power takes this many factors of a limb.
#define POWER_MIN 16
#define RADIX_SPLIT 32*8

// The sum of a limb below 2^12, its odd bit and this carries if it rounds up.
#define ROUND_EVEN 0x7ff
#define DOUBLE_BIAS 1023

// Leave with the double nearest to a BigInt, with ties to even.
// In: A = BigInt, entry frame open
// Out: A = double
// Clobbers: B-H, T
Lbigint_number:
  cell_ptr A
  ld(E,A,0)
  ld(H,A,8)
  plus(A,16)
  // C:B are the top bits, with the power of two G. T is not 0 if there are
  // more bits below them.
  imm(T,0)
  imm(G,0)
  mov C,H
  shlq(C,32)
  cmp E,24
  lo 3f
  minus(E,24)
  mov G,E
  shlq(G,2)
  plus(E,A)
1:
  cmp A,E
  hs 2f
  ld(T,A,0)
  plus(A,8)
  jz(T,1b)
2:
  mov A,E
  ld(E,A,16)
  bits(C,E)
  imm(E,16)
  jump 31f
3:
  bits(C,H)
31:
  mov B,H
  shlq(B,32)
  cmp E,8
  lo 33f
  eq 32f
  ld(B,A,8)
  shlq(B,32)
32:
  ld(A,A,0)
  bits(B,A)
  jump 34f
33:
  bits(B,H)
34:
  jz(H,5f)
  imm(E,-1)
  xorq(B,E)
  xorq(C,E)
  jnz(T,5f)
  plus(B,1)
  jnz(B,5f)
  plus(C,1)
5:
  jnz(C,6f)
  mov C,B
  imm(B,0)
  minus(G,64)
  mov A,C
  jz(A,9f)
6:
  // Drop the leading bit of C and shift the rest in.
#ifdef __aarch64__
  clz D,C
#else
  bsr D,C
  xor D,63
#endif
  minus(G,D)
  mov E,B
  shl_d E
  bits(T,E)
  shl_d C
  shrq(B,1)
  xorq(D,63)
  shr_d B
  bits(C,B)
  shlq(C,1)
  jz(T,7f)
  bits(C,1)
7:
  imm(A,Inf)
  plus(G,127+DOUBLE_BIAS)
  cmp G,2*DOUBLE_BIAS
  hi 8f
  mov B,C
  mask(B,0xfff)
  shrq(C,12)
  shlq(G,52)
  plus(G,C)
  mask(C,1)
  plus(B,C)
  plus(B,ROUND_EVEN)
  shrq(B,12)
  mov A,G
  plus(A,B)
8:
  shlq(H,63)
  bits(A,H)
9:
  leave

Lbigint_text:
  imm(F,10)
// Return the text of the BigInt in A in radix F.
Lbigint_radix:
  entry
  keep(F,F)
  keep(A,A)
  big_words C,A
  plus(C,2)
  shlq(C,1)
  invoke(Lbigint_scratch)
  mov R,A
  mov B,A
  take(A,C)
  invoke(Lbigint_load_sized)
  big_sign A,R
  keep(A,R)
  cmp A,0
  eq 1f
  mov A,R
  invoke(Lbigint_negate)
1:
  mov A,R
  invoke(Lbigint_len)
  mov B,E
  ld(E,S,BIG_N)
  mov C,E
  shlq(E,1)
  plus(E,C)
  plus(E,R)
  minus(E,1)
  imm(C,0)
  put(c,E,0)
  ld(F,SP,16)
  mov A,F
  minus(A,1)
  mask(A,F)
  cmp A,0
  ne 1f
  // A power of two radix takes digits directly from the bits.
  imm(T,0)
  mov C,F
10:
  shrq(C,1)
  cmp C,0
  eq 11f
  plus(T,1)
  jump 10b
11:
  mov H,F
  minus(H,1)
  minus(B,R)
  shlq(B,2)
  imm(G,0)
12:
  mov A,G
  shrq(A,5)
  shlq(A,3)
  plus(A,R)
  ld(C,A,8)
  shlq(C,32)
  ld(A,A,0)
  bits(A,C)
  mov D,G
  mask(D,31)
  shr_d A
  mask(A,H)
  mov C,A
  invoke(Lradix_digit)
  minus(E,1)
  put(c,E,0)
  plus(G,T)
  cmp G,B
  lo 12b
13:
  byte(c,E,0)
  cmp C,48
  ne 9f
  byte(c,E,1)
  cmp C,0
  eq 9f
  plus(E,1)
  jump 13b
1:
  keep(P,K)
  keep(J,J)
  mov P,E
  mov A,R
  mov E,B
  mov B,R
  invoke(Llimbs_pack)
  // The constants fit between the limbs and the text.
  mov K,C
  mov J,K
  plus(J,8)
  st(F,J,RADIX_BASE)
  invoke(Lradix_number)
  mov E,P
  take(J,A)
  take(P,K)
9:
  take(A,R)
  plus(SP,16)
  cmp A,0
  eq 5f
  minus(E,1)
  imm(A,45)
  put(a,E,0)
5:
  ld(A,S,HEAP)
  mov B,A
6:
  byte(c,E,0)
  put(c,B,0)
  plus(B,1)
  plus(E,1)
  cmp C,0
  ne 6b
  st(B,S,HEAP)
  invoke(Lpool_string)
  leave

// Write the digits of the limbs from R to K down from P.
// In: J = constants with the base, F = base. Scratch starts after P.
// Out: P = text
// Clobbers: A-H, T, K
Lradix_number:
  mov T,K
  minus(T,R)
  cmp T,8
  ls Lradix_limbs
  entry
  // Take the largest power of the radix in a limb.
  imm(T,0)
  imm(A,1)
1:
  mov H,A
  plus(T,1)
  wide_mul F
  jz(C,1b)
  minus(T,1)
  st(T,J,RADIX_DIGITS)
  mov G,H
#ifdef __aarch64__
  clz D,G
#else
  bsr D,G
  xor D,63
#endif
  st(D,J,RADIX_SHIFT)
  shl_d G
  st(G,J,RADIX_LIMB)
  invoke(Llimbs_reciprocal)
  st(A,J,RADIX_RECIPROCAL)
  mov A,K
  minus(A,R)
  cmp A,RADIX_SPLIT
  lo 2f
  // The powers and quotients take less than eight times the number.
  mov T,P
  plus(T,1)
  shlq(A,3)
  plus(A,T)
  mov B,S
  plus(B,SCRIPT_SIZE)
  cmp A,B
  hi 2f
  invoke(Lradix_powers)
  imm(F,0)
  invoke(Lradix_split)
  leave
2:
  invoke(Lradix_limbs)
  leave

// Square powers of the radix up to a third of the number from R to K.
// In: J = constants, T = scratch
// Out: B = largest power, T = scratch after it
// Clobbers: A-H
Lradix_powers:
  entry
  keep(P,K)
  keep(J,J)
  minus(K,R)
  ld(G,J,RADIX_LIMB)
  ld(D,J,RADIX_SHIFT)
  shr_d G
  ld(F,J,RADIX_DIGITS)
  mov P,T
  imm(A,0)
  st(A,P,POWER_NEXT)
  st(G,P,POWER_LIMBS)
  imm(D,POWER_MIN)
  product F,D
  st(F,P,POWER_DIGITS)
  mov F,G
  mov E,P
  plus(E,POWER_LIMBS+8)
1:
  minus(D,1)
  jz(D,2f)
  mov H,P
  plus(H,POWER_LIMBS)
  imm(T,0)
  invoke(Llimbs_mad)
  jump 1b
2:
  // E is the end of the power at P.
  mov R,E
  minus(R,P)
  minus(R,POWER_LIMBS)
  st(R,P,POWER_BYTES)
  mov T,E
  plus(T,8)
  mov A,R
  shlq(A,1)
  plus(A,R)
  cmp A,K
  hi 3f
  st(P,T,POWER_NEXT)
  ld(A,P,POWER_DIGITS)
  shlq(A,1)
  st(A,T,POWER_DIGITS)
  keep(K,T)
  mov K,P
  plus(K,POWER_LIMBS)
  mov J,K
  mov P,T
  plus(P,POWER_LIMBS)
  mov E,R
  mov T,P
  plus(T,R)
  plus(T,R)
  invoke(Llimbs_multiply)
  mov E,P
  plus(E,R)
  plus(E,R)
  take(K,P)
  ld(A,E,-8)
  jnz(A,2b)
  minus(E,8)
  jump 2b
3:
  mov B,P
  take(J,A)
  take(P,K)
  leave

// Divide by powers of the radix and convert each remainder on its own.
// In: R, K = limbs and their end, P = end of the text, J = constants,
//     B = largest power, F = start of the text to fill with zeros or 0,
//     T = scratch
// Out: P = text
// Clobbers: A-H, T
Lradix_split:
  entry
  keep(K,F)
  keep(B,T)
1:
  cmp K,R
  eq 5f
  ld(A,K,-8)
  jnz(A,2f)
  minus(K,8)
  jump 1b
2:
  ld(B,SP,0)
  jz(B,4f)
  // Skip powers that can be above the number.
  ld(E,B,POWER_BYTES)
  mov A,K
  minus(A,R)
  cmp A,E
  lo 23f
  ne 21f
  ld(C,K,-8)
  mov D,B
  plus(D,E)
  ld(D,D,POWER_LIMBS-8)
  cmp C,D
  ls 23f
21:
  // A quotient with known room for its digits is below the power.
  ld(F,SP,24)
  mov D,P
  minus(D,F)
  ld(C,B,POWER_DIGITS)
  cmp D,C
  hi 3f
23:
  ld(B,B,POWER_NEXT)
  st(B,SP,0)
  jump 2b
3:
  ld(T,SP,8)
  keep(P,J)
  mov P,R
  mov J,T
  mov K,B
  plus(K,POWER_LIMBS)
  mov B,A
  // The quotient ends at R.
  mov R,J
  plus(R,B)
  minus(R,E)
  plus(R,8)
  mov T,R
  plus(T,8)
  invoke(Llimbs_divide)
  mov A,K
  minus(K,POWER_LIMBS)
  ld(E,K,POWER_BYTES)
  invoke(Llimbs_shr)
  ld(B,K,POWER_NEXT)
  ld(E,K,POWER_BYTES)
  ld(C,K,POWER_DIGITS)
  mov G,J
  mov H,R
  mov R,P
  mov K,P
  plus(K,E)
  take(P,J)
  keep(G,H)
  mov F,P
  minus(F,C)
  mov T,H
  plus(T,8)
  invoke(Lradix_split)
  take(R,K)
  mov T,K
  plus(T,8)
  st(T,SP,8)
  jump 1b
4:
  invoke(Lradix_limbs)
5:
  ld(F,SP,24)
  jz(F,7f)
  imm(A,48)
6:
  cmp P,F
  ls 7f
  minus(P,1)
  put(a,P,0)
  jump 6b
7:
  take(B,T)
  take(K,F)
  leave

// Divide by the largest power of the radix in a limb and write its digits.
// In: R, K = limbs and their end, P = end of the text, J = constants
// Out: P = text
// Clobbers: A-H, T, K
Lradix_limbs:
  entry
1:
  mov T,K
  minus(T,R)
  cmp T,8
  ls 5f
  ld(D,J,RADIX_SHIFT)
  mov B,K
  imm(F,0)
  jz(D,2f)
  mov A,R
  invoke(Llimbs_shl)
  ld(F,K,0)
  mov B,K
2:
  ld(G,J,RADIX_LIMB)
3:
  minus(B,8)
  ld(T,B,0)
  ld(A,J,RADIX_RECIPROCAL)
  wide_div
  st(H,B,0)
  cmp B,R
  hi 3b
  ld(D,J,RADIX_SHIFT)
  shr_d F
  mov A,F
  ld(G,J,RADIX_DIGITS)
  ld(F,J,RADIX_BASE)
4:
  mov E,A
#ifdef __aarch64__
  udiv A,A,F
  msub C,A,F,E
#else
  xor edx,edx
  div F
#endif
  invoke(Lradix_digit)
  minus(P,1)
  put(c,P,0)
  minus(G,1)
  jnz(G,4b)
  ld(A,K,-8)
  jnz(A,1b)
  minus(K,8)
  jump 1b
5:
  // The last limb has no leading zeros.
  ld(F,J,RADIX_BASE)
  imm(A,0)
  cmp K,R
  eq 6f
  ld(A,R,0)
6:
  mov E,A
#ifdef __aarch64__
  udiv A,A,F
  msub C,A,F,E
#else
  xor edx,edx
  div F
#endif
  invoke(Lradix_digit)
  minus(P,1)
  put(c,P,0)
  jnz(A,6b)
  leave

// Scratch words for the largest double and its sign
#define BIG_DOUBLE_SIZE 288

// Turn the integer LOW with SIGN into a double, or go to OTHER if it is not
// between -2^53 and 2^53. Clobbers: SIGN, T
.macro safe_double low,sign,other
  imm(T,1<<53)
  plus(T,\low)
  shrq(T,54)
  jnz(T,\other)
  xorq(\sign,\low)
  shrq(\sign,63)
  jnz(\sign,\other)
#ifdef __aarch64__
  scvtf d0,\low
  fmov \low,d0
#else
  to_double \low
#endif
.endm

// Return the truncated BigInt and the sign of any discarded fraction in D.
// Undefined marks a failed conversion, including a non-finite Number.
Lbigint_convert:
  entry
  big_test A,B
  ne 1f
  imm(D,0)
  leave
1:
  imm(B,StrTag)
  cmp A,B
  hs Lbigint_string
  imm(B,Tag)
  cmp A,B
  lo 1f
  invoke(Lto_number)
1:
  mov R,A
  shrq(R,63)
Lbigint_magnitude:
  shlq(A,1)
  shrq(A,1)
  imm(B,Inf)
  cmp A,B
  hi Lbigint_invalid
  eq Lbigint_infinity
  mov D,A
  shrq(D,52)
  cmp D,1075
  hs 4f
#ifdef __aarch64__
  fmov d0,A
  fcvtzu A,d0
  ucvtf d1,A
  fcmp d0,d1
#else
  movq xmm0,A
  cvttsd2si A,xmm0
  cvtsi2sd xmm1,A
  ucomisd xmm0,xmm1
#endif
  imm(H,0)
  eq 3f
  imm(H,1)
  cmp R,0
  eq 3f
  imm(H,-1)
3:
  // A is below 2^53. Apply the sign.
  imm(E,0)
  jz(A,31f)
  minus(E,R)
31:
  xorq(A,E)
  minus(A,E)
  mov C,E
  invoke(Lbigint_cell)
  mov D,H
  leave
4:
  imm(C,BIG_DOUBLE_SIZE)
  st(C,S,BIG_N)
  mov B,S
  plus(B,BIG_TMP)
  plus(C,B)
  imm(E,0)
5:
  st(E,B,0)
  plus(B,8)
  cmp B,C
  lo 5b
  mov B,S
  plus(B,BIG_TMP)
  // Place the 53-bit mantissa at its exact binary exponent.
  minus(D,1075)
  mov C,D
  shrq(C,5)
  shlq(C,3)
  plus(B,C)
  mask(D,31)
  shlq(A,12)
  shrq(A,12)
  imm(C,0x10000000000000)
  bits(A,C)
  mov C,A
  low32 C
  shrq(A,32)
#ifdef __aarch64__
  lsl C,C,D
  lsl A,A,D
#else
  shl C,cl
  shl A,cl
#endif
  mov E,C
  low32 E
  st(E,B,0)
  shrq(C,32)
  bits(A,C)
  mov E,A
  low32 E
  st(E,B,8)
  shrq(A,32)
  st(A,B,16)
  imm(H,0)
  jump Lbigint_tmp_converted
Lbigint_string:
  // An object can convert to a rope.
  invoke(Lflatten)
  shlq(A,16)
  shrq(A,16)
  mov B,A
1:
  byte(c,B,0)
  cmp C,0
  eq 3f
  cmp C,32
  eq 2f
  minus(C,9)
  cmp C,4
  hi 4f
2:
  plus(B,1)
  jump 1b
3:
  imm(A,0)
  imm(R,0)
  jump Lbigint_magnitude
4:
  cmp C,185
  lo 4f
  mov A,B
  invoke(Lspace_utf8)
  cmp B,0
  mov B,A
  ne 1b
4:
  // D follows the end of the last character that is not a space.
  mov A,B
  mov E,B
5:
  byte(c,A,0)
  cmp C,0
  eq 8f
  cmp C,194
  hs 6f
  plus(A,1)
  cmp C,32
  eq 5b
  minus(C,9)
  cmp C,4
  ls 5b
  mov D,A
  jump 5b
6:
  invoke(Lspace_utf8)
  cmp B,0
  ne 5b
  plus(A,1)
  mov D,A
  jump 5b
8:
  mov A,D
  mov B,E
  imm(R,0)
  imm(C,10)
  byte(d,B,0)
  cmp D,45
  ne 1f
  imm(R,1)
  jump 2f
1:
  cmp D,43
  eq 2f
  cmp D,48
  ne 3f
  byte(d,B,1)
  bits(D,32)
  imm(C,16)
  cmp D,120
  eq 1f
  imm(C,2)
  cmp D,98
  eq 1f
  imm(C,8)
  cmp D,111
  eq 1f
  imm(C,10)
  jump 3f
1:
  plus(B,1)
2:
  plus(B,1)
3:
  cmp B,A
  hs Lbigint_invalid
  keep(P,R)
  mov P,A
  invoke(Lbigint_digits)
  take(P,R)
  cmp A,0
  eq Lbigint_invalid
  imm(H,0)
  jump Lbigint_converted
Lbigint_tmp_converted:
  mov A,S
  plus(A,BIG_TMP)
Lbigint_converted:
  keep(A,A)
  cmp R,0
  eq 1f
  invoke(Lbigint_negate)
1:
  take(A,B)
  invoke(Lbigint_pack_sized)
  mov D,H
  leave
Lbigint_invalid:
  imm(D,0)
  jump 1f
Lbigint_infinity:
  imm(D,1)
  cmp R,0
  eq 1f
  imm(D,-1)
1:
  imm(A,Tag)
  leave

// A BigInt and a number. A BigInt that is a safe integer compares as a double.
// In: A = right operand, B = left operand, R = operator, entry frame open
// Out: leaves with A = result
// Clobbers: B-H, T, x16, x17
Lbigint_number_pair:
  cmp R,60
  eq 1f
  cmp R,62
  eq 1f
  cmp R,Equal
  lo Lthrow_mixed_bigint
  cmp R,StrictEq
  eq Lcompare_unequal
  cmp R,StrictNe
  eq Lcompare_unequal
  cmp R,MoreEq
  hi Lthrow_mixed_bigint
1:
  big_test A,D
  eq 2f
  big_short C,D,B,Lbigint_mixed
  safe_double C,D,Lbigint_mixed
  mov B,C
  jump Lbinary_compare
2:
  big_short C,D,A,Lbigint_mixed
  safe_double C,D,Lbigint_mixed
  mov A,C
  jump Lbinary_compare

// Normalize mixed comparisons so B is always the BigInt.
Lbigint_mixed:
  cmp R,Equal
  eq 1f
  cmp R,Unequal
  eq 1f
  cmp R,60
  eq 1f
  cmp R,62
  eq 1f
  cmp R,LessEq
  eq 1f
  cmp R,MoreEq
  ne Lthrow_mixed_bigint
1:
  big_test B,D
  eq 3f
  mov C,A
  mov A,B
  mov B,C
  cmp R,LessEq
  lo 2f
  xorq(R,LessEq ^ MoreEq)
  jump 3f
2:
  cmp R,Equal
  hs 3f
  xorq(R,2)
3:
  imm(C,Tag)
  cmp A,C
  lo 5f
  plus(C,1)
  cmp A,C
  hi 4f
  cmp R,Equal
  eq Lcompare_unequal
  cmp R,Unequal
  eq Lcompare_unequal
  jump 5f
4:
  imm(C,StrTag)
  cmp A,C
  hs 5f
  tagged C,3
  cmp A,C
  hi Lcompare_unequal
5:
  keep(B,B)
  invoke(Lbigint_convert)
  take(B,C)
  imm(C,Tag)
  cmp A,C
  ne Lbigint_order
  cmp D,0
  eq Lcompare_unequal
  negv Lcompare_greater
  jump Lcompare_less
// Compare the cells. Equal integers compare by the discarded fraction in D.
Lbigint_order:
  cell_ptr A
  cell_ptr B
  ld(G,B,8)
  ld(H,A,8)
  cmp G,H
  ne 3f
  ld(C,B,0)
  ld(T,A,0)
  cmp G,0
  eq 1f
  mov E,C
  mov C,T
  mov T,E
1:
  cmp C,T
  ne 4f
  plus(C,16)
1:
  cmp C,16
  eq 2f
  minus(C,8)
  mov E,B
  plus(E,C)
  ld(E,E,0)
  mov F,A
  plus(F,C)
  ld(F,F,0)
  cmp E,F
  eq 1b
  lo Lcompare_less
  jump Lcompare_greater
2:
  cmp D,0
  eq Lequal_rel
  negv Lcompare_greater
  jump Lcompare_less
3:
  cmp G,0
  ne Lcompare_less
  jump Lcompare_greater
4:
  lo Lcompare_less
  jump Lcompare_greater

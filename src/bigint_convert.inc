Lbigint_text:
  imm(F,10)
// Divide by the largest power of the radix in 32 bits, then write its digits.
Lbigint_radix:
  entry
  keep(F,F)
  keep(A,A)
  big_words C,A
  plus(C,2)
  shlq(C,1)
  invoke(Lbigint_size)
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
  mov P,E
  mov A,R
  mov E,B
  mov B,R
  invoke(Llimbs_pack)
  mov K,C
  mov T,K
  minus(T,R)
  cmp T,8
  ls 6f
  // Divide by the largest power of the radix in a limb.
  imm(T,0)
  imm(A,1)
2:
  mov H,A
  plus(T,1)
  wide_mul F
  jz(C,2b)
  minus(T,1)
  mov G,H
#ifdef __aarch64__
  clz D,G
#else
  bsr D,G
  xor D,63
#endif
  shl_d G
  keep(T,D)
  invoke(Llimbs_reciprocal)
  keep(A,G)
3:
  ld(D,SP,24)
  mov B,K
  imm(F,0)
  jz(D,4f)
  mov A,R
  invoke(Llimbs_shl)
  ld(F,K,0)
  mov B,K
4:
  ld(G,SP,8)
40:
  minus(B,8)
  ld(T,B,0)
  ld(A,SP,0)
  wide_div
  st(H,B,0)
  cmp B,R
  hi 40b
  ld(D,SP,24)
  shr_d F
  mov A,F
  ld(G,SP,16)
  ld(F,SP,64)
5:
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
  jnz(G,5b)
  ld(A,K,-8)
  jnz(A,3b)
  minus(K,8)
  mov T,K
  minus(T,R)
  cmp T,8
  hi 3b
  plus(SP,32)
6:
  // The last limb has no leading zeros.
  imm(A,0)
  cmp K,R
  eq 7f
  ld(A,R,0)
7:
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
  jnz(A,7b)
  mov E,P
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
  imm(C,288)
  cmp D,1075
  hs 2f
  imm(C,32)
2:
  st(C,S,BIG_N)
  mov B,S
  plus(B,BIG_TMP)
  plus(C,B)
  imm(E,0)
2:
  st(E,B,0)
  plus(B,8)
  cmp B,C
  lo 2b
  mov B,S
  plus(B,BIG_TMP)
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
  mov C,A
  low32 C
  st(C,B,0)
  shrq(A,32)
  st(A,B,8)
  jump Lbigint_tmp_converted
4:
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
  ne Lthrow_type_error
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

// Numeric operators and the results of comparisons.

Lbinary_coerce:
  imm(C,Tag)
  cmp B,C
  lo 1f
  keep(A,A)
  mov A,B
  invoke(Lto_number)
  mov B,A
  take(A,C)
1:
  imm(C,Tag)
  cmp A,C
  lo 2f
  keep(B,B)
  invoke(Lto_number)
  take(B,C)
2:
  cmp R,38
  eq Lbinary_bitwise
  cmp R,Imul
  eq Lbinary_bitwise
  cmp R,94
  eq Lbinary_bitwise
  cmp R,124
  eq Lbinary_bitwise
  cmp R,LeftShift
  lo 3f
  cmp R,UnsignedShift
  ls Lbinary_bitwise
3:
  cmp R,Power
  eq Lbinary_power
  cmp R,Pow
  eq Lbinary_power
  cmp R,Min
  eq Lbinary_minmax
  cmp R,Max
  eq Lbinary_minmax
#ifdef __aarch64__
  fmov d0,B
  fmov d1,A
#else
  movq xmm0,B
  movq xmm1,A
#endif
  cmp R,Atan2
  ne 3f
  system(atan2)
  jump Lfloat_result
3:
  cmp R,Hypot
  ne 3f
  system(hypot)
  jump Lfloat_result
3:
  cmp R,37
  ne 4f
Lremainder_float:
  system(fmod)
  jump Lfloat_result
4:
  cmp R,43
  ne 5f
#ifdef __aarch64__
  fadd d0,d0,d1
#else
  addsd xmm0,xmm1
#endif
  jump Lfloat_result
5:
  cmp R,45
  ne 6f
#ifdef __aarch64__
  fsub d0,d0,d1
#else
  subsd xmm0,xmm1
#endif
  jump Lfloat_result
6:
  cmp R,42
  ne 7f
#ifdef __aarch64__
  fmul d0,d0,d1
#else
  mulsd xmm0,xmm1
#endif
  jump Lfloat_result
7:
  cmp R,47
  ne Lbinary_compare
#ifdef __aarch64__
  fdiv d0,d0,d1
#else
  divsd xmm0,xmm1
#endif
  jump Lfloat_result

// Raise d0 to the power d1 (xmm0 and xmm1). C libraries round some large
// powers of ten differently from the literals, so read those as text.
// In: d0 = base, d1 = exponent
// Out: d0 = power
// Clobbers: A, B, C, D, E, F, G, H, T and the caller-saved registers of C
// Preserves: P, K, J, S, R
#define EXACT_TENS 22       // these powers have no rounding error
#define TENS_LIMIT 330
Lmath_power:
  entry
  fpout(A)
  imm(B,0x4024000000000000)
  cmp A,B
  ne 9f
#ifdef __aarch64__
  fcvtzs A,d1
  scvtf d2,A
  fcmp d2,d1
  ne 9f
#else
  cvttsd2si A,xmm1
  cvtsi2sd xmm2,A
  ucomisd xmm2,xmm1
  jne 9f
  jp 9f
#endif
  imm(D,43)
  mov C,A
  cmp C,0
  negv 1f
  jump 2f
1:
  imm(D,45)
  imm(C,0)
  minus(C,A)
2:
  cmp C,EXACT_TENS
  ls 9f
  cmp C,TENS_LIMIT
  hs 9f
  minus(SP,16)
  imm(E,49)
  put(e,SP,0)
  imm(E,101)
  put(e,SP,1)
  put(d,SP,2)
  .macro power_digit unit,at
    imm(E,48)
3:
    cmp C,\unit
    lo 4f
    minus(C,\unit)
    plus(E,1)
    jump 3b
4:
    put(e,SP,\at)
  .endm
  power_digit 100,3
  power_digit 10,4
  power_digit 1,5
  put(c,SP,6)
  mov A,SP
  invoke(Lread_decimal)
  plus(SP,16)
  argfp(A)
  leave
9:
  system(pow)
  leave

Lbinary_power:
  mov C,A
  shlq(C,1)
  cmp C,0
  ne 1f
  imm(A,One)
  leave
1:
  imm(D,0xffe0000000000000)
  cmp C,D
  lo 2f
  hi Lreturn_nan
  mov C,B
  shlq(C,1)
  imm(D,0x7fe0000000000000)
  cmp C,D
  eq Lreturn_nan
2:
#ifdef __aarch64__
  fmov d0,B
  fmov d1,A
#else
  movq xmm0,B
  movq xmm1,A
#endif
  invoke(Lmath_power)
  jump Lfloat_result
Lreturn_nan:
  imm(A,NaNValue)
  leave

Lbinary_minmax:
  mov C,A
  shlq(C,1)
  mov D,B
  shlq(D,1)
  imm(E,0xffe0000000000000)
  cmp C,E
  hi Lreturn_nan
  cmp D,E
  hi Lreturn_nan
  bits(C,D)
  cmp C,0
  ne Lbinary_compare
  cmp R,Min
  ne 1f
  bits(A,B)
  leave
1:
  mask(A,B)
  leave

Lbinary_compare:
#ifdef __aarch64__
  fmov d0,B
  fmov d1,A
  fcmp d0,d1
  b.vs Lcompare_unordered
#else
  movq xmm0,B
  movq xmm1,A
  ucomisd xmm0,xmm1
  jp Lcompare_unordered
#endif
  lo Lcompare_less
  hi Lcompare_greater
  cmp R,Same
  lo Lequal_rel
  cmp R,Is
  hi Lequal_rel
  cmp A,B
  ne Lcompare_unequal
Lequal_rel:
  cmp R,60
  eq Lreturn_false
  cmp R,62
  eq Lreturn_false
  cmp R,LessEq
  eq Lreturn_true
  cmp R,MoreEq
  eq Lreturn_true
  cmp R,Min
  hs Lunary_done
  jump Lcompare_equal
Lcompare_less:
  cmp R,Min
  eq Lreturn_left
  cmp R,Max
  eq Lunary_done
  cmp R,60
  eq Lreturn_true
  cmp R,LessEq
  eq Lreturn_true
  jump Lcompare_unequal
Lcompare_greater:
  cmp R,Max
  eq Lreturn_left
  cmp R,Min
  eq Lunary_done
  cmp R,62
  eq Lreturn_true
  cmp R,MoreEq
  eq Lreturn_true
  jump Lcompare_unequal
Lreturn_left:
  mov A,B
  leave

Lcompare_unordered:
  cmp R,Same
  lo Lcompare_unequal
  cmp R,Is
  hi Lcompare_unequal
  shlq(A,1)
  shlq(B,1)
  imm(C,0xffe0000000000000)
  cmp A,C
  ls Lcompare_unequal
  cmp B,C
  ls Lcompare_unequal
Lcompare_equal:
  cmp R,Same
  eq Lreturn_undefined
  cmp R,NotSame
  eq Ltrap
  cmp R,Unequal
  eq Lreturn_false
  cmp R,StrictNe
  eq Lreturn_false
  jump Lreturn_true
Lcompare_unequal:
  cmp R,Same
  eq Ltrap
  cmp R,NotSame
  eq Lreturn_undefined
  cmp R,Unequal
  eq Lreturn_true
  cmp R,StrictNe
  eq Lreturn_true
  jump Lreturn_false

// Positive integer operands need neither coercion nor floating remainder.
Lremainder:
  imm(D,Tag)
  cmp A,D
  hs Lcoerce_remainder
  cmp B,D
  hs Lcoerce_remainder
#ifdef __aarch64__
  fmov d0,B
  fmov d1,A
  tbnz B,63,Lremainder_float
  fcvtzu w2,d0
  fcvtzu w3,d1
  cbz w3,Lremainder_float
  ucvtf d2,w2
  ucvtf d3,w3
  fcmp d0,d2
  ne Lremainder_float
  fcmp d1,d3
  ne Lremainder_float
  udiv w4,w2,w3
  msub w2,w4,w3,w2
  ucvtf d0,w2
#else
  movq xmm0,B
  movq xmm1,A
  test B,B
  js Lremainder_float
  cvttsd2si eax,xmm0
  cvttsd2si ecx,xmm1
  test ecx,ecx
  jle Lremainder_float
  cvtsi2sd xmm2,eax
  cvtsi2sd xmm3,ecx
  ucomisd xmm0,xmm2
  jp Lremainder_float
  jne Lremainder_float
  ucomisd xmm1,xmm3
  jne Lremainder_float
  xor edx,edx
  div ecx
  cvtsi2sd xmm0,edx
#endif
  jump Lfloat_result

Lbinary_bitwise:
#ifdef __ARM_FEATURE_JCVT
  fmov d0,A
  fmov d1,B
  fjcvtzs wd,d0
  fjcvtzs wa,d1
  mov B,D
#else
  keep(B,B)
  invoke(Lto_int32)
  take(B,C)
  keep(A,A)
  mov A,B
  invoke(Lto_int32)
  take(D,B)
#endif
  cmp R,Imul
  ne 1f
  product A,D
  jump Lreturn_int32
1:
  mask(D,31)
  cmp R,LeftShift
  ne 1f
#ifdef __aarch64__
  lsl w0,w0,w3
#else
  shl eax,cl
#endif
  jump Lreturn_int32
1:
  cmp R,RightShift
  ne 2f
#ifdef __aarch64__
  asr w0,w0,w3
#else
  sar eax,cl
#endif
  jump Lreturn_int32
2:
  cmp R,UnsignedShift
  ne 3f
#ifdef __aarch64__
  lsr w0,w0,w3
  ucvtf d0,w0
#else
  shr eax,cl
  cvtsi2sd xmm0,rax
#endif
  jump Lfloat_result
3:
  cmp R,38
  ne 4f
  mask(A,B)
  jump Lreturn_int32
4:
  cmp R,94
  ne 5f
  xorq(A,B)
  jump Lreturn_int32
5:
  bits(A,B)
Lreturn_int32:
#ifdef __aarch64__
  scvtf d0,w0
#else
  cvtsi2sd xmm0,eax
#endif
  jump Lfloat_result

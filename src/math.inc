#include "number.inc"

Lmath_half:
  cmp F,0
  eq 1f
  ld(A,D,-16)
  invoke(Lto_number)
  invoke(Ltyped_half_pack)
  mov E,A
  invoke(Lhalf_unpack)
  mov A,E
  jump Ldispatch_done
1:
  imm(A,NaNValue)
  jump Ldispatch_done

// An exact sum in units of the smallest subnormal. 68 base-2^32
// limbs cover 2^53 finite doubles, even when partial sums overflow.
Lmath_sum:
  cmp F,0
  eq Lthrow_type_error
  check_stack fail=Lthrow_limit
  ld(A,D,-16)
  minus(SP,608)
  mov B,SP
  imm(C,0)
  st(C,B,0)
  st(C,B,24)
  st(A,B,16)
  invoke(Literation_open)
  imm(A,0x8000000000000000)
  st(A,SP,32)
  mov A,SP
  plus(A,40)
  imm(B,0)
  imm(C,568)
  system(memset)
Lsum_next:
  mov B,SP
  invoke(Literation_next)
  cmp B,0
  eq Lsum_end
  ld(B,SP,40)
  plus(B,1)
  st(B,SP,40)
  imm(C,0x20000000000000)
  cmp B,C
  hs Lsum_overflow
  imm(C,Tag)
  cmp A,C
  hs Lsum_invalid
  imm(C,0x8000000000000000)
  cmp A,C
  eq Lsum_next
  ld(B,SP,32)
  cmp B,C
  ne 1f
  imm(B,0)
  st(B,SP,32)
1:
  mov H,A
  shrq(H,63)
  mov D,A
  shrq(D,52)
  mask(D,2047)
  cmp D,2047
  eq Lsum_special
  cmp B,0
  ne Lsum_next
  cmp D,0
  eq 1f
  minus(D,1)
  shlq(A,12)
  shrq(A,12)
  imm(C,0x10000000000000)
  bits(A,C)
  jump 2f
1:
  shlq(A,1)
  shrq(A,1)
2:
  mov B,D
  shrq(B,5)
  shlq(B,3)
  mov E,SP
  plus(E,48)
  plus(E,B)
  mov C,A
  shrq(C,32)
  low32 A
  mask(D,31)
#ifdef __aarch64__
  lsl A,A,D
  lsl C,C,D
#else
  shl A,cl
  shl C,cl
#endif
  cmp H,0
  eq 1f
#ifdef __aarch64__
  neg A,A
  neg C,C
#else
  neg A
  neg C
#endif
1:
  mov F,SP
  plus(F,592)
2:
  ld(B,E,0)
  plus(A,B)
  mov B,A
  low32 B
  st(B,E,0)
#ifdef __aarch64__
  asr A,A,32
#else
  sar A,32
#endif
  plus(A,C)
  cmp A,0
  eq Lsum_next
  imm(C,0)
  plus(E,8)
  cmp E,F
  lo 2b
  jump Lsum_next

Lsum_invalid:
  addr(A,Literation_throw)
  protect
  jump Lthrow_type_error
Lsum_overflow:
  addr(A,Literation_throw)
  protect
  jump Lthrow_range_error
Lsum_special:
  cmp B,0
  eq 1f
  cmp A,B
  eq Lsum_next
  imm(A,NaNValue)
1:
  st(A,SP,32)
  jump Lsum_next
Lsum_end:
  ld(A,SP,32)
  cmp A,0
  ne Ldispatch_done
  ld(H,SP,584)
  shlq(H,63)
  mov B,SP
  plus(B,48)
  mov C,B
  plus(C,544)
  cmp H,0
  eq 2f
  mov D,B
  imm(E,0)
1:
  ld(F,D,0)
  minus(E,F)
  mov F,E
  low32 F
  st(F,D,0)
#ifdef __aarch64__
  asr E,E,32
#else
  sar E,32
#endif
  plus(D,8)
  cmp D,C
  lo 1b
2:
  cmp C,B
  eq Ldispatch_done
  minus(C,8)
  ld(D,C,0)
  cmp D,0
  eq 2b
#ifdef __aarch64__
  clz D,D
  imm(E,64)
  sub E,E,D
#else
  bsr E,D
  plus(E,1)
#endif
  minus(C,B)
  shlq(C,2)
  plus(E,C)
  cmp E,53
  hi 3f
  ld(A,B,8)
  shlq(A,32)
  ld(C,B,0)
  bits(A,C)
  jump 8f
3:
  // Extract the top 53 bits and the guard bit. All lower bits
  // contribute to the sticky bit for a single ties-to-even rounding.
  cmp E,2098
  hi 7f
  minus(E,54)
  mov D,E
  mask(D,31)
  shrq(E,5)
  shlq(E,3)
  plus(E,B)
  imm(F,0)
4:
  cmp B,E
  eq 5f
  ld(C,B,0)
  bits(F,C)
  plus(B,8)
  jump 4b
5:
  ld(A,B,8)
  shlq(A,32)
  ld(C,B,0)
  bits(A,C)
  ld(G,B,16)
  shlq(G,32)
  imm(C,1)
#ifdef __aarch64__
  lsl C,C,D
  sub C,C,1
  and C,C,A
  lsr A,A,D
  imm(B,32)
  sub D,B,D
  lsl G,G,D
#else
  shl C,cl
  minus(C,1)
  mask(C,A)
  shr A,cl
  neg D
  plus(D,32)
  shl G,cl
#endif
  bits(A,G)
  bits(F,C)
  mov C,A
  mask(C,1)
  shrq(A,1)
  cmp C,0
  eq 6f
  mov C,A
  mask(C,1)
  bits(F,C)
  cmp F,0
  eq 6f
  plus(A,1)
6:
  mov B,SP
  plus(B,48)
  minus(E,B)
  shlq(E,2)
  plus(E,33)
  minus(E,D)
  shlq(E,52)
  plus(A,E)
  jump 8f
7:
  imm(A,Inf)
8:
  bits(A,H)
  jump Ldispatch_done

// MathOp indices 1..6 are constants, 7..24 unary and 25..27 binary.
Lmath_constants:
  .quad 0x40026bb1bbb55516,0x3fe62e42fefa39ef,0x3fdbcb7b1526e50e
  .quad 0x3ff71547652b82fe,0x3fe6a09e667f3bcd,0x3ff6a09e667f3bcd
  .quad 0x400921fb54442d18,0x4005bf0a8b145769

// The exact product of \a and \b as \hi + \lo. \a and \b keep their values.
.macro exact_product hi,lo,a,b
#ifdef __aarch64__
  fmul \hi,\a,\b
  fnmsub \lo,\a,\b,\hi
#else
  // Split both factors into halves of 26 bits. xmm7 = 2^27 + 1.
  movapd \hi,\a
  mulsd \hi,\b
  movapd xmm8,\a
  mulsd xmm8,xmm7
  movapd xmm9,xmm8
  subsd xmm9,\a
  subsd xmm8,xmm9
  movapd xmm9,\a
  subsd xmm9,xmm8
  movapd xmm10,\b
  mulsd xmm10,xmm7
  movapd xmm11,xmm10
  subsd xmm11,\b
  subsd xmm10,xmm11
  movapd xmm11,\b
  subsd xmm11,xmm10
  movapd \lo,xmm8
  mulsd \lo,xmm10
  subsd \lo,\hi
  mulsd xmm8,xmm11
  addsd \lo,xmm8
  mulsd xmm10,xmm9
  addsd \lo,xmm10
  mulsd xmm9,xmm11
  addsd \lo,xmm9
#endif
.endm

// The cube root of d0 (xmm0). C libraries can miss the nearest double by one.
// Add the exact remainder over the derivative.
// In: d0 = x
// Out: d0 = cube root
// Clobbers: A, B, C, D, E, F, G, H, T and the caller-saved registers of C
// Preserves: P, K, J, S, R
#define CBRT_LOW 128        // biased exponents without overflow or underflow
#define CBRT_HIGH 2000
Lmath_cbrt:
  entry
  fpout(A)
  keep(A,A)
  system(cbrt)
  take(A,B)
  shlq(B,1)
  shrq(B,53)
  minus(B,CBRT_LOW)
  cmp B,CBRT_HIGH-CBRT_LOW
  hi 1f
#ifdef __aarch64__
  fmov d1,A
  exact_product d2,d3,d0,d0
  exact_product d4,d5,d2,d0
  fsub d1,d1,d4
  fsub d1,d1,d5
  fmsub d1,d3,d0,d1
  fmov d4,3.0
  fmul d2,d2,d4
  fdiv d1,d1,d2
  fadd d0,d0,d1
#else
  movq xmm1,A
  imm(A,0x41a0000002000000)
  movq xmm7,A
  exact_product xmm2,xmm3,xmm0,xmm0
  exact_product xmm4,xmm5,xmm2,xmm0
  subsd xmm1,xmm4
  subsd xmm1,xmm5
  mulsd xmm3,xmm0
  subsd xmm1,xmm3
  imm(A,0x4008000000000000)
  movq xmm4,A
  mulsd xmm2,xmm4
  divsd xmm1,xmm2
  addsd xmm0,xmm1
#endif
1:
  leave

.macro math_call index,name
  cmp R,MathBase+\index
  ne 981f
  system(\name)
  jump Lfloat_result
981:
.endm
Lmath_unary:
  math_call 7,acos
  cmp R,MathBase+8
  ne 1f
  // Some C libraries drop the sign and return a number below one.
#ifdef __aarch64__
  fmov d1,1.0
  fcmp d0,d1
  b.lt Lreturn_nan
#else
  mov rax,0x3ff0000000000000
  movq xmm1,rax
  ucomisd xmm0,xmm1
  jb Lreturn_nan
#endif
  system(acosh)
  jump Lfloat_result
1:
  math_call 9,asin
  math_call 10,asinh
  math_call 11,atan
  math_call 12,atanh
  cmp R,MathBase+13
  ne 1f
  invoke(Lmath_cbrt)
  jump Lfloat_result
1:
  math_call 14,cosh
  math_call 15,expm1
  math_call 16,log10
  math_call 17,log1p
  math_call 18,log2
  math_call 19,sinh
  math_call 20,tan
  math_call 21,tanh
  cmp R,Fround
  ne 1f
#ifdef __aarch64__
  fcvt s0,d0
  fcvt d0,s0
#else
  cvtsd2ss xmm0,xmm0
  cvtss2sd xmm0,xmm0
#endif
  jump Lfloat_result
1:
  cmp R,Sign
  ne 2f
  mov B,A
  shlq(B,1)
  cmp B,0
  eq Lunary_done
  imm(C,0xffe0000000000000)
  cmp B,C
  hi Lunary_done
  imm(B,0x8000000000000000)
  mask(A,B)
  imm(B,One)
  bits(A,B)
  leave
2:
  invoke(Lto_int32)
#ifdef __aarch64__
  clz w0,w0
  ucvtf d0,w0
#else
  bsr eax,eax
  jnz 3f
  mov eax,-1
3:
  mov ecx,31
  sub ecx,eax
  cvtsi2sd xmm0,ecx
#endif
  jump Lfloat_result

Lmath_reduce:
  entry
  mov R,A
  mask(R,65535)
  shrq(A,16)
  shlq(A,4)
  mov E,B
  plus(E,A)
  mov F,E
  imm(A,0)
  cmp R,Hypot
  eq 1f
  imm(A,Inf)
  cmp R,Min
  eq 1f
  imm(A,0xfff0000000000000)
1:
  cmp E,B
  eq 3f
  minus(E,16)
  ld(C,E,0)
  cmp R,Hypot
  eq 2f
  imm(D,Tag)
  cmp C,D
  hs 2f
  // Two ordered numbers need no conversion. Equal ones may differ in sign.
#ifdef __aarch64__
  fmov d0,A
  fmov d1,C
  fcmp d0,d1
  b.vs 2f
  fmax d2,d0,d1
  fmin d0,d0,d1
  cmp R,Min
  fcsel d0,d0,d2,EQ
  fmov A,d0
#else
  movq xmm0,A
  movq xmm1,C
  ucomisd xmm0,xmm1
  jp 2f
  je 2f
  cmp R,Min
  jne 4f
  minsd xmm0,xmm1
  jmp 5f
4:
  maxsd xmm0,xmm1
5:
  movq A,xmm0
#endif
  jump 1b
2:
  keep(E,F)
  keep(B,B)
  mov B,A
  mov A,C
  mov C,R
  invoke(Lbinary)
  take(B,C)
  take(E,F)
  jump 1b
3:
  leave

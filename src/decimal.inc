// Multiply by the cached power of ten. Keep two guard bits below the
// quarter units and set the low bit for any remaining fraction.
// The 55-bit input shifts by at most six. The table rounds upward, so
// an exact integer has zero in the middle word of the product.
.macro decimal_scale reg
#ifdef __aarch64__
  lsl \reg,\reg,D
  ldp x9,x10,[G]
  umulh T,x9,\reg
  mul A,x10,\reg
  umulh \reg,x10,\reg
  adds A,A,T
  adc \reg,\reg,xzr
  cmp A,0
  cset T,NE
  orr \reg,\reg,T
#else
  shl \reg,cl
  mov A,\reg
  mul qword ptr [G]
  mov T,C
  mov A,\reg
  mul qword ptr [G+8]
  add A,T
  adc C,0
  cmp A,1
  sbb \reg,\reg
  inc \reg
  or \reg,C
#endif
.endm

.p2align 3
Ldecimal_divisors: .quad 0x199999999999999a,0x28f5c28f5c28f5c3
// Format B in the 48 bytes at A. Return the first byte after the NUL.
Lwrite_number:
  entry
  mov R,A
  mov C,B
  shrq(C,63)
  shlq(B,1)
  shrq(B,1)
  cmp B,0
  eq Lwrite_zero
  imm(E,Inf)
  cmp B,E
  hi Lwrite_nan
  cmp C,0
  eq 1f
  imm(D,45)
  put(d,R,0)
  plus(R,1)
1:
  cmp B,E
  eq Lwrite_infinity
  imm(E,0x4340000000000000)
  cmp B,E
  hs 2f
  imm(F,0)
#ifdef __aarch64__
  fmov d0,B
  fcvtzs A,d0
  scvtf d1,A
  fcmp d0,d1
#else
  movq xmm0,B
  cvttsd2si A,xmm0
  cvtsi2sd xmm1,A
  ucomisd xmm1,xmm0
#endif
  eq Lwrite_digits
2:
  // B * 2^C. The preceding gap halves at normal powers of two,
  // except for the first normal number.
  mov C,B
  shrq(C,52)
  shlq(B,12)
  shrq(B,12)
  imm(E,0)
  cmp C,0
  ne 3f
  imm(C,1)
  jump 5f
3:
  cmp C,1
  eq 4f
  cmp B,0
  ne 4f
  imm(E,1)
4:
  imm(A,0x10000000000000)
  bits(B,A)
5:
  minus(C,1075)
  // F = floor(log10(width)). In units of 10^F the interval
  // contains an integer and at most one multiple of ten.
  mov F,C
  calendar_mul F,315653
  mov D,E
  calendar_mul D,131237
  minus(F,D)
#ifdef __aarch64__
  asr F,F,20
#else
  sar F,20
#endif
  imm(D,0)
  minus(D,F)
  calendar_mul D,1741647
#ifdef __aarch64__
  asr D,D,19
#else
  sar D,19
#endif
  plus(D,C)
  plus(D,3)
  addr(G,Ldecimal_powers)
  mov A,F
  plus(A,324)
  shlq(A,4)
  plus(G,A)

  mov H,B
  mask(H,1)
  keep(F,H)
  shlq(B,2)
  plus(E,B)
  minus(E,2)
  mov F,B
  plus(F,2)
  decimal_scale E
  decimal_scale F
  decimal_scale B
  mov G,F
  take(F,H)
  // Include midpoint ties only for even significands.
  plus(E,H)
  plus(E,15)
  shrq(E,4)
  minus(G,H)
  shrq(G,4)

  addr(D,Ldecimal_divisors)
  ld(D,D,0)
  imm(T,10)
#ifdef __aarch64__
  umulh A,G,D
  mul C,A,T
#else
  mov A,G
  mul D
  mov A,C
  imul C,T
#endif
  cmp C,E
  hs Lwrite_trim
  // Round to nearest, ties to even, within the allowed interval.
  mov A,B
  shrq(A,4)
  mask(A,1)
  plus(A,7)
  plus(A,B)
  shrq(A,4)
#ifdef __aarch64__
  cmp A,E
  csel A,A,E,HS
  cmp A,G
  csel A,A,G,LS
#else
  cmp A,E
  cmovb A,E
  cmp A,G
  cmova A,G
#endif
  jump Lwrite_digits
Lwrite_trim:
  plus(F,1)
#ifdef __aarch64__
  umulh C,A,D
  mul E,C,T
#else
  mov B,A
  mul D
  mov A,B
  imul E,C,10
#endif
  cmp A,E
  ne Lwrite_digits
  mov A,C
  jump Lwrite_trim

Lwrite_zero:
  imm(A,48)
  put(a,R,0)
  plus(R,1)
  jump Lwrite_end
Lwrite_nan:
  addr(B,Lnan_key)
  ld(A,B,0)
  st(A,R,0)
  plus(R,3)
  jump Lwrite_end
Lwrite_infinity:
  addr(B,Linfinity_text)
  ld(A,B,0)
  st(A,R,0)
  plus(R,8)
  jump Lwrite_end

// Write the significand in pairs from right to left. Dividing by
// 100 uses the high half of a multiply by ceil(2^68 / 100).
Lwrite_digits:
  mov B,R
  plus(B,30)
  invoke(Lwrite_pairs)
  jump Lwrite_position
// In: A = integer, B = end of the text
// Out: B = start of the text
// Clobbers: A, C, D, E, G, H, T
// Preserves: F, P, K, J, S, R
Lwrite_pairs:
  addr(E,Ldecimal_pairs)
  addr(D,Ldecimal_divisors)
  ld(D,D,8)
  imm(T,100)
1:
  cmp A,100
  lo 2f
#ifdef __aarch64__
  umulh C,A,D
  lsr C,C,4
  msub G,C,T,A
  add G,E,G,lsl 1
  ldrh wg,[G]
  strh wg,[B,-2]!
#else
  mov G,A
  mul D
  shr C,4
  imul H,C,100
  sub G,H
  movzx eax,word ptr [E+G*2]
  sub B,2
  mov word ptr [B],ax
#endif
  mov A,C
  jump 1b
2:
  cmp A,10
  lo 3f
#ifdef __aarch64__
  add G,E,A,lsl 1
  ldrh wg,[G]
  strh wg,[B,-2]!
#else
  movzx eax,word ptr [E+A*2]
  sub B,2
  mov word ptr [B],ax
#endif
  jump 4f
3:
  plus(A,48)
  minus(B,1)
  put(a,B,0)
4:
  ret
Lwrite_position:
  mov C,R
  plus(C,30)
  minus(C,B)
  mov D,F
  plus(D,C)
  imm(E,0)
  mov G,D
  plus(G,5)
  cmp G,26
  hi Lwrite_exponent
  cmp D,0
  eq Lwrite_fraction
  negv Lwrite_fraction
  cmp D,C
  lo Lwrite_point
  jump Lwrite_copy

Lwrite_fraction:
  imm(A,48)
  put(a,R,0)
  imm(H,46)
  put(h,R,1)
  plus(R,2)
1:
  cmp D,0
  eq Lwrite_copy
  put(a,R,0)
  plus(R,1)
  plus(D,1)
  jump 1b

Lwrite_exponent:
  mov E,D
  minus(E,1)
  imm(D,1)
  cmp C,1
  eq Lwrite_copy
Lwrite_point:
  minus(C,D)
1:
  byte(a,B,0)
  put(a,R,0)
  plus(B,1)
  plus(R,1)
  minus(D,1)
  cmp D,0
  ne 1b
  imm(A,46)
  put(a,R,0)
  plus(R,1)
Lwrite_copy:
  ld(A,B,0)
  ld(G,B,8)
  byte(h,B,16)
  st(A,R,0)
  st(G,R,8)
  put(h,R,16)
  plus(R,C)
  cmp E,0
  ne Lwrite_suffix
  cmp D,C
  ls Lwrite_end
  imm(A,48)
1:
  put(a,R,0)
  plus(R,1)
  minus(D,1)
  cmp D,C
  hi 1b
Lwrite_end:
  imm(A,0)
  put(a,R,0)
  mov A,R
  plus(A,1)
  leave
Lwrite_suffix:
  imm(A,101)
  put(a,R,0)
  imm(A,43)
  cmp E,0
  negv 1f
  jump 2f
1:
  imm(A,45)
  imm(B,0)
  minus(B,E)
  mov E,B
2:
  put(a,R,1)
  plus(R,2)
  imm(A,48)
  cmp E,100
  lo 4f
3:
  minus(E,100)
  plus(A,1)
  cmp E,100
  hs 3b
  put(a,R,0)
  plus(R,1)
  jump 5f
4:
  cmp E,10
  lo 6f
5:
  addr(B,Ldecimal_pairs)
  shlq(E,1)
  plus(B,E)
  byte(a,B,0)
  put(a,R,0)
  byte(e,B,1)
  plus(R,1)
  jump 7f
6:
  plus(E,48)
7:
  put(e,R,0)
  plus(R,1)
  jump Lwrite_end

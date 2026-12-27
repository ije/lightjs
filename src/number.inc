// Shifting away the sign also puts all non-number tags above infinity.
Linteger_test:
  mov B,A
  shlq(B,1)
  imm(C,0xffe0000000000000)
  cmp R,IsSafeInteger
  ne 1f
  imm(C,0x8680000000000000)
1:
  cmp B,C
  hs Lreturn_false
  argfp(A)
#ifdef __aarch64__
  frintz d1,d0
  fcmp d1,d0
#else
  roundsd xmm1,xmm0,3
  ucomisd xmm1,xmm0
#endif
  eq Lreturn_true
  jump Lreturn_false

Lnumber_space:
  entry
1:
  byte(b,A,0)
  cmp B,128
  lo 2f
  invoke(Lspace_utf8)
  cmp B,0
  ne 1b
  leave
2:
  cmp B,32
  eq 3f
  minus(B,9)
  cmp B,4
  hi 4f
3:
  plus(A,1)
  jump 1b
4:
  leave

// Convert the string before the radix. Both conversions may call user code.
Lparse_int:
  // A number of ordinary size prints as plain digits, so its integer
  // part is the result in base ten.
#ifdef __aarch64__
  mov C,Tag
  fmov d1,10.0
  fmov D,d1
  cmp A,C
  ccmp A,D,4,NE
  ccmp B,JS_TAG,2,EQ
  hs 1f
  fmov d0,B
  fabs d1,d0
  ldr d2,8f
  ldr d3,8f+8
  fcmp d1,d2
  hs 1f
  fcmp d1,d3
  hs 2f
  fcmp d1,0.0
  ne 1f
  fmov d0,d1
2:
  frintz d0,d0
  fmov A,d0
  leave
8:
  .quad 0x444b1ae4d6e2ef50,0x3eb0c6f7a0b5ed8d
1:
#else
  imm(C,Tag)
  cmp A,C
  eq 2f
  imm(D,0x4024000000000000)
  cmp A,D
  ne 1f
2:
  cmp B,C
  hs 1f
  // Positive doubles order like their bits.
  mov D,B
  shlq(D,1)
  shrq(D,1)
  imm(C,0x444b1ae4d6e2ef50)
  cmp D,C
  hs 1f
  imm(C,0x3eb0c6f7a0b5ed8d)
  cmp D,C
  hs 2f
  cmp D,0
  ne 1f
  imm(A,0)
  leave
2:
  movq xmm0,B
  roundsd xmm0,xmm0,3
  movq A,xmm0
  leave
1:
#endif
  keep(A,A)
  mov A,B
Lparse_float:
  imm(B,2)
  invoke(Lto_primitive)
  tagged B,Primitive
  cmp A,B
  lo 1f
  imm(B,StrTag)
  cmp A,B
  hs 1f
  big_test A,B
  ne Lthrow_symbol_number
1:
  invoke(Lprimitive_text)
  cmp R,ParseFloat
  eq Lparse_number
  take(B,C)
  mov R,A
  mov A,B
  invoke(Lto_number)
Lparse_radix_number:
  invoke(Lto_int32)
  low32 A
  cmp A,0
  eq 1f
  cmp A,2
  lo Lreturn_nan
  cmp A,36
  hi Lreturn_nan
1:
  mov B,R
  mov R,A
  mov A,B

// R is ToNumber for a full conversion, ParseFloat for a decimal prefix,
// or the radix for an integer prefix (zero selects automatic detection).
Lparse_number:
  invoke(Lnumber_space)
  imm(H,0)
  mov E,A
  byte(b,A,0)
  cmp R,ToNumber
  ne 1f
  cmp B,0
  ne 1f
  imm(A,0)
  leave
1:
  cmp B,45
  ne 2f
  imm(H,0x8000000000000000)
  jump 3f
2:
  cmp B,43
  ne 4f
3:
  plus(A,1)
  byte(b,A,0)
4:
  cmp R,36
  ls Lparse_radix
  cmp B,73
  ne 2f
  addr(C,Linfinity_text)
1:
  byte(b,C,0)
  cmp B,0
  eq 1f
  byte(d,A,0)
  cmp B,D
  ne Lreturn_nan
  plus(C,1)
  plus(A,1)
  jump 1b
1:
  mov B,A
  imm(A,Inf)
  jump Lnumber_end
2:
  cmp B,48
  ne 4f
  byte(c,A,1)
  bits(C,32)
  cmp C,120
  eq 3f
  cmp R,ParseFloat
  eq 4f
  cmp C,98
  eq 3f
  cmp C,111
  ne 4f
3:
  cmp R,ParseFloat
  ne 3f
  mov A,H
  leave
3:
  // Number accepts 0x, 0b, 0o only without a leading sign.
  cmp E,A
  ne Lreturn_nan
  imm(F,16)
  cmp C,120
  eq 5f
  imm(F,2)
  cmp C,98
  eq 5f
  imm(F,8)
5:
  plus(A,2)
  jump Lparse_digits
4:
  cmp B,46
  eq 5f
  minus(B,48)
  cmp B,9
  hi Lreturn_nan
5:
  keep(A,H)
  invoke(Lread_decimal)
  take(C,H)
  cmp B,C
  eq Lreturn_nan
  jump Lnumber_end

Lparse_radix:
  mov F,R
  cmp F,0
  ne 1f
  imm(F,10)
  jump 2f
1:
  cmp F,16
  ne Lparse_digits
2:
  cmp B,48
  ne Lparse_digits
  byte(c,A,1)
  bits(C,32)
  cmp C,120
  ne Lparse_digits
  imm(F,16)
  plus(A,2)
Lparse_digits:
  keep(A,A)
  imm(E,256)
  invoke(Lradix_value)
  take(C,D)
  cmp B,C
  eq Lreturn_nan
Lnumber_end:
  xorq(A,H)
  cmp R,ToNumber
  ne 1f
  mov E,A
  mov A,B
  invoke(Lnumber_space)
  byte(b,A,0)
  cmp B,0
  ne Lreturn_nan
  mov A,E
1:
  leave

// Read the digits in radix F at A, skipping the separator byte E. Return
// the value in A and the end in B. Powers of two round exactly once,
// radix 10 is correctly rounded and other radices follow V8.
Lradix_value:
  entry
  mov B,A
  cmp F,10
  eq 8f
  mov C,F
  minus(C,1)
  mask(C,F)
  cmp C,0
  ne 5f
  // Keep at least 58 high bits and a sticky bit for the dropped digits.
  imm(G,0)
  imm(T,0)
  imm(R,0)
1:
  invoke(Ldigit_at)
  cmp C,F
  hs 3f
  mov D,G
  shrq(D,57)
  cmp D,0
  ne 2f
  product G,F
  plus(G,C)
  plus(B,1)
  jump 1b
2:
  plus(T,1)
  bits(R,C)
  plus(B,1)
  jump 1b
3:
  cmp R,0
  eq 3f
  bits(G,1)
3:
#ifdef __aarch64__
  ucvtf d0,G
  ucvtf d1,F
#else
  cvtsi2sd xmm0,G
  cvtsi2sd xmm1,F
#endif
4:
  cmp T,0
  eq 7f
#ifdef __aarch64__
  fmul d0,d0,d1
#else
  mulsd xmm0,xmm1
#endif
  minus(T,1)
  jump 4b
5:
  // Group significant digits only. Leading zeros must not move a
  // rounding boundary between chunks.
  byte(c,B,0)
  cmp C,48
  ne 6f
  plus(B,1)
  jump 5b
6:
  // Fold parts whose multiplier fits in 32 bits.
#ifdef __aarch64__
  fmov d0,xzr
#else
  xorpd xmm0,xmm0
#endif
  imm(R,0)
#ifdef __aarch64__
  mov A,0x71c7
  movk A,0x71c,lsl 16
#else
  imm(A,0x71c71c7)
#endif
1:
  imm(G,0)
  imm(T,1)
2:
  invoke(Ldigit_at)
  cmp C,F
  hs 3f
  mov D,T
  product D,F
  cmp D,A
  hi 4f
  product G,F
  plus(G,C)
  mov T,D
  plus(B,1)
  jump 2b
3:
  imm(R,1)
4:
#ifdef __aarch64__
  ucvtf d1,T
  ucvtf d2,G
  fmadd d0,d0,d1,d2
#else
  // The first chunk fits exactly. Round later chunks once, as on ARM.
  movq C,xmm0
  test C,C
  jnz 6f
  cvtsi2sd xmm0,G
  jmp 61f
6:
  cvtsi2sd xmm1,T
  cvtsi2sd xmm2,G
  keep(A,B)
  keep(E,F)
  keep(G,H)
  call_c ext(fma)
  take(G,H)
  take(E,F)
  take(A,B)
61:
#endif
  cmp R,0
  eq 1b
7:
  fpout(A)
  leave
8:
  // Below 2^59 another digit fits in signed 64 bits. Round only once.
  imm(G,0)
1:
  byte(c,B,0)
  minus(C,48)
  cmp C,9
  hi 81f
  mov D,G
  shrq(D,59)
  jnz(D,82f)
#ifdef __aarch64__
  madd G,G,F,C
#else
  product G,F
  plus(G,C)
#endif
  plus(B,1)
  jump 1b
81:
  to_double G
  mov A,G
  leave
82:
  mov B,A
  // Copy up to 310 significant digits. More are infinite.
  minus(SP,320)
  mov R,SP
  imm(G,0)
1:
  byte(c,B,0)
  cmp C,48
  ne 2f
  plus(B,1)
  jump 1b
2:
  byte(c,B,0)
  minus(C,48)
  cmp C,9
  hi 3f
  plus(B,1)
  cmp G,310
  hs 2b
  plus(C,48)
  mov D,R
  plus(D,G)
  put(c,D,0)
  plus(G,1)
  jump 2b
3:
  mov D,R
  plus(D,G)
  imm(C,0)
  put(c,D,0)
  keep(B,H)
  mov A,R
  invoke(Lread_decimal)
  take(B,H)
  plus(SP,320)
  leave
Ldigit_at:
  byte(c,B,0)
  cmp C,E
  ne 1f
  plus(B,1)
  jump Ldigit_at
1:
  minus(C,48)
  cmp C,9
  ls 2f
  byte(c,B,0)
  bits(C,32)
  minus(C,97)
  cmp C,25
  hi 3f
  plus(C,10)
2:
  ret
3:
  imm(C,99)
  ret

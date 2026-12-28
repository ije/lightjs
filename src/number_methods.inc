// Use the shortest decimal for omitted precision. For explicit precision,
// 800 significant digits cover every binary64 value exactly, including
// subnormals. Round the magnitude once, with ties away from zero.
  js_text Lfixed_key,"toFixed"
  js_text Lprecision_key,"toPrecision"
  js_text Lexponential_key,"toExponential"
  js_text Lexact_digits,"%.800e"
.p2align 3
Lfixed_limit: .quad 0x444b1ae4d6e2ef50

Ldecimal_method:
  entry
  check_stack
  minus(SP,864)
  mov R,SP
  st(A,R,0)
  st(C,R,8)
  imm(B,Tag)
  cmp F,0
  eq 1f
  ld(B,D,-16)
1:
  imm(E,Tag)
  cmp B,E
  ne 2f
  cmp C,NumberPrecision
  eq Ldecimal_default
  imm(E,0)
  cmp C,NumberFixed
  eq 3f
  imm(E,-1)
  jump 3f
2:
  mov A,B
  invoke(Larray_integer)
  cmp A,100
  ls 2f
  ld(C,R,8)
  cmp C,NumberFixed
  eq Lthrow_digits_fixed
  ld(B,R,0)
  shlq(B,1)
  imm(C,0xffe0000000000000)
  cmp B,C
  hs Ldecimal_default
  jump Lthrow_digits
2:
  mov E,A
  ld(C,R,8)
  ld(A,R,0)
3:
  mov B,A
  shrq(B,63)
  shlq(A,1)
  shrq(A,1)
  cmp A,0
  ne 3f
  imm(B,0)
3:
  st(B,R,24)
  imm(B,Inf)
  cmp A,B
  hs Ldecimal_default
  cmp C,NumberPrecision
  ne 4f
  cmp E,0
  eq Lthrow_digits
4:
  cmp C,NumberFixed
  ne 5f
  addr(B,Lfixed_limit)
  ld(B,B,0)
  cmp A,B
  hs Ldecimal_default
5:
  st(E,R,16)
  cmp E,-1
  ne 6f
  mov B,A
  mov A,R
  plus(A,32)
  invoke(Lwrite_number)
  jump 7f
6:
  st(A,R,32)
  jump Ldecimal_scaled
Ldecimal_exact:
  ld(A,R,32)
  argfp(A)
  imm(B,832)
  addr(C,Lexact_digits)
#ifdef __aarch64__
#ifdef __APPLE__
  keep(A,A)
#elif defined(_WIN32)
  mov D,A
#endif
  mov A,R
  plus(A,32)
  system(snprintf)
#ifdef __APPLE__
  plus(SP,16)
#endif
#else
  lea rdi,[R+32]
  mov eax,1
  call_c ext(snprintf)
#endif
7:
  mov A,R
  plus(A,32)
  mov B,A
  imm(C,0)
  imm(D,-1)
  imm(E,0)
1:
  byte(f,A,0)
  plus(A,1)
  cmp F,0
  eq 5f
  cmp F,101
  eq 3f
  mov G,F
  minus(G,48)
  cmp G,9
  ls 2f
  // snprintf writes the decimal point of the host's locale.
  mov D,C
  jump 1b
2:
  put(f,B,0)
  plus(B,1)
  plus(C,1)
  jump 1b
3:
  byte(g,A,0)
4:
  plus(A,1)
  byte(f,A,0)
  cmp F,0
  eq 4f
  minus(F,48)
  mov H,E
  shlq(H,3)
  shlq(E,1)
  plus(E,H)
  plus(E,F)
  jump 4b
4:
  cmp G,45
  ne 5f
  imm(H,0)
  minus(H,E)
  mov E,H
5:
  cmp D,-1
  ne 6f
  mov D,C
6:
  plus(E,D)
  minus(E,1)
  mov A,R
  plus(A,32)
6:
  cmp C,1
  ls 7f
  byte(f,A,0)
  cmp F,48
  ne 7f
  plus(A,1)
  minus(C,1)
  minus(E,1)
  jump 6b
7:
  byte(g,A,0)
  cmp G,48
  ne 7f
  imm(E,0)
  mov A,R
  plus(A,32)
7:
  ld(D,R,8)
  ld(F,R,16)
  cmp F,-1
  ne 2f
1:
  cmp C,1
  ls 8f
  byte(g,B,-1)
  cmp G,48
  ne 8f
  minus(B,1)
  minus(C,1)
  jump 1b
2:
  mov C,F
  cmp D,NumberFixed
  ne 3f
  plus(C,E)
3:
  cmp D,NumberPrecision
  eq 4f
  plus(C,1)
4:
  cmp C,0
  negv Ldecimal_zero
  mov B,A
  plus(B,C)
  byte(g,B,0)
  cmp G,53
  lo 7f
5:
  cmp B,A
  eq 6f
  minus(B,1)
  byte(g,B,0)
  plus(G,1)
  cmp G,58
  ne 5f
  imm(G,48)
  put(g,B,0)
  jump 5b
5:
  put(g,B,0)
  jump 8f
6:
  plus(E,1)
  imm(G,49)
  put(g,A,0)
  cmp D,NumberFixed
  ne 8f
  cmp C,0
  eq 6f
  mov B,A
  plus(B,C)
  imm(G,48)
  put(g,B,0)
6:
  plus(C,1)
  jump 8f
7:
  cmp C,0
  ne 8f
Ldecimal_zero:
  imm(E,0)
  mov C,F
  plus(C,1)
  mov B,A
  mov G,C
  imm(H,48)
1:
  put(h,B,0)
  plus(B,1)
  minus(G,1)
  cmp G,0
  ne 1b
Ldecimal_layout:
8:
  // A points at C digits. E is the decimal exponent.
  imm(F,1)
  cmp D,NumberExponential
  eq 2f
  cmp D,NumberFixed
  eq 1f
  cmp E,-6
  negv 2f
  cmp E,C
  negv 1f
  jump 2f
1:
  imm(F,0)
2:
  mov D,E
  plus(D,1)
  cmp F,0
  eq 3f
  imm(D,1)
3:
  ld(G,S,HEAP)
  mov B,G
  plus(B,160)
  mov H,S
  plus(H,SCRIPT_SIZE)
  cmp B,H
  hi Lthrow_limit
  ld(H,R,24)
  cmp H,0
  eq 4f
  imm(H,45)
  put(h,G,0)
  plus(G,1)
4:
  imm(B,0)
  cmp D,1
  negv 4f
  jump 5f
4:
  mov B,D
  minus(B,1)
5:
  cmp B,C
  eq 8f
  cmp B,D
  ne 6f
  imm(H,46)
  put(h,G,0)
  plus(G,1)
6:
  imm(H,48)
  cmp B,0
  negv 7f
  byte(h,A,0)
  plus(A,1)
7:
  put(h,G,0)
  plus(G,1)
  plus(B,1)
  jump 5b
8:
  cmp F,0
  eq 9f
  imm(H,101)
  put(h,G,0)
  imm(H,43)
  cmp E,0
  negv 1f
  jump 2f
1:
  imm(H,45)
  imm(B,0)
  minus(B,E)
  mov E,B
2:
  put(h,G,1)
  plus(G,2)
  imm(H,48)
3:
  cmp E,100
  lo 4f
  minus(E,100)
  plus(H,1)
  jump 3b
4:
  cmp H,48
  eq 5f
  put(h,G,0)
  plus(G,1)
  jump 6f
5:
  cmp E,10
  lo 8f
6:
  imm(H,48)
7:
  cmp E,10
  lo 7f
  minus(E,10)
  plus(H,1)
  jump 7b
7:
  put(h,G,0)
  plus(G,1)
8:
  plus(E,48)
  put(e,G,0)
  plus(G,1)
9:
  imm(H,0)
  put(h,G,0)
  plus(G,1)
  ld(A,S,HEAP)
  st(G,S,HEAP)
  jump 1f
Ldecimal_default:
  ld(A,R,0)
  invoke(Lformat_number)
1:
  invoke(Lpool_string)
  imm(B,StrTag)
  bits(A,B)
  plus(SP,864)
  leave

// Scale the value M * 2^-e by a power of ten and round it to an integer.
// This is exact while the product fits in 128 bits. The other values use
// the exact digits.
Ldecimal_scaled:
  mov D,A
  shrq(D,52)
  cmp D,0
  eq Ldecimal_exact
  shlq(A,12)
  shrq(A,12)
  imm(B,0x10000000000000)
  bits(A,B)
  st(A,R,40)
  st(D,R,48)
  cmp C,NumberFixed
  eq 3f
  // The exponent of two bounds the decimal exponent.
  cmp C,NumberExponential
  ne 1f
  plus(E,1)
1:
  cmp E,17
  hi Ldecimal_exact
  minus(D,1023)
  imm(H,1233)
  product D,H
#ifdef __aarch64__
  asr H,D,12
#else
  sar D,12
  mov H,D
#endif
  imm(D,1)
2:
  keep(E,H)
  minus(E,1)
  minus(E,H)
  invoke(Ldecimal_scale)
  take(E,H)
  cmp D,0
  eq Ldecimal_exact
  addr(B,Ldecimal_tens)
  shlq(E,3)
  plus(B,E)
  shrq(E,3)
  ld(C,B,0)
  ld(B,B,-8)
  cmp A,B
  lo Ldecimal_exact
  cmp A,C
  lo 4f
  plus(H,1)
  jump 2b
3:
  imm(H,0)
  minus(H,E)
  plus(E,1)
  keep(E,H)
  minus(E,1)
  invoke(Ldecimal_scale)
  take(E,H)
  cmp D,0
  eq Ldecimal_exact
4:
  // Write at least E digits before R + 64. H is the exponent of the first
  // digit, or of the last one for a fixed fraction.
  mov B,R
  plus(B,64)
  imm(F,10)
  mov G,E
5:
  mov E,A
#ifdef __aarch64__
  udiv A,A,F
  msub C,A,F,E
#else
  xor edx,edx
  div F
#endif
  plus(C,48)
  minus(B,1)
  put(c,B,0)
  minus(G,1)
  cmp G,0
  negv 51f
  jnz(G,5b)
51:
  jnz(A,5b)
  mov C,R
  plus(C,64)
  minus(C,B)
  mov A,B
  ld(D,R,8)
  mov E,H
  cmp D,NumberFixed
  ne 6f
  plus(E,C)
  minus(E,1)
6:
  jump Ldecimal_layout

// In: [R + 40] = significand, [R + 48] = biased exponent, E = power of ten
// Out: A = rounded product, D = 0 if it is out of range
// Clobbers: B, C, E, F
Ldecimal_scale:
  imm(D,0)
  addr(B,Ldecimal_tens)
  cmp E,0
  negv 3f
  cmp E,19
  hi 9f
  shlq(E,3)
  plus(B,E)
  ld(D,R,48)
  minus(D,1074)
  imm(E,0)
  minus(E,D)
  mov D,E
  // The shift is E + 1. Keep one more bit to round.
  cmp D,126
  hi 8f
  ld(B,B,0)
  ld(A,R,40)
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
  ld(D,R,48)
  cmp D,1085
  hi 8f
  ld(A,R,40)
  minus(D,1075)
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

#include "number_decimal.inc"

// xoroshiro128+, seeded once per execution.
Lrandom_method:
  entry
  ld(A,S,RANDOM_STATE)
  ld(B,S,RANDOM_STATE+8)
  mov C,A
  bits(C,B)
  cmp C,0
  ne 2f
  mov A,S
  plus(A,4096)
  plus(A,RANDOM_STATE-4096)
  imm(B,16)
  system(getentropy)
  cmp A,0
  ne 1f
  ld(A,S,RANDOM_STATE)
  ld(B,S,RANDOM_STATE+8)
  jump 2f
1:
  system(js_now)
  mov B,S
2:
  mov C,A
  plus(C,B)
  xorq(B,A)
  mov D,B
  shlq(D,16)
#ifdef __aarch64__
  ror A,A,40
  eor A,A,B
  eor A,A,D
  ror B,B,27
#else
  rol A,24
  xor A,B
  xor A,D
  rol B,37
#endif
  st(A,S,RANDOM_STATE)
  st(B,S,RANDOM_STATE+8)
  shrq(C,12)
  imm(A,0x3ff0000000000000)
  bits(C,A)
#ifdef __aarch64__
  fmov d0,C
  fmov d1,A
  fsub d0,d0,d1
#else
  movq xmm0,C
  movq xmm1,A
  subsd xmm0,xmm1
#endif
  fpout(A)
  leave

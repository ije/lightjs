// Format a number with explicit digits. The magnitude rounds once, with ties
// away from zero. Without digits, take the shortest decimal.
  js_text Lfixed_key,"toFixed"
  js_text Lprecision_key,"toPrecision"
  js_text Lexponential_key,"toExponential"
.p2align 3
Lfixed_limit: .quad 0x444b1ae4d6e2ef50

#include "number_round.inc"

Ldecimal_method:
  entry
  check_stack
  minus(SP,FORMAT_FRAME)
  mov R,SP
  st(A,R,FORMAT_VALUE)
  st(C,R,FORMAT_KIND)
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
  ld(C,R,FORMAT_KIND)
  cmp C,NumberFixed
  eq Lthrow_digits_fixed
  ld(B,R,FORMAT_VALUE)
  shlq(B,1)
  imm(C,0xffe0000000000000)
  cmp B,C
  hs Ldecimal_default
  jump Lthrow_digits
2:
  mov E,A
  ld(C,R,FORMAT_KIND)
  ld(A,R,FORMAT_VALUE)
3:
  mov B,A
  shrq(B,63)
  shlq(A,1)
  shrq(A,1)
  cmp A,0
  ne 3f
  imm(B,0)
3:
  st(B,R,FORMAT_SIGN)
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
  st(E,R,FORMAT_DIGITS)
  cmp E,-1
  eq Ldecimal_shortest
  // Split the number into M * 2^E.
  mov D,A
  shrq(D,52)
  shlq(A,12)
  shrq(A,12)
  imm(B,0x10000000000000)
  jz(D,6f)
  bits(A,B)
  minus(D,1)
6:
  minus(D,1074)
  st(A,R,FORMAT_M)
  st(D,R,FORMAT_E)
  cmp C,NumberFixed
  ne 7f
  // The digits end at the last one of the fraction.
  st(E,R,FORMAT_POWER)
  keep(E,E)
  jz(A,8f)
  invoke(Ldecimal_digits)
  take(F,H)
  plus(F,1)
  invoke(Ldecimal_pad)
  mov E,C
  minus(E,F)
  jump Ldecimal_layout
7:
  // Take one digit in front of the point of an exponential.
  cmp C,NumberExponential
  ne 71f
  plus(E,1)
71:
  imm(H,0)
  keep(E,H)
  jz(A,8f)
  // H is floor(log10(2^n)) for the leading bit n, so the leading digit is at
  // H or one higher.
#ifdef __aarch64__
  clz H,A
#else
  bsr H,A
  xor H,63
#endif
  plus(D,63)
  minus(D,H)
  mov H,D
  imm32 F,1262611
  product H,F
  sarq(H,22)
72:
  st(H,SP,8)
  ld(E,SP,0)
  minus(E,1)
  minus(E,H)
  st(E,R,FORMAT_POWER)
  invoke(Ldecimal_digits)
  ld(E,SP,0)
  ld(H,SP,8)
  plus(H,1)
  cmp C,E
  hi 72b
  minus(H,1)
  mov E,H
  plus(SP,16)
  jump Ldecimal_layout
8:
  // Zero has only zeros.
  take(F,E)
  ld(D,R,FORMAT_KIND)
  cmp D,NumberFixed
  ne 81f
  plus(F,1)
81:
  imm(E,0)
  mov B,R
  plus(B,FORMAT_TEXT_END)
  imm(C,0)
  invoke(Ldecimal_pad)
  jump Ldecimal_layout

// Write zeros in front of the text at B until it has F digits.
// Out: B = text, C = number of digits
// Clobbers: A
Ldecimal_pad:
  imm(A,48)
1:
  cmp C,F
  hs 2f
  minus(B,1)
  put(a,B,0)
  plus(C,1)
  jump 1b
2:
  ret

// Read the digits and the exponent of the shortest decimal.
Ldecimal_shortest:
  mov B,A
  mov A,R
  plus(A,FORMAT_TEXT)
  invoke(Lwrite_number)
  mov A,R
  plus(A,FORMAT_TEXT)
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
  cmp F,46
  ne 2f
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
  plus(A,FORMAT_TEXT)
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
  // Drop the zeros at the end. Only zero itself starts with one.
  cmp C,1
  ls 8f
  byte(g,B,-1)
  cmp G,48
  ne 8f
  minus(B,1)
  minus(C,1)
  jump 7b
8:
  mov B,A
// In: B = digits, C = their number, E = decimal exponent of the first,
//     R = frame
Ldecimal_layout:
  mov A,B
  ld(D,R,FORMAT_KIND)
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
  ld(H,R,FORMAT_SIGN)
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
  ld(A,R,FORMAT_VALUE)
  invoke(Lformat_number)
1:
  invoke(Lpool_string)
  imm(B,StrTag)
  bits(A,B)
  plus(SP,FORMAT_FRAME)
  leave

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

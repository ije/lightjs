// Encode B code units starting at A. Lencode_utf8 joins surrogate pairs.
// Out: A = tagged string
Lstring_text:
  entry
  mov F,A
  mov H,B
  ld(R,S,HEAP)
  mov D,R
  mov C,S
  plus(C,SCRIPT_SIZE)
#ifdef __aarch64__
  movi v2.8h,1
#else
  pxor xmm2,xmm2
  pcmpeqw xmm3,xmm3
  psllw xmm3,7
#endif
1:
#ifdef __aarch64__
  cmp H,8
  lo 6f
  sub E,C,D
  cmp E,8
  lo 3f
  ldr q0,[F]
  sub v1.8h,v0.8h,v2.8h
  umaxv h1,v1.8h
  umov we,v1.h[0]
  cmp E,127
  hs 3f
  xtn v0.8b,v0.8h
  str d0,[D],8
  add F,F,16
  sub H,H,8
  b 1b
6:
  // Finish with the last eight units again. Bytes of the string may come
  // from longer characters, but then these units are not all ASCII.
  cbz H,2f
  sub E,D,R
  cmp E,8
  lo 7f
  add E,D,8
  cmp E,C
  hs 3f
  add B,F,H,lsl 1
  ldur q0,[B,-16]
  sub v1.8h,v0.8h,v2.8h
  umaxv h1,v1.8h
  umov we,v1.h[0]
  cmp E,127
  hs 3f
  xtn v0.8b,v0.8h
  add D,D,H
  stur d0,[D,-8]
  b 2f
7:
  // Four to seven units take two overlapping steps.
  cmp H,4
  lo 3f
  add E,D,8
  cmp E,C
  hs 3f
  add B,F,H,lsl 1
  ldr d0,[F]
  ldur d1,[B,-8]
  mov v0.d[1],v1.d[0]
  sub v1.8h,v0.8h,v2.8h
  umaxv h1,v1.8h
  umov we,v1.h[0]
  cmp E,127
  hs 3f
  xtn v0.8b,v0.8h
  str s0,[D]
  add D,D,H
  sub E,D,4
  st1 {v0.s}[1],[E]
  b 2f
#else
  cmp H,8
  jb 6f
  lea E,[D+8]
  cmp E,C
  ja 3f
  movdqu xmm0,[F]
  movdqa xmm1,xmm0
  pand xmm1,xmm3
  pcmpeqw xmm1,xmm2
  movdqa xmm4,xmm0
  pcmpeqw xmm4,xmm2
  pandn xmm4,xmm1
  pmovmskb E,xmm4
  cmp E,65535
  jne 3f
  packuswb xmm0,xmm0
  movq [D],xmm0
  add D,8
  add F,16
  sub H,8
  jmp 1b
6:
  // Finish with the last units again, eight or two times four.
  test H,H
  jz 2f
  lea E,[D+8]
  cmp E,C
  jae 3f
  mov E,D
  sub E,R
  cmp E,8
  jb 7f
  movdqu xmm0,[F+H*2-16]
  jmp 8f
7:
  cmp H,4
  jb 3f
  movq xmm0,[F]
  movq xmm1,[F+H*2-8]
  punpcklqdq xmm0,xmm1
8:
  movdqa xmm1,xmm0
  pand xmm1,xmm3
  pcmpeqw xmm1,xmm2
  movdqa xmm4,xmm0
  pcmpeqw xmm4,xmm2
  pandn xmm4,xmm1
  pmovmskb B,xmm4
  cmp B,65535
  jne 3f
  packuswb xmm0,xmm0
  add D,H
  cmp E,8
  jb 7f
  movq [D-8],xmm0
  jmp 2f
7:
  mov E,D
  sub E,H
  movd [E],xmm0
  psrlq xmm0,32
  movd [D-4],xmm0
  jmp 2f
#endif
3:
  cmp H,0
  eq 2f
  read16(a,F)
  mov E,A
  minus(E,1)
  cmp E,127
  hs 4f
  cmp D,C
  hs Lthrow_limit
  put(a,D,0)
  plus(D,1)
  jump 5f
4:
  cmp E,2047
  hs 41f
  // Two bytes
  mov E,D
  plus(E,1)
  cmp E,C
  hs Lthrow_limit
  mov E,A
  shrq(E,6)
  bits(E,192)
  put(e,D,0)
  mask(A,63)
  bits(A,128)
  put(a,D,1)
  plus(D,2)
  jump 5f
41:
  invoke(Lencode_utf8)
5:
  plus(F,2)
  minus(H,1)
  cmp H,8
  lo 3b
  jump 1b
2:
  cmp D,C
  hs Lthrow_limit
  imm(A,0)
  put(a,D,0)
  plus(D,1)
  st(D,S,HEAP)
  mov A,R
  jump Lreturn_pooled_string


// Join the texts of several values without temporary strings.
#define JOIN_FIRST  0
#define JOIN_COUNT  8
#define JOIN_MODE   16  // JOIN_*
#define JOIN_START  24
#define JOIN_BUFFER 32
#define JOIN_BYTES  512
#define JOIN_FRAME  (JOIN_BUFFER + JOIN_BYTES)
#define JOIN_BLOCK  17  // most that one step writes: a block or a number, and NUL

// Write an int32 in decimal.
// In: B = value in the low half, J = output
// Out: J = end of the text
// Clobbers: A, B, C, D, E
// Preserves: F, G, H, T, P, K, S, R
Lwrite_int:
#ifdef __aarch64__
  tbz wb,31,1f
  neg wb,wb
  mov wc,45
  strb wc,[J],1
1:
  addr(D,Ldecimal_pairs)
  cmp wb,100
  hs 2f
  ldrh wa,[D,wb,uxtw 1]
  cmp wb,10
  lsr wc,wa,8
  csel wa,wc,wa,LO
  strh wa,[J],1
  cinc J,J,HS
  ret
2:
  // The bit length gives the number of digits or one less.
  clz wa,wb
  mov wc,32
  sub wa,wc,wa
  mov wc,1233
  mul wa,wa,wc
  lsr wa,wa,12
  addr(C,Lint_powers)
  ldr wc,[C,A,lsl 2]
  cmp wb,wc
  cinc A,A,HS
  add J,J,A
  mov E,J
  imm32 A,0x51eb851f
3:
  umull C,wb,wa
  lsr C,C,37
  mov x9,100
  msub wb,wc,w9,wb
  ldrh wb,[D,B,lsl 1]
  strh wb,[E,-2]!
  mov wb,wc
  cmp wb,100
  hs 3b
  cmp wb,10
  hs 4f
  add wb,wb,48
  strb wb,[E,-1]
  ret
4:
  ldrh wb,[D,B,lsl 1]
  strh wb,[E,-2]
  ret
#else
  test esi,esi
  jns 1f
  neg esi
  mov byte ptr [J],45
  inc J
1:
  mov esi,esi
  addr(D,Ldecimal_pairs)
  cmp esi,10
  jae 2f
  add esi,48
  mov [J],sil
  inc J
  ret
2:
  bsr eax,esi
  inc eax
  imul eax,eax,1233
  shr eax,12
  addr(C,Lint_powers)
  cmp esi,[C+A*4]
  sbb eax,-1
  add J,A
  mov E,J
3:
  cmp esi,100
  jb 4f
  imul rdx,rsi,0x51eb851f
  shr rdx,37
  imul eax,edx,100
  sub esi,eax
  movzx eax,word ptr [D+B*2]
  sub E,2
  mov [E],ax
  mov esi,edx
  jmp 3b
4:
  cmp esi,10
  jae 5f
  add esi,48
  mov [E-1],sil
  ret
5:
  movzx eax,word ptr [D+B*2]
  mov [E-2],ax
  ret
#endif
.p2align 2
Lint_powers:
  .long 1,10,100,1000,10000,100000,1000000,10000000,100000000,1000000000

// In: A = address of the first value, the next ones lie below it
//     B = number of values, C = JOIN_NEW or JOIN_APPEND
//     All are primitives but no symbols, except the first for JOIN_APPEND.
//     One of the others is text then.
// Out: A = tagged string. The first one can become part of it for JOIN_APPEND.
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
// P = next value, K = values left, J = output, R = last J with room for a step
Ljoin_values:
#ifdef __aarch64__
  // Equal operands often come again. Three share the rows of the string pairs:
  // the last one is where a pair has its epoch, and is a string.
  cmp B,3
  ccmp C,JOIN_NEW,0,EQ
  ne 1f
  ldp F,E,[A,-16]
  ldr D,[A]
  eor T,D,E,lsr 4
  and T,T,31
  mov G,CONCAT_CACHE
  add G,G,S
  add T,G,T,lsl 5
  ldp G,H,[T]
  cmp G,D
  ccmp H,E,0,EQ
  ldp G,H,[T,16]
  ccmp H,F,0,EQ
  mov H,StrTag>>48&65535
  lsr T,F,48
  ccmp H,T,0,EQ
  ne 1f
  mov A,G
  ret
1:
#endif
  entry
  keep(P,K)
  keep(J,J)
  minus(SP,JOIN_FRAME)
  st(A,SP,JOIN_FIRST)
  st(B,SP,JOIN_COUNT)
  st(C,SP,JOIN_MODE)
  mov P,A
  mov K,B
  jz(C,1f)
  ld(B,P,0)
  minus(P,8)
  minus(K,1)
  // The number 0 has the bits of no open string.
  jz(B,1f)
  ld(D,S,APPEND_OPEN)
  cmp D,B
  ne 1f
  // Values of an open string that something has decoded need more care.
  ld(R,S,APPEND_END)
#ifdef __aarch64__
  tbnz R,63,1f
#else
  cmp B,[S+UNITS_SOURCE]
  je 1f
  cmp B,[S+VIEW_SOURCE]
  je 1f
#endif
  ld(J,S,APPEND_TOP)
  minus(J,1)
  mov D,S
  plus(D,SCRIPT_SIZE)
  cmp J,D
  hs 1f
  imm(C,JOIN_OPEN)
  st(C,SP,JOIN_MODE)
  jump 2f
1:
#ifndef __aarch64__
  // Write where the next cell will be if there is room for any result.
  // ARM64 is faster with the text in the cache.
  ld(J,S,POOL_TOP)
  mov R,J
  plus(R,JOIN_BYTES)
  ld(D,S,POOL_END)
  cmp R,D
  ls 2f
#endif
  mov J,SP
  plus(J,JOIN_BUFFER)
  mov R,J
  plus(R,JOIN_BYTES)
2:
  minus(R,JOIN_BLOCK)
  st(J,SP,JOIN_START)
Ljoin_next:
  jz(K,Ljoin_done)
  cmp J,R
  hi Ljoin_slow
  minus(K,1)
  ld(A,P,0)
  minus(P,8)
#ifdef __aarch64__
  cmp A,JS_TAG
  hs 1f
  fmov d0,A
  fcvtzs wb,d0
  scvtf d1,wb
  fcmp d0,d1
  ne Ljoin_double
#else
  imm(C,Tag)
  cmp A,C
  jae 1f
  movq xmm0,A
  cvttsd2si esi,xmm0
  cvtsi2sd xmm1,esi
  ucomisd xmm0,xmm1
  jne Ljoin_double
  jp Ljoin_double
#endif
  invoke(Lwrite_int)
  jump Ljoin_next
1:
  mov B,A
  shrq(B,48)
  imm(C,0xfffa)
  cmp B,C
  ne Ljoin_other
  if_rope A,2f
  untag A
  jump Ljoin_text
2:
  rope_node A
  ld32(b,A,STR_COUNTS)
  ld(A,A,STR_DATA)
  jz(A,Ljoin_slow)
  cmp B,ROPE_MIN
  hs Ljoin_slow
// Copy the flat text at A.
Ljoin_text:
  byte(b,A,0)
  cmp B,237
  ne 1f
  // A low surrogate can join the unit before it.
  byte(b,A,1)
  cmp B,0xb0
  hs Ljoin_slow
1:
  mov B,A
  mask(B,4095)
  cmp B,4080
  hi 3f
#ifdef __aarch64__
  ldr q0,[A],16
  cmeq v1.16b,v0.16b,0
  shrn v1.8b,v1.8h,4
  str q0,[J]
  fmov B,d1
  cbnz B,2f
  add J,J,16
#else
  movdqu xmm0,[A]
  pxor xmm1,xmm1
  pcmpeqb xmm1,xmm0
  movdqu [J],xmm0
  pmovmskb esi,xmm1
  test esi,esi
  jnz 2f
  add A,16
  add J,16
#endif
  cmp J,R
  ls 1b
  jump Ljoin_slow
2:
#ifdef __aarch64__
  rbit B,B
  clz B,B
  add J,J,B,lsr 2
#else
  bsf esi,esi
  add J,B
#endif
  jump Ljoin_next
3:
  // Blocks must not touch the next page before the text does.
  byte(b,A,0)
  jz(B,Ljoin_next)
  cmp J,R
  hi Ljoin_slow
  put(b,J,0)
  plus(A,1)
  plus(J,1)
  jump 1b
Ljoin_double:
  // An error here would leave an open string without its end.
  ld(B,SP,JOIN_MODE)
  cmp B,JOIN_OPEN
  ne 1f
  ld(B,S,HEAP)
  plus(B,48)
  mov C,S
  plus(C,SCRIPT_SIZE)
  cmp B,C
  hi Ljoin_slow
1:
  invoke(Lformat_number)
  st(A,S,HEAP)
  jump Ljoin_text
Ljoin_other:
  tagged B,3
  cmp A,B
  hi Ljoin_slow
  invoke(Lto_text)
  jump Ljoin_text

Ljoin_done:
  imm(A,0)
  put(a,J,0)
  ld(R,SP,JOIN_START)
  ld(C,SP,JOIN_MODE)
  cmp C,JOIN_OPEN
  ne Ljoin_copy
  mov B,J
  plus(B,1)
  st(B,S,APPEND_TOP)
  ld(A,SP,JOIN_FIRST)
  ld(A,A,0)
  ld(B,S,LENGTH_SOURCE)
  cmp A,B
  ne Ljoin_leave
  ld(D,S,LENGTH_UNITS)
1:
  byte(b,R,0)
  jz(B,3f)
  plus(R,1)
  mov C,B
  mask(C,0xc0)
  cmp C,0x80
  eq 1b
  plus(D,1)
  cmp B,240
  lo 1b
  plus(D,1)
  jump 1b
3:
  st(D,S,LENGTH_UNITS)
Ljoin_leave:
  plus(SP,JOIN_FRAME)
  take(J,B)
  take(P,K)
  leave

// The text from R to J is in the buffer.
Ljoin_copy:
  mov G,J
  minus(G,R)
  cmp G,STR_NODE_MIN
  hs 1f
  imm(B,32)
  reserve_cell 5f
  cmp C,R
  eq 2f
3:
#ifdef __aarch64__
  ldp q0,q1,[R]
  stp q0,q1,[C]
#else
  movdqu xmm0,[R]
  movdqu xmm1,[R+16]
  movdqu [C],xmm0
  movdqu [C+16],xmm1
#endif
2:
  imm(A,StrTag)
  bits(A,C)
  jump Ljoin_result
5:
  imm(C,32)
  invoke(Lallocate_cell)
  jump 3b
1:
  // The last block overlaps the one before it.
#ifdef __aarch64__
  ldur q0,[J,-16]
  mov B,R
2:
  ldr q1,[B],16
  orr v0.16b,v0.16b,v1.16b
  add C,B,16
  cmp C,J
  b.LS 2b
  umaxv b0,v0.16b
  fmov wb,s0
  tbnz wb,7,4f
#else
  movdqu xmm0,[J-16]
  mov B,R
2:
  movdqu xmm1,[B]
  por xmm0,xmm1
  add B,16
  lea C,[B+16]
  cmp C,J
  jbe 2b
  pmovmskb esi,xmm0
  test esi,esi
  jnz 4f
#endif
  mov C,G
  plus(C,33)
  invoke(Lallocate_cell)
  plus(C,32)
  invoke(Ljoin_move)
  mov T,C
  minus(C,STR_NODE-STR_HEAD)
  imm(D,0)
  st(D,C,STR_LEFT)
  st(D,C,STR_RIGHT)
  mov D,G
  shlq(D,32)
  bits(D,G)
  st(D,C,STR_COUNTS)
  st(T,C,STR_DATA)
  imm(A,StrTag)
  imm(D,0x800000000000)
  bits(A,D)
  bits(A,C)
#ifdef __aarch64__
  ld(B,SP,JOIN_COUNT)
  ld(E,SP,JOIN_MODE)
  cmp B,3
  ccmp E,JOIN_NEW,0,EQ
  ne Ljoin_result
  ld(B,SP,JOIN_FIRST)
  ldp F,E,[B,-16]
  ldr D,[B]
  mov H,StrTag>>48&65535
  cmp H,F,lsr 48
  lsr T,E,48
  ccmp H,T,0,EQ
  ne Ljoin_result
  eor T,D,E,lsr 4
  and T,T,31
  mov G,CONCAT_CACHE
  add G,G,S
  add T,G,T,lsl 5
  stp D,E,[T]
  stp A,F,[T,16]
#endif
  jump Ljoin_result
4:
  mov C,G
  plus(C,1)
  invoke(Lallocate_cell)
  mov A,C
  invoke(Ljoin_move)
  mov B,G
  plus(B,1)
  invoke(Ljoin_box)
Ljoin_result:
  ld(B,SP,JOIN_MODE)
  jz(B,Ljoin_leave)
Ljoin_append:
  ld(B,SP,JOIN_FIRST)
  ld(B,B,0)
  invoke(Lappend_string)
  jump Ljoin_leave
Ljoin_box:
  entry
  jump Lbox_result

// Copy the text from R to its NUL at J, at least 32 bytes. Go from the end
// because the destination can lie 32 bytes behind R.
// In: C = destination
// Clobbers: B, D, v0
Ljoin_move:
  mov D,J
  minus(D,15)
  mov B,C
  minus(B,R)
1:
#ifdef __aarch64__
  ldr q0,[D]
  str q0,[D,B]
#else
  movdqu xmm0,[D]
  movdqu [D+B],xmm0
#endif
  minus(D,16)
  cmp D,R
  hi 1b
#ifdef __aarch64__
  ldr q0,[R]
  str q0,[C]
#else
  movdqu xmm0,[R]
  movdqu [C],xmm0
#endif
  ret

// Join the values behind the first one, then the first with the result.
Ljoin_slow:
  ld(C,SP,JOIN_MODE)
  cmp C,JOIN_OPEN
  ne 1f
  ld(B,SP,JOIN_START)
  imm(A,0)
  put(a,B,0)
1:
  ld(P,SP,JOIN_FIRST)
  ld(B,SP,JOIN_COUNT)
  imm(R,0)
  minus(B,1)
  jz(B,2f)
  mov A,P
  minus(A,8)
  imm(C,JOIN_NEW)
  invoke(Ljoin_values)
  ld(C,SP,JOIN_MODE)
  jnz(C,Ljoin_append)
  mov R,A
2:
  ld(A,P,0)
  imm(C,Template)
  invoke(Lunary_code)
  jz(R,Ljoin_leave)
  mov B,A
  mov A,R
  imm(C,43)
  invoke(Lbinary)
  jump Ljoin_leave

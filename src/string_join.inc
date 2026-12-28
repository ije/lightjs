// Join the texts of several values without temporary strings.
#define JOIN_FIRST  0
#define JOIN_COUNT  8
#define JOIN_MODE   16  // JOIN_*
#define JOIN_START  24
#define JOIN_EXTRA  32  // bytes minus units
#define JOIN_BUFFER 48
#define JOIN_BYTES  512
#define JOIN_FRAME  (JOIN_BUFFER + JOIN_BYTES)
#define JOIN_BLOCK  17  // most that one step writes: a block and NUL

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
  cmp C,JOIN_NEW
  ne 9f
  // Short flat strings: the sum of their counts gives the size of the result.
  mov P,A
  mov K,B
  mov H,A
  mov J,B
  imm(G,0)
  calendar_const F,StrTag>>47&0x1ffff
2:
  ld(D,H,0)
  minus(H,8)
  mov E,D
  shrq(E,47)
  cmp E,F
  ne 9f
  untag D
  ld(D,D,STR_COUNTS)
  mov E,D
  shrq(E,61)
  jnz(E,9f)
  plus(G,D)
  mov E,G
  low32 E
  cmp E,ROPE_MIN
  hs 9f
  minus(J,1)
  jnz(J,2b)
  jz(E,9f)
  mov C,E
  invoke(Ltext_cell)
  st(G,C,STR_COUNTS)
  mov T,C
  mov H,P
  mov G,K
3:
  ld(A,H,0)
  minus(H,8)
  untag A
  ld32(d,A,STR_COUNTS)
  mov J,D
  invoke(Lbytes_copy)
  plus(C,J)
  minus(G,1)
  jnz(G,3b)
  imm(A,StrTag)
  bits(A,T)
#ifdef __aarch64__
  cmp K,3
  ne 4f
  ldp F,E,[P,-16]
  ldr D,[P]
  eor T,D,E,lsr 4
  and T,T,31
  mov G,CONCAT_CACHE
  add G,G,S
  add T,G,T,lsl 5
  stp D,E,[T]
  stp A,F,[T,16]
4:
#endif
  take(J,B)
  take(P,K)
  leave
9:
  minus(SP,JOIN_FRAME)
  st(A,SP,JOIN_FIRST)
  st(B,SP,JOIN_COUNT)
  st(C,SP,JOIN_MODE)
  imm(D,0)
  st(D,SP,JOIN_EXTRA)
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
  ld(R,S,APPEND_END)
  untag B
  ld32(j,B,STR_COUNTS)
  plus(J,B)
  imm(C,JOIN_OPEN)
  st(C,SP,JOIN_MODE)
  jump 2f
1:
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
  mov C,A
  rope_node C
  ld(B,C,STR_COUNTS)
  if_rope A,2f
  mov A,C
  jump 3f
2:
  ld(A,C,STR_DATA)
  jz(A,Ljoin_slow)
  forget_span B
3:
  // Surrogates at the ends can meet others.
  mov C,B
  shrq(C,61)
  jnz(C,Ljoin_slow)
  mov D,B
  low32 D
  shrq(B,32)
  mov C,J
  plus(C,D)
  cmp C,R
  hi Ljoin_slow
  cmp B,D
  eq 5f
  ld(E,SP,JOIN_EXTRA)
  plus(E,D)
  minus(E,B)
  st(E,SP,JOIN_EXTRA)
5:
  jz(D,Ljoin_next)
  mov C,J
  plus(J,D)
  invoke(Lbytes_copy)
  jump Ljoin_next
// Copy the text of a number or a constant at A.
Ljoin_text:
  byte(b,A,0)
  jz(B,Ljoin_next)
  put(b,J,0)
  plus(A,1)
  plus(J,1)
  jump Ljoin_text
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
  // The text of a number has up to 25 bytes.
  mov B,J
  plus(B,32)
  cmp B,R
  hi Ljoin_slow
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
  mov G,J
  minus(G,R)
  // The counts of the new text
  mov B,G
  ld(C,SP,JOIN_EXTRA)
  minus(B,C)
  shlq(B,32)
  plus(B,G)
  ld(C,SP,JOIN_MODE)
  cmp C,JOIN_OPEN
  ne 1f
  ld(A,SP,JOIN_FIRST)
  ld(A,A,0)
  jz(G,Ljoin_leave)
  mov C,A
  untag C
  ld(D,C,STR_COUNTS)
  join_counts E,D,B,F
  st(E,C,STR_COUNTS)
Ljoin_leave:
  plus(SP,JOIN_FRAME)
  take(J,B)
  take(P,K)
  leave
1:
  jz(G,4f)
  mov A,R
  invoke(Lcopy_text)
2:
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
Ljoin_result:
  ld(B,SP,JOIN_MODE)
  jz(B,Ljoin_leave)
  jump Ljoin_append
4:
  addr(A,Lempty)
  imm(B,StrTag)
  bits(A,B)
  jump Ljoin_result
Ljoin_append:
  ld(B,SP,JOIN_FIRST)
  ld(B,B,0)
  invoke(Lappend_string)
  jump Ljoin_leave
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

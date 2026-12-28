// In: A = flat text, B = byte count
// Out: flags = eq when the text has B bytes. Reads at most B + 1 bytes.
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lstring_has_length:
  entry
#ifndef __aarch64__
  mov R,SP
  and SP,-16
#endif
  keep(B,B)
  plus(B,1)
  system(strnlen)
  take(B,C)
  cmp A,B
#ifndef __aarch64__
  mov SP,R
#endif
  leave

// Return the sign of B minus A in UTF-16 code unit order. WTF-8 byte
// order agrees except for encoded NUL and supplementary characters
// compared with code units from U+D800.
Lstring_compare:
  entry
  imm(C,ArrTag)
  cmp A,C
  hs Lthrow_type_error
  cmp B,C
  hs Lthrow_type_error
  invoke(Lflatten)
  untag A
  mov C,A
  mov A,B
  invoke(Lflatten)
  untag A
  mov B,A
  mov A,C
#ifdef __aarch64__
  // Skip equal words within each page. Bytes after NUL can differ.
10:
  orr C,A,B
  and C,C,4095
  cmp C,4088
  hi 1f
  ldr D,[B]
  ldr E,[A]
  cmp D,E
  ne 1f
  mov C,0x0101010101010101
  sub C,D,C
  bic C,C,D
  tst C,0x8080808080808080
  ne 11f
  add A,A,8
  add B,B,8
  tst A,63
  ne 10b
  // Compare long text in blocks while neither block crosses a page.
12:
  and C,B,4095
  cmp C,4080
  hi 10b
  ldr q0,[A]
  ldr q1,[B]
  cmeq v1.16b,v1.16b,v0.16b
  cmtst v0.16b,v0.16b,v0.16b
  and v0.16b,v0.16b,v1.16b
  uminv b0,v0.16b
  fmov wc,s0
  cbz C,10b
  add A,A,16
  add B,B,16
  b 12b
#else
  // Compare blocks up to a difference or the end while they stay in a page.
10:
  mov ecx,eax
  and ecx,4095
  cmp ecx,4080
  ja 1f
  mov ecx,esi
  and ecx,4095
  cmp ecx,4080
  ja 1f
  movdqu xmm0,[A]
  movdqu xmm1,[B]
  pcmpeqb xmm1,xmm0
  pxor xmm2,xmm2
  pcmpeqb xmm2,xmm0
  pandn xmm2,xmm1
  pmovmskb ecx,xmm2
  cmp ecx,65535
  jne 1f
  add A,16
  add B,16
  jmp 10b
#endif
1:
  byte(d,B,0)
  byte(e,A,0)
  cmp D,E
  ne 2f
  plus(A,1)
  plus(B,1)
  cmp D,0
  eq 11f
  mov C,A
  mask(C,7)
  jz(C,10b)
  jump 1b
11:
  imm(A,0)
  leave
2:
  imm(F,0)
  cmp E,0
  eq 8f
  cmp D,192
  eq 7f
  cmp D,0
  eq 7f
  cmp E,192
  eq 8f
  cmp D,237
  lo 6f
  cmp E,237
  lo 6f
  cmp D,240
  hs 3f
  cmp E,240
  lo 6f
  mov C,A
  mov A,B
  mov B,C
  imm(F,1)
  jump 4f
3:
  cmp E,240
  hs 6f
4:
  // B is supplementary and A is a single unit. Compare the high
  // surrogate, then the low surrogate with the unit after A.
  byte(d,B,0)
  mask(D,7)
  shlq(D,6)
  byte(c,B,1)
  mask(C,63)
  bits(D,C)
  shlq(D,2)
  byte(c,B,2)
  shrq(C,4)
  mask(C,3)
  bits(D,C)
  imm(C,0xd7c0)
  plus(D,C)
  invoke(Lutf8_decode3)
  cmp D,E
  ne 5f
  byte(d,B,2)
  mask(D,15)
  shlq(D,6)
  byte(c,B,3)
  mask(C,63)
  bits(D,C)
  imm(C,0xdc00)
  plus(D,C)
  plus(A,3)
  imm(E,0)
  byte(c,A,0)
  cmp C,224
  lo 5f
  cmp C,240
  hs 5f
  invoke(Lutf8_decode3)
5:
  cmp D,E
  eq 8f
6:
  cmp D,E
  lo 7f
8:
  imm(A,1)
  jump 9f
7:
  imm(A,-1)
9:
  cmp F,0
  eq 1f
  imm(B,0)
  minus(B,A)
  mov A,B
1:
  leave
// Decode the three-byte sequence at A into E.
Lutf8_decode3:
  byte(e,A,0)
  mask(E,15)
  shlq(E,6)
  byte(c,A,1)
  mask(C,63)
  bits(E,C)
  shlq(E,6)
  byte(c,A,2)
  mask(C,63)
  bits(E,C)
  ret
Lconcat:
  ld(C,S,HEAP)
  keep(B,C)
  invoke(Lconcat_text)
  mov R,A
  ld(A,SP,0)
  invoke(Lconcat_text)
  ld(E,SP,8)
  ld(F,S,HEAP)
  keep(F,F)
  invoke(Lconcat_pair)
  // Both operands are primitives. Release the text of any number unless
  // the result was placed after it.
  take(F,G)
  take(B,E)
  ld(C,S,HEAP)
  cmp C,F
  ne 1f
  st(E,S,HEAP)
1:
  leave
// Keep a rope. Convert any other primitive to text.
Lconcat_text:
  rope_test A,C
  ne Lto_text
  ret
#ifdef __aarch64__
// Copy LEN bytes and the terminator to C in blocks of 16.
// Clobbers: B, C, SRC, v0
.macro copy_blocks src,len
  lsr B,\len,4
991:
  ldr q0,[\src],16
  str q0,[C],16
  subs B,B,1
  b.HS 991b
.endm
#endif
// Join A and R, each a rope or a flat string pointer. The caller releases
// text from E to the heap top. A long result is a rope.
Lconcat_pair:
  entry
#ifdef __aarch64__
  // Copy two short strings straight into one cell. Leading low
  // surrogates still need the boundary check in Lconcat_copy.
  orr F,A,R
  tbnz F,47,1f
  and F,F,4095
  cmp F,4080
  hi 1f
  ldrb wf,[R]
  cmp F,237
  eq 1f
  ldr q0,[A]
  ldr q1,[R]
  cmeq v0.16b,v0.16b,0
  cmeq v1.16b,v1.16b,0
  shrn v0.8b,v0.8h,4
  shrn v1.8b,v1.8h,4
  fmov F,d0
  fmov G,d1
  cbz F,1f
  cbz G,1f
  rbit F,F
  clz F,F
  lsr F,F,2
  mov B,32
  bl Lreserve
  ldr q0,[A]
  ldr q1,[R]
  str q0,[C]
  str q1,[C,F]
  mov A,C
  b Lreturn_string
1:
  // Copy flat ASCII text by blocks. The node after a longer text takes
  // what the last block writes past it.
  ascii_text A,F,T,4f
  ascii_text R,G,x17,4f
  cbz F,4f
  cbz G,4f
  add D,F,G
  cmp D,ROPE_MIN
  hs 4f
  cmp D,STR_NODE_MIN
  hs 2f
  mov B,32
  reserve_cell 4f
  mov E,C
  sub sp,sp,64
  mov C,sp
  copy_blocks T,F
  add C,sp,F
  copy_blocks x17,G
  ldp q0,q1,[sp],64
  stp q0,q1,[E]
  mov A,E
  b Lreturn_string
2:
  mov H,D
  add B,D,8
  and B,B,-8
  reserve_cell 4f
  mov E,C
  mov B,32
  reserve_cell 4f
  mov R,C
  mov C,E
  copy_blocks T,F
  add C,E,F
  copy_blocks x17,G
  orr H,H,H,lsl 32
  stp H,E,[R],STR_HEAD
  stp xzr,xzr,[R,STR_LEFT]
  b Lbox_node
4:
  // Add up to 15 ASCII characters to either end of a long string.
  eor F,A,R
  tbz F,47,5f
  ldr F,[S,HEAP]
  cmp F,E
  b.NE 5f
  tst A,0x800000000000
  csel x10,A,R,NE
  csel T,R,A,NE
  cset x11,EQ
  and F,x10,0x7fffffffffff
  ldr F,[F,STR_COUNTS]
  cmp wf,ROPE_MIN
  b.LO 5f
  and x16,T,4095
  cmp x16,4080
  b.HI 5f
  ldr q0,[T]
  cmeq v1.16b,v0.16b,0
  cmlt v0.16b,v0.16b,0
  shrn v1.8b,v1.8h,4
  shrn v0.8b,v0.8h,4
  fmov H,d1
  fmov x16,d0
  sub G,H,1
  bic G,G,H
  tst x16,G
  rbit H,H
  clz H,H
  lsr G,H,2
  sub H,G,1
  ccmp H,15,2,EQ
  b.HS 5f
  add G,G,G,lsl 32
  add F,F,G
  tst wf,-POOL_LIMIT
  b.NE 5f
  // The text has no surrogate at its outer end.
  mov x16,0x2000000000000000
  lsl x16,x16,x11
  bic F,F,x16
  mov B,32
  reserve_cell 5f
  mov B,StrTag
  orr T,T,B
  orr x10,x10,B
  cmp x11,0
  csel A,x10,T,EQ
  csel R,T,x10,EQ
  stp F,xzr,[C],STR_HEAD
  stp A,R,[C,STR_LEFT]
  mov F,B
  b Lconcat_rope_tag
5:
#endif
  // A shared Latin-1 suffix contributes one unit and one or two bytes.
  // Keep the immutable prefix and its leading surrogate flags.
  rope_test A,F
  ne 1f
  addr(B,Lbyte_strings)
  mov F,R
  minus(F,B)
  cmp F,1024
  hs 1f
  mask(F,3)
  jnz(F,1f)
  mov B,A
  rope_node B
  ld(F,B,STR_COUNTS)
  ld32(d,B,STR_COUNTS)
  cmp D,ROPE_MIN
  lo 1f
  byte(g,R,0)
  shrq(G,7)
  plus(G,1)
  plus(D,G)
  imm(B,POOL_LIMIT)
  cmp D,B
  hs Lthrow_string_length
  imm(B,0xdfffffffffffffff)
  mask(F,B)
  plus(F,G)
  imm(B,0x100000000)
  plus(F,B)
  imm(B,32)
  reserve_cell 1f
  plus(C,STR_HEAD)
  imm(B,StrTag)
  bits(R,B)
  st(A,C,STR_LEFT)
  st(R,C,STR_RIGHT)
  st(F,C,STR_COUNTS)
  imm(D,0)
  st(D,C,STR_DATA)
  mov F,B
  jump Lconcat_rope_tag
1:
  keep(E,R)
  keep(A,A)
  invoke(Lrope_info)
  keep(B,C)
  ld(A,SP,40)
  invoke(Lrope_info)
  take(D,E)
  take(A,F)
  take(G,R)
  mov F,D
  low32 F
  cmp F,0
  eq Lconcat_empty_first
  mov F,B
  low32 F
  cmp F,0
  eq Lconcat_empty_second
  plus(D,B)
  mov F,D
  low32 F
  cmp F,ROPE_MIN
  lo Lconcat_flat
  imm(H,POOL_LIMIT)
  cmp F,H
  hs Lthrow_string_length
  ld(F,S,HEAP)
  ld(H,S,POOL_AT)
  cmp F,H
  lo Lconcat_flat
  // Keep the flags at the ends. Note a high and a low surrogate meeting.
  mov H,C
  shrq(H,1)
  mask(H,E)
  shlq(H,2)
  bits(H,E)
  bits(H,C)
  mask(H,4)
  mask(E,2)
  bits(H,E)
  mask(C,1)
  bits(H,C)
  keep(F,G)
  keep(H,T)
  invoke(Lunits_of)
  mov T,A
  mov A,R
  invoke(Lunits_of)
  mov A,T
  take(H,T)
  take(F,G)
  invoke(Lconcat_keep)
  mov T,A
  mov A,R
  invoke(Lconcat_keep)
  mov R,A
  mov A,T
  imm(C,STR_NODE)
  invoke(Lallocate_cell)
  plus(C,STR_HEAD)
  imm(F,StrTag)
  bits(A,F)
  bits(R,F)
  st(A,C,STR_LEFT)
  st(R,C,STR_RIGHT)
  shlq(H,61)
  bits(D,H)
  st(D,C,STR_COUNTS)
  imm(H,0)
  st(H,C,STR_DATA)
Lconcat_rope_tag:
  mov A,C
  bits(A,F)
#ifdef __aarch64__
  orr A,A,0x800000000000
#else
  bts A,47
#endif
  leave
// Move number text A out of the released scratch from G to F. If it cannot
// move, raise the heap top so that the caller keeps the scratch.
// Clobbers: C
Lconcat_keep:
  cmp A,G
  lo 1f
  cmp A,F
  hs 1f
  entry
  invoke(Lpool_string)
  ld(C,S,POOL_AT)
  cmp A,C
  lo 2f
  ld(C,S,HEAP)
  plus(C,8)
  st(C,S,HEAP)
2:
  leave
1:
  ret
Lconcat_empty_first:
  rope_test R,F
  ne Lconcat_flat
  mov A,R
  leave
Lconcat_empty_second:
  rope_test A,F
  eq 8f
Lconcat_flat:
  invoke(Lflatten)
  untag A
  mov T,A
  mov A,R
  invoke(Lflatten)
  untag A
  mov R,A
  mov A,T
  ld(B,S,CONCAT_TOP)
  imm(C,SCRIPT_MAPPING)
  plus(C,S)
  mov D,B
  invoke(Lconcat_copy)
  invoke(Lconcat_bytes)
  jump Lbox_result
8:
  leave
Lconcat_result:
  entry
  invoke(Lconcat_bytes)
  jump Lbox_result
// Return the owned bytes and their length including the terminator.
Lconcat_bytes:
  entry
  ld(E,S,HEAP)
  ld(F,S,POOL_AT)
  cmp E,F
  lo 1f
  mov E,D
  minus(E,B)
  imm(F,POOL_LIMIT)
  cmp E,F
  hi 1f
  st(B,S,CONCAT_TOP)
  keep(B,E)
  mov R,E
  mov B,E
  cmp B,32
  hs 2f
  imm(B,32)
2:
  invoke(Lreserve)
  mov A,C
  take(B,C)
  system(memcpy)
  mov B,R
  leave
1:
  st(D,S,CONCAT_TOP)
  mov A,B
  mov B,D
  minus(B,A)
  leave
#ifdef __aarch64__
// Copy into unused space below C. Stop at the first NUL in the last block.
.macro copy_text src,dst,tmp,done
991:
  and \tmp,\src,4095
  cmp \tmp,4080
  hi 993f
  add \tmp,\dst,16
  cmp \tmp,C
  hi 993f
  ldr q0,[\src]
  cmeq v1.16b,v0.16b,0
  shrn v1.8b,v1.8h,4
  str q0,[\dst]
  fmov \tmp,d1
  cbnz \tmp,992f
  add \src,\src,16
  add \dst,\dst,16
  b 991b
992:
  rbit \tmp,\tmp
  clz \tmp,\tmp
  add \dst,\dst,\tmp,lsr 2
  b \done
993:
.endm
#endif
Lconcat_copy:
  entry
Lconcat_start:
#ifdef __aarch64__
1:
  copy_text A,D,E,2f
#else
  cmp D,C
  hs Lconcat_overflow
  mov E,C
  minus(E,D)
  cmp E,8
  lo 4f
  // Most number and property strings end in the first eight bytes.
.rept 8
  byte(e,A,0)
  put(e,D,0)
  test we,we
  jz 2f
  plus(A,1)
  plus(D,1)
.endr
1:
  // Aligned reads stay within the page containing the current byte.
  test A,15
  jnz 4f
  mov E,C
  sub E,D
  cmp E,16
  jb 4f
  movdqa xmm0,[A]
  pxor xmm1,xmm1
  pcmpeqb xmm1,xmm0
  pmovmskb r8d,xmm1
  test r8d,r8d
  jnz 4f
  movdqu [D],xmm0
  add D,16
  plus(A,16)
  jump 1b
#endif
4:
  cmp D,C
  hs Lconcat_overflow
  byte(e,A,0)
  put(e,D,0)
  cmp E,0
  eq 2f
  plus(A,1)
  plus(D,1)
  jump 1b
2:
  cmp R,0
  eq 3f
  mov A,R
  imm(R,0)
  byte(e,A,0)
  cmp E,237
  ne Lconcat_start
  invoke(Lstring_boundary)
  jump Lconcat_start
3:
  plus(D,1)
  leave

// Drop the partial result at B so its scratch space is free again.
Lconcat_overflow:
  mov A,S
  plus(A,SCRIPT_SIZE)
  cmp B,A
  lo 1f
  ld(A,S,CONCAT_TOP)
  cmp B,A
  hs 1f
  st(B,S,CONCAT_TOP)
1:
  jump Lthrow_string_length

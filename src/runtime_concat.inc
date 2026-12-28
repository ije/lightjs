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
// Join two primitives.
// In: B = left, A = right
// Out: A = tagged string
// Frame: branch here with an entry frame open. The exit restores R.
Lconcat:
  keep(B,B)
  invoke(Lconcat_text)
  ld(B,SP,0)
  st(A,SP,0)
  mov A,B
  invoke(Lconcat_text)
  take(B,C)
  invoke(Lconcat_pair)
  leave
// Convert a primitive to a string.
Lconcat_text:
  imm(C,StrTag)
  cmp A,C
  lo 1f
  imm(C,ArrTag)
  cmp A,C
  hs 1f
  ret
1:
  entry
  invoke(Lto_text)
  jump Lreturn_string

#ifdef __aarch64__
// Join two strings, or return the last result for them. Equal operands often come
// again, and the lookup of a property is faster with the same string.
// In: A = right, B = left, both tagged strings
// Out: A = tagged string
// Clobbers: B, C, D, E, F, G, H, T, x9-x17, vector registers
// Preserves: P, K, J, S, R
Lconcat_shared:
  eor T,A,B,lsr 4
  and T,T,31
  mov G,CONCAT_CACHE
  add G,G,S
  add G,G,T,lsl 5
  ldp F,H,[G]
  cmp F,A
  ccmp H,B,0,EQ
  ne 1f
  ldp F,H,[G,16]
  ldr T,[S,MEMBER_EPOCH]
  cmp H,T
  ne 1f
  mov A,F
  ret
1:
  stp G,x30,[sp,-32]!
  stp A,B,[sp,16]
  mov C,A
  mov A,B
  mov B,C
  bl Lconcat_pair
  ldp B,C,[sp,16]
  ldp G,x30,[sp],32
  ldr H,[S,MEMBER_EPOCH]
  stp B,C,[G]
  stp A,H,[G,16]
  ret
#endif

// Join two strings. A long result is a rope.
// In: A = left, B = right, both tagged strings
// Out: A = tagged string
// Clobbers: B, C, D, E, F, G, H, T, vector registers
// Preserves: P, K, J, S, R
Lconcat_pair:
#ifdef __aarch64__
  // Short flat strings need no frame. Their raw addresses are in x9 and x10.
  orr T,A,B
  tbnz T,47,1f
  and x9,A,0xffffffffffff
  and x10,B,0xffffffffffff
  ldur G,[x9,STR_COUNTS]
  ldur H,[x10,STR_COUNTS]
  cbz wg,1f
  cbz wh,1f
  add w11,wg,wh
  cmp w11,ROPE_MIN
  b.HS 1f
  and T,H,G,lsl 1
  tbnz T,62,1f
  mov T,B
  add w12,w11,STR_HEAD+1+7
  and B,x12,-8
  mov x12,32
  cmp B,x12
  csel B,B,x12,HS
  reserve_cell 2f
  add C,C,STR_HEAD
  join_counts E,G,H,F
  stur E,[C,STR_COUNTS]
  // The last word has the NUL, and no old words stay behind the text.
  add x11,C,x11
  and x11,x11,-8
  clear_words C,3
  str xzr,[x11]
  mov x17,x30
  mov A,x9
  mov wd,wg
  bl Lbytes_copy
  mov T,C
  add C,C,wg,uxtw
  mov A,x10
  mov wd,wh
  bl Lbytes_copy
  mov x30,x17
  mov B,StrTag
  orr A,T,B
  ret
2:
  mov B,T
1:
#endif
  entry
  mov R,B
Lconcat_again:
  mov G,A
  rope_node G
  ld(G,G,STR_COUNTS)
  forget_span G
  mov H,R
  rope_node H
  ld(H,H,STR_COUNTS)
  forget_span H
  mov D,H
  low32 D
  jz(D,Lreturn_value)
  mov C,G
  low32 C
  jz(C,7f)
  plus(C,D)
  imm(D,POOL_LIMIT)
  cmp C,D
  hs Lthrow_string_length
  mov E,G
  shrq(E,61)
  mov F,H
  shrq(F,62)
  mask(E,F)
  jnz(E,Lconcat_joint)
  join_counts E,G,H,F
  cmp C,ROPE_MIN
  lo 2f
  imm(C,STR_NODE)
  invoke(Lallocate_cell)
  plus(C,STR_HEAD)
  st(E,C,STR_COUNTS)
  st(A,C,STR_LEFT)
  st(R,C,STR_RIGHT)
  imm(D,0)
  st(D,C,STR_DATA)
  node_tag A
  bits(A,C)
  leave
2:
  invoke(Ltext_cell)
  st(E,C,STR_COUNTS)
  mov T,C
  invoke(Ltext_span)
  mov D,G
  low32 D
  invoke(Lbytes_copy)
  mov A,R
  invoke(Ltext_span)
  low32 G
  mov C,T
  plus(C,G)
  mov D,H
  low32 D
  invoke(Lbytes_copy)
  mov A,T
  jump Lreturn_string
7:
  mov A,R
  leave
// A high surrogate meets a low one. Only a short end of a rope changes.
Lconcat_joint:
  mov E,A
  if_rope E,1f
  jump 2f
1:
  rope_node E
  ld(D,E,STR_DATA)
  jnz(D,2f)
  ld(D,E,STR_RIGHT)
  mov B,D
  rope_node B
  ld32(b,B,STR_COUNTS)
  cmp B,ROPE_MIN
  hs 2f
  ld(A,E,STR_LEFT)
  keep(A,A)
  mov A,D
  mov B,R
  invoke(Lconcat_pair)
  mov R,A
  take(A,B)
  jump Lconcat_again
2:
  // Join the pair between the rests of both texts.
  keep(A,R)
  invoke(Ltext_span)
  low32 B
  plus(A,B)
  minus(A,3)
  invoke(Ltext_decode)
  mov G,E
  mov A,R
  invoke(Ltext_span)
  invoke(Ltext_decode)
  mov H,E
  imm(C,4)
  invoke(Ltext_cell)
  keep(C,H)
  mov D,C
  mov R,C
  plus(C,8)
  mov A,G
  invoke(Lencode_utf8)
  ld(C,SP,0)
  plus(C,8)
  ld(A,SP,8)
  invoke(Lencode_utf8)
  imm(A,0)
  put(a,D,0)
  take(A,H)
  invoke(Ltext_seal)
  imm(B,StrTag)
  bits(A,B)
  keep(A,A)
  ld(A,SP,16)
  mov C,A
  rope_node C
  ld(C,C,STR_COUNTS)
  shlq(C,3)
  shrq(C,35)
  minus(C,1)
  imm(D,0)
  invoke(Ltext_slice)
  take(B,C)
  invoke(Lconcat_pair)
  st(A,SP,0)
  ld(A,SP,8)
  mov C,A
  rope_node C
  ld(C,C,STR_COUNTS)
  shlq(C,3)
  shrq(C,35)
  imm(D,1)
  invoke(Ltext_slice)
  mov R,A
  take(A,B)
  jump Lconcat_again

// Make a flat string of text in the scratch behind CONCAT_TOP.
// In: B = text, D = its end behind the NUL
// Out: A = tagged string
// Clobbers: B, C, D, E, F, G, vector registers
// Preserves: H, T, P, K, J, S, R
Lconcat_result:
  entry
  st(B,S,CONCAT_TOP)
  mov A,B
  mov B,D
  minus(B,A)
  minus(B,1)
  invoke(Ltext_counts)
  invoke(Lcopy_text)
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

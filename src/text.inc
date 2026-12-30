// The forms of strings. Text is WTF-8, with U+0000 as C0 80.
//
// A tagged string points STR_HEAD bytes behind the start of its cell, to a
// word with its counts: the bytes in the low half, the UTF-16 units above
// them, and flags for a trailing high surrogate (bit 61) and a leading low
// one (bit 62). Text is ASCII if both counts are equal.
//   flat  The text follows the counts, and a NUL for the users of C strings.
//   node  Bit 47 is set. STR_DATA has the address of the text, or zero in a
//         rope of STR_LEFT and STR_RIGHT. STR_SPAN means that the text belongs
//         to another string: it has no counts of its own and no NUL.
// A high surrogate never meets a low one, not even inside a rope.
// Scratch text on the linear heap has no counts. Only tagged text needs them.

// Count the units of text.
// In: A = text, B = its bytes
// Out: B = its counts
// Clobbers: C, D, E, x16, vector registers
// Preserves: A, F, G, H, T, P, K, J, S, R
Ltext_counts:
  mov C,A
  plus(C,B)
#ifdef __aarch64__
  cmp B,16
  lo 3f
  ldur q0,[C,-16]
  mov D,A
  sub E,C,16
1:
  ldr q1,[D],16
  orr v0.16b,v0.16b,v1.16b
  cmp D,E
  ls 1b
  umaxv b0,v0.16b
  fmov we,s0
  tbnz E,7,6f
2:
  orr B,B,B,lsl 32
  ret
3:
  cbz B,2b
  cmp B,8
  lo 4f
  ldr D,[A]
  ldur E,[C,-8]
  b 5f
4:
  cmp B,4
  lo 41f
  ldr wd,[A]
  ldur we,[C,-4]
  b 5f
41:
  ldrb wd,[A]
  ldurb we,[C,-1]
  orr D,D,E
  lsr E,B,1
  ldrb we,[A,E]
5:
  orr D,D,E
  tst D,0x8080808080808080
  eq 2b
#else
  cmp B,16
  jb 3f
  movdqu xmm0,[C-16]
  mov D,A
1:
  movdqu xmm1,[D]
  por xmm0,xmm1
  add D,16
  lea E,[D+16]
  cmp E,C
  jbe 1b
  pmovmskb E,xmm0
  test E,E
  jnz 6f
2:
  mov D,B
  shl D,32
  or B,D
  ret
3:
  test B,B
  jz 2b
  cmp B,8
  jb 4f
  mov D,[A]
  or D,[C-8]
  jmp 5f
4:
  cmp B,4
  jb 41f
  mov ecx,[A]
  or ecx,[C-4]
  jmp 5f
41:
  movzx ecx,byte ptr [A]
  movzx r8d,byte ptr [C-1]
  or ecx,r8d
  mov E,B
  shr E,1
  movzx r8d,byte ptr [A+E]
  or ecx,r8d
5:
  mov E,0x8080808080808080
  test D,E
  jz 2b
#endif
6:
  entry
  keep(F,G)
  mov D,A
  imm(E,0)
  unit_masks
7:
  mov F,C
  minus(F,D)
  cmp F,16
  lo 8f
#ifdef __aarch64__
  ldr q0,[D],16
#else
  movdqu xmm0,[D]
  add D,16
#endif
  count_units F
  plus(E,F)
  jump 7b
8:
  cmp D,C
  hs 9f
  byte(f,D,0)
  plus(D,1)
  cmp F,128
  lo 81f
  cmp F,192
  lo 8b
  cmp F,240
  lo 81f
  plus(E,1)
81:
  plus(E,1)
  jump 8b
9:
  mov F,E
  shlq(F,32)
  invoke(Lstring_edges)
  shlq(C,61)
  bits(B,F)
  bits(B,C)
  take(F,G)
  leave

// Find the surrogates at the ends of text.
// In: A = text, B = its bytes in the low half
// Out: C = 1 for a trailing high one + 2 for a leading low one
// Clobbers: D, E
Lstring_edges:
  imm(C,0)
  mov D,B
  low32 D
  cmp D,3
  lo 3f
  plus(D,A)
  byte(e,A,0)
  cmp E,237
  ne 2f
  byte(e,A,1)
  cmp E,0xb0
  lo 2f
  imm(C,2)
2:
  byte(e,D,-3)
  cmp E,237
  ne 3f
  byte(e,D,-2)
  minus(E,0xa0)
  cmp E,15
  hi 3f
  bits(C,1)
3:
  ret

// The same for text up to a NUL.
// In: A = NUL-terminated text
// Out: B = its counts
// Clobbers: C, D, E, x16, vector registers
// Preserves: A, F, G, H, T, P, K, J, S, R
Ltext_measure:
#ifdef __aarch64__
  // Aligned blocks stay in the page.
  and D,A,-16
  ldr q0,[D]
  cmeq v1.16b,v0.16b,0
  shrn v1.8b,v1.8h,4
  fmov E,d1
  lsl C,A,2
  lsr E,E,C
  cbnz E,2f
1:
  ldr q0,[D,16]!
  cmeq v1.16b,v0.16b,0
  shrn v1.8b,v1.8h,4
  fmov E,d1
  cbz E,1b
  rbit E,E
  clz E,E
  add D,D,E,lsr 2
  sub B,D,A
  b Ltext_counts
2:
  rbit E,E
  clz E,E
  lsr B,E,2
  b Ltext_counts
#else
  mov C,A
  and C,-16
  pxor xmm1,xmm1
  pcmpeqb xmm1,[C]
  pmovmskb r8d,xmm1
  mov ecx,eax
  and ecx,15
  shr r8d,cl
  test r8d,r8d
  jnz 2f
1:
  add C,16
  pxor xmm1,xmm1
  pcmpeqb xmm1,[C]
  pmovmskb r8d,xmm1
  test r8d,r8d
  jz 1b
  bsf r8d,r8d
  lea B,[C+E]
  sub B,A
  jmp Ltext_counts
2:
  bsf r8d,r8d
  mov B,E
  jmp Ltext_counts
#endif

// Set the counts of new text in its cell.
// In: A = NUL-terminated text with room for the counts before it
// Clobbers: B, C, D, E, x16, vector registers
// Preserves: A, F, G, H, T, P, K, J, S, R
Ltext_seal:
  entry
  invoke(Ltext_measure)
  st(B,A,STR_COUNTS)
  leave

// Allocate a flat string without counts and text.
// In: C = bytes of the text
// Out: C = address for the text, with a NUL at its end
// Clobbers: none
// Preserves: all other registers
Ltext_cell:
  entry
  mov R,C
  plus(C,STR_HEAD+1)
  invoke(Lallocate_text)
  plus(C,STR_HEAD)
  plus(R,C)
  mask(R,-8)
  clear_words R,1
  leave

// Copy exactly D bytes from A to C. They do not overlap.
// Clobbers: A, B, D, E, F, v0, v1
// Preserves: C, G, H, T, P, K, J, S, R
Lbytes_copy:
#ifdef __aarch64__
  add E,A,D
  add F,C,D
  cmp D,16
  lo 3f
  ldur q1,[E,-16]
  mov B,C
  sub D,D,16
1:
  ldr q0,[A],16
  str q0,[B],16
  subs D,D,16
  b.HI 1b
  stur q1,[F,-16]
  ret
3:
  tbz D,3,4f
  ldr A,[A]
  ldur E,[E,-8]
  str A,[C]
  stur E,[F,-8]
  ret
4:
  tbz D,2,5f
  ldr wa,[A]
  ldur we,[E,-4]
  str wa,[C]
  stur we,[F,-4]
  ret
5:
  cbz D,6f
  lsr B,D,1
  ldrb wd,[A]
  ldrb wa,[A,B]
  ldurb we,[E,-1]
  strb wd,[C]
  strb wa,[C,B]
  sturb we,[F,-1]
6:
  ret
#else
  lea E,[A+D]
  lea F,[C+D]
  cmp D,16
  jb 3f
  movdqu xmm1,[E-16]
  mov B,C
  sub D,16
1:
  movdqu xmm0,[A]
  movdqu [B],xmm0
  add A,16
  add B,16
  sub D,16
  ja 1b
  movdqu [F-16],xmm1
  ret
3:
  cmp D,8
  jb 4f
  mov A,[A]
  mov E,[E-8]
  mov [C],A
  mov [F-8],E
  ret
4:
  cmp D,4
  jb 5f
  mov eax,[A]
  mov r8d,[E-4]
  mov [C],eax
  mov [F-4],r8d
  ret
5:
  test D,D
  jz 6f
  mov B,D
  shr B,1
  movzx ecx,byte ptr [A]
  movzx r8d,byte ptr [E-1]
  movzx eax,byte ptr [A+B]
  mov [C],cl
  mov [C+B],al
  mov [F-1],r8b
6:
  ret
#endif

// Copy text to a new flat string.
// In: A = text, B = its counts
// Out: A = tagged string
// Clobbers: B, C, D, E, F, v0, v1
// Preserves: G, H, T, P, K, J, S, R
Lcopy_text:
  entry
  mov R,A
  mov C,B
  low32 C
  mov D,C
  invoke(Ltext_cell)
  forget_span B
  st(B,C,STR_COUNTS)
  mov A,R
  invoke(Lbytes_copy)
  imm(A,StrTag)
  bits(A,C)
  leave

// Make a flat string of text just built at the end of the linear heap.
// In: A = NUL-terminated text. The heap top is its end.
// Out: A = the text with counts, in the pool if it is open
// Clobbers: x16, vector registers
// Preserves: all other registers
Lpool_string:
  entry
  keep(B,C)
  keep(D,E)
  keep(F,G)
  keep(H,T)
  mov R,A
  ld(C,S,HEAP)
  ld(D,S,POOL_AT)
  mov E,C
  minus(E,A)
  cmp C,D
  lo 2f
  imm(D,POOL_LIMIT)
  cmp E,D
  hi 2f
  st(A,S,HEAP)
  mov C,E
  plus(C,STR_HEAD)
  invoke(Lallocate_text)
  mov A,C
  jump 3f
2:
  // Make room for the counts in place.
  mov D,S
  plus(D,SCRIPT_SIZE)
  plus(C,STR_HEAD)
  cmp C,D
  hi Lthrow_limit
  st(C,S,HEAP)
3:
  // In a full pool the copy can overlap the scratch.
  plus(A,STR_HEAD)
  mov B,R
  mov C,E
  cmp C,32
  hi 4f
#ifdef __aarch64__
  ldp q0,q1,[B]
  cmp C,24
  hi 31f
  str q0,[A]
  str d1,[A,16]
  b 5f
31:
  stp q0,q1,[A]
#else
  cmp C,24
  ja 31f
  movdqu xmm0,[B]
  movq xmm1,[B+16]
  movdqu [A],xmm0
  movq [A+16],xmm1
  jmp 5f
31:
  movdqu xmm0,[B]
  movdqu xmm1,[B+16]
  movdqu [A],xmm0
  movdqu [A+16],xmm1
#endif
  jump 5f
4:
  mov R,A
  system(memmove)
  mov A,R
5:
  invoke(Ltext_seal)
  take(H,T)
  take(F,G)
  take(D,E)
  take(B,C)
  leave

// Make a string of NUL-terminated text that can be anywhere.
// In: A = text
// Out: A = tagged string
// Clobbers: x16, vector registers
// Preserves: all other registers
Lcopy_cstring:
  entry
  keep(B,C)
  keep(D,E)
  keep(F,G)
  invoke(Ltext_measure)
  invoke(Lcopy_text)
  take(F,G)
  take(D,E)
  take(B,C)
  leave

// Return the raw text A as a string. It can be anywhere.
Lreturn_text:
  invoke(Lcopy_cstring)
  leave

// Make a string of a name. Those in tables of the engine have no counts, and
// neither have the keys of an index run, which end at a multiple of 8 in the pool.
// In: A = raw name, or a tagged string or symbol to keep
// Out: A = tagged string
// Clobbers: x16, vector registers
// Preserves: all other registers
Lkey_value:
  entry
#ifdef __aarch64__
  ldr R,[S,POOL_START]
  sub R,A,R
  tst A,7
  ccmp R,SCRIPT_SIZE,2,NE
  lo 2f
  far_addr R,Lengine_start
  far_addr x16,Lengine_end
  cmp A,R
  ccmp A,x16,2,HS
#else
  test A,7
  jz 3f
  mov R,A
  sub R,[S+POOL_START]
  cmp R,SCRIPT_BYTES
  jb 2f
3:
  addr(R,Lengine_start)
  cmp A,R
  jb 1f
  addr(R,Lengine_end)
  cmp A,R
#endif
  lo 2f
1:
  imm(R,StrTag)
  bits(A,R)
  leave
2:
  invoke(Lcopy_cstring)
  leave

#ifdef LJS_TEXT_CHECK
// Trap if B is not the counts of the text A. Preserves all registers.
Ltext_audit:
#ifdef __aarch64__
  stp q0,q1,[sp,-80]!
  stp q2,q3,[sp,32]
  str q4,[sp,64]
  stp x16,xzr,[sp,-16]!
#else
  sub SP,80
  movdqu [SP],xmm0
  movdqu [SP+16],xmm1
  movdqu [SP+32],xmm2
  movdqu [SP+48],xmm3
  movdqu [SP+64],xmm4
#endif
  entry
  keep(A,B)
  keep(C,D)
  keep(E,F)
  mov R,B
  shlq(B,32)
  shrq(B,32)
  invoke(Ltext_counts)
  cmp B,R
  eq 1f
#ifdef __aarch64__
  brk 77
#else
  ud2
#endif
1:
  take(E,F)
  take(C,D)
  take(A,B)
#ifdef __aarch64__
  take(R,x30)
  ldr x16,[sp],16
  ldr q4,[sp,64]
  ldp q2,q3,[sp,32]
  ldp q0,q1,[sp],80
#else
  pop R
  movdqu xmm0,[SP]
  movdqu xmm1,[SP+16]
  movdqu xmm2,[SP+32]
  movdqu xmm3,[SP+48]
  movdqu xmm4,[SP+64]
  lea SP,[SP+80]
#endif
  ret
#endif

// Find the text of any string. A rope gets one.
// In: A = tagged string
// Out: A = text, B = its counts
// Clobbers: x16
// Preserves: all other registers
Ltext_span:
#ifdef __aarch64__
  tbnz A,47,1f
  and A,A,0xffffffffffff
  ldur B,[A,STR_COUNTS]
#ifdef LJS_TEXT_CHECK
  b Ltext_audited
#endif
  ret
1:
  and A,A,0x7fffffffffff
  ldur B,[A,STR_COUNTS]
  ldr x16,[A,STR_DATA]
  cbz x16,Ltext_flatten
  forget_span B
  mov A,x16
#ifdef LJS_TEXT_CHECK
Ltext_audited:
  keep(A,x30)
  bl Ltext_audit
  take(A,x30)
#endif
  ret
#else
  bt A,47
  jc 1f
  untag A
  mov B,[A+STR_COUNTS]
#ifdef LJS_TEXT_CHECK
  call Ltext_audit
#endif
  ret
1:
  rope_node A
  cmp qword ptr [A+STR_DATA],0
  je Ltext_flatten
  mov B,[A+STR_COUNTS]
  forget_span B
  mov A,[A+STR_DATA]
#ifdef LJS_TEXT_CHECK
  call Ltext_audit
#endif
  ret
#endif

// Give a rope its text. A rope that extends the last text flattened behind
// spare room takes that room, so a string can grow and be read in turn.
// In: A = raw node of a rope
// Out: A = text, B = its counts
// Clobbers: x9-x17, vector registers
// Preserves: all other registers
Ltext_flatten:
  entry
  keep(C,D)
  keep(E,F)
  keep(G,H)
  keep(T,T)
  mov R,A
  ld(G,R,STR_COUNTS)
  mov H,G
  low32 H
  imm(T,0)
  // Find the text that the rope starts with.
  mov E,R
1:
  ld(E,E,STR_LEFT)
  if_rope E,2f
  jump 4f
2:
  rope_node E
  ld(A,E,STR_DATA)
  jz(A,1b)
  ld32(b,E,STR_COUNTS)
  mov D,A
  plus(D,B)
  ld(C,S,GROW_TOP)
  cmp C,D
  ne 3f
  mov D,A
  plus(D,H)
  ld(C,S,GROW_LIMIT)
  cmp D,C
  ls 5f
3:
  // It grew since its last read. Expect that again.
  shlq(B,1)
  cmp B,H
  lo 4f
  cmp H,ROPE_MIN
  lo 4f
  imm(C,POOL_LIMIT/2-64)
  cmp H,C
  hs 4f
  mov T,H
4:
  mov C,H
  plus(C,T)
  invoke(Ltext_cell)
  mov A,C
  mov D,A
  plus(D,H)
  jz(T,6f)
  mov C,D
  plus(C,T)
  st(C,S,GROW_LIMIT)
5:
  imm(T,1)
  st(D,S,GROW_TOP)
6:
  // D is the end of the text at A. T tells if it has spare room.
  keep(A,T)
  mov A,R
  node_tag B
  bits(A,B)
  invoke(Lrope_fill)
  ld(A,SP,0)
  // A large child can share the text instead of walking its tree again.
  imm(F,0)
  ld(B,R,STR_LEFT)
  imm(G,0)
7:
  if_rope B,71f
  jump 72f
71:
  rope_node B
  ld(D,B,STR_DATA)
  jnz(D,72f)
  ld32(e,B,STR_COUNTS)
  mov D,E
  shlq(D,1)
  cmp D,H
  lo 72f
  jz(G,73f)
  mov F,H
  minus(F,E)
73:
  plus(A,F)
  imm(D,0)
  st(A,B,STR_DATA)
  st(D,B,STR_LEFT)
  st(D,B,STR_RIGHT)
  ld(D,B,STR_COUNTS)
  imm(E,STR_SPAN)
  bits(D,E)
  st(D,B,STR_COUNTS)
  jump 74f
72:
  jnz(G,74f)
  ld(B,R,STR_RIGHT)
  imm(G,1)
  jump 7b
74:
  take(A,T)
  ld(B,R,STR_COUNTS)
  jz(T,75f)
  imm(D,STR_SPAN)
  mov E,B
  bits(E,D)
  jump 8f
75:
  mov E,B
  st(B,A,STR_COUNTS)
8:
  st(E,R,STR_COUNTS)
  st(A,R,STR_DATA)
  imm(D,0)
  st(D,R,STR_LEFT)
  st(D,R,STR_RIGHT)
  take(T,C)
  take(G,H)
  take(E,F)
  take(C,D)
  leave

// Write the text of string A so that it ends at D. Text that is there already
// stays.
// Clobbers: A-H, T, v0, v1
// Preserves: P, K, J, S, R
Lrope_fill:
  entry
  mov R,D
1:
  if_rope A,2f
  untag A
  ld32(b,A,STR_COUNTS)
  jump 5f
2:
  mov E,A
  rope_node E
  ld32(b,E,STR_COUNTS)
  ld(A,E,STR_DATA)
  jnz(A,5f)
  ld(C,E,STR_RIGHT)
  mov F,C
  rope_node F
  ld32(f,F,STR_COUNTS)
  ld(A,E,STR_LEFT)
  minus(B,F)
  // Recurse into the shorter side and continue with the longer one.
  cmp F,B
  hi 3f
  keep(A,F)
  mov A,C
  mov D,R
  invoke(Lrope_fill)
  take(A,F)
  minus(R,F)
  jump 1b
3:
  keep(C,C)
  mov D,R
  minus(D,F)
  invoke(Lrope_fill)
  take(A,C)
  jump 1b
5:
  mov C,R
  minus(C,B)
  cmp A,C
  eq 6f
  mov D,B
  invoke(Lbytes_copy)
6:
  leave

// Replace a node by a flat string.
// In: A = tagged string
// Out: A = tagged flat string
// Clobbers: x9-x17, vector registers
// Preserves: all other registers
Lflatten:
#ifdef __aarch64__
  rope_test A,x16
  ne 9f
#else
  push C
  rope_test A,C
  pop C
  jne 9f
#endif
  entry
  keep(B,C)
  mov R,A
  rope_node R
  ld(A,R,STR_DATA)
  jnz(A,1f)
  mov A,R
  invoke(Ltext_flatten)
1:
  ld(B,R,STR_COUNTS)
  cmp B,0
  gev 2f
  // Text of another string needs a copy with its own counts.
  keep(D,E)
  keep(F,F)
  invoke(Lcopy_text)
  untag A
  take(F,D)
  take(D,E)
  st(A,R,STR_DATA)
  ld(B,A,STR_COUNTS)
  st(B,R,STR_COUNTS)
2:
  take(B,C)
  imm(R,StrTag)
  bits(A,R)
  leave
9:
  ret

// Positions in text. An index counts UTF-16 units. In ASCII text it is the
// offset of a byte. Other text is walked from its start, its end or the last
// position used in it, whichever is closest.

// Move A over E units of text that has at least as many.
// In: A = first byte of a character, E = units
// Out: A = character with the unit, E = 1 if it is the second half of a pair,
//   and A is the end of the pair then, else 0
// Clobbers: G, vector registers
Ltext_advance:
  unit_masks
1:
  // The last byte of a block can start a pair of units.
  cmp E,17
  lo 4f
#ifdef __aarch64__
  ldr q0,[A],16
#else
  movdqu xmm0,[A]
  add A,16
#endif
  count_units G
  minus(E,G)
5:
  // The block can end inside a character that it already counts.
  byte(g,A,0)
  mask(G,0xc0)
  cmp G,0x80
  ne 1b
  plus(A,1)
  jump 5b
3:
  // Eight ASCII characters. The text has at least as many bytes as units.
  ld(G,A,0)
#ifdef __aarch64__
  tst G,0x8080808080808080
  ne 6f
#else
  push F
  mov F,0x8080808080808080
  test G,F
  pop F
  jnz 6f
#endif
  plus(A,8)
  minus(E,8)
4:
  cmp E,8
  hs 3b
6:
  jz(E,2f)
  byte(g,A,0)
  plus(A,1)
  minus(E,1)
  cmp G,128
  lo 6b
  plus(A,1)
  cmp G,224
  lo 4b
  plus(A,1)
  cmp G,240
  lo 4b
  plus(A,1)
  jz(E,7f)
  minus(E,1)
  jump 4b
7:
  imm(E,1)
2:
  ret

// Move A back over E units in the same way. A split pair leaves A at its start
// and E = 1.
// Clobbers: G, vector registers
Ltext_retreat:
  unit_masks
  jump 4f
5:
  // Characters that start before the block are not in its count.
  minus(A,16)
#ifdef __aarch64__
  ldr q0,[A]
#else
  movdqu xmm0,[A]
#endif
  count_units G
  minus(E,G)
4:
  cmp E,18
  hs 5b
3:
  cmp E,8
  lo 6f
  ld(G,A,-8)
#ifdef __aarch64__
  tst G,0x8080808080808080
  ne 6f
#else
  push F
  mov F,0x8080808080808080
  test G,F
  pop F
  jnz 6f
#endif
  minus(A,8)
  minus(E,8)
  jump 3b
6:
  jz(E,2f)
1:
  minus(A,1)
  byte(g,A,0)
  cmp G,128
  lo 7f
  cmp G,192
  lo 1b
  cmp G,240
  lo 7f
  cmp E,1
  eq 2f
  minus(E,1)
7:
  minus(E,1)
  jump 6b
2:
  ret

// Find a unit. Remember the place in text that is not ASCII.
// In: A = text, B = its counts, D = index, at most the number of units
// Out: A = character with the unit, E = 1 if it is the second half, else 0
// Clobbers: C, F, G, H, T, x16, vector registers
// Preserves: B, D, P, K, J, S, R
Ltext_seek:
  mov E,B
  shrq(E,32)
  xorq(E,B)
  low32 E
  jnz(E,1f)
  plus(A,D)
  ret
2:
  // The end of the text
  mov C,B
  low32 C
  plus(A,C)
3:
  imm(E,0)
  ret
1:
  // Both ends are known, and the last place stays.
  jz(D,3b)
  mov H,B
  shlq(H,3)
  shrq(H,35)
  cmp D,H
  eq 2b
  cmp H,STRING_CURSOR_MIN
  lo 1f
  text_row T,A,G
  ld(G,T,16)
  row_marks G
  jz(G,1f)
  mov E,D
  shrq(E,MARK_SHIFT)
  plus(E,1)
  ld32(c,G,0)
  cmp E,C
  hs 1f
  shlq(E,2)
  plus(E,G)
  ld32(c,E,0)
  ld32(h,E,4)
  minus(H,C)
  cmp H,2*MARK_UNITS
  ne 1f
  // As many bytes as units: this part is ASCII.
  shrq(C,1)
  plus(A,C)
  mov E,D
  mask(E,MARK_UNITS-1)
  plus(A,E)
  imm(E,0)
  ret
1:
  entry
  keep(B,D)
  mov C,A
  mov R,B
  shlq(R,3)
  shrq(R,35)
  // C = text, R = its units, F = place to start from, H = units before it
  imm(H,0)
  mov F,A
  cmp R,STRING_CURSOR_MIN
  lo 3f
  text_row T,A,G
  ld(G,T,16)
  mov E,G
  row_marks E
  jnz(E,34f)
  // Mark the text once the places looked for in it pay for that.
  imm(F,1<<ROW_CREDIT)
  plus(G,F)
  st(G,T,16)
  shrq(G,ROW_CREDIT)
  cmp G,READ_CREDIT_MIN
  lo 34f
  cmp G,0xf000
  hs 33f
  shlq(G,READ_CREDIT_SHIFT)
  mov E,B
  low32 E
  cmp G,E
  hs 33f
34:
  mov F,C
  ld(H,T,8)
  mov G,H
  shrq(G,32)
  plus(F,G)
  low32 H
  mov E,D
  minus(E,H)
  plus(E,MARK_UNITS)
  cmp E,2*MARK_UNITS
  ls 4f
  ld(G,T,16)
  row_marks G
  jz(G,2f)
  ld32(a,G,0)
  mov E,D
  shrq(E,MARK_SHIFT)
  cmp E,A
  hs 2f
1:
  // Start from the mark E of the text.
  mov H,E
  shlq(H,MARK_SHIFT)
  shlq(E,2)
  plus(E,G)
  ld32(e,E,4)
  mov F,E
  mask(E,1)
  minus(H,E)
  shrq(F,1)
  plus(F,C)
  jump 4f
2:
  // Without marks, start from the closest of the last place and both ends.
  mov E,D
  shlq(E,1)
  cmp E,H
  hs 3f
  imm(H,0)
  mov F,C
3:
  mov G,R
  minus(G,D)
  mov A,D
  minus(A,H)
  cmp A,0
  negv 31f
  cmp G,A
  hs 32f
  mov H,R
  low32 B
  mov F,C
  plus(F,B)
  mov A,G
  jump 32f
31:
  mov A,H
  minus(A,D)
32:
  // A walk pays for the marks by its length.
  shrq(A,READ_CREDIT_SHIFT)
  jz(A,4f)
  ld(G,T,16)
  mov E,G
  shrq(E,ROW_CREDIT)
  plus(A,E)
  cmp A,0xf000
  hs 33f
  row_marks G
  mov E,A
  shlq(E,ROW_CREDIT)
  bits(G,E)
  st(G,T,16)
  cmp A,READ_CREDIT_MIN
  lo 4f
  shlq(A,READ_CREDIT_SHIFT)
  cmp A,R
  lo 4f
33:
  invoke(Lmark_text)
  mov E,D
  shrq(E,MARK_SHIFT)
  // The end of the text can be behind the last mark.
  ld32(a,G,0)
  cmp E,A
  lo 1b
  mov E,A
  minus(E,1)
  jump 1b
4:
  cmp D,H
  lo 5f
  mov E,D
  minus(E,H)
  mov A,F
  invoke(Ltext_advance)
  // The row has the start of the character.
  mov G,E
  shlq(G,2)
  minus(A,G)
  jump 6f
5:
  mov E,H
  minus(E,D)
  mov A,F
  invoke(Ltext_retreat)
6:
  // An append can change the character at the end of the text.
  cmp D,R
  hs 7f
  cmp R,STRING_CURSOR_MIN
  lo 7f
  mov F,A
  minus(F,C)
  shlq(F,32)
  plus(F,D)
  minus(F,E)
  st(F,T,8)
7:
  take(B,D)
  leave

// Mark each 64th unit of text.
// In: C = text, R = its units, T = its row
// Out: G = marks
// Clobbers: A, E, vector registers
// Preserves: B, C, D, F, H, T, P, K, J, S, R
Lmark_text:
  entry
  keep(C,D)
  keep(F,H)
  mov A,C
  mov D,C
  mov H,R
  plus(H,MARK_UNITS-1)
  shrq(H,MARK_SHIFT)
  mov C,H
  shlq(C,2)
  plus(C,4)
  invoke(Lallocate_text)
  st(C,T,16)
  st32(h,C,0)
  mov F,C
  plus(F,4)
  imm(E,0)
1:
  // A = character, or the end of a pair and E = 1 for its second half
  mov G,E
  shlq(G,2)
  mov C,A
  minus(C,G)
  minus(C,D)
  shlq(C,1)
  bits(C,E)
  st32(c,F,0)
  plus(F,4)
  minus(H,1)
  jz(H,2f)
  mov C,E
  imm(E,MARK_UNITS)
  minus(E,C)
  invoke(Ltext_advance)
  jump 1b
2:
  ld(G,T,16)
  take(F,H)
  take(C,D)
  leave

// Remember a place in text that is not ASCII.
// In: A = text, B = place before its end, H = units before it
// Clobbers: F, G, T, x16
Ltext_mark:
  cmp H,STRING_CURSOR_MIN
  lo 1f
  text_row T,A,G
  mov F,B
  minus(F,A)
  shlq(F,32)
  plus(F,H)
  st(F,T,8)
1:
  ret

// Read the unit at an index.
// In: A = text, B = its counts, D = index below the number of units
// Out: A = unit
// Clobbers: C, E, F, G, H, T, vector registers
// Preserves: B, D, P, K, J, S, R
Ltext_unit:
  mov E,B
  shrq(E,32)
  xorq(E,B)
  low32 E
  jnz(E,1f)
  plus(A,D)
  byte(a,A,0)
  ret
1:
  text_entry C,A
  ld(E,C,0)
  cmp E,A
  ne 2f
  ld(E,C,TEXT_UNITS_COUNT)
  cmp D,E
  hs 2f
  ld(E,C,TEXT_UNITS_DATA)
  mov F,E
  plus(F,D)
  mov C,E
  mask(C,1)
  jz(C,3f)
  byte(a,F,0)
  ret
3:
  plus(F,D)
  read16(a,F)
  ret
2:
  entry
  text_row T,A,G
  ld(G,T,16)
  mov E,G
  shrq(E,ROW_CREDIT)
  plus(E,1)
  cmp E,READ_CREDIT_MIN
  lo 4f
  cmp E,0xf000
  hs 5f
  mov F,E
  shlq(F,READ_CREDIT_SHIFT)
  mov H,B
  low32 H
  cmp F,H
  hs 5f
4:
  imm(F,1<<ROW_CREDIT)
  plus(G,F)
  st(G,T,16)
  invoke(Ltext_seek)
  mov G,E
  invoke(Ltext_decode)
  mov C,E
  shrq(C,16)
  jz(C,6f)
  jnz(G,7f)
  // The high half: 0xd800 + ((code - 0x10000) >> 10)
  shrq(E,10)
  imm(C,0xd7c0)
  plus(E,C)
  jump 6f
7:
  mask(E,1023)
  imm(C,0xdc00)
  bits(E,C)
6:
  mov A,E
  leave
5:
  row_marks G
  st(G,T,16)
  keep(D,D)
  invoke(Ltext_decoded)
  take(D,C)
  invoke(Ltext_unit)
  leave

// Decode a text for reads by index. Do nothing if there is no room.
// In: A = text, B = its counts
// Out: an entry of TEXT_UNITS
// Clobbers: C, D, E, F, G, H, T, vector registers
// Preserves: A, B, P, K, J, S, R
Ltext_decoded:
  entry
  mov R,A
  keep(A,B)
  invoke(Lshared_units)
  ld(C,SP,8)
  text_units E,C
  jz(A,1f)
  // The text can have grown since then.
  cmp B,E
  hs 5f
1:
  shlq(E,1)
  // The decoder leaves the top of the heap alone if H is above it.
  ld(H,S,HEAP)
  keep(H,H)
  plus(H,8)
  mov C,H
  plus(C,E)
  plus(C,4)
  mov D,S
  plus(D,SCRIPT_SIZE)
  minus(D,64)
  cmp C,D
  hs 7f
  mov B,R
  mov D,H
  keep(E,E)
  invoke(Lstring_decode_bytes)
  take(E,F)
  mov F,H
  plus(F,E)
  // It can write one character more.
  clear_words F,2
  mov D,H
#ifdef __aarch64__
  movi v0.16b,0
1:
  ldr q1,[D],16
  orr v0.16b,v0.16b,v1.16b
  cmp D,F
  b.LO 1b
  umaxv h0,v0.8h
  fmov wc,s0
  tst wc,0xff00
  b.NE 3f
  mov D,H
  add C,H,1
2:
  ldp q0,q1,[D],32
  uzp1 v0.16b,v0.16b,v1.16b
  str q0,[C],16
  cmp D,F
  b.LO 2b
#else
  pxor xmm0,xmm0
1:
  movdqu xmm1,[D]
  por xmm0,xmm1
  add D,16
  cmp D,F
  jb 1b
  psrlw xmm0,8
  pxor xmm1,xmm1
  pcmpeqw xmm0,xmm1
  pmovmskb edx,xmm0
  cmp edx,0xffff
  jne 3f
  mov D,H
  lea C,[H+1]
2:
  movdqu xmm0,[D]
  movdqu xmm1,[D+16]
  packuswb xmm0,xmm1
  movdqu [C],xmm0
  add D,32
  add C,16
  cmp D,F
  jb 2b
#endif
  mov D,E
  shrq(D,1)
  plus(D,H)
  plus(D,1)
  imm(G,1)
  jump 4f
3:
  mov D,F
  imm(G,0)
4:
  st(D,S,HEAP)
  mov A,H
  invoke(Lpool_bytes)
  take(H,F)
  st(H,S,HEAP)
  ld(D,S,POOL_MARK)
  cmp A,D
  hs 6f
  plus(A,G)
  jnz(G,5f)
  // Share units of 16 bits with regular expressions. They expect the whole text.
  ld(B,SP,8)
  mov C,R
  mov D,B
  low32 D
  plus(C,D)
  byte(d,C,0)
  jnz(D,5f)
  text_units D,B
  mov B,D
  mov F,R
  invoke(Lshare_units)
5:
  text_entry T,R
  st(R,T,0)
  st(A,T,TEXT_UNITS_DATA)
  ld(B,SP,8)
  text_units D,B
  st(D,T,TEXT_UNITS_COUNT)
6:
  take(A,B)
  leave
7:
  take(H,F)
  jump 6b

// Decode the character at A.
// Out: A = next character, E = code point or lone surrogate
// Clobbers: F
// Preserves: B, C, D, G, H, T, P, K, J, S, R
Ltext_decode:
  byte(e,A,0)
  plus(A,1)
  cmp E,128
  lo 9f
  byte(f,A,0)
  plus(A,1)
  mask(F,63)
  cmp E,224
  hs 1f
  mask(E,31)
  jump 8f
1:
  cmp E,240
  hs 2f
  mask(E,15)
  jump 7f
2:
  mask(E,7)
  shlq(E,6)
  bits(E,F)
  byte(f,A,0)
  plus(A,1)
  mask(F,63)
7:
  shlq(E,6)
  bits(E,F)
  byte(f,A,0)
  plus(A,1)
  mask(F,63)
8:
  shlq(E,6)
  bits(E,F)
9:
  ret

// Get the string of a range of units. Long text stays where it is.
// In: A = tagged string, D = start, C = end, D <= C <= number of units
// Out: A = tagged string
// Clobbers: B, C, D, E, F, G, H, T, vector registers
// Preserves: P, K, J, S, R
Ltext_slice:
  entry
  mov R,A
  invoke(Ltext_span)
  mov E,B
  shlq(E,3)
  shrq(E,35)
  mov F,C
  minus(F,D)
  cmp F,E
  eq 8f
  jz(F,Ltext_empty)
  low32 B
  cmp E,B
  ne 1f
  plus(A,D)
  mov B,F
  shlq(F,32)
  bits(B,F)
  jump Ltext_sliced
8:
  mov A,R
  leave
1:
  // Find the bytes. Surrogates of split pairs go in front and behind.
  keep(F,F)
  keep(A,B)
  shlq(E,32)
  bits(E,B)
  mov B,E
  keep(C,D)
  invoke(Ltext_seek)
  imm(R,0)
  jz(E,2f)
  invoke(Ltext_decode)
  mask(E,1023)
  imm(R,0xdc00)
  bits(R,E)
2:
  // Seek the end from here.
  take(C,D)
  keep(R,A)
  mov E,A
  ld(A,SP,16)
  mov D,C
  invoke(Ltext_seek)
  imm(R,0)
  jz(E,3f)
  mov C,A
  invoke(Ltext_decode)
  mov A,C
  shrq(E,10)
  imm(R,0xd7c0)
  plus(R,E)
3:
  take(D,C)
  plus(SP,16)
  // D = low half or 0, C = start, A = end, R = high half or 0
  mov B,A
  minus(B,C)
  mov A,C
  take(F,G)
  mov C,D
  bits(C,R)
  jnz(C,4f)
  invoke(Lstring_edges)
  shlq(C,61)
  shlq(F,32)
  bits(B,F)
  bits(B,C)
  jump Ltext_sliced
4:
  keep(D,A)
  invoke(Ltext_piece)
  take(D,E)
  jz(D,5f)
  mov B,A
  mov A,D
  invoke(Lunit_pair)
5:
  jz(R,6f)
  mov B,A
  mov A,R
  // The unit comes last here.
  keep(B,B)
  invoke(Lunit_string)
  mov B,A
  take(A,C)
  invoke(Lconcat_pair)
6:
  leave
Lunit_result:
  invoke(Lunit_string)
  leave
Ltext_empty:
  addr(A,Lempty)
  jump Lreturn_string

// Get the string of a unit A followed by the string B.
Lunit_pair:
  entry
  keep(B,B)
  invoke(Lunit_string)
  take(B,C)
  invoke(Lconcat_pair)
  leave

// Get the string of text that can stay part of another string.
// In: A = text, B = its bytes for Ltext_piece or its counts for Ltext_view
// Out: A = tagged string
// Clobbers: B, C, D, E, F, G, vector registers
// Preserves: H, T, P, K, J, S, R
Ltext_piece:
  entry
  invoke(Ltext_counts)
  jump Ltext_sliced
Ltext_view:
  entry
Ltext_sliced:
  mov C,B
  low32 C
  cmp C,SPAN_MIN
  hs 2f
  cmp C,2
  hi 1f
  jz(C,Ltext_empty)
  // Characters up to U+00FF share their strings.
  byte(d,A,0)
  cmp C,1
  eq 3f
  cmp D,196
  hs 1f
  cmp D,128
  lo 1f
  byte(e,A,1)
  mask(E,63)
  shlq(D,6)
  mask(D,0xc0)
  bits(D,E)
  cmp D,0
  eq 1f
3:
  mov A,D
  jump Lascii_char
1:
  invoke(Lcopy_text)
  leave
2:
  // Scratch on the linear heap does not stay.
  ld(D,S,POOL_START)
  imm(E,POOL_SPACE)
  plus(D,E)
  cmp A,D
  lo 4f
  mov D,A
  minus(D,S)
  cmp D,SCRIPT_SIZE
  lo 1b
4:
  imm(C,STR_NODE)
  allocate KIND_NODE
  plus(C,STR_HEAD)
  imm(D,STR_SPAN)
  bits(B,D)
  st(B,C,STR_COUNTS)
  st(A,C,STR_DATA)
  imm(D,0)
  st(D,C,STR_LEFT)
  st(D,C,STR_RIGHT)
  node_tag A
  bits(A,C)
  leave

// Get the string of the unit A.
// Out: A = tagged string
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lunit_string:
  entry
  cmp A,256
  lo Lascii_char
  imm(C,3)
  cmp A,2048
  hs 1f
  imm(C,2)
1:
  invoke(Ltext_cell)
  cmp A,2048
  hs 2f
  mov B,A
  shrq(B,6)
  bits(B,192)
  put(b,C,0)
  mask(A,63)
  bits(A,128)
  put(a,C,1)
  jump 3f
2:
  mov B,A
  shrq(B,12)
  bits(B,224)
  put(b,C,0)
  mov B,A
  shrq(B,6)
  mask(B,63)
  bits(B,128)
  put(b,C,1)
  mask(A,63)
  bits(A,128)
  put(a,C,2)
3:
  mov A,C
  invoke(Ltext_seal)
  jump Lreturn_string

#ifdef __x86_64__
// Read a unit of ASCII or decoded text, as interp_char_code does.
// In: C = value, D = index as a number
// Out: CF = 1 and A = unit, or CF = 0 for another receiver, index or text
// Clobbers: A, T, xmm0, xmm14, and C and D if CF = 1
// Preserves: all other registers
Ltext_code:
  movq xmm0,D
  mov A,C
  shr A,47
  sub eax,StrTag>>47&0x1ffff
  cmp eax,1
  ja 9f
  cvttsd2si T,xmm0
  cvtsi2sd xmm14,T
  ucomisd xmm0,xmm14
  jne 9f
  jp 9f
  movq xmm14,C
  shl C,17
  shr C,17
  mov D,[C+STR_COUNTS]
  test eax,eax
  jz 1f
  mov C,[C+STR_DATA]
  test C,C
  jz 8f
1:
  text_units A,D
  cmp T,A
  jae 8f
  cmp eax,ecx
  jne 2f
  movzx eax,byte ptr [C+T]
  stc
  ret
2:
  text_entry D,C
  cmp [D],C
  jne 8f
  cmp T,[D+TEXT_UNITS_COUNT]
  jae 8f
  mov C,[D+TEXT_UNITS_DATA]
  test C,1
  jnz 3f
  movzx eax,word ptr [C+T*2]
  stc
  ret
3:
  movzx eax,byte ptr [C+T]
  stc
  ret
8:
  movq C,xmm14
  movq D,xmm0
9:
  clc
  ret
// The same for the string of a unit below 256.
// Out: CF = 1 and A = string, or CF = 0
Ltext_char:
  call Ltext_code
  jnc 9b
  cmp eax,256
  jae 8b
Ltext_byte:
  shl eax,CHAR_SHIFT
  lea T,[rip+Lbyte_strings]
  add A,T
  mov T,StrTag
  or A,T
  stc
  ret
#endif

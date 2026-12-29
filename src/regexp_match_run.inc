// A is the string, B the receiver, C the requested result.
Lregexp_match_string:
  invoke(Lregexp_run)
  leave
Lregexp_run:
  entry
  keep(P,K)
  // Keep the original substitution and pending weak row. The low
  // bit records a match, even when the replacement is empty.
  imm(G,0)
  keep(E,G)
  keep(A,B)
  keep(C,C)
  mov R,SP
  mov H,E
  tagged A,1
  st(A,R,8)
  untag B
  ld(D,B,32)
  ld(E,D,8)
  ld(F,B,40)
  imm(A,0)
  cmp C,RegExpReplace
  ne 4f
  st(H,R,8)
  mov G,E
  mask(G,REGEXP_G)
  cmp G,0
  eq 2f
  st(E,R,24)
  jump 1f
4:
  cmp C,RegExpSplit
  ne 3f
  mov F,H
  mask(E,-129)
  jump 1f
3:
  cmp C,RegExpSearch
  eq 1f
  cmp C,RegExpMatch
  ne 2f
  mov G,E
  mask(G,REGEXP_G)
  cmp G,0
  ne 1f
  imm(C,RegExpExec)
  st(C,R,0)
2:
  // A numeric lastIndex has no coercion effects. Non-global, non-sticky
  // exec always starts at zero, so an anchored mismatch needs no buffer.
  cmp C,RegExpTest
  hi 4f
  ld(G,F,16)
  imm(H,Tag)
  cmp G,H
  hs 4f
  imm(H,REGEXP_G+REGEXP_Y)
  mask(H,E)
  cmp H,0
  eq 3f
#ifdef __aarch64__
  // Saturate at an index beyond the largest possible input.
  fmov d0,G
  fcvtzu wa,d0
#else
  cmp G,0
  ne 4f
#endif
  jump 1f
3:
  ld(G,D,40)
  cmp G,-1
  ne 1f
  ld(G,D,96)
  cmp G,0
  eq 1f
  ld(H,R,16)
  if_rope H,1f
  untag H
  byte(h,H,0)
  cmp H,G
  eq 1f
  tagged A,1
  cmp C,RegExpTest
  ne Lregexp_done
  plus(A,1)
  jump Lregexp_done
4:
  keep(D,F)
  keep(C,E)
  ld(A,F,16)
  invoke(Lstring_integer)
  take(C,E)
  take(D,F)
  ld(D,R,24)
  // lastIndex coercion can recompile the receiver. Replace uses the
  // original global flag for iteration and the new flags for each exec.
  cmp C,RegExpReplace
  ne 3f
  st(E,R,24)
3:
  untag D
  ld(D,D,32)
  ld(E,D,8)
  cmp A,0
  negv 2f
  imm(G,REGEXP_G+REGEXP_Y)
  mask(G,E)
  cmp G,0
  ne 1f
2:
  imm(A,0)
1:
  ld(B,D,16)
  ld(G,D,112)
  cmp B,REGEXP_STACK_CAPTURES
  ls 2f
  // Large capture buffers live immediately before the decoded input.
  regexp_linear K,G,C,T
  jump 3f
2:
  minus(SP,G)
  check_stack
  mov K,SP
3:
  st(R,K,24)
  st(E,K,16)
  st(B,K,32)
  st(D,K,40)
  st(F,K,72)
  match_words C
  st(J,C,MATCH_SAVED)
  imm(G,0)
  st(G,C,MATCH_START)
  st(G,C,MATCH_FAILS)
  st(G,C,MATCH_MEMO)
  st(G,C,MATCH_LIMIT)
  st(G,C,MATCH_NEEDS)
  ld(C,R,0)
  st(C,K,64)
  mov P,A
  ld(A,R,16)
  st(A,K,48)
  ld(B,R,24)
  st(B,K,56)
  cmp C,RegExpReplace
  eq Lregexp_reuse_result
  if_rope A,Lregexp_rope
Lregexp_reuse_failed:
#ifdef __aarch64__
  str xzr,[R]
  // Cache exec at zero, after all lastIndex effects.
  // Weak rows hold the legacy spans and immutable capture strings.
  cbnz P,3f
  cmp C,RegExpExec
  ne 3f
  tbnz E,0,3f
  ldr G,[K,32]
  sub G,G,1
  cmp G,13
  hi 3f
  ldr F,[S,REGEXP_STATE]
  cbz F,3f
  ldr F,[S,APPEND_OPEN]
  cmp F,A
  eq 3f
  and E,A,0xffffffffffff
  ldr F,[S,POOL_MARK]
  cmp E,F
  ccmp D,F,2,LO
  hs 3f
  cmp E,S
  ccmp D,S,0,HS
  lo 3f
  ldr H,[S,MEMBER_TABLE]
  sub H,H,REGEXP_SPANS_OFFSET
  eor G,E,D,ror 13
  mov F,0x9e37
  mul w6,w6,w5
  lsr w16,w6,19
  mov T,H
  add H,H,x16,lsl 8
  // Only look for a second slot if the first is occupied this epoch.
  ldr F,[S,REGEXP_EPOCH]
  ldr E,[H,16]
  cmp E,F
  ne 32f
  ldp E,x16,[H]
  cmp E,A
  ccmp x16,D,0,EQ
  eq 33f
  ubfx G,G,6,13
  add H,T,G,lsl 8
  ldp E,G,[H]
  ldr x16,[H,16]
  cmp E,A
  ccmp G,D,0,EQ
  ccmp x16,F,0,EQ
  ne 32f
33:
  ldr G,[H,24]
  cmn G,1
  eq Lregexp_cached_miss
  // Stay on the allocation fast path until all captures have roots.
  ldr G,[K,32]
  add G,G,1
  mov B,32+160
  add B,B,G,lsl 3
  reserve_cell 31f
  bl Lregexp_cached_array
  b Lregexp_done
31:
  ldr C,[K,64]
  ldr D,[K,40]
32:
  str H,[R]
3:
  // Reuse the decoded subject across successive exec/test calls.
  // Argument conversions have finished and neither can call user code.
  cbz P,1f
  cmp C,RegExpTest
  hi 1f
  ldr B,[K,32]
  cmp B,REGEXP_STACK_CAPTURES
  hi 1f
  ldr H,[S,MEMBER_TABLE]
  sub H,H,REGEXP_BUFFER_OFFSET
  ldr B,[S,REGEXP_INPUT]
  cmp A,B
  ne 2f
  ldr B,[S,REGEXP_UNITS]
  mov A,H
  ldr C,[S,REGEXP_INPUT_END]
  b Lregexp_decoded
2:
  ldr B,[S,REGEXP_LONG]
  cmp A,B
  ne 2f
  str B,[S,REGEXP_LONG_USED]
  ldr B,[S,REGEXP_LONG_UNITS]
  add A,H,REGEXP_SHORT_BYTES
  ldr C,[S,REGEXP_LONG_END]
  b Lregexp_decoded
2:
  and A,A,0xffffffffffff
  bl Lshared_units
  cbnz A,Lregexp_decoded
  // The buffer holds one short subject and one long subject.
  str xzr,[S,REGEXP_INPUT]
  mov B,T
  ldr D,[S,MEMBER_TABLE]
  sub D,D,REGEXP_BUFFER_OFFSET
  add C,D,REGEXP_SHORT_BYTES
  mov H,D
  bl Lstring_decode_bytes
  ldr D,[K,48]
  cbz A,2f
  str D,[S,REGEXP_INPUT]
  str B,[S,REGEXP_UNITS]
  str C,[S,REGEXP_INPUT_END]
  b Lregexp_decoded
2:
  // Do not replace a long subject that was used again. The next one gets
  // a row of its own, which an open append buffer cannot have.
  ldr E,[S,REGEXP_LONG_USED]
  str xzr,[S,REGEXP_LONG_USED]
  ldr C,[S,APPEND_OPEN]
  cmp C,D
  ccmp E,0,4,NE
  ne 3f
  str xzr,[S,REGEXP_LONG]
  and B,D,0xffffffffffff
  ldr D,[S,MEMBER_TABLE]
  sub D,D,REGEXP_BUFFER_OFFSET
  add C,D,0x100000
  add D,D,REGEXP_SHORT_BYTES
  mov H,D
  bl Lstring_decode_bytes
  ldr D,[K,48]
  cbz A,3f
  str D,[S,REGEXP_LONG]
  str B,[S,REGEXP_LONG_UNITS]
  str C,[S,REGEXP_LONG_END]
  b Lregexp_decoded
3:
  mov A,D
  b 4f
1:
  cmp C,RegExpReplace
  ne Lregexp_decode
  ldr G,[D,88]
  cbnz G,Lregexp_ascii_replace
Lregexp_decode:
  // An absent ASCII literal rules out a match before UTF-16 decoding.
  cmp C,RegExpSplit
  eq 4f
  ldr B,[D,8]
  tbnz B,7,4f
  ldr B,[D,40]
  cbz B,4f
  cmn B,2
  hs 4f
  ldr C,[B,56]
  tbnz C,2,4f
  ldr B,[B,16]
  sub C,B,1
  cmp C,126
  hi 4f
  and A,A,0xffffffffffff
  system(strchr)
  ldr B,[S,HEAP]
  stp B,B,[K]
  ldr C,[K,64]
  mov H,A
  ldr A,[K,48]
  cbnz H,2f
  cmp C,RegExpReplace
  ne Lregexp_miss
  mov A,0
  bl Lregexp_set_last
  ldr A,[K,48]
  b Lregexp_return
2:
  // For a single literal, strchr already located the match. Only
  // the prefix has to be ASCII for its byte offset to be a unit index.
  cbnz P,4f
  cmp C,RegExpTest
  hi 4f
  ldr D,[K,40]
  ldr E,[D]
  ldr F,[D,40]
  cmp E,F
  ne 4f
  ldr D,[E]
  cbnz D,4f
  ldr D,[E,32]
  cmp D,1
  ne 4f
  and E,A,0xffffffffffff
  sub F,H,E
  cmp F,8
  lo 3f
  sub D,H,8
2:
  ldr G,[E],8
  tst G,0x8080808080808080
  ne 4f
  cmp E,D
  lo 2b
  ldr G,[D]
  tst G,0x8080808080808080
  ne 4f
  b 5f
3:
  cmp E,H
  hs 5f
  ldrb wg,[E],1
  tbnz G,7,4f
  b 3b
5:
  ldrb wg,[H]
  adr E,Lbyte_strings
  add E,E,G,lsl 2
  mov G,StrTag
  orr E,E,G
  str E,[K,56]
  add P,B,F,lsl 1
  str P,[K,80]
  add P,P,2
  b Lregexp_hit
4:
#endif
  // Let the next append make a rope, which keeps the units.
  ld(D,S,APPEND_OPEN)
  cmp A,D
  ne 5f
  imm(D,0)
  st(D,S,APPEND_OPEN)
5:
  invoke(Lstring_shared)
#ifdef __aarch64__
  ldr D,[S,HEAP]
  add D,D,7
  and D,D,-8
  str D,[S,HEAP]
#endif
Lregexp_decoded:
  st(A,K,0)
#ifdef __aarch64__
  // An ASCII subject has exactly one source byte per UTF-16 unit.
  ldr D,[K,48]
  and D,D,0xffffffffffff
  sub C,C,D
  cmp C,B
  csel D,D,xzr,EQ
  str D,[K,56]
#endif
  shlq(B,1)
  plus(B,A)
  st(B,K,8)
  shlq(P,1)
  plus(P,A)
  // In Unicode mode lastIndex selects the character containing that unit.
  cmp P,A
  eq 1f
  cmp P,B
  hs 1f
  ld(C,K,16)
  mask(C,REGEXP_U+REGEXP_V)
  cmp C,0
  eq 1f
  mov D,P
  regexp_pair 1f
  mov P,D
1:
  ld(C,K,64)
  cmp C,RegExpReplace
  ne 1f
  st(A,K,56)
  ld(A,R,8)
  st(A,R,0)
  addr(A,Lempty)
  imm(B,StrTag)
  bits(A,B)
  st(A,R,8)
  ld(B,R,24)
  mask(B,REGEXP_G)
  cmp B,0
  eq Lregexp_seek
  imm(A,0)
  invoke(Lregexp_set_last)
  jump Lregexp_seek
1:
  cmp C,RegExpSplit
  ne Lregexp_seek
  st(A,K,56)
  imm(C,91)
  invoke(Lunary)
  st(A,R,8)
  ld(B,K,72)
  cmp B,0
  eq Lregexp_return
  jump Lregexp_seek

// Read the units of a growing rope or flatten it.
Lregexp_rope:
  invoke(Lsearch_units)
  jnz(A,1f)
  mov A,B
  st(A,K,48)
  st(A,R,16)
  ld(C,K,64)
  ld(D,K,40)
  ld(E,K,16)
  jump Lregexp_reuse_failed
1:
  imm(C,0)
#ifdef __aarch64__
  st(C,R,0)
#endif
  jump Lregexp_decoded

Lregexp_attempt:
  ld(B,K,8)
  cmp P,B
  hi Lregexp_miss
  ld(C,K,40)
  ld(A,C,40)
  jz(A,2f)
  ld(D,C,8)
  mask(D,REGEXP_Y)
  jnz(D,Lregexp_search_sticky)
Lregexp_search_any:
  cmp A,-1
  eq Lregexp_search_anchored
  invoke(Lregexp_next_start)
  jz(A,Lregexp_miss)
2:
  invoke(Lregexp_execute)
Lregexp_tried:
  cmp A,0
  ne Lregexp_hit
  jump Lregexp_failed

// A sticky exec must try exactly lastIndex. Bulk split instead
// searches for the first successful sticky match at or after P.
Lregexp_search_sticky:
  ld(D,K,64)
  cmp D,RegExpSplit
  eq Lregexp_search_any
  jump 2b
Lregexp_search_anchored:
  ld(A,K,0)
  cmp P,A
  eq 2b
  jump Lregexp_miss

// Find the next place where a match can start. The pattern has a required
// literal or a bitmap of its first units.
// In: P = first place to look at, up to B, the end of the input. C = pattern
//   header, A = its word at 40
// Out: A = 1 with the place in P, or 0 if no match can follow
// Clobbers: B-H, T and x9-x13, v0-v7, v16, v17 or xmm0-xmm5. Preserves: K, J, S, R
Lregexp_next_start:
#ifdef __aarch64__
  cmn A,2
  ne 2f
  ldr D,[K]
  cmp P,D
  eq Lregexp_start_here
  // Stop at every unit above ASCII unless none of them can start a match.
  ldr G,[C,REGEXP_OTHERS]
// Go to the next unit in the set at C + 56 or the blocks of G, or to B.
Lregexp_next_unit:
  cmp G,0
  csetm F,NE
  dup v6.2d,F
  regexp_class_run P,B,C,56
Lregexp_starts_left:
  ldp D,E,[C,56]
9:
  cmp P,B
  hs Lregexp_start_here
  ldrh wa,[P]
  cmp A,128
  hs 93f
  cmp A,64
  csel F,D,E,LO
  lsr F,F,A
  tbz F,0,92f
91:
  mov A,1
  ret
92:
  add P,P,2
  b 9b
93:
  lsr A,A,START_BLOCK
  lsr F,G,A
  tbnz F,0,91b
  // Others are likely to follow.
  add P,P,2
  b Lregexp_blocks_run
2:
  // Search for the last and the first saved unit in sixteen possible places.
  ldr F,[C,REGEXP_LITERAL]
  ldr H,[C,REGEXP_FOLDS]
  ldr x13,[C,REGEXP_FOLLOW]
  ldr x10,[C,96]
  add D,P,x10,lsr 32
  cmp D,B
  hs Lregexp_no_start
  ldr x9,[K]
  add x9,x9,8
  // x10 is the distance between both in bytes, or zero for a single unit.
  lsr x10,x10,32
  mov E,6
  cmp x10,E
  csel x10,x10,E,LO
  add x11,C,REGEXP_LITERAL+6
  ld1r {v0.8h},[x11]
  sub x11,x11,x10
  ld1r {v3.8h},[x11]
  add x11,C,REGEXP_FOLDS+6
  ld1r {v2.8h},[x11]
  sub x11,x11,x10
  ld1r {v7.8h},[x11]
3:
  sub E,B,D
  cmp E,32
  lo 4f
  sub E,D,x10
  ldp q5,q6,[E]
  ldp q1,q4,[D],32
  orr v1.16b,v1.16b,v2.16b
  orr v4.16b,v4.16b,v2.16b
  orr v5.16b,v5.16b,v7.16b
  orr v6.16b,v6.16b,v7.16b
  cmeq v1.8h,v1.8h,v0.8h
  cmeq v4.8h,v4.8h,v0.8h
  cmeq v5.8h,v5.8h,v3.8h
  cmeq v6.8h,v6.8h,v3.8h
  and v1.16b,v1.16b,v5.16b
  and v4.16b,v4.16b,v6.16b
  uzp1 v1.16b,v1.16b,v4.16b
  shrn v1.8b,v1.8h,4
  fmov E,d1
  cbz E,3b
  // Keep one bit for each place in x12. D is behind the block.
  and x12,E,0x1111111111111111
31:
  rbit E,x12
  clz E,E
  sub x11,D,30
  add x11,x11,E,lsr 1
  sub E,x12,1
  and x12,x12,E
  // The literal ends at x11. Compare all saved units if they are in the input.
8:
  cmp x11,x9
  lo 6f
  ldr E,[x11,-8]
  orr E,E,H
  cmp E,F
  ne 7f
6:
  cbz x13,9f
  cmp x11,B
  hs 9f
  ldrh we,[x11]
  cmp E,128
  hs 62f
  lsr T,E,6
  add T,C,T,lsl 3
  ldr T,[T,56]
  lsr T,T,E
  tbnz T,0,9f
7:
  cbnz x12,31b
  b 3b
62:
  ldr T,[C,REGEXP_OTHERS]
  lsr E,E,START_BLOCK
  lsr T,T,E
  tbz T,0,7b
9:
  ldr E,[C,96]
  sub D,x11,2
  sub D,D,w4,uxtw
  cmp D,P
  csel P,D,P,HI
  b 5f
4:
  // Few places are left.
  mov x12,0
  lsr A,F,48
  lsr G,H,48
41:
  cmp D,B
  hs Lregexp_no_start
  ldrh we,[D],2
  orr E,E,G
  cmp E,A
  ne 41b
  mov x11,D
  b 8b
#else
  cmp A,-2
  jb 3f
  cmp P,[K]
  je Lregexp_start_here
  mov G,[C+REGEXP_OTHERS]
Lregexp_next_unit:
2:
  cmp P,B
  jae Lregexp_start_here
  rx_unit(a,P)
  cmp A,128
  jae 1f
  bt [C+56],A
  jc Lregexp_start_here
  add P,2
  jmp 2b
1:
  shr A,START_BLOCK
  bt G,A
  jc Lregexp_start_here
  add P,2
  jmp 2b
3:
  // Search for the last and the first saved unit in eight possible places. F
  // has the units, H the bits to ignore, G the distance between both.
  mov F,[C+REGEXP_LITERAL]
  mov H,[C+REGEXP_FOLDS]
  mov E,[C+96]
  shr E,32
  lea D,[P+E]
  mov T,6
  cmp E,T
  cmova E,T
  sub T,E
  shl T,3
  mov G,E
  neg G
  movq xmm0,F
  pshuflw xmm0,xmm0,0xff
  punpcklqdq xmm0,xmm0
  movq xmm2,H
  pshuflw xmm2,xmm2,0xff
  punpcklqdq xmm2,xmm2
  movq xmm5,T
  movq xmm3,F
  psrlq xmm3,xmm5
  pshuflw xmm3,xmm3,0
  punpcklqdq xmm3,xmm3
  movq xmm4,H
  psrlq xmm4,xmm5
  pshuflw xmm4,xmm4,0
  punpcklqdq xmm4,xmm4
3:
  lea E,[D+16]
  cmp E,B
  ja 4f
  movdqu xmm1,[D]
  movdqu xmm5,[D+G]
  por xmm1,xmm2
  por xmm5,xmm4
  pcmpeqw xmm1,xmm0
  pcmpeqw xmm5,xmm3
  pand xmm1,xmm5
  pmovmskb eax,xmm1
  mov D,E
  // Keep one bit for each place in A. D is behind the block.
  and eax,0x5555
  jz 3b
31:
  bsf T,A
  lea T,[D+T-14]
  lea E,[A-1]
  and A,E
  // The literal ends at T. Compare all saved units if they are in the input.
8:
  lea E,[T-8]
  cmp E,[K]
  jb 6f
  mov E,[E]
  or E,H
  cmp E,F
  jne 7f
6:
  cmp qword ptr [C+REGEXP_FOLLOW],0
  je 9f
  cmp T,B
  jae 9f
  rx_unit(e,T)
  cmp E,128
  jae 62f
  bt [C+56],E
  jc 9f
7:
  test A,A
  jnz 31b
  jmp 3b
62:
  shr E,START_BLOCK
  bt [C+REGEXP_OTHERS],E
  jnc 7b
9:
  mov r8d,[C+96]
  sub T,2
  sub T,E
  cmp T,P
  cmova P,T
  jmp 5f
4:
  // Few places are left.
  xor eax,eax
41:
  cmp D,B
  jae Lregexp_no_start
  rx_unit(e,D)
  add D,2
  shl E,48
  or E,H
  xor E,F
  shr E,48
  jnz 41b
  mov T,D
  jmp 8b
#endif
  // The width of the prefix can lead into a character.
  ld(C,K,16)
  mask(C,REGEXP_U+REGEXP_V)
  jz(C,5f)
  ld(C,K,0)
  cmp P,C
  ls 5f
  ld(C,K,8)
  cmp P,C
  hs 5f
  mov D,P
  regexp_pair 5f
  mov P,D
5:
Lregexp_start_here:
  imm(A,1)
  ret
Lregexp_no_start:
  imm(A,0)
  ret

#ifdef __aarch64__
// Skip units that are neither in the bitmap at 56 nor in the blocks of G.
Lregexp_blocks_run:
  ldr q3,[C,56]
  fmov d6,G
  movi v4.16b,1
  movi v5.16b,7
1:
  sub E,B,P
  cmp E,32
  lo Lregexp_starts_left
  ldp q16,q17,[P]
  uqxtn v0.8b,v16.8h
  uqxtn2 v0.16b,v17.8h
  regexp_class_bits
  // Bits 2 to 4 of the high byte select a bit of the byte at bits 5 to 7.
  uzp2 v16.16b,v16.16b,v17.16b
  ushr v17.16b,v16.16b,5
  ushr v16.16b,v16.16b,2
  tbl v17.16b,{v6.16b},v17.16b
  and v16.16b,v16.16b,v5.16b
  ushl v16.16b,v4.16b,v16.16b
  cmtst v16.16b,v17.16b,v16.16b
  // Saturated units above ASCII have the sign bit.
  cmlt v0.16b,v0.16b,0
  bsl v0.16b,v16.16b,v1.16b
  shrn v0.8b,v0.8h,4
  fmov E,d0
  cbnz E,2f
  add P,P,32
  b 1b
2:
  rbit E,E
  clz E,E
  lsr E,E,2
  add P,P,E,lsl 1
  b Lregexp_starts_left
#endif

// The attempt is too deep for the native stack. Unwind it and repeat it on
// a large temporary stack. BP moves too, since check_stack measures from it.
Lregexp_overflow:
#ifdef __aarch64__
  mov ARRAY_TAG,ArrTag
  mov FUNCTION_TAG,FnTag
#endif
  ld(A,K,8)
  cmp A,0
  eq Lthrow_limit
  invoke(Lregexp_forget)
  ld(A,S,REGEXP_STACK)
  cmp A,0
  ne Lregexp_limit
  ld(R,K,24)
  ld(A,K,32)
  // Large capture buffers are not on the stack, so SP must not pass through K.
  mov B,K
  cmp A,REGEXP_STACK_CAPTURES
  ls 1f
  mov B,R
1:
  mov SP,B
  imm(A,REGEXP_STACK_BYTES)
  system(js_vm_arena)
  cmp A,0
  eq Lthrow_limit
  st(A,S,REGEXP_STACK)
  imm(B,REGEXP_STACK_BYTES-16)
  plus(B,A)
  mov C,SP
  st(C,B,0)
  st(BP,B,8)
  mov SP,B
  imm(C,STACK_BUDGET+0x100000) // room for the pushes between two checks
  plus(A,C)
  mov BP,A
  ld(P,K,80)
  invoke(Lregexp_execute)
  ld(BP,SP,8)
  ld(B,SP,0)
  mov SP,B
  keep(A,A)
  invoke(Lregexp_release_stack)
  take(A,B)
  jump Lregexp_tried
Lregexp_limit:
  invoke(Lregexp_leave_stack)
  jump Lthrow_limit
Lregexp_stopped:
  invoke(Lregexp_forget)
  invoke(Lregexp_leave_stack)
  jump Linterrupted
// Go back to the native stack if the attempt runs on the large one.
Lregexp_leave_stack:
  ld(A,S,REGEXP_STACK)
  cmp A,0
  eq 1f
#ifdef __aarch64__
  mov R,x30
#else
  pop R
#endif
  imm(B,REGEXP_STACK_BYTES-16)
  plus(A,B)
  ld(BP,A,8)
  ld(B,A,0)
  mov SP,B
  invoke(Lregexp_release_stack)
#ifdef __aarch64__
  br R
#else
  jmp R
#endif
1:
  ret
Lregexp_release_stack:
  entry
  ld(A,S,REGEXP_STACK)
  imm(B,0)
  st(B,S,REGEXP_STACK)
  imm(B,REGEXP_STACK_BYTES)
  system(js_vm_release)
  leave

Lregexp_failed:
  ld(B,K,64)
  cmp B,RegExpSplit
  eq Lregexp_step_input
  ld(B,K,16)
  mask(B,REGEXP_Y)
  cmp B,0
  ne Lregexp_miss
Lregexp_step_input:
  ld(B,K,8)
  cmp P,B
  hs Lregexp_miss
  rx_unit(a,P)
  plus(P,2)
  cmp P,B
  hs Lregexp_attempt
  ld(B,K,16)
  mask(B,REGEXP_U+REGEXP_V)
  cmp B,0
  eq Lregexp_attempt
  invoke(Lregexp_surrogate)
  jump Lregexp_attempt

#ifdef __aarch64__
Lregexp_cached_miss:
  mov A,0
  bl Lregexp_set_last
  add A,JS_TAG,1
  b Lregexp_done
#endif
Lregexp_miss:
  ld(C,K,64)
#ifdef __aarch64__
  cmp C,RegExpExec
  ne 1f
  ldr H,[R]
  cbz H,1f
  ldp D,E,[K,40]
  stp E,D,[H]
  ldr F,[S,REGEXP_EPOCH]
  mov G,-1
  stp F,G,[H,16]
1:
#endif
  cmp C,RegExpReplace
  ne 2f
  imm(A,0)
  invoke(Lregexp_set_last)
  // Saved spans replace the callback, which has a tag.
  ld(B,R,32)
  shrq(B,48)
  jz(B,Lregexp_replace_saved)
  jump Lregexp_replace_end
2:
  cmp C,RegExpSplit
  eq Lregexp_split_end
  cmp C,RegExpSearch
  ne 1f
  imm(A,0xbff0000000000000)
  jump Lregexp_reclaim
1:
  imm(A,0)
  invoke(Lregexp_set_last)
  ld(C,K,64)
  cmp C,RegExpMatch
  ne 1f
  ld(A,R,8)
  imm(B,ArrTag)
  cmp A,B
  hs Lregexp_return
1:
  literal Tag+1
  cmp C,RegExpTest
  ne Lregexp_reclaim
  plus(A,1)
  jump Lregexp_reclaim

Lregexp_hit:
  st(P,K,88)
  // Split never tries the end of a non-empty input.
  ld(C,K,64)
  cmp C,RegExpSplit
  ne 3f
  ld(A,K,80)
  ld(B,K,8)
  cmp A,B
  ne 3f
  ld(C,K,0)
  cmp C,B
  ne Lregexp_split_end
3:
  invoke(Lregexp_remember)
  ld(C,K,64)
  cmp C,RegExpReplace
  ne 2f
  ld(A,R,24)
  mask(A,REGEXP_G)
  cmp A,0
  ne Lregexp_replace_hit
  mov B,P
  ld(D,K,0)
  minus(B,D)
  shrq(B,1)
  regexp_number B
  invoke(Lregexp_set_last)
  jump Lregexp_replace_hit
2:
  cmp C,RegExpSplit
  eq Lregexp_split_part
  cmp C,RegExpSearch
  ne 1f
  ld(B,K,80)
  ld(D,K,0)
  minus(B,D)
  shrq(B,1)
  regexp_number B
  jump Lregexp_reclaim
1:
  cmp C,RegExpMatch
  eq Lregexp_collect
  mov B,P
  ld(D,K,0)
  minus(B,D)
  shrq(B,1)
  regexp_number B
  invoke(Lregexp_set_last)
  ld(C,K,64)
  cmp C,RegExpTest
  ne Lregexp_captures
  literal Tag+3
Lregexp_reclaim:
  ld(B,K,0)
#ifdef __aarch64__
  ldr C,[S,MEMBER_TABLE]
  sub C,C,REGEXP_BUFFER_OFFSET
  sub C,B,C
  cmp C,0x100000
  lo Lregexp_done
#endif
  ld(C,K,32)
  cmp C,REGEXP_STACK_CAPTURES
  ls 1f
  mov B,K
1:
  release_units B,C
  jump Lregexp_done
Lregexp_return:
  // Results allocated in the pool leave the decoded input at the top.
  ld(B,K,8)
  ld(C,S,HEAP)
  cmp B,C
  eq Lregexp_reclaim
  plus(B,7)
  mask(B,-8)
  cmp B,C
  eq Lregexp_reclaim
Lregexp_done:
  ld(H,R,40)
  cmp H,1
  hi Lregexp_save_result
Lregexp_result:
  mov SP,R
  plus(SP,48)
  take(P,K)
  leave

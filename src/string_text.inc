// String methods that work on the text itself.
// Frame of a method after its arguments have been converted: the first and the
// second argument, the string and the number of arguments.
#define TEXT_A 0
#define TEXT_B 8
#define TEXT_THIS 16
#define TEXT_FRAME 32

// Search for the string A at the position [TEXT_B].
Lstring_needle:
  imm(C,Template)
  invoke(Lunary)
  st(A,SP,TEXT_A)
  ld(A,SP,TEXT_B)
  cmp R,STRING_METHOD_endsWith
  ne 1f
  imm(B,Tag)
  cmp A,B
  eq Lstring_default_end
1:
  invoke(Lstring_integer)
  jump Lstring_position
Lstring_default_end:
  imm(A,0x7fffffff)
Lstring_position:
  st(A,SP,TEXT_B)
Lstring_ready:
  cmp R,STRING_METHOD_slice
  lo Lstring_char
  cmp R,STRING_METHOD_repeat
  lo Lstring_slice
  cmp R,STRING_METHOD_split
  eq Lstring_split
  cmp R,STRING_METHOD_isWellFormed
  hs Lstring_well
  jump Lstring_search

Lstring_char:
  ld(A,SP,TEXT_THIS)
  invoke(Ltext_span)
  ld(D,SP,TEXT_A)
  text_units E,B
  cmp R,STRING_METHOD_at
  ne 1f
  cmp D,0
  gev 1f
  plus(D,E)
1:
  cmp D,E
  hs 5f
  cmp R,STRING_METHOD_codePointAt
  eq 3f
  invoke(Ltext_unit)
  cmp R,STRING_METHOD_charCodeAt
  eq Lstring_number
2:
  plus(SP,TEXT_FRAME)
  jump Lunit_result
3:
  invoke(Ltext_seek)
  mov G,E
  invoke(Ltext_decode)
  mov A,E
  jz(G,Lstring_number)
  mask(A,1023)
  imm(B,0xdc00)
  bits(A,B)
Lstring_number:
  number_value A
Lstring_return:
  plus(SP,TEXT_FRAME)
  leave
5:
  imm(A,NaNValue)
  cmp R,STRING_METHOD_charCodeAt
  eq Lstring_return
  imm(A,Tag)
  cmp R,STRING_METHOD_charAt
  ne Lstring_return
  plus(SP,TEXT_FRAME)
  jump Ltext_empty

// Clamp C to [0,B], counting negative slice offsets from the end.
Lstring_clamp:
  cmp C,0
  negv 1f
  cmp C,B
  ls 2f
  mov C,B
  ret
1:
  cmp R,STRING_METHOD_slice
  eq 3f
  cmp R,STRING_METHOD_substr
  ne 4f
3:
  plus(C,B)
  cmp C,0
  negv 4f
2:
  ret
4:
  imm(C,0)
  ret

Lstring_slice:
  ld(A,SP,TEXT_THIS)
  mov B,A
  rope_node B
  ld(B,B,STR_COUNTS)
  text_units B,B
  ld(C,SP,TEXT_A)
  invoke(Lstring_clamp)
  mov D,C
  ld(C,SP,TEXT_B)
  cmp R,STRING_METHOD_substr
  ne 1f
  cmp C,0
  negv 3f
  plus(C,D)
1:
  invoke(Lstring_clamp)
  cmp D,C
  ls 2f
  cmp R,STRING_METHOD_substring
  ne 3f
  mov E,D
  mov D,C
  mov C,E
  jump 2f
3:
  mov C,D
2:
  invoke(Ltext_slice)
  jump Lstring_return

// Find text of whole characters by its bytes. The needle can also start or
// end with half of a pair. Then units are compared.
Lstring_search:
  keep(P,K)
  keep(J,J)
  ld(A,SP,32+TEXT_A)
  invoke(Ltext_span)
  mov P,A
  mov K,B
  ld(A,SP,32+TEXT_THIS)
  invoke(Ltext_span)
  mov J,A
  mov T,B
  text_units B,B
  ld(C,SP,32+TEXT_B)
  invoke(Lstring_clamp)
  text_units D,K
  cmp R,STRING_METHOD_endsWith
  ne 1f
  minus(C,D)
  cmp C,0
  negv Lsearch_missing
1:
  // B = units of the text, C = position, D = units of the needle
  mov E,B
  minus(E,D)
  cmp E,0
  negv Lsearch_missing
  cmp R,STRING_METHOD_lastIndexOf
  ne 2f
  cmp C,E
  ls 2f
  mov C,E
2:
  jz(D,Lsearch_found)
  cmp C,E
  hi Lsearch_missing
  mov E,K
  shrq(E,61)
  jnz(E,Lsearch_units)
  // Find the byte at the position.
  mov D,C
  mov A,J
  mov B,T
  keep(D,T)
  invoke(Ltext_seek)
  take(C,T)
  mov F,J
  mov G,T
  low32 G
  plus(F,G)
  low32 K
  // A = character at the position, F = end of the text, E = 1 behind half of
  // a pair
  cmp R,STRING_METHOD_startsWith
  eq 4f
  cmp R,STRING_METHOD_endsWith
  eq 4f
  cmp R,STRING_METHOD_lastIndexOf
  eq 5f
  // Behind half of a pair, the search starts after the pair.
  plus(C,E)
  shlq(E,2)
  plus(A,E)
  keep(A,C)
  keep(T,T)
  mov D,F
  mov B,P
  mov C,K
  invoke(Lbytes_find)
  take(T,E)
  take(D,C)
  jz(A,Lsearch_missing)
  cmp R,STRING_METHOD_includes
  eq Lsearch_true
  // Count the units before the match.
  mov B,A
  minus(B,D)
  text_wide T,E,3f
  plus(C,B)
  jump Lsearch_found
3:
  mov F,C
  mov R,A
  mov A,D
  invoke(Ltext_counts)
  text_units H,B
  plus(H,F)
  mov A,J
  mov B,R
  invoke(Ltext_mark)
  mov C,H
  jump Lsearch_index
4:
  jnz(E,Lsearch_missing)
  mov G,F
  minus(G,A)
  cmp G,K
  lo Lsearch_missing
  mov B,P
  mov D,K
  invoke(Lbytes_equal)
  ne Lsearch_missing
Lsearch_true:
  tagged A,3
  jump Lsearch_done
5:
  minus(F,K)
  cmp A,F
  ls 7f
  mov A,F
7:
  mov B,P
  mov C,K
  mov D,J
  keep(T,T)
  invoke(Lsearch_bytes_last)
  take(T,E)
  jz(A,Lsearch_missing)
  mov C,A
  minus(C,J)
  text_wide T,E,8f
  jump Lsearch_index
8:
  mov B,C
  mov A,J
  invoke(Ltext_counts)
  text_units C,B
  jump Lsearch_index
Lsearch_found:
  cmp R,STRING_METHOD_startsWith
  hs Lsearch_true
Lsearch_index:
  mov A,C
  number_value A
  jump Lsearch_done
Lsearch_missing:
  cmp R,STRING_METHOD_lastIndexOf
  hi 1f
  imm(A,0xbff0000000000000)
  jump Lsearch_done
1:
  tagged A,2
Lsearch_done:
  take(J,B)
  take(P,K)
  plus(SP,TEXT_FRAME)
  leave
// Compare UTF-16 units. C is the position.
Lsearch_units:
  mov K,C
  ld(P,S,HEAP)
  ld(A,SP,32+TEXT_THIS)
  invoke(Lflatten)
  invoke(Lstring_units)
  mov J,A
  keep(B,B)
  ld(A,SP,48+TEXT_A)
  invoke(Lflatten)
  invoke(Lstring_units)
  take(D,E)
  mov C,J
  mov E,K
  imm(F,1)
  cmp R,STRING_METHOD_lastIndexOf
  ne 1f
  imm(F,-1)
1:
  cmp R,STRING_METHOD_startsWith
  eq 2f
  cmp R,STRING_METHOD_endsWith
  ne 3f
2:
  imm(F,0)
3:
  invoke(Lstring_find)
  st(P,S,HEAP)
  mov C,E
  cmp E,-1
  eq Lsearch_missing
  jump Lsearch_found

// In: A, B = bytes, D = their number, at least 1
// Out: flags = eq if they are the same
// Clobbers: A, B, C, D, E, v0, v1
// Preserves: F, G, H, T, P, K, J, S, R
Lbytes_equal:
1:
  cmp D,16
  lo 2f
#ifdef __aarch64__
  ldr q0,[A],16
  ldr q1,[B],16
  cmeq v0.16b,v0.16b,v1.16b
  uminv b0,v0.16b
  fmov wc,s0
  cbz C,9f
#else
  movdqu xmm0,[A]
  movdqu xmm1,[B]
  pcmpeqb xmm0,xmm1
  pmovmskb edx,xmm0
  add A,16
  add B,16
  cmp edx,65535
  jne 8f
#endif
  minus(D,16)
  jump 1b
2:
  cmp D,8
  lo 3f
  // The last words overlap the ones before.
  ld(C,A,0)
  ld(E,B,0)
  cmp C,E
  ne 8f
  plus(A,D)
  plus(B,D)
  ld(C,A,-8)
  ld(E,B,-8)
  cmp C,E
  ret
3:
  jz(D,7f)
  byte(c,A,0)
  byte(e,B,0)
  plus(A,1)
  plus(B,1)
  minus(D,1)
  cmp C,E
  eq 3b
8:
  ret
9:
  cmp C,1
  ret
7:
  cmp D,0
  ret

// Set F to the places in the block at A with both bytes of the needle: four bits
// for each on ARM64, else one.
.macro find_block
#ifdef __aarch64__
  ldr q0,[A]
  ldr q1,[A,H]
  cmeq v0.16b,v0.16b,v2.16b
  cmeq v1.16b,v1.16b,v3.16b
  and v0.16b,v0.16b,v1.16b
  shrn v0.8b,v0.8h,4
  fmov F,d0
#else
  movdqu xmm0,[A]
  movdqu xmm1,[A+H]
  pcmpeqb xmm0,xmm2
  pcmpeqb xmm1,xmm3
  pand xmm0,xmm1
  pmovmskb F,xmm0
#endif
.endm

// How common a byte is in text, which only decides the speed of a search
Lbyte_ranks:
  .byte 10,10,10,10,10,10,10,10,10,120,180,10,10,120,10,10
  .byte 10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10
  .byte 255,100,155,100,100,100,100,155,140,140,100,100,170,140,170,140
  .byte 140,130,130,130,130,130,130,130,130,130,140,140,140,140,140,100
  .byte 100,120,120,120,120,120,120,120,120,120,120,120,120,120,120,120
  .byte 120,120,120,120,120,120,120,120,120,120,120,100,100,100,100,140
  .byte 100,238,175,204,215,250,195,188,225,234,90,150,214,200,232,236
  .byte 186,80,228,230,240,205,160,190,100,187,85,100,100,100,100,100
  .byte 170,170,170,170,170,170,170,170,170,170,170,170,170,170,170,170
  .byte 170,170,170,170,170,170,170,170,170,170,170,170,170,170,170,170
  .byte 170,170,170,170,170,170,170,170,170,170,170,170,170,170,170,170
  .byte 170,170,170,170,170,170,170,170,170,170,170,170,170,170,170,170
  .byte 220,220,220,220,220,220,220,220,220,220,220,220,220,220,220,220
  .byte 220,220,220,220,220,220,220,220,220,220,220,220,220,220,220,220
  .byte 225,225,225,225,225,225,225,225,225,225,225,225,225,225,225,225
  .byte 200,200,200,200,200,200,200,200,200,200,200,200,200,200,200,200

// Set v2 to the byte in D and v3 to the byte in E, sixteen times each.
.macro find_bytes
#ifdef __aarch64__
  dup v2.16b,wd
  dup v3.16b,we
#else
  movd xmm2,ecx
  punpcklbw xmm2,xmm2
  pshuflw xmm2,xmm2,0
  punpcklqdq xmm2,xmm2
  movd xmm3,r8d
  punpcklbw xmm3,xmm3
  pshuflw xmm3,xmm3,0
  punpcklqdq xmm3,xmm3
#endif
.endm
// Go on to the next block at A with candidates and set F to them. J is the last
// place for one. Go to LAST for a block that goes over the end of the text and also
// of its page, which DISTANCE, the largest H, decides. Clobbers: E, G, and D on x64
.macro find_scan distance,last,missing
961:
  cmp A,J
  hi \missing
  mov G,J
  minus(G,A)
  cmp G,15
  lo 962f
  find_block
  jnz(F,963f)
  plus(A,16)
  jump 961b
962:
  mov F,A
  mask(F,4095)
  cmp F,4080-\distance
  hi \last
  find_block
  // Drop the places behind the last one.
#ifdef __aarch64__
  mov E,-16
  lsl G,G,2
  lsl E,E,G
  bics F,F,E
#else
  mov ecx,r10d
  mov E,-2
  shl E,cl
  not E
  and F,E
#endif
  eq \missing
963:
.endm

// Add the cost of a false candidate to T: each word compared costs as much as a
// few bytes of a scan.
.macro find_cost
  plus(T,G)
  plus(T,8)
.endm

// Find bytes. Test the first two bytes of the needle in blocks. When some time went
// to false candidates, go on with Lfind_rarely.
// In: A = text, D = its end, B = needle, C = its size, at least 1
// Out: A = first match or 0
// Clobbers: B-H, T, v0-v3. Preserves: P, K, J, S, R
#define FIND_CHOICES 32 // bytes of the needle to choose rare ones from
#define FIND_FIRST 64   // cost of false candidates before the choice of rare bytes
#define FIND_BUDGET 512 // the same before the hash, plus twice the size of the scanned text
Lbytes_find:
  entry
  keep(P,K)
  keep(J,J)
  mov P,A
  mov J,D
  minus(J,C)
  imm(T,0)
  imm(H,1)
  cmp C,1
  ne 1f
  imm(H,0)
1:
  mov E,B
  plus(E,H)
  byte(d,B,0)
  byte(e,E,0)
  find_bytes
2:
  find_scan 1,4f,Lfind_missing
#ifdef __aarch64__
  rbit F,F
  clz F,F
  add A,A,F,lsr 2
#else
  bsf F,F
  add A,F
#endif
  // The block has compared the first two bytes.
  cmp C,2
  ls Lfind_done
  mov R,A
  invoke(Lfind_equal)
  eq Lfind_done
  find_cost
  plus(A,1)
  cmp T,FIND_FIRST
  ls 2b
  jump Lfind_rarely
4:
  // The last places
  mov R,A
  jump Lfind_last

// Go on with two bytes that are rare in most texts and handle all candidates of a
// block together. Switch to a rolling hash when most of the time goes to these.
// In: A = next place, J = last place, P = start of the text, B and C = needle,
//   the frame of Lbytes_find
Lfind_rarely:
  invoke(Lfind_rare)
  keep(G,G)
  imm(T,0)
  // A and J are the next and the last place for the first of these bytes.
  plus(A,G)
  plus(J,G)
  mov E,B
  plus(E,G)
  byte(d,E,0)
  plus(E,H)
  byte(e,E,0)
  find_bytes
1:
  find_scan FIND_CHOICES,4f,8f
  // K has one bit for each candidate in the block at A.
  mov K,F
#ifdef __aarch64__
  and K,K,0x1111111111111111
#endif
2:
#ifdef __aarch64__
  rbit R,K
  clz R,R
  add R,A,R,lsr 2
#else
  bsf R,K
  add R,A
#endif
  ld(F,SP,0)
  minus(R,F)
  mov F,K
  minus(F,1)
  mask(K,F)
  invoke(Lfind_equal)
  eq 7f
  find_cost
  mov F,R
  minus(F,P)
  shlq(F,1)
  plus(F,FIND_BUDGET)
  cmp T,F
  hi 5f
  jnz(K,2b)
  plus(A,16)
  jump 1b
4:
  // The last places
  take(F,G)
  mov R,A
  minus(R,F)
  minus(J,F)
Lfind_last:
  invoke(Lfind_equal)
  eq 6f
  plus(R,1)
  cmp R,J
  ls Lfind_last
  jump Lfind_missing
7:
  plus(SP,16)
6:
  mov A,R
  jump Lfind_done
8:
  plus(SP,16)
  jump Lfind_missing
5:
  take(F,G)
  minus(J,F)
  mov A,R
  plus(A,1)
  cmp A,J
  hi Lfind_missing
  // D and E hash the needle and the text, F is the factor of a leaving byte.
  mov G,B
  mov H,A
  mov T,C
  imm(D,0)
  imm(E,0)
  imm(F,1)
  calendar_const K,0x9e3779b1
6:
  product D,K
  byte(r,G,0)
  plus(D,R)
  product E,K
  byte(r,H,0)
  plus(E,R)
  product F,K
  plus(G,1)
  plus(H,1)
  minus(T,1)
  jnz(T,6b)
7:
  cmp D,E
  ne 8f
  keep(A,B)
  keep(C,D)
  keep(E,E)
  mov D,C
  invoke(Lbytes_equal)
  take(E,R)
  take(C,D)
  take(A,B)
  eq Lfind_done
8:
  cmp A,J
  hs Lfind_missing
  product E,K
  byte(r,H,0)
  plus(E,R)
  byte(r,A,0)
  product R,F
  minus(E,R)
  plus(A,1)
  plus(H,1)
  jump 7b
Lfind_missing:
  imm(A,0)
Lfind_done:
  take(J,B)
  take(P,K)
  leave

// Choose two bytes of a needle that are rare in most texts.
// In: B = needle, C = its size, at least 2
// Out: G = offset of one, H = distance of the other one behind it
// Clobbers: D, E, F, R. Preserves: A-C, T, P, K, J, S
Lfind_rare:
  entry
  keep(A,B)
  keep(J,K)
  addr(K,Lbyte_ranks)
  mov J,C
  cmp J,FIND_CHOICES
  ls 1f
  imm(J,FIND_CHOICES)
1:
  // The ranks of the rarest byte at G and of the second one at H
  imm(G,0)
  imm(H,0)
  imm(D,256)
  imm(E,256)
  imm(R,0)
2:
  mov A,B
  plus(A,R)
  byte(a,A,0)
  plus(A,K)
  byte(f,A,0)
  cmp F,D
  hs 3f
  mov H,G
  mov E,D
  mov G,R
  mov D,F
  jump 4f
3:
  cmp F,E
  hs 4f
  mov H,R
  mov E,F
4:
  plus(R,1)
  cmp R,J
  lo 2b
  minus(H,G)
  cmp H,0
  gev 5f
  plus(G,H)
  imm(D,0)
  minus(D,H)
  mov H,D
5:
  take(J,K)
  take(A,B)
  leave

// Compare a candidate in words.
// In: R = candidate, B = needle, C = its size, at least 1
// Out: flags = eq if all bytes are the same, G = offset of the first other word
// Clobbers: D, E, F. Preserves: A-C, H, T, P, K, J, S, R, v2, v3
Lfind_equal:
  imm(G,0)
  mov F,C
  minus(F,8)
  cmp F,0
  negv 3f
1:
  // The last word overlaps the one before.
  cmp G,F
  hs 2f
  mov D,R
  plus(D,G)
  ld(D,D,0)
  mov E,B
  plus(E,G)
  ld(E,E,0)
  plus(G,8)
  cmp D,E
  eq 1b
  ret
2:
  mov D,R
  plus(D,F)
  ld(D,D,0)
  mov E,B
  plus(E,F)
  ld(E,E,0)
  cmp D,E
  ret
3:
  mov D,R
  plus(D,G)
  byte(d,D,0)
  mov E,B
  plus(E,G)
  byte(e,E,0)
  cmp D,E
  ne 4f
  plus(G,1)
  cmp G,C
  lo 3b
  cmp D,D
4:
  ret

// Check for lone surrogates: 0xed followed by at least 0xa0.
Lstring_well:
  ld(A,SP,TEXT_THIS)
  invoke(Ltext_span)
  text_wide B,E,1f
  jump 6f
1:
  mov C,B
  low32 C
  plus(C,A)
  mov D,A
#ifdef __aarch64__
  movi v2.16b,0xed
  movi v3.16b,0xa0
#else
  mov r8d,0xedededed
  movd xmm2,r8d
  pshufd xmm2,xmm2,0
  mov r8d,0xa0a0a0a0
  movd xmm3,r8d
  pshufd xmm3,xmm3,0
#endif
2:
  mov E,D
  plus(E,17)
  cmp E,C
  hi 3f
#ifdef __aarch64__
  ldr q0,[D]
  ldur q1,[D,1]
  cmeq v0.16b,v0.16b,v2.16b
  cmhs v1.16b,v1.16b,v3.16b
  and v0.16b,v0.16b,v1.16b
  umaxv b0,v0.16b
  fmov we,s0
  cbnz E,5f
#else
  movdqu xmm0,[D]
  movdqu xmm1,[D+1]
  pcmpeqb xmm0,xmm2
  movdqa xmm4,xmm1
  pmaxub xmm4,xmm3
  pcmpeqb xmm1,xmm4
  pand xmm0,xmm1
  pmovmskb r8d,xmm0
  test r8d,r8d
  jnz 5f
#endif
  plus(D,16)
  jump 2b
3:
  cmp D,C
  hs 6f
  byte(e,D,0)
  plus(D,1)
  cmp E,237
  ne 3b
  byte(e,D,0)
  cmp E,0xa0
  lo 3b
5:
  cmp R,STRING_METHOD_isWellFormed
  tagged A,2
  eq Lstring_return
  // Replace them in a copy. U+FFFD has three bytes too.
  ld(A,SP,TEXT_THIS)
  invoke(Ltext_span)
  shlq(B,3)
  shrq(B,3)
  invoke(Lcopy_text)
  mov D,A
  untag D
  ld32(c,D,STR_COUNTS)
  plus(C,D)
4:
  cmp D,C
  hs Lstring_return
  byte(e,D,0)
  plus(D,1)
  cmp E,237
  ne 4b
  byte(e,D,0)
  cmp E,0xa0
  lo 4b
  imm(E,0xef)
  put(e,D,-1)
  imm(E,0xbf)
  put(e,D,0)
  imm(E,0xbd)
  put(e,D,1)
  jump 4b
6:
  cmp R,STRING_METHOD_isWellFormed
  tagged A,3
  eq Lstring_return
  ld(A,SP,TEXT_THIS)
  jump Lstring_return

// Remove white space from the ends. The rest is a slice.
Lstring_trim:
  mov T,A
  invoke(Ltext_span)
  mov H,B
  mov D,A
  low32 B
  plus(D,B)
  // A is the start, D the end and E the number of spaces.
  imm(E,0)
  cmp R,STRING_METHOD_trimEnd
  eq 4f
3:
  cmp A,D
  hs Ltext_empty
  byte(b,A,0)
  cmp B,128
  hs 31f
  cmp B,32
  eq 30f
  minus(B,9)
  cmp B,4
  hi 4f
30:
  plus(A,1)
  plus(E,1)
  jump 3b
31:
  invoke(Lspace_utf8)
  jz(B,4f)
  plus(E,1)
  jump 3b
4:
  mov F,A
  cmp R,STRING_METHOD_trimStart
  eq 6f
5:
  cmp D,F
  ls Ltext_empty
  byte(b,D,-1)
  cmp B,128
  hs 51f
  cmp B,32
  eq 50f
  minus(B,9)
  cmp B,4
  hi 6f
50:
  minus(D,1)
  plus(E,1)
  jump 5b
51:
  // A space has two or three bytes.
  mov A,D
  minus(A,2)
  byte(b,A,0)
  cmp B,194
  eq 52f
  minus(A,1)
  cmp A,F
  lo 6f
  byte(b,A,0)
  cmp B,225
  lo 6f
52:
  mov G,A
  invoke(Lspace_utf8)
  jz(B,6f)
  cmp A,D
  ne 6f
  plus(E,1)
  mov D,G
  jump 5b
6:
  mov A,T
  jz(E,Lreturn_value)
  text_units H,H
  minus(H,E)
  mov A,F
  mov B,D
  minus(B,F)
  invoke(Lstring_edges)
  shlq(C,61)
  shlq(H,32)
  bits(B,H)
  bits(B,C)
  jump Ltext_sliced

Lstring_repeat:
  ld(A,SP,TEXT_THIS)
  ld(B,SP,TEXT_A)
  plus(SP,TEXT_FRAME)
  cmp B,0
  negv Lthrow_count
  invoke(Lrepeat)
  leave

// In: A = tagged string, B = count
// Out: A = tagged string
// Clobbers: B, C, D, E, F, G, H, T, vector registers
// Preserves: P, K, J, S, R
Lrepeat:
  entry
  jz(B,Ltext_empty)
  cmp B,1
  eq Lreturn_value
  mov R,A
  mov H,B
  invoke(Ltext_span)
  mov G,B
  mov D,G
  low32 D
  jz(D,Ltext_empty)
  imm(C,POOL_LIMIT)
  cmp H,C
  hs Lthrow_string_length
  mov E,D
  product E,H
  cmp E,C
  hs Lthrow_string_length
  mov C,G
  shrq(C,61)
  cmp C,3
  eq 5f
  // Both counts grow by the same factor.
  mov C,E
  text_units F,G
  product F,H
  shlq(F,32)
  bits(F,E)
  mov B,G
  shrq(B,61)
  shlq(B,61)
  bits(F,B)
  invoke(Ltext_cell)
  st(F,C,STR_COUNTS)
  mov H,E
  mov T,C
  cmp D,1
  eq 4f
  mov G,D
  invoke(Lbytes_copy)
3:
  // Double the copied part.
  mov A,T
  mov C,T
  plus(C,G)
  minus(H,G)
  jz(H,2f)
  mov D,G
  cmp D,H
  ls 1f
  mov D,H
1:
  plus(H,G)
  plus(G,D)
  invoke(Lbytes_copy)
  jump 3b
2:
  mov A,T
  jump Lreturn_string
4:
  // A call of C doesn't preserve T on x64.
  byte(b,A,0)
  mov R,T
  mov A,T
  mov C,H
  system(memset)
  mov A,R
  jump Lreturn_string
5:
  // Every joint makes a pair.
  keep(H,H)
  addr(A,Lempty)
  imm(B,StrTag)
  bits(A,B)
6:
  mov B,R
  invoke(Lconcat_pair)
  ld(H,SP,0)
  minus(H,1)
  st(H,SP,0)
  jnz(H,6b)
  plus(SP,16)
  leave

Lstring_padding:
  mov A,E
  invoke(Lstring_integer)
  st(A,SP,TEXT_A)
  ld(B,SP,TEXT_THIS)
  mov C,B
  rope_node C
  ld(C,C,STR_COUNTS)
  text_units C,C
  minus(A,C)
  cmp A,0
  mov B,A
  ld(A,SP,TEXT_THIS)
  ls Lstring_return
  negv Lstring_return
  st(B,SP,TEXT_A)
  ld(A,SP,TEXT_B)
  imm(B,Tag)
  cmp A,B
  ne 1f
  addr(A,Lpad_space)
  imm(B,StrTag)
  bits(A,B)
  jump 2f
1:
  imm(C,Template)
  invoke(Lunary)
2:
  st(A,SP,TEXT_B)
  mov C,A
  rope_node C
  ld(C,C,STR_COUNTS)
  text_units C,C
  jz(C,8f)
  // Repeat the filler often enough and cut the rest.
  ld(B,SP,TEXT_A)
  imm(D,POOL_LIMIT)
  cmp B,D
  hs Lthrow_string_length
  imm(D,1)
  cmp C,1
  eq 4f
  plus(B,C)
  minus(B,1)
#ifdef __aarch64__
  udiv B,B,C
#else
  mov T,C
  mov A,B
  xor edx,edx
  div T
  mov B,A
  ld(A,SP,TEXT_B)
#endif
4:
  invoke(Lrepeat)
  ld(C,SP,TEXT_A)
  imm(D,0)
  invoke(Ltext_slice)
  ld(B,SP,TEXT_THIS)
  cmp R,STRING_METHOD_padStart
  eq 5f
  mov C,A
  mov A,B
  mov B,C
5:
  invoke(Lconcat_pair)
  jump Lstring_return
8:
  ld(A,SP,TEXT_THIS)
  jump Lstring_return

Lstring_separator:
  mov A,H
  imm(B,Tag)
  cmp A,B
  ne 1f
  imm(A,0xffffffff)
  jump 2f
1:
  invoke(Lto_number)
  invoke(Lto_int32)
  shlq(A,32)
  shrq(A,32)
2:
  st(A,SP,TEXT_B)
  ld(A,SP,TEXT_A)
  imm(B,Tag)
  cmp A,B
  eq 3f
  imm(C,Template)
  invoke(Lunary)
  st(A,SP,TEXT_A)
  jump Lstring_split
3:
  imm(C,91)
  invoke(Lunary)
  ld(D,SP,TEXT_B)
  ld(E,SP,TEXT_THIS)
  plus(SP,TEXT_FRAME)
  jz(D,4f)
  mov B,A
  mov A,E
  imm(C,91)
  invoke(Lbinary)
4:
  leave

// P = rest of the text, J = its end, K = parts left, R = result
#define SPLIT_TEXT 0
#define SPLIT_NEEDLE 8
#define SPLIT_COUNTS 16
#define SPLIT_BYTES 24
#define SPLIT_FRAME 32
Lstring_split:
  keep(P,K)
  keep(J,J)
  minus(SP,SPLIT_FRAME)
  imm(C,91)
  invoke(Lunary)
  mov R,A
  ld(K,SP,SPLIT_FRAME+32+TEXT_B)
  jz(K,Lsplit_done)
  ld(A,SP,SPLIT_FRAME+32+TEXT_A)
  invoke(Ltext_span)
  st(A,SP,SPLIT_NEEDLE)
  mov E,B
  low32 E
  st(E,SP,SPLIT_BYTES)
  mov F,B
  ld(A,SP,SPLIT_FRAME+32+TEXT_THIS)
  invoke(Ltext_span)
  st(B,SP,SPLIT_COUNTS)
  mov P,A
  mov J,A
  low32 B
  plus(J,B)
  jz(E,Lsplit_units)
  shrq(F,61)
  jnz(F,Lsplit_halves)
1:
  mov A,P
  mov D,J
  ld(B,SP,SPLIT_NEEDLE)
  ld(C,SP,SPLIT_BYTES)
  invoke(Lbytes_find)
  st(A,SP,SPLIT_TEXT)
  mov B,A
  jnz(B,2f)
  mov B,J
2:
  mov A,P
  minus(B,P)
  ld(C,SP,SPLIT_COUNTS)
  text_wide C,D,3f
  mov C,B
  shlq(C,32)
  bits(B,C)
  invoke(Ltext_view)
  jump 4f
3:
  invoke(Ltext_piece)
4:
  invoke(Lsplit_push)
  ld(P,SP,SPLIT_TEXT)
  jz(P,Lsplit_done)
  ld(C,SP,SPLIT_BYTES)
  plus(P,C)
  minus(K,1)
  jnz(K,1b)
Lsplit_done:
  mov A,R
  plus(SP,SPLIT_FRAME)
  take(J,B)
  take(P,K)
  jump Lstring_return
// Every unit becomes a string.
Lsplit_units:
  cmp P,J
  hs Lsplit_done
  mov A,P
  invoke(Ltext_decode)
  mov P,A
  mov A,E
  shrq(E,16)
  jz(E,5f)
  // A pair gives two of them.
  mov E,A
  mask(E,1023)
  imm(B,0xdc00)
  bits(E,B)
  st(E,SP,SPLIT_TEXT)
  shrq(A,10)
  imm(B,0xd7c0)
  plus(A,B)
  invoke(Lunit_string)
  invoke(Lsplit_push)
  minus(K,1)
  jz(K,Lsplit_done)
  ld(A,SP,SPLIT_TEXT)
5:
  invoke(Lunit_string)
  invoke(Lsplit_push)
  minus(K,1)
  jnz(K,Lsplit_units)
  jump Lsplit_done
// The separator can be half of a pair. P and J are units of the text here.
Lsplit_halves:
  ld(A,S,HEAP)
  st(A,SP,SPLIT_BYTES)
  ld(A,SP,SPLIT_FRAME+32+TEXT_A)
  invoke(Lflatten)
  invoke(Lstring_units)
  st(A,SP,SPLIT_NEEDLE)
  st(B,SP,SPLIT_COUNTS)
  ld(A,SP,SPLIT_FRAME+32+TEXT_THIS)
  invoke(Lflatten)
  invoke(Lstring_units)
  st(A,SP,SPLIT_TEXT)
  mov J,B
  imm(P,0)
6:
  ld(A,SP,SPLIT_NEEDLE)
  ld(B,SP,SPLIT_COUNTS)
  ld(C,SP,SPLIT_TEXT)
  mov D,J
  mov E,P
  imm(F,1)
  invoke(Lstring_find)
  mov D,P
  mov P,E
  mov C,E
  cmp E,-1
  ne 7f
  mov C,J
7:
  ld(A,SP,SPLIT_FRAME+32+TEXT_THIS)
  invoke(Ltext_slice)
  invoke(Lsplit_push)
  ld(B,SP,SPLIT_COUNTS)
  cmp P,-1
  eq 8f
  plus(P,B)
  minus(K,1)
  jnz(K,6b)
8:
  ld(A,SP,SPLIT_BYTES)
  st(A,S,HEAP)
  jump Lsplit_done

// Append the string A to the new array R.
// Clobbers: A, B, C, D, E, F, G, H, T
Lsplit_push:
  mov C,R
  untag C
  ld(F,C,ARR_LENGTH)
  ld(D,C,ARR_CAPACITY)
  // The word also has the kind of the elements.
  mov E,D
  shrq(E,32)
  jnz(E,1f)
  cmp F,D
  hs 1f
  ld(E,C,ARR_ELEMENTS)
  mov D,F
  shlq(D,3)
  plus(D,E)
  st(A,D,0)
  plus(F,1)
  st(F,C,ARR_LENGTH)
  ret
1:
  entry
  mov B,R
  imm(C,91)
  invoke(Lbinary)
  leave

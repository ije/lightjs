// Move over UTF-16 units of WTF-8 text.
// In: A = character boundary, E = units
// Out: A = character boundary, E = 0, or -1 when A is behind a surrogate pair
//   that the walk splits, or the units that are missing at the end of the text
// Clobbers: G and five vector registers
// Preserves: B, C, D, F, H, T, P, K, J, S, R
Lstring_advance:
  cmp E,UNIT_BLOCK
  lo 4f
  unit_masks
1:
  cmp E,UNIT_BLOCK
  lo 4f
  mov G,A
  mask(G,4095)
  cmp G,4080
  hi 4f
#ifdef __aarch64__
  ldr q0,[A]
  uminv b1,v0.16b
  fmov wg,s1
  cbz G,4f
#else
  movdqu xmm0,[A]
  pxor xmm1,xmm1
  pcmpeqb xmm1,xmm0
  pmovmskb dg,xmm1
  test dg,dg
  jnz 4f
#endif
  count_units G
  minus(E,G)
  plus(A,16)
5:
  // The block can end inside a character that it already counts.
  byte(g,A,0)
  mask(G,0xc0)
  cmp G,0x80
  ne 1b
  plus(A,1)
  jump 5b
4:
  cmp E,0
  eq 2f
  byte(g,A,0)
  cmp G,0
  eq 2f
  plus(A,1)
  minus(E,1)
  cmp G,128
  lo 1b
  plus(A,1)
  cmp G,224
  lo 1b
  plus(A,1)
  cmp G,240
  lo 1b
  plus(A,1)
  minus(E,1)
  cmp E,0
  gev 1b
2:
  ret

// Move back over UTF-16 units of WTF-8 text that has at least so many.
// In: A = character boundary, E = units
// Out: A = character boundary, E = 0, or 1 when A is before a surrogate pair
//   that the walk splits
// Clobbers: G and five vector registers
// Preserves: B, C, D, F, H, T, P, K, J, S, R
Lstring_retreat:
  cmp E,UNIT_BLOCK
  lo 4f
  unit_masks
1:
  cmp E,UNIT_BLOCK
  lo 4f
  minus(A,16)
#ifdef __aarch64__
  ldr q0,[A]
#else
  movdqu xmm0,[A]
#endif
  count_units G
  minus(E,G)
  byte(g,A,0)
  mask(G,0xc0)
  cmp G,0x80
  ne 1b
  // The block starts inside a character that it does not count.
6:
  minus(A,1)
  byte(g,A,0)
  cmp G,192
  lo 6b
  minus(E,1)
  cmp G,240
  lo 1b
  minus(E,1)
  jump 1b
4:
  cmp E,0
  eq 2f
5:
  minus(A,1)
  byte(g,A,0)
  cmp G,128
  lo 3f
  cmp G,192
  lo 5b
  cmp G,240
  lo 3f
  cmp E,1
  eq 2f
  minus(E,1)
3:
  minus(E,1)
  jump 4b
2:
  ret

// Load the last position used in a text into T, F and H like Lstring_last. Go
// to OTHER without one.
// Clobbers: G
.macro last_position text,other
  weak_row T,\text,G,STRING_CURSOR_BITS,STRING_CURSOR_OFFSET
  ld(G,T,CURSOR_TEXT)
  cmp G,\text
  ne \other
  ld(F,T,CURSOR_EPOCH)
  ld(G,S,REGEXP_EPOCH)
  cmp F,G
  ne \other
  ld32(h,T,CURSOR_UNITS)
  ld(F,T,CURSOR_AT)
.endm

// Find the last position used in a text.
// In: A = raw flat text
// Out: T = cursor row, F = character boundary, H = units before it. Without
//   a position they are the start of the text and 0.
// Clobbers: G
// Preserves: A, B, C, D, E, P, K, J, S, R
Lstring_last:
  last_position A,1f
  ret
1:
  mov F,A
  imm(H,0)
  ret

// Move to a UTF-16 position in WTF-8 text, from the start or from the last
// position used in this string, whichever is closer.
// In: A = raw flat text, C = units
// Out: A = character boundary at or after C, or the end, H = units before A
// Clobbers: E, F, G, T and five vector registers
// Preserves: B, C, D, P, K, J, S, R
Lstring_seek:
  entry
  cmp C,STRING_CURSOR_MIN
  hs 5f
  // A short walk starts at the start and is not worth remembering.
  mov E,C
  invoke(Lstring_advance)
  mov H,C
  minus(H,E)
  leave
5:
  invoke(Lstring_last)
  jump 6f
// Lstring_seek with the last position in T, F and H from Lstring_last.
Lstring_walk:
  entry
6:
  keep(A,T)
  mov E,C
  shlq(E,1)
  cmp E,H
  hs 1f
  mov F,A
  imm(H,0)
1:
  mov A,F
  cmp H,C
  hi 2f
  mov E,C
  minus(E,H)
  invoke(Lstring_advance)
  mov H,C
  minus(H,E)
  jump 3f
2:
  mov E,H
  minus(E,C)
  invoke(Lstring_retreat)
  mov H,C
  cmp E,0
  eq 3f
  // Pass the pair that the position splits.
  plus(A,4)
  plus(H,1)
3:
  take(E,T)
  invoke(Lstring_cursor)
  leave

// Remember a position and add its distance from the last one to the walked
// units. Only immutable literals and pooled text keep their address and
// contents until the next collection.
// In: A = character boundary, E = raw text, H = units before A,
//   T = cursor row
// Clobbers: F, G
// Preserves: A, B, C, D, E, H, T, P, K, J, S, R
Lstring_cursor:
  cmp H,STRING_CURSOR_MIN
  lo 1f
  ld(F,S,APPEND_OPEN)
  untag F
  cmp E,F
  eq 1f
  ld(F,T,CURSOR_TEXT)
  cmp E,F
  ne 2f
  ld(F,T,CURSOR_EPOCH)
  ld(G,S,REGEXP_EPOCH)
  cmp F,G
  ne 2f
  ld(F,T,CURSOR_UNITS)
  jump 3f
2:
  ld(F,S,POOL_FRESH)
  cmp E,F
  hs 1f
  mov F,S
  plus(F,STRINGS)
  cmp E,F
  lo 1f
  st(E,T,CURSOR_TEXT)
  ld(F,S,REGEXP_EPOCH)
  st(F,T,CURSOR_EPOCH)
  imm(F,0)
3:
  st(A,T,CURSOR_AT)
  mov G,F
  low32 G
  shrq(F,32)
  cmp G,H
  lo 4f
  plus(F,G)
  minus(F,H)
  jump 5f
4:
  minus(F,G)
  plus(F,H)
5:
  st32(h,T,CURSOR_UNITS)
  st32(f,T,CURSOR_WALKED)
1:
  ret

// Tell whether a search should use decoded units instead of walking to its
// position. Repeated long walks cost more than decoding the text once.
// In: A = raw flat text, C = units, T, F and H from Lstring_last
// Out: G = 0 to walk
// Clobbers: E
// Preserves: A, B, C, D, F, H, T, P, K, J, S, R
Lstring_far:
  // Lstring_walk can also start at the start of the text.
  mov E,H
  minus(E,C)
  cmp E,C
  ls 1f
  mov E,C
  cmp H,C
  hs 1f
  minus(E,H)
1:
  imm(G,0)
  cmp E,WALK_MIN
  lo 2f
  jnz(H,3f)
2:
  ret
3:
  entry
  keep(A,B)
  keep(C,D)
  keep(F,H)
  keep(T,T)
  invoke(Lshared_units)
  mov G,A
  take(T,E)
  take(F,H)
  take(C,D)
  take(A,B)
  jnz(G,4f)
  ld32(e,T,CURSOR_WALKED)
  mov G,C
  shlq(G,WALK_SHIFT)
  cmp E,G
  imm(G,0)
  ls 4f
  st32(g,T,CURSOR_WALKED)
  imm(G,1)
4:
  leave

// Bytes of false candidates that a search accepts before it hashes
#define FALSE_BYTES 4096
// Time to reject a long candidate by its last word, in steps of the search
#define FALSE_COST 2

// Find NUL-terminated bytes. Test the first two bytes in blocks and switch
// to a rolling hash when most of the time goes to false candidates.
// In: A = text, B = needle, C = its length, at least 1
// Out: A = first match or 0
// Clobbers: B-H, T. Preserves: P, K, J, S, R
Lbytes_find:
  imm(E,FALSE_BYTES)
// Lbytes_find for a caller that searches again behind the match.
// In: E = bytes of false candidates to accept besides those that a long
//   search pays for
Lbytes_find_again:
  entry
  mov R,E
  keep(P,K)
  keep(J,J)
  mov P,A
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
Lbytes_scan:
  mov F,A
  mask(F,4095)
  cmp F,4079
  hi 3f
#ifdef __aarch64__
  ldr q0,[A]
  ldr q1,[A,H]
  cmeq v4.16b,v0.16b,v2.16b
  cmeq v1.16b,v1.16b,v3.16b
  cmeq v0.16b,v0.16b,0
  and v1.16b,v1.16b,v4.16b
  orr v0.16b,v0.16b,v1.16b
  shrn v0.8b,v0.8h,4
  fmov F,d0
  cbnz F,2f
#else
  movdqu xmm0,[A]
  movdqu xmm1,[A+H]
  pxor xmm4,xmm4
  pcmpeqb xmm4,xmm0
  pcmpeqb xmm0,xmm2
  pcmpeqb xmm1,xmm3
  pand xmm0,xmm1
  por xmm0,xmm4
  pmovmskb F,xmm0
  test F,F
  jnz 2f
#endif
  plus(A,16)
  jump Lbytes_scan
2:
  // J keeps the other candidates of the block.
#ifdef __aarch64__
  rbit G,F
  clz G,G
  lsr J,F,G
  lsr J,J,4
  add A,A,G,lsr 2
#else
  bsf rcx,F
  mov J,F
  shr J,cl
  shr J,1
  add A,rcx
#endif
  jump 32f
3:
  imm(J,0)
32:
  mov F,A
  mov G,B
  cmp C,8
  lo 4f
  mask(F,4095)
  plus(F,C)
  cmp F,4096
  hi 38f
  // Compare words, the last one first. NUL ends the text.
  byte(d,A,0)
  jz(D,Lbytes_missing)
  mov F,A
  plus(F,C)
  plus(G,C)
  mov K,C
33:
  ld(D,F,-8)
  ld(E,G,-8)
  cmp D,E
  ne 34f
  minus(F,8)
  minus(G,8)
  minus(K,8)
  cmp K,8
  hs 33b
  ld(D,A,0)
  ld(E,B,0)
  cmp D,E
  eq Lbytes_found
34:
  mov F,C
  minus(F,K)
  shrq(F,3)
  plus(F,FALSE_COST)
  jump 5f
38:
  mov F,A
4:
  byte(e,G,0)
  jz(E,Lbytes_found)
  byte(d,F,0)
  plus(F,1)
  plus(G,1)
  cmp D,E
  eq 4b
  jz(D,Lbytes_missing)
  minus(F,A)
5:
  // T is the time for false candidates.
  plus(T,F)
  plus(A,1)
  mov F,A
  minus(F,P)
  shlq(F,2)
  plus(F,R)
  cmp T,F
  hi 6f
  jz(J,Lbytes_scan)
  mov F,J
  jump 2b
6:
  // D and E hash the needle and the text, F is the factor of a leaving byte.
  mov G,B
  mov H,A
  mov T,C
  imm(D,0)
  imm(E,0)
  imm(F,1)
#ifdef __aarch64__
  mov wk,0x79b1
  movk wk,0x9e37,lsl 16
#else
  mov r13d,0x9e3779b1
#endif
5:
  product D,K
  byte(j,G,0)
  plus(D,J)
  product E,K
  byte(j,H,0)
  jz(J,Lbytes_missing)
  plus(E,J)
  product F,K
  plus(G,1)
  plus(H,1)
  minus(T,1)
  jnz(T,5b)
6:
  cmp D,E
  ne 8f
  mov G,B
  mov T,A
7:
  byte(j,G,0)
  jz(J,Lbytes_found)
  byte(r,T,0)
  plus(G,1)
  plus(T,1)
  cmp J,R
  eq 7b
8:
  byte(j,H,0)
  jz(J,Lbytes_missing)
  product E,K
  plus(E,J)
  byte(j,A,0)
  product J,F
  minus(E,J)
  plus(A,1)
  plus(H,1)
  jump 6b
Lbytes_missing:
  imm(A,0)
Lbytes_found:
  take(J,B)
  take(P,K)
  leave

// Measure a needle for a search in WTF-8 bytes.
// In: B = raw flat text
// Out: D = bytes, or -1 if the needle has a lone surrogate
// Clobbers: E
// Preserves: A, B, C, F, G, H, T, P, K, J, S, R
Lneedle_bytes:
  mov D,B
1:
  byte(e,D,0)
  plus(D,1)
  cmp E,0
  eq 2f
  cmp E,237
  ne 1b
  byte(e,D,0)
  cmp E,160
  lo 1b
  imm(D,-1)
  ret
2:
  minus(D,1)
  minus(D,B)
  ret

// Count the units that start in a part of WTF-8 text.
// In: A = end, B = start, H = units before it
// Out: H = units before A
// Clobbers: B, F, G and five vector registers
// Preserves: A, C, D, E, T, P, K, J, S, R
Lunits_between:
  mov F,A
  minus(F,B)
  cmp F,16
  lo 2f
  unit_masks
1:
#ifdef __aarch64__
  ldr q0,[B],16
#else
  movdqu xmm0,[B]
  add B,16
#endif
  count_units G
  plus(H,G)
  minus(F,16)
  cmp F,16
  hs 1b
2:
  cmp F,8
  lo 3f
  ld(G,B,0)
  imm(F,0x8080808080808080)
  mask(G,F)
  jnz(G,3f)
  plus(B,8)
  plus(H,8)
3:
  cmp B,A
  hs 5f
  byte(g,B,0)
  plus(B,1)
  cmp G,128
  lo 4f
  cmp G,192
  lo 3b
  cmp G,240
  lo 4f
  plus(H,1)
4:
  plus(H,1)
  jump 3b
5:
  ret

// In T of Lsearch_place: each unit of the text is a byte
#define PLACE_ASCII 1

// Move to the position of a search.
// In: A = raw flat text, C = units, E = the same text as a tagged string
// Out: A = character boundary at or after C, or the end, or 0 if the decoded
//   units are the better way, C = units, at least 0, E = C less the units
//   before A, T = cursor row that has this position, PLACE_ASCII or 0
// Clobbers: F, G, H and five vector registers
// Preserves: B, D, P, K, J, S, R
Lsearch_place:
  cmp C,0
  gev 1f
  imm(C,0)
1:
  if_rope E,3f
  cmp C,STRING_CURSOR_MIN
  hs 5f
2:
  // A short walk is not worth remembering.
  imm(T,0)
  mov E,C
  jump Lstring_advance
3:
  rope_node E
  ld(E,E,16)
  mov F,E
  low32 F
  shlq(E,3)
  shrq(E,35)
  cmp E,F
  ne 4f
  imm(T,PLACE_ASCII)
  mov F,E
  imm(E,0)
  cmp C,F
  hi 31f
  plus(A,C)
  ret
31:
  plus(A,F)
  mov E,C
  minus(E,F)
  ret
4:
  cmp C,STRING_CURSOR_MIN
  lo 2b
5:
  last_position A,6f
  mov E,C
  minus(E,H)
  cmp E,UNIT_BLOCK
  hs 7f
  ld(G,S,APPEND_OPEN)
  untag G
  cmp G,A
  eq 7f
  // The next position is often near the last one.
  entry
  mov A,F
  invoke(Lstring_advance)
  mov H,C
  minus(H,E)
  st32(h,T,CURSOR_UNITS)
  st(A,T,CURSOR_AT)
  leave
6:
  mov F,A
  imm(H,0)
7:
  entry
  invoke(Lstring_far)
  jnz(G,8f)
  invoke(Lstring_walk)
  mov E,C
  minus(E,H)
  imm(T,0)
  leave
8:
  imm(A,0)
  leave

// Load the operands of Lsearch_place from the frame of a search.
.macro search_place
  ld(A,SP,32)
  untag A
  ld(C,SP,24)
  ld(E,SP,8)
  invoke(Lsearch_place)
  jz(A,Lstring_decode_units)
.endm

// Compare the bytes at the position unless a surrogate may be split.
Lstring_bytes_start:
  search_place
  cmp E,0
  negv Lstring_decode_units
  ld(B,SP,16)
  untag B
1:
  byte(c,B,0)
  cmp C,0
  eq Lstring_true
  cmp C,237
  eq Lstring_decode_units
  byte(d,A,0)
  plus(A,1)
  plus(B,1)
  cmp C,D
  eq 1b
Lstring_false:
  literal Tag+2
  jump Lstring_return
Lstring_true:
  literal Tag+3
  jump Lstring_return

// Compare the bytes before the position in the same way. The slot at 8 has the
// receiver as it was before flattening: a node knows its size.
Lstring_bytes_end:
  ld(A,SP,8)
  if_rope A,1f
  untag A
  invoke(Lstring_last)
  jnz(H,3f)
  system(strlen)
  // Remember the end of a long text instead of measuring it each time.
  cmp A,END_MEASURE
  hs 3f
  jump 2f
1:
  rope_node A
  ld(A,A,16)
  // The count includes the bytes that joined surrogates save.
  cmp A,0
  negv 3f
  low32 A
2:
  // A text never has more units than bytes.
  ld(C,SP,24)
  cmp C,A
  negv 3f
  ld(C,SP,32)
  untag C
  plus(A,C)
  jump 4f
3:
  search_place
  cmp E,0
  negv Lstring_decode_units
4:
  ld(B,SP,16)
  untag B
  invoke(Lneedle_bytes)
  cmp D,0
  negv Lstring_decode_units
  ld(C,SP,32)
  untag C
  mov E,A
  minus(E,C)
  cmp E,D
  lo Lstring_false
  minus(A,D)
  mov C,D
  system(memcmp)
  low32 A
  cmp A,0
  eq Lstring_true
  jump Lstring_false

// Find a needle without lone surrogates in the WTF-8 bytes. A match then
// starts at a character. Count the units before it only for the index.
Lstring_bytes_find:
  ld(B,SP,16)
  untag B
  invoke(Lneedle_bytes)
  cmp D,1
  negv Lstring_decode_units
  search_place
  mov H,C
  minus(H,E)
  keep(T,H)
  cmp R,STRING_METHOD_lastIndexOf
  eq Lstring_bytes_last
  keep(A,A)
  mov C,D
  invoke(Lbytes_find)
  take(B,G)
  take(T,H)
  cmp R,STRING_METHOD_includes
  eq 3f
  jz(A,Lstring_bytes_missing)
  cmp T,PLACE_ASCII
  eq 2f
  invoke(Lunits_between)
  jump Lstring_bytes_found
2:
  mov G,A
  minus(G,B)
  plus(H,G)
  jump Lstring_bytes_index
3:
  jz(A,Lstring_false)
  jump Lstring_true

// Remember the match at A and return the units before it from H. T is from
// Lsearch_place.
Lstring_bytes_found:
  jz(T,1f)
  st32(h,T,CURSOR_UNITS)
  st(A,T,CURSOR_AT)
  jump Lstring_bytes_index
1:
  cmp H,STRING_CURSOR_MIN
  lo Lstring_bytes_index
  ld(E,SP,32)
  untag E
  weak_row T,E,G,STRING_CURSOR_BITS,STRING_CURSOR_OFFSET
  invoke(Lstring_cursor)
Lstring_bytes_index:
  mov A,H
  jump Lstring_number
Lstring_bytes_missing:
  imm(A,-1)
  jump Lstring_number

// Search the bytes back from A and count the units on the way.
Lstring_bytes_last:
  keep(A,A)
  cmp H,C
  ls 1f
  minus(A,1) // C is inside a character
1:
  mov C,D
  ld(D,SP,64)
  untag D
  // The last place for a match leaves room for the needle.
  mov E,A
  mov G,A
  plus(G,C)
2:
  cmp E,G
  eq 3f
  byte(f,E,0)
  plus(E,1)
  jnz(F,2b)
  minus(E,1)
3:
  mov A,E
  minus(A,C)
  invoke(Lsearch_bytes_last)
  take(C,G)
  take(T,H)
  jz(A,Lstring_bytes_missing)
  mov D,A
  mov B,A
  mov A,C
  mov E,H
  imm(H,0)
  cmp T,PLACE_ASCII
  ne 4f
  minus(A,D)
  mov H,E
  minus(H,A)
  jump Lstring_bytes_index
4:
  invoke(Lunits_between)
  minus(E,H)
  mov H,E
  mov A,D
  jump Lstring_bytes_found

Lstring_search:
  ld(C,SP,24)
  invoke(Lstring_clamp)
  keep(C,R)
  keep(A,B)
  ld(A,SP,48)
  invoke(Lstring_shared)
  take(C,D)
  take(E,R)
  imm(F,1)
  cmp R,STRING_METHOD_lastIndexOf
  ne 1f
  imm(F,-1)
  jump 3f
1:
  cmp R,STRING_METHOD_endsWith
  ne 2f
  minus(E,B)
2:
  cmp R,STRING_METHOD_startsWith
  eq 4f
  cmp R,STRING_METHOD_endsWith
  ne 3f
4:
  imm(F,0)
3:
  invoke(Lstring_find)
  mov A,E
  cmp R,STRING_METHOD_lastIndexOf
  ls Lstring_number
  literal Tag+2
  cmp E,-1
  eq Lstring_return
  plus(A,1)
  jump Lstring_return

// Find A[0..B) in C[0..D). E is the starting index and F the step.
Lstring_find:
  cmp B,D
  hi 4f
  mov T,D
  minus(T,B)
  cmp E,T
  ls 1f
  cmp F,-1
  ne 4f
  mov E,T
1:
  cmp B,0
  eq 5f
  cmp F,1
  eq Lunits_find
  hi 6f
  mov H,E
  shlq(H,1)
  plus(H,C)
  mov G,B
  keep(A,C)
  keep(D,E)
3:
  read16(d,A)
  read16(e,H)
  cmp D,E
  ne 7f
  plus(A,2)
  plus(H,2)
  minus(G,1)
  jnz(G,3b)
  take(D,E)
  take(A,C)
  ret
7:
  take(D,E)
  take(A,C)
4:
  imm(E,-1)
5:
  ret
6:
  entry
  keep(A,B)
  keep(C,D)
  mov D,C
  mov C,B
  mov B,A
  shlq(C,1)
  mov A,E
  shlq(A,1)
  plus(A,D)
  invoke(Lsearch_units_last)
  mov E,A
  take(C,D)
  take(A,B)
  jz(E,7f)
  minus(E,C)
  shrq(E,1)
  leave
7:
  imm(E,-1)
  leave

.macro load_step reg,base,size
#ifdef __aarch64__
  .if \size == 1
    ldrb \reg,[\base]
  .else
    ldrh \reg,[\base]
  .endif
#else
  .if \size == 1
    movzx \reg,byte ptr [\base]
  .else
    movzx \reg,word ptr [\base]
  .endif
#endif
.endm
#ifdef __aarch64__
#define read_step(r,b) load_step w##r,b,\size
#else
#define read_step(r,b) load_step q##r,b,\size
#endif

// Search back from A for a needle of C bytes at B in steps of \size bytes.
// Switch to a rolling hash like Lbytes_find.
// In: A = highest place, B = needle, C = its size, at least one step,
//   D = lowest place
// Out: A = last match or 0
// Clobbers: E, F, G, H, T. Preserves: B, C, D, P, K, J, S, R
.macro search_last size
  entry
  keep(P,K)
  keep(J,D)
  mov P,A
  mov R,A
  imm(T,0)
  read_step(j,B)
1:
  cmp P,D
  lo 7f
  read_step(e,P)
  minus(P,\size)
  cmp E,J
  ne 1b
  plus(P,\size)
  mov F,B
  mov G,P
  mov H,C
2:
  read_step(a,F)
  read_step(e,G)
  cmp A,E
  ne 3f
  plus(F,\size)
  plus(G,\size)
  minus(H,\size)
  jnz(H,2b)
  jump 8f
3:
  // T is the size of the false candidates.
  minus(F,B)
  plus(T,F)
  minus(P,\size)
  mov G,R
  minus(G,P)
  shlq(G,2)
  plus(G,4096)
  cmp T,G
  ls 1b
  cmp P,D
  lo 7f
  // E and F hash the needle and the text, G is the factor of a leaving step.
  calendar_const H,0x9e3779b1
  mov K,C
  imm(E,0)
  imm(F,0)
  imm(G,1)
4:
  minus(K,\size)
  product E,H
  mov T,B
  plus(T,K)
  read_step(j,T)
  plus(E,J)
  product F,H
  mov T,P
  plus(T,K)
  read_step(j,T)
  plus(F,J)
  product G,H
  jnz(K,4b)
5:
  cmp E,F
  ne 6f
  // Compare whole windows. K counts up to the size.
  imm(K,0)
51:
  mov T,B
  plus(T,K)
  read_step(j,T)
  mov T,P
  plus(T,K)
  read_step(a,T)
  cmp J,A
  ne 6f
  plus(K,\size)
  cmp K,C
  lo 51b
  jump 8f
6:
  mov T,P
  plus(T,C)
  minus(T,\size)
  read_step(j,T)
  product J,G
  product F,H
  minus(F,J)
  minus(P,\size)
  cmp P,D
  lo 7f
  read_step(j,P)
  plus(F,J)
  jump 5b
7:
  imm(P,0)
8:
  mov A,P
  take(J,D)
  take(P,K)
  leave
.endm
Lsearch_bytes_last:
  search_last 1
Lsearch_units_last:
  search_last 2

// Find units like Lbytes_find: switch to a rolling hash when most of the time
// goes to false candidates.
// In: A = needle, B = its count, at least 1, C = text, D = its count,
//   E = first index, at most D - B
// Out: E = index of the first match or -1
// Clobbers: F, G, H, T. Preserves: A, B, C, D, P, K, J, S, R
Lunits_find:
  entry
  keep(P,K)
  keep(J,D)
  keep(A,C)
  mov P,E
  shlq(P,1)
  plus(P,C)
  // K is the last place for a match and R bounds the time.
  mov K,D
  minus(K,B)
  shlq(K,1)
  plus(K,C)
  mov R,P
  minus(R,B)
  minus(R,B)
  imm(T,0)
  read16(j,A)
#ifdef __aarch64__
  dup v2.8h,wj
#else
  movd xmm2,r14d
  pshuflw xmm2,xmm2,0
  punpcklqdq xmm2,xmm2
#endif
1:
  // Look for the first unit in eight places.
  mov G,P
  plus(G,14)
  cmp G,K
  hi 12f
#ifdef __aarch64__
  ldr q0,[P]
  cmeq v0.8h,v0.8h,v2.8h
  shrn v0.8b,v0.8h,4
  fmov G,d0
  cbz G,11f
  rbit G,G
  clz G,G
  add P,P,G,lsr 2
#else
  movdqu xmm0,[P]
  pcmpeqw xmm0,xmm2
  pmovmskb G,xmm0
  test G,G
  jz 11f
  bsf G,G
  add P,G
#endif
  jump 2f
11:
  plus(P,16)
  jump 1b
12:
  cmp P,K
  hi 9f
  read16(d,P)
  cmp D,J
  eq 2f
  plus(P,2)
  jump 1b
2:
  mov F,A
  mov G,P
  mov H,B
3:
  read16(d,F)
  read16(e,G)
  cmp D,E
  ne 4f
  plus(F,2)
  plus(G,2)
  minus(H,1)
  jnz(H,3b)
  jump 8f
4:
  minus(F,A)
  plus(T,F)
  plus(P,2)
  mov G,P
  minus(G,R)
  shlq(G,2)
  cmp T,G
  ls 1b
  cmp P,K
  hi 9f
  // D and E hash the needle and the text, T is the factor of a leaving unit.
  calendar_const J,0x9e3779b1
  mov F,A
  mov G,P
  mov H,B
  imm(D,0)
  imm(E,0)
  imm(T,1)
5:
  product D,J
  read16(r,F)
  plus(D,R)
  product E,J
  read16(r,G)
  plus(E,R)
  product T,J
  plus(F,2)
  plus(G,2)
  minus(H,1)
  jnz(H,5b)
6:
  cmp D,E
  ne 7f
  mov F,A
  mov H,P
61:
  cmp H,G
  eq 8f
  read16(r,F)
  read16(c,H)
  plus(F,2)
  plus(H,2)
  cmp R,C
  eq 61b
7:
  cmp P,K
  hs 9f
  product E,J
  read16(r,G)
  plus(E,R)
  read16(r,P)
  product R,T
  minus(E,R)
  plus(P,2)
  plus(G,2)
  jump 6b
8:
  mov E,P
  take(A,C)
  minus(E,C)
  shrq(E,1)
  jump 1f
9:
  take(A,C)
  imm(E,-1)
1:
  take(J,D)
  take(P,K)
  leave

// Scan the white space at both ends. The rest is a slice.
Lstring_trim:
  keep(A,A)
  if_rope A,1f
  untag A
  system(strlen)
  mov H,A
  imm(G,0)
  ld(A,SP,0)
  untag A
  jump 2f
1:
  mov G,A
  rope_node G
  ld(G,G,16)
  invoke(Lflatten)
  untag A
  mov H,G
  low32 H
  cmp G,0
  negv 1f
  jump 2f
1:
  // Joined surrogates are shorter than the count.
  keep(A,G)
  system(strlen)
  mov H,A
  take(A,G)
2:
  mov T,A
  // A is the start, D the end and E the number of spaces.
  imm(E,0)
  mov D,T
  plus(D,H)
  cmp R,STRING_METHOD_trimEnd
  eq 4f
3:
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
  cmp B,0
  eq 4f
  plus(E,1)
  jump 3b
4:
  mov F,A
  cmp R,STRING_METHOD_trimStart
  eq 6f
5:
  cmp D,F
  ls 6f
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
  invoke(Lspace_utf8)
  cmp B,0
  eq 6f
  cmp A,D
  ne 6f
  plus(E,1)
  minus(D,2)
  byte(b,D,0)
  cmp B,194
  eq 5b
  minus(D,1)
  jump 5b
6:
  mov C,D
  minus(C,F)
  cmp C,H
  ne 7f
  take(A,B)
  leave
7:
  mov D,F
  minus(D,T)
  mov F,G
  shlq(F,3)
  shrq(F,35)
  cmp C,STR_NODE_MIN
  lo 8f
  jnz(F,8f)
  // Only a slice of flat text without a header has to count its units.
  keep(C,D)
  keep(E,H)
  mov A,T
  mov D,H
  invoke(Lunits_of)
  mov T,A
  mov F,D
  shrq(F,32)
  take(E,H)
  take(C,D)
8:
  minus(F,E)
  shlq(F,32)
  // Lstring_cut expects the frame of a slice.
  ld(E,S,HEAP)
  minus(SP,32)
  st(E,SP,0)
  jump Lstring_cut

Lstring_repeat:
  ld(A,SP,0)
  ld(B,SP,16)
  plus(SP,32)
  cmp A,0
  negv Lthrow_count
  ne 1f
  addr(A,Lempty)
  jump Lreturn_string
1:
  untag B
  byte(c,B,0)
  cmp C,0
  ne 2f
  mov A,B
  jump Lreturn_string
2:
  mov F,B
  mov R,A
  ld(A,S,HEAP)
  mov D,A
  mov C,S
  plus(C,SCRIPT_SIZE)
  minus(C,1)
3:
  byte(e,B,0)
  cmp E,0
  eq 4f
  cmp D,C
  hs Lthrow_string_length
  put(e,D,0)
  plus(B,1)
  plus(D,1)
  jump 3b
4:
  mov B,F
  minus(R,1)
  cmp R,0
  eq 5f
  byte(e,B,0)
  cmp E,237
  ne 6f
  keep(A,F)
  mov B,A
  mov A,F
  invoke(Lstring_boundary)
  mov B,A
  take(A,F)
  jump 3b
6:
  // Double the copied prefix, then copy any remaining partial block.
  mov F,D
  minus(F,A)
  mov H,C
  minus(H,D)
  cmp R,H
  hi Lthrow_string_length
  product R,F
  cmp R,H
  hi Lthrow_string_length
  mov B,A
6:
  mov C,D
  minus(C,B)
  cmp C,R
  ls 7f
  mov C,R
7:
  minus(R,C)
  mov A,D
  plus(D,C)
  keep(B,D)
  system(memcpy)
  take(B,D)
  cmp R,0
  ne 6b
  mov A,B
  imm(E,0)
5:
  put(e,D,0)
  plus(D,1)
  st(D,S,HEAP)
  jump Lreturn_pooled_result

// Join a trailing high surrogate and a leading low surrogate when copying.
Lstring_boundary:
  byte(e,A,1)
  minus(E,176)
  cmp E,15
  hi 1f
  byte(g,A,2)
  minus(G,128)
  cmp G,63
  hi 1f
  entry
  mov F,A
  plus(F,3)
  imm(A,0xdc00)
  shlq(E,6)
  bits(A,E)
  bits(A,G)
  mov R,B
  invoke(Lencode_utf8)
  mov A,F
  leave
1:
  ret

Lstring_concat:
  cmp F,0
  eq 2f
1:
  minus(D,16)
  keep(D,F)
  keep(A,R)
  ld(A,D,0)
  imm(C,Template)
  invoke(Lunary_code)
  take(B,R)
  imm(C,43)
  invoke(Lbinary)
  take(D,F)
  minus(F,1)
  cmp F,0
  ne 1b
2:
  leave

Lstring_well:
  mov C,A
  mov D,B
1:
  cmp D,0
  eq 5f
  read16(e,C)
  shrq(E,10)
  cmp E,55
  eq 3f
  cmp E,54
  ne 4f
  cmp D,1
  eq 3f
  mov F,C
  plus(F,2)
  read16(e,F)
  shrq(E,10)
  cmp E,55
  ne 3f
  plus(C,2)
  minus(D,1)
  jump 4f
3:
  cmp R,STRING_METHOD_isWellFormed
  ne 2f
  literal Tag+2
  jump Lstring_return
2:
  imm(E,0xfffd)
  write16(e,C)
4:
  plus(C,2)
  minus(D,1)
  jump 1b
5:
  cmp R,STRING_METHOD_isWellFormed
  ne Lstring_result
  literal Tag+3
  jump Lstring_return

Lstring_padding:
  mov A,E
  invoke(Lstring_integer)
  st(A,SP,0)
  cmp A,0
  negv 3f
  ld(B,SP,16)
  addr(A,Llength_name)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  invoke(Lto_int32)
  ld(B,SP,0)
  cmp A,B
  hs 3f
  ld(A,SP,8)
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
  st(A,SP,8)
  untag A
  byte(b,A,0)
  cmp B,0
  ne Lstring_decode
3:
  ld(A,SP,16)
  plus(SP,32)
  leave

Lstring_pad:
  keep(A,B)
  ld(A,SP,40)
  invoke(Lstring_units)
  take(C,D)
  ld(F,SP,16)
  minus(F,D)
  ld(G,S,HEAP)
  mov H,F
  plus(H,D)
  shlq(H,1)
  plus(H,G)
  mov E,S
  plus(E,SCRIPT_SIZE)
  cmp H,E
  hi Lthrow_string_length
  st(H,S,HEAP)
  mov T,G
  cmp R,STRING_METHOD_padStart
  mov R,A
  eq 2f
1:
  cmp D,0
  eq 2f
  read16(e,C)
  write16(e,G)
  plus(C,2)
  plus(G,2)
  minus(D,1)
  jump 1b
2:
  mov H,R
  mov E,B
3:
  cmp F,0
  ne 4f
  cmp D,0
  ne 1b
  mov A,T
  ld(B,SP,16)
  jump Lstring_result
4:
  cmp E,0
  eq 2b
  read16(a,H)
  write16(a,G)
  plus(H,2)
  plus(G,2)
  minus(F,1)
  minus(E,1)
  jump 3b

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
  st(A,SP,8)
  ld(A,SP,0)
  imm(B,Tag)
  cmp A,B
  eq 3f
  imm(C,Template)
  invoke(Lunary)
  st(A,SP,0)
  jump Lstring_decode
3:
  imm(C,91)
  invoke(Lunary)
  ld(D,SP,8)
  ld(E,SP,16)
  plus(SP,32)
  cmp D,0
  eq 4f
  mov B,A
  mov A,E
  imm(C,91)
  invoke(Lbinary)
4:
  leave

// Make the string of a part of flat text, which has no half of a surrogate
// pair that the text joins.
// In: A = raw text, C = bytes
// Out: A = string
// Clobbers: B-H, T
// Preserves: P, K, J, S, R
Lpart_text:
  cmp C,1
  ls 5f
  entry
  mov T,A
  cmp C,31
  hi 3f
  mask(A,4095)
  cmp A,4096-32
  hi 3f
  ld(D,S,HEAP)
  ld(E,S,POOL_AT)
  cmp D,E
  lo 3f
  // Short text has a cell of 32 bytes.
  mov E,C
  imm(B,32)
  invoke(Lreserve)
#ifdef __aarch64__
  ldp q0,q1,[T]
  stp q0,q1,[C]
#else
  movdqu xmm0,[T]
  movdqu xmm1,[T+16]
  movdqu [C],xmm0
  movdqu [C+16],xmm1
#endif
  mov A,C
  plus(C,E)
  imm(E,0)
  put(e,C,0)
  jump Lreturn_string
3:
  ld(A,S,HEAP)
  mov R,A
  mov D,A
  plus(D,C)
  mov E,S
  plus(E,SCRIPT_SIZE)
  cmp D,E
  hs Lthrow_string_length
  imm(E,0)
  put(e,D,0)
  plus(D,1)
  st(D,S,HEAP)
  mov B,T
  system(memcpy)
  mov A,R
  jump Lreturn_pooled_result
5:
  addr(B,Lempty)
  jz(C,6f)
  byte(a,A,0)
  shlq(A,2)
  addr(B,Lbyte_strings)
  plus(B,A)
6:
  imm(A,StrTag)
  bits(A,B)
  ret

// Split the WTF-8 bytes, unless the separator is empty or has a lone
// surrogate. A limit then also bounds the search.
Lstring_split_bytes:
  ld(A,SP,32)
  if_rope A,Lstring_decode_units
  ld(B,SP,16)
  untag B
  invoke(Lneedle_bytes)
  cmp D,1
  negv Lstring_split_units
  // P is the start of a part, K the size of the separator and J its text.
  keep(P,K)
  keep(J,J)
  mov P,A
  untag P
  mov K,D
  mov J,B
  imm(C,91)
  invoke(Lunary)
  mov R,A
1:
  ld(A,SP,24+32)
  jz(A,4f)
  minus(A,1)
  st(A,SP,24+32)
  mov A,P
  mov B,J
  mov C,K
  mov E,K
  shlq(E,3)
  invoke(Lbytes_find_again)
  keep(A,A)
  jnz(A,2f)
  mov A,P
  system(strlen)
  plus(A,P)
2:
  mov C,A
  minus(C,P)
  mov A,P
  invoke(Lpart_text)
  mov B,R
  imm(C,91)
  invoke(Lbinary)
  take(P,A)
  jz(P,4f)
  plus(P,K)
  jump 1b
4:
  take(J,B)
  take(P,K)
  plus(SP,48)
  mov A,R
  leave

// Decode the text for a separator that is empty (D = 0) or has a lone
// surrogate. With a limit, an empty one needs only the first units.
Lstring_split_units:
  jnz(D,Lstring_decode_units)
  ld(E,SP,24)
  imm(D,0xffffffff)
  cmp E,D
  eq Lstring_decode_units
  untag A
  mov B,A
  invoke(Lstring_advance)
  byte(e,A,0)
  jz(E,Lstring_decode_units)
  mov C,A
  minus(C,B)
  // Leave room for the copy of the bytes and for their units.
  ld(A,S,HEAP)
  mov D,A
  plus(D,C)
  mov E,D
  plus(E,C)
  plus(E,C)
  plus(E,16)
  mov F,S
  plus(F,SCRIPT_SIZE)
  cmp E,F
  hi Lstring_decode_units
  imm(E,0)
  put(e,D,0)
  plus(D,1)
  st(D,S,HEAP)
  system(memcpy)
  invoke(Lstring_units)
Lstring_split:
  keep(A,B)
  ld(A,SP,32)
  invoke(Lstring_units)
  // Remember where the decoded strings end.
  ld(E,S,HEAP)
  plus(E,7)
  mask(E,-8)
  st(E,S,HEAP)
  st(E,SP,32)
  take(C,D)
  cmp B,0
  ne Lsplit_parts
  // Every unit becomes a string. The number of parts is known.
  ld(A,SP,24)
  cmp A,D
  ls 1f
  mov A,D
1:
  imm(F,DENSE_MAX)
  cmp A,F
  hs Lsplit_parts
  keep(P,K)
  keep(J,C)
  mov P,C
  mov K,A
  shlq(K,1)
  plus(K,P)
  invoke(Larray_new)
  mov R,A
  untag A
  ld(J,A,ARR_ELEMENTS)
2:
  cmp P,K
  hs 4f
  read16(a,P)
  cmp A,256
  hs 3f
  shlq(A,2)
  addr(B,Lbyte_strings)
  plus(A,B)
  imm(B,StrTag)
  bits(A,B)
  jump 31f
3:
  mov A,P
  imm(B,1)
  invoke(Lstring_value_text)
31:
  st(A,J,0)
  plus(J,8)
  plus(P,2)
  jump 2b
4:
  take(J,C)
  take(P,K)
  jump Lsplit_done
Lsplit_parts:
  keep(A,B)
  keep(C,D)
  imm(C,91)
  invoke(Lunary)
  mov R,A
  take(C,D)
  take(A,B)
  imm(E,0)
1:
  ld(F,SP,24)
  cmp F,0
  eq 5f
  minus(F,1)
  st(F,SP,24)
  mov G,E
  cmp B,0
  ne 2f
  cmp E,D
  hs 5f
  plus(E,1)
  jump 3f
2:
  imm(F,1)
  keep(G,E)
  invoke(Lstring_find)
  take(G,H)
3:
  keep(A,B)
  keep(C,D)
  keep(E,G)
  mov A,G
  shlq(A,1)
  plus(A,C)
  mov B,E
  cmp E,-1
  ne 4f
  mov B,D
4:
  minus(B,G)
  invoke(Lstring_value_text)
  mov B,R
  imm(C,91)
  invoke(Lbinary)
  take(E,G)
  take(C,D)
  take(A,B)
  cmp E,-1
  eq 5f
  plus(E,B)
  jump 1b
5:
Lsplit_done:
  // Release them unless a later string is also linear.
  ld(A,SP,16)
  ld(B,S,HEAP)
  cmp A,B
  ne 6f
  ld(A,SP,0)
  st(A,S,HEAP)
6:
  plus(SP,48)
  mov A,R
  leave

#undef write16
#undef ha
#undef he

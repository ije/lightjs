// Captures outlive the regexp input buffer. Reserve up to three bytes
// per UTF-16 unit, with room for the final scalar encoder bounds check.
Lstring_capture:
  cmp B,(STR_NODE_MIN+2)/3
  hs Lstring_long_text
  cmp B,0
  ne 1f
  addr(A,Lempty)
  imm(B,StrTag)
  bits(A,B)
  ret
1:
  ld(D,S,HEAP)
  ld(C,S,POOL_AT)
  cmp D,C
  lo Lstring_text
  entry
  mov F,A
  mov H,B
  plus(B,H)
  plus(B,H)
  plus(B,4)
  cmp B,32
  hs 1f
  imm(B,32)
1:
  invoke(Lreserve)
  mov R,C
  jump Lstring_encode
// Encode B code units starting at A. Lencode_utf8 joins surrogate pairs.
Lstring_text:
  entry
  mov F,A
  mov H,B
  ld(R,S,HEAP)
Lstring_encode:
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
  mov C,D
  minus(C,R)
  plus(D,1)
  ld(A,S,HEAP)
  cmp R,A
  ne 3f
  st(D,S,HEAP)
  mov A,R
  jump Lreturn_pooled_string
3:
  mov A,R
  jump Lreturn_string

// Finish a JS value from UTF-16 without counting and decoding it again.
Lstring_value_text:
  cmp B,(STR_NODE_MIN+2)/3
  lo Lstring_text
Lstring_long_text:
  entry
  keep(A,B)
  invoke(Lstring_text)
  take(G,H)
  cmp C,STR_NODE_MIN
  lo Lreturn_value
  untag A
  ld(D,S,POOL_MARK)
  cmp A,D
  hs Lreturn_string
  keep(A,G)
  mov B,C
  invoke(Lstring_edges)
  mov D,H
  shlq(D,32)
  bits(D,B)
  jump Lnode_counted

Lstring_result:
  cmp B,1
  hi 2f
  eq 1f
  addr(A,Lempty)
  imm(B,StrTag)
  bits(A,B)
  jump Lstring_return
1:
  read16(c,A)
  cmp C,256
  hs 2f
  mov A,C
  ld(B,SP,0)
  st(B,S,HEAP)
  plus(SP,48)
  jump Lascii_char
2:
  invoke(Lstring_value_text)
  if_rope A,Lstring_return
  ld(B,SP,0)
  mov D,A
  untag D
  cmp D,B
  hs 1f
  // The pool lies below the linear heap. Release the decoded input.
  st(B,S,HEAP)
  plus(SP,48)
  leave
1:
  mov A,D
  mov C,B
1:
  byte(d,A,0)
  put(d,C,0)
  plus(A,1)
  plus(C,1)
  cmp D,0
  ne 1b
  st(C,S,HEAP)
  plus(SP,48)
  mov A,B
  mov B,C
  minus(B,A)
  jump Lbox_result
Lstring_number:
#ifdef __aarch64__
  scvtf d0,A
#else
  cvtsi2sd xmm0,A
#endif
  fpout(A)
Lstring_rewind:
  ld(B,SP,0)
  st(B,S,HEAP)
  plus(SP,48)
  leave
// A string in the linear heap follows the scratch. Keep both.
Lstring_return:
  imm(B,StrTag)
  cmp A,B
  lo Lstring_rewind
  mov C,A
  shlq(C,17)
  shrq(C,17)
  ld(B,SP,0)
  cmp C,B
  lo Lstring_rewind
Lstring_keep:
  plus(SP,48)
  leave

Lstring_char:
  ld(C,SP,16)
  cmp R,STRING_METHOD_at
  ne 1f
  cmp C,0
  negv 2f
  jump 1f
2:
  plus(C,B)
1:
  cmp C,B
  hs 4f
  shlq(C,1)
  plus(A,C)
  cmp R,STRING_METHOD_charAt
  eq 3f
  cmp R,STRING_METHOD_at
  eq 3f
  mov D,A
  read16(a,D)
  cmp R,STRING_METHOD_charCodeAt
  eq Lstring_number
  mov E,A
  shrq(E,10)
  cmp E,54
  ne Lstring_number
  plus(D,2)
  shlq(B,1)
  plus(C,2)
  cmp C,B
  hs Lstring_number
  read16(e,D)
  mov F,E
  shrq(F,10)
  cmp F,55
  ne Lstring_number
  mask(A,1023)
  plus(A,64)
  shlq(A,10)
  mask(E,1023)
  bits(A,E)
  jump Lstring_number
3:
  imm(B,1)
  jump Lstring_result
4:
  imm(A,Tag)
  cmp R,STRING_METHOD_codePointAt
  hs Lstring_return
  imm(A,NaNValue)
  cmp R,STRING_METHOD_charCodeAt
  eq Lstring_return
  addr(A,Lempty)
  imm(B,StrTag)
  bits(A,B)
  jump Lstring_return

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

// A view receiver reads the text of its parent without flattening.
Lstring_slice_view:
  mov E,A
  rope_node E
  ld(T,E,0)
  cmp T,0
  negv 8f
  ne 9f
  invoke(Lstring_data)
  ne 7f
  mov T,A
  mov H,B
  mov F,B
  imm(G,0)
  jump 1f
7:
  // The node keeps its units.
Lstring_grown:
  ld(D,S,HEAP)
  st(D,SP,0)
  cmp R,STRING_METHOD_slice
  lo Lstring_char
  cmp R,STRING_METHOD_repeat
  hi Lstring_search
  jump Lstring_slice
8:
  keep(A,E)
  invoke(Lgrown_units)
  take(D,E)
  jz(A,8f)
  cmp R,STRING_METHOD_slice
  lo 7b
  // The rope has no units that a view could refer to.
  imm(G,3)
  jump Lstring_slice_with
8:
  mov A,D
  invoke(Lflatten)
  ld(T,S,HEAP)
  st(T,SP,0)
  ld(T,E,0)
  jz(T,Lstring_decode_units)
  st(A,SP,32)
  jump Lstring_decode_units
9:
  ld(A,E,8)
  ld(B,E,16)
  mov F,B
  low32 F
  shlq(B,3)
  shrq(B,35)
  cmp A,0
  negv 93f
  mov H,A
  shrq(H,32)
  low32 A
  plus(A,T)
  imm(G,2)
  cmp B,F
  ne 1f
  imm(G,0)
  jump 1f
93:
  view_units T,A
  mov A,T
  jump 7b
1:
  cmp R,STRING_METHOD_slice
  hs Lstring_slice_with
  // Read a character in place. Walk at most 256 units of other text.
  ld(C,SP,16)
  cmp R,STRING_METHOD_at
  ne 4f
  cmp C,0
  negv 3f
4:
  cmp C,B
  hs Lstring_slice_flat
  plus(A,C)
  cmp G,0
  eq 5f
  minus(A,C)
  cmp C,256
  hi Lstring_slice_flat
  mov E,C
  invoke(Lstring_advance)
  cmp E,0
  ne Lstring_slice_flat
5:
  // Decode a character of up to three bytes.
  byte(c,A,0)
  cmp C,240
  hs Lstring_slice_flat
  cmp C,128
  lo 6f
  byte(d,A,1)
  mask(D,63)
  cmp C,224
  hs 7f
  mask(C,31)
  jump 8f
7:
  byte(e,A,2)
  mask(E,63)
  mask(C,15)
  shlq(C,6)
  bits(C,D)
  mov D,E
8:
  shlq(C,6)
  bits(C,D)
6:
  mov A,C
  cmp R,STRING_METHOD_charAt
  eq 2f
  cmp R,STRING_METHOD_at
  ne Lstring_number
2:
  cmp A,256
  hs 2f
  plus(SP,48)
  jump Lascii_char
2:
  st(A,SP,8)
  mov A,SP
  plus(A,8)
  imm(B,1)
  jump Lstring_result
3:
  plus(C,B)
  jump 4b
// Flatten a rope receiver, or slice flat text by its units.
Lstring_slice_flat:
  ld(A,SP,32)
  cmp A,0
  negv 2f
  // Copy by unit when a byte boundary would split a surrogate pair.
  ld(E,SP,24)
  ld(A,A,8)
  shlq(E,1)
  plus(A,E)
  mov B,C
  jump Lstring_result
2:
  if_rope A,1f
  ld(A,SP,8)
  imm(G,3)
  jump Lstring_slice_with
1:
  invoke(Lflatten)
  st(A,SP,32)
  jump Lstring_decode_units

Lstring_slice:
  imm(G,1)
// G is 0 for ASCII bytes at A, 1 or 3 for UTF-16 units at A, or 2 for
// WTF-8 text at A with F bytes. B is the length. Text slices come from
// flat text at T with H bytes.
Lstring_slice_with:
  ld(C,SP,16)
  invoke(Lstring_clamp)
  mov D,C
  ld(C,SP,24)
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
  minus(C,D)
  cmp G,0
  eq 4f
  cmp G,2
  eq 6f
  hi 3f
  // A long slice of flat text can become a view as well.
  cmp C,(STR_NODE_MIN+2)/3
  lo 3f
  mov E,C
  shlq(E,2)
  cmp E,B
  lo 3f
  st(A,SP,8)
  ld(A,SP,32)
  if_rope A,5f
  keep(B,C)
  keep(D,D)
  untag A
  system(strlen)
  mov F,A
  mov H,A
  take(D,E)
  take(B,C)
  ld(A,SP,32)
  untag A
  mov T,A
  cmp B,F
  eq 4f
  jump 6f
5:
  // Resolve nested slices against the original node. Keep the root
  // and the absolute starting unit until both byte boundaries are known.
  rope_node A
  ld32(f,A,16)
  ld(G,A,0)
  jz(G,5f)
  ld(E,A,8)
  mov A,E
  low32 A
  shlq(E,1)
  shrq(E,33)
  plus(E,D)
  jump 51f
5:
  mov G,A
  imm(A,0)
  mov E,D
51:
  st(G,SP,32)
  st(E,SP,24)
  ld32(h,G,16)
  ld(T,G,24)
  plus(A,T)
  jump 6f
3:
  shlq(D,1)
  plus(A,D)
  mov B,C
  jump Lstring_result
6:
  // Find the bytes when the walk is not much longer than the result.
  mov G,C
  plus(G,256)
  mov E,B
  minus(E,D)
  cmp D,G
  ls 1f
  cmp E,G
  hi Lstring_slice_flat
1:
  plus(F,A)
  mov G,E
  minus(G,C)
  keep(F,G)
  cmp E,D
  lo 1f
  mov E,D
  invoke(Lstring_advance)
  jump 2f
1:
  mov A,F
  invoke(Lstring_retreat)
2:
  mov D,A
  take(F,G)
  cmp E,0
  ne Lstring_slice_flat
  cmp G,C
  hi 1f
  mov E,G
  mov A,F
  invoke(Lstring_retreat)
  jump 2f
1:
  mov E,C
  mov A,D
  invoke(Lstring_advance)
2:
  cmp E,0
  ne Lstring_slice_flat
  shlq(C,32)
  mov F,C
  mov C,A
  minus(C,D)
  minus(D,T)
  jump Lstring_cut
4:
  plus(D,A)
  minus(D,T)
  mov F,C
  shlq(F,32)
// Slice C bytes at offset D of flat text T with H bytes. F holds the
// UTF-16 count above bit 32. A long result that keeps at least a quarter
// of the text refers to it. The linear heap is scratch and is copied.
Lstring_cut:
  // Drop the decoded input first. The result can stay in the linear heap.
  ld(E,SP,0)
  st(E,S,HEAP)
  cmp C,STR_NODE_MIN
  lo 4f
  mov E,C
  shlq(E,2)
  cmp E,H
  lo 4f
  ld(E,S,POOL_START)
  imm(G,POOL_SPACE)
  plus(E,G)
  cmp T,E
  lo 1f
  mov E,T
  minus(E,S)
  cmp E,SCRIPT_SIZE
  lo 4f
1:
  // Note a low surrogate at the start and a high one at the end.
  mov A,T
  plus(A,D)
  byte(e,A,0)
  cmp E,237
  ne 2f
  byte(e,A,1)
  cmp E,0xb0
  lo 2f
  imm(E,2)
  shlq(E,61)
  bits(F,E)
2:
  plus(A,C)
  byte(e,A,-3)
  cmp E,237
  ne 2f
  byte(e,A,-2)
  minus(E,0xa0)
  cmp E,15
  hi 2f
  imm(E,1)
  shlq(E,61)
  bits(F,E)
2:
  ld(E,SP,32)
  cmp E,0
  negv 3f
  mov T,E
  ld(H,SP,24)
  imm(E,0x80000000)
  bits(H,E)
3:
  bits(F,C)
  imm(C,32)
  invoke(Lallocate_cell)
  st(T,C,0)
  shlq(H,32)
  bits(H,D)
  st(H,C,8)
  st(F,C,16)
  imm(E,0)
  st(E,C,24)
  mov A,C
  imm(B,StrTag)
  bits(A,B)
#ifdef __aarch64__
  orr A,A,0x800000000000
#else
  bts A,47
#endif
  jump Lstring_keep
4:
  plus(D,T)
  cmp C,STR_NODE_MIN
  lo 5f
  // An ASCII slice too small to retain its parent can keep the bytes
  // in the same cell as its lengths.
  mov A,F
  shrq(A,32)
  cmp A,C
  ne 6f
  plus(C,33)
  imm(A,POOL_LIMIT)
  cmp C,A
  ls 1f
  minus(C,33)
  jump 6f
1:
  invoke(Lcopy_ascii)
  jump Lstring_keep
5:
  cmp C,1
  hi 6f
  eq 7f
  addr(A,Lempty)
  jump 4f
7:
  byte(a,D,0)
  plus(SP,48)
  jump Lascii_char
6:
  keep(D,C)
  mov B,C
  plus(B,1)
  cmp B,32
  hs 1f
  imm(B,32)
1:
  invoke(Lreserve)
  take(B,D)
  mov A,C
  plus(C,D)
  imm(E,0)
  put(e,C,0)
  mov C,D
  keep(A,C)
  system(memcpy)
  take(A,B)
  cmp B,STR_NODE_MIN
  lo 4f
  imm(B,0)
  invoke(Lstring_node)
  jump Lstring_keep
4:
  imm(B,StrTag)
  bits(A,B)
  jump Lstring_keep

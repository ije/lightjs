Lstring_needle:
  imm(C,Template)
  invoke(Lunary)
  st(A,SP,0)
  ld(A,SP,8)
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
  st(A,SP,8)
Lstring_decode:
  ld(A,S,HEAP)
  keep(A,A)
  cmp R,STRING_METHOD_indexOf
  lo Lstring_decode_units
  cmp R,STRING_METHOD_includes
  hi Lstring_decode_units
  ld(A,SP,32)
  invoke(Lsearch_units)
  jnz(A,Lstring_grown)
  st(B,SP,32)
  // The text of a flattened rope stays.
  ld(C,S,HEAP)
  st(C,SP,0)
  cmp R,STRING_METHOD_indexOf
  eq Lstring_bytes_find
  cmp R,STRING_METHOD_lastIndexOf
  eq Lstring_bytes_find
  cmp R,STRING_METHOD_includes
  eq Lstring_bytes_find
  cmp R,STRING_METHOD_startsWith
  ne Lstring_decode_units
  // Compare bytes at the position unless a surrogate may be split.
  ld(A,SP,32)
  untag A
  ld(C,SP,24)
  mov D,C
  shrq(D,63)
  jz(D,1f)
  imm(C,0)
1:
  invoke(Lstring_seek)
  cmp H,C
  ne Lstring_decode_units
  ld(B,SP,16)
  untag B
1:
  byte(c,B,0)
  cmp C,0
  eq 2f
  cmp C,237
  eq Lstring_decode_units
  byte(d,A,0)
  plus(A,1)
  plus(B,1)
  cmp C,D
  eq 1b
  literal Tag+2
  jump Lstring_return
2:
  literal Tag+3
  jump Lstring_return
Lstring_decode_units:
  ld(A,SP,32)
  if_rope A,Lstring_slice_view
  // The text of a flattened rope stays.
  ld(C,S,HEAP)
  st(C,SP,0)
  cmp R,STRING_METHOD_slice
  lo 5f
  cmp R,STRING_METHOD_repeat
  hs 1f
  // Slice ASCII text by bytes.
  imm(D,-2)
  invoke(Lstring_ascii)
  cmp A,0
  eq 6f
  mov B,A
  mov H,A
  ld(A,SP,32)
  untag A
  mov T,A
  imm(G,0)
  jump Lstring_slice_with
6:
  ld(A,SP,32)
5:
  cmp R,STRING_METHOD_repeat
  hs 1f
  ld(B,S,UNITS_SOURCE)
  cmp A,B
  ne 3f
  ld(A,S,UNITS_DATA)
  ld(B,S,UNITS_COUNT)
  jump 4f
3:
  cmp R,STRING_METHOD_slice
  hs 1f
  ld(D,SP,16)
  cmp D,0
  negv 2f
  invoke(Lstring_ascii)
  cmp A,0
  eq 2f
  cmp R,STRING_METHOD_charAt
  eq 3f
  cmp R,STRING_METHOD_at
  ne Lstring_number
3:
  plus(SP,48)
  jump Lascii_char
2:
  ld(A,SP,32)
1:
  cmp R,STRING_METHOD_repeat
  hs 3f
  invoke(Lstring_view)
  cmp A,0
  ne 4f
  ld(A,SP,32)
3:
  cmp R,STRING_METHOD_isWellFormed
  lo 3f
  // toWellFormed edits its copy in place.
  invoke(Lstring_units)
  jump 4f
3:
  invoke(Lstring_shared)
  // Keep one large decoded string for repeated indexing and slicing.
  cmp R,STRING_METHOD_repeat
  hs 4f
  // Do not displace the indexed string with one-off character reads.
  cmp B,32
  lo 4f
  cmp B,0x80000
  hs 3f
  ld(C,SP,32)
  st(C,S,LENGTH_SOURCE)
  st(B,S,LENGTH_UNITS)
  jump 4f
3:
  ld(C,SP,32)
  st(C,S,UNITS_SOURCE)
  disable_byte_append C,E
  st(A,S,UNITS_DATA)
  st(B,S,UNITS_COUNT)
  ld(C,S,HEAP)
  st(C,SP,0)
4:
  cmp R,STRING_METHOD_slice
  lo Lstring_char
  cmp R,STRING_METHOD_repeat
  lo Lstring_slice
  cmp R,STRING_METHOD_isWellFormed
  lo Lstring_search
  cmp R,STRING_METHOD_padStart
  lo Lstring_well
  cmp R,STRING_METHOD_split
  eq Lstring_split
  jump Lstring_pad

Lstring_value:
  imm(B,BoxTag)
  cmp A,B
  lo 1f
  imm(B,FnTag)
  cmp A,B
  hs Lthrow_string_receiver
  untag A
  ld(A,A,BOX_VALUE)
1:
  imm(B,StrTag)
  cmp A,B
  lo Lthrow_string_receiver
  imm(B,ArrTag)
  cmp A,B
  lo 2f
  mov B,S
  plus(B,STRING_PROTO)
  imm(C,ObjTag)
  bits(B,C)
  cmp A,B
  ne Lthrow_string_receiver
  addr(A,Lempty)
  jump Lreturn_string
2:
  leave

// Saturate outside possible string lengths. lastIndexOf treats NaN as +Infinity.
Lstring_locale_compare:
  keep(D,F)
  keep(A,R)
  mov A,E
  imm(C,Template)
  invoke(Lunary)
  take(B,R)
  take(D,F)
#ifndef LJS_NO_INTL
  keep(B,A)
  cmp F,0
  eq 1f
  minus(D,16)
  minus(F,1)
1:
  imm(C,IntlCollator)
  invoke(Lintl_reuse)
  mov R,A
  untag R
  take(A,B)
#else
  mov C,A
  mov A,B
  mov B,C
#endif
  jump Lintl_compare

Lstring_integer:
  entry
  invoke(Lto_number)
  mov B,A
  shlq(B,1)
  imm(C,0xffe0000000000000)
  cmp B,C
  lo 1f
  hi 4f
  cmp R,STRING_METHOD_repeat
  eq Lthrow_count_value
  jump 1f
4:
  imm(A,0)
  cmp R,STRING_METHOD_lastIndexOf
  ne 3f
  imm(A,0x7fffffff)
  leave
1:
  imm(C,0x83c0000000000000)
  cmp B,C
  lo 2f
  shrq(A,63)
  imm(B,0x7fffffff)
  cmp A,0
  eq 4f
  imm(A,0)
  minus(A,B)
  leave
4:
  mov A,B
  leave
2:
#ifdef __aarch64__
  fmov d0,A
  fcvtzs A,d0
#else
  movq xmm0,A
  cvttsd2si A,xmm0
#endif
3:
  leave

// Use decoded views after coercions, when no call can replace them.
Lstring_view:
  ld(D,S,VIEW_SOURCE)
  cmp A,D
  ne 3f
  ld(B,S,VIEW_UNITS)
  ld(A,S,LENGTH_DATA)
  ret
3:
  // The rows describe consecutive slices of the shared decode buffer.
  // An empty key ends the list. Collection clears all the keys.
  imm(G,SHORT_VIEWS)
  plus(G,S)
  mov H,G
  plus(H,512)
2:
  ld(D,G,0)
  cmp D,A
  eq 6f
  jz(D,2f)
  plus(G,64)
  cmp G,H
  lo 2b
2:
  mov B,A
  untag B
  mov D,S
  plus(D,0x2000)
  plus(D,UNIT_VIEWS-0x2000)
  mov C,D
  plus(C,256)
4:
  ld(E,D,0)
  cmp E,B
  eq 5f
  plus(D,32)
  cmp D,C
  lo 4b
  ld(D,S,LENGTH_SOURCE)
  cmp A,D
  ne 7f
  ld(F,S,LENGTH_UNITS)
  cmp F,0x80000
  hs 1f
  shlq(F,1)
  plus(F,2)
  jump 8f
7:
  // Without a length query, bound the work on one-off reads.
  imm(F,256)
8:
  ld(D,S,MEMBER_TABLE)
  jz(D,1f)
  minus(D,0x200000)
  cmp G,H
  eq 8f
  minus(H,512)
  cmp G,H
  eq 7f
  // Start at the previous row's end, with room for the last surrogate pair.
  ld(H,G,24-64)
  mov C,H
  plus(C,F)
  plus(D,0x100000)
  cmp C,D
  ls 4f
  minus(D,0x100000)
8:
  // Rewind only when the rows or the buffer are full.
  imm(G,SHORT_VIEWS)
  plus(G,S)
  mov E,G
  imm(C,0)
  imm(H,8)
8:
  st(C,E,0)
  plus(E,64)
  minus(H,1)
  jnz(H,8b)
7:
  mov H,D
  mov C,D
  plus(C,F)
4:
  // Only immutable literals and pooled text survive another read.
  ld(E,S,APPEND_OPEN)
  cmp A,E
  eq 7f
  mov E,S
  plus(E,STRINGS)
  cmp B,E
  lo 7f
  ld(E,S,POOL_FRESH)
  cmp B,E
  lo 8f
7:
  ld(E,S,LENGTH_SOURCE)
  cmp A,E
  ne 1f
  imm(G,0)
8:
  entry
  keep(A,G)
  imm(E,0)
  st(E,S,VIEW_SOURCE)
  mov D,H
  invoke(Lstring_decode_bytes)
  take(D,G)
  jz(A,9f)
  st(A,S,LENGTH_DATA)
  st(B,S,VIEW_UNITS)
  st(D,S,VIEW_SOURCE)
  jnz(G,7f)
  disable_byte_append D,E
  leave
7:
  st(D,G,0)
  st(B,G,8)
  st(A,G,16)
  mov F,B
  shlq(F,1)
  plus(F,A)
  st(F,G,24)
  st(D,S,LENGTH_SOURCE)
  st(B,S,LENGTH_UNITS)
9:
  leave
6:
  st(A,S,LENGTH_SOURCE)
  ld(B,G,8)
  st(B,S,LENGTH_UNITS)
  st(A,S,VIEW_SOURCE)
  ld(A,G,16)
  jump 9f
5:
  st(A,S,VIEW_SOURCE)
  ld(A,D,8)
  ld(B,D,16)
  ld(C,D,24)
9:
  st(A,S,LENGTH_DATA)
  st(B,S,VIEW_UNITS)
  ret
1:
  imm(A,0)
  ret

// Like Lstring_units, but a long string is decoded once into the pool. The
// caller must not modify the units or treat them as the end of the heap.
Lstring_shared:
  entry
  untag A
  invoke(Lshared_units)
  jnz(A,3f)
  keep(T,T)
  mov A,T
  invoke(Lstring_units)
  cmp B,256
  lo 2f
  invoke(Lpool_string)
  ld(D,S,POOL_MARK)
  cmp A,D
  hs 2f
  ld(F,SP,0)
  invoke(Lshare_units)
2:
  plus(SP,16)
3:
  leave

// Add pooled units to the decoded strings.
// In: A = units, B = their count, C = end of the text, F = raw flat text
// Clobbers: D, E
Lshare_units:
  // An open append buffer can change length without changing address.
  ld(E,S,APPEND_OPEN)
  untag E
  cmp E,F
  eq 1f
  ld(D,S,UNIT_NEXT)
  keep(G,H)
  // Do not replace a text that is much longer, except if several follow each
  // other. A collection clears the list.
  imm(H,4)
2:
  mov E,S
  plus(E,0x2000)
  plus(E,UNIT_VIEWS-0x2000)
  plus(E,D)
  plus(D,32)
  mask(D,255)
  minus(H,1)
  jz(H,3f)
  ld(G,E,0)
  jz(G,3f)
  ld(G,E,16)
  shrq(G,4)
  cmp G,B
  hi 2b
3:
  take(G,H)
  st(F,E,0)
  st(A,E,8)
  st(B,E,16)
  st(C,E,24)
  st(D,S,UNIT_NEXT)
1:
  ret

// Set OUT to the UTF-16 units that start in the 16 bytes of WTF-8 text
// in the first vector register. unit_masks sets up two others.
.macro unit_masks
#ifdef __aarch64__
  movi v2.16b,0xbf
  movi v3.16b,0xf0
#else
  pcmpeqb xmm2,xmm2
  movdqa xmm3,xmm2
  movdqa xmm1,xmm2
  psrlw xmm2,15
  psllw xmm2,6
  packuswb xmm2,xmm2
  pxor xmm2,xmm1
  psrlw xmm3,12
  packuswb xmm3,xmm3
  pxor xmm3,xmm1
#endif
.endm
.macro count_units out
#ifdef __aarch64__
  // Each match is -1.
  cmgt v1.16b,v0.16b,v2.16b
  cmhs v0.16b,v0.16b,v3.16b
  add v0.16b,v0.16b,v1.16b
  neg v0.16b,v0.16b
  addv b0,v0.16b
  fmov \out,d0
#else
  movdqa xmm1,xmm0
  pcmpgtb xmm1,xmm2
  movdqa xmm4,xmm0
  pmaxub xmm4,xmm3
  pcmpeqb xmm4,xmm0
  paddb xmm1,xmm4
  pxor xmm4,xmm4
  psubb xmm4,xmm1
  pxor xmm1,xmm1
  psadbw xmm4,xmm1
  pshufd xmm1,xmm4,0x4e
  paddd xmm1,xmm4
  movq \out,xmm1
#endif
.endm

// Find text in the decoded strings. The end of a decoded string, such as
// the rest of the input in a lexer, shares its units.
// In: A = raw flat text
// Out: A = units or 0, B = their count, C = end of the text, T = input
// Clobbers: D-H. Preserves: P, K, J, S, R
Lshared_units:
  mov T,A
  mov B,S
  plus(B,0x2000)
  plus(B,UNIT_VIEWS-0x2000)
  imm(D,8)
1:
  ld(E,B,0)
  ld(C,B,24)
  cmp T,E
  lo 2f
  cmp T,C
  ls 3f
2:
  plus(B,32)
  minus(D,1)
  cmp D,0
  ne 1b
4:
  imm(A,0)
  ret
3:
  ld(A,B,8)
  ld(D,B,16)
  mov H,T
  minus(H,E)
  mov F,C
  minus(F,E)
  cmp F,D
  eq 6f
  cmp H,0
  eq 6f
  // Count the units before the text from the last position used in it.
  weak_row B,E,G,STRING_CURSOR_BITS,STRING_CURSOR_OFFSET
  imm(H,0)
  ld(F,B,0)
  mov G,E
  cmp F,E
  ne 5f
  ld(F,B,24)
  ld(H,S,REGEXP_EPOCH)
  cmp F,H
  imm(H,0)
  ne 5f
  ld(F,B,16)
  cmp F,T
  hi 5f
  ld(H,B,8)
  mov G,F
5:
  // A walk longer than the rest of the text does not pay off.
  mov F,T
  minus(F,G)
  plus(F,T)
  cmp F,C
  hi 4b
  // Count the first bytes, and those of surrogate pairs twice.
  unit_masks
50:
  mov F,T
  minus(F,G)
  cmp F,16
  lo 51f
#ifdef __aarch64__
  ldr q0,[G],16
#else
  movdqu xmm0,[G]
  add G,16
#endif
  count_units F
  plus(H,F)
  jump 50b
51:
  cmp G,T
  hs 52f
  byte(f,G,0)
  plus(G,1)
  cmp F,128
  lo 53f
  cmp F,192
  lo 51b
  cmp F,240
  lo 53f
  plus(H,1)
53:
  plus(H,1)
  jump 51b
52:
  entry
  keep(A,T)
  mov A,T
  mov T,B
  invoke(Lstring_cursor)
  take(A,T)
#ifdef __aarch64__
  take(R,x30)
#else
  pop R
#endif
6:
  mov B,D
  minus(B,H)
  shlq(H,1)
  plus(A,H)
  ret

#ifdef __aarch64__
  .p2align 4
// Each seven-byte block includes the byte before it. Skip leads and
// pair each trailing byte with its lead, even across a block boundary.
Lstring_mix:
  .set LmixMask,0
  .rept 256
    .set LmixN,1
    .set LmixOut,0
    .rept 7
      .if ((LmixMask >> LmixN) & 1) == 0
        .if (LmixMask >> (LmixN-1)) & 1
          .byte LmixN,LmixN-1
        .else
          .byte LmixN,255
        .endif
        .set LmixOut,LmixOut+1
      .endif
      .set LmixN,LmixN+1
    .endr
    .rept (7-LmixOut)
      .byte 255,255
    .endr
    .byte 255,LmixOut
    .set LmixMask,LmixMask+1
  .endr
Lstring_lead_bits:
  .quad 0x2040810204081
Lstring_mixed:
1:
  sub E,B,1
  and E,E,4095
  cmp E,4080
  hi 2f
  add E,D,32
  cmp E,C
  hi 2f
  // Stay in the page. Subtracting one rejects NUL and leads >= 0xe0.
  ldur q0,[B,-1]
  movi v31.16b,1
  sub v1.16b,v0.16b,v31.16b
  umaxv b1,v1.16b
  ldur A,[B,-1]
  umov we,v1.b[0]
  cmp E,223
  hs 2f
  // Pack the two lead masks in parallel, one bit per source byte.
  ldur E,[B,6]
  and A,A,A,lsl 1
  and E,E,E,lsl 1
  and A,A,0x8080808080808080
  and E,E,0x8080808080808080
  ldr F,Lstring_lead_bits
  mul A,A,F
  mul E,E,F
  lsr A,A,56
  lsr E,E,56
  orr F,A,E
  cbz F,2f
  // Alternating lead bits in both masks identify seven complete pairs.
  cmp A,0xaa
  eq 4f
5:
  adr F,Lstring_mix
  add A,F,A,lsl 4
  add E,F,E,lsl 4
  ldr q1,[A]
  ldr q30,[E]
  ldrb wa,[A,15]
  ldrb we,[E,15]
  tbl v1.16b,{v0.16b},v1.16b
  ext v0.16b,v0.16b,v0.16b,7
  tbl v0.16b,{v0.16b},v30.16b
  // Each lane has an ASCII or trailing byte below an optional lead.
  movi v31.8h,127
  and v30.16b,v1.16b,v31.16b
  and v31.16b,v0.16b,v31.16b
  bic v1.8h,0xe0,lsl 8
  bic v0.8h,0xe0,lsl 8
  bic v1.8h,0xff
  bic v0.8h,0xff
  usra v30.8h,v1.8h,2
  usra v31.8h,v0.8h,2
  str q30,[D]
  add D,D,A,lsl 1
  str q31,[D]
  add D,D,E,lsl 1
  add B,B,14
  b 1b
4:
  cmp E,0x55
  ne 5b
  ext v0.16b,v0.16b,v0.16b,1
  ushr v1.8h,v0.8h,8
  bic v1.8h,0xc0
  shl v0.8h,v0.8h,11
  usra v1.8h,v0.8h,5
  str q1,[D]
  add D,D,14
  add B,B,14
  // Decode full blocks of two-byte sequences. After removing each
  // prefix the lead must fit five bits and the tail must fit six.
3:
  and E,B,4095
  cmp E,4064
  hi 1b
  add E,D,32
  cmp E,C
  hi 1b
  ld2 {v0.16b,v1.16b},[B]
  movi v31.16b,192
  eor v0.16b,v0.16b,v31.16b
  movi v31.16b,128
  eor v1.16b,v1.16b,v31.16b
  ushr v30.16b,v1.16b,1
  orr v30.16b,v30.16b,v0.16b
  umaxv b30,v30.16b
  umov we,v30.b[0]
  cmp E,32
  hs 1b
  ushll v30.8h,v0.8b,6
  ushll2 v0.8h,v0.16b,6
  uaddw v30.8h,v30.8h,v1.8b
  uaddw2 v0.8h,v0.8h,v1.16b
  stp q30,q0,[D],32
  add B,B,32
  b 3b
2:
  // Leave a split pair for the scalar decoder.
  ldurb we,[B,-1]
  cmp E,192
  cset E,HS
  sub B,B,E
  b Lstring_decode_next
#endif

// Decode into a short-lived UTF-16 buffer after argument coercions.
Lstring_units:
  untag A
  mov B,A
  ld(D,S,HEAP)
  mov H,D
  mov C,S
  plus(C,SCRIPT_SIZE)
Lstring_decode_bytes:
  minus(C,4)
1:
#ifdef __aarch64__
Lstring_decode_next:
  // Skip the vector probe when this byte already needs decoding.
  ldrb wa,[B]
  tbnz A,7,9f
  // Stay on the source page. NUL and non-ASCII bytes are nonpositive.
  and E,B,4095
  cmp E,4080
  hi 7f
  add E,D,32
  cmp E,C
  hi 7f
  ldr q0,[B]
  cmle v1.16b,v0.16b,0
  shrn v1.8b,v1.8h,4
  fmov E,d1
  ushll v1.8h,v0.8b,0
  ushll2 v0.8h,v0.16b,0
  stp q1,q0,[D]
  cbnz E,8f
  add D,D,32
  add B,B,16
  b 1b
8:
  // Four mask bits per byte. Commit only the ASCII prefix.
  rbit E,E
  clz E,E
  lsr E,E,2
  add D,D,E,lsl 1
  add B,B,E
7:
#else
  mov eax,esi
  and eax,4095
  cmp eax,4080
  ja 7f
  lea A,[D+32]
  cmp A,C
  ja 7f
  movdqu xmm0,[B]
  pxor xmm2,xmm2
  movdqa xmm1,xmm0
  pcmpgtb xmm1,xmm2
  pmovmskb eax,xmm1
  movdqa xmm1,xmm0
  punpcklbw xmm0,xmm2
  punpckhbw xmm1,xmm2
  movdqu [D],xmm0
  movdqu [D+16],xmm1
  xor eax,65535
  jnz 8f
  add D,32
  add B,16
  jmp 1b
8:
  bsf eax,eax
  lea D,[D+A*2]
  add B,A
7:
#endif
  byte(a,B,0)
9:
  cmp A,0
  eq 6f
  cmp D,C
  ls 7f
  ld(A,S,HEAP)
  cmp H,A
  eq Lthrow_limit
  imm(A,0)
  ret
7:
  plus(B,1)
  cmp A,128
  lo 5f
  cmp A,224
  hs 4f
  byte(e,B,0)
  jz(E,Lthrow_string_argument)
  plus(B,1)
  mask(A,31)
  mask(E,63)
  shlq(A,6)
  bits(A,E)
#ifdef __aarch64__
  strh wa,[D],2
  b Lstring_mixed
#else
  jump 5f
#endif
4:
  imm(F,2)
  imm(E,15)
  cmp A,240
  lo 2f
  plus(F,1)
  imm(E,7)
2:
  mask(A,E)
3:
  byte(e,B,0)
  cmp E,0
  eq Lthrow_string_argument
  plus(B,1)
  mask(E,63)
  shlq(A,6)
  bits(A,E)
  minus(F,1)
  cmp F,0
  ne 3b
  imm(E,65536)
  cmp A,E
  lo 5f
  minus(A,E)
  mov E,A
  shrq(E,10)
  imm(F,0xd800)
  bits(E,F)
  write16(e,D)
  plus(D,2)
  mask(A,1023)
  imm(E,0xdc00)
  bits(A,E)
5:
  write16(a,D)
  plus(D,2)
  jump 1b
6:
  ld(A,S,HEAP)
  cmp H,A
  ne 1f
  st(D,S,HEAP)
1:
  mov C,B
  mov A,H
  mov B,D
  minus(B,H)
  shrq(B,1)
  ret

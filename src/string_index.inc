// UTF-8 encoding and indexed string reads.

// Merge adjacent escaped surrogates and keep isolated code units lossless.
Lencode_utf8:
  mov E,A
  shrq(E,10)
  cmp E,55
  ne 6f
  mov E,D
  minus(E,R)
  cmp E,3
  lo 6f
  byte(e,D,-3)
  cmp E,237
  ne 6f
  byte(e,D,-2)
  minus(E,160)
  cmp E,15
  hi 6f
  byte(g,D,-1)
  minus(G,128)
  cmp G,63
  hi 6f
  minus(D,3)
  shlq(E,6)
  bits(E,G)
  plus(E,64)
  shlq(E,10)
  mask(A,1023)
  bits(A,E)
6:
  mov E,D
  plus(E,4)
  cmp E,C
  hi Lthrow_limit
  cmp A,0
  eq 2f
  cmp A,128
  lo 5f
  cmp A,2048
  lo 2f
  mov E,A
  shrq(E,16)
  cmp E,0
  eq 1f
  mov E,A
  shrq(E,18)
  bits(E,240)
  put(e,D,0)
  plus(D,1)
  mov E,A
  shrq(E,12)
  mask(E,63)
  bits(E,128)
  jump 3f
1:
  mov E,A
  shrq(E,12)
  bits(E,224)
3:
  put(e,D,0)
  plus(D,1)
  mov E,A
  shrq(E,6)
  mask(E,63)
  bits(E,128)
  jump 4f
2:
  mov E,A
  shrq(E,6)
  bits(E,192)
4:
  put(e,D,0)
  plus(D,1)
  mask(A,63)
  bits(A,128)
5:
  put(a,D,0)
  plus(D,1)
  ret

Ltemplate_value:
  imm(B,2)
  invoke(Lto_primitive)
  invoke(Lis_symbol)
  eq Lthrow_symbol_string
  jump Lbox_text

Lfrom_char_failed:
  take(B,C)
  ld(D,S,HEAP)
  cmp C,D
  ne Lraise
  st(B,S,HEAP)
  jump Lraise

Lfrom_char:
#ifdef __ARM_FEATURE_JCVT
  cmp A,1
  ne 1f
  ldr E,[B]
  cmp E,JS_TAG
  hs 1f
  fmov d0,E
  cmp R,FromChar
  ne 2f
  fjcvtzs we,d0
  uxth E,we
  b 3f
2:
  fjcvtzs we,d0
  ne 1f
3:
  cmp E,256
  hs 1f
  add F,B,16
  mov A,E
  b Lascii_char
1:
#elif defined(__x86_64__)
  cmp A,1
  jne 1f
  movq xmm0,[B]
  cvttsd2si E,xmm0
  cmp E,256
  jae 1f
  cvtsi2sd xmm1,E
  ucomisd xmm0,xmm1
  jne 1f
  lea F,[B+16]
  mov A,E
  jmp Lascii_char
1:
#endif
  keep(R,A)
  ld(R,S,HEAP)
  mov D,R
  mov C,A
  shlq(C,2)
  plus(C,D)
  plus(C,1)
  mov E,S
  plus(E,SCRIPT_SIZE)
  cmp C,E
  hi Lthrow_limit
  st(C,S,HEAP)
  shlq(A,4)
  plus(A,B)
  mov F,A
  keep(F,B)
  keep(R,C)
  addr(A,Lfrom_char_failed)
  protect
  ld(B,SP,72)
1:
  cmp F,B
  eq 2f
  minus(F,16)
  ld(A,F,0)
  keep(F,B)
  keep(C,D)
  invoke(Lto_number)
  ld(E,SP,112)
  cmp E,FromChar
  ne 3f
  invoke(Lto_int32)
  mask(A,65535)
  jump 4f
3:
  mov B,A
  invoke(Larray_index)
  imm(E,0x110000)
  cmp D,E
  hs Lthrow_code_point
  mov A,D
4:
  take(C,D)
  take(F,B)
  invoke(Lencode_utf8)
  jump 1b
2:
  imm(A,0)
  put(a,D,0)
  plus(D,1)
  ld(A,S,HEAP)
  cmp A,C
  eq 3f
  // A conversion left something above the buffer. Copy the text behind it.
  mov C,D
  minus(C,R)
  mov D,A
  plus(D,C)
  mov E,S
  plus(E,SCRIPT_SIZE)
  cmp D,E
  hi Lthrow_limit
  mov B,R
  mov R,A
  keep(D,D)
  system(memcpy)
  take(D,E)
3:
  st(D,S,HEAP)
  take(B,E)
  st(B,S,HANDLER)
  plus(SP,48)
  take(F,B)
  plus(SP,16)
  mov A,R
  jump Lreturn_pooled_result

// Cache only immutable literals and concatenations. A byte index is a
// UTF-16 index up to the first non-ASCII character.
Lstring_ascii:
  mov B,A
  untag B
  ld(C,S,ASCII_BASE)
  cmp C,B
  ne 3f
  ld(C,S,ASCII_COUNT)
  cmp D,C
  hs 4f
1:
  plus(B,D)
  byte(a,B,0)
  ret
3:
  mov C,B
  minus(C,S)
  cmp C,STRINGS
  lo 9f
  ld(E,S,HEAP_START)
  cmp B,E
  lo 2f
  cmp C,SCRIPT_SIZE
  lo 9f
  ld(E,S,CONCAT_TOP)
  cmp B,E
  hs 9f
2:
  st(B,S,ASCII_BASE)
  imm(C,0)
4:
  mov E,B
  plus(E,C)
  mov F,D
  cmp D,-2
  eq 5f
  plus(F,32)
5:
  byte(a,E,0)
  cmp A,0
  eq 6f
  cmp A,128
  hs 6f
  plus(C,1)
  plus(E,1)
  cmp C,F
  lo 5b
6:
  st(C,S,ASCII_COUNT)
  cmp D,C
  lo 1b
  cmp D,-2
  ne 9f
  cmp A,0
  ne 9f
  mov A,C
  ret
9:
  imm(A,0)
  ret

// String indices count UTF-16 units. A four-byte sequence yields two units.
Lstring_index:
  mov R,B
  mov B,A
  invoke(Larray_index)
  cmp D,-1
  eq Lstring_proto
  mov A,R
  cmp D,-2
  eq Lget_length
  // Out-of-range keys still participate in prototype lookup.
  keep(R,B)
  rope_test R,C
  ne Lstring_index_flat
  mov B,R
  rope_node B
  ld(E,B,16)
  mov F,E
  low32 F
  shlq(E,3)
  shrq(E,35)
  cmp D,E
  hs Lstring_missing
  ld(C,B,0)
  cmp C,0
  negv 8f
  eq 1f
  // A view can read the parent's bytes or decoded units.
  ld(A,B,8)
  cmp A,0
  negv 7f
  cmp E,F
  ne 8f
  low32 A
  plus(C,A)
  jump 2f
7:
  view_units C,A
  mov A,C
  jump 91f
1:
  cmp E,F
  ne 9f
  ld(C,B,24)
2:
  plus(C,D)
  byte(a,C,0)
  jump 6f
9:
  ld(A,B,8)
  jnz(A,91f)
  keep(D,R)
  mov A,R
  invoke(Lstring_data)
  take(D,R)
91:
  shlq(D,1)
  plus(A,D)
  read16(a,A)
  jump 6f
8:
  mov A,R
  keep(D,B)
  invoke(Lgrown_units)
  take(D,B)
  jnz(A,91b)
  mov A,R
  invoke(Lflatten)
  // Only a rope joining split surrogates retains its children.
  ld(E,B,16)
  mov F,E
  low32 F
  shlq(E,3)
  shrq(E,35)
  ld(C,B,0)
  jz(C,1b)
  mov R,A
Lstring_index_flat:
  ld(A,S,UNITS_SOURCE)
  cmp A,R
  ne 2f
  ld(A,S,UNITS_COUNT)
  ld(B,S,UNITS_DATA)
  jump 3f
2:
  ld(A,S,VIEW_SOURCE)
  cmp A,R
  ne 2f
  ld(A,S,VIEW_UNITS)
  ld(B,S,LENGTH_DATA)
3:
  cmp D,A
  hs Lstring_missing
#ifdef __aarch64__
  ldrh wa,[B,D,lsl 1]
#else
  movzx A,word ptr [B+D*2]
#endif
  jump 6f
2:
  mov A,R
  invoke(Lstring_ascii)
  cmp A,0
  eq 2f
  jump 6f
2:
  mov A,R
  cmp D,32
  lo 7f
  keep(D,R)
  invoke(Lstring_view)
  jnz(A,3f)
  ld(A,SP,8)
  invoke(Lstring_shared)
  release_units A,C
3:
  take(D,R)
  cmp D,B
  hs Lstring_missing
  shlq(D,1)
  plus(A,D)
#ifdef __aarch64__
  ldrh wa,[A]
#else
  movzx A,word ptr [A]
#endif
  jump 6f
7:
  shlq(R,16)
  shrq(R,16)
1:
  byte(a,R,0)
  cmp A,0
  eq Lstring_missing
  plus(R,1)
  cmp A,128
  lo 4f
  imm(F,1)
  imm(E,31)
  cmp A,224
  lo 2f
  plus(F,1)
  imm(E,15)
  cmp A,240
  lo 2f
  plus(F,1)
  imm(E,7)
2:
  mask(A,E)
3:
  byte(e,R,0)
  cmp E,0
  eq Lstring_missing
  plus(R,1)
  mask(E,63)
  shlq(A,6)
  bits(A,E)
  minus(F,1)
  cmp F,0
  ne 3b
  imm(E,65536)
  cmp A,E
  lo 4f
  minus(A,E)
  cmp D,0
  ne 5f
  shrq(A,10)
  imm(E,0xd800)
  bits(A,E)
  jump 6f
5:
  mask(A,1023)
  imm(E,0xdc00)
  bits(A,E)
  minus(D,1)
4:
  cmp D,0
  eq 6f
  minus(D,1)
  jump 1b
6:
  plus(SP,16)
  cmp A,256
  hs 6f
Lascii_char:
  addr(B,Lbyte_strings)
#ifdef __aarch64__
  add A,B,A,lsl 2
#else
  lea A,[B+A*4]
#endif
  jump Lreturn_string
6:
  ld(R,S,HEAP)
  mov D,R
  mov C,S
  plus(C,SCRIPT_SIZE)
  invoke(Lencode_utf8)
  imm(A,0)
  put(a,D,0)
  plus(D,1)
  st(D,S,HEAP)
  mov A,R
  jump Lreturn_pooled_string
Lstring_missing:
  take(R,B)
  // Skip formatting the index and scanning both prototypes when neither
  // can supply it. A different realm can modify those objects directly.
  ld(A,S,INDEXED_STRING_PROTO)
  ld(C,S,INDEXED_PROTO)
  bits(A,C)
  ld(C,S,REALM_NEXT)
  bits(A,C)
  ld(C,S,REALM_ROOT)
  xorq(C,S)
  bits(A,C)
  jz(A,Lreturn_undefined)
Lstring_proto:
  mov A,R
  imm(C,StringProto)
  jump Lbuiltin_get

// Single Latin-1 characters share immutable, NUL-terminated UTF-8 strings.
Lbyte_strings:
  .set Lunit,0
  .rept 256
    .if Lunit > 0 && Lunit < 128
      .long Lunit
    .else
      .byte 192|(Lunit>>6),128|(Lunit&63),0,0
    .endif
    .set Lunit,Lunit+1
  .endr

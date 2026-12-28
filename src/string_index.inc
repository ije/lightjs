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
  jump Lreturn_pooled_string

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
  invoke(Ltext_span)
  mov E,B
  shlq(E,3)
  shrq(E,35)
  cmp D,E
  hs Lstring_missing
  invoke(Ltext_unit)
  plus(SP,16)
  cmp A,256
  hs 1f
Lascii_char:
  addr(B,Lbyte_strings)
  shlq(A,CHAR_SHIFT)
  plus(A,B)
  jump Lreturn_string
1:
  invoke(Lunit_string)
  leave
Lstring_missing:
  take(R,B)
  // Skip formatting the index and scanning both prototypes when neither
  // can supply it.
  ld(A,S,INDEXED_STRING_PROTO)
  ld(C,S,INDEXED_PROTO)
  bits(A,C)
  jz(A,Lreturn_undefined)
Lstring_proto:
  mov A,R
  imm(C,StringProto)
  jump Lbuiltin_get

// Single Latin-1 characters share immutable strings of 1 << CHAR_SHIFT bytes.
  .p2align 3
.set Lbyte_strings,.+STR_HEAD
  .set Lunit,0
  .rept 256
    .if Lunit > 0 && Lunit < 128
      .long 1,1,Lunit,0
    .else
      .long 2,1
      .byte 192|(Lunit>>6),128|(Lunit&63),0,0,0,0,0,0
    .endif
    .set Lunit,Lunit+1
  .endr

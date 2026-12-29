  js_text Lbytes_from64,"setFromBase64"
  js_text Lbytes_from16,"setFromHex"
  js_text Lbytes_to64,"toBase64"
  js_text Lbytes_to16,"toHex"
  js_text Lbytes_read,"read"
  js_text Lbytes_written,"written"
  js_text Lbytes_alphabet,"alphabet"
  js_text Lbytes_base,"base64"
  js_text Lbytes_url,"base64url"
  js_text Lbytes_last,"lastChunkHandling"
  js_text Lbytes_loose,"loose"
  js_text Lbytes_strict,"strict"
  js_text Lbytes_stop,"stop-before-partial"
  js_text Lbytes_omit,"omitPadding"
Lbytes_hex: .ascii "0123456789abcdef"
Lbytes_b64: .ascii "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"
Lbytes_b64url: .ascii "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_"
// Values above 63 denote spaces, padding and invalid input.
Lbytes_decode:
  .byte 66,66,66,66,66,66,66,66,66,64,64,66,64,64,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66
  .byte 64,66,66,66,66,66,66,66,66,66,66,62,66,66,66,63,52,53,54,55,56,57,58,59,60,61,66,66,66,65,66,66
  .byte 66,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,66,66,66,66,66
  .byte 66,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47,48,49,50,51,66,66,66,66,66
Lbytes_decode_url:
  .byte 66,66,66,66,66,66,66,66,66,64,64,66,64,64,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66,66
  .byte 64,66,66,66,66,66,66,66,66,66,66,66,66,62,66,66,52,53,54,55,56,57,58,59,60,61,66,66,66,65,66,66
  .byte 66,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,66,66,66,66,63
  .byte 66,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47,48,49,50,51,66,66,66,66,66
.p2align 2

// R holds the chunk policy, alphabet, source, view, operation and options.
Lbytes_method:
  entry
  imm(B,0)
  cmp C,BytesSetHex
  lo 1f
  imm(E,ObjTag)
  cmp A,E
  lo Lthrow_this_bytes
  mov B,A
  untag B
  ld(E,B,8)
  cmp E,TypedMarker
  ne Lthrow_this_bytes
  ld(E,B,TYPED_KIND)
  cmp E,Uint8View
  ne Lthrow_this_bytes
  cmp C,BytesToHex
  hs 1f
  typed_immutable B,E
  ne Lthrow_immutable
1:
  imm(A,0)
  cmp C,BytesToHex
  hs 1f
  cmp F,0
  eq Lthrow_string_argument
  minus(D,16)
  minus(F,1)
  ld(A,D,0)
  imm(E,StrTag)
  cmp A,E
  lo Lthrow_string_argument
  imm(E,ArrTag)
  cmp A,E
  hs Lthrow_string_argument
  untag A
1:
  imm(E,Tag)
  cmp F,0
  eq 1f
  ld(E,D,-16)
1:
  keep(C,E)
  keep(A,B)
  imm(A,0)
  keep(A,A)
  mov R,SP
  mask(C,1)
  cmp C,0
  eq Lbytes_ready
  imm(A,Tag)
  cmp E,A
  eq Lbytes_ready
  mov A,E
  imm(B,ArrTag)
  cmp A,B
  hs 1f
  invoke(Lcallable)
  ne Lthrow_options
1:
  string_key Lbytes_alphabet
  mov A,B
  ld(B,R,40)
  imm(C,At)
  invoke(Lbinary)
  imm(B,Tag)
  cmp A,B
  eq 2f
  invoke(Lbytes_option)
  keep(A,A)
  addr(B,Lbytes_base)
  system(strcmp)
  take(B,C)
  cmp A,0
  eq 2f
  mov A,B
  addr(B,Lbytes_url)
  system(strcmp)
  cmp A,0
  ne Lthrow_option_value
  imm(A,1)
  st(A,R,8)
2:
  ld(C,R,32)
  cmp C,BytesTo64
  ne 3f
  string_key Lbytes_omit
  mov A,B
  ld(B,R,40)
  imm(C,At)
  invoke(Lbinary)
  invoke(Lis_truthy)
  st(A,R,0)
  jump Lbytes_ready
3:
  string_key Lbytes_last
  mov A,B
  ld(B,R,40)
  imm(C,At)
  invoke(Lbinary)
  imm(B,Tag)
  cmp A,B
  eq Lbytes_ready
  invoke(Lbytes_option)
  keep(A,A)
  addr(B,Lbytes_loose)
  system(strcmp)
  take(B,C)
  cmp A,0
  eq Lbytes_ready
  keep(B,B)
  mov A,B
  addr(B,Lbytes_strict)
  system(strcmp)
  take(B,C)
  cmp A,0
  imm(A,1)
  eq 4f
  mov A,B
  addr(B,Lbytes_stop)
  system(strcmp)
  cmp A,0
  ne Lthrow_option_value
  imm(A,2)
4:
  st(A,R,0)
Lbytes_ready:
  ld(E,R,24)
  cmp E,0
  eq 1f
  byte(a,E,TYPED_BAD)
  cmp A,0
  ne Lthrow_detached
  ld(C,R,32)
  cmp C,BytesToHex
  hs Lbytes_encode
1:
  ld(B,R,16)
  ld(C,R,32)
  mask(C,1)
  cmp C,0
  ne 4f
  // Hex rejects odd UTF-16 lengths even when the destination is full.
  mov D,B
  imm(A,0)
2:
  byte(c,D,0)
  cmp C,0
  eq 3f
  plus(D,1)
  cmp C,128
  lo 1f
  cmp C,192
  lo 2b
  cmp C,240
  hs 2b
1:
  plus(A,1)
  jump 2b
3:
  mov C,A
  mask(C,1)
  cmp C,0
  ne Lbytes_bad
  shrq(A,1)
  jump 6f
4:
  cmp E,0
  ne 7f
  mov A,B
  system(strlen)
  plus(A,3)
  shrq(A,2)
  mov B,A
  shlq(A,1)
  plus(A,B)
  jump 8f
6:
  cmp E,0
  ne 7f
8:
  array_method_number A
  mov D,SP
  keep(A,A)
  imm(F,1)
  imm(C,Uint8View)
  invoke(Ltyped_create)
  plus(SP,16)
  untag A
  mov E,A
  st(E,R,24)
7:
  ld(H,E,TYPED_COUNT)
  ld(D,E,TYPED_DATA)
  ld(B,R,16)
  ld(C,R,32)
  mask(C,1)
  cmp C,0
  ne Lbytes_base64
1:
  cmp H,0
  eq Lbytes_done
  byte(a,B,0)
  cmp A,0
  eq Lbytes_done
  imm(F,2)
  invoke(Luri_hex)
  cmp A,-1
  eq Lbytes_bad
  put(a,D,0)
  plus(D,1)
  minus(H,1)
  jump 1b

Lbytes_option:
  imm(B,StrTag)
  cmp A,B
  lo Lthrow_option_value
  imm(B,ArrTag)
  cmp A,B
  hs Lthrow_option_value
  flat_leaf
  untag A
  ret

// Commit whole chunks only. E is the last committed input position.
Lbytes_base64:
  addr(C,Lbytes_decode)
  ld(A,R,8)
  cmp A,0
  eq 1f
  addr(C,Lbytes_decode_url)
1:
  mov E,B
  cmp H,0
  eq Lbytes_done
  imm(G,0)
  imm(F,0)
2:
  byte(a,B,0)
  cmp A,0
  eq Lbytes_tail
  cmp A,128
  hs Lbytes_bad
  plus(B,1)
  plus(A,C)
  byte(a,A,0)
  cmp A,64
  eq 2b
  hi Lbytes_pad
  cmp F,H
  ls 3f
  mov B,E
  jump Lbytes_done
3:
  shlq(G,6)
  bits(G,A)
  plus(F,1)
  cmp F,4
  lo 2b
  mov A,G
  shrq(A,16)
  put(a,D,0)
  mov A,G
  shrq(A,8)
  put(a,D,1)
  put(g,D,2)
  plus(D,3)
  minus(H,3)
  jump 1b

Lbytes_pad:
  cmp A,65
  ne Lbytes_bad
  cmp F,2
  lo Lbytes_bad
1:
  byte(a,B,0)
  cmp A,0
  eq 2f
  cmp A,128
  hs Lbytes_bad
  plus(B,1)
  plus(A,C)
  byte(a,A,0)
  cmp A,64
  eq 1b
  cmp A,65
  ne Lbytes_bad
  cmp F,2
  ne Lbytes_bad
  imm(F,4)
  jump 1b
2:
  cmp F,2
  ne 6f
  ld(A,R,0)
  cmp A,2
  ne Lbytes_bad
  mov B,E
  jump Lbytes_done
6:
  cmp F,4
  ne 3f
  imm(F,2)
3:
  ld(A,R,0)
  cmp A,1
  ne Lbytes_partial
  mov A,G
  cmp F,2
  ne 4f
  mask(A,15)
4:
  cmp F,3
  ne 5f
  mask(A,3)
5:
  cmp A,0
  ne Lbytes_bad
  jump Lbytes_partial

Lbytes_tail:
  cmp F,0
  eq Lbytes_done
  ld(A,R,0)
  cmp A,1
  eq Lbytes_bad
  lo 1f
  mov B,E
  jump Lbytes_done
1:
  cmp F,2
  lo Lbytes_bad
Lbytes_partial:
  cmp F,3
  eq 1f
  shrq(G,4)
  put(g,D,0)
  plus(D,1)
  jump Lbytes_done
1:
  shrq(G,2)
  mov A,G
  shrq(A,8)
  put(a,D,0)
  put(g,D,1)
  plus(D,2)
Lbytes_done:
  ld(E,R,24)
  ld(A,E,TYPED_DATA)
  minus(D,A)
  ld(A,R,32)
  cmp A,BytesSetHex
  hs 1f
  st(D,E,TYPED_COUNT)
  st(D,E,TYPED_LIMIT)
  ld(B,E,TYPED_BUFFER)
  untag B
  st(D,B,TB_SIZE)
  st(D,B,TB_MAX)
  tag_object A,E
  jump Lbytes_return
1:
  ld(A,R,16)
  minus(B,A)
  keep(B,D)
  invoke(Lnew_object)
  ld(A,SP,0)
  array_method_number A
  addr(B,Lbytes_read)
  invoke(Ladd_property)
  take(B,A)
  array_method_number A
  addr(B,Lbytes_written)
  invoke(Ladd_property)
  tag_object A,C
Lbytes_return:
  plus(SP,48)
  leave
Lbytes_bad:
  jump Lthrow_bytes_invalid

.macro bytes_digit shift,offset
  mov A,G
.if \shift
  shrq(A,\shift)
.endif
  mask(A,63)
  plus(A,C)
  byte(a,A,0)
  put(a,D,\offset)
.endm

Lbytes_encode:
  ld(B,E,TYPED_DATA)
  ld(H,E,TYPED_COUNT)
  ld(D,S,HEAP)
  mov A,H
  shlq(A,1)
  plus(A,5)
  plus(A,D)
  mov F,S
  plus(F,SCRIPT_SIZE)
  cmp A,F
  hi Lthrow_limit
  cmp C,BytesTo64
  eq 3f
  addr(C,Lbytes_hex)
1:
  cmp H,0
  eq Lbytes_end
  byte(g,B,0)
  mov A,G
  shrq(A,4)
  plus(A,C)
  byte(a,A,0)
  put(a,D,0)
  mask(G,15)
  plus(G,C)
  byte(a,G,0)
  put(a,D,1)
  plus(B,1)
  plus(D,2)
  minus(H,1)
  jump 1b
3:
  addr(C,Lbytes_b64)
  ld(A,R,8)
  cmp A,0
  eq 4f
  addr(C,Lbytes_b64url)
4:
  cmp H,3
  lo 5f
  byte(g,B,0)
  shlq(G,8)
  byte(a,B,1)
  bits(G,A)
  shlq(G,8)
  byte(a,B,2)
  bits(G,A)
  bytes_digit 18,0
  bytes_digit 12,1
  bytes_digit 6,2
  bytes_digit 0,3
  plus(B,3)
  plus(D,4)
  minus(H,3)
  jump 4b
5:
  cmp H,0
  eq Lbytes_end
  byte(g,B,0)
  shlq(G,16)
  cmp H,1
  eq 6f
  byte(a,B,1)
  shlq(A,8)
  bits(G,A)
6:
  bytes_digit 18,0
  bytes_digit 12,1
  plus(D,2)
  ld(E,R,0)
  cmp H,1
  ne 7f
  cmp E,0
  ne Lbytes_end
  imm(A,61)
  put(a,D,0)
  jump 8f
7:
  bytes_digit 6,0
8:
  plus(D,1)
  cmp E,0
  ne Lbytes_end
  imm(A,61)
  put(a,D,0)
  plus(D,1)
Lbytes_end:
  imm(A,0)
  put(a,D,0)
  plus(D,1)
  ld(A,S,HEAP)
  st(D,S,HEAP)
  plus(SP,48)
  jump Lreturn_pooled_string

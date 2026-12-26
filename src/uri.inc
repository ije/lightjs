// The low bits select the unescaped sets for URI, component and escape.
Luri_ascii:
  .byte 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
  .byte 0,3,0,1,1,0,1,3,3,3,7,5,1,7,7,5,7,7,7,7,7,7,7,7,7,7,1,1,0,1,0,1
  .byte 5,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,0,0,0,0,7
  .byte 0,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,0,0,0,3,0
Luri_digits: .ascii "0123456789ABCDEF"
.p2align 2

Luri_method:
  entry
  mov R,C
  imm(A,Tag)
  cmp F,0
  eq 1f
  ld(A,D,-16)
1:
  imm(B,2)
  invoke(Lto_primitive)
  invoke(Lis_symbol)
  eq Lthrow_symbol_string
  invoke(Lpool_text)
  untag A
  mov B,A
  mov C,S
  plus(C,SCRIPT_SIZE)
  ld(D,S,HEAP)
  cmp R,UriEncodePart
  ls Luri_encode
  cmp R,UriEscape
  ne Luri_decode
  invoke(Lstring_units)
  mov H,B
  mov B,A
  mov R,A
  mov C,S
  plus(C,SCRIPT_SIZE)
  ld(D,S,HEAP)
Luri_escape_unit:
  cmp H,0
  eq Luri_finish
  minus(H,1)
#ifdef __aarch64__
  ldrh w0,[B]
#else
  movzx A,word ptr [B]
#endif
  plus(B,2)
  mov E,D
  plus(E,7)
  cmp E,C
  hi Lthrow_limit
  cmp A,128
  hs 1f
  addr(E,Luri_ascii)
  plus(E,A)
  byte(e,E,0)
  mask(E,4)
  cmp E,0
  eq 1f
  put(a,D,0)
  plus(D,1)
  jump Luri_escape_unit
1:
  imm(E,37)
  put(e,D,0)
  plus(D,1)
  cmp A,256
  lo 2f
  imm(E,117)
  put(e,D,0)
  plus(D,1)
  mov G,A
  shrq(A,8)
  invoke(Luri_pair)
  mov A,G
  mask(A,255)
2:
  invoke(Luri_pair)
  jump Luri_escape_unit

Luri_encode:
  imm(H,1)
  cmp R,UriEncode
  eq 1f
  imm(H,2)
1:
  byte(a,B,0)
  cmp A,0
  eq Luri_finish
  mov E,D
  plus(E,4)
  cmp E,C
  hi Lthrow_limit
  plus(B,1)
  cmp A,128
  hs 2f
  addr(E,Luri_ascii)
  plus(E,A)
  byte(e,E,0)
  mask(E,H)
  cmp E,0
  eq 4f
  put(a,D,0)
  plus(D,1)
  jump 1b
2:
  cmp A,192
  ne 3f
  byte(e,B,0)
  cmp E,128
  ne Luri_bad
  imm(A,0)
  plus(B,1)
  jump 4f
3:
  cmp A,237
  ne 4f
  byte(e,B,0)
  cmp E,160
  hs Luri_bad
4:
  imm(E,37)
  put(e,D,0)
  plus(D,1)
  invoke(Luri_pair)
  jump 1b

Luri_pair:
  mov E,A
  shrq(E,4)
  mask(A,15)
  addr(F,Luri_digits)
  plus(E,F)
  plus(A,F)
  byte(e,E,0)
  byte(a,A,0)
  put(e,D,0)
  put(a,D,1)
  plus(D,2)
  ret

Luri_decode:
  mov H,R
  mov R,D
1:
  byte(a,B,0)
  cmp A,0
  eq Luri_finish
  mov E,D
  plus(E,5)
  cmp E,C
  hi Lthrow_limit
  plus(B,1)
  cmp A,37
  eq 2f
  cmp A,237
  eq 3f
  put(a,D,0)
  plus(D,1)
  jump 1b
3:
  surrogate_tail B
  invoke(Lencode_utf8)
  jump 1b
2:
  cmp H,UriUnescape
  ne 4f
  mov G,B
  imm(F,2)
  byte(e,B,0)
  cmp E,117
  ne 2f
  plus(B,1)
  imm(F,4)
2:
  invoke(Luri_hex)
  cmp A,0
  negv 3f
  invoke(Lencode_utf8)
  jump 1b
3:
  mov B,G
  imm(A,37)
  put(a,D,0)
  plus(D,1)
  jump 1b
4:
  imm(F,2)
  invoke(Luri_hex)
  cmp A,0
  negv Luri_bad
  cmp A,128
  hs 5f
  cmp H,UriDecode
  ne 9f
  addr(E,Luri_ascii)
  plus(E,A)
  byte(e,E,0)
  mask(E,3)
  cmp E,1
  ne 9f
  imm(A,37)
  put(a,D,0)
  byte(a,B,-2)
  put(a,D,1)
  byte(a,B,-1)
  put(a,D,2)
  plus(D,3)
  jump 1b
5:
  cmp A,194
  lo Luri_bad
  cmp A,244
  hi Luri_bad
  imm(G,1)
  imm(E,128)
  cmp A,224
  hs 5f
  mask(A,31)
  jump 7f
5:
  imm(G,2)
  imm(E,2048)
  cmp A,240
  hs 6f
  mask(A,15)
  jump 7f
6:
  imm(G,3)
  imm(E,65536)
  mask(A,7)
7:
  keep(A,E)
  byte(e,B,0)
  cmp E,37
  ne Luri_bad
  plus(B,1)
  imm(F,2)
  invoke(Luri_hex)
  take(T,E)
  minus(A,128)
  cmp A,63
  hi Luri_bad
  shlq(T,6)
  bits(A,T)
  minus(G,1)
  cmp G,0
  ne 7b
  cmp A,E
  lo Luri_bad
  mov E,A
  shrq(E,11)
  cmp E,27
  eq Luri_bad
  shrq(E,5)
  cmp E,16
  hi Luri_bad
9:
  invoke(Lencode_utf8)
  jump 1b

Luri_hex:
  imm(A,0)
1:
  byte(e,B,0)
  minus(E,48)
  cmp E,9
  ls 2f
  plus(E,48)
  bits(E,32)
  minus(E,97)
  cmp E,5
  hi 3f
  plus(E,10)
2:
  plus(B,1)
  shlq(A,4)
  bits(A,E)
  minus(F,1)
  cmp F,0
  ne 1b
  ret
3:
  imm(A,-1)
  ret

Luri_finish:
  cmp D,C
  hs Lthrow_limit
  imm(E,0)
  put(e,D,0)
  plus(D,1)
  ld(A,S,HEAP)
  st(D,S,HEAP)
  mov B,R
  jump Lreturn_pooled_scratch

Luri_bad:
  addr(A,Ltext_uri)
  imm(B,UriErr)
  jump Lraise_error

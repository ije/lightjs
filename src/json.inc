Ljson_key: .asciz "JSON"
Ljson_parse_key: .asciz "parse"
Ljson_stringify_key: .asciz "stringify"
Ljson_raw_key: .asciz "rawJSON"
Ljson_is_raw_key: .asciz "isRawJSON"
Ljson_to_key: .asciz "toJSON"
Ljson_source_key: .asciz "source"
.p2align 2

Ljson_object:
  entry
  invoke(Lnew_object)
  mov R,A
  proto_method Ljson_parse_key,NativeRef+JsonParse
  proto_method Ljson_stringify_key,NativeRef+JsonStringify
  proto_method Ljson_raw_key,NativeRef+JsonRaw
  proto_method Ljson_is_raw_key,NativeRef+JsonIsRaw
  tagged A,ToStringTagSymbol
  mov B,A
  addr(A,Ljson_key)
  imm(E,StrTag)
  bits(A,E)
  invoke(Ladd_property)
  imm(E,CONFIG)
  st(E,D,24)
  mov A,R
  leave

Ljson_method:
  entry
  imm(A,Tag)
  cmp F,0
  eq 1f
  ld(A,D,-16)
1:
  cmp C,JsonIsRaw
  ne 2f
  imm(B,ObjTag)
  cmp A,B
  lo Lreturn_false
  untag A
  ld(B,A,8)
  cmp B,JsonRaw
  eq Lreturn_true
  jump Lreturn_false
2:
  cmp C,JsonStringify
  eq Ljson_writer
  mov R,C
  imm(B,Tag)
  cmp F,2
  lo 1f
  ld(B,D,-32)
1:
  keep(B,R)
  imm(B,2)
  invoke(Lto_primitive)
  invoke(Lis_symbol)
  eq Lthrow_symbol_string
  invoke(Lprimitive_text)
  take(B,R)
  jump Ljson_parse

#include "json_parse.inc"

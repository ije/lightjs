#include "builtin_table.inc"

Lglobal_init:
  entry
  keep(A,B)
  mov R,C
  imm(A,0)
  st(A,R,8)
  imm(A,Tag)
  addr(B,Lundefined)
  invoke(Ladd_property)
  imm(E,0)
  st(E,D,24)
  imm(A,Inf)
  addr(B,Linfinity_text)
  invoke(Ladd_property)
  imm(E,0)
  st(E,D,24)
  imm(A,NaNValue)
  addr(B,Lnan_key)
  invoke(Ladd_property)
  imm(E,0)
  st(E,D,24)
  addr(G,Lbuiltins)
1:
  ld(A,G,0)
  mov E,A
  mask(E,65535)
  cmp E,0
  eq 5f
  plus(G,5)
  shrq(A,16)
  mask(A,65535)
  cmp E,NativeRef+ParseInt
  eq 3f
  cmp E,NativeRef+ParseFloat
  eq 3f
  cmp A,0
  ne 4f
  cmp E,AsyncOp
  ne 2f
  ld(A,S,ASYNC_HANDLER)
  cmp A,0
  eq 4f
2:
  cmp E,NativeString
  lo 3f
  cmp E,ArrayCtor
  eq 3f
  cmp E,NativeRef
  lo 4f
3:
  imm(A,Tag)
  plus(A,E)
  mov B,G
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
4:
  invoke(Lskip_name)
  jump 1b
5:
  tag_object A,C
  addr(B,Lglobal_key)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
  invoke(Lnew_object)
  proto_method Llog_key,NativeRef+Print
  tag_object A,C
  mov C,R
  addr(B,Lconsole_key)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
  invoke(Lnew_object)
  proto_method Lperformance_now,PerformanceNow
  tag_object A,C
  mov C,R
  addr(B,Lperformance_key)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
  literal Tag+MathObject
  mov C,A
  invoke(Lnative_object)
  mov A,C
  mov C,R
  addr(B,Lmath_key)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
  invoke(Lreflect_object)
  invoke(Latomic_object)
  mov C,R
  addr(B,Latomics_key)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
#ifndef LJS_NO_INTL
  invoke(Lintl_object)
  mov C,R
  addr(B,Lintl_key)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
#endif
  invoke(Ltemporal_object)
  mov C,R
  addr(B,Ltemporal_key)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
  invoke(Ljson_object)
  mov C,R
  addr(B,Ljson_key)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
  invoke(Lwasm_object)
  mov C,R
  addr(B,Lwasm_key)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
  mov A,S
  plus_far A,SYMBOLS
  ld(B,S,GLOBAL_END)
  cmp B,0
  ne 1f
  ld(B,S,NEXT_NAME)
1:
  invoke(Lexport_globals)
  mov C,R
  take(A,B)
  leave

#include "builtin_object.inc"

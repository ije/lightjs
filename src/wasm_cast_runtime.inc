Lcast_runtime:
  imm(A,0)
  cmp P,RtRefNull
  eq Lref_value
  cmp P,RtRefFunc
  ne 1f
  mov A,K
  minus(A,1)
  shlq(A,5)
  plus_at A,S,AtFuncs
  jump Lref_value
1:
  ld(A,R,0)
  cmp P,RtRefIsNull
  ne 2f
  imm(B,0)
  jump Leq_ref
2:
  cmp P,RtRefEq
  ne 3f
  ld(B,R,8)
Leq_ref:
  cmp A,B
  eq Lref_true
  jump Lref_false
3:
  cmp P,RtRefAsNonNull
  ne 4f
  cmp A,0
  eq Ltrap
  jump Lsuccess
4:
  cmp P,RtBrOnNull
  lo 7f
  cmp P,RtBrOnCast
  hs Lref_cast
  imm(B,0)
  cmp A,0
  ne 1f
  imm(B,1)
1:
  minus(P,RtBrOnNull)
  mov A,B
  xorq(A,P)
  jump Lbranch_test
7:
  cmp P,RtRefI31
  ne 5f
  shlq(A,33)
  shrq(A,32)
  bits(A,1)
  jump Lref_value
5:
  cmp P,RtRefI31
  lo Lref_cast
  cmp A,0
  eq Ltrap
  cmp P,RtI31GetU
  ne 6f
  shrq(A,1)
  jump Lref_value
6:
  shlq(A,32)
#ifdef __aarch64__
  asr A,A,33
#else
  sar A,33
#endif
  jump Lref_i32
Lref_cast:
  cmp P,RtAnyConvertExtern
  lo 1f
  cmp P,RtBrOnCast
  lo Lsuccess
1:
  cmp A,0
  ne 1f
  mov A,P
  mask(A,1)
  jump 4f
1:
  keep(A,K)
  mov A,K
  invoke(Lref_top)
  mov B,A
  take(A,K)
  cmp B,0x70
  ne 7f
  ld(C,A,0)
  ld(C,C,Module)
  mov D,C
  ld(A,A,8)
  shlq(A,FuncShift)
  plus_at A,C,AtFuncs
  ld(B,A,0)
  minus(B,C)
  minus(B,VmTypes)
  shrq(B,5)
  plus(B,1)
  shlq(B,8)
  jump 8f
7:
  cmp B,0x6e
  ne 3f
  mov B,A
  mask(B,1)
  cmp B,0
  eq 2f
  imm(B,0x6c)
  jump 3f
2:
  ld(B,A,0)
  cmp B,0x6e
  eq 3f
  mov D,B
  shrq(D,TypeBits)
  shlq(D,4)
  ld(D,D,Module)
  mask(B,TypeIndexMask)
  plus(B,1)
  shlq(B,8)
  jump 8f
3:
  mov D,J
8:
  mov A,K
  invoke(Lforeign_subtype)
4:
  cmp P,RtBrOnCast
  lo 5f
  cmp P,RtBrOnCastFail
  lo Lbranch_test
  xorq(A,1)
Lbranch_test:
  st(A,R,8)
  jump Lsuccess
5:
  cmp P,RtRefCast
  lo Lref_value
  cmp A,0
  eq Ltrap
  jump Lsuccess
Lref_true:
  imm(A,1)
  jump Lref_value
Lref_false:
  imm(A,0)
  jump Lref_value
Lref_i32:
  shlq(A,32)
  shrq(A,32)
Lref_value:
  st(A,R,0)
  jump Lsuccess

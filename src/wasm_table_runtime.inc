Ltable_runtime:
  mov G,K
  shlq(G,32)
  shrq(G,32)
  shlq(G,6)
  plus_at G,S,AtTables
  ld(G,G,TableInit)
  mov H,K
  shrq(H,32)
  cmp P,RtElemDrop
  ne 1f
  shlq(H,5)
  plus_at H,S,AtElements
  imm(A,0)
  st(A,H,8)
  jump Lsuccess
1:
  ld(A,G,TableSize)
  cmp P,RtTableSize
  eq Lref_value
  ld(B,G,TableData)
  byte(t,G,Table64)
  cmp P,RtTableGrow
  ne 1f
  ld(C,R,8)
  cmp T,0
  ne 3f
  shlq(C,32)
  shrq(C,32)
3:
  mov D,A
  plus(D,C)
  cmp D,A
  lo 4f
  imm32 E,MaxTableEntries
  cmp D,E
  hi 4f
  ld(E,G,TableMax)
  cmp D,E
  ls 2f
4:
  imm(A,-1)
  cmp T,0
  ne Lref_value
  jump Lref_i32
2:
  st(D,G,TableSize)
  ld(D,S,GcOwner)
  ld(E,D,MapCharge)
  shlq(C,3)
  plus(E,C)
  shrq(C,3)
  st(E,D,MapCharge)
  ld(E,R,0)
  st(A,R,0)
  shlq(A,3)
  plus(B,A)
  imm(D,3)
  jump Lfill
1:
  ld(D,R,0)
  cmp T,0
  ne 5f
  shlq(D,32)
  shrq(D,32)
5:
  cmp D,A
  hi Ltrap
  minus(A,D)
  shlq(D,3)
  plus(B,D)
  cmp P,RtTableInit
  hs 3f
  cmp A,0
  eq Ltrap
  cmp P,RtTableGet
  ne 4f
  ld(A,B,0)
  jump Lref_value
4:
  ld(A,R,8)
  st(A,B,0)
  jump Lsuccess
3:
  ld(C,R,16)
  cmp T,0
  eq 6f
  cmp P,RtTableInit
  eq 6f
  cmp P,RtTableCopy
  ne 7f
  mov D,H
  shlq(D,6)
  plus_at D,S,AtTables
  ld(D,D,TableInit)
  byte(d,D,Table64)
  cmp D,0
  ne 7f
6:
  shlq(C,32)
  shrq(C,32)
7:
  cmp C,A
  hi Ltrap
  cmp P,RtTableFill
  ne 4f
  ld(E,R,8)
  imm(D,3)
  jump Lfill
4:
  mov A,B
  ld32(d,R,8)
  cmp P,RtTableInit
  ne 5f
  shlq(H,5)
  plus_at H,S,AtElements
  ld(B,H,0)
  ld(E,H,8)
  jump 2f
5:
  shlq(H,6)
  plus_at H,S,AtTables
  ld(H,H,TableInit)
  byte(e,H,Table64)
  cmp E,0
  eq 1f
  ld(D,R,8)
1:
  ld(B,H,TableData)
  ld(E,H,TableSize)
2:
  mov H,D
  imm(D,3)
  jump Lcopy_elements

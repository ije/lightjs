Ltables:
  imm(T,0)
Ltable_type:
  cmp R,0
  eq Lsection_end
  ld32(a,J,Tables)
  cmp A,MaxTables
  hs Llimit
  mov S,A
  plus(A,1)
  st32(a,J,Tables)
  shlq(S,6)
  plus(S,VmTables)
  plus(S,J)
  cmp T,0
  eq 1f
  st32(a,J,ImportTables)
  jump 6f
1:
  read(a)
  cmp A,0x40
  eq 5f
  minus(P,1)
  jump 6f
5:
  read(a)
  cmp A,0
  ne Lbad
  st(P,S,TableInit)
6:
  invoke(Lnumeric)
  mov B,A
  mask(B,127)
  cmp B,0x74
  hi Lbad
  st(A,S,TableType)
  ld(B,S,TableInit)
  cmp B,0
  ne 7f
  mask(A,128)
  cmp A,0
  ne Lbad
7:
  read(h)
  cmp H,5
  hi Lbad
  mov A,H
  mask(A,2)
  cmp A,0
  ne Lbad
  mov A,H
  shrq(A,2)
  st(A,S,Table64)
  cmp A,0
  eq 3f
  invoke(Lu64)
  jump 4f
3:
  invoke(Lu32)
4:
  imm32 B,MaxTableEntries
  cmp A,B
  hi Llimit
  st(A,S,TableSize)
  mov G,A
  imm(A,-1)
  mov B,H
  mask(B,1)
  st32(b,S,TableBound)
  cmp B,0
  eq 2f
  cmp H,4
  lo 3f
  invoke(Lu64)
  jump 4f
3:
  invoke(Lu32)
4:
  cmp A,G
  lo Lbad
2:
  st(A,S,TableMax)
  cmp T,0
  ne Limport_next
  ld(A,S,TableInit)
  cmp A,0
  eq 8f
  ld(A,S,TableType)
  invoke(Lexpr)
  st(A,S,TableInit)
8:
  minus(R,1)
  jump Ltable_type

// A null funcref is zero. Function indices are stored one-based.
Lelements:
  cmp R,16384
  hi Llimit
  st32(r,J,Elements)
  cmp R,0
  eq Lsection_end
  mov S,J
  plus(S,VmElements)
  ld(T,J,ElementPool)
Lelement:
  invoke(Lu32)
  cmp A,7
  hi Lbad
  mov H,A
  mask(A,3)
  cmp A,1
  eq 1f
  cmp A,3
  ne 2f
  imm(A,-2)
  jump 4f
1:
  imm(A,-1)
  jump 4f
2:
  cmp A,0
  eq 3f
  invoke(Lu32)
3:
  ld32(b,J,Tables)
  cmp A,B
  hs Lbad
  st(A,S,16)
  shlq(A,6)
  plus(A,VmTables)
  plus(A,J)
  byte(b,A,Table64)
  imm(A,127)
  minus(A,B)
  invoke(Lexpr)
  st(A,S,24)
  jump 5f
4:
  st(A,S,16)
5:
  mov A,H
  mask(A,3)
  cmp A,0
  eq 6f
  cmp H,4
  hs 7f
  read(a)
  cmp A,0
  ne Lbad
6:
  imm(A,0x70)
  cmp H,4
  hs 8f
  bits(A,128)
  jump 8f
7:
  invoke(Lnumeric)
  mov B,A
  mask(B,127)
  cmp B,0x74
  hi Lbad
8:
  st32(a,S,12)
  ld(B,S,16)
  cmp B,MaxTables
  hs 9f
  shlq(B,6)
  plus(B,VmTables)
  plus(B,J)
  mov C,A
  ld(A,B,TableType)
  mov B,C
  invoke(Lmatch_type)
9:
  invoke(Lu32)
  mov G,A
  st(T,S,0)
  st32(g,S,8)
  shlq(A,3)
  plus(A,T)
  minus(A,J)
  st(A,J,InstanceSize)
  // Each item takes at least one byte, so the pool has room.
  mov B,K
  minus(B,P)
  cmp G,B
  hi Lbad
  cmp G,0
  eq 5f
1:
  cmp H,4
  lo 2f
  ld32(a,S,12)
  invoke(Lexpr)
  jump 4f
2:
  invoke(Lu32)
  ld32(b,J,Funcs)
  cmp A,B
  hs Lbad
  invoke(Lfunction_ref)
  mov A,D
4:
  st(A,T,0)
  plus(T,8)
  minus(G,1)
  cmp G,0
  ne 1b
5:
  plus(S,32)
  minus(R,1)
  cmp R,0
  ne Lelement
  jump Lsection_end

Lfunction_ref:
  declared_bit
  byte(d,J,B)
  bits(D,C)
  put(d,J,B)
  mov D,A
  plus(D,1)
  shlq(A,FuncShift)
  plus(A,VmFuncs)
  ld(B,J,A)
  minus(B,J)
  minus(B,VmTypes)
  shrq(B,5)
  plus(B,1)
  shlq(B,8)
  bits(B,128)
  ret

Lcheck_call_table:
  entry
  shlq(A,6)
  plus(A,VmTables)
  plus(A,J)
  ld(B,A,TableType)
  byte(c,A,Table64)
  imm(A,0x70)
  invoke(Lmatch_type)
  imm(A,127)
  minus(A,C)
  leave

// The table index 0xffff denotes a call_ref with a function on the stack.
Lresolve:
  mov A,arg0
  ld(E,D,Module)
  mov F,C
  mask(F,65535)
  shlq(F,5)
  plus(F,VmTypes)
  plus(F,E)
  ld32(b,F,12)
  shlq(B,3)
  plus(A,B)
  shrq(C,16)
  imm(B,65535)
  cmp C,B
  ne 5f
  ld(A,A,0)
  jump 6f
5:
  shlq(C,6)
  plus(C,VmTables)
  plus(C,D)
  ld(C,C,TableInit)
  byte(b,C,Table64)
  cmp B,0
  eq 7f
  ld(A,A,0)
  jump 8f
7:
  ld32(a,A,0)
8:
  ld(B,C,TableSize)
  cmp A,B
  hs Ltrap
  ld(C,C,TableData)
  shlq(A,3)
  ld(A,C,A)
6:
  cmp A,0
  eq Ltrap
  ld(B,A,0)
  keep(A,D)
  ld(E,B,Module)
  ld(A,A,8)
  shlq(A,FuncShift)
  plus(A,VmFuncs)
  plus(A,E)
  ld(G,A,0)
  ld(A,A,8)
  keep(F,G)
  cmp F,G
  eq 4f
  entry
  keep(A,J)
  ld(J,D,Module)
  mov D,E
  mov A,F
  minus(A,J)
  minus(A,VmTypes)
  shrq(A,5)
  plus(A,1)
  shlq(A,8)
  mov B,G
  minus(B,D)
  minus(B,VmTypes)
  shrq(B,5)
  plus(B,1)
  shlq(B,8)
  invoke(Lforeign_subtype)
  cmp A,0
  eq Ltrap
  take(A,J)
#ifdef __aarch64__
  take(R,x30)
#else
  pop R
#endif
4:
  take(F,G)
  take(C,D)
  ld(B,C,0)
  cmp B,D
  ne 5f
  // An import has a stub for direct calls, not a body. Hand over its index
  // so the host makes the call and returns results as a guest callee would.
  ld(B,C,8)
  ld(E,D,Module)
  ld32(e,E,Imports)
  cmp B,E
  hs 6f
  mov C,B
5:
  imm(A,0)
6:
  ret

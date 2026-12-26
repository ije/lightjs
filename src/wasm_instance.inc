wasm_entry js_wasm_init
  enter_vm
  mov J,arg0
  mov S,B
  st(S,J,Module)
  ld(A,J,GcOwner)
  ld(B,A,VmPrevious)
  st(B,J,VmPrevious)
  st(J,A,VmPrevious)
  ld32(r,S,Funcs)
  ld(P,J,AtFuncs)
  imm(A,0)
1:
  cmp A,R
  eq 2f
  ld(B,P,0)
  cmp B,0
  ne 3f
  st(J,P,0)
  st(A,P,8)
3:
  ld(C,P,0)
  ld(C,C,Module)
  ld(D,P,8)
  shlq(D,FuncShift)
  plus_at D,C,AtFuncs
  ld(D,D,FuncType)
  minus(D,C)
  minus(D,VmTypes)
  plus_at D,C,AtSupers
  st(D,P,FuncSupers)
  plus(A,1)
  plus(P,32)
  jump 1b
2:
  ld32(r,S,Globals)
  ld32(a,S,ImportGlobals)
  minus(R,A)
  shlq(A,4)
  cmp R,0
  eq 2f
  ld(P,S,AtGlobals)
  mov K,J
  plus(K,VmGlobals)
  plus(K,A)
  plus(P,A)
1:
  ld(A,P,0)
  invoke(Lexpr_run)
  st(A,K,0)
  st(B,K,8)
  plus(P,16)
  plus(K,16)
  minus(R,1)
  cmp R,0
  ne 1b
2:
  ld32(r,S,Tables)
  cmp R,0
  eq Lelement_init
  ld(P,S,AtTables)
  ld(K,J,AtTables)
1:
  ld(A,K,TableInit)
  cmp A,0
  ne 3f
  st(K,K,TableInit)
  ld(A,P,TableSize)
  st(A,K,TableSize)
  ld(B,P,TableMax)
  st(B,K,TableMax)
  ld(A,P,TableType)
  st(A,K,TableType)
  ld(A,P,Table64)
  st(A,K,Table64)
  st(J,K,TableInstance)
  imm32 A,MaxTableEntries
  cmp B,A
  ls 4f
  mov B,A
4:
  shlq(B,3)
  ld(D,P,TableSize)
  shlq(D,3)
  ld(A,J,VmScript)
  imm(C,MAP_PLAIN)
  system(js_wasm_alloc)
  cmp A,0
  eq Llimit
  st(A,K,TableData)
  ld(A,P,TableInit)
  cmp A,0
  eq 3f
  invoke(Lexpr_run)
  ld(B,K,TableData)
  ld(C,K,TableSize)
  cmp C,0
  eq 3f
2:
  st(A,B,0)
  plus(B,8)
  minus(C,1)
  cmp C,0
  ne 2b
3:
  plus(P,64)
  plus(K,64)
  minus(R,1)
  cmp R,0
  ne 1b
Lelement_init:
  ld32(r,S,Elements)
  cmp R,0
  eq Ldata_init
  ld(P,S,AtElements)
  ld(K,J,AtElements)
1:
  ld(B,P,0)
  ld32(c,P,8)
  mov D,B
  ld(T,S,ElementPool)
  minus(D,T)
  plus_at D,J,AtItems
  st(D,K,0)
  st(C,K,8)
  cmp C,0
  eq 4f
2:
  ld(A,B,0)
  cmp A,MaxFuncs
  hi 5f
  minus(A,1)
  shlq(A,5)
  plus_at A,J,AtFuncs
  jump 3f
5:
  keep(B,C)
  keep(D,D)
  invoke(Lexpr_run)
  take(D,E)
  take(B,C)
3:
  st(A,D,0)
  plus(B,8)
  plus(D,8)
  minus(C,1)
  cmp C,0
  ne 2b
4:
  ld(A,P,16)
  cmp A,-1
  eq 3f
  ld(B,K,0)
  ld(C,K,8)
  imm(D,0)
  st(D,K,8)
  cmp A,-2
  eq 3f
  ld(A,P,24)
  keep(B,C)
  invoke(Lexpr_run)
  mov D,A
  take(B,C)
  ld(A,P,16)
  shlq(A,6)
  plus_at A,J,AtTables
  ld(A,A,TableInit)
  ld(E,A,TableSize)
  cmp D,E
  hi Ltrap
  minus(E,D)
  cmp C,E
  hi Ltrap
  shlq(C,3)
  shlq(D,3)
  ld(A,A,TableData)
  plus(A,D)
  system(memcpy)
3:
  plus(P,32)
  plus(K,32)
  minus(R,1)
  cmp R,0
  ne 1b
Ldata_init:
  ld32(r,S,DataSeen)
  cmp R,0
  eq Lstart
  ld(P,S,AtSegments)
  ld(K,J,AtSegments)
Lsegment:
  ld(B,P,0)
  ld32(c,P,8)
  ld32(a,P,12)
  cmp A,1
  ne 1f
  st(B,K,0)
  st(C,K,8)
  jump 2f
1:
  ld(A,P,16)
  keep(B,C)
  invoke(Lexpr_run)
  mov D,A
  take(B,C)
  ld32(a,P,12)
  shlq(A,2)
  plus(A,J)
  ld(A,A,MemStates)
  ld32(e,A,Pages)
  shlq(E,16)
  cmp D,E
  hi Ltrap
  minus(E,D)
  cmp C,E
  hi Ltrap
  cmp C,0
  eq 2f
  ld(A,A,Memory)
  plus(A,D)
  system(memcpy)
2:
  plus(P,24)
  plus(K,16)
  minus(R,1)
  cmp R,0
  ne Lsegment
Lstart:
  ld32(b,S,Start)
  cmp B,0
  eq Lsuccess
  minus(B,1)
  mov arg0,J
  jump Lcall_index

Lwasm_new_instance:
  entry
  ld(A,A,32)
  keep(A,A)
  imm(C,0)
  keep(C,B)
  mov R,SP
  mov A,S
  ld(B,R,24)
  system(js_wasm_instance)
  cmp A,0
  eq Lthrow_limit
  st(A,R,16)
  ld(B,R,24)
  ld(B,B,AtImports)
  st(B,R,0)
  imm(B,WasmGcMarker)
  invoke(Lwasm_cell)
  ld(B,R,16)
  st(C,B,VmAnchor)
Lwasm_imports:
  ld(B,R,0)
  ld(C,R,24)
  ld(E,C,ImportCount)
  low32 E
  mov G,E
  shlq(G,1)
  plus(E,G)
  shlq(E,4)
  plus_at E,C,AtImports
  cmp B,E
  eq Lwasm_defined_memories
  ld(A,B,32)
  shrq(A,32)
  cmp A,0
  eq 1f
  ld(H,B,40)
  cmp A,14
  ne Lwasm_bind_function
  keep(C,H)
  plus(B,16)
  invoke(Lwasm_name)
  take(C,H)
  imm(A,StrTag)
  bits(A,B)
  jump Lwasm_import_global
1:
  keep(C,B)
  ld(A,R,8)
  invoke(Lrequire_object)
  keep(A,A)
  invoke(Lwasm_name)
  take(C,D)
  imm(E,StrTag)
  bits(B,E)
  invoke(Llookup)
  invoke(Lrequire_object)
  keep(A,A)
  ld(B,SP,24)
  plus(B,16)
  invoke(Lwasm_name)
  take(C,D)
  imm(E,StrTag)
  bits(B,E)
  invoke(Llookup)
  take(C,D)
  ld(G,D,32)
  ld(H,D,40)
  cmp G,0
  eq Lwasm_import_function
  cmp G,4
  eq Lwasm_import_tag
  cmp G,1
  eq Lwasm_import_table
  cmp G,3
  eq Lwasm_import_global
  mov G,H
  shlq(G,6)
  plus(C,MemSpecs)
  plus(C,G)
  imm(E,ObjTag)
  cmp A,E
  lo Lwasm_link_error
  untag A
  ld(B,A,8)
  cmp B,WasmMemory
  ne Lwasm_link_error
  ld(G,A,32)
  ld(A,G,MemRecord)
  ld(B,A,Shared)
  ld(D,C,Shared)
  cmp B,D
  ne Lwasm_link_error
  ld(B,A,Memory64)
  ld(D,C,Memory64)
  cmp B,D
  ne Lwasm_link_error
  ld(B,A,Pages)
  ld(D,C,Pages)
  mov E,B
  mov F,D
  low32 E
  low32 F
  cmp E,F
  lo Lwasm_link_error
  ld(E,C,MemBound)
  cmp E,0
  eq 3f
  ld(F,A,MemBound)
  cmp F,0
  eq Lwasm_link_error
  cmp F,E
  hi Lwasm_link_error
3:
  ld(B,R,16)
  shlq(H,3)
  ld(C,B,AtMemories)
  plus(C,H)
  st(G,C,0)
  plus(B,H)
  st(A,B,MemStates)
Lwasm_import_next:
  ld(B,R,0)
  plus(B,48)
  st(B,R,0)
  jump Lwasm_imports

Lwasm_import_function:
  keep(A,H)
  invoke(Lcallable)
  ne Lwasm_link_error
  take(A,H)
  imm(B,FnTag)
  cmp A,B
  lo Lwasm_bind_function
  mov B,A
  untag B
  ld(D,B,32)
  ld(B,B,8)
  ld(E,B,ENTRY_PC)
  addr(F,Lwasm_call)
  cmp E,F
  ne Lwasm_bind_function
  keep(A,H)
  ld(B,B,WASM_SIGNATURE)
  ld(E,D,Module)
  minus(B,E)
  minus(B,VmTypes)
  shrq(B,5)
  plus(B,1)
  shlq(B,8)
  mov C,H
  shlq(C,FuncShift)
  ld(E,R,24)
  plus_at C,E,AtFuncs
  ld(C,C,0)
  minus(C,E)
  minus(C,VmTypes)
  shrq(C,5)
  plus(C,1)
  shlq(C,8)
  ld(A,R,16)
  imm(E,0)
  system(js_wasm_matches)
  cmp A,0
  eq Lwasm_link_error
  take(A,H)
  // Imported Wasm functions keep their original identity and guest ABI.
  mov C,H
  shlq(C,5)
  ld(D,R,16)
  plus_at C,D,AtFuncs
  st(A,C,16)
  untag A
  ld(B,A,8)
  ld(A,A,32)
  ld(B,B,WASM_INDEX)
  st(A,C,0)
  st(B,C,8)
  mov A,C
Lwasm_bind_function:
  ld(B,R,16)
  mov C,H
  shlq(C,BindShift)
  plus_at C,B,AtBindings
  st(A,C,BindTarget)
  ld(D,R,24)
  shlq(H,FuncShift)
  plus_at H,D,AtFuncs
  ld(A,H,FuncType)
  st(A,C,BindType)
  ld32(e,A,12)
  ld32(f,A,28)
  cmp E,F
  hs 1f
  mov E,F
1:
  shlq(E,3)
  st(E,C,BindBytes)
#ifdef __aarch64__
  // The checks of Ldispatch_target that cannot change.
  ldr x9,[C,BindTarget]
  eor x9,x9,FUNCTION_TAG
  sub x10,x9,S
  cmp x10,x24
  b.HS 1f
  ldr x9,[x9,8]
  sub x9,x9,S
  cmp x9,STRINGS
  b.LO 1f
  cmp x9,SCRIPT_SIZE
  b.HS 1f
  mov w9,1
  str w9,[C,BindLocal]
1:
#endif
  minus(A,D)
  minus(A,VmTypes)
  plus_at A,D,AtStubs
  ld(A,A,StubOut)
  st(A,C,BindOut)
  jump Lwasm_import_next

Lwasm_import_table:
  imm(E,ObjTag)
  cmp A,E
  lo Lwasm_link_error
  untag A
  ld(B,A,8)
  cmp B,WasmTable
  ne Lwasm_link_error
  ld(A,A,32)
  shlq(H,6)
  ld(C,C,AtTables)
  plus(C,H)
  keep(A,C)
  keep(H,H)
  ld(B,A,TableType)
  ld(C,C,TableType)
  ld(D,A,TableInstance)
  ld(A,R,16)
  imm(E,1)
  system(js_wasm_matches)
  cmp A,0
  eq Lwasm_link_error
  take(H,A)
  take(A,C)
  byte(e,C,Table64)
  byte(f,A,Table64)
  cmp E,F
  ne Lwasm_link_error
  ld(E,C,TableSize)
  ld(F,A,TableSize)
  cmp E,F
  hi Lwasm_link_error
  byte(e,C,TableBound)
  byte(f,A,TableBound)
  cmp E,F
  hi Lwasm_link_error
  ld(E,C,TableMax)
  ld(F,A,TableMax)
  cmp E,F
  lo Lwasm_link_error
  ld(B,R,16)
  ld(B,B,AtTables)
  plus(B,H)
  st(A,B,TableInit)
  jump Lwasm_import_next

Lwasm_import_global:
  mov B,H
  shlq(B,3)
  ld(C,C,AtGlobalTypes)
  plus(C,B)
  ld(C,C,0)
  imm(E,ObjTag)
  cmp A,E
  lo 1f
  mov E,A
  untag E
  ld(F,E,8)
  cmp F,WasmGlobal
  ne 1f
  ld(E,E,32)
  ld(F,E,8)
  mov G,C
  shrq(G,32)
  cmp F,G
  ne Lwasm_link_error
  keep(A,H)
  keep(E,B)
  ld(B,E,0)
  ld(D,E,16)
  low32 C
  mov E,F
  ld(A,R,16)
  system(js_wasm_matches)
  cmp A,0
  eq Lwasm_link_error
  take(E,B)
  take(A,H)
  ld(C,R,16)
  ld(C,C,AtGlobalObjects)
  plus(C,B)
  st(A,C,0)
  ld(A,E,24)
  jump 2f
1:
  mov B,C
  shrq(B,32)
  cmp B,0
  ne Lwasm_link_error
  mov B,C
  mask(B,127)
  cmp B,0x7b
  lo 3f
  eq Lwasm_link_error
  cmp B,126
  eq 4f
  imm(B,Tag)
  cmp A,B
  hs Lwasm_link_error
  jump 3f
4:
  big_test A,B
  ne Lwasm_link_error
3:
  keep(A,H)
  keep(C,R)
  imm(B,32)
  invoke(Lzero_cell)
  minus(SP,80)
  mov R,SP
  st(A,R,0)
  imm(B,1)
  st(B,R,TYPED_COUNT)
  ld(B,R,88)
  ld(D,B,16)
  ld(A,R,80)
  mov F,R
  plus(F,96)
  mov B,A
  mask(B,127)
  cmp B,0x7b
  hs 5f
  invoke(Lwasm_store_ref)
  jz(B,Lwasm_link_error)
  jump 6f
5:
  invoke(Lwasm_store)
6:
  ld(A,R,0)
  plus(SP,80)
  take(C,R)
  take(B,H)
  st(B,A,0)
2:
  ld(B,R,16)
  shlq(H,4)
  plus(B,VmGlobals)
  plus(B,H)
  st(A,B,0)
  jump Lwasm_import_next

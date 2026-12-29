Lwasm_defined_memories:
  imm(G,0)
1:
  ld(B,R,24)
  ld(E,B,HasMemory)
  low32 E
  cmp G,E
  eq Lwasm_init
  ld(C,R,16)
  mov D,G
  shlq(D,3)
  plus(C,D)
  ld(A,C,MemStates)
  cmp A,0
  ne 2f
  keep(C,G)
  mov A,G
  shlq(A,6)
  plus(A,B)
  plus(A,MemSpecs)
  invoke(Lwasm_alloc_memory)
  take(C,G)
  ld(B,A,MemRecord)
  st(B,C,MemStates)
  ld(B,R,16)
  ld(B,B,AtMemories)
  mov D,G
  shlq(D,3)
  plus(B,D)
  st(A,B,0)
2:
  plus(G,1)
  jump 1b
Lwasm_init:
  plus(SP,16)
  ld(A,SP,0)
  ld(B,SP,8)
  keep(BP,J)
  keep(K,P)
  mov C,SP
  st(C,A,VmCaller)
  system(js_wasm_init)
  plus(SP,32)
  cmp A,0
  ld(A,SP,0)
  ne Lwasm_thrown
  ld(B,SP,8)
  ld(D,B,ExportCount)
  low32 D
  keep(B,D)
  mov R,SP
  invoke(Lnew_object)
  st(C,R,0)
  literal Tag+1
  st(A,C,PROTO)

  // Walk the parser's slots in declaration order. Aliases share a closure.
Lwasm_export:
  ld(D,R,8)
  cmp D,0
  eq Lwasm_ready
  mov E,D
  minus(D,1)
  st(D,R,8)
  shlq(E,3)
  ld(B,R,24)
  ld(B,B,AtExports)
  plus(B,E)
  ld(B,B,0)
  ld(G,B,8)
  mov F,G
  shrq(F,32)
  invoke(Lwasm_name)
  keep(B,F)
  mov D,F
  shrq(D,24)
  cmp D,0
  eq 1f
  mask(F,0xffffff)
  cmp D,1
  eq 2f
  cmp D,3
  eq 3f
  cmp D,4
  ne 5f
  ld(A,R,16)
  invoke(Lwasm_tag_object)
  jump 4f
5:
  shlq(F,3)
  ld(A,R,16)
  ld(A,A,AtMemories)
  ld(A,A,F)
  invoke(Lwasm_memory_object)
  jump 4f
2:
  ld(A,R,16)
  shlq(F,6)
  ld(A,A,AtTables)
  plus(A,F)
  ld(A,A,TableInit)
  invoke(Lwasm_table_object)
  jump 4f
3:
  ld(A,R,16)
  invoke(Lwasm_global_object)
  jump 4f
1:
  ld(A,R,16)
  invoke(Lwasm_function)
4:
  take(B,F)
  ld(C,R,0)
  invoke(Ladd_property)
  imm(E,ENUMERABLE)
  st(E,D,24)
  jump Lwasm_export

Lwasm_function:
  entry
  mov R,A
  ld(E,A,AtFuncs)
  mov D,F
  shlq(D,5)
  plus(E,D)
  ld(A,E,16)
  cmp A,0
  ne 4f
  keep(E,F)
  mov A,F
  invoke(Llength_number_value)
  invoke(Lto_text)
  keep(A,A)
  imm(B,WASM_FN_SIZE)
  invoke(Lzero_cell)
  take(B,D)
  st(B,A,FN_NAME)
  addr(B,Lwasm_call)
  st(B,A,ENTRY_PC)
  imm(B,STRICT_FN)
  plus(B,METHOD)
  st(B,A,FLAGS)
  ld(F,SP,8)
  st(F,A,WASM_INDEX)
  ld(B,R,VmAnchor)
  st(B,A,WASM_ANCHOR)
  shlq(F,FuncShift)
  ld(B,R,Module)
  ld(B,B,AtFuncs)
  plus(B,F)
  ld(B,B,0)
  st(B,A,WASM_SIGNATURE)
  ld(D,R,Module)
  mov C,B
  minus(C,D)
  minus(C,VmTypes)
  plus_at C,D,AtStubs
  ld(D,C,StubIn)
  cmp D,0
  eq 1f
  st(C,A,WASM_STUBS)
#ifdef __aarch64__
  // StubHeld is the upper half of x9. Numbers need no root, and 1 stands for several results.
  ldr x9,[C,StubResult]
  lsr x10,x9,32
  cmp x9,1
  ccmp x10,0,0,NE
  b.NE 1f
  stp D,xzr,[A,WASM_PLAIN]
  str x9,[A,WASM_RESULT]
  ldr D,[R,Module]
  ldr D,[D,AtFuncs]
  add D,D,F
  ldr D,[D,FuncEntry]
  str D,[A,WASM_ENTRY]
#endif
1:
  // JS cannot pass or receive v128, exnref and noexn.
  mov D,B
  imm(E,2)
2:
  ld(G,D,0)
  ld32(h,D,8)
3:
  jz(H,6f)
  ld32(c,G,0)
  mask(C,127)
  plus(G,4)
  minus(H,1)
  cmp C,V128
  eq 5f
  cmp C,0x69
  eq 5f
  cmp C,0x74
  ne 3b
5:
  st(E,A,WASM_OPAQUE)
6:
  plus(D,16)
  minus(E,1)
  jnz(E,2b)
  ld(B,B,8)
  low32 B
  st(B,A,ARITY)
  shlq(B,3)
  plus(B,FIRST_SLOT+15)
  mask(B,-16)
  st(B,A,FRAME_SIZE)
  invoke(Lclosure)
  st(R,B,32)
  take(E,F)
  st(A,E,16)
4:
  leave

Lwasm_ready:
  take(C,D)
  plus(SP,16)
  imm(A,1)
  st(A,C,NONEXT)
  imm(A,ObjTag)
  bits(A,C)
  imm(B,WasmInstance)
  invoke(Lwasm_wrap)
  leave

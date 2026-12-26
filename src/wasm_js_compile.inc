// Memory outside the JS heap also calls for a collection.
// Clobbers: A, B, C, D, E, F, G, H, T
Lwasm_collect:
  ld(A,S,WASM_STATE)
  cmp A,0
  eq 1f
  ld(B,A,MapCharge)
  ld(E,A,MapBudget)
  cmp B,E
  ls 1f
  imm(B,0)
  st(B,A,MapCharge)
  jump Lcollect
1:
  ret

// Compile the exact byte range of a BufferSource. Only instantiation runs start.
Lwasm_load:
  entry
  mov R,C
  cmp F,0
  eq Lthrow_wasm_type
  keep(D,F)
  invoke(Lwasm_collect)
  take(D,F)
  ld(A,D,-16)
  cmp R,WasmTag
  eq Lwasm_tag_new
  cmp R,WasmException
  eq Lwasm_exception_new
  cmp R,WasmTable
  eq Lwasm_table_new
  cmp R,WasmGlobal
  eq Lwasm_global_new
  cmp R,WasmMemory
  ne 1f
  invoke(Lwasm_memory_new)
  leave
1:
  mov H,D
  invoke(Lrequire_object)
  untag A
  ld(B,A,8)
  cmp R,WasmInstance
  eq 1f
  cmp R,WasmInstantiate
  ne 2f
1:
  imm(E,Tag)
  cmp F,2
  lo 1f
  ld(E,H,-32)
  imm(G,Tag)
  cmp E,G
  eq 1f
  keep(A,B)
  mov A,E
  invoke(Lis_object)
  take(A,B)
  lo Lthrow_wasm_type
1:
  keep(E,E)
  cmp B,WasmModule
  eq Lwasm_instance
  cmp R,WasmInstance
  eq Lthrow_wasm_type
2:
  keep(A,B)
  imm(A,Tag)
  cmp R,WasmInstantiate
  ne 3f
  cmp F,3
  lo 4f
  ld(A,H,-48)
  jump 4f
3:
  cmp F,2
  lo 4f
  ld(A,H,-32)
4:
  invoke(Lwasm_options)
  take(A,B)
  keep(E,F)
  cmp B,BufferMarker
  ne 1f
  // A detached source has no bytes.
  imm(C,0)
  ld(E,A,TB_FLAGS)
  mask(E,2)
  cmp E,0
  ne 2f
  ld(B,A,TB_DATA)
  ld(C,A,TB_SIZE)
  jump 2f
1:
  cmp B,TypedMarker
  eq 1f
  cmp B,ViewMarker
  ne Lthrow_wasm_type
1:
  imm(C,0)
  byte(e,A,TYPED_BAD)
  cmp E,0
  ne 2f
  mov D,A
  ld(A,D,TYPED_KIND)
  invoke(Ltyped_size)
  ld(C,D,TYPED_COUNT)
  product C,A
  ld(B,D,TYPED_DATA)
2:
  mov A,S
  mov E,SP
  keep(B,C)
  mov D,SP
  cmp R,WasmValidate
  ne 1f
  imm(D,0)
1:
  system(js_wasm_compile)
  take(B,C)
  plus(SP,16)
  cmp R,WasmValidate
  ne 1f
  cmp A,0
  eq Lreturn_true
  jump Lreturn_false
1:
  cmp A,0
  eq 1f
  addr(A,Ltext_wasm_module)
  imm(B,WasmCompileError)
  jump Lraise_error
1:
  mov A,B
  imm(B,WasmModule)
  invoke(Lwasm_wrap)
  cmp R,WasmInstantiate
  ne Lreturn_value
  take(B,C)
  keep(A,A)
  untag A
  invoke(Lwasm_new_instance)
  keep(A,A)
  invoke(Lnew_object)
  mov R,A
  ld(A,SP,16)
  addr(B,Lwasm_module_key)
  invoke(Ladd_property)
  take(A,B)
  addr(B,Lwasm_instance_key)
  invoke(Ladd_property)
  plus(SP,16)
  mov A,R
  leave

Lwasm_instance:
  take(B,C)
  invoke(Lwasm_new_instance)
  leave

Lwasm_wrap:
  entry
  keep(A,B)
  imm(C,Tag)
  plus(C,B)
  string_key Lproto_key
  invoke(Llookup)
  mov R,A
  take(A,B)
  invoke(Lwasm_cell)
  st(R,C,PROTO)
  leave

Lwasm_runtime_error:
  addr(A,Ltext_wasm_trap)
  imm(B,WasmRuntimeError)
  jump Lraise_trap

Lwasm_link_error:
  addr(A,Ltext_wasm_link)
  imm(B,WasmLinkError)
  jump Lraise_error

Lwasm_name:
  ld(G,B,8)
  low32 G
  ld(B,B,0)
  // JS strings encode embedded NUL as the two-byte sequence C0 80.
  ld(D,S,HEAP)
  mov C,D
  plus(C,G)
  plus(C,G)
  mov E,S
  plus(E,SCRIPT_SIZE)
  cmp C,E
  hs Lthrow_limit
  mov H,D
1:
  cmp G,0
  eq 3f
  byte(a,B,0)
  plus(B,1)
  cmp A,0
  ne 2f
  imm(A,192)
  put(a,D,0)
  plus(D,1)
  imm(A,128)
2:
  put(a,D,0)
  plus(D,1)
  minus(G,1)
  jump 1b
3:
  put(g,D,0)
  plus(D,1)
  st(D,S,HEAP)
  mov A,H
  entry
  invoke(Lpool_string)
  mov B,A
  leave

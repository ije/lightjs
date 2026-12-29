  js_text Lwasm_table_tag,"WebAssembly.Table"
  js_text Lwasm_global_tag,"WebAssembly.Global"
  js_text Lwasm_element,"element"
  js_text Lwasm_mutable,"mutable"
Lwasm_value_names:
  .byte 127
  .asciz "i32"
  .byte 126
  .asciz "i64"
  .byte 125
  .asciz "f32"
  .byte 124
  .asciz "f64"
  .byte 112
  .asciz "anyfunc"
  .byte 111
  .asciz "externref"
  .byte 110
  .asciz "anyref"
  .byte 109
  .asciz "eqref"
  .byte 108
  .asciz "i31ref"
  .byte 107
  .asciz "structref"
  .byte 106
  .asciz "arrayref"
  .byte 0
.p2align 2
// ToString for descriptor strings.
Lwasm_text:
  entry
  imm(B,2)
  invoke(Lto_primitive)
  invoke(Lis_symbol)
  eq Lthrow_wasm_type
  invoke(Lto_text)
  untag A
  leave

Lwasm_type_name:
  entry
  invoke(Llookup)
  invoke(Lwasm_type_string)
  leave
Lwasm_type_string:
  entry
  invoke(Lwasm_text)
  addr(R,Lwasm_value_names)
1:
  keep(A,A)
  mov B,R
  plus(B,1)
  system(strcmp)
  mov C,A
  take(A,D)
  cmp C,0
  eq 3f
2:
  plus(R,1)
  byte(b,R,0)
  cmp B,0
  ne 2b
  plus(R,1)
  byte(b,R,0)
  cmp B,0
  eq Lthrow_wasm_type
  jump 1b
3:
  byte(a,R,0)
  leave

Lwasm_table_new:
Lwasm_global_new:
  imm(B,Tag)
  cmp F,2
  lo 1f
  ld(B,D,-32)
1:
  keep(B,F)
  keep(A,R)
  invoke(Lrequire_object)
  mov C,A
  cmp R,WasmTable
  mov R,SP
  eq Lwasm_table_descriptor
  string_key Lwasm_mutable
  invoke(Llookup)
  invoke(Lis_truthy)
  keep(A,A)
  ld(C,R,0)
  string_key Ldata_key
  invoke(Lwasm_type_name)
  st(A,R,8)
  imm(B,GLOBAL_BYTES)
  cmp A,0x7b
  hs 1f
  // The guest collector looks for references in mappings only.
  mov A,S
  imm(C,MAP_GLOBAL)
  imm(D,0)
  system(js_wasm_alloc)
  cmp A,0
  eq Lthrow_limit
  jump 2f
1:
  allocate KIND_UNKNOWN,Lzero_cell
2:
  take(B,C)
  st(B,A,8)
  ld(B,R,8)
  st(B,A,0)
  mov C,A
  plus(C,GlobalValue)
  st(C,A,24)
  st(A,R,0)
  ld(C,R,16)
  imm(D,Tag)
  cmp C,D
  ne 1f
  cmp B,0x7b
  hs 2f
  cmp B,0x6f
  eq 1f
  ld(D,R,24)
  cmp D,2
  hs 1f
  plus(C,1)
1:
  invoke(Lwasm_set_global)
2:
  ld(A,R,0)
  plus(SP,32)
  imm(B,WasmGlobal)
  invoke(Lwasm_wrap)
  imm(B,GLOBAL_BYTES)
  st(B,C,WASM_BYTES)
  leave

// Export aliases share one wrapper and point directly at the guest slot.
Lwasm_global_object:
  entry
  mov R,A
  shlq(F,3)
  ld(E,A,AtGlobalObjects)
  plus(E,F)
  ld(A,E,0)
  cmp A,0
  ne Lreturn_value
  keep(E,F)
  imm(B,GLOBAL_BYTES)
  allocate KIND_UNKNOWN,Lzero_cell
  ld(F,SP,8)
  ld(B,R,Module)
  ld(B,B,AtGlobalTypes)
  plus(B,F)
  ld(B,B,0)
  mov C,B
  low32 C
  shrq(B,32)
  st(C,A,0)
  st(B,A,8)
  st(R,A,16)
  ld(C,R,Module)
  ld(C,C,ImportGlobals)
  low32 C
  shlq(C,3)
  cmp F,C
  hs 1f
  shlq(F,1)
  plus(F,VmGlobals)
  plus(F,R)
  ld(F,F,0)
  jump 2f
1:
  shlq(F,1)
  plus(F,VmGlobals)
  plus(F,R)
2:
  st(F,A,24)
  imm(B,WasmGlobal)
  invoke(Lwasm_wrap)
  imm(B,GLOBAL_BYTES)
  st(B,C,WASM_BYTES)
  take(E,F)
  st(A,E,0)
  leave

Lwasm_global_method:
  mov G,D
  invoke(Lrequire_object)
  untag A
  ld(B,A,8)
  cmp B,WasmGlobal
  ne Lthrow_wasm_type
  ld(A,A,32)
  cmp C,WasmGlobalSet
  ne 1f
  ld(B,A,8)
  cmp B,0
  eq Lthrow_wasm_type
  cmp F,0
  eq Lthrow_wasm_type
  ld(C,G,-16)
  invoke(Lwasm_set_global)
  jump Lreturn_undefined
1:
  minus(SP,80)
  mov R,SP
  ld(B,A,24)
  st(B,R,TYPED_DATA)
  ld(D,A,16)
  ld(A,A,0)
  invoke(Lwasm_load_value)
  plus(SP,80)
  leave

Lwasm_set_global:
  entry
  keep(C,A)
  minus(SP,80)
  mov R,SP
  imm(B,1)
  st(B,R,TYPED_COUNT)
  mov F,R
  plus(F,80)
  ld(D,A,16)
  ld(A,A,0)
  invoke(Lwasm_store)
  plus(SP,80)
  take(B,A)
  ld(C,A,24)
  st(B,C,0)
  leave

Lwasm_table_descriptor:
  // An undefined initial value counts as missing.
  ld(A,R,16)
  imm(B,Tag)
  cmp A,B
  ne 1f
  imm(A,0)
  st(A,R,24)
1:
  string_key Lwasm_element
  invoke(Lwasm_type_name)
  cmp A,0x70
  hi Lthrow_wasm_type
  st(A,R,8)
  ld(C,R,0)
  invoke(Lwasm_address_type)
  keep(A,A)
  ld(C,R,0)
  string_key Lwasm_initial
  invoke(Llookup)
  ld(B,SP,0)
  invoke(Lwasm_table_index)
  st(A,SP,8)
  ld(C,R,0)
  string_key Lwasm_maximum
  invoke(Llookup)
  imm(B,Tag)
  cmp A,B
  eq 1f
  ld(B,SP,0)
  invoke(Lwasm_table_index)
  ld(B,SP,0)
  imm(C,1)
  shlq(C,32)
  bits(B,C)
  st(B,SP,0)
  jump 2f
1:
  imm(A,-1)
2:
  ld(B,SP,8)
  cmp B,A
  hi Lthrow_wasm_range
  imm32 C,MaxTableEntries
  cmp B,C
  hi Lthrow_wasm_range
  mov B,A
  cmp B,C
  ls 3f
  mov B,C
3:
  shlq(B,3)
  plus(B,64)
  keep(A,A)
  mov A,S
  imm(C,MAP_TABLE)
  ld(D,SP,24)
  shlq(D,3)
  system(js_wasm_alloc)
  cmp A,0
  eq Lthrow_wasm_range
  take(B,C)
  st(B,A,TableMax)
  take(B,C)
  st(B,A,Table64)
  st(C,A,TableSize)
  ld(B,R,8)
  st(B,A,TableType)
  mov C,A
  plus(C,64)
  st(C,A,TableData)
  st(A,R,0)
  invoke(Lwasm_table_arg)
  ld(B,R,0)
  ld(C,B,TableSize)
  ld(B,B,TableData)
  invoke(Lwasm_table_fill)
  ld(A,R,0)
  plus(SP,32)
  invoke(Lwasm_table_object)
  leave

Lwasm_table_object:
  entry
  mov R,A
  ld(A,R,TableObject)
  cmp A,0
  ne Lreturn_value
  mov A,R
  imm(B,WasmTable)
  invoke(Lwasm_wrap)
  st(A,R,TableObject)
  leave

Lwasm_table_index:
  entry
  cmp B,0
  eq 1f
  invoke(Lwasm_u64)
  leave
1:
  invoke(Lto_number)
  mov B,A
  shlq(B,1)
  imm(C,0xffe0000000000000)
  cmp B,C
  hs Lthrow_wasm_type
  invoke(Larray_integer)
  mov B,A
  shrq(B,32)
  cmp B,0
  ne Lthrow_wasm_type
  leave

Lwasm_table_method:
  mov G,D
  invoke(Lrequire_object)
  untag A
  ld(B,A,8)
  cmp B,WasmTable
  ne Lthrow_wasm_type
  ld(A,A,32)
  cmp C,WasmTableLength
  ne 1f
  byte(b,A,Table64)
  ld(A,A,TableSize)
  jump Lwasm_index_result
1:
  cmp F,0
  eq Lthrow_wasm_type
  imm(B,Tag)
  cmp F,2
  lo 2f
  ld(B,G,-32)
2:
  keep(B,F)
  keep(A,C)
  mov R,SP
  byte(b,A,Table64)
  ld(A,G,-16)
  invoke(Lwasm_table_index)
  ld(B,R,8)
  ld(E,R,0)
  cmp B,WasmTableGrow
  eq 3f
  ld(C,E,TableSize)
  cmp A,C
  hs Lthrow_wasm_range
  shlq(A,3)
  ld(F,E,TableData)
  plus(F,A)
  cmp B,WasmTableGet
  ne 2f
  ld(A,F,0)
  ld(D,E,TableInstance)
  ld(B,E,TableType)
  plus(SP,32)
  invoke(Lwasm_ref_out)
  leave
2:
  st(F,R,8)
  invoke(Lwasm_table_arg)
  ld(F,R,8)
  st(A,F,0)
  plus(SP,32)
  jump Lreturn_undefined
3:
  st(A,R,8)
  invoke(Lwasm_table_arg)
  ld(E,R,0)
  ld(C,R,8)
  ld(F,E,TableSize)
  ld(B,E,TableMax)
  minus(B,F)
  cmp C,B
  hi Lthrow_wasm_range
  mov B,C
  plus(B,F)
  imm32 D,MaxTableEntries
  cmp B,D
  hi Lthrow_wasm_range
  st(B,E,TableSize)
  ld(D,S,WASM_STATE)
  ld(B,D,MapCharge)
  shlq(C,3)
  plus(B,C)
  shrq(C,3)
  st(B,D,MapCharge)
  ld(B,E,TableData)
  shlq(F,3)
  plus(B,F)
  invoke(Lwasm_table_fill)
  shrq(F,3)
  byte(b,E,Table64)
  mov A,F
  plus(SP,32)
  jump Lwasm_index_result

Lwasm_table_arg:
  ld(E,R,0)
  ld(D,E,TableInstance)
  ld(B,E,TableType)
  ld(A,R,16)
  ld(C,R,24)
  cmp C,2
  hs Lwasm_ref_in
  cmp B,0x6f
  eq Lwasm_ref_in
  plus(A,1)
  jump Lwasm_ref_in

Lwasm_table_fill:
  cmp C,0
  eq 2f
1:
  st(A,B,0)
  plus(B,8)
  minus(C,1)
  cmp C,0
  ne 1b
2:
  ret

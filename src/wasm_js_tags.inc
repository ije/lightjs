  js_text Lwasm_tag_tag,"WebAssembly.Tag"
  js_text Lwasm_exception_tag,"WebAssembly.Exception"
  js_text Lwasm_parameters,"parameters"
  js_text Lwasm_is_key,"is"
  js_text Lwasm_arg_key,"getArg"
.p2align 2

Lwasm_tag_new:
  invoke(Lrequire_object)
  mov C,A
  string_key Lwasm_parameters
  invoke(Llookup)
  keep(A,A)
  invoke(Lwasm_list_length)
  cmp A,MaxSignature
  hi Lthrow_wasm_type
  keep(A,A)
  mov R,SP
  mov B,A
  shlq(B,2)
  plus(B,TAG_TYPES+7)
  mask(B,-8)
  allocate KIND_UNKNOWN,Lzero_cell
  st(A,R,8)
  ld(B,R,0)
  st(B,A,8)
  mov C,A
  plus(C,TAG_TYPES)
  st(C,A,0)
  imm(A,0)
1:
  ld(B,R,0)
  cmp A,B
  eq 2f
  keep(A,A)
  invoke(Llength_number_value)
  ld(B,R,16)
  imm(C,At)
  invoke(Lbinary)
  invoke(Lwasm_type_string)
  take(B,D)
  ld(C,R,8)
  mov D,B
  shlq(D,2)
  plus(C,D)
#ifdef __aarch64__
  str w0,[C,TAG_TYPES]
#else
  mov [C+TAG_TYPES],eax
#endif
  mov A,B
  plus(A,1)
  jump 1b
2:
  ld(A,R,8)
  plus(SP,32)
  imm(B,WasmTag)
  invoke(Lwasm_wrap)
  leave

Lwasm_list_length:
  entry
  string_key Llength_name
  mov C,A
  mov A,B
  mov B,C
  imm(C,At)
  invoke(Lbinary)
  imm(B,0)
  invoke(Lwasm_table_index)
  leave

Lwasm_import_tag:
  imm(B,ObjTag)
  cmp A,B
  lo Lwasm_link_error
  mov B,A
  untag B
  ld(E,B,8)
  cmp E,WasmTag
  ne Lwasm_link_error
  ld(B,B,32)
  shlq(H,3)
  ld(C,C,AtTags)
  plus(C,H)
  ld(C,C,0)
  ld(D,B,16)
  cmp D,0
  eq 3f
  cmp D,1
  ne 4f
  mov E,H
  shrq(E,3)
  plus(E,1)
  ld(D,R,16)
  st(E,D,VmJsTag)
  jump 3f
4:
  ld(E,R,24)
  minus(C,E)
  minus(C,VmTypes)
  shrq(C,2)
  plus_at C,E,AtTypeIds
  ld32(c,C,TypeId)
  cmp C,D
  ne Lwasm_link_error
  jump 2f
3:
  ld(D,B,8)
  ld(E,C,8)
  low32 D
  low32 E
  cmp D,E
  ne Lwasm_link_error
  ld(B,B,0)
  ld(C,C,0)
  shlq(D,2)
1:
  cmp D,0
  eq 2f
  minus(D,1)
  byte(e,B,D)
  byte(f,C,D)
  cmp E,F
  ne Lwasm_link_error
  jump 1b
2:
  ld(B,R,16)
  ld(B,B,AtTagObjects)
  plus(B,H)
  st(A,B,0)
  jump Lwasm_import_next

Lwasm_tag_object:
  entry
  mov R,A
  mov D,A
  shlq(F,3)
  ld(R,R,AtTagObjects)
  plus(R,F)
  ld(B,A,Module)
  ld(A,R,0)
  cmp A,0
  ne Lreturn_value
  keep(D,D)
  mov E,B
  ld(B,B,AtTags)
  plus(B,F)
  ld(B,B,0)
  keep(B,E)
  imm(B,TAG_TYPES)
  allocate KIND_UNKNOWN,Lzero_cell
  take(B,E)
  ld(C,B,0)
  st(C,A,0)
  ld(C,B,8)
  st(C,A,8)
  take(D,F)
  st(D,A,TAG_INSTANCE)
  minus(B,E)
  minus(B,VmTypes)
  shrq(B,2)
  plus_at B,E,AtTypeIds
  ld32(b,B,TypeId)
  st(B,A,16)
  imm(B,WasmTag)
  invoke(Lwasm_wrap)
  // The parameter types belong to the module of the instance.
  imm(B,TAG_TYPES)
  st(B,C,WASM_BYTES)
  st(A,R,0)
  leave

Lwasm_check_tag:
  imm(B,ObjTag)
  cmp A,B
  lo Lthrow_wasm_type
  untag A
  ld(B,A,8)
  cmp B,WasmTag
  ne Lthrow_wasm_type
  ld(A,A,32)
  ret

Lwasm_exception_new:
  cmp F,2
  lo Lthrow_wasm_type
  ld(B,D,-32)
  keep(A,B)
  invoke(Lwasm_check_tag)
  ld(B,A,16)
  cmp B,1
  eq Lthrow_wasm_type
  keep(A,A)
  ld(A,SP,24)
  invoke(Lwasm_list_length)
  ld(B,SP,0)
  ld(B,B,8)
  low32 B
  cmp A,B
  ne Lthrow_wasm_type
  minus(SP,80)
  mov R,SP
  st(A,R,16)
  mov B,A
  shlq(B,3)
  plus(B,24)
  keep(B,B)
  cmp B,32
  hs 1f
  imm(B,32)
1:
  allocate KIND_UNKNOWN,Lzero_cell
  st(A,R,0)
  ld(B,R,96)
  st(B,A,0)
  ld(D,R,80)
  ld(D,D,TAG_INSTANCE)
  st(D,A,16)
  mov B,A
  plus(B,24)
  st(B,A,8)
  // Wrap first, so the collector sees the payload while it is converted.
  imm(B,WasmException)
  invoke(Lwasm_wrap)
  take(B,D)
  st(B,C,WASM_BYTES)
  st(A,R,8)
  imm(A,1)
  st(A,R,TYPED_COUNT)
  imm(A,0)
1:
  ld(B,R,16)
  cmp A,B
  eq 2f
  keep(A,A)
  invoke(Llength_number_value)
  ld(B,R,104)
  imm(C,At)
  invoke(Lbinary)
  keep(A,A)
  ld(B,SP,16)
  shlq(B,2)
  ld(A,R,80)
  ld(D,A,TAG_INSTANCE)
  ld(A,A,0)
  plus(A,B)
  ld(A,A,0)
  low32 A
  mov F,SP
  invoke(Lwasm_store)
  take(B,C)
  take(A,C)
  ld(C,R,0)
  mov D,A
  shlq(D,3)
  plus(C,D)
  st(B,C,24)
  plus(A,1)
  jump 1b
2:
  ld(A,R,8)
  plus(SP,112)
  leave

Lwasm_stopped:
  imm(C,0)
  st(C,A,Thrown)
  jump Linterrupted
Lwasm_thrown:
  interrupted Lwasm_stopped
  mov R,A
  ld(B,A,Thrown)
  cmp B,0
  eq Lwasm_runtime_error
  imm(C,0)
  st(C,A,Thrown)
  cmp B,1
  eq Lthrow_limit
  imm(A,Tag)
  cmp B,A
  mov A,B
  hs Lraise
  // An exception that came from JS or was seen by JS keeps its object.
  ld(A,B,-GcWrapper)
  cmp A,0
  ne Lraise
  ld(F,B,16)
  cmp F,-1
  ne 1f
  ld(A,B,24)
  ld(A,A,8)
  jump Lraise
1:
  mov A,R
  minus(F,1)
  keep(B,B)
  invoke(Lwasm_tag_object)
  mov B,A
  untag B
  ld(B,B,32)
  ld(B,B,16)
  cmp B,1
  ne 2f
  take(B,C)
  ld(A,B,24)
  imm(B,0x6f)
  mov D,R
  invoke(Lwasm_ref_out)
  jump Lraise
2:
  keep(A,A)
  imm(B,32)
  allocate KIND_UNKNOWN,Lzero_cell
  ld(B,SP,0)
  st(B,A,0)
  ld(D,SP,16)
  st(D,A,24)
  plus(D,24)
  st(D,A,8)
  st(R,A,16)
  imm(B,WasmException)
  invoke(Lwasm_wrap)
  imm(B,32)
  st(B,C,WASM_BYTES)
  take(B,C)
  take(R,C)
  invoke(Lwasm_pin)
  jump Lraise

Lwasm_exception_method:
  mov G,D
  invoke(Lrequire_object)
  untag A
  ld(B,A,8)
  cmp B,WasmException
  ne Lthrow_wasm_type
  ld(R,A,32)
  cmp F,0
  eq Lthrow_wasm_type
  ld(A,G,-16)
  mov E,A
  invoke(Lwasm_check_tag)
  ld(B,R,0)
  cmp C,WasmExceptionIs
  ne 1f
  cmp B,E
  eq Lreturn_true
  jump Lreturn_false
1:
  cmp B,E
  ne Lthrow_wasm_type
  cmp F,2
  lo Lthrow_wasm_type
  keep(A,A)
  ld(A,G,-32)
  imm(B,0)
  invoke(Lwasm_table_index)
  take(B,C)
  ld(C,B,8)
  low32 C
  cmp A,C
  hs Lthrow_wasm_range
  ld(B,B,0)
  mov C,A
  shlq(C,2)
  plus(B,C)
  ld(B,B,0)
  low32 B
  ld(C,R,8)
  shlq(A,3)
  plus(C,A)
  ld(D,R,16)
  minus(SP,80)
  mov R,SP
  st(C,R,TYPED_DATA)
  mov A,B
  invoke(Lwasm_load_value)
  plus(SP,80)
  leave

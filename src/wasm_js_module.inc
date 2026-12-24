Lwasm_kind_key: .asciz "kind"
Lwasm_kind_names:
  .byte 5,14,20,27,34
  .asciz "function"
  .asciz "table"
  .asciz "memory"
  .asciz "global"
  .asciz "tag"
.p2align 2
Lwasm_describe:
  cmp F,0
  eq Lthrow_type_error
  mov G,D
  ld(A,G,-16)
  invoke(Lrequire_object)
  untag A
  ld(B,A,8)
  cmp B,WasmModule
  ne Lthrow_type_error
  ld(A,A,32)
  imm(B,0)
  keep(C,B)
  keep(B,A)
  keep(B,B)
  mov R,SP
  cmp C,WasmModuleImports
  eq 1f
  cmp C,WasmModuleExports
  eq 2f
  cmp F,2
  lo Lthrow_type_error
  ld(B,A,CustomFirst)
  st(B,R,0)
  ld(A,G,-32)
  invoke(Lto_text)
  untag A
  st(A,R,40)
  jump Lwasm_custom
1:
  ld(B,A,ImportCount)
  low32 B
  st(B,R,8)
  plus(A,VmImports)
  st(A,R,0)
  jump Lwasm_descriptor
2:
  ld(B,A,ExportCount)
  low32 B
  st(B,R,8)
  shlq(B,3)
  plus(A,VmExports)
  plus(A,B)
  st(A,R,0)
Lwasm_descriptor:
  ld(E,R,8)
  cmp E,0
  eq Lwasm_described
  minus(E,1)
  st(E,R,8)
  ld(G,R,0)
  ld(A,R,32)
  cmp A,WasmModuleImports
  ne 1f
  mov B,G
  plus(G,48)
  st(G,R,0)
  ld(E,B,32)
  shrq(E,32)
  cmp E,0
  ne Lwasm_descriptor
  keep(B,B)
  invoke(Lnew_object)
  ld(B,SP,0)
  keep(A,C)
  invoke(Lwasm_name)
  take(A,C)
  keep(A,C)
  imm(A,StrTag)
  bits(A,B)
  addr(B,Lwasm_module_key)
  invoke(Ladd_property)
  take(A,C)
  take(B,E)
  ld(F,B,32)
  plus(B,16)
  jump 2f
1:
  minus(G,8)
  st(G,R,0)
  invoke(Lnew_object)
  ld(B,R,0)
  ld(B,B,8)
  ld(F,B,8)
  shrq(F,56)
2:
  keep(A,C)
  keep(F,F)
  invoke(Lwasm_name)
  ld(C,SP,24)
  imm(A,StrTag)
  bits(A,B)
  addr(B,Lname_key)
  invoke(Ladd_property)
  take(F,E)
  ld(C,SP,8)
  addr(A,Lwasm_kind_names)
  plus(F,A)
  byte(f,F,0)
  plus(A,F)
  imm(E,StrTag)
  bits(A,E)
  addr(B,Lwasm_kind_key)
  invoke(Ladd_property)
  take(A,B)
  jump Lwasm_describe_add

Lwasm_custom:
  ld(B,R,0)
  cmp B,0
  eq Lwasm_described
  ld(A,B,24)
  st(A,R,0)
  keep(B,B)
  invoke(Lwasm_name)
  mov A,B
  ld(B,R,40)
  system(strcmp)
  take(B,D)
  cmp A,0
  ne Lwasm_custom
  ld(C,B,0)
  ld(A,B,8)
  plus(C,A)
  ld(A,B,16)
  minus(A,C)
  keep(C,A)
  mov B,A
  imm(C,0)
  invoke(Lbuffer_create)
  take(B,D)
  keep(A,A)
  ld(A,C,TB_DATA)
  mov C,D
  system(memcpy)
  take(A,B)
Lwasm_describe_add:
  check_stack
  keep(A,A)
  ld(B,R,16)
  plus(B,1)
  st(B,R,16)
  ld(C,R,32)
  cmp C,WasmCustomSections
  eq Lwasm_custom
  jump Lwasm_descriptor
Lwasm_described:
  ld(A,R,16)
  mov B,SP
  imm(C,ArrayOf)
  invoke(Lunary)
  mov SP,R
  plus(SP,48)
  leave

// A is the normalized type, D the instance, F the JS argument slot.
// Out: B = 0 if the value does not have the reference type
Lwasm_store_ref:
  entry
  keep(F,F)
  mov B,A
  ld(A,F,0)
  invoke(Lwasm_ref_convert)
  take(F,E)
  st(A,F,0)
  leave

// The same for all types. Throws a TypeError if the value can't be converted.
Lwasm_store:
  entry
  mov B,A
  mask(B,127)
  cmp B,0x7b
  lo 1f
  invoke(Lwasm_kind)
  ld(A,F,0)
  imm(B,0)
  st(B,F,0)
  st(F,R,TYPED_DATA)
  mov C,R
  imm(D,0)
  invoke(Ltyped_write)
  leave
1:
  invoke(Lwasm_store_ref)
  jz(B,Lthrow_wasm_type)
  leave

// Return a JS value from the guest slot at TYPED_DATA.
Lwasm_load_value:
  ld(B,R,TYPED_DATA)
  cmp A,0x7f
  ne 1f
  ld32(a,B,0)
#ifdef __aarch64__
  scvtf d0,w0
#else
  cvtsi2sd xmm0,eax
#endif
  jump 2f
1:
  cmp A,0x7c
  ne 3f
#ifdef __aarch64__
  ldr d0,[B]
  fcmp d0,d0
  b.vs 3f
#else
  movsd xmm0,[B]
  ucomisd xmm0,xmm0
  jp 3f
#endif
2:
  fpout(A)
  ret
3:
  cmp A,0x7e
  ne 3f
  entry
  ld(E,B,0)
  imm(F,BigIntView)
  invoke(Lbig_value)
  mov A,E
  leave
3:
  entry
  mov B,A
  mask(B,127)
  cmp B,0x7b
  lo 1f
  invoke(Lwasm_kind)
  mov C,R
  imm(D,0)
  invoke(Ltyped_load)
  mov A,E
  leave
1:
  mov B,A
  ld(A,R,TYPED_DATA)
  ld(A,A,0)
  invoke(Lwasm_ref_out)
  leave

// Find how to convert references of a type.
// In: B = type, D = owning instance
// Out: C = abstract type, 0x70 for functions, or 0 if the type has no JS values
// Clobbers: E
Lwasm_ref_kind:
  mov C,B
  cmp C,256
  lo 1f
  shrq(C,8)
  minus(C,1)
  shlq(C,3)
  ld(E,D,Module)
  plus_at C,E,AtTypeInfo
  byte(c,C,0)
  cmp C,0x60
  ne 2f
  imm(C,0x70)
  ret
1:
  mask(C,127)
  cmp C,0x69
  eq 3f
  cmp C,0x74
  eq 3f
2:
  ret
3:
  imm(C,0)
  ret

// Convert a JS value to a reference, or throw a TypeError.
// In: A = value, B = declared type, D = owning instance
// Out: A = reference
// Clobbers: all others
// Preserves: P, K, J, S, R
Lwasm_ref_in:
  entry
  invoke(Lwasm_ref_convert)
  jz(B,Lthrow_wasm_type)
  leave

// The same without the error.
// Out: A = reference, B = 0 if the value does not have the type
Lwasm_ref_convert:
  entry
  invoke(Lwasm_ref_kind)
  jz(C,7f)
  imm(E,Tag)
  plus(E,1)
  cmp A,E
  ne 1f
  mask(B,128)
  cmp B,0
  ne 7f
  imm(A,0)
  jump 5f
1:
  cmp C,0x70
  ne 2f
  imm(E,FnTag)
  cmp A,E
  lo 7f
  untag A
  ld(E,A,32)
  ld(A,A,8)
  ld(F,A,ENTRY_PC)
  addr(G,Lwasm_call)
  cmp F,G
  ne 7f
  ld(F,A,WASM_INDEX)
  shlq(F,5)
  plus_at F,E,AtFuncs
  cmp B,256
  hs 6f
  mov A,F
  jump 5f
6:
  ld(G,E,Module)
  mov C,B
  ld(B,A,WASM_SIGNATURE)
  minus(B,G)
  minus(B,VmTypes)
  shrq(B,5)
  plus(B,1)
  shlq(B,8)
  mov A,F
  jump Lwasm_match_ref
2:
  mov R,B
  imm(E,ObjTag)
  cmp A,E
  lo 3f
  mov E,A
  untag E
  ld(F,E,8)
  cmp F,WasmGcMarker
  ne 3f
  ld(A,E,WASM_POINTER)
  ld(B,A,0)
  mov E,B
  shrq(E,TypeBits)
  shlq(E,4)
  mask(B,TypeIndexMask)
  plus(B,1)
  shlq(B,8)
  jump 4f
3:
  imm(E,Tag)
  cmp A,E
  hs Lwasm_external
  argfp(A)
#ifdef __aarch64__
  fcvtzs w1,d0
  sbfx B,B,0,31
#else
  cvttsd2si esi,xmm0
  shl B,33
  sar B,33
#endif
  mov E,B
  array_method_number E
  cmp A,E
  ne Lwasm_external
  mov A,B
  shlq(A,1)
  bits(A,1)
  low32 A
  imm(B,0x6c)
  imm(E,0)
4:
  cmp C,0x6f
  eq 5f
  mov C,R
Lwasm_match_ref:
  bits(B,128)
  keep(A,D)
  mov A,D
  mov D,E
  imm(E,0)
  system(js_wasm_matches)
  mov B,A
  take(A,D)
  jz(B,7f)
5:
  imm(B,1)
  leave
7:
  imm(B,0)
  leave

// The guest sees a JS value as a cell that only the JS collector frees.
Lwasm_external:
  cmp C,0x6e
  eq 1f
  cmp C,0x6f
  ne 7b
1:
  invoke(Lwasm_external_box)
  jump 5b
Lwasm_external_box:
  entry
  keep(A,D)
  imm(C,32)
  invoke(Lallocate_cell)
  mov A,C
  imm(C,0x6e)
  st(C,A,0)
  imm(C,0)
  st(C,A,16)
  st(C,A,24)
  take(B,D)
  st(B,A,8)
  leave

// Convert a reference to a JS value, or throw a TypeError if its type has none.
// In: A = reference, B = declared type, D = owning instance
// Out: A = value
// Clobbers: all others
// Preserves: P, K, J, S, R
Lwasm_ref_out:
  entry
  // An object in the guest heap of this script with a declared struct or array type
  cmp B,256
  lo 6f
  ld(C,S,WASM_STATE)
  jz(C,6f)
  ld(E,C,GcBase)
  ld(T,C,GcCursor)
  minus(T,E)
  mov F,A
  minus(F,E)
  cmp F,T
  lo 4f
6:
  invoke(Lwasm_ref_kind)
  jz(C,Lthrow_wasm_type)
  cmp A,0
  ne 1f
  literal Tag+1
  leave
1:
  cmp C,0x70
  ne 2f
  ld(F,A,8)
  ld(A,A,0)
  invoke(Lwasm_function)
  leave
2:
  mov B,A
  mask(B,1)
  cmp B,0
  eq 3f
  shlq(A,32)
#ifdef __aarch64__
  asr A,A,33
#else
  sar A,33
#endif
  array_method_number A
  leave
3:
  ld(B,A,0)
  cmp B,0x6e
  ne 4f
  ld(A,A,8)
  leave
4:
  mov R,A
  ld(A,R,-GcWrapper)
  cmp A,0
  ne 5f
  mov A,R
  imm(B,WasmGcMarker)
  invoke(Lwasm_cell)
  imm(E,1)
  st(E,C,NONEXT)
  imm(E,Tag)
  plus(E,1)
  st(E,C,PROTO)
  invoke(Lwasm_pin)
5:
  leave

// Guest object R stays while its JS object A lives, and the reverse.
// Clobbers: D, E
Lwasm_pin:
  st(A,R,-GcWrapper)
  ld(D,S,WASM_STATE)
  ld(E,D,GcPinned)
  st(E,R,-GcPin)
  st(R,D,GcPinned)
  ret

// Use the typed array conversions for f64, f32, i64 and i32 respectively.
Lwasm_kinds: .byte 10,9,0,7
.p2align 2
Lwasm_kind:
  minus(A,124)
  cmp A,3
  hi Lthrow_type_error
  addr(B,Lwasm_kinds)
  plus(B,A)
  byte(a,B,0)
  plus(A,BigIntView)
  st(A,R,TYPED_KIND)
  ret

// Convert arguments in the JS frame. Coercion can re-enter this instance.
Lwasm_call:
  entry
  minus(SP,80)
  mov R,SP
  ld(B,K,SELF)
  untag B
  ld(B,B,8)
  st(B,R,0)
  ld(E,B,WASM_OPAQUE)
  cmp E,0
  ne Lthrow_type_error
  ld(E,B,WASM_SIGNATURE)
  st(E,R,8)
  imm(A,1)
  st(A,R,TYPED_COUNT)
  ld(C,B,ARITY)
  ld(E,E,0)
  mov F,K
  plus(F,FIRST_SLOT)
1:
  jz(C,2f)
  ld32(a,E,0)
  ld(B,F,0)
  cmp A,0x7c
  ne 12f
  // A number is an f64 already.
  imm(D,Tag)
  cmp B,D
  lo 14f
12:
  cmp A,0x7f
  ne 13f
  argfp(B)
#ifdef __aarch64__
  fcvtzs w3,d0
  scvtf d1,w3
  fmov G,d1
#else
  cvttsd2si ecx,xmm0
  cvtsi2sd xmm1,ecx
  movq G,xmm1
#endif
  cmp G,B
  ne 13f
  st(D,F,0)
  jump 14f
13:
  keep(E,F)
  keep(C,C)
  ld(D,K,PARENT)
  invoke(Lwasm_store)
  take(C,D)
  take(E,F)
14:
  plus(E,4)
  plus(F,8)
  minus(C,1)
  jump 1b
2:
  ld(E,R,8)
  ld32(b,E,24)
  st(B,R,16)
  ld(E,E,16)
  st(E,R,24)
  ld(A,K,PARENT)
  ld(B,A,VmNext)
  mov C,A
  plus(C,StackLimit)
  cmp B,C
  hi Lthrow_range_error
  mov A,B
  st(A,R,TYPED_DATA)
  ld(B,R,0)
  ld(C,B,ARITY)
  mov B,K
  plus(B,FIRST_SLOT)
3:
  jz(C,4f)
  ld(D,B,0)
  st(D,A,0)
  plus(A,8)
  plus(B,8)
  minus(C,1)
  jump 3b
4:
  ld(A,K,PARENT)
  ld(B,R,0)
  ld(B,B,WASM_INDEX)
  keep(BP,J)
  keep(K,P)
  mov C,SP
  st(C,A,VmCaller)
  system(js_wasm_invoke)
  plus(SP,32)
  cmp A,0
  ld(A,K,PARENT)
  ne Lwasm_thrown
  ld(B,R,16)
  imm(A,Tag)
  cmp B,0
  eq 5f
  cmp B,1
  eq 6f
  // The collector sees several results only on the native stack.
  mov C,B
  plus(C,1)
  mask(C,-2)
  shlq(C,3)
  minus(SP,C)
  mov C,B
  shlq(C,3)
  ld(B,R,TYPED_DATA)
  mov A,SP
  st(A,R,TYPED_DATA)
  system(memcpy)
6:
  ld(E,R,24)
  ld32(a,E,0)
  plus(E,4)
  st(E,R,24)
  ld(D,K,PARENT)
  invoke(Lwasm_load_value)
  ld(B,R,16)
  cmp B,1
  eq 5f
  keep(A,A)
  ld(A,R,TYPED_DATA)
  plus(A,8)
  st(A,R,TYPED_DATA)
  ld(B,R,8)
  ld(B,B,16)
  ld(A,R,24)
  minus(A,B)
  shrq(A,2)
  ld(B,R,16)
  cmp A,B
  lo 6b
  mov B,SP
  imm(C,ArrayOf)
  invoke(Lunary)
  mov SP,R
5:
  plus(SP,80)
  leave

// Use the typed array conversions for f64, f32, i64 and i32 respectively.
Lwasm_kinds: .byte 10,9,0,7
.p2align 2
Lwasm_kind:
  minus(A,124)
  cmp A,3
  hi Lthrow_wasm_type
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
  ne Lthrow_wasm_type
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
  ld(C,A,AtStackLimit)
  cmp B,C
  hi Lthrow_limit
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

// Call a function with the converters of its type.
// In: A = argument count, D = arguments in the order of the converter,
//     E = function descriptor, F = instance, K = JS environment
// Out: A = result and B = 1, or B = 0 if the generic call has to run
// Clobbers: C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lwasm_fast_call:
  ld(H,E,WASM_STUBS)
  jz(H,1f)
  ld(C,E,ARITY)
  cmp A,C
  hs 2f
1:
  imm(B,0)
  ret
2:
  entry
  minus(SP,80)
  mov R,SP
  st(F,R,0)
  st(E,R,8)
  st(H,R,16)
  ld(B,F,VmNext)
  ld(G,F,AtStackLimit)
  cmp B,G
  hi Lwasm_fast_miss
  st(B,R,TYPED_DATA)
  addr(A,Lwasm_convert_in)
  st(A,R,WASM_CONVERT)
  mov G,D
  ld32(d,H,StubHeld)
  mask(D,1)
  ld(E,H,StubIn)
  mov H,B
  cmp D,0
  eq 3f
  // The collector sees converted references only on the native stack.
  plus(C,1)
  mask(C,-2)
  shlq(C,3)
  minus(SP,C)
  mov H,SP
3:
  indirect(E)
  jz(A,Lwasm_fast_miss)
  cmp SP,R
  eq 5f
  ld(B,R,8)
  ld(C,B,ARITY)
  ld(D,R,TYPED_DATA)
  mov B,SP
  invoke(Lwasm_copy_words)
5:
  ld(A,R,0)
  ld(B,R,8)
  ld(B,B,WASM_INDEX)
  keep(BP,J)
  keep(K,P)
  mov C,SP
  st(C,A,VmCaller)
  system(js_wasm_invoke)
  plus(SP,32)
  cmp A,0
  ld(A,R,0)
  ne Lwasm_thrown
  ld(H,R,16)
  ld32(a,H,StubResult)
  cmp A,1
  hi 7f
  eq 6f
  imm(A,Tag)
  jump 8f
6:
  // So are several results.
  ld(B,R,8)
  ld(B,B,WASM_SIGNATURE)
  ld32(c,B,24)
  st(C,R,24)
  mov D,C
  plus(D,1)
  mask(D,-2)
  shlq(D,3)
  minus(SP,D)
  mov D,SP
  mov G,SP
  ld(B,R,TYPED_DATA)
  invoke(Lwasm_copy_words)
  ld(C,R,24)
  shlq(C,4)
  minus(SP,C)
  addr(A,Lwasm_convert_out)
  st(A,R,WASM_CONVERT)
  ld(E,H,StubResults)
  mov H,SP
  indirect(E)
  ld(A,R,24)
  mov B,SP
  imm(C,ArrayOf)
  invoke(Lunary)
  jump 8f
7:
  ld(D,R,0)
  invoke(Lwasm_load_value)
8:
  imm(B,1)
  jump 9f
Lwasm_fast_miss:
  imm(B,0)
9:
  mov SP,R
  plus(SP,80)
  leave

// In: B = source, C = number of words, D = destination
// Clobbers: A, B, C, D
Lwasm_copy_words:
  jz(C,2f)
1:
  ld(A,B,0)
  st(A,D,0)
  plus(B,8)
  plus(D,8)
  minus(C,1)
  jnz(C,1b)
2:
  ret

// Convert the only result of a call to JS if it is no i32, f32 or f64.
// In: A = guest value, B = type, D = instance
// Out: A = JS value
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lwasm_result:
  cmp B,0x7e
  ne Lwasm_ref_out
  entry
  mov E,A
  imm(F,BigIntView)
  invoke(Lbig_value)
  mov A,E
  leave

// Convert an i64 or a reference for a converter with the frame R.
// In: A = JS value, B = type
// Out: A = guest value and B = 1, or B = 0 if this has side effects or throws
// Clobbers: C, D, E, F, T
// Preserves: G, H, P, K, J, S, R
Lwasm_convert_in:
  cmp B,0x7e
  ne 2f
  big_test A,C
  ne 1f
  entry
  invoke(Lbig_low)
  imm(B,1)
  leave
1:
  imm(B,0)
  ret
2:
  entry
  keep(G,H)
  ld(D,R,0)
  // Only running out of memory can stop an externref.
  cmp B,0x6f
  eq 3f
  keep(A,B)
  addr(A,Lwasm_convert_failed)
  protect
  ld(A,SP,48)
  ld(B,SP,56)
  invoke(Lwasm_ref_in)
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,48)
  jump 4f
3:
  invoke(Lwasm_ref_in)
4:
  imm(B,1)
  take(G,H)
  leave
Lwasm_convert_failed:
  plus(SP,16)
  imm(B,0)
  take(G,H)
  leave

// The same for a guest value.
// In: A = guest value, B = type
// Out: A = JS value
// Clobbers: B, C, D, E, F, T
// Preserves: G, H, P, K, J, S, R
Lwasm_convert_out:
  cmp B,0x7e
  eq 2f
  mov C,B
  mask(C,-129)
  cmp C,0x6f
  ne 1f
  // The cell of a JS value, see Lwasm_external_box
  cmp A,0
  eq 3f
  mov C,A
  mask(C,1)
  cmp C,0
  ne 1f
  ld(C,A,0)
  cmp C,0x6e
  ne 1f
  ld(A,A,8)
  ret
3:
  literal Tag+1
  ret
1:
  entry
  keep(G,H)
  st(A,R,WASM_VALUE)
  mov A,R
  plus(A,WASM_VALUE)
  st(A,R,TYPED_DATA)
  mov A,B
  ld(D,R,0)
  invoke(Lwasm_load_value)
  take(G,H)
  leave
2:
  entry
  keep(G,H)
  mov E,A
  imm(F,BigIntView)
  invoke(Lbig_value)
  mov A,E
  take(G,H)
  leave

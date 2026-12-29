// Converters between JS values and guest slots, generated once for each
// function type that JS can call or that a JS function implements. They run in
// the JS environment (wasm_js_call.inc and wasm_js_callback.inc):
//
// In: G = source, H = destination, R = frame with the routine for other types
//     at WASM_CONVERT
// Out: A = 1, or 0 if a parameter needs the generic conversion
// Clobbers: B, C, D, E, F, G, H, T and the scratch registers
// Preserves: P, K, J, S, R
//
// StubIn reads parameter i below G and writes slot i at H. StubOut and
// StubResults read slot i at G and write pairs down from the end of H, in the
// order of Ldispatch. Integers, floats and doubles are converted in place. A
// parameter that is not such a number has side effects or throws, so the
// caller starts over without the converter.

// In: J = module after its function bodies
// Clobbers: all others
Lstubs:
  entry
  ld(S,J,CodeEnd)
  imm(K,0)
1:
  ld32(a,J,Funcs)
  cmp K,A
  hs 4f
  ld(A,J,WritableEnd)
  cmp S,A
  hs Llimit
  mov A,K
  shlq(A,FuncShift)
  plus_at A,J,AtFuncs
  ld(R,A,FuncType)
  mov T,R
  minus(T,J)
  minus(T,VmTypes)
  plus_at T,J,AtStubs
  ld32(a,R,24)
  cmp A,1
  lo 2f
  imm(A,1)
  hi 2f
  ld(A,R,16)
  ld32(a,A,0)
2:
  st32(a,T,StubResult)
  keep(T,K)
  mov A,K
  declared_bit
  byte(d,J,B)
  mask(D,C)
  cmp D,0
  eq 3f
  invoke(Lstub_exported)
3:
  ld(T,SP,0)
  ld(K,SP,8)
  ld32(a,J,Imports)
  cmp K,A
  hs 3f
  ld(A,T,StubOut)
  cmp A,0
  ne 3f
  st(S,T,StubOut)
  invoke(Lstub_out)
3:
  take(T,K)
  plus(K,1)
  jump 1b
4:
  st(S,J,CodeEnd)
  leave

// Emit the converters for calls from JS unless a type has no JS value.
// In: T = converter record, R = type, S = code
// Out: S = end of the code
// Clobbers: A, B, C, D, E, F, G, H, P, K
// Preserves: T, R, J
Lstub_exported:
  ld(A,T,StubIn)
  cmp A,0
  ne 4f
  mov D,R
  imm(E,2)
1:
  ld(G,D,0)
  ld32(h,D,8)
2:
  jz(H,3f)
  ld32(a,G,0)
  mask(A,127)
  plus(G,4)
  minus(H,1)
  cmp A,V128
  eq 4f
  cmp A,0x69
  eq 4f
  cmp A,0x74
  eq 4f
  jump 2b
3:
  plus(D,16)
  minus(E,1)
  jnz(E,1b)
  ld32(a,R,8)
  cmp A,StubParams
  hi 4f
  entry
  keep(T,R)
  invoke(Lstub_in)
  take(T,R)
  st(A,T,StubIn)
  ld32(a,R,24)
  cmp A,2
  lo 3f
  st(S,T,StubResults)
  plus(R,16)
  keep(T,R)
  invoke(Lstub_out)
  take(T,R)
  minus(R,16)
3:
  leave
4:
  ret

// Emit the conversion of a list of values to JS.
// In: R = types and count, S = code
// Out: S = end of the code
// Clobbers: A, B, C, D, E, F, G, H, T, P, K
// Preserves: R, J
Lstub_out:
  entry
  ld(P,R,0)
  ld32(e,R,8)
  mov R,E
  imm(K,0)
  stub_begin
1:
  cmp K,R
  hs 5f
  ld(A,J,WritableEnd)
  cmp S,A
  hs Llimit
  ld32(a,P,0)
  plus(P,4)
  cmp A,0x7f
  ne 2f
  stub_out_i32
  jump 4f
2:
  cmp A,0x7c
  ne 2f
  stub_out_f64
  jump 4f
2:
  cmp A,0x7d
  ne 3f
  stub_out_f32
  jump 4f
3:
  stub_out_other
4:
  plus(K,1)
  jump 1b
5:
  stub_return
  leave

// Emit the conversion of the parameters from JS.
// In: T = converter record, R = types and count, S = code
// Out: A = entry point, S = end of the code
// Clobbers: B, C, D, E, F, G, H, T, P, K, R
// Preserves: J
Lstub_in:
  entry
  ld(P,R,0)
  ld32(e,R,8)
  mov R,E
  imm(K,0)
  // Failed guards branch back to the code before the entry point, whose
  // address the macros find at SP + 16.
  keep(S,T)
  stub_failed
  keep(S,S)
  stub_begin
1:
  cmp K,R
  hs 5f
  ld(A,J,WritableEnd)
  cmp S,A
  hs Llimit
  ld32(a,P,0)
  plus(P,4)
  cmp A,0x7f
  ne 2f
  stub_in_i32
  jump 4f
2:
  cmp A,0x7c
  ne 2f
  stub_in_f64
  jump 4f
2:
  cmp A,0x7d
  ne 2f
  stub_in_f32
  jump 4f
2:
  imm(C,2)
  cmp A,0x7e
  eq 3f
  imm(C,3)
3:
  ld(B,SP,24)
  ld32(d,B,StubHeld)
  bits(C,D)
  st32(c,B,StubHeld)
  stub_in_other
4:
  plus(K,1)
  jump 1b
5:
  stub_return
  take(A,B)
  plus(SP,16)
  leave

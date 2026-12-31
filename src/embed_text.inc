// The C API and the text methods see the same bytes of a buffer or view.
// In: arg0 = value, B = data pointer to fill, C = length pointer to fill
// Out: A = buffer marker, or 0 with both outputs unchanged
// Clobbers: E, F, G, H
// Preserves: B, C, D, T, P, K, J, S, R
wasm_entry js_host_bytes
  entry
#ifdef __x86_64__
  mov A,arg0
#endif
  invoke(Lhost_bytes)
  jz(E,1f)
  st(A,B,0)
  st(F,C,0)
1:
  mov A,E
  leave

// In: A = value
// Out: E = BufferMarker, SharedMarker or 0, A = data, F = byte length
// Clobbers: G, H
// Preserves: B, C, D, T, P, K, J, S, R
Lhost_bytes:
  imm(E,0)
  imm(G,ObjTag)
  cmp A,G
  lo 4f
  imm(G,BoxTag)
  cmp A,G
  hs 4f
  untag A
  ld(G,A,OBJ_KIND)
  cmp G,BufferMarker
  eq 3f
  cmp G,SharedMarker
  eq 3f
  cmp G,TypedMarker
  eq 1f
  cmp G,ViewMarker
  ne 4f
1:
  ld(G,A,TYPED_BUFFER)
  untag G
  ld(E,G,OBJ_KIND)
  byte(g,A,TYPED_BAD)
  jnz(G,2f)
  ld(G,A,TYPED_KIND)
  addr(H,Ltyped_sizes)
  minus(G,Float16View)
  plus(G,H)
  byte(g,G,0)
  ld(F,A,TYPED_COUNT)
  product F,G
  ld(A,A,TYPED_DATA)
  ret
2:
  imm(A,0)
  imm(F,0)
  ret
3:
  mov E,G
  ld(F,A,TB_SIZE)
  ld(A,A,TB_DATA)
4:
  ret

// Another thread can change shared memory between the two passes.
Lhost_decode:
  cmp F,2
  lo Lhost_text_bad
  ld(A,D,-16)
  invoke(Lhost_bytes)
  cmp E,BufferMarker
  ne Lhost_text_bad
  ld(E,D,-32)
  mov D,F
  invoke(Lhost_text)
  jump Ldispatch_done
Lhost_text_bad:
  imm(A,Tag)
  jump Ldispatch_done

// In: A = UTF-8 data, D = bytes, E = true for strict decoding
// Out: A = string or undefined for invalid text in strict mode
// Clobbers: B-H, T
// Preserves: P, K, J, S, R
wasm_entry js_op_decode
Lhost_text:
  entry
  imm(B,SCRIPT_BYTES-POOL_SPACE)
  cmp D,B
  hs Lhost_text_limit
  keep(A,D)
  imm(C,0)
  keep(C,E)
  mov B,A
  imm(A,0)
  mov C,D
  mov D,SP
  invoke(Ltext_copy)
  mov B,A
  take(F,E)
  take(A,D)
  jz(F,1f)
  tagged G,3
  cmp E,G
  eq Lreturn_undefined
1:
  mov C,B
  low32 C
  imm(G,SCRIPT_BYTES-POOL_SPACE)
  cmp C,G
  hs Lhost_text_limit
  // Only invalid sequences and U+0000 need a second conversion.
  jnz(F,2f)
  cmp C,D
  ne 2f
  invoke(Lcopy_text)
  leave
2:
  invoke(Ltext_cell)
  st(B,C,STR_COUNTS)
  mov R,C
  mov B,A
  mov A,C
  mov C,D
  imm(D,0)
  invoke(Ltext_copy)
  mov A,R
  jump Lreturn_string
Lhost_text_limit:
  string_key Lempty
  mov A,B
  imm(D,RangeErr)
  imm(E,0)
  jump Lop_raise

Lhost_encode:
  cmp F,2
  lo Lhost_text_bad
  ld(A,D,-32)
  invoke(Lhost_bytes)
  jz(E,Lhost_text_bad)
  mov C,A
  ld(A,D,-16)
  imm(B,StrTag)
  cmp A,B
  lo Lhost_text_bad
  imm(B,ArrTag)
  cmp A,B
  hs Lhost_text_bad
  invoke(Ltext_span)
  mov D,B
  low32 D
  cmp D,F
  hi Lhost_text_bad
  mov G,D
  text_wide B,E,1f
  invoke(Lbytes_copy)
  jump 6f
1:
  // Copy ordinary UTF-8 in blocks. C0 80 is NUL and ED can start a surrogate.
#ifdef __aarch64__
  movi v2.16b,0xc0
  movi v3.16b,0xed
#else
  mov r8d,0xc0c0c0c0
  movd xmm2,r8d
  pshufd xmm2,xmm2,0
  mov r8d,0xedededed
  movd xmm3,r8d
  pshufd xmm3,xmm3,0
#endif
2:
  cmp D,16
  lo 3f
#ifdef __aarch64__
  ldr q0,[A]
  cmeq v1.16b,v0.16b,v2.16b
  cmeq v4.16b,v0.16b,v3.16b
  orr v1.16b,v1.16b,v4.16b
  umaxv b1,v1.16b
  fmov we,s1
  cbnz E,3f
  str q0,[C]
#else
  movdqu xmm0,[A]
  movdqa xmm1,xmm0
  movdqa xmm4,xmm0
  pcmpeqb xmm1,xmm2
  pcmpeqb xmm4,xmm3
  por xmm1,xmm4
  pmovmskb r8d,xmm1
  test r8d,r8d
  jnz 3f
  movdqu [C],xmm0
#endif
  plus(A,16)
  plus(C,16)
  minus(D,16)
  jump 2b
3:
  jz(D,6f)
  byte(e,A,0)
  cmp E,0xc0
  ne 4f
  imm(E,0)
  plus(A,1)
  minus(D,1)
  minus(G,1)
  jump 5f
4:
  cmp E,0xed
  ne 5f
  byte(f,A,1)
  cmp F,0xa0
  lo 5f
  imm(E,0xbfef)
  st16(e,C,0)
  imm(E,0xbd)
  plus(A,2)
  plus(C,2)
  minus(D,2)
5:
  put(e,C,0)
  plus(A,1)
  plus(C,1)
  minus(D,1)
  jump 2b
6:
  mov A,G
  number_value A
  jump Ldispatch_done

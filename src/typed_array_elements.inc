// Out-of-range canonical numeric keys must not become ordinary properties.
Ltyped_index:
  entry
  invoke(Larray_index)
  cmp D,-1
  ne 5f
  imm(E,Tag)
  cmp B,E
  lo 4f
  imm(E,StrTag)
  cmp B,E
  lo 5f
  mov E,B
  untag E
  byte(f,E,0)
  cmp F,78
  eq 1f
  cmp F,73
  eq 1f
  cmp F,45
  ne 2f
  byte(f,E,1)
  cmp F,48
  ne 1f
  byte(f,E,2)
  cmp F,0
  eq 4f
  jump 1f
2:
  minus(F,48)
  cmp F,9
  hi 5f
1:
  keep(A,B)
  ld(F,S,HEAP)
  keep(C,F)
  mov A,B
  invoke(Lto_number)
  invoke(Lto_text)
  ld(B,SP,24)
  untag B
  system(strcmp)
  take(C,F)
  st(F,S,HEAP)
  imm(D,-1)
  cmp A,0
  take(A,B)
  ne 5f
4:
  imm(D,0xffffffff)
5:
  leave

// The walk along the prototypes ends at a view for a numeric key. It also ends
// there for any other key if the view has no prototype.
// In: B = raw key or tagged symbol, E = raw view at the end of the walk
// Out: D = index, negative if the key is not numeric
// Clobbers: F, G, H, T
// Preserves: A, B, C, E, P, K, J, S, R
Ltyped_end:
  entry
  imm(D,-1)
  imm(F,Tag)
  cmp B,F
  hs 1f
  keep(B,C)
  keep(E,E)
  mov C,E
  key_value B
  invoke(Ltyped_index)
  take(E,F)
  take(B,C)
1:
  leave

// A numeric index on a view cannot resolve to a prototype property.
Ltyped_number:
  mov C,D
  mov B,A
  array_uint Lreturn_undefined
  ld(E,C,TYPED_COUNT)
  cmp D,E
  hs Lreturn_undefined
  invoke(Ltyped_load)
  mov A,E
  leave

// C is the raw view. B is converted once to an index or property name.
Ltyped_read:
  entry
  invoke(Ltyped_index)
  imm(A,0)
  ld(E,C,TYPED_COUNT)
  cmp D,E
  hs 1f
  keep(B,D)
  keep(C,R)
  invoke(Ltyped_load)
  take(C,R)
  take(B,D)
  imm(A,1)
1:
  leave

Ltyped_load:
  ld(E,C,TYPED_DATA)
  ld(F,C,TYPED_KIND)
  cmp F,Float16View
  eq Ltyped_half_load
  cmp F,TypedMarker
  lo Ltyped_big_load
  cmp F,TypedMarker+3
  lo 1f
  shlq(D,1)
  cmp F,TypedMarker+5
  lo 2f
  shlq(D,1)
  cmp F,TypedMarker+8
  lo 3f
  shlq(D,1)
  plus(E,D)
  ld(E,E,0)
  jump 5f
1:
  plus(E,D)
  cmp F,TypedMarker
  eq 1f
  byte(e,E,0)
  jump 4f
1:
#ifdef __aarch64__
  ldrsb E,[E]
#else
  movsx E,byte ptr [E]
#endif
  jump 4f
2:
  plus(E,D)
  cmp F,TypedMarker+3
  eq 2f
#ifdef __aarch64__
  ldrh we,[E]
#else
  movzx E,word ptr [E]
#endif
  jump 4f
2:
#ifdef __aarch64__
  ldrsh E,[E]
#else
  movsx E,word ptr [E]
#endif
  jump 4f
3:
  plus(E,D)
  cmp F,TypedMarker+7
  eq 6f
  cmp F,TypedMarker+5
  eq 3f
#ifdef __aarch64__
  ldr we,[E]
#else
  mov r8d,dword ptr [E]
#endif
  jump 4f
3:
#ifdef __aarch64__
  ldrsw E,[E]
#else
  movsxd E,dword ptr [E]
#endif
4:
  array_method_number E
  ret
6:
#ifdef __aarch64__
  ldr s0,[E]
  fcvt d0,s0
#else
  cvtss2sd xmm0,dword ptr [E]
#endif
  fpout(E)
5:
  mov F,E
  shlq(F,1)
  imm(G,0xffe0000000000000)
  cmp F,G
  ls 7f
  imm(E,NaNValue)
7:
  ret

Ltyped_write:
  entry
Ltyped_write_value:
  keep(A,C)
  ld(F,C,TYPED_KIND)
  cmp F,TypedMarker
  lo 1f
  imm(E,Tag)
  cmp A,E
  lo Ltyped_numeric
1:
  keep(C,D)
  cmp F,Float16View
  ne 2f
  invoke(Lto_number)
  invoke(Ltyped_half_pack)
  take(C,D)
  ld(B,C,TYPED_COUNT)
  cmp D,B
  hs 9f
  ld(E,C,TYPED_DATA)
  shlq(D,1)
  jump Ltyped_store16
2:
  cmp F,TypedMarker
  hs 1f
  invoke(Ltyped_big_raw)
  take(C,D)
  ld(B,C,TYPED_COUNT)
  cmp D,B
  hs 9f
  ld(E,C,TYPED_DATA)
  shlq(D,3)
  plus(E,D)
  st(A,E,0)
  jump 9f
1:
  invoke(Lto_number)
  take(C,D)
  ld(F,C,TYPED_KIND)
Ltyped_numeric:
  ld(B,C,TYPED_COUNT)
  cmp D,B
  hs 9f
  ld(E,C,TYPED_DATA)
  cmp F,TypedMarker+7
  hs 6f
  cmp F,TypedMarker+2
  eq 5f
#ifdef __ARM_FEATURE_JCVT
  fmov d0,A
  fjcvtzs wa,d0
#else
  keep(D,E)
  invoke(Lto_int32)
  take(D,E)
#endif
  cmp F,TypedMarker+3
  lo 1f
  shlq(D,1)
  cmp F,TypedMarker+5
  lo 2f
  shlq(D,1)
  plus(E,D)
#ifdef __aarch64__
  str wa,[E]
#else
  mov dword ptr [E],eax
#endif
  jump 9f
2:
Ltyped_store16:
  plus(E,D)
#ifdef __aarch64__
  strh wa,[E]
#else
  mov word ptr [E],ax
#endif
  jump 9f
5:
  imm(B,0x406f000000000000)
  imm(G,0xe00000000000)
  bits(B,G)
  cmp A,B
  lo 5f
  imm(B,Inf)
  cmp A,B
  hi 4f
  imm(A,255)
  jump 1f
4:
  imm(A,0)
  jump 1f
5:
#ifdef __aarch64__
  fmov d0,A
  fcvtnu A,d0
#else
  movq xmm0,A
  cvtsd2si A,xmm0
#endif
1:
  plus(E,D)
  put(a,E,0)
  jump 9f
6:
  shlq(D,2)
  cmp F,TypedMarker+7
  eq 7f
  shlq(D,1)
  plus(E,D)
  st(A,E,0)
  jump 9f
7:
  plus(E,D)
#ifdef __aarch64__
  fmov d0,A
  fcvt s0,d0
  str s0,[E]
#else
  movq xmm0,A
  cvtsd2ss xmm0,xmm0
  movss dword ptr [E],xmm0
#endif
9:
  take(A,C)
  leave

Ltyped_lookup:
  mov C,F
  invoke(Ltyped_read)
  cmp A,0
  eq 1f
  mov A,E
  imm(D,1)
  leave
1:
  imm(A,Tag)
  cmp D,0
  negv 2f
  imm(D,0)
  leave
2:
  imm(A,ObjTag)
  bits(C,A)
  jump Llookup_normal

Ltyped_store:
  imm(F,Tag)
  cmp B,F
  hs 1f
  array_uint 1f
  jump 2f
1:
  invoke(Ltyped_index)
  cmp D,0
  negv Lset_property_receiver
2:
  untag C
  typed_immutable C,E
  ne Lset_denied
  jump Ltyped_write_value

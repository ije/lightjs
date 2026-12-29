// Loops over typed storage that run no user code.
#define SORT_SHORT 24

// Jump through a table of offsets from its own label.
.macro typed_target dst,table,kind
  addr(\dst,\table)
  ld32(b,\dst,0)
#ifdef __aarch64__
  ldrsw B,[\dst,\kind,lsl 2]
#else
  movsxd B,dword ptr [\dst+\kind*4]
#endif
  plus(\dst,B)
.endm

// Convert elements between number types, except for 16-bit floats.
// In: E = source, B = its kind - TypedMarker, D = target, C = its kind -
// TypedMarker, A = count, not 0
// Out: A = elements left, starting with a value outside the int64 range
// Clobbers: B-H, T
Ltyped_convert:
  entry
  mov H,A
  mov T,B
  mov R,C
  typed_target G,Lconvert_loads,T
  typed_target F,Lconvert_stores,R
  // T converts between the load and the store.
  cmp T,7
  hs 1f
  mov T,F
  cmp R,7
  lo 3f
  addr(T,Lconvert_widen)
  jump 3f
1:
  mov T,F
  cmp R,7
  hs 3f
  // Clamping rounds to even.
  cmp R,2
  eq Lconvert_end
  addr(T,Lconvert_truncate)
3:
  goto(G)

.p2align 2
Lconvert_loads:
  .long Lconvert_i8-Lconvert_loads,Lconvert_u8-Lconvert_loads,Lconvert_u8-Lconvert_loads
  .long Lconvert_i16-Lconvert_loads,Lconvert_u16-Lconvert_loads
  .long Lconvert_i32-Lconvert_loads,Lconvert_u32-Lconvert_loads
  .long Lconvert_f32-Lconvert_loads,Lconvert_f64-Lconvert_loads
Lconvert_stores:
  .long Lconvert_to8-Lconvert_stores,Lconvert_to8-Lconvert_stores,Lconvert_clamp-Lconvert_stores
  .long Lconvert_to16-Lconvert_stores,Lconvert_to16-Lconvert_stores
  .long Lconvert_to32-Lconvert_stores,Lconvert_to32-Lconvert_stores
  .long Lconvert_tof32-Lconvert_stores,Lconvert_tof64-Lconvert_stores

// Each source type reads A or the first float register and steps E.
Lconvert_i8:
#ifdef __aarch64__
  ldrsb A,[E],1
#else
  movsx A,byte ptr [E]
  plus(E,1)
#endif
  goto(T)
Lconvert_u8:
#ifdef __aarch64__
  ldrb wa,[E],1
#else
  movzx A,byte ptr [E]
  plus(E,1)
#endif
  goto(T)
Lconvert_i16:
#ifdef __aarch64__
  ldrsh A,[E],2
#else
  movsx A,word ptr [E]
  plus(E,2)
#endif
  goto(T)
Lconvert_u16:
#ifdef __aarch64__
  ldrh wa,[E],2
#else
  movzx A,word ptr [E]
  plus(E,2)
#endif
  goto(T)
Lconvert_i32:
#ifdef __aarch64__
  ldrsw A,[E],4
#else
  movsxd A,dword ptr [E]
  plus(E,4)
#endif
  goto(T)
Lconvert_u32:
#ifdef __aarch64__
  ldr wa,[E],4
#else
  mov eax,dword ptr [E]
  plus(E,4)
#endif
  goto(T)
Lconvert_f32:
#ifdef __aarch64__
  ldr s0,[E],4
  fcvt d0,s0
#else
  cvtss2sd xmm0,dword ptr [E]
  plus(E,4)
#endif
  goto(T)
Lconvert_f64:
#ifdef __aarch64__
  ldr d0,[E],8
#else
  movsd xmm0,qword ptr [E]
  plus(E,8)
#endif
  goto(T)
Lconvert_widen:
#ifdef __aarch64__
  scvtf d0,A
#else
  cvtsi2sd xmm0,A
#endif
  goto(F)
Lconvert_truncate:
#ifdef __aarch64__
  fcvtzs A,d0
  // Both ends of the range mean that the value does not fit.
  mov C,0x7fffffffffffffff
  eor B,A,A,asr 63
  cmp B,C
#else
  cvttsd2si A,xmm0
  imm(C,0x8000000000000000)
  cmp A,C
#endif
  eq Lconvert_end
  goto(F)

// Each target type steps D and starts the next element.
Lconvert_clamp:
  imm(B,255)
#ifdef __aarch64__
  bic A,A,A,asr 63
  cmp A,B
  csel A,A,B,LO
#else
  xor edx,edx
  test A,A
  cmovs A,C
  cmp A,B
  cmova A,B
#endif
Lconvert_to8:
  put(a,D,0)
  plus(D,1)
  minus(H,1)
  jz(H,Lconvert_end)
  goto(G)
Lconvert_to16:
  st16(a,D,0)
  plus(D,2)
  minus(H,1)
  jz(H,Lconvert_end)
  goto(G)
Lconvert_to32:
  st32(a,D,0)
  plus(D,4)
  minus(H,1)
  jz(H,Lconvert_end)
  goto(G)
Lconvert_tof32:
#ifdef __aarch64__
  fcvt s0,d0
  str s0,[D],4
#else
  cvtsd2ss xmm0,xmm0
  movss dword ptr [D],xmm0
  plus(D,4)
#endif
  minus(H,1)
  jz(H,Lconvert_end)
  goto(G)
Lconvert_tof64:
#ifdef __aarch64__
  str d0,[D],8
#else
  movsd qword ptr [D],xmm0
  plus(D,8)
#endif
  minus(H,1)
  jz(H,Lconvert_end)
  goto(G)
Lconvert_end:
  mov A,H
  leave

// Copy A elements between views of two number types, starting at the
// first source element.
// In: E = source view, D = target view, B = target index, A = count
// Out: A = elements left for the generic loop
// Clobbers: B-H, T
Ltyped_convert_view:
  ld(G,E,TYPED_KIND)
  ld(C,D,TYPED_KIND)
  minus(G,TypedMarker)
  minus(C,TypedMarker)
  cmp G,8
  hi 9f
  cmp C,8
  hi 9f
  jz(A,9f)
  ld(D,D,TYPED_DATA)
  ld(E,E,TYPED_DATA)
  addr(F,Ltyped_sizes)
  plus(F,C)
  byte(f,F,TypedMarker-Float16View)
  product B,F
  plus(D,B)
  mov B,G
  jump Ltyped_convert
9:
  ret


// Sort the first ARRAY_METHOD_LEN elements of a view by number. Order the
// bits as unsigned keys: insertion for a few, else one pass for each byte.
Ltyped_sort:
  keep(P,K)
  keep(J,J)
  ld(K,R,ARRAY_METHOD_LEN)
  shlq(K,3)
  mov A,K
  shlq(A,1)
  record_cell B,A,KIND_STORAGE
  mov J,B
  mov P,J
  plus(P,K)
  mov D,J
  ld(E,R,ARRAY_METHOD_VIEW)
  ld(A,E,TYPED_KIND)
  invoke(Ltyped_size)
  mov G,A
  // H is the sign bit, or 0 for unsigned elements. F marks floats.
  ld(A,E,TYPED_KIND)
  imm(F,1)
  cmp A,Float16View
  eq 1f
  cmp A,TypedMarker+7
  hs 1f
  imm(F,0)
  imm(H,0)
  cmp A,BigIntView
  eq 1f
  cmp A,TypedMarker
  eq 1f
  cmp A,TypedMarker+3
  eq 1f
  cmp A,TypedMarker+5
  ne 2f
1:
  imm(H,128)
  mov A,G
10:
  minus(A,1)
  jz(A,2f)
  shlq(H,8)
  jump 10b
2:
  ld(E,E,TYPED_DATA)
3:
  cmp G,2
  lo 21f
  eq 22f
  cmp G,4
  eq 24f
  ld(A,E,0)
  jump 29f
21:
  byte(a,E,0)
  jump 29f
22:
  ld16(a,E,0)
  jump 29f
24:
  ld32(a,E,0)
29:
  jz(F,5f)
  // A NaN drops its sign, then negative numbers flip all their bits.
  imm(B,31)
  shlq(B,10)
  cmp G,2
  eq 31f
  imm(B,0x7f800000)
  cmp G,4
  eq 31f
  imm(B,Inf)
31:
  mov C,A
  bits(C,H)
  xorq(C,H)
  cmp C,B
  hi 32f
  mov C,A
  mask(C,H)
  jz(C,5f)
  mov C,H
  shlq(C,1)
  minus(C,1)
  xorq(A,C)
  jump 6f
32:
  mov A,C
5:
  xorq(A,H)
6:
  st(A,D,0)
  plus(E,G)
  plus(D,8)
  cmp D,P
  lo 3b
  keep(F,G)
  keep(H,H)
  cmp K,SORT_SHORT*8
  hi Lsort_radix
  mov E,J
1:
  plus(E,8)
  cmp E,P
  hs Lsort_store
  ld(A,E,0)
  mov D,E
2:
  ld(B,D,-8)
  cmp B,A
  ls 3f
  st(B,D,0)
  minus(D,8)
  cmp D,J
  ne 2b
3:
  st(A,D,0)
  jump 1b

Lsort_radix:
  minus(SP,2048)
  imm(D,0)
1:
  mov F,SP
  mov A,F
  mov B,F
  plus(B,2048)
  imm(C,0)
2:
  st(C,A,0)
  plus(A,8)
  cmp A,B
  lo 2b
  mov B,J
  mov C,J
  plus(C,K)
3:
  ld(A,B,0)
  shr_d A
  mask(A,255)
  shlq(A,3)
  plus(A,F)
  ld(G,A,0)
  plus(G,8)
  st(G,A,0)
  plus(B,8)
  cmp B,C
  lo 3b
  // The last counter read tells when all keys share this byte.
  cmp G,K
  eq 6f
  mov G,P
  mov E,F
  plus(E,2048)
4:
  ld(A,F,0)
  st(G,F,0)
  plus(G,A)
  plus(F,8)
  cmp F,E
  lo 4b
  minus(F,2048)
  mov B,J
5:
  ld(E,B,0)
  mov A,E
  shr_d A
  mask(A,255)
  shlq(A,3)
  plus(A,F)
  ld(G,A,0)
  st(E,G,0)
  plus(G,8)
  st(G,A,0)
  plus(B,8)
  cmp B,C
  lo 5b
  mov A,J
  mov J,P
  mov P,A
6:
  plus(D,8)
  ld(G,SP,2048+24)
  shlq(G,3)
  cmp D,G
  lo 1b
  plus(SP,2048)

Lsort_store:
  take(H,T)
  take(F,G)
  mov D,J
  mov T,J
  plus(T,K)
  ld(E,R,ARRAY_METHOD_VIEW)
  ld(E,E,TYPED_DATA)
1:
  ld(A,D,0)
  jz(F,2f)
  mov C,A
  mask(C,H)
  jnz(C,2f)
  mov C,H
  shlq(C,1)
  minus(C,1)
  xorq(A,C)
  jump 3f
2:
  xorq(A,H)
3:
  cmp G,2
  lo 31f
  eq 32f
  cmp G,4
  eq 34f
  st(A,E,0)
  jump 35f
31:
  put(a,E,0)
  jump 35f
32:
  st16(a,E,0)
  jump 35f
34:
  st32(a,E,0)
35:
  plus(E,G)
  plus(D,8)
  cmp D,T
  lo 1b
  take(J,T)
  take(P,K)
  jump Larray_receiver

// Compare 16 bytes at a time from E to H. C is H - 16, and the last block
// can end after H within its page. With a negative step go down from E to G
// and leave the first elements to the generic loop.
.macro typed_scan op,lanes,x64
  ld(A,R,ARRAY_METHOD_STEP)
  cmp A,0
  negv 974f
971:
  cmp E,C
  hi 973f
972:
  typed_match \op,\lanes,\x64,Lsearch_hit
  plus(E,16)
  jump 971b
973:
  cmp E,H
  hs Larray_not_found
  mov A,E
  mask(A,4095)
  cmp A,4080
  hi Lsearch_page
  jump 972b
974:
  cmp E,G
  lo Lsearch_low
  typed_match \op,\lanes,\x64,Lsearch_last
  minus(E,16)
  jump 974b
.endm

// Branch if one of the 16 bytes at E is part of a match. A has the matches.
.macro typed_match op,lanes,x64,where
#ifdef __aarch64__
  ldr q0,[E]
  \op v0.\lanes,v0.\lanes,v1.\lanes
  shrn v0.8b,v0.8h,4
  fmov A,d0
  cbnz A,\where
#else
  movdqu xmm0,[E]
  \x64 xmm0,xmm1
  pmovmskb eax,xmm0
  test eax,eax
  jnz \where
#endif
.endm

// Match the elements that are NaN and ignore the last operand.
#ifdef __aarch64__
.macro typed_nan to,from,other
  fcmeq \to,\from,\from
  mvn v0.16b,v0.16b
.endm
#else
.macro typed_nan_ps to,other
  cmpunordps \to,\to
.endm
.macro typed_nan_pd to,other
  cmpunordpd \to,\to
.endm
#endif

// Kinds of search besides the element types from TypedMarker on.
#define SEARCH_BIG 9
#define SEARCH_NAN32 10

// Find the value at ARRAY_METHOD_X from index A on with 16-byte compares.
// In: A = first index, E = view, R = frame
// Out: jumps to Larray_scan_found with the index in A, to
// Larray_not_found, or to Larray_scan_generic to go on at A
Ltyped_search:
  ld(H,R,ARRAY_METHOD_LEN)
  ld(C,E,TYPED_COUNT)
  // The conversion of the start index can shorten the view. The missing
  // elements are undefined.
  cmp H,C
  hi Larray_scan_generic
  ld(B,R,ARRAY_METHOD_X)
  ld(F,E,TYPED_KIND)
  cmp F,TypedMarker
  hs 1f
  cmp F,BigIntView
  hs Lsearch_big
  jump Larray_scan_generic
1:
  minus(F,TypedMarker)
  imm(D,Tag)
  cmp B,D
  hs Larray_not_found
  ld(E,E,TYPED_DATA)
  mov C,B
  shlq(C,1)
  imm(D,0xffe0000000000000)
  cmp C,D
  hi Lsearch_nan
  argfp(B)
  cmp F,7
  hi 7f
  eq 6f
  // An element type that cannot hold the number has no match.
#ifdef __aarch64__
  fcvtzs B,d0
  scvtf d1,B
  fcmp d0,d1
  ne Larray_not_found
#else
  cvttsd2si B,xmm0
  cvtsi2sd xmm1,B
  ucomisd xmm0,xmm1
  ne Larray_not_found
#endif
  mov C,B
  imm(D,24)
  cmp F,3
  lo 2f
  imm(D,16)
  cmp F,5
  lo 2f
  imm(D,0)
2:
  plus(D,32)
  shl_d C
  cmp F,0
  eq 3f
  cmp F,3
  eq 3f
  cmp F,5
  eq 3f
  shr_d C
  jump 4f
3:
#ifdef __aarch64__
  asr C,C,D
#else
  sar C,cl
#endif
4:
  cmp B,C
  ne Larray_not_found
  shl_d C
  shr_d C
  // Repeat the bits over 16 bytes.
  imm(D,0x0101010101010101)
  cmp F,3
  lo 5f
  imm(D,0x0001000100010001)
  cmp F,5
  lo 5f
  imm(D,0x0000000100000001)
5:
  product C,D
50:
#ifdef __aarch64__
  dup v1.2d,C
#else
  movq xmm1,C
  punpcklqdq xmm1,xmm1
#endif
  imm(D,0)
  cmp F,3
  lo 51f
  plus(D,1)
  cmp F,5
  lo 51f
  plus(D,1)
  cmp F,8
  lo 51f
  cmp F,SEARCH_NAN32
  eq 51f
  plus(D,1)
51:
  mov G,E
  shl_d A
  shl_d H
  plus(E,A)
  plus(H,G)
  mov C,H
  minus(C,16)
  ld(A,R,ARRAY_METHOD_STEP)
  cmp A,1
  eq 51f
  // The block that ends with the first element to compare.
  imm(A,1)
  shl_d A
  plus(E,A)
  minus(E,16)
51:
  cmp F,3
  lo 52f
  cmp F,5
  lo 53f
  cmp F,7
  lo 54f
  eq 55f
  cmp F,SEARCH_BIG
  lo 56f
  eq 57f
  cmp F,SEARCH_NAN32
  eq 58f
  typed_scan typed_nan,2d,typed_nan_pd
56:
  typed_scan fcmeq,2d,cmpeqpd
57:
  typed_scan cmeq,2d,pcmpeqq
58:
  typed_scan typed_nan,4s,typed_nan_ps
52:
  typed_scan cmeq,16b,pcmpeqb
53:
  typed_scan cmeq,8h,pcmpeqw
54:
  typed_scan cmeq,4s,pcmpeqd
55:
  typed_scan fcmeq,4s,cmpeqps
6:
#ifdef __aarch64__
  fcvt s1,d0
  fcvt d2,s1
  fmov wc,s1
  fcmp d0,d2
#else
  cvtsd2ss xmm1,xmm0
  cvtss2sd xmm2,xmm1
  movd edx,xmm1
  ucomisd xmm0,xmm2
#endif
  ne Larray_not_found
  jump 60f
7:
  mov C,B
  jump 50b
60:
  imm(D,0x0000000100000001)
  jump 5b
Lsearch_nan:
  ld(C,R,ARRAY_METHOD_ID)
  cmp C,ARRAY_METHOD_includes
  ne Larray_not_found
  cmp F,7
  lo Larray_not_found
  plus(F,SEARCH_NAN32-7)
  jump 50b
// Compare the low 64 bits of a BigInt that fits the elements.
Lsearch_big:
  big_test B,D
  ne Larray_not_found
  keep(A,H)
  keep(E,F)
  mov A,B
  invoke(Ltyped_big_raw)
  mov C,A
  cell_ptr H
  ld(B,H,0)
  ld(D,H,8)
  mask(D,1)
  take(E,F)
  take(A,H)
  cmp B,16
  hi Larray_not_found
  imm(B,0)
  cmp F,BigIntView
  ne 1f
  mov B,C
  shrq(B,63)
1:
  cmp B,D
  ne Larray_not_found
  ld(E,E,TYPED_DATA)
  imm(F,SEARCH_BIG)
  jump 50b
Lsearch_low:
  // Go on below the block that starts at E + 16.
  plus(E,16)
  minus(E,G)
  mov A,E
  shr_d A
  minus(A,1)
  jump Larray_scan_generic
Lsearch_last:
#ifdef __aarch64__
  clz A,A
  lsr A,A,2
  neg A,A
  add A,A,15
#else
  bsr eax,eax
#endif
  jump 1f
Lsearch_page:
  // Do not read the page after the last element.
  minus(E,G)
  mov A,E
  shr_d A
  jump Larray_scan_generic
Lsearch_hit:
#ifdef __aarch64__
  rbit A,A
  clz A,A
  lsr A,A,2
#else
  bsf eax,eax
#endif
1:
  plus(E,A)
  cmp E,H
  hs Larray_not_found
  minus(E,G)
  mov A,E
  shr_d A
  jump Larray_scan_found

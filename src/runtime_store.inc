Larray_append:
  entry
Larray_append_body:
  mov C,B
  untag C
  ld(B,C,ARR_LENGTH)
  mov R,C
  jump Lstore_index
// In: A = value, B = key, C = receiver
// Out: D = -1 if the write is denied
// Clobbers: A, B, C, E, F, G, H, T
// Preserves: P, K, J, S, R
Lset_index_value:
#ifdef __aarch64__
  asr D,B,47
  cmn D,CELL_SIGN
  eq Lset_own_symbol
Lset_value:
#endif
  entry
  rope_test B,D
  ne Lset_flat
  invoke(Lflatten_b)
Lset_flat:
  if_private B,D,Lprivate_write
  imm(D,ObjTag)
  cmp C,D
  hs Lset_property
  imm(D,ErrorTag)
  cmp C,D
  hs Lthrow_write_failed
  imm(D,ArrTag)
  cmp C,D
  hs 1f
  keep(A,B)
  mov A,C
  invoke(Lcallable)
  eq 2f
  literal Tag+MathObject
  cmp A,C
  eq 2f
  imm(D,Tag)
  mov E,C
  minus(E,D)
  cmp E,1
  ls Lthrow_write
  imm(D,StrTag)
  cmp C,D
  lo 3f
  // The own indices of a string are read-only.
  invoke(Larray_index)
  st(B,SP,8)
  cmp D,0
  negv 3f
  keep(C,D)
  mov A,C
  invoke(Larray_length)
  mov E,A
  take(C,D)
  cmp D,E
  hs 3f
  take(A,B)
  jump Lset_denied
3:
  mov R,C
  mov A,C
  invoke(Lprimitive_proto)
  mov C,A
  take(A,B)
  jump Lset_property_receiver
2:
  take(A,B)
  invoke(Lnative_object)
  jump Lset_property
1:
  invoke(Larray_index)
  cmp D,-1
  ne 8f
  mov R,C
  invoke(Larray_backing)
  jump Lset_property_receiver
8:
  untag C
  ld(E,C,ARR_CAPACITY)
  mask(E,FROZEN_FLAG)
  cmp E,0
  eq 1f
  cmp D,-2
  ne Larray_set_slow
  jump Lset_denied
1:
  cmp D,-2
  eq Larray_resize
  ld(E,C,ARR_BACKING)
  cmp E,0
  ne Larray_set_slow
  ld(E,C,ARR_CAPACITY)
  mask(E,LENGTH_LOCK)
  cmp E,0
  ne Larray_set_slow
  ld(E,S,INDEXED_PROTO)
  jnz(E,Larray_set_inherited)
Larray_set_plain:
  ld(E,C,ARR_LENGTH)
  cmp D,E
  hs Larray_set_dense
#ifdef __aarch64__
  ldr x17,[C,ARR_CAPACITY]
  tbnz x17,32,1f
  tst x17,ELEMENT_KIND
  b.EQ 2f
  cmp A,JS_TAG
  b.HS 1f
  tbz x17,30,2f
  fmov d31,A
  fcvtzs w15,d31
  scvtf d31,w15
  fmov x14,d31
  cmp A,x14
  b.NE 1f
  ldr E,[C,ARR_ELEMENTS]
  add E,E,D,lsl 3
  str w15,[E]
  leave
1:
  mov x16,C
  bl Larray_tagged
2:
#else
  test dword ptr [C+ARR_CAPACITY],INT_ELEMENTS
  jz 3f
  // Compiled stores need unpacked slots, so convert a short array.
  cmp qword ptr [C+ARR_LENGTH],PACKED_MIN
  jb 1f
  movq xmm0,A
  cvttsd2si dt,xmm0
  cvtsi2sd xmm1,dt
  movq E,xmm1
  cmp A,E
  jne 1f
  mov E,[C+ARR_ELEMENTS]
  mov [E+D*8],dt
  leave
3:
  mov E,Tag
  cmp A,E
  jb 2f
1:
  array_widen C
2:
#endif
  ld(E,C,ARR_ELEMENTS)
  shlq(D,3)
  plus(E,D)
  st(A,E,0)
  leave
// The elements of map and filter are defined, whatever a prototype has.
Larray_set_inherited:
  ld(E,K,SELF)
  imm(F,FnTag)
  cmp E,F
  lo Larray_set_slow
  untag E
  ld(E,E,8)
  ld(E,E,FLAGS)
  imm(F,HOSTED_METHOD)
  mask(E,F)
  jz(E,Larray_set_slow)
  ld(E,K,-16)
  untag E
  cmp E,C
  ne Larray_set_slow
  jump Larray_set_plain

Larray_set_dense:
  ld(B,C,ARR_LENGTH)
  cmp D,B
  lo 1f
  eq Lgrow_dense
  cmp D,SPARSE_MIN
  hs Lsparse_index
  plus(B,SPARSE_GAP)
  cmp D,B
  hi Lsparse_index
1:
  imm(B,DENSE_MAX)
  cmp D,B
  hs Lsparse_index
  mov B,D
  imm(R,0)
  jump Lstore_index

// The dense part of a sparse array grows. Once it fills a sixteenth of the
// length, move the other elements next to it. Check whenever it doubles.
Lgrow_dense:
  ld(E,C,ARR_BACKING)
  jz(E,1b)
  untag E
  ld(F,E,SPARSE_LENGTH)
  shlq(B,4)
  cmp B,F
  lo 1b
  mov B,D
  minus(B,1)
  mask(B,D)
  jnz(B,1b)
  cmp F,D
  ls 1b
  keep(A,D)
  keep(C,C)
  invoke(Larray_densify)
  take(C,D)
  take(A,D)
  jump 1b

// A = value, B = index, C = raw array. R selects the result on exit.
Lstore_index:
#ifndef __aarch64__
  // A number without a gap before it keeps the representation.
  cmp B,[C+ARR_LENGTH]
  ja 1f
  imm(D,Tag)
  cmp A,D
  jae 1f
  test dword ptr [C+ARR_CAPACITY],INT_ELEMENTS
  jz 2f
  cmp B,PACKED_MIN
  jb 1f
  movq xmm0,A
  cvttsd2si eax,xmm0
  cvtsi2sd xmm1,eax
  movq D,xmm1
  movq T,xmm0
  cmp D,T
  mov D,IntTag
  lea A,[A+D]
  je 2f
  movq A,xmm0
1:
#endif
  array_widen C
2:
  ld(D,C,ARR_CAPACITY)
  mov G,D
  mask(G,FROZEN_FLAG)
  cmp G,0
  ne Lthrow_push_fixed
  mov G,D
  mask(G,-SEALED_FLAG)
  mask(D,SEALED_FLAG-1)
  ld(E,C,ARR_ELEMENTS)
  ld(F,C,ARR_LENGTH)
  cmp B,D
  lo Lstore_length
  imm(H,DENSE_MAX)
  cmp B,H
  hs Lthrow_array_length
  invoke(Lgrow_elements)
  jump Lstore_length

// Grow raw array C through index B. D = capacity, E = buffer, F = length,
// G = flags. Return the buffer in E. Preserve A, B, C and F.
Lgrow_elements:
  entry
  jnz(D,1f)
  // An empty array can grow in its cell, see inline_elements.
  mov T,C
  plus(T,ARR_HEADER-8)
  cmp E,T
  ne 1f
  plus(E,8)
  st(E,C,ARR_ELEMENTS)
1:
  mov T,D
  shlq(T,3)
  plus(T,E)
  // Double small buffers. Grow large ones by half to fit more memory.
  mov H,D
  cmp D,0x100000
  lo 1f
  shrq(H,1)
1:
  plus(D,H)
  plus(D,8)
  cmp D,B
  hi 1f
  mov D,B
  plus(D,1)
1:
  imm(H,DENSE_MAX)
  cmp D,H
  ls 1f
  mov D,H
1:
  bits(G,D)
  st(G,C,ARR_CAPACITY)
  shlq(D,3)
  ld(G,S,HEAP)
  // Extend the last buffer without leaving its old contents on the heap.
  cmp T,G
  ne 2f
  mov G,E
  plus(D,G)
  mov H,S
  plus(H,SCRIPT_SIZE)
  cmp D,H
  hi Lthrow_limit
  st(D,S,HEAP)
  leave
2:
#ifdef __aarch64__
  // A small buffer may share the array header's allocation. Check the
  // exact tag before extending it within the current run.
  ldr H,[S,POOL_TOP]
  cmp T,H
  b.NE 1f
  add R,E,D
  ldr H,[S,POOL_END]
  cmp R,H
  b.HI Lgrow_copy
  add H,C,32
  cmp H,E
  csel H,C,E,EQ
  sub x17,R,H
  cmp x17,1008
  b.HI Lgrow_copy
  ldr x16,[S,POOL_START]
  cmp H,x16
  b.LO Lgrow_copy
  ldr x16,[S,POOL_TAG_BASE]
  add x16,x16,H,lsr 3
  sub T,T,H
  ldrb wh,[x16]
  cbz H,Lgrow_copy
  cmp T,H,lsl 3
  b.NE Lgrow_copy
  str R,[S,POOL_TOP]
  lsr D,x17,3
  strb wd,[x16]
  leave
1:
#endif
  // A large pooled buffer has a size word before its data. Extend only
  // the last allocation in this run, with its own matching size tag.
  ld(H,S,POOL_LARGE)
  cmp T,H
  ne Lgrow_copy
  minus(T,E)
  cmp T,1008
  ls Lgrow_copy
  imm(H,POOL_LIMIT)
  cmp D,H
  hi Lgrow_copy
  ld(H,S,POOL_START)
  cmp E,H
  ls Lgrow_copy
  mov H,E
  shrq(H,3)
  ld(R,S,POOL_TAG_BASE)
  plus(H,R)
  byte(h,H,-1)
  cmp H,127
  ne Lgrow_copy
  ld(H,E,-8)
  minus(H,1)
  shrq(T,3)
  cmp T,H
  ne Lgrow_copy
  ld(H,S,POOL_LARGE_END)
  mov R,E
  plus(R,D)
  cmp R,H
  ls 1f
  // A pooled run can end at the free tail left by Lpool_refill.
  // Split that tail in place instead of moving the entire array.
  ld(T,S,POOL_FREE)
  cmp H,T
  ne Lgrow_copy
  ld(T,H,8)
  cmp R,T
  hi Lgrow_copy
  keep(A,B)
  keep(C,D)
  keep(E,F)
  ld(A,H,0)
  mov B,T
  minus(B,R)
  cmp B,32
  lo 7f
  st(A,R,0)
  st(T,R,8)
  mov T,R
  mov A,R
7:
  st(A,S,POOL_FREE)
  st(T,S,POOL_LARGE_END)
  mov C,T
  minus(C,H)
  ld(A,S,POOL_USED)
  plus(A,C)
  st(A,S,POOL_USED)
  keep(H,C)
  mov A,S
  mov B,H
  mov C,T
  imm(D,0)
  system(js_leaf)
  take(H,C)
  shrq(C,3)
  shrq(H,3)
  ld(A,S,POOL_TAG_BASE)
  plus(A,H)
  imm(B,0)
  system(memset)
  take(E,F)
  take(C,D)
  take(A,B)
1:
  st(R,S,POOL_LARGE)
  shrq(D,3)
  plus(D,1)
  st(D,E,-8)
  leave
Lgrow_copy:
  // The ends in these registers can be the starts of dead cells. The collector
  // scans what Lreserve saves.
  imm(H,0)
  imm(T,0)
  imm(R,0)
  plus(G,7)
  mask(G,-8)
  st(G,S,HEAP)
  keep(B,C)
  mov B,D
  invoke(Lreserve)
  mov G,C
  take(B,C)
  st(G,C,ARR_ELEMENTS)
  mov D,F
#ifdef __aarch64__
  // Use the platform copy routine for at least 4 KiB of dense slots.
  cmp D,512
  b.LO 21f
  keep(A,B)
  keep(C,F)
  mov A,G
  mov B,E
  lsl C,D,3
  system(memcpy)
  take(C,F)
  take(A,B)
  b 3f
21:
  copy_elements E,G
#else
2:
  cmp D,0
  eq 3f
  ld(H,E,0)
  st(H,G,0)
  plus(E,8)
  plus(G,8)
  minus(D,1)
  jump 2b
#endif
3:
  ld(E,C,ARR_ELEMENTS)
  leave
Lstore_length:
  cmp F,B
  hi Lstore_element
  mov D,B
  plus(D,1)
  st(D,C,ARR_LENGTH)
  tagged H,ArrayHole
#ifdef __aarch64__
  dup v0.2d,H
  add D,E,F,lsl 3
1:
  sub x16,B,F
  cmp x16,4
  b.LO Lstore_holes
  stp q0,q0,[D],32
  add F,F,4
  b 1b
#endif
Lstore_holes:
  cmp F,B
  hs Lstore_element
  mov D,F
  shlq(D,3)
  plus(D,E)
  st(H,D,0)
  plus(F,1)
  jump Lstore_holes
Lstore_element:
  shlq(B,3)
  plus(E,B)
  st(A,E,0)
#ifndef __aarch64__
  array_value A
#endif
  cmp R,0
  eq 7f
  cmp R,1
  ne 8f
  take(A,C)
  leave
8:
  tag_array A,R
7:
  leave

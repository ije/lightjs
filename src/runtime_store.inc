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
  // A row answers a store to an object with a layout without a frame.
  // Everything else takes the full path.
  mov x9,StrTag
  eor x9,B,x9
  lsr x10,x9,47
  cbnz x10,Lset_index_full
  eor x10,C,OBJECT_TAG
  sub x11,x10,S
  cmp x11,SCRIPT_SIZE
  hs Lset_index_full
  ldr x11,[S,MEMBER_TABLE]
  cbz x11,Lset_index_full
  ldr x12,[x10,OBJ_KIND]
Lset_field:
  field_row x11,x9,x12,x13
  ldp x13,x14,[x11,FIELD_KEY]
  cmp x13,x9
  ccmp x14,x12,0,EQ
  ne 2f
  ldr x13,[x11,FIELD_AT]
  cbz x13,3f
  tbnz x13,2,Lset_index_full
  and x9,x12,0xffffffffffff
  and x14,x13,-8
  tbz x13,0,1f
  str A,[x10,x14]
  sub x10,x14,OBJ_HEADER
  mov D,0
  b Lfact_store
1:
  ldr x10,[x10,OBJ_HEADER]
  str A,[x10,x14]
  mov x10,x14
  mov D,0
  b Lfact_store
2:
  lsr x13,x12,48
  sub x13,x13,SHAPE_KIND
  cmp x13,OUTLINE_KIND-SHAPE_KIND
  hi Lset_index_full
  permanent_name x9,x13
  lo 3f
  str x30,[sp,-16]!
  bl Lrow_name
  ldr x30,[sp],16
  ne Lset_index_full
  mov B,StrTag
  orr B,B,x9
  b Lset_field
3:
  // A row of (key, layout, prototype) tells the next layout, which never
  // changes. The receiver has to be extensible, and the prototypes must not
  // have a setter or a read-only property.
  mov D,x10
  ldr H,[D,PROTO]
  member_bucket T,x11,B,x12,H
  sub T,T,ADD_CACHE_OFFSET
  ldp F,G,[T]
  cmp F,B
  ccmp G,x12,0,EQ
  ne Lset_index_full
  ldp F,G,[T,16]
  cmp F,H
  ne Lset_index_full
  // A private record does not affect other properties.
  ldr x10,[D,NONEXT]
  ldr x11,[D,OBJ_HEAD]
  and x10,x10,7
  orr x10,x10,x11
  cbnz x10,Lset_index_full
  stp B,x30,[sp,-16]!
  mov B,x9
  mov x10,H
  bl Lchain_place
  ldp B,x30,[sp],16
  ne Lset_index_full
  tbnz x16,0,Lset_index_full
  tbnz x16,2,Lset_index_full
  and x9,G,0xffffffffffff
  ldr H,[x9]
  lsr x10,G,48
  cmp x10,OUTLINE_KIND
  eq 4f
  str G,[D,OBJ_KIND]
  add D,D,H
  str A,[D,OBJ_HEADER-8]
  mov D,0
  b Lfact_join
4:
  // The vector is full when the number of fields is a power of two.
  sub F,H,8
  sub x11,F,1
  tst F,x11
  eq 5f
  ldr x10,[D,OBJ_HEADER]
  str A,[x10,F]
  str G,[D,OBJ_KIND]
  mov D,0
  b Lfact_join
5:
  // The full path learns from a named store that new objects need more room.
  ldr x10,[S,NAMED_STORE]
  cbnz x10,Lset_index_full
  entry
  mov C,D
  mov G,x9
  b Lshape_outline
Lset_index_full:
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
  // Use all of the cell.
  cmp D,SMALL_MAX/8
  ls 1f
  cmp D,WIDE_MAX/8
  hi 11f
  far_addr H,Lpage_class
  plus(H,D)
  byte(d,H,0)
  shlq(D,1)
  far_addr H,Lpage_words
  plus(H,D)
  ld16(d,H,0)
  jump 1f
11:
  plus(D,PAGE_WORDS-1)
  mask(D,-PAGE_WORDS)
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
  // A buffer with pages of its own can grow into free ones behind it.
  imm(H,WIDE_MAX)
  cmp D,H
  ls 1f
  keep(A,B)
  keep(C,D)
  keep(E,F)
  mov A,S
  mov B,E
  mov C,D
  system(js_page_resize)
  mov G,A
  take(E,F)
  take(C,D)
  take(A,B)
  jz(G,2f)
  leave
2:
  ld(G,S,HEAP)
1:
  plus(G,7)
  mask(G,-8)
  st(G,S,HEAP)
  keep(B,C)
  mov B,D
  reserve KIND_STORAGE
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

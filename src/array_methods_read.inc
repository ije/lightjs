// Truncate to an integer, saturating at the largest array-like length.
Larray_integer:
  entry
  invoke(Lto_number)
  mov B,A
  shlq(B,1)
  imm(C,0xffe0000000000000)
  cmp B,C
  hi 3f
  imm(C,0x8680000000000000)
  cmp B,C
  lo 2f
  shrq(A,63)
  imm(B,0x1fffffffffffff)
  cmp A,0
  eq 1f
  imm(A,0)
  minus(A,B)
  leave
1:
  mov A,B
  leave
2:
#ifdef __aarch64__
  fmov d0,A
  fcvtzs A,d0
#else
  movq xmm0,A
  cvttsd2si A,xmm0
#endif
  leave
3:
  imm(A,0)
  leave

Larray_length:
  entry
  imm(B,ArrTag)
  cmp A,B
  lo 2f
  imm(B,ErrorTag)
  cmp A,B
  hs 1f
  untag A
  array_length A,A,B
  leave
1:
  imm(B,ObjTag)
  cmp A,B
  lo 3f
2:
  mov B,A
  addr(A,Llength_name)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  invoke(Larray_integer)
  cmp A,0
  negv 3f
  leave
3:
  imm(A,0)
  leave

Larray_relative:
  entry
  invoke(Larray_integer)
  ld(B,R,ARRAY_METHOD_LEN)
  cmp A,0
  negv 1f
  cmp A,B
  lo 2f
  mov A,B
  leave
1:
  plus(A,B)
  cmp A,B
  ls 2f
  imm(A,0)
2:
  leave

// Find a word in the slots of an array. Equal bits decide.
// In: B = first slot, C = count, D = word
// Out: A = index of the first match, or the count if there is none
// Clobbers: B, T, x16, v0-v6
// Preserves: C, D, E, F, G, H, P, K, J, S, R
Lfind_word:
  imm(A,0)
#ifdef __aarch64__
  dup v0.2d,D
  b 2f
1:
  ldp q1,q2,[B]
  ldp q3,q4,[B,32]
  cmeq v1.2d,v1.2d,v0.2d
  cmeq v2.2d,v2.2d,v0.2d
  cmeq v3.2d,v3.2d,v0.2d
  cmeq v4.2d,v4.2d,v0.2d
  orr v5.16b,v1.16b,v2.16b
  orr v6.16b,v3.16b,v4.16b
  orr v5.16b,v5.16b,v6.16b
  addp d5,v5.2d
  fmov x16,d5
  cbnz x16,3f
  add B,B,64
  add A,A,8
2:
  sub x16,C,A
  cmp x16,8
  b.HS 1b
#endif
3:
  cmp A,C
  hs 4f
  ld(T,B,0)
  cmp T,D
  eq 4f
  plus(B,8)
  plus(A,1)
  jump 3b
4:
  ret

// Set the flags to EQ when C is an array of this realm with no indexed
// properties outside its dense storage or on its prototypes. Untag C.
Larray_plain:
  imm(T,ArrTag)
  xorq(C,T)
  mov T,C
  minus(T,S)
  cmp T,SCRIPT_SIZE
  hs 1f
  array_widen C
  ld(T,C,24)
  cmp T,0
  ne 1f
  ld(T,S,INDEXED_PROTO)
1:
  cmp T,0
  ret

Larray_new:
  entry
  mov D,A
  imm(B,0xffffffff)
  cmp D,B
  hi Lthrow_array_length
  jump Lmake_holes

// Look up the element each time so earlier callbacks can change later slots.
Larray_read:
  ld(C,R,ARRAY_METHOD_VIEW)
  cmp C,0
  eq 1f
  entry
  ld(B,C,TYPED_COUNT)
  cmp A,B
  lo 2f
  ld(B,R,ARRAY_METHOD_ID)
  cmp B,ARRAY_METHOD_indexOf
  eq 3f
  cmp B,ARRAY_METHOD_lastIndexOf
  ne Lreturn_undefined
3:
  tagged A,ArrayHole
  leave
2:
  mov D,A
  invoke(Ltyped_load)
  mov A,E
  leave
1:
  ld(C,R,ARRAY_METHOD_OBJ)
Larray_get:
  entry
  imm(D,ArrTag)
  cmp C,D
  lo 2f
  imm(D,ErrorTag)
  cmp C,D
  hs 3f
  untag C
  ld(D,C,0)
  cmp A,D
  hs 1f
  ld(D,C,16)
  mov E,A
  shlq(E,3)
  plus(E,D)
  ld(E,E,0)
  tagged F,ArrayHole
  cmp E,F
  eq 1f
  array_value E
  mov A,E
  leave
1:
  mov B,A
  array_method_number B
  tag_array A,C
  ld(C,C,24)
  cmp C,0
  ne 5f
  ld(E,S,INDEXED_PROTO)
  cmp E,0
  eq 7f
  mov C,S
  plus(C,ARRAY_PROTO)
  imm(D,ObjTag)
  bits(C,D)
5:
  // A numeric key needs no user conversion. Reclaim its temporary string
  // on a miss, unless a proxy could have run user code during the lookup.
  ld(E,S,HEAP)
  keep(E,B)
  invoke(Lfind_property)
  take(F,B)
  imm(G,ObjTag)
  cmp E,G
  hs 5f
  cmp D,0
  ne Larray_backing_found
  // An index built in a full pool follows the key. Keep it.
  ld(G,S,HEAP)
  minus(G,F)
  cmp G,64
  hs 7f
  st(F,S,HEAP)
  jump 7f
5:
  mov C,E
  jump 6f
2:
  array_method_number A
  imm(D,StrTag)
  cmp C,D
  hs 2f
  // A built-in function. Its missing indices are holes.
  keep(A,C)
  mov B,A
  mov A,C
  imm(C,InOp)
  invoke(Lbinary)
  tagged E,2
  cmp A,E
  take(A,C)
  eq 7f
2:
  mov B,C
  imm(C,At)
  invoke(Lbinary)
  leave
3:
  imm(D,ObjTag)
  cmp C,D
  lo 2b
4:
  mov B,A
  array_method_number B
  mov A,C
6:
  // Methods that skip holes must observe a proxy's has trap before get.
  ld(E,R,ARRAY_METHOD_ID)
  cmp E,ARRAY_METHOD_shift
  lo 8f
  ne 6f
  cmp B,0
  eq 8f
6:
  cmp E,ARRAY_METHOD_at
  lo 9f
  cmp E,ARRAY_METHOD_indexOf
  lo 8f
  cmp E,ARRAY_METHOD_find
  lo 9f
  cmp E,ARRAY_METHOD_concat
  lo 8f
  cmp E,ARRAY_METHOD_splice
  ls 9f
  cmp E,ARRAY_METHOD_flatMap
  lo 8f
  cmp E,ARRAY_METHOD_flat
  ls 9f
  cmp E,ARRAY_METHOD_sort
  ne 8f
9:
  keep(A,B)
  keep(C,R)
  mov A,C
  imm(C,InOp)
  invoke(Lbinary)
  tagged E,2
  cmp A,E
  take(C,R)
  take(A,B)
  eq 7f
8:
  invoke(Llookup_receiver)
  cmp D,0
  ne 5f
7:
  tagged A,ArrayHole
5:
  leave
Larray_backing_found:
  mov R,A
  jump Llookup_result

// D is nonzero if both inherited descriptors still select Array.
Larray_default_species:
  entry
  // Both slots belong to the built-ins. Recheck their values since an
  // assignment can change the constructor without replacing its slot.
  ld(D,S,ARRAY_SPECIES_CACHE)
  ld(R,S,ARRAY_SPECIES_CACHE+8)
  jnz(D,1f)
  ld(C,S,ARRAY_NATIVE)
  jz(C,6f)
  tagged B,IteratorSymbol+2
  invoke(Lscan_prototype)
  jz(D,6f)
  mov R,D
  mov C,S
  plus(C,ARRAY_PROTO)
  addr(B,Lconstructor_key)
  invoke(Lscan_prototype)
  jz(D,6f)
  st(D,S,ARRAY_SPECIES_CACHE)
  st(R,S,ARRAY_SPECIES_CACHE+8)
1:
  ld(E,R,24)
  cmp E,ACCESSOR+CONFIG
  ne 6f
  ld(E,R,16)
  tagged F,CollectionSpecies
  cmp E,F
  ne 6f
  ld(E,D,24)
  cmp E,WRITABLE+CONFIG
  ne 6f
  ld(E,D,16)
  tagged F,ArrayCtor
  cmp E,F
  ne 6f
  leave
6:
  imm(D,0)
  leave

// Only actual arrays consult constructor and @@species.
// Return nonzero if slice or splice already copied the requested range.
Larray_species:
  entry
  ld(E,R,ARRAY_METHOD_VIEW)
  cmp E,0
  eq 1f
  ld(C,R,ARRAY_METHOD_ID)
  cmp C,ARRAY_METHOD_filter
  eq 5f
  invoke(Ltyped_species_new)
  imm(B,2)
  st(B,R,ARRAY_METHOD_CUSTOM)
  jump Larray_empty_result
1:
  // A local array without a backing object inherits its constructor.
  // Check both live descriptors before skipping the standard getter.
  ld(C,R,ARRAY_METHOD_OBJ)
  imm(B,ArrTag)
  xorq(C,B)
  mov B,C
  minus(B,S)
  cmp B,SCRIPT_SIZE
  hs 6f
  ld(B,C,24)
  jnz(B,6f)
  ld(B,S,ARRAY_NATIVE)
  jnz(B,1f)
  // The first copy needs the object of the constructor to look at.
  keep(A,A)
  tagged C,ArrayCtor
  invoke(Lnative_object)
  take(A,B)
1:
  invoke(Larray_default_species)
  jz(D,6f)
  // With the default species, copy dense slots into a fresh array,
  // preserving holes and numeric element kinds.
  ld(D,R,ARRAY_METHOD_ID)
  cmp D,ARRAY_METHOD_slice
  eq 8f
  cmp D,ARRAY_METHOD_splice
  ne 5f
  ld(B,R,ARRAY_METHOD_START)
  jump 9f
8:
  ld(B,R,ARRAY_METHOD_I)
9:
  imm(D,DENSE_MAX)
  cmp A,D
  hs 5f
  ld(C,R,ARRAY_METHOD_OBJ)
  untag C
  ld(D,C,0)
  ld(F,S,INDEXED_PROTO)
  jnz(F,5f)
  mov G,A
  plus(G,B)
  cmp G,D
  hi 5f
  ld(D,C,16)
  ld(E,C,8)
  imm(F,ELEMENT_KIND)
  mask(E,F)
  bits(E,A)
  shlq(B,3)
  plus(B,D)
  array_bytes C,A
  invoke(Lallocate_cell)
  inline_elements D,C,A
  st(A,C,0)
  st(E,C,8)
  st(D,C,16)
  imm(F,0)
  st(F,C,24)
  tag_array E,C
  st(E,R,ARRAY_METHOD_OUT)
  cmp A,1
  hi 3f
  lo 4f
  ld(F,B,0)
  st(F,D,0)
4:
  imm(A,1)
  leave
3:
  mov C,A
  shlq(C,3)
  mov A,D
  system(memcpy)
  leave
5:
  invoke(Larray_new)
  jump Larray_empty_result
6:
  keep(A,R)
  ld(A,R,ARRAY_METHOD_OBJ)
  imm(C,ArrayIs)
  invoke(Lunary)
  tagged B,3
  cmp A,B
  ne 3f
  ld(B,R,ARRAY_METHOD_OBJ)
  addr(A,Lconstructor_key)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  imm(B,Tag)
  cmp A,B
  eq 3f
  imm(B,FnTag)
  cmp A,B
  lo 2f
  mov C,A
  untag C
  ld(D,C,8)
  addr(E,Lrealm_descriptor)
  cmp D,E
  ne 1f
  ld(D,C,32)
  tagged E,ArrayCtor
  cmp D,E
  eq 3f
  jump 1f
2:
  imm(B,ArrTag)
  cmp A,B
  hs 1f
  invoke(Lcallable)
  ne Lthrow_species
1:
  mov B,A
  tagged A,IteratorSymbol+2
  imm(C,At)
  invoke(Lbinary)
  mov C,A
  imm(B,Tag)
  minus(C,B)
  cmp C,1
  hi 4f
3:
  tagged A,ArrayCtor
4:
  take(B,R)
  imm(C,1)
  invoke(Larray_result)
  st(B,R,ARRAY_METHOD_CUSTOM)
Larray_empty_result:
  st(A,R,ARRAY_METHOD_OUT)
  imm(A,0)
  leave

Larray_append_filled:
  ld(B,R,ARRAY_METHOD_FILLED)
  mov C,B
  plus(C,1)
  st(C,R,ARRAY_METHOD_FILLED)
Larray_define:
  ld(C,R,ARRAY_METHOD_OUT)
  ld(D,R,ARRAY_METHOD_CUSTOM)
  tagged E,ArrayHole
  cmp A,E
  ne 1f
  ret
1:
  cmp D,2
  ne Larray_data
  untag C
  mov D,B
  jump Ltyped_write

Larray_finish_length:
  ld(A,R,ARRAY_METHOD_FILLED)
  array_method_number A
  ld(C,R,ARRAY_METHOD_OUT)
  string_key Llength_name
  jump Larray_set

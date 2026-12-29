Larray_keys:
  untag A
  ld(G,A,ARR_BACKING)
  cmp G,0
  eq 6f
  keep(A,R)
  mov A,G
  mov C,R
  invoke(Lunary)
  take(B,R)
  cmp R,OwnSymbols
  eq Larray_keys_done
  mov G,A
  untag G
  mov A,B
6:
  keep(G,R)
  keep(A,R)
  imm(C,91)
  invoke(Lunary)
  take(B,R)
  take(G,R)
  cmp R,OwnSymbols
  eq Larray_keys_done
  keep(G,R)
  keep(A,R)
  untag A
  ld(C,B,ARR_LENGTH)
  ld(B,B,ARR_ELEMENTS)
  mov E,C
  cmp G,0
  eq 6f
  ld(G,G,ARR_LENGTH)
  plus(E,G)
6:
  plus(E,1)
  shlq(E,3)
  record_cell D,E
  st(D,A,ARR_ELEMENTS)
  imm(R,0)
1:
  cmp R,C
  eq 3f
  ld(E,B,0)
  plus(B,8)
  tagged F,ArrayHole
  cmp E,F
  eq 2f
  keep(B,C)
  keep(D,R)
#ifdef __aarch64__
  ucvtf d0,R
#else
  cvtsi2sd xmm0,R
#endif
  fpout(A)
  invoke(Lformat_number)
  invoke(Lpool_string)
  imm(B,StrTag)
  bits(A,B)
  take(D,R)
  take(B,C)
  st(A,D,0)
  plus(D,8)
2:
  plus(R,1)
  jump 1b
3:
  take(A,R)
  cmp R,OwnNames
  eq 8f
  cmp R,DefineMany
  ne 4f
8:
  addr(B,Llength_name)
  imm(C,StrTag)
  bits(B,C)
  st(B,D,0)
  plus(D,8)
4:
  take(G,R)
  cmp G,0
  eq 7f
  ld(F,G,ARR_LENGTH)
  ld(G,G,ARR_ELEMENTS)
6:
  cmp F,0
  eq 7f
  ld(B,G,0)
  st(B,D,0)
  plus(G,8)
  plus(D,8)
  minus(F,1)
  jump 6b
7:
  mov B,A
  untag B
  ld(C,B,ARR_ELEMENTS)
  minus(D,C)
  shrq(D,3)
  st(D,B,ARR_LENGTH)
  st(D,B,ARR_CAPACITY)
  mov H,D
  ld(F,B,ARR_ELEMENTS)
  cmp G,0
  eq Larray_keys_done
  jump Lsort_keys
Larray_keys_done:
  leave

// List the keys of an ordinary object whose layout has only names for a loop.
// In: A = value
// Out: EQ and A = tagged array, or NE and A unchanged
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lkey_list:
  entry
  mov C,A
  shrq(C,48)
  imm(D,0xfffd)
  cmp C,D
  ne 2f
  mov C,A
  untag C
  invoke(Llayout_keys)
  ne 2f
  minus(E,D)
  cmp E,8
  lo 2f
  mov C,E
  plus(C,ARR_HEADER)
  invoke(Lallocate_cell)
  mov F,E
  shrq(F,3)
  st(F,C,ARR_LENGTH)
  st(F,C,ARR_CAPACITY)
  imm(F,0)
  st(F,C,ARR_BACKING)
  mov B,C
  plus(B,ARR_HEADER)
  st(B,C,ARR_ELEMENTS)
  plus(E,D)
  imm(G,StrTag)
1:
  ld(F,D,0)
  plus(D,8)
  bits(F,G)
  st(F,B,0)
  plus(B,8)
  cmp D,E
  lo 1b
  tag_array A,C
  cmp A,A
2:
  leave

// Shape and inline keys are enumerable and in insertion order.
Lshape_names:
  // Slots have no symbols.
  cmp R,OwnSymbols
  eq 33f
  object_slots D,C,1f
  jump Lslots_names
1:
  keep(C,C)
  invoke(Lkey_list)
  take(C,D)
  eq Larray_keys_done
33:
  ld(E,C,OBJ_KIND)
  untag E
  ld(D,E,0)
#ifdef __aarch64__
  shape_keys E,D
#endif
  plus(E,8)
  imm(G,8)
  // Leave out private names, and the names or the symbols if R asks for that.
  mov F,E
  mov H,E
  plus(H,D)
31:
  cmp F,H
  hs 3f
  ld(T,F,0)
  plus(F,8)
  if_hidden T,B,wb,32f
  cmp R,OwnSymbols
  ne 31b
30:
  minus(D,8)
  jump 31b
32:
  if_private_key T,B,wb,30b
  cmp R,OwnSymbols
  eq 31b
  cmp R,DefineMany
  eq 31b
  jump 30b
Lobject_keys:
  inline_size C,D,1f
  cmp R,OwnSymbols
  eq 1f
  mov E,C
  plus(E,32)
  shrq(D,1)
  imm(G,16)
3:
  mov A,D
  shrq(A,3)
  keep(E,G)
  keep(A,A)
  invoke(Larray_new)
  take(H,C)
  take(C,G)
  mov B,A
  untag B
  ld(F,B,ARR_ELEMENTS)
  mov D,F
  mov E,H
2:
  cmp E,0
  eq Lsort_keys
  ld(B,C,0)
  plus(C,G)
  if_hidden B,T,wt,21f
  cmp R,OwnSymbols
  eq 2b
  imm(T,StrTag)
  bits(B,T)
  jump 23f
21:
  if_private_key B,T,wt,2b
  cmp R,OwnSymbols
  eq 22f
  cmp R,DefineMany
  ne 2b
22:
  ld(B,B,-SYMBOL_TEXT)
23:
  st(B,D,0)
  plus(D,8)
  minus(E,1)
  jump 2b
1:
  // Descriptors link newest first. Fill the key array from the end.
  ld(B,C,OBJ_KIND)
  cmp B,DeferredMarker
  ne 1f
  imm(B,0)
  invoke(Lmodule_access)
1:
  invoke(Lclosure_expand)
  keep(C,R)
  imm(C,91)
  invoke(Lunary)
  take(C,R)
  mov B,A
  untag B
  mov D,C
  imm(F,0)
  imm(E,0)
  cmp R,OwnSymbols
  eq 2f
  ld(H,C,OBJ_KIND)
  cmp H,TypedMarker
  ne 1f
  ld(E,C,TYPED_COUNT)
  mov H,E
  jump 3f
1:
  object_slots H,C,2f
  ld(E,H,ARR_LENGTH)
  ld(H,H,SLOTS_USED)
3:
  shlq(H,3)
  plus(F,H)
2:
  keep(E,R)
  keep(C,C)
1:
  ld(D,D,PROP_NEXT)
  cmp D,0
  eq 2f
  plus(F,8)
  jump 1b
2:
  record_cell E,F
  // Keep the cell alive while the index strings are created.
  st(E,B,ARR_ELEMENTS)
  plus(F,E)
  imm(H,0)
3:
  ld(C,C,PROP_NEXT)
  cmp C,0
  eq 6f
  ld(D,C,PROP_KEY)
  if_private D,E,3b
  imm(E,Tag)
  cmp D,E
  hs 4f
  cmp R,OwnSymbols
  eq 3b
  imm(E,StrTag)
  bits(D,E)
  cmp R,Keys
  ne 5f
  ld(E,C,PROP_FLAGS)
  mov T,E
  mask(T,GLOBAL_ALIAS)
  cmp T,0
  eq 7f
  ld(T,C,PROP_ALIAS)
  ld(T,T,0)
  tagged E,ArrayHole
  cmp T,E
  eq Lthrow_uninitialized_entry
  ld(E,C,PROP_FLAGS)
7:
  mask(E,ENUMERABLE)
  cmp E,0
  eq 3b
  jump 5f
4:
  cmp R,OwnSymbols
  eq 5f
  cmp R,DefineMany
  ne 3b
5:
  minus(F,8)
  st(D,F,0)
  plus(H,1)
  jump 3b
6:
  // A hole in the slots of an object has no key.
  take(C,D)
  take(E,R)
  mov D,C
  imm(C,0)
  object_slots T,D,1f
  mov C,T
1:
  cmp E,0
  eq 2f
  minus(E,1)
  jz(C,3f)
  mov D,E
  shlq(D,3)
  ld(T,C,ARR_ELEMENTS)
  plus(D,T)
  ld(D,D,0)
  tagged T,ArrayHole
  cmp D,T
  eq 1b
3:
  plus(H,1)
  keep(C,D)
  keep(A,B)
  keep(F,H)
  keep(E,R)
  mov A,E
  jz(C,3f)
  ld(B,C,SLOTS_BASE)
  plus(A,B)
  invoke(Lslots_text)
  jump 4f
3:
  invoke(Llength_number_value)
  invoke(Lformat_number)
  invoke(Lpool_string)
4:
  imm(B,StrTag)
  bits(A,B)
  take(E,R)
  take(F,H)
  minus(F,8)
  st(A,F,0)
  take(A,B)
  take(C,D)
  jump 1b
2:
  st(F,B,ARR_ELEMENTS)
  st(H,B,ARR_LENGTH)
  st(H,B,ARR_CAPACITY)
  // With slots, no key in the list is an index.
  jz(C,Lsort_keys)
  cmp R,DefineMany
  eq Lsort_keys
  leave
// Stable order: array indices, other strings, then symbols.
// In: A = tagged key array, F = its keys, H = key count, open entry frame
// Out: A = the same array, sorted in O(n log n)
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S
Lsort_keys:
  cmp H,2
  lo 9f
  mov R,A
  // Most lists are already in order.
  mov G,F
  mov T,H
  imm(E,0)
1:
  ld(B,G,0)
  invoke(Lkey_rank)
  cmp A,E
  lo 2f
  mov E,A
  plus(G,8)
  minus(T,1)
  cmp T,0
  ne 1b
  mov A,R
9:
  leave
2:
  cmp H,12
  hi 3f
  // Insert each key into a short list.
  shlq(H,3)
  plus(H,F)
21:
  ld(B,G,0)
  invoke(Lkey_rank)
  mov E,A
  mov T,G
  keep(B,E)
22:
  ld(B,T,-8)
  invoke(Lkey_rank)
  cmp A,E
  ls 23f
  st(B,T,0)
  minus(T,8)
  cmp T,F
  hi 22b
23:
  take(B,E)
  st(B,T,0)
  plus(G,8)
  cmp G,H
  lo 21b
  mov A,R
  leave
3:
  // Merge pairs of rank and key between two halves of one buffer.
  mov T,H
  shlq(T,5)
  record_cell T,T
  keep(R,F)
  mov G,T
3:
  ld(B,F,0)
  plus(F,8)
  invoke(Lkey_rank)
  st(A,G,0)
  st(B,G,8)
  plus(G,16)
  minus(H,1)
  cmp H,0
  ne 3b
  // R = bytes per half, T = run size, A = source, E = its end, B = output.
  mov R,G
  minus(R,T)
  mov A,T
  mov E,G
  mov B,G
  imm(T,16)
4:
  mov F,A
  plus(F,T)
  cmp F,E
  ls 41f
  mov F,E
41:
  mov G,F
  mov H,F
  plus(H,T)
  cmp H,E
  ls 5f
  mov H,E
5:
  cmp A,F
  hs 6f
  ld(C,A,0)
  cmp G,H
  hs 51f
  ld(D,G,0)
  cmp C,D
  hi 61f
51:
  ld(D,A,8)
  plus(A,16)
  jump 7f
6:
  cmp G,H
  hs 8f
61:
  ld(C,G,0)
  ld(D,G,8)
  plus(G,16)
7:
  st(C,B,0)
  st(D,B,8)
  plus(B,16)
  jump 5b
8:
  mov A,H
  cmp A,E
  lo 4b
  // The output becomes the source of the next pass.
  mov A,B
  minus(A,R)
  mov C,E
  mov E,B
  mov B,C
  minus(B,R)
  shlq(T,1)
  cmp T,R
  lo 4b
  take(R,F)
1:
  ld(C,A,8)
  st(C,F,0)
  plus(A,16)
  plus(F,8)
  cmp A,E
  lo 1b
  mov A,R
  leave

// In: B = tagged key
// Out: A = array index, 2^32-1 for another string or 2^32 for a symbol
// Clobbers: C, D
// Preserves: B, E, F, G, H, T, P, K, J, S, R
Lkey_rank:
  imm(C,StrTag)
  cmp B,C
  hs 1f
  imm(A,0x100000000)
  ret
1:
  mov C,B
  untag C
  byte(d,C,0)
  cmp D,48
  lo 4f
  ne 2f
  byte(d,C,1)
  cmp D,0
  ne 4f
2:
  imm(A,0)
1:
  byte(d,C,0)
  cmp D,0
  eq 3f
  minus(D,48)
  cmp D,9
  hi 4f
  shlq(A,1)
  plus(D,A)
  shlq(A,2)
  plus(A,D)
  imm(D,0xffffffff)
  cmp A,D
  hs 4f
  plus(C,1)
  jump 1b
3:
  ret
4:
  imm(A,0xffffffff)
  ret

Ldefine_many:
  mov R,B
  keep(A,B)
  mov A,B
  invoke(Lis_object)
  lo Lthrow_define_properties
  ld(A,SP,0)
  invoke(Lto_object)
  st(A,SP,0)
  imm(C,DefineMany)
  invoke(Lunary)
  untag A
  ld(B,A,ARR_ELEMENTS)
  ld(D,A,ARR_LENGTH)
  // Read every descriptor into a record before the first definition.
  imm(E,DESC_SIZE+8)
  product E,D
  record_cell E,E
  shlq(D,3)
  plus(D,B)
  // [SP] is the start of the record, [SP+8] its end and [SP+16] the source.
  keep(E,E)
1:
  cmp B,D
  eq 3f
  ld(A,B,0)
  plus(B,8)
  keep(B,D)
  keep(A,A)
  ld(B,SP,48)
  imm(C,Enumerable)
  invoke(Lbinary)
  tagged B,3
  cmp A,B
  ne 2f
  ld(A,SP,0)
  ld(B,SP,48)
  imm(C,At)
  invoke(Lbinary)
  invoke(Lread_descriptor)
  ld(E,SP,40)
  st(A,E,DESC_VALUE)
  st(B,E,DESC_SETTER)
  st(C,E,DESC_FLAGS)
  st(D,E,DESC_PRESENT)
  ld(A,SP,0)
  st(A,E,DESC_SIZE)
  plus(E,DESC_SIZE+8)
  st(E,SP,40)
2:
  plus(SP,16)
  take(B,D)
  jump 1b
3:
  take(E,F)
4:
  cmp E,F
  eq 5f
  mov A,E
  ld(B,E,DESC_SIZE)
  mov C,R
  keep(E,F)
  if_proxy C,D,H,7f
  imm(D,ErrorTag)
  cmp C,D
  hs 6f
  invoke(Lapply_array_descriptor)
  jump 8f
6:
  invoke(Lfind_own)
  invoke(Lapply_descriptor)
  jump 8f
7:
  invoke(Lpartial_descriptor)
  mov E,A
  drop_proto E,C,D
  mov A,R
  ld(B,SP,0)
  ld(B,B,DESC_SIZE)
  imm(C,RefDefine)
  invoke(Lproxy_call)
8:
  take(E,F)
  tagged B,3
  cmp A,B
  ne Lthrow_define_many
  plus(E,DESC_SIZE+8)
  jump 4b
5:
  plus(SP,16)
  mov A,R
  leave

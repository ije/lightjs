Lcall_setter:
  entry
  mov B,E
  minus(B,S)
  cmp B,SCRIPT_SIZE
  lo 1f
  keep(A,R)
  mov A,F
  mov B,E
  invoke(Lrealm_value)
  mov F,A
  take(A,R)
1:
  keep(F,R)
  keep(A,A)
  mov B,SP
  imm(A,1)
  invoke(Ldispatch)
  take(A,B)
  plus(SP,16)
  leave

Lput_property:
  entry
  invoke(Lfind_own)
  cmp D,0
  ne 1f
  invoke(Ladd_property)
1:
  invalidate_method_write C,D
  invalidate_iteration D,E
  st(A,D,PROP_VALUE)
  leave

Lown_literal:
  cmp R,OwnData
  ne 2f
  imm(C,ObjTag)
  xorq(C,E)
  mov D,C
  minus(D,S)
  cmp D,SCRIPT_SIZE
  hs Lliteral_check_proto
#ifdef __aarch64__
  ldr D,[C,OBJ_KIND]
  lsr D,D,48
  fold_attributes D
  sub D,D,SHAPE_KIND
  cmp D,OUTLINE_KIND-SHAPE_KIND
  hi 3f
  ldr D,[C,NONEXT]
  tbnz D,0,3f
  // Private names also come here, and need an extensible object. Other values
  // are not keys yet.
  lsr D,B,48
  mov G,StrTag>>48
  cmp D,G
  eq 1f
  if_symbol B,D,1f
  b 3f
1:
  mov C,E
  mov R,E
  bl Lput_data
  mov A,R
  leave
3:
#else
  mov D,[C+OBJ_KIND]
  shr D,48
  fold_attributes D
  sub D,SHAPE_KIND
  cmp D,1
  ja 3f
  test byte ptr [C+NONEXT],1
  jnz 3f
  // Other values are not keys yet.
  mov D,B
  shr D,48
  cmp D,(StrTag>>48)&65535
  je 1f
  if_symbol B,D,1f
  jmp 3f
1:
  mov C,E
  mov R,E
  call Lput_data
  mov A,R
  leave
3:
#endif
  imm(F,StrTag)
  xorq(F,B)
  mov G,F
  shrq(G,47)
  cmp G,0
  ne Lliteral_check_proto
  ld(D,C,OBJ_KIND)
  cmp D,0
  ne 3f
  ld(G,C,0)
  // An insertion into a watched prototype ends the epoch.
  ld(H,C,NONEXT)
  mask(H,1+WATCHED_PROTO)
  bits(G,H)
  cmp G,0
  ne Lliteral_check_proto
  jump 4f
3:
  minus(D,INLINE_BASE)
  cmp D,INLINE_BYTES
  hs Lliteral_check_proto
4:
  mov G,C
  plus(G,OBJ_HEADER)
  plus(G,D)
  ld(H,S,HEAP)
  cmp G,H
  ne Lliteral_check_proto
  mov B,F
  invoke(Linline_find)
  cmp D,E
  ne 3f
  plus(E,16)
  mov F,S
  plus(F,SCRIPT_SIZE)
  cmp E,F
  hi Lthrow_limit
  st(E,S,HEAP)
  minus(E,C)
  plus(E,INLINE_BASE-OBJ_HEADER)
  st(E,C,OBJ_KIND)
  st(B,D,0)
3:
  st(A,D,8)
  tag_object A,C
  leave
2:
  cmp R,OwnProto
  eq Lliteral_check_proto
  imm(D,FnTag)
  cmp A,D
  lo Lliteral_check_proto
  mov D,A
  untag D
  ld(F,D,8)
  ld(F,F,FLAGS)
  mask(F,METHOD)
  cmp F,0
  eq Lliteral_check_proto
  ld(F,D,HOME_OBJECT)
  cmp F,0
  ne Lliteral_check_proto
  st(E,D,HOME_OBJECT)
Lliteral_check_proto:
  cmp R,OwnProto
  ne 1f
  tagged C,1
  cmp A,C
  eq 2f
  invoke(Lis_object)
  lo 3f
2:
  mov C,E
  untag C
  st(A,C,PROTO)
3:
  mov A,E
  leave
1:
  keep(E,A)
  mov C,E
  cmp R,OwnData
  ne 1f
  imm(D,ObjTag)
  cmp C,D
  lo 1f
  maybe_index B,1f
  invoke(Lput_data)
  take(A,B)
  leave
1:
  imm(D,ArrTag)
  cmp C,D
  lo 7f
  imm(D,ErrorTag)
  cmp C,D
  hs 7f
  invoke(Larray_backing)
7:
  invoke(Lattr_pair)
  jnz(D,Lliteral_done)
  invoke(Lfind_own)
  cmp D,0
  ne 7f
  sealed_object F,C
  ne Lthrow_not_definable
  invoke(Lattr_accessor)
  jnz(D,Lliteral_done)
  invoke(Ladd_property)
  jump 1f
7:
  invalidate_prototype C
  if_private B,F,7f
  jump 1f
7:
  imm(F,Tag)
  cmp R,OwnGet
  ne 8f
  ld(G,D,PROP_VALUE)
  cmp G,F
  eq 1f
  jump Lthrow_redefine
8:
  cmp R,OwnSet
  ne Lthrow_redefine
  ld(G,D,PROP_SETTER)
  cmp G,F
  ne Lthrow_redefine
1:
  cmp R,OwnData
  eq 1f
  keep(A,D)
  invoke(Lkey_name)
  take(A,D)
1:
  imm(E,WRITABLE+ENUMERABLE+CONFIG)
  cmp R,OwnData
  eq 1f
  cmp R,OwnNamed
  ne 2f
1:
  st(A,D,PROP_VALUE)
  jump 4f
2:
  ld(F,D,PROP_FLAGS)
  mask(F,ACCESSOR)
  cmp F,0
  ne 3f
  imm(F,Tag)
  st(F,D,PROP_VALUE)
  st(F,D,PROP_SETTER)
3:
  imm(E,ACCESSOR+ENUMERABLE+CONFIG)
  cmp R,OwnSet
  eq 5f
  st(A,D,PROP_VALUE)
  jump 4f
5:
  st(A,D,PROP_SETTER)
4:
  st(E,D,PROP_FLAGS)
  take(A,B)
  leave
// A layout has the accessor.
Lliteral_done:
  untag_key B
  invoke(Lkey_name)
  take(A,B)
  leave

// A = value, B = normalized key, C = raw object. Link the new property
// at OBJ_HEAD and return it in D. Preserve A..C.
// In: A = value, B = normalized key, C = raw object
// Out: D = new property
// Clobbers: E, F, T
// Preserves: A, B, C, G, H, P, K, J, S, R
Ladd_property:
  object_slots D,C,1f
  imm(D,Tag)
  cmp B,D
  hs 1f
  byte(d,B,0)
  minus(D,48)
  cmp D,9
  ls Ladd_indexed
1:
  ld(D,C,OBJ_KIND)
  cmp D,Arguments
  ne 1f
  entry
  invoke(Larguments_expand)
  invoke(Lproperty_append)
  leave
1:
  cmp D,StringBox
  ne 1f
  entry
  invoke(Lbox_expand)
  invoke(Lproperty_append)
  leave
1:
  shrq(D,48)
  // A descriptor list replaces the empty layout.
  cmp D,SHAPE_KIND+1
  ne 1f
  imm(D,0)
  st(D,C,OBJ_KIND)
  jump Lproperty_append
1:
  fold_attributes D
  compare_shape D
  ne 1f
  entry
  invoke(Lshape_expand)
  invoke(Lproperty_append)
  leave
1:
  inline_size C,D,1f
  entry
  invoke(Linline_expand)
  invoke(Lproperty_append)
  leave
1:
  // A numeric property can change an array or string index miss in any realm.
  imm(D,Tag)
  cmp B,D
  hs 9f
  byte(d,B,0)
  minus(D,48)
  cmp D,9
  hi 9f
  ld(E,S,REALM_ROOT)
8:
  mov D,C
  minus(D,E)
  cmp D,ARRAY_PROTO
  eq 7f
  cmp D,OBJECT_PROTO
  eq 7f
  cmp D,STRING_PROTO
  eq 6f
  ld(E,E,REALM_NEXT)
  jnz(E,8b)
  jump 9f
6:
  flag_realms INDEXED_STRING_PROTO,D,E
  jump 9f
7:
  flag_realms INDEXED_PROTO,D,E
  mov D,S
  plus(D,ARRAY_PROTO)
  cmp C,D
  ne 9f
  entry
  keep(A,B)
  keep(G,H)
  imm(D,StrTag)
  bits(B,D)
  invoke(Larray_index)
  cmp D,0
  negv 8f
  mov A,D
  plus(A,1)
  invoke(Llength_number_value)
  addr(B,Llength_name)
  invoke(Lscan_own)
  ld(E,D,PROP_VALUE)
  cmp A,E
  ls 8f
  st(A,D,PROP_VALUE)
8:
  take(G,H)
  take(A,B)
  invoke(Lproperty_append)
  leave
9:
  // A new `return` method can close array iterators.
  imm(D,Tag)
  cmp B,D
  hs Lproperty_append
  byte(d,B,0)
  cmp D,'r'
  ne Lproperty_append
  entry
  invoke(Literation_inherit)
  invoke(Lproperty_append)
  leave
// A descriptor for an index can have any attributes.
Ladd_indexed:
  entry
  keep(G,H)
  invoke(Lslots_name)
  take(G,H)
  cmp D,0
  negv 1f
  invoke(Lslots_expand)
1:
  invoke(Lslots_expand_layout)
  invoke(Lproperty_append)
  leave
Lproperty_append:
  ld(D,S,HEAP)
  ld(E,S,POOL_AT)
  cmp D,E
  lo 1f
  entry
  keep(B,C)
  imm(B,PROP_SIZE)
  invoke(Lreserve)
  mov D,C
  take(B,C)
  invoke(Lproperty_init)
  leave
1:
  mov E,D
  plus(E,PROP_SIZE)
  mov F,S
  plus(F,SCRIPT_SIZE)
  cmp E,F
  hi Lthrow_limit
  st(E,S,HEAP)
Lproperty_init:
#ifdef __aarch64__
  // Inserting a key can shadow a property higher in a cached chain.
  // The next lookup that depends on this dictionary will watch it again.
  // Code that depends on the global object only uses the keys it had.
  add x16,S,GLOBAL_THIS
  cmp C,x16
  b.EQ 1f
  invalidate_prototype C,B
1:
  ldr E,[C,NONEXT]
  tst E,WATCHED_PROTO
  eq 1f
  bic E,E,WATCHED_PROTO
  str E,[C,NONEXT]
  forget_descriptors E,x16,0,0
1:
  // An own @@hasInstance replaces the one that InstanceOf caches rely on.
  cmp B,JS_TAG
  lo 1f
  sub E,B,JS_TAG
  sub E,E,IteratorSymbol & 0xffff000
  cmp E,(IteratorSymbol+3) & 0xfff
  ne 1f
  forget_descriptors E,x16,0,0
1:
#else
  // An absent property cached above this dictionary may now exist.
  test byte ptr [C+NONEXT],WATCHED_PROTO
  jz 1f
  xor qword ptr [C+NONEXT],WATCHED_PROTO
  forget_descriptors E,F,0,0
1:
  // An own @@hasInstance replaces the one that Ljit_instance relies on.
  tagged E,IteratorSymbol+3
  cmp B,E
  jne 1f
  forget_descriptors E,F,0,0
1:
#endif
Lproperty_fresh:
  ld(E,C,OBJ_HEAD)
  st(E,D,PROP_NEXT)
  st(B,D,PROP_KEY)
  st(A,D,PROP_VALUE)
  imm(E,WRITABLE+ENUMERABLE+CONFIG)
  st(E,D,PROP_FLAGS)
  imm(E,Tag)
  st(E,D,PROP_SETTER)
  st(D,C,OBJ_HEAD)
  ret

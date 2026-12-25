// A sequential append needs neither a string hash nor a prototype walk.
// Keep the ordinary descriptors for enumeration and redefinition.
Lset_ordinary_index:
  mov H,D
  array_uint Lset_property_receiver
  cmp D,INDEX_BYTES/8
  hs Lset_property_receiver
  ld(F,H,OBJ_HEAD)
  ld(G,S,INDEX_OWNER)
  cmp G,H
  ne 2f
  ld(G,S,INDEX_HEAD)
  cmp G,F
  ne Lset_property_receiver
  ld(G,S,INDEX_COUNT)
  cmp G,0
  eq Lset_property_receiver
  cmp D,G
  hi Lset_property_receiver
  eq 4f
  shlq(D,3)
  ld(G,S,INDEX_BASE)
  plus(D,G)
  ld(D,D,0)
  ld(E,D,PROP_FLAGS)
  cmp E,WRITABLE+ENUMERABLE+CONFIG
  ne Lset_property_receiver
  invalidate_method_write H,D
  st(A,D,PROP_VALUE)
  leave
2:
#ifdef __aarch64__
  cbz D,21f
  cmp D,SMALL_INDEX_COUNT
  hs Lset_property_receiver
  index_name B,D,G
  mov D,H
  b Lset_member
21:
#else
  cmp D,0
  ne Lset_property_receiver
#endif
  mov G,H
  minus(G,S)
  cmp G,STRINGS
  lo Lset_property_receiver
  cmp G,SCRIPT_SIZE
  hs Lset_property_receiver
  ld(G,S,REALM_ROOT)
  cmp G,S
  ne Lset_property_receiver
  imm(E,8)
  mov G,F
3:
  cmp G,0
  eq 4f
  ld(T,G,PROP_KEY)
  imm(D,Tag)
  cmp T,D
  hs Lset_property_receiver
  byte(d,T,0)
  minus(D,48)
  cmp D,9
  ls Lset_property_receiver
  ld(G,G,PROP_NEXT)
  minus(E,1)
  cmp E,0
  ne 3b
  jump Lset_property_receiver
4:
  ld(E,H,NONEXT)
  mask(E,1)
  ld(G,S,INDEXED_PROTO)
  bits(E,G)
  ld(G,S,REALM_NEXT)
  bits(E,G)
  cmp E,0
  ne Lset_property_receiver
  ld(E,H,PROTO)
  root_proto G,T
  cmp E,G
  ne Lset_property_receiver
  // Keep each key right-aligned just before its descriptor. The next
  // key copies those eight bytes and increments the decimal suffix.
  record_cell G,48
  plus(G,8)
  mov T,G
  // A collection forgets the owner but leaves the table intact.
  st(H,S,INDEX_OWNER)
  shlq(B,1)
  cmp B,0
  ne 5f
  imm(D,0)
  imm(E,0x30000000000000)
  st(E,G,-8)
  mov B,G
  minus(B,2)
  jump 8f
5:
  ld(B,F,8)
  minus(B,F)
  plus(B,G)
  ld(E,F,-8)
  st(E,G,-8)
  minus(G,2)
6:
  byte(e,G,0)
  plus(E,1)
  cmp E,58
  lo 7f
  imm(E,48)
  put(e,G,0)
  minus(G,1)
  cmp G,B
  hs 6b
  mov B,G
  imm(E,49)
7:
  put(e,G,0)
8:
  mov C,H
  mov G,D
  mov D,T
  invoke(Lproperty_init)
  st(D,S,INDEX_HEAD)
  mov F,G
  plus(F,1)
  st(F,S,INDEX_COUNT)
  ld(F,S,INDEX_BASE)
  shlq(G,3)
  plus(F,G)
  st(D,F,0)
  leave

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
  sub D,D,SHAPE_KIND
  cmp D,OUTLINE_KIND-SHAPE_KIND
  hi 3f
  // Private names also come here, and need an extensible object.
  mov D,StrTag
  eor D,D,B
  lsr D,D,48
  cbnz D,3f
  mov C,E
  mov R,E
  bl Lput_data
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
  ld(H,C,NONEXT)
  mask(H,1)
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
  imm(D,ArrTag)
  cmp C,D
  lo 7f
  imm(D,ErrorTag)
  cmp C,D
  hs 7f
  invoke(Larray_backing)
7:
  invoke(Lfind_own)
  cmp D,0
  ne 7f
  sealed_object F,C
  ne Lthrow_type_error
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
  jump Lthrow_type_error
8:
  cmp R,OwnSet
  ne Lthrow_type_error
  ld(G,D,PROP_SETTER)
  cmp G,F
  ne Lthrow_type_error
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

// A = value, B = normalized key, C = raw object. Link the new property
// at OBJ_HEAD and return it in D. Preserve A..C.
// In: A = value, B = normalized key, C = raw object
// Out: D = new property
// Clobbers: E, F, T
// Preserves: A, B, C, G, H, P, K, J, S, R
Ladd_property:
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
  // A numeric property can change an array or string index miss.
  mov D,C
  minus(D,S)
  cmp D,ARRAY_PROTO
  eq 8f
  cmp D,STRING_PROTO
  eq 8f
  cmp D,OBJECT_PROTO
  ne 9f
8:
  imm(D,Tag)
  cmp B,D
  hs 9f
  byte(d,B,0)
  minus(D,48)
  cmp D,9
  hi 9f
  mov D,S
  plus(D,STRING_PROTO)
  cmp C,D
  ne 7f
  imm(D,1)
  st(D,S,INDEXED_STRING_PROTO)
  jump 9f
7:
  imm(D,1)
  st(D,S,INDEXED_PROTO)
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
  ldr x16,[S,REALM_ROOT]
  forget_members x16,E
1:
  // An own @@hasInstance replaces the one that InstanceOf caches rely on.
  cmp B,JS_TAG
  lo 1f
  sub E,B,JS_TAG
  sub E,E,IteratorSymbol & 0xffff000
  cmp E,(IteratorSymbol+3) & 0xfff
  ne 1f
  forget_descriptors E,x16
1:
#else
  // An absent property cached above this dictionary may now exist.
  test byte ptr [C+NONEXT],WATCHED_PROTO
  jz 1f
  xor qword ptr [C+NONEXT],WATCHED_PROTO
  mov E,[S+REALM_ROOT]
  inc qword ptr [E+MEMBER_EPOCH]
1:
  // An own @@hasInstance replaces the one that Ljit_instance relies on.
  tagged E,IteratorSymbol+3
  cmp B,E
  jne 1f
  forget_descriptors E,F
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

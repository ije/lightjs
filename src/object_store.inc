// Lset_property_receiver uses R as the receiver when the search starts
// elsewhere.
// In: A = value, B = key, C = tagged object
// Out: D = -1 if the write is denied
// Clobbers: B, C, E, F, G, H, T
// Preserves: A, P, K, J, S
// Frame: branch here with an entry frame open. The exit restores R.
Lset_property:
  mov R,C
  mov D,C
  untag D
  ld(E,D,OBJ_KIND)
  cmp E,0
  eq Lset_plain
  addr(F,Lproxy_marker)
  cmp E,F
  eq Lproxy_store
  cmp E,TypedMarker
  eq Ltyped_store
  cmp E,DeferredMarker
  eq Lset_denied
  mov F,D
  minus(F,S)
  cmp F,SCRIPT_SIZE
  hs Lset_property_receiver
  imm(F,Tag)
  cmp B,F
  lo Lset_index
  object_slots F,D,2f
  maybe_index B,1f
  jump Lset_index
1:
  ld(E,D,OBJ_KIND)
2:
#ifdef __aarch64__
  // A cached addition is valid only while the receiver is extensible
  // and neither prototype has acquired a shadowing property.
  lsr F,E,48
  sub F,F,SHAPE_KIND
  cmp F,1
  hi 7f
  mov R,B
  // A run-time key can share a compiled name and its cached additions.
  mov F,StrTag
  eor H,F,B
  permanent_name H,G
  lsr G,H,47
  ccmp G,0,0,HS
  ne 2f
  keep(A,B)
  keep(C,D)
  mov B,H
  bl Lfind_name
  mov F,StrTag
  orr F,F,D
  cmp D,0
  take(C,D)
  take(A,B)
  csel B,B,F,EQ
  ldr E,[D,OBJ_KIND]
2:
  ldr H,[D,PROTO]
  member_bucket T,x9,B,E,H
  sub T,T,0x40000
  // Keep the original key for a miss.
  ldr x30,[SP,8]
  str R,[SP,8]
  ldr R,[SP]
Lshape_probe:
  ldp F,G,[T]
  cmp F,B
  ccmp G,E,0,EQ
  ne Lshape_slow
Lshape_check:
  ldp H,x10,[D,PROTO]
  ldr x11,[D,OBJ_HEAD]
  ldp F,G,[T,16]
  ldr x9,[S,MEMBER_EPOCH]
  // A private record or slots do not affect other properties.
  and x10,x10,7
  orr x10,x10,x11
  cmp F,H
  ccmp G,x9,0,EQ
  ccmp x10,0,0,EQ
  ne Lshape_slow
  ldr x12,[T,32]
  tbnz x12,63,6f
  and x10,H,0xffffffffffff
  ldp F,x13,[x10]
  ldr x11,[x10,PROTO]
  ldr G,[T,40]
  add x9,S,OBJECT_PROTO
  orr x9,x9,OBJECT_TAG
  prototype_state F,x13,Lshape_slow
  lsr x17,x12,60
  cbnz x17,Lshape_parents
  cmp H,x9
  ccmp x11,x9,4,NE
  ne Lshape_slow
Lshape_root_check:
  ldr x9,[S,OBJECT_PROTO]
  ldr x11,[T,56]
  cmp F,x12
  ccmp G,x9,0,EQ
  ne Lshape_slow
  cbz x11,6f
  ldr x11,[x11,24]
  cmp x11,WRITABLE+ENUMERABLE+CONFIG
  ne Lshape_slow
6:
  ldr x10,[T,48]
  and H,x10,0xffffffffffff
  ldr H,[H]
  str x10,[D,OBJ_KIND]
  add D,D,H
  str A,[D,24]
  and x9,x10,0xffffffffffff
  str x30,[SP]
  bl Lfact_join
  ldr x30,[SP]
  mov D,0
  add SP,SP,16
  ret
Lshape_parents:
  and x12,x12,0xfffffffffffffff
  lsl x17,x17,4
  check_parents x11,x9,T,x10,Lshape_slow
  b Lshape_root_check
Lshape_slow:
  ldr B,[SP,8]
  str x30,[SP,8]
  mov R,C
7:
#endif
  if_attributes E,F,Lattr_store
  ld(F,D,NONEXT)
  mask(F,1)
  jz(F,8f)
  // Descriptors deny a write to a frozen layout.
  mov F,E
  shrq(F,48)
  compare_shape F
  ne 8f
  mov F,E
  untag F
  fixed_level G,F
  cmp G,FIXED_FREEZE
  eq Lset_property_receiver
8:
  imm(F,StrTag)
  cmp B,F
  lo Lset_symbol
Lset_layout_name:
  shape_access B,write
  minus(E,INLINE_BASE)
  cmp E,INLINE_BYTES
  hi Lset_property_receiver
  inline_access B,write
  jump Lset_property_receiver
// D = raw object with kind E, C = the same with its tag
Lset_symbol:
  mov F,E
  shrq(F,48)
  compare_shape F
  ne Lset_layout_name
  keep(B,C)
  mov C,D
#ifdef __aarch64__
  mov D,E
  bl Lsymbol_slot
#else
  call Lshape_slot
#endif
  take(B,C)
  jz(D,Lset_property_receiver)
  st(A,D,0)
#ifdef __aarch64__
  bl Lfact_slot
#endif
  imm(D,0)
  leave
Lset_plain:
  imm(E,Tag)
  cmp B,E
  lo Lset_index
  object_slots E,D,Lset_plain_name
  maybe_index B,Lset_plain_name
  jump Lset_index
Lset_plain_name:
#ifdef __aarch64__
Lset_member:
  ldr E,[S,MEMBER_TABLE]
  cbz E,Lset_property_receiver
  asr E,B,47
  cmn E,CELL_SIGN
  ne 2f
  mov x9,C
  first_symbol B,x9
  mov C,x9
  ne Lset_property_receiver
  mov E,D
  and D,C,0xffffffffffff
  b 3f
2:
  own_member Lset_property_receiver
3:
  ldr G,[E,24]
  orr G,G,ENUMERABLE+CONFIG
  cmp G,WRITABLE+ENUMERABLE+CONFIG
  ne Lset_property_receiver
  invalidate_method_write D,E
  str A,[E,16]
  mov D,0
  leave
#endif
  jump Lset_property_receiver
// Set an own index with the default attributes, or a new one if no prototype
// has indexes. B = key that can be an index, C = R, D = raw object
Lset_index:
  keep(B,C)
  mov C,D
  invoke(Larray_index)
  cmp D,0
  negv 8f
  mov R,D
1:
  object_slots E,C,2f
  mov D,R
  invoke(Lslots_find)
  jz(D,4f)
  st(A,D,0)
  jump 7f
2:
  invoke(Lslots_plain)
  ne 9f
  ld(E,C,OBJ_KIND)
  jz(E,3f)
  ld(F,S,SLOTS_BARE)
  cmp E,F
  eq 4f
  mov F,E
  shrq(F,48)
  cmp F,SHAPE_KIND+1
  eq 3f
  jz(F,21f)
  mov E,C
  invoke(Lslots_free)
  eq 4f
21:
  // The layout of a literal has indexes.
  invoke(Lslots_expand_layout)
  imm(D,-1)
  invoke(Lslots_gather)
  jump 1b
3:
  ld(E,C,OBJ_HEAD)
  jz(E,4f)
  mov D,R
  invoke(Lslots_listed)
  jz(D,4f)
  ld(E,D,PROP_FLAGS)
  bits(E,ENUMERABLE+CONFIG)
  cmp E,WRITABLE+ENUMERABLE+CONFIG
  ne 9f
  st(A,D,PROP_VALUE)
  jump 7f
4:
  sealed_object E,C
  ne 9f
  invoke(Lslots_bare)
  ne 9f
  mov D,R
  ld(E,C,OBJ_HEAD)
  jnz(E,5f)
  cmp D,SLOTS_START
  hs 5f
  // Its layout has no index, so it can get slots at once.
  object_slots E,C,41f
  jump 5f
41:
  invoke(Lslots_new)
  invoke(Lslots_set)
  jump 7f
5:
  invoke(Lslots_put)
  jz(D,7f)
  // It is known to be absent.
  keep(A,C)
  mov A,R
  invoke(Lslots_text)
  mov B,A
  take(A,C)
  invoke(Ladd_property)
7:
  imm(D,0)
  plus(SP,16)
  leave
8:
  // Another number does not go into a layout.
  ld(B,SP,0)
  imm(E,Tag)
  cmp B,E
  hs 9f
  invoke(Lslots_plain)
  ne 9f
  invoke(Lslots_expand_layout)
9:
  take(B,C)
  mov R,C
  jump Lset_property_receiver
Lset_property_receiver:
  invoke(Lfind_property)
  imm(F,ObjTag)
  cmp E,F
  hs Lproxy_set_chain
  cmp D,0
  ne 3f
  ld(F,E,OBJ_KIND)
  cmp F,TypedMarker
  ne 2f
  // The walk also ends here for any key if the view has no prototype.
  imm(F,Tag)
  cmp B,F
  hs 2f
  keep(B,C)
  keep(E,E)
  mov C,E
  imm(F,StrTag)
  bits(B,F)
  invoke(Ltyped_index)
  take(E,F)
  take(B,C)
  cmp D,0
  negv 2f
  typed_immutable E,F
  ne Lset_denied
  leave
3:
  ld(F,D,PROP_FLAGS)
  mask(F,ACCESSOR+WRITABLE)
  cmp F,ACCESSOR
  ne 1f
#ifdef __aarch64__
  and x16,R,0xffffffffffff
  cmp x16,C
  ne 4f
  cache_member_key 4f
  mov x16,R
  bl Lcache_lookup
4:
#endif
  ld(F,D,PROP_SETTER)
  imm(B,Tag)
  cmp F,B
  eq Lset_denied
  invoke(Lcall_setter)
  leave
1:
  cmp F,0
  eq Lset_denied
  ld(F,D,PROP_FLAGS)
  mask(F,MODULE_ALIAS)
  cmp F,0
  ne Lset_denied
  imm(F,ArrTag)
  cmp R,F
  lo Lset_denied
  cmp E,C
  ne 2f
  ld(F,D,PROP_FLAGS)
  mask(F,ARRAY_LENGTH_FLAG)
  jnz(F,Lset_array_length)
  invalidate_method_write C,D
  invalidate_iteration D,F
  st(A,D,PROP_VALUE)
#ifdef __aarch64__
  // Publish the same own slot for later reads and writes. Only a local
  // plain receiver or function and an immutable key can use the shared cache.
  sub G,C,S
  cmp G,SCRIPT_SIZE
  hs Lstored_property
  mov F,FnTag
  eor F,F,R
  cmp F,C
  eq 4f
  mov F,ObjTag
  eor F,F,R
  cmp F,C
  ne Lstored_property
  ldr G,[C,OBJ_KIND]
  cbnz G,Lstored_property
4:
  cache_member_key Lstored_property
  ldr G,[D,PROP_FLAGS]
  orr G,G,ENUMERABLE+CONFIG
  cmp G,WRITABLE+ENUMERABLE+CONFIG
  ne Lstored_property
  mov F,StrTag
  orr F,F,B
  member_bucket T,G,F,R,xzr
  ldr G,[S,MEMBER_EPOCH]
  stp F,R,[T]
  stp xzr,G,[T,16]
  stp D,xzr,[T,32]
  bl Lnote_property
#endif
  jump Lstored_property
Lset_array_length:
  invoke(Lset_prototype_length)
  leave
2:
  imm(F,ArrTag)
  cmp R,F
  lo Lset_denied
// Add property B to the object. Its value is A, D is zero or an inherited
// writable property, R is the tagged object and an entry frame is open.
Lset_absent:
  sealed_object E,C
  ne Lset_denied
  tag_object E,C
  cmp E,R
  ne 1f
  keep(D,D)
  invoke(Lslots_name)
  cmp D,0
  negv 2f
  invoke(Lslots_put)
  jnz(D,2f)
  plus(SP,16)
  leave
2:
  take(D,E)
1:
#ifdef __aarch64__
  // Only a proven absent, writable property may extend the shape.
  // The ordinary prototype walk above also handles inherited setters.
// D = inherited descriptor, zero, or -1 if the prototypes are unknown.
Lshape_extend:
  sub E,C,S
  cmp E,SCRIPT_SIZE
  hs Lset_add_property
  ldr E,[C,OBJ_KIND]
  permanent_name B,F
  lo 1f
  // Dictionaries keep their own keys.
  lsr F,E,48
  fold_attributes F
  sub F,F,SHAPE_KIND
  cmp F,OUTLINE_KIND-SHAPE_KIND
  hi Lset_add_property
  cmp B,JS_TAG
  hs Lshape_extend_symbol
  keep(B,E)
  bl Lintern_key
  take(G,E)
  cmp B,0
  csel B,G,B,EQ
  eq Lset_add_property
1:
  b Lshape_extend_permanent
// A symbol that cannot be a key gives the object descriptors.
Lshape_extend_symbol:
  mov G,D
  mov H,E
  bl Lsymbol_name
  mov E,D
  mov D,G
  cbz E,Lset_add_property
  mov B,E
  mov E,H
// The same for a permanent key. E = kind of the object
Lshape_extend_permanent:
  ldr G,[S,HEAP_START]
  lsr F,E,48
  cmp F,SHAPE_KIND+1
  eq Lshape_empty
  fold_attributes F
  compare_shape F
  ne Lset_add_property
  untag E
Lshape_root:
  ldr F,[S,SHAPE_BASE]
  sub F,E,F
  cmp F,0x1000000-4096
  lo Lshape_capacity
  // Each literal site learns a capacity. Each generation gets a new
  // transition tree so older instances keep their original layout.
  sub F,E,S
  cmp F,COMPACT_SIZE
  lo Lset_add_property
  cmp E,G
  hs Lset_add_property
  ldr F,[E,-8]
  cbnz F,5f
  mov x10,E
  mov x11,32
  bl Lshape_grow
  cbz G,Lset_add_property
5:
  // Already allocated literals have no spare slots. Move their values
  // into a vector. A zero-field object has no slot for its pointer.
  ldp E,F,[E,-8]
  cbnz F,4f
  str xzr,[C,OBJ_KIND]
  b Lset_add_property
4:
  keep(B,C)
  ldr B,[E,-16]
  bl Lreserve
  mov G,C
  take(B,C)
  add H,C,OBJ_HEADER
4:
  sub F,F,8
  ldr T,[H,F]
  str T,[G,F]
  str xzr,[H,F]
  cbnz F,4b
  mov T,OUTLINE_TAG
  orr T,T,E
  str T,[C,OBJ_KIND]
  str G,[C,OBJ_HEADER]
  b Lshape_capacity
Lshape_empty:
  ldr F,[C,OBJ_HEAD]
  cbnz F,Lset_add_property
  // An object without a prototype that starts with a computed key is a map.
  ldr F,[C,PROTO]
  tagged G,1
  cmp F,G
  ne 1f
  ldr F,[S,NAMED_STORE]
  cmp F,B
  eq 1f
  str xzr,[C,OBJ_KIND]
  b Lset_add_property
1:
  ldr G,[S,HEAP_START]
  and E,E,0xffffffffffff
  cbnz E,1f
  add E,S,SHAPE_ROOTS
  add E,E,SHAPE_DEFAULT_ROOT
  b Lshape_capacity
1:
  sub F,E,S
  cmp F,COMPACT_SIZE
  hs Lshape_root
Lshape_capacity:
  ldr F,[E]
  ldr x9,[E,-24]
  ldr G,[x9,-16]
  cmp F,G
  lo 3f
  // Start later instances of this prototype in a larger transition tree,
  // unless a keyed store fills this one, which can be a map.
  cmp F,VECTOR_FIELDS*8
  hs Lset_add_property
  cmp F,MAX_SHAPE_FIELDS*8
  eq Lshape_widen
  hs 3f
  ldr H,[S,NAMED_STORE]
  cmp H,B
  ne 3f
  ldr H,[S,SHAPE_BASE]
  cmp x9,H
  lo 2f
  cmp F,G
  hi 3f
  ldr x10,[x9,-32]
  ldr H,[x10,-8]
  cmp H,x9
  ne 3f
  lsl x11,F,1
  bl Lshape_grow
  cbz G,Lset_add_property
  b Lshape_lookup
2:
  ldr H,[C,PROTO]
  shape_hint G,H,T
  ldp T,x10,[G]
  cmp T,H
  ccmp x10,x9,0,EQ
  csel x10,x10,x9,HI
  // The next instance needs room for all fields that this one has.
21:
  ldr T,[x10,-16]
  cmp F,T
  lo 22f
  add x10,x10,32
  b 21b
22:
  stp H,x10,[G]
3:
Lshape_lookup:
  bl Lshape_child
  cbz G,Lset_add_property
  ldr H,[x9,-16]
  cmp F,H
  hs Lshape_outline
  ldp E,H,[C,OBJ_KIND]
  tbnz E,OUTLINE_KIND_BIT,Lshape_append
  mov T,SHAPE_TAG
  orr G,G,T
  keep_attributes G,C,T
  cmn D,1
  eq 7f
  // The cache has symbols without their keys.
  ldrb wt,[B]
  mov x11,StrTag
  orr x11,x11,B
  cmp wt,SYMBOL_NAME
  ne 60f
  ldr x11,[B,-SYMBOL_TEXT]
60:
  mov T,ObjTag
  eor x9,H,T
  sub x10,x9,S
  cmp x10,SCRIPT_SIZE
  hs 64f
  ldp x10,x13,[x9]
  prototype_state x10,x13,7f
  ldr x12,[x9,PROTO]
63:
  member_bucket T,x9,x11,E,H
  sub T,T,0x40000
  tbnz x10,63,62f
  // On an absent key, nonempty plain dictionaries can guard the whole
  // chain through MEMBER_EPOCH. An insertion clears WATCHED_PROTO.
  cbnz D,65f
  stp x12,x11,[sp,-16]!
  mov x12,H
61:
  eor x13,x12,OBJECT_TAG
  sub x14,x13,S
  cmp x14,SCRIPT_SIZE
  hs 66f
  ldp x14,x15,[x13]
  cbz x14,66f
  cbnz x15,66f
  ldp x12,x14,[x13,PROTO]
  orr x14,x14,WATCHED_PROTO
  str x14,[x13,NONEXT]
  sub x13,x13,S
  cmp x13,OBJECT_PROTO
  b.NE 61b
  orr x10,x10,0x8000000000000000
  ldp x12,x11,[sp],16
  b 62f
66:
  ldp x12,x11,[sp],16
65:
  root_proto x9,x13
  cmp x12,x9
  ccmp H,x9,4,NE
  eq 62f
  cache_parents x9,x10,7f,56
62:
  ldr x9,[S,MEMBER_EPOCH]
  stp x11,E,[T]
  stp H,x9,[T,16]
  ldr x11,[S,OBJECT_PROTO]
  stp x10,x11,[T,32]
  stp G,D,[T,48]
  b 7f
64:
  // Nothing can shadow a property without a prototype.
  tagged T,1
  cmp H,T
  ccmp D,0,0,EQ
  ne 7f
  mov x10,0x8000000000000000
  b 63b
7:
  and x9,G,0xffffffffffff
  bl Lfact_join
  str G,[C,OBJ_KIND]
  add C,C,F
  str A,[C,OBJ_HEADER]
  mov D,0
  leave

// All values move to the vector, so the inline capacity no longer matters.
// Continue in the widest tree: instances that started with another capacity
// share their layouts from here on.
Lshape_widen:
  add H,S,SHAPE_ROOTS
  add H,H,SHAPE_WIDE_ROOT
  cmp x9,H
  eq Lshape_lookup
  stp B,E,[sp,-32]!
  stp x9,D,[sp,16]
  mov x9,E
  bl Lfact_unstable
  mov x9,H
  mov D,E
  bl Lshape_rebase
  ldp x10,D,[sp,16]
  ldp B,E,[sp],32
  cmp G,0
  csel E,G,E,NE
  csel x9,x9,x10,NE
  mov F,MAX_SHAPE_FIELDS*8
  b Lshape_lookup

// Find or create the layout with the same keys in another tree.
// In: D = layout with up to MAX_SHAPE_FIELDS keys, x9 = root of the tree
// Out: G = its layout, or zero if there is no room
// Clobbers: B, E, F, H, T, x10-x15
// Preserves: A, C, D, x9
Lshape_rebase:
  str x30,[sp,-16]!
  mov G,x9
  mov F,0
1:
  ldr T,[D]
  cmp F,T
  hs 2f
  mov E,G
  add T,D,8
  ldr B,[T,F]
  bl Lshape_child
  add F,F,8
  cbnz G,1b
2:
  ldr x30,[sp],16
  ret

// Once the inline space fills, keep the object and its transition tree.
// Double the value vector at each capacity boundary. The first inline
// slot holds the vector, so collection follows it like any other pointer.
Lshape_outline:
  sub T,F,1
  tst F,T
  ne 2f
  keep(C,H)
  lsl B,F,1
  bl Lreserve
  mov x11,C
  take(C,H)
  add x10,C,32
  ldr x9,[C,OBJ_KIND]
  tbz x9,OUTLINE_KIND_BIT,1f
  ldr x10,[x10]
1:
  mov x9,0
1:
  ldr q0,[x10]
  str q0,[x11,x9]
  stp xzr,xzr,[x10],16
  add x9,x9,16
  cmp x9,F
  lo 1b
  str x11,[C,OBJ_HEADER]
  b 3f
2:
Lshape_append:
  ldr x11,[C,OBJ_HEADER]
3:
  mov x9,G
  mov H,OUTLINE_TAG
  orr G,G,H
  keep_attributes G,C,H
  str G,[C,OBJ_KIND]
  str A,[x11,F]
  bl Lfact_join
  mov D,0
  leave

// Make the root of a new transition tree for a literal.
// In: x10 = layout of the literal, x11 = least capacity in bytes
// Out: G = root, or zero if there is no room
// Clobbers: H, T, x11, x12
// Preserves: all others
Lshape_grow:
  ldr x12,[x10]
  cmp x12,MAX_SHAPE_FIELDS*8
  hs Lshape_full
1:
  cmp x12,x11
  lo 2f
  lsl x11,x11,1
  b 1b
2:
  ldr G,[S,SHAPE_NEXT]
  ldr H,[S,SHAPE_BASE]
  sub H,G,H
  cmp H,0x1000000-4096
  hs Lshape_full
  add G,G,32
  stp x10,G,[G,-32]
  stp x11,xzr,[G,-16]
  str G,[x10,-8]
  mov H,0
3:
  ldr T,[x10,H]
  str T,[G,H]
  add H,H,8
  cmp H,x12
  ls 3b
  add H,H,G
  str H,[S,SHAPE_NEXT]
  ret

// Find or create the layout that adds a key.
// In: B = permanent key, E = layout, F = its size, x9 = root of its tree,
//     NAMED_STORE = B if a named store adds it
// Out: G = new layout, or zero if there is no room
// Clobbers: E, H, T, x10-x15
// Preserves: A, B, C, D, F, x9
Lshape_child:
  ldr G,[E,-8]
  mov x10,0
4:
  cbz G,5f
  mov H,G
  cmp F,MAX_SHAPE_FIELDS*8
  lo 6f
  // A layout that only adds an integrity level keeps the size.
  ldr H,[G]
  cmp H,F
  eq 41f
  ldr H,[G,8]
6:
  add H,H,F
  ldr H,[H,8]
  cmp H,B
  eq 7f
41:
  ldr G,[G,-16]
  add x10,x10,1
  b 4b
5:
  ldr G,[S,SHAPE_NEXT]
  ldr H,[S,SHAPE_BASE]
  sub H,G,H
  // Records reuse layouts, but objects used as maps always need new ones.
  // Limit those that keyed stores make.
  ldr T,[S,NAMED_STORE]
  cmp B,T
  eq 6f
  ldr T,[x9,-16]
  cmp F,T
  lo 8f
  ldr T,[S,KEYED_LAYOUTS]
  cmp T,MAX_KEYED_LAYOUTS
  mov x11,NAME_FIELDS*8
  ccmp F,x11,2,LO
  hs Lshape_full
  add T,T,1
  str T,[S,KEYED_LAYOUTS]
8:
  // Runtime names must not fill the area.
  ldr T,[S,NAME_AREA]
  cmp B,T
  lo 6f
  cmp x10,NAME_BRANCHES
  mov T,NAME_SHAPE_BYTES
  ccmp H,T,2,LO
  hs Lshape_full
6:
  cmp H,0x1000000-8192
  hs Lshape_full
  // Fields of other realms and of the wide tree have no facts.
  ldr H,[S,REALM_ROOT]
  add x11,S,SHAPE_ROOTS
  add x11,x11,SHAPE_WIDE_ROOT
  cmp x9,x11
  ccmp H,S,0,NE
  mov x10,FACT_FIELDS*8
  ccmp F,x10,2,EQ
  mov x11,FACT_ANY
  csel x11,xzr,x11,LO
  // An integrity level is no key.
  cmp B,FIXED_FREEZE
  ls 61f
  // Stores to private fields do not join.
  lsr x12,B,48
  cbnz x12,61f
  ldrb w12,[B]
  cmp w12,HIDDEN_NAME
  mov x12,FACT_ANY
  csel x11,x12,x11,EQ
61:
  // A given up fact stays so. Copy what the parent knows.
  ldr T,[E,SHAPE_GIVEN]
  cmp E,x9
  csel T,xzr,T,EQ
  str T,[G],8
  stp E,x11,[G],16
  ldr H,[E,-8]
  str x9,[G],8
  stp H,xzr,[G],16
  str G,[E,-8]
  stp x9,x30,[sp,-16]!
  mov x9,E
  bl Lfact_unstable
  cmp F,FACT_FIELDS*8
  b.NE 9f
  bl Lfact_drop
9:
  ldp x9,x30,[sp],16
  cmp F,MAX_SHAPE_FIELDS*8
  hs Lshape_vector
  mov H,0
6:
  add H,H,8
  cmp H,F
  hi 6f
  ldr T,[E,H]
  str T,[G,H]
  b 6b
6:
  str H,[G]
  str B,[G,H]
  add H,H,G
  add H,H,8
  str H,[S,SHAPE_NEXT]
7:
  ret
Lshape_full:
  mov G,0
  ret
// Extend the key vector in place along a transition chain. Only a
// branch from a shorter prefix needs a new vector and hash table.
Lshape_vector:
  add x13,G,16
  cmp F,MAX_SHAPE_FIELDS*8
  eq 1f
  ldr E,[E,8]
  ldr x10,[E]
  cmp x10,F
  ne 1f
  str x13,[S,SHAPE_NEXT]
  mov x12,E
  sub x13,x12,VECTOR_FIELDS*4
  b 3f
1:
  add x12,x13,VECTOR_FIELDS*4
  add x10,x12,VECTOR_FIELDS*8
  add x10,x10,8
  str x10,[S,SHAPE_NEXT]
  mov x10,x13
2:
  stp xzr,xzr,[x10],16
  cmp x10,x12
  lo 2b
  mov x10,0
3:
  cmp x10,F
  add x10,x10,8
  mov x11,B
  eq 4f
  ldr x11,[E,x10]
4:
  str x11,[x12,x10]
  shape_hash x11
5:
  and x14,x14,VECTOR_FIELDS*2-1
  ldrh w15,[x13,x14,lsl 1]
  cbz x15,6f
  add x14,x14,1
  b 5b
6:
  strh w10,[x13,x14,lsl 1]
  cmp x10,F
  ls 3b
  str x10,[x12]
  stp x10,x12,[G]
  ret
#else
  // Constructor layouts and the trees of literals have spare slots. The
  // prototype walk above has already ruled out setters and non-writable
  // properties.
Lshape_extend:
  mov E,C
  sub E,S
  cmp E,SCRIPT_SIZE
  jae Lset_add_property
  mov E,[C+8]
  movabs F,EMPTY_KIND
  cmp E,F
  jne 1f
  mov E,[S+SHAPE_BASE]
  // An object without a prototype that starts with a computed key is a map.
  tagged F,1
  cmp F,[C+PROTO]
  jne 2f
  cmp B,[S+NAMED_STORE]
  je 2f
  mov qword ptr [C+OBJ_KIND],0
  jmp Lset_add_property
1:
  movabs F,SHAPE_TAG
  xor E,F
  btr E,ATTR_KIND_BIT
  mov F,E
  shr F,48
  jnz Lset_add_property
2:
  mov F,Tag
  cmp B,F
  jb 1f
  push E
  call Lsymbol_name
  pop E
  test D,D
  jz Lset_add_property
  mov B,D
  jmp 3f
1:
  lea F,[S+COMPACT_SIZE]
  cmp B,F
  jb Lset_add_property
  cmp B,[S+HEAP_START]
  jae Lset_add_property
3:
  mov F,E
  sub F,[S+SHAPE_BASE]
  cmp F,0x1000000
  jb 2f
  // Its instances have no spare slots, but later ones will.
  mov T,E
  sub T,S
  cmp T,COMPACT_SIZE
  jb Lset_add_property
  cmp E,[S+HEAP_START]
  jae Lset_add_property
  mov F,[E]
  mov G,[E-8]
  test G,G
  jz 1f
  cmp F,[G-24]
  jb Lset_add_property
1:
  mov T,E
  lea H,[F+8]
  call Lshape_grow
  jmp Lset_add_property
2:
  mov F,[E]
  cmp F,[E-24]
  jae 8f
  call Lshape_child
  test G,G
  jz Lset_add_property
  movabs H,SHAPE_TAG
  or G,H
  keep_attributes G,C,H
  mov [C+8],G
  mov [C+F+32],A
  xor D,D
  leave
8:
  cmp F,LAYOUT_WIDEST
  jae Lset_add_property
  lea H,[F+8]
  call Llayout_wider
#endif
Lset_add_property:
#ifndef __aarch64__
  mov E,B
  sub E,[S+SHAPE_BASE]
  cmp E,0x1000000
  jae 1f
  mov B,[B-SYMBOL_TEXT]
1:
#else
  // Only private names and symbols have keys among the layouts.
  ldr D,[S,SHAPE_BASE]
  sub D,B,D
  tst D,0xffffffffff000000
  ne 1f
  if_private_key B,D,wd,Lprivate_refused
  ldr B,[B,-SYMBOL_TEXT]
1:
#endif
  invoke(Ladd_property)
Lstored_property:
  mov E,C
  minus(E,S)
  cmp E,SCRIPT_SIZE
  lo 1f
  // Native immediates need their realm identity when stored abroad.
  keep(A,D)
  invoke(Lrealm_box)
  ld(D,SP,8)
  st(A,D,PROP_VALUE)
  take(A,D)
1:
  ld(E,D,PROP_FLAGS)
  mask(E,GLOBAL_ALIAS)
  cmp E,0
  eq 1f
  ld(E,D,PROP_ALIAS)
  ld(F,D,PROP_VALUE)
  st(F,E,0)
1:
  leave
Lset_denied:
  imm(D,-1)
  leave

#ifndef __aarch64__
// Find or create the layout that adds a key.
// In: B = permanent key or that of a symbol, E = layout, F = its size
// Out: G = new layout, or zero if there is no room
// Clobbers: H, T and flags
// Preserves: all others
Lshape_child:
  mov G,[E-8]
  mov T,NAME_BRANCHES
3:
  test G,G
  jz 4f
  cmp B,[G+F+8]
  je 7f
  mov G,[G-16]
  dec T
  jmp 3b
4:
  // Do not search a long list for each of many symbols.
  test T,T
  jg 4f
  cmp B,[S+HEAP_START]
  jae 8f
4:
  mov G,[S+SHAPE_NEXT]
  lea H,[G+F+48]
  mov T,H
  sub T,[S+SHAPE_BASE]
  cmp T,0x1000000-16
  ja 8f
  mov [S+SHAPE_NEXT],H
  mov H,[E-32]
  mov [G],H
  mov H,[E-24]
  mov [G+8],H
  mov H,[E-8]
  mov [G+16],H
  mov qword ptr [G+24],0
  add G,32
  mov [E-8],G
  lea H,[F+8]
  mov [G],H
  mov [G+H],B
  jmp 6f
5:
  mov T,[E+H]
  mov [G+H],T
6:
  sub H,8
  jnz 5b
7:
  ret
8:
  xor G,G
  ret

// Give later objects of the same literal or prototype more room.
// In: C = raw object, E = its layout in a tree, F = its size, H = bytes that it lacks room for
// Clobbers: F, G, H, T and flags
// Preserves: all others
Llayout_wider:
  // The tree of a literal has its layout.
  mov T,[E-32]
  mov T,[T-16]
  test T,T
  jz 1f
  mov G,[T-8]
  cmp F,[G-24]
  jae Lshape_grow
  ret
1:
  mov G,[C+PROTO]
  root_proto H,T
  cmp G,H
  je 3f
  layout_hint T,G
  inc G
  cmp F,LAYOUT_WIDE
  jb 2f
  inc G
2:
  mov [T+LAYOUT_HINTS],G
3:
  ret

// Make the root of a new transition tree for a literal, if there is room.
// In: T = layout of the literal, H = its size, or a least capacity if that is more
// Out: G = root, or zero
// Clobbers: F, H and flags
// Preserves: all others
Lshape_grow:
  cmp H,[T]
  je 2f
  // Take a capacity that constructor layouts also have.
  mov F,SHAPE_FIELDS*8
  cmp H,F
  jbe 1f
  mov F,LAYOUT_WIDE
  cmp H,F
  jbe 1f
  mov F,LAYOUT_WIDEST
  cmp H,F
  ja 9f
1:
  mov H,F
2:
  mov G,[S+SHAPE_NEXT]
  mov F,G
  sub F,[S+SHAPE_BASE]
  cmp F,0x1000000-4096
  jae 9f
  add G,32
  mov [G-32],G
  mov [G-24],H
  mov [G-16],T
  mov qword ptr [G-8],0
  mov [T-8],G
  mov F,[T]
1:
  mov H,[T+F]
  mov [G+F],H
  sub F,8
  jns 1b
  mov F,[T]
  lea F,[G+F+8]
  mov [S+SHAPE_NEXT],F
  ret
9:
  xor G,G
  ret
#endif

// Define an own data property with the default attributes. A receiver
// with a layout keeps it.
// In: A = value, B = tagged key, C = tagged ordinary extensible object
// Clobbers: B, C, D, E, F, G, H, T, x9-x17
// Preserves: A, P, K, J, S, R
Lput_data:
  entry
  maybe_index B,1f
  keep(B,C)
  untag C
  invoke(Larray_index)
  cmp D,0
  negv 2f
  invoke(Lslots_put)
  jnz(D,2f)
  plus(SP,16)
  leave
2:
  take(B,C)
1:
#ifdef __aarch64__
  and D,C,0xffffffffffff
  ldp E,F,[D]
  lsr F,F,48
  fold_attributes F
  sub F,F,SHAPE_KIND
  cmp F,OUTLINE_KIND-SHAPE_KIND
  ccmp E,0,0,LS
  ne 1f
  mov G,StrTag
  eor G,G,B
  lsr H,G,47
  cbz H,4f
  if_symbol B,G,3f
  b 1f
3:
  mov G,B
4:
  mov B,G
  mov C,D
  mov D,0
  cmp F,1
  eq 2f
  bl Lshape_slot
2:
  cbnz D,3f
  ldr D,[C,OBJ_KIND]
  tbnz D,ATTR_KIND_BIT,5f
4:
  mov D,-1
  b Lshape_extend
5:
  bl Lattr_find
  cbz D,4b
  mov E,StrTag
  cmp B,JS_TAG
  orr E,B,E
  csel B,E,B,LO
  orr C,C,OBJECT_TAG
  b 1f
3:
  str A,[D]
  bl Lfact_slot
  leave
1:
#else
  mov D,C
  untag D
  mov E,[D+OBJ_KIND]
  shr E,48
  fold_attributes E
  sub E,SHAPE_KIND
  cmp E,1
  ja 1f
  cmp qword ptr [D+OBJ_HEAD],0
  jne 1f
  mov F,StrTag
  xor F,B
  mov G,F
  shr G,47
  jz 3f
  if_symbol B,F,4f
  jmp 1f
3:
  mov B,F
4:
  mov C,D
  test E,E
  jne 2f
  call Lshape_slot
  test D,D
  jz 5f
  mov [D],A
  leave
2:
  jmp Lshape_extend
5:
  mov D,[C+OBJ_KIND]
  if_attributes D,E,6f
  jmp Lshape_extend
6:
  call Lattr_find
  test D,D
  jz Lshape_extend
  mov E,Tag
  cmp B,E
  jae 7f
  mov E,StrTag
  or B,E
7:
  tag_object E,C
  mov C,E
1:
#endif
  invoke(Lput_property)
  imm(E,WRITABLE+ENUMERABLE+CONFIG)
  st(E,D,PROP_FLAGS)
  leave

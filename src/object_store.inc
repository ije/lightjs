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
  lo Lset_expand_index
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
  // A private record does not affect other properties.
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
  shape_access B,write
  minus(E,INLINE_BASE)
  cmp E,INLINE_BYTES
  hi Lset_property_receiver
  inline_access B,write
  jump Lset_property_receiver
Lset_expand_index:
  // Expand before the first indexed write so it can start a dense run.
  mov F,E
  shrq(F,48)
  cmp F,SHAPE_KIND+1
  ne 5f
  imm(F,0)
  st(F,D,OBJ_KIND)
  jump Lset_plain
5:
  compare_shape F
  ne 3f
  mov C,D
  invoke(Lshape_expand)
  jump 4f
3:
  minus(E,INLINE_BASE)
  cmp E,INLINE_BYTES
  hi Lset_property_receiver
  mov C,D
  mov D,E
  invoke(Linline_expand)
4:
  mov D,C
  mov C,R
Lset_plain:
  imm(E,Tag)
  cmp B,E
  lo Lset_ordinary_index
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
  ldr G,[S,REALM_ROOT]
  cmp G,S
  ne 4f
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
  ldr G,[S,REALM_ROOT]
  cmp G,S
  ne Lstored_property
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
  sub F,F,SHAPE_KIND
  cmp F,OUTLINE_KIND-SHAPE_KIND
  hi Lset_add_property
  keep(B,E)
  bl Lintern_key
  take(G,E)
  cmp B,0
  csel B,G,B,EQ
  eq Lset_add_property
1:
// The same for a permanent key. E = kind of the object
Lshape_extend_permanent:
  ldr G,[S,HEAP_START]
  lsr F,E,48
  cmp F,SHAPE_KIND+1
  eq Lshape_empty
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
  mov x9,0
  mov x10,E
  mov x11,32
Lshape_grow:
  ldr x12,[x10]
  cmp x12,MAX_SHAPE_FIELDS*8
  hs Lset_add_property
4:
  cmp x12,x11
  lo 4f
  lsl x11,x11,1
  b 4b
4:
  ldr G,[S,SHAPE_NEXT]
  ldr H,[S,SHAPE_BASE]
  sub H,G,H
  cmp H,0x1000000-4096
  hs Lset_add_property
  add G,G,32
  stp x10,G,[G,-32]
  stp x11,xzr,[G,-16]
  str G,[x10,-8]
  mov H,0
4:
  ldr T,[x10,H]
  str T,[G,H]
  add H,H,8
  cmp H,x12
  ls 4b
  add G,G,H
  str G,[S,SHAPE_NEXT]
  cbnz x9,Lshape_lookup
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
  b Lshape_grow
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
  lsr T,E,48
  cmp T,OUTLINE_KIND
  eq Lshape_append
  mov T,SHAPE_TAG
  orr G,G,T
  cmn D,1
  eq 7f
  mov T,ObjTag
  eor x9,H,T
  sub x10,x9,S
  cmp x10,SCRIPT_SIZE
  hs 7f
  ldp x10,x11,[x9]
  prototype_state x10,x11,7f
  ldr x12,[x9,PROTO]
  ldr x11,[S,REALM_ROOT]
  cmp x11,S
  ne 7f
  mov x11,StrTag
  orr x11,x11,B
  member_bucket T,x9,x11,E,H
  sub T,T,0x40000
  root_proto x9,x13
  cmp x12,x9
  ccmp H,x9,4,NE
  eq 6f
  cache_parents x9,x10,7f,56
6:
  // On an absent key, nonempty plain dictionaries can guard the whole
  // chain through MEMBER_EPOCH. An insertion clears WATCHED_PROTO.
  cbnz D,62f
  mov x12,H
61:
  eor x13,x12,OBJECT_TAG
  ldp x14,x15,[x13]
  cbz x14,62f
  cbnz x15,62f
  ldp x12,x14,[x13,PROTO]
  orr x14,x14,WATCHED_PROTO
  str x14,[x13,NONEXT]
  sub x13,x13,S
  cmp x13,OBJECT_PROTO
  b.NE 61b
  orr x10,x10,0x8000000000000000
62:
  ldr x9,[S,MEMBER_EPOCH]
  stp x11,E,[T]
  stp H,x9,[T,16]
  ldr x11,[S,OBJECT_PROTO]
  stp x10,x11,[T,32]
  stp G,D,[T,48]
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
  lsr x9,x9,48
  cmp x9,OUTLINE_KIND
  ne 1f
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
  str G,[C,OBJ_KIND]
  str A,[x11,F]
  bl Lfact_join
  mov D,0
  leave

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
  ldr H,[G,8]
6:
  add H,H,F
  ldr H,[H,8]
  cmp H,B
  eq 7f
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
  // Only constructor layouts have spare slots. The prototype walk
  // above has already ruled out setters and non-writable properties.
  mov E,C
  sub E,S
  cmp E,SCRIPT_SIZE
  jae Lset_add_property
  lea E,[S+COMPACT_SIZE]
  cmp B,E
  jb Lset_add_property
  cmp B,[S+HEAP_START]
  jae Lset_add_property
  mov E,[C+8]
  movabs F,EMPTY_KIND
  cmp E,F
  jne 1f
  mov E,[S+SHAPE_BASE]
  jmp 2f
1:
  movabs F,SHAPE_TAG
  xor E,F
  cmp E,[S+SHAPE_BASE]
  jb Lset_add_property
  cmp E,[S+SHAPE_NEXT]
  jae Lset_add_property
2:
  mov F,[E]
  cmp F,[E-24]
  jae 8f
  mov G,[E-8]
3:
  test G,G
  jz 4f
  cmp B,[G+F+8]
  je 7f
  mov G,[G-16]
  jmp 3b
4:
  mov G,[S+SHAPE_NEXT]
  lea H,[G+F+40]
  mov T,H
  sub T,[S+SHAPE_BASE]
  cmp T,0x1000000-16
  ja Lset_add_property
  mov [S+SHAPE_NEXT],H
  mov H,[E-24]
  mov [G],H
  mov H,[E-8]
  mov [G+8],H
  mov qword ptr [G+16],0
  add G,24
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
  movabs H,SHAPE_TAG
  or G,H
  mov [C+8],G
  mov [C+F+32],A
  xor D,D
  leave
8:
  cmp F,LAYOUT_WIDEST
  jae Lset_add_property
  mov G,[C+PROTO]
  root_proto H,T
  cmp G,H
  je Lset_add_property
  layout_hint T,G
  inc G
  cmp F,LAYOUT_WIDE
  jb 9f
  inc G
9:
  mov [T+LAYOUT_HINTS],G
#endif
Lset_add_property:
#ifdef __aarch64__
  // Only private names have keys among the layouts.
  ldr D,[S,SHAPE_BASE]
  sub D,B,D
  tst D,0xffffffffff000000
  eq Lprivate_refused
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

// Define an own data property with the default attributes. A receiver
// with a layout keeps it.
// In: A = value, B = tagged key, C = tagged ordinary extensible object
// Clobbers: B, C, D, E, F, G, H, T, x9-x17
// Preserves: A, P, K, J, S, R
Lput_data:
  entry
#ifdef __aarch64__
  and D,C,0xffffffffffff
  ldp E,F,[D]
  lsr F,F,48
  sub F,F,SHAPE_KIND
  cmp F,OUTLINE_KIND-SHAPE_KIND
  ccmp E,0,0,LS
  ne 1f
  mov G,StrTag
  eor G,G,B
  lsr H,G,47
  cbnz H,1f
  mov B,G
  mov C,D
  mov D,0
  cmp F,1
  eq 2f
  bl Lshape_slot
2:
  cbnz D,3f
  mov D,-1
  b Lshape_extend
3:
  str A,[D]
  bl Lfact_slot
  leave
1:
#endif
  invoke(Lput_property)
  imm(E,WRITABLE+ENUMERABLE+CONFIG)
  st(E,D,PROP_FLAGS)
  leave

// Layouts with accessors and with data that has other attributes. The key of
// such a property is a text that no string can have. The record before it has
// the raw name, or the key of the symbol, and the attributes. The value is a
// field like the others. An accessor has two, the getter and the setter.
//
// The kind of the object then has another tag. So code that knows nothing of
// attributes takes the general way, where Lscan_own and Ladd_property turn the
// layout into descriptors. Lshape_find finds only the ordinary fields.
//
// Prototypes and objects without room for the fields keep descriptors.

// Find a property with attributes in a layout.
// In: B = raw key or symbol, D = kind of an object with attributes
// Out: D = address of its key in the layout, or zero
// Clobbers: E, F, G, H and flags
// Preserves: all others
Lattr_find:
  entry
  invoke(Lattr_place)
  jz(D,Lreturn_value)
  ld(E,D,0)
  byte(e,E,0)
  cmp E,ATTR_NAME
  eq Lreturn_value
  imm(D,0)
  leave

// Find any property in a layout with attributes. The cache of Lshape_find has
// what it finds for a layout and a key. Next to that it keeps this answer for the
// address ATTR_PLACE behind the layout, where no layout can start.
// In: B = raw key or symbol, D = kind of an object with attributes
// Out: D = address of its key in the layout, or zero
// Clobbers: E, F, G, H and flags
// Preserves: all others
#define ATTR_PLACE 8
Lattr_place:
  untag D
  plus(D,ATTR_PLACE)
  // Only names of compiled code stay where they are.
  mov F,B
  minus(F,S)
  cmp F,COMPACT_SIZE
  lo Lattr_scan
  ld(F,S,HEAP_START)
  cmp B,F
  hs Lattr_scan
  ld(E,S,MEMBER_TABLE)
  jz(E,Lattr_scan)
  shape_cached Lattr_scan

// Lshape_find or Lattr_place for any object with a layout.
Llayout_find:
#ifdef __aarch64__
  tbz D,ATTR_KIND_BIT,1f
#else
  bt D,ATTR_KIND_BIT
  jnc 1f
#endif
  jump Lattr_place
1:
  jump Lshape_find

// Lattr_place without the cache. In: D = raw layout + ATTR_PLACE
Lattr_scan:
  minus(D,ATTR_PLACE)
  ld(E,D,0)
#ifdef __aarch64__
  shape_keys D,E
#endif
  plus(E,D)
1:
  cmp D,E
  hs 9f
  plus(D,8)
  ld(F,D,0)
  byte(g,F,0)
  cmp G,ATTR_NAME
  ne 3f
  ld(F,F,ATTR_BASE)
3:
  cmp F,B
  eq 8f
  imm(G,Tag)
  cmp B,G
  hs 2f
  mov G,B
  compare_key F,G,wh,wt,1b
8:
  ret
2:
  byte(g,F,0)
  cmp G,SYMBOL_NAME
  ne 1b
  ld(F,F,-SYMBOL_TEXT)
  cmp F,B
  ne 1b
  ret
9:
  imm(D,0)
  ret

// Find the value of a property with attributes.
// In: B = raw key or symbol, C = raw object with attributes
// Out: D = address of the value or the getter, or zero, T = PROP_FLAGS. The
//      setter follows the getter
// Clobbers: E, F, G, H and flags
// Preserves: A, B, C, P, K, J, S, R
Lattr_slot:
  entry
  ld(D,C,OBJ_KIND)
  invoke(Lattr_find)
  jz(D,Lreturn_value)
  jump Lattr_flags

// The same for any property of an object with attributes.
Lattr_any:
  entry
  ld(D,C,OBJ_KIND)
  invoke(Lattr_place)
  jz(D,Lreturn_value)
Lattr_flags:
  ld(E,D,0)
  byte(f,E,0)
  imm(T,WRITABLE+ENUMERABLE+CONFIG)
  cmp F,ATTR_NAME
  ne Lfield_slot
  ld(T,E,ATTR_FLAGS)
  jump Lfield_slot

// In: B = tagged key
// Out: D = 1 and B = raw text or symbol, or D = 0 for any other value
// Clobbers: T and flags
// Preserves: all others
Lattr_key:
  imm(D,StrTag)
  cmp B,D
  lo 1f
  imm(D,ArrTag)
  cmp B,D
  hs 9f
  if_rope B,9f
  untag B
8:
  imm(D,1)
  ret
1:
  if_symbol B,D,8b
9:
  imm(D,0)
  ret

// Llookup_receiver for an object with attributes.
// In: B = key, C = tagged local object, R = receiver, open entry frame
Lattr_lookup:
  keep(B,C)
  untag C
  invoke(Lattr_key)
  jz(D,8f)
  invoke(Lattr_any)
  jz(D,8f)
  mask(T,ACCESSOR)
  jnz(T,6f)
  ld(A,D,0)
  plus(SP,16)
  leave
6:
  ld(A,D,0)
  take(B,C)
  imm(B,Tag)
  cmp A,B
  eq Llookup_done
  jump Llookup_getter
8:
  take(B,C)
  jump Llookup_normal

// Lset_property for an object with attributes.
// In: A = value, B = key, C = R = tagged local object, D = raw object, open
//     entry frame
Lattr_store:
  keep(B,C)
  mov C,D
  invoke(Lattr_key)
  jz(D,8f)
  invoke(Lattr_any)
  jz(D,8f)
  mov E,T
  mask(E,ACCESSOR)
  jnz(E,6f)
  mask(T,WRITABLE)
  jz(T,9f)
  sealed_object E,C
  eq 2f
  ld(F,C,OBJ_KIND)
  untag F
  fixed_level E,F
  cmp E,FIXED_FREEZE
  eq 9f
2:
  st(A,D,0)
#ifdef __aarch64__
  bl Lfact_slot
#endif
  plus(SP,16)
  imm(D,0)
  leave
6:
  plus(SP,16)
  ld(F,D,8)
  imm(B,Tag)
  cmp F,B
  eq Lset_denied
  mov E,C
  invoke(Lcall_setter)
  imm(D,0)
  leave
8:
  take(B,C)
  jump Lset_property_receiver
9:
  plus(SP,16)
  jump Lset_denied

// Lown_query for an ordinary object, without giving it descriptors.
// In: B = key without a number, C = tagged object, D = its kind, F = raw
//     object, R = operation, open entry frame
Lattr_own:
  mov E,F
  minus(E,S)
  cmp E,SCRIPT_SIZE
  hs Lown_general
  mov E,D
  shrq(E,48)
  fold_attributes E
  compare_shape E
  ne Lown_general
  object_slots E,F,1f
  jump Lown_general
1:
  keep(B,C)
  mov C,F
  invoke(Lattr_key)
  jz(D,8f)
  ld(D,C,OBJ_KIND)
  if_attributes D,E,1f
  invoke(Lshape_slot)
  imm(T,WRITABLE+ENUMERABLE+CONFIG)
  jump 2f
1:
  invoke(Lattr_any)
2:
  jz(D,7f)
  cmp R,Descriptor
  eq 5f
  cmp R,Enumerable
  ne 3f
  mask(T,ENUMERABLE)
  jz(T,4f)
3:
  plus(SP,16)
  jump Lreturn_true
4:
  plus(SP,16)
  jump Lreturn_false
5:
  sealed_object E,C
  eq 6f
  ld(F,C,OBJ_KIND)
  untag F
  fixed_level E,F
  cmp E,FIXED_SEAL
  lo 6f
  mask(T,-CONFIG-1)
  cmp E,FIXED_FREEZE
  ne 6f
  mask(T,-WRITABLE-1)
6:
  mov F,T
  ld(E,D,0)
  mask(T,ACCESSOR)
  jz(T,61f)
  ld(D,D,8)
  jump 62f
61:
  imm(D,Tag)
62:
  plus(SP,16)
  jump Ldescribe_fields
7:
  cmp R,InOp
  eq 8f
  cmp R,Descriptor
  ne 4b
  plus(SP,16)
  jump Lreturn_undefined
8:
  take(B,C)
  jump Lown_general

// Read an own property of an object with attributes.
// In: A = key, B = tagged object, C = ENUMERABLE to leave out other properties,
//     or zero
// Out: D = 1 and A = value, D = -1 if the object has no such property, or D = 0
//      if it has no such layout
// Clobbers: A, B, C, E, F, G, H, T, x9-x17
// Preserves: P, K, J, S, R
Lattr_read:
  entry
  mov R,B
  mov T,C
  imm(D,ObjTag)
  cmp B,D
  lo 9f
  mov C,B
  untag C
  mov D,C
  minus(D,S)
  cmp D,SCRIPT_SIZE
  hs 9f
  ld(D,C,OBJ_KIND)
  if_attributes D,E,1f
  jump 9f
1:
  if_slots C,9f
  keep(T,T)
  mov B,A
  invoke(Lattr_key)
  jz(D,7f)
  invoke(Lattr_any)
  take(E,F)
  jz(D,8f)
  bits(E,T)
  cmp E,T
  ne 8f
  ld(A,D,0)
  imm(D,1)
  mask(T,ACCESSOR)
  jz(T,Lreturn_value)
  imm(B,Tag)
  cmp A,B
  eq Lreturn_value
  jump Llookup_getter
7:
  take(E,F)
9:
  imm(D,0)
  leave
8:
  imm(D,-1)
  leave

// Lobject_unary for an object with attributes.
// In: A = tagged object, C = raw object, R = operation, open entry frame
Lattr_integrity:
  cmp R,Keys
  hs Lattr_names
  cmp R,IsSealed
  lo Lintegrity_layout
  sealed_object E,C
  eq Lreturn_false
  ld(D,C,OBJ_KIND)
  untag D
  fixed_level E,D
  plus(E,IsSealed-FIXED_SEAL)
  cmp E,R
  hs Lreturn_true
  // The attributes can have the same effect.
  jump Lintegrity_expand

// List the own keys.
// In: C = raw object, R = Keys, OwnNames, OwnSymbols or DefineMany, open entry
//     frame
Lattr_names:
  ld(E,C,OBJ_KIND)
  untag E
  ld(D,E,0)
#ifdef __aarch64__
  shape_keys E,D
#endif
  mov C,D
  plus(C,ARR_HEADER)
  invoke(Lallocate_cell)
  plus(D,E)
  mov B,C
  plus(C,ARR_HEADER)
  mov F,C
  // H tells if the order of the layout is not that of the keys.
  imm(H,0)
1:
  cmp E,D
  hs 5f
  plus(E,8)
  ld(G,E,0)
  byte(t,G,0)
  cmp T,ATTR_NAME
  ne 2f
  ld(T,G,ATTR_FLAGS)
  cmp T,ATTR_SETTER
  eq 1b
  cmp R,Keys
  ne 11f
  mask(T,ENUMERABLE)
  jz(T,1b)
11:
  ld(G,G,ATTR_BASE)
  byte(t,G,0)
2:
  cmp T,SYMBOL_NAME
  hs 3f
  cmp R,OwnSymbols
  eq 1b
  minus(T,48)
  cmp T,9
  hi 21f
  imm(H,1)
21:
  imm(T,StrTag)
  bits(G,T)
  jump 4f
3:
  ne 1b
  cmp R,OwnSymbols
  eq 31f
  cmp R,DefineMany
  ne 1b
  imm(H,1)
31:
  ld(G,G,-SYMBOL_TEXT)
4:
  st(G,C,0)
  plus(C,8)
  jump 1b
5:
  minus(C,F)
  shrq(C,3)
  st(C,B,ARR_LENGTH)
  st(C,B,ARR_CAPACITY)
  imm(D,0)
  st(D,B,ARR_BACKING)
  st(F,B,ARR_ELEMENTS)
  tag_array A,B
  jz(H,Larray_keys_done)
  mov H,C
  jump Lsort_keys

// The second function of a pair in an object literal.
// In: A = function, B = tagged key, C = tagged object, R = operation
// Out: D = 1, or 0 if there is no such accessor
// Clobbers: E, F, G, H, T, x9-x14
// Preserves: A, B, C, P, K, J, S, R
Lattr_pair:
  entry
  keep(B,C)
  cmp R,OwnGet
  eq 1f
  cmp R,OwnSet
  ne 9f
1:
  imm(D,ObjTag)
  cmp C,D
  lo 9f
  untag C
  mov D,C
  minus(D,S)
  cmp D,SCRIPT_SIZE
  hs 9f
  ld(D,C,OBJ_KIND)
  if_attributes D,E,2f
  jump 9f
2:
  sealed_object E,C
  ne 9f
  invoke(Lattr_key)
  jz(D,9f)
  invoke(Lattr_slot)
  jz(D,9f)
  cmp T,ACCESSOR+ENUMERABLE+CONFIG
  ne 9f
  cmp R,OwnGet
  eq 3f
  plus(D,8)
3:
  st(A,D,0)
#ifdef __aarch64__
  bl Lfact_slot
#endif
  imm(D,1)
  take(B,C)
  leave
9:
  imm(D,0)
  take(B,C)
  leave

// The first function of an accessor in an object literal.
// In: A = function, B = raw key or symbol, C = raw extensible object without
//     it, R = operation
// Out: D = 1, or 0 if the object needs descriptors
// Clobbers: E, F, G, H, T, x9-x17
// Preserves: A, B, C, P, K, J, S, R
Lattr_accessor:
  entry
  keep(A,B)
  imm(D,0)
  imm(E,ACCESSOR+ENUMERABLE+CONFIG)
  cmp R,OwnSet
  eq 1f
  cmp R,OwnGet
  ne 3f
  imm(F,Tag)
  jump 2f
1:
  mov F,A
  imm(A,Tag)
2:
  invoke(Lattr_add)
3:
  take(A,B)
  leave

// Add a property with attributes to an object, if its layout can record it.
// In: A = value or getter, B = raw key or symbol, C = raw extensible object
//     without it, E = attributes, F = setter of an accessor
// Out: D = 1, or 0 if the object needs descriptors
// Clobbers: E, F, G, H, T, x9-x17
// Preserves: A, B, C, P, K, J, S, R
#define ATTR_FRAME_FLAGS  0
#define ATTR_FRAME_SETTER 8
#define ATTR_FRAME_VALUE  16
#define ATTR_FRAME_OBJECT 32
Lattr_add:
  entry
  keep(C,C)
  keep(A,B)
  keep(E,F)
  mov D,C
  minus(D,S)
  cmp D,SCRIPT_SIZE
  hs 9f
  cmp E,WRITABLE+ENUMERABLE+CONFIG
  eq 9f
  ld(D,C,OBJ_HEAD)
  jnz(D,9f)
  // Prototypes with dependent caches keep descriptors.
  ld(D,C,NONEXT)
  mask(D,7)
  jnz(D,9f)
  object_slots D,C,1f
  jump 9f
1:
  imm(D,Tag)
  cmp B,D
  lo 2f
  invoke(Lsymbol_name)
  jz(D,9f)
  mov B,D
  jump 3f
2:
  mov R,E
  invoke(Lattr_name)
  mov E,R
  jz(D,9f)
  mov B,D
3:
  invoke(Lattr_root)
  jz(E,9f)
  ld(F,SP,ATTR_FRAME_FLAGS)
  invoke(Lattr_child)
  jz(G,9f)
#ifdef __aarch64__
  // Usually the fields follow the others in the object.
  ldr T,[E,-24]
  ldr T,[T,-16]
  sub T,T,16
  cmp F,T
  hi 7f
  ldr H,[C,OBJ_KIND]
  bic H,H,1<<ATTR_KIND_BIT
  mov T,SHAPE_TAG
  orr T,T,E
  cmp H,T
  mov T,EMPTY_KIND
  ccmp H,T,4,NE
  ne 7f
  add H,C,F
  mov x9,G
  ldr A,[SP,ATTR_FRAME_VALUE]
  bl Lfact_join
  str A,[H,OBJ_HEADER]
  ldr T,[SP,ATTR_FRAME_FLAGS]
  tbz T,0,6f
  ldr G,[G,-8]
  mov x9,G
  ldr A,[SP,ATTR_FRAME_SETTER]
  bl Lfact_join
  str A,[H,OBJ_HEADER+8]
6:
  mov T,ATTR_TAG
  orr G,G,T
  str G,[C,OBJ_KIND]
  b 4f
7:
  ldr A,[SP,ATTR_FRAME_VALUE]
  mov B,D
  bl Lattr_extend
  ldr E,[SP,ATTR_FRAME_FLAGS]
  tbz E,0,4f
  ldr C,[SP,ATTR_FRAME_OBJECT]
  ldr E,[C,OBJ_KIND]
  and E,E,0xffffffffffff
  ldr E,[E,-8]
  ldr F,[E]
  ldr B,[E,F]
  ldr A,[SP,ATTR_FRAME_SETTER]
  bl Lattr_extend
4:
#else
  ld(A,SP,ATTR_FRAME_VALUE)
  lea H,[C+F+OBJ_HEADER]
  st(A,H,0)
  test byte ptr [SP+ATTR_FRAME_FLAGS],ACCESSOR
  jz 4f
  ld(A,SP,ATTR_FRAME_SETTER)
  st(A,H,8)
  mov G,[G-8]
4:
  movabs H,ATTR_TAG
  or G,H
  st(G,C,OBJ_KIND)
#endif
  take(E,F)
  take(A,B)
  take(C,D)
  imm(D,1)
  leave
9:
  take(E,F)
  take(A,B)
  take(C,D)
  imm(D,0)
  leave

// Find the name of compiled code for a key. Only these stay where they are.
// In: B = raw key
// Out: D = name, or zero if there is none or it starts with a digit
// Clobbers: E, F, G, H, T, x9, x10, x16, x17 and flags
// Preserves: A, B, C, P, K, J, S, R
Lattr_name:
  entry
  keep(B,C)
  byte(d,B,0)
  minus(D,48)
  cmp D,9
  ls 9f
#ifdef __aarch64__
  permanent_name B,F
  lo 1f
  bl Lintern_key
1:
  mov D,B
#else
  keep(A,A)
  mov A,B
  xor H,H
  mov D,B
1:
  movzx F,byte ptr [D]
  inc D
  test F,F
  jz 2f
  mov G,H
  shl G,5
  add H,G
  add H,F
  jmp 1b
2:
  invoke(Lkey_slot)
  take(A,B)
  mov F,S
  add F,COMPACT_SIZE
  cmp D,F
  jb 9f
  cmp D,[S+HEAP_START]
  jae 9f
#endif
  take(B,C)
  leave
9:
  imm(D,0)
  take(B,C)
  leave

#ifdef __aarch64__
// Add a field that needs no search of the prototypes.
// In: A = value, B = key of a child of the layout, C = raw object
// Clobbers: B, C, D, E, F, G, H, T, x9-x17
Lattr_extend:
  keep(C,x30)
  mov D,-1
  ldr E,[C,OBJ_KIND]
  bl 1f
  take(C,x30)
  ldr E,[C,OBJ_KIND]
  orr E,E,1<<ATTR_KIND_BIT
  str E,[C,OBJ_KIND]
  ret
1:
  entry
  b Lshape_extend_permanent

// The layout in a tree with the keys of an object, if it has room for an
// accessor.
// In: C = raw object
// Out: E = raw layout, or zero
// Clobbers: F, G, H, T, x9-x12 and flags
// Preserves: all others
Lattr_root:
  ldr E,[C,OBJ_KIND]
  lsr F,E,48
  and E,E,0xffffffffffff
  cmp F,EMPTY_KIND>>48
  ne 1f
  ldr F,[C,PROTO]
  tagged G,1
  cmp F,G
  eq 9f
  cbnz E,2f
  add E,S,SHAPE_ROOTS
  add E,E,SHAPE_DEFAULT_ROOT
  ret
1:
  fold_attributes F
  compare_shape F
  ne 9f
2:
  ldr F,[S,SHAPE_BASE]
  sub F,E,F
  cmp F,0x1000000-4096
  lo 8f
  sub F,E,S
  sub G,F,SHAPE_ROOTS
  cmp G,SHAPE_WIDE_ROOT+8
  lo 8f
  // The layout of a literal needs a tree.
  cmp F,COMPACT_SIZE
  lo 9f
  ldr F,[S,HEAP_START]
  cmp E,F
  hs 9f
  ldr F,[E,-8]
  cbnz F,6f
  ldr F,[E]
  add F,F,16
  mov x11,SHAPE_FIELDS*4
4:
  cmp x11,F
  hs 5f
  lsl x11,x11,1
  b 4b
5:
  mov x10,E
  keep(R,x30)
  bl Lshape_grow
  take(R,x30)
  mov F,G
6:
  // An empty object has no slot for a pointer to its values.
  ldr G,[E]
  cbz G,9f
  mov E,F
  cbz E,9f
8:
  ldr F,[E]
  cmp F,(MAX_SHAPE_FIELDS-2)*8
  hi 9f
  ret
9:
  mov E,0
  ret
#else
Lattr_root:
  mov E,[C+OBJ_KIND]
  mov F,E
  shr F,48
  untag E
  cmp F,EMPTY_KIND>>48
  jne 1f
  // An empty literal with a layout of its own has no room.
  test E,E
  jnz 9f
  tagged F,1
  cmp F,[C+PROTO]
  je 9f
  mov E,[S+SHAPE_BASE]
  jmp 2f
1:
  fold_attributes F
  cmp F,SHAPE_KIND
  jne 9f
2:
  mov F,E
  sub F,[S+SHAPE_BASE]
  cmp F,0x1000000
  jae 3f
  mov F,[E]
  lea H,[F+16]
  cmp H,[E-24]
  jbe 8f
  cmp H,LAYOUT_WIDEST
  ja 9f
  call Llayout_wider
  jmp 9f
3:
  // This instance of a literal has no spare slots, but later ones will.
  mov F,E
  sub F,S
  cmp F,COMPACT_SIZE
  jb 9f
  cmp E,[S+HEAP_START]
  jae 9f
  cmp qword ptr [E-8],0
  jne 9f
  mov T,E
  mov H,[E]
  add H,16
  call Lshape_grow
9:
  xor E,E
8:
  ret
#endif

// Find or make the child of a layout that adds a property with attributes.
// In: B = permanent name or key of a symbol, E = layout, F = attributes
// Out: G = layout with the value or getter, or zero, D = its key,
//      F = size of layout E
// Clobbers: H, T, x9-x15 and flags
// Preserves: all others
Lattr_child:
  entry
  mov R,F
4:
  ld(F,E,0)
  ld(G,E,-8)
1:
  jz(G,3f)
  // A child with an integrity level has the same size.
  ld(H,G,0)
  cmp H,F
  eq 2f
  plus(H,G)
  ld(D,H,0)
  byte(h,D,0)
  cmp H,ATTR_NAME
  ne 2f
  ld(H,D,ATTR_BASE)
  cmp H,B
  ne 2f
  ld(H,D,ATTR_FLAGS)
  cmp H,R
  ne 2f
  // There can have been no room for the setter.
  mask(H,ACCESSOR)
  jz(H,5f)
  ld(H,G,-8)
  jnz(H,5f)
  imm(G,0)
5:
  leave
2:
  ld(G,G,-16)
  jump 1b
3:
  keep(E,F)
  keep(B,B)
  invoke(Lattr_record)
  jz(G,8f)
  mov D,R
  mask(D,ACCESSOR)
  jz(D,8f)
  // The setter has no name of its own.
  keep(R,R)
  mov E,G
  plus(F,8)
  imm(B,0)
  imm(R,ATTR_SETTER)
  invoke(Lattr_record)
  take(R,D)
8:
  take(B,D)
  take(E,F)
  jnz(G,4b)
  leave

// Add a layout with a new key.
// In: B = name or zero, E = layout, F = its size, R = attributes
// Out: G = layout, or zero if there is no room
// Clobbers: B, D, H, T, x9-x15 and flags
// Preserves: all others
Lattr_record:
  ld(D,S,SHAPE_NEXT)
  mov G,D
  ld(H,S,SHAPE_BASE)
  minus(G,H)
  cmp G,0x1000000-8192
  hs 9f
  st(B,D,ATTR_RECORD-8+ATTR_BASE)
  st(R,D,ATTR_RECORD-8+ATTR_FLAGS)
  imm(H,ATTR_NAME)
  plus(D,ATTR_RECORD-8)
  st(H,D,0)
  jnz(B,1f)
  st(D,D,ATTR_BASE)
1:
  mov B,D
  plus(D,8)
  st(D,S,SHAPE_NEXT)
#ifdef __aarch64__
  // The root of the tree. Those in the header are their own.
  ldr x9,[E,-24]
  str B,[S,NAMED_STORE]
  mov x16,x30
  mov x17,E
  bl Lshape_child
  mov E,x17
  mov x30,x16
  str xzr,[S,NAMED_STORE]
  ret
#else
  jump Lshape_child
#endif
9:
  imm(G,0)
  ret

// In: nothing
// Out: A = tagged object, C = raw object
// Clobbers: B, D, E
// Preserves: F, G, H, T, P, K, J, S, R
Lnew_object:
Lnew_plain:
  imm(B,OBJ_HEADER)
Lallocate_object:
  entry
  invoke(Lreserve)
  invoke(Linit_object)
  leave
Linit_object:
  imm(D,0)
  st(D,C,OBJ_HEAD)
  st(D,C,OBJ_KIND)
  st(D,C,NONEXT)
  root_proto D,E
  st(D,C,PROTO)
  tag_object A,C
  ret

// Like Lnew_object, with room for the first fields.
Lnew_fields:
#ifdef __aarch64__
  mov B,OBJ_HEADER+SHAPE_FIELDS*8
  entry
  bl Lallocate_object
  mov D,EMPTY_KIND
  str D,[C,OBJ_KIND]
  leave
#else
  jump Lnew_object
#endif

// Normalize a key to a raw string or a tagged symbol, then find it.
// In: B = key, C = tagged receiver
// Out: B = normalized key, C = raw object, D = property or zero
// Clobbers: E, F, G, H, T
// Preserves: A, P, K, J, S, R
Lfind_own:
  imm(D,ObjTag)
  cmp C,D
  hs 2f
  entry
  invoke(Lnative_object)
  invoke(Lfind_own)
  leave
2:
  entry
  imm(D,StrTag)
  cmp B,D
  lo 2f
  imm(D,ArrTag)
  cmp B,D
  hs 3f
  if_rope B,Lproperty_rope
Lproperty_flat:
  untag B
  jump 5f
2:
  imm(D,Tag)
  cmp B,D
  lo 3f
  plus(D,Primitive)
  cmp B,D
  lo 3f
  big_test B,D
  eq 3f
  // A built-in function can have a toString of its own.
  mov D,A
  mov A,B
  invoke(Lcallable)
  mov A,D
  ne 5f
3:
  keep(A,C)
  mov A,B
  imm(B,2)
  invoke(Lto_primitive)
  tagged D,Primitive
  cmp A,D
  lo 4f
  imm(D,StrTag)
  cmp A,D
  hs 4f
  big_test A,D
  ne 3f
4:
  invoke(Lpool_text)
  untag A
3:
  mov B,A
  take(A,C)
5:
  untag C
  ld(D,C,OBJ_KIND)
  cmp D,GlobalThis
  ne 1f
  invoke(Lglobal_init)
1:
  invoke(Lscan_own)
  leave
Lproperty_rope:
  invoke(Lflatten_b)
  jump Lproperty_flat

.macro compare_key left,right,l,r,miss
981:
#ifdef __aarch64__
  ldrb \l,[\left],1
  ldrb \r,[\right],1
  cmp \l,\r
  ne \miss
  cbnz \l,981b
#else
  mov \l,[\left]
  cmp \l,[\right]
  jne \miss
  inc \left
  inc \right
  test \l,\l
  jne 981b
#endif
.endm

// Inline entries are raw string keys and values in insertion order.
// D is the byte count. Return the matching pair or the end pointer E.
Linline_find:
  mov E,C
  plus(E,OBJ_HEADER)
  plus(E,D)
  mov D,C
  plus(D,OBJ_HEADER)
Linline_pairs:
1:
  cmp D,E
  eq 4f
  ld(F,D,0)
  cmp F,B
  eq 4f
  mov G,B
  compare_key F,G,wh,wt,3f
4:
  ret
3:
  plus(D,16)
  jump 1b

// Materialize descriptors only for operations that need them.
Lshape_expand:
  entry
  keep(A,B)
  keep(G,H)
  ld(R,C,OBJ_KIND)
  untag R
  ld(H,R,0)
  ld(D,C,NONEXT)
  mask(D,1)
  jz(D,0f)
  fixed_level D,R
0:
  keep(D,D)
#ifdef __aarch64__
  mov x9,R
  bl Lfact_unstable
  shape_keys R,H
#endif
  plus(R,8)
  plus(H,R)
  mov G,C
  plus(G,OBJ_HEADER)
#ifdef __aarch64__
  ldr T,[C,OBJ_KIND]
  tbz T,OUTLINE_KIND_BIT,1f
  ldr G,[C,OBJ_HEADER]
  str xzr,[C,OBJ_HEADER]
1:
#endif
  imm(D,0)
  st(D,C,OBJ_KIND)
#ifndef __aarch64__
  cmp R,H
  je 2f
#endif
1:
  ld(B,R,0)
  ld(A,G,0)
  if_hidden B,D,wd,7f
#ifdef __aarch64__
  cmp D,ATTR_NAME
#else
  cmp byte ptr [B],ATTR_NAME
#endif
  eq 9f
11:
  invoke(Lproperty_append)
12:
  plus(R,8)
  plus(G,8)
  cmp R,H
  lo 1b
2:
  take(G,H)
  cmp G,FIXED_SEAL
  lo 6f
  // The descriptors have the attributes that the level stands for.
  imm(B,-CONFIG-1)
  eq 5f
  imm(B,-CONFIG-WRITABLE-1)
5:
  ld(R,C,OBJ_HEAD)
3:
  jz(R,6f)
  ld(G,R,PROP_FLAGS)
  mask(G,B)
  st(G,R,PROP_FLAGS)
  ld(R,R,PROP_NEXT)
  jump 3b
6:
  take(G,H)
  take(A,B)
  leave
7:
  if_symbol_key B,D,wd,8f
#ifdef __aarch64__
  bl Lprivate_expand
  jump 12b
#endif
8:
  ld(B,B,-SYMBOL_TEXT)
  jump 11b
9:
  // The field of a setter follows that of its getter.
  ld(D,B,ATTR_FLAGS)
  keep(D,D)
  ld(B,B,ATTR_BASE)
  if_symbol_key B,D,wd,91f
  jump 92f
91:
  ld(B,B,-SYMBOL_TEXT)
92:
  invoke(Lproperty_append)
  take(E,F)
  st(E,D,PROP_FLAGS)
  mask(E,ACCESSOR)
  jz(E,12b)
  plus(R,8)
  plus(G,8)
  ld(A,G,0)
  st(A,D,PROP_SETTER)
  jump 12b

// Move an object to the layout that also records an integrity level.
// In: C = raw object with a layout, R = Prevent, Seal or Freeze
// Out: D = 1, or 0 if the object needs descriptors
// Clobbers: B, E, F, G, H, T, x9-x17
// Preserves: A, C, P, K, J, S, R
Lfix_layout:
  entry
  mov D,C
  minus(D,S)
  cmp D,SCRIPT_SIZE
  hs Lfix_foreign
  ld(E,C,OBJ_KIND)
  untag E
  ld(F,E,0)
  jz(F,9f)
  mov B,R
  minus(B,Prevent-FIXED_PREVENT)
  ld(D,C,NONEXT)
  mask(D,1)
  jz(D,1f)
  fixed_level D,E
  cmp D,B
  hs 8f
#ifdef __aarch64__
  mov x9,E
  bl Lfact_unstable
#endif
  ld(E,E,FIXED_PLAIN)
1:
  // Only layouts of this realm have children, and literals of its code.
  mov D,E
  ld(G,S,SHAPE_BASE)
  minus(D,G)
  cmp D,0x1000000-4096
  lo 3f
  mov D,E
  minus(D,S)
  cmp D,COMPACT_SIZE
  lo 9f
  ld(D,S,HEAP_START)
  cmp E,D
  hs 9f
#ifdef __aarch64__
  ldr D,[E,-8]
  cbnz D,2f
  mov x10,E
  mov x11,32
  bl Lshape_grow
  cbz G,9f
  mov D,G
2:
  mov E,D
#else
  mov D,[E-8]
  test D,D
  jnz 2f
  mov T,E
  mov H,F
  call Lshape_grow
  test G,G
  jz 9f
  mov D,G
2:
  mov E,D
  mov F,[E]
#endif
3:
#ifdef __aarch64__
  cmp F,MAX_SHAPE_FIELDS*8
  hs 4f
  ldr x9,[E,-24]
  str B,[S,NAMED_STORE]
  bl Lshape_child
  str xzr,[S,NAMED_STORE]
  cbz G,9f
  str F,[G]
  ldr T,[G,SHAPE_FACT]
  orr T,T,FACT_ANY
  orr T,T,FACT_FIXED
  str T,[G,SHAPE_FACT]
  b 7f
4:
  bl Lfix_wide
  cbz G,9f
7:
#else
  mov G,[E-8]
4:
  test G,G
  jz 5f
  cmp B,[G+F+8]
  je 7f
  mov G,[G-16]
  jmp 4b
5:
  mov G,[S+SHAPE_NEXT]
  lea H,[G+F+48]
  mov T,H
  sub T,[S+SHAPE_BASE]
  cmp T,0x1000000-16
  ja 9f
  mov [S+SHAPE_NEXT],H
  mov H,[E-32]
  mov [G],H
  mov [G+8],E
  mov H,[E-8]
  mov [G+16],H
  mov qword ptr [G+24],0
  add G,32
  mov [E-8],G
  mov [G],F
  mov [G+F+8],B
  mov H,F
6:
  mov T,[E+H]
  mov [G+H],T
  sub H,8
  jnz 6b
7:
#endif
  ld(D,C,OBJ_KIND)
  shrq(D,48)
  shlq(D,48)
  bits(D,G)
  st(D,C,OBJ_KIND)
8:
  imm(D,1)
  leave
9:
  imm(D,0)
  leave

// Do it in the realm of the object.
Lfix_foreign:
  mov B,C
  invoke(Lrealm_find)
  jz(E,9b)
  keep(S,K)
  mov S,E
  invoke(Lfix_layout)
  take(S,K)
  leave

#ifdef __aarch64__
// Find or create the layout with an integrity level for one with at least
// MAX_SHAPE_FIELDS keys. It has the size of the plain layout, unlike the other
// children. Without room for more inline keys, the level follows the vector.
// In: B = level, E = plain layout of this realm, F = its size
// Out: G = layout, or 0
// Clobbers: D, H, T, x9
// Preserves: all others
Lfix_wide:
  ldr G,[E,-8]
1:
  cbz G,2f
  ldr H,[G]
  cmp H,F
  ne 11f
  fixed_level H,G
  cmp H,B
  eq 9f
11:
  ldr G,[G,-16]
  b 1b
2:
  ldr G,[S,SHAPE_NEXT]
  ldr H,[S,SHAPE_BASE]
  sub H,G,H
  cmp H,0x1000000-8192
  hs 8f
  ldr H,[E,-24]
  mov T,FACT_ANY
  orr T,T,FACT_FIXED
  stp xzr,E,[G],16
  stp T,H,[G],16
  ldr H,[E,-8]
  stp H,xzr,[G],16
  str G,[E,-8]
  // Copy the size and the vector, or the size and the keys.
  mov T,8
  cmp F,MAX_SHAPE_FIELDS*8
  csel T,F,T,EQ
  mov D,0
3:
  ldr H,[E,D]
  str H,[G,D]
  add D,D,8
  cmp D,T
  ls 3b
  str B,[G,D]
  add D,D,8
  add D,D,G
  str D,[S,SHAPE_NEXT]
9:
  ret
8:
  mov G,0
  ret
#endif

Linline_expand:
  entry
  keep(A,B)
  keep(G,H)
  mov G,C
  plus(G,OBJ_HEADER)
  mov H,G
  plus(H,D)
  imm(D,0)
  st(D,C,OBJ_KIND)
1:
  ld(B,G,0)
  ld(A,G,8)
  invoke(Lproperty_append)
  plus(G,16)
  cmp G,H
  lo 1b
  take(G,H)
  take(A,B)
  leave

// Find an ordinary field of a layout.
// In: B = raw key or symbol, D = kind word of an object with a layout
// Out: D = address of the key in the layout or zero, E = FIELD_AT
// Clobbers: F, G, H, T
// Preserves: A, B, C, P, K, J, S, R
Lshape_find:
#ifdef __aarch64__
  and D,D,~(1<<ATTR_KIND_BIT)
#else
  btr D,ATTR_KIND_BIT
#endif
// The same for any property. A layout with attributes has rows for what
// Lattr_scan finds, with the kind plus 1. So machine code that compares a row
// with the kind of an object never takes an accessor for a value.
Llayout_find:
  imm(E,Tag)
  cmp B,E
  hs Llayout_symbol
#ifdef __aarch64__
  ubfx E,D,ATTR_KIND_BIT,1
  orr D,D,E
#else
  mov E,D
  shr E,ATTR_KIND_BIT
  and E,1
  or D,E
#endif
  ld(E,S,MEMBER_TABLE)
  jz(E,Llayout_scan)
#ifdef __aarch64__
  permanent_name B,E
#else
  mov E,B
  minus(E,S)
  cmp E,COMPACT_SIZE
  lo 3f
  ld(E,S,HEAP_START)
  cmp B,E
#endif
  hs 3f
Lshape_find_cached:
  field_row F,B,D,G
#ifdef __aarch64__
  ldp G,H,[F,FIELD_KEY]
  cmp G,B
  ccmp H,D,0,EQ
  ne 1f
  ldp D,E,[F,FIELD_NAME]
#else
  ld(G,F,FIELD_KEY)
  cmp G,B
  ne 1f
  ld(H,F,FIELD_LAYOUT)
  cmp H,D
  ne 1f
  ld(D,F,FIELD_NAME)
  ld(E,F,FIELD_AT)
#endif
  ret
1:
  jz(G,2f)
  cache_replace G,H
2:
  entry
  keep(F,D)
  invoke(Llayout_scan)
  take(F,G)
  st(B,F,FIELD_KEY)
  st(G,F,FIELD_LAYOUT)
  st(D,F,FIELD_NAME)
  st(E,F,FIELD_AT)
  leave
3:
  engine_name B,E,F
  lo Lshape_find_cached
// Search the keys of a layout.
Llayout_scan:
#ifdef __aarch64__
  tbnz D,ATTR_KIND_BIT,Lattr_scan
#else
  bt D,ATTR_KIND_BIT
  jc Lattr_scan
#endif
Lshape_find_keys:
  mov H,D
  untag D
  ld(E,D,0)
#ifdef __aarch64__
  shape_keys D,E
#endif
  keep(D,H)
  plus(E,D)
7:
  cmp D,E
  hs 5f
  plus(D,8)
  ld(F,D,0)
  cmp F,B
  eq 6f
  mov G,B
  compare_key F,G,wh,wt,7b
6:
  take(F,H)
// In: D = address of a key in a layout, F = address of the keys, H = kind word
// Out: E = FIELD_AT
// Clobbers: H and flags
// Preserves: all others
Lfield_at:
  mov E,D
  minus(E,F)
  // The first key follows the size word.
  plus(E,OBJ_HEADER-8+FIELD_INLINE)
#ifdef __aarch64__
  tbz H,OUTLINE_KIND_BIT,8f
  sub E,E,OBJ_HEADER+FIELD_INLINE-FIELD_OUTLINE
8:
#endif
  ret
5:
  plus(SP,16)
  imm(D,0)
  imm(E,0)
  ret
Llayout_symbol:
#ifdef __aarch64__
  tbnz D,ATTR_KIND_BIT,Lattr_scan
#else
  bt D,ATTR_KIND_BIT
  jc Lattr_scan
#endif
  jump Lshape_symbol

// Find an own value without making descriptors.
// In: B = raw key or symbol, C = raw object with a layout
// Out: D = address of the value, or zero
// Clobbers: E, F, G, H, T
// Preserves: A, B, C, P, K, J, S, R
Lshape_slot:
  entry
  ld(D,C,OBJ_KIND)
  invoke(Lshape_find)
// In: C = raw object, D = zero for no field, E = FIELD_AT, an entry frame is open
// Out: D = address of the value, or zero
Lfield_slot:
  jz(D,Lreturn_value)
  mov D,C
#ifdef __aarch64__
  tbz E,0,1f
  add D,C,E
  sub D,D,FIELD_INLINE
  leave
1:
  ldr D,[C,OBJ_HEADER]
  add D,D,E
  sub D,D,FIELD_OUTLINE
#else
  lea D,[C+E-FIELD_INLINE]
#endif
  leave

// List the own data of a small object without making descriptors.
// In: C = raw object
// Out: D = end of the keys, or zero if they are not in a row,
//      E = first key, F = first value, G = distance between keys
// Clobbers: none
// Preserves: A, B, C, H, T, P, K, J, S, R
Lfield_rows:
  // The indexes in slots are own data too.
  object_slots D,C,1f
  jump 4f
1:
  ld(D,C,OBJ_KIND)
  mov E,D
  shrq(E,48)
  compare_shape E
  ne 2f
  mov F,C
  plus(F,OBJ_HEADER)
#ifdef __aarch64__
  cmp E,SHAPE_KIND
  eq 1f
  ldr F,[F]
1:
#endif
  mov E,D
  untag E
  ld(D,E,0)
#ifdef __aarch64__
  shape_keys E,D
#endif
  plus(E,8)
  imm(G,8)
  jump 3f
2:
  minus(D,INLINE_BASE)
  cmp D,INLINE_BYTES
  hi 4f
  mov E,C
  plus(E,OBJ_HEADER)
  mov F,E
  plus(F,8)
  imm(G,16)
3:
  cmp D,0
  eq 5f
  plus(D,E)
  ret
4:
  imm(D,0)
5:
  ret

#ifdef __aarch64__
// Accessors follow the fields that a literal starts with. Make the tree with
// room for them before the first object.
// In: B = raw layout of a literal with less than LITERAL_ROOM before it
// Out: the root of the tree before the layout, or 0
// Clobbers: C, x10-x12 and flags
// Preserves: all others
Lliteral_room:
  ldr C,[B,-8]
  cbz C,1f
  stp G,H,[sp,-32]!
  stp T,x30,[sp,16]
  str xzr,[B,-8]
  mov x10,B
  mov x11,C
  bl Lshape_grow
  ldp T,x30,[sp,16]
  ldp G,H,[sp],32
1:
  ret
#endif

// In: B = tagged shape
// Out: A = tagged object, C = raw object
// Clobbers: B, D, E, x10-x12
// Preserves: F, G, H, T, P, K, J, S, R
Lnew_shape:
#ifdef __aarch64__
  mov E,B
  untag B
  ldp C,B,[B,-8]
  add B,B,32
  cbz C,1f
  cmp C,LITERAL_ROOM
  lo 4f
  and E,E,0xffff000000000000
  orr E,C,E
  ldr B,[C,-16]
  add B,B,32
1:
  reserve_cell 3f
2:
  stp xzr,E,[C]
  add D,S,OBJECT_PROTO
  orr D,D,OBJECT_TAG
  stp D,xzr,[C,PROTO]
  orr A,C,OBJECT_TAG
  ret
3:
  keep(E,x30)
  bl Lreserve
  take(E,x30)
  b 2b
4:
  mov B,E
  keep(B,x30)
  untag B
  bl Lliteral_room
  take(B,x30)
  b Lnew_shape
#else
  mov E,B
  untag B
  mov D,B
  sub D,[S+SHAPE_BASE]
  cmp D,0x1000000
  jb 1f
  // A literal can have a tree with spare slots.
  mov D,[B-8]
  mov B,[B]
  test D,D
  jz 4f
  mov B,D
  movabs E,SHAPE_TAG
  or E,D
1:
  mov B,[B-24]
4:
  plus(B,32)
  cmp B,1008
  ja 3f
  reserve_cell 3f
2:
  xor eax,eax
  mov [C],A
  mov [C+8],E
  mov [C+NONEXT],A
  root_proto D,E
  mov [C+PROTO],D
  tag_object A,C
  ret
3:
  push E
  call Lreserve
  pop E
  jmp 2b
#endif

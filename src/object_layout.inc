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
  hs 6f
  ld(F,S,INDEX_OWNER)
  mov G,C
  untag G
  cmp G,F
  ne 3f
  array_uint 3f
  ld(F,S,INDEX_COUNT)
  cmp D,F
  hs 3f
  ld(E,G,0)
  ld(F,S,INDEX_HEAD)
  cmp E,F
  ne 3f
  mov C,G
  shlq(D,3)
  ld(E,S,INDEX_BASE)
  plus(D,E)
  ld(D,D,0)
  ld(B,D,PROP_KEY)
  invoke(Lscan_found)
  leave
6:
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
  lsr T,T,48
  cmp T,OUTLINE_KIND
  ne 1f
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
#ifdef __aarch64__
  ldrb wd,[B]
  cmp D,HIDDEN_NAME
  ne 3f
  bl Lprivate_expand
  jump 4f
3:
#endif
  invoke(Lproperty_append)
#ifdef __aarch64__
4:
#endif
  plus(R,8)
  plus(G,8)
  cmp R,H
  lo 1b
2:
  take(G,H)
  take(A,B)
  leave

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

// Set ROW to the row of raw KEY and LAYOUT. The table exists.
.macro field_row row,key,layout,tmp
#ifdef __aarch64__
  eor \row,\key,\layout,lsr 3
  eor \row,\row,\row,lsr 12
  ldr \tmp,[S,CACHE_MASK]
  and \row,\row,\tmp
  ldr \tmp,[S,MEMBER_TABLE]
  add \row,\tmp,\row,lsl 5
#else
  mov \row,\layout
  shrq(\row,3)
  xorq(\row,\key)
  mov \tmp,\row
  shrq(\tmp,12)
  xorq(\row,\tmp)
  ld(\tmp,S,CACHE_MASK)
  mask(\row,\tmp)
  shlq(\row,5)
  ld(\tmp,S,MEMBER_TABLE)
  plus(\row,\tmp)
#endif
  minus(\row,SHAPE_CACHE_OFFSET)
.endm

// Find a field of a layout.
// In: B = raw key, D = kind word of an object with a layout
// Out: D = address of the key in the layout or zero, E = FIELD_AT
// Clobbers: F, G, H, T
// Preserves: A, B, C, P, K, J, S, R
Lshape_find:
  imm(E,Tag)
  cmp B,E
  hs Lshape_find_miss
  ld(E,S,MEMBER_TABLE)
  jz(E,Lshape_find_keys)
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
4:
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
  invoke(Lshape_find_keys)
  take(F,G)
  st(B,F,FIELD_KEY)
  st(G,F,FIELD_LAYOUT)
  st(D,F,FIELD_NAME)
  st(E,F,FIELD_AT)
  leave
3:
  // The strings of one character stay too.
  native_address E,Lbyte_strings
  mov F,B
  minus(F,E)
  cmp F,CHAR_BYTES
  lo 4b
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
  plus(D,8)
  ld(F,D,0)
  cmp F,B
  eq 6f
  mov G,B
  compare_key F,G,wh,wt,4f
  jump 6f
4:
  cmp D,E
  lo 7b
  plus(SP,16)
Lshape_find_miss:
  imm(D,0)
  imm(E,0)
  ret
6:
  take(F,H)
  mov E,D
  minus(E,F)
  // The first key follows the size word.
  plus(E,OBJ_HEADER-8+FIELD_INLINE)
#ifdef __aarch64__
  lsr H,H,48
  cmp H,OUTLINE_KIND
  ne 8f
  sub E,E,OBJ_HEADER+FIELD_INLINE-FIELD_OUTLINE
8:
#endif
  ret

// Find an own value without making descriptors.
// In: B = raw key, C = raw object with a layout
// Out: D = address of the value, or zero
// Clobbers: E, F, G, H, T
// Preserves: A, B, C, P, K, J, S, R
Lshape_slot:
  entry
  ld(D,C,OBJ_KIND)
  invoke(Lshape_find)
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

// In: B = tagged shape
// Out: A = tagged object, C = raw object
// Clobbers: B, D, E
// Preserves: F, G, H, T, P, K, J, S, R
Lnew_shape:
#ifdef __aarch64__
  mov E,B
  untag B
  ldp C,B,[B,-8]
  add B,B,32
  cbz C,1f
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
#else
  mov E,B
  untag B
  ld(B,B,0)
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

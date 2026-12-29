.macro place_save
  stp x0,x1,[sp,-96]!
  stp x2,x3,[sp,16]
  stp x4,x5,[sp,32]
  stp x6,x7,[sp,48]
  stp x8,x30,[sp,64]
  stp x9,x10,[sp,80]
.endm
.macro place_restore
  ldp x2,x3,[sp,16]
  ldp x4,x5,[sp,32]
  ldp x6,x7,[sp,48]
  ldp x8,x30,[sp,64]
  ldp x9,x10,[sp,80]
  ldp x0,x1,[sp],96
.endm

// Find where a receiver gets a property from, see object_place.
// In: x0 = receiver, x1 = raw name or symbol
// Out: EQ with x16 = place, or NE if only the full lookup can tell
// Clobbers: x9-x17 and flags
// Preserves: all others
Lproperty_place:
  eor x9,x0,OBJECT_TAG
  sub x11,x9,S
  cmp x11,SCRIPT_SIZE
  b.HS 5f
  ldp x17,x10,[x9,OBJ_KIND]
  lsr x11,x17,48
  sub x11,x11,SHAPE_KIND
  tst x11,-1-(OUTLINE_KIND-SHAPE_KIND)
  b.NE 3f
  // Lshape_find knows the keys of symbols.
  cmp x1,JS_TAG
  b.HS 1f
  ldr x12,[S,MEMBER_TABLE]
  cbz x12,1f
  eor x11,x1,x17,lsr 3
  eor x11,x11,x11,lsr 12
  ldr x13,[S,CACHE_MASK]
  and x11,x11,x13
  add x11,x12,x11,lsl 5
  sub x11,x11,SHAPE_CACHE_OFFSET
  ldp x12,x13,[x11,FIELD_KEY]
  cmp x12,x1
  ccmp x13,x17,0,EQ
  b.NE 1f
  ldr x16,[x11,FIELD_AT]
  b 2f
1:
  place_save
  mov D,x17
  bl Lshape_find
  mov x16,E
  place_restore
2:
  cbz x16,Lchain_place
  tbnz x16,0,21f
  ldr x9,[x9,OBJ_HEADER]
21:
  and x16,x16,-8
  add x16,x9,x16
  cmp x0,x0
  ret
3:
  cmp x11,1
  ccmp x17,0,4,NE
  b.EQ 31f
  // Not a proxy, a typed array, an object of pairs or a layout with attributes
  cmp x17,INLINE_BASE
  ccmp x17,JS_TAG,2,HS
  b.HS 4f
  far_addr x12,Lcollection_next
  far_addr x13,Lgenerator_name
  cmp x17,x12
  ccmp x17,x13,4,NE
  b.NE Lplace_unknown
  ldr x11,[x9,OBJ_HEAD]
  cbz x11,Lchain_place
  b 4f
31:
  // A dictionary. Try its last two properties and the row of its list.
  ldr x11,[x9,OBJ_HEAD]
  cbz x11,Lchain_place
  ldp x12,x13,[x11]
  cmp x13,x1
  b.EQ 32f
  cbz x12,33f
  mov x14,x12
  ldr x13,[x12,PROP_KEY]
  cmp x13,x1
  csel x11,x12,x11,EQ
  b.EQ 32f
33:
  own_row x12,x1,x9,x13
  ldp x13,x14,[x12]
  cmp x13,x1
  ccmp x14,x9,0,EQ
  b.NE 4f
  ldp x13,x14,[x12,16]
  ldr x15,[S,MEMBER_EPOCH]
  cmp x13,x11
  ccmp x14,x15,0,EQ
  b.NE 4f
  ldr x11,[x12,32]
  cbz x11,Lchain_place
32:
  ldp x12,x13,[x11,PROP_VALUE]
  bic x14,x13,ENUMERABLE+CONFIG
  add x16,x11,PROP_VALUE+PLACE_PROPERTY
  cmp x14,WRITABLE
  b.NE 34f
  add x15,JS_TAG,ArrayHole
  cmp x12,x15
  b.EQ Lplace_unknown
  cmp x0,x0
  ret
34:
  add x16,x16,PLACE_FIXED
  cbz x14,35f
  sub x16,x16,PLACE_FIXED-PLACE_ACCESSOR
  cmp x14,ACCESSOR
  b.NE Lplace_unknown
35:
  cmp x0,x0
  ret
4:
  place_save
  mov C,x0
  bl Lplace_own
  mov x16,D
  place_restore
  cbz x16,Lchain_place
  tbnz x16,63,Lplace_unknown
  cmp x0,x0
  ret
5:
  lsr x11,x0,48
  and x9,x0,0xffffffffffff
  cmp x0,JS_TAG
  b.LO 6f
  mov w12,StrTag>>48&65535
  cmp w11,w12
  b.EQ 7f
  mov w12,ArrTag>>48&65535
  cmp w11,w12
  b.EQ 8f
  mov w12,FnTag>>48&65535
  cmp w11,w12
  b.NE 9f
  sub x12,x9,S
  cmp x12,SCRIPT_SIZE
  b.HS Lplace_unknown
  // Most functions have only their first properties. The prototypes of
  // functions know that a name can be one of these.
  ldr x11,[x9,OBJ_HEAD]
  cbz x11,4b
  ldr x11,[x11,PROP_SETTER]
  cmp x11,FIRST_OWN
  b.NE 4b
  ldr x10,[x9,PROTO]
  add x11,S,FUNCTION_PROTO
  orr x11,x11,OBJECT_TAG
  cmp x10,x11
  b.EQ Lchain_place
  cmp x10,FUNCTION_TAG
  b.HS Lchain_place
  b Lplace_unknown
9:
  // The booleans.
  sub x12,x0,JS_TAG
  sub x12,x12,2
  cmp x12,1
  b.HI Lplace_unknown
  ldr x10,[S,BOOL_PROTO]
  cbz x10,Lplace_unknown
  b Lchain_place
6:
  ldr x10,[S,NUMBER_PROTO]
  cbz x10,Lplace_unknown
  b Lchain_place
7:
  add x10,S,STRING_PROTO
  orr x10,x10,OBJECT_TAG
  b Lchain_place
8:
  sub x12,x9,S
  cmp x12,SCRIPT_SIZE
  b.HS Lplace_unknown
  ldr x11,[x9,ARR_BACKING]
  cbnz x11,Lplace_unknown
  add x10,S,ARRAY_PROTO
  orr x10,x10,OBJECT_TAG

// The same for the objects from x10 = tagged prototype on.
Lchain_place:
  eor x9,x1,x10,lsr 3
  eor x9,x9,x9,lsr 12
  ldr x13,[S,CACHE_MASK]
  and x9,x9,x13
  ldr x13,[S,MEMBER_TABLE]
  cbz x13,Lplace_unknown
  add x9,x13,x9,lsl PLACE_SHIFT
  mov x11,PLACE_OFFSET&0xffff
  movk x11,PLACE_OFFSET>>16,lsl 16
  sub x9,x9,x11
  ldp x11,x12,[x9,PLACE_KEY]
  ldr w13,[x9,PLACE_EPOCH]
  ldr w14,[S,PROPERTY_EPOCH]
  cmp x11,x1
  ccmp x12,x10,0,EQ
  ccmp w13,w14,0,EQ
  b.NE 3f
  ldr w15,[x9,PLACE_COUNT]
  ldrsw x16,[x9,PLACE_AT]
  add x13,x9,PLACE_GUARDS
  cbz w15,2f
1:
  ldp x10,x11,[x13],PLACE_GUARD
  ldur x12,[x13,-8]
  ldp x14,x17,[x10]
  cmp x11,x14
  ccmp x12,x17,0,EQ
  b.NE 4f
  subs w15,w15,PLACE_GUARD
  b.NE 1b
2:
  cbz x16,21f
  tbnz x16,63,Lplace_unknown
  add x16,x16,S
21:
  cmp x0,x0
  ret
4:
  ldr x10,[x9,PLACE_START]
3:
  mov x17,T
  place_key x1,x11,x12,5f
  mov T,x17
  place_save
  mov D,x10
  mov T,x9
  bl Lplace_fill
  mov x16,D
  place_restore
  tbnz x16,63,Lplace_unknown
  b 21b
5:
  mov T,x17
Lplace_unknown:
  cmp sp,0
  ret

// Read plain data through the cache.
// In: A = key, B = receiver
// Out: EQ with A = value, or NE
// Clobbers: x9-x17 and flags
// Preserves: B and all others. A on a miss.
// Lplace_read takes a raw name that never changes.
Lplace_read:
  stp A,B,[sp,-32]!
  str x30,[sp,16]
  mov x9,A
  b 2f
Lplace_load:
  stp A,B,[sp,-32]!
  str x30,[sp,16]
  lsr x9,A,48
  mov w10,StrTag>>48&65535
  cmp x9,x10
  b.NE 1f
  and x9,A,0xffffffffffff
  ldr x10,[S,HEAP_START]
  cmp x9,x10
  b.HS 3f
  b 2f
1:
  mov x9,A
  mov x11,T
  cell_test x9,x10,SymbolCell
  mov T,x11
  b.NE 3f
2:
  mov A,B
  mov B,x9
  bl Lproperty_place
  b.NE 3f
  tbnz x16,0,3f
  ldp x9,B,[sp]
  ldr x30,[sp,16]
  add sp,sp,32
  mov A,JS_TAG
  cbz x16,4f
  and x16,x16,-8
  ldr A,[x16]
4:
  cmp x0,x0
  ret
3:
  ldp A,B,[sp]
  ldr x30,[sp,16]
  add sp,sp,32
  cmp sp,0
  ret

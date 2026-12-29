// Reads that a site cannot cache: a value inherited by a primitive, an array
// or a function at a site made for something else, and absent or inherited
// names at a site with many layouts. The table belongs to all sites. A key
// and the place where the lookup starts name an entry. An entry holds the
// address of the value while MEMBER_EPOCH and its guards stay.
#define INHERIT_KEY     0
#define INHERIT_START   8
#define INHERIT_EPOCH   16   // 32 bits
#define INHERIT_COUNT   20   // number of guards, 32 bits
#define INHERIT_SLOT    24   // zero if this read cannot be cached
#define INHERIT_GUARDS  32   // object and its first two words, like a chain
#define INHERIT_LIMIT   4
#define INHERIT_SHIFT   7
#define GUARD_SIZE      24

// Find the entry for a receiver. A layout stands for all objects that have
// it, a prototype for all receivers without properties that start there. The
// tag of the start tells the types apart.
// In: x0 = receiver, x1 = raw key
// Out: EQ with x9 = entry and x10 = start, NE if there is none
// Clobbers: x9-x13 and flags. Preserves: all others
Linterp_inherit_entry:
  lsr x11,x0,48
  and x12,x0,0xffffffffffff
  mov w13,ObjTag>>48&65535
  cmp w11,w13
  b.EQ 1f
  cmp x0,JS_TAG
  b.LO 2f
  mov w13,StrTag>>48&65535
  cmp w11,w13
  b.EQ 3f
  mov w13,ArrTag>>48&65535
  cmp w11,w13
  b.EQ 4f
  mov w13,FnTag>>48&65535
  cmp w11,w13
  b.EQ 5f
  // The booleans.
  sub x13,x0,JS_TAG
  sub x13,x13,2
  cmp x13,1
  b.HI 9f
  ldr x10,[S,BOOL_PROTO]
  cbz x10,8f
  b 6f
1:
  ldp x13,x10,[x12]
  cbnz x13,8f
  lsr x13,x10,48
  sub x13,x13,SHAPE_KIND
  cmp x13,OUTLINE_KIND-SHAPE_KIND
  b.LS 6f
  b 9f
2:
  ldr x10,[S,NUMBER_PROTO]
  cbz x10,8f
  b 6f
3:
  add x10,S,STRING_PROTO
  mov x13,StrTag
  orr x10,x10,x13
  b 6f
4:
  ldr x13,[x12,ARR_BACKING]
  cbnz x13,8f
  add x10,S,ARRAY_PROTO
  orr x10,x10,ARRAY_TAG
  b 6f
5:
  // Only the properties that every function starts with.
  sub x13,x12,S
  cmp x13,x24
  b.HS 8f
  ldr x13,[x12]
  cbz x13,8f
  ldr x13,[x13,PROP_SETTER]
  cmp x13,FIRST_OWN
  b.NE 9f
  ldr x10,[x12,PROTO]
  orr x10,x10,FUNCTION_TAG
6:
  eor x9,x1,x10,lsr 3
  eor x9,x9,x9,lsr 12
  and x9,x9,4095
  ldr x13,[S,MEMBER_TABLE]
  cbz x13,8f
  mov x11,INHERIT_OFFSET&0xffff
  movk x11,INHERIT_OFFSET>>16,lsl 16
  sub x13,x13,x11
  add x9,x13,x9,lsl INHERIT_SHIFT
  cmp x0,x0
  ret
8:
  cmp sp,0
9:
  ret

// In: x0 = receiver, x1 = raw key
// Out: EQ with x0 = value and x16 = its address, NE with x0 unchanged
// Clobbers: x9-x17 and flags. Preserves: all others
Linterp_inherited:
  mov x17,x30
  bl Linterp_inherit_entry
  mov x30,x17
  b.NE 9f
  ldp x11,x12,[x9,INHERIT_KEY]
  ldr w13,[x9,INHERIT_EPOCH]
  ldr w14,[S,MEMBER_EPOCH]
  cmp x11,x1
  ccmp x12,x10,0,EQ
  ccmp w13,w14,0,EQ
  b.NE 9f
  ldr w15,[x9,INHERIT_COUNT]
  ldr x16,[x9,INHERIT_SLOT]
  cbz x16,8f
  // A layout does not imply the prototype.
  lsr x11,x10,48
  sub x11,x11,SHAPE_KIND
  cmp x11,OUTLINE_KIND-SHAPE_KIND
  b.HI 1f
  and x11,x0,0xffffffffffff
  ldr x11,[x11,PROTO]
  eor x11,x11,OBJECT_TAG
  ldr x12,[x9,INHERIT_GUARDS]
  cmp x11,x12
  b.NE 9f
1:
  cbz w15,3f
  add x9,x9,INHERIT_GUARDS
2:
  ldr x10,[x9],GUARD_SIZE
  ldp x11,x12,[x9,-16]
  ldp x13,x14,[x10]
  cmp x11,x13
  ccmp x12,x14,0,EQ
  b.NE 9f
  subs w15,w15,1
  b.NE 2b
3:
  ldr x0,[x16]
  cmp x0,x0
  ret
8:
  cmp sp,0
9:
  ret

// Remember where the full lookup found its result.
// In: x0 = result, x1 = receiver, x2 = raw key
// Out: nothing
// Clobbers: x1-x17, d30, d31 and flags. Preserves: x0 and x18-x30
#define FILL_RESULT   16
#define FILL_ENTRY    24
#define FILL_OBJECT   32
#define FILL_COUNT    40
#define FILL_BYTES    48
Linterp_inherit_fill:
  stp x30,x0,[sp,-FILL_BYTES]!
  str x0,[sp,FILL_RESULT]
  mov x0,x1
  mov x1,x2
  permanent_name x1,x11
  b.HS Linterp_inherit_done
  // Slots can gain an index without a change of the first two words.
  ldrb w11,[x1]
  sub w11,w11,48
  cmp w11,10
  b.LO Linterp_inherit_done
  bl Linterp_inherit_entry
  b.NE Linterp_inherit_done
  // Do not repeat a walk that failed.
  ldp x11,x12,[x9,INHERIT_KEY]
  ldr w13,[x9,INHERIT_EPOCH]
  ldr w14,[S,MEMBER_EPOCH]
  cmp x11,x1
  ccmp x12,x10,0,EQ
  ccmp w13,w14,0,EQ
  ldr x11,[x9,INHERIT_SLOT]
  ccmp x11,0,0,EQ
  b.EQ Linterp_inherit_done
  str x9,[sp,FILL_ENTRY]
  str xzr,[sp,FILL_COUNT]
  stp x1,x10,[x9,INHERIT_KEY]
  str w14,[x9,INHERIT_EPOCH]
  str xzr,[x9,INHERIT_SLOT]
  and x2,x0,0xffffffffffff
  lsr x11,x10,48
  sub x11,x11,SHAPE_KIND
  cmp x11,OUTLINE_KIND-SHAPE_KIND
  b.HI 1f
  ldr x9,[x2,PROTO]
  eor x9,x9,OBJECT_TAG
  str x9,[sp,FILL_OBJECT]
  cmp x11,1
  b.EQ 3f
  mov x3,x10
  bl Lshape_find
  cbnz x3,Linterp_inherit_done
  b 3f
1:
  // Strings and arrays own their indices and length, functions the names
  // that Lfirst_key knows.
  and x9,x10,0xffffffffffff
  str x9,[sp,FILL_OBJECT]
  ldrb w9,[x1]
  sub w9,w9,48
  cmp w9,10
  b.LO Linterp_inherit_done
  bl Lfirst_key
  cbnz D,Linterp_inherit_done
3:
  // Walk the prototypes and keep the first two words of each.
  ldr x2,[sp,FILL_OBJECT]
  sub x9,x2,S
  cmp x9,x24
  b.HS 7f
  ldr x10,[sp,FILL_COUNT]
  ldp x13,x3,[x2]
  cmp x10,INHERIT_LIMIT-1
  b.LO 32f
  // The epoch can guard a nonempty plain dictionary. Leave the last guard to
  // another object.
  cbz x13,31f
  cbnz x3,31f
  cmp x9,COMPACT_SIZE
  b.LO 31f
  ldr x11,[x2,NONEXT]
  orr x11,x11,WATCHED_PROTO
  str x11,[x2,NONEXT]
  b 33f
31:
  cmp x10,INHERIT_LIMIT
  b.HS Linterp_inherit_done
32:
  ldr x9,[sp,FILL_ENTRY]
  mov x11,GUARD_SIZE
  madd x9,x10,x11,x9
  add x10,x10,1
  str x10,[sp,FILL_COUNT]
  str x2,[x9,INHERIT_GUARDS]
  stp x13,x3,[x9,INHERIT_GUARDS+8]
33:
  lsr x14,x3,48
  cmp x14,SHAPE_KIND
  b.EQ 5f
  cmp x14,SHAPE_KIND+1
  b.NE 4f
  cbnz x13,Linterp_inherit_done
  b 6f
4:
  // The dictionaries among the prototypes. Others have hidden names.
  cmp x3,ArrayProto
  mov x14,FnPrototype
  ccmp x3,x14,4,NE
  mov x14,StringProto
  ccmp x3,x14,4,NE
  ccmp x3,0,4,NE
  b.NE Linterp_inherit_done
  bl Lscan_prototype
  cbz x3,6f
  ldr x15,[x3,PROP_FLAGS]
  tst x15,-(WRITABLE+ENUMERABLE+CONFIG)-1
  b.NE Linterp_inherit_done
  add x16,x3,PROP_VALUE
  b 8f
5:
  cbnz x13,Linterp_inherit_done
  bl Lshape_find
  cbz x3,6f
  ldr x2,[sp,FILL_OBJECT]
  ldr x14,[x2,OBJ_KIND]
  and x15,x14,0xffffffffffff
  ldr x17,[x15]
  shape_keys x15,x17
  sub x3,x3,x15
  add x3,x3,24
  add x16,x2,x3
  b 8f
6:
  ldr x2,[sp,FILL_OBJECT]
  ldr x9,[x2,PROTO]
  eor x9,x9,OBJECT_TAG
  str x9,[sp,FILL_OBJECT]
  b 3b
7:
  // The chain ends with null.
  eor x9,x2,OBJECT_TAG
  add x10,JS_TAG,1
  cmp x9,x10
  b.NE Linterp_inherit_done
  ldr x10,[sp,FILL_COUNT]
  ldr x9,[sp,FILL_ENTRY]
  cbnz x10,71f
  str x2,[x9,INHERIT_GUARDS]
71:
  adr x16,Linterp_absent_slot
8:
  // A key at another address may hide it: it must be the value read.
  ldr x13,[x16]
  ldr x14,[sp,FILL_RESULT]
  add x15,JS_TAG,ArrayHole
  cmp x13,x15
  ccmp x13,x14,0,NE
  b.NE Linterp_inherit_done
  ldr x9,[sp,FILL_ENTRY]
  ldr w10,[sp,FILL_COUNT]
  ldr w14,[S,MEMBER_EPOCH]
  stp w14,w10,[x9,INHERIT_EPOCH]
  str x16,[x9,INHERIT_SLOT]
Linterp_inherit_done:
  ldp x30,x0,[sp],FILL_BYTES
  ret

// Try the shared entries before a site learns. A site keeps what suits its
// own form: only absent names and numbers go past a new site.
// In: x0 = receiver, PC = operands
// Out: EQ with x0 = value, NE with x0 unchanged
// Clobbers: x1, x2, x9-x17, d0 and flags. Preserves: all others
Linterp_get_shared:
  ldurh w9,[PC,-2]
  lsr x10,x0,48
  mov w11,ObjTag>>48&65535
  cmp w10,w11
  b.EQ 8f
  ldrh w12,[PC,2]
  ldr x11,[K,FRAME_CONSTS]
  ldr x1,[x11,x12,lsl 3]
  and x1,x1,0xffffffffffff
  cmp x0,JS_TAG
  b.LO 3f
  cmp w9,OP_GetNamed
  b.EQ 4f
  mov w11,StrTag>>48&65535
  cmp w10,w11
  mov w12,OP_GetNamedStr
  b.EQ 1f
  mov w11,ArrTag>>48&65535
  cmp w10,w11
  mov w12,OP_GetNamedArray
  b.EQ 1f
  cmp w9,OP_GetNamedFn
  mov w12,OP_GetNamedOne
  ccmp w9,w12,4,NE
  mov w12,OP_GetNamedSame
  ccmp w9,w12,4,NE
  b.EQ 8f
  b Linterp_inherited
1:
  cmp w9,w12
  b.EQ 8f
  // The length needs no lookup.
  ldr x11,[x1]
  and x11,x11,0xffffffffffffff
  mov x12,0x656c
  movk x12,0x676e,lsl 16
  movk x12,0x6874,lsl 32
  cmp x11,x12
  b.NE Linterp_inherited
  and x1,x0,0xffffffffffff
  mov w11,StrTag>>48&65535
  cmp w10,w11
  b.NE 2f
  str x30,[sp,-16]!
  bl Lstring_length
  ldr x30,[sp],16
  cmp x0,x0
  ret
2:
  array_length x9,x1,x10
  ucvtf d0,x9
  fmov x0,d0
  cmp x0,x0
  ret
3:
  // The form for strings also records that it has seen a number.
  cmp w9,OP_GetNamedStr
  b.NE Linterp_inherited
  ldr x11,[PC,8]
  cmp x11,JS_TAG
  b.NE 9f
  b Linterp_inherited
4:
  stp x30,x0,[sp,-16]!
  bl Linterp_inherited
  ldp x30,x1,[sp],16
  b.NE 9f
  adr x9,Linterp_absent_slot
  cmp x16,x9
  csel x0,x0,x1,EQ
  ret
8:
  cmp sp,0
9:
  ret

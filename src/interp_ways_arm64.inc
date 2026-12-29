// The accessors that a GetNamed or SetNamed has found in objects of several
// layouts. A site keeps the first one in its operands. The second one moves it
// to a record, which has the form of those of GetNamedPoly: a count, up to four
// cases that are laid out like the operands, and IC_POLY_TRIED. The optimizer
// gives each case an arm.
#define WAYS_GET      40   // address of the record behind the operands of a GetNamed
#define WAYS_SET      48   // and behind those of a SetNamed
#define WAYS_MISSES   4    // 32 bits: failed attempts to learn another case
#define WAYS_CASES    8
#define WAYS_MAX      4
#define WAYS_ATTEMPTS 16
#define WAY_OP        0    // GetNamedOwn if the object owns the accessor, else GetNamedChain
#define WAY_EPOCH     4    // 32 bits
#define WAY_OFFSET    4    // of the function in its owner or in the vector of that
#define WAY_KIND      8
#define WAY_PROTO     16   // zero if the object owns the accessor
#define WAY_CELL      24   // descriptor of the accessor, or see own_accessor_code
#define WAY_CHAIN     32   // chain record of a getter
#define WAY_BYTES     40

// Find the case of an object. Afterwards \way is its address, or the end of the
// cases with NE. Clobbers: \count, \t1, \t2 and flags
.macro find_way way,kind,proto,count,t1,t2
  ldr \count,[\way],WAYS_CASES
974:
  ldp \t1,\t2,[\way,WAY_KIND]
  cmp \t2,\proto
  ccmp \t2,0,4,NE
  ccmp \t1,\kind,0,EQ
  b.EQ 975f
  add \way,\way,WAY_BYTES
  subs \count,\count,1
  b.NE 974b
  cmp sp,0
975:
.endm

// Set HI if a kind word does not belong to a layout. Clobbers: \tmp
.macro way_layout kind,tmp
  lsr \tmp,\kind,48
  fold_attributes \tmp
  sub \tmp,\tmp,SHAPE_KIND
  cmp \tmp,OUTLINE_KIND-SHAPE_KIND
.endm

// The offset of the code of function \fn in the script, for the optimizer.
// \dst = 0 if it can go or isn't bytecode. Clobbers: flags
.macro own_accessor_code dst,fn,t1,t2
  mov \dst,0
  eor \t1,\fn,FUNCTION_TAG
  sub \t2,\t1,S
  cmp \t2,x24
  b.HS 977f
  ldr \t1,[\t1,8]
  ldr \t2,[S,POOL_START]
  cmp \t1,\t2
  b.HS 977f
  ldr \t2,[\t1,ENTRY_PC]
  adr \dst,Linterp_enter
  cmp \t2,\dst
  sub \dst,\t1,S
  csel \dst,\dst,xzr,EQ
977:
.endm

// Find room for another case.
// In:  x15 = record
// Out: x15 = case, or 0 if all have an accessor that is still there
// Clobbers: x9, x14, x16 and flags
// Preserves: all others
Linterp_spare_way:
  ldr w9,[x15],WAYS_CASES
  cmp w9,WAYS_MAX
  b.LO 3f
  ldr w16,[S,MEMBER_EPOCH]
1:
  ldrh w14,[x15,WAY_OP]
  cmp w14,OP_GetNamedChain
  b.NE 2f
  ldr w14,[x15,WAY_EPOCH]
  cmp w14,w16
  b.NE 4f
2:
  add x15,x15,WAY_BYTES
  subs w9,w9,1
  b.NE 1b
  mov x15,0
4:
  ret
3:
  mov w14,WAY_BYTES
  madd x15,x9,x14,x15
  ret

// Give a site a record with the accessor from its operands.
// In:  x17 = address of the word for the record, PC = operands
// Out: x15 = record or 0
// Clobbers: x9-x11, x14, x16 and flags
// Preserves: all others
Linterp_start_ways:
  str x30,[sp,-16]!
  interp_pool x15,IC_POLY_SIZE,x9,x11,9f
  str x15,[x17]
  mov w9,1
  str w9,[x15]
  ldp x9,x11,[PC]
  ldp x16,x10,[PC,WAY_PROTO]
  cbz x10,21f
  mov w14,OP_GetNamedChain
  bfi x9,x14,0,16
  stp x9,x11,[x15,WAYS_CASES]
  stp x16,x10,[x15,WAYS_CASES+WAY_PROTO]
  ldr x10,[PC,WAY_CHAIN]
  str x10,[x15,WAYS_CASES+WAY_CHAIN]
  b 22f
21:
  // The operands have the offset in place of the prototype.
  lsr x14,x9,32
  mov w10,OP_GetNamedOwn
  bfi x9,x10,0,16
  bfi x9,x16,32,32
  stp x9,x11,[x15,WAYS_CASES]
  stp xzr,x14,[x15,WAYS_CASES+WAY_PROTO]
22:
  mov x9,ACCESSOR_WAYS
  str wzr,[PC,WAY_EPOCH]
  stp x9,xzr,[PC,WAY_KIND]
  stp xzr,xzr,[PC,WAY_CELL]
9:
  ldr x30,[sp],16
  ret

// Choose where a site keeps the accessor of a layout.
// In:  x12 = kind, x13 = prototype, or 0 if the object owns the accessor,
//      x17 = address of the word for the record, PC = operands
// Out: x10 = PC, or a case with its first three fields and no epoch, or 0
// Clobbers: x9, x14-x16 and flags
// Preserves: all others
Linterp_new_way:
  stp x30,x11,[sp,-16]!
  ldr x15,[x17]
  cbnz x15,3f
  mov x10,PC
  // The operands are free without an accessor of another layout.
  ldp x14,x16,[PC,WAY_KIND]
  way_layout x14,x9
  b.HI 9f
  way_layout x12,x9
  b.HI 9f
  ldr x9,[PC,WAY_CELL]
  cbz x9,1f
  ldr w11,[PC,WAY_EPOCH]
  ldr w15,[S,MEMBER_EPOCH]
  cmp w11,w15
  b.NE 9f
  cmp x14,x12
  ccmp x16,x13,0,EQ
  b.EQ 9f
  b 2f
1:
  cmp x14,x12
  b.EQ 9f
2:
  bl Linterp_start_ways
  mov x10,0
  cbz x15,9f
3:
  way_layout x12,x9
  b.HI 8f
  mov x10,x15
  find_way x10,x12,x13,w9,x14,x16
  b.EQ 5f
  mov x11,x15
  bl Linterp_spare_way
  mov x10,x15
  cbz x10,9f
  ldr w9,[x11]
  cmp w9,WAYS_MAX
  cinc w9,w9,LO
  str w9,[x11]
5:
  ldr w9,[PC]
  cmp x13,0
  mov w14,OP_GetNamedChain
  mov w16,OP_GetNamedOwn
  csel w14,w14,w16,NE
  bfi w9,w14,0,16
  stp w9,wzr,[x10]
  stp x12,x13,[x10,WAY_KIND]
  b 9f
8:
  mov x10,0
9:
  ldp x30,x11,[sp],16
  ret

// Keep the function of an accessor that an object owns.
// In:  x3 = address of the function, x10 = raw object, x11 = function,
//      x13 = kind, x17 = address of the word for the record, PC = operands
// Clobbers: x9, x10, x12-x16 and flags
// Preserves: all others
Linterp_learn_own:
  stp x30,x11,[sp,-32]!
  str x10,[sp,16]
  mov x12,x13
  mov x13,0
  bl Linterp_new_way
  cbz x10,9f
  ldr x11,[sp,16]
  ldr x9,[x11,OBJ_HEADER]
  tst x12,1<<OUTLINE_KIND_BIT
  csel x9,x11,x9,EQ
  sub x13,x3,x9
  ldr x11,[sp,8]
  own_accessor_code x14,x11,x9,x15
  cmp x10,PC
  b.EQ 1f
  str w13,[x10,WAY_OFFSET]
  str x14,[x10,WAY_CELL]
  b 9f
1:
  str w14,[PC,WAY_EPOCH]
  stp x12,x13,[PC,WAY_KIND]
  str xzr,[PC,WAY_CELL]
9:
  ldp x30,x11,[sp],32
  ret

// Load the function of an accessor that the object owns.
// In:  x10 = raw object, x15 = case
// Out: x11 = function
// Clobbers: x9, x10, x13, x14 and flags
.macro own_way
  ldp x9,x13,[x15]
  lsr x9,x9,32
  ldr x14,[x10,OBJ_HEADER]
  tst x13,1<<OUTLINE_KIND_BIT
  csel x10,x10,x14,EQ
  ldr x11,[x10,x9]
  // It had no code before its first call.
  ldr x9,[x15,WAY_CELL]
  cbnz x9,976f
  own_accessor_code x9,x11,x10,x14
  str x9,[x15,WAY_CELL]
976:
.endm

// Call the getter of a site with a record.
// In: x0 = receiver, x15 = record, PC = operands
// Out: as Linterp_get_accessor
Linterp_get_way:
  eor x10,x0,OBJECT_TAG
  sub x13,x10,S
  cmp x13,x24
  b.HS Linterp_place_getter
  ldp x9,x12,[x10,OBJ_KIND]
  mov x17,x15
  find_way x15,x9,x12,w16,x13,x14
  b.NE 3f
  ldrh w13,[x15,WAY_OP]
  cmp w13,OP_GetNamedChain
  b.NE 2f
  ldr w13,[x15,WAY_EPOCH]
  ldr w14,[S,MEMBER_EPOCH]
  cmp w13,w14
  b.NE 9f
  ldr x13,[x10,OBJ_HEAD]
  cbnz x13,Linterp_place_getter
  ldp x11,x12,[x15,WAY_CELL]
  b Linterp_check_getter
2:
  own_way
  mov x12,x0
  b Linterp_call_function
3:
  mov x13,x9
  if_attributes x9,x14,Linterp_find_getter
// Learn the case of a layout, if there is room.
// In: x9 = kind, x17 = record
Linterp_inherited_way:
  way_layout x9,x13
  b.HI Linterp_place_getter
  ldr w13,[x17,WAYS_MISSES]
  cmp w13,WAYS_ATTEMPTS
  b.HS Linterp_place_getter
  mov x15,x17
  mov x12,x30
  bl Linterp_spare_way
  mov x30,x12
  cbz x15,Linterp_place_getter
  add w13,w13,1
  str w13,[x17,WAYS_MISSES]
9:
  cmp sp,0
  ret

// Find the setter that a SetNamed with a record has for an object.
// In:  x10 = raw object, x12 = its kind, x15 = record
// Out: x11 = setter and HS, or LO
// Clobbers: x9, x13-x16 and flags
// Preserves: all others
Linterp_set_way:
  ldr x11,[x10,PROTO]
  find_way x15,x12,x11,w16,x13,x14
  b.NE 9f
  ldrh w13,[x15,WAY_OP]
  cmp w13,OP_GetNamedChain
  b.NE 2f
  ldr w13,[x15,WAY_EPOCH]
  ldr w14,[S,MEMBER_EPOCH]
  cmp w13,w14
  b.NE 9f
  ldr x13,[x10,OBJ_HEAD]
  cbnz x13,9f
  ldr x11,[x15,WAY_CELL]
  ldr x13,[x11,PROP_FLAGS]
  tbz x13,0,9f
  ldr x11,[x11,PROP_SETTER]
  cmp x11,FUNCTION_TAG
  ret
2:
  mov x16,x10
  own_way
  mov x10,x16
  cmp x11,FUNCTION_TAG
  ret
9:
  tst xzr,xzr
  ret

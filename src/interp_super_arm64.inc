// Writes to properties of super.

// Leave the setter that a super.x = v calls in the accumulator, or write v
// and leave undefined. Only a plain chain of this script gets a record.
// In: PC = operands of OP_SuperSetter, C = object of the lookup, ACC = v
Linterp_find_setter:
  interp_save
  cmp C,OBJECT_TAG
  b.LO 9f
  cmp C,FUNCTION_TAG
  b.HS 9f
  ldrh w9,[PC,2]
  ldr x10,[K,FRAME_CONSTS]
  ldr B,[x10,x9,lsl 3]
  bl Lfind_property
  cbz D,8f
  sub x9,E,S
  cmp x9,x24
  b.HS 8f
  ldr x9,[D,PROP_FLAGS]
  tbz x9,0,8f
  ldr x9,[D,PROP_SETTER]
  cmp x9,FUNCTION_TAG
  b.LO 8f
  mov ACC,x9
  bl Linterp_learn_setter
  add PC,PC,IC_SETTER
  interp_next
8:
  mov D,0
  bl Linterp_record_setter
9:
Linterp_super_store:
  interp_save
  ldrsh x9,[PC]
  ldr A,[K,x9,lsl 3]
  ldrh w9,[PC,2]
  ldr x10,[K,FRAME_CONSTS]
  ldr B,[x10,x9,lsl 3]
  ldr G,[K,FRAME_THIS]
  mov E,ACC
  bl Lsuper_set
  ldr x9,[K,FRAME_CONSTS]
  ldr x9,[x9,CODE_HDR_DESC]
  ldr x9,[x9,FLAGS]
  tst x9,STRICT_FN
  csel x9,D,xzr,NE
  tst x9,1
  b.NE Lthrow_denied_super
  mov ACC,JS_TAG
  add PC,PC,IC_SETTER
  interp_next

// In:  C = object of the lookup, D = property, E = its owner,
//      PC = operands of OP_SuperSetter
// Clobbers: x9-x16 and flags
Linterp_learn_setter:
  // An insertion below the owner has to end the epoch.
  mov x9,C
1:
  cmp x9,E
  b.EQ 2f
  sub x10,x9,S
  cmp x10,COMPACT_SIZE
  b.LO 9f
  cmp x10,x24
  b.HS 9f
  ldp x11,x12,[x9]
  cbz x11,9f
  cbnz x12,9f
  ldp x11,x12,[x9,PROTO]
  orr x12,x12,WATCHED_PROTO
  str x12,[x9,NONEXT]
  eor x9,x11,OBJECT_TAG
  b 1b
2:
  stp E,F,[sp,-32]!
  str G,[sp,16]
  mov x9,E
  depend_on x9
  ldr G,[sp,16]
  ldp E,F,[sp],32
// The same without a check of the chain, for D = 0.
Linterp_record_setter:
  ldr x12,[PC,4]
  cbnz x12,3f
  // Machine code runs its own copy of the instruction.
  sub x9,PC,S
  cmp x9,x24
  b.HS 9f
  interp_pool x12,SETTER_SIZE,x13,9f
  str x12,[PC,4]
3:
  ldr x16,[S,MEMBER_EPOCH]
  orr x9,C,OBJECT_TAG
  stp x9,x16,[x12]
  str D,[x12,SETTER_SLOT]
9:
  ret

// Named accesses of machine code whose inline guess missed. The record of the
// site is data here: a miss renews it and the code stays as it is.

// Read a property with the record of a site.
// In: x0 = receiver, x1 = operands of a GetNamed
// Out: EQ with x0 = value, NE with x0 unchanged
// Clobbers: x2, x3, x9-x17 and flags
// Preserves: all others
Linterp_site_get:
  eor x2,x0,OBJECT_TAG
  sub x9,x2,S
  cmp x9,x24
  b.HS 8f
  ldr x3,[x2,OBJ_KIND]
  mov x10,x1
  mov x11,1
  ldurh w12,[x1,-2]
  cmp w12,OP_GetNamedPoly
  b.NE 2f
  // Each case has its opcode first and is laid out like the operands.
  ldr x10,[x1,40]
  ldr x11,[x10],8
  cbz x11,8f
1:
  ldrh w12,[x10]
2:
  ldr w13,[x10,4]
  ldp x14,x15,[x10,8]
  cmp x14,x3
  b.NE 7f
  cmp w12,OP_GetNamedOwn
  b.NE 3f
  ldr x0,[x2,x13]
  ret
3:
  cmp w12,OP_GetNamedOutline
  b.NE 4f
  ldr x2,[x2,OBJ_HEADER]
  ldr x0,[x2,x13]
  ret
4:
  ldr x16,[x2]
  ldr x17,[x2,PROTO]
  cmp x15,x17
  ccmp x16,0,0,EQ
  b.NE 7f
  cmp w12,OP_GetNamedProto
  b.NE 5f
  eor x15,x15,OBJECT_TAG
  ldr x14,[x10,24]
  ldr x16,[x15,OBJ_KIND]
  cmp x14,x16
  b.NE 9f
  ldr x0,[x15,x13]
  ret
5:
  cmp w12,OP_GetNamedChain
  b.NE 9f
  ldr w14,[S,MEMBER_EPOCH]
  cmp w13,w14
  b.NE 9f
  ldr x15,[x10,32]
  ldp x16,x17,[x15],16
  ldr w9,[x15,IC_CHAIN_TRACKED-16]
  cbnz w9,61f
6:
  cbz x17,61f
  ldr x9,[x15],24
  ldp x10,x11,[x15,-16]
  ldp x12,x13,[x9]
  cmp x10,x12
  ccmp x11,x13,0,EQ
  b.NE 9f
  sub x17,x17,1
  b 6b
61:
  ldr x0,[x16]
  cmp x0,x0
  ret
7:
  add x10,x10,40
  subs x11,x11,1
  b.NE 1b
8:
  cmp sp,0
9:
  ret

// Write a property with the record of a site.
// In: x0 = value, x1 = operands of a SetNamed, x2 = receiver
// Out: EQ if the write is done
// Clobbers: x3, x9-x17 and flags
// Preserves: all others
Linterp_site_set:
  eor x3,x2,OBJECT_TAG
  sub x9,x3,S
  cmp x9,x24
  b.HS 8f
  ldr x12,[x3,OBJ_KIND]
  ldurh w9,[x1,-2]
  ldr w10,[x1,4]
  ldr x14,[x1,8]
  cmp w9,OP_SetNamedPoly
  b.EQ 1f
  cmp x12,x14
  b.NE 9f
  cmp w9,OP_SetNamedOwn
  b.EQ 3f
  cmp w9,OP_SetNamedOutline
  b.EQ 4f
  cmp w9,OP_SetNamedAdd
  b.NE 9f
  mov x11,x1
  b Linterp_add_field
1:
  mov x11,0
2:
  cmp x11,x10
  b.HS 6f
  add x13,x1,IC_SET_KINDS
  ldr x14,[x13,x11,lsl 3]
  add x11,x11,1
  cmp x14,x12
  b.NE 2b
  add x13,x1,IC_SET_OFFSETS-4
  ldr w10,[x13,x11,lsl 2]
  mov x11,OUTLINE_KIND
  cmp x11,x12,lsr 48
  b.EQ 4f
3:
  str x0,[x3,x10]
  sub x10,x10,OBJ_HEADER
  b 41f
4:
  ldr x3,[x3,OBJ_HEADER]
  str x0,[x3,x10]
41:
  and x9,x12,0xffffffffffff
  str x30,[sp,-16]!
  bl Lfact_store
  ldr x30,[sp],16
  cmp x0,x0
  ret
6:
  ldr x11,[x1,IC_SET_ADD]
  cbz x11,8f
  str x30,[sp,-16]!
  bl Linterp_find_add
  ldr x30,[sp],16
  b.NE 9f
  b Linterp_add_field
8:
  cmp sp,0
9:
  ret

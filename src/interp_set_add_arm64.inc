// SetNamed transitions that add a property.

// Mix the prototype's page and slot with the incoming shape.
.macro interp_transition_index dst,proto,shape
  eor \dst,\proto,\proto,lsr IC_SET_HASH_BITS
  eor \dst,\dst,\shape,lsr 3
  ubfx \dst,\dst,3,IC_SET_HASH_BITS
.endm

// On an update miss, also look for a transition for this prototype.
Linterp_poly_add:
  ldr x11,[PC,IC_SET_ADD]
  cbz x11,Linterp_set_miss
  ldr x15,[x1,PROTO]
  tbnz x11,0,3f
  ldr w13,[x11]
  b 1f
3:
  sub x9,x11,1
  interp_transition_index x10,x15,x12
  add x11,x9,x10,lsl 6
  mov x13,1
  ldr x9,[x11,56]
  cbz x9,Linterp_set_miss
1:
  ldr x9,[x11,8]
  ldr x10,[x11,24]
  cmp x9,x12
  ccmp x10,x15,0,EQ
  b.EQ 2f
  add x11,x11,64
  subs x13,x13,1
  b.NE 1b
  b Linterp_set_miss
2:
  ldr x9,[x1]
  ldr x10,[x1,NONEXT]
  cbnz x9,Linterp_set_miss
  tbnz x10,0,Linterp_set_miss
  eor x15,x15,OBJECT_TAG
  ldr x12,[x11,16]
  ldr x16,[x11,32]
// x11 is the bytecode or a side record. x12 is the new shape.
Linterp_set_add:
  ldp x9,x10,[x15]
  ldr x17,[x11,40]
  cmp x9,x16
  ccmp x10,x17,0,EQ
  b.NE Linterp_set_miss
  ldp x9,x10,[x11,48]
  ldr x16,[S,OBJECT_PROTO]
  ldr x17,[S,MEMBER_EPOCH]
  tbnz x10,63,1f
  // Shallow records survive GC. A recycled prototype must still lead
  // directly to Object.prototype.
  add x14,S,OBJECT_PROTO
  ldr x13,[x15,PROTO]
  eor x13,x13,OBJECT_TAG
  cmp x15,x14
  ccmp x13,x14,4,NE
  b.NE Linterp_set_miss
  ldr x14,[S,GC_COUNT]
  sub x17,x17,x14
  b 2f
1:
  orr x17,x17,0x8000000000000000
2:
  cmp x9,x16
  ccmp x10,x17,0,EQ
  b.NE Linterp_set_miss
  ldr w9,[x11,4]
  str x12,[x1,8]
  str ACC,[x1,x9]
  mov x0,ACC
  and x9,x12,0xffffffffffff
  bl Lfact_join
  add PC,PC,IC_SET
  interp_next
// The accumulator went to offset x10 of the fields of an object of kind x12.
Linterp_store_fact:
  mov x0,ACC
  and x9,x12,0xffffffffffff
  bl Lfact_store
  add PC,PC,IC_SET
  interp_next

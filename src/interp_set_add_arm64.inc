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
  mov x3,x1
  bl Linterp_find_add
  b.NE Linterp_set_miss
// x1 = raw object, x11 = record of its kind and prototype: the operands of
// SetNamedAdd or a side record
Linterp_set_add:
  mov x0,ACC
  mov x3,x1
  bl Linterp_add_field
  b.NE Linterp_set_miss
  add PC,PC,IC_SET
  interp_next

// Find the transition of a mixed store.
// In: x3 = raw object, x11 = IC_SET_ADD of the site, x12 = kind of the object
// Out: EQ with x11 = record, or NE
// Clobbers: x9, x10, x13, x15 and flags
Linterp_find_add:
  ldr x15,[x3,PROTO]
  tbnz x11,0,3f
  ldr w13,[x11]
  b 1f
3:
  sub x9,x11,1
  interp_transition_index x10,x15,x12
  add x11,x9,x10,lsl 6
  mov x13,1
  ldr x9,[x11,56]
  cbz x9,4f
1:
  ldr x9,[x11,8]
  ldr x10,[x11,24]
  cmp x9,x12
  ccmp x10,x15,0,EQ
  b.EQ 2f
  add x11,x11,64
  subs x13,x13,1
  b.NE 1b
4:
  cmp sp,0
2:
  ret

// Add a field with a transition record that fits the kind of the object.
// In: x0 = value, x3 = raw object, x11 = record
// Out: EQ if the field was added, NE if the record is not current
// Clobbers: x9-x17 and flags
// Preserves: all others
Linterp_add_field:
  ldr x9,[x3]
  ldp x15,x10,[x3,PROTO]
  and x10,x10,1
  orr x9,x9,x10
  ldr x10,[x11,24]
  cmp x9,0
  ccmp x15,x10,0,EQ
  b.NE 3f
  eor x15,x15,OBJECT_TAG
  ldp x9,x10,[x15]
  ldp x16,x17,[x11,32]
  cmp x9,x16
  ccmp x10,x17,0,EQ
  b.NE 3f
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
  b.NE 3f
  ldr x14,[S,GC_COUNT]
  sub x17,x17,x14
  b 2f
1:
  orr x17,x17,0x8000000000000000
2:
  cmp x9,x16
  ccmp x10,x17,0,EQ
  b.NE 3f
  ldr w9,[x11,4]
  ldr x12,[x11,16]
  str x12,[x3,OBJ_KIND]
  str x0,[x3,x9]
  and x9,x12,0xffffffffffff
  str x30,[sp,-16]!
  bl Lfact_join
  ldr x30,[sp],16
  cmp x0,x0
3:
  ret

// The accumulator went to offset x10 of the fields of an object of kind x12.
Linterp_store_fact:
  mov x0,ACC
  and x9,x12,0xffffffffffff
  bl Lfact_store
  add PC,PC,IC_SET
  interp_next

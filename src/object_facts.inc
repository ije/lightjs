#ifdef __aarch64__
// What the values of a field have in common. Each layout below a root keeps
// one word at SHAPE_FACT for the field that it adds: the kind word of one
// exact stable layout, or zero, and the FACT_* flags.
// Every store to a field must join its value or give up the fact, and an object
// that leaves its layout must mark it with Lfact_unstable.

// Join a value with the fact of the field that it goes to.
// In: A = value, x9 = raw layout that added the field
// Out: nothing
// Clobbers: x10-x14 and flags
// Preserves: all other registers
Lfact_join:
  ldr x10,[x9,SHAPE_FACT]
  tbnz x10,FACT_ANY_BIT,9f
  eor x12,A,OBJECT_TAG
  sub x13,x12,S
  cmp x13,SCRIPT_SIZE
  b.HS Lfact_any
  ldr x12,[x12,OBJ_KIND]
  cbz x12,Lfact_any
  and x11,x10,FACT_LAYOUT
  cmp x11,x12
  b.EQ 9f
  cbnz x11,Lfact_any
  // Start with a layout of the root realm that no object has left.
  ldr x13,[S,REALM_ROOT]
  cmp x13,S
  b.NE Lfact_any
  lsr x13,x12,48
  cmp x13,SHAPE_KIND
  mov x14,OUTLINE_KIND
  ccmp x13,x14,4,NE
  b.NE Lfact_any
  and x13,x12,0xffffffffffff
  ldr x14,[S,SHAPE_BASE]
  sub x14,x13,x14
  cmp x14,0x1000000-4096
  b.HS Lfact_any
  ldr x14,[x13,-24]
  cmp x14,x13
  b.EQ Lfact_any
  ldr x14,[x13,SHAPE_FACT]
  tbnz x14,FACT_UNSTABLE_BIT,Lfact_any
  orr x11,x10,x12
5:
  str x11,[x9,SHAPE_FACT]
  tbnz x10,FACT_WATCHED_BIT,Lfact_changed
9:
  ret
Lfact_any:
  orr x11,x10,FACT_ANY
  b 5b

// An object of raw layout x9 got another layout, or can get one.
// Clobbers: x10-x14
Lfact_unstable:
  ldr x10,[S,REALM_ROOT]
  ldr x10,[x10,SHAPE_BASE]
  sub x10,x9,x10
  cmp x10,0x1000000-4096
  b.HS 9b
  ldr x10,[x9,-24]
  cmp x10,x9
  b.EQ 9b
  ldr x10,[x9,SHAPE_FACT]
  tbnz x10,FACT_UNSTABLE_BIT,9b
  orr x11,x10,FACT_UNSTABLE
  b 5b

// Give up the facts of layout x9 and its parents.
// Clobbers: x9-x14
Lfact_drop:
  str x30,[sp,-16]!
  // Literals start with a layout outside the trees.
1:
  ldr x10,[S,REALM_ROOT]
  ldr x10,[x10,SHAPE_BASE]
  sub x10,x9,x10
  cmp x10,0x1000000-4096
  b.HS 2f
  ldr x10,[x9,-24]
  cmp x10,x9
  b.EQ 2f
  ldr x10,[x9,SHAPE_FACT]
  bl Lfact_any
  ldr x9,[x9,SHAPE_PARENT]
  b 1b
2:
  ldr x30,[sp],16
  ret

// Join a value with the fact of a field.
// In: A = value, x9 = raw layout, x10 = byte offset of the field from 0
// Clobbers: x9-x14
Lfact_store:
  // Only the root realm has facts, but others can store to its objects.
  ldr x11,[S,REALM_ROOT]
  ldr x11,[x11,SHAPE_BASE]
  sub x11,x9,x11
  cmp x11,0x1000000-4096
  b.HS 9b
  ldr x11,[x9]
  cmp x11,FACT_FIELDS*8
  b.HI 9b
  lsr x13,x10,3
  ldr x12,[x9,SHAPE_GIVEN]
  lsr x11,x12,x13
  tbnz x11,0,9b
  mov x14,x9
1:
  ldr x11,[x9,-24]
  cmp x11,x9
  b.EQ 9b
  ldr x11,[x9]
  sub x11,x11,8
  cmp x11,x10
  b.EQ 2f
  b.LO 9b
  ldr x9,[x9,SHAPE_PARENT]
  b 1b
2:
  ldr x10,[x9,SHAPE_FACT]
  tbz x10,FACT_ANY_BIT,Lfact_join
  mov x11,1
  lsl x11,x11,x13
  orr x12,x12,x11
  str x12,[x14,SHAPE_GIVEN]
  ret

// Join a value with the fact of the field at an address.
// In: A = value, C = object with a layout, D = address of its value
// Clobbers: x9-x14
Lfact_slot:
  and x11,C,0xffffffffffff
  ldr x9,[x11,OBJ_KIND]
  add x10,x11,OBJ_HEADER
  lsr x12,x9,48
  cmp x12,OUTLINE_KIND
  b.NE 1f
  ldr x10,[x10]
1:
  sub x10,D,x10
  and x9,x9,0xffffffffffff
  b Lfact_store

// Retire the code that depends on layout x9. Its vm_cell holds SHAPE_TAG too.
// Clobbers: x10-x14
Lfact_changed:
  stp x0,x9,[sp,-48]!
  stp x15,x30,[sp,16]
  stp x16,x17,[sp,32]
  mov x13,SHAPE_TAG
  orr x0,x9,x13
  ldr x13,[S,REALM_ROOT]
5:
  add x10,x13,CACHE_PAGE
  ldr x10,[x10,JIT_PROTO_TABLE-CACHE_PAGE]
  cbz x10,4f
  proto_bucket x10,x0,x11,x12
1:
  cbz x10,4f
  ldr x11,[x10,8]
  cmp x11,x0
  b.EQ 2f
  ldr x10,[x10,24]
  b 1b
2:
  ldr x10,[x10,16]
3:
  cbz x10,4f
  ldp x10,x16,[x10]
  str wzr,[x16,JIT_BLOCK_VALID]
  mov w17,OPT_CALL_THRESHOLD
  bl Linterp_retire_block
  b 3b
4:
  ldr x13,[x13,REALM_NEXT]
  cbnz x13,5b
  ldp x16,x17,[sp,32]
  ldp x15,x30,[sp,16]
  ldp x0,x9,[sp],48
  ret

// From machine code, after a store.
// In: x16 = value, x17 = kind word of the layout that added the field
// Clobbers: x16, x17, x30 and flags
Lfact_stub:
  and x17,x17,0xffffffffffff
  stp x9,x10,[sp,-80]!
  ldr x10,[x17,SHAPE_FACT]
  tbnz x10,FACT_ANY_BIT,1f
  stp x11,x12,[sp,16]
  stp x13,x14,[sp,32]
  stp x0,x30,[sp,48]
  stp x24,x27,[sp,64]
  mov x24,SCRIPT_BYTES
  mov x27,ObjTag
  mov x0,x16
  mov x9,x17
  bl Lfact_join
  ldp x24,x27,[sp,64]
  ldp x0,x30,[sp,48]
  ldp x13,x14,[sp,32]
  ldp x11,x12,[sp,16]
1:
  ldp x9,x10,[sp],80
  ret
// In: x16 = value, x17 = raw object, x23 = offset of its key from the length
// of the layout
Lfact_stub_slot:
  stp x9,x10,[sp,-80]!
  stp x11,x12,[sp,16]
  ldr x9,[x17,OBJ_KIND]
  sub x10,x23,8
  and x9,x9,0xffffffffffff
  ldr x11,[x9,SHAPE_GIVEN]
  lsr x12,x10,3
  cmp x12,FACT_FIELDS
  b.HS 1f
  lsr x11,x11,x12
  tbnz x11,0,1f
  stp x13,x14,[sp,32]
  stp x0,x30,[sp,48]
  stp x24,x27,[sp,64]
  mov x24,SCRIPT_BYTES
  mov x27,ObjTag
  mov x0,x16
  bl Lfact_store
  ldp x24,x27,[sp,64]
  ldp x0,x30,[sp,48]
  ldp x13,x14,[sp,32]
1:
  ldp x11,x12,[sp,16]
  ldp x9,x10,[sp],80
  ret
#endif

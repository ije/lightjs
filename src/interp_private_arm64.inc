// Private fields through the offset that a site remembers.

// Turn a receiver of the kind in offset x10 into the object with its record.
// Out: x0 = object, x10 = offset without the kind. Clobbers: x1, x2 and flags
Linterp_private_holder:
  and x1,x10,PRIVATE_KIND
  eor x0,x0,x1,lsl 48
  bic x10,x10,PRIVATE_KIND
  cmp x1,PRIVATE_ARRAY
  b.NE 1f
  eor x1,x0,OBJECT_TAG
  sub x2,x1,S
  cmp x2,x24
  b.HS 1f
  ldr x0,[x1,ARR_BACKING]
1:
  ret
// The receiver has another layout than the site, or no layout with the name.
// In: PC = operands, x0 = receiver, ACC = name
Linterp_private_other:
  ldrh w10,[PC,PRIVATE_SITE_RECORD]
  ldr x9,[PC,PRIVATE_SITE_KIND]
  cbz x9,3f
  // Follow a site with few layouts until it knows one or has too many.
  eor x1,x0,OBJECT_TAG
  sub x2,x1,S
  cmp x2,x24
  b.HS Linterp_private_get
  tbnz x9,0,1f
  ldr x3,[x1,OBJ_KIND]
  cmp x3,x9
  b.NE Linterp_private_get
1:
  and x6,ACC,0x7ffffffffff8
  tbnz w10,0,2f
  private_layout x6,Linterp_private_get
  ldr ACC,[x1,x5]
  add PC,PC,GET_PRIVATE_BYTES
  interp_next
2:
  // Load a method from the table of its class.
  ldp x7,x10,[x6,SYMBOL_BRAND]
  and x7,x7,0x7ffffffffff8
  private_layout x7,Linterp_private_get
  ldr x3,[x1,x5]
  b 4f
3:
  bl Linterp_private_holder
  tbnz w10,0,31f
  private_entry x0,ACC,x10,Linterp_private_get
  ldr ACC,[x3,PRIVATE_VALUE]
  add PC,PC,GET_PRIVATE_BYTES
  interp_next
31:
  and x5,ACC,0x7ffffffffff8
  sub x9,x10,PRIVATE_METHOD
  ldp x6,x10,[x5,SYMBOL_BRAND]
  private_entry x0,x6,x9,Linterp_private_get
  ldr x3,[x3,PRIVATE_VALUE]
4:
  add x3,x3,x10
  ldp x4,x5,[x3]
  cbnz x5,Linterp_private_get
  mov ACC,x4
  add PC,PC,GET_PRIVATE_BYTES
  interp_next
// The same for a store of ACC. x5 = name
Linterp_private_other_set:
  mov x7,x5
  ldrh w10,[PC,PRIVATE_SITE_RECORD]
  ldr x9,[PC,PRIVATE_SITE_KIND]
  cbz x9,1f
  tbz x9,0,Linterp_private_set
  eor x1,x0,OBJECT_TAG
  sub x2,x1,S
  cmp x2,x24
  b.HS Linterp_private_set
  and x6,x7,0x7ffffffffff8
  private_layout x6,Linterp_private_set
  str ACC,[x1,x5]
  b 2f
1:
  bl Linterp_private_holder
  private_entry x0,x7,x10,Linterp_private_set
  str ACC,[x3,PRIVATE_VALUE]
2:
  add PC,PC,SET_PRIVATE_BYTES
  interp_next

// Add a private field to the new object of a fused constructor. The first one
// makes the record for all of them.
// In: x5 = name, w10 = its offset, w11 = size of the record, ACC = value
// Clobbers: every register not preserved
// Preserves: P, K, J, S, x23-x29
Linterp_define_private:
  ldr x1,[K,FRAME_THIS]
  eor x1,x1,OBJECT_TAG
  ldr x3,[x1,NONEXT]
  cmp w10,PRIVATE_FIRST
  b.NE 1f
  cbnz x3,3f
  stp x10,x11,[sp,-32]!
  str x30,[sp,16]
  mov x2,x11
  allocate KIND_TABLE
  ldr x30,[sp,16]
  ldp x10,x11,[sp],32
  str x11,[x2,PRIVATE_SIZE]
  orr x3,x2,0x8000000000000000
  str x3,[x1,NONEXT]
  b 2f
1:
  // Other code can have added fields or made the object non-extensible.
  tbz x3,63,3f
  tst x3,7
  b.NE 3f
  and x2,x3,0xfffffffffff8
  ldp x4,x6,[x2]
  cmp x4,x10
  ccmp x10,x6,2,EQ
  b.HS 3f
2:
  add x4,x2,x10
  stp x5,ACC,[x4]
  add x10,x10,PRIVATE_ENTRY
  str x10,[x2,PRIVATE_USED]
  ret
3:
  interp_save
  mov A,ACC
  mov B,x5
  mov C,OwnData
  ldr E,[K,FRAME_THIS]
  b Lclass_private_install

Linterp_private_get:
  interp_save
  ldrsh x9,[PC]
  mov x1,ACC
  ldr x2,[K,x9,lsl 3]
  add x3,PC,PRIVATE_SITE_RECORD
  bl Lprivate_learn
  and w15,w4,PRIVATE_LEARNED
  bl Linterp_code_stale
  bl Lprivate_get
  mov ACC,x0
  add PC,PC,GET_PRIVATE_BYTES
  interp_next
Linterp_private_set:
  interp_save
  ldrsh x9,[PC]
  ldrsh x10,[PC,2]
  ldr x2,[K,x9,lsl 3]
  ldr x1,[K,x10,lsl 3]
  mov x0,ACC
  add x3,PC,PRIVATE_SITE_RECORD
  bl Lprivate_learn
  and w15,w4,PRIVATE_LEARNED
  bl Linterp_code_stale
  bl Lprivate_set
  add PC,PC,SET_PRIVATE_BYTES
  interp_next

Linterp_private_has:
  ldursh x9,[PC,-2]
  ldr x0,[K,x9,lsl 3]
  mov x2,InOp
  b Linterp_binary_slow

// From machine code.
// In: x16 = receiver, x17 = name
// Out: flags of Lprivate_test's result compared to 1
// Clobbers: x30. Preserves: x0-x5
Linterp_jit_private_test:
  stp x0,x1,[sp,-64]!
  stp x2,x3,[sp,16]
  stp x4,x5,[sp,32]
  str x30,[sp,48]
  // Look at the names of the layout. The names of a class come early.
  and x0,x17,0x7ffffffffff8
  ldr x1,[x0,SYMBOL_BRAND]
  and x1,x1,0x7ffffffffff8
  cmp x1,0
  csel x0,x0,x1,EQ
  eor x2,x16,OBJECT_TAG
  sub x3,x2,S
  cmp x3,x24
  b.HS 3f
  ldr x3,[x2,OBJ_KIND]
  lsr x4,x3,48
  cmp x4,SHAPE_KIND
  b.NE 3f
  and x3,x3,0xffffffffffff
  add x0,x0,PRIVATE_TEXT
  ldr x4,[x3]
  mov x5,0
1:
  add x5,x5,8
  cmp x5,x4
  b.HI 2f
  ldr x1,[x3,x5]
  cmp x1,x0
  b.NE 1b
  b 4f
2:
  ldr x1,[x2,NONEXT]
  tbnz x1,63,3f
  cmn x0,1
  b 4f
3:
  mov x1,x17
  mov x2,x16
  bl Lprivate_test
  cmp x3,1
4:
  ldr x30,[sp,48]
  ldp x4,x5,[sp,32]
  ldp x2,x3,[sp,16]
  ldp x0,x1,[sp],64
  ret
// In: x1 = name, x2 = object, x3 = operands
// Out: x0 = boolean. Clobbers: x1-x17 and flags
Linterp_jit_private_has:
  stp PC,x30,[sp,-16]!
  mov PC,x3
  interp_save
  mov x0,x2
  mov x2,InOp
  bl Lbinary
  ldp PC,x30,[sp],16
  ret
// Find the accessor that a private name has in the table of its class.
// In: x1 = name, x2 = receiver
// Out: EQ with x11 = its descriptor, or NE
// Clobbers: x9-x16. Preserves: all others
Linterp_private_accessor:
  and x9,x1,0x7ffffffffff8
  ldp x10,x11,[x9,SYMBOL_BRAND]
  cbz x10,9f
  eor x12,x2,OBJECT_TAG
  sub x13,x12,S
  cmp x13,x24
  b.HS 9f
  ldr x13,[x12,OBJ_KIND]
  lsr x14,x13,48
  cmp x14,SHAPE_KIND
  b.NE 9f
  and x13,x13,0xffffffffffff
  and x10,x10,0x7ffffffffff8
  add x10,x10,PRIVATE_TEXT
  ldr x14,[x13]
  mov x15,0
1:
  add x15,x15,8
  cmp x15,x14
  b.HI 9f
  ldr x16,[x13,x15]
  cmp x16,x10
  b.NE 1b
  add x15,x15,OBJ_HEADER-8
  ldr x15,[x12,x15]
  add x11,x11,x15
  sub x11,x11,PROP_VALUE
  ldr x15,[x11,PROP_FLAGS]
  cmp x15,ACCESSOR
  ret
9:
  cmp sp,0
  ret
// A site that learns its first offset asks for new code.
// In: x1 = name, x2 = receiver, x3 = operands
// Out: x0 = value. Clobbers: x1-x17 and flags
Linterp_jit_private_get:
  stp PC,x30,[sp,-16]!
  mov PC,x3
  interp_save
  bl Linterp_private_accessor
  b.NE 2f
  mov x0,x2
  mov x12,x2
  bl Linterp_call_getter
  b.EQ 1f
  mov x2,x0
2:
  add x3,PC,PRIVATE_SITE_RECORD
  bl Linterp_private_teach
  bl Lprivate_get
  b 1f
// In: x0 = value, x1 = name, x2 = receiver, x3 = operands
Linterp_jit_private_set:
  stp PC,x30,[sp,-16]!
  mov PC,x3
  interp_save
  bl Linterp_private_accessor
  b.NE 2f
  ldr x11,[x11,PROP_SETTER]
  cmp x11,FUNCTION_TAG
  b.HS Linterp_jit_setter
2:
  add x3,PC,PRIVATE_SITE_RECORD
  bl Linterp_private_teach
  bl Lprivate_set
1:
  ldp PC,x30,[sp],16
  ret
// In: x1 = name, x2 = receiver, x3 = address of the offset
// Clobbers: x3-x5, x9-x17 and flags
Linterp_private_teach:
  stp x30,x0,[sp,-32]!
  ldrh w9,[x3]
  str x9,[sp,16]
  bl Lprivate_learn
  cbz x4,1f
  ldr x9,[sp,16]
  cmp x9,0
  cset w15,EQ
  lsl w15,w15,31
  and w9,w4,PRIVATE_LEARNED
  orr w15,w15,w9
  bl Linterp_exit_any
1:
  ldp x30,x0,[sp],32
  ret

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
// In: PC = operands, x0 = receiver, x10 = offset with a kind or for a method
Linterp_private_other:
  bl Linterp_private_holder
  tbnz w10,0,1f
  private_entry x0,ACC,x10,Linterp_private_get
  ldr ACC,[x3,PRIVATE_VALUE]
  add PC,PC,4
  interp_next
1:
  // Load a method from the table of its class.
  and x5,ACC,0x7ffffffffff8
  sub x10,x10,PRIVATE_METHOD
  ldr x6,[x5,SYMBOL_BRAND]
  private_entry x0,x6,x10,Linterp_private_get
  ldr x3,[x3,PRIVATE_VALUE]
  ldr x5,[x5,SYMBOL_METHOD]
  add x3,x3,x5
  ldp x4,x5,[x3]
  cbnz x5,Linterp_private_get
  mov ACC,x4
  add PC,PC,4
  interp_next
Linterp_private_other_set:
  bl Linterp_private_holder
  private_entry x0,x5,x10,Linterp_private_set
  str ACC,[x3,PRIVATE_VALUE]
  add PC,PC,6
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
  bl Lallocate_cell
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
  add x3,PC,2
  bl Lprivate_learn
  bl Lprivate_get
  mov ACC,x0
  add PC,PC,4
  interp_next
Linterp_private_set:
  interp_save
  ldrsh x9,[PC]
  ldrsh x10,[PC,2]
  ldr x2,[K,x9,lsl 3]
  ldr x1,[K,x10,lsl 3]
  mov x0,ACC
  add x3,PC,4
  bl Lprivate_learn
  bl Lprivate_set
  add PC,PC,6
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
  mov x1,x17
  mov x2,x16
  bl Lprivate_test
  cmp x3,1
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
// A site that learns its first offset asks for new code.
// In: x1 = name, x2 = receiver, x3 = operands
// Out: x0 = value. Clobbers: x1-x17 and flags
Linterp_jit_private_get:
  stp PC,x30,[sp,-16]!
  mov PC,x3
  interp_save
  add x3,PC,2
  bl Linterp_private_teach
  bl Lprivate_get
  b 1f
// In: x0 = value, x1 = name, x2 = receiver, x3 = operands
Linterp_jit_private_set:
  stp PC,x30,[sp,-16]!
  mov PC,x3
  interp_save
  add x3,PC,4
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
  bl Linterp_exit_any
1:
  ldp x30,x0,[sp],32
  ret

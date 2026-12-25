// Private fields through the offset that a site remembers.

// Load a method from the table of its class.
// In: PC = operands, x0 = receiver, x10 = offset with its low bit set
Linterp_private_method:
  and x5,ACC,0x7ffffffffff8
  sub x10,x10,1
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

// From machine code. A site that learns its first offset asks for new code.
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

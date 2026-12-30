// x16 is the value in register w2 XOR the object tag. IsHTMLDDA
// compares equal to null or undefined even across realms.
Ljit_nullish:
  jit_emit tst x16,0xffff000000000000
  jit_emit b.NE .+16
  jit_emit ldr x16,[x16,8]
  jit_emit cmp x16,HostDDA
  jit_emit b .+12
Ljit_null_tags:
  str x30,[sp,-16]!
  mov w1,0
  mov w3,0
  jit_rrr sub x16,x0,x25
  jit_emit tst x16,-2
  ldr x30,[sp],16
  ret

// Equality of any two values. Numbers, null, undefined, booleans and
// objects are compared here, as are flat strings against literals.
Ljit_equal_any:
  str x30,[sp,-112]!
  ldurh w9,[BCP,-2]
  // The checked baseline has the same form for the other opcodes.
  add w10,w9,OP_TestEqAny-OP_TestEq
  cmp w9,OP_TestEqAny
  csel w9,w10,w9,LO
  str x9,[sp,8]
  // undefined, null, true or false on one side.
  ldr x0,[CTX,JIT_NREGS]
  ldrsh x9,[BCP]
  jit_idx x9
  str x9,[sp,16]
  bl Ljit_small_const
  ldr x9,[sp,16]
  cbnz w1,1f
  mov x10,x9
  ldr x9,[CTX,JIT_NREGS]
  str x9,[sp,16]
  mov x0,x10
  bl Ljit_small_const
  ldr x9,[sp,16]
  cbz w1,Ljit_equal_registers
1:
  str x0,[sp,24]
  str x1,[sp,32]
  cmp w1,2
  b.NE 10f
  // typeof on a guarded number or boolean is itself a constant string.
  mov x0,x9
  bl Ljit_small_const
  cmp w1,2
  b.NE 10f
  ldr x1,[sp,24]
  untag x0
  untag x1
  system(strcmp)
  cmp w0,0
  cset w0,EQ
  ldr w1,[sp,8]
  eor w0,w0,w1
  and w0,w0,1
  add x1,JS_TAG,2
  add x1,x1,x0
  mov w0,JIT_VAL_FLAG_CONST|JIT_VAL_FLAG_BOOL
  ldr x30,[sp],112
  b Ljit_const_acc
10:
  ldr x0,[sp,16]
  bl Ljit_greg
  mov w2,w0
  ldr w9,[sp,32]
  cmp w9,2
  b.EQ 14f
  ldr x9,[sp,8]
  ldr x10,[sp,24]
  sub x11,x10,JS_TAG
  cmp w9,OP_TestSeqAny
  b.HS 11f
  cmp x11,1
  b.LS 15f
  // A boolean compared with true or false needs only its low tag bit.
  // Other values still need the full abstract equality conversion.
  mov w1,0
  mov w3,0
  jit_rrr sub x16,x0,x25
  jit_emit and x17,x16,-2
  jit_emit cmp x17,2
  str J,[sp,32]
  jit_emit b.NE .
  tbnz w11,0,16f
  jit_emit eor x16,x16,1
16:
  b 42f
15:
  ldr x0,[S,REALM_ROOT]
  ldr x0,[x0,HAS_DDA]
  cbnz x0,151f
  bl Ljit_null_tags
  b Ljit_equal_flags
151:
  mov w1,0
  mov w3,0
  jit_rrr eor x16,x0,x27
  bl Ljit_nullish
  b Ljit_equal_flags
11:
  str x2,[sp,32]
  mov w1,30
  mov x2,x10
  bl Ljit_imm
  ldr x2,[sp,32]
  mov w1,0
  mov w3,0
  jit_rrr cmp x0,x30
Ljit_equal_flags:
  // Feed the flags straight into a following conditional jump.
  ldr w0,[sp,8]
  and w0,w0,1
  ldr x30,[sp],112
  stp x30,x0,[sp,-48]!
  b Ljit_compare_result
14:
  // Ropes and mixed types still use the full equality operation.
  bl Ljit_next_stub
  mov w1,0
  mov w3,0
  jit_emit mov x16,StrTag
  jit_rrr eor x16,x0,x16
  jit_emit tst x16,0xffff800000000000
  // Pack a short literal and its terminator into one comparison.
  // The loaded word must stay on the source page.
  ldr x2,[sp,24]
  untag x2
  bl Ljit_pack_text
  tbz x8,6,18f
  jit_ins b.NE .
  bl Ljit_bcold
  ldr x2,[sp,24]
  untag x2
  mov w1,17
  bl Ljit_imm
  jit_emit ldrb w23,[x16],1
  jit_emit ldrb w30,[x17],1
  jit_emit cmp w23,w30
  jit_emit b.NE .+8
  jit_emit cbnz w30,.-16
  b 19f
18:
  jit_emit and x17,x16,4095
  jit_emit mov x30,4088
  jit_emit ccmp x17,x30,2,EQ
  jit_ins b.HI .
  bl Ljit_bcold
  jit_emit ldr x16,[x16]
  mov w1,56
  sub w8,w1,w8
  lsl x2,x9,x8
  mov w1,17
  bl Ljit_imm
  jit_ins cmp x17,x16,lsl 0
  orr w0,w0,w8,lsl 10
  str w0,[J],4
19:
  bl Ljit_here
  str x0,[sp,40]
  bl Ljit_cold_begin
  b Ljit_equal_slow
// In:  x2 = text
// Out: x9 = its first bytes, x8 = their number in bits, 64 if the text is longer than 7 bytes
// Clobbers: x2, x10 and flags
Ljit_pack_text:
  mov x8,0
  mov x9,0
1:
  ldrb w10,[x2],1
  cbz w10,2f
  lsl x10,x10,x8
  orr x9,x9,x10
  add x8,x8,8
  cmp x8,64
  b.LO 1b
2:
  ret
42:
  str J,[sp,40]
  jit_emit b .
  ldr x0,[sp,32]
  bl Ljit_patch
  stp xzr,xzr,[sp,48]
  stp xzr,xzr,[sp,64]
  stp xzr,xzr,[sp,80]
  str xzr,[sp,96]
  b Ljit_equal_slow
Ljit_equal_registers:
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_greg
  str x0,[sp,16]
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  str x0,[sp,24]
  ldp x2,x3,[sp,16]
  mov w1,0
  jit_rrr cmp x0,x0
  str J,[sp,32]
  mov w0,0x54000000
  add w0,w0,1
  str w0,[J],4
  // The same bits: equal unless it is NaN.
  ldr x2,[sp,16]
  mov w1,0
  mov w3,0
  jit_rrr cmp x0,x25
  jit_emit mov x16,1
  str J,[sp,40]
  mov w0,0x54000000
  add w0,w0,2
  str w0,[J],4
  ldr x2,[sp,16]
  mov w1,0
  mov w3,0
  jit_rrr fmov d30,x0
  jit_emit fcmp d30,d30
  jit_emit cset x16,VC
  str J,[sp,48]
  mov w0,0x14000000
  str w0,[J],4
  ldr x0,[sp,32]
  bl Ljit_patch
  // Two numbers.
  ldr x2,[sp,16]
  mov w1,0
  mov w3,0
  jit_rrr cmp x0,x25
  ldr x2,[sp,24]
  mov w1,0
  mov w3,0
  jit_rrr ccmp x0,x25,2,LO
  str J,[sp,32]
  mov w0,0x54000000
  add w0,w0,2
  str w0,[J],4
  ldr x2,[sp,16]
  mov w1,0
  mov w3,0
  jit_rrr fmov d30,x0
  ldr x2,[sp,24]
  mov w1,0
  mov w3,0
  jit_rrr fmov d31,x0
  jit_emit fcmp d30,d31
  jit_emit cset x16,EQ
  str J,[sp,56]
  mov w0,0x14000000
  str w0,[J],4
  ldr x0,[sp,32]
  bl Ljit_patch
  str xzr,[sp,64]
  str xzr,[sp,72]
  str xzr,[sp,80]
  str xzr,[sp,88]
  str xzr,[sp,96]
  // Distinct objects are unequal for both comparisons.
  jit_emit mov x16,0
  ldr x9,[sp,8]
  cmp w9,OP_TestSeqAny
  b.LO 4f
  // Strict: undefined, null and booleans equal only themselves, and a
  // number is no other type.
  ldr x2,[sp,16]
  mov w1,0
  mov w3,0
  jit_rrr sub x17,x0,x25
  jit_emit cmp x17,3
  str J,[sp,64]
  mov w0,0x54000000
  add w0,w0,9
  str w0,[J],4
  ldr x2,[sp,24]
  mov w1,0
  mov w3,0
  jit_rrr sub x17,x0,x25
  jit_emit cmp x17,3
  str J,[sp,72]
  mov w0,0x54000000
  add w0,w0,9
  str w0,[J],4
  ldr x2,[sp,16]
  mov w1,0
  mov w3,0
  jit_rrr cmp x0,x25
  str J,[sp,88]
  mov w0,0x54000000
  add w0,w0,3
  str w0,[J],4
  ldr x2,[sp,24]
  mov w1,0
  mov w3,0
  jit_rrr cmp x0,x25
  str J,[sp,96]
  mov w0,0x54000000
  add w0,w0,3
  str w0,[J],4
  // An object is no other value.
  ldr x2,[sp,16]
  mov w1,0
  mov w3,0
  jit_rrr cmp x0,x26
  ldr x2,[sp,24]
  mov w1,0
  mov w3,0
  jit_rrr ccmp x0,x26,2,LO
  b 41f
4:
  // Two objects with different bits.
  ldr x2,[sp,16]
  mov w1,0
  mov w3,0
  jit_rrr cmp x0,x26
  ldr x2,[sp,24]
  mov w1,0
  mov w3,0
  jit_rrr ccmp x0,x26,0,HS
41:
  str J,[sp,80]
  mov w0,0x54000000
  add w0,w0,2
  str w0,[J],4
Ljit_equal_slow:
  bl Ljit_save
  ldrsh x0,[BCP]
  jit_idx x0
  mov w1,1
  bl Ljit_argslot
  ldr x0,[CTX,JIT_NREGS]
  mov w1,0
  bl Ljit_argslot
  mov w1,2
  mov x2,161
  ldr x9,[sp,8]
  cmp w9,OP_TestSeqAny
  b.LO 5f
  mov x2,163
5:
  bl Ljit_imm
  jit_emit ldr x16,[x22,BINARY]
  jit_emit blr x16
  bl Ljit_restore
  ldr x0,[CTX,JIT_MODE]
  cbz x0,51f
  jit_emit add x17,x25,3
  jit_emit cmp x16,x17
  bl Ljit_here
  ldr x1,[sp,40]
  bl Ljit_fix
  jit_emit b .
  bl Ljit_cold_end
  jit_epoch
  b Ljit_equal_flags
51:
  jit_emit and x16,x16,1
  add x24,sp,40
6:
  ldr x0,[x24],8
  cbz x0,7f
  bl Ljit_patch
7:
  add x9,sp,104
  cmp x24,x9
  b.LO 6b
  jit_epoch
  jit_emit tst x16,1
  ldr w0,[sp,8]
  eor w0,w0,1
  and w0,w0,1
  ldr x30,[sp],112
  stp x30,x0,[sp,-48]!
  b Ljit_compare_result

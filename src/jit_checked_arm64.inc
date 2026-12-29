// Arithmetic in the checked baseline. An operand that is not known to be a
// number is tested, and other values go to the runtime on a cold path.

// Compile the operation here if it could fail with other operands.
// In: w12 = opcode, BCP = operands
// Out: x0 = 1 if its code is complete, 0 if its handler has to run
// Clobbers: all except the registers of the compiler
Ljit_checked_op:
  stp x30,xzr,[sp,-48]!
  ldr x9,[CTX,JIT_OPT]
  cbnz x9,8f
  ldr x9,[CTX,JIT_DESC]
  ldr w9,[x9,FNDESC_DEOPTS]
  tbz w9,30,8f
  sub w9,w12,OP_Add
  cmp w9,OP_TestSne-OP_Add
  b.LS 2f
  // One operand
  mov w13,0
  cmp w12,OP_Unary
  b.NE 1f
  ldrh w13,[BCP]
  cmp w13,126
  mov w9,43
  ccmp w13,w9,4,NE
  b.EQ 11f
  b 8f
1:
  sub w9,w12,OP_Inc
  cmp w9,OP_Neg-OP_Inc
  mov w10,OP_ToNumeric
  ccmp w12,w10,4,HI
  b.NE 8f
11:
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_isbool
  cbnz w0,8f
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_open_number
  cbz w0,8f
  b Ljit_open_unary
2:
  str x12,[sp,40]
  ldrsh x0,[BCP]
  jit_idx x0
  str x0,[sp,16]
  bl Ljit_open_number
  str x0,[sp,24]
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_open_number
  ldr x1,[sp,24]
  ldr x12,[sp,40]
  orr w0,w0,w1
  cbz w0,8f
  // The handlers have a form for a value that is never a number.
  ldr x0,[sp,16]
  bl Ljit_numable
  cbz w0,8f
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_numable
  cbz w0,8f
  ldr x12,[sp,40]
  sub w9,w12,OP_TestEq
  cmp w9,OP_TestSne-OP_TestEq
  b.HI Ljit_open_binary
  ldr x30,[sp],48
  str x30,[sp,-16]!
  bl Ljit_open_sync
  bl Ljit_equal_any
  mov x0,1
  ldr x30,[sp],16
  ret
8:
  mov x0,0
  ldr x30,[sp],48
  ret

// Out: w0 = 1 if slot x0 is not known to hold a number
// Clobbers: x1-x3
Ljit_open_number:
  str x30,[sp,-16]!
  bl Ljit_isnum
  eor w0,w0,1
  ldr x30,[sp],16
  ret

// Values of handlers have to be in their homes before a call that can throw.
Ljit_open_sync:
  ldr x0,[CTX,JIT_TRY]
  cbz x0,1f
  mov w0,1
  b Ljit_sync
1:
  ret

// Emit fmov d30 from register w2.
.macro jit_open_float
  jit_ins fmov d30,x0
  orr w0,w0,w2,lsl 5
  str w0,[J],4
.endm
// Emit an exact int32 of register w2 in \dest, or go to the cold path.
.macro jit_open_word dest
  jit_open_float
  mov w2,30
  mov w4,\dest
  jit_exact_int w4,0
  jit_ins b.NE .
  bl Ljit_bcold
.endm

Ljit_open_ops:
  fadd d30,d30,d31
  fsub d30,d30,d31
  fmul d30,d30,d31
  fdiv d30,d30,d31
Ljit_open_bits:
  orr w16,w16,w17
  and w16,w16,w17
  eor w16,w16,w17
  lsl w16,w16,w17
  asr w16,w16,w17
  lsr w16,w16,w17

// The frame continues in Ljit_binary_cold: [sp,8] = its return position.
Ljit_open_binary:
  ldr x30,[sp],48
  // The caller expects x0 = 1.
  str x30,[sp,-16]!
  bl 1f
  mov x0,1
  ldr x30,[sp],16
  ret
1:
  stp x30,xzr,[sp,-32]!
  bl Ljit_open_sync
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_greg
  str x0,[sp,16]
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  str x0,[sp,24]
  bl Ljit_next_stub
  ldr x2,[sp,16]
  mov w1,0
  mov w3,0
  jit_rrr cmp x0,x25
  ldr x2,[sp,24]
  jit_ins ccmp x0,x25,2,LO
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  jit_ins b.HS .
  bl Ljit_bcold
  ldurh w9,[BCP,-2]
  cmp w9,OP_Mod
  b.EQ 3f
  b.LO 2f
  cmp w9,OP_Shr
  b.LS 4f
2:
  // Floats: arithmetic or an order
  ldr x2,[sp,16]
  jit_open_float
  ldr x2,[sp,24]
  jit_ins fmov d31,x0
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  ldurh w9,[BCP,-2]
  cmp w9,OP_Mod
  b.HI 21f
  adr x1,Ljit_open_ops
  sub w9,w9,OP_Add
  ldr w0,[x1,x9,lsl 2]
  str w0,[J],4
  jit_emit fmov x16,d30
  b Ljit_binary_cold
21:
  jit_emit fcmp d30,d31
  adr x1,Ljit_fp_cc
  sub w9,w9,OP_TestLt
  ldrb w1,[x1,x9]
  eor w1,w1,1
  jit_ins csinc x16,xzr,xzr,EQ
  orr w0,w0,w1,lsl 12
  str w0,[J],4
  jit_emit add x16,x16,2
  jit_emit add x16,x16,x25
  b Ljit_binary_cold
3:
  // A remainder of int32 values. A negative dividend can give -0.
  ldr x2,[sp,16]
  jit_ins cmp x0,0
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  jit_ins b.LT .
  bl Ljit_bcold
  ldr x2,[sp,16]
  jit_open_word 16
  ldr x2,[sp,24]
  jit_open_word 17
  jit_emit cmp w17,0
  jit_ins b.LE .
  bl Ljit_bcold
  jit_emit udiv w30,w16,w17
  jit_emit msub w16,w30,w17,w16
  b 5f
4:
  ldr x2,[sp,16]
  jit_open_word 16
  ldr x2,[sp,24]
  jit_open_word 17
  ldurh w9,[BCP,-2]
  adr x1,Ljit_open_bits
  sub w9,w9,OP_BitOr
  ldr w0,[x1,x9,lsl 2]
  str w0,[J],4
  cmp w9,OP_Shr-OP_BitOr
  b.EQ 6f
5:
  jit_emit scvtf d30,w16
  jit_emit fmov x16,d30
  b Ljit_binary_cold
6:
  jit_emit ucvtf d30,w16
  jit_emit fmov x16,d30
  b Ljit_binary_cold

Ljit_open_unary:
  ldr x30,[sp],48
  str x30,[sp,-16]!
  bl 1f
  mov x0,1
  ldr x30,[sp],16
  ret
1:
  stp x30,xzr,[sp,-32]!
  bl Ljit_open_sync
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  str x0,[sp,16]
  bl Ljit_next_stub
  ldr x2,[sp,16]
  mov w1,0
  mov w3,0
  jit_rrr cmp x0,x25
  jit_ins b.HS .
  bl Ljit_bcold
  ldr x2,[sp,16]
  ldurh w9,[BCP,-2]
  cmp w9,OP_Neg
  b.EQ 3f
  b.HI 4f
  jit_open_float
  jit_emit fmov d31,1.0
  adr x1,Ljit_open_ops
  sub w9,w9,OP_Inc
  ldr w0,[x1,x9,lsl 2]
  str w0,[J],4
  b 41f
3:
  jit_ins eor x16,x0,0x8000000000000000
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  b 5f
4:
  cmp w9,OP_Unary
  b.NE 42f
  ldrh w9,[BCP]
  cmp w9,126
  b.NE 42f
  jit_open_word 16
  jit_emit mvn w16,w16
  jit_emit scvtf d30,w16
41:
  jit_emit fmov x16,d30
  b 5f
42:
  mov w1,16
  mov w3,w2
  mov w2,0
  jit_rrr mov x0,x0
5:
  bl Ljit_here
  str x0,[sp,8]
  bl Ljit_cold_begin
  bl Ljit_save
  ldr x0,[CTX,JIT_NREGS]
  mov w1,0
  bl Ljit_argslot
  ldurh w9,[BCP,-2]
  mov w2,Inc
  cmp w9,OP_Inc
  b.EQ 6f
  mov w2,Dec
  cmp w9,OP_Dec
  b.EQ 6f
  mov w2,45
  cmp w9,OP_Neg
  b.EQ 6f
  mov w2,ToNumeric
  cmp w9,OP_ToNumeric
  b.EQ 6f
  ldrh w2,[BCP]
6:
  mov w1,2
  bl Ljit_imm
  adr x2,Linterp_jit_unary
  mov w1,16
  bl Ljit_imm
  jit_emit blr x16
  b Ljit_text_end

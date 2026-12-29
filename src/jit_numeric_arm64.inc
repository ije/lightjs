Ljit_op_Add:
  jit_ins fadd d0,d0,d0
  b Ljit_arith
Ljit_op_Sub:
  jit_ins fsub d0,d0,d0
  b Ljit_arith
Ljit_op_Mul:
  jit_ins fmul d0,d0,d0
  b Ljit_arith
Ljit_op_Div:
  jit_ins fdiv d0,d0,d0
// Two numbers in, a number out. w0 = the instruction.
Ljit_arith:
  stp x30,x0,[sp,-64]!
  // Use integer arithmetic when both operands are already exact.
  ldurh w9,[BCP,-2]
  cmp w9,OP_Mul
  b.HI Ljit_arith_float
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_xsrc
  str x0,[sp,32]
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_xsrc
  str x0,[sp,40]
  bl Ljit_nospec
  cbnz w0,Ljit_arith_float
  // An immediate bit operation uses only the low word of a sum or
  // difference. Products may round before the truncation.
  ldurh w9,[BCP,-2]
  cmp w9,OP_Mul
  b.EQ 17f
  ldr x11,[CTX,JIT_END]
  add x0,BCP,14
  cmp x0,x11
  b.HS 17f
  ldrh w0,[BCP,2]
  ldrh w1,[BCP,6]
  cmp w0,OP_Star
  ccmp w1,OP_LdaSmi,0,EQ
  b.NE 17f
  ldrh w0,[BCP,10]
  sub w0,w0,OP_BitOr
  cmp w0,OP_Shr-OP_BitOr
  b.HI 17f
  ldrsh x0,[BCP,4]
  ldrsh x1,[BCP,12]
  cmp x0,x1
  b.NE 17f
  // No other path may enter between the arithmetic and its cast,
  // and no later instruction may need the original sum.
  tbz x0,63,17f
  mvn x0,x0
  ldr x2,[CTX,JIT_DPOS]
  ldr x3,[CTX,JIT_TARGETS]
  add x3,x3,x2,lsl 2
  ldr x4,[x3,16]
  ldr x5,[x3,32]
  ldr x6,[x3,48]
  orr x4,x4,x5
  orr x4,x4,x6
  cbnz x4,17f
  add x2,x2,16
  bl Ljit_live_at
  cbnz w0,17f
  ldrsh x0,[BCP]
  jit_idx x0
  ldr x1,[sp,32]
  bl Ljit_word_src
  tbnz x0,63,Ljit_arith_float
  str x0,[sp,32]
  ldr x0,[CTX,JIT_NREGS]
  ldr x1,[sp,40]
  bl Ljit_word_src
  tbnz x0,63,Ljit_arith_float
  str x0,[sp,40]
  mov w11,1
  b 131f
17:
  ldp x9,x10,[sp,32]
  orr x11,x9,x10
  tbnz x11,61,Ljit_arith_float
  ldurh w11,[BCP,-2]
  cmp w11,OP_Mul
  mov x11,0
  b.NE 131f
  // A product with a positive constant cannot produce -0 here.
  mov x11,x9
  tbnz x9,62,13f
  mov x11,x10
13:
  tst x11,0x4000000000000000
  ccmp w11,0,4,NE
  cset w11,GT
131:
  str x11,[sp,56]
  bl Ljit_allocg
  str x0,[sp,48]
  ldr x0,[sp,32]
  mov w1,16
  bl Ljit_checked_word
  str x0,[sp,32]
  ldr x0,[sp,40]
  tbz x0,62,14f
  ldurh w9,[BCP,-2]
  cmp w9,OP_Mul
  b.EQ 14f
  jit_add_imm w9,w0,14f
  ldr x2,[sp,32]
  ldr x4,[sp,48]
  orr w0,w0,w4
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  b 15f
14:
  mov w1,17
  bl Ljit_checked_word
  str x0,[sp,40]
  ldp x2,x3,[sp,32]
  ldr x4,[sp,48]
  ldurh w9,[BCP,-2]
  cmp w9,OP_Mul
  b.EQ 19f
  cmp w9,OP_Sub
  b.EQ 11f
  jit_ins adds w0,w0,w0
  b 12f
11:
  jit_ins subs w0,w0,w0
12:
  orr w0,w0,w4
  orr w0,w0,w2,lsl 5
  orr w0,w0,w3,lsl 16
  str w0,[J],4
15:
  ldr x0,[sp,56]
  cbnz x0,190f
  mov w0,6
  bl Ljit_guard
  b 190f
19:
  mov w5,0x7c00
  movk w5,0x9b20,lsl 16
  orr w5,w5,w4
  orr w5,w5,w2,lsl 5
  orr w5,w5,w3,lsl 16
  str w5,[J],4
  mov w5,0xc01f
  movk w5,0xeb20,lsl 16
  orr w5,w5,w4,lsl 5
  orr w5,w5,w4,lsl 16
  str w5,[J],4
  mov w0,1
  bl Ljit_guard
  // A zero from a negative operand is -0.
  ldr x11,[sp,56]
  tbnz w11,0,190f
  ldp x2,x3,[sp,32]
  ldr x4,[sp,48]
  mov w5,0x0010
  movk w5,0x2a00,lsl 16
  orr w5,w5,w2,lsl 5
  orr w5,w5,w3,lsl 16
  str w5,[J],4
  mov w5,0x001f
  movk w5,0x7100,lsl 16
  orr w5,w5,w4,lsl 5
  str w5,[J],4
  jit_emit ccmp w16,0,0,EQ
  mov w0,4
  bl Ljit_guard
190:
  ldr x24,[sp,48]
  bl Ljit_def_i
  ldr x30,[sp],64
  ret
Ljit_arith_float:
  bl Ljit_operands
  cbz w0,8f
  bl Ljit_allocf
  mov w24,w0
  ldr x0,[sp,8]
  mov w1,w24
  ldp x2,x3,[sp,16]
  bl Ljit_put
  bl Ljit_def_f
  ldr x30,[sp],64
  ret
8:
  ldr x30,[sp],64
  b Ljit_generic_binary
// Keep an exact source or check the numeric register before the operation.
Ljit_word_src:
  tbnz x1,63,1f
  mov x0,x1
  ret
1:
  stp x30,x0,[sp,-16]!
  bl Ljit_numable
  cbz w0,2f
  ldr x0,[sp,8]
  bl Ljit_freg
  add w0,w0,64
  ldr x30,[sp],16
  ret
2:
  mov x0,-1
  ldr x30,[sp],16
  ret
Ljit_checked_word:
  tbnz x0,62,Ljit_iemit
  cmp w0,64
  b.LO Ljit_iemit
  stp x30,x1,[sp,-16]!
  sub w2,w0,64
  mov w4,w1
  jit_exact_int w4,0
  mov w0,1
  bl Ljit_guard
  ldp x30,x0,[sp],16
  ret
// The register operand and the accumulator as numbers in float registers
// at [sp,16] and [sp,24] of the caller. Returns 0 if one cannot be a
// number.
Ljit_operands:
  str x30,[sp,-16]!
  ldrsh x0,[BCP]
  jit_idx x0
  str x0,[sp,32]
  bl Ljit_numable
  cbz w0,9f
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_numable
  cbz w0,9f
  ldr x0,[sp,32]
  bl Ljit_freg
  str x0,[sp,32]
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_freg
  str x0,[sp,40]
  mov w0,1
9:
  ldr x30,[sp],16
  ret
// An integer remainder of zero keeps the sign of the dividend.
Ljit_op_Mod:
  stp x30,x0,[sp,-48]!
  bl Lopt_cold_spent
  eor w0,w0,1
  cbz w0,0f
  bl Ljit_operands
0:
  cbnz w0,1f
  ldr x30,[sp],48
  b Ljit_generic_binary
1:
  bl Ljit_allocf
  mov w24,w0
  bl Ljit_next_stub
  ldr x2,[sp,16]
  mov w4,16
  jit_exact_int w4,0
  jit_ins b.NE .
  bl Ljit_bcold
  ldr x2,[sp,24]
  mov w4,17
  jit_exact_int w4,0
  jit_ins b.NE .
  bl Ljit_bcold
  jit_emit cmp w17,0
  jit_ins b.EQ .
  bl Ljit_bcold
  jit_emit sdiv w30,w16,w17
  jit_emit msub w30,w30,w17,w16
  jit_emit cbnz w30,.+16
  ldr x2,[sp,16]
  jit_ins ushr d31,d0,63
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  jit_ins shl d0,d31,63
  orr w0,w0,w24
  str w0,[J],4
  jit_emit b .+8
  jit_ins scvtf d0,w30
  orr w0,w0,w24
  str w0,[J],4
  bl Ljit_here
  str x0,[sp,32]
  bl Ljit_cold_begin
  // |x| - trunc(|x| / |y|) * |y| is exact if the quotient is. A wrong one
  // gives a value outside 0..|y|, NaN also fails the comparison.
  mov w1,30
  ldr x2,[sp,16]
  mov w3,0
  jit_rrr fabs d0,d0
  mov w1,31
  ldr x2,[sp,24]
  jit_rrr fabs d0,d0
  mov w1,w24
  mov w2,30
  mov w3,31
  jit_rrr fdiv d0,d0,d0
  mov w2,w24
  mov w3,0
  jit_rrr frintz d0,d0
  mov w3,31
  jit_rrr fmsub d0,d0,d0,d30
  mov w1,0
  mov w3,0
  jit_rrr fcmp d0,0.0
  mov w3,31
  jit_rrr fccmp d0,d0,0,GE
  jit_emit b.PL .+20
  mov w1,16
  ldr x2,[sp,16]
  mov w3,0
  jit_rrr fmov x0,d0
  jit_emit tbz x16,63,.+8
  mov w1,w24
  mov w2,w24
  jit_rrr fneg d0,d0
  bl Ljit_here
  ldr x1,[sp,32]
  bl Ljit_fix
  mov w0,0x14000000
  str w0,[J],4
  bl Ljit_save
  ldrsh x0,[BCP]
  jit_idx x0
  mov w1,1
  bl Ljit_argslot
  ldr x0,[CTX,JIT_NREGS]
  mov w1,0
  bl Ljit_argslot
  mov w1,2
  mov w2,37
  bl Ljit_imm
  jit_emit ldr x16,[x22,BINARY]
  jit_emit blr x16
  bl Ljit_restore
  jit_ins fmov d0,x16
  orr w0,w0,w24
  str w0,[J],4
  bl Ljit_here
  ldr x1,[sp,32]
  bl Ljit_fix
  mov w0,0x14000000
  str w0,[J],4
  bl Ljit_cold_end
  bl Ljit_def_f
  ldr x30,[sp],48
  ret
// A comparison used as a bit operand needs only the low tag bit.
Ljit_bit_source:
  stp x30,x0,[sp,-16]!
  bl Ljit_isbool
  cbz w0,1f
  ldr x0,[sp,8]
  bl Ljit_greg
  add w0,w0,128
  ldr x30,[sp],16
  ret
1:
  ldr x0,[sp,8]
  ldurh w1,[BCP,-2]
  cmp w1,OP_BitOrAny
  b.LO 2f
  bl Ljit_isnum
  b 3f
2:
  bl Ljit_numable
3:
  mov w1,w0
  ldp x30,x0,[sp],16
  cbnz w1,Ljit_isrc
  mov x0,-1
  ret
Ljit_bit_ops:
  orr w0,w0,w0
  and w0,w0,w0
  eor w0,w0,w0
  lsl w0,w0,w0
  asr w0,w0,w0
  lsr w0,w0,w0
Ljit_bitop:
  ldurh w0,[BCP,-2]
  sub w1,w0,OP_BitOrAny-OP_BitOr
  cmp w0,OP_BitOrAny
  csel w0,w1,w0,HS
  stp x30,x0,[sp,-48]!
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_bit_source
  cmn x0,1
  b.EQ 8f
  str x0,[sp,16]
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_bit_source
  cmn x0,1
  b.EQ 8f
  // Reuse x | 0 and x >>> 0 when the sign already matches.
  tbz x0,62,11f
  cbnz w0,11f
  ldp x1,x2,[sp,8]
  cmp x2,16
  b.HS 11f
  ldr w3,[STA,x2,lsl 2]
  and w3,w3,0x7fffffff
  ldr x4,[CTX,JIT_VALUES]
  add x4,x4,x3,lsl 4
  ldr w3,[x4,JIT_VAL_FLAGS]
  mov w4,OP_BitOr
  tbz w3,10,10f
  mov w4,OP_Shr
10:
  cmp w1,w4
  b.NE 11f
  ldrsh x0,[BCP]
  jit_idx x0
  ldr x1,[CTX,JIT_NREGS]
  ldr x30,[sp],48
  b Ljit_copy_slot
11:
  str x0,[sp,24]
  bl Ljit_allocg
  str x0,[sp,32]
  ldr x0,[sp,16]
  mov w1,16
  bl Ljit_iemit
  str x0,[sp,16]
  // A constant on the right is part of the instruction where that fits.
  ldr x0,[sp,24]
  tbz x0,62,20f
  ldr x2,[sp,16]
  ldr x4,[sp,32]
  ldr w9,[sp,8]
  cmp w9,OP_Shl
  b.LO 22f
  and w0,w0,31
  mov w5,0x53000000
  mov w10,w0
  mov w11,31
  cmp w9,OP_Sar
  b.HI 25f
  b.LO 21f
  mov w5,0x13000000
  b 25f
21:
  neg w10,w0
  and w10,w10,31
  sub w11,w11,w0
  b 25f
22:
  cbnz w0,23f
  cmp w9,OP_BitAnd
  b.EQ 20f
  mov w5,0x03e0
  movk w5,0x2a00,lsl 16
  orr w5,w5,w2,lsl 16
  orr w5,w5,w4
  b 26f
23:
  // One run of ones.
  rbit w10,w0
  clz w10,w10
  lsr w11,w0,w10
  add w12,w11,1
  tst w11,w12
  b.NE 20f
  cbz w12,20f
  rbit w12,w12
  clz w12,w12
  sub w11,w12,1
  neg w10,w10
  and w10,w10,31
  mov w5,0x12000000
  cmp w9,OP_BitAnd
  b.EQ 25f
  mov w5,0x32000000
  cmp w9,OP_BitOr
  b.EQ 25f
  mov w5,0x52000000
25:
  orr w5,w5,w10,lsl 16
  orr w5,w5,w11,lsl 10
  orr w5,w5,w2,lsl 5
  orr w5,w5,w4
26:
  str w5,[J],4
  b 27f
20:
  ldr x0,[sp,24]
  mov w1,17
  bl Ljit_iemit
  ldr x2,[sp,16]
  ldr x4,[sp,32]
  ldr w9,[sp,8]
  sub w9,w9,OP_BitOr
  adr x5,Ljit_bit_ops
  ldr w5,[x5,x9,lsl 2]
  orr w5,w5,w4
  orr w5,w5,w2,lsl 5
  orr w5,w5,w0,lsl 16
  str w5,[J],4
27:
  ldr w9,[sp,8]
  ldr x24,[sp,32]
  cmp w9,OP_Shr
  b.NE 1f
  bl Ljit_def_u
  b 3f
1:
  bl Ljit_def_i
3:
  ldr x30,[sp],48
  ret
8:
  ldr x30,[sp],48
  b Ljit_generic_binary

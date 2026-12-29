Lopt_float_ops:
  fadd d0,d0,d0
  fsub d0,d0,d0
  fmul d0,d0,d0
  fdiv d0,d0,d0
Lopt_fp_math:
  ldr w0,[STA,NODE_BASE]
  cbz w0,0f
  mov w1,12
  bl Lopt_double
  cmp w0,w24
  b.EQ Lopt_done
  mov w2,w0
  mov w1,w24
  mov w3,0
  opt_rrr fmov d0,d0
  b Lopt_done
0:
  cmp w28,OP_Shr
  b.EQ Lopt_shift
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_double
  mov w10,w0
  mov w1,w24
  mov w2,w10
  mov w3,0
  cmp w28,OP_Neg
  b.NE 1f
  opt_rrr fneg d0,d0
  b Lopt_done
1:
  mov w11,w28
  cmp w28,OP_Inc
  b.LO 2f
  opt_emit fmov d31,1.0
  mov w3,31
  sub w11,w28,OP_Inc-OP_Add
  b 3f
2:
  ldr w0,[STA,NODE_B]
  mov w1,13
  bl Lopt_double
  mov w3,w0
3:
  sub w11,w11,OP_Add
  adr x0,Lopt_float_ops
  ldr w0,[x0,x11,lsl 2]
  mov w2,w10
  ldrb w1,[STA,NODE_REP]
  cmp w1,REP_INT
  b.EQ 4f
  mov w1,w24
  bl Ljit_put
  b Lopt_done
4:
  mov w1,31
  bl Ljit_put
  mov w0,0
  mov w1,2
  bl Lopt_exit
  jit_no_jcvt w0,5f
  mov w10,REP_INT
  b Lopt_from_double
#ifndef __ARM_FEATURE_JCVT
5:
  opt_emit fmov x16,d31
  b Lopt_tagged
#endif
Lopt_bit_ops:
  orr w0,w0,w0
  and w0,w0,w0
  eor w0,w0,w0
  lsl w0,w0,w0
  asr w0,w0,w0
  lsr w0,w0,w0
Lopt_int_math:
  cmp w28,SSAOP_SUM3
  b.NE 0f
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_src
  mov w10,w0
  ldr w0,[STA,NODE_B]
  mov w1,13
  bl Lopt_src
  mov w3,w0
  mov w2,w10
  mov w1,16
  opt_rrr add w0,w0,w0
Lopt_sum_term:
  ldr w0,[STA,NODE_C]
  mov w1,12
  bl Lopt_int
  mov w3,w0
  mov w2,16
  mov w1,w24
  ldr w4,[STA,NODE_IMM]
  opt_ins add w0,w0,w0,asr 0
  orr w0,w0,w4,lsl 10
  bl Ljit_put
  b Lopt_done
0:
  ldrb w0,[STA,NODE_REP]
  cmp w0,REP_WIDE
  ccmp w28,OP_Add,0,EQ
  b.NE 1f
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_src
  mov w10,w0
  ldr w0,[STA,NODE_B]
  mov w1,13
  bl Lopt_src
  mov w3,w0
  mov w2,w10
  mov w1,w24
  opt_rrr add x0,x0,w0,sxtw
  b Lopt_done
1:
  sub w0,w28,OP_BitOr
  cmp w0,OP_Shr-OP_BitOr
  b.LS Lopt_shift
  ldr w0,[STA,NODE_SNAP]
  cbz w0,0f
  // A product outside the exact range can retry in double precision.
  cmp w28,OP_Mul
  mov w1,3
  csel w1,w1,wzr,EQ
  bl Lopt_exit
0:
  cmp w28,OP_Mul
  b.NE 81f
  ldrb w0,[STA,NODE_FLAGS]
  tbnz w0,7,81f
  // Doubling only needs one add and its overflow flag.
  ldp w0,w1,[STA,NODE_A]
  opt_node x2,x0
  opt_node x3,x1
  ldrb w4,[x2,NODE_REG]
  cmp w4,NODE_REG_INT
  csel x2,x2,x3,EQ
  csel w0,w1,w0,EQ
  ldrb w4,[x2,NODE_REG]
  cmp w4,NODE_REG_INT
  b.NE 81f
  ldr x1,[x2,NODE_IMM]
  mov x2,0x4000000000000000
  cmp x1,x2
  b.NE 81f
  mov w1,12
  bl Lopt_src
  mov w2,w0
  mov w3,w0
  mov w1,w24
  b 23f
81:
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_src
  mov w10,w0
  cmp w28,OP_Mod
  b.NE 6f
  cmp w1,REP_INT
  b.NE Lopt_fail
  ldr w0,[STA,NODE_B]
  mov w1,13
  bl Lopt_src
  cmp w1,REP_INT
  b.NE Lopt_fail
  mov w11,w0
  mov w1,0
  mov w2,w11
  mov w3,0
  opt_rrr cmp w0,0
  opt_guard EQ
  mov w1,16
  mov w2,w10
  mov w3,w11
  opt_rrr sdiv w0,w0,w0
  opt_ins msub w0,w16,w0,w0
  orr w0,w0,w10,lsl 10
  mov w1,w24
  mov w2,0
  mov w3,w11
  bl Ljit_put
  // The zero remainder of a negative dividend is -0.
  mov w1,0
  mov w2,w24
  mov w3,0
  opt_rrr cmp w0,0
  mov w2,w10
  opt_rrr ccmp w0,0,0,EQ
  opt_guard LT
  b Lopt_done
6:
  cmp w28,OP_Inc
  b.LO 2f
  mov w1,w24
  mov w2,w10
  mov w3,0
  b.NE 1f
  opt_rrr adds w0,w0,1
  b 4f
1:
  opt_rrr subs w0,w0,1
  b 4f
2:
  ldr w0,[STA,NODE_B]
  opt_node x1,x0
  ldrb w2,[x1,NODE_REG]
  cmp w2,NODE_REG_INT
  b.NE 21f
  cmp w28,OP_Mul
  b.EQ 21f
  ldr d0,[x1,NODE_IMM]
  fcvtzs w3,d0
  jit_add_imm w28,w3,21f
  orr w0,w0,w10,lsl 5
  orr w0,w0,w24
  str w0,[J],4
  b 4f
21:
  mov w1,13
  bl Lopt_src
  mov w3,w0
  mov w2,w10
  mov w1,w24
  cmp w28,OP_Mul
  b.EQ 5f
  cmp w28,OP_Add
  b.NE 3f
23:
  opt_rrr adds w0,w0,w0
  b 4f
3:
  opt_rrr subs w0,w0,w0
4:
  ldrb w0,[STA,NODE_FLAGS]
  tbz w0,6,41f
  b Lopt_done
41:
  opt_guard VS
  b Lopt_done
5:
  ldrb w0,[STA,NODE_FLAGS]
  tbnz w0,6,52f
  tbz w0,7,51f
  ldp w4,w5,[STA,NODE_A]
  opt_node x4,x4
  opt_node x5,x5
  // A factor checked before the first fork needs no other range check.
  ldrb w6,[x4,NODE_FLAGS]
  ldrb w7,[x5,NODE_FLAGS]
  ldrb w8,[x4,NODE_OP]
  ldrb w9,[x5,NODE_OP]
  tst w6,NODE_CHECKED
  csel w8,w8,wzr,EQ
  tst w7,NODE_CHECKED
  csel w9,w9,wzr,EQ
  ldr x0,[CTX,OPT_FORK]
  cmp BCP,x0
  b.HS 55f
  cmp w8,OP_Sar
  b.NE 54f
  orr w6,w6,NODE_CHECKED
  strb w6,[x4,NODE_FLAGS]
54:
  cmp w9,OP_Sar
  b.NE 55f
  orr w7,w7,NODE_CHECKED
  strb w7,[x5,NODE_FLAGS]
55:
  // Bits 0 and 1 select the operands that need range checks.
  ldr w4,[STA,NODE_IMM]
  cmp w8,OP_Sar
  cset w5,EQ
  orr w4,w4,w5
  cmp w9,OP_Sar
  cset w5,EQ
  orr w4,w4,w5,lsl 1
  cbz w4,52f
  tst w4,1
  csel w2,w2,w3,NE
  cmp w4,3
  b.NE 53f
  mov w1,16
  opt_rrr orr w0,w0,w0
  mov w2,16
53:
  mov w1,0
  mov w3,0
  opt_rrr tst w0,-32768
  opt_guard NE
  ldr w0,[STA,NODE_B]
  mov w1,13
  bl Lopt_src
  mov w3,w0
  mov w2,w10
  mov w1,w24
52:
  bl Lopt_addend
  cbz w0,56f
  sub w4,w0,1
  opt_ins madd w0,w0,w0,w0
  orr w0,w0,w4,lsl 10
  mov w1,w24
  ldrb w4,[STA,NODE_OP]
  cmp w4,SSAOP_SUM3
  b.NE 55f
  mov w1,16
  bl Ljit_put
  b Lopt_sum_term
55:
  bl Ljit_put
  b Lopt_done
56:
  opt_rrr mul w0,w0,w0
  b Lopt_done
51:
  opt_rrr smull x0,w0,w0
  mov w2,w24
  mov w3,w24
  ldr w0,[STA,NODE_IMM]
  tbz w0,2,511f
  // Bits 51 through 63 must all equal the sign bit.
  mov w1,16
  opt_rrr eor x0,x0,x0,lsl 1
  opt_emit tst x16,0xfff0000000000000
  opt_guard NE
  b Lopt_done
511:
  mov w1,0
  opt_rrr cmp x0,w0,sxtw
  opt_guard NE
  // A zero product with a negative operand must stay -0.
  ldr w0,[STA,NODE_B]
  mov w1,13
  bl Lopt_src
  mov w3,w0
  mov w2,w10
  mov w1,16
  opt_rrr orr w0,w0,w0
  opt_emit cmp w16,0
  mov w1,0
  mov w2,w24
  mov w3,0
  opt_rrr ccmp w0,0,0,LT
  opt_guard EQ
  b Lopt_done

// Fuse an adjacent, single-use product or constant shift with a sum
// whose overflow check was eliminated. Return the other register plus one.
Lopt_addend:
  mov w0,0
  ldr w4,[STA,NODE_NEXT]
  opt_node x5,x4
  ldrb w6,[x5,NODE_OP]
  cmp w6,OP_Add
  b.EQ 1f
  cmp w6,SSAOP_SUM3
  ccmp w28,OP_Mul,0,EQ
  b.NE 9f
  ldr w6,[x5,NODE_C]
  cmp w6,w23
  b.EQ 9f
1:
  ldrb w6,[x5,NODE_REP]
  cmp w6,REP_INT
  b.NE 9f
  ldrb w6,[x5,NODE_FLAGS]
  tbz w6,6,9f
  ssa_interval x6,x27,BCP
  ssa_interval x7,x27,x4
  ldr w6,[x6,INTERVAL_END]
  ldr w7,[x7,INTERVAL_POS]
  cmp w6,w7
  b.NE 9f
  ldp w6,w7,[x5,NODE_A]
  cmp w7,w23
  b.NE 9f
  cmp w6,w23
  b.EQ 9f
  opt_node x6,x6
  ldrb w6,[x6,NODE_REG]
  cmp w6,31
  b.HS 9f
  ldrb w7,[x5,NODE_REG]
  cmp w7,31
  b.HS 9f
  mov w24,w7
  mov BCP,x4
  mov STA,x5
  add w0,w6,1
9:
  ret

Lopt_shift:
  // Convert the float straight into the destination for x | 0.
  cmp w28,OP_BitOr
  b.NE 8f
  ldp w0,w1,[STA,NODE_A]
  opt_node x2,x1
  ldrb w3,[x2,NODE_REG]
  cmp w3,NODE_REG_INT
  b.NE 8f
  ldr x2,[x2,NODE_IMM]
  cbnz x2,8f
  opt_node x2,x0
  ldrb w2,[x2,NODE_REP]
  cmp w2,REP_FP
  b.NE 8f
  mov w1,12
  bl Lopt_src
  mov w2,w0
  mov w1,w24
  bl Ljit_double_to_int
  b Lopt_done
8:
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_int
  mov w10,w0
  ldr w0,[STA,NODE_B]
  opt_node x1,x0
  ldrb w2,[x1,NODE_REG]
  cmp w2,NODE_REG_INT
  b.NE 4f
  ldr d0,[x1,NODE_IMM]
  fcvtzs w3,d0
  cmp w28,OP_BitAnd
  b.NE 2f
  cbz w3,4f
  add w2,w3,1
  tst w3,w2
  b.NE 4f
  clz w2,w3
  eor w2,w2,31
  opt_ins ubfx w0,w0,0,1
  orr w0,w0,w2,lsl 10
  b 31f
2:
  cmp w28,OP_Shl
  b.LO 4f
  and w3,w3,31
  cmp w28,OP_Shr
  b.EQ 3f
  bl Lopt_addend
  cbz w0,21f
  sub w2,w0,1
  opt_ins add w0,w0,w0
  cmp w28,OP_Sar
  b.NE 20f
  orr w0,w0,0x800000
20:
  orr w0,w0,w3,lsl 10
  mov w3,w10
  mov w1,w24
  bl Ljit_put
  b Lopt_done
21:
  cmp w28,OP_Shl
  b.NE 3f
  opt_ins ubfx w0,w0,0,1
  eor w2,w3,31
  orr w0,w0,w2,lsl 10
  neg w3,w3
  and w3,w3,31
  b 30f
3:
  opt_ins asr w0,w0,0
  cmp w28,OP_Shr
  b.NE 30f
  orr w0,w0,0x40000000
30:
  orr w0,w0,w3,lsl 16
31:
  mov w3,0
  mov w1,w24
  mov w2,w10
  b 5f
4:
  mov w1,13
  bl Lopt_int
  mov w3,w0
  mov w2,w10
  mov w1,w24
  sub w4,w28,OP_BitOr
  adr x0,Lopt_bit_ops
  ldr w0,[x0,x4,lsl 2]
5:
  ldrb w5,[STA,NODE_REP]
  cmp w5,REP_FP
  b.NE 1f
  mov w1,16
1:
  bl Ljit_put
  cmp w28,OP_Sar
  b.NE 2f
  // Check an invariant shift used as a small factor before the loop.
  ldrb w0,[STA,NODE_FLAGS]
  tst w0,1
  b.EQ Lopt_done
  tst w0,128
  b.EQ Lopt_done
  opt_mark x23,NODE_CHECKED
  mov w10,REP_INT
  b Lopt_check_factor
2:
  ldrb w5,[STA,NODE_REP]
  cmp w5,REP_FP
  b.NE Lopt_done
  mov w1,w24
  mov w2,16
  mov w3,0
  opt_rrr ucvtf d0,w0
  b Lopt_done

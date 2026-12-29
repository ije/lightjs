// Interpreter slots: loads, arithmetic, comparisons and jumps. Keep opcode order.

.p2align INTERP_SLOT_SHIFT
Linterp_ops:
interp_op Halt,OP_Halt
  brk 1
interp_op LdaUndefined,OP_LdaUndefined
  mov ACC,JS_TAG
  interp_next
interp_op LdaNull,OP_LdaNull
  add ACC,JS_TAG,1
  interp_next
interp_op LdaTrue,OP_LdaTrue
  add ACC,JS_TAG,3
  interp_next
interp_op LdaFalse,OP_LdaFalse
  add ACC,JS_TAG,2
  interp_next
interp_op LdaSmi,OP_LdaSmi
  ldrsh x9,[PC],2
  scvtf d0,x9
  fmov ACC,d0
  interp_next
interp_op LdaConst,OP_LdaConst
  interp_const ACC
  interp_next
interp_op Ldar,OP_Ldar
  interp_reg ACC
  interp_next
interp_op Star,OP_Star
  ldrsh x9,[PC],2
  str ACC,[K,x9,lsl 3]
  interp_next
interp_op Mov,OP_Mov
  interp_reg x11
  ldrsh x9,[PC],2
  str x11,[K,x9,lsl 3]
  interp_next
interp_op LdaGlobal,OP_LdaGlobal
  ldr w9,[PC],4
  ldr ACC,[P,x9,lsl 3]
  interp_next
interp_op StaGlobal,OP_StaGlobal
  ldr w9,[PC],4
  str ACC,[P,x9,lsl 3]
  interp_next
interp_op LdaLate,OP_LdaLate
  interp_const A
Linterp_load_late:
  mov C,0
  interp_save
  bl Llate_binding
  mov ACC,A
  interp_next
interp_op StaLate,OP_StaLate
  interp_const A
Linterp_store_late:
  interp_save
  mov B,ACC
  mov C,1
  bl Llate_binding
  interp_next

// acc = r op acc on two numbers, or the generic operator.
.macro interp_arith name,number,ins,token,any
interp_op \name,\number
  interp_reg x0
  cmp x0,JS_TAG
  ccmp ACC,JS_TAG,2,LO
  b.HS 9f
  fmov d0,x0
  fmov d1,ACC
  \ins d0,d0,d1
  fmov ACC,d0
  interp_next
9:
  mov w9,\any
  sturh w9,[PC,-4]
  mov x2,\token
  b Linterp_binary_first
.endm
interp_arith Add,OP_Add,fadd,43,OP_AddAny
interp_arith Sub,OP_Sub,fsub,45,OP_SubAny
interp_arith Mul,OP_Mul,fmul,42,OP_MulAny
interp_arith Div,OP_Div,fdiv,47,OP_DivAny
interp_op Mod,OP_Mod
  interp_reg x0
  cmp x0,JS_TAG
  ccmp ACC,JS_TAG,2,LO
  b.HS 1f
  // Two positive integers divide as integers.
  fmov d0,x0
  fmov d1,ACC
  fcvtzs w11,d0
  fcvtzs w12,d1
  scvtf d2,w11
  scvtf d3,w12
  fcmp d0,d2
  fccmp d1,d3,0,EQ
  b.NE 1f
  cmp w11,0
  ccmp w12,0,4,GT
  b.LE 1f
  udiv w13,w11,w12
  msub w13,w13,w12,w11
  ucvtf d0,w13
  fmov ACC,d0
  interp_next
1:
  b Linterp_mod_slow

.macro interp_bitop name,number,ins,token,convert=scvtf
interp_op \name,\number
  interp_reg x0
  cmp x0,JS_TAG
  ccmp ACC,JS_TAG,2,LO
  b.HS Linterp_slow_\name
#ifdef __ARM_FEATURE_JCVT
  fmov d0,x0
  fmov d1,ACC
  fjcvtzs w11,d0
  fjcvtzs w12,d1
#else
  bl Lto_int32
  mov w11,w0
  mov A,ACC
  bl Lto_int32
  mov w12,w0
#endif
  \ins w11,w11,w12
  \convert d0,w11
  fmov ACC,d0
  interp_next
.endm
interp_bitop BitOr,OP_BitOr,orr,124
interp_bitop BitAnd,OP_BitAnd,and,38
interp_bitop BitXor,OP_BitXor,eor,94
interp_bitop Shl,OP_Shl,lsl,168
interp_bitop Sar,OP_Sar,asr,169
interp_bitop Shr,OP_Shr,lsr,170,ucvtf

.macro interp_compare name,number,cond,token
interp_op \name,\number
  interp_reg x0
  cmp x0,JS_TAG
  ccmp ACC,JS_TAG,2,LO
  b.HS Linterp_slow_\name
  fmov d0,x0
  fmov d1,ACC
  fcmp d0,d1
  interp_bool \cond
  interp_next
.endm
interp_compare TestLt,OP_TestLt,mi,60
interp_compare TestGt,OP_TestGt,gt,62
interp_compare TestLe,OP_TestLe,LS,165
interp_compare TestGe,OP_TestGe,ge,166
interp_compare TestEq,OP_TestEq,EQ,161
interp_compare TestNe,OP_TestNe,NE,162
interp_compare TestSeq,OP_TestSeq,EQ,163
interp_compare TestSne,OP_TestSne,NE,164

interp_op Binary,OP_Binary
  interp_reg x0
  ldrh w2,[PC],2
  b Linterp_binary_slow
interp_op Inc,OP_Inc
  cmp ACC,JS_TAG
  b.HS Linterp_inc_slow
  fmov d0,ACC
  fmov d1,1.0
  fadd d0,d0,d1
  fmov ACC,d0
  interp_next
interp_op Dec,OP_Dec
  cmp ACC,JS_TAG
  b.HS Linterp_dec_slow
  fmov d0,ACC
  fmov d1,1.0
  fsub d0,d0,d1
  fmov ACC,d0
  interp_next
interp_op Neg,OP_Neg
  cmp ACC,JS_TAG
  b.HS 9f
  eor ACC,ACC,0x8000000000000000
  interp_next
9:
  mov C,45
  b Linterp_unary
interp_op Not,OP_Not
  sub x9,ACC,JS_TAG
  sub x9,x9,2
  cmp x9,1
  b.HI Linterp_not_slow
  eor x9,x9,1
  add x9,x9,2
  add ACC,JS_TAG,x9
  interp_next
interp_op Unary,OP_Unary
  ldrh w2,[PC],2
  b Linterp_unary
interp_op ToNumeric,OP_ToNumeric
  cmp ACC,JS_TAG
  b.HS 9f
  interp_next
9:
  mov C,ToNumeric
  b Linterp_unary
interp_op Jmp,OP_Jmp
  ldrsw x9,[PC],4
  add PC,PC,x9,lsl 1
  interp_next
interp_op JmpIfTrue,OP_JmpIfTrue
  ldrsw x11,[PC],4
  sub x10,ACC,JS_TAG
  cmp x10,2
  b.EQ 2f
  cmp x10,3
  b.NE Linterp_jump_true_slow
  add PC,PC,x11,lsl 1
2:
  interp_next
interp_op JmpIfFalse,OP_JmpIfFalse
  ldrsw x11,[PC],4
  sub x10,ACC,JS_TAG
  cmp x10,3
  b.EQ 2f
  cmp x10,2
  b.NE Linterp_jump_false_slow
  add PC,PC,x11,lsl 1
2:
  interp_next
interp_op JmpLoop,OP_JmpLoop
  ldrsw x9,[PC]
  ldr w10,[PC,4]
  ldr x11,[PC,8]
  mov x12,PC
  add PC,PC,4
  add PC,PC,x9,lsl 1
  ldr w13,[S,INTERRUPT]
  cbnz w13,Linterp_stop
  cbnz x11,1f
  subs w10,w10,1
  str w10,[x12,4]
  b.EQ Linterp_osr
  interp_next
1:
  // An optimized inner loop leaves to here, so its outer loop counts here too.
  sub w13,w10,1
  tbnz w13,31,2f
  tbnz w10,LOOP_REFUSED_BIT,2f
  str w13,[x12,4]
  add x15,x12,8
  cbz w13,Linterp_opt_outer
2:
  br x11

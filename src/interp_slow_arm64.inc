// The same from machine code in the baseline: PC = next instruction.
Linterp_jit_tail:
  ldr x12,[x11,FRAME_CALLEE]
// A tail call can overwrite the current frame after evaluating all its
// arguments. Keep the return link and copy from the highest address down.
Linterp_tail_call:
  ldr x9,[K,FRAME_RETURN]
  cbz x9,Linterp_call_target
  eor x13,x12,FUNCTION_TAG
  sub x14,x13,S
  cmp x14,x24
  b.HS Linterp_call_generic
  ldr x14,[x13,8]
  ldr x15,[x14,ENTRY_PC]
  adr x16,Linterp_enter
  cmp x15,x16
  b.EQ 1f
  ldr x15,[x14,FLAGS]
  tst x15,BOUND
  b.EQ Linterp_call_wasm
  bl Linterp_bind_frame
  b Linterp_tail_call
1:
  ldr x15,[x11,FRAME_THIS]
  cmp x15,ARRAY_TAG
  b.HS 1f
  ldr x16,[x14,FLAGS]
  tbnz x16,14,1f
  sub x16,x15,JS_TAG
  cmp x16,1
  b.HI Linterp_call_generic
1:
  stp x15,x12,[K,FRAME_THIS]
  mov x0,K
  mov x1,x10
  cbz x1,3f
2:
  ldr x9,[x11,-8]!
  str x9,[x0,-8]!
  subs x1,x1,1
  b.NE 2b
3:
  mov x11,K
  b Linterp_call_body

Linterp_call_bound:
  ldr x15,[x14,FLAGS]
  tst x15,BOUND
  b.EQ Linterp_call_wasm
  bl Linterp_bind_frame
  b Linterp_call_target

// In: x10 = argc, x11 = callee frame, x13 = closure, x14 = descriptor
Linterp_call_wasm:
  ldr x15,[x14,ENTRY_PC]
  far_addr x16,Lwasm_call
  cmp x15,x16
  b.NE Linterp_call_generic
  mov x16,sp
  add x16,x16,CALL_BUDGET
  cmp x16,BP
  b.LO Linterp_call_generic
  interp_save
  stp x10,x11,[sp,-16]!
  mov A,x10
  mov D,x11
  mov E,x14
  ldr F,[x13,32]
  bl Lwasm_fast_call
  ldp x10,x11,[sp],16
  cbz B,Linterp_call_generic
  b Linterp_native_result

// Change the outgoing frame of a bound function into a call of its target.
// In: x10 = argc, x11 = callee frame, x14 = descriptor
// Out: x10 = argc, x12 = target, both also in the frame
// Clobbers: x0-x5, x15
Linterp_bind_frame:
  ldr x15,[x14,80]
  add x0,x10,x15
  cmp x0,255
  b.HI Linterp_call_generic
  sub x1,x11,x0,lsl 3
  and x1,x1,-16
  add x2,x1,STACK_BUDGET
  cmp x2,BP
  b.LO Linterp_call_generic
  mov x2,sp
  cmp x1,x2
  csel x1,x1,x2,LO
  mov sp,x1
  // The last argument has the lowest address. Move it first.
  sub x1,x11,x10,lsl 3
  sub x2,x1,x15,lsl 3
  cbz x15,3f
1:
  cmp x1,x11
  b.HS 2f
  ldr x3,[x1],8
  str x3,[x2],8
  b 1b
2:
  add x1,x14,BOUND_ARGS
  mov x2,x11
21:
  ldr x3,[x1],8
  str x3,[x2,-8]!
  subs x15,x15,1
  b.NE 21b
3:
  mov x10,x0
  ldp x12,x0,[x14,64]
  stp x0,x12,[x11,FRAME_THIS]
  ret

// The argument array is private and dense. Lay it out for generic dispatch.
Linterp_spread_call:
  interp_save
  and x9,ACC,0xffffffffffff
  ldr x0,[x9]
  ldr x14,[x9,16]
  sub x10,sp,x0,lsl 4
  add x10,x10,STACK_BUDGET
  cmp x10,BP
  b.LO Linterp_overflow
  stp x12,x13,[sp,-16]!
  mov x3,sp
  mov x10,x0
  cbz x10,2f
1:
  ldr x11,[x14],8
  stp x11,x11,[sp,-16]!
  subs x10,x10,1
  b.NE 1b
2:
  mov x1,sp
  blr x15
  ldr x9,[K,FRAME_SP]
  mov sp,x9
  mov ACC,A
  interp_next

// x0 = left, acc = right, x2 = operator.
Linterp_binary_slow:
  interp_save
  mov x1,x0
  mov x0,ACC
  bl Lbinary
  mov ACC,x0
  interp_next
.macro interp_slow name,token,any
Linterp_slow_\name:
  mov w9,\any
  sturh w9,[PC,-4]
  mov x2,\token
  b Linterp_binary_slow
.endm
interp_slow BitOr,124,OP_BitOrAny
interp_slow BitAnd,38,OP_BitAndAny
interp_slow BitXor,94,OP_BitXorAny
interp_slow Shl,168,OP_ShlAny
interp_slow Sar,169,OP_SarAny
interp_slow Shr,170,OP_ShrAny
Linterp_slow_TestLt:
  mov w9,OP_TestLtAny
  sturh w9,[PC,-4]
  mov x2,60
  b Linterp_binary_slow
Linterp_slow_TestGt:
  mov w9,OP_TestGtAny
  sturh w9,[PC,-4]
  mov x2,62
  b Linterp_binary_slow
Linterp_slow_TestLe:
  mov w9,OP_TestLeAny
  sturh w9,[PC,-4]
  mov x2,165
  b Linterp_binary_slow
Linterp_slow_TestGe:
  mov w9,OP_TestGeAny
  sturh w9,[PC,-4]
  mov x2,166
  b Linterp_binary_slow
Linterp_slow_TestEq:
  mov w9,OP_TestEqAny
  sturh w9,[PC,-4]
  mov x2,161
  b Linterp_binary_slow
Linterp_slow_TestNe:
  mov w9,OP_TestNeAny
  sturh w9,[PC,-4]
  mov x2,162
  b Linterp_binary_slow
Linterp_slow_TestSeq:
  mov w9,OP_TestSeqAny
  sturh w9,[PC,-4]
  mov x2,163
  b Linterp_binary_slow
Linterp_slow_TestSne:
  mov w9,OP_TestSneAny
  sturh w9,[PC,-4]
  mov x2,164
  b Linterp_binary_slow
// acc = operator C on acc.
Linterp_unary:
  interp_save
  mov A,ACC
  bl Lunary_code
  mov ACC,A
  interp_next
Linterp_inc_slow:
  mov x11,43
  mov x12,Inc
  b 1f
Linterp_dec_slow:
  mov x11,45
  mov x12,Dec
1:
  interp_save
  stp x11,x12,[sp,-16]!
  mov A,ACC
  mov C,ToNumeric
  bl Lunary
  ldp x11,x12,[sp],16
  cmp A,JS_TAG
  b.HS 2f
  mov B,A
  fmov d0,1.0
  fmov A,d0
  mov C,x11
  bl Lbinary
  mov ACC,A
  interp_next
2:
  mov C,x12
  bl Lunary
  mov ACC,A
  interp_next
Linterp_not_slow:
  mov A,ACC
  bl Lis_truthy
  eor x9,A,1
  add x9,x9,2
  add ACC,JS_TAG,x9
  interp_next
Linterp_jump_true_slow:
  mov A,ACC
  bl Lis_truthy
  cbz A,1f
  ldursw x11,[PC,-4]
  add PC,PC,x11,lsl 1
1:
  interp_next
Linterp_jump_false_slow:
  mov A,ACC
  bl Lis_truthy
  cbnz A,1f
  ldursw x11,[PC,-4]
  add PC,PC,x11,lsl 1
1:
  interp_next

// The instruction after a prefix takes its operand from the prefix.
Linterp_wide:
  ldr w10,[PC],4
  ldrh w9,[PC],2
  cmp w9,OP_Ldar
  b.EQ 1f
  cmp w9,OP_CreateArguments
  b.EQ 2f
  cmp w9,OP_RestArgs
  b.EQ 7f
  cmp w9,OP_LdaContext
  b.LO 6f
  cmp w9,OP_PushContext
  b.LO 3f
  b.EQ 4f
  cmp w9,OP_ResetIteration
  b.EQ 5f
  sub w0,w9,OP_LdaCell
  mov C,x10
  cmp w0,OP_StaCell-OP_LdaCell
  b.LS Linterp_cell_slot
  b 6f
1:
  add PC,PC,2
  mvn x10,x10
  ldr ACC,[K,x10,lsl 3]
  interp_next
7:
  add PC,PC,2
  mvn x9,x10
  b Linterp_rest_args
2:
  mov w0,w10
  ldr w1,[PC],4
  b Linterp_create_arguments_wide
3:
  cmp w9,OP_StaContext
  ldrh w9,[PC],4
  b.EQ Linterp_store_context
  b Linterp_load_context
4:
  add PC,PC,2
  mov w0,w10
  b Linterp_push_context
5:
  interp_save
  lsr w8,w10,31
  and x0,x10,0x7fffffff
  ldr w1,[PC]
  b Linterp_reset_slot
6:
  ldr x11,[K,FRAME_CONSTS]
  ldr A,[x11,x10,lsl 3]
  cmp w9,OP_EvalVar
  b.EQ 7f
  add PC,PC,2
  cmp w9,OP_StaLate
  b.LO Linterp_load_late
  b.EQ Linterp_store_late
  cmp w9,OP_RegExp
  b.EQ Linterp_new_regexp
  // A direct eval reads the prefix itself.
  sub PC,PC,4
  interp_next
7:
  interp_save
  mov F,A
  b Linterp_eval_record

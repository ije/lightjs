// Inline a function that reads its arguments by position. The call site
// fixes the count, so counters and loop tests fold while the graph is built
// and no arguments are stored. A failed check resumes before the call, so
// the body can have no effect other than one final call. If the build finds
// anything else, it starts again without this step.

// In: x4 = callee that starts with SaveArgs, x10 = its code, x14 = OPT_MUTABLE
Lopt_inline_arguments:
  cbz x14,Lopt_invoke
  .irp state,OPT_NOARGS,OPT_ARGS,OPT_MCALL,OPT_RECORD,OPT_BRANCH,JIT_TRY
    ldr x0,[CTX,\state]
    cbnz x0,Lopt_invoke
  .endr
  ldr x0,[x4,FLAGS]
  mov x1,GENERATOR
  movk x1,(ASYNC_BODY+ASYNC_GEN)>>16,lsl 16
  tst x0,x1
  b.NE Lopt_invoke
  ldrh w0,[BCP,4]
  cmp w0,OPT_MAX_ARGS
  b.HI Lopt_invoke
  mov x16,0
  mov w17,0
  b Lopt_inline_receiver

// The caller's map keeps the values while the callee is built.
Lopt_save_arguments:
  ldp x1,x2,[sp]
  ldrsh x0,[x2,2]
  sub x1,x1,x0,lsl 2
  ldrh w2,[x2,4]
  ldr x0,[CTX,OPT_DEPTH]
  str x0,[CTX,OPT_ARGS]
  str x1,[CTX,OPT_ARGV]
  str x2,[CTX,OPT_ARGC]
  str xzr,[CTX,OPT_ARGS_END]
  str xzr,[CTX,OPT_ARGS_TRIPS]
  b Lopt_next

// w28 = instruction in the body of such a function
Lopt_argument_op:
  cmp w28,OP_ArgLength
  b.EQ 1f
  cmp w28,OP_ArgAt
  b.EQ 2f
  cmp w28,OP_JmpLoop
  b.EQ 3f
  cmp w28,OP_Return
  b.EQ 4f
  cmp w28,OP_Jmp
  b.EQ Lopt_jump
  sub w0,w28,OP_JmpIfTrue
  cmp w0,1
  b.LS 5f
  cmp w28,OP_Mov
  b.LS Lopt_plain_op
  cmp w28,OP_Undefs
  b.EQ Lopt_undefs
  bl Lopt_fold_step
  // Nothing else can run after the call.
  ldr x0,[CTX,OPT_ARGS_END]
  cbnz x0,Lopt_fail
  cmp w28,OP_Call
  b.NE Lopt_plain_op
  ldr x0,[CTX,OPT_ARGS]
  cmp x0,1
  b.NE Lopt_fail
  bl Lopt_checkpoint
  b Lopt_invoke
1:
  ldr x0,[CTX,OPT_ARGC]
  ucvtf d0,x0
  fmov x4,d0
  b Lopt_folded
2:
  mov x0,x24
  bl Lopt_small_constant
  ldr x1,[CTX,OPT_ARGV]
  ldr x2,[CTX,OPT_ARGC]
  fcvtzs x0,d0
  cmp x0,x2
  b.HS Lopt_fail
  ldr w24,[x1,x0,lsl 2]
  cbz w24,Lopt_fail
  b Lopt_next
3:
  ldr x0,[CTX,OPT_ARGS_TRIPS]
  cmp x0,OPT_MAX_ARGS
  b.HS Lopt_fail
  add x0,x0,1
  str x0,[CTX,OPT_ARGS_TRIPS]
  ldrsw x0,[BCP,2]
  add BCP,BCP,x0,lsl 1
  add BCP,BCP,6
  b Lopt_bytecode
4:
  // The call left the checkpoint after its result returned to the caller.
  ldr x0,[CTX,OPT_ARGS_END]
  cmp x0,0
  ccmp x0,x24,4,NE
  b.NE Lopt_fail
  str xzr,[CTX,OPT_ARGS]
  cbz x24,Lopt_fail
  b Lopt_return_depth
5:
  cbz x24,Lopt_fail
  opt_node x0,x24
  ldrb w0,[x0,NODE_OP]
  cmp w0,SSAOP_CONST
  b.NE Lopt_fail
  b Lopt_cond

// Leave with the constant result if both inputs are known integers.
// In: w28 = instruction
// Preserves: w28 and x24. Clobbers: x0-x9, d0-d2 and flags
Lopt_fold_step:
  mov x9,x30
  sub w0,w28,OP_Inc
  cmp w0,1
  b.LS 1f
  sub w0,w28,OP_Add
  cmp w0,1
  b.LS 1f
  sub w0,w28,OP_TestLt
  sub w1,w28,OP_TestLtAny
  cmp w28,OP_TestLtAny
  csel w8,w1,w0,HS
  cmp w8,OP_TestSne-OP_TestLt
  b.LS 2f
  ret
1:
  mov x0,x24
  bl Lopt_small_constant
  fmov d1,d0
  fmov d2,1.0
  sub w0,w28,OP_Inc
  cmp w0,1
  b.HI 11f
  fadd d0,d1,d2
  fsub d1,d1,d2
  fcsel d0,d0,d1,LO
  b 12f
11:
  bl Lopt_operand
  bl Lopt_small_constant
  fadd d2,d0,d1
  fsub d0,d0,d1
  cmp w28,OP_Add
  fcsel d0,d2,d0,EQ
12:
  fmov x4,d0
  b Lopt_folded
2:
  mov x0,x24
  bl Lopt_small_constant
  fmov d1,d0
  bl Lopt_operand
  bl Lopt_small_constant
  // One bit per comparison that holds for less, greater and equal.
  fcmp d0,d1
  mov w0,0xa5
  mov w1,0xaa
  csel w0,w0,w1,LT
  mov w1,0x5c
  csel w0,w1,w0,EQ
  lsr w0,w0,w8
  tst w0,1
  add x4,JS_TAG,2
  cinc x4,x4,NE
  b Lopt_known_test

// In: x0 = id, x9 = return address if it is no integer literal
// Out: d0 = its value
// Clobbers: x0, x1 and flags
Lopt_small_constant:
  cbz x0,1f
  opt_node x1,x0
  ldrb w0,[x1,NODE_OP]
  cmp w0,SSAOP_CONST
  b.NE 1f
  ldr d0,[x1,NODE_IMM]
  fcvtzs w0,d0
  scvtf d3,w0
  fcmp d0,d3
  b.NE 1f
  ret
1:
  cmp w28,OP_ArgAt
  b.EQ Lopt_fail
  ret x9

// A call that returns from this function continues in the caller with its
// result as the accumulator.
Lopt_argument_call:
  mov w0,OP_New
  cmp w28,OP_Call
  ccmp w28,w0,4,NE
  b.NE Lopt_fail
  mov x9,STA
  ldr STA,[sp]
  str xzr,[CTX,OPT_DEPTH]
  ldr x0,[CTX,JIT_POS]
  add x0,x0,14
  str x0,[CTX,JIT_POS]
  str x9,[sp,-16]!
  bl Lopt_snapshot
  ldr STA,[sp],16
  mov x0,1
  str x0,[CTX,OPT_DEPTH]
  ldr x0,[CTX,OPT_SNAPSHOT]
  str x0,[CTX,OPT_RESTART]
  ldr x0,[CTX,OPT_COUNT]
  add x0,x0,1
  str x0,[CTX,OPT_ARGS_END]
  b Lopt_inlined_result

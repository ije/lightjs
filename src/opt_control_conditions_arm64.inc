// A call can select two different sequences of stores. When both
// reach the latch with the same live slots no value phi is needed.
Lopt_instance:
  cbz x24,Lopt_fail
  ldr x1,[CTX,OPT_DEPTH]
  cbnz x1,Lopt_fail
  ldur x1,[BCP,34]
  cbz x1,Lopt_fail
  mov x0,1
  str x0,[CTX,OPT_MUTABLE]
  bl Lopt_checkpoint
  bl Lopt_operand
  mov x1,x0
  mov x2,x24
  add x4,BCP,2
  mov w0,OP_InstanceOf
  bl Lopt_binary
  b Lopt_result

Lopt_not:
  cbz x24,Lopt_fail
  // Keep negation as a boolean when a store or return needs its value.
  ldrh w0,[BCP,2]
  sub w0,w0,OP_JmpIfTrue
  cmp w0,1
  b.LS 91f
90:
  mov w0,OP_Not
  mov x1,x24
  mov x4,1
  bl Lopt_unary
  b Lopt_result
91:
  ldr x9,[CTX,OPT_BRANCH]
  cbnz x9,Lopt_fail
  // An inverted boolean branch can use the original predicate. An
  // exit must resume before Not with the unconverted accumulator.
  mov w8,1
  opt_node x0,x24
  ldrb w0,[x0,NODE_OP]
  .irp op,SSAOP_SELECT,SSAOP_UNBOX,SSAOP_BOOL,OP_IsNumber,OP_IsType,OP_InstanceOf
    cmp w0,\op
    b.EQ 3f
  .endr
  mov w8,0
  // Other values take both edges too if this graph allows a split.
  // Without one, an object keeps the hot path and the rest exit.
  ldr x0,[CTX,OPT_MUTABLE]
  cbnz x0,3f
  ldr x9,[CTX,OPT_DEPTH]
  cbnz x9,1f
  ldr x0,[CTX,OPT_LOOP]
  cbnz x0,Lopt_mutate
  b 1f
3:
  ldr x9,[CTX,OPT_DEPTH]
  cbnz x9,4f
  ldrh w28,[BCP,2]
  ldrsw x10,[BCP,4]
  cmp x10,0
  b.LE 5f
  add x10,BCP,x10,lsl 1
  add x10,x10,8
  bl Lopt_thread_branch
  ldr x9,[CTX,OPT_LOOP]
  ldr x1,[CTX,JIT_OPT]
  ldr x2,[CTX,JIT_END]
  cmp x9,0
  csel x1,x1,x2,NE
  cmp x10,x1
  b.HS 5f
  ldr x11,[CTX,JIT_CODE]
  sub x2,x10,x11
  ldr x0,[CTX,OPT_NREGS]
  bl Ljit_live_at
  cbnz w0,5f
  add x2,BCP,8
  sub x2,x2,x11
  ldr x0,[CTX,OPT_NREGS]
  bl Ljit_live_at
  cbnz w0,5f
  mov w0,OP_JmpIfTrue+OP_JmpIfFalse
  sub w28,w0,w28
  add BCP,BCP,2
  b Lopt_split
5:
  cbnz w8,Lopt_fail
  ldr x0,[CTX,JIT_CODE]
  sub x0,BCP,x0
  stp x0,x0,[CTX,JIT_POS]
4:
  // A callee tests a boolean, or a value that was falsy too often, like
  // any other condition.
  cbnz w8,90b
  ldr x1,[CTX,OPT_DESC]
  ldr x2,[x1,FNDESC_CODE]
  sub x2,BCP,x2
  mov w3,1
  bl Ljit_marked_at
  cbz w0,6f
  ldr x9,[CTX,OPT_DEPTH]
  cbz x9,Lopt_fail
  b 90b
6:
  str xzr,[CTX,OPT_RESTART]
  bl Lopt_checkpoint
  mov w0,OP_Not
  mov x1,x24
  mov x4,0
  bl Lopt_unary
  str xzr,[CTX,OPT_RESTART]
  b 2f
1:
  mov x1,x24
  opt_node x5,x1
  mov w0,SSAOP_THIS
  mov x4,0
  bl Lopt_receiver
  opt_mark x0,NODE_CHECKED
2:
  mov x24,0
  add BCP,BCP,2
  opt_skip_not BCP,w0,x1,Lopt_fail
  b Lopt_bytecode

// Test the accumulator for null or undefined and keep it on both paths. An
// optional chain rarely ends early. Leave when it does, until a guard has
// failed. A default value needs both paths.
Lopt_nullish:
  cbz x24,Lopt_fail
  opt_node x1,x24
  ldrb w2,[x1,NODE_OP]
  cmp w2,SSAOP_CONST
  b.NE 1f
  ldr x0,[x1,NODE_IMM]
  sub x0,x0,JS_TAG
  cmp x0,1
  cset w0,LS
  b 2f
1:
  bl Lopt_is_truth
  mov w0,0
  b.EQ 2f
  ldrb w2,[x1,NODE_OP]
  .irp op,OP_New,OP_NewObject,OP_CloneArray,OP_ClosureIn,OP_LocalClosure,OP_AddAny
    cmp w2,\op
    b.EQ 2f
  .endr
  cmp w2,SSAOP_SLOT
  b.EQ 3f
  bl Lopt_guess_number
  b.HS 3f
  mov w0,0
2:
  // Known: w0 = 1 if nullish.
  sub w1,w28,OP_JmpIfPresent
  cmp w0,w1
  b.EQ Lopt_jump
  b Lopt_next
3:
  cmp w28,OP_JmpIfNullish
  b.NE 4f
  ldr x0,[CTX,OPT_DEPTH]
  cbnz x0,4f
  bl Lopt_marked
  cbnz w0,4f
  bl Lopt_checkpoint
  mov x1,x24
  mov w0,OP_TDZ
  mov x4,TDZ_NULLISH
  bl Lopt_unary
  b Lopt_next
4:
  ldr x0,[CTX,OPT_ARMS]
  ldr x1,[CTX,OPT_BRANCH]
  orr x0,x0,x1
  cbnz x0,Lopt_fail
  ldrsw x10,[BCP,2]
  cmp x10,0
  b.LE Lopt_fail
  add x10,BCP,x10,lsl 1
  add x10,x10,6
  // Both paths have to stay inside the loop.
  ldr x0,[CTX,OPT_DEPTH]
  ldr x11,[CTX,OPT_CHILD]
  cbz x11,5f
  ldr x12,[x11,LOOP_LEVEL]
  cmp x12,x0
  b.NE 5f
  ldp x12,x13,[x11,LOOP_HEADER]
  cbz x12,5f
  ldr x12,[x11,LOOP_LATCH]
  cmp x10,x12
  b.HS Lopt_fail
5:
  cbnz x0,Lopt_split
  ldr x0,[CTX,OPT_LOOP]
  ldr x11,[CTX,JIT_OPT]
  ldr x12,[CTX,JIT_END]
  cmp x0,0
  csel x11,x11,x12,NE
  cmp x10,x11
  b.HS Lopt_fail
  b Lopt_split

Lopt_cond:
  cbz x24,Lopt_fail
  // A short-circuit filter needs its second edge even for an
  // inlined getter returning a constant.
  ldr x0,[CTX,OPT_FILTER_PC]
  cmp BCP,x0
  b.EQ 2f
  opt_node x0,x24
  ldrb w1,[x0,NODE_OP]
  cmp w1,SSAOP_CONST
  b.NE 1f
  ldr x0,[x0,NODE_IMM]
  cmp x0,JS_TAG
  b.HS 3f
  // Integer loop tests such as while (1) need no side exit.
  fmov d0,x0
  fcmp d0,0.0
  cset w0,EQ
  csinc w0,w0,wzr,VC
  b 4f
3:
  sub x0,x0,JS_TAG
  cmp x0,3
  b.HI 1f
  cset w0,NE
4:
  sub w1,w28,OP_JmpIfTrue
  cmp w0,w1
  b.EQ Lopt_jump
  b Lopt_next
1:
  ldrsw x10,[BCP,2]
  cmp x10,0
  b.LE Lopt_fail
  add x10,BCP,x10,lsl 1
  add x10,x10,6
  ldr x11,[CTX,OPT_DESC]
  ldr x11,[x11,FNDESC_CODE_END]
  cmp x10,x11
  b.HS Lopt_fail
  ldr x0,[CTX,OPT_BRANCH]
  cbnz x0,Lopt_fail
  ldr x0,[CTX,OPT_DEPTH]
  cbz x0,11f
  // The branch must join inside a callee of the loop body.
  ldr x1,[CTX,OPT_CHILD]
  cbz x1,Lopt_split
  ldr x1,[x1,LOOP_LEVEL]
  cmp x0,x1
  b.LS Lopt_fail
  b Lopt_split
11:
  ldr x11,[CTX,OPT_CHILD]
  cbz x11,5f
  ldr x12,[x11,LOOP_HEADER]
  cbz x12,5f
  ldr x12,[x11,LOOP_EXIT]
  cbz x12,Lopt_child_exit
5:
  ldr x0,[CTX,OPT_LOOP]
  cbz x0,Lopt_split
  ldr x11,[CTX,JIT_OPT]
  cmp x10,x11
  b.LO 6f
  add x11,x11,8
  cmp x10,x11
  b.NE Lopt_fail
  ldr x11,[CTX,JIT_CODE]
  sub x2,x10,x11
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_live_at
  cbnz w0,Lopt_fail
  sub x0,x10,x11
  bl Lopt_snapshot
  mov w0,SSAOP_COND
  mov x1,x24
  mov w4,w28
  bl Lopt_unary
  mov w0,1
  str w0,[x5,NODE_BASE]
  str xzr,[CTX,OPT_RESTART]
  mov x24,0
  b Lopt_next
6:
  // An arm that leaves anyway doesn't keep the values of the loop from its
  // registers, if the exit is here.
  ldr x0,[CTX,OPT_DIAMOND]
  ldr x1,[CTX,OPT_ARMS]
  orr x0,x0,x1
  cbnz x0,60f
  add x12,BCP,6
  bl Lopt_arm_leaves
  cbz w0,60f
  ldr x0,[CTX,JIT_NREGS]
  ldr x11,[CTX,JIT_CODE]
  sub x2,x10,x11
  bl Ljit_live_at
  cbnz w0,Lopt_split
  ldr x0,[CTX,JIT_NREGS]
  sub x2,x12,x11
  bl Ljit_live_at
  cbnz w0,Lopt_split
  sub x0,x12,x11
  bl Lopt_side
  bl Lopt_snapshot
  mov w0,SSAOP_COND
  mov x1,x24
  mov w4,OP_JmpIfTrue+OP_JmpIfFalse
  sub w4,w4,w28
  bl Lopt_unary
  mov w0,EXIT_LEAVING
  str w0,[x5,NODE_BASE]
  str xzr,[CTX,OPT_RESTART]
  mov x24,0
  mov BCP,x10
  b Lopt_bytecode
60:
  ldr x0,[CTX,OPT_MUTABLE]
  cbz x0,Lopt_split
  ldurh w0,[x10,-6]
  cmp w0,OP_Jmp
  b.NE Lopt_split
  ldur w0,[x10,-4]
  add x0,x10,x0,lsl 1
  add x1,x0,10
  cmp x1,x11
  b.NE Lopt_split
  str x0,[CTX,OPT_MEET]
  str x10,[CTX,OPT_SECOND]
  bl Lopt_save_arms
2:
  bl Lopt_checkpoint
  mov w0,SSAOP_COND
  mov x1,x24
  mov w4,w28
  bl Lopt_unary
  str x0,[CTX,OPT_PATCH]
  str xzr,[CTX,OPT_RESTART]
  mov x24,0
  b Lopt_next

// Find out if an arm always reaches an instruction that has no form here.
// In:  x12 = first instruction of the arm, x10 = its end
// Out: w0 = 1 if it does and the exits of this branch have not run out
// Clobbers: x1-x4, x7 and flags
Lopt_arm_leaves:
  str x30,[sp,-16]!
  ldr x1,[CTX,JIT_DESC]
  ldr x2,[CTX,JIT_POS]
  mov w3,1
  bl Ljit_marked_at
  cbnz w0,8f
  ldr x1,[CTX,JIT_OPLEN]
  mov x0,x12
1:
  cmp x0,x10
  b.HS 8f
  bl Lopt_supported
  cbz w4,7f
  .irp op,OP_Jmp,OP_JmpIfTrue,OP_JmpIfFalse,OP_JmpLoop,OP_JmpIfPresent,OP_JmpIfNullish,OP_JmpArrays,OP_JmpFused,OP_Return
    cmp w3,\op
    b.EQ 8f
  .endr
  ldrb w4,[x1,x3]
  add x0,x0,x4
  add x0,x0,2
  b 1b
7:
  mov w0,1
  b 9f
8:
  mov w0,0
9:
  ldr x30,[sp],16
  ret

Lopt_save_arms:
  str x30,[sp,-16]!
  bl Lopt_map_size
  lsl x0,x11,2
  bl Ljit_alloc
  str x0,[CTX,OPT_ARMS]
1:
  sub x11,x11,1
  ldr w1,[STA,x11,lsl 2]
  str w1,[x0,x11,lsl 2]
  cbnz x11,1b
  ldr x30,[sp],16
  ret
Lopt_switch_arm:
  ldr x0,[CTX,OPT_FILTER_PC]
  cbz x0,8f
  ldr x0,[CTX,OPT_MUTABLE]
  cbnz x0,8f
  // A skipped write cannot supply a later forwarded field or binding.
  // Array push and pop keep no forwarded element values.
  ldr x1,[CTX,OPT_COUNT]
7:
  opt_node x2,x1
  ldrb w0,[x2,NODE_OP]
  cmp w0,SSAOP_FILTER
  b.EQ 8f
  cmp w0,OP_SetNamedOwn
  b.EQ Lopt_fail
  cmp w0,OP_SetNamedPoly
  b.EQ Lopt_fail
  cmp w0,OP_SetKeyed
  b.EQ Lopt_fail
  cmp w0,OP_StaGlobal
  b.EQ Lopt_fail
  cmp w0,OP_StaContext
  b.EQ Lopt_fail
  cmp w0,OP_Call
  b.EQ Lopt_fail
  cmp w0,OP_New
  b.EQ Lopt_fail
  cmp w0,SSAOP_INIT
  b.EQ Lopt_fail
  subs x1,x1,1
  b.NE 7b
  b Lopt_fail
8:
  ldr x12,[CTX,OPT_MEET]
  ldr x13,[CTX,JIT_CODE]
  sub x12,x12,x13
  ldr x13,[CTX,OPT_NREGS]
  mov x0,x13
  mov x2,x12
  bl Ljit_live_at
  cbnz w0,Lopt_fail
1:
  cbz x13,2f
  sub x13,x13,1
  ldr w0,[STA,x13,lsl 2]
  ldr w1,[x10,x13,lsl 2]
  cmp w0,w1
  b.EQ 1b
  mov x0,x13
  mov x2,x12
  bl Ljit_live_at
  cbnz w0,Lopt_fail
  b 1b
2:
  mov x24,0
  str xzr,[CTX,OPT_RESTART]
  ldr x0,[CTX,OPT_SECOND]
  cbz x0,3f
  str STA,[CTX,OPT_ARMS]
  mov STA,x10
  str xzr,[CTX,OPT_SECOND]
  // Compare the second arm against the first at the same boundary.
  mov w0,SSAOP_SKIP
  ldr x4,[CTX,OPT_PATCH]
  bl Lopt_input
  b Lopt_next
3:
  str xzr,[CTX,OPT_ARMS]
  str xzr,[CTX,OPT_FILTER_PC]
  mov w0,SSAOP_MEETUP
  mov x4,0
  bl Lopt_input
  b Lopt_bytecode

Lopt_jump:
  ldrsw x0,[BCP,2]
  cmp x0,0
  b.LT Lopt_fail
  add BCP,BCP,x0,lsl 1
  add BCP,BCP,6
  b Lopt_bytecode

#define JOIN_DEPTH 4  // nested joins to search for a constant
// The result of an inlined body in x24. When a path to it carries a constant
// like undefined, a numeric use needs a guard at the continuation.
Lopt_returned:
  ldrh w28,[BCP]
  cmp w28,OP_Call
  b.NE Lopt_next
  // The builder folds a constant that every path returns.
  opt_node x0,x24
  ldrb w0,[x0,NODE_OP]
  cmp w0,SSAOP_CONST
  b.EQ Lopt_next
  // Nothing uses the result if the next instruction replaces it.
  ldr x0,[CTX,JIT_OPLEN]
  ldrb w0,[x0,x28]
  add x0,BCP,x0
  ldrh w0,[x0,2]
  sub w1,w0,OP_LdaUndefined
  cmp w1,OP_Ldar-OP_LdaUndefined
  ccmp w0,OP_LdaGlobal,4,HI
  b.EQ Lopt_next
  mov w0,w24
  mov w4,JOIN_DEPTH
  bl Lopt_joins_tag
  cbz w0,Lopt_next
  b Lopt_guarded_result

// In:  w0 = node, w4 = levels of joins to follow
// Out: w0 = 1 if it can be a constant that is no number
// Clobbers: x1-x3, x5, x6 and flags
Lopt_joins_tag:
  stp x30,x7,[sp,-32]!
  str x8,[sp,16]
  opt_node x1,x0
  ldrb w2,[x1,NODE_OP]
  ldr x3,[x1,NODE_IMM]
  cmp w2,SSAOP_CONST
  b.NE 1f
  cmp x3,JS_TAG
  cset w0,HS
  b 9f
1:
  mov w7,w0
  mov w0,0
  cmp w2,SSAOP_SELECT
  b.NE 9f
  cbz w4,9f
  ldr x8,[CTX,OPT_COUNT]
2:
  cmp x8,x7
  b.LS 9f
  opt_node x1,x8
  sub x8,x8,1
  ldrb w2,[x1,NODE_OP]
  ldp w3,w0,[x1,NODE_A]
  cmp w2,SSAOP_EDGE
  ccmp w3,w7,0,EQ
  mov w3,w0
  mov w0,0
  b.NE 2b
  cbz w3,2b
  mov w0,w3
  sub w4,w4,1
  bl Lopt_joins_tag
  add w4,w4,1
  cbz w0,2b
9:
  ldr x8,[sp,16]
  ldp x30,x7,[sp],32
  ret

Lopt_return:
  cbz x24,Lopt_fail
  ldr x9,[CTX,OPT_BRANCH]
  cbz x9,Lopt_return_depth
  // When the caller branches immediately on a short-circuit predicate,
  // keep the constant edge and the fork index on the final comparison.
  // With a value at each join the branch may need the boolean itself.
  ldr x1,[CTX,OPT_SHORT]
  cbz x1,4f
  ldr x2,[CTX,OPT_STRAIGHT]
  tbnz x2,0,4f
  ldr x2,[CTX,OPT_DEPTH]
  cmp x2,1
  b.NE 4f
  ldr x2,[CTX,OPT_RECORD]
  cbnz x2,4f
  ldr x2,[CTX,OPT_FILTER_PC]
  cbnz x2,4f
  ldr x2,[sp,8]
  opt_call_size 0,x2,3
  ldrh w2,[x2,x0]
  sub w2,w2,OP_JmpIfTrue
  cmp w2,1
  b.HI 4f
  ldr x2,[CTX,OPT_COUNT]
  cmp x24,x2
  b.NE 4f
  opt_node x2,x24
  ldrb w0,[x2,NODE_OP]
  cmp w0,SSAOP_BOOL
  b.NE 4f
  ldr x0,[CTX,OPT_RESULT]
  and w1,w1,1
  orr w1,w1,w0,lsl 1
  str w1,[x2,NODE_BASE]
  str xzr,[CTX,OPT_BRANCH]
  str xzr,[CTX,OPT_SHORT]
  b Lopt_return_depth
4:
  mov w0,SSAOP_EDGE
  ldr x1,[CTX,OPT_RESULT]
  mov x2,x24
  cmp x9,1
  cset x4,NE
  bl Lopt_binary
  cbz x4,2f
  mov x0,1
  str x0,[CTX,OPT_BRANCH]
  ldr x0,[CTX,OPT_RECORD]
  cbz x0,11f
  ldr x0,[CTX,OPT_BEGIN]
  str x0,[CTX,OPT_RESTART]
  b 1f
11:
  // This arm can resume before the condition, but not inside the other arm.
  ldr x0,[CTX,OPT_RESTART]
  cbz x0,1f
  add x0,CTX,x0
  ldur x0,[x0,-8]
  ldr x1,[CTX,OPT_RESULT]
  cmp x0,x1
  b.LO 1f
  str xzr,[CTX,OPT_RESTART]
1:
  mov BCP,x9
  ldr STA,[CTX,OPT_SPLIT]
  mov x24,0
  mov w0,SSAOP_ELSE
  ldr x4,[CTX,OPT_RESULT]
  bl Lopt_input
  ldr x4,[CTX,OPT_SHORT]
  cbz x4,12f
  str xzr,[CTX,OPT_SHORT]
  mov w0,SSAOP_CONST
  bl Lopt_input
  mov w1,NODE_PRE
  strb w1,[x5,NODE_FLAGS]
  mov x24,x0
12:
  // An inlined function takes its position from BCP at the next checkpoint.
  ldr x0,[CTX,OPT_RESTART]
  ldr x1,[CTX,OPT_DEPTH]
  orr x0,x0,x1
  cbnz x0,Lopt_bytecode
  ldr x0,[CTX,JIT_CODE]
  sub x0,BCP,x0
  stp x0,x0,[CTX,JIT_POS]
  bl Lopt_checkpoint
  str xzr,[CTX,OPT_SNAPSHOT]
  b Lopt_bytecode
2:
  str xzr,[CTX,OPT_BRANCH]
  ldr x4,[CTX,OPT_RESULT]
  sub x1,x0,x4
  cmp x1,6
  b.EQ 61f
  cmp x1,4
  b.NE 8f
  mov x8,0
  mov x12,x4
  opt_node x5,x4
  add x11,x5,64
  add x9,x11,64
  bl Lopt_fselect
  cbz x8,8f
  mov x24,x8
  b Lopt_return_depth
61:
  // Two arms that return adjacent fields of the same guarded instance
  // can share a pair load. A select with inputs carries the comparison,
  // raw receiver, condition and byte offset of the lower field.
  opt_node x5,x4
  ldrb w1,[x5,NODE_SIZE+NODE_OP]
  sub w1,w1,OP_TestLt
  cmp w1,OP_TestSne-OP_TestLt
  b.HI 8f
  ldrb w2,[x5,2*NODE_SIZE+NODE_OP]
  ldrb w3,[x5,5*NODE_SIZE+NODE_OP]
  cmp w2,OP_GetNamedOwn
  ccmp w3,w2,0,EQ
  b.NE 8f
  ldr w2,[x5,3*NODE_SIZE+NODE_B]
  sub w2,w2,w4
  cmp w2,2
  sub w2,w24,w4
  ccmp w2,5,0,EQ
  b.NE 8f
  ldr w2,[x5,2*NODE_SIZE+NODE_A]
  ldr w3,[x5,5*NODE_SIZE+NODE_A]
  cmp w2,w3
  b.NE 8f
  ldr w6,[x5,2*NODE_SIZE+NODE_SNAP]
  ldr w7,[x5,5*NODE_SIZE+NODE_SNAP]
  cmp w6,w7
  b.NE 8f
  cbz w6,8f
  ldr w7,[x5,2*NODE_SIZE+NODE_IMM]
  ldr w8,[x5,5*NODE_SIZE+NODE_IMM]
  subs w9,w8,w7
  cneg w9,w9,LT
  cmp w9,8
  b.NE 8f
  cmp w7,w8
  csel w7,w7,w8,LO
  cset w8,HI
  cmp w7,504
  b.HI 8f
  ldr w9,[x5,NODE_SIZE+NODE_IMM]
  sub w9,w9,OP_JmpIfTrue
  eor w8,w8,w9
  strb w1,[x5,NODE_IMM]
  strb w8,[x5,NODE_IMM+1]
  strh w7,[x5,NODE_IMM+2]
  ldp w0,w1,[x5,NODE_SIZE+NODE_A]
  stp w0,w1,[x5,NODE_A]
  str w2,[x5,NODE_C]
  str w6,[x5,NODE_SNAP]
  mov x24,x4
  str x4,[CTX,OPT_COUNT]
  add x5,x5,NODE_SIZE
  mov x0,6
7:
  stp xzr,xzr,[x5],16
  stp xzr,xzr,[x5],16
  subs x0,x0,1
  b.NE 7b
  b Lopt_return_depth
8:
  mov w0,SSAOP_JOIN
  bl Lopt_input
  ldr x24,[CTX,OPT_RESULT]
Lopt_return_depth:
  ldr x0,[CTX,OPT_DEPTH]
  cbz x0,1f
  add x8,CTX,0x3000
  add x8,x8,OPT_RETURNS-0x3000-4
  ldr w9,[x8,x0,lsl 2]
  cbz w9,31f
  str wzr,[x8,x0,lsl 2]
  mov w0,SSAOP_EDGE
  mov w1,w9
  mov x2,x24
  mov x4,0
  bl Lopt_binary
// w9 = result of the earlier returns.
Lopt_return_join:
  mov w0,SSAOP_JOIN
  mov x24,x9
  neg x4,x9
  bl Lopt_input
  str xzr,[CTX,OPT_RESTART]
  ldr x0,[CTX,OPT_DEPTH]
31:
  sub x0,x0,1
  str x0,[CTX,OPT_DEPTH]
  // An inlined constructor returns its object.
  ldr x1,[CTX,OPT_NREGS]
  ldr w5,[STA,x1,lsl 2]
  add x1,x1,1
  ldr w2,[STA,x1,lsl 2]
  mov x3,STA
  ldp STA,BCP,[sp],16
  ldrh w0,[BCP]
  cmp w0,OP_SuperNew
  mov w1,OP_SuperForward
  ccmp w0,w1,4,NE
  csel w24,w2,w24,EQ
  cmp w0,OP_SetNamed
  csel w24,w5,w24,EQ
  cmp w0,OP_New
  b.NE 33f
  bl Lopt_finish_new
  add BCP,BCP,IC_NEW+2
  b 32f
33:
  ldr x0,[CTX,OPT_DEPTH]
  bl Lopt_finish_factory
32:
  ldp x0,x1,[sp],16
  mov x2,sp
  str x2,[CTX,OPT_FRAME]
  str x0,[CTX,OPT_DESC]
  str x1,[CTX,OPT_NREGS]
  ldrh w0,[BCP]
  cmp w0,OP_SuperNew
  mov w1,OP_SuperForward
  ccmp w0,w1,4,NE
  b.EQ Lopt_super_bound
  ldr x4,[CTX,OPT_RECORD]
  cbz x4,Lopt_returned
  ldr x0,[CTX,OPT_DEPTH]
  cbz x0,Lopt_edge
  b Lopt_next
1:
  ldr x0,[CTX,OPT_CHILD]
  cbnz x0,Lopt_fail
  mov w0,OP_Return
  mov x1,x24
  mov x4,0
  bl Lopt_unary
  b Lopt_passes

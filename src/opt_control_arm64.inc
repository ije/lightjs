// Arithmetic yields a number. Guess from the current value of a variable.
// In:  x1 = node
// Out: flags LO = a number
// Clobbers: x2, x3
Lopt_guess_number:
  ldrb w2,[x1,NODE_OP]
  sub w3,w2,OP_Add
  cmp w3,OP_Shr-OP_Add+1
  b.LO 1f
  sub w3,w2,OP_Inc
  cmp w3,OP_Neg-OP_Inc+1
  b.LO 1f
  cmp w2,SSAOP_SLOT
  b.NE 2f
  ldr x2,[x1,NODE_IMM]
  ldr x3,[CTX,JIT_NREGS]
  cmp x2,x3
  b.HS 1f
  ldr x3,[CTX,JIT_SP]
  ldr x3,[x3,8]
  mvn x2,x2
  ldr x3,[x3,x2,lsl 3]
  cmp x3,JS_TAG
1:
  ret
2:
  cmp xzr,xzr
  ret

// A conditional exit is taken before any instruction on the other path.
Lopt_test:
  cbz x24,Lopt_fail
  // Unsigned loads and logical shifts can never be less than zero.
  cmp w28,OP_TestGe
  ccmp w28,OP_TestLt,4,NE
  b.NE 10f
  opt_node x1,x24
  ldrb w0,[x1,NODE_OP]
  cmp w0,SSAOP_CONST
  b.NE 8f
  ldr x0,[x1,NODE_IMM]
  cbnz x0,8f
  bl Lopt_operand
  opt_node x1,x0
  ldrb w0,[x1,NODE_OP]
  cmp w0,OP_Shr
  b.EQ 11f
  cmp w0,OP_GetKeyed
  b.NE 8f
  ldr w0,[x1,NODE_IMM]
  mov w1,0xac
  lsr w1,w1,w0
  tbz w1,0,8f
11:
  cmp w28,OP_TestGe
  add x4,JS_TAG,2
  cinc x4,x4,EQ
Lopt_known_test:
  bl Lopt_new_constant
  mov x24,x0
  ldrh w0,[BCP,4]
  sub w1,w0,OP_JmpIfTrue
  cmp w1,1
  b.HI Lopt_next
  mov w28,w0
  add BCP,BCP,4
  b Lopt_cond
10:
  cmp w28,OP_BitAndAny
  b.EQ 8f
  cmp w28,OP_TestEq
  b.LO 8f
  // Static type names and short string literals use raw WTF-8.
  opt_node x1,x24
  ldrb w0,[x1,NODE_OP]
  cmp w0,SSAOP_CONST
  b.NE 7f
  ldr x1,[x1,NODE_IMM]
  mov x3,StrTag
  eor x1,x1,x3
  tst x1,0xffff800000000000
  b.NE 7f
  bl Lopt_operand
  opt_node x0,x0
  ldrb w2,[x0,NODE_OP]
  cmp w2,SSAOP_CONST
  b.NE 7f
  ldr x0,[x0,NODE_IMM]
  eor x0,x0,x3
  tst x0,0xffff800000000000
  b.NE 7f
  system(strcmp)
  cmp w0,0
  cset w1,EQ
  cmp w28,OP_TestEqAny
  cinc w0,w28,LO
  eor w0,w0,w1
  and w0,w0,1
  add x4,JS_TAG,2
  add x4,x4,x0
  b Lopt_known_test
7:
  // The token of a finally block is often known on this path.
  sub w0,w28,OP_TestEq
  cmp w0,OP_TestSne-OP_TestEq
  b.HI 70f
  bl Lopt_operand
  opt_node x0,x0
  opt_node x1,x24
  ldrb w2,[x0,NODE_OP]
  ldrb w3,[x1,NODE_OP]
  cmp w2,SSAOP_CONST
  ccmp w3,w2,0,EQ
  b.NE 70f
  ldr d0,[x0,NODE_IMM]
  ldr d1,[x1,NODE_IMM]
  fcmp d0,d1
  b.VS 70f
  cset w0,EQ
  // Even opcodes test for one result, odd ones for the other.
  sub w1,w28,OP_TestEq
  and w1,w1,1
  eor w0,w0,w1
  add x4,JS_TAG,2
  add x4,x4,x0
  b Lopt_known_test
70:
  // A guarded numeric input cannot match an undefined, null or
  // boolean literal. Skip default argument branches on this path.
  cmp w28,OP_TestSeqAny
  b.LO 8f
  opt_node x0,x24
  ldrb w1,[x0,NODE_OP]
  cmp w1,SSAOP_CONST
  b.NE 8f
  ldr x0,[x0,NODE_IMM]
  sub x0,x0,JS_TAG
  cmp x0,3
  b.HI 8f
  bl Lopt_operand
  opt_node x1,x0
  ldrb w2,[x1,NODE_OP]
  ldrb w3,[x1,NODE_FLAGS]
  cmp w2,SSAOP_CONST
  b.NE 73f
  // A missing argument is undefined. Constants of these kinds are equal if
  // their bits are.
  ldr x2,[x1,NODE_IMM]
  opt_node x3,x24
  ldr x3,[x3,NODE_IMM]
  cmp x2,x3
  cset w0,EQ
  and w1,w28,1
  eor w0,w0,w1
  add x4,JS_TAG,2
  add x4,x4,x0
  b Lopt_known_test
73:
  cmp w2,SSAOP_SLOT
  b.NE 72f
  tbnz w3,1,8f
72:
  bl Lopt_guess_number
  b.HS 8f
  ldrb w2,[x1,NODE_OP]
  cmp w2,SSAOP_SLOT
  b.NE 71f
  opt_mark x0,NODE_NUM
71:
  cmp w28,OP_TestSneAny
  add x4,JS_TAG,2
  cinc x4,x4,EQ
  b Lopt_known_test
8:
  ldrh w9,[BCP,4]
  sub w9,w9,OP_JmpIfTrue
  cmp w28,OP_BitAndAny
  b.EQ 81f
  cmp w28,OP_TestSeqAny
  b.LO 81f
  opt_node x0,x24
  ldrb w1,[x0,NODE_OP]
  cmp w1,SSAOP_CONST
  b.NE 82f
  ldr x0,[x0,NODE_IMM]
  sub x0,x0,JS_TAG
  cmp x0,3
  b.HI 82f
  cmp w9,1
  b.LS 9f
  and w4,w28,1
  orr w4,w4,2
  orr w4,w4,w0,lsl 2
  bl Lopt_operand
  mov x1,x0
  mov w0,SSAOP_EQUAL
  bl Lopt_unary
  b Lopt_result
82:
  bl Lopt_checkpoint
  bl Lopt_operand
  mov x1,x0
  mov x2,x24
  and w4,w28,1
  mov w0,SSAOP_EQUAL
  bl Lopt_binary
  b Lopt_result
81:
  cmp w9,1
  b.LS 9f
  cmp w28,OP_BitAndAny
  b.NE 83f
  // Keep the comparison boolean for other users of the same value.
  bl Lopt_operand
  opt_node x1,x0
  opt_node x2,x24
  ldrb w0,[x1,NODE_OP]
  cmp w0,SSAOP_BOOL
  b.EQ 84f
  mov x0,x1
  mov x1,x2
  mov x2,x0
84:
  ldrb w0,[x1,NODE_OP]
  ldrb w3,[x2,NODE_OP]
  cmp w0,SSAOP_BOOL
  mov w0,SSAOP_CONST
  ccmp w3,w0,0,EQ
  b.NE Lopt_loose
  ldr x4,[x1,NODE_IMM]
  cmp x4,OP_TestSne-OP_TestLt
  b.HI Lopt_loose
  ldr x2,[x2,NODE_IMM]
  mov x3,0x3ff0000000000000
  cmp x2,x3
  b.NE Lopt_loose
  ldp w1,w2,[x1,NODE_A]
  mov w0,SSAOP_INT_BOOL
  bl Lopt_binary
  b Lopt_result
83:
  cmp w28,OP_TestEqAny
  b.HS 85f
  bl Lopt_operand
  mov x1,x0
  mov x2,x24
  ssa_mark_pair x26,x1,x2,NODE_NUM
  mov w0,SSAOP_BOOL
  sub w4,w28,OP_TestLt
  bl Lopt_binary
  b Lopt_result
85:
  bl Lopt_checkpoint
  bl Lopt_operand
  mov x1,x0
  and w4,w28,1
  opt_node x2,x24
  ldrb w0,[x2,NODE_OP]
  cmp w0,SSAOP_CONST
  b.NE 86f
  ldr x0,[x2,NODE_IMM]
  sub x0,x0,JS_TAG
  cmp x0,1
  b.HI 86f
  orr w4,w4,EQUAL_NULLISH
  mov w0,SSAOP_EQUAL
  bl Lopt_unary
  b Lopt_result
86:
  mov x2,x24
  orr w4,w4,EQUAL_LOOSE
  mov w0,SSAOP_EQUAL
  bl Lopt_binary
  b Lopt_result
9:
  ldrsw x10,[BCP,6]
  tbnz x10,63,Lopt_fail
  add x10,BCP,x10,lsl 1
  add x10,x10,10
  ldr x11,[CTX,OPT_DESC]
  ldr x11,[x11,FNDESC_CODE_END]
  cmp x10,x11
  b.HS Lopt_fail
  ldr x11,[CTX,OPT_CHILD]
  cbz x11,62f
  ldr x12,[x11,LOOP_LEVEL]
  ldr x13,[CTX,OPT_DEPTH]
  cmp x12,x13
  b.NE 62f
  ldr x12,[x11,LOOP_HEADER]
  cbz x12,62f
  ldr x12,[x11,LOOP_EXIT]
  cbz x12,63f
  ldr x12,[x11,LOOP_LATCH]
  cmp x10,x12
  b.LO 62f
  b Lopt_fail
63:
Lopt_child_exit:
  ldr x12,[x11,LOOP_LATCH]
  // A branch to a break leaves the loop itself.
  ldr x0,[CTX,OPT_DIAMOND]
  cbnz x0,631f
  ldrh w0,[x10]
  cmp w0,OP_Jmp
  b.NE 631f
  ldrsw x0,[x10,2]
  add x0,x10,x0,lsl 1
  sub x0,x0,JMPLOOP_SIZE+2-6
  cmp x0,x12
  b.NE 631f
  add x10,x0,JMPLOOP_SIZE+2
631:
  // The loop can return from either arm before reaching its latch.
  cmp x10,x12
  b.HS 8f
  ldr x0,[CTX,OPT_LOOP]
  cbnz x0,Lopt_fail
  ldr x0,[CTX,OPT_DEPTH]
  cbnz x0,Lopt_fail
  sub w0,w28,OP_JmpIfTrue
  cmp w0,1
  b.LS Lopt_split
  b 62f
8:
  add x12,x12,JMPLOOP_SIZE+2
  cmp x12,x10
  b.NE Lopt_fail
  str STA,[x11,LOOP_EXIT]
  ldr x12,[CTX,OPT_NREGS]
  add x12,x12,3
  lsl x0,x12,2
  bl Ljit_alloc
1:
  sub x12,x12,1
  ldr w1,[STA,x12,lsl 2]
  str w1,[x0,x12,lsl 2]
  cbnz x12,1b
  mov STA,x0
  sub w1,w28,OP_JmpIfTrue
  cmp w1,1
  b.LS Lopt_split_cond
  b Lopt_predicate
62:
  // Comparing two references keeps both edges.
  sub w0,w28,OP_TestEqAny
  cmp w0,1
  b.HI 621f
  opt_node x0,x24
  ldrb w1,[x0,NODE_OP]
  cmp w1,SSAOP_CONST
  cset w12,EQ
  b.NE 622f
  ldr x0,[x0,NODE_IMM]
  sub x0,x0,JS_TAG
  cmp x0,1
  b.LS 621f
622:
  ldr x0,[CTX,OPT_LOOP]
  ldr x1,[CTX,OPT_BRANCH]
  orr x0,x0,x1
  cbnz x0,621f
  ldr x0,[CTX,OPT_DEPTH]
  cbz x0,623f
  ldr x0,[CTX,OPT_MUTABLE]
  cbz x0,Lopt_mutate
623:
  // The branch is fused with the boolean of a comparison with a literal.
  cbnz w12,85b
  b Lopt_split
621:
  ldrh w11,[x10]
  cmp w11,OP_Return
  b.NE 6f
  // Inside an arm of this function, the other arm still follows this return.
  ldr x12,[CTX,OPT_DIAMOND]
  ldr x11,[CTX,OPT_DEPTH]
  cbnz x11,51f
  ldr x11,[CTX,OPT_LOOP]
  cbnz x11,0f
  cbnz x12,Lopt_split
  b 5f
51:
  cbz x12,5f
  ldr x12,[x12,DIAMOND_DEPTH]
  cmp x12,x11
  b.EQ Lopt_split
5:
  bl Lopt_checkpoint
  str xzr,[CTX,OPT_SNAPSHOT]
  ldrh w11,[BCP,4]
  cmp w11,OP_JmpIfTrue
  add x11,JS_TAG,2
  cinc x11,x11,EQ
  str x11,[CTX,OPT_SHORT]
  b 7f
6:
  ldr x11,[CTX,OPT_DEPTH]
  cbz x11,61f
  ldr x11,[CTX,OPT_MUTABLE]
  cbz x11,7f
  // An outer caller's branch does not split this callee's returns.
  ldr x11,[CTX,OPT_DIAMOND]
  cbz x11,611f
  ldr x12,[x11,DIAMOND_DEPTH]
  ldr x11,[CTX,OPT_DEPTH]
  cmp x12,x11
  b.EQ Lopt_split
611:
  ldr x12,[CTX,OPT_DESC]
  ldr x12,[x12,FNDESC_CODE_END]
  opt_return_arms x10,x11,w11,x12,Lopt_split
  b 7f
61:
  ldr x11,[CTX,OPT_LOOP]
  cbnz x11,0f
  ldr x11,[CTX,OPT_BRANCH]
  cbnz x11,Lopt_fail
  ldr x12,[CTX,JIT_END]
  ldr x11,[CTX,OPT_DIAMOND]
  cbnz x11,Lopt_split
  opt_return_arms x10,x11,w11,x12,Lopt_split
  bl Lopt_checkpoint
  str xzr,[CTX,OPT_SNAPSHOT]
7:
  ldr x11,[CTX,OPT_RESTART]
  cbz x11,Lopt_fail
  ldr x11,[CTX,OPT_BRANCH]
  cbz x11,71f
  // A region with effects can nest conditions.
  ldr x11,[CTX,OPT_MUTABLE]
  cbz x11,Lopt_mutate
  b Lopt_fail
71:
  str x10,[CTX,OPT_BRANCH]
  bl Lopt_map_size
  lsl x0,x11,2
  bl Ljit_alloc
  str x0,[CTX,OPT_SPLIT]
8:
  sub x11,x11,1
  ldr w1,[STA,x11,lsl 2]
  str w1,[x0,x11,lsl 2]
  cbnz x11,8b
  mov w0,SSAOP_SELECT
  mov x4,0
  bl Lopt_input
  str x0,[CTX,OPT_RESULT]
  b Lopt_predicate
0:
  ldr x11,[CTX,JIT_OPT]
  ldr x12,[CTX,OPT_LOOP]
  cbz x12,Lopt_fail
  cmp w28,OP_TestEqAny
  mov w0,OP_TestNeAny
  ccmp w28,w0,4,NE
  b.NE 99f
  opt_node x0,x24
  ldrb w1,[x0,NODE_OP]
  cmp w1,SSAOP_CONST
  b.NE 98f
  ldr x0,[x0,NODE_IMM]
  sub x0,x0,JS_TAG
  cmp x0,1
  b.HI 85b
  b 99f
98:
  ldr x0,[CTX,OPT_DIAMOND]
  cbnz x0,99f
  // Two references need both edges, so leave through their boolean.
  cmp x10,x11
  b.HS 85b
  b 71f
99:
  cmp x10,x11
  b.HS Lopt_child_snapshot
  // If one edge copies a local and breaks, fold the copy into the
  // exit map. Both edges can then use the normal loop continuation.
  ldr x0,[CTX,OPT_DIAMOND]
  cbnz x0,71f
  add x12,BCP,10
70:
  mov x13,0
  ldrh w0,[x12]
  cmp w0,OP_Jmp
  b.EQ 72f
  cmp w0,OP_Mov
  b.EQ 73f
  cmp w0,OP_Ldar
  b.NE 74f
  ldrh w0,[x12,4]
  cmp w0,OP_Star
  b.NE 74f
73:
  ldrsh x0,[x12,2]
  mvn x0,x0
  ldr x2,[CTX,JIT_NREGS]
  cmp x0,x2
  b.HS 74f
  ldr w14,[STA,x0,lsl 2]
  cbz w14,74f
  ldrh w0,[x12]
  cmp w0,OP_Mov
  add x0,x12,6
  add x1,x12,8
  csel x0,x0,x1,EQ
  ldursh x1,[x0,-2]
  mvn x1,x1
  cmp x1,x2
  b.HS 74f
  add x13,STA,x1,lsl 2
  ldrh w1,[x0]
  cmp w1,OP_Jmp
  b.NE 74f
  b 75f
72:
  mov x0,x12
75:
  ldrsw x1,[x0,2]
  add x0,x0,x1,lsl 1
  add x0,x0,6
  cmp x0,x11
  b.HS 76f
74:
  cmp x12,x10
  b.EQ 79f
  mov x12,x10
  b 70b
79:
  // A longer break path can resume at its first instruction.
  // Keep the conditions leading to an inner loop in the trace.
  cmp w28,OP_TestSne
  b.HI 71f
  ldr x0,[CTX,OPT_ARMS]
  cbnz x0,71f
  add x12,BCP,10
  bl Lopt_arm_leaves
  cmp w0,0
  csel x1,BCP,xzr,NE
  str x1,[CTX,OPT_LEAVING]
  cbnz w0,81f
  ldr x1,[CTX,JIT_OPLEN]
  mov x0,x12
80:
  cmp x0,x10
  b.HS 71f
  ldrh w2,[x0],2
  cmp w2,OP_JmpLoop
  b.EQ Lopt_split
  cmp w2,OP_Jmp
  b.NE 82f
  ldrsw x3,[x0]
  add x3,x0,x3,lsl 1
  add x3,x3,4
  cmp x3,x11
  b.HS 81f
82:
  ldrb w2,[x1,x2]
  add x0,x0,x2
  b 80b
81:
  ldr x0,[CTX,JIT_NREGS]
  ldr x2,[CTX,JIT_CODE]
  sub x2,x10,x2
  bl Ljit_live_at
  cbnz w0,Lopt_fail
  ldr x1,[CTX,JIT_CODE]
  sub x0,x12,x1
  bl Lopt_side
  mov x13,0
  mov x0,x12
76:
  ldr x11,[CTX,JIT_CODE]
  sub x15,x0,x11
  mov x2,x15
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_live_at
  cbnz w0,Lopt_fail
  cbz x13,77f
  ldr w16,[x13]
  str w14,[x13]
77:
  mov x0,x15
  bl Lopt_snapshot
  cbz x13,78f
  str w16,[x13]
78:
  cmp x12,x10
  b.EQ Lopt_predicate
  cmp w28,OP_TestEqAny
  b.HS Lopt_fail
  bl Lopt_operand
  mov x1,x0
  ldrh w4,[BCP,4]
  mov w3,OP_JmpIfTrue+OP_JmpIfFalse
  sub w4,w3,w4
  ldr x0,[CTX,OPT_LEAVING]
  cmp x0,BCP
  mov x0,EXIT_LEAVING
  orr x0,x4,x0,lsl 32
  csel x4,x0,x4,EQ
  sub BCP,x10,10
  b Lopt_numeric_branch
71:
  cmp w28,OP_BitAndAny
  b.EQ Lopt_fail
  // if (a != b && predicate()) effect(). Both false edges go to
  // the same continuation, where the accumulator must be dead.
  cmp w28,OP_TestNeAny
  b.NE Lopt_split
  ldrh w0,[BCP,4]
  cmp w0,OP_JmpIfFalse
  b.NE Lopt_split
  ldrh w0,[x10]
  cmp w0,OP_JmpIfFalse
  b.NE Lopt_split
  ldr x0,[CTX,OPT_DIAMOND]
  cbnz x0,Lopt_fail
  ldr x0,[CTX,OPT_ARMS]
  cbnz x0,Lopt_fail
  ldrsw x0,[x10,2]
  cmp x0,0
  b.LE Lopt_fail
  add x0,x10,x0,lsl 1
  add x0,x0,6
  cmp x0,x11
  b.HS Lopt_fail
  str x10,[CTX,OPT_FILTER_PC]
  str x0,[CTX,OPT_MEET]
  bl Lopt_save_arms
  bl Lopt_checkpoint
  bl Lopt_operand
  mov x1,x0
  mov x2,x24
  mov w0,SSAOP_FILTER
  mov x4,0
  bl Lopt_binary
  str xzr,[CTX,OPT_RESTART]
  mov x24,0
  add BCP,BCP,10
  b Lopt_bytecode
Lopt_child_snapshot:
  ldr x11,[CTX,JIT_CODE]
  sub x0,x10,x11
  mov x2,x0
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_live_at
  cbnz w0,Lopt_fail
  sub x0,x10,x11
  bl Lopt_snapshot
Lopt_predicate:
  bl Lopt_operand
  mov x1,x0
  cmp w28,OP_BitAndAny
  b.NE 6f
  // Both comparisons have already run, including any effects between them.
  opt_node x2,x1
  opt_node x3,x24
  ldrb w2,[x2,NODE_OP]
  ldrb w3,[x3,NODE_OP]
  cmp w2,SSAOP_BOOL
  mov w0,SSAOP_BOOL
  ccmp w3,w0,0,EQ
  b.NE Lopt_fail
  mov w0,w28
  mov x2,x24
  ldrh w4,[BCP,4]
  bl Lopt_binary
  b 2f
6:
  cmp w28,OP_TestEqAny
  b.LO 1f
  opt_node x2,x24
  ldrb w0,[x2,NODE_OP]
  cmp w0,SSAOP_CONST
  b.NE 4f
  ldr x0,[x2,NODE_IMM]
  sub x0,x0,JS_TAG
  ldrh w4,[BCP,4]
  sub w4,w4,OP_JmpIfTrue
  eor w4,w4,w28
  and w4,w4,1
  cmp w28,OP_TestSeqAny
  b.LO 61f
  // Strict equality compares the tag, including false and true.
  cmp x0,3
  b.HI Lopt_fail
  orr w4,w4,2
  orr w4,w4,w0,lsl 2
  b 62f
61:
  cmp x0,1
  b.HI Lopt_fail
62:
  mov w0,SSAOP_NIL
  bl Lopt_unary
  b 2f
4:
  cmp w28,OP_TestSeqAny
  b.HS Lopt_fail
  // For two objects both == and != reduce to identity.
  ldr x0,[CTX,OPT_DIAMOND]
  cbz x0,Lopt_fail
  bl Lopt_checkpoint
  bl Lopt_operand
  mov x1,x0
  mov x2,x24
  ldrh w4,[BCP,4]
  sub w4,w4,OP_JmpIfTrue
  sub w0,w28,OP_TestEqAny
  eor w4,w4,w0
  mov w0,SSAOP_FILTER
  bl Lopt_binary
  opt_mark x0,NODE_CHECKED
  str xzr,[CTX,OPT_RESTART]
  b 2f
1:
  ldrh w4,[BCP,4]
Lopt_numeric_branch:
  mov x2,x24
  ssa_mark_pair x26,x1,x2,NODE_NUM
  mov w0,w28
  bl Lopt_binary
2:
  mov x24,0
  ldr x0,[CTX,OPT_BRANCH]
  cbnz x0,3f
  ldr x0,[CTX,OPT_DIAMOND]
  cbnz x0,3f
  str xzr,[CTX,OPT_RESTART]
3:
  add BCP,BCP,10
  b Lopt_bytecode

#include "opt_control_split_arm64.inc"
#include "opt_control_conditions_arm64.inc"

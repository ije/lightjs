// A branch may write fields, so keep subsequent reads below the fork.
// Reserve the phi destinations before either arm. Unused ones die in DCE.
Lopt_split:
  // In a && b the first false edge lands on the second branch.
  // Share the fallback when adjacent comparisons carry the same
  // boolean and agree on every local live at the destination.
  ldr x8,[CTX,OPT_DIAMOND]
  cbz x8,9f
  sub w0,w28,OP_TestLt
  cmp w0,OP_TestSne-OP_TestLt
  b.HI 9f
  ldr x0,[x8,DIAMOND_ELSE]
  add x1,BCP,4
  cmp x0,x1
  b.NE 9f
  ldr x0,[x8,DIAMOND_DEPTH]
  ldr x1,[CTX,OPT_DEPTH]
  cmp x0,x1
  b.NE 9f
  // The saved boolean precedes the first comparison.
  ldr x0,[x8,DIAMOND_MERGE]
  add x0,x0,DIAMOND_PHIS
  opt_node x1,x0
  ldrb w1,[x1,NODE_OP]
  cmp w1,SSAOP_CONST
  b.NE 9f
  ldr x9,[x8,DIAMOND_TESTS]
  add x0,x0,x9
  add x0,x0,1
  ldr x1,[CTX,OPT_COUNT]
  cmp x0,x1
  b.NE 9f
  opt_node x0,x0
  ldrb w1,[x0,NODE_OP]
  sub w1,w1,OP_TestLt
  cmp w1,OP_TestSne-OP_TestLt
  b.HI 9f
  ldr w1,[x0,NODE_IMM]
  ldrh w2,[BCP,4]
  cmp w1,w2
  b.NE 9f
  mov x0,x10
  mov x1,x8
  bl Lopt_live_at
  add x11,x8,DIAMOND_STATE
8:
  cbz x14,81f
  sub x14,x14,1
  ldr w0,[STA,x14,lsl 2]
  ldr w1,[x11,x14,lsl 2]
  cmp w0,w1
  b.EQ 8b
  mov x0,x14
  mov x3,x13
  bl Ljit_live_bit
  cbnz w0,9f
  b 8b
81:
  add x9,x9,1
  str x9,[x8,DIAMOND_TESTS]
  str x10,[x8,DIAMOND_ELSE]
  b Lopt_predicate
9:
  bl Lopt_thread_branch
  ldr x0,[CTX,OPT_DEPTH]
  cbz x0,2f
  ldr x0,[CTX,OPT_DESC]
  bl Lopt_live_sets
  str x2,[CTX,OPT_LIVESETS]
2:
  mov x0,1
  str x0,[CTX,OPT_MUTABLE]
  str xzr,[CTX,OPT_RESTART]
  str xzr,[CTX,OPT_SNAPSHOT]
  bl Lopt_map_size
  lsl x0,x11,2
  add x0,x0,DIAMOND_STATE
  bl Ljit_alloc
  ldr x1,[CTX,OPT_DIAMOND]
  stp x1,x10,[x0,DIAMOND_PARENT]
  ldr x1,[CTX,OPT_DEPTH]
  str x1,[x0,DIAMOND_DEPTH]
  ldr x1,[CTX,OPT_LIVESETS]
  str x1,[x0,DIAMOND_LIVE]
  str x0,[CTX,OPT_DIAMOND]
  add x0,x0,DIAMOND_STATE
1:
  sub x11,x11,1
  ldr w1,[STA,x11,lsl 2]
  str w1,[x0,x11,lsl 2]
  cbnz x11,1b
  mov x11,DIAMOND_PHIS
3:
  mov w0,SSAOP_SELECT
  mov x4,0
  bl Lopt_input
  subs x11,x11,1
  b.NE 3b
  sub x0,x0,DIAMOND_PHIS-1
  ldr x1,[CTX,OPT_DIAMOND]
  str x0,[x1,DIAMOND_MERGE]
  str x0,[CTX,OPT_RESULT]
  sub w0,w28,OP_JmpIfPresent
  cmp w0,OP_JmpIfNullish-OP_JmpIfPresent
  b.HI 6f
  ldr x2,[CTX,OPT_NREGS]
  add x1,x1,DIAMOND_STATE
  str w24,[x1,x2,lsl 2]
  mov w4,NIL_KEEP
  orr w4,w4,w0
  mov w0,SSAOP_NIL
  mov x1,x24
  bl Lopt_unary
  b Lopt_next
6:
  sub w0,w28,OP_JmpIfTrue
  cmp w0,1
  b.HI 4f
  ldr x2,[CTX,OPT_NREGS]
  add x1,x1,DIAMOND_STATE
  str w24,[x1,x2,lsl 2]
  opt_node x0,x24
  ldrb w1,[x0,NODE_OP]
  cmp w1,SSAOP_BOOL
  b.NE 5f
  ldr w1,[x0,NODE_BASE]
  cbnz w1,5f
  ldp w1,w2,[x0,NODE_A]
  ldr w0,[x0,NODE_IMM]
  add w0,w0,OP_TestLt
  mov w4,w28
  bl Lopt_binary
  b Lopt_next
5:
Lopt_split_cond:
  bl Lopt_checkpoint
  mov w0,SSAOP_COND
  mov x1,x24
  mov w4,w28
  bl Lopt_unary
  opt_mark x0,NODE_CHECKED
  str xzr,[CTX,OPT_RESTART]
  b Lopt_next
4:
  // Short-circuit comparisons leave their boolean on the taken edge.
  mov x0,x10
  bl Lopt_live_at
  mov x0,x14
  mov x3,x13
  bl Ljit_live_bit
  cbz w0,Lopt_predicate
  ldrh w0,[BCP,4]
  cmp w0,OP_JmpIfTrue
  add x4,JS_TAG,2
  cinc x4,x4,EQ
  mov w0,SSAOP_CONST
  bl Lopt_input
  mov w1,NODE_PRE
  strb w1,[x5,NODE_FLAGS]
  ldr x1,[CTX,OPT_DIAMOND]
  add x1,x1,DIAMOND_STATE
  ldr x2,[CTX,OPT_NREGS]
  str w0,[x1,x2,lsl 2]
  b Lopt_predicate

// The taken edge of a && b && c can land on another branch of the same
// accumulator. Follow it as long as the target stays inside this loop and
// the arms that are still open.
// In: x10 = taken target, w28 = branch opcode or the comparison before it
// Out: x10 = final target
// Clobbers: x0-x2, x11, x12 and flags
Lopt_thread_branch:
  sub w0,w28,OP_JmpIfTrue
  cmp w0,1
  b.HI 9f
  ldr x0,[CTX,OPT_STRAIGHT]
  tbnz x0,0,9f
  ldr x11,[CTX,OPT_DESC]
  ldr x11,[x11,FNDESC_CODE_END]
  ldr x12,[CTX,OPT_DEPTH]
  cbnz x12,1f
  ldr x0,[CTX,OPT_LOOP]
  cbz x0,1f
  ldr x11,[CTX,JIT_OPT]
1:
  ldr x1,[CTX,OPT_CHILD]
  cbz x1,2f
  ldp x0,x2,[x1,LOOP_LATCH]
  cmp x2,x12
  ccmp x0,x11,2,EQ
  csel x11,x0,x11,LO
2:
  ldr x1,[CTX,OPT_DIAMOND]
  cbz x1,3f
  ldr x0,[x1,DIAMOND_DEPTH]
  cmp x0,x12
  b.NE 3f
  ldp x0,x2,[x1,DIAMOND_ELSE]
  cmp x0,0
  csel x0,x0,x2,NE
  add x0,x0,2
  cmp x0,x11
  csel x11,x0,x11,LO
3:
  ldrh w0,[x10]
  sub w1,w0,OP_JmpIfTrue
  cmp w1,1
  b.HI 9f
  add x2,x10,6
  cmp w0,w28
  b.NE 4f
  ldrsw x0,[x10,2]
  tbnz x0,63,9f
  add x2,x2,x0,lsl 1
4:
  cmp x2,x11
  b.HS 9f
  mov x10,x2
  b 3b
9:
  ret

// Collect continuation PCs before the entry code. Leave the first
// word for a branch over the table.
Lopt_side:
  ldr x1,[CTX,OPT_LOOP]
  cbz x1,1f
  ldr x1,[CTX,JIT_OUT]
  cmp J,x1
  b.NE 2f
  add J,J,4
2:
  str w0,[J],4
1:
  ret

// Follow the jumps of a finished arm. A return needs no join.
// In:  x0 = bytecode address
// Out: EQ if this frame returns there, x0 = address of the Return
// Clobbers: x2, x3 and flags. Preserves: x1, x4-x28
Lopt_final:
  ldr x2,[CTX,OPT_DEPTH]
  ldr x3,[CTX,OPT_LOOP]
  orr x2,x2,x3
  ldr x3,[CTX,OPT_BRANCH]
  orr x2,x2,x3
  cbnz x2,3f
1:
  ldrh w2,[x0]
  cmp w2,OP_Jmp
  b.NE 2f
  ldrsw x2,[x0,2]
  tbnz x2,63,3f
  add x0,x0,x2,lsl 1
  add x0,x0,6
  b 1b
2:
  cmp w2,OP_Return
  ret
3:
  cmp x0,0
  ret

// In:  BCP = Jmp
// Out: x0 = target, flags LO if a forward jump stays in this frame's region
// Clobbers: x1, x2
Lopt_jump_target:
  ldrsw x1,[BCP,2]
  add x0,BCP,x1,lsl 1
  add x0,x0,6
  tbnz x1,63,1f
  ldr x1,[CTX,OPT_DEPTH]
  cbnz x1,2f
  ldr x1,[CTX,OPT_LOOP]
  cbz x1,2f
  ldr x1,[CTX,JIT_OPT]
  cmp x0,x1
  ret
1:
  cmp x0,0
  ret
2:
  ldr x1,[CTX,OPT_DESC]
  ldr x1,[x1,FNDESC_CODE_END]
  cmp x0,x1
  ret

// A returning arm has no edge to the join. Continue with the map
// from the original comparison, including the enclosing branch.
Lopt_join_arm:
  mov w8,0
  b Lopt_cold_arm
// The interpreter resumes at an instruction with no form here.
Lopt_unknown_arm:
  // A store without feedback can get a form later.
  mov w8,LEAVE_FORM
  cmp w28,OP_SetNamed
  b.EQ 1f
  ldr x0,[CTX,OPT_STRAIGHT]
  tbz x0,1,Lopt_cold_arm
  cmp w28,OP_SetKeyed
  b.NE Lopt_cold_arm
  b Lopt_fail
1:
  // The runtime can use a cached setter.
  ldr x0,[CTX,OPT_DEPTH]
  cbnz x0,Lopt_untrained_arm
  ldur x0,[BCP,10]
  cbz x0,Lopt_untrained_arm
  // The snapshot after the store resumes behind this instruction.
  ldr x0,[CTX,JIT_CODE]
  sub x0,BCP,x0
  str x0,[CTX,JIT_POS]
  str x0,[CTX,JIT_DPOS]
  b Lopt_invoke
// The rest of a function can be cold after a hot return or loop.
Lopt_cold_tail:
  ldr x0,[CTX,OPT_DEPTH]
  ldr x1,[CTX,OPT_LOOP]
  orr x0,x0,x1
  ldr x1,[CTX,OPT_BRANCH]
  orr x0,x0,x1
  ldr x1,[CTX,OPT_RECORD]
  orr x0,x0,x1
  ldr x1,[CTX,OPT_ARMS]
  orr x0,x0,x1
  ldur x1,[BCP,10]
  orr x0,x0,x1
  cbnz x0,Lopt_fail
  ldr x9,[CTX,OPT_CHILD]
  cbz x9,1f
  ldr x0,[x9,LOOP_HEADER]
  cbz x0,1f
// Build the loop again without its back edge.
Lopt_cold_loop:
  ldr x0,[CTX,OPT_COLD]
  ldr x1,[CTX,OPT_LOOP]
  orr x0,x0,x1
  cbnz x0,Lopt_fail
  ldr x0,[CTX,OPT_HEADER]
  str x0,[CTX,OPT_COLD]
  ldr x0,[CTX,OPT_RETRY]
  b Lopt_restart
1:
  ldr x10,[CTX,OPT_DIAMOND]
  cbnz x10,Lopt_fail
  ldr x0,[CTX,OPT_COUNT]
2:
  opt_node x1,x0
  ldrb w1,[x1,NODE_OP]
  cmp w1,OP_Return
  mov w2,SSAOP_REPEAT
  ccmp w1,w2,4,NE
  b.EQ Lopt_untrained_arm
  subs x0,x0,1
  b.NE 2b
  b Lopt_fail
// EQ if BCP is arithmetic for numbers with a constant string or BigInt. It has
// not run yet.
// In: w28 = opcode, w24. Clobbers: x0, x1, x7
Lopt_text_operand:
  str x30,[sp,-16]!
  sub w0,w28,OP_Add
  cmp w0,OP_TestGe-OP_Add
  b.HI 1f
  opt_node x1,x24
  cbz x24,2f
  bl 3f
  b.EQ 1f
2:
  bl Lopt_operand
  opt_node x1,x0
  bl 3f
1:
  ldr x30,[sp],16
  ret
3:
  ldrb w0,[x1,NODE_OP]
  cmp w0,SSAOP_CONST
  b.NE 4f
  ldr x0,[x1,NODE_IMM]
  add x7,JS_TAG,LAST_SIMPLE_CONSTANT
  cmp x0,x7
  cset w0,HI
  cmp w0,1
4:
  ret
Lopt_untrained_arm:
  mov w8,LEAVE_FEEDBACK
// w8 = LEAVE_* or zero to leave without a count.
Lopt_cold_arm:
  ldr x0,[CTX,OPT_DEPTH]
  cbz x0,2f
  ldr x1,[CTX,OPT_ARGS]
  cbnz x1,Lopt_fail
  // An untrained read in one method must not discard the other arms.
  ldr x1,[CTX,OPT_DESC]
  ldr x2,[x1,FNDESC_CODE]
  sub x2,BCP,x2
  mov w3,1
  bl Ljit_marked_at
  cbnz w0,Lopt_fail
  str xzr,[CTX,OPT_RESTART]
  bl Lopt_checkpoint
  b 3f
2:
  ldr x0,[CTX,JIT_CODE]
  sub x0,BCP,x0
  stp x0,x0,[CTX,JIT_POS]
  cbz w8,4f
  // The counted exits already ran out here with the same feedback.
  bl Lopt_cold_spent
  cbz w0,5f
  .irp op,OP_GetNamed,OP_SetNamed,OP_GetKeyed,OP_GetText,OP_SetKeyed
    cmp w28,\op
    b.EQ Lopt_invoke
  .endr
  b Lopt_fail
5:
  ldr x0,[CTX,JIT_POS]
4:
  bl Lopt_side
  bl Lopt_snapshot
3:
  mov w0,SSAOP_LEAVE
  mov x4,x8
  bl Lopt_input
  b Lopt_arm_exit
Lopt_arm_return:
  cbz x24,Lopt_fail
  ldr x0,[CTX,OPT_DEPTH]
  cbz x0,3f
  ldr x1,[CTX,OPT_RECORD]
  cbnz x1,Lopt_fail
  ldr x1,[CTX,OPT_BRANCH]
  cbnz x1,Lopt_fail
  // A chain of tail calls can return from the outer frame directly.
  ldr x1,[CTX,OPT_LOOP]
  cbnz x1,4f
  mov x1,sp
2:
  ldr x2,[x1,8]
  opt_call_size 3,x2,4
  ldrh w2,[x2,x3]
  cmp w2,OP_Return
  b.NE 4f
  add x1,x1,32
  subs x0,x0,1
  b.NE 2b
3:
  mov w0,OP_Return
  mov x1,x24
1:
  mov x4,0
  bl Lopt_unary
  b 6f
4:
  // Return edges can cross other joins. Give each inlinee one result
  // and link its branches independently of the diamond stack.
  add x8,CTX,0x3000
  add x8,x8,OPT_RETURNS-0x3000-4
  ldr x9,[CTX,OPT_DEPTH]
  ldr w1,[x8,x9,lsl 2]
  cbnz w1,5f
  mov w0,SSAOP_SELECT
  mov x4,0
  bl Lopt_input
  mov w1,w0
  str w1,[x8,x9,lsl 2]
5:
  mov w0,SSAOP_EDGE
  mov x2,x24
  neg x4,x1
  bl Lopt_binary
6:
Lopt_arm_exit:
  cbz x10,Lopt_passes
  ldr x2,[x10,DIAMOND_PARENT]
  str x2,[CTX,OPT_DIAMOND]
  str xzr,[CTX,OPT_RESTART]
  mov x24,0
  add STA,x10,DIAMOND_STATE
  ldr BCP,[x10,DIAMOND_ELSE]
  cbnz BCP,Lopt_other_arm
  ldr STA,[x10,DIAMOND_ARM]
  ldr x0,[CTX,OPT_NREGS]
  ldr w24,[STA,x0,lsl 2]
  str wzr,[STA,x0,lsl 2]
  ldr BCP,[x10,DIAMOND_JOIN]
  b Lopt_end_arm
// An inner break may skip the outer else. The inner join is
// the destination of the first arm in the enclosing diamond.
Lopt_shared_join:
  mov x12,BCP
  b 1f
Lopt_then:
  mov x12,x11
  cmp BCP,x11
  b.EQ 1f
  // A break can leave an unreachable jump before the else arm.
  ldrsw x0,[BCP,2]
  cmp x0,0
  b.LT Lopt_fail
  add x12,BCP,x0,lsl 1
  add x12,x12,6
  cmp x12,x11
  b.LO Lopt_fail
1:
  ldr x0,[CTX,OPT_DEPTH]
  cbnz x0,2f
  ldr x0,[CTX,OPT_LOOP]
  cbz x0,2f
  ldr x0,[CTX,JIT_OPT]
  cmp x12,x0
  b.HS Lopt_straighten
2:
  ldr x0,[CTX,OPT_DESC]
  ldr x0,[x0,FNDESC_CODE_END]
  cmp x12,x0
  b.HS Lopt_fail
  ldr x15,[x10,DIAMOND_PARENT]
  cbz x15,2f
  ldr x0,[x15,DIAMOND_DEPTH]
  ldr x1,[x10,DIAMOND_DEPTH]
  cmp x0,x1
  b.NE 2f
  ldr x0,[x15,DIAMOND_ELSE]
  cbnz x0,2f
  ldr x0,[x15,DIAMOND_JOIN]
  cmp x12,x0
  b.HI Lopt_straighten
2:
  str x12,[x10,DIAMOND_JOIN]
  str xzr,[x10,DIAMOND_ELSE]
  mov BCP,x11
  ldr x0,[CTX,OPT_NREGS]
  str w24,[STA,x0,lsl 2]
  str STA,[x10,DIAMOND_ARM]
  add STA,x10,DIAMOND_STATE
  mov x24,0
  str xzr,[CTX,OPT_RESTART]
  ldr x0,[CTX,OPT_COUNT]
  opt_node x0,x0
  add x0,x0,NODE_SIZE
  str x0,[x10,DIAMOND_EDGE]
  mov x11,DIAMOND_PHIS
3:
  mov w0,SSAOP_EDGE
  subs x11,x11,1
  cset x4,EQ
  bl Lopt_input
  cbnz x11,3b
Lopt_other_arm:
  ldr x0,[CTX,OPT_NREGS]
  ldr w24,[STA,x0,lsl 2]
  str wzr,[STA,x0,lsl 2]
  // Each comparison leaves one pending branch to patch.
  ldr x11,[x10,DIAMOND_TESTS]
1:
  mov w0,SSAOP_ELSE
  ldr x4,[x10,DIAMOND_MERGE]
  bl Lopt_input
  subs x11,x11,1
  b.HS 1b
  // The arms of a switch can come in any order. Look for loops from here.
  ldr x0,[CTX,OPT_NESTED]
  cbz x0,Lopt_bytecode
  ldr x0,[CTX,OPT_DEPTH]
  ldr x1,[CTX,OPT_LOOP]
  orr x0,x0,x1
  cbnz x0,Lopt_bytecode
  ldr x5,[CTX,OPT_CHILD]
  cbz x5,2f
  ldr x0,[x5,LOOP_LEVEL]
  ldr x1,[x5,LOOP_HEADER]
  orr x0,x0,x1
  cbnz x0,Lopt_bytecode
2:
  ldr x1,[CTX,JIT_CODE]
  sub x1,BCP,x1
  sub x1,x1,2
  bl Lopt_find_child
  b Lopt_bytecode
// x0 = bytecode PC, x1 = diamond. Return the live set in x13 and
// the accumulator index in x14 for the current frame.
Lopt_live_at:
  ldr x13,[CTX,OPT_DESC]
  ldr x13,[x13,FNDESC_CODE]
  sub x13,x0,x13
  ldr x14,[CTX,OPT_NREGS]
  ldr x2,[x1,DIAMOND_LIVE]
  ldr x0,[CTX,OPT_DEPTH]
  ldr x1,[CTX,JIT_LIVESETS]
  cmp x0,0
  csel x1,x1,x2,EQ
  add x2,x14,64
  lsr x2,x2,6
  lsr x13,x13,1
  mul x13,x13,x2
  add x13,x1,x13,lsl 3
  ret
Lopt_merge:
  mov x0,BCP
  mov x1,x10
  bl Lopt_live_at
  // Compare the two maps, including a live accumulator for a ternary.
  str w24,[STA,x14,lsl 2]
  bl Lopt_map_size
  mov x14,x11
  ldr x9,[x10,DIAMOND_ARM]
  ldr x11,[x10,DIAMOND_EDGE]
  ldr x12,[x10,DIAMOND_MERGE]
  mov x8,0
1:
  sub x14,x14,1
  ldr w2,[STA,x14,lsl 2]
  ldr w4,[x9,x14,lsl 2]
  cmp w2,w4
  b.EQ 3f
  // Fields of a waiting object are always live.
  ldr x0,[CTX,OPT_NREGS]
  cmp x14,x0
  b.HI 2f
  mov x0,x14
  mov x3,x13
  bl Ljit_live_bit
  cbnz w0,2f
  str wzr,[STA,x14,lsl 2]
  b 3f
2:
  cbz w2,Lopt_fail
  cbz w4,Lopt_fail
  cmp x8,DIAMOND_PHIS
  b.HS Lopt_fail
  add x1,x12,x8
  add x3,x11,x8,lsl NODE_SHIFT
  stp w1,w4,[x3,NODE_A]
  str w1,[STA,x14,lsl 2]
  mov x15,x14
  mov w0,SSAOP_EDGE
  mov x4,0
  bl Lopt_binary
  add x8,x8,1
3:
  cbnz x14,1b
  // A single numeric phi may just choose one of the compared values.
  cmp x8,1
  mov x8,0
  b.NE 4f
  opt_node x5,x12
  add x0,x5,(DIAMOND_PHIS+1)*NODE_SIZE
  add x9,x11,(DIAMOND_PHIS+1)*NODE_SIZE
  cmp x0,x11
  b.EQ 31f
  // A single negation may replace the value that was compared.
  add x1,x0,NODE_SIZE
  cmp x1,x11
  b.NE 4f
  ldrb w1,[x0,NODE_OP]
  cmp w1,OP_Neg
  b.NE 4f
  ldr w1,[x11,NODE_B]
  opt_node x11,x1
  cmp x11,x0
  b.NE 4f
31:
  bl Lopt_fselect
  cbz x8,4f
  str w8,[STA,x15,lsl 2]
4:
  ldr x0,[CTX,OPT_NREGS]
  ldr w24,[STA,x0,lsl 2]
  str wzr,[STA,x0,lsl 2]
  str xzr,[CTX,OPT_RESTART]
  ldr x0,[x10,DIAMOND_PARENT]
  str x0,[CTX,OPT_DIAMOND]
  cbnz x8,Lopt_bytecode
Lopt_end_arm:
  mov w0,SSAOP_JOIN
  ldr x4,[x10,DIAMOND_MERGE]
  bl Lopt_input
  b Lopt_bytecode

// x12 is the first phi, x11 the first edge or negation, x9 the second arm.
// Compare A with B and pick B or C. With C absent, pick -A or A.
// A select keeps the exact operand, including -0.
Lopt_fselect:
  sub x14,x11,NODE_SIZE
  ldrb w0,[x14,NODE_OP]
  sub w0,w0,OP_TestLt
  cmp w0,OP_TestGe-OP_TestLt
  b.HI 9f
  ldr w1,[x14,NODE_SNAP]
  cbnz w1,9f
  ldp w1,w2,[x14,NODE_A]
  ldr w3,[x11,NODE_B]
  mov w7,w3
  cbnz w3,11f
  ldr w3,[x11,NODE_A]
  cmp w3,w1
  b.NE 9f
  b 1f
11:
  cmp w3,w2
  b.EQ 1f
  cmp w3,w1
  b.NE 9f
  mov w1,w2
  mov w2,w3
  eor w0,w0,1
1:
  ldr w3,[x14,NODE_IMM]
  far_addr x6,Ljit_fp_cc
  ldrb w0,[x6,x0]
  cmp w3,OP_JmpIfTrue
  cset w3,EQ
  eor w0,w0,w3
  ldr x6,[CTX,OPT_COUNT]
  opt_node x13,x6
  ldr w3,[x13,NODE_B]
  cmp x9,x13
  b.EQ 2f
  cbz w7,9f
  add x7,x9,NODE_SIZE
  sub x6,x6,1
  cmp x7,x13
  ccmp x6,x3,0,EQ
  b.NE 9f
  ldrb w6,[x9,NODE_OP]
  cmp w6,SSAOP_FSELECT
  b.NE 9f
  ldp q0,q1,[x9]
  stp q0,q1,[x5],32
  mov x3,x12
  add x12,x12,1
  b 3f
2:
  cmp w1,w3
  b.NE 9f
  cmp w7,0
  csel w3,w3,wzr,NE
3:
  mov w6,SSAOP_FSELECT
  str w6,[x5]
  str w1,[x5,NODE_A]
  stp w2,w3,[x5,NODE_B]
  stp x0,xzr,[x5,NODE_IMM]
  mov x8,x12
  str x8,[CTX,OPT_COUNT]
4:
  stp xzr,xzr,[x5,32]!
  stp xzr,xzr,[x5,16]
  cmp x5,x13
  b.LO 4b
9:
  ret

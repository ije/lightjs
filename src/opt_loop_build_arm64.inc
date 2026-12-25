// Keep an already optimized loop and its pure prefix in one function.
Lopt_terminal:
  cbz x14,Lopt_fail
  ldr x0,[CTX,OPT_MUTABLE]
  cbnz x0,Lopt_fail
  ldr x0,[CTX,OPT_DIAMOND]
  cbnz x0,Lopt_fail
  ldr x0,[CTX,OPT_BRANCH]
  cbnz x0,Lopt_fail
  ldr x12,[x9,LOOP_LATCH]
  add x12,x12,10
  str x12,[CTX,JIT_OPT]
  mov w0,2
  str x0,[CTX,OPT_LOOP]
  str x9,[CTX,OPT_NESTED]
  str xzr,[CTX,OPT_CHILD]
  str xzr,[CTX,OPT_RESTART]
  // Guards before the header can restart at the function entry.
  ldr x8,[CTX,OPT_COUNT]
1:
  opt_node x9,x8
  ldrb w0,[x9,NODE_OP]
  cmp w0,SSAOP_LABEL
  b.EQ 3f
  sub w1,w0,SSAOP_SLOT
  cmp w1,SSAOP_OBJECT-SSAOP_SLOT
  b.LS 2f
  cmp w0,SSAOP_SHAPES
  b.EQ 2f
  cmp w0,OP_GetNamedOwn
  b.EQ 2f
  sub w1,w0,OP_BitOr
  cmp w1,OP_Sar-OP_BitOr
  b.HI Lopt_fail
2:
  opt_mark x8,NODE_PRE
  str wzr,[x9,NODE_SNAP]
3:
  subs x8,x8,1
  b.NE 1b
  // A loop variable starts in its argument slot or at an integer literal.
4:
  subs x11,x11,1
  b.MI 7f
  mov x0,x11
  mov x3,x10
  bl Ljit_live_bit
  cbz w0,4b
  ldr w8,[STA,x11,lsl 2]
  cbz w8,Lopt_fail
  opt_node x9,x8
  ldrb w0,[x9,NODE_OP]
  ldrb w1,[x14,x11]
  cbz w1,5f
  cmp w0,SSAOP_CONST
  b.NE 41f
  ldr x0,[x9,NODE_IMM]
  ssa_int32
  b.NE Lopt_fail
  // The literal can have other uses. Give the loop variable a new
  // slot whose first input is that literal instead of a frame load.
  mov w0,SSAOP_SLOT
  mov w1,w8
  mov x4,x11
  bl Lopt_unary
  mov w1,NODE_PRE|NODE_PHI
  strb w1,[x5,NODE_FLAGS]
  str w0,[STA,x11,lsl 2]
  b 4b
41:
  cmp w0,SSAOP_SLOT
  b.NE Lopt_fail
  ldr x1,[x9,NODE_IMM]
  cmp x11,x1
  b.NE Lopt_fail
  opt_mark x8,NODE_PHI
  b 4b
5:
  cmp w0,OP_GetNamedOwn
  b.NE 51f
  // The local keeps this value. A store in the loop changes the newest read
  // of its field, so give the field a read of its own.
  ldr w1,[x9,NODE_A]
  ldr x4,[x9,NODE_IMM]
  bl Lopt_unary
  mov w1,NODE_PRE
  strb w1,[x5,NODE_FLAGS]
  str wzr,[x5,NODE_SNAP]
  b 4b
51:
  cmp w0,SSAOP_SLOT
  b.NE 4b
  ldr x1,[x9,NODE_IMM]
  ldrb w1,[x14,x1]
  cbnz w1,Lopt_fail
  b 4b
7:
  mov x24,0
  b Lopt_bytecode

// Give each live input a new name at the header. The initial and
// back edges write the same locations, independent of the outer phis.
Lopt_child_start:
  ldr x0,[x9,LOOP_LEVEL]
  cbnz x0,1f
  ldr x0,[CTX,OPT_NESTED]
  cbz x0,1f
  ldr x10,[CTX,OPT_DIAMOND]
  cbz x10,1f
  ldr x0,[CTX,OPT_LOOP]
  cbz x0,1f
  str xzr,[CTX,OPT_CHILD]
  b Lopt_join_arm
1:
  str BCP,[CTX,OPT_HEADER]
  str xzr,[x9,LOOP_START]
  ldr x0,[CTX,OPT_DEPTH]
  cbnz x0,5f
  ldr x0,[CTX,JIT_CODE]
  sub x0,BCP,x0
  ldr x1,[CTX,JIT_TARGETS]
  lsr x0,x0,1
  ldr x0,[x1,x0,lsl 3]
  cbz x0,Lopt_fail
  bl Ljit_assigned
  mov x14,x0
  ldp x1,x2,[CTX,JIT_LWORDS]
  b 4f
5:
  ldr x0,[CTX,OPT_DESC]
  ldp x1,x2,[CTX,JIT_LWORDS]
  stp x1,x2,[sp,-32]!
  // The handler table covers the outer bytecode. An inlinee has none.
  ldr x1,[CTX,JIT_TRY]
  str x1,[sp,16]
  str xzr,[CTX,JIT_TRY]
  ldr x10,[x0,FNDESC_CODE]
  ldr x11,[x0,FNDESC_CODE_END]
  ldr x16,[CTX,OPT_NREGS]
  bl Ljit_scan_live
  ldr x1,[sp,16]
  str x1,[CTX,JIT_TRY]
  ldp x1,x2,[CTX,JIT_LWORDS]
  ldp x3,x4,[sp],32
  stp x3,x4,[CTX,JIT_LWORDS]
  mov x14,0
4:
  ldr x9,[CTX,OPT_CHILD]
  ldr x3,[CTX,OPT_DESC]
  ldr x3,[x3,FNDESC_CODE]
  sub x3,BCP,x3
  lsr x3,x3,1
  mul x3,x3,x1
  add x10,x2,x3,lsl 3
  ldr x11,[CTX,OPT_NREGS]
  mov x3,x10
  mov x0,x11
  bl Ljit_live_bit
  cbnz w0,Lopt_fail
  ldr x0,[x9,LOOP_PHIS]
  cbnz x0,Lopt_terminal
  lsl x0,x11,2
  bl Ljit_alloc
  mov x12,x0
  str x12,[x9,LOOP_PHIS]
  mov x24,0
  str xzr,[CTX,OPT_RESTART]
1:
  cbz x11,3f
  sub x11,x11,1
  mov x3,x10
  mov x0,x11
  bl Ljit_live_bit
  cbnz w0,2f
  str wzr,[STA,x11,lsl 2]
  b 1b
2:
  ldr w13,[STA,x11,lsl 2]
  cbz w13,Lopt_fail
  cbz x14,6f
  ldrb w0,[x14,x11]
  cbz w0,1b
6:
  mov w0,SSAOP_SELECT
  mov x4,0
  bl Lopt_input
  opt_mark x0,NODE_CHECKED
  str w0,[STA,x11,lsl 2]
  str w0,[x12,x11,lsl 2]
  mov x1,x0
  mov x2,x13
  mov w0,SSAOP_EDGE
  bl Lopt_binary
  opt_mark x0,NODE_CHECKED
  b 1b
3:
  mov w0,SSAOP_INNER
  mov x4,0
  bl Lopt_input
  str x0,[x9,LOOP_HEADER]
  b Lopt_bytecode
Lopt_child_back:
  ldr x0,[x9,LOOP_HEADER]
  ldr x10,[CTX,OPT_DIAMOND]
  mov w8,LEAVE_FORM
  cbz x0,Lopt_cold_arm
  ldr x0,[CTX,OPT_DIAMOND]
  cbz x0,3f
  ldr x0,[x0,DIAMOND_DEPTH]
  ldr x1,[x9,LOOP_LEVEL]
  cmp x0,x1
  b.NE 3f
  ldr x10,[CTX,OPT_DIAMOND]
  cbnz x1,Lopt_fail
  ldr x3,[CTX,OPT_LOOP]
  cbz x3,8f
  // A break joins just after the child latch. Merge its map with the
  // normal loop exit once SSAOP_REPEAT has closed the back edge.
  ldr x2,[x9,LOOP_EXIT]
  cbz x2,Lopt_fail
  ldr x2,[x10,DIAMOND_ARM]
  cbz x2,Lopt_fail
  ldr x2,[x10,DIAMOND_PARENT]
  cbnz x2,Lopt_fail
  ldr x2,[x10,DIAMOND_MERGE]
  ldr x3,[x9,LOOP_HEADER]
  cmp x2,x3
  b.LO Lopt_fail
  ldr x2,[x10,DIAMOND_JOIN]
  add x3,BCP,JMPLOOP_SIZE+2
  cmp x2,x3
  b.NE Lopt_fail
  b 3f
8:
  ldr x2,[x10,DIAMOND_MERGE]
  ldr x3,[x9,LOOP_HEADER]
  cmp x2,x3
  b.LO 3f
  ldr x2,[x10,DIAMOND_JOIN]
  cmp BCP,x2
  b.EQ Lopt_merge
  b Lopt_fail
3:
  ldr x10,[x9,LOOP_PHIS]
  ldr x11,[CTX,OPT_NREGS]
  ldr x12,[x9,LOOP_HEADER]
  ldr x13,[x9,LOOP_EXIT]
  cbnz x13,1f
  // A whole function can leave a loop solely through return.
  ldr x0,[CTX,OPT_DEPTH]
  cbnz x0,Lopt_fail
  ldr x0,[CTX,OPT_LOOP]
  cbnz x0,Lopt_fail
1:
  cbz x11,2f
  sub x11,x11,1
  ldr w1,[x10,x11,lsl 2]
  cbz w1,1b
  ldr w2,[STA,x11,lsl 2]
  cmp w2,w1
  b.EQ 1b
  // A transfer from another phi would require a parallel copy.
  cmp x2,x12
  b.LS Lopt_fail
  mov w0,SSAOP_EDGE
  mov x4,0
  bl Lopt_binary
  opt_mark x0,NODE_CHECKED
  b 1b
2:
  mov w0,SSAOP_REPEAT
  mov x4,x12
  bl Lopt_input
  cbnz x13,3f
  opt_mark x0,NODE_CHECKED
  str xzr,[CTX,OPT_CHILD]
  ldr x10,[CTX,OPT_DIAMOND]
  cbz x10,Lopt_passes
  b Lopt_arm_exit
3:
  mov STA,x13
  mov x24,0
  str xzr,[CTX,OPT_RESTART]
  bl Lopt_next_child
  add BCP,BCP,JMPLOOP_SIZE+2
  b Lopt_bytecode

// Follow the next loop after the one in OPT_CHILD, if it is in the region.
// Out: OPT_CHILD = its record or zero
// Clobbers: x0-x5, x10-x12 and flags
Lopt_next_child:
  ldr x5,[CTX,OPT_CHILD]
  str xzr,[CTX,OPT_CHILD]
  ldr x0,[x5,LOOP_LEVEL]
  cbnz x0,4f
  ldr x1,[CTX,JIT_CODE]
  ldr x0,[x5,LOOP_LATCH]
  sub x1,x0,x1
// In: x1 = bytecode offset before the first loop to accept
Lopt_find_child:
  str xzr,[CTX,OPT_CHILD]
  ldr x12,[CTX,JIT_CODE]
  ldr x4,[CTX,OPT_LOOP]
  mov x2,-1
  cbz x4,1f
  ldr x2,[CTX,JIT_OPT]
  sub x2,x2,x12
  sub x2,x2,10
1:
  // The loop list is ordered by latch, from the last loop to the first.
  mov x3,0
  add x10,CTX,JIT_LOOPS-JIT_MARK_NEXT
2:
  ldr x10,[x10,JIT_MARK_NEXT]
  cbz x10,3f
  ldr x0,[x10,JIT_MARK_POS]
  ldr x11,[x10,JIT_MARK_END]
  cmp x0,x1
  ccmp x11,x2,2,HI
  csel x3,x10,x3,LO
  b 2b
3:
  cbz x3,4f
  mov x10,x3
  mov x11,x30
  mov x0,48
  bl Ljit_alloc
  mov x30,x11
  ldr x1,[x10,JIT_MARK_POS]
  ldr x2,[x10,JIT_MARK_END]
  add x1,x1,x12
  add x2,x2,x12
  stp x1,x2,[x0,LOOP_START]
  str x0,[CTX,OPT_CHILD]
4:
  ret

Lssa_latch:
  ldr x9,[CTX,JIT_OPT]
  add x10,BCP,10
  cmp x9,x10
  b.NE Lopt_fail
  ldr x9,[CTX,OPT_COUNT]
  ldr x0,[CTX,OPT_LOOP]
  tbz x0,1,1f
  ldr x0,[CTX,OPT_AREA]
  cbnz x0,Lopt_fail
  ldr x0,[CTX,OPT_ALLOCS]
  cbnz x0,Lopt_fail
1:
  opt_node x10,x9
  ldrb w11,[x10,NODE_OP]
  cmp w11,SSAOP_SLOT
  b.NE 2f
  ldrb w11,[x10,NODE_FLAGS]
  tbz w11,1,2f
  ldr x12,[x10,NODE_IMM]
  ldr w12,[STA,x12,lsl 2]
  cbz w12,Lopt_fail
  ssa_interval x13,x27,x9
  str w12,[x13,INTERVAL_MOVE]
  // A variable stride feeds the next iteration's index.
  tbz w11,3,11f
  opt_mark x12,NODE_INDEX
11:
  // Seed reductions before the backward pass visits their incoming
  // edges, including edges from nested conditional joins.
  tbz w11,2,2f
  opt_node x13,x12
  ldrb w11,[x13,NODE_OP]
  cmp w11,SSAOP_SELECT
  b.NE 2f
  opt_mark x12,NODE_NUM
2:
  subs x9,x9,1
  b.NE 1b
  mov w0,SSAOP_JUMP
  mov x4,0
  bl Lopt_input
  b Lopt_passes

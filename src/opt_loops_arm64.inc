// Recognize a counted loop with a single back edge. A matching index
// advances by one on the same edge. Validate its whole range at entry.
Lopt_loops:
  ldr x0,[CTX,OPT_LOOP]
  cbz x0,Lopt_steps
  // The first operand of the back edge records a failed range check.
  ldr x0,[CTX,JIT_OPT]
  ldr x1,[CTX,JIT_CODE]
  sub x0,x0,x1
  sub x0,x0,8
  str x0,[CTX,JIT_DPOS]
  bl Ljit_nospec
  cbnz w0,Lopt_steps
  // (base + ((i & mask) << k)) >> k, with k matching the element size.
  // Fold the base into a single-use pointer and guard the full range.
  mov x8,x28
60:
  opt_node x9,x8
  ldrb w0,[x9,NODE_OP]
  cmp w0,OP_GetKeyed
  b.NE 69f
  ldr w0,[x9,NODE_IMM]
  sub w1,w0,4
  cmp w1,5
  b.HI 69f
  ldrb w1,[x9,NODE_FLAGS]
  tbnz w1,6,69f
  ldp w10,w1,[x9,NODE_A]
  opt_node x1,x1
  ldrh w2,[x1,NODE_OP]
  cmp w2,OP_Sar+(REP_INT<<8)
  b.NE 69f
  ldp w1,w2,[x1,NODE_A]
  opt_node x3,x2
  ldrh w4,[x3,NODE_OP]
  cmp w4,SSAOP_CONST+(REP_INT<<8)
  b.NE 69f
  ldr d0,[x3,NODE_IMM]
  fcvtzs w3,d0
  cmp w0,6
  mov w4,1
  cinc w4,w4,HS
  cmp w0,9
  cinc w4,w4,HS
  cmp w3,w4
  b.NE 69f
  opt_node x1,x1
  ldrh w3,[x1,NODE_OP]
  cmp w3,OP_Add+(REP_INT<<8)
  b.NE 69f
  ldp w11,w1,[x1,NODE_A]
  opt_node x1,x1
  ldrh w3,[x1,NODE_OP]
  cmp w3,OP_Shl+(REP_INT<<8)
  b.NE 69f
  ldp w12,w3,[x1,NODE_A]
  cmp w3,w2
  b.NE 69f
  opt_node x1,x12
  ldrh w3,[x1,NODE_OP]
  cmp w3,OP_BitAnd+(REP_INT<<8)
  b.NE 69f
  ldr w13,[x1,NODE_B]
  .irp input,x11,x13
    cmp \input,x10
    b.HS 69f
    opt_node x1,\input
    ldrb w2,[x1,NODE_REP]
    cmp w2,REP_INT
    b.NE 69f
    ldrb w2,[x1,NODE_FLAGS]
    and w2,w2,NODE_PRE|NODE_PHI
    cmp w2,NODE_PRE
    b.NE 69f
  .endr
  ssa_interval x1,x27,x10
  ldr w1,[x1,INTERVAL_SPILL]
  cmp w1,1
  b.NE 69f
  opt_node x1,x10
  stp w11,w13,[x1,NODE_B]
  str w4,[x1,NODE_BASE]
  str w12,[x9,NODE_B]
  str wzr,[x9,NODE_SNAP]
  opt_mark x8,NODE_CHECKED
69:
  subs x8,x8,1
  b.NE 60b
  ldr x0,[CTX,OPT_BODY]
  opt_node x0,x0
  ldr w8,[x0,NODE_NEXT]
  opt_node x9,x8
  ldrb w10,[x9,NODE_OP]
  cmp w10,OP_Dec
  b.NE 1f
  ldr w8,[x9,NODE_NEXT]
  opt_node x9,x8
  ldrb w10,[x9,NODE_OP]
  cmp w10,OP_TestGe
  b.NE Lopt_steps
  ldr w0,[x9,NODE_B]
  opt_node x0,x0
  ldrb w1,[x0,NODE_OP]
  cmp w1,SSAOP_CONST
  b.NE Lopt_steps
  ldr x1,[x0,NODE_IMM]
  cbnz x1,Lopt_steps
  ldr w0,[x9,NODE_A]
  opt_node x1,x0
  ldrb w2,[x1,NODE_OP]
  cmp w2,OP_Dec
  b.NE Lopt_steps
  ldr w1,[x1,NODE_A]
  ssa_interval x2,x27,x1
  ldr w2,[x2,INTERVAL_MOVE]
  cmp w2,w0
  b.NE Lopt_steps
  b 2f
1:
  ssa_ascending x9,Lopt_steps,w10
  ldr w1,[x9,NODE_B]
  opt_node x1,x1
  ldrb w2,[x1,NODE_FLAGS]
  and w2,w2,NODE_PRE|NODE_PHI
  cmp w2,NODE_PRE
  b.NE Lopt_steps
2:
  ldr w0,[x9,NODE_IMM]
  cmp w0,OP_JmpIfFalse
  b.NE Lopt_steps
  ldp w0,w1,[x9,NODE_A]
  opt_node x0,x0
  opt_node x1,x1
  ldrb w0,[x0,NODE_REP]
  cmp w0,REP_INT
  b.NE Lopt_steps
  // Guard the exact quotient once for a scaled loop bound.
  ldrb w2,[x1,NODE_OP]
  cmp w2,OP_Div
  b.NE 21f
  strb w0,[x1,NODE_REP]
  str wzr,[x1,NODE_BASE]
21:
  ldrb w1,[x1,NODE_REP]
  cmp w1,REP_INT
  b.NE Lopt_steps
  // A descending fill writes every index through zero, even if the
  // first store grows the array. No other value can cross the latch.
  cmp w10,OP_TestGe
  b.NE 19f
  ldr w0,[x9,NODE_SNAP]
  cbz w0,19f
  ldr w0,[x9,NODE_NEXT]
  opt_node x1,x0
  ldrb w0,[x1,NODE_OP]
  cmp w0,SSAOP_APPEND
  b.NE 19f
  ldr w0,[x1,NODE_NEXT]
  opt_node x0,x0
  ldrb w0,[x0,NODE_OP]
  cmp w0,SSAOP_JUMP
  b.NE 19f
  ldr w0,[x1,NODE_C]
  ldr w2,[x9,NODE_A]
  cmp w0,w2
  b.NE 19f
  ldp w2,w3,[x1,NODE_A]
  opt_node x2,x2
  opt_node x3,x3
  ldrb w4,[x2,NODE_FLAGS]
  ldrb w5,[x3,NODE_FLAGS]
  and w4,w4,NODE_PRE|NODE_PHI
  and w5,w5,NODE_PRE|NODE_PHI
  ldrb w2,[x3,NODE_REP]
  cmp w4,NODE_PRE
  ccmp w5,NODE_PRE,0,EQ
  ccmp w2,REP_INT,0,EQ
  b.NE 19f
  opt_node x2,x0
  ldr w2,[x2,NODE_A]
  mov x3,x28
18:
  ssa_interval x4,x27,x3
  ldr w4,[x4,INTERVAL_MOVE]
  cbz w4,181f
  cmp w3,w2
  b.NE 19f
181:
  subs x3,x3,1
  b.NE 18b
  str w0,[x1,NODE_BASE]
19:
  // At most 2^32 iterations. Starting from an int32, a sum with terms
  // smaller than 2^20 in magnitude stays exact even in the last iteration.
  mov x10,1
20:
  opt_node x11,x10
  ldrb w0,[x11,NODE_OP]
  cmp w0,SSAOP_SLOT
  b.NE 22f
  ldrb w0,[x11,NODE_REP]
  cmp w0,REP_FP
  b.NE 22f
  ssa_interval x0,x27,x10
  ldr w0,[x0,INTERVAL_MOVE]
  opt_node x12,x0
  ldrb w1,[x12,NODE_OP]
  cmp w1,OP_Add
  b.NE 22f
  ldp w1,w2,[x12,NODE_A]
  cmp w1,w10
  b.NE 22f
  opt_node x3,x2
  ldrb w3,[x3,NODE_REP]
  cmp w3,REP_INT
  b.NE 22f
  ssa_interval x2,x27,x2
  ldr w3,[x2,INTERVAL_END]
  ldr w4,[x2,INTERVAL_POS]
  add w3,w3,256,lsl 12
  add w4,w4,256,lsl 12
  orr w3,w3,w4
  cmp w3,512,lsl 12
  b.HS 22f
  mov w0,REP_WIDE
  strb w0,[x11,NODE_REP]
  strb w0,[x12,NODE_REP]
  str wzr,[x12,NODE_SNAP]
22:
  add x10,x10,1
  cmp x10,x28
  b.LO 20b
  mov x10,x9
3:
  ldr w0,[x10,NODE_NEXT]
  cbz w0,Lopt_steps
  opt_node x10,x0
  ssa_require_element x10,3b
  ldrb w0,[x10,NODE_FLAGS]
  tbnz w0,6,3b
  ldr w0,[x10,NODE_B]
  opt_node x1,x0
  ldrb w2,[x1,NODE_OP]
  mov w5,0
  cmp w2,OP_Inc
  b.NE 31f
  mov w5,1
  b 32f
31:
  ssa_index_step w3,4f,w2
  ldr w3,[x1,NODE_B]
  opt_node x3,x3
  ldrb w4,[x3,NODE_OP]
  cmp w4,SSAOP_CONST
  b.NE 3b
  ldrb w4,[x3,NODE_REP]
  cmp w4,REP_INT
  b.NE 3b
  ldr d0,[x3,NODE_IMM]
  fcvtzs w5,d0
  cmp w2,OP_Sub
  cneg w5,w5,EQ
  cmp w5,0
  cneg w4,w5,LT
  cmp w4,4096
  b.HS 3b
32:
  ldr w0,[x1,NODE_A]
4:
  ssa_interval x2,x27,x0
  ldr w2,[x2,INTERVAL_MOVE]
  opt_node x3,x2
  ldrb w4,[x3,NODE_OP]
  cmp w4,OP_Inc
  b.NE 3b
  ldrb w4,[x3,NODE_REP]
  cmp w4,REP_INT
  b.NE 3b
  ldr w4,[x3,NODE_A]
  cmp w4,w0
  b.NE 3b
  str x8,[CTX,OPT_TRIP]
  orr w0,w0,w5,lsl 16
  str w0,[x10,NODE_BASE]
  opt_mark x2,NODE_CHECKED
  str wzr,[x3,NODE_SNAP]
  ldr w0,[x10,NODE_B]
  ldrh w2,[x10,NODE_BASE]
  cmp w0,w2
  b.EQ 3b
  opt_mark x0,NODE_CHECKED
  str wzr,[x1,NODE_SNAP]
  b 3b

// The fallthrough of i < limit proves that incrementing i cannot
// overflow when both operands are int32. Likewise for i > limit.
Lopt_steps:
  ldr x0,[CTX,OPT_TRIP]
  cbz x0,9f
  opt_node x0,x0
  ldrb w1,[x0,NODE_OP]
  cmp w1,OP_TestLe
  b.NE 8f
  ldr w0,[x0,NODE_A]
  ssa_interval x0,x27,x0
  ldr w0,[x0,INTERVAL_MOVE]
  opt_mark x0,NODE_CHECKED
  str wzr,[x6,NODE_SNAP]
  b 9f
8:
  cmp w1,OP_TestGe
  b.NE 9f
  ldr w0,[x0,NODE_A]
  opt_mark x0,NODE_CHECKED
  str wzr,[x6,NODE_SNAP]
  str x6,[CTX,OPT_DEC]
9:
  mov x8,x28
0:
  ssa_interval x1,x27,x8
  str wzr,[x1,INTERVAL_END]
  subs x8,x8,1
  b.NE 0b
  ldr x8,[CTX,OPT_BODY]
  mov x9,0
  mov x10,0
1:
  opt_node x11,x8
  ldrb w12,[x11,NODE_OP]
  cmp w12,OP_Inc
  b.EQ 3f
  cmp w12,OP_Dec
  b.EQ 4f
  cmp w12,OP_TestLt
  ccmp w12,OP_TestGt,4,NE
  b.NE 5f
  ldr w0,[x11,NODE_SNAP]
  cbz w0,5f
  ldr w0,[x11,NODE_IMM]
  cmp w0,OP_JmpIfFalse
  b.NE 5f
  ldp w0,w1,[x11,NODE_A]
  opt_node x2,x0
  opt_node x3,x1
  ldrb w2,[x2,NODE_REP]
  ldrb w3,[x3,NODE_REP]
  cmp w2,REP_INT
  ccmp w3,REP_INT,0,EQ
  b.NE 5f
  cmp w12,OP_TestLt
  csel x9,x0,x1,EQ
  csel x10,x1,x0,EQ
  b 5f
3:
  mov x1,x9
  b 41f
4:
  mov x1,x10
41:
  ldr w0,[x11,NODE_A]
  cmp x0,x1
  b.NE 5f
  opt_mark x8,NODE_CHECKED
  str wzr,[x11,NODE_SNAP]
5:
  ldr w8,[x11,NODE_NEXT]
  cbnz w8,1b

  // Straight-line typed accesses can share a range check. The first
  // access guards the furthest displacement in one direction.
  ldr x0,[CTX,OPT_TRIP]
  cbnz x0,Lopt_defer_shift
  mov x11,0
  mov x14,0
  mov x10,0
  mov x8,1
Lopt_step_node:
  opt_node x9,x8
  ldrb w0,[x9,NODE_OP]
  sub w1,w0,OP_GetKeyed
  cmp w1,1
  b.LS 10f
  ldrb w1,[x9,NODE_FLAGS]
  tbnz w1,0,4f
  sub w1,w0,OP_Add
  cmp w1,OP_Shr-OP_Add
  b.LS 4f
  b 2f
10:
  ldr w0,[x9,NODE_IMM]
  cbz w0,2f
  ldrb w0,[x9,NODE_FLAGS]
  tbnz w0,6,2f
  ldr w0,[x9,NODE_SNAP]
  cbz w0,2f
  // Reuse the last two shifted indices across views. Keep separate
  // bounds checks. Match the SSA inputs to (base + offset) >> shift.
  ldr w0,[x9,NODE_B]
  opt_node x1,x0
  ldrh w2,[x1,NODE_OP]
  cmp w2,OP_Sar+(REP_INT<<8)
  b.NE 105f
  ldp w1,w2,[x1,NODE_A]
  opt_node x3,x1
  ldrh w4,[x3,NODE_OP]
  cmp w4,OP_Add+(REP_INT<<8)
  b.NE 103f
  ldur x1,[x3,NODE_A]
103:
  cmp x1,x11
  ccmp x2,x12,0,EQ
  b.EQ 104f
  cmp x1,x14
  ccmp x2,x15,0,EQ
  csel w0,w16,w0,EQ
  mov x14,x11
  mov x15,x12
  mov w16,w13
  mov x11,x1
  mov x12,x2
  mov w13,w0
104:
  str w13,[x9,NODE_B]
105:
  cbz x10,3f
  ldp w1,w4,[x10,NODE_A]
  ldr w2,[x9,NODE_A]
  cmp w1,w2
  b.NE 3f
  ldr w1,[x9,NODE_B]
  opt_node x1,x1
  ldrh w2,[x1,NODE_OP]
  mov w5,0
  cmp w2,OP_Sar+(REP_INT<<8)
  b.NE 11f
  // (i - d) >> k is (i >> k) - (d >> k) when d is aligned and
  // the lower bound rules out a negative input to the shift.
  opt_node x4,x4
  ldrh w3,[x4,NODE_OP]
  cmp w3,w2
  b.NE 3f
  ldp w4,w5,[x4,NODE_A]
  ldp w1,w6,[x1,NODE_A]
  cmp w5,w6
  b.NE 3f
  opt_node x6,x5
  ldrh w3,[x6,NODE_OP]
  cmp w3,SSAOP_CONST+(REP_INT<<8)
  b.NE 3f
  ldr d0,[x6,NODE_IMM]
  fcvtzs w5,d0
  opt_node x1,x1
  ldrh w2,[x1,NODE_OP]
11:
  sub w6,w2,OP_Add+(REP_INT<<8)
  cmp w6,1
  b.HI 3f
  ldp w2,w3,[x1,NODE_A]
  cmp w2,w4
  b.NE 3f
  opt_node x3,x3
  ldrh w4,[x3,NODE_OP]
  cmp w4,SSAOP_CONST+(REP_INT<<8)
  b.NE 3f
  ldr d0,[x3,NODE_IMM]
  fcvtzs w3,d0
  cmp w6,1
  b.NE 14f
  negs w3,w3
  b.VS 3f
14:
  ldrsh w4,[x10,NODE_BASE+2]
  tbnz w3,31,12f
  cbnz w5,3f
  tbnz w4,31,3f
  cmp w3,512
  b.HS 3f
  cmp w4,w3
  csel w4,w4,w3,HS
  b 13f
12:
  cmp w4,0
  b.GT 3f
  asr w6,w3,w5
  lsl w7,w6,w5
  cmp w7,w3
  b.NE 3f
  cmn w6,31
  b.LT 3f
  mov w3,w6
  cmp w4,w3
  csel w4,w4,w3,LT
13:
  strh w4,[x10,NODE_BASE+2]
  strh w3,[x9,NODE_BASE+2]
  ldr w2,[x10,NODE_B]
  str w2,[x9,NODE_B]
  str wzr,[x9,NODE_SNAP]
  opt_mark x8,NODE_CHECKED
  b 4f
2:
  mov x11,0
  mov x14,0
  mov x10,0
  b 4f
3:
  mov x10,x9
4:
  add x8,x8,1
  cmp x8,x28
  b.LS Lopt_step_node
Lopt_defer_shift:
  // Defer a shifted term until the last sum. Both adds have already
  // been proved exact or used only for their low bits, so the partial
  // sum can wrap. This shortens the path through a loop-carried input.
  mov x8,x28
1:
  opt_node x9,x8
  ldrb w0,[x9,NODE_OP]
  cmp w0,OP_Add
  b.NE 5f
  ldrb w0,[x9,NODE_FLAGS]
  tbz w0,6,5f
  ldrb w0,[x9,NODE_REP]
  cmp w0,REP_INT
  b.NE 5f
  ldp w1,w2,[x9,NODE_A]
  opt_node x1,x1
  ldrb w0,[x1,NODE_OP]
  cmp w0,OP_Add
  b.NE 5f
  ldrb w0,[x1,NODE_FLAGS]
  tbz w0,6,5f
  ldp w3,w4,[x1,NODE_A]
  opt_node x3,x3
  ldrb w0,[x3,NODE_OP]
  cmp w0,OP_Sar
  b.NE 5f
  ldp w5,w6,[x3,NODE_A]
  opt_node x6,x6
  ldrb w0,[x6,NODE_OP]
  cmp w0,SSAOP_CONST
  b.NE 5f
  ldrb w0,[x6,NODE_REP]
  cmp w0,REP_INT
  b.NE 5f
  ldr d0,[x6,NODE_IMM]
  fcvtzs w0,d0
  and w0,w0,31
  str w0,[x9,NODE_IMM]
  stp w4,w2,[x9,NODE_A]
  str w5,[x9,NODE_C]
  mov w0,SSAOP_SUM3
  strb w0,[x9,NODE_OP]
5:
  subs x8,x8,1
  b.NE 1b

  // All dense receivers can alias. Select a single layout only if every
  // load and store agrees, including those in inlined callees.
  str xzr,[CTX,OPT_ELEMENTS]
  ldr x0,[CTX,OPT_LOOP]
  cbz x0,Lopt_virtual
  ldr x0,[CTX,OPT_RESIZE]
  tbz x0,1,Lopt_virtual
  mov x8,x28
  mov w10,0
  mov w11,0
1:
  opt_node x9,x8
  ssa_require_element x9,4f
  ldr w1,[x9,NODE_IMM]
  cbnz w1,4f
  cbnz w0,2f
  ldrb w1,[x9,NODE_REP]
  cbz w1,Lopt_virtual
  orr w10,w10,w1
  b 4f
2:
  ldr w1,[x9,NODE_C]
  opt_node x1,x1
  ldrb w1,[x1,NODE_REP]
  cbz w1,Lopt_virtual
  cmp w1,REP_INT
  cinc w11,w11,NE
4:
  subs x8,x8,1
  b.NE 1b
  cmp w10,REP_FP
  b.HI Lopt_virtual
  b.EQ 3f
  cbnz w11,Lopt_virtual
3:
  str w10,[CTX,OPT_ELEMENTS]
  cbz w10,Lopt_virtual
  // Both the representation and the whole index range were checked at
  // entry. Empty snapshots let a last use share its induction register.
  mov x8,x28
6:
  opt_node x9,x8
  ssa_require_element x9,8f
  ldr w0,[x9,NODE_IMM]
  cbnz w0,8f
  ldrb w0,[x9,NODE_FLAGS]
  tbnz w0,7,8f
  tbnz w0,6,7f
  ldr w0,[x9,NODE_BASE]
  cbz w0,8f
7:
  str wzr,[x9,NODE_SNAP]
8:
  subs x8,x8,1
  b.NE 6b

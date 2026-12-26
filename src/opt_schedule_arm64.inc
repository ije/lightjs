// Convert id-order liveness into scheduled intervals. Update NODE_NEXT
// and recompute INTERVAL_END for the order that register allocation will see.
  // Post-increment often precedes a store at the old index. Sink
  // the proven step past that store so both indices share a register.
  ldr x8,[CTX,OPT_TRIP]
  cbz x8,8f
1:
  opt_node x9,x8
  ldr w8,[x9,NODE_NEXT]
  cbz w8,8f
  opt_node x10,x8
  ldrb w0,[x10,NODE_OP]
  cmp w0,OP_Inc
  b.NE 1b
  ldr w0,[x10,NODE_SNAP]
  cbnz w0,1b
  ldr w11,[x10,NODE_A]
  ssa_interval x0,x27,x11
  ldr w0,[x0,INTERVAL_MOVE]
  cmp w0,w8
  b.NE 1b
  ldr w12,[x10,NODE_NEXT]
  mov w13,w12
2:
  cbz w13,1b
  opt_node x14,x13
  ldr w0,[x14,NODE_SNAP]
  cbnz w0,1b
  ldp w1,w2,[x14,NODE_A]
  ldr w3,[x14,NODE_C]
  cmp w1,w8
  ccmp w2,w8,4,NE
  ccmp w3,w8,4,NE
  b.EQ 1b
  ldrb w0,[x14,NODE_OP]
  cmp w0,OP_SetKeyed
  b.EQ 3f
  sub w0,w0,OP_Add
  cmp w0,OP_Shr-OP_Add
  b.HI 1b
  ldr w13,[x14,NODE_NEXT]
  b 2b
3:
  cmp w2,w11
  b.NE 1b
  str w12,[x9,NODE_NEXT]
  ldr w0,[x14,NODE_NEXT]
  str w0,[x10,NODE_NEXT]
  str w8,[x14,NODE_NEXT]
8:
  // Check fixed receivers before the inner loop. A call, allocation
  // or shape transition could invalidate the field base.
  ldr x0,[CTX,OPT_NESTED]
  cbz x0,8f
  ldr x0,[CTX,OPT_AREA]
  ldr x1,[CTX,OPT_ADDING]
  orr x0,x0,x1
  ldr x1,[CTX,OPT_ALLOCS]
  orr x0,x0,x1
  cbnz x0,8f
  ldr x8,[CTX,OPT_HEAD]
1:
  opt_node x9,x8
  ldr w8,[x9,NODE_NEXT]
  cbz w8,8f
  opt_node x10,x8
  ldrb w0,[x10,NODE_OP]
  cmp w0,SSAOP_INNER
  b.NE 1b
  ldr w11,[x10,NODE_NEXT]
  cbz w11,8f
  // Use the first guard's snapshot to restart before any loop effects.
  mov x13,0
2:
  opt_node x12,x11
  ldrb w0,[x12,NODE_OP]
  cmp w0,SSAOP_REPEAT
  b.EQ 5f
  cmp w0,SSAOP_DYNOBJ
  mov w1,SSAOP_SHAPES
  ccmp w0,w1,4,NE
  b.NE 4f
  ldrb w0,[x12,NODE_FLAGS]
  tbnz w0,6,4f
  cbnz w13,21f
  ldr w13,[x12,NODE_SNAP]
  cbz w13,1b
21:
  ldr w0,[x12,NODE_A]
  cmp w0,w8
  b.HS 4f
  opt_node x0,x0
  ldrb w0,[x0,NODE_OP]
  cmp w0,OP_GetNamedOwn
  mov w1,SSAOP_AT
  ccmp w0,w1,4,NE
  b.NE 4f
  str w13,[x12,NODE_SNAP]
  str w11,[x9,NODE_NEXT]
  ldr w11,[x12,NODE_NEXT]
  str w11,[x10,NODE_NEXT]
  str w8,[x12,NODE_NEXT]
  mov x9,x12
  b 3f
4:
  cbz w13,1b
  mov x10,x12
  ldr w11,[x12,NODE_NEXT]
3:
  cbnz w11,2b
  b 8f
5:
  mov w8,w11
  b 1b
8:
  // Pair adjacent double fields with the same receiver and exit.
  // Cross only pure arithmetic and direct reads before allocation.
  ldr x8,[CTX,OPT_HEAD]
1:
  opt_node x9,x8
  ldrh w0,[x9,NODE_OP]
  cmp w0,OP_GetNamedOwn+(REP_FP<<8)
  b.NE 5f
  str wzr,[x9,NODE_BASE]
  ldrb w0,[x9,NODE_FLAGS]
  tbnz w0,6,5f
  ldr w1,[x9,NODE_IMM]
  cmp w1,63*8
  b.HI 5f
  ldr w11,[x9,NODE_SNAP]
  cbz w11,5f
  mov x10,x9
  mov w12,16
2:
  ldr w13,[x10,NODE_NEXT]
  cbz w13,5f
  opt_node x14,x13
  ldrb w0,[x14,NODE_OP]
  cbz w0,4f
  ldr w2,[x14,NODE_SNAP]
  cbnz w2,3f
  sub w2,w0,OP_Add
  cmp w2,OP_Shr-OP_Add
  b.LS 4f
  b 5f
3:
  cmp w2,w11
  b.NE 5f
  cmp w0,SSAOP_DYNOBJ
  b.EQ 4f
  cmp w0,SSAOP_SHAPES
  b.EQ 4f
  cmp w0,OP_GetNamedOwn
  b.NE 5f
  ldr w2,[x14,NODE_A]
  ldr w3,[x9,NODE_A]
  cmp w2,w3
  b.NE 4f
  ldrb w2,[x14,NODE_FLAGS]
  tbnz w2,6,5f
  ldr w2,[x14,NODE_IMM]
  subs w2,w2,w1
  cneg w2,w2,MI
  cmp w2,8
  ldrb w2,[x14,NODE_REP]
  ccmp w2,REP_FP,0,EQ
  b.NE 5f
  str w13,[x9,NODE_BASE]
  str wzr,[x14,NODE_BASE]
  ldr w1,[x14,NODE_NEXT]
  str w1,[x10,NODE_NEXT]
  ldr w1,[x9,NODE_NEXT]
  str w1,[x14,NODE_NEXT]
  str w13,[x9,NODE_NEXT]
  mov x9,x14
  b 5f
4:
  mov x10,x14
  subs w12,w12,1
  b.NE 2b
5:
  ldr w8,[x9,NODE_NEXT]
  cbnz w8,1b

// Compute last uses in scheduled order, including all exit edges.
  lsl x0,x28,2
  add x0,x0,USES_FIRST+4
  bl Ljit_alloc
  str x0,[CTX,OPT_USES]
  ldr x14,[CTX,OPT_CALL_MAP]
  mov w15,0
  mov w16,0
  ldr x8,[CTX,OPT_HEAD]
  mov x9,0
1:
  add x9,x9,1
  opt_node x10,x8
  ssa_interval x11,x27,x8
  str w9,[x11,INTERVAL_POS]
  ldrb w0,[x10,NODE_OP]
  str w15,[x14,x9,lsl 2]
  // A loop update can reuse its phi register after the last use.
  // Track the last non-arithmetic instruction to exclude other paths.
  cbz w0,11f
  sub w1,w0,OP_Add
  cmp w1,OP_Shr-OP_Add
  b.LS 11f
  cmp w0,SSAOP_EDGE
  b.NE 15f
  ldrb w1,[x10,NODE_FLAGS]
  tbz w1,6,15f
  ldr x1,[CTX,OPT_LOOP]
  cbnz x1,11f
  ldp w1,w2,[x10,NODE_A]
  cmp w1,w2
  b.HS 11f
  ssa_interval x3,x27,x1
  ssa_interval x4,x27,x2
  ldr w5,[x3,INTERVAL_END]
  ldr w6,[x4,INTERVAL_POS]
  cmp w6,w16
  ccmp w6,w5,0,HI
  b.LO 11f
  opt_node x3,x1
  opt_node x2,x2
  ldrb w5,[x2,NODE_REP]
  ldrb w6,[x3,NODE_REP]
  cmp w5,w6
  b.NE 11f
  ldr w5,[x2,NODE_SNAP]
  cbnz w5,11f
  str w1,[x4,INTERVAL_SPILL]
  b 11f
15:
  mov w16,w9
  cmp w0,SSAOP_REPEAT
  b.NE 12f
  // Values defined before the inner loop and used inside it must
  // survive the latch, including any calls after their last use.
  // Use scheduled order because guards can now precede their header.
  ldr w1,[x10,NODE_IMM]
  ssa_interval x2,x27,x1
  ldr w2,[x2,INTERVAL_POS]
  sub w6,w9,w2
  mov w7,w1
  ldr x1,[CTX,OPT_HEAD]
13:
  cmp w1,w7
  b.EQ 11f
  ldr x5,[CTX,OPT_USES]
  add x5,x5,x1,lsl 2
  ldr w4,[x5,USES_FIRST]
  cmp w4,w2
  csel w4,w9,w4,HS
  str w4,[x5,USES_FIRST]
  ssa_interval x3,x27,x1
  ldr w4,[x3,INTERVAL_END]
  cmp w4,w2
  b.LO 14f
  str w9,[x3,INTERVAL_END]
  // Avoid forced spills when the loop has fewer steps than registers.
  cmp w6,OPT_GP_COUNT
  b.LO 14f
  // A tagged field may stay live into the continuation. Its unused
  // call-mask slot records the last inner latch it crosses.
  opt_node x5,x1
  ldrh w5,[x5,NODE_OP]
  cmp w5,OP_GetNamedOwn+(REP_TAG<<8)
  b.NE 14f
  ldr x5,[CTX,OPT_MASKS]
  str x9,[x5,x1,lsl 3]
14:
  opt_node x1,x1
  ldr w1,[x1,NODE_NEXT]
  b 13b
12:
  cmp w0,OP_Call
  b.NE 11f
  ldrb w0,[x10,NODE_FLAGS]
  tbnz w0,7,11f
  mov w15,w9
11:
  mov x12,NODE_A
2:
  ldr w0,[x10,x12]
  cbz w0,3f
  ssa_set_end x1,x0,w9
  opt_real_use x0,w9
3:
  add x12,x12,4
  cmp x12,NODE_IMM
  b.LO 2b
  ldrb w12,[x10,NODE_OP]
  cmp w12,OP_GetKeyed
  mov w0,OP_SetKeyed
  ccmp w12,w0,4,NE
  b.NE 4f
  ldr w0,[x10,NODE_A]
  sub w0,w0,1
  ssa_set_end x1,x0,w9
  opt_real_use x0,w9
4:
  ldr w0,[x10,NODE_SNAP]
  cbz w0,6f
  mov w7,w9
  bl Lopt_snapshot_uses
6:
  ldr w8,[x10,NODE_NEXT]
  cbnz w8,1b
61:
  cmp x9,x28
  b.HS 62f
  add x9,x9,1
  str w15,[x14,x9,lsl 2]
  b 61b
62:
  mov x8,x28
7:
  ssa_interval x0,x27,x8
  ldr w1,[x0,INTERVAL_MOVE]
  cbz w1,8f
  opt_real_use x1,w28
  ssa_set_end x1,x1,w28
  ldr w2,[x1,INTERVAL_MOVE]
  cbz w2,8f
  ldr x2,[CTX,OPT_EXTRA]
  add x2,x2,8
  str x2,[CTX,OPT_EXTRA]
8:
  subs x8,x8,1
  b.NE 7b

  // Coalesce a back-edge move when the new value can overwrite the
  // previous one. An instruction that can exit still needs its inputs.
  mov x8,x28
1:
  ssa_interval x0,x27,x8
  ldr w1,[x0,INTERVAL_MOVE]
  cbz w1,5f
  ldr w2,[x0,INTERVAL_END]
  str w28,[x0,INTERVAL_END]
  ssa_interval x3,x27,x1
  ldr w4,[x3,INTERVAL_POS]
  cmp w2,w4
  b.HI 5f
  opt_node x4,x1
  opt_node x5,x8
  ldrb w6,[x4,NODE_REP]
  ldrb w7,[x5,NODE_REP]
  cmp w6,w7
  b.NE 5f
  ldrb w7,[x4,NODE_FLAGS]
  tbnz w7,0,5f
  ldrb w7,[x4,NODE_OP]
  cmp w7,OP_GetKeyed
  b.EQ 5f
  cmp w6,REP_FP
  b.EQ 4f
  ldr w7,[x4,NODE_SNAP]
  cbnz w7,5f
4:
  str w8,[x3,INTERVAL_SPILL]
5:
  subs x8,x8,1
  b.NE 1b

  // Numeric branches alone do not need the tag registers. A loop
  // with only arithmetic and checked elements can borrow all six.
  ldr x0,[CTX,OPT_MUTABLE]
  cbz x0,4f
  ldr x0,[CTX,OPT_LOOP]
  cbz x0,4f
  ldr x8,[CTX,OPT_BODY]
1:
  opt_node x8,x8
  ldr w8,[x8,NODE_NEXT]
  cbz x8,3f
  opt_node x0,x8
  ldrb w1,[x0,NODE_OP]
  cbz w1,1b
  cmp w1,OP_Binary
  mov w2,OP_AddAny
  ccmp w1,w2,4,NE
  b.EQ 4f
  sub w2,w1,OP_Add
  cmp w2,OP_Neg-OP_Add
  b.LS 1b
  cmp w1,SSAOP_JUMP
  b.EQ 1b
  cmp w1,SSAOP_LEAVE
  b.EQ 1b
  cmp w1,SSAOP_BOOL
  b.EQ 1b
  cmp w1,SSAOP_INT_BOOL
  mov w2,OP_ToNumeric
  ccmp w1,w2,4,NE
  b.EQ 1b
  cmp w1,SSAOP_SELECT
  b.EQ 1b
  cmp w1,SSAOP_FSELECT
  b.EQ 1b
  sub w2,w1,SSAOP_EDGE
  cmp w2,1
  b.LS 1b
  cmp w1,SSAOP_ELSE
  b.EQ 1b
  sub w2,w1,OP_GetKeyed
  cmp w2,1
  b.HI 4f
  ldr w1,[x0,NODE_IMM]
  cbnz w1,1b
  ldr w1,[CTX,OPT_ELEMENTS]
  cbnz w1,1b
  b 4f
3:
  str xzr,[CTX,OPT_MUTABLE]
4:
  // Count uses of each view pointer and length in its unused call-mask
  // slot. Reserve up to half the invariant registers for repeated uses.
  mov w17,0
  ldr x0,[CTX,OPT_BINDINGS]
  cbz x0,15f
  ldr x0,[CTX,OPT_MUTABLE]
  cbnz x0,15f
  ldr x8,[CTX,OPT_MASKS]
  ldr x9,[CTX,OPT_BODY]
  opt_node x9,x9
13:
  ldr w0,[x9,NODE_NEXT]
  cbz w0,15f
  opt_node x9,x0
  ldrb w0,[x9,NODE_OP]
  sub w0,w0,OP_GetKeyed
  cmp w0,1
  b.HI 13b
  ldr w0,[x9,NODE_A]
  add x1,x8,x0,lsl 3
  ldr w2,[x1]
  add w2,w2,1
  cmp w2,2
  cinc w17,w17,EQ
  str w2,[x1]
  ldrb w0,[x9,NODE_FLAGS]
  tbnz w0,6,13b
  ldrh w0,[x9,NODE_BASE]
  cbnz w0,13b
  ldur w2,[x1,-8]
  add w2,w2,1
  cmp w2,2
  cinc w17,w17,EQ
  stur w2,[x1,-8]
  b 13b
15:
  mov w0,4
  cmp w17,w0
  csel w17,w17,w0,LO

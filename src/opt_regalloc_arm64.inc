// Linear scan. x12-x17 and d26-d31 are scratch registers. Keep invariant
// values live across the back edge. The spill area is below the VM frame.
// Compiler x8 = id, x9 = register map, x10 = node, x11 = interval.
// Write NODE_REG and INTERVAL_SPILL in scheduled order. x17 carries the view budget.
Lopt_regalloc:
  ldr x8,[CTX,OPT_HEAD]
  add x9,CTX,1,lsl 12
  add x9,x9,OPT_REGS-4096
Lopt_alloc_node:
  opt_node x10,x8
  ssa_interval x11,x27,x8
  ldrb w12,[x10,NODE_REP]
  cmp w12,REP_NONE
  b.EQ Lopt_alloc_next
  // Keep branch-local values in registers. Only the arm that calls
  // out needs to save them. Space is shared by all calls in the frame.
  ldrb w0,[x10,NODE_OP]
  cmp w0,SSAOP_INTRINSIC
  b.NE 96f
  ldr w0,[x10,NODE_IMM]
  jit_is_libm w0,w1
  b.NE 91f
  // x30 can hold a live integer in loops with no JS calls.
  mov x0,1<<30
  b 97f
96:
  // The routines for BigInts keep the registers.
  ldr w1,[x10,NODE_IMM]
  ubfx w1,w1,16,1
  cmp w0,SSAOP_LOOKUP
  ccmp w1,0,4,EQ
  b.NE 91f
  cmp w0,OP_AddAny
  mov w1,SSAOP_LOOKUP
  ccmp w0,w1,4,NE
  mov x0,1<<30
  b.EQ 97f
  ldrb w0,[x10,NODE_OP]
  cmp w0,OP_Call
  b.NE 91f
  mov x0,0
  ldrb w1,[x10,NODE_FLAGS]
  tbnz w1,7,94f
97:
  ldr w13,[x11,INTERVAL_POS]
  mov x1,0
  mov x2,1
92:
  ldr w3,[x9,x1,lsl 2]
  lsl x4,x2,x1
  cmp w3,w13
  csel x4,x4,xzr,HI
  orr x0,x0,x4
  add x1,x1,1
  cmp x1,OPT_GP_COUNT
  b.NE 93f
  mov x1,32
93:
  cmp x1,58
  b.LO 92b
  fmov d0,x0
  cnt v0.8b,v0.8b
  addv b0,v0.8b
  umov w1,v0.b[0]
  lsl x1,x1,3
  ldr x2,[CTX,OPT_CALLBASE]
  cmp x1,x2
  csel x1,x1,x2,HI
  str x1,[CTX,OPT_CALLBASE]
94:
  ldr x1,[CTX,OPT_MASKS]
  str x0,[x1,x8,lsl 3]
91:
  ldr w1,[x11,INTERVAL_SPILL]
  cbz w1,10f
  ssa_interval x2,x27,x1
  ldr w2,[x2,INTERVAL_END]
  ldr w3,[x11,INTERVAL_END]
  cmp w2,w3
  b.LO 10f
  opt_node x1,x1
  ldrb w1,[x1,NODE_REG]
  cmp w1,NODE_REG_SPILL
  b.EQ 10f
  cmp w12,REP_FP
  b.EQ Lopt_assign_reg
  cmp w1,OPT_GP_COUNT
  b.HS Lopt_assign_reg
  // Two values share this register now.
  ldr x2,[CTX,OPT_USES]
  str wzr,[x2,x1,lsl 2]
  b Lopt_assign_reg
10:
  ldrb w1,[x10,NODE_OP]
  cmp w1,SSAOP_CONST
  b.NE 11f
  cbnz w12,101f
  ldr w1,[x11,INTERVAL_END]
  cbz w1,Lopt_drop_node
  b Lopt_remat_tag
101:
  cmp w12,REP_INT
  b.NE 11f
  mov w1,NODE_REG_INT
  b Lopt_assign_reg
11:
  ldr w13,[x11,INTERVAL_END]
  cbnz w13,2f
  ldrb w1,[x10,NODE_FLAGS]
  tbnz w1,2,12f
  ldrb w1,[x10,NODE_OP]
  cmp w1,SSAOP_SLOT
  b.EQ Lopt_drop_node
  cmp w1,SSAOP_CONST
  b.EQ Lopt_drop_node
12:
  // An unused result still writes its register.
  ldr w13,[x11,INTERVAL_POS]
  b 3f
2:
  ldrb w1,[x10,NODE_FLAGS]
  tbz w1,0,3f
  ldr x1,[CTX,OPT_BODY]
  ssa_interval x1,x27,x1
  ldr w1,[x1,INTERVAL_POS]
  cmp w13,w1
  b.LO 3f
  mov w13,w28
3:
  ldr w14,[x11,INTERVAL_POS]
  ldr x1,[CTX,OPT_CALL_MAP]
  ldr w1,[x1,x13,lsl 2]
  cmp w14,w1
  b.HS 90f
  ldr x1,[CTX,OPT_MUTABLE]
  cbz x1,42f
  ldrb w1,[x10,NODE_FLAGS]
  tbnz w1,0,42f
90:
  mov x15,x9
  mov w16,OPT_GP_COUNT
  cmp w12,REP_FP
  b.EQ 31f
  ldr x1,[CTX,OPT_MUTABLE]
  cbz x1,33f
  // A nested loop can reload this and the callee from the frame.
  ldr x1,[CTX,OPT_NESTED]
  cbz x1,34f
  ldrh w1,[x10,NODE_OP]
  cmp w1,SSAOP_SLOT+(REP_TAG<<8)
  b.NE 34f
  ldr x1,[x10,NODE_IMM]
  ldr x2,[CTX,JIT_NREGS]
  cmp x1,x2
  b.HI Lopt_remat_tag
34:
  // Prefer a stack home for long-lived fields over repeated spills
  // of the inner loop's checked receivers.
  ldrh w1,[x10,NODE_OP]
  cmp w1,OP_GetNamedOwn+(REP_TAG<<8)
  b.NE 4f
  ldr x1,[CTX,OPT_MASKS]
  ldr x1,[x1,x8,lsl 3]
  cbz w1,4f
  cmp w1,w13
  b.LO 43f
  b 4f
33:
  ldrb w1,[x10,NODE_FLAGS]
  tbnz w1,0,4f
  // In the body the array and object guards have already run. Reuse
  // their tag registers until a return or exit restores the constants.
  // Routines for BigInts need some of these registers.
  ldr x1,[CTX,OPT_BIGINTS]
  cbnz x1,4f
  mov w16,18
  b 4f
31:
  add x15,x9,128
  ldrb w0,[x10,NODE_OP]
  sub w0,w0,OP_Mul
  cmp w0,1
  b.HI 32f
  ldr w0,[x10,NODE_BASE]
  cbz w0,32f
  opt_node x0,x0
  ldrb w1,[x0,NODE_REP]
  cmp w1,REP_FP
  b.NE 32f
  ldrb w1,[x0,NODE_REG]
  cmp w1,26
  b.HS 32f
  ldr w2,[x15,x1,lsl 2]
  cmp w2,w14
  b.EQ 5f
32:
  mov w16,26
4:
  // Leave room for intermediates. Spilling an invariant costs one
  // load per use, spilling a result also needs a store on every trip.
  cmp w16,OPT_GP_COUNT
  b.NE 40f
  cmp w13,w28
  b.NE 40f
  ldrb w1,[x10,NODE_FLAGS]
  and w1,w1,NODE_PRE|NODE_PHI
  cmp w1,NODE_PRE
  b.NE 40f
  ldr x1,[CTX,OPT_LOOP]
  cbz x1,40f
  ldr x1,[CTX,OPT_TRIP]
  cbnz x1,40f
  mov w16,8
  cbz w17,40f
  ldr x1,[CTX,OPT_MASKS]
  ldr x1,[x1,x8,lsl 3]
  cmp w1,2
  b.HS 40f
  sub w16,w16,w17
40:
  // A load can overwrite its dead raw receiver.
  ldrb w1,[x10,NODE_OP]
  cmp w1,SSAOP_DATA
  b.EQ 401f
  cmp w1,OP_GetNamedOwn
  ccmp w12,REP_TAG,0,EQ
  b.NE 402f
  ldr w1,[x10,NODE_A]
  ssa_interval x1,x27,x1
  ldr w1,[x1,INTERVAL_END]
  cmp w1,w14
  b.NE 402f
401:
  add w14,w14,1
402:
  mov x1,0
41:
  ldr w2,[x15,x1,lsl 2]
  cmp w2,w14
  b.LO 5f
  add x1,x1,1
  cmp x1,x16
  b.LO 41b
42:
  // Constants and the frame's immutable this/callee homes survive calls.
  cbnz w12,43f
  ldrb w1,[x10,NODE_OP]
  cmp w1,SSAOP_CONST
  mov w2,SSAOP_ROOT
  ccmp w1,w2,4,NE
  b.EQ Lopt_remat_tag
  cmp w1,SSAOP_SLOT
  b.NE 43f
  ldr x1,[x10,NODE_IMM]
  ldr x2,[CTX,JIT_NREGS]
  cmp x1,x2
  b.HI Lopt_remat_tag
  // A parameter untouched by snapshots already has a stable spill home.
  ldr x2,[CTX,OPT_LOOP]
  ldr x3,[CTX,OPT_HANDLED]
  orr x2,x2,x3
  ldr x3,[CTX,JIT_CAPTURE]
  orr x2,x2,x3
  cbnz x2,43f
  ldr x2,[CTX,JIT_DESC]
  ldr x2,[x2,FNDESC_NPARAMS]
  cmp x1,x2
  b.HS 43f
  ldr w2,[x10,NODE_A]
  cbnz w2,43f
  ldrb w2,[x10,NODE_FLAGS]
  tbnz w2,1,43f
  ldr x2,[CTX,OPT_WRITTEN]
  lsr x2,x2,x1
  tbnz x2,0,43f
Lopt_remat_tag:
  mov w1,NODE_REG_TAG
  b Lopt_assign_reg
43:
  cmp w12,REP_FP
  b.NE Lopt_divide
430:
  // Assign stack homes with the same live intervals as registers.
  // Outgoing call arguments occupy the bottom of the frame.
  add x3,x9,256
  ldr x2,[CTX,OPT_AREA]
  ldr x4,[CTX,OPT_SPILLS]
431:
  cmp x2,x4
  b.HS 432f
  ldr w1,[x3,x2]
  cmp w1,w14
  b.LO 433f
  add x2,x2,8
  b 431b
432:
  cmp x2,2048
  b.HS Lopt_fail
  add x4,x2,8
  str x4,[CTX,OPT_SPILLS]
433:
  str w13,[x3,x2]
  str w2,[x11,INTERVAL_SPILL]
  mov w1,NODE_REG_SPILL
  b Lopt_assign_reg
5:
  str w13,[x15,x1,lsl 2]
  cmp w12,REP_FP
  b.EQ Lopt_assign_reg
  cmp w1,OPT_GP_COUNT
  b.LO Lopt_own_reg
  cmp w1,14
  b.LO 52f
  ldr x2,[CTX,OPT_SAVED]
  cmp x2,x1
  csel x2,x2,x1,HS
  str x2,[CTX,OPT_SAVED]
52:
  adr x2,Lopt_bank-OPT_GP_COUNT
  ldrb w1,[x2,x1]
Lopt_assign_reg:
  strb w1,[x10,NODE_REG]
  b Lopt_alloc_next

// Only values with one definition can have a second home on the stack.
Lopt_own_reg:
  bl Lopt_can_divide
  csel w0,w8,wzr,EQ
  ldr x2,[CTX,OPT_USES]
  str w0,[x2,x1,lsl 2]
  b Lopt_assign_reg

// Out: EQ if x10 can keep a register for its uses and a home for exits.
// Clobbers x0 and x2.
Lopt_can_divide:
  ldrb w0,[x10,NODE_FLAGS]
  tst w0,NODE_PRE|NODE_PHI
  b.NE 1f
  ldrb w0,[x10,NODE_OP]
  cmp w0,SSAOP_SELECT
  cset w0,EQ
  cmp w0,0
1:
  ret

// No register is free for the whole interval of x8. Most values only stay
// live for exits. Store those once and let the exits read them back.
Lopt_divide:
  ldr x0,[CTX,OPT_MUTABLE]
  cbz x0,430b
  ldrb w0,[x10,NODE_FLAGS]
  tbnz w0,0,430b
  ldr x4,[CTX,OPT_USES]
  add x3,x4,x8,lsl 2
  ldr w5,[x3,USES_FIRST]
  bl Lopt_can_divide
  csel w5,w5,w13,EQ
  cmp w5,w14
  b.LS 430b
  ldr x1,[CTX,OPT_CALL_MAP]
  ldr w1,[x1,x5,lsl 2]
  cmp w14,w1
  b.LO 430b
  mov x1,0
1:
  ldr w0,[x9,x1,lsl 2]
  cmp w0,w14
  b.LO 4f
  add x1,x1,1
  cmp x1,OPT_GP_COUNT
  b.LO 1b
  mov x1,0
2:
  ldr w3,[x4,x1,lsl 2]
  cbz w3,3f
  add x0,x4,x3,lsl 2
  ldr w0,[x0,USES_FIRST]
  cmp w0,w14
  b.LO 5f
3:
  add x1,x1,1
  cmp x1,OPT_GP_COUNT
  b.LO 2b
  b 430b
5:
  ssa_interval x0,x27,x3
  bl Lopt_home
4:
  str w5,[x9,x1,lsl 2]
  cmp w5,w13
  b.EQ Lopt_own_reg
  mov x0,x11
  mov x3,x8
  bl Lopt_home
  b Lopt_own_reg

// Give node x3 with interval x0 a stack home. Its register ends at the last
// real use, so an exit in a later trip of an inner loop does not read it.
// Clobbers x2, x3, x6, x7 and flags. Keeps x4 (OPT_USES) and x5.
Lopt_home:
  add x3,x4,x3,lsl 2
  ldr w3,[x3,USES_FIRST]
  ldr w7,[x0,INTERVAL_POS]
  cmp w3,w7
  csel w3,w3,w7,HI
  add x6,x9,256
  ldr x2,[CTX,OPT_AREA]
  stp x4,x5,[sp,-16]!
  ldr x4,[CTX,OPT_SPILLS]
1:
  cmp x2,x4
  b.HS 2f
  ldr w5,[x6,x2]
  cmp w5,w7
  b.LO 3f
  add x2,x2,8
  b 1b
2:
  cmp x2,2048
  b.HS Lopt_fail
  add x4,x2,8
  str x4,[CTX,OPT_SPILLS]
3:
  ldr w7,[x0,INTERVAL_END]
  str w7,[x6,x2]
  str w3,[x0,INTERVAL_END]
  orr w2,w2,1<<INTERVAL_HOME
  str w2,[x0,INTERVAL_SPILL]
  ldp x4,x5,[sp],16
  ret

Lopt_drop_node:
  strb wzr,[x10,NODE_OP]
Lopt_alloc_next:
  ldr w8,[x10,NODE_NEXT]
  cbnz w8,Lopt_alloc_node
  ldr x0,[CTX,OPT_CALLBASE]
  ldr x1,[CTX,OPT_SPILLS]
  str x1,[CTX,OPT_CALLBASE]
  add x1,x0,x1
  str x1,[CTX,OPT_SPILLS]
  b Lopt_emit
Lopt_bank:
  .byte 23,30,26,24,27,28
  .balign 4

// Snapshot w0 keeps plain values and the fields of virtual objects live
// through position w7. The frame markers carry no values. Updates INTERVAL_END,
// preserving x7-x28. Clobbers x0-x5 and flags.
Lopt_snapshot_uses:
  add x0,CTX,x0
  ldr w1,[x0,SNAP_COUNT]
1:
  cbz w1,4f
  ldp w2,w3,[x0,SNAP_ENTRIES]
  add x0,x0,8
  sub w1,w1,1
  tbnz w2,16,1b
  tbnz w2,17,2f
  ssa_set_end x3,x3,w7
  b 1b
2:
  add x3,CTX,x3
  ldr x4,[x3,8]
  cbz x4,1b
  add x3,x3,32
3:
  ldr w5,[x3],4
  cbz w5,31f
  ssa_set_end x5,x5,w7
31:
  subs x4,x4,1
  b.NE 3b
  b 1b
4:
  ret

// x9 = node, x8 = id. Scratch x0-x4, x6, x7 and flags.
.macro opt_fold_inputs
  // For (x >>> 0) < (y >>> 0) compare the low words directly.
  // Other uses and snapshots can still keep either conversion alive.
  ldrb w0,[x9,NODE_OP]
  cmp w0,SSAOP_INT_BOOL
  b.EQ 51f
  cmp w0,SSAOP_BOOL
  b.EQ 51f
  sub w0,w0,OP_TestLt
  cmp w0,OP_TestSne-OP_TestLt
  b.HI 52f
51:
  ldp w1,w2,[x9,NODE_A]
  opt_node x1,x1
  opt_node x2,x2
  ldrb w3,[x1,NODE_OP]
  ldrb w4,[x2,NODE_OP]
  cmp w3,OP_Shr
  ccmp w4,OP_Shr,0,EQ
  b.NE 52f
  ldr w3,[x1,NODE_B]
  ldr w4,[x2,NODE_B]
  cmp w3,w4
  b.NE 52f
  opt_node x3,x3
  ldrb w4,[x3,NODE_OP]
  cmp w4,SSAOP_CONST
  b.NE 52f
  ldr x4,[x3,NODE_IMM]
  cbnz x4,52f
  ldr w1,[x1,NODE_A]
  ldr w2,[x2,NODE_A]
  stp w1,w2,[x9,NODE_A]
  opt_mark x8,NODE_UNSIGNED
52:
.endm

// Additional pure nodes, conditional writes and merge edges. A live
// edge can still coalesce two selects before their intervals are final.
.macro opt_unused
  cmp w0,SSAOP_SELECT
  b.EQ Lssa_drop_unused
  cmp w0,SSAOP_EDGE
  b.NE 30f
  ldrb w1,[x9,NODE_FLAGS]
  tbnz w1,6,Lssa_live_inputs
  // Preserve the branch, but drop the value of an unused merge.
  ldp w1,w2,[x9,NODE_A]
  ssa_interval x3,x27,x1
  ldr w3,[x3,INTERVAL_END]
  cbnz w3,29f
  stp wzr,wzr,[x9,NODE_A]
  b Lssa_live_next
29:
  // The outer merge is reserved before either arm. Let an inner
  // merge write its register directly when this edge is the last use.
  cmp w1,w2
  b.HS Lssa_live_inputs
  ssa_interval x3,x27,x2
  ldr w4,[x3,INTERVAL_END]
  cbnz w4,Lssa_live_inputs
  opt_node x4,x1
  opt_node x5,x2
  ldrh w6,[x4,NODE_OP]
  ldrh w7,[x5,NODE_OP]
  uxtb w0,w6
  cmp w0,SSAOP_SELECT
  ccmp w7,w6,0,EQ
  b.NE Lssa_live_inputs
  // Exclude loop phis and selects with their own comparison.
  ldrb w6,[x4,NODE_FLAGS]
  ldrb w7,[x5,NODE_FLAGS]
  orr w6,w6,w7
  tbnz w6,6,Lssa_live_inputs
  ldr w6,[x4,NODE_A]
  ldr w7,[x5,NODE_A]
  orr w6,w6,w7
  cbnz w6,Lssa_live_inputs
  // Only the last arm falls through to this join. Earlier return
  // edges may have overlapping sources even with distinct last uses.
  mov x4,x9
291:
  ldr x5,[x4,NODE_IMM]
  cbnz x5,Lssa_live_inputs
  ldr w4,[x4,NODE_NEXT]
  opt_node x4,x4
  ldrb w5,[x4,NODE_OP]
  cmp w5,SSAOP_EDGE
  b.EQ 291b
  cmp w5,SSAOP_JOIN
  b.NE Lssa_live_inputs
  ldr x5,[x4,NODE_IMM]
  cmp x5,1
  b.LT Lssa_live_inputs
  sub x5,x1,x5
  cmp x5,DIAMOND_PHIS
  b.HS Lssa_live_inputs
  str w1,[x3,INTERVAL_SPILL]
  b Lssa_live_inputs
30:
  cmp w0,OP_New
  mov w1,OP_LocalClosure
  ccmp w0,w1,4,NE
  mov w1,SSAOP_SCOPE
  ccmp w0,w1,4,NE
  .irp op,OP_SuperBase,OP_NewContext,OP_ClosureIn,OP_LdaIn,OP_CloneArray,OP_BindNext,OP_BindRest
    mov w1,\op
    ccmp w0,w1,4,NE
  .endr
  b.EQ Lssa_drop_unused
  cmp w0,OP_StaIn
  b.NE 32f
  bl Lopt_context_unused
  b.EQ Lssa_drop_unused
  b Lssa_live_inputs
32:
  cmp w0,SSAOP_INIT
  b.NE 31f
  ldrb w1,[x9,NODE_FLAGS]
  tbnz w1,7,Lssa_drop_unused
  // A later use or snapshot keeps earlier writes and the allocation live.
  ldr w1,[x9,NODE_A]
  ssa_interval x2,x27,x1
  ldr w2,[x2,INTERVAL_END]
  cbnz w2,Lssa_live_inputs
  // So does an object that already holds this one.
  mov x2,x8
301:
  sub x2,x2,1
  cmp x2,x1
  b.LS Lssa_drop_unused
  opt_node x3,x2
  ldrb w4,[x3,NODE_OP]
  ldr w3,[x3,NODE_B]
  cmp w4,SSAOP_INIT
  mov w0,OP_StaIn
  ccmp w4,w0,4,NE
  ccmp w3,w1,0,EQ
  b.NE 301b
  b Lssa_live_inputs
31:
  cmp w0,SSAOP_LOOKUP
  b.NE 33f
  ldr w1,[x9,NODE_IMM]
  tbz w1,16,Lssa_live_inputs
  ldr w1,[x9,NODE_SNAP]
  cbz w1,Lssa_drop_unused
33:
  cmp w0,SSAOP_INT_BOOL
  b.EQ Lssa_drop_unused
  cmp w0,OP_ToNumeric
  b.EQ Lssa_drop_unused
  cmp w0,SSAOP_FSELECT
  b.EQ Lssa_drop_unused
  cmp w0,SSAOP_BOOL
  mov w1,SSAOP_ROOT
  ccmp w0,w1,4,NE
  b.EQ Lssa_drop_unused
.endm

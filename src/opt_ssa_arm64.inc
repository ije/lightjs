// w0 op, w1-w3 inputs, x4 immediate. Returns id and address in x0,x5.
// Copy OPT_SNAPSHOT into the node and record JIT_POS in OPT_BLAME[id].
// Keeps x1-x4 and the builder state registers. Clobbers x6, x7 and flags.
// Lopt_input, Lopt_unary and Lopt_binary zero the missing trailing operands.
// At OPT_LIMIT, Lopt_fail retries or abandons compilation.
Lopt_node:
  ssa_append x5,x6,w0
  str w1,[x6,NODE_A]
  stp w2,w3,[x6,NODE_B]
  str x4,[x6,NODE_IMM]
  ldr w7,[CTX,OPT_SNAPSHOT]
  str w7,[x6,NODE_SNAP]
  ldr x7,[CTX,OPT_BLAME]
  ldr w0,[CTX,JIT_POS]
  str w0,[x7,x5,lsl 2]
  ldr x7,[CTX,OPT_DEPTH]
  cbz x7,1f
  add x0,CTX,x7,lsl 2
  add x0,x0,OPT_CHAIN&0xf000
  ldr w7,[x0,OPT_CHAIN&0xfff]
  ldr x0,[CTX,OPT_DESC]
  ldr x0,[x0,FNDESC_CODE]
  sub x0,BCP,x0
1:
  stp x8,x9,[sp,-16]!
  ldr x8,[CTX,OPT_PLACES]
  add x8,x8,x5,lsl 3
  stp w0,w7,[x8]
  ldp x8,x9,[sp],16
  add x7,CTX,OPT_KEYS
  str xzr,[x7,x5,lsl 3]
  mov x0,x5
  mov x5,x6
  ret
// Name the property of field access x0, whose instruction is at BCP.
// Preserves x0 and x3-x30. Clobbers x1 and x2.
Lopt_name:
  stp x30,x0,[sp,-16]!
  bl Lopt_key
  ldp x30,x0,[sp],16
  mov x2,StrTag
  orr x1,x1,x2
  add x2,CTX,OPT_KEYS
  str x1,[x2,x0,lsl 3]
  ret
// Out: x1 = raw key of the field access at BCP, which can be a private one
// Clobbers: x2 and flags
Lopt_key:
  ldrh w2,[BCP]
  sub w2,w2,OP_GetPrivate
  cmp w2,OP_SetPrivate-OP_GetPrivate
  b.HI 1f
  ldur x1,[BCP,2+PRIVATE_SITE_NAME]
  private_text x1,x1,x2
  ret
1:
  ldr x1,[CTX,OPT_DESC]
  ldr x1,[x1,FNDESC_CONSTS]
  ldrh w2,[BCP,4]
  ldr x1,[x1,x2,lsl 3]
  and x1,x1,0xffffffffffff
  ret
Lopt_input:
  mov w1,0
Lopt_unary:
  mov w2,0
Lopt_binary:
  mov w3,0
  b Lopt_node

// Find the live registers of an inlined function, or scan it once per build.
// In:  x0 = descriptor
// Out: x1 = words per set, x2 = sets
// Clobbers: flags
// Preserves: all others
Lopt_live_sets:
  ldr x2,[CTX,OPT_LIVE]
1:
  cbz x2,2f
  ldr x1,[x2,LIVE_DESC]
  cmp x1,x0
  b.EQ 3f
  ldr x2,[x2,LIVE_NEXT]
  b 1b
3:
  ldp x1,x2,[x2,LIVE_WORDS]
  ret
2:
  stp x30,x0,[sp,-144]!
  stp x3,x4,[sp,16]
  stp x5,x6,[sp,32]
  stp x7,x8,[sp,48]
  stp x9,x10,[sp,64]
  stp x11,x12,[sp,80]
  stp x13,x14,[sp,96]
  stp x15,x16,[sp,112]
  str x17,[sp,128]
  bl Ljit_callee_live
  mov x4,x1
  mov x5,x2
  mov x0,LIVE_BYTES
  bl Ljit_alloc
  ldr x1,[CTX,OPT_LIVE]
  ldr x2,[sp,8]
  stp x1,x2,[x0,LIVE_NEXT]
  stp x4,x5,[x0,LIVE_WORDS]
  str x0,[CTX,OPT_LIVE]
  mov x1,x4
  mov x2,x5
  ldr x17,[sp,128]
  ldp x15,x16,[sp,112]
  ldp x13,x14,[sp,96]
  ldp x11,x12,[sp,80]
  ldp x9,x10,[sp,64]
  ldp x7,x8,[sp,48]
  ldp x5,x6,[sp,32]
  ldp x3,x4,[sp,16]
  ldp x30,x0,[sp],144
  ret

// In:  x0 = descriptor, x5 = register count, x7 = resume position
// Out: x12 = live set, x13 = count of registers to keep in any case
// Clobbers: x1, x2, x4 and flags
Lopt_frame_live:
  str x30,[sp,-16]!
  bl Lopt_live_sets
  ldr x30,[sp],16
  ldr x4,[x0,FNDESC_CODE]
  sub x4,x7,x4
  lsr x4,x4,1
  mul x4,x4,x1
  add x12,x2,x4,lsl 3
  // Arguments have no operand in OP_SuperForward, which only a default
  // constructor has. Other code can read them from the frame too.
  ldr x13,[x0,FNDESC_NPARAMS]
  ldr x4,[x0,FLAGS]
  tst x4,DEFAULT_CTOR
  csel x13,x13,x5,EQ
  ret

// Pure instructions can share an exit up to the next effect. Keep the
// failing instruction separate from the place where execution resumes.
// Reuse OPT_RESTART until the builder clears it (e.g. after a store).
// A completed call needs a new snapshot at its continuation.
// In:  BCP, STA, w24 = state of the function being built
// Out: x0 = OPT_SNAPSHOT = OPT_RESTART
// Clobbers: x1-x7 and flags, but only when there is no snapshot to share
// Preserves: all others
Lopt_checkpoint:
  ldr x0,[CTX,OPT_DEFER]
  cbnz x0,Lopt_checkpoint_deferred
  ldr x0,[CTX,OPT_RESTART]
  cbz x0,1f
  str x0,[CTX,OPT_SNAPSHOT]
  ret
1:
  // An exit cannot rebuild the arguments of an inlined function.
  ldr x0,[CTX,OPT_ARGS]
  cbnz x0,Lopt_fail
  stp x30,STA,[sp,-16]!
  ldr x0,[CTX,OPT_DEPTH]
  cbz x0,2f
  ldr x1,[CTX,OPT_FRAME]
  add x1,x1,x0,lsl 5
  ldur STA,[x1,-32]
2:
  ldr x0,[CTX,JIT_POS]
  bl Lopt_snapshot
  ldp x30,STA,[sp],16
  ldr x0,[CTX,OPT_SNAPSHOT]
  str x0,[CTX,OPT_RESTART]
  ldr x1,[CTX,OPT_DEPTH]
  cbz x1,6f
  // Walk the saved maps from the outermost call inward. All homes are
  // relative to the original frame. Only the last accumulator is live.
  stp x8,x9,[sp,-64]!
  stp x10,x11,[sp,16]
  stp x12,x13,[sp,32]
  str x30,[sp,48]
  mov x9,x1
  ldr x8,[CTX,OPT_FRAME]
  add x8,x8,x9,lsl 5
  mov x11,0
  add x0,CTX,x0
  ldr w1,[x0,SNAP_COUNT]
  ldr x3,[CTX,JIT_ARENA_PTR]
20:
  sub x8,x8,32
  ldr x2,[x8,8]
  ldrh w5,[x2]
  cmp w5,OP_GetNamed
  mov w4,OP_SetNamed
  ccmp w5,w4,4,NE
  b.NE 27f
  ldr x4,[x8,24]
  add x11,x11,x4
  add x11,x11,FRAME_BYTES/8
  mov w4,0
  b 28f
27:
  cmp w5,OP_SuperForward
  b.NE 29f
  // OP_SuperForward also puts its frame below that of the caller.
  ldr x4,[x8,24]
  add x11,x11,x4
  add x11,x11,FRAME_BYTES/8
  ldrh w4,[x2,4]
  b 28f
29:
  ldrsh x4,[x2,2]
  sub x11,x11,x4
  ldrh w4,[x2,4]
28:
  subs x9,x9,1
  b.EQ 21f
  ldp x10,x7,[x8,-32]
  ldur x5,[x8,-8]
  b 22f
21:
  mov x10,STA
  mov x7,BCP
  ldr x5,[CTX,OPT_NREGS]
22:
  cmp x4,x5
  b.LS 29f
  // Only a rest array reads arguments below the registers, and it is
  // complete here.
  ldr x4,[CTX,OPT_DESC]
  cbz x9,1f
  ldur x4,[x8,-16]
1:
  ldr x4,[x4,FNDESC_CODE]
  ldrh w4,[x4]
  cmp w4,OP_RestArgs
  b.NE Lopt_fail
29:
  stp x0,x1,[sp,-32]!
  str x2,[sp,16]
  ldr x0,[CTX,OPT_DESC]
  cbz x9,1f
  ldur x0,[x8,-16]
1:
  bl Lopt_frame_live
  // A class can get other code before an exit reads its descriptor.
  ldr x4,[x0,FLAGS]
  tst x4,IS_CLASS
  ldr x4,[x0,FNDESC_CONSTS]
  csel x4,x4,xzr,NE
  str x4,[x3,-8]!
  ldr x2,[sp,16]
  ldp x0,x1,[sp],32
  // Bit 0 of the resume position marks a frame entered through f.call.
  opt_forwarded x2,4
  cinc x7,x7,EQ
  str x7,[x3,-8]!
  sub x7,x3,CTX
  add x2,x0,x1,lsl 3
  orr w4,w11,SNAP_FRAME<<16
  stp w4,w7,[x2,SNAP_ENTRIES]
  add x1,x1,1
  // The object of a New is not an input that is live in the caller, and
  // f.call has another receiver and callee. So has an accessor.
  ldr x4,[x8,8]
  opt_forwarded x4,7
  b.EQ 25f
  ldrh w4,[x4]
  cmp w4,OP_GetNamed
  mov w6,OP_SetNamed
  ccmp w4,w6,4,NE
  mov w6,OP_SuperForward
  ccmp w4,w6,4,NE
  b.EQ 25f
  cmp w4,OP_New
  mov w6,OP_SuperNew
  ccmp w4,w6,4,NE
  b.NE 24f
  add x4,x5,1
  ldr w6,[x10,x4,lsl 2]
  b 26f
25:
  add x4,x5,2
  ldr w6,[x10,x4,lsl 2]
  sub w7,w11,2
  stp w7,w6,[x2,SNAP_ENTRIES+8]
  add x1,x1,1
  add x2,x2,8
  sub x4,x4,1
  ldr w6,[x10,x4,lsl 2]
26:
  sub w7,w11,1
  stp w7,w6,[x2,SNAP_ENTRIES+8]
  add x1,x1,1
24:
  add x4,x11,x5
  cmp x4,512
  b.HS Lopt_fail
  ldr x6,[CTX,JIT_NREGS]
  subs x4,x4,x6
  b.LS 23f
  ldr x6,[CTX,OPT_EXTRA]
  lsl x4,x4,3
  cmp x4,x6
  b.LS 23f
  str x4,[CTX,OPT_EXTRA]
23:
  mov x4,0
  cbz x5,41f
3:
  cmp x4,x13
  b.LO 31f
  // A dead temporary would keep the overflow check of a truncated sum.
  lsr x6,x4,6
  ldr x6,[x12,x6,lsl 3]
  lsr x6,x6,x4
  tbz x6,0,4f
31:
  ldr w6,[x10,x4,lsl 2]
  cbz w6,4f
  add x7,x11,x4
  add x7,x7,1
  add x2,x0,x1,lsl 3
  stp w7,w6,[x2,SNAP_ENTRIES]
  add x1,x1,1
4:
  add x4,x4,1
  cmp x4,x5
  b.LO 3b
41:
  cbnz x9,20b
  ldr x30,[sp,48]
  ldp x12,x13,[sp,32]
  ldp x10,x11,[sp,16]
  ldp x8,x9,[sp],64
  cbz x24,5f
  add x2,x0,x1,lsl 3
  stp wzr,w24,[x2,SNAP_ENTRIES]
  add x1,x1,1
5:
  str w1,[x0,SNAP_COUNT]
6:
  ret

// Record the state for a handler if the instruction at BCP throws. The
// handler gets the thrown value in the accumulator, so only its live register
// inputs need saving. Without a handler the state is only the position, which
// keeps the unwinder from using an older one. The frame of an inlined function
// does not exist, so its own handlers cannot run from here.
// Out: OPT_SNAPSHOT = state for the next node, or 0
// Clobbers: x0-x7 and flags. Preserves: all others
Lopt_throws:
  stp x30,STA,[sp,-16]!
  str xzr,[CTX,OPT_SNAPSHOT]
  ldr x1,[CTX,OPT_DESC]
  mov x2,BCP
  ldr x3,[CTX,OPT_DEPTH]
  ldr x4,[CTX,OPT_FRAME]
1:
  cbz x3,4f
  ldr x5,[x1,FNDESC_CODE]
  sub x2,x2,x5
  ldr x5,[x1,FNDESC_CONSTS]
  ldr x5,[x5,CODE_HDR_HANDLERS]
  cbz x5,3f
2:
  ldp w6,w7,[x5],12
  cmn w6,1
  b.EQ 3f
  cmp x2,x6
  ccmp x2,x7,2,HS
  b.HS 2b
  b Lopt_fail
3:
  ldp STA,x2,[x4]
  ldr x1,[x4,16]
  add x4,x4,32
  sub x3,x3,1
  b 1b
4:
  ldr x1,[CTX,JIT_TRY]
  cbz x1,5f
  ldr x0,[CTX,JIT_CODE]
  sub x0,x2,x0
  add x1,x1,x0,lsl 1
  ldr w2,[x1]
  ldr x1,[CTX,JIT_NREGS]
  cmp w2,0
  csel x1,x1,xzr,NE
  cbz w2,41f
  str x1,[CTX,OPT_HANDLED]
41:
  bl Lopt_snapshot_slots
5:
  ldp x30,STA,[sp],16
  ret

// x0 = resume offset. Record live ids from STA and w24 in the snapshot
// at CTX + OPT_SNAPSHOT. Both entries use x0-x7 as scratch.
Lopt_snapshot:
  ldr x1,[CTX,OPT_DEFER]
  cbz x1,1f
  mov x0,x1
Lopt_checkpoint_deferred:
  ldr x0,[x0,DEFER_SNAPSHOT]
  str x0,[CTX,OPT_SNAPSHOT]
  str x0,[CTX,OPT_RESTART]
  ret
1:
  ldr x1,[CTX,JIT_NREGS]
  add x1,x1,1
// The same for the slots below x1.
Lopt_snapshot_slots:
  stp x30,x0,[sp,-32]!
  str x1,[sp,16]
  ldr x0,[CTX,JIT_NREGS]
  add x0,x0,2
  ldr x1,[CTX,OPT_DEPTH]
  cbz x1,0f
  // Reserve the register maps, one acc and a marker, this, callee, constants
  // and PC per frame.
  add x0,x0,1
  ldr x2,[CTX,OPT_FRAME]
  ldr x3,[CTX,OPT_NREGS]
11:
  add x0,x0,x3
  add x0,x0,5
  ldr x3,[x2,24]
  add x2,x2,32
  subs x1,x1,1
  b.NE 11b
0:
  add x0,x0,1
  lsl x0,x0,3
  bl Ljit_alloc
  ldr x1,[CTX,OPT_COUNT]
  str x1,[x0],8
  sub x1,x0,CTX
  str x1,[CTX,OPT_SNAPSHOT]
  mov x4,x0
  ldr x2,[sp,8]
  str w2,[x4,SNAP_PC]
  mov x5,0
  mov x6,0
  ldr x7,[CTX,JIT_NREGS]
1:
  ldr x1,[sp,16]
  cmp x5,x1
  b.HS 4f
  mov x0,x5
  ldr x2,[sp,8]
  bl Ljit_live_at
  cbz w0,3f
  ldr w0,[STA,x5,lsl 2]
  cmp x5,x7
  csel w0,w24,w0,EQ
  cbz w0,Lopt_fail
  opt_node x1,x0
  ldrb w2,[x1,NODE_OP]
  cmp w2,SSAOP_SLOT
  b.NE 2f
  // A protected call may have replaced the input's original home.
  ldr x2,[CTX,OPT_HANDLED]
  cbnz x2,2f
  ldrb w2,[x1,NODE_FLAGS]
  tbnz w2,1,2f
  ldr x2,[x1,NODE_IMM]
  cmp x2,x5
  b.EQ 3f
2:
  add x1,x4,x6,lsl 3
  stp w5,w0,[x1,SNAP_ENTRIES]
  mov x2,1
  lsl x2,x2,x5
  ldr x3,[CTX,OPT_WRITTEN]
  orr x2,x2,x3
  str x2,[CTX,OPT_WRITTEN]
  add x6,x6,1
3:
  add x5,x5,1
  b 1b
4:
  str w6,[x4,SNAP_COUNT]
  ldr x30,[sp],32
  ret

// The graph uses all w2 cases that this site learned, so an exit there may
// come from older code. Repeated exits without a new case block a build.
// In: BCP = instruction, x9 = its IC_POLY_TRIED or IC_SET_TRIED word
// Clobbers: x5-x8, x10 and flags
Lopt_consume_site:
  ldr w10,[x9]
  and w5,w10,TRIED_AGAIN-1
  cmp w5,w2
  csel w10,w10,w2,EQ
  ldr x6,[CTX,OPT_DESC]
  ldr x5,[x6,FNDESC_CONSTS]
  ldr x5,[x5,CODE_HDR_NOSPEC]
  cbz x5,1f
  ldr x6,[x6,FNDESC_CODE]
  sub x6,BCP,x6
  lsr x7,x6,4
  ubfx x6,x6,1,3
  add x5,x5,x7,lsl 1
  ldrb w8,[x5]
  mov w7,1
  lsl w7,w7,w6
  tst w8,w7
  b.EQ 1f
  bic w8,w8,w7
  strb w8,[x5]
  add w6,w2,TRIED_LIMIT
  cmp w10,w6
  b.HS 1f
  add w10,w10,TRIED_AGAIN
1:
  str w10,[x9]
  ret

// Load a register operand, including this and the callee.
Lopt_operand:
  ldrsh x0,[BCP,2]
Lopt_slot:
  tbnz x0,63,1f
  cmp x0,2
  b.HI Lopt_fail
  ldr x7,[CTX,OPT_NREGS]
  add x0,x0,x7
  b 2f
1:
  mvn x0,x0
2:
  ldr w0,[STA,x0,lsl 2]
  cbz w0,Lopt_fail
  ret

// Bit 0 allows this bytecode in an inlinee, bit 1 in a region. Bit 4 marks a store.
.macro opt_inline id,len,fmt,acc,token,handler,inline
  op_check \id
  .byte \inline
.endm
Lopt_inline_ops:
  op_list opt_inline
.purgem opt_inline
  .balign 4

// Enter from the prepass with x0 = JIT_OPT (the entry slot). Allocate
// the id tables once per build. Lopt_rebuild starts with the same input.
Lopt_build:
  // The numeric tier is better than a graph with cold loops or many joins.
  bl Lnum_scan
  lsl w0,w0,1
  str x0,[CTX,OPT_STRAIGHT]
  str xzr,[CTX,OPT_COLD]
  str xzr,[CTX,OPT_SITES]
  str xzr,[CTX,OPT_NODEFER]
  ldr x0,[CTX,JIT_OPT]
#ifdef LJS_VM_OPT_DEBUG
  system(js_vm_opt_allow)
  cbz w0,Lopt_fail
  ldr x0,[CTX,JIT_OPT]
#endif
Lopt_rebuild:
  str xzr,[CTX,OPT_LIVE]
  str xzr,[CTX,OPT_DEFER]
  str xzr,[CTX,OPT_BIGINTS]
  str xzr,[CTX,OPT_GETTER]
  str xzr,[CTX,OPT_ACCESS]
  str xzr,[CTX,OPT_HANDLED]
  str xzr,[CTX,OPT_HAS]
  str xzr,[CTX,OPT_AT]
  ldr J,[CTX,JIT_OUT]
  str xzr,[CTX,OPT_NESTED]
  str xzr,[CTX,OPT_WRITTEN]
  str xzr,[CTX,OPT_DICTIONARY]
  str xzr,[CTX,OPT_DEBUGGED]
  str xzr,[CTX,OPT_CHILD]
  str xzr,[CTX,OPT_ARGS]
  str xzr,[CTX,OPT_RETURNS]
  str xzr,[CTX,OPT_FRESH]
  str xzr,[CTX,OPT_RETURNS+8]
  str xzr,[CTX,OPT_RETURNS+16]
  ldr x9,[CTX,JIT_DESC]
  str x9,[CTX,OPT_DESC]
  add x9,x9,FNDESC_JIT
  cmp x0,x9
  cset x9,NE
  str x9,[CTX,OPT_LOOP]
  cbnz x9,6f
  ldr x9,[CTX,JIT_LOOPS]
  cbz x9,6f
  mov x0,LOOP_BYTES
  bl Ljit_alloc
  // Start with the first of several loops. None may contain another.
  ldr x10,[x9,JIT_MARK_NEXT]
  cbz x10,62f
63:
  ldr x11,[x9,JIT_MARK_POS]
  ldr x12,[x10,JIT_MARK_END]
  cmp x12,x11
  b.HS Lopt_fail
  mov x9,x10
  ldr x10,[x9,JIT_MARK_NEXT]
  cbnz x10,63b
  ldr x10,[x9,JIT_MARK_POS]
  ldr x11,[x9,JIT_MARK_END]
  ldr x12,[CTX,JIT_CODE]
  add x10,x10,x12
  add x11,x11,x12
  b 4f
62:
  ldr x10,[x9,JIT_MARK_POS]
  ldr x11,[x9,JIT_MARK_END]
  ldr x12,[CTX,JIT_CODE]
  add x10,x10,x12
  add x11,x11,x12
  ldur x12,[x11,10]
  cbz x12,5f
  // Only a final loop returning a local or undefined can use the
  // terminal path. Keep the continuation in the graph otherwise.
  ldur w13,[x11,6]
  cbnz w13,4f
  ldrh w13,[x11,JMPLOOP_SIZE+2]
  cmp w13,OP_LdaUndefined
  b.NE 3f
  ldrh w13,[x11,JMPLOOP_SIZE+4]
  b 31f
3:
  cmp w13,OP_Ldar
  b.NE 4f
  ldrh w13,[x11,JMPLOOP_SIZE+6]
31:
  cmp w13,OP_Return
  b.EQ 5f
4:
  str x0,[CTX,OPT_NESTED]
  mov x12,0
5:
  str x12,[x0,LOOP_PHIS]
  stp x10,x11,[x0,LOOP_START]
  str x0,[CTX,OPT_CHILD]
6:
  ldr x9,[CTX,JIT_NREGS]
  str x9,[CTX,OPT_NREGS]
  cmp x9,128
  b.HI Lopt_fail
  // Wide regions can hold two normal graphs. Keep the smaller maps
  // inline so compiling a short function touches no extra pages.
  mov x4,1024
  add x1,CTX,0x2000
  add x2,CTX,0x4000
  add x3,CTX,0xa000
  ldr x5,[CTX,OPT_LOOP]
  ldr x0,[CTX,JIT_OPT]
  ldr x6,[CTX,JIT_END]
  cmp x5,0
  csel x0,x6,x0,EQ
  ldr x5,[CTX,JIT_CODE]
  sub x0,x0,x5
  ldr x5,[CTX,JIT_ENTRY]
  sub x0,x0,x5
  cmp x0,4096
  b.LS 61f
  mov x4,2048
  lsl x0,x4,4
  bl Ljit_alloc
  mov x1,x0
  add x2,x1,x4,lsl 2
  add x3,x2,x4,lsl 2
61:
  str x1,[CTX,OPT_BLAME]
  str x2,[CTX,OPT_CALL_MAP]
  str x3,[CTX,OPT_MASKS]
  str x4,[CTX,OPT_LIMIT]
  lsl x0,x4,3
  bl Ljit_alloc
  str x0,[CTX,OPT_PLACES]
  ldr x4,[CTX,OPT_LIMIT]
  mov x0,JIT_LOG
  add x0,x0,CTX
  mov w1,1
  str w1,[x0,LOG_FRAMES]
  lsl x0,x4,NODE_SHIFT
  bl Ljit_alloc
  mov x26,x0
  lsl x0,x4,INTERVAL_SHIFT
  bl Ljit_alloc
  mov x27,x0
  ldr x0,[CTX,JIT_NSLOTS]
  lsl x0,x0,2
  bl Ljit_alloc
  mov STA,x0
  ldr x9,[CTX,JIT_ENTRY]
  str x9,[CTX,JIT_DPOS]
  str x9,[CTX,JIT_POS]
  ldr x10,[CTX,JIT_CODE]
  add BCP,x10,x9
  bl Ljit_nospec
  cbz w0,71f
  // Guards before this loop failed. The builder keeps them inside.
  ldr x0,[CTX,OPT_LOOP]
  cbz x0,Lopt_fail
  ldrh w0,[BCP]
  opt_no_guess w0,w1
  b.NE Lopt_fail
71:
  ldr x9,[CTX,JIT_NREGS]
  mov x10,0
1:
  cmp x10,x9
  b.HI 2f
  b.EQ 3f
  mov x0,x10
  bl Ljit_live
  cbz w0,3f
2:
  mov x4,x10
  mov w0,SSAOP_SLOT
  bl Lopt_input
  mov w1,NODE_PRE
  strb w1,[x5,NODE_FLAGS]
  str w0,[STA,x10,lsl 2]
3:
  add x10,x10,1
  add x11,x9,2
  cmp x10,x11
  b.LS 1b
  ldr x9,[CTX,OPT_LOOP]
  mov x10,BCP
  ldr x11,[CTX,JIT_OPLEN]
  ldr x12,[CTX,JIT_OPT]
  ldr x13,[CTX,JIT_END]
  cmp x9,0
  csel x12,x12,x13,NE
  mov w13,0
  mov w14,0
  mov w15,0
7:
  cmp x10,x12
  b.HS 8f
  ldrh w0,[x10],2
  cmp w0,OP_GetNamed
  b.NE 78f
  sub x0,x10,2
  bl Lopt_accessor_at
  mov x1,x0
  mov w0,OP_GetNamed
  cbz x1,72f
  b 79f
78:
  cmp w0,OP_SetNamed
  b.NE 781f
  sub x0,x10,2
  ldr x1,[CTX,OPT_DESC]
  bl Lopt_setter_at
  mov x1,x0
  mov w0,OP_SetNamed
  cbz x1,72f
  b 79f
781:
  cmp w0,OP_Call
  mov w1,OP_GetNamedMega
  ccmp w0,w1,4,NE
  b.NE 70f
79:
  orr w13,w13,1
  b 72f
70:
  mov w1,OP_StaContext
  cmp w0,OP_New
  ccmp w0,w1,4,NE
  mov w1,OP_StaCell
  ccmp w0,w1,4,NE
  b.NE 71f
  mov w14,1
71:
  cmp w0,OP_PushContext
  b.NE 77f
  mov w13,3
  mov w14,1
77:
  cmp w0,OP_StaGlobal
  b.NE 75f
  orr w15,w15,2
75:
  sub w1,w0,OP_GetTyped
  cmp w1,2*SSA_TYPED_KINDS
  b.HS 76f
  orr w15,w15,1
76:
  cbnz x9,74f
  sub w1,w0,OP_JmpIfTrue
  cmp w1,1
  b.HI 74f
  orr w13,w13,2
74:
  cmp w0,OP_SetNamedPoly
  b.NE 73f
  mov w13,3
73:
  cmp w0,OP_SetNamedOwn
  mov w1,OP_SetNamedOutline
  ccmp w0,w1,4,NE
  b.NE 72f
  orr w13,w13,2
72:
  ldrb w1,[x11,x0]
  add x10,x10,x1
  b 7b
8:
  and w0,w13,1
  orr w14,w14,w0
  str x14,[CTX,OPT_CONTEXT]
  ldr x0,[CTX,OPT_RETRY]
  cmp x9,0
  ccmp w15,1,0,NE
  ccmp x0,0,0,EQ
  cset w15,EQ
  str x15,[CTX,OPT_BINDINGS]
  cmp x0,0
  ccmp w13,3,4,EQ
  cset x13,EQ
  ldr x0,[CTX,OPT_CHILD]
  cbz x0,81f
  ldr x0,[x0,LOOP_PHIS]
  // A terminal loop can hoist reads after checking its pure prefix.
  cmp x0,0
  cset w13,EQ
81:
  str x13,[CTX,OPT_MUTABLE]
  cbz x9,4f
  bl Ljit_acc_live
  cbnz w0,Lopt_fail
  ldr x9,[CTX,JIT_TARGETS]
  ldr x10,[CTX,JIT_ENTRY]
  lsr x10,x10,1
  ldr x0,[x9,x10,lsl 3]
  cbz x0,Lopt_fail
  // The loop list is ordered by latch. Start with the first child.
  ldr x9,[x0,JIT_MARK_NEXT]
  ldr x1,[x0,JIT_MARK_POS]
  ldr x2,[x0,JIT_MARK_END]
  mov x10,0
10:
  cbz x9,12f
  ldr x3,[x9,JIT_MARK_POS]
  cmp x3,x1
  b.LS 12f
  ldr x4,[x9,JIT_MARK_END]
  cmp x4,x2
  b.HS 11f
  mov x10,x9
11:
  ldr x9,[x9,JIT_MARK_NEXT]
  b 10b
12:
  cbz x10,13f
  str x0,[sp,-16]!
  mov x0,LOOP_BYTES
  bl Ljit_alloc
  ldr x1,[x10,JIT_MARK_POS]
  ldr x2,[x10,JIT_MARK_END]
  ldr x3,[CTX,JIT_CODE]
  add x1,x1,x3
  add x2,x2,x3
  stp x1,x2,[x0,LOOP_START]
  str x0,[CTX,OPT_CHILD]
  str x0,[CTX,OPT_NESTED]
  mov w1,1
  str x1,[CTX,OPT_MUTABLE]
  ldr x0,[sp],16
13:
  bl Ljit_assigned
  bl Lopt_assigned_step
  ldr x1,[CTX,OPT_COUNT]
1:
  opt_node x2,x1
  ldr x3,[x2,NODE_IMM]
  ldrb w4,[x0,x3]
  tbz w4,0,2f
  mov w4,NODE_PRE|NODE_PHI
  strb w4,[x2,NODE_FLAGS]
2:
  subs x1,x1,1
  b.NE 1b
4:
  mov w0,SSAOP_LABEL
  mov x4,0
  bl Lopt_input
  str x0,[CTX,OPT_BODY]
  mov x24,0

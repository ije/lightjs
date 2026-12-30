// Emit restores for the live slots of snapshot w0. Earlier heap stores
// remain visible. Return the resume offset in x12 and inline depth in x14.
// A zero snapshot selects JIT_ENTRY with no restores. Advances J, preserves
// x8-x9 and x19-x28 except J. Scratch x0-x7, x10-x11, x13, d0 and flags.
Lopt_materialize:
  stp x30,J,[sp,-32]!
  stp x8,x9,[sp,16]
  ldr x12,[CTX,JIT_ENTRY]
  mov x14,0
  cbz x0,4f
  add x10,CTX,x0
  ldr w11,[x10,SNAP_COUNT]
  ldr w12,[x10,SNAP_PC]
1:
  cbz w11,4f
  ldp w13,w0,[x10,SNAP_ENTRIES]
  tbz w13,16,11f
  add x8,CTX,x0
  uxth w13,w13
  opt_ins sub x17,x20,0
  orr w0,w0,w13,lsl 13
  str w0,[J],4
  ldr x2,[x8]
  mov w1,16
  bl Ljit_imm
  opt_emit str x16,[x17,FRAME_BCP]
  ldr x2,[x8,8]
  mov w1,16
  bl Ljit_imm
  opt_emit str x16,[x17,FRAME_CONSTS]
  add x14,x14,1
  b 3f
11:
  tbnz w13,17,5f
  mov w1,12
  bl Lopt_box
  mov w1,w0
13:
  cbz x14,12f
  cbz x13,2f
  opt_ins sub x17,x20,0
  orr w0,w0,w13,lsl 13
  str w0,[J],4
  mov w2,17
  mov w3,0
  opt_mem str x0,[x0]
  b 3f
12:
  ldr x2,[CTX,JIT_NREGS]
  cmp x13,x2
  b.EQ 2f
  mov w0,w13
  bl Ljit_homeoff
  mov w2,21
  opt_mem str x0,[x0]
  b 3f
2:
  mov w3,w1
  mov w1,23
  mov w2,0
  opt_rrr mov x0,x0
3:
  add x10,x10,8
  sub w11,w11,1
  b 1b
4:
  ldp x8,x9,[sp,16]
  ldr x30,[sp],32
  ret
5:
  // A shared object must have the same identity in every rebuilt frame.
  // Remember its first home relative to the outer frame for this stub.
  uxth w13,w13
  add x8,CTX,x0
  ldr x1,[sp,8]
  ldr x2,[x8,16]
  cmp x1,x2
  b.EQ 8f
  mov x2,x13
  cbnz x14,6f
  ldr x3,[CTX,JIT_NREGS]
  cmp x13,x3
  csinc x2,xzr,x13,EQ
6:
  stp x1,x2,[x8,16]
  ldr x0,[CTX,JIT_TRY]
  cbz x0,61f
  ldr x2,[CTX,JIT_CODE]
  add x2,x2,x12
  add x2,x2,2
  bl Ljit_throw_pc
61:
  ldr x2,[x8]
  str x10,[sp,-16]!
  bl Lopt_allocate
  ldr x10,[sp],16
  mov x9,0
  ldr x0,[x8,8]
  cbz x0,72f
7:
  add x0,x8,32
  ldr w0,[x0,x9,lsl 2]
  cbz w0,71f
  mov w1,12
  bl Lopt_box
  mov w1,w0
  mov w2,16
  add x3,x9,4
  lsl x3,x3,3
  opt_ins str x0,[x0]
  str x1,[sp,-16]!
  bl Ljit_heap_offset
  ldr x1,[sp],16
  ldr x2,[x8]
  ldr x2,[x2,56]
  lsl x3,x9,3
  bl Ljit_fact_exit
71:
  add x9,x9,1
  ldr x0,[x8,8]
  cmp x9,x0
  b.LO 7b
72:
  opt_emit mov x17,ObjTag
  opt_emit orr x16,x16,x17
  mov w1,16
  b 13b
8:
  ldr x2,[x8,24]
  mov w1,23
  cbz x2,13b
  opt_ins sub x16,x20,0
  orr w0,w0,w2,lsl 13
  str w0,[J],4
  opt_emit ldr x16,[x16]
  mov w1,16
  b 13b

// Direct call exit. x11 = return address, x12 = frame, x21 = frame base.
// Install the frame before restoring the snapshot. Clobbers x11-x15.
Lopt_leaf_frame:
  mov sp,x21
  add x11,x11,1
  stp x11,x20,[x12,FRAME_RETURN]
  mov x20,x12
  str x20,[x22,INTERP_TOP]
  ldr x13,[x20,FRAME_CALLEE]
  eor x13,x13,x28
  ldr x14,[x13,32]
  str x14,[x20,FRAME_CONTEXT]
  str xzr,[x20,FRAME_ARGS]
  ldr x13,[x13,8]
  ldr x14,[x13,FNDESC_NPARAMS]
  ldr x15,[x13,FNDESC_CONSTS]
  stp x14,x21,[x20,FRAME_ARGC]
  str x15,[x20,FRAME_CONSTS]
  ret

// Prepare an exit for the next instruction. w0 = snapshot, zero for a
// preheader guard. w1 = 1 for a branch, 2 for a range, 3 for a new kind,
// 4 for a loop input changing from a typed view to an array, 5 to refresh
// an epoch in the interpreter, 8 to retry a loop with dictionary reads,
// EXIT_COUNTED for a cold arm waiting for feedback, one more if none can help,
// EXIT_EXPIRED if the interpreter must renew a record.
// Writes JIT_STUB and cold code. Restores the main J and keeps STA, BCP,
// CTX and x24-x28. Treat x0-x17, d0 and flags as scratch.
Lopt_exit:
  stp x30,x1,[sp,-32]!
  str x0,[sp,16]
  bl Ljit_next_stub
  bl Ljit_cold_begin
  // Materialize the frame only when a direct call takes a side exit.
  ldr w0,[CTX,JIT_LEAF]
  cbz w0,12f
  tbnz w0,0,12f
  ldr x0,[sp,16]
  cbz x0,11f
  opt_emit cbz x11,.+16
  ldr x1,[CTX,JIT_FRAME]
  opt_ins add x12,x21,0
  orr w0,w0,w1,lsl 10
  str w0,[J],4
  mov w1,16
  adr x2,Lopt_leaf_frame
  bl Ljit_lit64
  opt_emit blr x16
  b 12f
11:
  ldr x1,[CTX,OPT_STACK]
  cbnz x1,13f
  opt_emit cbz x11,.+24
  b 14f
13:
  opt_emit cbz x11,.+28
  opt_ins add sp,sp,0
  orr w0,w0,w1,lsl 10
  str w0,[J],4
14:
  opt_emit mov x30,x11
  ldr x1,[CTX,JIT_FRAME]
  opt_ins add x11,x21,0
  orr w0,w0,w1,lsl 10
  str w0,[J],4
  ldr x1,[CTX,JIT_DESC]
  ldr x1,[x1,FNDESC_NPARAMS]
  opt_ins movz x10,0
  orr w0,w0,w1,lsl 5
  str w0,[J],4
  bl Ljit_construct_entry
  opt_emit br x16
12:
  // A loop ending in a plain return needs no continuation or frame copy.
  ldr x0,[sp,8]
  cmp x0,1
  b.NE 40f
  ldr x0,[sp,16]
  cbz x0,40f
  add x0,CTX,x0
  ldp w1,w2,[x0,SNAP_PC]
  ldr x3,[CTX,JIT_CODE]
  add x3,x3,x1
  ldrh w1,[x3]
  cmp w1,OP_LdaUndefined
  b.NE 41f
  ldrh w1,[x3,2]
  cmp w1,OP_Return
  b.NE 40f
  opt_emit mov x23,x25
  b 42f
41:
  cmp w1,OP_Ldar
  b.NE 40f
  ldrh w1,[x3,4]
  cmp w1,OP_Return
  ccmp w2,1,0,EQ
  b.NE 40f
  ldrsh w1,[x3,2]
  mvn w1,w1
  ldp w2,w0,[x0,SNAP_ENTRIES]
  cmp w1,w2
  b.NE 40f
  mov w1,12
  bl Lopt_box
  mov w3,w0
  mov w1,23
  mov w2,0
  opt_rrr mov x0,x0
42:
  opt_restore
  bl Ljit_return_acc
  b Lopt_exit_done
40:
  ldr x0,[sp,16]
  bl Lopt_materialize
  // Surplus arguments can put the incoming stack pointer below x21.
  ldr x1,[CTX,OPT_STACK]
  cbz x1,5f
  opt_ins add x16,sp,0
  orr w0,w0,w1,lsl 10
  str w0,[J],4
  ldr x0,[CTX,OPT_AREA]
  cbz x0,401f
  opt_emit str x16,[x20,FRAME_SP]
401:
  cbnz x14,5f
  opt_emit mov sp,x16
5:
  opt_restore
  // A collection can expire dictionary and constructor caches. Let the
  // baseline refresh them on this call while the optimized entry stays hot.
  ldr x0,[sp,16]
  cbnz x0,49f
  ldr x0,[CTX,OPT_LOOP]
  tbnz x0,0,49f
  bl Ljit_word
  opt_emit ldur x17,[x16,8-JIT_BLOCK_VALID]
  opt_emit cbz x17,.+20
  opt_emit ldr w15,[x17,JIT_BLOCK_VALID]
  opt_emit cbz w15,.+12
  opt_emit ldr x17,[x17,JIT_BLOCK_START]
  opt_emit br x17
49:
  mov w1,21
  ldr x2,[CTX,JIT_CODE]
  add x2,x2,x12
  bl Ljit_imm
  ldr x0,[sp,8]
  cmp x0,1
  b.EQ 7f
  cmp x0,EXIT_COUNTED
  b.HS 9f
  cmp x0,6
  b.EQ 47f
  cmp x0,5
  b.NE 48f
  cbnz x14,61f
46:
  opt_emit ldr x16,[x22,RT_DISPATCH]
  b 8f
47:
  // The debugger stops the code, so nothing is to blame.
  cbz x14,46b
  opt_emit mov x15,x21
  mov w1,21
  mov x2,x14
  bl Ljit_imm
  far_addr x2,Linterp_leave_inline
  mov w1,16
  bl Ljit_lit64
  b 8f
48:
  // On an empty loop, a hoisted guard can fail on an unused value,
  // e.g. a missing source buffer. Retry the test without retiring the
  // loop. Tagged inputs compare unordered and take the normal exit.
  tst x0,3
  b.NE 491f
  ldr x0,[sp,16]
  cbnz x0,491f
  ldr x0,[CTX,OPT_TRIP]
  cbz x0,491f
  opt_node x0,x0
  ldrb w11,[x0,NODE_OP]
  cmp w11,OP_TestGe
  b.EQ 491f
  ldp w0,w10,[x0,NODE_A]
  opt_node x0,x0
  opt_node x10,x10
  ldrb w1,[x0,NODE_OP]
  ldrb w2,[x10,NODE_OP]
  cmp w1,SSAOP_SLOT
  b.NE 491f
  cmp w2,SSAOP_SLOT
  b.NE 491f
  ldr x0,[x0,NODE_IMM]
  bl Ljit_homeoff
  ldr x4,[CTX,JIT_FRAME]
  opt_ins sub x16,x20,0
  orr w0,w0,w4,lsl 10
  str w0,[J],4
  mov w1,0
  mov w2,16
  opt_mem ldr d0,[x0]
  ldr x0,[x10,NODE_IMM]
  bl Ljit_homeoff
  mov w1,1
  mov w2,16
  opt_mem ldr d0,[x0]
  opt_emit fcmp d0,d1
  opt_ins b.LT .+12
  cmp w11,OP_TestLe
  b.NE 490f
  opt_ins b.LE .+12
490:
  str w0,[J],4
  opt_emit ldr x16,[x22,RT_LEAVE]
  opt_emit br x16
491:
  // Restore the baseline only if both entries survived the last call.
  bl Ljit_word
  ldr x0,[CTX,OPT_LOOP]
  tbz x0,0,50f
  // The next graph keeps the call of a failed inlined body out of line.
  ldr x0,[sp,8]
  orr x0,x0,x14
  cbz x0,50f
  opt_emit mov w17,OPT_LOOP_THRESHOLD
  b 51f
50:
  // Only a guard before the loop has no instruction to blame.
  ldr x0,[CTX,OPT_LOOP]
  cbz x0,502f
  ldr x0,[sp,16]
  orr x0,x0,x14
  cbnz x0,501f
  opt_emit mov w17,0
  b 51f
501:
  opt_emit mov w17,1
  b 51f
502:
  // A whole function counts to its next build, as its baseline may never miss often
  // enough for a new one. If a loop has code of its own, the hot part runs in that code.
  // The next build would replace it, with a call for each guess that failed.
  ldr x0,[CTX,JIT_LOOPS]
503:
  cbz x0,501b
  ldr x1,[x0,JIT_MARK_END]
  ldr x2,[CTX,JIT_CODE]
  add x1,x1,x2
  ldur x1,[x1,10]
  ldr x0,[x0,JIT_MARK_NEXT]
  cbz x1,503b
  opt_emit mov w17,0x7fffffff
51:
#ifdef LJS_VM_OPT_DEBUG
  opt_ins mov w13,0
  ldr x1,[sp,16]
  cbz x1,52f
  orr w0,w0,w23,lsl 5
52:
  str w0,[J],4
#endif
  opt_emit ldr x15,[x22,RT_RETIRE]
  opt_emit blr x15
  ldr x0,[CTX,OPT_LOOP]
  tbz x0,0,61f
  ldr x0,[sp,8]
  cmp x0,4
  b.EQ 612f
  cmp x0,8
  b.NE 601f
  opt_emit sub x15,x15,6
  b 602f
601:
  cmp x0,2
  b.NE 61f
  opt_emit sub x15,x15,8
602:
  opt_emit ldr x16,[x22,RT_BLAME]
  b 8f
61:
  // Generated x21 holds the resume PC. RESUME passes the outer Call
  // in x15 and depth in x21 to rebuild inline frames. Otherwise BLAME
  // marks a separate site in x15 and DEOPT marks the resume PC itself.
  cbz x14,611f
  opt_emit mov x15,x21
  mov w1,21
  mov x2,x14
  bl Ljit_imm
  opt_emit ldr x16,[x22,RT_RESUME]
  b 8f
611:
  ldr x0,[sp,16]
  cbz x0,613f
  opt_node x0,BCP
  ldrb w1,[x0,NODE_OP]
  ldrb w2,[x0,NODE_REP]
  sub w1,w1,OP_Add
  cmp w1,OP_Mul-OP_Add
  ccmp w2,REP_INT,0,LS
  b.NE 612f
  add x0,CTX,OPT_KEYS
  add x0,x0,BCP,lsl 3
  ldp w1,w2,[x0]
  cbz w2,612f
  stp x1,x2,[sp,-16]!
  add x2,x2,S
  mov w1,15
  bl Ljit_imm
  ldp x1,x2,[sp],16
  add x2,x1,S
  mov w1,17
  bl Ljit_imm
  far_addr x2,Linterp_blame_math
  mov w1,16
  bl Ljit_lit64
  opt_emit br x16
  b Lopt_exit_done
613:
  ldr x0,[CTX,OPT_LOOP]
  cbz x0,62f
  // A guard before the loop names no instruction. Do not give up the loop:
  // Linterp_retire limits how often it is built again.
  opt_emit ldr x16,[x22,RT_LEAVE]
  b 8f
612:
  ldr x1,[CTX,OPT_BLAME]
  ldr w1,[x1,BCP,lsl 2]
  cmp w1,w12
  b.EQ 62f
  ldr x2,[CTX,JIT_CODE]
  add x2,x2,x1
  mov w1,15
  bl Ljit_imm
  opt_emit ldr x16,[x22,RT_BLAME]
  b 8f
62:
  opt_emit ldr x16,[x22,RT_DEOPT]
  b 8f
7:
  // A cold inline arm can have stores before its first uncached read.
  cbnz x14,61b
  ldr x0,[CTX,OPT_LOOP]
  cbz x0,71f
  opt_emit ldr x16,[x22,RT_LEAVE]
  b 8f
71:
  mov w1,17
  far_addr x2,Linterp_leave_function
  bl Ljit_lit64
  bl Ljit_word
  opt_emit br x17
  b Lopt_exit_done
9:
  cbz x14,91f
  opt_emit mov x15,x21
  ldr x0,[sp,8]
  cmp x0,EXIT_COUNTED
  cset x2,EQ
  orr x2,x14,x2,lsl 31
  mov w1,21
  bl Ljit_imm
  far_addr x2,Linterp_cold_inline
  far_addr x3,Linterp_expired_inline
  b 92f
91:
  ldr x1,[CTX,OPT_BLAME]
  ldr w1,[x1,BCP,lsl 2]
  ldr x2,[CTX,JIT_CODE]
  add x2,x2,x1
  ldr x0,[sp,8]
  cmp x0,EXIT_COUNTED
  cinc x2,x2,EQ
  mov w1,15
  bl Ljit_imm
  far_addr x2,Linterp_cold_exit
  far_addr x3,Linterp_expired_exit
92:
  ldr x0,[sp,8]
  cmp x0,EXIT_EXPIRED
  csel x2,x3,x2,EQ
  mov w1,17
  bl Ljit_lit64
  bl Ljit_word
  opt_emit br x17
  b Lopt_exit_done
8:
  opt_emit br x16
Lopt_exit_done:
  bl Ljit_cold_end
  ldr x30,[sp],32
  ret


// An exit that rebuilds an object can run out of memory before the values
// of the frame are back. Keep the objects of a protected snapshot real.
// In: w0 = snapshot
// Clobbers: x0-x5 and flags
Lopt_keep_handled:
  ldr x1,[CTX,JIT_TRY]
  cbz x1,3f
  add x2,CTX,x0
  ldp w3,w4,[x2,SNAP_PC]
  add x1,x1,x3,lsl 1
  ldr w1,[x1]
  cbz w1,3f
1:
  cbz w4,3f
  sub w4,w4,1
  ldp w0,w1,[x2,SNAP_ENTRIES]
  add x2,x2,8
  tst w0,0xffff0000
  b.NE 1b
  opt_node x3,x1
  ldrb w0,[x3,NODE_OP]
  cmp w0,OP_New
  b.NE 1b
  ldrb w0,[x3,NODE_FLAGS]
  orr w0,w0,NODE_WRITTEN
  strb w0,[x3,NODE_FLAGS]
  b 1b
3:
  ret

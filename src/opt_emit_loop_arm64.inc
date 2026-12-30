// Lower the loop header, then record the backedge target in OPT_BODY.
Lopt_label:
  ldr x10,[CTX,OPT_TRIP]
  cbnz x10,10f
  // A typed view can change its contents without changing its bounds.
  // Check invariant indices once, before the first trip.
  ldr x0,[CTX,OPT_LOOP]
  cbz x0,Lopt_loop_registers
  ldr x0,[CTX,JIT_OPT]
  ldr x1,[CTX,JIT_CODE]
  sub x0,x0,x1
  sub x0,x0,8
  str x0,[CTX,JIT_DPOS]
  bl Ljit_nospec
  cbnz w0,Lopt_loop_registers
  mov x11,0
  mov x10,STA
11:
  ldr w0,[x10,NODE_NEXT]
  cbz w0,Lopt_loop_registers
  opt_node x10,x0
  ldrb w1,[x10,NODE_OP]
  sub w1,w1,OP_GetKeyed
  cmp w1,1
  b.HI 11b
  ldr w1,[x10,NODE_IMM]
  cbz w1,11b
  ldr w1,[x10,NODE_BASE]
  cbnz w1,11b
  ldrb w1,[x10,NODE_FLAGS]
  tbnz w1,6,11b
  ldr w12,[x10,NODE_B]
  opt_node x1,x12
  // An invariant mask bounds every index. A negative mask fails
  // the unsigned comparison against the view length.
  ldrh w2,[x1,NODE_OP]
  cmp w2,OP_BitAnd+(REP_INT<<8)
  b.NE 111f
  ldr w12,[x1,NODE_B]
  opt_node x1,x12
111:
  ldrb w2,[x1,NODE_REP]
  cmp w2,REP_INT
  b.NE 11b
  ldrb w2,[x1,NODE_FLAGS]
  and w2,w2,NODE_PRE|NODE_PHI
  cmp w2,NODE_PRE
  b.NE 11b
  opt_mark x0,NODE_CHECKED
  // The call map is no longer needed. Record the last checked
  // view per index with the high bit set to distinguish its id.
  ldr w1,[x10,NODE_A]
  orr w1,w1,0x80000000
  ldr x3,[CTX,OPT_CALL_MAP]
  ldr w4,[x3,x12,lsl 2]
  cmp w1,w4
  b.EQ 11b
  str w1,[x3,x12,lsl 2]
  cbnz x11,12f
  mov x0,0
  mov x1,2
  stp x10,x12,[sp,-16]!
  bl Lopt_exit
  ldp x10,x12,[sp],16
  mov x11,1
12:
  mov w0,w12
  mov w1,13
  bl Lopt_src
  mov w12,w0
  ldr w0,[x10,NODE_A]
  sub w0,w0,1
  mov w1,14
  bl Lopt_src
  mov w3,w0
  mov w2,w12
  mov w1,0
  opt_rrr cmp w0,w0
  opt_guard HS
  b 11b
10:
  mov x0,0
  mov x1,2
  bl Lopt_exit
  ldr x10,[CTX,OPT_TRIP]
  opt_node x10,x10
  ldrb w11,[x10,NODE_OP]
  ldr w0,[x10,NODE_A]
  cmp w11,OP_TestGe
  b.NE 1f
  opt_node x0,x0
  ldr w0,[x0,NODE_A]
  mov w1,12
  bl Lopt_src
  mov w3,w0
  mov w1,17
  mov w2,0
  opt_rrr mov w0,w0
  // The first decrement can overflow. Later ones follow a nonnegative
  // test, so they can set the branch flags directly.
  opt_emit subs w16,w17,1
  opt_guard VS
  mov x14,J
  opt_emit b.LT .
  b 3f
1:
  mov w1,12
  bl Lopt_src
  mov w12,w0
  ldr w0,[x10,NODE_B]
  mov w1,13
  bl Lopt_src
  mov w2,w0
  cmp w11,OP_TestLe
  b.NE 12f
  // An inclusive loop also increments on the last iteration.
  mov w1,31
  mov w3,0
  opt_rrr adds w0,w0,1
  opt_guard VS
  ldr w0,[x10,NODE_B]
  mov w1,13
  bl Lopt_src
  mov w2,w0
12:
  mov w1,17
  mov w3,w12
  opt_rrr subs w0,w0,w0
  mov x14,J
  cmp w11,OP_TestLe
  b.NE 11f
  opt_emit b.LT .
  opt_emit add w17,w17,1
  b 2f
11:
  opt_emit b.LE .
2:
  opt_emit cmp w17,0
  opt_guard LE
3:
  ldr w0,[x10,NODE_NEXT]
  cbz w0,5f
  opt_node x10,x0
  ldrb w0,[x10,NODE_OP]
  sub w0,w0,OP_GetKeyed
  cmp w0,1
  b.HI 3b
  ldrh w0,[x10,NODE_BASE]
  cbz w0,3b
  mov w1,12
  bl Lopt_src
  mov w12,w0
  ldrsh w11,[x10,NODE_BASE+2]
  cbz w11,31f
  // With a negative displacement the array limit does not protect the
  // induction variable itself from overflow at the latch.
  tbz w11,31,30f
  mov w1,31
  mov w2,w12
  mov w3,17
  opt_rrr adds w0,w0,w0
  opt_guard VS
30:
  opt_ins adds w16,w0,0
  cmp w11,0
  cneg w1,w11,LT
  orr w0,w0,w1,lsl 10
  tbz w11,31,32f
  eor w0,w0,0x40000000
32:
  orr w0,w0,w12,lsl 5
  str w0,[J],4
  opt_guard VS
  mov w12,16
31:
  // The length is a nonnegative int32. A negative start zero-extends
  // above that limit, and the final index cannot wrap in 64 bits.
  mov w2,17
  mov w1,16
  mov w3,w12
  opt_rrr add x0,x0,w0,uxtw
  ldr w0,[x10,NODE_A]
  sub w0,w0,1
  mov w1,13
  bl Lopt_src
  mov w3,w0
  mov w2,16
  mov w1,0
  opt_rrr cmp x0,x0
  opt_guard HI
  b 3b
5:
  // Copy whole 64-byte blocks. Leave at least one scalar iteration for
  // normal loop exits. Forward overlap can feed a write into a later read.
  ldr x10,[CTX,OPT_COPY]
  cbz x10,6f
  ldr w9,[x10,NODE_IMM]
  cmp w9,4
  cset w1,HS
  cmp w9,6
  cinc w9,w1,HS
  ldr w8,[x10,NODE_B]
  opt_node x8,x8
  ldrb w8,[x8,NODE_REG]
  .irp target,12,13
    ldr w0,[x10,NODE_A]
    mov w1,\target
    bl Lopt_src
    mov w2,w0
    mov w3,w8
    mov w1,\target
    opt_ins add x0,x0,w0,uxtw
    orr w0,w0,w9,lsl 10
    bl Ljit_put
    ldr w10,[x10,NODE_NEXT]
    opt_node x10,x10
  .endr
  mov w3,w8
  mov w1,14
  mov w2,0
  opt_rrr mov w0,w0
  mov w1,15
  mov w2,64
  lsr w2,w2,w9
  bl Ljit_imm
  opt_emit sub x16,x13,x12
  opt_ins cmp x16,x17
  orr w0,w0,w9,lsl 10
  str w0,[J],4
  output_begin
  b.LO 52f
  cmp w17,w15
  b.LS 52f
51:
  ldp q30,q31,[x12],32
  stp q30,q31,[x13],32
  ldp q30,q31,[x12],32
  stp q30,q31,[x13],32
  add w14,w14,w15
  sub w17,w17,w15
  cmp w17,w15
  b.HI 51b
52:
  output_end
  mov w1,w8
  mov w2,0
  mov w3,14
  opt_rrr mov w0,w0
6:
  mov x0,x14
  bl Ljit_patch
  // Skip a finite loop with no live outputs. The entry guards prove
  // that typed loads are in bounds and arithmetic cannot invoke user
  // code. Overflow can only change a discarded numeric result.
  ldr x8,[CTX,OPT_TRIP]
  opt_node x8,x8
  ldrb w0,[x8,NODE_OP]
  cmp w0,OP_TestLt
  b.NE Lopt_loop_registers
  ldr w0,[x8,NODE_SNAP]
  cbz w0,Lopt_loop_registers
  add x0,CTX,x0
  ldr w1,[x0,SNAP_COUNT]
  cbnz w1,Lopt_loop_registers
  ldr w9,[x8,NODE_A]
  mov x10,x8
61:
  ldr w0,[x10,NODE_NEXT]
  cbz w0,Lopt_loop_registers
  opt_node x10,x0
  ldrb w1,[x10,NODE_OP]
  cmp w1,SSAOP_JUMP
  b.EQ 64f
  cmp w1,OP_GetKeyed
  b.NE 62f
  ldrb w1,[x10,NODE_FLAGS]
  tbnz w1,6,Lopt_loop_registers
  ldp w1,w2,[x10,NODE_IMM]
  cbz w1,Lopt_loop_registers
  cmp w2,w9
  b.NE Lopt_loop_registers
  b 61b
62:
  sub w0,w1,OP_Add
  cmp w0,OP_Shr-OP_Add
  b.LS 63f
  sub w0,w1,OP_Inc
  cmp w0,OP_Neg-OP_Inc
  b.HI Lopt_loop_registers
63:
  ldp w1,w2,[x10,NODE_A]
  opt_node x1,x1
  ldrb w0,[x1,NODE_REP]
  sub w0,w0,REP_INT
  cmp w0,REP_FP-REP_INT
  b.HI Lopt_loop_registers
  cbz w2,61b
  opt_node x2,x2
  ldrb w0,[x2,NODE_REP]
  sub w0,w0,REP_INT
  cmp w0,REP_FP-REP_INT
  b.LS 61b
  b Lopt_loop_registers
64:
  ldr w0,[x8,NODE_SNAP]
  mov w1,1
  bl Lopt_exit
  opt_ins b .
  bl Ljit_bcold
  b Lopt_finish
Lopt_loop_registers:
  // Calls need the register masks and can overwrite hoisted shapes.
  ldr x0,[CTX,OPT_SPILLS]
  ldr x1,[CTX,OPT_CALLBASE]
  cmp x0,x1
  b.NE 27f
  // The guards needed their tag registers until now. Move the most
  // frequently used spilled view pointers and lengths into any that
  // remain free for the entire loop.
  cbz x0,19f
  ldr x0,[CTX,OPT_BINDINGS]
  cbz x0,19f
  ldr x0,[CTX,OPT_MUTABLE]
  cbnz x0,19f
  ldr x8,[CTX,OPT_MASKS]
15:
  add x9,CTX,4096
  add x9,x9,OPT_REGS-4096
  mov x10,12
16:
  ldr w0,[x9,x10,lsl 2]
  cbnz w0,18f
  ldr x11,[CTX,OPT_COUNT]
  mov w12,1
  mov x13,0
17:
  ldr x0,[x8,x11,lsl 3]
  cmp w0,w12
  b.LS 171f
  opt_node x1,x11
  ldrb w2,[x1,NODE_OP]
  sub w2,w2,SSAOP_LENGTH
  cmp w2,1
  b.HI 171f
  ldrb w2,[x1,NODE_REG]
  cmp w2,NODE_REG_SPILL
  csel w12,w0,w12,EQ
  csel x13,x11,x13,EQ
171:
  subs x11,x11,1
  b.NE 17b
  cbz x13,19f
  adr x1,Lopt_bank-OPT_GP_COUNT
  ldrb w1,[x1,x10]
  opt_node x2,x13
  strb w1,[x2,NODE_REG]
  str w10,[x9,x10,lsl 2]
  ssa_interval x2,x27,x13
  ldr w3,[x2,INTERVAL_SPILL]
  mov w2,31
  opt_mem ldr x0,[x0]
  cmp x10,14
  b.LO 18f
  str x10,[CTX,OPT_SAVED]
18:
  add x10,x10,1
  cmp x10,18
  b.LO 16b
19:
  // Load shapes and prototypes once when the loop has no calls and
  // enough free registers. Leave the scratch bank to the guards.
  ldr x0,[CTX,OPT_LOOP]
  cbz x0,27f
  ldr x0,[CTX,OPT_AREA]
  cbnz x0,27f
  mov x8,STA
21:
  ldr w9,[x8,NODE_NEXT]
  cbz w9,27f
  opt_node x8,x9
  ldrb w10,[x8,NODE_OP]
  cmp w10,SSAOP_DYNOBJ
  mov w0,SSAOP_CASE
  ccmp w10,w0,4,NE
  b.NE 21b
  ldr x2,[x8,NODE_IMM]
  bl Lopt_shape_reg
  cmp w1,15
  b.EQ 27f
  cmp w10,SSAOP_CASE
  b.NE 21b
  add x2,CTX,OPT_KEYS
  ldr x2,[x2,x9,lsl 3]
  bl Lopt_shape_reg
  cmp w1,15
  b.NE 21b
27:
  // Turn an array-only induction variable into a pointer. Each use
  // addresses the same checked element and the last one advances it.
  ldr x8,[CTX,OPT_TRIP]
  cbz x8,Lopt_loop_body
  ldr w0,[CTX,OPT_ELEMENTS]
  cmp w0,REP_INT
  b.NE Lopt_loop_body
  ldr x0,[CTX,OPT_AREA]
  cbnz x0,Lopt_loop_body
  ldr x9,[CTX,OPT_HEAD]
Lopt_loop_scan:
  opt_node x10,x9
  cmp x10,STA
  b.EQ Lopt_loop_body
  ldrh w0,[x10,NODE_OP]
  cmp w0,SSAOP_SLOT+(REP_INT<<8)
  b.NE Lopt_loop_next
  ldrb w0,[x10,NODE_FLAGS]
  tbz w0,1,Lopt_loop_next
  ldrb w0,[x10,NODE_REG]
  cmp w0,12
  b.HS Lopt_loop_next
  ssa_interval x11,x27,x9
  ldr w12,[x11,INTERVAL_MOVE]
  cbz w12,Lopt_loop_next
  opt_node x13,x12
  ldrh w0,[x13,NODE_OP]
  cmp w0,OP_Inc+(REP_INT<<8)
  b.NE Lopt_loop_next
  ldr w0,[x13,NODE_A]
  cmp w0,w9
  b.NE Lopt_loop_next
  ldr w0,[x13,NODE_SNAP]
  cbnz w0,Lopt_loop_next
  mov x14,0
  mov x15,0
  // Neither value may feed another phi.
  ldr x7,[CTX,OPT_COUNT]
31:
  cmp w7,w9
  b.EQ 32f
  ssa_interval x5,x27,x7
  ldr w0,[x5,INTERVAL_MOVE]
  cmp w0,w9
  ccmp w0,w12,4,NE
  b.EQ Lopt_loop_next
32:
  subs x7,x7,1
  b.NE 31b
  mov x6,STA
35:
  ldr w7,[x6,NODE_NEXT]
  cbz w7,37f
  opt_node x6,x7
  cmp x6,x13
  b.EQ 35b
  ldrb w0,[x6,NODE_OP]
  cbz w0,35b
  ldp w1,w2,[x6,NODE_A]
  ldr w3,[x6,NODE_C]
  cmp w1,w9
  ccmp w3,w9,4,NE
  ccmp w1,w12,4,NE
  ccmp w2,w12,4,NE
  ccmp w3,w12,4,NE
  b.EQ Lopt_loop_next
  cmp w2,w9
  b.EQ 36f
  cmp w7,w8
  b.EQ 35b
  cmp w0,SSAOP_JUMP
  b.EQ 35b
  cmp w0,SSAOP_SUM3
  b.EQ 35b
  sub w1,w0,OP_Add
  cmp w1,OP_Shr-OP_Add
  b.LS 35b
  sub w1,w0,OP_Inc
  cmp w1,1
  b.LS 35b
  sub w1,w0,OP_GetKeyed
  cmp w1,1
  b.LS 35b
  b Lopt_loop_body
36:
  sub w2,w0,OP_GetKeyed
  cmp w2,1
  b.HI Lopt_loop_next
  ldr w2,[x6,NODE_IMM]
  cbnz w2,Lopt_loop_next
  ldr w2,[x6,NODE_SNAP]
  cbnz w2,Lopt_loop_next
  ldrb w2,[x6,NODE_FLAGS]
  tbnz w2,7,Lopt_loop_next
  // A repeated store can rely on the preceding read's range check.
  ldr w2,[x6,NODE_BASE]
  cbz w2,361f
  cmp w2,w9
  b.NE Lopt_loop_next
  cbnz x14,361f
  mov w14,w1
361:
  cmp w14,w1
  b.NE Lopt_loop_next
  ssa_interval x5,x27,x7
  ldr w15,[x5,INTERVAL_POS]
  b 35b
37:
  cbz x14,Lopt_loop_next
  opt_node x14,x14
  // Both preheader values are live through the back edge. Record
  // the base register and the position of the last memory access.
  ldrb w2,[x14,NODE_FLAGS]
  tbz w2,0,Lopt_loop_next
  ldrb w2,[x14,NODE_REG]
  cmp w2,12
  b.HS Lopt_loop_next
  ldrb w1,[x10,NODE_REG]
  mov w3,w1
  opt_rrr add x0,x0,w0,uxtw 3
  orr w15,w2,w15,lsl 8
  str w15,[x10,NODE_BASE]
  str w15,[x13,NODE_BASE]
  mov w0,REP_CURSOR
  strb w0,[x10,NODE_REP]
  strb w0,[x13,NODE_REP]
  strb w1,[x13,NODE_REG]
  str wzr,[x11,INTERVAL_MOVE]
Lopt_loop_next:
  ldr w9,[x10,NODE_NEXT]
  cbnz w9,Lopt_loop_scan
Lopt_loop_body:
  bl Lopt_clear_homes
  bl Ljit_here
  str x0,[CTX,OPT_BODY]
  // Rotate a loop with a leading test. Enter at the test, then use a
  // single conditional branch per iteration.
  ldr x0,[CTX,OPT_COUNT]
  opt_node x0,x0
  ldrb w0,[x0,NODE_OP]
  cmp w0,SSAOP_JUMP
  b.NE 2f
  ldr w0,[STA,NODE_NEXT]
  opt_node x1,x0
  ldr x2,[CTX,OPT_DEC]
  cbz x2,1f
  cmp x1,x2
  b.NE Lopt_fail
  ldrb w2,[x1,NODE_REG]
  cmp w2,NODE_REG_SPILL
  b.EQ 2f
  ldr w0,[x1,NODE_NEXT]
  opt_node x1,x0
1:
  ldrb w2,[x1,NODE_OP]
  sub w2,w2,OP_TestLt
  cmp w2,OP_TestSne-OP_TestLt
  b.HI 2f
  str x1,[CTX,OPT_TEST]
  str xzr,[CTX,OPT_TAIL]
  opt_emit b .
  mov STA,x1
2:
  // Without a loop, the calls and the entry have the only tests that are needed.
  ldr x0,[CTX,OPT_LOOP]
  cbz x0,Lopt_advance
  bl Ljit_poll
  b Lopt_advance

// Clear the frame slots that a loop never reads again. They would keep old
// values alive for as long as it runs, such as the start of a growing list.
// Each exit from the loop stores the slots that the interpreter reads.
// Clobbers: x0-x5, x9-x11 and flags
Lopt_clear_homes:
  str x30,[sp,-16]!
  // A leaf function has no frame.
  ldr w0,[CTX,JIT_LEAF]
  tbnz w0,0,9f
  ldr x0,[CTX,OPT_LOOP]
  cbz x0,9f
  ldr x9,[CTX,OPT_HEAD]
1:
  // The loop variables were loaded before the header.
  opt_node x10,x9
  cmp x10,STA
  b.EQ 3f
  ldrh w0,[x10,NODE_OP]
  cmp w0,SSAOP_SLOT
  b.NE 2f
  ldrb w0,[x10,NODE_FLAGS]
  tbz w0,1,2f
  ldr x0,[x10,NODE_IMM]
  bl Lopt_clear_home
2:
  ldr w9,[x10,NODE_NEXT]
  cbnz w9,1b
3:
  // A function that starts at its entry has no dead values yet.
  ldr x0,[CTX,OPT_LOOP]
  cmp x0,1
  b.NE 9f
  // Dead slots can hold incoming arguments.
  ldr x0,[CTX,JIT_ARGS]
  cbnz x0,9f
  ldr x11,[CTX,JIT_NREGS]
4:
  subs x11,x11,1
  b.MI 9f
  mov x0,x11
  ldr x2,[CTX,JIT_ENTRY]
  bl Ljit_live_at
  cbnz w0,4b
  mov x0,x11
  bl Lopt_clear_home
  b 4b
9:
  ldr x30,[sp],16
  ret

// In: x0 = slot
// Clobbers: x0-x5 and flags
Lopt_clear_home:
  str x30,[sp,-16]!
  bl Ljit_homeoff
  mov w1,31
  mov w2,21
  opt_mem str x0,[x0]
  ldr x30,[sp],16
  ret

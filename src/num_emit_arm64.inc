// x27 = current node, x28 = its id. Encoders clobber x0-x7 only, so
// handlers keep operand registers in x8-x15. Code uses x15-x17, x30 and
// d29-d31 between nodes for nothing.
#define NUM_COLD 0x80000000
#define NUM_DEBUG 0x40000000
#define NUM_FLOAT 32

Lnum_emit:
  ldr J,[CTX,JIT_OUT]
  mov x0,NUM_OWNERS
  add x0,x24,x0
  mov x1,64
1:
  str wzr,[x0],4
  subs x1,x1,1
  b.NE 1b
  // Stack: outgoing frame, saved registers, spilled values.
  ldr x0,[x24,NUM_AREA]
  str x0,[x24,NUM_SAVES]
  cmp x0,0
  add x1,x0,512
  csel x0,x1,x0,NE
  str x0,[x24,NUM_HOLES]
  ldr x1,[x24,NUM_NHOLES]
  add x0,x0,x1,lsl 3
  add x0,x0,15
  and x0,x0,-16
  str x0,[x24,NUM_STACK]
  ldr x0,[CTX,JIT_NREGS]
  add x0,x0,1
  lsl x0,x0,3
  bl Ljit_alloc
  str x0,[x24,NUM_SHOWN]
  ldr x0,[CTX,JIT_NREGS]
  add x0,x0,1
  lsl x0,x0,3
  bl Ljit_alloc
  str x0,[x24,NUM_MOVES]
  bl Lnum_map
  mov STA,x0
  ldr x0,[x24,NUM_COUNT]
  lsl x0,x0,6
  mov x1,0x40000
  cmp x0,x1
  csel x0,x0,x1,LO
  add x0,x0,0x2000
  mov x27,x0
  bl Ljit_alloc
  add x1,x0,x27
  str x1,[x24,NUM_RECMAX]
  // Offset zero ends a chain, so it holds no record.
  add x1,x0,4
  stp x0,x1,[x24,NUM_RECORDS]
  bl Lnum_forward
  mov x28,1
  num_node x27,w28
  mov w12,1
  bl Lnum_begin
  bl Ljit_deep_start
  ldr x1,[x24,NUM_STACK]
  cbz x1,2f
  jit_ins sub sp,sp,0
  ubfx w2,w1,0,12
  orr w0,w0,w2,lsl 10
  str w0,[J],4
  lsr w2,w1,12
  cbz w2,1f
  jit_ins sub sp,sp,0,lsl 12
  orr w0,w0,w2,lsl 10
  str w0,[J],4
1:
  jit_emit mov x16,sp
  ldr x0,[x24,NUM_AREA]
  cbz x0,11f
  jit_emit str x16,[x20,FRAME_SP]
11:
  jit_emit add x17,x16,STACK_BUDGET-4096
  jit_emit cmp x17,x29
  mov w0,3
  bl Lnum_guard
  bl Ljit_poll
2:
  num_block x9,w28
  ldr w8,[x9,BK_VIEWS]
  bl Lnum_load_views
Lnum_emit_next:
  num_node x27,w28
  ldr w12,[x27,ND_BLOCK]
  num_block x11,w12
  ldr w0,[x11,BK_FIRST]
  cmp w0,w28
  b.NE 1f
  cmp w28,1
  b.EQ 1f
  bl Lnum_begin
  ldr x12,[x24,NUM_BLOCK]
  num_block x11,w12
  ldr w9,[x11,BK_POS]
  ldr x10,[CTX,JIT_TARGETS]
  add x10,x10,x9,lsl 2
  ldr x10,[x10]
  cbz x10,1f
  ldr x10,[x10,JIT_MARK_FLAGS]
  tbz x10,JIT_MARK_HEADER_BIT,1f
  bl Ljit_poll
1:
  str xzr,[x24,NUM_STUB]
  // Conditional branches and literals reach 1 MiB.
  ldr x9,[CTX,JIT_OUT]
  sub x9,J,x9
  ldp x10,x11,[CTX,JIT_COLD]
  sub x10,x11,x10
  add x9,x9,x10
  cmp x9,0xb0000
  b.HS Lnum_fail
  ldr w0,[x27,ND_POS]
  mov w1,0
  bl Ljit_place
  ldrb w12,[x27,ND_OP]
  adr x9,Lnum_emitters
  ldrsw x10,[x9,x12,lsl 2]
  add x9,x9,x10
  blr x9
  ldrb w0,[x27,ND_REG]
  cmp w0,63
  b.HI 2f
  add x1,x24,NUM_OWNERS
  str wzr,[x1,x0,lsl 2]
2:
  add w28,w28,1
  ldr x0,[x24,NUM_COUNT]
  cmp x28,x0
  b.LS Lnum_emit_next
  // The exit records follow the cold code.
  ldr x9,[x24,NUM_COMMON]
  // Ljit_finish can be out of reach for a conditional branch.
  cbnz x9,Lnum_emit_common
  b Ljit_finish
Lnum_emit_common:
  bl Ljit_cold_begin
  bl Ljit_here
  mov x1,x0
  ldr x0,[x24,NUM_COMMON]
  sub x0,x0,1
  bl Ljit_fix
  ldp x0,x1,[x24,NUM_RECORDS]
3:
  ldr w2,[x0],4
  str w2,[J],4
  cmp x0,x1
  b.LO 3b
  tbz J,2,4f
  str wzr,[J],4
4:
  bl Ljit_cold_end
  ldr x9,[CTX,JIT_OUT]
  sub x9,J,x9
  ldp x10,x11,[CTX,JIT_COLD]
  sub x10,x11,x10
  add x9,x9,x10
  cmp x9,0xf0000
  b.HS Lnum_fail
  str xzr,[CTX,JIT_LIVE]
  b Ljit_finish

.p2align 2
Lnum_emitters:
  .long Lnum_emit_none-Lnum_emitters
  .long Lnum_emit_none-Lnum_emitters
  .long Lnum_emit_param-Lnum_emitters
  .long Lnum_emit_none-Lnum_emitters
  .long Lnum_emit_add-Lnum_emitters
  .long Lnum_emit_add-Lnum_emitters
  .long Lnum_emit_mul-Lnum_emitters
  .long Lnum_emit_div-Lnum_emitters
  .long Lnum_emit_mod-Lnum_emitters
  .long Lnum_emit_bit-Lnum_emitters
  .long Lnum_emit_bit-Lnum_emitters
  .long Lnum_emit_bit-Lnum_emitters
  .long Lnum_emit_shift-Lnum_emitters
  .long Lnum_emit_shift-Lnum_emitters
  .long Lnum_emit_shift-Lnum_emitters
  .long Lnum_emit_neg-Lnum_emitters
  .long Lnum_emit_compare-Lnum_emitters
  .long Lnum_emit_not-Lnum_emitters
  .long Lnum_emit_binding-Lnum_emitters
  .long Lnum_emit_binding-Lnum_emitters
  .long Lnum_emit_put-Lnum_emitters
  .long Lnum_emit_put-Lnum_emitters
  .long Lnum_emit_load-Lnum_emitters
  .long Lnum_emit_store-Lnum_emitters
  .long Lnum_emit_jump-Lnum_emitters
  .long Lnum_emit_branch-Lnum_emitters
  .long Lnum_emit_return-Lnum_emitters
  .long Lnum_emit_call-Lnum_emitters
  .long Lnum_emit_exit-Lnum_emitters
  .long Lnum_emit_none-Lnum_emitters
  .long Lnum_emit_number-Lnum_emitters
  .long Lnum_emit_field-Lnum_emitters
  .long Lnum_emit_addsh-Lnum_emitters
  .long Lnum_emit_int-Lnum_emitters
  .long Lnum_emit_element-Lnum_emitters
  .long Lnum_emit_callee-Lnum_emitters
  .long Lnum_emit_lookup-Lnum_emitters
  .long Lnum_emit_math-Lnum_emitters
  .long Lnum_emit_debug-Lnum_emitters

// Find the blocks that only jump. The last one goes first, so that a
// chain needs one step. Clobbers x0-x11, x27 and x28.
Lnum_forward:
  str x30,[sp,-16]!
  ldr x28,[x24,NUM_NBLOCKS]
1:
  num_block x27,w28
  str w28,[x27,BK_FORWARD]
  ldr w0,[x27,BK_FIRST]
  cbz w0,2f
  num_node x1,w0
  ldrb w2,[x1,ND_OP]
  cmp w2,NOP_JUMP
  b.NE 2f
  ldr x0,[x1,ND_IMM]
  bl Lnum_plan
  cbnz w0,2f
  ldr w0,[x27,BK_FIRST]
  num_node x1,w0
  ldr x0,[x1,ND_IMM]
  ldr x0,[x0,EDGE_BLOCK]
  // A block above has not been here yet. Go to that one itself.
  num_block x1,w0
  ldr w1,[x1,BK_FORWARD]
  cmp w1,0
  csel w0,w1,w0,NE
  str w0,[x27,BK_FORWARD]
2:
  subs x28,x28,1
  b.NE 1b
  ldr x30,[sp],16
  ret

// Place block w12 here and load its entry map.
Lnum_begin:
  str x30,[sp,-32]!
  num_block x11,w12
  str x11,[sp,16]
  str x12,[x24,NUM_BLOCK]
  bl Ljit_here
  ldr x11,[sp,16]
  mov w9,w0
  add w0,w0,1
  str w0,[x11,BK_LABEL]
  ldr x10,[x11,BK_PATCHES]
1:
  cbz x10,2f
  ldr x0,[x10,8]
  mov x1,x9
  bl Ljit_fix
  ldr x10,[x10]
  b 1b
2:
  ldr x9,[x11,BK_MAP]
  ldr x1,[CTX,JIT_NREGS]
3:
  ldr w2,[x9,x1,lsl 2]
  str w2,[STA,x1,lsl 2]
  subs x1,x1,1
  b.PL 3b
  // The first node can come after writes to registers.
  ldr w0,[x11,BK_ENV]
  str x0,[x24,NUM_APPLIED]
  ldr x30,[sp],32
Lnum_emit_none:
  ret

// w0 = condition that leaves at the current node. Keeps x8-x15.
Lnum_guard:
  mov w1,0x54000000
  orr w0,w0,w1
Lnum_leave_on:
  stp x30,x0,[sp,-16]!
  bl Lnum_stub
  ldp x30,x0,[sp],16
  ldr x1,[x24,NUM_STUB]
// Emit branch w0 to position x1. Clobbers x0-x2.
Lnum_branch_to:
  stp x30,x0,[sp,-32]!
  str x1,[sp,16]
  bl Ljit_here
  ldr x1,[sp,16]
  bl Ljit_fix
  ldr x0,[sp,8]
  str w0,[J],4
  ldr x30,[sp],32
  ret
// Create the exit of the current node once. It stores the place of each
// live register that differs from the previous record. Keeps x8-x15.
Lnum_stub:
  ldr x0,[x24,NUM_STUB]
  cbz x0,1f
  ret
1:
  stp x30,x8,[sp,-80]!
  stp x9,x10,[sp,16]
  stp x11,x12,[sp,32]
  stp x13,x14,[sp,48]
  str x15,[sp,64]
  ldr w8,[x27,ND_ENV]
  ldr x9,[x24,NUM_APPLIED]
  ldr x10,[x24,NUM_ENVS]
2:
  cmp x9,x8
  b.HS 3f
  ldr x11,[x10,x9,lsl 3]
  lsr x12,x11,32
  str w12,[STA,w11,uxtw 2]
  add x9,x9,1
  b 2b
3:
  str x9,[x24,NUM_APPLIED]
  ldr x15,[x24,NUM_NEXT]
  ldr x14,[x24,NUM_PREVIOUS]
  ldr x13,[x24,NUM_CHAIN]
  ldr x12,[x24,NUM_SHOWN]
  cmp x13,32
  b.LO 5f
  mov x13,0
  mov x14,0
  ldr x1,[CTX,JIT_NREGS]
4:
  str xzr,[x12,x1,lsl 3]
  subs x1,x1,1
  b.PL 4b
5:
  add x13,x13,1
  str x13,[x24,NUM_CHAIN]
  str x15,[x24,NUM_PREVIOUS]
  sub x0,x15,x14
  cmp x14,0
  csel w0,wzr,w0,EQ
  str w0,[x15]
  ldr w0,[x27,ND_POS]
  str w0,[x15,8]
  add x13,x15,12
  mov w14,0
  mov x8,0
Lnum_stub_slot:
  mov x0,x8
  ldr w2,[x27,ND_POS]
  bl Ljit_live_at
  cbz w0,8f
  ldr w9,[STA,x8,lsl 2]
  cbz w9,8f
  num_resolve w9,x10,w1
  ldrb w2,[x10,ND_FLAGS]
  ldrb w3,[x10,ND_REG]
  ldrb w4,[x10,ND_TYPE]
  mov x11,0
  cmp w1,NOP_CONST
  b.EQ 1f
  cmp w1,NOP_PARAM
  b.EQ 2f
3:
  tbnz w2,2,4f
  cmp w3,ND_SPILLED
  b.HI Lnum_fail
  b.EQ 5f
  bfi w4,w3,8,8
  b 55f
1:
  mov w4,16
  mov w11,w9
  b 6f
2:
  ldr x5,[x10,ND_IMM]
  cmp x5,x8
  b.NE 3b
  mov w4,17
  b 6f
4:
  // A binding that only a view uses.
  ldr w11,[x10,ND_IMM]
  cmp w1,NOP_LDGLOB
  mov w4,18
  cinc w4,w4,EQ
  b 6f
5:
  orr w4,w4,8
  ldr w11,[x10,ND_SPILL]
  lsl w11,w11,3
  ldr x5,[x24,NUM_HOLES]
  add w11,w11,w5
55:
  tbz w2,7,6f
  ldr w5,[x10,ND_GROWTH]
  orr w11,w11,w5,lsl 24
6:
  orr w4,w8,w4,lsl 16
  orr x4,x4,x11,lsl 32
  ldr x5,[x12,x8,lsl 3]
  cmp x4,x5
  b.EQ 8f
  str x4,[x12,x8,lsl 3]
  ldr x5,[x24,NUM_RECMAX]
  add x6,x13,16
  cmp x6,x5
  b.HI Lnum_fail
  str x4,[x13],8
  add w14,w14,1
  ubfx w5,w4,16,8
  cmp w5,16
  b.NE 8f
  ldr x5,[x10,ND_IMM]
  str x5,[x13],8
8:
  add x8,x8,1
  ldr x0,[CTX,JIT_NREGS]
  cmp x8,x0
  b.LS Lnum_stub_slot
  ldr x0,[x24,NUM_STACK]
  orr w14,w14,w0,lsl 12
  // Only an exit of the function itself waits for feedback.
  ldrb w0,[x27,ND_OP]
  ldr x1,[x27,ND_IMM]
  cmp w0,NOP_EXIT
  ccmp x1,0,0,EQ
  orr w0,w14,NUM_COLD
  csel w14,w0,w14,EQ
  ldrb w0,[x27,ND_OP]
  orr w1,w14,NUM_DEBUG
  cmp w0,NOP_DEBUG
  csel w14,w1,w14,EQ
  str w14,[x15,4]
  str x13,[x24,NUM_NEXT]
  ldr x8,[x24,NUM_RECORDS]
  sub x8,x15,x8
  bl Ljit_cold_begin
  ldr x9,[x24,NUM_COMMON]
  cbnz x9,9f
  // Shared tail: x30 = record, x16 = valid word.
  bl Ljit_here
  add x0,x0,1
  str x0,[x24,NUM_COMMON]
  jit_emit adr x30,.
  bl Ljit_word
  jit_emit add x30,x30,x17
  mov w1,17
  far_addr x2,Lnum_leave
  bl Ljit_imm
  jit_emit br x17
9:
  bl Ljit_here
  str x0,[x24,NUM_STUB]
  mov w1,17
  mov x2,x8
  bl Ljit_imm
  bl Ljit_here
  ldr x1,[x24,NUM_COMMON]
  sub x1,x1,1
  bl Ljit_fix
  mov w0,0x14000000
  str w0,[J],4
  bl Ljit_cold_end
  ldp x9,x10,[sp,16]
  ldp x11,x12,[sp,32]
  ldp x13,x14,[sp,48]
  ldr x15,[sp,64]
  ldp x30,x8,[sp],80
  ret

// Machine code leaves here. x30 = exit record, x16 = valid word and sp =
// the frame of the code. Write the live registers to their homes.
Lnum_leave:
  sub sp,sp,592
  stp x0,x1,[sp]
  stp x2,x3,[sp,16]
  stp x4,x5,[sp,32]
  stp x6,x7,[sp,48]
  stp x8,x9,[sp,64]
  stp x10,x11,[sp,80]
  stp x12,x13,[sp,96]
  str x14,[sp,112]
  str x21,[sp,168]
  stp x23,x24,[sp,184]
  stp x26,x27,[sp,208]
  str x28,[sp,224]
  stp d0,d1,[sp,256]
  stp d2,d3,[sp,272]
  stp d4,d5,[sp,288]
  stp d6,d7,[sp,304]
  stp d8,d9,[sp,320]
  stp d10,d11,[sp,336]
  stp d12,d13,[sp,352]
  stp d14,d15,[sp,368]
  stp d16,d17,[sp,384]
  stp d18,d19,[sp,400]
  stp d20,d21,[sp,416]
  stp d22,d23,[sp,432]
  stp d24,d25,[sp,448]
  stp d26,d27,[sp,464]
  str d28,[sp,480]
  add x13,sp,512
  stp xzr,xzr,[x13]
  stp xzr,xzr,[x13,16]
  stp xzr,xzr,[x13,32]
  stp xzr,xzr,[x13,48]
  mov x24,SCRIPT_BYTES
  mov x26,ArrTag
  mov x27,ObjTag
  mov x28,FnTag
  ldr x9,[K,FRAME_CONSTS]
  ldr x9,[x9,CODE_HDR_DESC]
  ldr x10,[x9,FNDESC_CODE]
  ldr w11,[x30,8]
  add x21,x10,x11
  ldr x10,[x9,FNDESC_FRAME]
  lsr x10,x10,3
  mov x23,JS_TAG
  mov x9,x30
  add x14,sp,592
  mov w17,0xffff
1:
  ldp w11,w12,[x9]
  add x15,x9,12
  and w12,w12,0xffff
2:
  cbz w12,Lnum_leave_previous
  sub w12,w12,1
  ldp w0,w1,[x15],8
  and w2,w0,w17
  ubfx w3,w0,16,8
  lsr w4,w0,24
  mov x5,x15
  cmp w3,16
  b.NE 3f
  add x15,x15,8
3:
  // The newest entry of a register counts.
  lsr w6,w2,6
  ldr x7,[x13,x6,lsl 3]
  lsr x8,x7,x2
  tbnz x8,0,2b
  mov x8,1
  lsl x8,x8,x2
  orr x7,x7,x8
  str x7,[x13,x6,lsl 3]
  cmp w3,17
  b.EQ 2b
  b.HI 6f
  cmp w3,16
  b.EQ 5f
  add x6,sp,x4,lsl 3
  and w7,w1,0xffffff
  add x7,x14,x7
  tst w3,8
  csel x6,x7,x6,NE
  and w3,w3,7
  ldr x0,[x6]
  // An index can have wrong bits at the top.
  lsr w1,w1,24
  cbz w1,31f
  lsl w0,w0,w1
  asr w0,w0,w1
31:
  cmp w3,NT_TAGGED
  b.EQ 8f
  cmp w3,NT_BOOL
  b.EQ 4f
  cmp w3,NT_DOUBLE
  b.EQ 41f
  // A register keeps the upper half clear except for NT_WIDE.
  tst w3,1
  sxtw x3,w0
  csel x0,x0,x3,EQ
  scvtf d0,x0
  fmov x0,d0
41:
  fmov d0,x0
  fcmp d0,d0
  b.VC 8f
  mov x0,NaNValue
  b 8f
4:
  add x0,JS_TAG,w0,uxtw
  add x0,x0,2
  b 8f
5:
  ldr x0,[x5]
  b 8f
6:
  cmp w3,18
  b.NE 7f
  ldr x0,[K]
  and w3,w1,w17
61:
  cbz w3,62f
  ldr x0,[x0]
  sub w3,w3,1
  b 61b
62:
  lsr w1,w1,16
  add x0,x0,x1,lsl 3
  ldr x0,[x0,8]
  b 8f
7:
  ldr x0,[x19,x1,lsl 3]
8:
  cmp x2,x10
  b.EQ 9f
  mvn x2,x2
  str x0,[K,x2,lsl 3]
  b 2b
9:
  mov x23,x0
  b 2b
Lnum_leave_previous:
  sub x9,x9,x11
  cbnz w11,1b
  ldr w11,[x30,4]
  ubfx w12,w11,16,14
  add x14,x14,x12,lsl 4
  mov sp,x14
  str x14,[K,FRAME_SP]
  tbnz w11,30,Lnum_leave_debug
  tbz w11,31,1f
  add x15,x21,1
  b Linterp_cold_exit
Lnum_leave_debug:
  b Linterp_dispatch
1:
  // Try again with what this exit taught, but not forever.
  ldr x9,[K,FRAME_CONSTS]
  ldr x9,[x9,CODE_HDR_DESC]
  ldr w10,[x9,FNDESC_RECOMPILES]
  mov w17,0x7fffffff
  mov w11,OPT_LOOP_THRESHOLD
  cmp w10,JIT_RECOMPILES
  csel w17,w11,w17,LO
  cinc w10,w10,LO
  str w10,[x9,FNDESC_RECOMPILES]
#ifdef LJS_VM_OPT_DEBUG
  mov w13,0
#endif
  bl Linterp_retire
  b Linterp_deopt

// Operands. In: w0 = value, w1 = scratch register. Out: w0 = register.
// Clobbers x1-x7. Keeps x8-x15.

// x3 = resolved node: load a spilled value into w1.
Lnum_place:
  ldrb w0,[x3,ND_REG]
  cmp w0,ND_SPILLED
  b.EQ 1f
  b.HI Lnum_fail
  and w0,w0,31
  ret
1:
  stp x30,x1,[sp,-16]!
  ldrb w4,[x3,ND_TYPE]
  ldr w3,[x3,ND_SPILL]
  ldr x5,[x24,NUM_HOLES]
  add x3,x5,x3,lsl 3
  mov w2,31
  cmp w4,NT_DOUBLE
  b.EQ 2f
  opt_mem ldr x0,[x0]
  b 3f
2:
  opt_mem ldr d0,[x0]
3:
  ldp x30,x0,[sp],16
  ret
// The low 32 bits of the number, for a bit operation.
Lnum_int:
  stp x30,x1,[sp,-16]!
  num_resolve w0,x3,w4
  ldrb w5,[x3,ND_TYPE]
  cmp w4,NOP_CONST
  b.EQ 5f
  cmp w5,NT_DOUBLE
  b.EQ 3f
  b.HI 1f
  ldp x30,x1,[sp],16
  b Lnum_place
1:
  bl Lnum_place
  mov w2,w0
  jit_ins cmp x0,x25
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  ldrb w3,[x27,ND_OP]
  sub w3,w3,NOP_OR
  cmp w3,NOP_SHR-NOP_OR
  b.HI 2f
  ldr x3,[x27,ND_IMM]
  cbnz x3,4f
2:
  str w2,[sp,12]
  mov w0,2
  bl Lnum_guard
  ldr w2,[sp,12]
  jit_ins fmov d31,x0
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  mov w2,31
  b 31f
3:
  mov w1,31
  bl Lnum_place
  mov w2,w0
31:
  ldr w1,[sp,8]
  jit_to_int w1
  ldp x30,x0,[sp],16
  uxtw x0,w0
  ret
4:
  // undefined, null and false are zero and true is one.
  str w2,[sp,12]
  bl Lnum_stub
  bl Ljit_next_stub
  jit_ins b.HS .
  bl Ljit_bcold
  bl Ljit_cold_begin
  ldp w1,w2,[sp,8]
  jit_ins sub x0,x0,x25
  orr w0,w0,w1
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  jit_ins cmp x0,3
  orr w0,w0,w1,lsl 5
  str w0,[J],4
  mov w0,8
  bl Lnum_guard
  jit_ins cset w0,EQ
  ldr w1,[sp,8]
  orr w0,w0,w1
  str w0,[J],4
  bl Ljit_here
  ldr w2,[sp,12]
  str w0,[sp,12]
  mov w0,0x14000000
  str w0,[J],4
  bl Ljit_cold_end
  jit_ins fmov d31,x0
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  mov w2,31
  ldr w1,[sp,8]
  jit_to_int w1
  bl Ljit_here
  mov x1,x0
  ldr w0,[sp,12]
  bl Ljit_fix
  ldr w0,[sp,8]
  ldr x30,[sp],16
  ret
5:
  ldr x2,[x3,ND_IMM]
  cmp x2,JS_TAG
  b.HS 6f
  // A saturated conversion has lost the low bits.
  fmov d0,x2
  fcvtzs x3,d0
  adds x4,x3,1
  b.VS Lnum_fail
  subs x4,x3,1
  b.VS Lnum_fail
  mov w2,w3
  b 7f
6:
  sub x2,x2,JS_TAG
  cmp x2,3
  b.HI Lnum_fail
  cset w2,EQ
7:
  bl Ljit_imm
  ldp x30,x0,[sp],16
  ret

// w0 = instruction that converts an integer of type w5 to d0. Clobbers w4.
Lnum_convert:
  jit_ins scvtf d0,w0
  // All 64 bits of an unsigned or wide number are right.
  mvn w4,w5
  orr w0,w0,w4,lsl 31
  ret
// The number as a double. w1 = 29 to 31.
Lnum_fp:
  stp x30,x1,[sp,-16]!
  num_resolve w0,x3,w4
  ldrb w5,[x3,ND_TYPE]
  cmp w4,NOP_CONST
  b.EQ 5f
  cmp w5,NT_DOUBLE
  b.NE 1f
  ldp x30,x1,[sp],16
  b Lnum_place
1:
  str w5,[sp,12]
  mov w1,17
  bl Lnum_place
  mov w2,w0
  ldr w5,[sp,12]
  cmp w5,NT_TAGGED
  b.EQ 3f
  bl Lnum_convert
2:
  ldr w1,[sp,8]
  orr w0,w0,w1
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  mov w0,w1
  ldr x30,[sp],16
  ret
3:
  jit_ins cmp x0,x25
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  str w2,[sp,12]
  mov w0,2
  bl Lnum_guard
  ldr w2,[sp,12]
  jit_ins fmov d0,x0
  b 2b
5:
  ldr x2,[x3,ND_IMM]
  cmp x2,JS_TAG
  b.LO 6f
  sub x2,x2,JS_TAG
  // Strings and objects need a real conversion.
  cmp x2,3
  b.HI Lnum_fail
  cmp x2,2
  b.LO Lnum_fail
  mov x3,0x3ff0000000000000
  csel x2,xzr,x3,EQ
6:
  mov w1,31
  cbz x2,7f
  mov w1,17
  bl Ljit_imm
  mov w1,17
7:
  mov w2,w1
  jit_ins fmov d0,x0
  b 2b

// The tagged value. w1 = general register.
Lnum_box:
  stp x30,x1,[sp,-16]!
  num_resolve w0,x3,w4
  ldrb w5,[x3,ND_TYPE]
  cmp w4,NOP_CONST
  b.EQ 4f
  cmp w5,NT_TAGGED
  b.NE 1f
  ldp x30,x1,[sp],16
  b Lnum_place
1:
  str w5,[sp,12]
  cmp w5,NT_DOUBLE
  b.NE 11f
  mov w1,31
11:
  bl Lnum_place
  mov w2,w0
  ldp w1,w5,[sp,8]
  cmp w5,NT_DOUBLE
  b.EQ 3f
  cmp w5,NT_BOOL
  b.EQ 2f
  bl Lnum_convert
  orr w0,w0,31
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  mov w2,31
  jit_ins fmov x0,d0
13:
  orr w0,w0,w1
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  mov w0,w1
  ldr x30,[sp],16
  ret
2:
  jit_ins add x0,x25,x0
  orr w0,w0,w1
  orr w0,w0,w2,lsl 16
  str w0,[J],4
  mov w2,w1
  jit_ins add x0,x0,2
  b 13b
3:
  // A NaN from memory can look like a tagged value.
  jit_ins fcmp d0,d0
  orr w0,w0,w2,lsl 5
  orr w0,w0,w2,lsl 16
  str w0,[J],4
  jit_ins fmov x0,d0
  orr w0,w0,w1
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  jit_emit b.VC .+8
  jit_ins mov x0,NaNValue
  orr w0,w0,w1
  str w0,[J],4
  mov w0,w1
  ldr x30,[sp],16
  ret
4:
  ldr x2,[x3,ND_IMM]
  bl Ljit_imm
  ldp x30,x0,[sp],16
  ret

// The register for the result of this node in w0. w1 = scratch.
Lnum_dest:
  ldrb w0,[x27,ND_REG]
  cmp w0,63
  csel w0,w1,w0,HI
  and w0,w0,31
  ret
// w1 = register with the result: write it to its stack slot.
Lnum_done:
  ldrb w0,[x27,ND_REG]
  cmp w0,ND_SPILLED
  b.EQ 1f
  ret
1:
  mov x4,x27
Lnum_put:
  // The same for node x4.
  ldr w3,[x4,ND_SPILL]
  ldr x5,[x24,NUM_HOLES]
  add x3,x5,x3,lsl 3
  ldrb w0,[x4,ND_TYPE]
  mov w2,31
  mov x7,x30
  cmp w0,NT_DOUBLE
  b.EQ 2f
  opt_mem str x0,[x0]
  ret x7
2:
  opt_mem str d0,[x0]
  ret x7
// Copy the low half of general register w2 to w1. The value is an operand
// of this node.
Lnum_copy_low:
  ldp w5,w4,[x27,ND_A]
  num_type w4,w4
  num_type w3,w5
Lnum_copy_typed:
  cmp w3,NT_WIDE
  ccmp w4,NT_WIDE,4,NE
  b.NE Lnum_copy
  jit_ins mov w0,w0
  orr w0,w0,w1
  orr w0,w0,w2,lsl 16
  str w0,[J],4
  ret
// Copy general register w2 to w1.
Lnum_copy:
  cmp w1,w2
  b.EQ 1f
  jit_ins mov x0,x0
  orr w0,w0,w1
  orr w0,w0,w2,lsl 16
  str w0,[J],4
1:
  ret
Lnum_copy_fp:
  cmp w1,w2
  b.EQ 1f
  jit_ins fmov d0,d0
  orr w0,w0,w1
  orr w0,w0,w2,lsl 5
  str w0,[J],4
1:
  ret
// Finish with general register w9 or float register w9.
Lnum_finish_int:
  mov w1,w9
  ldr x30,[sp],16
  b Lnum_done

// w0 = value. If it is an int32 constant return 1 in w0, the number in w1.
Lnum_literal:
  num_resolve w0,x3,w4
  mov w0,0
  cmp w4,NOP_CONST
  b.NE 1f
  ldrb w5,[x3,ND_TYPE]
  cmp w5,NT_INT
  b.NE 1f
  ldr d0,[x3,ND_IMM]
  fcvtzs w1,d0
  mov w0,1
1:
  ret

Lnum_emit_param:
  // The value is in its home until something needs a register.
  str x30,[sp,-16]!
  ldrb w0,[x27,ND_REG]
  cmp w0,ND_NONE
  b.EQ 1f
  mov w1,16
  bl Lnum_dest
  mov w9,w0
  ldr x0,[x27,ND_IMM]
  bl Ljit_homeoff
  jit_ins sub x16,x20,0
  ldr x4,[CTX,JIT_FRAME]
  orr w0,w0,w4,lsl 10
  str w0,[J],4
  mov w1,w9
  mov w2,16
  opt_mem ldr x0,[x0]
  b Lnum_finish_int
1:
  ldr x30,[sp],16
  ret

Lnum_emit_add:
  str x30,[sp,-16]!
  ldrb w0,[x27,ND_TYPE]
  cmp w0,NT_DOUBLE
  b.EQ Lnum_arith_fp
  ldp w8,w9,[x27,ND_A]
  ldrb w10,[x27,ND_OP]
  mov w0,w8
  bl Lnum_literal
  cbz w0,1f
  // Put a constant on the right.
  cmp w10,NOP_ADD
  b.NE 1f
  mov w0,w9
  mov w9,w8
  mov w8,w0
1:
  mov w0,w8
  mov w1,16
  bl Lnum_int
  mov w8,w0
  mov w0,w9
  bl Lnum_literal
  cbz w0,2f
  cmp w10,NOP_SUB
  cneg w1,w1,EQ
  cmp w1,0
  cneg w2,w1,LT
  cmp w2,4095
  b.HI 2f
  jit_ins add w0,w0,0
  and w1,w1,0x80000000
  orr w0,w0,w1,lsr 1
  orr w0,w0,w2,lsl 10
  b 3f
2:
  mov w0,w9
  mov w1,17
  bl Lnum_int
  mov w9,w0
  jit_ins add w0,w0,w0
  orr w0,w0,w9,lsl 16
  cmp w10,NOP_SUB
  mov w1,0x40000000
  csel w1,w1,wzr,EQ
  orr w0,w0,w1
3:
  orr w11,w0,w8,lsl 5
  mov w1,16
  bl Lnum_dest
  mov w9,w0
  ldrb w0,[x27,ND_FLAGS]
  tbnz w0,0,4f
  orr w0,w11,w9
  str w0,[J],4
  b Lnum_finish_int
4:
  // The operands must survive an overflow.
  orr w0,w11,0x20000000
  orr w0,w0,16
  str w0,[J],4
  mov w0,6
  bl Lnum_guard
Lnum_move_result:
  jit_ins mov w0,w16
  orr w0,w0,w9
  str w0,[J],4
  b Lnum_finish_int
Lnum_arith_fp:
  ldr w0,[x27,ND_A]
  mov w1,30
  bl Lnum_fp
  mov w8,w0
  ldrb w10,[x27,ND_OP]
  cmp w10,NOP_NEG
  b.EQ 1f
  ldr w0,[x27,ND_B]
  mov w1,29
  bl Lnum_fp
  mov w9,w0
  sub w10,w10,NOP_ADD
  adr x0,Lnum_float_ops
  ldr w0,[x0,x10,lsl 2]
  orr w0,w0,w9,lsl 16
  b 2f
1:
  jit_ins fneg d0,d0
2:
  orr w11,w0,w8,lsl 5
  mov w1,31
  bl Lnum_dest
  mov w9,w0
  orr w0,w11,w9
  str w0,[J],4
  b Lnum_finish_int
Lnum_float_ops:
  fadd d0,d0,d0
  fsub d0,d0,d0
  fmul d0,d0,d0
  fdiv d0,d0,d0

// The integer w0 in all 64 bits. In: w1 = scratch. Out: w0 = register.
Lnum_wide:
  stp x30,x1,[sp,-16]!
  num_resolve w0,x3,w4
  ldrb w5,[x3,ND_TYPE]
  str w5,[sp,12]
  bl Lnum_int
  ldp w1,w5,[sp,8]
  tbz w5,0,1f
  mov w2,w0
  mov w0,w1
  jit_ins sxtw x0,w0
  orr w0,w0,w1
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  mov w0,w1
1:
  ldr x30,[sp],16
  ret
// Load both integer operands into w8 and w9.
Lnum_operands:
  str x30,[sp,-16]!
  ldr w0,[x27,ND_A]
  mov w1,16
  bl Lnum_int
  mov w8,w0
  ldr w0,[x27,ND_B]
  mov w1,17
  bl Lnum_int
  mov w9,w0
  ldr x30,[sp],16
  ret
Lnum_emit_mul:
  str x30,[sp,-16]!
  ldrb w0,[x27,ND_TYPE]
  cmp w0,NT_DOUBLE
  b.EQ Lnum_arith_fp
  bl Lnum_operands
  ldrb w0,[x27,ND_FLAGS]
  tbnz w0,0,1f
  mov w1,16
  bl Lnum_dest
  mov w1,w0
  mov w2,w8
  mov w3,w9
  mov w9,w0
  jit_rrr mul w0,w0,w0
  b Lnum_finish_int
1:
  bl Lnum_stub
  mov w1,30
  mov w2,w8
  mov w3,w9
  jit_rrr smull x0,w0,w0
  jit_emit cmp x30,w30,sxtw
  mov w0,1
  bl Lnum_guard
  // A zero from a negative operand is -0.
  jit_emit cbnz w30,.+16
  mov w1,31
  mov w2,w8
  mov w3,w9
  jit_ins orr w17,w0,w0
  orr w0,w0,w8,lsl 5
  orr w0,w0,w9,lsl 16
  str w0,[J],4
  jit_emit cmp w17,0
  mov w0,11
  bl Lnum_guard
  mov w1,16
  bl Lnum_dest
  mov w9,w0
  jit_ins mov w0,w30
  orr w0,w0,w9
  str w0,[J],4
  b Lnum_finish_int
Lnum_emit_div:
  str x30,[sp,-16]!
  ldrb w0,[x27,ND_TYPE]
  cmp w0,NT_DOUBLE
  b.EQ Lnum_arith_fp
  bl Lnum_operands
  bl Lnum_unsigned
  mov w10,w0
  mov w1,16
  bl Lnum_dest
  mov w11,w0
  jit_ins udiv w0,w0,w0
  cbnz w10,1f
  jit_ins sdiv w0,w0,w0
1:
  orr w0,w0,w11
  orr w0,w0,w8,lsl 5
  orr w0,w0,w9,lsl 16
  str w0,[J],4
  mov w9,w11
  b Lnum_finish_int
// Returns 1 in w0 if an operand of this node is unsigned.
Lnum_unsigned:
  ldp w1,w2,[x27,ND_A]
  num_type w4,w1
  num_type w5,w2
  cmp w4,NT_UINT
  ccmp w5,NT_UINT,4,NE
  cset w0,EQ
  ret
Lnum_emit_mod:
  str x30,[sp,-16]!
  bl Lnum_operands
  bl Lnum_unsigned
  mov w10,w0
  ldrb w0,[x27,ND_FLAGS]
  tbz w0,0,1f
  mov w2,w9
  jit_ins cmp w0,0
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  mov w0,0
  bl Lnum_guard
1:
  jit_ins udiv w30,w0,w0
  cbnz w10,2f
  jit_ins sdiv w30,w0,w0
2:
  orr w0,w0,w8,lsl 5
  orr w0,w0,w9,lsl 16
  str w0,[J],4
  jit_ins msub w30,w30,w0,w0
  orr w0,w0,w9,lsl 16
  orr w0,w0,w8,lsl 10
  str w0,[J],4
  ldrb w0,[x27,ND_FLAGS]
  tbnz w0,0,3f
  // x % 0 is NaN, whose low word is zero.
  jit_ins cmp w0,0
  orr w0,w0,w9,lsl 5
  str w0,[J],4
  mov w1,16
  bl Lnum_dest
  mov w9,w0
  jit_ins csel w0,w30,wzr,NE
  orr w0,w0,w9
  str w0,[J],4
  b Lnum_finish_int
3:
  cbnz w10,4f
  // The sign of a zero follows the left operand.
  bl Lnum_stub
  jit_emit cbnz w30,.+12
  jit_ins cmp w0,0
  orr w0,w0,w8,lsl 5
  str w0,[J],4
  mov w0,11
  bl Lnum_guard
4:
  mov w1,16
  bl Lnum_dest
  mov w9,w0
  jit_ins mov w0,w30
  orr w0,w0,w9
  str w0,[J],4
  b Lnum_finish_int
Lnum_emit_neg:
  str x30,[sp,-16]!
  ldrb w0,[x27,ND_TYPE]
  cmp w0,NT_DOUBLE
  b.EQ Lnum_arith_fp
  ldr w0,[x27,ND_A]
  mov w1,16
  bl Lnum_int
  mov w8,w0
  ldrb w0,[x27,ND_FLAGS]
  tbz w0,0,1f
  jit_ins tst w0,0x7fffffff
  orr w0,w0,w8,lsl 5
  str w0,[J],4
  mov w0,0
  bl Lnum_guard
1:
  mov w1,16
  bl Lnum_dest
  mov w9,w0
  jit_ins neg w0,w0
  orr w0,w0,w9
  orr w0,w0,w8,lsl 16
  str w0,[J],4
  b Lnum_finish_int

Lnum_emit_bit:
  ldrb w0,[x27,ND_FLAGS]
  tbnz w0,6,Lnum_emit_none
  str x30,[sp,-16]!
  ldp w8,w9,[x27,ND_A]
  ldrb w10,[x27,ND_OP]
  mov w0,w8
  bl Lnum_literal
  cbz w0,1f
  mov w0,w9
  mov w9,w8
  mov w8,w0
1:
  mov w0,w8
  mov w1,16
  bl Lnum_int
  mov w8,w0
  mov w0,w9
  bl Lnum_literal
  cbz w0,3f
  cbnz w1,10f
  cmp w10,NOP_AND
  b.EQ 3f
  mov w2,w8
  mov w1,16
  bl Lnum_dest
  mov w9,w0
  mov w1,w0
  bl Lnum_copy_low
  b Lnum_finish_int
10:
  // One run of ones, possibly around the end of the word.
  mov w2,w1
  tbz w1,0,11f
  tbz w1,31,11f
  mvn w2,w1
11:
  cbz w2,3f
  rbit w3,w2
  clz w3,w3
  lsr w4,w2,w3
  add w5,w4,1
  tst w4,w5
  b.NE 3f
  clz w5,w4
  mov w4,32
  sub w5,w4,w5
  // w3 = start, w5 = length of the run in w2.
  cmp w2,w1
  b.EQ 12f
  add w3,w3,w5
  sub w5,w4,w5
12:
  neg w3,w3
  and w3,w3,31
  sub w5,w5,1
  jit_ins and w0,w0,1
  bic w0,w0,0x3ffc00
  orr w0,w0,w3,lsl 16
  orr w0,w0,w5,lsl 10
  b 4f
3:
  mov w0,w9
  mov w1,17
  bl Lnum_int
  mov w1,w0
  jit_ins and w0,w0,w0
  orr w0,w0,w1,lsl 16
4:
  // AND, ORR and EOR differ in bits 29 and 30.
  cmp w10,NOP_OR
  mov w1,0x20000000
  mov w2,0x40000000
  csel w2,w2,wzr,EQ
  cmp w10,NOP_OR
  csel w1,w1,w2,EQ
  cmp w10,NOP_XOR
  mov w2,0x40000000
  csel w1,w2,w1,EQ
  orr w0,w0,w1
  orr w11,w0,w8,lsl 5
  mov w1,16
  bl Lnum_dest
  mov w9,w0
  orr w0,w11,w9
  str w0,[J],4
  b Lnum_finish_int

Lnum_emit_shift:
  ldrb w0,[x27,ND_FLAGS]
  tbnz w0,6,Lnum_emit_none
  str x30,[sp,-16]!
  ldr w0,[x27,ND_A]
  mov w1,16
  bl Lnum_int
  mov w8,w0
  ldrb w10,[x27,ND_OP]
  ldr w0,[x27,ND_B]
  bl Lnum_literal
  cbz w0,3f
  ands w1,w1,31
  b.EQ 5f
  mov w3,31
  cmp w10,NOP_SHL
  b.NE 1f
  sub w3,w3,w1
  neg w1,w1
  and w1,w1,31
1:
  jit_ins ubfm w0,w0,0,0
  cmp w10,NOP_SAR
  b.NE 2f
  jit_ins sbfm w0,w0,0,0
2:
  orr w0,w0,w1,lsl 16
  orr w0,w0,w3,lsl 10
  b 4f
3:
  ldr w0,[x27,ND_B]
  mov w1,17
  bl Lnum_int
  mov w9,w0
  sub w10,w10,NOP_SHL
  adr x0,Lnum_shift_ops
  ldr w0,[x0,x10,lsl 2]
  orr w0,w0,w9,lsl 16
4:
  orr w11,w0,w8,lsl 5
  mov w1,16
  bl Lnum_dest
  mov w9,w0
  orr w0,w11,w9
  str w0,[J],4
  b Lnum_finish_int
5:
  // Only the type changes.
  mov w1,16
  bl Lnum_dest
  mov w9,w0
  mov w1,w0
  mov w2,w8
  bl Lnum_copy_low
  b Lnum_finish_int
Lnum_emit_field:
  str x30,[sp,-16]!
  ldr w0,[x27,ND_A]
  mov w1,16
  bl Lnum_int
  mov w8,w0
  ldr w0,[x27,ND_IMM]
  b 4b
Lnum_emit_addsh:
  str x30,[sp,-16]!
  bl Lnum_operands
  ldr w0,[x27,ND_IMM]
  orr w0,w0,w9,lsl 16
  b 4b
Lnum_shift_ops:
  lsl w0,w0,w0
  asr w0,w0,w0
  lsr w0,w0,w0

Lnum_emit_int:
  str x30,[sp,-16]!
  ldr w0,[x27,ND_A]
  mov w1,30
  bl Lnum_fp
  mov w2,w0
  mov w8,15
  jit_exact_int w8
  mov w0,1
  bl Lnum_guard
  mov w1,16
  bl Lnum_dest
  mov w9,w0
  mov w1,w0
  mov w2,15
  bl Lnum_copy
  b Lnum_finish_int
// Only a tagged value gets here.
Lnum_emit_number:
  str x30,[sp,-16]!
  ldr w0,[x27,ND_A]
  num_type w4,w0
  cmp w4,NT_BOOL
  b.EQ 1f
  mov w1,31
  bl Lnum_fp
  mov w8,w0
  mov w1,31
  bl Lnum_dest
  mov w9,w0
  mov w1,w0
  mov w2,w8
  bl Lnum_copy_fp
  b Lnum_finish_int
1:
  mov w1,16
  bl Lnum_int
  mov w8,w0
  mov w1,16
  bl Lnum_dest
  mov w9,w0
  mov w1,w0
  mov w2,w8
  bl Lnum_copy
  b Lnum_finish_int

// Compare the operands of this node. Returns the condition in w0.
Lnum_flags:
  str x30,[sp,-16]!
  ldp w8,w9,[x27,ND_A]
  num_type w4,w8
  num_type w5,w9
  cmp w4,NT_WIDE
  ccmp w5,NT_WIDE,2,LS
  b.HI 6f
  // These types are clear or right in the upper half: UINT and WIDE.
  eor w11,w4,1
  and w11,w11,1
  eor w12,w5,1
  and w12,w12,1
  cmp w4,NT_WIDE
  ccmp w5,NT_WIDE,4,NE
  b.EQ 3f
  cmp w11,w12
  b.EQ 1f
  // A constant that is not negative fits either way.
  mov w0,w9
  cbnz w11,11f
  mov w0,w8
11:
  bl Lnum_literal
  cbz w0,3f
  tbnz w1,31,3f
  mov w11,1
1:
  mov w10,w11
  mov w0,w8
  mov w1,16
  bl Lnum_int
  mov w8,w0
  mov w0,w9
  bl Lnum_literal
  cbz w0,2f
  cmp w1,4095
  b.HI 2f
  jit_ins cmp w0,0
  orr w0,w0,w1,lsl 10
  b 21f
2:
  mov w0,w9
  mov w1,17
  bl Lnum_int
  mov w1,w0
  jit_ins cmp w0,w0
  orr w0,w0,w1,lsl 16
21:
  orr w0,w0,w8,lsl 5
  str w0,[J],4
  b 7f
3:
  // One signed and one unsigned operand compare in 64 bits.
  mov w10,0
  mov w0,w8
  mov w1,16
  bl Lnum_int
  mov w8,w0
  cbnz w11,31f
  jit_ins sxtw x16,w0
  orr w0,w0,w8,lsl 5
  str w0,[J],4
  mov w8,16
31:
  mov w0,w9
  mov w1,17
  bl Lnum_int
  mov w9,w0
  cbnz w12,32f
  jit_ins sxtw x17,w0
  orr w0,w0,w9,lsl 5
  str w0,[J],4
  mov w9,17
32:
  jit_ins cmp x0,x0
  orr w0,w0,w8,lsl 5
  orr w0,w0,w9,lsl 16
  str w0,[J],4
  b 7f
6:
  mov w10,2
  mov w0,w8
  mov w1,30
  bl Lnum_fp
  mov w8,w0
  mov w0,w9
  mov w1,29
  bl Lnum_fp
  mov w9,w0
  jit_ins fcmp d0,d0
  orr w0,w0,w8,lsl 5
  orr w0,w0,w9,lsl 16
  str w0,[J],4
7:
  ldr x0,[x27,ND_IMM]
  sub x0,x0,OP_TestLt
  adr x1,Lnum_conditions
  add x1,x1,x10,lsl 3
  ldrb w0,[x1,x0]
  ldr x30,[sp],16
  ret
Lnum_conditions:
  // Lt, Gt, Le, Ge, Eq, Ne, Seq, Sne: signed, unsigned, double
  .byte 11,12,13,10,0,1,0,1
  .byte 3,8,9,2,0,1,0,1
  .byte 4,12,9,10,0,1,0,1
Lnum_emit_compare:
  str x30,[sp,-16]!
  bl Lnum_flags
  ldrb w1,[x27,ND_FLAGS]
  tbz w1,3,Lnum_set
  str x0,[x24,NUM_CHANGED]
  ldr x30,[sp],16
  ret
// Write condition w0 as a boolean.
Lnum_set:
  mov w8,w0
  mov w1,16
  bl Lnum_dest
  mov w9,w0
  jit_ins cset w0,NE
  bic w0,w0,0xf000
  eor w8,w8,1
  orr w0,w0,w8,lsl 12
  orr w0,w0,w9
  str w0,[J],4
  b Lnum_finish_int
// Set the flags to NE if ND_A is truthy.
Lnum_truth:
  str x30,[sp,-16]!
  ldr w0,[x27,ND_A]
  num_type w4,w0
  cmp w4,NT_WIDE
  b.HI 1f
  mov w1,16
  bl Lnum_int
  mov w8,w0
  jit_ins cmp w0,0
  orr w0,w0,w8,lsl 5
  str w0,[J],4
  ldr x30,[sp],16
  ret
1:
  mov w1,31
  bl Lnum_fp
  mov w8,w0
  jit_ins fcmp d0,0.0
  orr w0,w0,w8,lsl 5
  str w0,[J],4
  jit_emit cset w16,NE
  jit_emit ccmp w16,0,4,VC
  ldr x30,[sp],16
  ret
Lnum_emit_not:
  str x30,[sp,-16]!
  bl Lnum_truth
  mov w0,0
  b Lnum_set

// Emit branch w0 to block record x1, or to where that one only jumps.
Lnum_goto:
  stp x30,x0,[sp,-32]!
  ldr w2,[x1,BK_FORWARD]
  num_block x1,w2
  str x1,[sp,16]
  mov x0,16
  bl Ljit_alloc
  str x0,[sp,24]
  bl Ljit_here
  ldp x2,x3,[sp,16]
  ldr w1,[x2,BK_LABEL]
  cbz w1,1f
  sub w1,w1,1
  bl Ljit_fix
  b 2f
1:
  // The block does not have a place yet.
  ldr x1,[x2,BK_PATCHES]
  stp x1,x0,[x3]
  str x3,[x2,BK_PATCHES]
2:
  ldr x0,[sp,8]
  str w0,[J],4
  ldr x30,[sp],32
  ret
// In: x0 = edge. Out: w0 = 1 if it leaves a loop, x1 = its block record.
// Clobbers: x2.
Lnum_leaves:
  ldr x0,[x0,EDGE_BLOCK]
  num_block x1,w0
  ldr w0,[x27,ND_BLOCK]
  num_block x2,w0
  ldr w0,[x1,BK_DEPTH]
  ldr w2,[x2,BK_DEPTH]
  cmp w0,w2
  cset w0,LO
  ret
// Emit branch w0 to moves away from the main code, then to block x1.
Lnum_aside:
  stp x30,x1,[sp,-32]!
  str w0,[sp,16]
  bl Ljit_here
  str x0,[sp,24]
  ldr w0,[sp,16]
  str w0,[J],4
  bl Ljit_cold_begin
  bl Ljit_here
  mov x1,x0
  ldr x0,[sp,24]
  bl Ljit_fix
  bl Lnum_move
  ldr x1,[sp,8]
  mov w0,0x14000000
  bl Lnum_goto
  bl Ljit_cold_end
  ldr x30,[sp],32
  ret
Lnum_emit_jump:
  ldrb w0,[x27,ND_FLAGS]
  tbnz w0,3,Lnum_emit_none
  str x30,[sp,-16]!
  ldr x0,[x27,ND_IMM]
  bl Lnum_plan
  bl Lnum_move
  ldr x1,[x27,ND_IMM]
  ldr x1,[x1,EDGE_BLOCK]
  num_block x1,w1
  // The next block needs no branch.
  ldr w2,[x1,BK_FIRST]
  add w3,w28,1
  cmp w2,w3
  b.EQ 1f
  mov w0,0x14000000
  ldr x30,[sp],16
  b Lnum_goto
1:
  ldr x30,[sp],16
  ret
Lnum_emit_branch:
  str x30,[sp,-32]!
  ldr w0,[x27,ND_A]
  num_node x3,w0
  ldrb w1,[x3,ND_FLAGS]
  ldr x0,[x24,NUM_CHANGED]
  tbnz w1,3,1f
  bl Lnum_truth
  mov w0,1
1:
  ldr w1,[x27,ND_B]
  eor w1,w1,1
  eor w8,w0,w1
  mov w1,0x54000000
  orr w8,w8,w1
  str w8,[sp,16]
  // A jump over the next jump: negate the condition and drop that one.
  add x0,x27,1<<ND_SHIFT
  ldrb w1,[x0,ND_OP]
  cmp w1,NOP_JUMP
  b.NE 2f
  ldr x1,[x27,ND_IMM]
  ldr x1,[x1,EDGE_BLOCK]
  num_block x2,w1
  ldr w2,[x2,BK_FIRST]
  add w1,w28,2
  cmp w1,w2
  b.NE 2f
  ldr x0,[x0,ND_IMM]
  str x0,[sp,24]
  bl Lnum_plan
  cbz w0,11f
  ldr x0,[sp,24]
  bl Lnum_leaves
  cbz w0,2f
11:
  add x1,x27,1<<ND_SHIFT
  ldrb w0,[x1,ND_FLAGS]
  orr w0,w0,NF_FUSED
  strb w0,[x1,ND_FLAGS]
  ldr x0,[sp,24]
  bl Lnum_leaves
  ldr w0,[sp,16]
  eor w0,w0,1
  ldr x2,[x24,NUM_NMOVES]
  adr x30,12f
  cbz x2,Lnum_goto
  b Lnum_aside
12:
  ldr x0,[x27,ND_IMM]
  bl Lnum_plan
  bl Lnum_move
  ldr x30,[sp],32
  ret
2:
  ldr x0,[x27,ND_IMM]
  bl Lnum_plan
  ldr w8,[sp,16]
  ldr x1,[x27,ND_IMM]
  ldr x1,[x1,EDGE_BLOCK]
  num_block x1,w1
  cbnz w0,3f
  mov w0,w8
  ldr x30,[sp],32
  b Lnum_goto
3:
  // The moves run only on the taken edge.
  str x1,[sp,24]
  ldr x0,[x27,ND_IMM]
  bl Lnum_leaves
  cbz w0,4f
  ldr w0,[sp,16]
  ldr x30,[sp],32
  b Lnum_aside
4:
  ldr w8,[sp,16]
  str J,[sp,16]
  eor w0,w8,1
  str w0,[J],4
  bl Lnum_move
  ldr x1,[sp,24]
  mov w0,0x14000000
  bl Lnum_goto
  ldr x0,[sp,16]
  ldr x30,[sp],32
  b Ljit_patch

// The place of node x3 in w0: a register, 64 plus a stack slot, or -1.
Lnum_place_of:
  ldrb w0,[x3,ND_REG]
  cmp w0,63
  b.LS 1f
  cmp w0,ND_SPILLED
  mov w0,-1
  b.NE 1f
  ldr w0,[x3,ND_SPILL]
  add w0,w0,64
1:
  ret
// x0 = edge. List the moves into the joins of its block. Returns their
// number in w0. Clobbers x1-x11.
Lnum_plan:
  str x30,[sp,-16]!
  ldp x8,x9,[x0,EDGE_MAP]
  num_block x9,w9
  ldp w10,w11,[x9,BK_FIRST]
  ldr x7,[x24,NUM_MOVES]
  mov w9,0
1:
  cbz w11,3f
  sub w11,w11,1
  num_node x5,w10
  ldrb w0,[x5,ND_REG]
  cmp w0,ND_NONE
  b.EQ 2f
  ldr x0,[x5,ND_IMM]
  ldr w1,[x8,x0,lsl 2]
  num_resolve w1,x3,w4
  bl Lnum_place_of
  mov w2,w0
  ldrb w4,[x3,ND_TYPE]
  mov x3,x5
  bl Lnum_place_of
  ldrb w6,[x5,ND_TYPE]
  // Signed and unsigned numbers have the same bits.
  cmp w4,NT_UINT
  ccmp w6,NT_UINT,2,LS
  ccmp w4,w6,4,HI
  lsl w4,w4,3
  orr w4,w4,w6
  ccmp w4,NT_UINT*8+NT_WIDE,4,NE
  ccmp w0,w2,0,EQ
  b.EQ 2f
  add x0,x7,x9,lsl 3
  stp w1,w10,[x0]
  add w9,w9,1
2:
  add w10,w10,1
  b 1b
3:
  str x9,[x24,NUM_NMOVES]
  mov w0,w9
  ldr x30,[sp],16
  ret
// Emit the listed moves as if they ran at once.
// [sp,16] = value held in a scratch register for a cycle, its old place.
Lnum_move:
  stp x30,xzr,[sp,-48]!
  str xzr,[sp,16]
Lnum_move_next:
  ldr x9,[x24,NUM_MOVES]
  ldr x10,[x24,NUM_NMOVES]
  cbz x10,Lnum_moved
  mov x11,0
1:
  // Take a move whose target no other move reads.
  add x12,x9,x11,lsl 3
  ldr w12,[x12]
  add x13,x9,x11,lsl 3
  ldr w13,[x13,4]
  num_node x3,w13
  bl Lnum_place_of
  mov w8,w0
  mov x14,0
2:
  cmp x14,x11
  b.EQ 3f
  add x1,x9,x14,lsl 3
  ldr w1,[x1]
  num_node x3,w1
  bl Lnum_place_of
  cmp w0,w8
  b.EQ 4f
3:
  add x14,x14,1
  cmp x14,x10
  b.LO 2b
  b Lnum_move_one
4:
  add x11,x11,1
  cmp x11,x10
  b.LO 1b
  // Only cycles are left. Free the place of the first source.
  ldr w12,[x9]
  ldr w1,[sp,16]
  cbz w1,6f
  mov x11,0
5:
  add x0,x9,x11,lsl 3
  ldr w0,[x0]
  cmp w0,w1
  b.EQ Lnum_fail
  add x11,x11,1
  cmp x11,x10
  b.LO 5b
  num_node x3,w1
  ldr w0,[sp,20]
  strb w0,[x3,ND_REG]
6:
  num_node x3,w12
  ldrb w13,[x3,ND_REG]
  stp w12,w13,[sp,16]
  ldrb w4,[x3,ND_TYPE]
  mov w1,15
  cmp w4,NT_DOUBLE
  b.NE 7f
  mov w1,29
7:
  mov w8,w1
  mov w11,w4
  bl Lnum_place
  mov w2,w0
  mov w1,w8
  cmp w11,NT_DOUBLE
  b.EQ 8f
  bl Lnum_copy
  b 9f
8:
  bl Lnum_copy_fp
  add w8,w8,NUM_FLOAT
9:
  num_node x3,w12
  strb w8,[x3,ND_REG]
  b Lnum_move_next
// w12 = source, w13 = target, x11 = index.
Lnum_move_one:
  sub x10,x10,1
  str x10,[x24,NUM_NMOVES]
  ldr x0,[x9,x10,lsl 3]
  str x0,[x9,x11,lsl 3]
  num_node x8,w13
  ldrb w9,[x8,ND_REG]
  ldrb w4,[x8,ND_TYPE]
  cmp w9,63
  mov w1,16
  mov w2,31
  cmp w4,NT_DOUBLE
  csel w1,w2,w1,EQ
  cmp w9,63
  csel w9,w1,w9,HI
  and w9,w9,31
  mov w1,w9
  mov w0,w12
  cmp w4,NT_DOUBLE
  b.EQ 2f
  b.HI 1f
  cmp w4,NT_WIDE
  b.EQ 12f
  num_resolve w0,x3,w4
  ldrb w10,[x3,ND_TYPE]
  bl Lnum_int
  mov w2,w0
  mov w1,w9
  mov w3,w10
  mov w4,0
  bl Lnum_copy_typed
  b 3f
12:
  bl Lnum_wide
  b 11f
1:
  bl Lnum_box
11:
  mov w2,w0
  mov w1,w9
  bl Lnum_copy
  b 3f
2:
  bl Lnum_fp
  mov w2,w0
  mov w1,w9
  bl Lnum_copy_fp
3:
  ldrb w0,[x8,ND_REG]
  cmp w0,ND_SPILLED
  b.NE Lnum_move_next
  mov x4,x8
  mov w1,w9
  bl Lnum_put
  b Lnum_move_next
Lnum_moved:
  ldp w1,w0,[sp,16]
  cbz w1,1f
  num_node x3,w1
  strb w0,[x3,ND_REG]
1:
  ldr x30,[sp],48
  ret

// Load the address of binding x8 (depth and slot, or a global in bit 32)
// Out: w2 = base register, x3 = offset. Clobbers x0, x1, x4, x5.
Lnum_binding:
  str x30,[sp,-16]!
  tbnz x8,32,2f
  jit_emit ldr x16,[x20]
  and w5,w8,0xffff
1:
  cbz w5,11f
  jit_emit ldr x16,[x16]
  sub w5,w5,1
  b 1b
11:
  ubfx w3,w8,16,16
  lsl x3,x3,3
  add x3,x3,8
  mov w2,16
  ldr x30,[sp],16
  ret
2:
  mov w3,w8
  lsl x3,x3,3
  mov w2,16
  ldr x30,[sp],16
  b Ljit_global_base
Lnum_emit_binding:
  str x30,[sp,-16]!
  ldrb w0,[x27,ND_FLAGS]
  tbnz w0,2,1f
  ldrb w0,[x27,ND_REG]
  cmp w0,ND_NONE
  b.EQ 1f
  ldr x8,[x27,ND_IMM]
  ldrb w0,[x27,ND_OP]
  cmp w0,NOP_LDGLOB
  cset x0,EQ
  orr x8,x8,x0,lsl 32
  mov w1,17
  bl Lnum_dest
  mov w9,w0
  bl Lnum_binding
  mov w1,w9
  opt_mem ldr x0,[x0]
  b Lnum_finish_int
1:
  ldr x30,[sp],16
  ret
Lnum_emit_put:
  str x30,[sp,-16]!
  ldr w0,[x27,ND_A]
  mov w1,17
  bl Lnum_box
  mov w9,w0
  ldr x8,[x27,ND_IMM]
  ldrb w0,[x27,ND_OP]
  cmp w0,NOP_STGLOB
  cset x0,EQ
  orr x8,x8,x0,lsl 32
  bl Lnum_binding
  mov w1,w9
  ldr x30,[sp],16
  b Ljit_heap_field

// Load the registers of each view in mask w8. Without the expected memory
// the length is zero, so that the first access leaves.
Lnum_load_views:
  str x30,[sp,-32]!
1:
  rbit w0,w8
  clz w0,w0
  cmp w0,32
  b.EQ 9f
  sub w1,w8,1
  and w8,w8,w1
  str w8,[sp,8]
  add x9,x24,NUM_VIEWS-NV_SIZE
  add x9,x9,x0,lsl NV_SHIFT
  str x9,[sp,16]
  ldr w1,[x9,NV_LABEL]
  cbnz w1,8f
  bl Ljit_cold_begin
  bl Ljit_here
  str x0,[x24,NUM_FAIL]
  ldr x9,[sp,16]
  ldrb w1,[x9,NV_LENGTH]
  jit_ins mov x0,0
  orr w0,w0,w1
  str w0,[J],4
  jit_emit ret
  bl Ljit_here
  str w0,[x9,NV_LABEL]
2:
  ldr x11,[sp,16]
  bl Lnum_check_view
  ldr x9,[x9,NV_NEXT]
  cbnz x9,2b
  jit_emit ret
  bl Lnum_view_row
  cbz x3,3f
  mov x12,x3
  ldr w0,[x11,NV_LABEL]
  str x0,[x24,NUM_FAIL]
  bl Ljit_here
  str w0,[x11,NV_LABEL]
  bl Lnum_known_views
3:
  bl Ljit_cold_end
8:
  bl Ljit_here
  ldr x9,[sp,16]
  ldr w1,[x9,NV_LABEL]
  bl Ljit_fix
  mov w0,0x94000000
  str w0,[J],4
  ldr w8,[sp,8]
  b 1b
9:
  ldr x30,[sp],32
  ret
// In: x11 = first view. Out: x3 = its row in VIEW_CACHE, or 0. There are
// rows for the two pairs of registers that come first.
Lnum_view_row:
  ldrb w3,[x11,NV_LENGTH]
  sub w3,w3,26
  cbz w3,1f
  cmp w3,2
  mov x3,VIEW_CACHE+VIEW_ROW
  csel x3,x3,xzr,EQ
  ret
1:
  mov x3,VIEW_CACHE
  ret
// Take the memory from row x12 if it has the arrays that start with view
// x11. Otherwise go to NUM_FAIL. Clobbers x0-x10, x13 and x14.
Lnum_known_views:
  str x30,[sp,-16]!
  mov x9,x11
  mov w14,-1
1:
  ldr x8,[x9]
  tbnz x8,32,3f
  // The bindings of one context share its address in x15.
  and w13,w8,0xffff
  ubfx w3,w8,16,16
  cmp w13,w14
  lsl x3,x3,3
  add x3,x3,8
  b.EQ 22f
  mov w14,w13
  jit_emit ldr x15,[x20]
2:
  cbz w13,22f
  jit_emit ldr x15,[x15]
  sub w13,w13,1
  b 2b
22:
  mov w2,15
  b 4f
3:
  bl Lnum_binding
4:
  mov w1,16
  opt_mem ldr x0,[x0]
  mov w1,17
  mov w2,22
  ldr x8,[x9]
  lsr x3,x8,40
  add x3,x12,x3,lsl 3
  add x3,x3,VIEW_ARRAYS-8
  opt_mem ldr x0,[x0]
  jit_emit cmp x16,x17
  bl Lnum_unless
  ldr x9,[x9,NV_NEXT]
  cbnz x9,1b
  ldrb w1,[x11,NV_LENGTH]
  mov w2,22
  add x3,x12,VIEW_BYTES
  opt_mem ldr x0,[x0]
  ldrb w1,[x11,NV_DATA]
  mov w2,22
  mov x3,x12
  opt_mem ldr x0,[x0]
  jit_emit ret
  ldr x30,[sp],16
  ret
// Start row x12 again if it is not about this memory. w1 = data register,
// w10 = register with the length. Clobbers x0-x8.
Lnum_view_begin:
  stp x30,x1,[sp,-16]!
  mov w1,17
  mov w2,22
  mov x3,x12
  opt_mem ldr x0,[x0]
  ldr w1,[sp,8]
  jit_ins cmp x17,x0
  orr w0,w0,w1,lsl 16
  str w0,[J],4
  mov w1,17
  mov w2,22
  add x3,x12,VIEW_BYTES
  opt_mem ldr x0,[x0]
  jit_ins ccmp x17,x0,0,EQ
  orr w0,w0,w10,lsl 16
  str w0,[J],4
  jit_emit b.EQ .+40
  jit_emit mov x17,ObjTag
  jit_emit add x15,x22,0x2000
  sub w8,w12,0x2000
  add w8,w8,VIEW_ARRAYS
  lsl w8,w8,12
  jit_ins stp x17,x17,[x15]
  add w0,w0,w8
  .rept 4
  str w0,[J],4
  add w0,w0,2<<15
  .endr
  jit_ins str x17,[x15,VIEW_ARRAYS+64]
  sub w8,w12,0x2000
  add w0,w0,w8,lsl 7
  str w0,[J],4
  ldr w1,[sp,8]
  mov w2,22
  mov x3,x12
  opt_mem str x0,[x0]
  mov w1,w10
  mov w2,22
  add x3,x12,VIEW_BYTES
  opt_mem str x0,[x0]
  ldr x30,[sp],16
  ret
// Check view x9. The first one, x11, sets the registers. The others have
// to see the same memory. Clobbers x0-x8, x10, x12 and x13.
Lnum_check_view:
  str x30,[sp,-16]!
  ldr x8,[x9]
  lsr x10,x8,40
  sub x10,x10,1
  and x8,x8,0x1ffffffff
  bl Lnum_binding
  mov w1,16
  opt_mem ldr x0,[x0]
  mov w8,16
  bl Lnum_check_array
  jit_emit ldp x17,x15,[x16,TYPED_KIND]
  jit_ins cmp x17,TypedMarker
  add w0,w0,w10,lsl 10
  str w0,[J],4
  bl Lnum_unless
  ldrb w0,[x9,NV_STORES]
  cbz w0,1f
  jit_emit ldr x17,[x16,TYPED_FLAGS]
  jit_emit tst x17,TB_IMMUTABLE
  bl Lnum_unless
1:
  num_scale 13,x10
  ldrb w10,[x11,NV_LENGTH]
  ldrb w12,[x11,NV_DATA]
  cmp x9,x11
  b.NE 2f
  jit_ins add x0,xzr,x15,lsl 0
  orr w0,w0,w10
  orr w0,w0,w13,lsl 10
  str w0,[J],4
  jit_ins ldr x0,[x16,TYPED_DATA]
  orr w0,w0,w12
  str w0,[J],4
  // An index is an int32 and may have wrapped by NUM_WRAP.
  jit_ins add x17,x0,NUM_WRAP
  orr w0,w0,w10,lsl 5
  str w0,[J],4
  jit_emit lsr x17,x17,31
  mov w0,0xb5000000
  add w0,w0,17
  ldr x1,[x24,NUM_FAIL]
  bl Lnum_branch_to
  mov w1,w12
  bl Lnum_view_row
  mov x12,x3
  cbz x3,4f
  bl Lnum_view_begin
  b 3f
2:
  jit_ins cmp x0,x15,lsl 0
  orr w0,w0,w10,lsl 5
  orr w0,w0,w13,lsl 10
  str w0,[J],4
  bl Lnum_unless
  jit_emit ldr x17,[x16,TYPED_DATA]
  jit_ins cmp x17,x0
  orr w0,w0,w12,lsl 16
  str w0,[J],4
  bl Lnum_unless
  bl Lnum_view_row
  mov x12,x3
  cbz x3,4f
3:
  // Remember the array. Stores need one that can change.
  jit_emit ldr x15,[x16,TYPED_FLAGS]
  jit_emit mov x17,ObjTag
  jit_emit tst x15,TB_IMMUTABLE
  jit_emit eor x16,x16,x17
  jit_emit csel x16,x16,x17,EQ
  mov w1,16
  mov w2,22
  ldr x8,[x9]
  lsr x3,x8,40
  add x3,x12,x3,lsl 3
  add x3,x3,VIEW_ARRAYS-8
  opt_mem str x0,[x0]
4:
  ldr x30,[sp],16
  ret
// Fail unless the flags say equal. Clobbers x0-x2.
Lnum_unless:
  mov w0,0x54000000
  orr w0,w0,1
  ldr x1,[x24,NUM_FAIL]
  b Lnum_branch_to
// Check that w8 is a typed array and leave its address in x16. Otherwise
// go to NUM_FAIL. Code uses x15 and x17. Clobbers x0-x2.
Lnum_check_array:
  str x30,[sp,-16]!
  jit_emit mov x17,ObjTag
  jit_ins eor x16,x0,x17
  orr w0,w0,w8,lsl 5
  str w0,[J],4
  jit_emit sub x17,x16,x22
  jit_emit mov x15,SCRIPT_BYTES
  jit_emit cmp x17,x15
  mov w0,0x54000000
  orr w0,w0,2
  ldr x1,[x24,NUM_FAIL]
  bl Lnum_branch_to
  jit_emit ldr x17,[x16,8]
  jit_emit cmp x17,TypedMarker
  ldr x30,[sp],16
  b Lnum_unless

.p2align 2
Lnum_loads:
  ldrsb w0,[x0,x0]
  ldrb w0,[x0,x0]
  ldrb w0,[x0,x0]
  ldrsh w0,[x0,x0,lsl 1]
  ldrh w0,[x0,x0,lsl 1]
  ldr w0,[x0,x0,lsl 2]
  ldr w0,[x0,x0,lsl 2]
  ldr s31,[x0,x0,lsl 2]
  ldr d0,[x0,x0,lsl 3]
Lnum_stores:
  strb w0,[x0,x0]
  strb w0,[x0,x0]
  str b31,[x0,x0]
  strh w0,[x0,x0,lsl 1]
  strh w0,[x0,x0,lsl 1]
  str w0,[x0,x0,lsl 2]
  str w0,[x0,x0,lsl 2]
  str s31,[x0,x0,lsl 2]
  str d0,[x0,x0,lsl 3]
// Check the array and index of this node.
// Out: w8 = index, w9 = data register, w10 = position of a branch taken
// out of bounds if the node may not leave there, or 0.
Lnum_access:
  str x30,[sp,-32]!
  ldrb w0,[x27,ND_FLAGS]
  tbnz w0,4,1f
  bl Lnum_stub
1:
  ldr w1,[x27,ND_C]
  mov w9,16
  mov w10,30
  cbz w1,1f
  add x2,x24,NUM_VIEWS-NV_SIZE
  add x2,x2,x1,lsl NV_SHIFT
  ldrb w10,[x2,NV_LENGTH]
  ldrb w9,[x2,NV_DATA]
  b 3f
1:
  ldr w0,[x27,ND_A]
  num_type w4,w0
  cmp w4,NT_TAGGED
  b.NE Lnum_fail
  mov w1,16
  bl Lnum_box
  mov w8,w0
  ldr x0,[x24,NUM_STUB]
  str x0,[x24,NUM_FAIL]
  bl Lnum_check_array
  jit_emit ldp x17,x30,[x16,TYPED_KIND]
  jit_ins cmp x17,TypedMarker
  ldr x1,[x27,ND_IMM]
  add w0,w0,w1,lsl 10
  str w0,[J],4
  mov w0,1
  bl Lnum_guard
  ldrb w0,[x27,ND_OP]
  cmp w0,NOP_STORE
  b.NE 2f
  jit_emit ldr x17,[x16,TYPED_FLAGS]
  jit_emit tst x17,TB_IMMUTABLE
  mov w0,1
  bl Lnum_guard
2:
  jit_emit lsr x17,x30,31
  mov w0,0xb5000000
  add w0,w0,17
  bl Lnum_leave_on
  jit_emit ldr x16,[x16,TYPED_DATA]
3:
  bl Lnum_index
  b Lnum_access_bounds
// The index in w8, x15 if it has to move. w10 = register with the length.
Lnum_index:
  str x30,[sp,-16]!
  ldr w0,[x27,ND_B]
  num_type w4,w0
  cmp w4,NT_WIDE
  b.HI 4f
  mov w1,15
  bl Lnum_int
  mov w8,w0
  b 5f
4:
  cmp w10,30
  b.NE 41f
  // Keep the length away from the conversion.
  jit_emit fmov d29,x30
41:
  ldr w0,[x27,ND_B]
  mov w1,30
  bl Lnum_fp
  mov w2,w0
  mov w8,15
  jit_exact_int w8,0
  mov w0,1
  bl Lnum_guard
  cmp w10,30
  b.NE 5f
  jit_emit fmov x30,d29
5:
  ldr x30,[sp],16
  ret
Lnum_access_bounds:
  ldrb w0,[x27,ND_FLAGS]
  tbz w0,4,11f
  mov w10,0
  ldr x30,[sp],32
  ret
11:
  // A negative index is a large one here. The length of a view is in bytes.
  mov x3,0
  ldr w1,[x27,ND_C]
  cbz w1,1f
  ldr x1,[x27,ND_IMM]
  num_scale 3,x1
1:
  jit_ins cmp x0,x0,lsl 0
  orr w0,w0,w10,lsl 5
  orr w0,w0,w8,lsl 16
  orr w0,w0,w3,lsl 10
  str w0,[J],4
  mov w11,w10
  mov w10,0
  ldrb w0,[x27,ND_FLAGS]
  tbnz w0,1,6f
  mov w0,9
  bl Lnum_guard
  ldr x30,[sp],32
  ret
6:
  // This access has been out of bounds before. Leave only if there is
  // no array at all.
  jit_emit b.HI .+8
  mov w0,0xb4000000
  orr w0,w0,w11
  bl Lnum_leave_on
  bl Ljit_here
  mov w10,w0
  jit_emit b.LS .
  ldr x30,[sp],32
  ret
Lnum_emit_element:
  str x30,[sp,-16]!
  mov w10,0
  bl Lnum_index
  mov w9,w8
  ldr w0,[x27,ND_A]
  mov w1,16
  bl Lnum_box
  mov w8,w0
  jit_emit mov x17,ArrTag
  jit_ins eor x16,x0,x17
  orr w0,w0,w8,lsl 5
  str w0,[J],4
  jit_emit sub x17,x16,x22
  jit_emit mov x30,SCRIPT_BYTES
  jit_emit cmp x17,x30
  mov w0,2
  bl Lnum_guard
  jit_emit ldr x17,[x16]
  jit_ins cmp x0,x17
  orr w0,w0,w9,lsl 5
  str w0,[J],4
  mov w0,2
  bl Lnum_guard
  jit_emit ldr x16,[x16,16]
  jit_ins ldr x17,[x16,x0,lsl 3]
  orr w0,w0,w9,lsl 16
  str w0,[J],4
  jit_emit sub x16,x17,x25
  jit_emit cmp x16,ArrayHole
  mov w0,0
  bl Lnum_guard
  // Arrays can hold compact integers.
  jit_emit lsr x16,x16,32
  jit_emit cmp x16,(IntTag-Tag)>>32
  jit_emit b.NE .+12
  jit_emit scvtf d31,w17
  jit_emit fmov x17,d31
  mov w1,17
  bl Lnum_dest
  mov w9,w0
  mov w1,w0
  mov w2,17
  bl Lnum_copy
  b Lnum_finish_int
Lnum_emit_load:
  str x30,[sp,-32]!
  bl Lnum_access
  str w10,[sp,16]
  ldr x11,[x27,ND_IMM]
  mov w1,16
  mov w2,31
  cmp x11,7
  csel w1,w1,w2,LO
  bl Lnum_dest
  mov w12,w0
  adr x0,Lnum_loads
  ldr w0,[x0,x11,lsl 2]
  orr w0,w0,w9,lsl 5
  orr w0,w0,w8,lsl 16
  cmp x11,7
  b.EQ 2f
  orr w0,w0,w12
2:
  str w0,[J],4
  b.NE 3f
  jit_ins fcvt d0,s31
  orr w0,w0,w12
  str w0,[J],4
3:
  ldr w10,[sp,16]
  cbz w10,4f
  // Out of bounds reads zero after a conversion to int32.
  jit_emit b .+8
  ldr x1,[CTX,JIT_OUT]
  add x0,x1,w10,uxtw
  bl Ljit_patch
  jit_ins mov w0,0
  orr w0,w0,w12
  str w0,[J],4
4:
  mov w1,w12
  bl Lnum_done
  ldr x30,[sp],32
  ret
Lnum_emit_store:
  str x30,[sp,-32]!
  bl Lnum_access
  str w10,[sp,16]
  ldr x11,[x27,ND_IMM]
  ldr w0,[x27,ND_HINT]
  cmp x11,2
  ccmp x11,7,0,NE
  b.HS 1f
  cmp x11,2
  b.EQ 1f
  mov w1,17
  bl Lnum_int
  mov w12,w0
  b 4f
1:
  mov w1,30
  bl Lnum_fp
  mov w12,w0
  cmp x11,8
  b.EQ 4f
  cmp x11,7
  b.EQ 2f
  jit_ins fcvtnu d31,d0
  orr w0,w0,w12,lsl 5
  str w0,[J],4
  jit_emit uqxtn s31,d31
  jit_emit uqxtn h31,s31
  jit_emit uqxtn b31,h31
  b 3f
2:
  jit_ins fcvt s31,d0
  orr w0,w0,w12,lsl 5
  str w0,[J],4
3:
  mov w12,0
4:
  adr x0,Lnum_stores
  ldr w0,[x0,x11,lsl 2]
  orr w0,w0,w9,lsl 5
  orr w0,w0,w8,lsl 16
  orr w0,w0,w12
  bl Ljit_heap_store
  ldr w10,[sp,16]
  cbz w10,5f
  ldr x1,[CTX,JIT_OUT]
  add x0,x1,w10,uxtw
  bl Ljit_patch
5:
  ldr x30,[sp],32
  ret

.macro num_constants
  ldr x0,[x24,NUM_HIGH]
  cbz x0,989f
  jit_emit mov x24,SCRIPT_BYTES
  jit_emit mov x26,ArrTag
  jit_emit mov x27,ObjTag
  jit_emit mov x28,FnTag
989:
.endm
Lnum_emit_return:
  str x30,[sp,-16]!
  ldr w0,[x27,ND_A]
  mov w1,23
  bl Lnum_box
  mov w2,w0
  mov w1,23
  bl Lnum_copy
  num_constants
  bl Ljit_return_acc
  ldr x30,[sp],16
  ret
Lnum_emit_callee:
  str x30,[sp,-16]!
  ldr w0,[x27,ND_A]
  mov w1,16
  bl Lnum_box
  mov w8,w0
  jit_emit mov x17,FnTag
  jit_ins eor x16,x0,x17
  orr w0,w0,w8,lsl 5
  str w0,[J],4
  jit_emit sub x17,x16,x22
  jit_emit mov x30,SCRIPT_BYTES
  jit_emit cmp x17,x30
  mov w0,2
  bl Lnum_guard
  jit_emit ldr x17,[x16,8]
  mov w1,30
  ldr x2,[x27,ND_IMM]
  bl Ljit_imm
  jit_emit cmp x17,x30
  mov w0,1
  bl Lnum_guard
  ldr x30,[sp],16
  ret
Lnum_emit_debug:
  str x30,[sp,-16]!
  jit_emit ldr w16,[x22,DEBUG_ARMED]
  mov w0,0x35000000
  add w0,w0,16
  bl Lnum_leave_on
  ldr x30,[sp],16
  ret
Lnum_emit_exit:
  str x30,[sp,-16]!
  mov w0,0x14000000
  bl Lnum_leave_on
  ldr x30,[sp],16
  ret

// w10 = 0 to store or 1 to load the registers that live across this call.
// A register that keeps its value needs one store in straight code.
Lnum_save:
  str x30,[sp,-16]!
  ldr x0,[x24,NUM_USED]
  add x0,x0,x28,lsl 3
  ldp x9,x0,[x0,-8]
  and x9,x9,x0
  // The C library keeps x19-x28 and d8-d15.
  ldrb w1,[x27,ND_OP]
  mov x2,0x1ff80000
  movk x2,0xff00,lsl 32
  bic x2,x9,x2
  cmp w1,NOP_MATH
  csel x9,x2,x9,EQ
  mov w8,0
1:
  lsr x0,x9,x8
  tbz x0,0,4f
  ldrb w0,[x27,ND_REG]
  cmp w0,w8
  b.EQ 4f
  cbnz w10,2f
  ldr x3,[x24,NUM_BLOCK]
  add x1,x24,NUM_OWNERS
  ldr w2,[x1,x8,lsl 2]
  cmp w2,w3
  b.EQ 4f
  str w3,[x1,x8,lsl 2]
2:
  ldr x3,[x24,NUM_SAVES]
  add x3,x3,x8,lsl 3
  and w1,w8,31
  mov w2,31
  tbnz w8,5,3f
  opt_ins str x0,[x0]
  b 31f
3:
  opt_ins str d0,[x0]
31:
  orr w0,w0,w10,lsl 22
  bl Ljit_putm
4:
  add w8,w8,1
  cmp w8,64
  b.LO 1b
  ldr x30,[sp],16
  ret
// w1 = register, w9 = offset in the frame of the callee.
Lnum_outgoing:
  ldr x3,[x24,NUM_AREA]
  sub x3,x3,80
  add x3,x3,w9,sxtw
  mov w2,31
  opt_ins str x0,[x0]
  b Ljit_putm
Lnum_emit_call:
  stp x30,xzr,[sp,-48]!
  mov w10,0
  bl Lnum_save
  ldr x13,[x27,ND_IMM]
  ldr w12,[x27,ND_B]
1:
  // Arguments are below the frame, first one on top.
  cbz w12,2f
  add w0,w12,1
  ldr w0,[x13,x0,lsl 2]
  mov w1,16
  bl Lnum_box
  mov w1,w0
  neg w9,w12,lsl 3
  bl Lnum_outgoing
  sub w12,w12,1
  b 1b
2:
  ldr w0,[x13,4]
  num_resolve w0,x3,w4
  ldr x1,[x3,ND_IMM]
  cmp w4,NOP_CONST
  ccmp x1,JS_TAG,0,EQ
  cset w1,NE
  str w1,[sp,16]
  mov w1,16
  bl Lnum_box
  mov w1,w0
  mov w9,FRAME_THIS
  bl Lnum_outgoing
  ldr w0,[x13]
  mov w1,12
  bl Lnum_box
  mov w2,w0
  mov w1,12
  bl Lnum_copy
  mov w1,12
  mov w9,FRAME_CALLEE
  bl Lnum_outgoing
  num_constants
  ldr x1,[x24,NUM_AREA]
  sub x1,x1,80
  jit_ins add x11,sp,0
  orr w0,w0,w1,lsl 10
  str w0,[J],4
  ldr w2,[x27,ND_B]
  mov w1,10
  bl Ljit_imm
  ldur x10,[x13,-8]
  ldur x11,[x10,6]
  ldr w2,[x27,ND_B]
  cbz x11,8f
  opt_frame_fit x11,x2,x12,6f
  ldr x1,[x11,FLAGS]
  tbnz x1,14,3f
  ldr w1,[sp,16]
  cbnz w1,6f
3:
  bl Ljit_next_stub
  jit_emit eor x13,x12,x28
  jit_emit sub x14,x13,x22
  jit_emit cmp x14,x24
  jit_ins b.HS .
  bl Ljit_bcold
  jit_emit ldr x14,[x13,8]
  mov w1,16
  mov x2,x11
  bl Ljit_imm
  jit_emit cmp x14,x16
  jit_ins b.NE .
  bl Ljit_bcold
  ldr x1,[x11,FLAGS]
  tbnz x1,14,4f
  jit_emit ldr x1,[x22,ROOT_ENV+RECEIVER]
  jit_emit str x1,[x11,FRAME_THIS]
4:
  jit_ins sub x0,x11,0
  orr w0,w0,w12,lsl 10
  str w0,[J],4
  jit_emit ldr x16,[x13,32]
  jit_emit str x16,[x11,FRAME_CONTEXT]
  jit_emit str xzr,[x11,FRAME_ARGS]
  bl Ljit_enter_fit
  b 9f
6:
  cmn x11,1
  b.NE 8f
  // Several closures share this site.
  bl Ljit_next_stub
  jit_emit eor x13,x12,x28
  jit_emit sub x14,x13,x22
  jit_emit cmp x14,x24
  jit_ins b.HS .
  bl Ljit_bcold
  jit_emit ldr x14,[x13,8]
  bl Ljit_dynamic_frame
  bl Ljit_enter_frame
  b 9f
8:
  jit_emit ldr x16,[x22,RT_CALL]
  jit_emit blr x16
9:
  ldrb w0,[x27,ND_REG]
  cmp w0,ND_NONE
  b.EQ 91f
  mov w1,23
  bl Lnum_dest
  mov w1,w0
  mov w2,23
  mov w9,w0
  bl Lnum_copy
  mov w1,w9
  bl Lnum_done
91:
  mov w10,1
  bl Lnum_save
  ldr w8,[x27,ND_HINT]
  ldr x30,[sp],48
  b Lnum_load_views

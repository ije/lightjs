// Small numeric functions become part of their caller. They have no calls or
// loops, and at most a last store, so every exit can run the whole call again.
// The builder works on the callee with its own map, code and block numbers.
// Its blocks keep the map of the caller at the call for the exits.
#define NUM_LEAF_BYTES 192
#define NUM_LOOK 48       // nodes to search for an equal one

// In: x9 = address of a Call
// Out: w0 = blocks that its callee needs, or 0 if it stays a call
//      x10 = descriptor of the callee
// Clobbers: x1-x7, x11
Lnum_leaf:
  str x30,[sp,-16]!
  ldur x10,[x9,6]
  cbz x10,8f
  ldrh w4,[x9,4]
  opt_frame_fit x10,x4,x5,8f
  ldr x5,[x10,FNDESC_CODE]
  ldr x6,[x10,FNDESC_CODE_END]
  sub x4,x6,x5
  cmp x4,NUM_LEAF_BYTES
  b.HI 8f
  ldr x1,[CTX,JIT_DESC]
  ldr x2,[CTX,JIT_CODE]
  sub x2,x9,x2
  mov w3,0
  bl Ljit_marked_at
  cbnz w0,8f
  mov w0,1
  adr x11,Lnum_handlers
  far_addr x4,Lop_length
1:
  cmp x5,x6
  b.HS 9f
  ldrh w7,[x5],2
  ldr w1,[x11,x7,lsl 2]
  cbz w1,8f
  cmp w7,OP_LdaLate
  b.EQ 5f
  cmp w7,OP_Call
  b.EQ 6f
  cmp w7,OP_StaGlobal
  b.EQ 7f
  sub w1,w7,OP_SetTyped
  cmp w1,8
  b.LS 8f
  sub w1,w7,OP_LdaContext
  cmp w1,OP_StaContext-OP_LdaContext
  b.LS 8f
  sub w1,w7,OP_Jmp
  cmp w1,OP_Call-OP_Jmp
  b.HI 3f
  // Only jumps forward are left.
  ldr w1,[x5]
  cmp w7,OP_JmpIfFalse
  ccmp w1,0,1,LS
  b.LE 8f
  add w0,w0,1
3:
  ldrb w1,[x4,x7]
  add x5,x5,x1
  b 1b
5:
  // A lookup of a function of Math ends behind its GetNamed.
  stp x9,x10,[sp,-64]!
  stp x5,x6,[sp,16]
  stp x0,x12,[sp,32]
  stp x13,x8,[sp,48]
  mov x9,x10
  sub x10,x5,2
  bl Lnum_lookup
  mov w1,w0
  ldp x13,x8,[sp,48]
  ldp x0,x12,[sp,32]
  ldp x5,x6,[sp,16]
  ldp x9,x10,[sp],64
  add x5,x5,8+IC_GET
  adr x11,Lnum_handlers
  far_addr x4,Lop_length
  cbnz w1,1b
  b 8f
6:
  // Only calls of these functions are left.
  ldur x1,[x5,4]
  sub x1,x1,JS_TAG
  lsr x2,x1,12
  cbnz x2,8f
  num_is_math w1,w2
  b.LS 3b
  b 8f
7:
  // Nothing can leave after a store that comes last.
  add x5,x5,4
71:
  cmp x5,x6
  b.HS 9f
  ldrh w7,[x5],2
  cmp w7,OP_Return
  b.EQ 71b
  cmp w7,OP_LdaUndefined
  b.LS 71b
8:
  mov w0,0
9:
  ldr x30,[sp],16
  ret

// Exchange the code, map and block numbers of the caller and the callee.
// Clobbers: x0-x4
Lnum_swap:
  add x4,x24,NUM_OTHER
  .irp field,JIT_DESC,JIT_CODE,JIT_CODE+8,JIT_NREGS,JIT_ENTRY
  ldr x0,[CTX,\field]
  ldr x1,[x4]
  str x1,[CTX,\field]
  str x0,[x4],8
  .endr
  ldr x0,[x24,NUM_INDEX]
  ldp x1,x2,[x4]
  str x1,[x24,NUM_INDEX]
  stp x0,STA,[x4]
  mov STA,x2
  ldr x0,[x24,NUM_INNER]
  eor x0,x0,1
  str x0,[x24,NUM_INNER]
  ret

// Continue with the callee of the Call at BCP. w12 = number of its first
// block. x28 = position of the call.
Lnum_inline:
  str x12,[sp,-32]!
  ldur x10,[BCP,6]
  str x10,[sp,8]
  // Slots: callee, this, frame, then the arguments.
  ldrsh w1,[BCP,2]
  mvn w1,w1
  sub w1,w1,2
  str x1,[sp,16]
  ldr x7,[CTX,JIT_NREGS]
  cmp x1,x7
  b.HS Lnum_reject
  ldr w1,[STA,x1,lsl 2]
  cbz w1,Lnum_reject
  mov x2,x10
  mov w0,NOP_CALLEE
  bl Lnum_same
  cbnz w3,0f
  mov w2,0
  bl Lnum_binary
  ldr x10,[sp,8]
  str x10,[x9,ND_IMM]
0:
  bl Lnum_copy_map
  str x28,[x24,NUM_CALLPOS]
  str xzr,[x24,NUM_BRANCHED]
  str x0,[x24,NUM_BASE]
  ldr x1,[x10,FNDESC_CODE]
  ldr x2,[x10,FNDESC_CODE_END]
  ldr x3,[x10,FNDESC_FRAME]
  lsr x3,x3,3
  add x4,x24,NUM_OTHER
  stp x10,x1,[x4],16
  stp x2,x3,[x4],16
  str xzr,[x4]
  add x0,x3,1
  lsl x0,x0,2
  bl Ljit_alloc
  str x0,[x24,NUM_OTHER+48]
  ldr x10,[sp,8]
  ldr x4,[x10,FNDESC_NPARAMS]
  ldr x5,[sp,16]
  add x5,x5,3
  ldr x7,[CTX,JIT_NREGS]
1:
  cbz x4,2f
  cmp x5,x7
  b.HS Lnum_reject
  ldr w1,[STA,x5,lsl 2]
  cbz w1,Lnum_reject
  str w1,[x0],4
  add x5,x5,1
  sub x4,x4,1
  b 1b
2:
  ldr x9,[x10,FNDESC_CODE]
  ldr x11,[x10,FNDESC_CODE_END]
  sub x13,x11,x9
  lsl x0,x13,1
  add x0,x0,8
  bl Ljit_alloc
  str x0,[x24,NUM_OTHER+40]
  // Mark the targets, then number them in their order.
  mov x10,x9
  far_addr x4,Lop_length
3:
  ldrh w7,[x10],2
  cmp w7,OP_Jmp
  b.LO 4f
  cmp w7,OP_JmpIfFalse
  b.HI 4f
  ldrsw x1,[x10]
  add x1,x10,x1,lsl 1
  add x1,x1,4
  sub x1,x1,x9
  cmp x1,x13
  b.HS Lnum_reject
  mov w2,1
  lsl x1,x1,1
  str w2,[x0,x1]
4:
  ldrb w1,[x4,x7]
  add x10,x10,x1
  cmp x10,x11
  b.LO 3b
  ldr x12,[sp],32
5:
  ldr w1,[x0]
  cbz w1,6f
  str w12,[x0]
  add w12,w12,1
6:
  add x0,x0,4
  subs x13,x13,2
  b.HI 5b
  bl Lnum_swap
  ldr BCP,[CTX,JIT_CODE]
  b Lnum_next

// The callee ends. Go on after the call.
Lnum_outline:
  cbnz w27,Lnum_reject
  bl Lnum_swap
  ldr BCP,[CTX,JIT_CODE]
  ldr x0,[x24,NUM_CALLPOS]
  add BCP,BCP,x0
  str xzr,[x24,NUM_CALLPOS]
  b Lnum_skip

// Return value w1 of the callee: jump behind the call. Without a branch
// before, stay in the block.
Lnum_inline_return:
  ldr x0,[x24,NUM_BRANCHED]
  cbnz x0,1f
  // An exit in the last nodes runs the call again too.
  stp x30,x1,[sp,-16]!
  bl Lnum_hold
  ldp x30,x1,[sp],16
  mov w5,w1
  bl Lnum_swap
  mov w1,w5
  ldr BCP,[CTX,JIT_CODE]
  ldr x0,[x24,NUM_CALLPOS]
  add BCP,BCP,x0
  str xzr,[x24,NUM_CALLPOS]
  far_addr x9,Lop_length
  ldrb w2,[x9,OP_Call]
  add x0,x0,x2
  add x0,x0,2
  ldr x9,[CTX,JIT_TARGETS]
  add x9,x9,x0,lsl 2
  ldr x9,[x9]
  cbnz x9,0f
  ldr x9,[x24,NUM_INDEX]
  add x9,x9,x0,lsl 1
  str wzr,[x9]
0:
  bl Lnum_acc
  b Lnum_skip
1:
  stp x30,x1,[sp,-32]!
  mov w0,NOP_JUMP
  bl Lnum_new
  stp x9,x0,[sp,16]
  bl Lnum_hold
  bl Lnum_swap
  ldr x0,[CTX,JIT_NREGS]
  ldr x1,[sp,8]
  str w1,[STA,x0,lsl 2]
  far_addr x9,Lop_length
  ldrb w1,[x9,OP_Call]
  ldr x9,[x24,NUM_CALLPOS]
  add x1,x1,x9
  add x1,x1,2
  ldr x0,[sp,24]
  bl Lnum_edge
  ldr x9,[sp,16]
  str x0,[x9,ND_IMM]
  bl Lnum_swap
  mov w27,0
  ldr x30,[sp],32
  ret

// Inside a callee, an exit at the last node needs all values of the call.
// Clobbers: x0-x6, x16, x17
Lnum_hold:
  ldr x0,[x24,NUM_INNER]
  cbz x0,9f
  str x30,[sp,-16]!
  ldr x6,[x24,NUM_OTHER+24]
1:
  ldr x1,[x24,NUM_BASE]
  ldr w1,[x1,x6,lsl 2]
  cbz w1,2f
  str w1,[sp,8]
  mov x0,x6
  ldr x2,[x24,NUM_CALLPOS]
  bl Ljit_live_at
  cbz w0,2f
  ldr w1,[sp,8]
  ldr x2,[x24,NUM_COUNT]
  bl Lnum_touch
2:
  subs x6,x6,1
  b.PL 1b
  ldr x30,[sp],16
9:
  ret
// Like Ljit_live_at. A callee has no live sets: all its values count, but
// the accumulator only if the next instruction does not write it first.
Lnum_live_at:
  ldr x1,[x24,NUM_INNER]
  cbnz x1,9f
  b Ljit_live_at
9:
  ldr x1,[CTX,JIT_NREGS]
  cmp x0,x1
  mov w0,1
  b.NE 1f
  ldr x1,[CTX,JIT_CODE]
  ldrh w1,[x1,x2]
  sub w2,w1,OP_LdaUndefined
  cmp w2,OP_Ldar-OP_LdaUndefined
  ccmp w1,OP_LdaGlobal,4,HI
  cset w0,NE
  cmp w2,OP_Ldar-OP_LdaUndefined
  csel w0,wzr,w0,LS
1:
  ret

// Look back in this block for the same read or check.
// In: w0 = operation, w1 = ND_A, x2 = ND_IMM. Out: w3 = its node, or 0
// Clobbers: x4-x7, x9. Preserves: x0-x2
Lnum_same:
  ldr x4,[x24,NUM_BLOCK]
  num_block x4,w4
  ldr w4,[x4,BK_FIRST]
  ldr x3,[x24,NUM_COUNT]
  mov w5,NUM_LOOK
1:
  cmp w3,w4
  ccmp w5,0,4,HS
  b.EQ 8f
  num_node x9,w3
  ldrb w6,[x9,ND_OP]
  cmp w6,w0
  b.NE 2f
  ldr w6,[x9,ND_A]
  ldr x7,[x9,ND_IMM]
  cmp w6,w1
  ccmp x7,x2,0,EQ
  b.EQ 9f
  b 3f
2:
  // A checked function stays the same. A binding can change.
  cmp w0,NOP_CALLEE
  b.EQ 3f
  cmp w6,NOP_CALL
  ccmp w6,NOP_STGLOB,4,NE
  ccmp w6,NOP_STCTX,4,NE
  b.EQ 8f
3:
  sub w3,w3,1
  sub w5,w5,1
  b 1b
8:
  mov w3,0
9:
  ret

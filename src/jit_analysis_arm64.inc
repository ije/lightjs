// The arguments of the call at x11 that are in registers. A direct eval with
// spread arguments has an array in the accumulator instead.
.macro jit_call_args count
  ldrh \count,[x11,4]
  tst \count,0x8000
  csel \count,\count,wzr,EQ
.endm

// Find the jump targets, the loops and the range of positions in which
// each register is mentioned. Reads JIT_CODE..JIT_END and populates
// JIT_TARGETS, JIT_LOOPS and the live sets. Treat x0-x17 and flags as scratch.
Ljit_prepass:
  // [sp,8] = the last instruction that can suspend.
  stp x30,xzr,[sp,-16]!
  mov w17,0
  ldr x11,[CTX,JIT_CODE]
Ljit_analyze_op:
  ldr x10,[CTX,JIT_END]
  cmp x11,x10
  b.HS Ljit_analyze_liveness
  ldrh w12,[x11]
  cmp w12,OP_COUNT
  b.HS Ljit_fail
  adr x13,Ljit_handlers
  ldr w14,[x13,x12,lsl 2]
  cbz w14,Ljit_fail
  add x14,x13,w14,sxtw
  adr x13,Ljit_op_suspend
  cmp x14,x13
  b.NE 83f
  str x11,[sp,8]
83:
  adr x13,Ljit_opfmt
  ldrb w15,[x13,x12]
  ldr x9,[CTX,JIT_CODE]
  sub x16,x11,x9
  cmp w12,OP_PushContext
  b.LO 8f
  b.NE 81f
  cmp x16,6
  b.HI 82f
81:
  cmp w12,OP_ResetIteration
  mov w1,OP_TailEval
  ccmp w12,w1,4,NE
  mov w1,OP_CallEval
  ccmp w12,w1,4,NE
  b.NE 8f
82:
  str x11,[CTX,JIT_CAPTURE]
8:
  cmp w12,OP_SaveArgs
  mov w1,OP_Argument
  ccmp w12,w1,4,NE
  mov w1,OP_Forward
  ccmp w12,w1,4,NE
  b.NE 84f
  str x11,[CTX,JIT_ARGS]
84:
  cmp w12,OP_EvalVar
  b.EQ Ljit_analyze_eval
  cbz w15,10f
  cmp w15,5
  b.EQ 5f
  cmp w15,3
  b.EQ 3f
  cmp w15,4
  b.EQ 4f
  cmp w15,6
  b.EQ 6f
  b.HI 7f
  ldrsh x0,[x11,2]
  bl Ljit_mention
  cmp w15,2
  b.NE 10f
  ldrsh x0,[x11,4]
  bl Ljit_mention
  b 10f
3:
  // A call: callee, this and the arguments around the callee frame.
  ldrsh x5,[x11,2]
  jit_call_args w6
  mvn x5,x5
  add x6,x6,x5
  sub x5,x5,2
31:
  mov x0,x5
  bl Ljit_mention_idx
  add x5,x5,1
  cmp x5,x6
  b.LS 31b
  b 10f
6:
  ldrsh x5,[x11,2]
  ldrh w6,[x11,4]
  add w6,w6,1
  b 41f
4:
  ldrsh x5,[x11,2]
  ldrh w6,[x11,4]
41:
  mvn x5,x5
42:
  cbz w6,10f
  mov x0,x5
  bl Ljit_mention_idx
  add x5,x5,1
  sub w6,w6,1
  b 42b
7:
  ldrsh x5,[x11,2]
  add x6,x5,4
49:
  mov x0,x5
  bl Ljit_mention
  add x5,x5,1
  cmp x5,x6
  b.NE 49b
  cmp w15,8
  b.NE 10f
5:
  // The offset follows a register or a number.
  adr x1,Lop_length
  ldrb w1,[x1,x12]
  cmp w1,6
  cset x1,EQ
  add x1,x11,x1,lsl 1
50:
  ldrsw x0,[x1,2]
  add x1,x1,6
  add x1,x1,x0,lsl 1
  sub x5,x1,x9
  ldr x6,[CTX,JIT_TARGETS]
  lsr x7,x5,1
  ldr x0,[x6,x7,lsl 3]
  cbnz x0,51f
  mov x0,JIT_MARK_SIZE
  bl Ljit_alloc
  ldr x6,[CTX,JIT_TARGETS]
  lsr x7,x5,1
  str x0,[x6,x7,lsl 3]
  str x5,[x0,JIT_MARK_POS]
  mov x1,-1
  str x1,[x0,JIT_MARK_LABEL]
51:
  cmp w12,OP_JmpLoop
  b.NE 10f
  // An unconditional break can leave the emitted latch unreachable.
  cmp w17,OP_Jmp
  b.NE 53f
  add x1,x6,x16,lsl 2
  ldr x1,[x1]
  cbz x1,10f
53:
  ldr x1,[x0,JIT_MARK_FLAGS]
  tbnz x1,JIT_MARK_LISTED_BIT,52f
  ldr x2,[CTX,JIT_LOOPS]
  str x2,[x0,JIT_MARK_NEXT]
  str x0,[CTX,JIT_LOOPS]
52:
  orr x1,x1,(1<<JIT_MARK_HEADER_BIT)|(1<<JIT_MARK_LISTED_BIT)
  // A resumed function enters this loop in the middle. Values known on
  // entry to the loop need not hold then, so keep them in the frame.
  ldr x2,[CTX,JIT_ENTRY]
  cbnz x2,54f
  ldr x2,[CTX,JIT_CODE]
  add x2,x2,x5
  ldr x3,[sp,8]
  cmp x3,x2
  b.LO 54f
  orr x1,x1,(1<<JIT_MARK_OUTER_BIT)
54:
  str x1,[x0,JIT_MARK_FLAGS]
  ldr x2,[x0,JIT_MARK_END]
  cmp x16,x2
  csel x2,x16,x2,HI
  str x2,[x0,JIT_MARK_END]
  // Loops can share a header. Enter the one that has optimized code.
  ldr x3,[CTX,JIT_CODE]
  add x3,x3,x16
  ldur w2,[x3,6]
  cbnz w2,10f
  ldur x2,[x3,10]
  cbz x2,10f
  str x16,[x0,JIT_MARK_LATCH]
10:
  mov w17,w12
  adr x13,Lop_length
  ldrb w14,[x13,x12]
  add x11,x11,x14
  add x11,x11,2
  b Ljit_analyze_op
// An EvalVar names the register of the owner or has a jump offset.
Ljit_analyze_eval:
  ldrh w5,[x11,2]
  ldr w0,[x11,6]
  cmp w5,EVAL_OWNER
  b.EQ 1f
  sub w0,w5,EVAL_THROUGH
  and w0,w0,EVAL_THROUGH_LOAD-1
  b.HI 1f
  cmp w5,EVAL_DECLARE
  b.HS 10b
  b 2f
1:
  bl Ljit_mention_idx
  ldrh w5,[x11,2]
  cmp w5,EVAL_OWNER
  b.EQ 10b
2:
  add x1,x11,4
  b 50b
Ljit_analyze_liveness:
#ifndef LJS_VM_NOOPT
  // Optimized code of this function can go on here at some offsets.
  ldr x0,[CTX,JIT_OPT]
  ldr x9,[CTX,JIT_ENTRY]
  orr x0,x0,x9
  ldr x9,[CTX,JIT_DESC]
  ldr x9,[x9,FNDESC_CONSTS]
  ldr x9,[x9,CODE_HDR_ENTRIES]
  cbnz x0,43f
  cbz x9,43f
  mov x10,0
41:
  ldr w8,[x9,x10,lsl 2]
  cbz w8,43f
  ldr x6,[CTX,JIT_TARGETS]
  add x6,x6,x8,lsl 2
  ldr x0,[x6]
  cbnz x0,42f
  mov x0,JIT_MARK_SIZE
  bl Ljit_alloc
  str x0,[x6]
  str x8,[x0,JIT_MARK_POS]
  mov x1,-1
  str x1,[x0,JIT_MARK_LABEL]
42:
  bl Ljit_mark_entry
  add x10,x10,1
  cmp x10,JIT_ENTRIES
  b.LO 41b
43:
#endif
  bl Ljit_liveness
  // A register that is live into a loop is live to the loop's end.
  mov w15,2
Ljit_loop_pass:
  mov x17,-1
  ldr x9,[CTX,JIT_LOOPS]
22:
  cbz x9,25f
  ldr x10,[x9,JIT_MARK_POS]
  ldr x11,[x9,JIT_MARK_END]
  // The list runs backwards from each outer loop to its children.
  cmp x10,x17
  b.HS 26f
  mov x17,x10
  b 27f
26:
#ifndef LJS_VM_NOOPT
  // Decide entry before merging the enclosing headers. Only a loop
  // with an installed continuation can discard their register state.
  cmp w15,2
  b.NE 27f
  ldr x0,[CTX,JIT_ENTRY]
  cbnz x0,27f
  ldp x1,x2,[CTX,JIT_LWORDS]
  lsr x3,x10,1
  mul x3,x3,x1
  add x2,x2,x3,lsl 3
  mov w3,0
261:
  ldr d0,[x2],8
  cnt v0.8b,v0.8b
  addv b0,v0.8b
  fmov w0,s0
  add w3,w3,w0
  subs x1,x1,1
  b.NE 261b
  cmp w3,16
  b.LS 262f
  // For wide frames count only the inputs changed on a back edge.
  // An unchanged home needs no transfer at an optimized exit.
  ldr x0,[CTX,JIT_NREGS]
  cmp x0,128
  b.HI 265f
  mov x0,x9
  str x17,[sp,-16]!
  bl Ljit_assigned
  ldr x17,[sp],16
  mov w15,2
  ldr x10,[x9,JIT_MARK_POS]
  ldr x11,[x9,JIT_MARK_END]
  mov x8,x0
  ldr x5,[CTX,JIT_NREGS]
  mov w6,0
266:
  cbz x5,262f
  sub x5,x5,1
  ldrb w0,[x8,x5]
  cbz w0,266b
  mov x0,x5
  mov x2,x10
  bl Ljit_live_at
  add w6,w6,w0
  cmp w6,16
  b.LS 266b
265:
  ldr x0,[x9,JIT_MARK_FLAGS]
  orr x0,x0,(1<<JIT_MARK_NO_OSR_BIT)
  str x0,[x9,JIT_MARK_FLAGS]
  b 27f
262:
  ldr x4,[x9,JIT_MARK_LATCH]
  cmp x4,0
  csel x4,x11,x4,EQ
  ldr x0,[CTX,JIT_CODE]
  add x0,x0,x4
  ldur w1,[x0,6]
  cbnz w1,27f
  ldur x1,[x0,10]
  cbz x1,27f
  // An entry list with more than one branch names exits in the middle.
  ldr w0,[x1]
  mov w1,0x14000000
  sub w0,w0,w1
  sub w0,w0,1
  cmp w0,1
  b.LO 267f
  lsr w0,w0,26
  cbz w0,268f
267:
  add x1,x4,JMPLOOP_SIZE+2
  ldr x0,[CTX,JIT_TARGETS]
  add x0,x0,x1,lsl 2
  ldr x0,[x0]
  cbz x0,27f
  ldr x0,[x0,JIT_MARK_FLAGS]
  tbnz x0,JIT_MARK_HEADER_BIT,27f
268:
  // The exit of the inner of two loops with this header is in the outer one.
  cmp x4,x11
  b.EQ 269f
  ldr x0,[x9,JIT_MARK_FLAGS]
  orr x0,x0,(1<<JIT_MARK_OUTER_BIT)
  str x0,[x9,JIT_MARK_FLAGS]
269:
  ldr x1,[CTX,JIT_LOOPS]
263:
  cmp x1,x9
  b.EQ 27f
  ldr x0,[x1,JIT_MARK_POS]
  cmp x0,x10
  b.HS 264f
  ldr x0,[x1,JIT_MARK_FLAGS]
  orr x0,x0,(1<<JIT_MARK_OUTER_BIT)
  str x0,[x1,JIT_MARK_FLAGS]
264:
  ldr x1,[x1,JIT_MARK_NEXT]
  b 263b
#endif
27:
  ldp x12,x13,[CTX,JIT_FIRST]
  ldr x14,[CTX,JIT_NREGS]
23:
  cbz x14,24f
  sub x14,x14,1
  ldr w0,[x12,x14,lsl 2]
  ldr w1,[x13,x14,lsl 2]
  cmp x0,x10
  b.HS 23b
  cmp x1,x10
  b.LO 23b
  cmp x1,x11
  b.HS 23b
  str w11,[x13,x14,lsl 2]
  b 23b
24:
  ldr x9,[x9,JIT_MARK_NEXT]
  b 22b
25:
  subs w15,w15,1
  b.NE Ljit_loop_pass
  ldr x30,[sp],16
  ret
// In:  x0 = descriptor
// Out: x0 = innermost handler offset per code unit of the function, or 0
// Clobbers: x1-x6 and flags
Ljit_handler_table:
  ldp x2,x1,[x0,FNDESC_CODE_END]
  ldr x4,[x0,FNDESC_CONSTS]
  ldr x4,[x4,CODE_HDR_HANDLERS]
  cbnz x4,1f
  mov x0,0
  ret
1:
  stp x30,x4,[sp,-16]!
  sub x0,x2,x1
  lsl x0,x0,1
  bl Ljit_alloc
  ldp x30,x4,[sp],16
  // The list is innermost first. A throw in a catch or a finally
  // continues at the next outer handler.
2:
  ldp w1,w2,[x4]
  cmn w1,1
  b.EQ 5f
  ldr w3,[x4,8]
  add x4,x4,12
3:
  cmp x1,x2
  b.HS 2b
  add x5,x0,x1,lsl 1
  ldr w6,[x5]
  cbnz w6,4f
  str w3,[x5]
4:
  add x1,x1,2
  b 3b
5:
  ret
// Scan an inlined function while the results of its caller stay in place.
// In:  x0 = descriptor
// Out: x1 = words per set, x2 = sets
// Clobbers: x0, x3-x9, x11-x17 and flags
Ljit_callee_live:
  stp x30,x10,[sp,-48]!
  ldp x1,x2,[CTX,JIT_LWORDS]
  stp x1,x2,[sp,16]
  ldr x1,[CTX,JIT_TRY]
  stp x1,x0,[sp,32]
  bl Ljit_handler_table
  str x0,[CTX,JIT_TRY]
  ldr x0,[sp,40]
  ldp x11,x10,[x0,FNDESC_CODE_END]
  ldr x16,[x0,FNDESC_FRAME]
  lsr x16,x16,3
  bl Ljit_scan_live
  ldp x1,x2,[CTX,JIT_LWORDS]
  ldp x3,x4,[sp,16]
  stp x3,x4,[CTX,JIT_LWORDS]
  ldr x3,[sp,32]
  str x3,[CTX,JIT_TRY]
  ldp x30,x10,[sp],48
  ret
// The registers and the accumulator that are read later, as a bit set
// before every instruction. Jumps are followed until nothing changes.
Ljit_liveness:
  ldr x16,[CTX,JIT_NREGS]
  ldp x10,x11,[CTX,JIT_CODE]
// x10..x11 = bytecode range, x16 = register count. Writes JIT_LIVESETS
// and JIT_LWORDS. Keeps x10 and x16. Clobbers x0-x9, x11-x15, x17 and flags.
Ljit_scan_live:
  str x30,[sp,-16]!
  add x9,x16,64
  lsr x9,x9,6
  str x9,[CTX,JIT_LWORDS]
  sub x12,x11,x10
  lsr x12,x12,1
  add x12,x12,1
  mul x0,x12,x9
  lsl x0,x0,3
  bl Ljit_alloc
  str x0,[CTX,JIT_LIVESETS]
  mov x15,x0
  lsl x0,x12,2
  bl Ljit_alloc
  mov x13,x0
  lsl x0,x9,3
  bl Ljit_alloc
  mov x8,x0
  mov x14,0
  mov x1,x10
  adr x2,Lop_length
1:
  cmp x1,x11
  b.HS 2f
  sub x3,x1,x10
  str w3,[x13,x14,lsl 2]
  add x14,x14,1
  ldrh w3,[x1]
  ldrb w3,[x2,x3]
  add x1,x1,x3
  add x1,x1,2
  b 1b
2:
  // Only backward edges can read a set before it is computed.
  // Keep the full range for functions with exception handlers.
  ldr x0,[CTX,JIT_TRY]
  cmp x0,0
  csel x0,xzr,x14,EQ
  str x0,[sp,8]
Ljit_live_pass:
  mov x17,0
  mov x0,0
11:
  str xzr,[x8,x0,lsl 3]
  add x0,x0,1
  cmp x0,x9
  b.LO 11b
Ljit_live_backwards:
  cbz x14,Ljit_live_merge
  sub x14,x14,1
  ldr w11,[x13,x14,lsl 2]
  add x11,x10,x11
  ldrh w12,[x11]
  // What flows in from the instructions that follow.
  adr x0,Ljit_opfmt
  ldrb w5,[x0,x12]
  cmp w12,OP_EvalVar
  b.NE 100f
  add x1,x11,4
  ldrh w0,[x11,2]
  sub w0,w0,EVAL_DECLARE
  cmp w0,EVAL_OWNER-EVAL_DECLARE
  b.HI 102f
  b 16f
100:
  cmp w5,5
  ccmp w5,8,4,NE
  b.NE 15f
  adr x1,Lop_length
  ldrb w1,[x1,x12]
  cmp w1,6
  cset x1,EQ
  add x1,x11,x1,lsl 1
102:
  ldrsw x0,[x1,2]
  add x1,x1,6
  add x1,x1,x0,lsl 1
  cmp x1,x11
  b.HI 101f
  ldr x0,[sp,8]
  cbnz x0,101f
  add x0,x14,1
  str x0,[sp,8]
101:
  sub x1,x1,x10
  lsr x1,x1,1
  mul x1,x1,x9
  add x1,x15,x1,lsl 3
  mov x0,0
  cmp w12,OP_Jmp
  b.EQ 14f
  cmp w12,OP_JmpLoop
  b.EQ 14f
13:
  ldr x2,[x1,x0,lsl 3]
  ldr x3,[x8,x0,lsl 3]
  orr x3,x3,x2
  str x3,[x8,x0,lsl 3]
  add x0,x0,1
  cmp x0,x9
  b.LO 13b
  b 16f
14:
  ldr x2,[x1,x0,lsl 3]
  str x2,[x8,x0,lsl 3]
  add x0,x0,1
  cmp x0,x9
  b.LO 14b
  b 16f
15:
  cmp w12,OP_Return
  ccmp w12,OP_Halt,4,NE
  b.NE 16f
  mov x0,0
151:
  str xzr,[x8,x0,lsl 3]
  add x0,x0,1
  cmp x0,x9
  b.LO 151b
16:
  cmp w12,OP_EvalVar
  b.EQ Ljit_live_eval
  // What the instruction writes is dead before it.
  adr x0,Ljit_opacc
  ldrb w4,[x0,x12]
  cmp w4,2
  b.NE 17f
  mov x0,x16
  bl Ljit_bit_clear
17:
  cmp w12,OP_Star
  mov w0,OP_ResourceOpen
  ccmp w12,w0,4,NE
  b.NE 18f
  ldrsh x0,[x11,2]
  bl Ljit_op_clear
  b 30f
18:
  cmp w12,OP_Mov
  b.NE 19f
  ldrsh x0,[x11,4]
  bl Ljit_op_clear
  ldrsh x0,[x11,2]
  bl Ljit_op_set
  b 30f
19:
  cmp w12,OP_Undefs
  b.NE 20f
  ldrsh x6,[x11,2]
  ldrh w7,[x11,4]
  mvn x6,x6
191:
  cbz w7,30f
  mov x0,x6
  bl Ljit_bit_clear
  add x6,x6,1
  sub w7,w7,1
  b 191b
20:
  cmp w5,3
  b.NE 22f
  // A call: the callee owns the registers from its frame down.
  ldrsh x6,[x11,2]
  mvn x6,x6
  subs x7,x6,FRAME_BCP/8
  csel x7,xzr,x7,LT
  mov x1,-1
  lsl x1,x1,x7
21:
  // Clear bits x7 up to x16, one word at a time.
  cmp x7,x16
  b.HS 211f
  orr x0,x7,63
  add x0,x0,1
  cmp x0,x16
  b.LS 210f
  mov x2,-1
  lsl x2,x2,x16
  bic x1,x1,x2
210:
  lsr x2,x7,6
  ldr x3,[x8,x2,lsl 3]
  bic x3,x3,x1
  str x3,[x8,x2,lsl 3]
  mov x7,x0
  mov x1,-1
  b 21b
211:
  sub x0,x6,2
  bl Ljit_bit_set
  // A New makes its own this.
  ldrh w0,[x11]
  cmp w0,OP_New
  mov w1,OP_SuperNew
  ccmp w0,w1,4,NE
  mov w1,OP_SuperSpread
  ccmp w0,w1,4,NE
  b.EQ 213f
  sub x0,x6,1
  bl Ljit_bit_set
213:
  jit_call_args w7
212:
  cbz w7,30f
  add x0,x6,x7
  bl Ljit_bit_set
  sub w7,w7,1
  b 212b
22:
  // What it reads is live before it.
  cmp w5,7
  b.LO 221f
  ldrsh x6,[x11,2]
  add x6,x6,3
  mov w7,4
  cmp w12,OP_IterOpen
  mov w0,OP_AsyncOpen
  ccmp w12,w0,4,NE
  mov w0,OP_GenDelegate
  ccmp w12,w0,4,NE
  mov w0,OP_ForInOpen
  ccmp w12,w0,4,NE
  b.NE 26f
  // These create the record.
  mvn x6,x6
  b 191b
221:
  cmp w5,1
  b.NE 23f
  ldrsh x0,[x11,2]
  bl Ljit_op_set
  b 30f
23:
  cmp w5,2
  b.NE 24f
  ldrsh x0,[x11,2]
  bl Ljit_op_set
  ldrsh x0,[x11,4]
  bl Ljit_op_set
  b 30f
24:
  cmp w5,4
  b.EQ 25f
  cmp w5,6
  b.NE 30f
  ldrsh x6,[x11,2]
  ldrh w7,[x11,4]
  add w7,w7,1
  b 26f
25:
  ldrsh x6,[x11,2]
  ldrh w7,[x11,4]
26:
  mvn x6,x6
27:
  cbz w7,30f
  mov x0,x6
  bl Ljit_bit_set
  add x6,x6,1
  sub w7,w7,1
  b 27b
30:
  // Operands that name the first register of a group.
  cmp w12,OP_SuperCall
  mov w0,OP_CopyRest
  ccmp w12,w0,4,NE
  b.NE 301f
  ldrsh x0,[x11,2]
  add x0,x0,1
  bl Ljit_op_set
  b 304f
301:
  cmp w12,OP_SuperSet
  b.EQ 302f
  cmp w12,OP_ClassMember
  b.NE 304f
  ldrh w6,[x11,6]
  lsr w6,w6,5
  lsl w6,w6,1
  cbz w6,302f
  // Decorator pairs take the key's operand. Its register is fixed.
  ldrsh x0,[x11,2]
  sub x0,x0,2
  bl Ljit_op_set
  ldrsh x7,[x11,4]
303:
  mov x0,x7
  bl Ljit_op_set
  sub x7,x7,1
  subs w6,w6,1
  b.NE 303b
302:
  ldrsh x0,[x11,2]
  sub x0,x0,1
  bl Ljit_op_set
304:
  cmp w12,OP_Debug
  b.NE 305f
  // The debugger can read all variables here.
  stp x8,x9,[sp,-80]!
  stp x10,x11,[sp,16]
  stp x12,x13,[sp,32]
  stp x14,x15,[sp,48]
  stp x16,x17,[sp,64]
  mov x0,S
  ldur w1,[x11,2]
  mov x2,x8
  system(js_debug_live)
  ldp x10,x11,[sp,16]
  ldp x12,x13,[sp,32]
  ldp x14,x15,[sp,48]
  ldp x16,x17,[sp,64]
  ldp x8,x9,[sp],80
  b 31f
305:
  cmp w4,1
  b.NE 31f
  cmp w12,OP_Jmp
  b.EQ 31f
  cmp w12,OP_JmpLoop
  b.EQ 31f
  mov x0,x16
  bl Ljit_bit_set
31:
  // A handler can use locals which are dead on the normal path. Its
  // accumulator comes from the throw, never from the protected code.
  ldr x0,[CTX,JIT_TRY]
  cbz x0,34f
  sub x1,x11,x10
  add x1,x0,x1,lsl 1
  ldr w1,[x1]
  cbz w1,34f
  lsr x1,x1,1
  mul x1,x1,x9
  add x1,x15,x1,lsl 3
  mov x0,x9
  mov x4,1
  lsl x4,x4,x16
33:
  sub x0,x0,1
  ldr x2,[x1,x0,lsl 3]
  ldr x3,[x8,x0,lsl 3]
  bic x2,x2,x4
  orr x3,x3,x2
  str x3,[x8,x0,lsl 3]
  mov x4,0
  cbnz x0,33b
34:
  // Keep the set of this position.
  sub x1,x11,x10
  lsr x1,x1,1
  mul x1,x1,x9
  add x1,x15,x1,lsl 3
  mov x0,0
32:
  ldr x2,[x1,x0,lsl 3]
  ldr x3,[x8,x0,lsl 3]
  orr x3,x3,x2
  cmp x3,x2
  csinc x17,x17,xzr,EQ
  str x3,[x1,x0,lsl 3]
  str x3,[x8,x0,lsl 3]
  add x0,x0,1
  cmp x0,x9
  b.LO 32b
  b Ljit_live_backwards
Ljit_live_merge:
  cbz x17,41f
  // The saved set already includes the unchanged fallthrough.
  ldr x14,[sp,8]
  cbnz x14,Ljit_live_pass
41:
  ldr x30,[sp],16
  ret
Ljit_live_eval:
  ldrh w7,[x11,2]
  ldr w0,[x11,6]
  cmp w7,EVAL_OWNER
  b.LO 2f
  b.HI 1f
  bl Ljit_bit_clear
  b 31b
1:
  sub w0,w7,EVAL_THROUGH
  and w0,w0,EVAL_THROUGH_LOAD-1
  bl Ljit_bit_set
2:
  mov x0,x16
  jit_eval_loads w7,3f
  bl Ljit_bit_set
  b 31b
3:
  bl Ljit_bit_clear
  b 31b
// x0 = register operand: set or clear its bit in the set x8. Uses x0-x3.
Ljit_op_set:
  cmp x0,0
  b.GE 9f
  mvn x0,x0
Ljit_bit_set:
  cmp x0,x16
  b.HI 9f
  lsr x1,x0,6
  ldr x2,[x8,x1,lsl 3]
  mov x3,1
  lsl x3,x3,x0
  orr x2,x2,x3
  str x2,[x8,x1,lsl 3]
9:
  ret
Ljit_op_clear:
  cmp x0,0
  b.GE 9f
  mvn x0,x0
Ljit_bit_clear:
  cmp x0,x16
  b.HI 9f
  lsr x1,x0,6
  ldr x2,[x8,x1,lsl 3]
  mov x3,1
  lsl x3,x3,x0
  bic x2,x2,x3
  str x2,[x8,x1,lsl 3]
9:
  ret
// x0 = register operand, x16 = position. Uses x0-x3.
Ljit_mention:
  cmp x0,0
  b.GE 9f
  mvn x0,x0
Ljit_mention_idx:
  ldr x1,[CTX,JIT_NREGS]
  cmp x0,x1
  b.HS Ljit_fail
  cmp w12,OP_Ldar
  ccmp w12,OP_Star,4,NE
  mov w2,OP_Undefs
  ccmp w12,w2,4,NE
  b.EQ 8f
  ldr x2,[CTX,JIT_ESCAPE]
  strb w12,[x2,x0]
8:
  ldp x2,x1,[CTX,JIT_FIRST]
  ldr w3,[x2,x0,lsl 2]
  cmp w16,w3
  csel w3,w16,w3,LO
  str w3,[x2,x0,lsl 2]
  ldr w3,[x1,x0,lsl 2]
  cmp w16,w3
  csel w3,w16,w3,HI
  str w3,[x1,x0,lsl 2]
9:
  ret

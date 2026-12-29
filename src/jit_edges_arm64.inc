// x0 = state. Returns a copy in x0. Uses x0-x7, v0-v1.
Ljit_state_copy:
  mov x6,x30
  mov x7,x0
  ldr x0,[CTX,JIT_SSIZE]
  bl Ljit_alloc
  ldr x1,[CTX,JIT_NSLOTS]
  lsl x1,x1,5
  add x1,x1,STATE_SLOTS-16
  mov x3,x0
1:
  ldp q0,q1,[x7],32
  stp q0,q1,[x3],32
  subs x1,x1,32
  b.NE 1b
  ldp x1,x2,[x7]
  stp x1,x2,[x3]
  ret x6
// x0 = branch position or -1, x1 = target position: the current state
// arrives there.
Ljit_arrive:
  stp x30,x0,[sp,-32]!
  ldp x2,x3,[CTX,JIT_CODE]
  add x2,x2,x1
  cmp x2,x3
  b.LO 1f
  // A loop exit resumes at its target with the values of this edge.
  str x1,[CTX,JIT_DPOS]
  bl Ljit_cold_begin
  bl Ljit_here
  mov x1,x0
  ldr x0,[sp,8]
  bl Ljit_fix
  mov x9,1
  str x9,[CTX,JIT_LEAVE]
  bl Ljit_exit_body
  bl Ljit_cold_end
  ldr x9,[CTX,JIT_POS]
  str x9,[CTX,JIT_DPOS]
  ldr x30,[sp],32
  ret
1:
  str x1,[sp,16]
  mov x0,STA
  bl Ljit_state_copy
  str x0,[sp,24]
  mov x0,JA_SIZE
  bl Ljit_alloc
  ldr x1,[sp,8]
  ldr x2,[sp,24]
  stp x1,x2,[x0,JA_SITE]
  ldr x3,[sp,16]
  ldr x4,[CTX,JIT_TARGETS]
  lsr x3,x3,1
  ldr x5,[x4,x3,lsl 3]
  cbz x5,Ljit_fail
  ldr x6,[x5,JIT_MARK_ARRIVALS]
  str x6,[x0,JA_NEXT]
  str x0,[x5,JIT_MARK_ARRIVALS]
  ldr x30,[sp],32
  ret
// x0 = address of a jump offset. Returns the target position.
Ljit_jump_target:
  ldrsw x1,[x0]
  add x0,x0,4
  add x0,x0,x1,lsl 1
  ldr x1,[CTX,JIT_CODE]
  sub x0,x0,x1
  ret
// Returns 0 if the accumulator is dead at JIT_POS.
Ljit_acc_live:
  ldr x0,[CTX,JIT_NREGS]
  ldr x2,[CTX,JIT_POS]
  b Ljit_live_at
#ifndef LJS_VM_NOOPT
// Let optimized code resume at a place in the baseline. Each loop around the
// place can then be entered in the middle.
// In: x0 = merge record, x8 = its bytecode offset. Clobbers: x1, x2, x4, flags
Ljit_mark_entry:
  ldr x1,[x0,JIT_MARK_FLAGS]
  orr x1,x1,(1<<JIT_MARK_RESUME_BIT)
  str x1,[x0,JIT_MARK_FLAGS]
  ldr x1,[CTX,JIT_LOOPS]
1:
  cbz x1,3f
  ldr x2,[x1,JIT_MARK_POS]
  ldr x4,[x1,JIT_MARK_END]
  cmp x2,x8
  ccmp x4,x8,0,LO
  b.LO 2f
  ldr x2,[x1,JIT_MARK_FLAGS]
  orr x2,x2,(1<<JIT_MARK_OUTER_BIT)
  str x2,[x1,JIT_MARK_FLAGS]
2:
  ldr x1,[x1,JIT_MARK_NEXT]
  b 1b
3:
  ret
// Enter a hot loop with the live values in their homes. Keep x0.
Ljit_loop_entry:
  ldr x9,[x0,JIT_MARK_FLAGS]
  tbz x9,JIT_MARK_HEADER_BIT,9f
  ldr x9,[CTX,JIT_LIVE]
  cbz x9,9f
  ldr x9,[CTX,JIT_ENTRY]
  cbnz x9,9f
  ldr x10,[x0,JIT_MARK_FLAGS]
  tbnz x10,JIT_MARK_NO_OSR_BIT,9f
  stp x30,x0,[sp,-32]!
  bl Ljit_nospec
  cbnz w0,11f
  ldr x9,[sp,8]
  ldr x10,[x9,JIT_MARK_POS]
  ldr x11,[x9,JIT_MARK_LATCH]
  cbnz x11,10f
  ldr x11,[x9,JIT_MARK_END]
10:
  ldr x12,[CTX,JIT_CODE]
  add x10,x12,x10
  add x11,x12,x11
  // A successful retry may already have consumed the new feedback.
  // An installed loop needs no eligibility check.
  ldur w3,[x11,6]
  tbnz w3,LOOP_REFUSED_BIT,11f
  cbnz w3,13f
  ldur x3,[x11,10]
  cbnz x3,14f
13:
  mov x0,x10
  mov x1,x11
  bl Ljit_candidate
  cbz w0,11f
  b 12f
14:
  // Installed outer loops may leave through a conditional arm.
  // Their entry branches over a list of bytecode offsets to resume.
  ldr w5,[x3],4
  lsr w6,w5,26
  cmp w6,5
  b.NE 18f
  and w5,w5,0x3ffffff
  mov x7,x3
  ldr x6,[CTX,JIT_TARGETS]
15:
  subs w5,w5,1
  b.EQ 18f
  ldr w8,[x7],4
  add x4,x6,x8,lsl 2
  ldr x0,[x4]
  cbnz x0,16f
  mov x0,JIT_MARK_SIZE
  bl Ljit_alloc
  str x0,[x4]
  str x8,[x0,JIT_MARK_POS]
  mov x1,-1
  str x1,[x0,JIT_MARK_LABEL]
16:
  bl Ljit_mark_entry
  b 15b
18:
  ldr x1,[CTX,JIT_CODE]
  sub x1,x11,x1
  add x1,x1,JMPLOOP_SIZE+2
  ldr x2,[CTX,JIT_TARGETS]
  add x2,x2,x1,lsl 2
  ldr x2,[x2]
  cbz x2,12f
  ldr x3,[x2,JIT_MARK_FLAGS]
  tbnz x3,JIT_MARK_HEADER_BIT,12f
  orr x3,x3,(1<<JIT_MARK_RESUME_BIT)
  str x3,[x2,JIT_MARK_FLAGS]
12:
  add x2,x11,JMPLOOP_SIZE+2-8
  mov w1,16
  bl Ljit_imm
  jit_emit ldur w17,[x16,-4]
  // Inlining calls pays off even on short trips if we can keep global
  // reads outside the loop. Otherwise wait for more back edges.
  ldur w0,[x11,6]
  cbz w0,19f
  cmp w9,1
  b.EQ 19f
  jit_emit sub w30,w17,1
  jit_emit cmp w30,OPT_LOOP_THRESHOLD
  jit_emit b.HS .+12
  jit_emit add w30,w17,2
  jit_emit stur w30,[x16,-4]
19:
  str J,[sp,16]
  jit_emit cbnz w17,.
  jit_emit ldr x17,[x16]
  jit_emit cbz x17,.
  mov w0,0
  bl Ljit_sync
  jit_emit br x17
  ldr x0,[sp,16]
  bl Ljit_patch
  add x0,x0,8
  bl Ljit_patch
11:
  ldp x30,x0,[sp],32
9:
  ret
#endif
// x0 = loop header record. Returns a byte per slot: written in the loop
// (bit 0), only arithmetic (bit 1), only signed bit operations (bit 2),
// never a number (bit 4), only arithmetic or copies of it, also in a standalone
// loop (bit 5).
// x17 is a hint for register allocation, one bit per slot modulo 64.
Ljit_assigned:
  stp x30,x0,[sp,-16]!
  ldr x0,[CTX,JIT_NSLOTS]
  bl Ljit_alloc
  mov x8,x0
  mov x17,0
  ldr x9,[sp,8]
  cbnz x9,90f
  // A null header asks for integer locals that survive every loop exit.
  str x8,[CTX,JIT_FIXED]
  ldr x0,[CTX,JIT_CAPTURE]
  cbnz x0,Ljit_assigned_done
  ldr x0,[CTX,JIT_TRY]
  cbnz x0,Ljit_assigned_done
  ldp x10,x11,[CTX,JIT_CODE]
  // Only declared locals are private to this frame. Arguments can
  // be mapped and temporary slots can become part of a call frame.
  ldrh w0,[x10]
  cmp w0,OP_Undefs
  b.NE Ljit_assigned_done
  ldrsh x5,[x10,2]
  mvn x5,x5
  ldrh w0,[x10,4]
  orr x5,x5,x0,lsl 32  // low word: first local, high word: count
  ldr x12,[CTX,JIT_TARGETS]
  sub x12,x12,x10,lsl 2
  mov w6,0
  mov w7,0
  b 91f
90:
  ldr x10,[x9,JIT_MARK_POS]
  ldr x11,[x9,JIT_MARK_END]
  ldr x12,[CTX,JIT_CODE]
  add x10,x12,x10
  add x11,x12,x11
91:
  ldr x13,[CTX,JIT_NREGS]
  mov w1,1
  strb w1,[x8,x13]
  mov w16,0
Ljit_assigned_scan:
  cmp x10,x11
  b.HS Ljit_assigned_done
  ldrh w14,[x10]
  cbnz x9,94f
  // Only the straight-line prefix dominates every resume. Any later
  // write clears bit 3 through the normal assignment scan below.
  add x0,x12,x10,lsl 2
  ldr x9,[x0]
  cbnz x9,94f
  adr x0,Ljit_opfmt
  ldrb w0,[x0,x14]
  cmp w0,5
  ccmp w0,8,4,NE
  b.NE 93f
  mov x9,x10
  b 94f
93:
  // A bit operation with a small integer right operand cannot
  // produce a BigInt. Record only immediate and signed results.
  mov w3,w6
  sub w0,w14,OP_BitOr
  cmp w0,OP_Sar-OP_BitOr
  csel w6,w7,wzr,LS
  cmp w14,OP_LdaSmi
  mov w7,8
  csel w7,w7,wzr,EQ
  orr w6,w6,w7
  cmp w14,OP_Star
  b.NE 2f
  ldrsh x0,[x10,2]
  mvn x0,x0
  sub w2,w0,w5
  lsr x4,x5,32
  cmp w2,w4
  b.HS 8f
  strb w3,[x8,x0]
  b 8f
94:
  cmp w14,OP_Star
  b.NE 2f
  ldrsh x0,[x10,2]
  tbnz w16,31,201f
  mov w3,7|ASSIGNED_NUMBER
  sub w4,w16,OP_BitOr
  cmp w4,OP_Sar-OP_BitOr
  b.LS 3f
  mov w3,3|ASSIGNED_NUMBER
  sub w4,w16,OP_Add
  cmp w4,OP_Shr-OP_Add
  b.LS 3f
  sub w4,w16,OP_Inc
  cmp w4,OP_Neg-OP_Inc
  b.LS 3f
  cmp w16,OP_ToNumeric
  b.EQ 3f
  cmp w16,OP_LdaSmi
  b.EQ 3f
  mov w3,1
  b 3f
201:
  // Bit 31 distinguishes copied assignment flags from an opcode.
  and w3,w16,63
  b 3f
2:
  cmp w14,OP_Mov
  ccmp w14,OP_Ldar,4,NE
  b.NE 4f
  // Carry a numeric prediction through a copy. Each incoming edge
  // still checks its value before entering the loop.
  ldrsh x2,[x10,2]
  mov w3,1
  mvn x2,x2
  cmp x2,x13
  b.HS 202f
  // A standalone loop has no incoming register facts.
  ldr x4,[CTX,JIT_ENTRY]
  mov w0,ASSIGNED_NUMBER
  mov w15,6|ASSIGNED_NUMBER
  cmp x4,0
  csel w0,w15,w0,EQ
  ldrb w4,[x8,x2]
  and w4,w4,w0
  orr w3,w3,w4
202:
  cmp w14,OP_Mov
  b.EQ 203f
  orr w16,w3,0x80000000
  b 81f
203:
  ldrsh x0,[x10,4]
3:
  cmp x0,0
  b.GE 8f
  mvn x0,x0
  ldrb w4,[x8,x0]
  cbz w4,31f
  and w3,w3,w4
31:
  strb w3,[x8,x0]
  b 8f
4:
  cmp w14,OP_LdaConst
  b.NE 41f
  // The hole marks a name that another write initializes before its use.
  ldrh w0,[x10,2]
  ldr x2,[CTX,JIT_DESC]
  ldr x2,[x2,FNDESC_CONSTS]
  ldr x0,[x2,x0,lsl 3]
  add x2,JS_TAG,ArrayHole
  mov w3,0x80000001
  orr w4,w3,ASSIGNED_NUMBER
  cmp x0,JS_TAG
  ccmp x0,x2,4,HS
  csel w16,w4,w3,EQ
  b 81f
41:
  cmp w14,OP_Undefs
  b.NE 8f
  ldrsh x0,[x10,2]
  ldrh w2,[x10,4]
  mvn x0,x0
5:
  mov w4,0x11
51:
  cbz w2,8f
  strb w4,[x8,x0]
  add x0,x0,1
  sub w2,w2,1
  b 51b
8:
  // A store keeps the accumulator: what made it still counts.
  cmp w14,OP_Star
  mov w15,OP_SetKeyed
  ccmp w14,w15,4,NE
  mov w15,OP_SetNamedOwn
  ccmp w14,w15,4,NE
  mov w15,OP_SetNamedOutline
  ccmp w14,w15,4,NE
  mov w15,OP_SetNamedPoly
  ccmp w14,w15,4,NE
  b.EQ 81f
  sub w15,w14,OP_SetTyped
  cmp w15,9
  b.LO 81f
  mov w16,w14
81:
  // Direct register operands use the complement of the slot index.
  // Implicit operands can still reload from the frame.
  adr x15,Ljit_opfmt
  ldrb w15,[x15,x14]
  sub w2,w15,1
  cmp w2,1
  b.HI 82f
  mov x3,0x8000000000000000
  ldrh w2,[x10,2]
  ror x4,x3,x2
  orr x17,x17,x4
  b.LO 82f
  ldrh w2,[x10,4]
  ror x4,x3,x2
  orr x17,x17,x4
82:
  adr x15,Lop_length
  ldrb w15,[x15,x14]
  add x10,x10,x15
  add x10,x10,2
  b Ljit_assigned_scan
Ljit_assigned_done:
  mov x0,x8
  ldr x30,[sp],16
  ret

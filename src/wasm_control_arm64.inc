Lcontrol:
  adr x0, Lops
  add x0, x0, x26, lsl #2
  br x0
Lops:
  b Lunreachable
  b Lop
  b Lblock
  b Lblock
  b Lif
  b Lelse
  b Lunsupported
  b Lunsupported
  b Lthrow
  b Lunsupported
  b Lthrow_ref
  b Lend
  b Lbranch
  b Lconditional
  b Lconditional
  b Lbranch
  b Lcall_op
  b Lcall_op
  b Lcall_op
  b Lcall_op
  b Lcall_ref
  b Lcall_ref
Lthrow_ref:
  bl Lspill
  mov w0, #0x69
  bl Lpop
  mov w27, #0
  b Lemit_throw
Lthrow:
  bl Lspill
  index TagCount
  add w27, w0, #1
  ldr x1, [x21, #AtTags]
  ldr x2, [x1, x0, lsl #3]
  bl Lpop_types
Lemit_throw:
  frame_addr x0
  emit mov w1, #RtThrow
  emit_offset 2
  emit blr x20
  b Ldead

Lunreachable:
  trap
  b Ldead

Lif:
  mov w0, #127
  bl Lpop
  load_slot w5, w23, 1
  template cbnz w0, .+8
  orr w16, w16, w5
  str w16, [x22], #4
Lblock:
  sub x0, x25, x21
  add x0, x0, #FrameSize
  mov x6, #VmBlocksEnd
  cmp x0, x6
  b.hs Llimit
  add x6, x25, #FrameSize
  stp xzr, xzr, [x6, #FrameParams]
  stp xzr, xzr, [x6, #FrameResult]
  byte w0
  cmp w0, #0x40
  b.eq 2f
  cmp w0, #0x63
  b.lo 1f
  tbnz w0, #7, 1f
  sub x19, x19, #1
  bl Lnumeric
  add x1, x6, #FrameParams
  str w0, [x1]
  str x1, [x6, #FrameResult]
  mov w1, #1
  cmp w0, #V128
  cinc w2, w1, eq
  stp w1, w2, [x6, #FrameResult+8]
  b 2f
1:
  // A block type index is a signed 33-bit LEB.
  mov w4, #33
  mov w5, #1
  tbnz w0, #7, 3f
  tbnz w0, #6, Lbad
  b 4f
3:
  bl Lleb
4:
  ldr w1, [x21, #Types]
  cmp x0, x1
  b.hs Lbad
  ldr x1, [x21, #AtTypeInfo]
  add x1, x1, x0, lsl #3
  ldrb w1, [x1]
  cmp w1, #0x60
  b.ne Lbad
  add x1, x21, #VmTypes
  add x1, x1, x0, lsl #5
  ldr x2, [x1]
  cbz x2, Lbad
  ldp q0, q1, [x1]
  stp q0, q1, [x6, #FrameParams]
  add x2, x6, #FrameParams
  bl Lpop_types
2:
  mov x25, x6
  ldr w0, [x21, #InitCount]
  stp w23, w0, [x25, #FrameHeight]
  stp w26, wzr, [x25, #FrameKind]
  cmp w26, #OpLoop
  b.ne 9f
  emit b .+8
  emit br x28
9:
  stp xzr, x22, [x25, #FrameJumps]
  b.ne 9f
  // Leave like an overflow if the host stops the script.
  emit ldr x0, [x21, #VmScript]
  emit ldr w0, [x0, #INTERRUPT]
  emit cbnz w0, .-12
9:
  // An empty parameter vector leaves its pointer available for the loop IR.
  cmp w26, #OpLoop
  b.ne 9f
  ldr x0, [x25, #FrameParams]
  cbnz x0, 9f
  str x19, [x25, #FrameParams]
9:
  cmp w26, #OpTryTable
  b.eq Ltry_table
  cmp w26, #OpIf
  b.ne 1f
  str wzr, [x22], #4
1:
Lblock_params:
  add x2, x25, #FrameParams
  bl Lpush_types
  b Lop

Ltry_table:
  mov x27, x22
  str wzr, [x22], #4
  mov x0, x25
  bl Lcatch_table
  mov x0, x27
  bl Lpatch
  b Lblock_params

Lelse:
Lend:
  // Definite assignment of non-null locals is scoped to the block or arm.
  ldr w0, [x21, #InitCount]
  ldr w1, [x25, #FrameInit]
  cmp w0, w1
  b.eq 6f
  add x2, x21, #InitList
  add x3, x21, #InitFlags
5:
  sub w0, w0, #1
  ldrh w4, [x2, x0, lsl #1]
  strb wzr, [x3, x4]
  cmp w0, w1
  b.ne 5b
  str w1, [x21, #InitCount]
6:
  add x27, x25, #FrameResult
  mov x2, x27
  bl Lpop_types
  ldr w0, [x25, #FrameHeight]
  cmp w23, w0
  b.ne Lbad
  ldr w28, [x25, #FrameKind]
  cmp w28, #OpTryTable
  b.ne 4f
  ldr x0, [x25, #FrameTarget]
  str x22, [x0, #16]
4:
  cmp w28, #OpIf
  b.ne 3f
  cmp w26, #OpElse
  b.ne 2f
  mov x10, x25
  bl Ljump
  stp w26, wzr, [x25, #FrameKind]
  ldr x0, [x25, #FrameTarget]
  bl Lpatch
  add x2, x25, #FrameParams
  bl Lpush_types
  b Lop
2:
  mov x1, x27
  add x2, x25, #FrameParams
  bl Lmatch_types
  ldr x0, [x25, #FrameTarget]
  bl Lpatch
3:
  cmp w26, #OpElse
  b.eq Lbad
  ldr x0, [x25, #FrameJumps]
  bl Lpatch
  cbz w28, Lfinish
  sub x25, x25, #FrameSize
  mov x2, x27
  bl Lpush_types
  b Lop
Lfinish:
  ldr w6, [x27, #12]
  cbz w6, Lreturn_frame
  mov x2, x27
  bl Lpush_types
  ldr w23, [x25, #FrameHeight]
  bl Lwrite_slots
  // Up to 12 result slots also return in registers.
  ldr w23, [x25, #FrameHeight]
  mov w13, w15
  mov w11, w6
  cmp w6, #SlotRegs-3
  b.hi Lreturn_frame
  bl Lmove_slots
Lreturn_frame:
  emit ldp x19, x30, [sp], #16
  emit ret
  b Lbody_end

// x1 is the incoming frame. Guard the value and native stacks.
Lentry_check:
  emit ldr x0, [x21, #VmScript]
  emit ldr w0, [x0, #INTERRUPT]
  emit cbnz w0, .+16
  emit cmp sp, x27
  emit ccmp x1, x26, #2, hi
  emit b.ls .+8
  emit br x28
  ret

// Copy results or tail arguments to the frame base, low slots first for overlap.
Lwrite_slots:
  mov x3, x30
  mov w7, #0
1:
  space_check
  ldr w0, [x24, x23, lsl #2]
  cmp w0, #V128
  b.ne 3f
  load_vector w5, w23, 0
  frame_addr x0, w7
  template str q0, [x0]
  orr w16, w16, w5
  add w23, w23, #1
  add w7, w7, #1
  b 4f
3:
  sub w0, w0, #V128
  cmp w0, #2
  sub w1, w23, w15
  ccmp w1, #SlotRegs, #2, ls
  b.hs 6f
  add w5, w1, #16
  template str d0, [x19]
  b 7f
6:
  load_slot w5, w23, 1
  template str x0, [x19]
7:
  orr w16, w16, w5
  mov w17, w7
  bl Lslot_mem
  b 5f
4:
  str w16, [x22], #4
5:
  add w23, w23, #1
  add w7, w7, #1
  cmp w7, w6
  b.lo 1b
  ret x3

// Emit w16, a load or store at x19 + 8 * w17. A far slot moves x19 around it.
Lslot_mem:
  cmp w17, #4096
  b.hs 1f
  orr w16, w16, w17, lsl #10
  str w16, [x22], #4
  ret
1:
  bfi w16, w17, #10, #9
  str w16, [x22, #4]
  lsr w17, w17, #9
  template add x19, x19, #0, lsl #12
  orr w16, w16, w17, lsl #10
  str w16, [x22], #8
  orr w16, w16, #0x40000000
  str w16, [x22], #4
  ret

// Forward branches and calls link to the previous site until the target is known.
Ljump:
  ldr w0, [x10, #FrameKind]
  cmp w0, #OpLoop
  b.eq 1f
// x10 points at a control frame or a function record. Both chains
// use offset 16. Ltail_call adjusts x10 for the tail chain.
Lforward:
  ldr x0, [x10, #FrameJumps]
  str x22, [x10, #FrameJumps]
  sub x1, x22, x0
  cmp x0, #0
  csel w1, wzr, w1, eq
  str w1, [x22], #4
  ret
1:
  ldr x0, [x10, #FrameTarget]
  mov w1, #0x14000000
Lrelative:
  sub x0, x0, x22
  bfxil w1, w0, #2, #26
  str w1, [x22], #4
  ret
Lpatch:
  mov w3, #0x14000000
Lpatch_chain:
  cbz x0, 2f
1:
  ldr w1, [x0]
  sub x2, x22, x0
  bfxil w3, w2, #2, #26
  str w3, [x0]
  sub x0, x0, x1
  cbnz w1, 1b
2:
  ret

Lconditional:
  mov w0, #127
  bl Lpop
  load_slot w5, w23, 2
  cmp w26, #OpBrTable
  b.eq 1f
  template cbz w0, .
  orr w27, w16, w5
  mov w28, #0x1000000        // CBZ to CBNZ
  b Lbranch
1:
  template mov w2, w0
  orr w16, w16, w5, lsl #16
  str w16, [x22], #4
Lbranch:
  mov w7, #0
  cmp w26, #OpBrTable
  b.ne Lbranch_first_case
  bl Lu32
  mov w1, #MaxBranches
  cmp w0, w1
  b.hi Llimit
  mov w7, w0
  mov w27, w23
  cbz w7, Lbranch_first_case
  // Clamp out-of-range selectors to the final (default) entry.
  template movz w1, #0
  orr w16, w16, w7, lsl #5
  str w16, [x22], #4
  emit cmp w2, w1
  emit csel w2, w2, w1, lo
  emit adr x0, .+12
  emit add x0, x0, x2, lsl #2
  emit br x0
  // Each entry targets its own sequence of result moves and a jump.
  mov x6, x22
  add x22, x22, x7, lsl #2
  add x22, x22, #4
Lbranch_first_case:
  mov w8, #0
Lcase:
  space_check
  mov x10, #VmBlocks
  add x10, x21, x10
  cmp w26, #OpReturn
  b.eq Lbranch_signature
  bl Lu32
  sub x11, x25, x10
  cmp x11, x0, lsl #FrameShift
  b.lo Lbad
  sub x10, x25, x0, lsl #FrameShift
Lbranch_signature:
  ldr w0, [x10, #FrameKind]
  add x1, x10, #FrameParams
  add x2, x10, #FrameResult
  cmp w0, #OpLoop
  csel x2, x1, x2, eq
  cbnz w8, 2f
  mov x9, x2
  bl Lpop_types
  b 3f
2:
  ldr w0, [x9, #8]
  ldr w1, [x2, #8]
  cmp w0, w1
  b.ne Lbad
  mov w23, w27
  bl Lpop_types
3:
  cbz w7, 1f
  sub x1, x22, x6
  mov w0, #0x14000000
  bfxil w0, w1, #2, #26
  str w0, [x6], #4
1:
  mov x12, #0
  ldr w11, [x2, #12]
  ldr w13, [x10, #FrameHeight]
  cmp w13, w23
  csel w11, wzr, w11, eq
  cmp w26, #OpBrIf
  b.ne 5f
  cbnz w11, 4f
  ldr w0, [x10, #FrameKind]
  cmp w0, #OpLoop
  b.ne 4f
  ldr x0, [x10, #FrameTarget]
  eor w16, w27, w28
  branch_back x0, 4f
  b Lcounted
4:
  mov x12, x22
  str w27, [x22], #4
5:
  cbz w11, 6f
  bl Lmove_slots
6:
  bl Ljump
  cbz x12, 7f
  sub x1, x22, x12
  ldr w0, [x12]
  orr w0, w0, w1, lsl #3
  str w0, [x12]
7:
  add w8, w8, #1
  cmp w8, w7
  b.ls Lcase
  cmp w26, #OpBrIf
  b.ne Ldead
Lrestore_types:
  mov x2, x9
  bl Lpush_types
  b Lop

Lmove_slots:
  mov x3, x30
  mov w4, w23
1:
  space_check
  ldr w0, [x24, x4, lsl #2]
  cmp w0, #V128
  b.ne 2f
  cmp w11, #2
  b.lo 2f
  load_vector w5, w4, 0
  save_vector w13, w5
  add w4, w4, #1
  add w13, w13, #1
  sub w11, w11, #1
  b 3f
2:
  mov w1, w4
  mov w5, w13
  bl Lcopy
3:
  add w4, w4, #1
  add w13, w13, #1
  subs w11, w11, #1
  b.ne 1b
  ret x3

.macro address_type reg, flag=MemType
  ldr \reg, [x21, #\flag]
  mov w1, #127
  sub \reg, w1, \reg
.endm

Lcall_ref:
  tbnz w26, #0, 1f
  bl Lspill
1:
  and w26, w26, #1
  mov w1, #OpCallIndirect
  add w26, w1, w26, lsl #1
  index Types
  orr x27, x0, #1 << 63      // call_ref
  b Lcall_signature
Lcall_op:
  cmp w26, #OpCallIndirect
  b.ne 3f
  bl Lspill
3:
  tbz w26, #0, 1f
  index Types
  mov w27, w0
Lcall_signature:
  ldr x1, [x21, #AtTypeInfo]
  add x1, x1, x0, lsl #3
  ldrb w1, [x1]
  cmp w1, #0x60
  b.ne Lbad
  // Function records have the first index of a type.
  ldr x1, [x21, #AtTypeIds]
  add x1, x1, x0, lsl #3
  ldr w0, [x1, #TypeFirst]
  bfi x27, x0, #0, #32
  add x28, x21, #VmTypes
  add x28, x28, x0, lsl #5
  tbnz x27, #63, 3f
  index Tables
  add w1, w0, #1
  orr x27, x27, x1, lsl #TypeBits
  bl Lcheck_call_table
  b 4f
3:
  mov w27, w0
  add w0, w0, #1
  lsl w0, w0, #8
4:
  bl Lpop
  mov w13, w0
  mov x2, x28
  b 2f
1:
  index Funcs
  mov w27, w0
  ldr x1, [x21, #AtFuncs]
  add x10, x1, x0, lsl #FuncShift
  ldr x1, [x10, #FuncType]
  mov x28, x1
  mov x2, x1
2:
  bl Lpop_types
  tbnz w26, #1, Ltail_call
  cmp w26, #OpCall
  b.ne Lcall_indirect
  // A guest call with up to 12 parameter slots passes them in registers.
  ldr w6, [x28, #12]
  ldr w0, [x21, #Imports]
  cmp w27, w0
  ccmp w6, #SlotRegs-3, #2, hs
  b.ls 6f
  add w23, w23, w6
  bl Lspill
  sub w23, w23, w6
  ldr w0, [x21, #Imports]
  cmp w27, w0
  b.lo Lhelper_result
  bl Lcall_direct
  b Lcall_result
6:
  bl Lspill
  mov w13, w15
  mov w11, w6
  cbz w11, 7f
  bl Lmove_slots
7:
  bl Lcall_direct
  // Results arrive in registers too. Move them up, then reload the rest.
  add x2, x28, #16
  bl Lpush_types
Lcall_results:
  ldr w11, [x28, #28]
  cmp w11, #SlotRegs-3
  b.hi Lresume
  sub w27, w23, w11
  mov w28, w23
1:
  subs w11, w11, #1
  b.lo 3f
  space_check
  add w5, w27, w11
  add w1, w15, w11
  ldr w0, [x24, x5, lsl #2]
  cmp w0, #V128
  b.eq 2f
  bl Lcopy
  b 1b
2:
  sub w11, w11, #1
  sub w7, w1, #1
  sub w8, w5, #1
  load_vector w2, w7, 0
  save_vector w8, w2
  b 1b
3:
  mov w23, w27
  bl Lreload
  mov w23, w28
  b Lop

// Set REG to the offset of the function records in the module.
.macro funcs_offset reg
  ldr \reg, [x21, #AtFuncs]
  sub \reg, \reg, x21
.endm

// Emit INST with the low 12 bits of the offset of the function records added to
// its immediate, which counts units of 1 << SHIFT bytes.
.macro emit_func_load shift, inst:vararg
  funcs_offset x1
  and w1, w1, #4095
  template \inst
  add w16, w16, w1, lsl #10-\shift
  str w16, [x22], #4
.endm

// call_indirect and call_ref have spilled all slots. x27 has the packed indexes.
// A defined function of this instance with the exact type takes the register
// convention. Anything else goes through Lresolve with the same results.
Lcall_indirect:
  mov x9, #0
  ldr w6, [x28, #12]
  add w7, w23, w6
  load_slot w5, w7, 1
  // Offsets above 24 bits and wide type indexes take the slow path alone.
  funcs_offset x1
  ubfx w0, w27, #16, #TypeBits-16
  orr x0, x0, x1, lsr #24
  cbnz x0, Lhelper_result
  lsr x0, x27, #TypeBits
  cbz x0, 2f
  sub w0, w0, #1
  bl Ltable_bounds
  cbnz w1, Lhelper_result
  template b.ls .
  bl Llink_slow
  emit ldr x0, [x0, #TableData]
  bl Ltable_load
  str w16, [x22], #4
  mov w5, #0
2:
  template cbz x0, .
  orr w16, w16, w5
  bl Llink_slow
  template ldp x1, x2, [x0]
  orr w16, w16, w5, lsl #5
  str w16, [x22], #4
  emit cmp x1, x21
  template b.ne .
  bl Llink_slow
  emit ldr x1, [x21, #Module]
  emit ldr w0, [x1, #Imports]
  emit cmp w2, w0
  template b.lo .
  bl Llink_slow
  funcs_offset x2
  lsr w2, w2, #12
  template add x0, x1, #0, lsl #12
  orr w16, w16, w2, lsl #10
  str w16, [x22], #4
  emit add x0, x0, x2, lsl #FuncShift
  emit add x1, x1, #VmTypes >> 12, lsl #12
  template movz w2, #0
  bfi w16, w27, #5, #16
  str w16, [x22], #4
  emit add x1, x1, x2, lsl #5
  emit_func_load 3, ldr x2, [x0]
  emit cmp x2, x1
  template b.ne .
  bl Llink_slow
  emit_func_load 3, ldr x2, [x0, #FuncEntry]
  cmp w6, #SlotRegs-3
  b.hi 1f
  emit_func_load 2, ldrsw x1, [x0, #FuncRegOffset]
  emit add x2, x2, x1
  mov w13, w15
  mov w11, w6
  cbz w11, 1f
  bl Lmove_slots
1:
  frame_addr x1
  emit sub x0, x20, #100      // br x2
  emit blr x0
  mov x10, x22
  str wzr, [x22], #4
  // The slow path loads register results from the value stack.
  mov w12, w23
  add x2, x28, #16
  bl Lpush_types
  bl Lpatch_slow
  mov w6, w23
  mov w23, w12
  frame_addr x0
  template movz w1, #OpCallIndirect
  str w16, [x22], #4
  emit_offset 2
  emit blr x20
  mov w23, w6
  ldr w0, [x28, #28]
  cmp w0, #SlotRegs-3
  b.hi 1f
  mov w6, w15
  mov w15, w12
  bl Lreload
  mov w15, w6
1:
  mov x0, x10
  bl Lpatch
  b Lcall_results

// Emit a load of the address of table w0 into x0 and a comparison of its size
// with the index of type w13 in register w5.
// Out: w1 = 0, or nothing emitted because the table is too far away
// Clobbers: x0, x2, w16, flags
Ltable_bounds:
  // The tables follow the globals of the instance.
  ldr w1, [x21, #Globals]
  lsl w1, w1, #GlobalShift
  add w1, w1, w0, lsl #6
  add w0, w1, #VmGlobals+TableInit
  lsr w2, w0, #12
  lsr w1, w2, #12
  cbnz w1, 2f
  template add x0, x21, #0, lsl #12
  orr w16, w16, w2, lsl #10
  str w16, [x22], #4
  and w0, w0, #4095
  template ldr x0, [x0]
  orr w16, w16, w0, lsl #7
  str w16, [x22], #4
  emit ldr x2, [x0, #TableSize]
  template cmp x2, w0, uxtw
  cmp w13, #126
  b.ne 1f
  template cmp x2, x0
1:
  orr w16, w16, w5, lsl #16
  str w16, [x22], #4
2:
  ret

// Set w16 to a load from the entries at x0 with the index in register w5.
Ltable_load:
  template ldr x0, [x0, w0, uxtw #3]
  cmp w13, #126
  b.ne 1f
  template ldr x0, [x0, x0, lsl #3]
1:
  orr w16, w16, w5, lsl #16
  ret

// Point the branches to the slow path that end at x9 to the code cursor.
// Clobbers: x1, x2, x3, x9
Lpatch_slow:
  ldr w1, [x9]
  ubfx w2, w1, #5, #19
  sub x3, x22, x9
  lsr x3, x3, #2
  bfi w1, w3, #5, #19
  str w1, [x9]
  sub x9, x9, x2, lsl #2
  cbnz w2, Lpatch_slow
  ret

// Emit w16, a branch to the slow path, linking it to the previous one at x9.
Llink_slow:
  sub x1, x22, x9
  cmp x9, #0
  csel x1, xzr, x1, eq
  lsr x1, x1, #2
  bfi w16, w1, #5, #19
  mov x9, x22
  str w16, [x22], #4
  ret

// Emit a call to the register entry of function record x10.
// Direct guest calls always fit a BL in the 64 MiB code pool.
Lcall_direct:
  frame_addr x1
  ldr x0, [x10, #FuncEntry]
  cbz x0, Lforward
  ldrsw x1, [x10, #FuncRegOffset]
  add x0, x0, x1
  mov w1, #0x94000000
  b Lrelative

Ltail_call:
  mov x1, #VmBlocks
  add x1, x21, x1
  add x1, x1, #FrameResult
  add x2, x28, #16
  bl Lmatch_types
  ldr w0, [x25, #FrameUnreachable]
  cbnz w0, Ldead
  ldr w6, [x28, #12]
  and w0, w26, #1            // Keep the table index after indirect arguments.
  add w6, w6, w0
  tbnz w26, #0, 3f
  ldr w0, [x21, #Imports]
  cmp w27, w0
  b.lo 3f
  cbz w6, 1f
  cmp w6, #SlotRegs-3
  b.hi 4f
  ldr x0, [x10, #FuncEntry]
  cbz x0, 5f
  ldr w0, [x10, #FuncWindow]
  cbnz w0, 4f
5:
  mov w11, w6
  mov w13, w15
  bl Lmove_slots
  b 1f
4:
  bl Lwrite_slots
1:
  ldr x0, [x10, #FuncEntry]
  cbz x0, 2f
  ldr x0, [x10, #FuncTailEntry]
  mov w1, #0x14000000
  bl Lrelative
  b Ldead
2:
  add x10, x10, #FuncTails-FrameJumps
  bl Lforward
  b Ldead
3:
  // Reuse normal import and table dispatch with the original return address.
  cbz w6, 4f
  bl Lwrite_slots
4:
  emit mov x0, x19
  emit ldp x19, x30, [sp], #16
  template movz w1, #0
  orr w16, w16, w26, lsl #5
  str w16, [x22], #4
  emit_offset 2
  emit br x20
  b Ldead

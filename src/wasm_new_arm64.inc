// Emit an operation on references that needs no memory.
// In: w1 = RefOpcode - RtAnyConvertExtern, operands in the slots [w23, w28), RefResult
Lemit_simple:
  mov w6, w1
  mov w0, w28
  ldr w28, [x21, #RefResult]
  cmp w0, w23
  b.eq 1f
  load_slot w5, w23, 1
1:
  adr x0, Lsimple
  add x0, x0, x6, lsl #2
  br x0
Lsimple:
  b Lsimple_done             // any.convert_extern
  b Lsimple_done             // extern.convert_any
  b Lsimple_i31
  b Lsimple_get              // i31.get_s
  b Lsimple_get              // i31.get_u
  b Lbad
  b Lsimple_null
  b Lbad
  b Lsimple_func
  b Lsimple_eq
Lsimple_trap:                // ref.as_non_null
  template cbnz x0, .+12
  orr w16, w16, w5
  str w16, [x22], #4
  trap
Lsimple_done:
  mov w0, w28
  b Lpush_next
Lsimple_i31:
  template lsl w0, w0, #1
  orr w16, w16, w5, lsl #5
  str w16, [x22], #4
  template orr w0, w0, #1
  b Lslot_result
Lsimple_get:
  template cbnz x0, .+12
  orr w16, w16, w5
  str w16, [x22], #4
  trap
  template asr w0, w0, #1
  ubfx w1, w6, #2, #1        // LSR for i31.get_u
  orr w16, w16, w1, lsl #30
  orr w16, w16, w5, lsl #5
  b Lslot_result
Lsimple_null:
  template mov x0, #0
  b Lslot_result
Lsimple_func:
  ldr w27, [x21, #RefImm]
  sub w27, w27, #1
  lsl w27, w27, #FuncShift
  emit ldr x0, [x21, #AtFuncs]
  emit_offset 1
  template add x0, x0, x1
  b Lslot_result
Lsimple_eq:
  add w4, w23, #1
  load_slot w4, w4, 2
  template cmp x0, x0
  orr w16, w16, w4, lsl #16
  orr w16, w16, w5, lsl #5
  str w16, [x22], #4
  adr x1, Lconditions
  mov w6, #1                 // i64.eq
  b Lcondition

// Emit code that cuts a new object from the window of the guest heap, as
// Lgc_allocate does. The runtime allocates if the object does not fit.

// Emit a load of the window: x2 = state record, x0 = next object, x1 = end.
.macro window_load
  emit ldr x2, [x21, #GcOwner]
  emit ldp x0, x1, [x2, #GcNext]
.endm

// Emit the check that the object at x0 ends at x30 or before x1.
.macro window_take
  emit cmp x30, x1
  template b.hi .
  bl Llink_slow
  emit str x30, [x2, #GcNext]
  emit ldr x2, [x2, #GcMap]
.endm

// Emit the store of the byte w1 in the map at x2 for the object at x0.
.macro map_store
  emit add x2, x2, x0, lsr #GcShift
  emit strb w1, [x2]
.endm

// In: operands in the slots [w23, w28), RefOpcode, RefImm and RefResult
Lemit_new:
  mov x9, #0
  ldr w26, [x21, #RefOpcode]
  ldp w27, w4, [x21, #RefImm]
  add x1, x21, #VmTypes
  add x1, x1, x27, lsl #5
  ldr x0, [x1]
  ldr w4, [x1, #12]
  ldr w13, [x1, #TypeTraced]
  cmp w13, #0
  mov w13, #GcLeaf
  csel w13, wzr, w13, ne
  mov w3, #3
  cmp w26, #RtStructNewDefault
  b.ls 1f
  ldr w6, [x0]
  and w6, w6, #0x7fffffff
  bl Lelement_shift
  ldr w4, [x21, #RefImm+4]
  cmp w26, #RtArrayNewFixed
  b.ne Lnew_filled
1:
  // w3 = log2 of the element size, w4 = number of elements
  lsl w7, w4, w3
  cmp w7, #NewFields
  b.hi Lref_emit
  add w7, w7, #GcOverhead+15
  and w7, w7, #-16
  window_load
  template add x30, x0, #0
  orr w16, w16, w7, lsl #10
  str w16, [x22], #4
  window_take
  add w6, w13, w7, lsr #GcShift
  template movz w1, #0
  orr w16, w16, w6, lsl #5
  str w16, [x22], #4
  map_store
  template movz x1, #0
  orr w16, w16, w7, lsl #5
  str w16, [x22], #4
  template movz x2, #0
  orr w16, w16, w4, lsl #5
  str w16, [x22], #4
  emit orr x2, x2, x2, lsl #32
  bl Lnew_header
  mov w8, #16
  cmp w26, #RtStructNewDefault
  b.ne Lnew_operands
2:
  add w0, w8, #GcHeader
  cmp w0, w7
  b.hs Lnew_done
  template stp xzr, xzr, [x0]
  orr w16, w16, w8, lsl #12
  str w16, [x22], #4
  add w8, w8, #16
  b 2b

// Store the operands as elements of 1 << w3 bytes at x0 + w8. w10 is the last
// STR. A neighbor of the same kind turns it into an STP.
Lnew_operands:
  mov w7, w23
  mov w10, #0
1:
  cmp w7, w28
  b.hs Lnew_done
  space_check
  mov w2, w3
  ldr w0, [x24, w7, uxtw #2]
  sub w5, w7, w15
  subs w0, w0, #V128
  b.ne 2f
  cmp w5, #SlotRegs
  b.lo 5f
  mov w2, #3                 // halves of a vector outside the window
2:
  cmp w5, #SlotRegs
  b.lo 3f
  template ldr x1, [x19]
  mov w17, w7
  bl Lslot_mem
  mov w10, #0
  mov w5, #1
  mov w0, #0
  b 4f
3:
  cmp w0, #2
  cset w0, ls                // 1 for floats
  mov w1, #13
  madd w5, w0, w1, w5
  add w5, w5, #3
4:
  lsr w1, w8, w2
  mov w16, #0x39000000
  orr w16, w16, w2, lsl #30
  orr w16, w16, w0, lsl #26
  orr w16, w16, w1, lsl #10
  orr w16, w16, w5
  eor w17, w16, w10
  lsr w17, w17, #22
  cmp w2, #2
  ccmp w17, #0, #0, hs
  b.eq 6f
  mov w10, w16
  str w16, [x22], #4
  b 7f
6:
  // The size is in bit 31 for integers and in bit 30 for floats.
  sub w1, w1, #1
  mov w16, #0x29000000
  orr w16, w16, w0, lsl #26
  orr w16, w16, w1, lsl #15
  orr w16, w16, w5, lsl #10
  bfxil w16, w10, #0, #5
  mov w1, #31
  sub w1, w1, w0
  sub w0, w2, #2
  lsl w0, w0, w1
  orr w16, w16, w0
  str w16, [x22, #-4]
  mov w10, #0
7:
  mov w0, #1
  lsl w0, w0, w2
  add w8, w8, w0
  add w7, w7, #1
  b 1b
5:
  template stur q16, [x0]
  orr w16, w16, w8, lsl #12
  add w16, w16, w5
  str w16, [x22], #4
  mov w10, #0
  add w8, w8, #16
  add w7, w7, #2
  b 1b

// array.new and array.new_default: the length and the value must be in registers.
Lnew_filled:
  cmp w26, #RtArrayNewData
  b.hs Lref_emit
  sub w0, w28, w15
  cmp w0, #SlotRegs
  b.hi Lref_emit
  add w12, w0, #2            // register of the length
  mov w4, #NewFilled
  lsr w4, w4, w3
  template cmp w0, #0
  orr w16, w16, w12, lsl #5
  orr w16, w16, w4, lsl #10
  str w16, [x22], #4
  template b.hi .
  bl Llink_slow
  window_load
  // UBFIZ, which clears the unused high bits of the length
  neg w4, w3
  and w4, w4, #63
  template ubfm x30, x0, #0, #11
  orr w16, w16, w12, lsl #5
  orr w16, w16, w4, lsl #16
  str w16, [x22], #4
  emit add x30, x30, #GcOverhead+15
  emit and x30, x30, #-16
  emit add x30, x30, x0
  window_take
  emit sub x1, x30, x0
  emit lsr x1, x1, #GcShift
  emit cmp x1, #GcUnits
  emit b.ls .+8
  emit mov w1, #GcUnits
  cbz w13, 1f
  emit orr w1, w1, #GcLeaf
1:
  map_store
  emit sub x1, x30, x0
  template mov w2, w0
  orr w16, w16, w12, lsl #16
  str w16, [x22], #4
  emit orr x2, x2, x2, lsl #32
  bl Lnew_header
  // Fill whole vectors with the value.
  template movi v0.2d, #0
  cmp w26, #RtArrayNewDefault
  b.eq 2f
  sub w5, w23, w15
  ldr w0, [x24, x23, lsl #2]
  sub w0, w0, #V128
  mov w1, #0x10000
  lsl w1, w1, w3
  template dup v0.16b, w0
  bic w16, w16, #0x1f0000
  add w2, w5, #3
  cmp w0, #2
  b.hi 1f
  bic w16, w16, #0x800       // from an element
  add w2, w5, #16
  cbnz w0, 1f
  template mov v0.16b, v0.16b
  lsl w1, w2, #16
1:
  orr w16, w16, w1
  orr w16, w16, w2, lsl #5
2:
  str w16, [x22], #4
  emit sub x30, x30, #GcHeader
  emit add x1, x0, #16
  emit cmp x30, x1
  emit b.ls .+16
  emit str q0, [x30, #-16]!
  emit cmp x30, x1
  emit b.hi .-8
  b Lnew_done

// Emit stores of the size x1, the length in both halves of x2, the type, no link and
// no wrapper.
// In: w27 = type index
// Clobbers: x8, w16
Lnew_header:
  mov x6, x30
  emit str x1, [x0, #-GcSize]
  emit stp xzr, xzr, [x0, #-GcLink]
  emit_offset 1
  emit orr x1, x1, x21, lsl #OwnerShift
  emit stp x1, x2, [x0]
  ret x6

// Emit the slow path and move the object from x0 to its slot in both.
Lnew_done:
  mov w5, #0
  save_slot w23, w5
  mov x12, x22
  str wzr, [x22], #4
  bl Lpatch_slow
  bl Lref_spill
  bl Lref_call
  ldr w0, [x21, #RefResult]
  bl Lpush
  bl Lreload
  mov x0, x12
  bl Lpatch
  b Lop

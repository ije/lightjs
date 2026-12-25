// Instructions of the converters. K = slot, R = number of values.

.macro stub_begin
  emit str x30, [sp, #-16]!
.endm
.macro stub_return
  emit ldr x30, [sp], #16
  emit mov x0, #1
  emit ret
.endm
.macro stub_failed
  emit ldr x30, [sp], #16
  emit mov x0, #0
  emit ret
.endm
// Parameter K is below the source by 8 bytes for each one up to it.
.macro stub_load inst:vararg
  template \inst
  mvn w0, w20
  ubfiz w0, w0, #3, #6
  orr w16, w16, w0, lsl #12
  str w16, [x22], #4
.endm
.macro stub_slot inst:vararg
  template \inst
  orr w16, w16, w20, lsl #10
  str w16, [x22], #4
.endm
// Pair K, counted down from the last one.
.macro stub_pair inst:vararg
  template \inst
  sub w0, w23, w20
  sub w0, w0, #1
  orr w16, w16, w0, lsl #11
  str w16, [x22], #4
.endm
.macro stub_guard inst:vararg
  template \inst
  ldr x0, [sp, #16]
  sub x0, x0, x22
  asr x0, x0, #2
  bfi w16, w0, #5, #19
  str w16, [x22], #4
.endm
// In: w0 = type
.macro stub_call
  mov w2, w0
  template movz w1, #0
  bfi w16, w2, #5, #16
  str w16, [x22], #4
  lsr w2, w2, #16
  template movk w1, #0, lsl #16
  bfi w16, w2, #5, #16
  str w16, [x22], #4
  emit ldr x16, [x23, #WASM_CONVERT]
  emit blr x16
.endm

// The comparison fails for fractions, NaN and tagged values. An integer past
// 64 bits saturates, and adding one to the largest integer overflows.
.macro stub_in_i32
  stub_load ldur d0, [x6]
  emit fcvtzs x0, d0
  emit scvtf d1, x0
  emit fcmp d1, d0
  emit ccmn x0, #1, #1, EQ
  stub_guard b.vs .
  emit mov w0, w0
  stub_slot str x0, [x7]
.endm
.macro stub_in_f64
  stub_load ldur x0, [x6]
  emit cmp x0, x25
  stub_guard b.HS .
  stub_slot str x0, [x7]
.endm
.macro stub_in_f32
  stub_load ldur d0, [x6]
  emit fmov x0, d0
  emit cmp x0, x25
  stub_guard b.HS .
  emit fcvt s0, d0
  stub_slot str d0, [x7]
.endm
.macro stub_in_other
  mov w3, w0
  stub_load ldur x0, [x6]
  mov w0, w3
  stub_call
  stub_guard cbz x1, .
  stub_slot str x0, [x7]
.endm

.macro stub_out_i32
  stub_slot ldr x0, [x6]
  emit scvtf d0, w0
  stub_pair str d0, [x7]
.endm
.macro stub_out_f64
  stub_slot ldr d0, [x6]
  stub_out_number
.endm
.macro stub_out_f32
  stub_slot ldr d0, [x6]
  emit fcvt d0, s0
  stub_out_number
.endm
// A NaN of the guest could look like a tagged value.
.macro stub_out_number
  emit fcmp d0, d0
  emit fmov x0, d0
  emit mov x1, #NaNValue
  emit csel x0, x0, x1, VC
  stub_pair str x0, [x7]
.endm
.macro stub_out_other
  stub_slot ldr x0, [x6]
  stub_call
  stub_pair str x0, [x7]
.endm

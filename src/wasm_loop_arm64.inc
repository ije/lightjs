// The scalar pass already validated this loop. Specialize its back edge
// only for a straight-line body ending in a unit countdown and br_if 0.
// The first iteration and any tail still use the original instructions.
.macro loop_byte reg
  cmp x10, x11
  b.hs Lrestore_types
  ldrb \reg, [x10], #1
.endm
.macro loop_expect value
  loop_byte w16
  cmp w16, #\value
  b.ne Lrestore_types
.endm
.macro loop_reg idx, dest
  tbnz \idx, #7, Lrestore_types
  add x1, x21, #LocalSlots
  lsl w16, \idx, #1
  ldrh \dest, [x1, x16]
  cmp \dest, #SlotRegs
  b.hs Lrestore_types
  add \dest, \dest, #3
.endm
.macro loop_const reg, dest
  template movz w0, #0
  bfi w16, \reg, #5, #16
  add w16, w16, #\dest
  str w16, [x22], #4
  template movk w0, #0, lsl #16
  bfxil w16, \reg, #11, #21
  bic w16, w16, #31
  add w16, w16, #\dest
  str w16, [x22], #4
.endm

Lcounted:
  cmp x10, x25
  b.ne Lrestore_types
  cmp w13, w23
  b.ne Lrestore_types
  cbnz w15, Lrestore_types
  ldr w1, [x9, #8]
  cbnz w1, Lrestore_types
  ldr w1, [x25, #FrameUnreachable]
  cbnz w1, Lrestore_types
  ldr x10, [x9]
  sub x1, x19, x10
  sub x1, x1, #16
  cmp x1, #96
  b.hi Lrestore_types
  mov x2, x10
  sub x10, x19, #9
  mov x11, x19
  loop_expect 0x20
  loop_byte w12
  loop_reg w12, w13
  loop_expect 0x41
  loop_expect 1
  loop_expect 0x6b
  loop_expect 0x22
  loop_byte w1
  cmp w1, w12
  b.ne Lrestore_types
  loop_expect 0x0d
  loop_expect 0
  sub x11, x19, #9
  mov x10, x2
  loop_expect 0x20
  loop_byte w3
  loop_reg w3, w4
  cmp w3, w12
  b.eq Lcounted_store
  // An i32 expression built from the accumulator, literals and counter
  // is affine as long as every multiplication uses a constant.
  mov w6, #1
  mov w7, #0
  mov w8, #0
Lcounted_expr:
  loop_byte w1
  loop_byte w5
  cmp w1, #0x21
  b.eq Lcounted_set
  cmp w1, #0x20
  b.ne 1f
  cmp w5, w12
  b.ne Lrestore_types
  sub x1, x10, x2
  cmp x1, #4
  b.ne 2f
  sub x1, x11, x10
  cmp x1, #12
  b.eq Lcounted_load
2:
  loop_byte w1
  cmp w1, #0x6a
  b.eq 3f
  cmp w1, #0x6b
  b.ne Lrestore_types
  sub w7, w7, #1
  b Lcounted_expr
3:
  add w7, w7, #1
  b Lcounted_expr
1:
  cmp w1, #0x41
  b.ne Lrestore_types
  tbnz w5, #7, Lrestore_types
  sbfx w5, w5, #0, #7
  loop_byte w1
  cmp w1, #0x6c
  b.ne 1f
  mul w6, w6, w5
  mul w7, w7, w5
  mul w8, w8, w5
  b Lcounted_expr
1:
  cmp w1, #0x6a
  b.eq 2f
  cmp w1, #0x6b
  b.ne Lrestore_types
  neg w5, w5
2:
  add w8, w8, w5
  b Lcounted_expr
Lcounted_set:
  cmp w5, w3
  b.ne Lrestore_types
  cmp x10, x11
  b.ne Lrestore_types
  // Compose sixteen steps of x = a*x + b*i + c, i-- modulo 2^32.
  mov w1, #1
  mov w2, #0
  mov w3, #0
  mov w5, #16
1:
  mul w1, w1, w6
  madd w2, w2, w6, w7
  madd w3, w3, w6, w8
  sub w8, w8, w7
  subs w5, w5, #1
  b.ne 1b
  sub x22, x22, #4
  loop_const w1, 0
  loop_const w2, 1
  loop_const w3, 2
  template cmp w0, #16
  orr w16, w16, w13, lsl #5
  str w16, [x22], #4
  mov x27, x22
  add x22, x22, #4
  mov x28, x22
  template madd w0, w0, w0, w2
  orr w16, w16, w4, lsl #5
  orr w16, w16, w4
  str w16, [x22], #4
  template madd w0, w0, w1, w0
  orr w16, w16, w13, lsl #5
  orr w16, w16, w4, lsl #10
  orr w16, w16, w4
  str w16, [x22], #4
  template sub w0, w0, #16
  mov w6, #16
  b Lcounted_next

// Descending contiguous i32 loads and stores on private memory zero.
// Reject nonzero offsets, other memories and address wrapping.
Lcounted_store:
  mov w6, #0
  b Lcounted_address
Lcounted_load:
  mov w6, #1
Lcounted_address:
  add x1, x21, #MemSpecs
  ldr w1, [x1, #Shared]
  cbnz w1, Lrestore_types
  loop_expect 0x41
  loop_expect 1
  loop_expect 0x6b
  loop_expect 0x41
  loop_expect 2
  loop_expect 0x74
  cbnz w6, 1f
  loop_expect 0x20
  loop_byte w3
  loop_reg w3, w4
  loop_expect 0x36
  b 2f
1:
  loop_expect 0x28
2:
  loop_byte w1
  cmp w1, #2
  b.hi Lrestore_types
  loop_expect 0
  cbz w6, 3f
  loop_byte w1
  sub w6, w1, #0x6a
  cmp w6, #1
  b.hi Lrestore_types
  add w6, w6, #1
  loop_expect 0x21
  loop_byte w1
  cmp w1, w3
  b.ne Lrestore_types
3:
  cmp x10, x11
  b.ne Lrestore_types
  sub x22, x22, #4
  template cmp w0, #4
  orr w16, w16, w13, lsl #5
  str w16, [x22], #4
  mov x27, x22
  add x22, x22, #4
  template add x0, x22, w0, uxtw #2
  orr w16, w16, w13, lsl #16
  str w16, [x22], #4
  emit cmp x0, x23
  template b.hi .
  branch_back x0, Llimit
  cbnz w6, 4f
  template dup v0.4s, w0
  orr w16, w16, w4, lsl #5
  str w16, [x22], #4
  cmp w4, w13
  b.ne 5f
  emit ldr q1, .+8
  emit b .+20
  mov w1, #3
  mov w2, #2
  stp w1, w2, [x22], #8
  mov w1, #1
  stp w1, wzr, [x22], #8
  emit sub v0.4s, v0.4s, v1.4s
  emit movi v2.4s, #4
5:
  mov x28, x22
  emit str q0, [x0, #-16]!
  cmp w4, w13
  b.ne 6f
  emit sub v0.4s, v0.4s, v2.4s
  b 6f
4:
  emit movi v0.4s, #0
  mov x28, x22
  emit ldr q1, [x0, #-16]!
  emit add v0.4s, v0.4s, v1.4s
6:
  template sub w0, w0, #4
Lcounted_next:
  orr w16, w16, w13, lsl #5
  orr w16, w16, w13
  str w16, [x22], #4
  template cmp w0, #4
  cmp w6, #16
  b.ne 1f
  template cmp w0, #16
1:
  orr w16, w16, w13, lsl #5
  str w16, [x22], #4
  template b.hs .
  branch_back x28, Llimit
  sub w1, w6, #1
  cmp w1, #1
  b.hi 2f
  emit addv s0, v0.4s
  emit fmov w1, s0
  template add w0, w0, w1
  orr w16, w16, w1, lsl #30
  orr w16, w16, w4, lsl #5
  orr w16, w16, w4
  str w16, [x22], #4
2:
  sub x1, x22, x27
  template b.lo .
  orr w16, w16, w1, lsl #3
  str w16, [x27]
  template cbnz w0, .
  orr w16, w16, w13
  branch_back x0, Llimit
  b Lrestore_types

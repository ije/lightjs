// v0..v2 are scratch registers for operations with multiple instructions.
.macro vector_get n, slot=w23
  load_vector w5, \slot, \n
  cmp w5, #\n
  b.eq 989f
  template mov v\n\().16b, v0.16b
  orr w16, w16, w5, lsl #5
  orr w16, w16, w5, lsl #16
  str w16, [x22], #4
989:
.endm
.macro vector_pop n
  mov w0, #V128
  bl Lpop
  vector_get \n
.endm

Lvector_local:
  cmp w26, #OpLocalGet
  b.eq 1f
  bl Lpop
  load_vector w5, w23, 0
  save_vector w27, w5
  cmp w26, #OpLocalSet
  b.eq Lop
  mov w0, #V128
  b Lpush_next
1:
  load_vector w5, w27, 0
  save_vector w23, w5
  mov w0, #V128
  b Lpush_next
Lvector_global:
  cmp w26, #OpGlobalGet
  b.eq 1f
  vector_pop 0
  bl Lglobal_slot
  template str q0, [x0]
  orr w16, w16, w6, lsl #5
  orr w16, w16, w27, lsl #10
  str w16, [x22], #4
  b Lop
1:
  bl Lglobal_slot
  template ldr q0, [x0]
  orr w16, w16, w6, lsl #5
  orr w16, w16, w27, lsl #10
  str w16, [x22], #4
  b Lvector_push
Lvector_select:
  // A true condition leaves the first operand in place.
  mov x6, x22
  emit b.ne .
  add w7, w23, #2
  vector_get 0, w7
  save_vector w23, wzr
  sub x1, x22, x6
  ldr w0, [x6]
  orr w0, w0, w1, lsl #3
  str w0, [x6]
  mov w0, #V128
  b Lpush_next

Lsimd:
  bl Lu32
  cmp w0, #0x113
  b.hi Lunsupported
  tbnz w0, #8, Lrelaxed
  mov w26, w0
  cmp w26, #0x0b
  b.ls Lvector_memory
  sub w1, w26, #0x54
  cmp w1, #9
  b.ls Lvector_memory
  cmp w26, #0x0d
  b.hi Lvector_op
  add x1, x19, #16
  cmp x1, x20
  b.hi Lbad
  ldr q0, [x19], #16
  cmp w26, #12
  b.eq 1f
  umaxv b1, v0.16b
  umov w1, v1.b[0]
  cmp w1, #32
  b.hs Lbad
  vector_pop 1
  vector_pop 0
  emit ldr q2, .+8
  b 2f
1:
  emit ldr q0, .+8
2:
  emit b .+20
  str q0, [x22], #16
  cmp w26, #12
  b.eq Lvector_push
  emit tbl v0.16b, {v0.16b, v1.16b}, v2.16b
  b Lvector_push

Lvector_memory:
  need HasMemory
  bl Lmem_align
  adr x1, Lvector_align
  cmp w26, #0x54
  sub w6, w26, #0x54-12
  csel w6, w6, w26, hs
  ldrb w7, [x1, x6]
  cmp w0, w7
  b.hi Lbad
  bl Lmem_offset
  mov x27, x0
  cmp w6, #11
  b.lo 1f
  cmp w6, #20
  b.hs 1f
  vector_pop 0
  cmp w6, #11
  b.eq 1f
  byte w8
  lsl w8, w8, w7
  cmp w8, #16
  b.hs Lbad
  lsl w8, w8, #17
1:
  address_type w0
  bl Lpop
  load_slot w5, w23, 1
  mov w9, #1
  lsl w7, w9, w7
  mov w10, w8
  bl Lmemory_address
  mov w8, w10
  template sub x0, x0, #0
  orr w16, w16, w7, lsl #10
  str w16, [x22], #4
  cmp w6, #11
  b.ne 1f
  emit str q0, [x0]
  b Lop
1:
  cmp w6, #12
  b.lo 3f
  cmp w6, #20
  b.hs 3f
  and w6, w6, #3
  cmp w26, #0x58
  b.hs 2f
  adr x1, Llane_load
  ldr w16, [x1, x6, lsl #2]
  str w16, [x22], #4
  adr x1, Llane_insert
  ldr w16, [x1, x6, lsl #2]
  orr w16, w16, w8
  str w16, [x22], #4
  b Lvector_push
2:
  adr x1, Llane_extract
  ldr w16, [x1, x6, lsl #2]
  orr w16, w16, w8
  str w16, [x22], #4
  adr x1, Llane_store
  ldr w16, [x1, x6, lsl #2]
  str w16, [x22], #4
  b Lop
3:
  adr x1, Lvector_load
  add x1, x1, x6, lsl #3
  ldp w0, w1, [x1]
  str w0, [x22], #4
  cbz w1, Lvector_push
  str w1, [x22], #4
  b Lvector_push
Lvector_align:
  .byte 4,3,3,3,3,3,3,0,1,2,3,4,0,1,2,3,0,1,2,3,2,3,0,0
Lvector_load:
  ldr q0, [x0]
  .long 0
  ldr d0, [x0]
  sxtl v0.8h, v0.8b
  ldr d0, [x0]
  uxtl v0.8h, v0.8b
  ldr d0, [x0]
  sxtl v0.4s, v0.4h
  ldr d0, [x0]
  uxtl v0.4s, v0.4h
  ldr d0, [x0]
  sxtl v0.2d, v0.2s
  ldr d0, [x0]
  uxtl v0.2d, v0.2s
  ld1r {v0.16b}, [x0]
  .long 0
  ld1r {v0.8h}, [x0]
  .long 0
  ld1r {v0.4s}, [x0]
  .long 0
  ld1r {v0.2d}, [x0]
  .long 0
  .space 9*8
  ldr s0, [x0]
  .long 0
  ldr d0, [x0]
  .long 0
Llane_load:
  ldrb w1, [x0]
  ldrh w1, [x0]
  ldr w1, [x0]
  ldr x1, [x0]
Llane_insert:
  mov v0.b[0], w1
  mov v0.h[0], w1
  mov v0.s[0], w1
  mov v0.d[0], x1
Llane_extract:
  umov w1, v0.b[0]
  umov w1, v0.h[0]
  umov w1, v0.s[0]
  umov x1, v0.d[0]
Llane_store:
  strb w1, [x0]
  strh w1, [x0]
  str w1, [x0]
  str x1, [x0]

.set Unary, 1
.set Binary, 2
.set Ternary, 3
.set Reduce, 4
.set Shift, 5
.set Splat, 6
.set Extract, 7
.set Replace, 8

// Constant lane shifts map directly to SHL, SSHR and USHR.
Lvector_immediate:
  cmp w26, #0x41
  b.ne Lliteral
  add x1, x19, #2
  cmp x1, x20
  b.hi Lbad
  ldrb w6, [x19, #1]
  sub w7, w6, #0x6b
  lsr w8, w7, #5
  cmp w8, #3
  b.hi Lliteral
  and w7, w7, #31
  cmp w7, #2
  b.hi Lliteral
  tbz w6, #7, 1f
  cmp x1, x20
  b.hs Lbad
  ldrb w2, [x1], #1
  cmp w2, #1
  b.ne Lliteral
1:
  mov x19, x1
  mov w6, #8
  lsl w6, w6, w8
  sub w1, w6, #1
  and w8, w0, w1
  mov w0, #V128
  bl Lpop
  mov w0, #V128
  cbz w8, Lpush_next
  load_vector w5, w23, 0
  adr x1, Lshift_ops
  ldr w16, [x1, x7, lsl #2]
  add w1, w6, w8
  lsl w6, w6, #1
  sub w6, w6, w8
  cmp w7, #0
  csel w6, w1, w6, eq
  bfi w16, w6, #16, #7
  orr w16, w16, w5, lsl #5
  b Lvector_result
Lshift_ops:
  shl v0.16b, v0.16b, #0
  sshr v0.16b, v0.16b, #8
  ushr v0.16b, v0.16b, #8

// Reuse standard SIMD where its result is also a valid relaxed result.
Lrelaxed:
  adr x1, Lrelaxed_ops
  sub w0, w0, #0x100
  ldrh w26, [x1, x0, lsl #1]
  b Lvector_op
Lrelaxed_ops:
  .short 0x0e, 0xf8, 0xf9, 0xfc, 0xfd
  .short 0x105, 0x106, 0x107, 0x108
  .short 0x52, 0x52, 0x52, 0x52
  .short 0xe8, 0xe9, 0xf4, 0xf5, 0x82, 0x112, 0x113
Lvector_op:
  addr x1, Lvector_table
  add x1, x1, x26, lsl #2
  ldrh w6, [x1]
  cbz w6, Lunsupported
  adr x2, Lvector_code
  add x6, x2, x6
  ldrb w7, [x1, #2]
  mov w27, #0
  mov w28, #V128
  cmp w7, #Splat
  b.lo 2f
  ldrb w9, [x1, #3]
  and w8, w9, #3
  lsr w9, w9, #2
  orr w9, w9, #0x40
  b.eq 1f
  byte w27
  lsl w27, w27, w8
  cmp w27, #16
  b.hs Lbad
  lsl w27, w27, #17
  cmp w7, #Extract
  b.ne 1f
  mov w28, w9
  b 5f
1:
  mov w0, w9
  bl Lpop
  sub w0, w9, #V128
  cmp w0, #2
  b.ls 30f
  load_slot w5, w23, 1
  template mov x2, x0
  orr w16, w16, w5, lsl #16
  b 31f
30:
  mov w17, w23
  mov w2, #1
  bl Lfload
  template fmov x2, d0
  orr w16, w16, w2, lsl #5
31:
  str w16, [x22], #4
  cmp w7, #Splat
  b.eq 6f
  b 5f
2:
  cmp w7, #Shift
  b.ne 3f
  mov w0, #127
  bl Lpop
  load_slot w5, w23, 1
  template mov w2, w0
  orr w16, w16, w5, lsl #16
  str w16, [x22], #4
  b 5f
3:
  cmp w7, #Reduce
  b.ne 4f
  mov w28, #127
  b 5f
4:
  // Single-instruction operations can read and write the register window directly.
  ldr w0, [x6, #4]
  cbnz w0, 7f
  cmp w7, #Binary
  b.hi 7f
  b.eq 8f
  mov w0, #V128
  bl Lpop
  load_vector w5, w23, 0
  ldr w16, [x6]
  orr w16, w16, w5, lsl #5
  b Lvector_result
8:
  mov w0, #V128
  bl Lpop
  load_vector w8, w23, 1
  mov w0, #V128
  bl Lpop
  load_vector w5, w23, 0
  ldr w16, [x6]
  tbz w16, #5, 9f
  mov w1, w5
  mov w5, w8
  mov w8, w1
9:
  bfi w16, w5, #5, #5
  bfi w16, w8, #16, #5
  b Lvector_result
7:
  cmp w7, #Unary
  b.eq 5f
  cmp w7, #Ternary
  b.ne 1f
  vector_pop 2
1:
  vector_pop 1
5:
  vector_pop 0
6:
  ldr w0, [x6], #4
  orr w0, w0, w27
1:
  str w0, [x22], #4
  ldr w0, [x6], #4
  cbnz w0, 1b
  cmp w28, #V128
  b.ne Lsave_x0
  b Lvector_push
Lvector_result:
  sub w1, w23, w15
  cmp w1, #SlotRegs
  b.hs 1f
  add w1, w1, #16
  orr w16, w16, w1
  str w16, [x22], #4
  mov w0, #V128
  b Lpush_next
1:
  str w16, [x22], #4
Lvector_push:
  save_vector w23, wzr
  mov w0, #V128
  b Lpush_next

#include "wasm_simd_table_arm64.inc"

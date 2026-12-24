Latomic:
  bl Lu32
  cmp w0, #3
  b.ne 1f
  byte w0
  cbnz w0, Lbad
  emit dmb ish
  b Lop
1:
  mov w26, w0
  need HasMemory
  cmp w26, #2
  b.hi 3f
  bl Lspill
  bl Lmem_align
  cmp w26, #2
  mov w1, #2
  cinc w1, w1, eq
  cmp w0, w1
  b.ne Lbad
  bl Lmem_offset
  mov x27, x0
  cbz w26, 2f
  mov w0, #126
  bl Lpop
2:
  cmp w26, #2
  mov w0, #126
  cinc w0, w0, ne
  bl Lpop
  address_type w0
  bl Lpop
  ldr w1, [x21, #MemIndex]
  orr w26, w26, w1, lsl #RtMemoryShift
  add w26, w26, #RtAtomicNotify
  mov w28, #127
  b Lhelper_result
3:
  // Nine families, each with the same seven combinations of type and width.
  sub w0, w26, #0x10
  cmp w0, #62
  b.hi Lunsupported
  mov w1, #7
  udiv w6, w0, w1
  msub w9, w6, w1, w0
  adr x1, Latomic_align
  ldrb w7, [x1, x9]
  adr x1, Latomic_types
  ldrb w28, [x1, x9]
  bl Lmem_align
  cmp w0, w7
  b.ne Lbad
  bl Lmem_offset
  mov x27, x0
  mov w9, w7
  mov w7, #1
  lsl w7, w7, w9
  cbz w6, 2f
  mov w0, w28
  bl Lpop
  cmp w6, #8
  b.ne 2f
  mov w0, w28
  bl Lpop
2:
  address_type w0
  bl Lpop
  load_slot w5, w23, 1
  bl Lmemory_address
  template sub x0, x0, #0
  orr w16, w16, w7, lsl #10
  str w16, [x22], #4
  cbz w9, 1f
  adr x1, Latomic_check
  ldr w16, [x1, x9, lsl #2]
  str w16, [x22], #4
  emit b.eq .+12
  trap
1:
  cbz w6, 4f
  add w4, w23, #1
  load_slot w5, w4, 1
  template mov x1, x0
  orr w16, w16, w5, lsl #16
  str w16, [x22], #4
  cmp w6, #3
  b.ne 2f
  emit neg x1, x1
2:
  cmp w6, #4
  b.ne 3f
  emit mvn x1, x1
3:
  cmp w6, #8
  b.ne 4f
  add w4, w4, #1
  load_slot w5, w4, 2
  template mov x2, x0
  orr w16, w16, w5, lsl #16
  str w16, [x22], #4
4:
  adr x1, Latomic_ops
  ldr w16, [x1, x6, lsl #2]
  orr w16, w16, w9, lsl #30
  str w16, [x22], #4
  cmp w6, #1
  b.eq Lop
  mov w5, #1
  save_slot w23, w5
  mov w0, w28
  b Lpush_next

Latomic_align:
  .byte 2,3,0,1,0,1,2,0
Latomic_types:
  .byte 127,126,127,127,126,126,126,0
Latomic_check:
  .long 0
  tst x0, #1
  tst x0, #3
  tst x0, #7
Latomic_ops:
  ldarb w1, [x0]
  stlrb w1, [x0]
  ldaddalb w1, w1, [x0]
  ldaddalb w1, w1, [x0]
  ldclralb w1, w1, [x0]
  ldsetalb w1, w1, [x0]
  ldeoralb w1, w1, [x0]
  swpalb w1, w1, [x0]
  casalb w1, w2, [x0]

// Bit 6 of the alignment flags introduces a memory index before the offset.
Lmem_align:
  mov x8, x30
  bl Lu32
  mov w10, w0
  mov w0, #0
  tbz w10, #6, 1f
  index HasMemory
  bic w10, w10, #64
1:
  bl Lselect_memory
  mov w0, w10
  ret x8

Lmemory_index:
  mov x8, x30
  index HasMemory
  bl Lselect_memory
  orr w26, w26, w0, lsl #RtMemoryShift
  ret x8
Lselect_memory:
  memory_spec x1, x21, x0
  ldr w1, [x1, #Memory64]
  stp w0, w1, [x21, #MemIndex]
  ret

Lmem_offset:
  mov x8, x30
  bl Lu64
  lsr x1, x0, #32
  cbz x1, 1f
  ldr w1, [x21, #MemType]
  cbz w1, Lbad
1:
  ret x8

Lmemory_op:
  need HasMemory
  cmp w26, #OpMemorySize
  b.lo 1f
  b.hi 2f
  bl Lmemory_index
  address_type w28
  ldr w1, [x21, #MemIndex]
  template ldr x0, [x21, #MemStates]
  add w16, w16, w1, lsl #10
  str w16, [x22], #4
  emit add x0, x0, #Pages
  template ldar w0, [x0]
  b Lslot_result
2:
  bl Lspill
  bl Lmemory_index
  mov w27, #0
  address_type w28
  mov w0, w28
  bl Lpop
  b Lhelper_result
1:
  sub w6, w26, #0x28
  bl Lmem_align
  adr x1, Lalignments
  ldrb w1, [x1, x6]
  cmp w0, w1
  b.hi Lbad
  mov w7, #1
  lsl w7, w7, w1
  bl Lmem_offset
  mov x27, x0
  adr x1, Lmem_types
  ldrb w28, [x1, x6]
  sub w13, w28, #V128
  cmp w13, #2
  cset w13, ls
  cmp w26, #OpI32Store
  b.lo 2f
  mov w0, w28
  bl Lpop
  mov w28, #0
  cbnz w13, 1f
  load_slot w4, w23, 2
  b 2f
1:
  mov w17, w23
  mov w2, #2
  bl Lfload
  mov w4, w2
2:
  address_type w0
  bl Lpop
  load_slot w5, w23, 1
  bl Lmemory_address
  adr x1, Laccess
  ldr w16, [x1, x6, lsl #2]
  orr w16, w16, w13, lsl #26
  cbz w28, 3f
  cbz w13, Lslot_result
  b Lfp_result
3:
  orr w16, w16, w4
  str w16, [x22], #4
  b Lop
Lmemory_address:
  ldp w11, w12, [x21, #MemIndex]
  cbz w11, 7f
  // Select the indexed base for this access only. A shared size needs acquire.
  emit stp x22, x23, [sp, #-16]!
  template ldr x0, [x21, #MemStates]
  add w16, w16, w11, lsl #10
  str w16, [x22], #4
  emit ldr x22, [x0, #Memory]
  emit add x23, x0, #Pages
  emit ldar w23, [x23]
  emit add x23, x22, x23, lsl #16
7:
  cbz w12, 1f
  // Both operands must fit in 36 bits before adding the base and width.
  lsr x1, x27, #36
  cbz x1, 2f
  trap
  ret
2:
  template tst x0, #0xfffffff000000000
  orr w16, w16, w5, lsl #5
  str w16, [x22], #4
  emit b.eq .+12
  trap
  template add x0, x22, x0
  b 2f
1:
  // Check the exclusive end in 64 bits, then access at end - width.
  template add x0, x22, w0, uxtw
2:
  orr w16, w16, w5, lsl #16
  str w16, [x22], #4
  add x8, x27, x7
  cmp x8, #4096
  b.lo 3f
  emit_offset 1
  emit add x0, x0, x1
  mov w8, w7
3:
  template add x0, x0, #0
  orr w16, w16, w8, lsl #10
  str w16, [x22], #4
  emit cmp x0, x23
  cbz w11, 7f
  emit ldp x22, x23, [sp], #16
  emit b.ls .+12
  trap
  ret
7:
  add x1, x21, #MemSpecs
  ldr w1, [x1, #Shared]
  cbz w1, 6f
  emit b.ls .+8
  emit blr x24
  ret
6:
  // Share a bounds trap across nearby loads and stores.
  template b.hi .
  branch_back x14, 4f
  b 5f
4:
  emit b.ls .+8
  mov x14, x22
  emit br x24
5:
  ret
Laccess:
  ldur w0, [x0, #-4]
  ldur x0, [x0, #-8]
  ldur w0, [x0, #-4]
  ldur x0, [x0, #-8]
  ldursb w0, [x0, #-1]
  ldurb w0, [x0, #-1]
  ldursh w0, [x0, #-2]
  ldurh w0, [x0, #-2]
  ldursb x0, [x0, #-1]
  ldurb w0, [x0, #-1]
  ldursh x0, [x0, #-2]
  ldurh w0, [x0, #-2]
  ldursw x0, [x0, #-4]
  ldur w0, [x0, #-4]
  stur w0, [x0, #-4]
  stur x0, [x0, #-8]
  stur w0, [x0, #-4]
  stur x0, [x0, #-8]
  sturb w0, [x0, #-1]
  sturh w0, [x0, #-2]
  sturb w0, [x0, #-1]
  sturh w0, [x0, #-2]
  stur w0, [x0, #-4]
Lalignments:
  .byte 2,3,2,3,0,0,1,1,0,0,1,1,2,2,2,3,2,3,0,1,0,1,2,0
Lmem_types:
  .byte 127,126,125,124,127,127,127,127,126,126,126,126
  .byte 126,126,127,126,125,124,127,127,126,126,126,0

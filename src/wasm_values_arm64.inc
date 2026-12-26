// The first ADD covers 512 slots. Larger offsets need a second, shifted ADD.
.macro frame_addr reg, slot=w23
  template add \reg, x19, #0
  bfi w16, \slot, #13, #9
  str w16, [x22], #4
  lsr w1, \slot, #9
  cbz w1, 986f
  template add \reg, \reg, #0, lsl #12
  orr w16, w16, w1, lsl #10
  str w16, [x22], #4
986:
.endm

// Vectors use the same slot window as scalars, in v16..v30.
.macro load_vector dest, slot, tmp
  sub \dest, \slot, w15
  cmp \dest, #SlotRegs
  b.hs 987f
  add \dest, \dest, #16
  b 988f
987:
  frame_addr x0, \slot
  emit ldr q\tmp, [x0]
  mov \dest, #\tmp
988:
.endm
.macro save_vector slot, src
  sub w17, \slot, w15
  cmp w17, #SlotRegs
  b.hs 987f
  template mov v16.16b, v0.16b
  orr w16, w16, \src, lsl #5
  orr w16, w16, \src, lsl #16
  orr w16, w16, w17
  str w16, [x22], #4
  b 988f
987:
  frame_addr x0, \slot
  template str q0, [x0]
  orr w16, w16, \src
  str w16, [x22], #4
988:
.endm

// Store (Lspill) or load (Lreload) the window slots [w15, w23). Neighbor
// scalars of one register class share an STP or LDP. Keeps w6 and x10.
Lspill:
  mov w9, #0
  b 1f
Lreload:
  mov w9, #0x400000
1:
  mov w8, #19 << 5
// w8 holds the base register in bits 5..9, w9 the load bit.
Lmove_window:
  subs w4, w23, w15
  b.ls 8f
  mov w1, #SlotRegs
  cmp w4, w1
  csel w4, w4, w1, lo
  cbz w15, 2f
  frame_addr x0, w15
  mov w8, #0
2:
  add x3, x24, x15, lsl #2
  mov w1, #0
3:
  orr w16, w9, w8
  ldr w2, [x3, x1, lsl #2]
  subs w2, w2, #V128
  b.eq 6f
  cmp w2, #2
  cset w2, ls
  mov w7, #13
  madd w5, w2, w7, w1
  add w5, w5, #3
  orr w16, w16, w5
  add w5, w1, #1
  cmp w5, w4
  b.hs 4f
  ldr w7, [x3, x5, lsl #2]
  subs w7, w7, #V128
  b.eq 4f
  cmp w7, #2
  cset w7, ls
  cmp w7, w2
  b.ne 4f
  add w5, w16, #1
  bfi w16, w5, #10, #5
  orr w16, w16, w1, lsl #15
  add w1, w1, #2
  mov w7, #0xa9000000
  cbz w2, 5f
  mov w7, #0x6d000000
  b 5f
4:
  orr w16, w16, w1, lsl #10
  orr w16, w16, w2, lsl #26
  mov w7, #0xf9000000
  add w1, w1, #1
  b 5f
6:
  orr w16, w16, w1, lsl #15
  add w5, w1, #16
  orr w16, w16, w5
  mov w7, #0x3c800000
  add w1, w1, #2
5:
  orr w16, w16, w7
  str w16, [x22], #4
  cmp w1, w4
  b.lo 3b
8:
  ret

.macro emit_offset reg
  template movz x0, #0
  add w16, w16, #\reg
  bfi w16, w27, #5, #16
  str w16, [x22], #4
  lsr x8, x27, #16
  cbz x8, 987f
  template movk x0, #0, lsl #16
  add w16, w16, #\reg
986:
  bfi w16, w8, #5, #16
  str w16, [x22], #4
  add w16, w16, #0x200, lsl #12
  lsr x8, x8, #16
  cbnz x8, 986b
987:
.endm

Lhelper_result:
  frame_addr x0
  template movz w1, #0
  bfi w16, w26, #5, #16
  str w16, [x22], #4
  lsr w1, w26, #16
  cbz w1, 1f
  template movk w1, #0, lsl #16
  orr w16, w16, w1, lsl #5
  str w16, [x22], #4
1:
  emit_offset 2
  emit blr x20
Lcall_result:
  cmp w26, #OpCallIndirect
  b.hi 1f
  add x2, x28, #16
  bl Lpush_types
  b Lresume
1:
  cbz w28, Lresume
  mov w0, w28
  bl Lpush
Lresume:
  bl Lreload
  b Lop

Llocal:
  index Locals
  add x1, x21, #LocalSlots
  ldrh w27, [x1, x0, lsl #1]
  ldr w0, [x24, x27, lsl #2]
  cmp w0, #V128
  b.eq Lvector_local
  tbz w0, #7, 2f
  add x1, x21, #InitFlags
  ldrb w2, [x1, x27]
  cbnz w2, 2f
  cmp w26, #OpLocalGet
  b.eq Lbad
  strb w0, [x1, x27]
  ldr w2, [x21, #InitCount]
  add x1, x21, #InitList
  strh w27, [x1, x2, lsl #1]
  add w2, w2, #1
  str w2, [x21, #InitCount]
2:
  cmp w26, #OpLocalGet
  b.eq 1f
  bl Lpop
  mov w1, w23
  mov w5, w27
  bl Lcopy
  cmp w26, #OpLocalSet
  b.eq Lop
  ldr w0, [x24, x27, lsl #2]
  bl Lpush
  b Lnext_op
1:
  mov w1, w27
  mov w5, w23
  bl Lcopy
  ldr w0, [x24, x27, lsl #2]
  b Lpush_next

// Emit a copy of the scalar in slot w1 to slot w5. w0 is its type.
// Clobbers x0, x2, w16 and w17.
Lcopy:
  cmp w1, w5
  b.eq 3f
  sub w0, w0, #V128
  cmp w0, #2
  cset w0, ls
  mov w2, #13
  madd w2, w0, w2, wzr
  add w2, w2, #3
  sub w16, w1, w15
  sub w17, w5, w15
  cmp w16, #SlotRegs
  b.hs 5f
  add w2, w2, w16
  cmp w17, #SlotRegs
  b.hs 4f
  sub w16, w2, w16
  add w17, w17, w16
  cbnz w0, 2f
  template mov x0, x0
  orr w16, w16, w2, lsl #16
  b 1f
2:
  // Apple CPUs rename full vector moves, but not FMOV.
  template mov v0.16b, v0.16b
  orr w16, w16, w2, lsl #5
  orr w16, w16, w2, lsl #16
1:
  orr w16, w16, w17
  str w16, [x22], #4
3:
  ret
4:
  template str x0, [x19]
  mov w17, w5
  b 6f
5:
  cmp w17, #SlotRegs
  b.hs 7f
  add w2, w2, w17
  template ldr x0, [x19]
  mov w17, w1
6:
  orr w16, w16, w0, lsl #26
  orr w16, w16, w2
  b Lslot_mem
7:
  mov x0, x30
  template ldr x0, [x19]
  mov w17, w1
  bl Lslot_mem
  mov x30, x0
  template str x0, [x19]
  mov w17, w5
  b Lslot_mem

// Set w2 to the FP register of slot w17, loading d<w2> outside the window.
Lfload:
  sub w16, w17, w15
  cmp w16, #SlotRegs
  b.hs 1f
  add w2, w16, #16
  ret
1:
  template ldr d0, [x19]
  orr w16, w16, w2
  b Lslot_mem
Lglobal:
  index Globals
  mov w27, w0
  ldr x1, [x21, #AtGlobalTypes]
  add x1, x1, x27, lsl #3
  ldr w28, [x1]
  cmp w26, #OpGlobalGet
  b.eq 1f
  ldrb w0, [x1, #4]
  cbz w0, Lbad
1:
  cmp w28, #V128
  b.eq Lvector_global
  sub w7, w28, #V128
  cmp w7, #2
  cset w7, ls
  cmp w26, #OpGlobalGet
  b.ne 2f
  bl Lglobal_slot
  template ldr x0, [x0]
  orr w16, w16, w6, lsl #5
  orr w16, w16, w27, lsl #11
  cbz w7, Lslot_result
  orr w16, w16, #0x4000000
  b Lfp_result
2:
  mov w0, w28
  bl Lpop
  bl Lglobal_slot
  cbnz w7, 3f
  load_slot w5, w23, 1
  b 4f
3:
  mov w17, w23
  mov w2, #1
  bl Lfload
  mov w5, w2
4:
  template str x0, [x0]
  orr w16, w16, w6, lsl #5
  orr w16, w16, w27, lsl #11
  orr w16, w16, w5
  orr w16, w16, w7, lsl #26
  str w16, [x22], #4
  b Lop

// Emit the address of global w27. An imported one is behind a pointer.
// Out: w6 = base register, w27 = offset in units of 16 bytes
// Clobbers: x0, x1, x8, w16, flags
Lglobal_slot:
  mov w6, #25
  ldr w1, [x21, #ImportGlobals]
  cmp w27, w1
  cset w1, lo
  cmp w27, #2048
  b.lo 1f
  emit_offset 0
  emit add x0, x25, x0, lsl #4
  mov w6, #0
  mov w27, #0
1:
  cbz w1, 2f
  template ldr x0, [x0]
  orr w16, w16, w6, lsl #5
  orr w16, w16, w27, lsl #11
  str w16, [x22], #4
  mov w6, #0
  mov w27, #0
2:
  ret
Lconst:
  mov w0, w26
  bl Lconstant
  mov w28, #0xc0
  sub w28, w28, w26
  cmp w26, #OpI64Const
  b.hi Lliteral
  cmp x19, x20
  b.hs Lbad
  cmp w23, #MaxSlots
  b.hs Llimit
  ldrb w1, [x19]
  cmp w1, #0xfd
  b.eq Lvector_immediate
  sub w6, w26, #0x41
  mov w7, #18
  mul w6, w6, w7
  sub w7, w1, w6
  cmp w7, #0x6c
  b.eq Lmul_literal
  // Fold small signed constants into ADD or SUB.
  sub w1, w7, #0x6a
  cmp w1, #1
  b.hi 1f
  sxtw x8, w0
  cmp w6, #0
  csel x8, x8, x0, eq
  cmp x8, #0
  cneg x8, x8, mi
  cset w7, mi
  eor w7, w7, w1
  cmp x8, #4096
  b.hs Lliteral
  add x19, x19, #1
  mov w0, w28
  bl Lpop
  load_slot w5, w23, 1
  template add w0, w0, #0
  orr w16, w16, w7, lsl #30
  orr w16, w16, w8, lsl #10
  orr w16, w16, w5, lsl #5
  b Lwidth
1:
  // Fold (a << k) op local into a shifted register operand.
  sub w7, w7, #0x74
  cmp w7, #2
  b.hi Lliteral
  add x1, x19, #4
  cmp x1, x20
  b.hi Lshift_literal
  ldrb w1, [x19, #1]
  cmp w1, #0x20
  b.ne Lshift_literal
  mov x8, x0
  mov x9, x19
  add x19, x19, #2
  index Locals
  add x1, x21, #LocalSlots
  ldrh w10, [x1, x0, lsl #1]
  mov w12, w0
  byte w11
  sub w11, w11, w6
  sub w11, w11, #0x67
  cmp w11, #3                // add
  b.eq 1f
  sub w1, w11, #10           // and, or, xor
  cmp w1, #2
  b.hi 3f
1:
  ldr w0, [x24, x10, lsl #2]
  cmp w0, w28
  b.ne Lbad
  bl Lpop
  // If the folded operation reads the preceding tee and immediately
  // replaces it, discard the tee's store. Match one-byte local indices.
  cmp w10, w27
  b.ne 6f
  cmp w12, #128
  b.hs 6f
  add x1, x19, #2
  cmp x1, x20
  b.hi 6f
  ldrh w1, [x19]
  sub w1, w1, w12, lsl #8
  sub w1, w1, #0x21
  cmp w1, #1
  b.hi 6f
  sub x22, x22, #4
6:
  load_slot w5, w23, 1
  // After local.tee the operand already holds the local's value.
  mov w4, w5
  cmp w10, w27
  b.eq 5f
  load_slot w4, w10, 2
5:
  adr x1, Lalu
  ldr w16, [x1, x11, lsl #2]
  orr w16, w16, w4, lsl #5
  orr w16, w16, w5, lsl #16
  cbz w7, 2f
  eor w7, w7, #3            // ARM encodes LSR as 1 and ASR as 2
2:
  and w8, w8, #63
  cbnz w6, 4f
  and w8, w8, #31
4:
  orr w16, w16, w7, lsl #22
  orr w16, w16, w8, lsl #10
  b Lwidth
3:
  mov x19, x9
  mov x0, x8
Lshift_literal:
  cbnz w7, Lliteral
  and w8, w0, #63
  cbnz w6, Lshift_left
  and w8, w0, #31
Lshift_left:
  mov w7, #31
  b Lscaled_add
Lmul_literal:
  // Lower multiplication by 2^k or 2^k +/- 1 to a shifted ADD.
  cbz x0, Lliteral
  sub x1, x0, #1
  tst x0, x1
  b.eq 1f
  sub x2, x1, #1
  mov w7, #0
  tst x1, x2
  b.eq 2f
  add x1, x0, #1
  cbz x1, Lliteral
  tst x0, x1
  b.ne Lliteral
  mov w7, #2
  b 2f
1:
  mov x1, x0
  mov w7, #31
2:
  rbit x8, x1
  clz x8, x8
  cbnz w6, Lscaled_add
  cmp w8, #32
  b.hs Lliteral
Lscaled_add:
  add x19, x19, #1
  mov w0, w28
  bl Lpop
  load_slot w5, w23, 1
  cbnz w7, 1f
  mov w7, w5
  b 2f
1:
  cmp w7, #2
  b.ne 2f
  template neg x2, x0
  orr w16, w16, w5, lsl #16
  str w16, [x22], #4
2:
  template add w0, w0, w0
  orr w16, w16, w7, lsl #5
  orr w16, w16, w8, lsl #10
  orr w16, w16, w5, lsl #16
  b Lwidth
Lliteral:
  // MOVN encodes small negative constants in one instruction.
  tbz w0, #31, 2f
  mvn x1, x0
  lsr x2, x1, #16
  tbz w28, #0, 1f
  and x2, x2, #0xffff
1:
  cbnz x2, 2f
  template movn w0, #0
  bfi w16, w1, #5, #16
  b Lwidth
2:
  // Start at the first nonzero halfword. Many floats need just one MOVZ.
  rbit x1, x0
  clz x1, x1
  and w1, w1, #48
  lsr x0, x0, x1
  lsr w1, w1, #4
  template movz x0, #0
  orr w16, w16, w1, lsl #21
  bfi w16, w0, #5, #16
  lsr x0, x0, #16
  cbz x0, Lslot_result
  str w16, [x22], #4
1:
  add w1, w1, #1
  template movk x0, #0
  orr w16, w16, w1, lsl #21
  bfi w16, w0, #5, #16
  str w16, [x22], #4
  lsr x0, x0, #16
  cbnz x0, 1b
  b Lsave_x0
Lselect:
  cmp w26, #OpDrop
  b.ne 1f
  mov w0, #0
  bl Lpop
  b Lop
1:
  mov w27, #0
  cmp w26, #OpSelectTyped
  b.ne 2f
  bl Lu32
  cmp w0, #1
  b.ne Lbad
  bl Lnumeric
  mov w27, w0
2:
  mov w0, #127
  bl Lpop
  load_slot w5, w23, 1
  template cmp w0, #0
  orr w16, w16, w5, lsl #5
  str w16, [x22], #4
  mov w0, w27
  bl Lpop
  cbnz w27, 3f
  mov w27, w0
3:
  mov w0, w27
  bl Lpop
  cbnz w27, 4f
  mov w27, w0
4:
  cmp w26, #OpSelectTyped
  b.eq 5f
  cbz w27, 5f
  sub w0, w27, #V128
  cmp w0, #4
  b.hi Lbad
5:
  mov w28, w27
  add w7, w23, #1
  sub w0, w27, #V128
  cbz w0, Lvector_select
  cmp w0, #2
  b.ls 6f
  load_slot w5, w7, 1
  load_slot w6, w23, 2
  template csel x0, x0, x0, ne
  orr w16, w16, w6, lsl #5
  orr w16, w16, w5, lsl #16
  b Lslot_result
6:
  mov w17, w7
  mov w2, #1
  bl Lfload
  mov w5, w2
  mov w17, w23
  mov w2, #2
  bl Lfload
  template fcsel d0, d0, d0, ne
  orr w16, w16, w2, lsl #5
  orr w16, w16, w5, lsl #16
  b Lfp_result

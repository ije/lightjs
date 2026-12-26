Lnumeric_op:
  cmp w26, #OpI64GeU
  b.ls Lcompare
  cmp w26, #OpI32Clz
  b.lo Lfloat
  cmp w26, #OpI64Rotr
  b.ls Linteger
  cmp w26, #OpI32WrapI64
  b.lo Lfloat
  cmp w26, #OpI64Extend32S
  b.ls Lconvert
  sub w0, w26, #OpRefNull
  cmp w0, #OpBrOnNonNull-OpRefNull
  b.ls Lcore_op
  cmp w26, #OpGC
  b.eq Lcore_op
  cmp w26, #OpSIMD
  b.eq Lsimd
  cmp w26, #OpAtomic
  b.eq Latomic
  cmp w26, #OpMisc
  b.ne Lunsupported
  bl Lu32
  cmp w0, #17
  b.hi Lunsupported
  add w26, w0, #MiscBase
  cmp w0, #11
  b.hi Lcore_op
  cmp w0, #8
  b.lo Lsaturate
  bl Lspill
  mov w27, #0
  mov w28, #0
  cmp w26, #RtDataDrop
  b.hi 1f
  bl Lu32
  ldr w1, [x21, #DataCount]
  add x2, x0, #1
  cmp x2, x1
  b.hs Lbad
  mov w27, w0
  cmp w26, #RtDataDrop
  b.eq Lhelper_result
1:
  mov w9, w26
  bl Lmemory_index
  address_type w6
  mov w7, #127
  mov w8, w6
  cmp w9, #RtMemoryInit
  csel w8, w7, w8, eq
  cmp w9, #RtMemoryCopy
  b.ne 2f
  index HasMemory
  mov w27, w0
  memory_spec x1, x21, x0
  ldr w1, [x1, #Memory64]
  sub w7, w7, w1
  orr w8, w6, w7             // copy length uses the narrower address type.
2:
  mov w0, w8
  bl Lpop
  mov w0, w7
  bl Lpop
  mov w0, w6
  bl Lpop
  b Lhelper_result

Lcompare:
  sub w6, w26, #0x45
  mov w7, #127
  cmp w6, #11
  b.lo 1f
  sub w6, w6, #11
  mov w7, #126
1:
  mov w0, w7
  bl Lpop
Lcompare_popped:
  load_slot w5, w23, 1
  cbnz w6, 2f
  template cmp w0, #0
  orr w16, w16, w5, lsl #5
  b 3f
2:
  mov w0, w7
  bl Lpop
  load_slot w4, w23, 2
  template cmp w0, w0
  orr w16, w16, w4, lsl #5
  orr w16, w16, w5, lsl #16
3:
  tbnz w7, #0, 4f
  orr w16, w16, #0x80000000
4:
  str w16, [x22], #4
  adr x1, Lconditions
Lcondition:
  ldr w16, [x1, x6, lsl #2]
  mov w28, #127
  cmp x19, x20
  b.hs Lbad
  ldrb w1, [x19]
  cmp w1, #13
  ccmp w1, #4, #4, ne
  b.ne Lslot_result
  // CSET encodes the inverse condition needed to skip the branch.
  ubfx w27, w16, #12, #4
  template b.eq .
  orr w27, w16, w27
  mov w28, #1
  mov w26, w1
  add x19, x19, #1
  cmp w1, #4
  b.ne Lbranch
  // An if skips its jump to the else arm when the condition holds.
  eor w16, w27, #1
  orr w16, w16, #0x40
  str w16, [x22], #4
  b Lblock
Lconditions:
  cset w0, eq
  cset w0, eq
  cset w0, ne
  cset w0, lt
  cset w0, lo
  cset w0, gt
  cset w0, hi
  cset w0, le
  cset w0, ls
  cset w0, ge
  cset w0, hs

Linteger:
  sub w6, w26, #0x67
  mov w28, #127
  cmp w6, #18
  b.lo 1f
  sub w6, w6, #18
  mov w28, #126
1:
  cmp w6, #2
  b.ls Lcount
  mov w0, w28
  bl Lpop
  load_slot w5, w23, 1
  mov w0, w28
  bl Lpop
  load_slot w4, w23, 2
  cmp w6, #16
  b.ne 2f
  template neg x1, x0
  orr w16, w16, w5, lsl #16
  str w16, [x22], #4
  mov w5, #1
2:
  adr x1, Lalu
  ldr w16, [x1, x6, lsl #2]
  orr w16, w16, w4, lsl #5
  orr w16, w16, w5, lsl #16
  sub w1, w6, #6
  cmp w1, #3
  b.hi Lwidth

  // Division and remainder trap on zero. Only div_s traps on MIN / -1.
  lsl w7, w28, #31
  eor w7, w7, #0x80000000
  orr w8, w16, w7
  cbz w1, 1f
  template cbnz w0, .+12
  orr w16, w16, w7
  orr w16, w16, w5
  str w16, [x22], #4
  b 2f
1:
  // Negating MIN sets the overflow flag.
  template negs wzr, w0
  orr w16, w16, w7
  orr w16, w16, w4, lsl #16
  str w16, [x22], #4
  template ccmn w0, #1, #0, vs
  orr w16, w16, w7
  orr w16, w16, w5, lsl #5
  str w16, [x22], #4
  template ccmp w0, #0, #4, ne
  orr w16, w16, w7
  orr w16, w16, w5, lsl #5
  str w16, [x22], #4
  emit b.ne .+12
2:
  trap
  mov w16, w8
  cmp w6, #8
  b.lo Lslot_result
  str w16, [x22], #4
  template msub w0, w0, w0, w0
  orr w16, w16, w4, lsl #10
  orr w16, w16, w5, lsl #16
  b Lwidth
Lcount:
  mov w0, w28
  bl Lpop
  load_slot w4, w23, 1
  cmp w6, #2
  b.ne 3f
  template fmov s0, w0
  tbnz w28, #0, 4f
  template fmov d0, x0
4:
  orr w16, w16, w4, lsl #5
  str w16, [x22], #4
  emit cnt.8b v0, v0
  emit addv.8b b0, v0
  template fmov w0, s0
  b Lslot_result
3:
  cbz w6, 1f
  template rbit w0, w0
  orr w16, w16, w4, lsl #5
  tbnz w28, #0, 2f
  orr w16, w16, #0x80000000
2:
  str w16, [x22], #4
  mov w4, #0
1:
  template clz w0, w0
  orr w16, w16, w4, lsl #5
Lwidth:
  tbnz w28, #0, 1f
  orr w16, w16, #0x80000000
1:
// w16 writes an integer register. A float result passes through x0.
Lslot_result:
  sub w0, w28, #V128 + 1
  cmp w0, #1
  sub w1, w23, w15
  ccmp w1, #SlotRegs, #2, hi
  b.hs Lsave_result
  add w1, w1, #3
  orr w16, w16, w1
Lpush_result:
  str w16, [x22], #4
  mov w0, w28
  b Lpush_next
Lsave_result:
  str w16, [x22], #4
Lsave_x0:
  sub w0, w28, #V128 + 1
  cmp w0, #1
  sub w1, w23, w15
  ccmp w1, #SlotRegs, #2, ls
  b.hs 1f
  template fmov d0, x0
  add w1, w1, #16
  orr w16, w16, w1
  b Lpush_result
1:
  save_slot w23, wzr
  mov w0, w28
  b Lpush_next
// w16 writes an FP register.
Lfp_result:
  sub w1, w23, w15
  cmp w1, #SlotRegs
  b.lo 1f
  str w16, [x22], #4
  template str d0, [x19]
  mov w17, w23
  bl Lslot_mem
  mov w0, w28
  b Lpush_next
1:
  add w1, w1, #16
  orr w16, w16, w1
  b Lpush_result
Lalu:
  .space 12
  add w0, w0, w0
  sub w0, w0, w0
  mul w0, w0, w0
  sdiv w0, w0, w0
  udiv w0, w0, w0
  sdiv w0, w0, w0
  udiv w0, w0, w0
  and w0, w0, w0
  orr w0, w0, w0
  eor w0, w0, w0
  lsl w0, w0, w0
  asr w0, w0, w0
  lsr w0, w0, w0
  ror w0, w0, w0
  ror w0, w0, w0

Lfloat:
  cmp w26, #0x67
  b.hs 1f
  sub w6, w26, #0x5b
  mov w28, #125
  cmp w6, #6
  b.lo 2f
  sub w6, w6, #6
  mov w28, #124
2:
  add w6, w6, #14
  b 3f
1:
  mov w28, #125
  sub w6, w26, #0x8b
  cmp w6, #14
  b.lo 2f
  sub w6, w6, #14
  mov w28, #124
2:
  cmp w6, #7
  b.lo 4f
3:
  mov w0, w28
  bl Lpop
  mov w17, w23
  mov w2, #1
  bl Lfload
  mov w5, w2
4:
  mov w0, w28
  bl Lpop
  mov w17, w23
  mov w2, #2
  bl Lfload
  mov w4, w2
  cmp w6, #13
  b.eq Lcopysign
  mov w2, #13
  cmp w6, #14
  csel w2, w6, w2, lo
  adr x1, Lfp
  ldr w16, [x1, x2, lsl #2]
  tbnz w28, #0, 6f
  orr w16, w16, #0x400000     // double precision
6:
  orr w16, w16, w4, lsl #5
  cmp w6, #7
  b.lo Lfp_result
  orr w16, w16, w5, lsl #16
  cmp w6, #14
  b.lo Lfp_result
  str w16, [x22], #4
  adr x1, Lfloat_conditions
  sub w6, w6, #14
  b Lcondition
Lcopysign:
  template fmov x0, d0
  orr w16, w16, w5, lsl #5
  str w16, [x22], #4
  template fmov x1, d0
  orr w16, w16, w4, lsl #5
  str w16, [x22], #4
  template bfxil w0, w1, #0, #31
  tbnz w28, #0, Lsave_result
  template bfxil x0, x1, #0, #63
  b Lsave_result
Lfp:
  fabs s0, s0
  fneg s0, s0
  frintp s0, s0
  frintm s0, s0
  frintz s0, s0
  frintn s0, s0
  fsqrt s0, s0
  fadd s0, s0, s0
  fsub s0, s0, s0
  fmul s0, s0, s0
  fdiv s0, s0, s0
  fmin s0, s0, s0
  fmax s0, s0, s0
  fcmp s0, s0
Lfloat_conditions:
  cset w0, eq
  cset w0, ne
  cset w0, mi
  cset w0, gt
  cset w0, ls
  cset w0, ge

Lsaturate:
  add w6, w0, #1
  cmp w0, #4
  cinc w6, w6, hs
  cinc w6, w6, hs
  add w6, w6, #0xa7
  b 1f
Lconvert:
  mov w6, w26
1:
  sub w6, w6, #0xa7
  adr x1, Lin_types
  ldrb w27, [x1, x6]
  mov w0, w27
  bl Lpop
  adr x1, Lout_types
  ldrb w28, [x1, x6]
  adr x1, Lconversions
  ldr w7, [x1, x6, lsl #2]
  cmp w27, #125
  b.hi 1f
  mov w17, w23
  mov w2, #0
  bl Lfload
  mov w5, w2
  b 2f
1:
  load_slot w5, w23, 1
2:
  orr w7, w7, w5, lsl #5
  mov w16, w7
  cmp w28, #125
  b.ls Lfp_result
  cmp w27, #125
  b.hi Lslot_result
  cmp w26, #0xb1
  b.hi Lslot_result
  // Non-saturating conversions trap unless lo < x < hi. Pairs of bounds
  // sit before Lruntime: four of f32, then four of f64.
  and w1, w6, #1
  eor w1, w1, #1
  cmp w6, #7
  cinc w1, w1, hs
  cinc w1, w1, hs
  lsl w1, w1, #16
  lsl w2, w5, #5
  cmp w27, #124
  template ldp s1, s2, [x20, #-32]
  b.ne 1f
  template ldp d1, d2, [x20, #-96]
  orr w2, w2, #0x400000
1:
  add w16, w16, w1
  str w16, [x22], #4
  template fcmp s0, s1
  orr w16, w16, w2
  str w16, [x22], #4
  template fccmp s0, s2, #0, gt
  orr w16, w16, w2
  str w16, [x22], #4
  emit b.mi .+12
  trap
  str w7, [x22], #4
  b Lsave_x0
Lconversions:
  uxtw x0, w0
  fcvtzs w0, s0
  fcvtzu w0, s0
  fcvtzs w0, d0
  fcvtzu w0, d0
  sxtw x0, w0
  uxtw x0, w0
  fcvtzs x0, s0
  fcvtzu x0, s0
  fcvtzs x0, d0
  fcvtzu x0, d0
  scvtf s0, w0
  ucvtf s0, w0
  scvtf s0, x0
  ucvtf s0, x0
  fcvt s0, d0
  scvtf d0, w0
  ucvtf d0, w0
  scvtf d0, x0
  ucvtf d0, x0
  fcvt d0, s0
  fmov w0, s0
  fmov x0, d0
  fmov s0, w0
  fmov d0, x0
  sxtb w0, w0
  sxth w0, w0
  sxtb x0, w0
  sxth x0, w0
  sxtw x0, w0
Lin_types:
  .byte 126,125,125,124,124,127,127,125,125,124,124
  .byte 127,127,126,126,124,127,127,126,126,125
  .byte 125,124,127,126,127,127,126,126,126,0,0
Lout_types:
  .byte 127,127,127,127,127,126,126,126,126,126,126
  .byte 125,125,125,125,125,124,124,124,124,124
  .byte 127,126,125,124,127,127,126,126,126,0,0

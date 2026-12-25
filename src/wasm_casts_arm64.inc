// Type tests without a call. The row of the actual type has the supertype of
// each depth, so a test compares one word.

// Emit a test of the reference in slot w23. The operand stays where it is.
// In: RefForm, RefField, RefObject, bit 0 of w26 = accept null
// Out (generated code): w0 = 1 if the type matches, clobbers x1 and x2
// Clobbers: x0, x1, x5, x9, x10, x16, x17
Lemit_type_test:
  mov x10, x30
  load_slot w5, w23, 1
  template movz w0, #0
  bfi w16, w26, #5, #1
  str w16, [x22], #4
  mov x9, x22
  template cbz x0, .
  orr w16, w16, w5
  str w16, [x22], #4
  ldr w2, [x21, #RefForm]
  cmp w2, #CAST_I31
  b.EQ 3f
  cmp w2, #CAST_FUNC
  b.EQ 1f
  // A small integer and the cell of a JS value have no type.
  tbz w26, #0, 5f
  emit mov w0, #0
5:
  template tbnz w0, #0, .+52
  orr w16, w16, w5
  str w16, [x22], #4
  template ldr x1, [x0]
  orr w16, w16, w5, lsl #5
  str w16, [x22], #4
  emit lsr x2, x1, #OwnerShift
  emit ands x2, x2, #-16
  emit b.EQ .+36
  emit ldr x2, [x2, #VmSupers]
  emit and x1, x1, #TypeIndexMask
  emit add x2, x2, x1, lsl #SuperShift
  b 2f
1:
  template ldr x2, [x0, #FuncSupers]
  orr w16, w16, w5, lsl #5
  str w16, [x22], #4
2:
  ldr w1, [x21, #RefField]
  template ldr w1, [x2]
  orr w16, w16, w1, lsl #8
  str w16, [x22], #4
  ldr w1, [x21, #RefObject]
  template movz w2, #0
  bfi w16, w1, #5, #16
  str w16, [x22], #4
  lsr w1, w1, #16
  template movk w2, #0, lsl #16
  bfi w16, w1, #5, #16
  str w16, [x22], #4
  emit cmp w1, w2
  emit cset w0, EQ
  b 4f
3:
  template and w0, w0, #1
  orr w16, w16, w5, lsl #5
  str w16, [x22], #4
4:
  sub x1, x22, x9
  ldr w0, [x9]
  orr w0, w0, w1, lsl #3
  str w0, [x9]
  ret x10

// ref.test
Lemit_test:
  ldr w26, [x21, #RefOpcode]
  bl Lemit_type_test
  mov w28, #127
  b Lsave_x0

// ref.cast
Lemit_cast:
  ldr w26, [x21, #RefOpcode]
  bl Lemit_type_test
  emit cbnz w0, .+12
  trap
  ldr w0, [x21, #RefResult]
  b Lpush_next

// br_on_null, br_on_cast and their opposites. x0 selects the branch.
Lemit_test_branch:
  ldr w26, [x21, #RefOpcode]
  ldr w0, [x21, #RefForm]
  cmp w0, #CAST_NULL
  b.NE 1f
  load_slot w5, w23, 1
  template cmp x0, #0
  orr w16, w16, w5, lsl #5
  str w16, [x22], #4
  sub w1, w26, #RtBrOnNull
  template cset w0, EQ
  eor w16, w16, w1, lsl #12
  str w16, [x22], #4
  b 2f
1:
  bl Lemit_type_test
  cmp w26, #RtBrOnCastFail
  b.LO 2f
  emit eor w0, w0, #1
2:
  ldr w0, [x21, #RefTaken]
  cbnz w0, 3f
  ldr w0, [x21, #RefResult]
3:
  bl Lpush
  b Lemit_flag_branch

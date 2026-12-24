// The unreachable tail of a block has a polymorphic operand stack.
// w0 = expected type or zero. Return the actual type or zero for an
// unreachable operand. Lpush takes w0. Both update w23 and use w1 and flags.
Lpop:
  ldr w1, [x25, #FrameHeight]
  cmp w23, w1
  b.hi 1f
  ldr w1, [x25, #FrameUnreachable]
  cbz w1, Lbad
  mov w0, #0
  ret
1:
  sub w23, w23, #1
  ldr w1, [x24, x23, lsl #2]
  cmp w1, #V128
  b.ne 3f
  sub w23, w23, #1
3:
  cbz w0, 2f
  cbz w1, 2f
  cmp w1, w0
  b.ne Lmatch_type
2:
  mov w0, w1
  ret
Lpush:
  cmp w0, #V128
  b.ne 1f
  str w0, [x24, x23, lsl #2]
  add w23, w23, #1
1:
  cmp w23, #MaxSlots
  b.hs Llimit
  str w0, [x24, x23, lsl #2]
  add w23, w23, #1
  ret
// x2 points to a vector of types. Pop in reverse and push in declaration order.
Lpop_types:
  ldr w3, [x2, #8]
  cbz w3, 2f
  mov x5, x30
  ldr x4, [x2]
1:
  sub w3, w3, #1
  ldr w0, [x4, x3, lsl #2]
  bl Lpop
  cbnz w3, 1b
  ret x5
2:
  ret
Lpush_types:
  ldr w3, [x2, #8]
  cbz w3, 2f
  mov x5, x30
  ldr x4, [x2]
1:
  ldr w0, [x4], #4
  bl Lpush
  subs w3, w3, #1
  b.ne 1b
  ret x5
2:
  ret
Lmatch_types:
  mov x5, x30
  ldr w3, [x1, #8]
  ldr w4, [x2, #8]
  cmp w3, w4
  b.ne Lbad
  cbz w3, 2f
  ldr x4, [x1]
  ldr x2, [x2]
1:
  sub w3, w3, #1
  ldr w0, [x4, x3, lsl #2]
  ldr w1, [x2, x3, lsl #2]
  bl Lmatch_type
  cbnz w3, 1b
2:
  ret x5
Lpush_next:
  bl Lpush
  b Lop
Ldead:
  ldr w23, [x25, #FrameHeight]
  mov w0, #1
  str w0, [x25, #FrameUnreachable]
  b Lop

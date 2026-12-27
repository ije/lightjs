// Address arithmetic. An element index is often (p + n) >> s with n a
// multiple of 1 << s. As (p >> s) + (n >> s) it has a shorter dependency
// chain, and accesses through p share the shift. Both forms are equal in the
// low 32 - s bits, so they agree on every index that is in bounds. An exit
// extends the sign from there.
Lnum_indices:
  mov x28,1
1:
  num_node x9,w28
  ldrb w10,[x9,ND_OP]
  ldrb w11,[x9,ND_FLAGS]
  sub w0,w10,NOP_ADD
  cmp w0,1
  b.LS Lnum_index_sum
  sub w0,w10,NOP_LOAD
  cmp w0,1
  b.HI 3f
  tbnz w11,1,3f
  ldr w8,[x9,ND_C]
  cbz w8,3f
  bl Lnum_index_wraps
  ldr w8,[x9,ND_B]
  mov w14,NF_SHIFTED
2:
  bl Lnum_split
  mov w14,0
  cbnz w0,2b
3:
  add w28,w28,1
  ldr x0,[x24,NUM_COUNT]
  cmp x28,x0
  b.LS 1b
  b Lnum_combine
Lnum_index_sum:
  // Drop the overflow check of a sum of small numbers.
  tbz w11,0,3b
  ldrb w0,[x9,ND_TYPE]
  cmp w0,NT_INT
  b.NE 3b
  ldr w0,[x9,ND_A]
  bl Lnum_magnitude
  mov x7,x1
  ldr w0,[x9,ND_B]
  bl Lnum_magnitude
  add x7,x7,x1
  lsr x7,x7,31
  cbnz x7,3b
  and w11,w11,~NF_EXACT
  strb w11,[x9,ND_FLAGS]
  b 3b

// Out: x1 = no less than the absolute value of operand w0, which is an
// integer. Clobbers: x0, x2-x6, d0.
Lnum_magnitude:
  mov x6,x30
  num_resolve w0,x2,w5
  mov x1,1<<31
  ldrb w3,[x2,ND_TYPE]
  cmp w3,NT_BOOL
  b.EQ 7f
  cmp w3,NT_INT
  b.NE 9f
  cmp w5,NOP_CONST
  b.EQ 8f
  cmp w5,NOP_LOAD
  b.EQ 6f
  sub w3,w5,NOP_SAR
  cmp w3,NOP_SHR-NOP_SAR
  ccmp w5,NOP_AND,4,HI
  b.NE 9f
  // A shift or mask by a constant.
  ldr w0,[x2,ND_B]
  bl Lnum_literal
  ldrb w5,[x2,ND_OP]
  mov w3,w1
  mov x1,1<<31
  cbz w0,9f
  cmp w5,NOP_AND
  b.EQ 5f
  and w3,w3,31
  cbz w3,9f
  cmp w5,NOP_SHR
  cset w2,EQ
  lsl x1,x1,x2
  lsr x1,x1,x3
  ret x6
5:
  tbnz w3,31,9f
  mov w1,w3
  ret x6
6:
  // Elements of 8 and 16 bits.
  ldr x0,[x2,ND_IMM]
  cmp x0,4
  b.HI 9f
  mov w1,0xffff
  ret x6
7:
  mov x1,1
  ret x6
8:
  bl Lnum_literal
  cmp w1,0
  cneg w1,w1,LT
9:
  ret x6
// An index p + n with a small n can wrap: the result is out of bounds like
// the exact one, because a view ends NUM_WRAP bytes below 2 GB.
// In: x9 = access w28 through a view. Clobbers: x0-x7, d0.
Lnum_index_wraps:
  mov x7,x30
  ldr w1,[x9,ND_B]
  mov w2,w28
  bl Lnum_inside
  cbz w0,9f
  mov x2,x3
  ldrb w0,[x2,ND_OP]
  sub w0,w0,NOP_ADD
  cmp w0,1
  b.HI 9f
  ldrb w0,[x2,ND_TYPE]
  cmp w0,NT_INT
  b.NE 9f
  ldr w0,[x2,ND_B]
  bl Lnum_literal
  cbz w0,9f
  cmp w1,0
  cneg w1,w1,LT
  cmp w1,NUM_WRAP
  b.HI 9f
  ldrb w0,[x2,ND_FLAGS]
  and w0,w0,~NF_EXACT
  strb w0,[x2,ND_FLAGS]
9:
  ret x7

// Split the index into a shift and a sum.
// In: w8 = index, w14 = flag for its new form.
// Out: w0 = 1 if there was a sum, w8 = the shift that is left.
// Clobbers: x1-x7, x9-x13 and x15.
Lnum_split:
  mov x15,x30
  num_resolve w8,x9,w0
  cmp w0,NOP_SAR
  b.NE 9f
  ldrb w0,[x9,ND_FLAGS]
  tbnz w0,6,9f
  ldr w0,[x9,ND_USES]
  cmp w0,1
  b.NE 9f
  ldr w0,[x9,ND_B]
  bl Lnum_literal
  and w13,w1,31
  cbz w0,9f
  cbz w13,9f
  // Bounds are below 2 GB. With a small element that is not enough.
  num_node x3,w28
  ldr x3,[x3,ND_IMM]
  num_scale 2,x3
  cmp w13,w2
  b.HI 9f
  // x10 = the sum.
  ldr w1,[x9,ND_A]
  mov w2,w8
  bl Lnum_inside
  cbz w0,9f
  mov x10,x3
  mov w12,w1
  ldrb w0,[x10,ND_OP]
  ldrb w1,[x10,ND_TYPE]
  ldrb w2,[x10,ND_FLAGS]
  tbnz w2,0,9f
  cmp w1,NT_INT
  ccmp w0,NOP_ADD,0,EQ
  b.EQ 1f
  cmp w1,NT_INT
  ccmp w0,NOP_SUB,0,EQ
  b.NE 9f
  ldr w0,[x10,ND_B]
  bl Lnum_multiple
  cbnz w0,3f
  b 9f
1:
  ldr w0,[x10,ND_B]
  bl Lnum_multiple
  cbnz w0,3f
  ldr w0,[x10,ND_B]
  bl Lnum_scaled
  cbnz w0,4f
  // Try the operands the other way round.
  ldp w1,w2,[x10,ND_A]
  stp w2,w1,[x10,ND_A]
  ldr w0,[x10,ND_B]
  bl Lnum_multiple
  cbnz w0,3f
  ldr w0,[x10,ND_B]
  bl Lnum_scaled
  cbnz w0,4f
9:
  mov w0,0
  ret x15
3:
  // The constant x3 with number w1 loses its low bits.
  asr w1,w1,w13
  scvtf d0,w1
  str d0,[x3,ND_IMM]
  ldrb w5,[x10,ND_OP]
  ldr w6,[x10,ND_B]
  b 5f
4:
  // The element number loses a shift. It is live a bit longer now.
  mov w5,NOP_ADD
  subs w4,w4,w13
  b.EQ 41f
  jit_ins add w0,w0,w0
  orr w0,w0,w4,lsl 10
  str x0,[x9,ND_IMM]
  mov w5,NOP_ADDSH
41:
  ldr w6,[x11,ND_A]
  stp w5,w6,[sp,-16]!
  mov w1,w6
  mov w2,w8
  bl Lnum_take
  ldp w5,w6,[sp],16
5:
  mov w0,NOP_SAR
  strb w0,[x10,ND_OP]
  ldr w0,[x9,ND_B]
  str w0,[x10,ND_B]
  num_node x3,w0
  ldr w1,[x3,ND_USES]
  add w1,w1,1
  str w1,[x3,ND_USES]
  strb w5,[x9,ND_OP]
  stp w12,w6,[x9,ND_A]
  // Only the low bits count, so the new sum can wrap.
  ldrb w0,[x9,ND_FLAGS]
  and w0,w0,~NF_EXACT
  orr w0,w0,w14
  strb w0,[x9,ND_FLAGS]
  cbz w14,6f
  str w13,[x9,ND_GROWTH]
6:
  mov w8,w12
  mov w0,1
  ret x15

// In: w1 = operand of node w2. Out: w0 = 1 if only that node uses it and no
// exit can see it, w1 = the value, x3 = its node. Clobbers: x4-x6.
Lnum_inside:
  num_resolve w1,x3,w4
  mov w0,0
  ldr w4,[x3,ND_USES]
  cmp w4,1
  b.NE 9f
  ldr w4,[x3,ND_END]
  cmp w4,w2
  b.HI 9f
  mov w5,w1
1:
  add w5,w5,1
  cmp w5,w2
  b.EQ 2f
  b.HI 9f
  num_node x6,w5
  ldrb w4,[x6,ND_OP]
  cmp w4,NOP_CONST
  b.EQ 1b
9:
  ret
2:
  mov w0,1
  ret
// In: w0 = operand of the sum w12, w13 = shift. Out: w0 = 1 if it is a
// constant for the sum only and a multiple of 1 << w13, w1 = its number,
// x3 = its node. Clobbers: x2, x4-x7.
Lnum_multiple:
  mov x7,x30
  mov w1,w0
  mov w2,w12
  bl Lnum_inside
  cbz w0,1f
  mov w0,w1
  bl Lnum_literal
  cbz w0,1f
  mov w2,-1
  lsl w2,w2,w13
  bics wzr,w1,w2
  cset w0,EQ
1:
  ret x7
// In: w0 = operand of the sum w12, w13 = shift. Out: w0 = 1 if it is a left
// shift by w13 to w13 + 4 for the sum only, w4 = its amount, x11 = its node.
// Clobbers: x1-x3, x5-x7.
Lnum_scaled:
  mov x7,x30
  mov w1,w0
  mov w2,w12
  bl Lnum_inside
  cbz w0,1f
  mov x11,x3
  ldrb w0,[x11,ND_OP]
  cmp w0,NOP_SHL
  b.NE 2f
  ldp w1,w0,[x11,ND_A]
  num_type w1,w1
  sub w1,w1,1
  cmp w1,NT_BOOL-1
  b.HI 2f
  bl Lnum_literal
  and w4,w1,31
  sub w1,w4,w13
  cmp w1,4
  ccmp w0,1,0,LS
  cset w0,EQ
  ret x7
2:
  mov w0,0
1:
  ret x7
// Drop node x11. Node w2 of the same block takes over its use of w1.
// Clobbers: x0-x7. Out: x3 = node of w1.
Lnum_take:
  stp x30,x8,[sp,-16]!
  mov w0,NOP_CONST
  strb w0,[x11,ND_OP]
  num_resolve w1,x3,w4
  mov x8,x3
  ldr w0,[x3,ND_END]
  cmp w0,w2
  csel w0,w0,w2,HI
  str w0,[x3,ND_END]
  ldr w1,[x11,ND_RANGES]
  add x0,x24,x1
  str w2,[x0,LIFE_END]
  ldr w0,[x3,ND_RANGES]
  bl Lnum_ranges_join
  str w0,[x8,ND_RANGES]
  mov x3,x8
  ldr w5,[x11,ND_WEIGHT]
  ldr w4,[x3,ND_WEIGHT]
  adds w4,w4,w5
  csinv w4,w4,wzr,CC
  str w4,[x3,ND_WEIGHT]
  ldp x30,x8,[sp],16
  ret

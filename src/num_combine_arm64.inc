// Merge a constant shift with the instruction after it.
Lnum_combine:
  mov x28,1
1:
  num_node x9,w28
  ldrb w10,[x9,ND_OP]
  ldrb w0,[x9,ND_FLAGS]
  tbnz w0,6,Lnum_combine_next
  ldp w1,w2,[x9,ND_A]
  cmp w10,NOP_ADD
  ccmp w10,NOP_SUB,4,NE
  b.EQ Lnum_combine_add
  cmp w10,NOP_AND
  b.EQ 2f
  sub w0,w10,NOP_SAR
  cmp w0,1
  b.HI Lnum_combine_next
2:
  mov w0,w2
  bl Lnum_literal
  cbz w0,Lnum_combine_next
  mov w8,w1
  ldr w1,[x9,ND_A]
  bl Lnum_inner
  cbz w0,Lnum_combine_next
  cmp w10,NOP_AND
  b.EQ 3f
  cmp w12,NOP_SHL
  b.NE Lnum_combine_next
  // (x << a) >> b
  and w8,w8,31
  sub w4,w8,w13
  and w4,w4,31
  mov w5,31
  sub w5,w5,w13
  jit_ins sbfm w0,w0,0,0
  cmp w10,NOP_SAR
  b.NE 5f
  cmp w8,w13
  b.NE 4f
  // A signed element already has its sign.
  ldr w1,[x11,ND_A]
  num_resolve w1,x3,w6
  cmp w6,NOP_LOAD
  b.NE 4f
  ldr x6,[x3,ND_IMM]
  cmp x6,0
  ccmp w13,24,0,EQ
  b.EQ 25f
  cmp x6,3
  ccmp w13,16,0,EQ
  b.NE 4f
25:
  mov w0,NOP_COPY
  strb w0,[x9,ND_OP]
  b 6f
3:
  // (x >> a) & (2^n - 1)
  cmp w12,NOP_SHL
  b.EQ Lnum_combine_next
  add w0,w8,1
  tst w0,w8
  b.NE Lnum_combine_next
  cbz w0,Lnum_combine_next
  cbz w8,Lnum_combine_next
  clz w0,w8
  mov w4,w13
  mov w5,31
  sub w5,w5,w0
  add w5,w5,w13
  cmp w5,31
  b.HI Lnum_combine_next
  b 5f
4:
  jit_ins sbfm w0,w0,0,0
  b 51f
5:
  jit_ins ubfm w0,w0,0,0
51:
  orr w0,w0,w4,lsl 16
  orr w0,w0,w5,lsl 10
  str x0,[x9,ND_IMM]
  mov w0,NOP_FIELD
  strb w0,[x9,ND_OP]
6:
  // The outer node takes over the use of x.
  ldr w1,[x11,ND_A]
  str w1,[x9,ND_A]
  str wzr,[x9,ND_B]
7:
  mov w2,w28
  bl Lnum_take
Lnum_combine_next:
  add w28,w28,1
  ldr x0,[x24,NUM_COUNT]
  cmp x28,x0
  b.LS 1b
  b Lnum_combined
Lnum_combine_add:
  // y + (x << a) or y - (x << a), if the sum can wrap.
  ldrb w0,[x9,ND_TYPE]
  ldrb w3,[x9,ND_FLAGS]
  and w3,w3,NF_EXACT
  cmp w3,0
  ccmp w0,NT_INT,0,EQ
  b.NE Lnum_combine_next
  mov w8,w1
  mov w1,w2
  bl Lnum_inner
  cbnz w0,1f
  cmp w10,NOP_ADD
  b.NE Lnum_combine_next
  ldp w1,w8,[x9,ND_A]
  bl Lnum_inner
  cbz w0,Lnum_combine_next
1:
  cmp w12,NOP_SHL
  ccmp w13,4,2,EQ
  b.HI Lnum_combine_next
  mov w0,w8
  bl Lnum_literal
  cbnz w0,Lnum_combine_next
  jit_ins add w0,w0,w0
  cmp w10,NOP_SUB
  mov w1,0x40000000
  csel w1,w1,wzr,EQ
  orr w0,w0,w1
  orr w0,w0,w13,lsl 10
  str x0,[x9,ND_IMM]
  mov w0,NOP_ADDSH
  strb w0,[x9,ND_OP]
  ldr w1,[x11,ND_A]
  stp w8,w1,[x9,ND_A]
  b 7b

// In: w1 = operand of node w28. Out: w0 = 1 if it is a constant shift of an
// integer that Lnum_inside allows to change, x11 = its node, w12 = operation,
// w13 = amount. Clobbers: x1-x7. Keeps x8-x10.
Lnum_inner:
  mov x7,x30
  mov w2,w28
  bl Lnum_inside
  cbz w0,9f
  mov x11,x3
  ldrb w12,[x11,ND_OP]
  sub w3,w12,NOP_SHL
  cmp w3,NOP_SHR-NOP_SHL
  b.HI 8f
  ldp w1,w0,[x11,ND_A]
  num_type w4,w1
  sub w4,w4,1
  cmp w4,NT_BOOL-1
  b.HI 8f
  bl Lnum_literal
  and w13,w1,31
  ret x7
8:
  mov w0,0
9:
  ret x7
Lnum_combined:

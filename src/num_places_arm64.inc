// Give each value a register or a stack slot. Values that meet in a join
// share one place if their lifetimes allow it. Then the values that cost
// most per instruction choose first.
#define NUM_BUCKETS 512
#define NUM_SHORT   32     // keeps short lifetimes from winning always

// w1 = value that has to live up to node w2 of the current block.
// Returns its node in x3. Clobbers x4, x5, x16 and x17.
Lnum_touch:
  num_node x3,w1
  ldr w4,[x3,ND_END]
  cmp w4,w2
  csel w4,w4,w2,HI
  str w4,[x3,ND_END]
  ldr w4,[x3,ND_RANGES]
  add x4,x24,x4
  ldr w5,[x4,LIFE_END]
  cmp w5,w2
  b.HS 9f
  ldr x16,[x24,NUM_BLOCK]
  num_block x17,w16
  ldr w16,[x17,BK_FIRST]
  sub w16,w16,1
  cmp w5,w16
  b.LO Lnum_range
  str w2,[x4,LIFE_END]
9:
  ret
// Add range w16 to w2 to node x3. Clobbers x4, x5 and x17.
Lnum_range:
  ldp x4,x5,[CTX,JIT_ARENA_PTR]
  add x17,x4,LIFE_SIZE
  cmp x17,x5
  b.HI Lnum_fail
  str x17,[CTX,JIT_ARENA_PTR]
  ldr w5,[x3,ND_RANGES]
  stp w5,w16,[x4]
  str w2,[x4,LIFE_END]
  sub x4,x4,x24
  str w4,[x3,ND_RANGES]
  ret

// Join two lifetimes.
// In: w0, w1 = lists. Out: w0 = one list. Clobbers: x1-x7.
Lnum_ranges_join:
  sub sp,sp,16
  mov x2,sp
  mov w7,-1
1:
  cbz w0,2f
  add x3,x24,x0
  cbz w1,3f
  add x4,x24,x1
  ldr w5,[x3,LIFE_END]
  ldr w6,[x4,LIFE_END]
  cmp w5,w6
  b.HS 3f
2:
  cbz w1,5f
  mov w6,w0
  mov w0,w1
  mov w1,w6
  add x3,x24,x0
3:
  // x3 ends last. w7 = start of the range before.
  ldp w0,w5,[x3]
  ldr w6,[x3,LIFE_END]
  cmp w6,w7
  b.HS 4f
  sub x4,x3,x24
  str w4,[x2]
  cbz w1,6f
  mov x2,x3
  mov w7,w5
  b 1b
4:
  ldr w4,[x2,LIFE_END]
  cmp w4,w6
  csel w6,w4,w6,HI
  cmp w5,w7
  csel w5,w5,w7,LO
  stp w5,w6,[x2,LIFE_START]
  mov w7,w5
  b 1b
5:
  str wzr,[x2]
6:
  // The rest of the only list left is apart already.
  ldr w0,[sp],16
  ret
// In: w0, w1 = lists. Out: w0 = 1 if they have a common point.
// Clobbers: x1-x7.
Lnum_ranges_meet:
  cbz w0,2f
  cbz w1,3f
  add x2,x24,x0
  add x3,x24,x1
  ldp w4,w5,[x2,LIFE_START]
  ldp w6,w7,[x3,LIFE_START]
  cmp w4,w7
  ccmp w6,w5,2,LO
  b.LO 1f
  cmp w4,w6
  ldr w2,[x2]
  ldr w3,[x3]
  csel w0,w2,w0,HS
  csel w1,w1,w3,HS
  b Lnum_ranges_meet
1:
  mov w0,1
  ret
3:
  mov w0,0
2:
  ret

// In: w0 = value. Out: w0 = first value of its class, x3 = its node.
// Clobbers: x1, x2.
Lnum_class_of:
  num_node x3,w0
  ldr w1,[x3,ND_CLASS]
  cmp w1,w0
  b.EQ 1f
  num_node x2,w1
  ldr w0,[x2,ND_CLASS]
  str w0,[x3,ND_CLASS]
  b Lnum_class_of
1:
  ret

Lnum_places:
  mov x28,1
1:
  num_node x9,w28
  str w28,[x9,ND_CLASS]
  ldrb w10,[x9,ND_OP]
  ldrb w11,[x9,ND_FLAGS]
  ldrb w12,[x9,ND_TYPE]
  cbz w12,4f
  cmp w10,NOP_CONST
  ccmp w10,NOP_COPY,4,NE
  b.EQ 4f
  tbnz w11,2,4f
  ldr w0,[x9,ND_USES]
  cbz w0,4f
  cmp w10,NOP_CMP
  b.NE 2f
  // A comparison for the next branch needs no register.
  add w1,w28,1
  num_node x3,w1
  ldrb w2,[x3,ND_OP]
  cmp w2,NOP_BRANCH
  ccmp w0,1,0,EQ
  ldr w0,[x3,ND_A]
  ccmp w0,w28,0,EQ
  ldr w0,[x9,ND_END]
  ccmp w0,w1,0,EQ
  b.NE 2f
  orr w11,w11,NF_FUSED
  strb w11,[x9,ND_FLAGS]
  b 4f
2:
  mov w0,ND_SPILLED
  strb w0,[x9,ND_REG]
  tbz w11,6,3f
  ldr w1,[x9,ND_A]
  num_resolve w1,x3,w0
  str w1,[x9,ND_CLASS]
  b 4f
3:
  // A result occupies its place even if nothing reads it.
  ldr w0,[x9,ND_RANGES]
  add x0,x24,x0
  ldp w1,w2,[x0,LIFE_START]
  cmp w1,w2
  cinc w2,w2,EQ
  str w2,[x0,LIFE_END]
4:
  add w28,w28,1
  ldr x0,[x24,NUM_COUNT]
  cmp x28,x0
  b.LS 1b

// Join classes along the edges, starting with the deepest loops.
Lnum_coalesce:
  sub sp,sp,48
  mov w28,24
1:
  mov w27,1
2:
  num_block x9,w27
  ldr x10,[x9,BK_EDGES]
  ldr w11,[x9,BK_PHIS]
  cbz w11,6f
3:
  cbz x10,6f
  ldr w0,[x10,EDGE_NODE]
  num_node x3,w0
  ldr w0,[x3,ND_BLOCK]
  num_block x3,w0
  ldr w0,[x3,BK_DEPTH]
  cmp w0,w28
  b.NE 5f
  ldp w12,w11,[x9,BK_FIRST]
4:
  mov w0,w12
  bl Lnum_join_input
  add w12,w12,1
  subs w11,w11,1
  b.NE 4b
5:
  ldr x10,[x10]
  b 3b
6:
  add w27,w27,1
  ldr x0,[x24,NUM_NBLOCKS]
  cmp x27,x0
  b.LS 2b
  subs w28,w28,3
  b.PL 1b
  add sp,sp,48
  b Lnum_color
// Let join w0 share the place of its input on edge x10 if both are integers
// or have the same type and never live at once. Clobbers x0-x8, x13-x15.
Lnum_join_input:
  mov x15,x30
  num_node x3,w0
  ldrb w1,[x3,ND_REG]
  cmp w1,ND_SPILLED
  b.NE 9f
  ldr x4,[x3,ND_IMM]
  bl Lnum_class_of
  mov w13,w0
  mov x8,x3
  ldr x5,[x10,EDGE_MAP]
  ldr w0,[x5,x4,lsl 2]
  num_resolve w0,x3,w1
  ldrb w1,[x3,ND_REG]
  cmp w1,ND_SPILLED
  b.NE 9f
  bl Lnum_class_of
  mov w14,w0
  ldrb w1,[x3,ND_TYPE]
  ldrb w2,[x8,ND_TYPE]
  cmp w13,w14
  b.EQ 9f
  cmp w1,NT_WIDE
  ccmp w2,NT_WIDE,2,LS
  ccmp w1,w2,4,HI
  b.NE 9f
  mov x4,x3
  ldr w0,[x8,ND_RANGES]
  ldr w1,[x3,ND_RANGES]
  str x4,[sp]
  bl Lnum_ranges_meet
  cbnz w0,9f
  // The class is named after its first value.
  ldr x3,[sp]
  cmp w13,w14
  csel w0,w13,w14,LO
  csel x4,x3,x8,LO
  csel x8,x8,x3,LO
  str w0,[x4,ND_CLASS]
  ldr w0,[x8,ND_WEIGHT]
  ldr w1,[x4,ND_WEIGHT]
  adds w0,w0,w1
  csinv w0,w0,wzr,CC
  str w0,[x8,ND_WEIGHT]
  ldr w0,[x8,ND_RANGES]
  ldr w1,[x4,ND_RANGES]
  bl Lnum_ranges_join
  str w0,[x8,ND_RANGES]
9:
  ret x15

// Sort the classes by cost per point and let them choose a register, then
// a stack slot. NUM_USED has the occupied registers for each point.
Lnum_color:
  mov x0,NUM_BUCKETS*4
  bl Ljit_alloc
  mov x27,x0
  ldr x0,[x24,NUM_COUNT]
  lsl x0,x0,3
  add x0,x0,8
  bl Ljit_alloc
  str x0,[x24,NUM_USED]
  mov x23,x0
  ldr x28,[x24,NUM_COUNT]
1:
  num_node x9,w28
  ldrb w0,[x9,ND_REG]
  ldr w1,[x9,ND_CLASS]
  cmp w0,ND_SPILLED
  ccmp w1,w28,0,EQ
  b.NE 4f
  mov w2,NUM_SHORT
  ldr w3,[x9,ND_RANGES]
2:
  add x3,x24,x3
  ldp w4,w5,[x3,LIFE_START]
  add w2,w2,w5
  sub w2,w2,w4
  ldr w3,[x3]
  cbnz w3,2b
  ldr w0,[x9,ND_WEIGHT]
  lsl x0,x0,20
  udiv x0,x0,x2
  // A logarithm with three bits of fraction.
  orr x0,x0,8
  clz x1,x0
  mov w2,60
  sub w2,w2,w1
  lsr x0,x0,x2
  add x0,x0,x2,lsl 3
  ldr w1,[x27,x0,lsl 2]
  str w1,[x9,ND_LINK]
  str w28,[x27,x0,lsl 2]
4:
  subs x28,x28,1
  b.NE 1b
  // w15 = classes without a register.
  mov w15,0
  ldr x14,[x24,NUM_POOL]
  mov x28,NUM_BUCKETS
5:
  sub x28,x28,1
  ldr w12,[x27,x28,lsl 2]
6:
  cbz w12,8f
  num_node x9,w12
  ldrb w0,[x9,ND_TYPE]
  mov x1,0xffffffff
  cmp w0,NT_DOUBLE
  csinv x1,x1,x1,NE
  and x13,x14,x1
  bl Lnum_choose
  ldr w1,[x9,ND_LINK]
  cbz x13,61f
  strb w0,[x9,ND_REG]
  sub w0,w0,24
  cmp w0,4
  b.HI 7f
  str x24,[x24,NUM_HIGH]
  b 7f
61:
  str w15,[x9,ND_LINK]
  mov w15,w12
7:
  mov w12,w1
  b 6b
8:
  cbnz x28,5b
  // Slots, 64 at a time.
  cbz w15,Lnum_placed
  ldr x0,[x24,NUM_COUNT]
  lsl x0,x0,3
  add x0,x0,8
  bl Ljit_alloc
  mov x23,x0
1:
  mov w12,w15
  mov w15,0
2:
  num_node x9,w12
  mov x13,-1
  bl Lnum_choose
  ldr w12,[x9,ND_LINK]
  cbz x13,3f
  add x0,x0,x28
  str w0,[x9,ND_WEIGHT]
  ldr x1,[x24,NUM_NHOLES]
  add x0,x0,1
  cmp x0,x1
  csel x0,x0,x1,HI
  str x0,[x24,NUM_NHOLES]
  b 4f
3:
  str w15,[x9,ND_LINK]
  sub x0,x9,x26
  lsr x15,x0,ND_SHIFT
4:
  cbnz w12,2b
  cbz w15,Lnum_placed
  add x28,x28,64
  cmp x28,NUM_MAX_SPILLS
  b.HS Lnum_reject
  mov x0,x23
  ldr x1,[x24,NUM_COUNT]
5:
  str xzr,[x0],8
  subs x1,x1,1
  b.PL 5b
  b 1b

// Take the first place in mask x13 that is free over a whole lifetime.
// In: x9 = class, x23 = places in use for each point.
// Out: x0 = its number, x13 = 0 if there is none. Clobbers: x1-x5.
Lnum_choose:
  ldr w1,[x9,ND_RANGES]
1:
  add x1,x24,x1
  ldp w2,w3,[x1,LIFE_START]
  add x2,x23,x2,lsl 3
  add x3,x23,x3,lsl 3
2:
  ldr x4,[x2],8
  bic x13,x13,x4
  cmp x2,x3
  b.LO 2b
  cbz x13,9f
  ldr w1,[x1]
  cbnz w1,1b
  rbit x0,x13
  clz x0,x0
  mov x5,1
  lsl x5,x5,x0
  ldr w1,[x9,ND_RANGES]
3:
  add x1,x24,x1
  ldp w2,w3,[x1,LIFE_START]
  add x2,x23,x2,lsl 3
  add x3,x23,x3,lsl 3
4:
  ldr x4,[x2]
  orr x4,x4,x5
  str x4,[x2],8
  cmp x2,x3
  b.LO 4b
  ldr w1,[x1]
  cbnz w1,3b
9:
  ret

// Copy the place of each class to its values. The last value goes first,
// because a class is named after its first one.
Lnum_placed:
  ldr x28,[x24,NUM_COUNT]
1:
  num_node x9,w28
  ldrb w0,[x9,ND_REG]
  cmp w0,ND_NONE
  b.EQ 2f
  mov w0,w28
  bl Lnum_class_of
  ldrb w0,[x3,ND_REG]
  strb w0,[x9,ND_REG]
  ldr w0,[x3,ND_WEIGHT]
  str w0,[x9,ND_SPILL]
2:
  subs x28,x28,1
  b.NE 1b
  b Lnum_emit

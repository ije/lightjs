// Compute each number once and check each index once. A value can stand for
// a later one if its block dominates the other. BK_IDOM is the last node
// that runs before a block on every path.
#define NUM_HASHES 1024
#define NUM_TRIES  12

// In: w28 = first node of block w12, x11. Out: BK_IDOM and the entry in
// NUM_TREE. Clobbers: x0-x5.
// Edges from below do not count: their blocks are dominated by this one.
Lnum_dominator:
  ldr x5,[x11,BK_EDGES]
  mov w0,0
1:
  cbz x5,9f
  ldr w1,[x5,EDGE_NODE]
  ldr x5,[x5]
  cmp w1,w28
  b.HS 1b
  cbnz w0,2f
  mov w0,w1
  b 1b
2:
  // Climb from the later node until both are in one block.
  cmp w0,w1
  csel w2,w0,w1,HI
  csel w1,w0,w1,LO
  num_node x3,w2
  ldr w4,[x3,ND_BLOCK]
  num_node x3,w1
  ldr w3,[x3,ND_BLOCK]
  mov w0,w1
  cmp w3,w4
  b.EQ 1b
  num_block x3,w4
  ldr w0,[x3,BK_IDOM]
  b 2b
9:
  str w0,[x11,BK_IDOM]
  // The other ancestor is the parent, or two skips above it if both are of
  // the same length. Each search then takes a logarithmic number of steps.
  ldr x5,[x24,NUM_TREE]
  lsl x4,x12,32
  cbz w0,3f
  num_node x3,w0
  ldr w1,[x3,ND_BLOCK]
  ldr x2,[x5,x1,lsl 3]
  lsr x3,x2,32
  ldr x3,[x5,x3,lsl 3]
  lsr x4,x3,32
  ldr x0,[x5,x4,lsl 3]
  sub w0,w3,w0
  sub w3,w2,w3
  cmp w0,w3
  csel x4,x4,x1,EQ
  add w2,w2,1
  orr x4,x2,x4,lsl 32
3:
  str x4,[x5,x12,lsl 3]
  ret
// In: w1, w2 = nodes. Out: w0 = 1 if w1 always runs before w2.
// Clobbers: x2-x6.
Lnum_dominates:
  num_node x3,w1
  ldr w3,[x3,ND_BLOCK]
  num_node x4,w2
  ldr w4,[x4,ND_BLOCK]
  cmp w3,w4
  b.EQ 3f
  // Find the ancestor just below the depth of the first block.
  ldr x5,[x24,NUM_TREE]
  ldr x6,[x5,x3,lsl 3]
1:
  ldr x0,[x5,x4,lsl 3]
  cmp w0,w6
  b.LS 4f
  num_block x2,w4
  ldr w2,[x2,BK_IDOM]
  sub w4,w0,1
  cmp w4,w6
  b.EQ 2f
  lsr x4,x0,32
  ldr x0,[x5,x4,lsl 3]
  cmp w0,w6
  b.HI 1b
  num_node x4,w2
  ldr w4,[x4,ND_BLOCK]
  b 1b
2:
  num_node x4,w2
  ldr w4,[x4,ND_BLOCK]
  cmp w3,w4
  b.NE 4f
3:
  cmp w1,w2
  cset w0,LS
  ret
4:
  mov w0,0
  ret

Lnum_reuse:
  ldr x0,[x24,NUM_NBLOCKS]
  add x0,x0,1
  lsl x0,x0,3
  bl Ljit_alloc
  str x0,[x24,NUM_TREE]
  mov x0,NUM_HASHES*4
  bl Ljit_alloc
  mov x27,x0
  // The next candidate for each node.
  ldr x0,[x24,NUM_COUNT]
  lsl x0,x0,2
  add x0,x0,4
  bl Ljit_alloc
  mov x23,x0
  mov x28,1
1:
  num_node x9,w28
  ldr w12,[x9,ND_BLOCK]
  num_block x11,w12
  ldr w0,[x11,BK_FIRST]
  cmp w0,w28
  b.NE 2f
  bl Lnum_dominator
2:
  ldrb w10,[x9,ND_OP]
  ldrb w11,[x9,ND_FLAGS]
  ldrb w12,[x9,ND_TYPE]
  sub w0,w10,NOP_ADD
  sub w1,w10,NOP_FIELD
  cmp w0,NOP_NEG-NOP_ADD
  ccmp w1,NOP_ADDSH-NOP_FIELD,0,HI
  b.HI 8f
  sub w0,w12,1
  cmp w0,NT_DOUBLE-1
  b.HI 8f
  tbnz w11,6,8f
  bl Lnum_hash
  mov w13,NUM_TRIES
  add x14,x27,x0,lsl 2
  ldr w15,[x14]
3:
  cbz w15,7f
  subs w13,w13,1
  b.EQ 7f
  num_node x8,w15
  bl Lnum_equal
  cbz w0,4f
  mov w1,w15
  mov w2,w28
  bl Lnum_dominates
  cbnz w0,5f
4:
  ldr w15,[x23,w15,uxtw 2]
  b 3b
5:
  mov w0,NOP_COPY
  strb w0,[x9,ND_OP]
  stp w15,wzr,[x9,ND_A]
  ldr w0,[x8,ND_USES]
  ldr w1,[x9,ND_USES]
  add w0,w0,w1
  str w0,[x8,ND_USES]
  bl Lnum_reach
  b 8f
7:
  ldr w0,[x14]
  str w0,[x23,x28,lsl 2]
  str w28,[x14]
8:
  add w28,w28,1
  ldr x0,[x24,NUM_COUNT]
  cmp x28,x0
  b.LS 1b
  b Lnum_reused
// Out: x0 = hash of node x9 with operation w10. Clobbers: x1-x5.
Lnum_hash:
  ldr w0,[x9,ND_A]
  mov w5,w10
  mov w2,2
1:
  num_resolve w0,x3,w4
  ldr x1,[x3,ND_IMM]
  cmp w4,NOP_CONST
  csel x0,x1,x0,EQ
  eor x0,x0,x0,lsr 32
  eor x0,x0,x0,lsr 47
  mov w1,31
  madd w5,w5,w1,w0
  ldr w0,[x9,ND_B]
  subs w2,w2,1
  b.NE 1b
  eor w0,w5,w5,lsr 10
  eor w0,w0,w0,lsr 20
  and x0,x0,NUM_HASHES-1
  ret
// Out: w0 = 1 if node x8 can stand for node x9 with operation w10, flags
// w11 and type w12. Clobbers: x1-x6.
Lnum_equal:
  ldrb w0,[x8,ND_OP]
  ldrb w1,[x8,ND_TYPE]
  ldrb w2,[x8,ND_FLAGS]
  cmp w0,w10
  ccmp w1,w12,0,EQ
  b.NE 8f
  // A checked result also serves where the low bits are enough.
  bic w0,w11,w2
  tbnz w0,0,8f
  eor w0,w11,w2
  tbnz w0,7,8f
  tbnz w0,4,8f
  tbz w11,7,1f
  ldr w0,[x8,ND_GROWTH]
  ldr w1,[x9,ND_GROWTH]
  cmp w0,w1
  b.NE 8f
1:
  sub w0,w10,NOP_FIELD
  cmp w0,NOP_ADDSH-NOP_FIELD
  b.HI 2f
  ldr x0,[x8,ND_IMM]
  ldr x1,[x9,ND_IMM]
  cmp x0,x1
  b.NE 8f
2:
  mov x6,2
  add x5,x8,ND_A
3:
  ldr w0,[x5]
  sub x1,x5,x8
  ldr w1,[x9,x1]
  num_resolve w0,x3,w2
  ldr x4,[x3,ND_IMM]
  num_resolve w1,x3,w16
  cmp w0,w1
  b.EQ 4f
  ldr x3,[x3,ND_IMM]
  cmp w2,NOP_CONST
  ccmp w16,NOP_CONST,0,EQ
  ccmp x3,x4,0,EQ
  b.NE 8f
4:
  add x5,x5,4
  subs x6,x6,1
  b.NE 3b
  mov w0,1
  ret
8:
  mov w0,0
  ret
// Keep value w15 alive on all paths to node w28. Clobbers: x0-x7, x12-x14,
// x16 and x17.
Lnum_reach:
  stp x30,xzr,[sp,-16]!
  stp xzr,xzr,[sp,-16]!
  num_node x12,w15
  ldr w0,[x12,ND_RANGES]
  ldr w1,[x9,ND_RANGES]
  bl Lnum_ranges_join
  str w0,[x12,ND_RANGES]
  ldr w13,[x12,ND_BLOCK]
  ldr w0,[x9,ND_BLOCK]
  mov w2,w28
1:
  // Block w0 up to node w2.
  cmp w0,w13
  mov w16,w15
  b.EQ 5f
  num_block x14,w0
  ldr w16,[x14,BK_FIRST]
  sub w16,w16,1
  ldr w3,[x12,ND_RANGES]
2:
  cbz w3,3f
  add x3,x24,x3
  ldp w4,w5,[x3,LIFE_START]
  ldr w3,[x3]
  cmp w16,w4
  b.LO 2b
  cmp w16,w5
  b.LO 5f
3:
  // It was not live on entry: go on in the blocks before.
  ldr x3,[x14,BK_EDGES]
4:
  cbz x3,5f
  ldr w4,[x3,EDGE_NODE]
  num_node x5,w4
  ldr w5,[x5,ND_BLOCK]
  stp w5,w4,[sp,-16]!
  ldr x3,[x3]
  b 4b
5:
  mov x3,x9
  str wzr,[x9,ND_RANGES]
  bl Lnum_range
  ldr w0,[x12,ND_RANGES]
  ldr w1,[x9,ND_RANGES]
  bl Lnum_ranges_join
  str w0,[x12,ND_RANGES]
  ldp w0,w2,[sp],16
  cbz w2,6f
  b 1b
6:
  str wzr,[x9,ND_RANGES]
  ldr x30,[sp],16
  ret

// Drop the bounds checks that a check above has made. Two checks of p + a
// and p + b also cover the numbers between them. Calls load the views
// again: x19 is the current version of their registers and x23 the last
// one. A fact is {next, node, lowest, highest, key, version}.
#define NFACT_NEXT    0     // offset from x24
#define NFACT_NODE    4
#define NFACT_LOW     8
#define NFACT_HIGH    16
#define NFACT_KEY     24
#define NFACT_VERSION 32
#define NFACT_SIZE    40
Lnum_checks:
  mov x0,NUM_HASHES*4
  bl Ljit_alloc
  mov x27,x0
  str STA,[sp,-16]!
  mov x19,0
  mov x23,0
  mov x28,1
1:
  num_node x9,w28
  ldr w12,[x9,ND_BLOCK]
  num_block x11,w12
  ldr w0,[x11,BK_FIRST]
  cmp w0,w28
  b.NE 2f
  bl Lnum_version
2:
  ldrb w10,[x9,ND_OP]
  cmp w10,NOP_CALL
  b.NE 3f
  add x23,x23,1
  mov x19,x23
  b 8f
3:
  cmp w10,NOP_JUMP
  ccmp w10,NOP_BRANCH,4,NE
  b.NE 4f
  ldr x0,[x9,ND_IMM]
  str w19,[x0,EDGE_VERSION]
  b 8f
4:
  sub w0,w10,NOP_LOAD
  cmp w0,1
  b.HI 8f
  ldrb w11,[x9,ND_FLAGS]
  ldr w0,[x9,ND_C]
  cbz w0,8f
  tbnz w11,1,8f
  bl Lnum_fact
8:
  add w28,w28,1
  ldr x0,[x24,NUM_COUNT]
  cmp x28,x0
  b.LS 1b
  ldr STA,[sp],16
  b Lnum_places
// Find the version at the start of block x11 in x19. w28 = its first node.
// Clobbers: x0-x5.
Lnum_version:
  cmp w28,1
  b.EQ 9f
  ldr x5,[x11,BK_EDGES]
  mov w0,0
1:
  cbz x5,3f
  ldr w1,[x5,EDGE_NODE]
  ldr w2,[x5,EDGE_VERSION]
  ldr x5,[x5]
  cmp w1,w28
  b.LO 2f
  // A call in the loop changes it for the next round.
  num_node x3,w1
  ldr w3,[x3,ND_CALLS]
  ldr w4,[x9,ND_CALLS]
  cmp w3,w4
  b.EQ 1b
  b 4f
2:
  add w2,w2,1
  cmp w0,0
  ccmp w0,w2,4,NE
  mov w0,w2
  b.EQ 1b
4:
  add x23,x23,1
  mov x19,x23
  ret
3:
  sub w19,w0,1
9:
  ret
// Look for a check that covers access x9 with flags w11, or remember this
// one. Clobbers: x0-x8 and x10-x17.
Lnum_fact:
  mov x15,x30
  ldr w8,[x9,ND_B]
  num_resolve w8,x7,w10
  ldrb w0,[x7,ND_TYPE]
  cmp w0,NT_BOOL
  b.HI 9f
  mov x12,0
  cmp w10,NOP_ADD
  ccmp w10,NOP_SUB,4,NE
  b.NE 1f
  ldr w0,[x7,ND_B]
  bl Lnum_literal
  cbz w0,1f
  sxtw x12,w1
  cmp w10,NOP_SUB
  cneg x12,x12,EQ
  ldr w8,[x7,ND_A]
  num_resolve w8,x3,w0
1:
  // x10 = the value, view and element size, x12 = the distance.
  ldr x0,[x9,ND_IMM]
  num_scale 1,x0
  ldr w0,[x9,ND_C]
  orr w0,w1,w0,lsl 2
  orr x10,x8,x0,lsl 32
  eor w0,w8,w0,lsl 4
  and x0,x0,NUM_HASHES-1
  add x14,x27,x0,lsl 2
  ldr w13,[x14]
  mov w16,NUM_TRIES
  mov x17,x12
  mov x7,x12
2:
  cbz w13,5f
  subs w16,w16,1
  b.EQ 5f
  add x13,x24,x13
  ldp x0,x1,[x13,NFACT_KEY]
  cmp x0,x10
  ccmp x1,x19,0,EQ
  b.NE 4f
  ldr w1,[x13,NFACT_NODE]
  mov w2,w28
  bl Lnum_dominates
  cbz w0,4f
  ldp x0,x1,[x13,NFACT_LOW]
  cmp x12,x0
  ccmp x12,x1,0,GE
  b.LE 3f
  // Widen it, unless the ends are too far apart to be in order.
  cmp x0,x17
  csel x17,x0,x17,LT
  cmp x1,x7
  csel x7,x1,x7,GT
  sub x0,x7,x17
  lsr x0,x0,30
  cbz x0,5f
  mov x17,x12
  mov x7,x12
  b 5f
3:
  orr w11,w11,NF_KNOWN
  strb w11,[x9,ND_FLAGS]
  ret x15
4:
  ldr w13,[x13]
  b 2b
5:
  mov x0,NFACT_SIZE
  bl Ljit_alloc
  ldr w1,[x14]
  stp w1,w28,[x0]
  stp x17,x7,[x0,NFACT_LOW]
  stp x10,x19,[x0,NFACT_KEY]
  sub x0,x0,x24
  str w0,[x14]
9:
  ret x15

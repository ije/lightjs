// w0 = value or 0. Returns its type in w0 and its node in x3.
.macro num_type dst,id
  num_node x3,\id
  ldrb \dst,[x3,ND_TYPE]
.endm

// Find the last node that has to be checked before a value is known to be a
// whole number. An exit there or before can give the value another type.
Lnum_last_checks:
  mov x28,1
1:
  num_node x9,w28
  ldrb w10,[x9,ND_OP]
  mov w0,0
  cmp w10,NOP_CONST
  ccmp w10,NOP_NOT,4,NE
  b.EQ 3f
  cmp w10,NOP_CMP
  b.EQ 3f
  sub w1,w10,NOP_OR
  cmp w1,NOP_SHR-NOP_OR
  b.LS 3f
  mov w0,w28
  cmp w10,NOP_ADD
  ccmp w10,NOP_SUB,4,NE
  ccmp w10,NOP_NEG,4,NE
  b.NE 3f
  ldp w1,w2,[x9,ND_A]
  num_node x3,w1
  ldr w0,[x3,ND_CHECK]
  num_node x3,w2
  ldr w1,[x3,ND_CHECK]
  cmp w0,w1
  csel w0,w0,w1,HI
3:
  str w0,[x9,ND_CHECK]
  add w28,w28,1
  ldr x0,[x24,NUM_COUNT]
  cmp x28,x0
  b.LS 1b

// Types and exactness only grow, so repeat until neither changes.
Lnum_types:
  str xzr,[x24,NUM_CHANGED]
  mov x28,1
Lnum_type_next:
  num_node x9,w28
  ldrb w10,[x9,ND_OP]
  ldrb w11,[x9,ND_FLAGS]
  ldrb w12,[x9,ND_TYPE]
  ldp w1,w2,[x9,ND_A]
  num_type w4,w1
  num_type w5,w2
  mov w0,w12
  cmp w10,NOP_PHI
  b.EQ Lnum_type_phi
  sub w6,w10,NOP_ADD
  cmp w6,NOP_NEG-NOP_ADD
  b.LS 2f
  cmp w10,NOP_NOT
  mov w7,NT_BOOL
  csel w0,w7,w0,EQ
  cmp w10,NOP_NUMBER
  b.NE Lnum_typed
  cbz w4,Lnum_typed
  mov w0,w4
  cmp w4,NT_BOOL
  mov w7,NT_INT
  csel w0,w7,w0,EQ
  cmp w4,NT_WIDE
  mov w7,NT_DOUBLE
  csel w0,w0,w7,LS
  b Lnum_typed
2:
  sub w6,w10,NOP_OR
  cmp w6,NOP_SHR-NOP_OR
  b.HI 3f
  mov w0,NT_INT
  cmp w10,NOP_SHR
  b.NE Lnum_typed
  // A shift by a constant other than zero clears the sign.
  mov w0,NT_UINT
  num_node x3,w2
  ldrb w6,[x3,ND_OP]
  cmp w6,NOP_CONST
  b.NE Lnum_typed
  ldr d0,[x3,ND_IMM]
  fcvtzs x6,d0
  tst w6,31
  mov w7,NT_INT
  csel w0,w7,w0,NE
  b Lnum_typed
3:
  // Arithmetic. Both operands need a type.
  cbz w4,Lnum_typed
  cmp w10,NOP_NEG
  csel w5,w4,w5,EQ
  cbz w5,Lnum_typed
  cmp w4,NT_WIDE
  ccmp w5,NT_WIDE,2,LS
  b.HI 8f
  // w6 = 1 if both are signed or a boolean: these types are odd.
  and w6,w4,w5
  and w6,w6,1
  sub w7,w10,NOP_DIV
  cmp w7,NOP_MOD-NOP_DIV
  b.LS 5f
  cmp w10,NOP_MUL
  b.EQ 4f
  tbnz w11,0,45f
  // Each sum can add a bit. A double has no room for more than 53.
  num_node x3,w1
  ldr w7,[x3,ND_GROWTH]
  num_node x3,w2
  ldr w8,[x3,ND_GROWTH]
  cmp w7,w8
  csinc w7,w8,w7,LS
  cinc w7,w7,LS
  str w7,[x9,ND_GROWTH]
  cmp w7,21
  b.LS 7f
44:
  orr w11,w11,NF_EXACT
  strb w11,[x9,ND_FLAGS]
  str x28,[x24,NUM_CHANGED]
  b 45f
4:
  tbnz w11,0,45f
  // The low word is right if the product cannot round.
  num_node x3,w2
  ldrb w7,[x3,ND_OP]
  cmp w7,NOP_CONST
  b.EQ 41f
  num_node x3,w1
  ldrb w7,[x3,ND_OP]
  cmp w7,NOP_CONST
  b.NE 44b
41:
  ldr d0,[x3,ND_IMM]
  fcvtzs w7,d0
  cmp w7,0
  cneg w8,w7,LT
  clz w8,w8
  mov w3,32
  sub w8,w3,w8
  str w8,[x9,ND_GROWTH]
  cmp w8,20
  b.LS 7f
  b 44b
45:
  tst w11,NF_NOSPEC
  ccmp w6,1,0,EQ
  b.EQ 7f
  b 8f
5:
  // Integer division when both have the same sign interpretation.
  cbnz w6,55f
  cmp w4,NT_WIDE
  ccmp w5,NT_WIDE,4,NE
  b.EQ 8f
  cmp w4,w5
  b.EQ 51f
  num_node x3,w2
  cmp w5,NT_UINT
  b.NE 50f
  num_node x3,w1
50:
  ldrb w7,[x3,ND_OP]
  cmp w7,NOP_CONST
  b.NE 8f
  ldr x7,[x3,ND_IMM]
  tbnz x7,63,8f
51:
  cmp w10,NOP_MOD
  b.EQ 52f
  tbnz w11,0,8f
52:
  mov w0,NT_UINT
  b Lnum_typed
55:
  cmp w10,NOP_MOD
  b.EQ 7f
  tbnz w11,0,8f
7:
  mov w0,NT_INT
  b Lnum_typed
8:
  mov w0,NT_DOUBLE
Lnum_typed:
  cmp w0,w12
  b.LS 1f
  strb w0,[x9,ND_TYPE]
  str x28,[x24,NUM_CHANGED]
1:
  add w28,w28,1
  ldr x0,[x24,NUM_COUNT]
  cmp x28,x0
  b.LS Lnum_type_next
  b Lnum_exact
Lnum_type_phi:
  ldr w6,[x9,ND_BLOCK]
  num_block x6,w6
  ldr x6,[x6,BK_EDGES]
  ldr x7,[x9,ND_IMM]
  mov w0,0
  mov w13,0
1:
  ldr x8,[x6,EDGE_MAP]
  ldr w1,[x8,x7,lsl 2]
  num_type w4,w1
  ldr x6,[x6]
  // w5 = 1 for a constant that is signed and unsigned.
  ldrb w5,[x3,ND_OP]
  ldr x1,[x3,ND_IMM]
  cmp w5,NOP_CONST
  ccmp w4,NT_INT,0,EQ
  ccmp x1,0,8,EQ
  cset w5,GE
  cbz w4,4f
  cbnz w0,11f
  mov w13,w5
  b 3f
11:
  cmp w4,w0
  b.NE 12f
  and w13,w13,w5
  b 4f
12:
  // Without a use of the exact number the sign does not matter.
  add w7,w0,w4
  cmp w4,NT_BOOL
  ccmp w0,NT_BOOL,4,NE
  b.EQ 14f
  tst w11,NF_EXACT
  ccmp w4,NT_WIDE,2,EQ
  ccmp w0,NT_WIDE,2,LS
  mov w1,NT_UINT
  b.LS 13f
  // x5 = 1 if the signed one of the two fits.
  cmp w4,NT_UINT
  csel w5,w13,w5,EQ
  cmp w7,NT_INT+NT_UINT
  ccmp w5,1,0,EQ
  b.EQ 13f
  cmp w4,NT_TAGGED
  ccmp w0,NT_TAGGED,4,NE
  b.EQ 14f
  cmp w4,NT_DOUBLE
  ccmp w0,NT_DOUBLE,4,NE
  mov w1,NT_WIDE
  cinc w1,w1,EQ
13:
  mov w0,w1
  ldr x7,[x9,ND_IMM]
  b 4f
14:
  mov w5,NT_TAGGED
  ldr x7,[x9,ND_IMM]
2:
  mov w4,w5
3:
  mov w0,w4
4:
  cbnz x6,1b
  b Lnum_typed

.macro num_mark id
  num_node x3,\id
  ldrb w4,[x3,ND_FLAGS]
  tbnz w4,0,988f
  orr w4,w4,NF_EXACT
  strb w4,[x3,ND_FLAGS]
  str x28,[x24,NUM_CHANGED]
988:
.endm
// A sum can wrap, but its operands have to be whole numbers.
.macro num_whole id
  num_node x3,\id
  ldrb w4,[x3,ND_OP]
  cmp w4,NOP_PHI
  b.EQ 986f
  cmp w4,NOP_DIV
  ccmp w4,NOP_MOD,4,NE
  ccmp w4,NOP_LOAD,4,NE
  b.NE 987f
  num_mark \id
  b 987f
986:
  ldrb w4,[x3,ND_FLAGS]
  tbnz w4,0,987f
  tbnz w4,4,987f
  orr w4,w4,NF_WHOLE
  strb w4,[x3,ND_FLAGS]
  str x28,[x24,NUM_CHANGED]
987:
.endm
// The operand \id of a sum has to be exact if the other one, \other, is checked
// after it: an exit there restores \id, and the other one can have a fraction.
.macro num_before id,other
  num_node x3,\other
  ldr w4,[x3,ND_CHECK]
  cmp w4,\id
  b.LS 984f
  num_node x3,\id
  ldrb w4,[x3,ND_OP]
  sub w5,w4,NOP_PHI
  cmp w4,NOP_NEG
  ccmp w5,NOP_MUL-NOP_PHI,0,NE
  b.HI 984f
  num_mark \id
984:
.endm
Lnum_exact:
  ldr x28,[x24,NUM_COUNT]
1:
  num_node x9,w28
  ldrb w10,[x9,ND_OP]
  ldrb w11,[x9,ND_FLAGS]
  ldrb w12,[x9,ND_TYPE]
  ldp w1,w2,[x9,ND_A]
  sub w0,w10,NOP_OR
  cmp w0,NOP_SHR-NOP_OR
  b.LS 9f
  cmp w10,NOP_ADD
  b.LO 3f
  cmp w10,NOP_SUB
  ccmp w10,NOP_NEG,4,HI
  b.NE 2f
  cmp w12,NT_INT
  b.HI 6f
  tbnz w11,0,6f
  num_whole w1
  num_whole w2
  cbz w2,9f
  num_before w1,w2
  num_before w2,w1
  b 9f
2:
  cmp w10,NOP_CALL
  b.EQ 7f
  cmp w10,NOP_STORE
  b.NE 5f
  ldr w0,[x9,ND_HINT]
  num_mark w0
  b 6f
3:
  cmp w10,NOP_PHI
  b.NE 9f
  ldr w6,[x9,ND_BLOCK]
  num_block x6,w6
  ldr x6,[x6,BK_EDGES]
  ldr x7,[x9,ND_IMM]
  tbnz w11,0,4f
  tbz w11,4,9f
4:
  ldr x8,[x6,EDGE_MAP]
  ldr w1,[x8,x7,lsl 2]
  tbz w11,0,41f
  num_mark w1
  b 42f
41:
  num_whole w1
42:
  ldr x6,[x6]
  cbnz x6,4b
  b 9f
5:
  // ND_B is not a value here.
  cmp w10,NOP_BRANCH
  csel w2,wzr,w2,EQ
6:
  cbz w1,61f
  num_mark w1
61:
  cbz w2,9f
  num_mark w2
  b 9f
7:
  ldr x7,[x9,ND_IMM]
  add w2,w2,2
8:
  sub w2,w2,1
  ldr w1,[x7,x2,lsl 2]
  num_mark w1
  cbnz w2,8b
9:
  subs x28,x28,1
  b.NE 1b
  ldr x0,[x24,NUM_CHANGED]
  cbnz x0,Lnum_types

// Reject what the emitter cannot check and find copies.
Lnum_verify:
  mov x28,1
1:
  num_node x9,w28
  ldrb w10,[x9,ND_OP]
  ldrb w11,[x9,ND_FLAGS]
  ldp w1,w2,[x9,ND_A]
  num_node x5,w1
  num_node x6,w2
  ldrb w3,[x5,ND_TYPE]
  ldrb w4,[x6,ND_TYPE]
  sub w0,w10,NOP_ADD
  cmp w0,NOP_NOT-NOP_ADD
  ccmp w10,NOP_NUMBER,4,HI
  ccmp w10,NOP_BRANCH,4,NE
  b.EQ 2f
  cmp w10,NOP_MATH
  b.EQ 2f
  mov w0,NOP_ELEMENT
  cmp w10,NOP_LOAD
  ccmp w10,NOP_STORE,4,NE
  ccmp w10,w0,4,NE
  b.NE 9f
  // A boolean key names a property.
  cmp w4,NT_BOOL
  b.EQ Lnum_reject
  cmp w10,w0
  b.EQ 9f
  sub w0,w10,NOP_LOAD
  orr w0,w0,w11
  mvn w0,w0
  tst w0,NF_EXACT|NF_NOSPEC
  ccmp w10,NOP_LOAD,0,EQ
  b.EQ Lnum_reject
  // The index has to be a number.
  mov w3,w4
  mov x5,x6
  b 3f
2:
  cmp w10,NOP_BRANCH
  csel w4,w3,w4,EQ
  csel x6,x5,x6,EQ
3:
  cmp w3,NT_TAGGED
  ccmp w4,NT_TAGGED,4,NE
  b.NE 4f
  tbnz w11,5,Lnum_reject
  // undefined and null are zero in a bit operation.
  sub w0,w10,NOP_OR
  cmp w0,NOP_SHR-NOP_OR
  b.LS 4f
  ldrb w0,[x5,ND_OP]
  cmp w3,NT_TAGGED
  ccmp w0,NOP_CONST,0,EQ
  b.EQ Lnum_reject
  ldrb w0,[x6,ND_OP]
  cmp w4,NT_TAGGED
  ccmp w0,NOP_CONST,0,EQ
  b.EQ Lnum_reject
4:
  cmp w10,NOP_CMP
  b.NE 5f
  // Strict equality differs from the numeric one for a boolean.
  ldr x0,[x9,ND_IMM]
  sub x0,x0,OP_TestSeq
  cmp x0,1
  b.HI 9f
  cmp w3,NT_BOOL
  cset w0,EQ
  cmp w4,NT_BOOL
  cset w7,EQ
  cmp w0,w7
  b.NE Lnum_reject
  b 9f
5:
  cmp w10,NOP_MOD
  b.NE 6f
  ldrb w0,[x9,ND_TYPE]
  cmp w0,NT_DOUBLE
  b.EQ Lnum_reject
  mvn w0,w11
  tst w0,NF_EXACT|NF_NOSPEC
  b.EQ Lnum_reject
6:
  cmp w10,NOP_NUMBER
  b.NE 7f
  cmp w3,NT_BOOL
  ccmp w3,NT_DOUBLE,2,NE
  b.LS 8f
  b 9f
7:
  // x | 0, x >> 0 and x >>> 0 copy a value that already has the type.
  sub w0,w10,NOP_OR
  cmp w0,NOP_SHR-NOP_OR
  b.HI 9f
  cmp w10,NOP_AND
  b.EQ 9f
  ldrb w0,[x6,ND_OP]
  ldr x7,[x6,ND_IMM]
  cmp w0,NOP_CONST
  ccmp x7,0,0,EQ
  b.NE 9f
  ldrb w0,[x9,ND_TYPE]
  cmp w0,w3
  b.EQ 8f
  // A constant has no place to share, not even through a copy.
  num_resolve w1,x5,w0
  cmp w3,NT_BOOL
  ccmp w0,NOP_CONST,4,LS
  b.EQ 9f
  orr w11,w11,NF_SAME
  strb w11,[x9,ND_FLAGS]
  b 9f
8:
  mov w0,NOP_COPY
  strb w0,[x9,ND_OP]
9:
  add w28,w28,1
  ldr x0,[x24,NUM_COUNT]
  cmp x28,x0
  b.LS 1b

// An array in a binding that this function never writes can keep its
// length and data in registers between calls.
Lnum_find_views:
  mov x28,1
1:
  num_node x9,w28
  ldrb w10,[x9,ND_OP]
  sub w0,w10,NOP_LOAD
  cmp w0,1
  b.HI 9f
  ldr w1,[x9,ND_A]
  num_node x5,w1
  ldrb w11,[x5,ND_OP]
  sub w0,w11,NOP_LDCTX
  cmp w0,1
  b.HI 9f
  ldr w0,[x5,ND_BLOCK]
  ldr w1,[x9,ND_BLOCK]
  cmp w0,w1
  ldr w0,[x5,ND_CALLS]
  ldr w1,[x9,ND_CALLS]
  ccmp w0,w1,0,EQ
  b.NE 9f
  ldr x2,[x5,ND_IMM]
  cmp w11,NOP_LDGLOB
  cset x3,EQ
  orr x2,x2,x3,lsl 32
  ldr x3,[x24,NUM_NSTORED]
  add x4,x24,NUM_STORED
2:
  cbz x3,3f
  sub x3,x3,1
  ldr x0,[x4,x3,lsl 3]
  cmp x0,x2
  b.NE 2b
  b 9f
3:
  ldr x0,[x9,ND_IMM]
  add x0,x0,1
  orr x2,x2,x0,lsl 40
  add x4,x24,NUM_VIEWS
  mov w6,0
4:
  ldr x0,[x4]
  cbz x0,5f
  cmp x0,x2
  b.EQ 5f
  add x4,x4,NV_SIZE
  add w6,w6,1
  cmp w6,8
  b.LO 4b
  b 9f
5:
  str x2,[x4]
  ldr w0,[x5,ND_WEIGHT]
  ldr x1,[x4,NV_WEIGHT]
  add x1,x1,x0
  str x1,[x4,NV_WEIGHT]
  cmp w10,NOP_STORE
  b.NE 6f
  strb w10,[x4,NV_STORES]
6:
  ldrb w0,[x9,ND_FLAGS]
  ldr x1,[x4,NV_FAILED]
  orr x1,x1,x0
  str x1,[x4,NV_FAILED]
  add w6,w6,1
  str w6,[x9,ND_C]
  ldr w0,[x5,ND_C]
  add w0,w0,1
  str w0,[x5,ND_C]
9:
  add w28,w28,1
  ldr x0,[x24,NUM_COUNT]
  cmp x28,x0
  b.LS 1b
  bl Lnum_share_views
  // Give registers to the heaviest ones.
  mov x0,0x7fff
  orr x0,x0,(1<<21)
  orr x0,x0,(1<<23)
  mov x1,0x1fffffff00000000
  orr x0,x0,x1
  str x0,[x24,NUM_POOL]
  mov w6,0
  adr x7,Lnum_view_regs
1:
  add x4,x24,NUM_VIEWS
  mov w3,0
  mov x5,0
  mov x8,0
2:
  ldr x0,[x4,NV_WEIGHT]
  ldrb w1,[x4,NV_LENGTH]
  cbnz w1,3f
  cmp x0,x5
  b.LS 3f
  mov x5,x0
  mov x8,x4
3:
  add x4,x4,NV_SIZE
  add w3,w3,1
  cmp w3,8
  b.LO 2b
  cbz x8,4f
  ldrh w0,[x7],2
  strh w0,[x8,NV_LENGTH]
  str x24,[x24,NUM_HIGH]
  add w6,w6,1
  cmp w6,NUM_MAX_VIEWS
  b.LO 1b
4:
  str x6,[x24,NUM_NVIEWS]
  // The third view takes two registers from the pool. Those of a missing
  // one hold values, which also changes the constants in them.
  ldr x0,[x24,NUM_POOL]
  cmp w6,1
  b.HI 5f
  orr x0,x0,(1<<24)
  orr x0,x0,(1<<28)
  b.EQ 5f
  orr x0,x0,(3<<26)
5:
  cmp w6,NUM_MAX_VIEWS
  b.LO 6f
  and x0,x0,~(3<<12)
6:
  str x0,[x24,NUM_POOL]
  b Lnum_view_uses

// Views of the same memory share the registers of the first one. Entry
// and calls check that this still holds. Clobbers x0-x15.
Lnum_share_views:
  mov x15,x30
  add x14,x24,NUM_VIEWS
  add x13,x24,NUM_OWNERS
1:
  ldr x5,[x14]
  cbz x5,9f
  str x14,[x14,NV_LEADER]
  lsr x11,x5,40
  bl Lnum_bound
  mov x0,ObjTag
  eor x10,x10,x0
  lsr x0,x10,48
  cbnz x0,8f
  ldr x0,[x10,8]
  cmp x0,TypedMarker
  b.NE 8f
  ldp x0,x1,[x10,TYPED_KIND]
  sub x11,x11,1
  sub x0,x0,TypedMarker
  cmp x0,x11
  b.NE 8f
  num_scale 2,x11
  lsl x1,x1,x2
  ldr x0,[x10,TYPED_DATA]
  // Give up if the code has left here again and again.
  ldr x2,[CTX,JIT_DESC]
  ldr w2,[x2,FNDESC_RECOMPILES]
  ldr x3,[x14,NV_FAILED]
  tst x3,NF_FAILED
  ccmp w2,JIT_RECOMPILES/4,0,NE
  b.HI 8f
  stp x0,x1,[x14,NV_MEMORY]
  add x12,x24,NUM_VIEWS
2:
  cmp x12,x14
  b.HS 8f
  ldp x2,x3,[x12,NV_MEMORY]
  ldr x4,[x12,NV_LEADER]
  cmp x2,x0
  ccmp x3,x1,0,EQ
  ccmp x4,x12,0,EQ
  add x12,x12,NV_SIZE
  b.NE 2b
  str x4,[x14,NV_LEADER]
  ldp x0,x1,[x14]
  ldr x2,[x4,NV_WEIGHT]
  add x2,x2,x1
  str x2,[x4,NV_WEIGHT]
  str xzr,[x14,NV_WEIGHT]
  ldr x0,[x4,NV_NEXT]
  str x0,[x14,NV_NEXT]
  str x14,[x4,NV_NEXT]
8:
  add x14,x14,NV_SIZE
  cmp x14,x13
  b.LO 1b
9:
  ret x15
Lnum_view_regs:
  .byte 26,27,28,24,12,13
Lnum_scales:
  .byte 0,0,0,1,1,2,2,2,3
  .p2align 2
// Accesses without a register pair check their array each time.
Lnum_view_uses:
  mov x28,1
1:
  num_node x9,w28
  ldrb w10,[x9,ND_OP]
  sub w0,w10,NOP_LOAD
  cmp w0,1
  b.HI 3f
  ldr w1,[x9,ND_C]
  cbz w1,3f
  // From here on the first view stands for all that share its registers.
  add x4,x24,NUM_VIEWS-NV_SIZE
  add x4,x4,x1,lsl NV_SHIFT
  ldr x4,[x4,NV_LEADER]
  sub x1,x4,x24
  sub x1,x1,NUM_VIEWS-NV_SIZE
  lsr x1,x1,NV_SHIFT
  str w1,[x9,ND_C]
  ldrb w0,[x4,NV_LENGTH]
  cbnz w0,3f
  str wzr,[x9,ND_C]
  ldr w1,[x9,ND_A]
  num_node x5,w1
  str wzr,[x5,ND_C]
3:
  add w28,w28,1
  ldr x0,[x24,NUM_COUNT]
  cmp x28,x0
  b.LS 1b
  // Skip a load when only views use it. An exit loads it again.
1:
  num_node x9,w28
  ldrb w10,[x9,ND_OP]
  sub w0,w10,NOP_LDCTX
  cmp w0,1
  b.HI 2f
  ldr w1,[x9,ND_C]
  ldr w2,[x9,ND_USES]
  cbz w1,2f
  cmp w1,w2
  b.NE 2f
  ldr w3,[x9,ND_END]
  num_node x3,w3
  ldr w4,[x3,ND_BLOCK]
  ldr w5,[x9,ND_BLOCK]
  cmp w4,w5
  ldr w4,[x3,ND_CALLS]
  ldr w5,[x9,ND_CALLS]
  ccmp w4,w5,0,EQ
  b.NE 2f
  ldrb w0,[x9,ND_FLAGS]
  orr w0,w0,NF_VIRTUAL
  strb w0,[x9,ND_FLAGS]
2:
  subs x28,x28,1
  b.NE 1b

#include "num_index_arm64.inc"
#include "num_combine_arm64.inc"
  b Lnum_reuse
#include "num_reuse_arm64.inc"
Lnum_reused:
  // A copied value lives as long as its copies.
  ldr x28,[x24,NUM_COUNT]
1:
  num_node x9,w28
  ldrb w10,[x9,ND_OP]
  ldrb w11,[x9,ND_FLAGS]
  cmp w10,NOP_CONST
  b.EQ 2f
  tst w11,NF_SAME
  ccmp w10,NOP_COPY,4,EQ
  b.NE 2f
  ldr w1,[x9,ND_A]
  num_node x8,w1
  ldr w0,[x8,ND_RANGES]
  ldr w1,[x9,ND_RANGES]
  bl Lnum_ranges_join
  str w0,[x8,ND_RANGES]
  ldr w0,[x8,ND_END]
  ldr w1,[x9,ND_END]
  cmp w0,w1
  csel w0,w0,w1,HI
  str w0,[x8,ND_END]
  ldr w4,[x8,ND_WEIGHT]
  ldr w5,[x9,ND_WEIGHT]
  adds w4,w4,w5
  csinv w4,w4,wzr,CC
  str w4,[x8,ND_WEIGHT]
2:
  subs x28,x28,1
  b.NE 1b

// Which views are read before the next call, by block.
Lnum_view_live:
  ldr x28,[x24,NUM_COUNT]
  str xzr,[x24,NUM_CHANGED]
  mov w8,0
1:
  num_node x9,w28
  ldrb w10,[x9,ND_OP]
  cmp w10,NOP_LOAD
  b.LO 6f
  cmp w10,NOP_STORE
  b.HI 2f
  ldr w1,[x9,ND_C]
  cbz w1,6f
  mov w0,1
  lsl w0,w0,w1
  orr w8,w8,w0
  b 6f
2:
  cmp w10,NOP_JUMP
  ccmp w10,NOP_BRANCH,4,NE
  b.NE 4f
  cmp w10,NOP_JUMP
  csel w8,wzr,w8,EQ
  ldr x1,[x9,ND_IMM]
  ldr x1,[x1,EDGE_BLOCK]
  num_block x1,w1
  ldr w0,[x1,BK_VIEWS]
  orr w8,w8,w0
  b 6f
4:
  cmp w10,NOP_CALL
  b.NE 5f
  str w8,[x9,ND_HINT]
  b 51f
5:
  cmp w10,NOP_RET
  ccmp w10,NOP_EXIT,4,NE
  b.NE 6f
51:
  mov w8,0
6:
  ldr w1,[x9,ND_BLOCK]
  num_block x1,w1
  ldr w0,[x1,BK_FIRST]
  cmp w0,w28
  b.NE 7f
  ldr w0,[x1,BK_VIEWS]
  cmp w0,w8
  b.EQ 7f
  str w8,[x1,BK_VIEWS]
  str x28,[x24,NUM_CHANGED]
7:
  subs x28,x28,1
  b.NE 1b
  ldr x0,[x24,NUM_CHANGED]
  cbnz x0,Lnum_view_live

  b Lnum_checks

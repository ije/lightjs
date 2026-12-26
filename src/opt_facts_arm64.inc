// Use the facts of object_facts.inc: a value from a field that only holds
// objects of one stable layout needs no check. The code depends on both
// layouts. A store of this code that can change such a fact is found first,
// because only calls recheck the dependencies.

// In: x1 = kind word, x2 = kind word of the holder, x3 = offset of the field
// Out: x0 = 1 if every value of the field has kind x1
// Clobbers: x2-x7, x9-x15 and flags
Lopt_field_kind:
  lsr x0,x2,48
  cmp x0,OUTLINE_KIND
  b.EQ 1f
  cmp x0,SHAPE_KIND
  b.NE 9f
  sub x3,x3,OBJ_HEADER
1:
  str x30,[sp,-32]!
  bl Lfact_find
  ldr x30,[sp],32
  bic x4,x4,FACT_UNSTABLE|FACT_WATCHED
  cmp x4,x1
  b.NE 9f
  and x4,x1,0xffffffffffff
  ldr x4,[x4,SHAPE_FACT]
  tbnz x4,FACT_UNSTABLE_BIT,9f
  ldr x4,[CTX,OPT_JOINED]
2:
  cbz x4,3f
  ldp x4,x5,[x4]
  cmp x5,x2
  ccmn x5,1,4,NE
  b.NE 2b
9:
  mov x0,0
  ret
3:
  // Leave room for the prototypes.
  ldr x4,[CTX,JIT_NDEPS]
  cmp x4,JIT_MAX_DEPS*3/4
  b.HS 9b
  stp x30,x1,[sp,-16]!
  mov x10,SHAPE_TAG
  orr x10,x10,x2
  mov x11,0
  bl Ljit_depend
  cbz x0,4f
  ldr x10,[sp,8]
  and x10,x10,0xffffffffffff
  mov x0,SHAPE_TAG
  orr x10,x10,x0
  bl Ljit_depend
4:
  cmp x0,0
  cset x0,NE
  ldp x30,x1,[sp],16
  ret

// In: x0 = node, x1 = kind word
// Out: x0 = 1 if every value of the node has this kind
// Clobbers: x1-x7 and flags
Lopt_proven:
  cbz w0,9b
  stp x30,x1,[sp,-96]!
  stp x8,x9,[sp,16]
  stp x10,x11,[sp,32]
  stp x12,x13,[sp,48]
  stp x14,x15,[sp,64]
  str x0,[sp,80]
  opt_node x8,x0
  ldrb w9,[x8,NODE_OP]
  cmp w9,OP_GetNamedOwn
  b.NE 1f
  ldr w0,[x8,NODE_A]
  opt_node x9,x0
  ldrb w2,[x9,NODE_OP]
  cmp w2,SSAOP_SHAPES
  b.EQ 11f
  ldr w3,[x8,NODE_IMM]
  bl Lopt_holder
  cbz x2,8f
  bl Lopt_field_kind
  b 7f
11:
  // The field needs the same fact in every layout of the receiver.
  ldr x9,[x9,NODE_IMM]
  ldr x2,[x9],16
  stp x9,x2,[sp,-16]!
12:
  ldr x9,[sp]
  ldr x2,[x9],40
  str x9,[sp]
  ldr w0,[x8,NODE_A]
  opt_node x1,x0
  ldr w3,[x8,NODE_IMM]
  bl Lopt_shapes_offset
  ldr x1,[sp,24]
  bl Lopt_field_kind
  cbz x0,13f
  ldr x9,[sp,8]
  subs x9,x9,1
  str x9,[sp,8]
  b.NE 12b
13:
  add sp,sp,16
  b 7f
1:
  cmp w9,SSAOP_SELECT
  b.NE 8f
  ldr w0,[x8,NODE_A]
  cbz w0,2f
  // A comparison selects one of two adjacent fields.
  ldr w0,[x8,NODE_C]
  cbz w0,8f
  ldrh w3,[x8,NODE_IMM+2]
  bl Lopt_holder
  cbz x2,8f
  bl Lopt_field_kind
  cbz x0,7f
  ldr w0,[x8,NODE_C]
  ldrh w3,[x8,NODE_IMM+2]
  add w3,w3,8
  bl Lopt_holder
  ldr x1,[sp,8]
  bl Lopt_field_kind
  b 7f
2:
  // Follow the arms of a merge, up to a few levels.
  ldr x9,[CTX,OPT_PROOF]
  cmp x9,3
  b.HS 8f
  add x9,x9,1
  str x9,[CTX,OPT_PROOF]
  mov x10,0
  ldr x9,[sp,80]
3:
  add x9,x9,1
  ldr x0,[CTX,OPT_COUNT]
  cmp x9,x0
  b.HI 4f
  opt_node x8,x9
  ldrb w0,[x8,NODE_OP]
  cmp w0,SSAOP_EDGE
  b.NE 3b
  ldp w0,w2,[x8,NODE_A]
  ldr w3,[sp,80]
  cmp w0,w3
  b.NE 3b
  mov w0,w2
  ldr x1,[sp,8]
  bl Lopt_proven
  mov x10,x0
  cbnz x0,3b
4:
  ldr x9,[CTX,OPT_PROOF]
  sub x9,x9,1
  str x9,[CTX,OPT_PROOF]
  mov x0,x10
  b 7f
8:
  mov x0,0
7:
  ldp x14,x15,[sp,64]
  ldp x12,x13,[sp,48]
  ldp x10,x11,[sp,32]
  ldp x8,x9,[sp,16]
  ldp x30,x1,[sp],96
  ret

// In: x0 = node of a checked receiver
// Out: x2 = its only kind word, or 0
// Clobbers: x0, x4 and flags
Lopt_holder:
  opt_node x0,x0
  ldrb w2,[x0,NODE_OP]
  ldr x0,[x0,NODE_IMM]
  cmp w2,OP_New
  b.NE 1f
  ldr x2,[x0,56]
  ret
1:
  cmp w2,SSAOP_OBJECT
  mov w4,SSAOP_DYNOBJ
  ccmp w2,w4,4,NE
  mov w4,SSAOP_CASE
  ccmp w2,w4,4,NE
  csel x2,x0,xzr,EQ
  ret

// A field under a guard of several layouts counts from its first value once
// one of them keeps its values in a vector. Add the header back.
// In: x1 = SSAOP_SHAPES node, x2 = kind word of one layout, x3 = field offset
// Out: x3 = offset in an object of kind x2, or in its vector
// Clobbers: x0, x4, x5 and flags
Lopt_shapes_offset:
  lsr x0,x2,48
  cmp x0,SHAPE_KIND
  b.NE 2f
  ldr x4,[x1,NODE_IMM]
  ldr x5,[x4],16
1:
  ldr x0,[x4],40
  lsr x0,x0,48
  cmp x0,OUTLINE_KIND
  b.EQ 3f
  subs x5,x5,1
  b.NE 1b
2:
  ret
3:
  add x3,x3,OBJ_HEADER
  ret

// Record the fields whose fact a store of this code can change. Every round
// can reject a proof of the round before.
// Clobbers: x0-x15 and flags
Lopt_fact_stores:
  stp x30,BCP,[sp,-64]!
  str xzr,[CTX,OPT_PROOF]
  str xzr,[CTX,OPT_JOINED]
1:
  ldr x0,[CTX,OPT_JOINED]
  str x0,[sp,16]
  mov x8,0
2:
  add x8,x8,1
  ldr x0,[CTX,OPT_COUNT]
  cmp x8,x0
  b.HI 9f
  opt_node x10,x8
  ldrb w11,[x10,NODE_OP]
  cmp w11,OP_SetNamedOwn
  mov w0,SSAOP_INIT
  ccmp w11,w0,4,NE
  b.NE 4f
  ldr w0,[x10,NODE_A]
  opt_node x1,x0
  ldrb w2,[x1,NODE_OP]
  cmp w2,SSAOP_SHAPES
  b.EQ 3f
  ldr w3,[x10,NODE_IMM]
  bl Lopt_holder
  bl Lopt_fact_joined
  b 2b
3:
  ldr x12,[x1,NODE_IMM]
  ldr x13,[x12],8
31:
  ldr x2,[x12,8]
  ldr w0,[x10,NODE_A]
  opt_node x1,x0
  ldr w3,[x10,NODE_IMM]
  bl Lopt_shapes_offset
  bl Lopt_fact_joined
  add x12,x12,40
  subs x13,x13,1
  b.NE 31b
  b 2b
4:
  cmp w11,OP_SetNamedPoly
  b.NE 2b
  ldr x12,[x10,NODE_IMM]
  ldurh w0,[x12,-2]
  mov w13,1
  cmp w0,OP_SetNamedAdd
  b.EQ 6f
  ldr w14,[x12,4]
  mov x13,0
5:
  cmp x13,x14
  b.HS 51f
  add x0,x12,IC_SET_KINDS
  ldr x2,[x0,x13,lsl 3]
  add x0,x12,IC_SET_OFFSETS
  ldr w3,[x0,x13,lsl 2]
  bl Lopt_fact_joined
  add x13,x13,1
  b 5b
51:
  ldr x12,[x12,IC_SET_ADD]
  cbz x12,2b
  // A table can learn other layouts later.
  mov x2,0
  tbnz x12,0,61f
  ldr w13,[x12]
  cbz w13,2b
6:
  ldr x2,[x12,16]
  ldr w3,[x12,4]
  bl Lopt_fact_joined
  add x12,x12,64
  subs w13,w13,1
  b.NE 6b
  b 2b
61:
  bl Lopt_fact_joined
  b 2b
9:
  ldr x0,[CTX,OPT_JOINED]
  ldr x1,[sp,16]
  cmp x0,x1
  b.NE 1b
  ldp x30,BCP,[sp],64
  ret

// In: x10 = store node, x2 = kind word that has the field or 0 if unknown,
//     x3 = offset of the field
// Clobbers: x0-x7 and flags
Lopt_fact_joined:
  stp x30,x2,[sp,-16]!
  mov x4,-1
  cbz x2,1f
  sub x4,x3,OBJ_HEADER
  lsr x0,x2,48
  cmp x0,OUTLINE_KIND
  csel x3,x3,x4,EQ
  bl Lfact_find
  ands x1,x4,FACT_LAYOUT
  b.EQ 9f
  tbnz x4,FACT_ANY_BIT,9f
  str x2,[sp,8]
  ldr w0,[x10,NODE_B]
  bl Lopt_proven
  cbnz x0,9f
  ldr x4,[sp,8]
1:
  ldr x0,[CTX,OPT_JOINED]
2:
  cbz x0,3f
  ldp x0,x1,[x0]
  cmp x1,x4
  b.NE 2b
  b 9f
3:
  str x4,[sp,8]
  mov x0,16
  bl Ljit_alloc
  ldr x4,[sp,8]
  ldr x1,[CTX,OPT_JOINED]
  stp x1,x4,[x0]
  str x0,[CTX,OPT_JOINED]
9:
  ldp x30,x2,[sp],16
  ret

// Find the layout that added a field.
// In: x2 = kind word, x3 = byte offset of the field from 0
// Out: x2 = raw layout, x4 = its fact, or FACT_ANY if it has none
// Clobbers: x5 and flags
Lfact_find:
  and x2,x2,0xffffffffffff
  ldr x5,[S,SHAPE_BASE]
  sub x5,x2,x5
  mov x4,FACT_ANY
  cmp x5,0x1000000-4096
  b.HS 9f
1:
  ldr x5,[x2,-24]
  cmp x5,x2
  b.EQ 9f
  ldr x5,[x2]
  sub x5,x5,8
  cmp x5,x3
  b.LO 9f
  b.EQ 2f
  ldr x2,[x2,SHAPE_PARENT]
  b 1b
2:
  ldr x4,[x2,SHAPE_FACT]
9:
  ret

// Emit the join for a store that the JIT made just before. The optimizer
// skips it if the value of store node STA can only have the right kind.
// In: w1 = register of the value, x2 = kind word, w3 = byte offset of the
//     field from 0, J = output
// Clobbers: x0-x7 and flags
// Preserves: the registers of the machine code except x17
Ljit_fact:
  ldr x0,[CTX,JIT_OPT]
  b 1f
// The same without a proof, for an object that an exit rebuilds.
Ljit_fact_exit:
  mov x0,0
1:
  stp x30,x1,[sp,-48]!
  str x0,[sp,24]
  bl Lfact_find
  tbnz x4,FACT_ANY_BIT,9f
  str x2,[sp,16]
  ands x1,x4,FACT_LAYOUT
  b.EQ 1f
  ldr x0,[sp,24]
  cbz x0,1f
  str x1,[sp,24]
  ldr w0,[STA,NODE_B]
  bl Lopt_proven
  cbnz x0,9f
  // Join only a value of another kind.
  ldr x0,[CTX,JIT_STUB]
  str x0,[sp,32]
  bl Ljit_next_stub
  mov w1,17
  ldr x2,[sp,8]
  mov w3,27
  ldr x0,[CTX,OPT_SAVED]
  cmp x0,15
  b.LO 2f
  mov w3,17
  opt_emit mov x17,ObjTag
2:
  opt_rrr eor x0,x0,x0
  opt_emit tst x17,0xffff000000000000
  opt_guard NE
  opt_emit ldr x17,[x17,OBJ_KIND]
  mov w1,15
  ldr x2,[sp,24]
  bl Ljit_imm
  opt_emit cmp x17,x15
  opt_guard NE
  ldr x0,[sp,32]
  str x0,[CTX,JIT_STUB]
  bl Ljit_here
  str x0,[sp,32]
  bl Ljit_cold_begin
  mov w1,17
  ldr x2,[sp,16]
  bl Ljit_imm
  ldr x1,[sp,8]
  bl Ljit_fact_loaded
  bl Ljit_here
  ldr x1,[sp,32]
  bl Ljit_fix
  opt_emit b .
  bl Ljit_cold_end
  b 9f
1:
  // Another store can give up the fact later.
  mov w1,17
  ldr x2,[sp,16]
  bl Ljit_imm
  jit_emit ldr x17,[x17,SHAPE_FACT]
  str J,[sp,32]
  jit_emit tbnz x17,FACT_ANY_BIT,.
  mov w1,17
  ldr x2,[sp,16]
  bl Ljit_imm
  ldr x1,[sp,8]
  bl Ljit_fact_loaded
  ldr x0,[sp,32]
  sub x1,J,x0
  ldr w2,[x0]
  orr w2,w2,w1,lsl 3
  str w2,[x0]
9:
  ldp x30,x1,[sp],48
  ret

// The same with x17 = kind word of the layout in the machine code.
Ljit_fact_loaded:
  adr x2,Lfact_stub
// x2 = stub, w1 = register of the value
Ljit_fact_call:
  str x30,[sp,-16]!
  jit_emit stp x16,x30,[sp,-16]!
  mov w3,w1
  mov w1,16
  str x2,[sp,8]
  mov w2,0
  jit_rrr mov x0,x0
  ldr x2,[sp,8]
  mov w1,30
  bl Ljit_imm
  jit_emit blr x30
  jit_emit ldp x16,x30,[sp],16
  ldr x30,[sp],16
  ret

// Give up the fact of a field that a store site does not join.
// In: x2 = kind word, x3 = byte offset of the field from 0
// Clobbers: x2-x5, x9-x14 and flags
Ljit_fact_any:
  str x30,[sp,-16]!
  bl Lfact_find
  tbnz x4,FACT_ANY_BIT,9f
  mov x9,x2
  mov x10,x4
  bl Lfact_any
9:
  ldr x30,[sp],16
  ret

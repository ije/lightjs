// Use the case's immutable shape even on a getter arm that never ran.
Lopt_case_field:
  bl Lopt_operand
  ldr x1,[CTX,OPT_RECV]
  cmp x0,x1
  b.EQ Lopt_case_find
  cmp w28,OP_GetNamedPoly
  b.EQ Lopt_pick
  b Lopt_fail
// An untaken getter arm can use a shape checked before the split.
Lopt_predict_branch:
  ldr x8,[CTX,OPT_RESULT]
1:
  cbz x8,Lopt_fail
  opt_node x5,x8
  ldrb w2,[x5,NODE_OP]
  cmp w2,SSAOP_DYNOBJ
  mov w3,SSAOP_OBJECT
  ccmp w2,w3,4,NE
  b.NE 2f
  ldr w3,[x5,NODE_A]
  cmp w3,w1
  b.NE 3f
  mov x24,x8
  b 4f
2:
  opt_scan_end w2,w3,Lopt_fail
  cmp w2,OP_SetNamedAdd
  b.EQ Lopt_fail
  cmp w2,OP_SetNamedPoly
  b.EQ Lopt_fail
3:
  sub x8,x8,1
  b 1b
Lopt_case_find:
  ldr x24,[CTX,OPT_RAW]
  opt_node x5,x24
4:
  ldr x3,[x5,NODE_IMM]
  mov x9,x3
  lsr x1,x3,48
  compare_shape x1
  b.NE Lopt_fail
  and x1,x3,0xffffffffffff
  ldr x1,[x1]
  cbz x1,Lopt_fail
  bl Lopt_key
  bl Lshape_find
  cbz x3,Lopt_fail
  tbz x4,2,41f
  // Only a read can use the field of a frozen object.
  cmp w28,OP_GetNamedOwn
  mov w2,OP_GetNamedPoly
  ccmp w28,w2,4,NE
  b.NE Lopt_fail
41:
  bl Linterp_shape_offset
  mov x4,x3
  b 1f
Lopt_field:
  cmp w28,OP_GetNamedOwn
  b.NE 5f
  bl Lopt_fresh_field
  cbnz w0,Lopt_result
5:
  ldr x9,[CTX,OPT_RECORD]
  cbz x9,0f
  bl Lopt_operand
  ldr x1,[CTX,OPT_RECV]
  cmp x0,x1
  b.NE 0f
  ldur x1,[BCP,10]
  ldr x2,[x9,8]
  cmp x1,x2
  b.NE Lopt_case_find
  ldur w4,[BCP,6]
  ldr x24,[CTX,OPT_RAW]
1:
  ldr x0,[CTX,OPT_RESTART]
  cbz x0,Lopt_fail
  str x0,[CTX,OPT_SNAPSHOT]
  mov x1,x24
Lopt_direct_field:
  // Reuse a guarded read until a write, join or call.
  ldr x0,[CTX,OPT_COUNT]
1:
  cmp x0,x1
  b.LS 3f
  opt_node x5,x0
  ldrb w2,[x5,NODE_OP]
  cmp w2,OP_GetNamedOwn
  b.NE 2f
  ldr w2,[x5,NODE_A]
  ldr w3,[x5,NODE_IMM]
  cmp w2,w1
  ccmp w3,w4,0,EQ
  b.EQ Lopt_result
  b 21f
2:
  opt_scan_end w2,w3,3f
  cmp w2,OP_SetNamedOwn
  b.EQ 3f
  cmp w2,OP_SetNamedPoly
  b.EQ 3f
21:
  sub x0,x0,1
  b 1b
3:
  mov w0,OP_GetNamedOwn
  bl Lopt_unary
  bl Lopt_name
  b Lopt_result
0:
  bl Lopt_operand
  opt_node x5,x0
  ldrb w6,[x5,NODE_OP]
  cmp w6,OP_New
  b.NE 5f
  // Initialization must dominate every later use and exit.
  ldr x1,[CTX,OPT_RECORD]
  ldr x2,[CTX,OPT_BRANCH]
  orr x1,x1,x2
  ldr x2,[CTX,OPT_ARMS]
  orr x1,x1,x2
  ldr x2,[CTX,OPT_FILTER_PC]
  orr x1,x1,x2
  cbnz x1,Lopt_dynamic
  ldr x7,[CTX,OPT_DIAMOND]
  cbz x7,06f
  ldr x2,[CTX,OPT_SHORT]
  cbnz x2,Lopt_dynamic
  // Any arm can read an object that has not escaped. Only the path
  // that made the object may still initialize it.
  cmp w28,OP_GetNamedOwn
  b.EQ 06f
  ldr x2,[x7,DIAMOND_MERGE]
  cmp x0,x2
  b.LS Lopt_dynamic
06:
  ldr x1,[x5,NODE_IMM]
  ldr x1,[x1,56]
  // An inlined constructor adds the fields with ordinary stores.
  lsr x2,x1,48
  cmp x2,EMPTY_KIND>>48
  b.EQ Lopt_dynamic
  ldur x2,[BCP,10]
  ldur w4,[BCP,6]
  cmp x1,x2
  b.EQ 07f
  // A later write can add fields. That write is an escape for the scan.
  cmp w28,OP_GetNamedOwn
  b.NE Lopt_fail
  mov w4,-1
07:
  // Cross unrelated stores only if the object has not escaped. A
  // prior initializer also proved that its receiver was still fresh.
  ldr x2,[CTX,OPT_COUNT]
02:
  opt_node x5,x2
  ldrb w1,[x5,NODE_OP]
  cmp w1,SSAOP_INIT
  b.NE 03f
  ldr w1,[x5,NODE_A]
  cmp w1,w0
  b.EQ 021f
  ldr w1,[x5,NODE_B]
  cmp w1,w0
  b.NE 04f
  // A child may be reached through another fresh object. Forward
  // reads until a call or an external store can mutate that alias.
  ldr x1,[CTX,OPT_STORES]
  ldr x3,[CTX,OPT_AREA]
  cmp x1,x2
  ccmp x3,0,0,LO
  b.EQ 04f
  b Lopt_dynamic
021:
  ldr w3,[x5,NODE_IMM]
  cmp w3,w4
  b.NE 04f
  cmp w28,OP_GetNamedOwn
  b.NE 04f
  ldr w0,[x5,NODE_B]
  b Lopt_result
03:
  cmp w1,SSAOP_FRESH_PROTO
  b.EQ 04f
  cmp w28,OP_GetNamedOwn
  b.EQ 032f
  cbz x7,031f
  opt_scan_end w1,w3,Lopt_dynamic
  b 031f
032:
  // An inner loop can write after this read. A guard does not publish the
  // object, but a store through one bypasses its initializers.
  sub w3,w1,SSAOP_INNER
  cmp w3,1
  b.LS Lopt_dynamic
  cmp w1,SSAOP_DYNOBJ
  b.EQ 04f
  cmp w1,OP_SetNamedOwn
  b.NE 031f
  ldr w3,[x5,NODE_A]
  opt_node x3,x3
  ldr w3,[x3,NODE_A]
  cmp w3,w0
  b.EQ Lopt_dynamic
031:
  ldp w1,w3,[x5,NODE_A]
  ldr w6,[x5,NODE_C]
  cmp w1,w0
  ccmp w3,w0,4,NE
  ccmp w6,w0,4,NE
  b.EQ Lopt_dynamic
04:
  sub x2,x2,1
  cmp x2,x0
  b.HI 02b
  cmp w28,OP_GetNamedOwn
  b.EQ Lopt_fail
  cbz x24,Lopt_fail
  cmp x24,x0
  b.EQ Lopt_fail
  opt_mark x0,NODE_CHECKED
  mov x1,x0
  mov x2,x24
  mov w0,SSAOP_INIT
  bl Lopt_binary
  b Lopt_next
5:
  ldr x1,[CTX,OPT_MUTABLE]
  cbnz x1,Lopt_dynamic
  ldr x1,[CTX,OPT_BRANCH]
  cbnz x1,Lopt_dynamic
  ldrb w6,[x5,NODE_FLAGS]
  and w6,w6,NODE_PRE|NODE_PHI
  cmp w6,NODE_PRE
  b.NE Lopt_dynamic
  cmp w28,OP_SetNamedOwn
  b.NE 1f
  ldr x0,[CTX,OPT_MEMORY]
  cmp x0,1
  b.EQ Lopt_dynamic
  mov x0,2
  str x0,[CTX,OPT_MEMORY]
1:
  bl Lopt_operand
  mov x1,x0
  opt_node x5,x1
  mov w0,SSAOP_OBJECT
  ldur x4,[BCP,10]
  bl Lopt_receiver
  mov x1,x0
  ldur w4,[BCP,6]
  mov w0,OP_GetNamedOwn
  mov w2,OP_SetNamedOwn
  b Lopt_memory

Lopt_last_add:
  // In mutable code, later reads already recheck the receiver.
  ldr x0,[CTX,OPT_BEGIN]
  cbnz x0,Lopt_fail
  ldr x0,[CTX,OPT_LOOP]
  cbz x0,7f
  // An inlined body in a mutable loop has its own exit maps.
  ldr x0,[CTX,OPT_DEPTH]
  cbz x0,Lopt_fail
  ldr x0,[CTX,OPT_MUTABLE]
  cbz x0,Lopt_mutate
  cbz x24,Lopt_fail
  b 9f
7:
  ldr x0,[CTX,OPT_DEPTH]
  cbnz x0,8f
  // Extend a private layout through adjacent initializers only.
  // No read, effect, or checkpoint can observe a partial shape.
  cbz x24,Lopt_fail
  bl Lopt_operand
  cmp x24,x0
  b.EQ 9f
  opt_node x5,x0
  ldrb w1,[x5,NODE_OP]
  cmp w1,OP_New
  b.NE 9f
  ldr x6,[x5,NODE_IMM]
  ldr x1,[x6]
  cbnz x1,9f
  ldr x1,[x6,24]
  cbz x1,9f
  ldr x2,[x6,56]
  ldur x3,[BCP,10]
  ldur x4,[BCP,26]
  cmp x2,x3
  ccmp x1,x4,0,EQ
  b.NE 9f
  ldr x7,[CTX,OPT_COUNT]
7:
  cmp x7,x0
  b.LS 6f
  opt_node x5,x7
  ldrb w1,[x5,NODE_OP]
  ldr w2,[x5,NODE_A]
  cmp w1,SSAOP_INIT
  ccmp w2,w0,0,EQ
  b.NE 9f
  sub x7,x7,1
  b 7b
6:
  add BCP,BCP,2
  bl Ljit_watch_add
  sub BCP,BCP,2
  cbz x0,9f
  ldur x1,[BCP,18]
  str x1,[x6,56]
  mov x1,x7
  mov x2,x24
  ldur w4,[BCP,6]
  mov w0,SSAOP_INIT
  bl Lopt_binary
  b Lopt_next
8:
  ldr x0,[CTX,OPT_MUTABLE]
  cbz x0,Lopt_mutate
9:
  ldr x0,[CTX,OPT_MUTABLE]
  cbz x0,2f
  str x0,[CTX,OPT_ADDING]
  b Lopt_poly_store
2:
  ldrh w0,[BCP,IC_SET+2]
  cmp w0,OP_LdaUndefined
  b.NE 1f
  ldrh w0,[BCP,IC_SET+4]
1:
  cmp w0,OP_Return
  b.NE Lopt_mutate
// Mutable regions reserve x30 for the shared store sequence.
Lopt_poly_store:
  cbz x24,Lopt_fail
  ldr x0,[CTX,OPT_BRANCH]
  cbnz x0,Lopt_fail
  mov x0,1
  str x0,[CTX,OPT_MUTABLE]
  bl Lopt_checkpoint
  bl Lopt_operand
  mov x1,x0
  bl Lopt_new_field
  mov x4,x0
  cbz x4,3f
  // Go on with the only record that applies.
  str BCP,[sp,-16]!
  sub BCP,x4,2
  bl Lopt_known_add
  ldr BCP,[sp],16
  cbz x0,4f
  b 5f
3:
  bl Lopt_known_add
  cbz x0,2f
  add x4,BCP,2
5:
  mov w0,OP_SetNamedPoly
  mov x2,x24
  str xzr,[CTX,OPT_SNAPSHOT]
  str x4,[CTX,OPT_ADDING]
  bl Lopt_binary
  bl Lopt_name
  opt_mark x0,NODE_CHECKED
  str x0,[CTX,OPT_STORES]
  str xzr,[CTX,OPT_RESTART]
  b Lopt_next
4:
  mov w0,OP_SetNamedPoly
  mov x2,x24
  str x4,[CTX,OPT_ADDING]
  b Lopt_emit_store
2:
  mov w0,OP_SetNamedPoly
  mov x2,x24
  add x4,BCP,2
  cmp w28,OP_SetNamedAdd
  b.EQ Lopt_emit_store
  ldr x3,[x4,IC_SET_ADD]
  cbz x3,1f
  str x3,[CTX,OPT_ADDING]
1:
  ldr w2,[x4,4]
  add x9,x4,IC_SET_TRIED
  bl Lopt_consume_site
  mov x2,x24
  b Lopt_emit_store

// A constructor that many classes share has a transition for each of their
// prototypes. When the class is known, take its record and copy it into a
// SetNamedAdd instruction of the arena.
// In:  x1 = receiver id, BCP = SetNamedAdd or SetNamedPoly
// Out: x0 = operands of the copy or 0
// Clobbers: x2-x17 and flags
// Preserves: x1 and the builder state
Lopt_new_field:
  cmp w28,OP_SetNamedPoly
  b.NE 9f
  ldur x2,[BCP,IC_SET_ADD+2]
  cbz x2,9f
  stp x30,x1,[sp,-32]!
  // The last store to the receiver has its shape and prototype.
  ldr x8,[CTX,OPT_COUNT]
1:
  cmp x8,x1
  b.LS 2f
  opt_node x5,x8
  sub x8,x8,1
  ldrb w3,[x5,NODE_OP]
  ldr w4,[x5,NODE_A]
  cmp w3,OP_SetNamedPoly
  ccmp w4,w1,0,EQ
  b.NE 1b
  ldr x5,[x5,NODE_IMM]
  ldurh w3,[x5,-2]
  cmp w3,OP_SetNamedAdd
  b.NE 8f
  ldp x12,x13,[x5,16]
  sub x3,x5,S
  mov x4,SCRIPT_BYTES
  cmp x3,x4
  b.HS 4f
  // The bytecode does not keep the prototype.
  and x2,x13,0xffffffffffff
  bl Lopt_alive
  b.EQ 8f
  b 4f
2:
  opt_node x5,x1
  ldrb w3,[x5,NODE_OP]
  cmp w3,OP_New
  b.NE 3f
  ldr x5,[x5,NODE_IMM]
  ldr x3,[x5]
  cbnz x3,8f
  ldr x13,[x5,24]
  ldr x12,[x5,56]
  b 4f
3:
  // This function passes its own this to an inlined constructor.
  ldr x3,[CTX,OPT_DEPTH]
  cbz x3,8f
  ldr x4,[CTX,OPT_FRAME]
  add x4,x4,x3,lsl 5
  ldur x4,[x4,-32]
  ldr x5,[CTX,JIT_NREGS]
  add x5,x5,1
  ldr w4,[x4,x5,lsl 2]
  cmp w4,w1
  b.NE 8f
  ldr x1,[CTX,JIT_DESC]
  ldr x2,[CTX,JIT_POS]
  mov w3,0
  bl Ljit_marked_at
  cbnz w0,8f
  ldr x11,[CTX,JIT_DESC]
  bl Lopt_constructor
  cbz x0,8f
  mov x13,x2
  mov x12,EMPTY_KIND
  orr x12,x12,x3
4:
  // x12 = shape, x13 = prototype
  ldur x9,[BCP,IC_SET_ADD+2]
  tbnz x9,0,6f
  ldr w10,[x9]
  cbz w10,8f
5:
  ldr x2,[x9,8]
  ldr x3,[x9,24]
  cmp x2,x12
  ccmp x3,x13,0,EQ
  b.EQ 7f
  add x9,x9,64
  subs w10,w10,1
  b.NE 5b
  b 8f
6:
  sub x9,x9,1
  interp_transition_index x2,x13,x12
  add x9,x9,x2,lsl 6
  ldr x2,[x9,8]
  ldr x3,[x9,24]
  cmp x2,x12
  ccmp x3,x13,0,EQ
  b.EQ 7f
8:
  ldp x30,x1,[sp],32
9:
  mov x0,0
  ret
7:
  // The record may have expired. Search the prototypes for the key instead.
  ldr x0,[CTX,OPT_DESC]
  ldr x0,[x0,FNDESC_CONSTS]
  ldrh w1,[BCP,4]
  ldr x1,[x0,x1,lsl 3]
  and x1,x1,0xffffffffffff
  and x2,x13,0xffffffffffff
  mov x10,0
  add x11,S,OBJECT_PROTO
71:
  ldr x0,[x2]
  cbz x0,72f
  bl Lscan_linear
  cbnz x3,8b
72:
  cmp x2,x11
  b.EQ 73f
  ldr x2,[x2,PROTO]
  and x2,x2,0xffffffffffff
  sub x0,x2,S
  mov x3,SCRIPT_BYTES
  cmp x0,x3
  b.HS 8b
  // Bit 63 marks a deep chain, see Ljit_watch_shaped.
  cmp x2,x11
  mov x0,0x8000000000000000
  csel x10,x10,x0,EQ
  b 71b
73:
  mov x0,8+IC_SET
  bl Ljit_alloc
  mov w2,OP_SetNamedAdd
  strh w2,[x0,6]
  add x0,x0,8
  ldur w2,[BCP,2]
  ldr w3,[x9,4]
  stp w2,w3,[x0]
  ldp x2,x3,[x9,8]
  stp x2,x3,[x0,8]
  and x2,x13,0xffffffffffff
  ldp x2,x3,[x2]
  stp x13,x2,[x0,24]
  ldr x2,[S,OBJECT_PROTO]
  stp x3,x2,[x0,40]
  ldr x2,[S,MEMBER_EPOCH]
  str w2,[x0,IC_SET_EPOCH]
  orr x2,x2,x10
  str x2,[x0,56]
  stp x0,BCP,[sp,16]
  mov BCP,x0
  mov x8,1
  bl Ljit_watch_shaped
  cmp x0,0
  ldp x0,BCP,[sp,16]
  csel x0,x0,xzr,NE
  ldp x30,x1,[sp],32
  ret

// Find the transitions of a store. imm points past its opcode. Return
// the records and their count, or branch to miss if it can only write
// existing fields. other gets the number of those shapes.
.macro opt_add_records imm,rec,count,other,miss
  ldurh \count,[\imm,-2]
  cmp \count,OP_SetNamedAdd
  mov \rec,\imm
  mov \other,0
  mov \count,1
  b.EQ 981f
  ldr \other,[\imm,4]
  ldr \rec,[\imm,IC_SET_ADD]
  cbz \rec,\miss
  tbnz \rec,0,982f
  ldr \count,[\rec]
  b 981f
982:
  mov \count,0
981:
.endm

// An earlier transition of this receiver can prove the shape, one of
// the prototypes and room for a new field. Then this one needs no guard.
// In:  x1 = receiver id, BCP = SetNamedAdd or SetNamedPoly
// Out: x0 = 0 if the store has to check its receiver
// Clobbers: x2, x3, x5-x16 and flags
// Preserves: x1 and the builder state
Lopt_known_add:
  add x9,BCP,2
  opt_add_records x9,x10,w11,w12,Lopt_known_miss
  cbnz w12,Lopt_known_miss
  cbz w11,Lopt_known_miss
  // All cases must apply the same change.
  ldr x12,[x10,8]
  mov x9,x10
  mov w13,w11
1:
  ldp x2,x3,[x9,8]
  cmp x2,x12
  ldr x2,[x10,16]
  ccmp x3,x2,0,EQ
  ldr w2,[x9,4]
  ldr w3,[x10,4]
  ccmp w2,w3,0,EQ
  b.NE Lopt_known_miss
  add x9,x9,64
  subs w13,w13,1
  b.NE 1b
  ldr x8,[CTX,OPT_COUNT]
  // Nothing since the last store may change a shaped prototype.
  mov x16,1
2:
  cmp x8,x1
  b.LS 10f
  opt_node x5,x8
  ldrb w6,[x5,NODE_OP]
  sub x8,x8,1
  opt_scan_end w6,w7,20f
  cmp w6,OP_SetNamedPoly
  b.NE 2b
  ldr x9,[x5,NODE_IMM]
  opt_add_records x9,x13,w14,w15,2b
  cbz w14,Lopt_known_miss
  ldr w7,[x5,NODE_A]
  cmp w7,w1
  b.EQ 4f
  // A receiver with another shape is another object.
  mov x16,0
3:
  ldr x2,[x13,8]
  cmp x2,x12
  b.EQ Lopt_known_miss
  add x13,x13,64
  subs w14,w14,1
  b.NE 3b
  b 2b
4:
  cbnz w15,Lopt_known_miss
5:
  ldp x2,x3,[x13,16]
  cmp x2,x12
  b.NE Lopt_known_miss
  mov x9,x10
  mov w15,w11
6:
  ldr x2,[x9,24]
  cmp x2,x3
  b.EQ 7f
  add x9,x9,64
  subs w15,w15,1
  b.NE 6b
  b Lopt_known_miss
7:
  add x13,x13,64
  subs w14,w14,1
  b.NE 5b
  b 11f
20:
  // A call cannot change a new object that was only stored to. Nor can
  // a finished conditional without such a store.
  add x9,x8,1
  cmp w6,OP_Call
  b.EQ 22f
  cmp w6,SSAOP_JOIN
  b.NE Lopt_known_miss
  ldr x9,[x5,NODE_IMM]
  cmp x9,x1
  b.LS Lopt_known_miss
22:
  opt_node x5,x1
  ldrb w6,[x5,NODE_OP]
  cmp w6,OP_New
  b.NE Lopt_known_miss
  ldr x6,[x5,NODE_IMM]
  ldr x6,[x6]
  cbnz x6,Lopt_known_miss
  mov x16,0
  mov x7,x1
21:
  add x5,x5,NODE_SIZE
  add x7,x7,1
  ldrb w6,[x5,NODE_OP]
  ldp w2,w3,[x5,NODE_A]
  cmp w6,OP_SetNamedPoly
  ccmp x7,x9,2,EQ
  csel w2,wzr,w2,LO
  ldr w6,[x5,NODE_C]
  cmp w1,w2
  ccmp w1,w3,4,NE
  ccmp w1,w6,4,NE
  b.EQ Lopt_known_miss
  cmp x7,x8
  b.LS 21b
  sub x8,x9,1
  b 2b
10:
  // The receiver can be the object of an inlined constructor.
  mov x16,0
  opt_node x5,x1
  ldrb w6,[x5,NODE_OP]
  cmp w6,OP_New
  b.NE Lopt_known_miss
  ldr x5,[x5,NODE_IMM]
  ldr x6,[x5]
  cbnz x6,Lopt_known_miss
  ldr x2,[x5,56]
  cmp x2,x12
  b.NE Lopt_known_miss
  ldr x3,[x5,24]
  mov x9,x10
  mov w15,w11
12:
  ldr x2,[x9,24]
  cmp x2,x3
  b.EQ 11f
  add x9,x9,64
  subs w15,w15,1
  b.NE 12b
  b Lopt_known_miss
11:
  // Dependencies replace the epoch guard of every record.
  stp x30,BCP,[sp,-48]!
  stp x1,x11,[sp,16]
  mov BCP,x10
8:
  mov x8,x16
  bl Ljit_watch_shaped
  cbz x0,9f
  add BCP,BCP,64
  ldr w11,[sp,24]
  subs w11,w11,1
  str w11,[sp,24]
  b.NE 8b
9:
  ldp x1,x11,[sp,16]
  ldp x30,BCP,[sp],48
  ret
Lopt_known_miss:
  mov x0,0
  ret

// Check a changing receiver where it is used. A final store cannot
// alias a later load, even when the receiver came from an inlined call.
Lopt_dynamic:
  cmp w28,OP_SetNamedOwn
  b.NE 1f
  cbz x24,Lopt_fail
  ldr x0,[CTX,OPT_MUTABLE]
  cbnz x0,1f
  ldr x0,[CTX,OPT_RECORD]
  cmp x0,0
  cset x0,NE
  ldr x1,[CTX,OPT_DEPTH]
  cmp x0,x1
  b.NE Lopt_fail
  add x1,BCP,IC_SET+2
  ldrh w0,[BCP]
  add x2,BCP,SET_PRIVATE_BYTES+2
  cmp w0,OP_SetPrivate
  csel x1,x2,x1,EQ
  ldrh w0,[x1]
  cmp w0,OP_Jmp
  b.NE 21f
  ldrsw x0,[x1,2]
  cmp x0,0
  b.LT Lopt_fail
  add x1,x1,x0,lsl 1
  add x1,x1,6
  ldrh w0,[x1]
21:
  cmp w0,OP_LdaUndefined
  b.NE 2f
  ldrh w0,[x1,2]
2:
  cmp w0,OP_Return
  b.NE Lopt_mutate
1:
  bl Lopt_checkpoint
  bl Lopt_operand
  mov x1,x0
  ldur x4,[BCP,10]
  mov w11,0
  ldr x8,[CTX,OPT_MUTABLE]
  cbnz x8,31f
  // A shape guarded at entry also holds in the arms of a getter.
  ldr x8,[CTX,OPT_BRANCH]
  cbz x8,Lopt_field_check
  ldr x8,[CTX,OPT_RESULT]
32:
  opt_node x5,x8
  ldrb w0,[x5,NODE_OP]
  cmp w0,SSAOP_OBJECT
  b.NE 33f
  ldr w2,[x5,NODE_A]
  ldr x3,[x5,NODE_IMM]
  cmp w2,w1
  ccmp x3,x4,0,EQ
  mov x0,x8
  b.EQ Lopt_field_chain
33:
  subs x8,x8,1
  b.NE 32b
  b Lopt_field_check
31:
  // Reuse checks and reads along this path up to the last call or join.
  ldr x8,[CTX,OPT_COUNT]
  ldur w9,[BCP,6]
  mov w10,0
Lopt_field_scan:
  opt_node x5,x8
  ldrb w0,[x5,NODE_OP]
  cmp w0,OP_Call
  b.EQ Lopt_field_check
  cmp w0,SSAOP_CASE
  b.NE 400f
  ldr w2,[x5,NODE_A]
  ldr x3,[x5,NODE_IMM]
  cmp w2,w1
  b.NE Lopt_field_check
  mov x0,x8
  // The outer case checked both shape and prototype. Reuse its
  // matching method slot even if the nested site has more targets.
  add x2,CTX,OPT_KEYS
  ldr x2,[x2,x8,lsl 3]
  cmp w28,OP_GetNamedChain
  b.NE 48f
  cmp x3,x4
  b.NE Lopt_field_check
  ldur x6,[BCP,18]
  cmp x6,x2
  cset w11,EQ
  b Lopt_field_chain
48:
  cmp w28,OP_GetNamedPoly
  b.NE 481f
  ldur x6,[BCP,42]
  ldr x7,[x6],8
  cbz x7,Lopt_fail
482:
  ldrh w9,[x6]
  cmp w9,OP_GetNamedChain
  b.NE 49f
  ldp x9,x10,[x6,8]
  cmp x9,x3
  ccmp x10,x2,0,EQ
  b.EQ 483f
  add x6,x6,40
  subs x7,x7,1
  b.NE 482b
  b Lopt_field_check
483:
  mov x1,x8
  mov x4,x6
  mov w0,SSAOP_CHAIN
  bl Lopt_unary
  opt_mark x0,NODE_CHECKED
  b Lopt_result
481:
  cmp x3,x4
  b.EQ Lopt_field_chain
  // A shared method can see this key at a different offset in each
  // case. Both layouts contain only ordinary writable data fields.
  cmp w28,OP_GetNamedOwn
  mov w2,OP_SetNamedOwn
  ccmp w28,w2,4,NE
  b.NE Lopt_field_check
49:
  lsr x2,x3,48
  compare_shape x2
  b.NE Lopt_field_check
  mov x9,x3
  and x2,x3,0xffffffffffff
  ldr x2,[x2]
  cbz x2,Lopt_field_check
  stp x1,x4,[sp,-16]!
  bl Lopt_key
  bl Lshape_find
  tst x4,FIELD_FIXED
  mov w2,OP_SetNamedOwn
  ccmp w28,w2,0,NE
  ldp x1,x4,[sp],16
  b.EQ Lopt_field_check
  cbz x3,Lopt_field_check
  bl Linterp_shape_offset
  mov x4,x3
  mov x1,x0
  cmp w28,OP_GetNamedPoly
  b.EQ Lopt_direct_field
  b Lopt_field_access
400:
  // A call or transition on either arm can change the shape.
  cmp w0,SSAOP_JOIN
  b.NE 401f
  ldr x2,[x5,NODE_IMM]
  tbnz x2,63,Lopt_field_check
  ldr x2,[CTX,OPT_ADDING]
  cbnz x2,Lopt_field_check
  ldr x2,[x5,NODE_IMM]
  mov x3,x8
402:
  sub x3,x3,1
  cmp x3,x2
  b.LS 403f
  opt_node x6,x3
  ldrb w6,[x6,NODE_OP]
  // A break joins after the latch. The first arm is inside the loop.
  cmp w6,SSAOP_REPEAT
  b.EQ Lopt_field_check
  cmp w6,OP_Call
  b.NE 402b
  b Lopt_field_check
403:
  cmp w0,SSAOP_JOIN
401:
  csinc w10,w10,wzr,NE
  mov w2,SSAOP_ELSE
  ccmp w0,w2,4,NE
  mov w2,SSAOP_SKIP
  ccmp w0,w2,4,NE
  b.NE 42f
  ldr x8,[x5,NODE_IMM]
  cmp x8,1
  b.LS Lopt_field_check
  b 5f
42:
  cmp w0,SSAOP_BOOL
  b.NE 45f
  ldr w2,[x5,NODE_BASE]
  cbz w2,5f
  lsr w8,w2,1
  b 5f
45:
  cmp w0,SSAOP_MEETUP
  b.EQ Lopt_field_check
  sub w2,w0,SSAOP_INNER
  cmp w2,1
  b.LS Lopt_field_check
  cmp w0,SSAOP_DYNOBJ
  b.NE 41f
  ldr w2,[x5,NODE_A]
  ldr x3,[x5,NODE_IMM]
  cmp w2,w1
  b.NE 5f
  mov x0,x8
  cmp w28,OP_GetNamedPoly
  b.EQ 49b
  cmp x3,x4
  b.EQ Lopt_field_chain
  b 5f
41:
  cmp w0,OP_SetNamedPoly
  b.EQ Lopt_field_check
  cmp w0,OP_SetNamedOwn
  b.NE 43f
  // Only the same shape and offset can alias. Forward the last
  // write if the receiver is also the same SSA value.
  cbnz w10,5f
  cmp w28,OP_GetNamedOwn
  b.NE 5f
  ldr w3,[x5,NODE_IMM]
  cmp w3,w9
  b.NE 5f
  ldr w2,[x5,NODE_A]
  opt_node x2,x2
  ldr x3,[x2,NODE_IMM]
  cmp x3,x4
  b.NE 5f
  ldr w2,[x2,NODE_A]
  ldr w0,[x5,NODE_B]
  cmp w2,w1
  b.EQ Lopt_result
  mov w10,1
  b 5f
43:
  // A second method lookup on this receiver shares the successful
  // prototype and empty dictionary checks. Its own slot is still read.
  cmp w28,OP_GetNamedChain
  mov w2,SSAOP_CHAIN
  ccmp w0,w2,0,EQ
  b.NE 44f
  ldr w2,[x5,NODE_A]
  opt_node x2,x2
  ldr w2,[x2,NODE_A]
  cmp w2,w1
  b.NE 5f
  ldr x2,[x5,NODE_IMM]
  ldr x2,[x2,16]
  ldur x3,[BCP,18]
  cmp x2,x3
  cset w11,EQ
  b 5f
44:
  cbnz w10,5f
  cmp w28,OP_GetNamedOwn
  ccmp w0,w28,0,EQ
  b.NE 5f
  ldr w2,[x5,NODE_IMM]
  cmp w2,w9
  b.NE 5f
  ldr w2,[x5,NODE_A]
  opt_node x5,x2
  ldr w2,[x5,NODE_A]
  ldr x3,[x5,NODE_IMM]
  cmp w2,w1
  ccmp x3,x4,0,EQ
  mov x0,x8
  b.EQ Lopt_result
5:
  subs x8,x8,1
  b.NE Lopt_field_scan
Lopt_field_check:
  cmp w28,OP_GetNamedPoly
  b.EQ Lopt_pick_many
  // A fresh instance has its plan's shape and no dictionary. Until
  // the first escape, a method lookup only needs its prototype.
  cmp w28,OP_GetNamedChain
  b.NE 61f
  opt_node x5,x1
  ldrb w0,[x5,NODE_OP]
  cmp w0,OP_New
  b.NE 61f
  ldr x12,[x5,NODE_IMM]
  ldr x0,[x12,56]
  ldr x2,[x12,24]
  cbz x2,61f
  ldur x3,[BCP,18]
  cmp x0,x4
  ccmp x2,x3,0,EQ
  b.NE 61f
  ldr x8,[CTX,OPT_COUNT]
62:
  cmp x8,x1
  b.LS 64f
  opt_node x5,x8
  sub x8,x8,1
  ldrb w0,[x5,NODE_OP]
  cmp w0,SSAOP_FRESH_PROTO
  b.EQ 62b
  cmp w0,SSAOP_DYNOBJ
  b.EQ 62b
  cmp w0,OP_Call
  b.EQ 61f
  sub w2,w0,SSAOP_INNER
  cmp w2,1
  b.LS 61f
  ldp w2,w3,[x5,NODE_A]
  cmp w0,SSAOP_INIT
  csel w2,wzr,w2,EQ
  ldr w0,[x5,NODE_C]
  cmp w2,w1
  ccmp w3,w1,4,NE
  ccmp w0,w1,4,NE
  b.NE 62b
  b 61f
64:
  mov w0,SSAOP_FRESH_PROTO
  mov x4,x12
  bl Lopt_unary
  mov w11,1
  b Lopt_field_chain
61:
  mov w0,SSAOP_DYNOBJ
  bl Lopt_unary
Lopt_field_chain:
  mov x1,x0
  cmp w28,OP_GetNamedChain
  b.NE 8f
  mov w0,SSAOP_CHAIN
  add x4,BCP,2
  bl Lopt_unary
  cbz w11,Lopt_result
  opt_mark x0,NODE_CHECKED
  b Lopt_result
8:
  ldur w4,[BCP,6]
Lopt_field_access:
  mov w0,w28
  cmp w0,OP_SetNamedOwn
  b.EQ 3f
  bl Lopt_unary
  bl Lopt_name
  b Lopt_result
3:
  mov x2,x24
Lopt_emit_store:
  bl Lopt_binary
  bl Lopt_name
  str x0,[CTX,OPT_STORES]
  ldr w1,[x5,NODE_A]
  opt_node x2,x1
  ldrb w3,[x2,NODE_OP]
  cmp w3,SSAOP_DYNOBJ
  b.NE 1f
  ldr w1,[x2,NODE_A]
  opt_node x2,x1
  ldrb w3,[x2,NODE_OP]
1:
  cmp w3,OP_New
  b.NE 2f
  opt_restart_keeps x1,x2,Lopt_next
2:
  str xzr,[CTX,OPT_RESTART]
  b Lopt_next

// Like the context of an inlined closure, which is a constant here.
Lopt_outer:
  ldur w4,[BCP,4]
  uxth w0,w4
  cmp w0,32
  b.HI Lopt_fail
  lsr w0,w4,16
  cmp w0,4095
  b.HS Lopt_fail
  str x4,[sp,-16]!
  ldr x4,[CTX,OPT_DESC]
  ldr x4,[x4,FNDESC_CONSTS]
  ldrh w0,[BCP,2]
  ldr x4,[x4,x0,lsl 3]
  bl Lopt_new_constant
  mov x1,x0
  ldr x4,[sp],16
  ldr x8,[CTX,OPT_ENV]
  tbz x8,1,1f
  ldr x9,[CTX,OPT_MUTABLE]
  cbz x9,Lopt_fail
1:
  mov x9,3
  orr x8,x8,x9
  str x8,[CTX,OPT_ENV]
  sub w28,w28,OP_LdaOuter-OP_LdaContext
  mov w0,OP_LdaContext
  mov w2,OP_StaContext
  b Lopt_memory
Lopt_context:
  ldur w4,[BCP,2]
  uxth w0,w4
  cmp w0,32
  b.HI Lopt_fail
  lsr w0,w4,16
  cmp w0,4095
  b.HS Lopt_fail
  mov w1,0
  ldr x9,[CTX,OPT_DEPTH]
  cbz x9,Lopt_closure_scope
  ldr x9,[CTX,OPT_NREGS]
  add x9,x9,FRAME_CALLEE/8
  ldr w1,[STA,x9,lsl 2]
  cbz w1,Lopt_fail
  opt_node x5,x1
  ldrb w0,[x5,NODE_OP]
  cmp w0,OP_ClosureIn
  b.NE Lopt_closure_scope
  cmp w28,OP_LdaContext
  b.EQ Lopt_closure_slot
  b Lopt_closure_store
Lopt_closure_scope:
  ldur w4,[BCP,2]
  ldr x8,[CTX,OPT_ENV]
  ldr x9,[CTX,OPT_DEPTH]
  cbz x9,1f
  // Different closures can capture the same cell at different depths.
  // That only matters for a value that is kept in a register.
  tbz x8,1,3f
  ldr x9,[CTX,OPT_MUTABLE]
  cbz x9,Lopt_fail
3:
  mov x9,1
  orr x8,x8,x9
  str x8,[CTX,OPT_ENV]
  ldr x9,[CTX,OPT_NREGS]
  add x9,x9,FRAME_CALLEE/8
  ldr w1,[STA,x9,lsl 2]
  cbz w1,Lopt_fail
  b 2f
1:
  cmp w28,OP_StaContext
  b.NE 2f
  tbz x8,0,4f
  ldr x9,[CTX,OPT_MUTABLE]
  cbz x9,Lopt_fail
4:
  mov x9,2
  orr x8,x8,x9
  str x8,[CTX,OPT_ENV]
2:
  mov w0,OP_LdaContext
  mov w2,OP_StaContext
  b Lopt_memory
// Read the binding of an iteration. The slot has its cell, or JS_TAG before the
// binding is initialized.
Lopt_cell:
  ldr x9,[CTX,OPT_MUTABLE]
  cbz x9,Lopt_mutate
  ldur w4,[BCP,2]
  uxth w0,w4
  cmp w0,32
  b.HI Lopt_fail
  lsr w0,w4,16
  cmp w0,4095
  b.HS Lopt_fail
  orr w4,w4,0x80000000
  mov w1,0
  ldr x9,[CTX,OPT_DEPTH]
  cbz x9,1f
  ldr x9,[CTX,OPT_NREGS]
  add x9,x9,FRAME_CALLEE/8
  ldr w1,[STA,x9,lsl 2]
  cbz w1,Lopt_fail
  opt_node x5,x1
  ldrb w0,[x5,NODE_OP]
  cmp w0,OP_ClosureIn
  b.EQ Lopt_fail
1:
  bl Lopt_known_binding
  cbnz x0,Lopt_result
  stp x1,x4,[sp,-16]!
  bl Lopt_checkpoint
  ldp x1,x4,[sp],16
  bl Lopt_scope_node
  mov w0,OP_LdaContext
  mov w3,0
  bl Lopt_node
  b Lopt_result
Lopt_global:
  ldur w4,[BCP,2]
  mov w1,0
  mov w0,OP_LdaGlobal
  mov w2,OP_StaGlobal

// Forward a field along the path. A loop-carried field gets its first
// value from the preheader and a move from the last write on the edge.
// Two receivers can alias. Do not promote the field in that case.
Lopt_memory:
  ldr x8,[CTX,OPT_MUTABLE]
  cbz x8,9f
  // A branch can change object fields without rebinding a view.
  cmp w0,OP_LdaGlobal
  b.NE 7f
  ldr x8,[CTX,OPT_BINDINGS]
  cbnz x8,9f
  cmp w28,OP_LdaGlobal
  b.NE 8f
  ldr x8,[CTX,OPT_COUNT]
71:
  opt_node x5,x8
  ldrb w6,[x5,NODE_OP]
  opt_scan_end w6,w7,81f
  cmp w6,OP_StaGlobal
  b.EQ 81f
  cmp w6,OP_LdaGlobal
  b.NE 72f
  ldr x7,[x5,NODE_IMM]
  cmp x7,x4
  b.NE 72f
  mov x0,x8
  b Lopt_result
72:
  subs x8,x8,1
  b.NE 71b
  b 81f
7:
  cmp w0,OP_LdaContext
  b.NE 8f
  ldr x8,[CTX,OPT_CONTEXT]
  cbz x8,9f
8:
  cmp w28,OP_StaGlobal
  ccmp w28,w2,4,NE
  b.NE 81f
  // Rebuild with all reads of bindings in place, including reads before
  // the first conditional store. No value can cross a call or join.
  ldr x8,[CTX,OPT_RETRY]
  cbz x8,Lopt_mutate
  b 5f
81:
  cmp w0,w28
  b.NE Lopt_fail
  // Keep the closure and full depth/slot pair at the read. A call
  // between reads may have changed the captured binding.
  cmp w28,OP_LdaContext
  b.NE 82f
  bl Lopt_known_binding
  cbnz x0,Lopt_result
82:
  stp x1,x4,[sp,-16]!
  bl Lopt_checkpoint
  ldp x1,x4,[sp],16
  mov w0,w28
  cmp w28,OP_LdaContext
  b.NE 83f
  bl Lopt_scope_node
  mov w0,w28
  mov w3,0
  bl Lopt_node
  b Lopt_result
83:
  bl Lopt_unary
  b Lopt_result
9:
  ldr x8,[CTX,OPT_COUNT]
  mov x9,0
1:
  opt_node x5,x8
  ldrb w6,[x5,NODE_OP]
  cmp w6,w0
  ccmp w6,w2,4,NE
  b.NE 4f
  ldr x7,[x5,NODE_IMM]
  cmp x7,x4
  b.NE 4f
  ldr w7,[x5,NODE_A]
  cmp w7,w1
  b.EQ 11f
  cmp w28,w0
  ccmp w6,w0,0,EQ
  b.NE Lopt_fail
  ldr x7,[CTX,OPT_MEMORY]
  cmp x7,2
  b.EQ Lopt_fail
  mov x7,1
  str x7,[CTX,OPT_MEMORY]
  b 4f
11:
  cmp w6,w0
  b.EQ 2f
  cbnz x9,4f
  ldr w9,[x5,NODE_B]
  b 4f
2:
  // Reads of this form run before the region. Any other one is in an arm of
  // an inlined function, which can be skipped.
  ldrb w6,[x5,NODE_FLAGS]
  tbz w6,0,4f
  cmp w28,w0
  b.EQ 3f
  ldr x6,[CTX,OPT_LOOP]
  cbz x6,5f
  opt_mark x8,NODE_PHI
  ssa_interval x6,x27,x8
  str w24,[x6,INTERVAL_MOVE]
  b 5f
3:
  str x8,[CTX,OPT_REUSED]
  cmp x9,0
  csel x0,x8,x9,EQ
  b Lopt_result
4:
  subs x8,x8,1
  b.NE 1b
  cmp w28,w0
  b.NE 5f
  mov x0,x9
  cbnz x0,Lopt_result
  mov w0,w28
  bl Lopt_unary
  mov w1,NODE_PRE
  strb w1,[x5,NODE_FLAGS]
  b Lopt_result
5:
  cbz x24,Lopt_fail
  mov w3,0
  cmp w28,OP_StaContext
  b.NE 51f
  ldr x8,[CTX,OPT_MUTABLE]
  cbz x8,51f
  bl Lopt_scope_node
  mov w3,w2
51:
  mov w0,w28
  mov x2,x24
  bl Lopt_node
  str xzr,[CTX,OPT_RESTART]
  b Lopt_next

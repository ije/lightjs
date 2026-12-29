// Move a method lookup through argument copies only. Each arm can then
// inline the known target and still resume at the original lookup.
Lopt_methods:
  cbz x14,Lopt_invoke
  ldr x0,[CTX,OPT_MCALL]
  cbnz x0,Lopt_invoke
  ldr x0,[CTX,OPT_RECORD]
  cbnz x0,Lopt_invoke
  ldr x0,[CTX,JIT_TRY]
  cbnz x0,Lopt_invoke
  ldrsh x10,[BCP,2]
  neg x10,x10
  sub x10,x10,3
  ldr w11,[STA,x10,lsl 2]
  ldr x12,[CTX,OPT_COUNT]
  cmp x11,x12
  b.NE Lopt_invoke
  opt_node x12,x11
  ldrb w0,[x12,NODE_OP]
  cmp w0,SSAOP_DISPATCH
  b.NE Lopt_invoke
  ldr x13,[x12,NODE_IMM]
  add x1,x13,IC_GET
  ldrh w0,[x1],4
  cmp w0,OP_Star
  b.NE Lopt_invoke
  ldrh w2,[BCP,4]
  add x3,x1,x2,lsl 3
  cmp x3,BCP
  b.NE Lopt_invoke
  add x3,STA,x10,lsl 2
  ldr w0,[x3,4]
  ldr w4,[x12,NODE_A]
  cmp w0,w4
  b.NE Lopt_invoke
  ldr x3,[CTX,OPT_NREGS]
1:
  cbz x3,2f
  sub x3,x3,1
  cmp x3,x10
  b.EQ 1b
  ldr w0,[STA,x3,lsl 2]
  cmp w0,w11
  b.EQ Lopt_invoke
  b 1b
2:
  cmp x1,BCP
  b.HS 3f
  ldrh w0,[x1]
  ldrh w2,[x1,4]
  cmp w0,OP_Ldar
  ccmp w2,OP_Star,0,EQ
  b.NE Lopt_invoke
  add x1,x1,8
  b 2b
3:
  ldr x13,[x13,40]
  ldr x14,[x13],8
  sub x0,x14,2
  cmp x0,2
  b.HI Lopt_invoke
  mov x0,56
  bl Ljit_alloc
  str x0,[CTX,OPT_MCALL]
  stp BCP,x9,[x0]
  stp x11,x4,[x0,32]
  mov x1,x13
  mov x2,x14
  bl Lopt_order_cases
  add x1,x4,x5,lsl 3
  stp x1,x4,[x0,16]
  ldr w1,[x12,NODE_SNAP]
  cbz w1,Lopt_fail
  str x1,[x0,48]
  mov w1,SSAOP_SELECT
  str x1,[x12]
  stp xzr,xzr,[x12,8]
  str xzr,[x12,24]
  mov x9,x0

Lopt_method_arm:
  // A call in the previous arm moved the position to its continuation.
  ldr x0,[x9,8]
  cbnz x0,9f
  ldr x0,[CTX,JIT_CODE]
  sub x0,BCP,x0
  str x0,[CTX,JIT_POS]
9:
  ldrh w0,[BCP]
  cmp w0,OP_Call
  b.NE Lopt_way_arm
  ldr x4,[x9,16]
  ldr x4,[x4]
  ldrh w0,[x4]
  cmp w0,OP_GetNamedChain
  b.NE Lopt_fail
  bl Lopt_chain_target
  cbz x11,Lopt_fail
  ldr x0,[x9,48]
  str x0,[CTX,OPT_RESTART]
  str x0,[CTX,OPT_SNAPSHOT]
  ldr x1,[x9,40]
  bl Lopt_case_node
  ldp x1,x2,[x9,16]
  cmp x1,x2
  b.NE 1f
  opt_mark x0,NODE_CHECKED
1:
  mov w0,SSAOP_CACHED
  bl Lopt_input
  ldrsh x10,[BCP,2]
  neg x10,x10
  sub x1,x10,3
  str w0,[STA,x1,lsl 2]
  mov x1,x0
  // Leave loops, handlers and inherited function calls out of line.
  ldr x2,[x11,FNDESC_CONSTS]
  ldr x2,[x2,CODE_HDR_HANDLERS]
  cbnz x2,Lopt_invoke
  ldr x2,[x11,FNDESC_CODE]
  ldr x3,[x11,FNDESC_CODE_END]
  sub x0,x3,x2
  cmp x0,4000
  b.HI Lopt_invoke
  ldr x12,[CTX,JIT_OPLEN]
2:
  ldrh w0,[x2],2
  cmp w0,OP_JmpLoop
  mov w5,OP_GetNamedFn
  ccmp w0,w5,4,NE
  b.EQ Lopt_invoke
  ldrb w0,[x12,x0]
  add x2,x2,x0
  cmp x2,x3
  b.LO 2b
  mov w0,SSAOP_TARGET
  mov x4,x11
  bl Lopt_unary
  b Lopt_inline

Lopt_method_end:
  ldr x1,[x9,ARM_SELECT]
  cbz x1,Lopt_only_way
  ldp x3,x4,[x9,16]
  cmp x3,x4
  sub x3,x3,8
  str x3,[x9,16]
  ldr x1,[x9,32]
  csneg x4,xzr,x1,EQ
  mov x2,x24
  mov w0,SSAOP_EDGE
  bl Lopt_binary
  cbnz x4,Lopt_method_arm
  str xzr,[CTX,OPT_MCALL]
  str xzr,[CTX,OPT_RESTART]
  ldr x24,[x9,32]
  mov w0,SSAOP_JOIN
  neg x4,x24
  bl Lopt_input
  b Lopt_way_result

// A read before the fork survives both arms of a pure conditional.
Lopt_before_join:
  ldr x2,[x5,NODE_IMM]
  cbz x2,2f
  cmp x2,x8
  b.HS 2f
1:
  sub x8,x8,1
  cmp x8,x2
  b.LS 3f
  opt_node x5,x8
  ldrb w3,[x5,NODE_OP]
  cmp w3,OP_Call
  b.EQ 2f
  cmp w3,SSAOP_REPEAT
  b.EQ 2f
  cmp w3,OP_SetNamedOwn
  b.EQ 2f
  cmp w3,OP_SetNamedPoly
  b.NE 1b
2:
  mov x8,1
3:
  ret

// A method call has one path per cached receiver. Guard the prototype
// slots in the preheader, then select by kind and prototype.
Lopt_pick:
  bl Lopt_fresh_field
  cbnz w0,Lopt_result
  // A preceding method guard can determine the exact field offset.
  ldr x0,[CTX,OPT_MUTABLE]
  cbnz x0,Lopt_dynamic
  bl Lopt_checkpoint
  bl Lopt_operand
  mov x1,x0
Lopt_pick_many:
  ldr x14,[CTX,OPT_DESC]
  ldr x14,[x14,FNDESC_CONSTS]
  ldrh w2,[BCP,4]
  ldr x14,[x14,x2,lsl 3]
  add x15,CTX,OPT_KEYS
  // A store to a disjoint shape cannot change an earlier load.
  mov x17,0
  ldr x8,[CTX,OPT_COUNT]
  ldr x9,[CTX,OPT_BRANCH]
  cbz x9,8f
  ldr x8,[CTX,OPT_RESULT]
8:
  opt_node x5,x8
  ldrb w0,[x5,NODE_OP]
  cmp w0,SSAOP_JOIN
  b.NE 84f
  bl Lopt_before_join
  b 81f
84:
  opt_scan_end w0,w2,7f
  cmp w0,OP_SetNamedOwn
  b.NE 85f
  ldr w2,[x5,NODE_A]
  opt_node x2,x2
  ldrb w3,[x2,NODE_OP]
  cmp w3,SSAOP_DYNOBJ
  mov w0,SSAOP_CASE
  ccmp w3,w0,4,NE
  mov w0,SSAOP_OBJECT
  ccmp w3,w0,4,NE
  b.NE 7f
  ldr x2,[x2,NODE_IMM]
  cbz x2,7f
  cmp x17,0
  ccmp x17,x2,4,NE
  b.NE 7f
  mov x17,x2
  b 81f
85:
  cmp w0,OP_SetNamedPoly
  b.EQ 7f
  ldr w2,[x5,NODE_A]
  cmp w0,OP_GetNamedOwn
  b.NE 82f
  opt_node x2,x2
  ldrb w0,[x2,NODE_OP]
  cmp w0,SSAOP_SHAPES
  b.NE 81f
  cbz x17,86f
  ldr x6,[x2,NODE_IMM]
  ldr x7,[x6]
87:
  ldr x3,[x6,16]
  cmp x3,x17
  b.EQ 81f
  add x6,x6,40
  subs x7,x7,1
  b.NE 87b
86:
  ldr w2,[x2,NODE_A]
  b 83f
82:
  cbnz x17,81f
  cmp w0,SSAOP_PICK
  mov w3,SSAOP_DISPATCH
  ccmp w0,w3,4,NE
  b.NE 81f
83:
  ldr x3,[x15,x8,lsl 3]
  cmp w2,w1
  ccmp x3,x14,0,EQ
  mov x0,x8
  b.EQ Lopt_result
81:
  subs x8,x8,1
  b.NE 8b
7:
  ldur x4,[BCP,42]
  ldr x2,[x4]
  add x9,x4,IC_POLY_TRIED
  bl Lopt_consume_site
  // Sibling constructors often keep the same prefix of data fields.
  // A shape guard also selects the storage for all shared slots.
  mov x8,0
  add x9,x4,8
  mov x10,x2
  bl Ljit_common_slot
  cbz w11,61f
  tbnz w11,3,6f
  mov w10,w12
  mov w16,w11
  ldr x8,[CTX,OPT_COUNT]
  ldr x9,[CTX,OPT_BRANCH]
  cbz x9,2f
  ldr x8,[CTX,OPT_RESULT]
2:
  opt_node x5,x8
  ldrb w0,[x5,NODE_OP]
  cmp w0,SSAOP_JOIN
  b.NE 21f
  bl Lopt_before_join
  b 4f
21:
  opt_scan_end w0,w2,5f
  cmp w0,OP_SetNamedPoly
  b.EQ 5f
  cmp w0,SSAOP_SHAPES
  b.NE 4f
  ldr w0,[x5,NODE_A]
  cmp w0,w1
  b.NE 4f
  ldr x11,[x5,NODE_IMM]
  ldr x12,[x11]
  ldr x13,[x4]
  cmp x12,x13
  b.NE 4f
  mov x13,x4
3:
  ldr x2,[x11,16]
  ldr x3,[x13,16]
  cmp x2,x3
  b.NE 4f
  add x11,x11,40
  add x13,x13,40
  subs x12,x12,1
  b.NE 3b
  mov x0,x8
  b 51f
4:
  subs x8,x8,1
  b.NE 2b
5:
  mov w0,SSAOP_SHAPES
  bl Lopt_unary
  str x16,[x15,x0,lsl 3]
51:
  mov x1,x0
  mov w4,w10
  mov w0,OP_GetNamedOwn
  b 62f
6:
  mov w0,SSAOP_PICK
  b 62f
61:
  ldr x0,[CTX,OPT_MUTABLE]
  cbz x0,Lopt_fail
  mov w0,SSAOP_DISPATCH
  add x4,BCP,2
62:
  bl Lopt_unary
  str x14,[x15,x0,lsl 3]
  b Lopt_result

Lopt_poly:
  ldr x0,[CTX,OPT_MUTABLE]
  cbz x0,5f
  // A mutable loop can inline small getters too. Check the selected
  // method at the call site, since a previous call may have changed it.
  mov x0,BCP
  bl Lopt_excluded
  b.EQ Lopt_pick
  ldr x0,[CTX,OPT_DIAMOND]
  cbnz x0,Lopt_pick
  add x9,BCP,2+IC_GET
  ldrh w0,[x9]
  cmp w0,OP_Star
  b.NE Lopt_pick
  ldrh w0,[x9,4]
  cmp w0,OP_Call
  b.NE Lopt_pick
  ldrh w0,[x9,8]
  cbnz w0,Lopt_pick
  ldur x4,[BCP,42]
  ldr x9,[x4],8
  ldr x12,[CTX,JIT_OPLEN]
1:
  ldrh w0,[x4]
  cmp w0,OP_GetNamedChain
  b.NE Lopt_pick
  bl Lopt_chain_target
  cbz x11,Lopt_pick
  ldr x0,[x11,FNDESC_NPARAMS]
  cbnz x0,Lopt_pick
  ldr x10,[x11,FNDESC_CODE]
  ldr x11,[x11,FNDESC_CODE_END]
  sub x0,x11,x10
  cmp x0,384
  b.HI Lopt_pick
2:
  ldrh w0,[x10],2
  cmp w0,OP_GetNamedOwn
  b.EQ 3f
  cmp w0,OP_GetNamedOutline
  b.EQ 3f
  cmp w0,OP_GetNamedPoly
  b.EQ 3f
  cmp w0,OP_Return
  b.EQ 3f
  cmp w0,OP_StaGlobal
  b.EQ Lopt_pick
  cmp w0,OP_JmpIfFalse
  b.HI Lopt_pick
3:
  ldrb w0,[x12,x0]
  add x10,x10,x0
  cmp x10,x11
  b.LO 2b
  add x4,x4,40
  subs x9,x9,1
  b.NE 1b
  b 6f
5:
  ldur x4,[BCP,42]
  ldrh w0,[x4,8]
  cmp w0,OP_GetNamedOwn
  mov w1,OP_GetNamedOutline
  ccmp w0,w1,4,NE
  b.EQ Lopt_pick
  ldr x0,[CTX,OPT_MEMORY]
  cmp x0,2
  b.EQ Lopt_fail
  mov x0,1
  str x0,[CTX,OPT_MEMORY]
6:
  bl Lopt_checkpoint
  ldr x0,[CTX,OPT_RESTART]
  str x0,[CTX,OPT_BEGIN]
  bl Lopt_operand
  str x0,[CTX,OPT_RECV]
  ldur x1,[BCP,42]
  ldr x2,[x1],8
  sub x3,x2,2
  cmp x3,2
  b.HI Lopt_fail
  add x9,x1,IC_POLY_TRIED-8
  bl Lopt_consume_site
  bl Lopt_order_cases
  str x1,[CTX,OPT_RECORD]
  str x2,[CTX,OPT_LEFT]
  add x9,BCP,2+IC_GET
  ldrh w0,[x9]
  cmp w0,OP_Star
  b.NE Lopt_fail
  ldrh w0,[x9,4]
  cmp w0,OP_Call
  b.NE Lopt_mutate
  ldrh w0,[x9,8]
  cbnz w0,Lopt_mutate
  ldrsh x0,[x9,6]
  ldrsh x1,[x9,2]
  add x2,x0,2
  cmp x1,x2
  b.NE Lopt_fail
  ldrsh x1,[BCP,2]
  add x2,x0,1
  cmp x1,x2
  b.NE Lopt_fail
  // Reuse the last dispatch only on the same unconditional path.
  ldrh w10,[BCP,4]
  add BCP,x9,4
  ldr w1,[CTX,OPT_GETTER]
  str wzr,[CTX,OPT_GETTER]
  .irp state,OPT_DEPTH,OPT_ARMS,OPT_DIAMOND,OPT_BRANCH,OPT_MCALL,OPT_FILTER_PC
    ldr x0,[CTX,\state]
    cbnz x0,8f
  .endr
  add w10,w10,1
  str w10,[CTX,OPT_GETTER]
  cmp w1,w10
  b.NE 8f
  ldr x11,[CTX,OPT_POLY]
  cbz x11,8f
  ldr w12,[CTX,OPT_GETTER+4]
  ldr x13,[CTX,OPT_COUNT]
  cmp x12,x13
  ccmp x12,x11,4,LS
  b.LS 8f
  // Between reads allow ordinary stores to a single, stable shape.
  mov x14,0
71:
  cmp x13,x12
  b.EQ 74f
  opt_node x0,x13
  sub x13,x13,1
  ldrb w1,[x0,NODE_OP]
  cmp w1,OP_SetNamedOwn
  b.NE 73f
  ldr w2,[x0,NODE_A]
  opt_node x2,x2
  ldrb w1,[x2,NODE_OP]
  cmp w1,SSAOP_DYNOBJ
  b.NE 8f
  ldr x1,[x2,NODE_IMM]
  cbz x14,72f
  cmp x1,x14
  b.NE 8f
72:
  mov x14,x1
  b 71b
73:
  .irp op,SSAOP_BOOL,SSAOP_CONST,SSAOP_CASE,SSAOP_CACHED,SSAOP_TARGET,SSAOP_DYNOBJ,SSAOP_THIS,SSAOP_EDGE,SSAOP_JOIN,SSAOP_SELECT
    cmp w1,\op
    b.EQ 71b
  .endr
  .irp op,SSAOP_CHAIN,SSAOP_COND,SSAOP_LEAVE,SSAOP_ELSE,OP_LdaGlobal,OP_GetNamedOwn,OP_GetNamedSame,OP_Not
    cmp w1,\op
    b.EQ 71b
  .endr
  sub w1,w1,OP_Add
  cmp w1,OP_TestSne-OP_Add
  b.LS 71b
  b 8f
74:
  // Every arm must be a pure getter. Its field reads must use
  // fresh guards, independent of the intervening stores.
  cmp x12,x11
  b.LS 76f
  opt_node x0,x12
  sub x12,x12,1
  ldrb w1,[x0,NODE_OP]
  cmp w1,SSAOP_CASE
  b.NE 78f
  ldr w2,[x0,NODE_A]
  ldr w3,[CTX,OPT_RECV]
  cmp w2,w3
  b.NE 8f
  b 75f
78:
  .irp arg,NODE_A,NODE_B,NODE_C
    ldr w2,[x0,\arg]
    cbz w2,77f
    cmp w2,w11
    b.LO 8f
77:
  .endr
  .irp op,SSAOP_CACHED,SSAOP_TARGET,SSAOP_EDGE,SSAOP_JOIN,SSAOP_SELECT,OP_LdaGlobal,OP_GetNamedOwn
    cmp w1,\op
    b.EQ 74b
  .endr
  cmp w1,SSAOP_DYNOBJ
  b.NE 8f
75:
  ldr x2,[x0,NODE_IMM]
  cmp x2,x14
  b.NE 74b
  b 8f
76:
  str xzr,[CTX,OPT_RECORD]
  str xzr,[CTX,OPT_RESTART]
  mov x24,x11
  b Lopt_next
8:
  mov w0,SSAOP_SELECT
  mov x4,0
  bl Lopt_input
  str x0,[CTX,OPT_POLY]
  str x0,[CTX,OPT_RESULT]
  b Lopt_case
Lopt_order_cases:
  // Order branch targets without moving the records used by native code.
  add x4,CTX,0x3000
  add x4,x4,OPT_CASES-0x3000
  mov x5,0
10:
  ldrh w6,[x1,2]
  mov x7,x5
11:
  cbz x7,12f
  sub x8,x7,1
  ldr x9,[x4,x8,lsl 3]
  ldrh w10,[x9,2]
  cmp w10,w6
  b.LO 12f
  str x9,[x4,x7,lsl 3]
  mov x7,x8
  b 11b
12:
  str x1,[x4,x7,lsl 3]
  add x1,x1,40
  add x5,x5,1
  cmp x5,x2
  b.LO 10b
  sub x5,x5,1
  ldr x1,[x4,x5,lsl 3]
  ret

// Only embed a local descriptor. The code must keep a function made by eval.
// In: x4 = GetNamedChain record. Lopt_function_target takes a function in x0
// Out: x11 = descriptor or 0
// Clobbers: x0-x2
Lopt_chain_target:
  ldr w0,[x4,4]
  ldr w1,[S,MEMBER_EPOCH]
  cmp w0,w1
  b.NE 1f
  ldr x0,[x4,32]
  ldr x0,[x0]
  ldr x0,[x0]
Lopt_function_target:
  mov x1,FnTag
  eor x0,x0,x1
  sub x1,x0,S
  mov x2,SCRIPT_BYTES
  cmp x1,x2
  b.HS 1f
  ldr x11,[x0,8]
  sub x1,x11,S
  cmp x1,x2
  b.HS 1f
  ldr x1,[x11,ENTRY_PC]
  ldr x2,[CTX,JIT_ENTER]
  cmp x1,x2
  b.NE 1f
  ldr x1,[S,POOL_START]
  cmp x11,x1
  b.LO 2f
  stp x3,x4,[sp,-48]!
  stp x5,x6,[sp,16]
  str x30,[sp,32]
  orr x0,x0,FnTag
  ldr x3,[CTX,JIT_NDEPS]
  bl Ljit_pin_function
  ldr x30,[sp,32]
  ldp x5,x6,[sp,16]
  ldp x3,x4,[sp],48
  cbnz x0,2f
1:
  mov x11,0
2:
  ret
// Keep the shape in the same field as a normal object guard.
Lopt_case_node:
  str x30,[sp,-16]!
  mov w0,SSAOP_CASE
  bl Lopt_unary
  ldp x1,x2,[x4,8]
  str x1,[x5,NODE_IMM]
  add x1,CTX,OPT_KEYS
  str x2,[x1,x0,lsl 3]
  ldr x30,[sp],16
  ret
Lopt_case:
  ldr x0,[CTX,OPT_BEGIN]
  str x0,[CTX,OPT_RESTART]
  ldr x4,[CTX,OPT_RECORD]
  ldrh w0,[x4]
  cmp w0,OP_GetNamedChain
  b.NE Lopt_fail
  bl Lopt_chain_target
  cbz x11,Lopt_fail
  ldr x0,[CTX,OPT_RESTART]
  str x0,[CTX,OPT_SNAPSHOT]
  ldr x1,[CTX,OPT_RECV]
  ldr x4,[CTX,OPT_RECORD]
  bl Lopt_case_node
  str x0,[CTX,OPT_RAW]
  ldr x1,[CTX,OPT_LEFT]
  cmp x1,1
  b.NE 1f
  mov w1,NODE_CHECKED
  strb w1,[x5,NODE_FLAGS]
1:
  ldr x9,[CTX,OPT_MUTABLE]
  cmp x9,0
  cset w9,EQ
  cbz w9,2f
  str xzr,[CTX,OPT_SNAPSHOT]
2:
  mov w0,SSAOP_CACHED
  ldr x4,[CTX,OPT_RECORD]
  bl Lopt_input
  strb w9,[x5,NODE_FLAGS]
  ldrsh x10,[BCP,2]
  neg x10,x10
  sub x1,x10,3
  str w0,[STA,x1,lsl 2]
  mov x1,x0
  mov w0,SSAOP_TARGET
  mov x4,x11
  bl Lopt_unary
  strb w9,[x5,NODE_FLAGS]
  b Lopt_inline

Lopt_edge:
  mov w0,SSAOP_EDGE
  ldr x1,[CTX,OPT_POLY]
  mov x2,x24
  ldr x4,[CTX,OPT_LEFT]
  sub x4,x4,1
  str x4,[CTX,OPT_LEFT]
  bl Lopt_binary
  cbz x4,1f
  add x0,CTX,0x3000
  add x0,x0,OPT_CASES-8-0x3000
  ldr x0,[x0,x4,lsl 3]
  str x0,[CTX,OPT_RECORD]
  b Lopt_case
1:
  str xzr,[CTX,OPT_RECORD]
  str xzr,[CTX,OPT_RESTART]
  mov w0,SSAOP_JOIN
  bl Lopt_input
  str w0,[CTX,OPT_GETTER+4]
  ldr x24,[CTX,OPT_POLY]
  b Lopt_next

// A second method on this receiver shares the outer kind and prototype
// test. Only the contents of its own cache need a separate guard.
Lopt_case_method:
  bl Lopt_operand
  ldr x1,[CTX,OPT_RECV]
  cmp x0,x1
  b.NE Lopt_fail
  add x4,BCP,2
  ldp x0,x1,[x4,8]
  ldp x2,x3,[x9,8]
  cmp x0,x2
  ccmp x1,x3,0,EQ
  b.NE Lopt_fail
  mov w0,SSAOP_CACHED
  bl Lopt_input
  mov w1,NODE_PRE|NODE_CHECKED
  strb w1,[x5,NODE_FLAGS]
  b Lopt_result

// A dictionary property can only be written by a generic store or a call.
// A cache hit on an own global data property is safe to hoist in a
// region without calls. The generated guard checks the name and epoch.
Lopt_late:
  ldr x0,[CTX,OPT_MUTABLE]
  cbz x0,1f
  bl Lopt_checkpoint
1:
  ldr x0,[CTX,OPT_DESC]
  ldr x0,[x0,FNDESC_CONSTS]
  ldrh w1,[BCP,2]
  ldr x0,[x0,x1,lsl 3]
  ldr x1,[x0]
  cbnz x1,Lopt_fail
  // Delete and dynamic references use this instruction too.
  ldr x1,[x0,32]
  tst x1,-1-STRICT_FN
  b.NE Lopt_fail
  ldr x4,[x0,16]
  bl Ljit_undefined
  b.NE 3f
  mov x0,1
  str x0,[CTX,OPT_UNDEFINED]
  mov x4,JS_TAG
  b Lopt_folded
3:
  mov w0,OP_LdaLate
  bl Lopt_input
  ldr x1,[CTX,OPT_MUTABLE]
  cbnz x1,Lopt_result
  mov w1,NODE_PRE
  strb w1,[x5,NODE_FLAGS]
  b Lopt_result

// Carry one numeric dictionary value around the loop. The read and
// write must already agree on the receiver and live value slot.
Lopt_dict_store:
  cbz x24,Lopt_fail
  ldr x0,[CTX,OPT_BRANCH]
  cbnz x0,Lopt_fail
  bl Lopt_setter
  cbnz x0,Lopt_set_accessor
  ldr x8,[CTX,OPT_DICTIONARY]
  cmp x8,0
  b.LE Lopt_invoke
  bl Lopt_operand
  opt_node x5,x8
  ldr w1,[x5,NODE_A]
  cmp w0,w1
  b.NE Lopt_fail
  ldr x4,[x5,NODE_IMM]
  ldp x0,x2,[x4,8]
  ldur x1,[BCP,10]
  cmp x0,0
  ccmp x2,x1,0,EQ
  b.NE Lopt_fail
  ldr x4,[x4,24]
  ldur x0,[BCP,18]
  add x0,x0,16
  cmp x0,x4
  ldur x0,[BCP,26]
  ldr x1,[S,MEMBER_EPOCH]
  ccmp x0,x1,0,EQ
  b.NE Lopt_fail
  opt_mark x8,NODE_PHI|NODE_NUM
  ssa_interval x0,x27,x8
  str w24,[x0,INTERVAL_MOVE]
  neg x0,x8
  str x0,[CTX,OPT_DICTIONARY]
  mov x1,x8
  mov x2,x24
  mov w0,OP_SetNamed
  bl Lopt_binary
  str xzr,[CTX,OPT_RESTART]
  b Lopt_next

// Access a private field. With a layout, it is an ordinary field once the name
// is known to be that of the site. In a record, the check stays at the read,
// because a call can replace the record of any object.
Lopt_private:
  cbz x24,Lopt_fail
  ldr x9,[BCP,2+PRIVATE_SITE_KIND]
  tbnz x9,0,Lopt_fail
  ldr x0,[CTX,OPT_MUTABLE]
  cbz x9,4f
  mov x1,x24
  cmp w28,OP_SetPrivate
  b.NE 1f
  ldrsh x0,[BCP,4]
  bl Lopt_slot
  mov x1,x0
1:
  ldur x4,[BCP,2+PRIVATE_SITE_NAME]
  ldr x8,[CTX,OPT_MUTABLE]
  cbnz x8,11f
  // Without calls and other effects, the name is checked before the loop.
  ldrh w0,[BCP,2+PRIVATE_SITE_RECORD]
  cbnz w0,Lopt_mutate
  opt_node x5,x1
  ldrb w0,[x5,NODE_FLAGS]
  and w0,w0,NODE_PRE|NODE_PHI
  cmp w0,NODE_PRE
  b.NE Lopt_mutate
  mov w0,SSAOP_TARGET
  bl Lopt_receiver
  b 5f
11:
  ldr x8,[CTX,OPT_COUNT]
2:
  cbz x8,3f
  opt_node x5,x8
  ldrb w2,[x5,NODE_OP]
  opt_scan_end w2,w3,3f
  sub x8,x8,1
  cmp w2,SSAOP_TARGET
  b.NE 2b
  ldr w2,[x5,NODE_A]
  ldr x3,[x5,NODE_IMM]
  cmp w2,w1
  ccmp x3,x4,0,EQ
  b.NE 2b
  b 5f
3:
  stp x1,x4,[sp,-16]!
  bl Lopt_checkpoint
  ldp x1,x4,[sp],16
  mov w0,SSAOP_TARGET
  bl Lopt_unary
5:
  cmp w28,OP_GetPrivate
  mov w28,OP_GetNamedOwn
  mov w0,OP_SetNamedOwn
  csel w28,w28,w0,EQ
  b Lopt_field
4:
  cmp w28,OP_SetPrivate
  b.EQ Lopt_fail
  ldrh w4,[BCP,2+PRIVATE_SITE_RECORD]
  cbz w4,Lopt_fail
  tbnz w4,0,Lopt_fail
  cbz x0,Lopt_mutate
  bl Lopt_checkpoint
  bl Lopt_operand
  mov x1,x0
  mov x2,x24
  ldrh w4,[BCP,2+PRIVATE_SITE_RECORD]
  mov w0,w28
  bl Lopt_binary
  b Lopt_result
// x24 = table of the class of the receiver. Its entries never change.
Lopt_private_method:
  mov x1,x24
  ldur x3,[BCP,2+PRIVATE_SITE_NAME]
  and x3,x3,0x7ffffffffff8
  ldr x4,[x3,SYMBOL_METHOD]
  mov w0,OP_GetNamedOwn
  bl Lopt_unary
  add x2,CTX,OPT_KEYS
  ldur x3,[BCP,2+PRIVATE_SITE_NAME]
  str x3,[x2,x0,lsl 3]
  mov x24,x0
  b Lopt_advance_bytecode

Lopt_same:
  ldr x0,[CTX,OPT_DICTIONARY]
  cmp x0,0
  b.LT Lopt_fail
  ldr x0,[CTX,OPT_MUTABLE]
  ldr x1,[CTX,OPT_DIAMOND]
  cmp w28,OP_GetNamedStr
  csel x0,x1,x0,EQ
  cbz x0,1f
  bl Lopt_checkpoint
  bl Lopt_operand
  mov x1,x0
  mov x10,1
  b 11f
1:
  bl Lopt_operand
  mov x1,x0
  opt_node x5,x1
  ldrb w0,[x5,NODE_FLAGS]
  and w0,w0,NODE_PRE|NODE_PHI
  cmp w0,NODE_PRE
  b.EQ 10f
  // A fresh array needs a guard at the lookup, after allocation.
  cmp w28,OP_GetNamedArray
  b.EQ Lopt_mutate
  b Lopt_fail
10:
  mov x10,0
11:
  cmp w28,OP_GetNamedSame
  b.NE 3f
  // Share guarded namespace reads across callers and inlinees.
  // In the body, stop at a join or a possible write.
  ldr x8,[CTX,OPT_DESC]
  ldr x8,[x8,FNDESC_CONSTS]
  ldrh w9,[BCP,4]
  ldr x8,[x8,x9,lsl 3]
  add x9,CTX,OPT_KEYS
  ldr x0,[CTX,OPT_COUNT]
2:
  opt_node x5,x0
  ldrb w6,[x5,NODE_OP]
  cbz x10,22f
  opt_scan_end w6,w7,3f
  cmp w6,OP_StaGlobal
  b.EQ 3f
  cmp w6,OP_StaContext
  b.EQ 3f
  ldr x7,[CTX,OPT_STORES]
  cmp x0,x7
  b.LS 3f
22:
  cmp w6,OP_GetNamedSame
  b.NE 21f
  ldrb w6,[x5,NODE_FLAGS]
  eor w6,w6,w10
  tbz w6,0,21f
  ldr w6,[x5,NODE_A]
  ldr x7,[x9,x0,lsl 3]
  cmp w6,w1
  ccmp x7,x8,0,EQ
  b.EQ Lopt_result
21:
  subs x0,x0,1
  b.NE 2b
3:
  mov w0,w28
  add x4,BCP,2
  bl Lopt_unary
  cmp w28,OP_GetNamedSame
  b.NE 4f
  str x8,[x9,x0,lsl 3]
  cbnz x10,Lopt_result
  ldr x1,[CTX,OPT_LOOP]
  cbz x1,4f
  str x0,[CTX,OPT_DICTIONARY]
4:
  cbnz x10,Lopt_result
  mov w1,NODE_PRE
  strb w1,[x5,NODE_FLAGS]
  b Lopt_result

Lopt_method:
  cmp w28,OP_GetNamedChain
  b.NE 2f
  bl Lopt_fresh_absent
  cbnz x0,Lopt_result
2:
  ldr x0,[CTX,OPT_MUTABLE]
  cbz x0,1f
  cmp w28,OP_GetNamedChain
  b.NE Lopt_fail
  b Lopt_dynamic
1:
  bl Lopt_finds_setter
  b.EQ 12f
  ldr x0,[CTX,OPT_MEMORY]
  cmp x0,2
  b.EQ Lopt_fail
  mov x0,1
  str x0,[CTX,OPT_MEMORY]
12:
  bl Lopt_operand
  mov x1,x0
  opt_node x5,x1
  ldrb w0,[x5,NODE_FLAGS]
  and w0,w0,NODE_PRE|NODE_PHI
  cmp w0,NODE_PRE
  b.NE Lopt_mutate
  mov w0,SSAOP_OBJECT
  ldur x4,[BCP,10]
  bl Lopt_receiver
  mov x1,x0
  mov w0,w28
  add x4,BCP,2
  bl Lopt_unary
  mov w1,NODE_PRE
  strb w1,[x5,NODE_FLAGS]
  b Lopt_result

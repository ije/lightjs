// Captured bindings, closures and their contexts.

// Marks an OP_LdaContext whose slot points to the cell of an iteration.
// The bit is above the slot in the upper half of NODE_IMM.
#define CONTEXT_CELL_BIT 31

// Step from node x5 with opcode w6 at id x9 to an earlier id on every path to
// it. The caller subtracts one. Zero ends the walk. Clobbers w7 and flags.
.macro opt_dominator
  .irp op,SSAOP_JOIN,SSAOP_ELSE,SSAOP_SKIP,SSAOP_REPEAT
    cmp w6,\op
    b.EQ 981f
  .endr
  cmp w6,SSAOP_MEETUP
  mov w7,SSAOP_CASE
  ccmp w6,w7,4,NE
  b.EQ 982f
  cmp w6,SSAOP_BOOL
  b.NE 983f
  ldr w7,[x5,NODE_BASE]
  cbz w7,983f
  lsr w9,w7,1
  b 983f
981:
  ldr x9,[x5,NODE_IMM]
  cmp x9,1
  b.GE 983f
982:
  mov x9,1
983:
.endm

// In:  w1 = inlined closure or 0 for the frame, w4 = depth and slot
// Out: x2 = id of the context that holds the binding
// Preserves: x1, x4. Clobbers: x0, x3, x5-x12 and flags
Lopt_scope_node:
  uxth w8,w4
  mov w2,0
  mov w10,-1
  ldr x9,[CTX,OPT_COUNT]
1:
  opt_node x5,x9
  ldrb w6,[x5,NODE_OP]
  cmp w6,OP_PushContext
  b.NE 2f
  cbnz w1,3f
  mov w11,0
  b 21f
2:
  cmp w6,SSAOP_SCOPE
  b.NE 3f
  ldr w7,[x5,NODE_A]
  cmp w7,w1
  b.NE 4f
  ldrh w11,[x5,NODE_IMM]
21:
  // Remember the nearest enclosing context to shorten the walk.
  cmp w11,w8
  b.HI 4f
  cmp w11,w10
  csel w2,w9,w2,GT
  csel w10,w11,w10,GT
  cmp w11,w8
  b.NE 4f
  ret
3:
  opt_dominator
4:
  subs x9,x9,1
  b.NE 1b
  stp x30,x4,[sp,-32]!
  str x1,[sp,16]
  sub w9,w8,w10
  cmp w2,0
  csel w9,w9,w8,NE
  orr w4,w8,w9,lsl 16
  mov w0,SSAOP_SCOPE
  mov w3,0
  bl Lopt_node
  str wzr,[x5,NODE_SNAP]
  // A context never changes in a loop region.
  ldr x1,[CTX,OPT_LOOP]
  cbz x1,5f
  ldr w1,[x5,NODE_A]
  cbnz w1,5f
  mov w1,NODE_PRE
  strb w1,[x5,NODE_FLAGS]
5:
  mov x2,x0
  ldr x1,[sp,16]
  ldp x30,x4,[sp],32
  ret

// Read what a node would give now: a constant, a global, an inherited property
// that a site has cached or a captured binding. The code can only use it as a guess.
// In:  w0 = id
// Out: x0 = value or 0
// Clobbers: x1-x9, x11, x13-x17 and flags
Lopt_value_now:
  opt_node x5,x0
  ldrb w1,[x5,NODE_OP]
  ldr x4,[x5,NODE_IMM]
  cmp w1,SSAOP_CONST
  b.EQ 3f
  cmp w1,OP_LdaGlobal
  b.EQ 2f
  .irp op,SSAOP_CHAIN,OP_GetNamedChain,OP_GetNamedOne,OP_GetNamedKind
    cmp w1,\op
    b.EQ 1f
  .endr
  b Lopt_bound_now
1:
  ldr w0,[x4,4]
  ldr w1,[S,MEMBER_EPOCH]
  cmp w0,w1
  b.NE 4f
  ldr x0,[x4,32]
  ldr x0,[x0]
  ldr x0,[x0]
  ret
2:
  ldr x0,[CTX,JIT_SP]
  ldr x0,[x0]
  ldr x0,[x0,x4,lsl 3]
  ret
3:
  mov x0,x4
  ret
4:
  mov x0,0
  ret

// Read the current value of a captured binding through the closure that was
// last constructed or read. The code can only use it as a guess.
// In:  w0 = id
// Out: x0 = value or 0
// Clobbers: x1-x9, x11, x13-x17 and flags
Lopt_bound_now:
  opt_node x5,x0
  ldrb w1,[x5,NODE_OP]
  cmp w1,OP_LdaContext
  b.NE 8f
  ldr x4,[x5,NODE_IMM]
  ldr w0,[x5,NODE_A]
  stp x30,x4,[sp,-32]!
  ldr x8,[CTX,OPT_COUNT]
  cbz w0,3f
  // The closure of an inlined body must still have the inlined code.
  mov w9,w0
1:
  opt_node x5,x8
  ldrb w1,[x5,NODE_OP]
  ldr w2,[x5,NODE_A]
  cmp w1,SSAOP_TARGET
  ccmp w2,w9,0,EQ
  b.EQ 2f
  subs x8,x8,1
  b.NE 1b
  b 7f
2:
  ldr x1,[x5,NODE_IMM]
  str x1,[sp,16]
  bl Lopt_value_now
  b 5f
3:
  // Contexts of blocks would change the depth of a binding.
  opt_node x5,x8
  ldrb w1,[x5,NODE_OP]
  cmp w1,OP_PushContext
  b.EQ 7f
  subs x8,x8,1
  b.NE 3b
  ldr x11,[CTX,JIT_DESC]
  str x11,[sp,16]
  bl Lopt_constructor
  cmp x0,0
  csel x0,x1,xzr,NE
5:
  mov x1,FnTag
  eor x0,x0,x1
  sub x1,x0,S
  mov x2,SCRIPT_BYTES
  cmp x1,x2
  b.HS 7f
  ldr x1,[x0,8]
  ldr x2,[sp,16]
  cmp x1,x2
  b.NE 7f
  ldp x30,x4,[sp],32
  ldr x0,[x0,32]
  uxth w1,w4
  cbz w1,62f
61:
  ldr x0,[x0]
  subs w1,w1,1
  b.NE 61b
62:
  ubfx w1,w4,16,CONTEXT_CELL_BIT-16
  add x0,x0,x1,lsl 3
  ldr x0,[x0,8]
  tbz w4,CONTEXT_CELL_BIT,63f
  cmp x0,JS_TAG
  b.EQ 8f
  ldr x0,[x0]
63:
  ret
7:
  ldr x30,[sp],32
8:
  mov x0,0
  ret

// Find the value of a binding since the last call or write to an alias.
// In:  w1 = inlined closure or 0 for the frame, w4 = depth and slot
// Out: x0 = id or 0
// Preserves: x1, x4. Clobbers: x2, x3, x5-x10 and flags
Lopt_known_binding:
  ldr x9,[CTX,OPT_COUNT]
  mov x10,0
1:
  opt_node x5,x9
  ldrb w6,[x5,NODE_OP]
  .irp op,OP_Call,OP_PushContext,OP_StaIn,SSAOP_LABEL,SSAOP_INNER,SSAOP_REPEAT
    cmp w6,\op
    b.EQ 9f
  .endr
  cmp w6,OP_LdaContext
  mov w0,OP_StaContext
  ccmp w6,w0,4,NE
  b.NE 3f
  ldr w2,[x5,NODE_A]
  ldr x3,[x5,NODE_IMM]
  cmp w2,w1
  ccmp x3,x4,0,EQ
  b.EQ 2f
  // Another closure can reach the same context at a different depth.
  cmp w6,OP_StaContext
  ccmp w2,w1,4,EQ
  b.NE 9f
  b 4f
2:
  cbnz x10,21f
  ldr w0,[x5,NODE_B]
  cmp w6,OP_StaContext
  csel w0,w0,w9,EQ
  ret
21:
  // Only one arm has read or written the binding.
  cmp w6,OP_StaContext
  b.EQ 9f
  b 4f
3:
  cbnz x10,4f
  cmp w6,SSAOP_JOIN
  b.NE 31f
  // Both arms must leave the binding alone. Check all of their nodes.
  ldr x10,[x5,NODE_IMM]
  cmp x10,1
  b.LE 9f
  b 4f
31:
  opt_dominator
4:
  subs x9,x9,1
  b.EQ 9f
  cmp x9,x10
  csel x10,x10,xzr,HS
  b 1b
9:
  mov x0,0
  ret

// The frame keeps the new context, so an exit has nothing to restore.
Lopt_scope:
  ldr x0,[CTX,OPT_DEPTH]
  ldr x1,[CTX,OPT_LOOP]
  orr x0,x0,x1
  ldr x1,[CTX,JIT_TRY]
  orr x0,x0,x1
  cbnz x0,Lopt_fail
  ldr x0,[CTX,OPT_MUTABLE]
  cbz x0,Lopt_fail
  ldrh w4,[BCP,2]
  cmp w4,32
  b.HI Lopt_fail
  mov w0,w28
  bl Lopt_input
  str xzr,[CTX,OPT_RESTART]
  b Lopt_next
Lopt_closure:
  ldr x0,[CTX,OPT_DEPTH]
  cbnz x0,Lopt_fail
  bl Lopt_throws
  ldur x4,[BCP,2]
  mov w0,w28
  bl Lopt_input
  str xzr,[CTX,OPT_SNAPSHOT]
  b Lopt_result

// The context of an inlined function is a node like any other. Only closures
// made from it can reach its slots.
Lopt_new_context:
  ldr x0,[CTX,JIT_TRY]
  cbnz x0,Lopt_fail
  ldr x9,[CTX,OPT_DESC]
  ldr x9,[x9,FNDESC_CONSTS]
  ldrh w0,[BCP,2]
  ldr x4,[x9,x0,lsl 3]
  ldrh w0,[BCP,4]
  cmp w0,CONTEXT_MAX_SLOTS
  b.HI Lopt_fail
  orr x4,x4,x0,lsl CONTEXT_SLOTS_SHIFT
  mov w0,OP_NewContext
  bl Lopt_input
  b Lopt_result

Lopt_closure_in:
  ldr x0,[CTX,JIT_TRY]
  cbnz x0,Lopt_fail
  ldur x4,[BCP,4]
  ldr x0,[x4,FLAGS]
  mov x1,IS_CLASS+GENERATOR
  movk x1,(ASYNC_BODY+ASYNC_GEN)>>16,lsl 16
  tst x0,x1
  b.NE Lopt_fail
  bl Lopt_operand
  mov x1,x0
  mov w0,w28
  bl Lopt_unary
  b Lopt_result

// The context of a constructor whose object waits. No exit resumes inside, so
// no frame needs it.
Lopt_defer_push:
  bl Lopt_defer_parent
  ldrh w4,[BCP,2]
  lsl x4,x4,CONTEXT_SLOTS_SHIFT
  mov w0,OP_NewContext
  mov w3,0
  mov w9,w1
  mov w1,w2
  mov w2,w9
  bl Lopt_node
  ldr x8,[CTX,OPT_DEFER]
  str x0,[x8,DEFER_CONTEXT]
  b Lopt_next
Lopt_defer_closure:
  ldr x1,[x8,DEFER_CONTEXT]
  cbnz x1,1f
  bl Lopt_defer_parent
  mov w1,w2
1:
  ldur x4,[BCP,2]
  mov w0,OP_ClosureIn
  bl Lopt_unary
  b Lopt_result
Lopt_defer_load:
  ldrh w8,[BCP,4]
  ldrh w7,[BCP,2]
  b Lopt_context_walk
Lopt_defer_store:
  cbz x24,Lopt_fail
  mov x1,x0
  b Lopt_store_slot

// Out: w1 = node of the inlined closure, w2 = node of its context. A closure
//      of this region already has that node, then w1 = 0.
// Clobbers: x0, x3-x12 and flags
Lopt_defer_parent:
  ldr x9,[CTX,OPT_NREGS]
  add x9,x9,FRAME_CALLEE/8
  ldr w1,[STA,x9,lsl 2]
  cbz w1,Lopt_fail
  opt_node x5,x1
  ldrb w0,[x5,NODE_OP]
  cmp w0,OP_ClosureIn
  b.NE 1f
  ldr x0,[x5,NODE_IMM]
  ldr w0,[x0,FNDESC_SKIP]
  cbnz x0,1f
  ldr w2,[x5,NODE_A]
  opt_node x5,x2
  ldrb w0,[x5,NODE_OP]
  cmp w0,OP_NewContext
  b.NE 1f
  mov w1,0
  ret
1:
  mov w4,0
  b Lopt_scope_node

Lopt_load_in:
  bl Lopt_operand
  mov x1,x0
  ldrh w4,[BCP,4]
// Read a slot of a context, from the last store if nothing can change it since.
// In: x1 = node of the context, x4 = slot
Lopt_context_slot:
  lsl x4,x4,3
  add x4,x4,8
  // The slot of an object that waits.
  ldr x8,[CTX,OPT_DEFER]
1:
  cbz x8,3f
  ldr x9,[x8,DEFER_STORES]
2:
  cbz x9,21f
  ldp w2,w3,[x9,8]
  cmp w2,w1
  ccmp w3,w4,0,EQ
  ldr x0,[x8,DEFER_THIS]
  b.EQ Lopt_result
  ldr x9,[x9]
  b 2b
21:
  ldr x8,[x8,DEFER_OUTER]
  b 1b
3:
  ldr x9,[CTX,OPT_COUNT]
4:
  cmp x9,x1
  b.LS 5f
  opt_node x5,x9
  ldrb w6,[x5,NODE_OP]
  // An unknown closure can write to a context that has escaped.
  .irp op,OP_StaContext,SSAOP_LABEL,SSAOP_INNER,SSAOP_REPEAT
    cmp w6,\op
    b.EQ 5f
  .endr
  opt_scan_end w6,w7,5f
  sub x9,x9,1
  cmp w6,OP_StaIn
  b.NE 4b
  ldp w2,w0,[x5,NODE_A]
  ldr x3,[x5,NODE_IMM]
  cmp w2,w1
  ccmp x3,x4,0,EQ
  b.NE 4b
  b Lopt_result
5:
  stp x1,x4,[sp,-16]!
  bl Lopt_checkpoint
  ldp x1,x4,[sp],16
  mov w0,OP_LdaIn
  bl Lopt_unary
  b Lopt_result

// Read a variable through a closure that this region has made.
// In: x1 = node of the closure, x5 = its address, x4 = depth and slot
Lopt_closure_slot:
  ldr x6,[x5,NODE_IMM]
  ldr w6,[x6,FNDESC_SKIP]
  ldr w0,[x5,NODE_A]
  uxth w7,w4
  add x7,x7,x6
  lsr w8,w4,16
// In: x0 = node of a context, x7 = depth from there, x8 = slot
Lopt_context_walk:
  opt_node x5,x0
  ldrb w6,[x5,NODE_OP]
  cmp w6,OP_NewContext
  b.EQ 1f
  // The context of the function that made the closure.
  ldr w1,[x5,NODE_A]
  orr w4,w7,w8,lsl 16
  b Lopt_closure_memory
1:
  cbnz x7,11f
  mov x1,x0
  mov x4,x8
  b Lopt_context_slot
11:
  ldp w0,w1,[x5,NODE_A]
  cbz w0,12f
  opt_node x6,x0
  ldrb w6,[x6,NODE_OP]
  cmp w6,OP_NewContext
  b.NE 13f
  sub x7,x7,1
  b Lopt_context_walk
13:
  cbz w1,Lopt_fail
  sub w7,w7,1
  orr w4,w7,w8,lsl 16
  b Lopt_closure_memory
12:
  bl Lopt_closure_reads
  // The outer contexts are constants.
  ldr x4,[x5,NODE_IMM]
  lsr x6,x4,CONTEXT_SLOTS_SHIFT
  and x4,x4,0xffffffffffff
  cbz x6,2f
  sub x7,x7,1
2:
  cbz x7,3f
  ldr x4,[x4]
  sub x7,x7,1
  b 2b
3:
  mov w0,OP_NewContext
  bl Lopt_input
  mov x1,x0
  mov x4,x8
  b Lopt_context_slot

// Write a variable through a closure that this region has made.
// In: x1 = node of the closure, x5 = its address, x4 = depth and slot
Lopt_closure_store:
  cbz x24,Lopt_fail
  ldr x6,[x5,NODE_IMM]
  ldr w6,[x6,FNDESC_SKIP]
  ldr w0,[x5,NODE_A]
  uxth w7,w4
  add x7,x7,x6
1:
  opt_node x5,x0
  ldrb w6,[x5,NODE_OP]
  cmp w6,OP_NewContext
  b.NE Lopt_closure_scope
  cbz x7,2f
  ldr w0,[x5,NODE_A]
  sub x7,x7,1
  cbnz w0,1b
  b Lopt_closure_scope
2:
  ldr x6,[x5,NODE_IMM]
  lsr x6,x6,CONTEXT_SLOTS_SHIFT
  cbz x6,Lopt_closure_scope
  mov x1,x0
  b Lopt_store_slot

// Read an outer variable of a closure.
// In: w1 = node of the closure, w4 = depth and slot
Lopt_closure_memory:
  bl Lopt_closure_reads
  mov w0,OP_LdaContext
  mov w2,OP_StaContext
  b Lopt_memory

// A closure can capture the same cell as the frame at another depth. That
// only matters for a value that is kept in a register.
// Clobbers: x6, x9 and flags
Lopt_closure_reads:
  ldr x6,[CTX,OPT_ENV]
  tbz x6,1,1f
  ldr x9,[CTX,OPT_MUTABLE]
  cbz x9,Lopt_fail
1:
  orr x6,x6,1
  str x6,[CTX,OPT_ENV]
  ret

Lopt_store_in:
  cbz x24,Lopt_fail
  bl Lopt_operand
  opt_node x5,x0
  ldrb w6,[x5,NODE_OP]
  cmp w6,OP_NewContext
  b.NE Lopt_fail
  mov x1,x0
// Write a slot of a context that this region has made.
// In: x1 = node of the context, x24 = value, BCP = instruction
Lopt_store_slot:
  ldrh w4,[BCP,4]
  lsl x4,x4,3
  add x4,x4,8
  // An object that waits would replace the new value.
  ldr x8,[CTX,OPT_DEFER]
21:
  cbz x8,23f
  ldr x9,[x8,DEFER_STORES]
22:
  cbz x9,24f
  ldp w2,w3,[x9,8]
  cmp w2,w1
  ccmp w3,w4,0,EQ
  b.EQ Lopt_undefer
  ldr x9,[x9]
  b 22b
24:
  ldr x8,[x8,DEFER_OUTER]
  b 21b
23:
  ldr x8,[CTX,OPT_DEFER]
  cbz x8,2f
  ldr x0,[x8,DEFER_THIS]
  cmp x0,x24
  b.NE 5f
  // The object is not there yet. Store it at the end of the constructor.
  ldp x0,x5,[x8,DEFER_ARMS]
  ldr x2,[CTX,OPT_ARMS]
  ldr x3,[CTX,OPT_BRANCH]
  cmp x0,x2
  ccmp x5,x3,0,EQ
  ldr x0,[x8,DEFER_DIAMOND]
  ldr x2,[CTX,OPT_DIAMOND]
  ccmp x0,x2,0,EQ
  b.NE Lopt_undefer
  stp x1,x4,[sp,-16]!
  mov x0,16
  bl Ljit_alloc
  ldp x1,x4,[sp],16
  ldr x8,[CTX,OPT_DEFER]
  ldr x2,[x8,DEFER_STORES]
  str x2,[x0]
  stp w1,w4,[x0,8]
  str x0,[x8,DEFER_STORES]
  b Lopt_next
2:
  ldr x9,[CTX,OPT_COUNT]
  mov w10,0
3:
  cmp x9,x1
  b.LS 4f
  opt_node x5,x9
  sub x9,x9,1
  ldrb w6,[x5,NODE_OP]
  .irp op,SSAOP_LABEL,SSAOP_INNER,SSAOP_REPEAT
    cmp w6,\op
    b.EQ Lopt_fail
  .endr
  // An unknown closure can use the same context.
  cmp w6,OP_LdaContext
  mov w2,OP_StaContext
  ccmp w6,w2,4,NE
  cinc w10,w10,EQ
  ldr w2,[x5,NODE_A]
  cmp w2,w1
  b.NE 3b
  ldr x3,[x5,NODE_IMM]
  cmp x3,x4
  cinc w10,w10,EQ
  b 3b
4:
  // Code that runs again must not see a later value.
  cbz w10,5f
  opt_restart_keeps x1,x2,5f
  str xzr,[CTX,OPT_RESTART]
5:
  mov x2,x24
  mov w0,OP_StaIn
  bl Lopt_binary
  b Lopt_next

// Look for a use of an object behind a node, or in front of it by more than its
// own initializers.
// In: w5 = object, x8 = id of the node
// Out: EQ if there is none
// Clobbers: x1-x4, x10, x13
// Preserves: x0, x5-x9, x11, x12, x14-x30
Lopt_object_unused:
  opt_node x1,x5
  ldrb w2,[x1,NODE_OP]
  cmp w2,OP_New
  b.NE 9f
  ssa_interval x1,x27,x5
  ldr w1,[x1,INTERVAL_END]
  cbnz w1,8f
  mov x13,x8
1:
  sub x13,x13,1
  cmp x13,x5
  b.EQ 9f
  opt_node x10,x13
  ldrb w1,[x10,NODE_OP]
  cbz w1,1b
  ldp w2,w3,[x10,NODE_A]
  ldr w4,[x10,NODE_C]
  cmp w1,SSAOP_INIT
  csel w2,wzr,w2,EQ
  cmp w2,w5
  ccmp w3,w5,4,NE
  ccmp w4,w5,4,NE
  b.NE 1b
8:
  cmp sp,0
9:
  ret

// An object, the contexts that capture it and their closures refer to each
// other. The last store in the graph is the one that puts the object into a
// context. Look for a use of any of them from outside.
// In: x9 = StaIn in backward order, x8 = its id, x26 = nodes, x27 = intervals
// Out: EQ if the store has no effect
// Clobbers: x0-x7, x10-x13
// Preserves: x8, x9, x14-x30
Lopt_context_unused:
  ldp w0,w10,[x9,NODE_A]
  ssa_interval x1,x27,x0
  ldr w1,[x1,INTERVAL_END]
  cbnz w1,8f
  add x13,CTX,OPT_KEYS
  ldr x1,[x13,x0,lsl 3]
  cbz x1,9f
  cmp x1,x10
  b.NE 7f
  ssa_interval x1,x27,x10
  ldr w1,[x1,INTERVAL_END]
  cbnz w1,8f
  mov x11,x8
1:
  subs x11,x11,1
  b.EQ 7f
  opt_node x12,x11
  ldrb w0,[x12,NODE_OP]
  cbz w0,1b
  cmp w0,OP_ClosureIn
  b.NE 2f
  // A closure of the group with a use behind the store.
  ldr w1,[x12,NODE_A]
  ldr x1,[x13,x1,lsl 3]
  cmp x1,x10
  b.NE 1b
  ssa_interval x1,x27,x11
  ldr w1,[x1,INTERVAL_END]
  cbnz w1,8f
  b 1b
2:
  cmp w0,OP_NewContext
  b.NE 3f
  ldr x1,[x13,x11,lsl 3]
  cmp x1,x10
  b.NE 1b
  ssa_interval x1,x27,x11
  ldr w1,[x1,INTERVAL_END]
  cbnz w1,8f
  b 1b
3:
  ldp w5,w6,[x12,NODE_A]
  ldr w7,[x12,NODE_C]
  // The fields of the object and the slots of its contexts are inside.
  cmp w0,SSAOP_INIT
  ccmp w5,w10,0,EQ
  b.EQ 1b
  cmp w0,OP_StaIn
  b.NE 4f
  ldr x1,[x13,x5,lsl 3]
  cmp x1,x10
  b.EQ 1b
4:
  .irp input,5,6,7
    cbz w\input,41f
    cmp w\input,w10
    b.EQ 8f
    opt_node x1,x\input
    ldrb w2,[x1,NODE_OP]
    mov x3,x\input
    cmp w2,OP_ClosureIn
    b.NE 42f
    ldr w3,[x1,NODE_A]
    mov w2,OP_NewContext
42:
    cmp w2,OP_NewContext
    b.NE 41f
    ldr x1,[x13,x3,lsl 3]
    cmp x1,x10
    b.EQ 8f
41:
  .endr
  b 1b
7:
  cmp x0,x0
  ret
8:
  cmp sp,0
  ret
9:
  // No object is in the context. An earlier closure reads the new value if
  // anything uses it, before the store or behind it.
  mov x11,x8
91:
  subs x11,x11,1
  b.EQ 7b
  opt_node x12,x11
  ldrb w1,[x12,NODE_OP]
  cbz w1,91b
  cmp w1,OP_ClosureIn
  b.NE 92f
  ldr w1,[x12,NODE_A]
  cmp w1,w0
  b.NE 91b
  ssa_interval x1,x27,x11
  ldr w1,[x1,INTERVAL_END]
  cbnz w1,8b
  b 91b
92:
  ldp w5,w6,[x12,NODE_A]
  ldr w7,[x12,NODE_C]
  // A context inside this one can have closures behind the store.
  cmp w1,OP_NewContext
  ccmp w5,w0,0,EQ
  b.EQ 8b
  // The context can hold its own closures.
  cmp w1,OP_StaIn
  ccmp w5,w0,0,EQ
  b.EQ 91b
  cmp w1,SSAOP_INIT
  b.NE 94f
  opt_node x1,x6
  ldrb w2,[x1,NODE_OP]
  cmp w2,OP_ClosureIn
  b.NE 91b
  ldr w2,[x1,NODE_A]
  cmp w2,w0
  b.NE 91b
  str x30,[sp,-16]!
  bl Lopt_object_unused
  ldr x30,[sp],16
  b.EQ 91b
  b 8b
94:
  .irp input,5,6,7
    cbz w\input,93f
    opt_node x1,x\input
    ldrb w2,[x1,NODE_OP]
    cmp w2,OP_ClosureIn
    b.NE 93f
    ldr w2,[x1,NODE_A]
    cmp w2,w0
    b.EQ 8b
93:
  .endr
  b 91b

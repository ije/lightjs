// Captured bindings, closures and their contexts.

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

// Read the current value of a captured binding through the closure that was
// last constructed. The code can only use it as a guess.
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
  bl Lopt_bound_now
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
  lsr w1,w4,16
  add x0,x0,x1,lsl 3
  ldr x0,[x0,8]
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
  .irp op,OP_Call,OP_PushContext,SSAOP_LABEL,SSAOP_INNER,SSAOP_REPEAT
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

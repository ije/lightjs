Lopt_virtual:
  // An object can stay virtual when its only remaining uses are its
  // initializers and exit snapshots. Keep loop-carried objects concrete.
  ldr x0,[CTX,OPT_ALLOCS]
  cbz x0,Lopt_liveness
  mov x8,x28
  mov x12,0
  mov x13,0
  mov w14,0x7fffffff
90:
  opt_node x9,x8
  // A call can refresh the plan's prototype. Materialize the original
  // object for snapshots after that call, preserving the earlier recipe.
  ldrb w0,[x9,NODE_OP]
  cmp w0,OP_Call
  csel w14,w8,w14,EQ
  cmp w0,OP_New
  b.NE 900f
  ssa_interval x1,x27,x8
  ldr w0,[x1,INTERVAL_POS]
  cmp w0,w14
  csel w0,w0,w14,LO
  str w0,[x1,INTERVAL_POS]
900:
  // Track overwritten slots of one fresh object. A branch, snapshot
  // or other observable use must keep the earlier field values.
  ldr w0,[x9,NODE_SNAP]
  cbz w0,904f
  bl Lopt_keep_handled
  b 901f
904:
  ldrb w0,[x9,NODE_FLAGS]
  tbnz w0,0,903f
  ldrb w0,[x9,NODE_OP]
  cmp w0,SSAOP_INIT
  b.EQ 902f
  sub w0,w0,OP_Add
  cmp w0,OP_Shr-OP_Add
  b.LS 903f
901:
  mov x12,0
  b 903f
902:
  ldr w0,[x9,NODE_IMM]
  sub w0,w0,32
  cmp w0,64*8
  b.HS 901b
  lsr w0,w0,3
  ldr w1,[x9,NODE_A]
  cmp w1,w12
  csel x13,x13,xzr,EQ
  mov w12,w1
  mov x1,1
  lsl x1,x1,x0
  tst x13,x1
  orr x13,x13,x1
  b.EQ 903f
  opt_mark x8,NODE_WRITTEN
903:
  ssa_interval x0,x27,x8
  ldr w0,[x0,INTERVAL_MOVE]
  mov x1,NODE_A
91:
  cbz w0,92f
  opt_node x2,x0
  ldrb w3,[x2,NODE_OP]
  cmp w3,OP_New
  b.NE 92f
  ldrb w3,[x9,NODE_OP]
  cmp w3,SSAOP_INIT
  b.NE 911f
  // A snapshot before a child is stored has no parent alias yet.
  // INTERVAL_POS holds INT_MAX for objects until their first such use.
  ssa_interval x2,x27,x0
  str w8,[x2,INTERVAL_POS]
  b 92f
911:
  opt_mark x0,NODE_WRITTEN
92:
  cmp x1,NODE_IMM
  b.HS 93f
  ldr w0,[x9,x1]
  ldrb w2,[x9,NODE_OP]
  cmp w2,SSAOP_INIT
  ccmp x1,NODE_A,0,EQ
  csel w0,wzr,w0,EQ
  add x1,x1,4
  b 91b
93:
  subs x8,x8,1
  b.NE 90b

  // Share the constructor plan and the list of SSA values between exits.
  mov x8,x28
94:
  opt_node x9,x8
  ldr w9,[x9,NODE_SNAP]
  cbz w9,98f
  add x9,CTX,x9
  ldur x15,[x9,-8]
  ldr w10,[x9,SNAP_COUNT]
95:
  cbz w10,98f
  add x9,x9,8
  sub w10,w10,1
  ldp w0,w1,[x9]
  tst w0,0xffff0000
  b.NE 95b
  opt_node x11,x1
  ldrb w0,[x11,NODE_OP]
  cmp w0,OP_New
  b.NE 95b
  ldrb w0,[x11,NODE_FLAGS]
  tbnz w0,7,95b
  ssa_interval x12,x27,x1
  ldr w0,[x12,INTERVAL_POS]
  cmp w0,w15
  b.LS 95b
  ldr w0,[x12,INTERVAL_SPILL]
  cbz w0,950f
  ldrb w2,[x11,NODE_FLAGS]
  tbz w2,6,97f
  add x2,CTX,x0
  ldr x2,[x2,16]
  cmp x2,x15
  b.EQ 97f
950:
  ldr x13,[x11,NODE_IMM]
  mov x11,x1
  ldr x14,[x13,56]
  and x14,x14,0xffffffffffff
  ldr x14,[x14]
  lsr x14,x14,3
  lsl x0,x14,2
  add x0,x0,32
  bl Ljit_alloc
  stp x13,x14,[x0]
  str x15,[x0,16]
  // Replay this object's field writes up to the saved bytecode position.
  // This also covers partially initialized literals and repeated writes.
  add x13,x0,32
  mov x1,x11
96:
  cmp x1,x15
  b.HS 961f
  add x1,x1,1
  opt_node x2,x1
  ldrb w3,[x2,NODE_OP]
  cmp w3,SSAOP_INIT
  b.NE 96b
  ldr w3,[x2,NODE_A]
  cmp w3,w11
  b.NE 96b
  ldr w3,[x2,NODE_IMM]
  sub w3,w3,32
  lsr w3,w3,3
  cmp x3,x14
  b.HS Lopt_fail
  ldr w2,[x2,NODE_B]
  str w2,[x13,x3,lsl 2]
  b 96b
961:
  sub x0,x0,CTX
  str w0,[x12,INTERVAL_SPILL]
97:
  mov w1,SNAP_OBJECT
  strh w1,[x9,2]
  str w0,[x9,4]
  b 95b
98:
  subs x8,x8,1
  b.NE 94b

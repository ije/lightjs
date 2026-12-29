// Emit the preheader and scheduled body into J. x26 and x27 still
// point to nodes and intervals. x28 can now hold an opcode.
Lopt_emit:
  str xzr,[CTX,OPT_NSHAPES]
  // The builder kept a node here.
  str xzr,[CTX,OPT_PATCH]
  // A counted copy must carry only its induction variable. Require both
  // views to have the same integer kind and a proven full-loop range.
  str xzr,[CTX,OPT_COPY]
  bl Lopt_fact_stores
  ldr x0,[CTX,OPT_TRIP]
  cbz x0,9f
  opt_node x0,x0
  ldrb w1,[x0,NODE_OP]
  cmp w1,OP_TestGe
  b.EQ 9f
  ldr w8,[x0,NODE_A]
  opt_node x1,x8
  ldrb w1,[x1,NODE_REG]
  cmp w1,NODE_REG_INT
  b.HS 9f
  ldr w1,[x0,NODE_NEXT]
  opt_node x9,x1
  ldrb w2,[x9,NODE_OP]
  cmp w2,OP_GetKeyed
  b.NE 9f
  ldr w2,[x9,NODE_NEXT]
  opt_node x10,x2
  ldrb w2,[x10,NODE_OP]
  ldr w3,[x10,NODE_C]
  cmp w2,OP_SetKeyed
  ccmp w3,w1,0,EQ
  b.NE 9f
  ldr x2,[x9,NODE_IMM]
  ldr x3,[x10,NODE_IMM]
  lsr x4,x2,32
  cmp x2,x3
  ccmp w4,w8,0,EQ
  b.NE 9f
  sub w2,w2,1
  cmp w2,6
  b.HI 9f
  ldr w2,[x9,NODE_B]
  ldr w4,[x10,NODE_B]
  cmp w2,w8
  ccmp w4,w8,0,EQ
  b.NE 9f
  ldr w1,[x10,NODE_NEXT]
  ssa_interval x2,x27,x8
  ldr w2,[x2,INTERVAL_MOVE]
  cmp w1,w2
  b.NE 9f
  opt_node x1,x1
  ldr w1,[x1,NODE_NEXT]
  opt_node x1,x1
  ldrb w1,[x1,NODE_OP]
  cmp w1,SSAOP_JUMP
  b.NE 9f
  ldr x0,[CTX,OPT_COUNT]
8:
  ssa_interval x1,x27,x0
  ldr w1,[x1,INTERVAL_MOVE]
  cbz w1,81f
  cmp x0,x8
  b.NE 9f
81:
  subs x0,x0,1
  b.NE 8b
  str x9,[CTX,OPT_COPY]
9:
  ldr x1,[CTX,JIT_OUT]
  subs x2,J,x1
  b.EQ 91f
  opt_ins b .
  orr w0,w0,w2,lsr 2
  str w0,[x1]
91:
  bl Ljit_deep_start
  bl Ljit_base
  // The caller already put the arguments and receiver in their homes.
  // A spill-free leaf reads them through x21 and keeps its native
  // return address in x11. Only an interior exit needs the VM frame.
  ldr x0,[CTX,OPT_LOOP]
  ldr x1,[CTX,OPT_SPILLS]
  orr x0,x0,x1
  ldr x1,[CTX,OPT_EXTRA]
  orr x0,x0,x1
  ldr w1,[CTX,OPT_REGS+11*4]
  orr x0,x0,x1
  ldr x1,[CTX,OPT_HANDLED]
  orr x0,x0,x1
  cbnz x0,99f
  ldr x11,[CTX,JIT_DESC]
  ldr x11,[x11,FNDESC_NPARAMS]
  ldr x10,[CTX,JIT_NREGS]
  add x10,x10,FRAME_THIS/8
  mov x12,0
  mov x13,0
  ldr x8,[CTX,OPT_HEAD]
92:
  opt_node x9,x8
  ldrb w0,[x9,NODE_OP]
  cbz w0,98f
  cmp w0,SSAOP_INTRINSIC
  b.NE 921f
  // FP intrinsics consume their checked arguments without a guard.
  ldr w1,[x9,NODE_IMM]
  sub w1,w1,NativeRef+Abs
  cmp w1,Round-Abs
  b.LS 98f
  sub w1,w1,Min-Abs
  cmp w1,Max-Min
  b.LS 98f
  b 99f
921:
  ldr w1,[x9,NODE_SNAP]
  orr x13,x13,x1
  cmp w0,SSAOP_SLOT
  b.NE 93f
  ldr x1,[x9,NODE_IMM]
  cmp x1,x10
  b.EQ 98f
  cmp x1,x11
  b.HS 99f
  b 98f
93:
  .irp op,SSAOP_OBJECT,OP_New,SSAOP_DYNOBJ,SSAOP_SHAPES,SSAOP_AT
    cmp w0,\op
    b.EQ 95f
  .endr
  .irp op,OP_LdaContext,OP_SuperBase,SSAOP_SCOPE,OP_SetNamedOwn,SSAOP_SELECT,SSAOP_EDGE,SSAOP_ELSE,SSAOP_JOIN,SSAOP_LEAVE,SSAOP_INNER,SSAOP_REPEAT,OP_Inc,OP_Dec
    cmp w0,\op
    b.EQ 98f
  .endr
  sub w1,w0,OP_BitOr
  cmp w1,OP_TestSne-OP_BitOr
  b.LS 98f
  .irp op,OP_Return,OP_LdaGlobal,OP_LdaLate,SSAOP_BUILTIN,OP_GetNamedChain,SSAOP_TARGET,OP_GetNamedOwn,OP_GetNamedSame,SSAOP_LABEL,SSAOP_CONST,SSAOP_THIS,SSAOP_DEFAULT
    cmp w0,\op
    b.EQ 98f
  .endr
  sub w1,w0,OP_Add
  cmp w1,OP_Div-OP_Add
  b.LS 98f
  sub w1,w0,SSAOP_CTOR
  cmp w1,SSAOP_INIT-SSAOP_CTOR
  b.HI 99f
  b 98f
95:
  mov x12,1
98:
  ldr w8,[x9,NODE_NEXT]
  cbnz x8,92b
  cbz x12,99f
  opt_emit mov x11,0
  mov x9,J
  opt_emit b .
  bl Ljit_here
  orr w0,w0,2
  str w0,[CTX,JIT_LEAF]
  cbz x13,97f
  // Any later exit must be able to install the frame without replay.
  opt_emit add x17,x21,STACK_BUDGET
  opt_emit cmp x17,x29
  opt_emit b.HS .+12
  bl Ljit_construct_entry
  opt_emit br x16
97:
  opt_emit mov x11,x30
  mov x0,x9
  bl Ljit_patch
99:
#ifdef YOUNG_BYTES
  // A loop with no outgoing calls can publish young references only via
  // a heap store. Crossing the runtime always ends the clean interval.
  ldr x0,[CTX,OPT_LOOP]
  cbz x0,1f
  ldr x0,[CTX,OPT_AREA]
  cbnz x0,1f
  ldr x0,[CTX,OPT_ALLOCS]
  cbz x0,1f
  str x0,[CTX,JIT_YOUNG]
  opt_emit str xzr,[x22,YOUNG_CLEAN]
1:
#endif
  // A dictionary receiver can become a shaped record after warmup.
  // Allow one retry, recorded on the second operand of the back edge.
  ldr x1,[CTX,OPT_DICTIONARY]
  cbz x1,3f
  ldr x0,[CTX,JIT_OPT]
  ldr x1,[CTX,JIT_CODE]
  sub x0,x0,x1
  sub x0,x0,6
  str x0,[CTX,JIT_DPOS]
  bl Ljit_nospec
  cmp w0,0
  mov w1,8
  csel w1,w1,wzr,EQ
3:
  str xzr,[CTX,OPT_STACK]
  str x1,[sp,-16]!
  mov x0,0
  bl Lopt_exit
  bl Lopt_check_globals
  ldr x1,[CTX,OPT_SPILLS]
  ldr x2,[CTX,OPT_EXTRA]
  add x1,x1,x2
  cmp x1,4000
  b.HS Lopt_fail
  cbz x1,1f
  add x1,x1,15
  and x1,x1,-16
  str x1,[CTX,OPT_STACK]
  opt_ins sub x16,sp,0
  orr w0,w0,w1,lsl 10
  str w0,[J],4
  // One stack check covers every direct call that passed opt_frame_fit.
  ldr x0,[CTX,OPT_AREA]
  cbz x0,11f
  opt_emit add x17,x16,STACK_BUDGET-4096
  b 12f
11:
  opt_emit add x17,x16,STACK_BUDGET
12:
  opt_emit cmp x17,x29
  opt_guard LO
  opt_emit mov sp,x16
  ldr x0,[CTX,OPT_AREA]
  cbz x0,1f
  bl Ljit_poll
  opt_emit str x16,[x20,FRAME_SP]
  // Calls write neither all argument slots nor FRAME_BCP. An object that an
  // earlier frame left there would stay alive, with all that it refers to.
  ldr x10,[CTX,OPT_AREA]
  sub x10,x10,8
  opt_ins str xzr,[x16]
  orr w0,w0,w10,lsl 7
  str w0,[J],4
  sub x10,x10,FRAME_BCP
  mov x11,0
13:
  cmp x11,504
  b.HI 1f
  opt_ins stp xzr,xzr,[x16]
  orr w0,w0,w11,lsl 12
  str w0,[J],4
  add x11,x11,16
  cmp x11,x10
  b.LO 13b
1:
  // Later guards without a snapshot must give the stack back.
  ldr x1,[sp],16
  ldr x0,[CTX,OPT_STACK]
  cbz x0,1f
  mov x0,0
  bl Lopt_exit
1:
  ldr w0,[CTX,JIT_LEAF]
  cbnz w0,Lopt_lower_start
  // A pure numeric leaf can also take its arguments in d24..d27.
  // Check the scheduled body before moving it to the caller's scratch
  // registers. Both entries share the same arithmetic and control flow.
  ldr x0,[CTX,OPT_LOOP]
  cbnz x0,Lopt_lower_start
  ldr x0,[CTX,OPT_SPILLS]
  cbnz x0,Lopt_lower_start
  ldr x0,[CTX,OPT_EXTRA]
  cbnz x0,Lopt_lower_start
  ldr x11,[CTX,JIT_DESC]
  ldr x11,[x11,FNDESC_NPARAMS]
  sub x0,x11,1
  cmp x0,3
  b.HI Lopt_lower_start
  mov x10,0
  mov x12,0
  ldr x8,[CTX,OPT_HEAD]
10:
  opt_node x9,x8
  ldrb w0,[x9,NODE_OP]
  cbz w0,14f
  cmp w0,OP_Return
  b.EQ 14f
  cmp w0,SSAOP_LABEL
  b.EQ 14f
  cmp w0,SSAOP_ELSE
  b.EQ 14f
  sub w1,w0,SSAOP_EDGE
  cmp w1,SSAOP_JOIN-SSAOP_EDGE
  b.LS 14f
  sub w1,w0,OP_TestLt
  cmp w1,OP_TestSne-OP_TestLt
  b.HI 11f
  ldr w1,[x9,NODE_SNAP]
  cbnz w1,Lopt_lower_start
  b 14f
11:
  ldrb w1,[x9,NODE_REP]
  ldrb w2,[x9,NODE_REG]
  cmp w0,SSAOP_SLOT
  b.NE 12f
  ldr x3,[x9,NODE_IMM]
  cmp x3,x10
  ccmp w2,w10,0,EQ
  b.NE Lopt_lower_start
  add x10,x10,1
  b 13f
12:
  // A merge of numeric arms can share the scratch bank with constants.
  cmp w0,SSAOP_SELECT
  b.NE 120f
  ldr w3,[x9,NODE_A]
  cbnz w3,Lopt_lower_start
  cmp w1,REP_FP
  b.EQ 13f
  b 122f
120:
  cmp w0,SSAOP_CONST
  b.NE 121f
  cmp w1,REP_INT
  b.NE 13f
122:
  add x12,x12,1
  cmp x12,3
  b.HI Lopt_lower_start
  b 14f
121:
  cmp w0,SSAOP_FSELECT
  b.EQ 13f
  cmp w0,OP_Neg
  b.EQ 13f
  sub w0,w0,OP_Add
  cmp w0,OP_Div-OP_Add
  b.HI Lopt_lower_start
13:
  cmp w1,REP_FP
  b.NE Lopt_lower_start
  cmp w2,5
  b.HS Lopt_lower_start
14:
  ldr w8,[x9,NODE_NEXT]
  cbnz x8,10b
  cmp x10,x11
  b.NE Lopt_lower_start
  ldr x8,[CTX,OPT_HEAD]
  mov x12,29
15:
  opt_node x9,x8
  ldrb w0,[x9,NODE_OP]
  cbz w0,17f
  ldrb w1,[x9,NODE_REP]
  cmp w1,REP_FP
  b.EQ 16f
  cmp w0,SSAOP_SELECT
  mov w2,REP_INT
  ccmp w1,w2,4,NE
  b.NE 17f
  mov w0,REP_FP
  strb w0,[x9,NODE_REP]
  strb w12,[x9,NODE_REG]
  add x12,x12,1
  b 17f
16:
  ldrb w0,[x9,NODE_REG]
  add w0,w0,24
  strb w0,[x9,NODE_REG]
17:
  ldr w8,[x9,NODE_NEXT]
  cbnz x8,15b
  // The normal entry checks and loads each argument from the frame.
  mov x8,0
18:
  opt_ins ldur x16,[x20,-8]
  sub w0,w0,w8,lsl 15
  str w0,[J],4
  opt_emit cmp x16,x25
  opt_guard HS
  opt_ins fmov d24,x16
  add w0,w0,w8
  str w0,[J],4
  add x8,x8,1
  cmp x8,x11
  b.LO 18b
  mov x8,J
  opt_emit bl .
  opt_emit fmov x23,d24
  bl Ljit_return_acc
  mov x0,x8
  bl Ljit_patch
  bl Ljit_here
  ldr w1,[CTX,OPT_UNDEFINED]
  orr w0,w0,1
  orr w0,w0,w1,lsl 1
  str w0,[CTX,JIT_LEAF]
Lopt_lower_start:
  ldr BCP,[CTX,OPT_HEAD]
// BCP now holds a scheduled id and STA its node. w28 = opcode, w24 =
// destination register. Lopt_done spills a result if needed. Lopt_advance
// follows NODE_NEXT. Preserve CTX, x26 and x27 across handlers.
Lopt_lower:
  opt_node STA,BCP
  ldrb w28,[STA,NODE_OP]
  cbz w28,Lopt_advance
  ldr x0,[CTX,OPT_PLACES]
  add x0,x0,BCP,lsl 3
  ldp w0,w1,[x0]
  bl Ljit_place
  ldrb w24,[STA,NODE_REG]
  sub w0,w24,NODE_REG_TAG
  cmp w0,1
  b.LS Lopt_advance
  cmp w24,NODE_REG_SPILL
  b.NE 1f
  mov w24,15
  ldrb w0,[STA,NODE_REP]
  cmp w0,REP_FP
  b.NE 1f
  mov w24,29
1:
  ldr x1,[CTX,JIT_OUT]
  sub x1,J,x1
  cmp x1,0x60000
  b.HS Lopt_fail
  ldp x1,x2,[CTX,JIT_COLD]
  sub x2,x2,x1
  cmp x2,0x60000
  b.HS Lopt_fail
  cmp w28,OP_IterOpen
  b.EQ Lopt_emit_open
  cmp w28,OP_IterNext
  b.EQ Lopt_emit_table_step
  cmp w28,OP_BindNext
  b.EQ Lopt_emit_table_load
  // Something needs the array of a key and a value.
  cmp w28,OP_BindRest
  b.EQ Lopt_fail
  cmp w28,OP_JmpArrays
  b.NE 154f
  ldr w0,[STA,NODE_SNAP]
  mov w1,0
  bl Lopt_exit
  opt_emit ldr x16,[x22,ITERATION_CHANGED]
  opt_emit cmp x16,0
  opt_guard NE
  b Lopt_advance
154:
  cmp w28,OP_JmpFused
  b.NE 155f
  ldr w0,[STA,NODE_SNAP]
  mov w1,0
  bl Lopt_exit
  mov w1,16
  ldr x2,[STA,NODE_IMM]
  bl Ljit_imm
  opt_emit ldr x16,[x16]
  opt_emit cmp x16,0
  opt_guard NE
  b Lopt_advance
155:
  cmp w28,OP_Debug
  b.NE 156f
  ldr w0,[STA,NODE_SNAP]
  mov w1,6
  bl Lopt_exit
  opt_emit ldr w16,[x22,DEBUG_ARMED]
  opt_emit cmp w16,0
  opt_guard NE
  b Lopt_advance
156:
  cmp w28,OP_TDZ
  b.NE 15f
  ldr w0,[STA,NODE_SNAP]
  cbz w0,151f
  mov w1,0
  bl Lopt_exit
151:
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_src
  mov w2,w0
  mov w1,0
  mov w3,0
  ldr x9,[STA,NODE_IMM]
  cbz x9,152f
  cmp x9,TDZ_DECLARED
  b.EQ 153f
  opt_rrr sub x16,x0,x25
  opt_emit cmp x16,1
  opt_guard LS
  b Lopt_advance
152:
  opt_emit add x16,x25,ArrayHole
  opt_rrr cmp x0,x16
  opt_guard EQ
  b Lopt_advance
153:
  opt_rrr cmp x0,x25
  opt_guard NE
  b Lopt_advance
15:
  cmp w28,SSAOP_ARG
  b.EQ Lopt_arg
  cmp w28,OP_SuperBase
  b.EQ Lopt_emit_super
  cmp w28,OP_CheckThis
  b.EQ Lopt_emit_super
  cmp w28,SSAOP_PINNED
  b.EQ Lopt_emit_pinned
  cmp w28,SSAOP_FRESH_PROTO
  b.EQ Lopt_check_fresh
  cmp w28,SSAOP_CTOR
  b.EQ Lopt_check_ctor
  cmp w28,OP_New
  b.EQ Lopt_emit_new
  cmp w28,OP_LocalClosure
  b.EQ Lopt_emit_closure
  cmp w28,OP_PushContext
  b.EQ Lopt_emit_scope
  cmp w28,OP_NewContext
  b.EQ Lopt_emit_new_context
  cmp w28,OP_ClosureIn
  b.EQ Lopt_emit_closure
  cmp w28,OP_CloneArray
  b.EQ Lopt_emit_array
  cmp w28,OP_LdaIn
  b.EQ Lopt_emit_load_in
  cmp w28,OP_StaIn
  b.EQ Lopt_emit_store_in
  cmp w28,SSAOP_SCOPE
  b.EQ Lopt_emit_context
  cmp w28,OP_SuperBase
  b.EQ Lopt_emit_super
  cmp w28,SSAOP_INIT
  b.EQ Lopt_init
  cmp w28,OP_Call
  b.EQ Lopt_emit_call
  cmp w28,SSAOP_UNBOX
  b.EQ Lopt_unbox
  cmp w28,SSAOP_FSELECT
  b.EQ Lopt_compare
  cmp w28,SSAOP_SELECT
  b.NE 7f
  ldr w0,[STA,NODE_A]
  cbnz w0,Lopt_compare
  b Lopt_advance
7:
  cmp w28,SSAOP_CACHED
  b.EQ Lopt_cached
  cmp w28,SSAOP_DEFAULT
  b.EQ Lopt_default
  cmp w28,SSAOP_BUILTIN
  b.EQ Lopt_check_builtin
  cmp w28,SSAOP_INTRINSIC
  b.EQ Lopt_intrinsic
  cmp w28,OP_Binary
  b.EQ Lopt_emit_append
  cmp w28,OP_AddAny
  b.EQ Lopt_emit_concat
  cmp w28,SSAOP_APPEND
  b.EQ Lopt_array_call
  cmp w28,OP_LdaLate
  b.EQ Lopt_load_late
  cmp w28,OP_IsNumber
  b.EQ Lopt_emit_number
  cmp w28,OP_IsType
  b.EQ Lopt_emit_type
  cmp w28,OP_ToNumeric
  b.EQ Lopt_emit_truth
  cmp w28,SSAOP_LOOKUP
  b.EQ Lopt_emit_lookup
  cmp w28,OP_InstanceOf
  b.EQ Lopt_emit_instance
  cmp w28,SSAOP_NIL
  b.EQ Lopt_compare
  cmp w28,SSAOP_EQUAL
  b.EQ Lopt_compare
  cmp w28,OP_Not
  b.EQ Lopt_condition
  cmp w28,SSAOP_COND
  b.EQ Lopt_condition
  cmp w28,SSAOP_FILTER
  b.EQ Lopt_ref_test
  cmp w28,SSAOP_DISJOINT
  b.EQ Lopt_ref_test
  cmp w28,SSAOP_SKIP
  b.EQ Lopt_skip
  cmp w28,SSAOP_MEETUP
  b.EQ Lopt_meet
  cmp w28,SSAOP_BOOL
  mov w0,SSAOP_INT_BOOL
  ccmp w28,w0,4,NE
  b.EQ Lopt_compare
  cmp w28,OP_BitAndAny
  b.EQ Lopt_compare
  cmp w28,SSAOP_CHAIN
  b.EQ Lopt_load_method
  cmp w28,SSAOP_DISPATCH
  b.EQ Lopt_check_dynamic
  cmp w28,SSAOP_SHAPES
  b.EQ Lopt_check_dynamic
  cmp w28,SSAOP_PICK
  b.EQ Lopt_check_dynamic
  cmp w28,OP_SetNamedPoly
  b.EQ Lopt_check_dynamic
  cmp w28,SSAOP_DYNOBJ
  b.EQ Lopt_check_dynamic
  cmp w28,OP_GetNamed
  b.EQ Lopt_getter
  cmp w28,SSAOP_CASE
  b.EQ Lopt_check_case
  cmp w28,SSAOP_LEAVE
  b.NE 8f
  ldr w0,[STA,NODE_SNAP]
  ldr w1,[STA,NODE_IMM]
  cmp w1,0
  add w1,w1,EXIT_COUNTED-1
  csinc w1,w1,wzr,NE
  bl Lopt_exit
  opt_ins b .
  bl Ljit_bcold
  ldr w0,[STA,NODE_NEXT]
  cbz w0,Lopt_finish
  b Lopt_advance
8:
  cmp w28,SSAOP_INNER
  b.NE 70f
  str J,[STA,NODE_IMM]
  bl Ljit_poll
  b Lopt_advance
70:
  cmp w28,SSAOP_REPEAT
  b.NE 71f
  ldr w0,[STA,NODE_IMM]
  opt_node x0,x0
  ldr x0,[x0,NODE_IMM]
  sub x0,x0,J
  ubfx x0,x0,2,26
  orr w0,w0,0x10000000
  orr w0,w0,0x04000000
  str w0,[J],4
  ldr w0,[STA,NODE_NEXT]
  cbz w0,Lopt_finish
  ldrb w0,[STA,NODE_FLAGS]
  tbnz w0,6,Lopt_advance
  b Lopt_else
71:
  cmp w28,SSAOP_EDGE
  b.EQ Lopt_move_result
  cmp w28,SSAOP_JOIN
  b.EQ Lopt_join
  cmp w28,SSAOP_ELSE
  b.EQ Lopt_else
  cmp w28,SSAOP_LABEL
  b.EQ Lopt_label
  cmp w28,SSAOP_ROOT
  b.NE 72f
  mov w1,w24
  mov w2,22
  mov w3,ROOT_ENV+RECEIVER
  opt_mem ldr x0,[x0]
  b Lopt_done
72:
  cmp w28,SSAOP_SLOT
  b.EQ Lopt_load_slot
  cmp w28,SSAOP_CONST
  b.EQ Lopt_load_const
  cmp w28,SSAOP_OBJECT
  b.EQ Lopt_check_object
  cmp w28,SSAOP_ARRAY
  b.EQ Lopt_check_object
  cmp w28,SSAOP_TARGET
  b.EQ Lopt_check_object
  cmp w28,SSAOP_THIS
  b.EQ Lopt_check_object
  cmp w28,OP_GetNamedSame
  b.EQ Lopt_load_same
  cmp w28,OP_GetPrivate
  b.EQ Lopt_load_private
  cmp w28,OP_GetNamedStr
  b.EQ Lopt_load_method
  sub w0,w28,OP_GetNamedArray
  cmp w0,OP_GetNamedFn-OP_GetNamedArray
  b.LS Lopt_load_method
  cmp w28,OP_GetNamedKind
  b.EQ Lopt_load_method
  cmp w28,OP_GetNamedProto
  b.EQ Lopt_load_method
  cmp w28,OP_GetNamedChain
  b.EQ Lopt_load_method
  cmp w28,SSAOP_LENGTH
  b.EQ Lopt_raw_load
  cmp w28,SSAOP_DATA
  b.EQ Lopt_raw_load
  cmp w28,SSAOP_JUMP
  b.EQ Lopt_back
  cmp w28,OP_Return
  b.EQ Lopt_ret
  cmp w28,SSAOP_AT
  b.EQ Lopt_at
  cmp w28,OP_GetArrayLength
  b.EQ Lopt_at
  cmp w28,OP_GetTypedField
  b.EQ Lopt_at
  cmp w28,SSAOP_SIZE
  b.EQ Lopt_emit_size
  ssa_element w28,Lopt_element
  cmp w28,OP_LdaGlobal
  b.EQ Lopt_load_memory
  cmp w28,OP_LdaContext
  b.EQ Lopt_load_memory
  cmp w28,OP_GetNamedOwn
  b.EQ Lopt_load_memory
  cmp w28,OP_StaGlobal
  b.EQ Lopt_store_memory
  cmp w28,OP_StaContext
  b.EQ Lopt_store_memory
  cmp w28,OP_SetNamedOwn
  b.EQ Lopt_store_memory
  cmp w28,OP_SetNamed
  b.EQ Lopt_store_memory
  sub w0,w28,OP_TestLt
  cmp w0,OP_TestSne-OP_TestLt
  b.LS Lopt_compare
  ldrb w0,[STA,NODE_REP]
  cmp w0,REP_CURSOR
  b.EQ Lopt_advance
  cmp w0,REP_FP
  ccmp w28,OP_Div,4,NE
  b.EQ Lopt_fp_math
  b Lopt_int_math

Lopt_done:
  ldrb w0,[STA,NODE_REG]
  cmp w0,NODE_REG_SPILL
  b.NE Lopt_advance
  ssa_interval x0,x27,BCP
  ldr w3,[x0,INTERVAL_SPILL]
  mov w1,w24
  mov w2,31
  cmp w24,29
  b.EQ 1f
  opt_mem str x0,[x0]
  b Lopt_advance
1:
  opt_mem str d0,[x0]
Lopt_advance:
  sub x0,STA,x26
  add x0,x27,x0,lsr 1
  ldr w3,[x0,INTERVAL_SPILL]
  tbz w3,INTERVAL_HOME,1f
  and w3,w3,~(1<<INTERVAL_HOME)
  ldrb w1,[STA,NODE_REG]
  mov w2,31
  opt_mem str x0,[x0]
1:
  ldr w23,[STA,NODE_NEXT]
  cbnz BCP,Lopt_lower
  b Lopt_fail

#include "opt_emit_loop_arm64.inc"
#include "opt_emit_values_arm64.inc"
#include "opt_emit_scope_arm64.inc"
#include "opt_emit_super_arm64.inc"
#include "opt_emit_guards_arm64.inc"
#include "opt_emit_objects_arm64.inc"
#include "opt_emit_fields_arm64.inc"
#include "opt_emit_elements_arm64.inc"
#include "opt_emit_size_arm64.inc"
#include "opt_emit_view_arm64.inc"
#include "opt_emit_bigint_arm64.inc"
#include "opt_emit_table_arm64.inc"
#include "opt_emit_numeric_arm64.inc"
#include "opt_emit_math_arm64.inc"
#include "opt_emit_return_arm64.inc"
#include "opt_emit_text_arm64.inc"

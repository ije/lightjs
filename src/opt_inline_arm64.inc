// Inline small bodies in their own slot maps. Until the first effect a
// failed check resumes at the caller's checkpoint, even at deeper levels.
Lopt_call:
  bl Lopt_checkpoint
  mov x0,BCP
  bl Lopt_excluded
  b.EQ Lopt_invoke
  ldr x14,[CTX,OPT_MUTABLE]
  ldr x9,[CTX,OPT_DEPTH]
  ldr x1,[CTX,OPT_MCALL]
  cmp x1,0
  mov x1,6
  mov x2,4
  csel x1,x1,x2,NE
  cmp x9,x1
  b.HS Lopt_invoke
  ldur x4,[BCP,6]
  // A checked arm knows its exact method, even if the call site
  // has only seen the target of another arm.
  cbz x4,70f
  cmn x4,1
  b.EQ 70f
  cbz x14,7f
  tbnz x4,63,7f
70:
  ldrsh x0,[BCP,2]
  neg x0,x0
  sub x0,x0,3
  ldr w0,[STA,x0,lsl 2]
  cbz w0,Lopt_unknown_callee
  mov x2,x0
  mov x3,x4
  bl Lopt_known_closure
  cbnz x4,7f
  mov x0,x2
  mov x4,x3
  opt_node x0,x0
  ldrb w1,[x0,NODE_OP]
  cmp w1,SSAOP_CHAIN
  b.NE 73f
  ldrb w2,[x0,NODE_FLAGS]
  tbz w2,6,73f
  ldr x4,[x0,NODE_IMM]
  b 75f
73:
  // The site never records a method made by eval, but the load knows it.
  mov w2,OP_GetNamedChain
  cmp w1,SSAOP_CHAIN
  ccmp w1,w2,4,NE
  ccmn x4,1,0,EQ
  ldr x2,[x0,NODE_IMM]
  b.EQ 74f
  cbnz x4,7f
  mov x4,x2
  cmp w1,OP_LdaGlobal
  b.NE 71f
  ldr x1,[CTX,OPT_BINDINGS]
  cbz x1,Lopt_unknown_callee
  ldr x0,[CTX,JIT_SP]
  ldr x0,[x0]
  ldr x0,[x0,x4,lsl 3]
  bl Lopt_function_target
  b 72f
71:
  cmp w1,OP_GetNamedChain
  b.NE Lopt_unknown_callee
74:
  mov x4,x2
75:
  bl Lopt_chain_target
72:
  cbz x11,Lopt_unknown_callee
  mov x4,x11
7:
  cmn x4,1
  b.EQ Lopt_methods
  tbnz x4,63,Lopt_native
Lopt_inline_body:
  ldr x10,[x4,FNDESC_CODE]
  ldrh w0,[x10]
  cmp w0,OP_SaveArgs
  b.EQ Lopt_inline_arguments
  ldr x11,[x4,FNDESC_CODE_END]
  sub x12,x11,x10
  // In a checked method arm, use the arm's inlining budget for
  // nested calls. Each frame already has its own exit map.
  ldr x15,[CTX,OPT_MCALL]
  cbz x15,76f
  mov x15,0
  cmp x12,4000
  b 77f
76:
  ldr x15,[CTX,OPT_DIAMOND]
  // A conditional arm can build a whole object too.
  ldrh w0,[BCP]
  cmp w0,OP_New
  csel x15,x15,xzr,NE
  // f.call mostly runs the constructor of a base class: simple but long.
  opt_forwarded BCP,0
  mov w0,2048
  mov w1,1024
  csel w0,w0,w1,EQ
  cmp x12,x0
77:
  b.HI Lopt_invoke
  stp x10,x11,[sp,-32]!
  str x15,[sp,16]
  bl Lopt_callee_scope
  ldr x15,[sp,16]
  ldp x10,x11,[sp],32
  ldr x0,[CTX,OPT_SCOPED]
  cbz x0,78f
  cbz x14,Lopt_mutate
78:
  ldr x12,[CTX,JIT_OPLEN]
  adr x13,Lopt_inline_ops
  mov x7,0
  mov x8,0
  mov x16,0
  mov w17,0
Lopt_inline_scan:
  cmp x10,x11
  b.HS Lopt_invoke
  ldrh w0,[x10],2
  cmp w0,OP_Return
  b.NE 11f
  cbnz x8,15f
  cmp x10,x7
  b.NE Lopt_inline_receiver
  // A single guard may return before the loop starts.
  mov x8,x10
  mov w17,0
  b Lopt_inline_scan
15:
  b Lopt_inline_receiver
11:
  // A polymorphic call needs the standalone loop's dispatch and
  // hoisting pass. Keep that loop in its own optimized region.
  cmp w0,OP_Call
  b.NE 18f
  ldur x1,[x10,4]
  cmn x1,1
  b.NE 18f
  orr w17,w17,0x10000
18:
  sub w1,w0,OP_GetPrivate
  cmp w1,OP_SetPrivate-OP_GetPrivate
  b.HI 17f
  // Only a field that the site has found has a guarded form.
  ldr x1,[x10,PRIVATE_SITE_KIND]
  sub x2,x1,1
  tbz x1,0,19f
  b Lopt_invoke
19:
  tbz x2,63,2f
  cmp w0,OP_SetPrivate
  b.EQ Lopt_invoke
  ldrh w1,[x10,PRIVATE_SITE_RECORD]
  cbz w1,Lopt_invoke
  tbnz w1,0,Lopt_invoke
  b 2f
17:
  // The step of a loop is its test. The code before the body calls a next
  // method, which never runs here.
  cmp w0,OP_IterNext
  b.NE 172f
  cbnz x15,Lopt_invoke
  sub x1,x10,2
  ldr x2,[x1,STEP_CALL]
  cbnz x2,Lopt_invoke
  add w17,w17,1
  ldrsw x2,[x1,STEP_JUMP]
  add x1,x1,x2,lsl 1
  add x10,x1,STEP_JUMP+4
  b Lopt_inline_scan
172:
  sub w1,w0,OP_JmpIfPresent
  cmp w1,OP_JmpIfNullish-OP_JmpIfPresent
  b.HI 171f
  cbnz x15,Lopt_invoke
  add w17,w17,1
  b 2f
171:
  sub w1,w0,OP_Jmp
  cmp w1,OP_JmpIfFalse-OP_Jmp
  cinc w17,w17,LS
  cmp w0,OP_JmpLoop
  b.NE 16f
  cbnz x16,Lopt_invoke
  ldr x1,[CTX,OPT_CHILD]
  cbnz x1,Lopt_invoke
  ldr x1,[CTX,OPT_RECORD]
  cbnz x1,Lopt_invoke
  cmp w17,1
  b.NE Lopt_invoke
  cbz x14,Lopt_mutate
  sub x16,x10,2
  // The code between a loop over values and its end handles exceptions.
  ldrsw x1,[x10]
  add x1,x10,x1,lsl 1
  ldrh w2,[x1,4]!
  cmp w2,OP_IterNext
  b.NE 2f
  ldrsw x2,[x1,STEP_END]
  add x1,x1,x2,lsl 1
  add x10,x1,STEP_END+4
  b Lopt_inline_scan
16:
  cmp w0,OP_SetNamed
  b.NE 161f
  sub x0,x10,2
  mov x1,x4
  bl Lopt_setter_at
  cbz x0,Lopt_invoke
  mov w0,OP_SetNamed
  b 2f
161:
  cmp w0,OP_GetNamed
  b.NE 162f
  sub x0,x10,2
  bl Lopt_accessor_at
  cmp x0,0
  mov w0,OP_GetNamed
  b.NE 2f
162:
  // A conditional getter may have a field read that has not run yet.
  cmp w0,OP_GetNamed
  ccmp w17,0,4,EQ
  b.NE 2f
  cbz x14,12f
  // Scan past a guarded return so we see a loop on the other path.
  sub w1,w0,OP_JmpIfTrue
  cmp w1,1
  b.HI 81f
  ldrsw x7,[x10]
  add x7,x10,x7,lsl 1
  add x7,x7,4
81:
  cbz x15,10f
  opt_call_size 2,BCP,1
  ldrh w2,[BCP,x2]
  cmp w2,OP_Return
  b.EQ 10f
  // Inside a conditional arm allow a leaf, a final call or a
  // single-latch loop with an optional early return.
  cmp w1,1
  b.HI 19f
  cmp w17,1
  b.NE Lopt_invoke
  b 2f
19:
  sub w1,w0,OP_Jmp
  cmp w1,OP_Call-OP_Jmp
  b.LS Lopt_invoke
10:
  cmp w0,OP_JmpFused
  b.NE 101f
  // The slow path never runs here.
  ldrsw x1,[x10]
  add x10,x10,x1,lsl 1
  add x10,x10,4
  b Lopt_inline_scan
101:
  cmp w0,OP_Unary
  b.EQ 2f
  sub w1,w0,OP_GetNamedArray
  cmp w1,OP_GetNamedFn-OP_GetNamedArray
  b.LS 2f
  cmp w0,OP_GetArrayLength
  b.EQ 2f
  cmp w0,OP_GetKeyed
  b.EQ 2f
  cmp w0,OP_GetNamedOwn
  b.EQ 2f
  cmp w0,OP_SetNamedOwn
  b.EQ 2f
  cmp w0,OP_SetNamedPoly
  b.EQ 2f
  cmp w0,OP_SetNamedAdd
  b.EQ 2f
  cmp w0,OP_GetNamedOutline
  b.EQ 2f
  cmp w0,OP_SetNamedOutline
  b.EQ 2f
  cmp w0,OP_Undefs
  b.EQ 2f
  sub w1,w0,OP_TestEqAny
  cmp w1,OP_TestSneAny-OP_TestEqAny
  b.LS 2f
  cmp w0,OP_GetNamedPoly
  b.EQ 2f
  cmp w0,OP_Call
  b.EQ 2f
  cmp w0,OP_GetNamedChain
  b.EQ 2f
  cmp w0,OP_GetNamedSame
  b.EQ 2f
  cmp w0,OP_GetNamedStr
  b.EQ 2f
  cmp w0,OP_GetNamedKind
  b.EQ 2f
  cmp w0,OP_GetNamedMega
  b.EQ 2f
  cmp w0,OP_New
  b.EQ 12f
  cmp w0,OP_IsNumber
  b.EQ 2f
  cmp w0,OP_IsType
  b.EQ 2f
  cmp w0,OP_TDZ
  b.EQ 2f
  cmp w0,OP_Debug
  b.EQ 2f
  cmp w0,OP_NewTarget
  b.EQ 2f
  .irp op,OP_LdaOuter,OP_LdaContext,OP_NewContext,OP_ClosureIn,OP_LdaIn,OP_NewObject,OP_InitField,OP_CloneArray,OP_CopyFields,OP_GetText,OP_Concat,OP_Append
    cmp w0,\op
    b.EQ 2f
  .endr
  cmp w0,OP_StaIn
  b.EQ 2f
  // Lopt_new_receiver decides about the context of a constructor.
  ldrh w1,[BCP]
  cmp w1,OP_New
  b.EQ 124f
  ldr x1,[CTX,OPT_SCOPED]
  tbnz x1,0,124f
  tbz x1,1,123f
  cmp w0,OP_StaContext
  b.EQ 2f
  b 123f
124:
  .irp op,OP_PushContext,OP_StaContext,OP_Closure,OP_LocalClosure
    cmp w0,\op
    b.EQ 2f
  .endr
123:
  cmp w0,OP_SuperBase
  mov w1,OP_CheckThis
  ccmp w0,w1,4,NE
  mov w1,OP_SuperNew
  ccmp w0,w1,4,NE
  mov w1,OP_SuperForward
  ccmp w0,w1,4,NE
  mov w1,OP_BindThis
  ccmp w0,w1,4,NE
  b.EQ 2f
  cmp w0,OP_ClassFields
  mov w1,OP_SuperSetter
  ccmp w0,w1,4,NE
  b.NE 123f
  // The builder decides the branch around the call.
  add x10,x10,6
  b 2f
123:
  cmp w0,OP_LdaContext
  b.EQ 2f
  cmp w0,OP_StaContext
  b.EQ 12f
  cmp w0,OP_IterOpen
  mov w1,OP_BindNext
  ccmp w0,w1,4,NE
  mov w1,OP_BindSkip
  ccmp w0,w1,4,NE
  mov w1,OP_IterClose
  ccmp w0,w1,4,NE
  mov w1,OP_RestArgs
  ccmp w0,w1,4,NE
  b.EQ 2f
  // A sum of other values needs a graph without hoisted fields.
  sub w1,w0,OP_AddAny
  cmp w1,OP_TestSneAny-OP_AddAny
  b.LS 141f
  sub w1,w0,OP_BitOrAny
  cmp w1,OP_ShrAny-OP_BitOrAny
  b.LS 141f
  cmp w0,OP_JmpIfFalse
  b.HI Lopt_invoke
12:
  cmp w0,OP_Call
  b.EQ 2f
  cmp w0,OP_GetNamed
  b.NE 122f
  sub x0,x10,2
  bl Lopt_accessor_at
  mov x1,x0
  mov w0,OP_GetNamed
  cbnz x1,2f
122:
  cmp w0,OP_NewObject
  b.EQ 2f
  cmp w0,OP_InitField
  b.EQ 2f
  cmp w0,OP_New
  b.NE 13f
  cbz x14,121f
  // The construction can stay a call, but one that needs its arguments
  // object always does.
  ldur x1,[x10,4]
  sub x2,x1,1
  tbnz x2,63,122f
  ldr x1,[x1,FNDESC_CODE]
  ldrh w1,[x1]
  cmp w1,OP_SaveArgs
  b.EQ Lopt_invoke
122:
  add x10,x10,IC_NEW
  ldrh w0,[x10],2
  cmp w0,OP_NewResult
  b.NE Lopt_invoke
  b 2f
121:
  bl Lopt_inline_new
  b 2f
13:
  cmp w0,OP_Not
  b.NE 14f
  opt_skip_not x10,w1,x2,Lopt_invoke
  b Lopt_inline_scan
14:
  cmp w0,OP_Mov
  b.EQ 2f
  cmp w0,OP_LdaContext
  b.EQ 2f
  cmp w0,OP_StaContext
  b.NE 142f
  // A binding that changes cannot stay in a register.
141:
  cbz x14,Lopt_mutate
  b 2f
142:
  // An untyped operator has no form in the first graph either.
  sub w1,w0,OP_AddAny
  cmp w1,OP_TestSneAny-OP_AddAny
  b.LS 141b
  cmp w0,OP_LdaLate
  b.EQ 2f
  sub w1,w0,OP_Jmp
  cmp w1,OP_JmpIfFalse-OP_Jmp
  b.LS 2f
  cmp w0,OP_SetKeyed
  b.EQ 2f
  cmp w0,OP_Unary
  b.EQ 2f
  cmp w0,OP_GetNamedPoly
  b.EQ 2f
  cmp w0,OP_SetNamedPoly
  b.EQ 2f
  cmp w0,OP_GetNamed
  b.NE 15f
  ldr x1,[CTX,OPT_RECORD]
  cbnz x1,2f
15:
  ldrb w1,[x13,x0]
  tbz w1,0,Lopt_invoke
  tbz w1,4,2f
  cmp w0,OP_SetNamedOwn
  mov w1,OP_SetNamedOutline
  ccmp w0,w1,4,NE
  b.NE Lopt_invoke
2:
  ldrb w1,[x12,x0]
  add x10,x10,x1
  b Lopt_inline_scan
Lopt_inline_receiver:
  ldrh w0,[BCP]
  cmp w0,OP_New
  b.EQ Lopt_new_receiver
  cmp w0,OP_SuperNew
  mov w1,OP_SuperForward
  ccmp w0,w1,4,NE
  b.EQ Lopt_super_receiver
  cmp w0,OP_GetNamed
  mov w1,OP_SetNamed
  ccmp w0,w1,4,NE
  b.EQ Lopt_find_accessor
  opt_forwarded BCP,0
  b.EQ Lopt_forward_receiver
  ldrsh x10,[BCP,2]
  neg x10,x10
  sub x11,x10,3
  ldr x0,[CTX,OPT_RECORD]
  cbz x0,4f
  add x0,x11,1
  ldr w0,[STA,x0,lsl 2]
  ldr x1,[CTX,OPT_RECV]
  cmp x0,x1
  b.NE Lopt_fail
4:
  ldr w1,[STA,x11,lsl 2]
  cbz w1,Lopt_fail
  mov w0,SSAOP_TARGET
  opt_node x5,x1
  ldrb w2,[x5,NODE_OP]
  cmp w2,OP_ClosureIn
  b.NE 41f
  // This region has made the closure, so it needs no guard.
  cbz x14,Lopt_mutate
  ldr x2,[x5,NODE_IMM]
  cmp x2,x4
  b.NE Lopt_invoke
  cbz x16,Lopt_inline
  b Lopt_invoke
41:
  cbz x14,5f
  // A method load in the body already proved that this is an object.
  ldrb w2,[x5,NODE_OP]
  cmp w2,SSAOP_CONST
  b.EQ 193f
  cmp w2,SSAOP_CHAIN
  b.EQ 19f
  cmp w2,OP_GetNamedSame
  b.EQ 19f
  // The code of a private method is strict, so any receiver will do.
  cmp w2,OP_GetNamedOwn
  b.NE 42f
  add x2,CTX,OPT_KEYS
  ldr x2,[x2,x1,lsl 3]
  if_private x2,x3,20f
  b Lopt_invoke
42:
  // Check any other callee here. It may not be a function when this
  // arm does not run.
  cmp w2,SSAOP_SLOT
  mov w3,OP_LdaContext
  ccmp w2,w3,4,NE
  b.EQ 18f
  cmp w2,OP_LdaGlobal
  b.NE Lopt_invoke
  ldr x2,[CTX,OPT_BINDINGS]
  cbnz x2,5f
18:
  add x11,x11,1
  ldr w2,[STA,x11,lsl 2]
  opt_node x2,x2
  ldrb w3,[x2,NODE_OP]
  cmp w3,SSAOP_CONST
  b.NE Lopt_invoke
  ldr x2,[x2,NODE_IMM]
  cmp x2,JS_TAG
  b.NE Lopt_invoke
  b 20f
193:
  // A constant callee needs no guard in strict code.
  cbnz x16,Lopt_invoke
  ldr x3,[x4,FLAGS]
  tbz x3,14,Lopt_invoke
  ldr x3,[x5,NODE_IMM]
  and x3,x3,0xffffffffffff
  ldr x3,[x3,8]
  cmp x3,x4
  b.NE Lopt_invoke
  b Lopt_inline
19:
  ldr w3,[x5,NODE_A]
  cmp w2,OP_GetNamedSame
  b.EQ 191f
  opt_node x3,x3
  ldr w3,[x3,NODE_A]
191:
  add x11,x11,1
  ldr w2,[STA,x11,lsl 2]
  cmp w2,w3
  b.EQ 20f
  // A method of super gets another receiver. In strict code it can be a
  // primitive.
  opt_node x3,x3
  ldrb w3,[x3,NODE_OP]
  cmp w3,OP_SuperBase
  b.EQ 192f
  cmp w3,SSAOP_CONST
  b.NE Lopt_invoke
192:
  ldr x3,[x4,FLAGS]
  tbz x3,14,Lopt_invoke
20:
Lopt_inline_target:
  cbz x16,17f
  cmp w17,1
  b.NE Lopt_invoke
  bl Lopt_unary
  mov x0,LOOP_BYTES
  bl Ljit_alloc
  ldrsw x1,[x16,2]
  add x1,x16,x1,lsl 1
  add x1,x1,6
  stp x1,x16,[x0,LOOP_START]
  ldr x1,[CTX,OPT_DEPTH]
  add x1,x1,1
  str x1,[x0,LOOP_LEVEL]
  str x0,[CTX,OPT_CHILD]
  b Lopt_inline
17:
  bl Lopt_unary
  b Lopt_inline
5:
Lopt_inline_hoisted:
  bl Lopt_receiver
// x4 = callee descriptor. Save the caller's STA, BCP, descriptor and
// slot count on the compiler stack. OPT_FRAME links snapshots to these maps.
// Re-enter Lopt_bytecode with a fresh STA and w24 = 0. Keep x26 and x27.
Lopt_inline:
  ldr x11,[x4,FNDESC_CODE]
  ldr x12,[x4,FNDESC_CODE_END]
  sub x11,x12,x11
  cmp x11,4000
  b.HI Lopt_fail
  ldr x9,[CTX,OPT_DEPTH]
  add x9,x9,1
  str x9,[CTX,OPT_DEPTH]
  ldrh w0,[BCP]
  cmp w0,OP_Call
  b.NE 5f
  ldr x0,[CTX,OPT_SCOPED]
  tbz x0,0,5f
  bl Lopt_defer_factory
5:
  ldr x1,[CTX,OPT_DESC]
  ldr x2,[CTX,OPT_NREGS]
  stp x1,x2,[sp,-16]!
  stp STA,BCP,[sp,-16]!
  mov x0,sp
  str x0,[CTX,OPT_FRAME]
  str x4,[CTX,OPT_DESC]
  // Errors need the whole chain of calls.
  ldr x0,[x1,FNDESC_CODE]
  sub x0,BCP,x0
  mov x1,JIT_LOG
  add x1,x1,CTX
  ldr w2,[x1,LOG_FRAMES]
  cmp w2,JIT_LOG_FRAMES
  b.HS Lopt_fail
  cmp x9,OPT_CHAIN_MAX
  b.HS Lopt_fail
  add w11,w2,1
  str w11,[x1,LOG_FRAMES]
  add x1,x1,x2,lsl 4
  add x11,CTX,x9,lsl 2
  add x11,x11,OPT_CHAIN&0xf000
  add x11,x11,OPT_CHAIN&0xfff
  ldur w9,[x11,-4]
  str w2,[x11]
  str x4,[x1,LOG_FRAME]
  stp w9,w0,[x1,LOG_FRAME+8]
  ldr x11,[x4,FNDESC_FRAME]
  cmp x11,1024
  b.HI Lopt_fail
  lsr x11,x11,3
  str x11,[CTX,OPT_NREGS]
  ldr x12,[x4,FNDESC_NPARAMS]
  // A getter has no argument and a setter one.
  ldrh w0,[BCP]
  ldrh w13,[BCP,4]
  cmp w0,OP_GetNamed
  csel w13,wzr,w13,EQ
  cmp w0,OP_SetNamed
  csinc w13,w13,wzr,NE
  opt_forwarded BCP,0
  cset w14,EQ
  sub w13,w13,w14
  ldr w0,[CTX,OPT_FRESH]
  cbnz w0,4f
  cmp x13,x12
  b.HS 4f
  // A missing argument is undefined. An exit finds it in its home.
  cbnz w14,Lopt_fail
  stp x4,x11,[sp,-32]!
  stp x12,x13,[sp,16]
  bl Lopt_no_argument
  ldp x12,x13,[sp,16]
  ldp x4,x11,[sp],32
  mov w14,0
4:
  ldr BCP,[x4,FNDESC_CODE]
  mov x9,x11
  bl Lopt_map_size
  lsl x0,x11,2
  mov x11,x9
  bl Ljit_alloc
  add x1,STA,x10,lsl 2
  mov STA,x0
  ldr x2,[sp,8]
  ldrh w2,[x2]
  cmp w2,OP_New
  mov w0,OP_SuperNew
  ccmp w2,w0,4,NE
  b.EQ 32f
  cmp w2,OP_SuperForward
  b.NE 3f
  // Lopt_forwarded leaves the count below the arguments.
  ldur w13,[x1,-4]
32:
  // An exit before OP_SuperForward needs all arguments in the frame.
  ldr x2,[x4,FLAGS]
  tst x2,DEFAULT_CTOR
  b.EQ 33f
  cmp w13,w11
  b.HI Lopt_fail
  mov w12,w13
33:
  ldr w2,[CTX,OPT_FRESH]
  cbnz w2,2f
  add BCP,BCP,8
  b 2f
3:
  cbz w14,31f
  ldr w2,[x1],4
  b 2f
31:
  ldur w2,[x1,-8]
  opt_node x3,x2
  ldrb w0,[x3,NODE_OP]
  cmp w0,SSAOP_CONST
  b.NE 2f
  ldr x3,[x3,NODE_IMM]
  sub x3,x3,JS_TAG
  cmp x3,1
  b.HI 2f
  ldr x3,[x4,FLAGS]
  tbnz x3,14,2f
  // A nested exit reads this from the caller's outgoing frame.
  mov x9,x1
  mov w0,SSAOP_ROOT
  mov x4,0
  bl Lopt_input
  mov w1,NODE_PRE
  strb w1,[x5,NODE_FLAGS]
  mov x1,x9
  mov w2,w0
  stur w2,[x1,-8]
2:
  ldur w3,[x1,-12]
  add x0,STA,x11,lsl 2
  stp w2,w3,[x0,4]
  // The value of an assignment does not depend on its setter.
  ldr x2,[sp,8]
  ldrh w2,[x2]
  cmp w2,OP_SetNamed
  b.NE 21f
  str w24,[x0]
21:
  mov x24,0
  ldr w2,[CTX,OPT_FRESH+4]
  str xzr,[CTX,OPT_FRESH]
1:
  cbz x12,Lopt_bytecode
  sub x12,x12,1
  // A constructor can get fewer arguments.
  mov w0,w2
  cmp x12,x13
  b.HS 5f
  ldr w0,[x1,x12,lsl 2]
5:
  str w0,[STA,x12,lsl 2]
  b 1b

// f.call(receiver, ...args) with a known f runs its body in place.
// The interpreter shifts the arguments in the same outgoing frame, so
// the callee keeps its base and an exit only has to correct the count.
Lopt_forward:
  ldrsh x9,[BCP,2]
  neg x9,x9
  add x9,STA,x9,lsl 2
  ldur w0,[x9,-8]
  cbz w0,Lopt_fail
  opt_node x0,x0
  ldrb w1,[x0,NODE_OP]
  cmp w1,SSAOP_CHAIN
  mov w2,OP_GetNamedChain
  ccmp w1,w2,4,NE
  mov w2,OP_GetNamedSame
  ccmp w1,w2,4,NE
  mov w2,OP_LdaContext
  ccmp w1,w2,4,NE
  b.NE Lopt_invoke
  // A missing receiver needs the global object.
  ldr w1,[x9]
  cbz w1,Lopt_fail
  opt_node x1,x1
  ldrb w1,[x1,NODE_OP]
  cmp w1,SSAOP_CONST
  b.EQ Lopt_invoke
  ldrb w1,[x0,NODE_OP]
  ldr x4,[x0,NODE_IMM]
  cmp w1,OP_GetNamedSame
  b.EQ 1f
  cmp w1,OP_LdaContext
  b.EQ 3f
  bl Lopt_chain_target
  b 2f
3:
  // The guard of the target checks this guess.
  ldur w0,[x9,-8]
  bl Lopt_bound_now
  mov x11,0
  bl Lopt_function_target
  b 2f
1:
  mov x11,0
  ldr w0,[x4,4]
  ldr w1,[S,MEMBER_EPOCH]
  cmp w0,w1
  b.NE 2f
  ldr x0,[x4,24]
  ldr x0,[x0]
  bl Lopt_function_target
2:
  cbz x11,Lopt_invoke
  ldr x0,[x11,FNDESC_NPARAMS]
  ldrh w1,[BCP,4]
  cmp x0,x1
  b.HS Lopt_invoke
  ldr x14,[CTX,OPT_MUTABLE]
  cbz x14,Lopt_mutate
  mov x4,x11
  b Lopt_inline_body
Lopt_forward_receiver:
  cbnz x16,Lopt_invoke
  ldrsh x10,[BCP,2]
  neg x10,x10
  add x9,STA,x10,lsl 2
  mov x17,x4
  ldur w1,[x9,-12]
  cbz w1,Lopt_fail
  mov w0,SSAOP_BUILTIN
  mov w4,NativeCall
  bl Lopt_unary
  ldur w1,[x9,-8]
  mov w0,SSAOP_TARGET
  mov x4,x17
  bl Lopt_unary
  // Only a sloppy callee converts a primitive receiver. The this of a
  // sloppy caller is an object already.
  ldr x0,[x17,FLAGS]
  tbnz x0,14,1f
  ldr w1,[x9]
  ldr x0,[CTX,OPT_DESC]
  ldr x0,[x0,FLAGS]
  tbnz x0,14,2f
  ldr x0,[CTX,OPT_NREGS]
  add x0,x0,FRAME_THIS/8
  ldr w0,[STA,x0,lsl 2]
  cmp w0,w1
  b.EQ 1f
2:
  mov w0,SSAOP_THIS
  mov x4,0
  bl Lopt_unary
1:
  mov x4,x17
  b Lopt_inline

// Set EQ for the native lookups that need no call frame.
.macro opt_lookup id,tmp
  mov \tmp,NativeRef+ArrayIs
  cmp \id,\tmp
  mov \tmp,CollectionMethods+1    // Set.prototype.has
  ccmp \id,\tmp,4,NE
  mov \tmp,CollectionMethods+17   // Map.prototype.has
  ccmp \id,\tmp,4,NE
  mov \tmp,CollectionMethods+24   // Map.prototype.get
  ccmp \id,\tmp,4,NE
  mov \tmp,CollectionMethods+33   // WeakSet.prototype.has
  ccmp \id,\tmp,4,NE
  mov \tmp,CollectionMethods+49   // WeakMap.prototype.has
  ccmp \id,\tmp,4,NE
  mov \tmp,CollectionMethods+56   // WeakMap.prototype.get
  ccmp \id,\tmp,4,NE
.endm

// Set EQ for the tests of one number that Lopt_number_test builds.
.macro opt_number_test id,tmp
  mov \tmp,NativeRef+IsInteger
  cmp \id,\tmp
  .irp name,IsNaN,IsFinite,GlobalNaN,GlobalFinite
  mov \tmp,NativeRef+\name
  ccmp \id,\tmp,4,NE
  .endr
.endm

// Express a test of the number at x9 with arithmetic. The difference of an
// infinity and itself is NaN.
// In: x4 = id, x9 = arguments
Lopt_number_test:
  ldr w10,[x9]
  cbz w10,Lopt_fail
  opt_mark x10,NODE_NUM
  mov w2,w10
  mov w11,OP_TestSne-OP_TestLt
  cmp w4,NativeRef+IsNaN
  mov w0,NativeRef+GlobalNaN
  ccmp w4,w0,4,NE
  b.EQ 3f
  mov w0,NativeRef+IsInteger
  cmp w4,w0
  b.NE 2f
  mov w1,w10
  mov x4,NativeRef+Trunc
  mov w0,SSAOP_INTRINSIC
  bl Lopt_unary
  mov w2,w0
2:
  mov w1,w10
  mov x4,0
  mov w0,OP_Sub
  bl Lopt_binary
  mov w10,w0
  opt_mark x10,NODE_NUM
  mov x4,0
  bl Lopt_new_constant
  mov w2,w0
  mov w11,OP_TestSeq-OP_TestLt
3:
  mov w1,w10
  mov w4,w11
  mov w0,SSAOP_BOOL
  bl Lopt_binary
  b Lopt_result

Lopt_native:
  sub x4,x4,JS_TAG
  ldrh w8,[BCP,4]
  cmp x4,NativeCall
  ccmp w8,0,4,EQ
  b.NE Lopt_forward
  sub w9,w4,NativeRef+ViewMethods+6
  cmp w9,20
  b.LO Lopt_view_method
  cmp w4,NativeRef+Big
  ccmp w8,1,0,EQ
  b.EQ Lopt_bigint_call
  cmp w4,NativeRef+ToNumber
  ccmp w8,1,0,EQ
  b.EQ Lopt_bigint_number
  sub w9,w4,BigIntN
  cmp w9,BigUintN-BigIntN
  ccmp w8,2,0,LS
  b.EQ Lopt_bigint_call
  cbz w8,Lopt_date_method
  cmp w8,1
  b.NE 1f
  opt_lookup w4,w9
  b.EQ Lopt_lookup
  opt_number_test w4,w9
  b.EQ Lopt_native_target
  sub w9,w4,StringMethods+STRING_METHOD_codePointAt
  cmp w9,1
  b.LS Lopt_text_native
  cmp w4,ArrayMethods+ARRAY_AT
  mov w9,NativeRef+TypedMethods+ARRAY_AT
  ccmp w4,w9,4,NE
  b.EQ Lopt_at_native
1:
  jit_native w4,w8,w9,Lopt_native_target,Lopt_invoke
Lopt_native_target:
  ldrsh x9,[BCP,2]
  neg x9,x9
  add x9,STA,x9,lsl 2
  ldur w1,[x9,-12]
  cbz w1,Lopt_fail
  opt_node x5,x1
  mov w0,SSAOP_BUILTIN
  ldrb w2,[x5,NODE_FLAGS]
  tbz w2,0,1f
  bl Lopt_receiver
  b 2f
1:
  bl Lopt_unary
2:
  cmp w4,ArrayCtor
  b.NE 21f
  mov w0,SSAOP_INTRINSIC
  bl Lopt_input
  cmp w28,OP_New
  b.NE Lopt_result
  add BCP,BCP,IC_NEW+2
  b Lopt_result
21:
  ldrsh x9,[BCP,2]
  neg x9,x9
  add x9,STA,x9,lsl 2
  opt_number_test w4,w0
  b.EQ Lopt_number_test
  cmp w4,ArrayMethods+ARRAY_AT
  mov w0,NativeRef+TypedMethods+ARRAY_AT
  ccmp w4,w0,4,NE
  b.EQ Lopt_at_element
  cmp w4,ArrayMethods+11
  b.LS 4f
  ldr w1,[x9]
  cbz w1,Lopt_fail
  opt_mark x1,NODE_NUM
  cmp w4,NativeRef+ParseInt
  b.NE 20f
  opt_mark x1,NODE_INDEX
  mov w2,0
  b 3f
20:
  cmp w4,StringMethods+STRING_METHOD_at
  b.HI 21f
  ldur w2,[x9,-8]
  cbz w2,Lopt_fail
  opt_mark x1,NODE_INDEX
  cmp w4,StringMethods+STRING_METHOD_codePointAt
  b.LO 3f
  orr x4,x4,TEXT_ELEMENT
  b 3f
21:
  mov w2,0
  ldrh w8,[BCP,4]
  cmp w8,1
  b.EQ 3f
  ldr w2,[x9,4]
  cbz w2,Lopt_fail
  opt_mark x2,NODE_NUM
3:
  mov w0,SSAOP_INTRINSIC
  bl Lopt_binary
  b Lopt_result
4:
  // A call between the lookup and the builtin could change the array.
  ldur w1,[x9,-8]
  cbz w1,Lopt_fail
  ldur w2,[x9,-12]
  ldr x3,[CTX,OPT_COUNT]
41:
  cmp x3,x2
  b.LS 42f
  opt_node x5,x3
  ldrb w0,[x5,NODE_OP]
  cmp w0,OP_Call
  b.EQ Lopt_fail
  sub x3,x3,1
  b 41b
42:
  opt_node x2,x2
  ldrb w0,[x2,NODE_OP]
  cmp w0,OP_GetNamedArray
  b.NE Lopt_fail
  ldr w0,[x2,NODE_A]
  cmp w0,w1
  b.NE Lopt_fail
  cmp w4,ArrayMethods+11
  b.EQ 5f
  ldr x0,[CTX,OPT_RESIZE]
  orr x0,x0,1
  str x0,[CTX,OPT_RESIZE]
  tbz x0,1,7f
  // Loop-invariant lengths and elements must refer to other arrays.
  ldr x8,[CTX,OPT_COUNT]
6:
  opt_node x5,x8
  ldrb w0,[x5,NODE_OP]
  cmp w0,SSAOP_ARRAY
  b.NE 61f
  ldr w2,[x5,NODE_IMM]
  cbnz w2,61f
  ldr w2,[x5,NODE_A]
  cmp w2,w1
  b.EQ Lopt_mutate
  // The check runs before the loop, so it needs an array from there.
  opt_node x2,x1
  ldrb w2,[x2,NODE_FLAGS]
  and w2,w2,NODE_PRE|NODE_PHI
  cmp w2,NODE_PRE
  b.NE Lopt_mutate
  ldr w2,[x5,NODE_A]
  mov w0,SSAOP_DISJOINT
  bl Lopt_binary
  mov w2,NODE_PRE
  strb w2,[x5,NODE_FLAGS]
61:
  subs x8,x8,1
  b.NE 6b
7:
  str xzr,[CTX,OPT_RESTART]
  mov w2,0
  cmp w4,ArrayMethods+2
  b.EQ 3b
5:
  ldr w2,[x9]
  cbz w2,Lopt_fail
  b 3b

// A direct call needs a known target and room for all incoming values.
.macro opt_frame_fit target,argc,size,miss
  tbnz \target,63,\miss
  ldr \size,[\target,FNDESC_NPARAMS]
  cmp \size,\argc
  b.HI \miss
  ldr \size,[\target,FNDESC_FRAME]
  cmp \size,4000
  b.HS \miss
  cmp \size,\argc,lsl 3
  b.LO \miss
.endm

// The same for a constructor, which can also get fewer arguments.
.macro opt_new_fit target,argc,size,miss
  tbnz \target,63,\miss
  ldr \size,[\target,FNDESC_NPARAMS]
  cmp \size,24
  b.HI \miss
  ldr \size,[\target,FNDESC_FRAME]
  cmp \size,4000
  b.HS \miss
  cmp \size,\argc,lsl 3
  b.LO \miss
.endm

// In a conditional arm that has not run, leave at the call and wait for
// feedback, unless many such exits brought none.
Lopt_unknown_callee:
  ldur x0,[BCP,6]
  cbnz x0,Lopt_invoke
  ldr x0,[CTX,OPT_DEPTH]
  cbnz x0,Lopt_invoke
  ldr x0,[CTX,OPT_DIAMOND]
  cbz x0,Lopt_invoke
  bl Lopt_cold_spent
  cbz w0,Lopt_untrained_arm
// Property accesses without a useful guard are calls too, as they can run
// user code. They keep the receiver in NODE_B, a keyed read or a stored value
// in NODE_C and the key of a keyed store in NODE_A.
// Keep the outgoing frame below the spill slots. The caller owns the
// return snapshot, so an exit on the result cannot repeat the call.
Lopt_invoke:
  ldr x0,[CTX,OPT_DEFER]
  cbnz x0,Lopt_undefer
  // Scans of a callee use w28.
  ldrh w28,[BCP]
  cmp w28,OP_SuperNew
  mov w0,OP_SuperForward
  ccmp w28,w0,4,NE
  b.EQ Lopt_fail
  // The runtime would use the object read as the receiver of a getter.
  cmp w28,OP_GetNamed
  b.NE 72f
  opt_super_site w0,x1
  b.EQ Lopt_fail
72:
  ldr x0,[CTX,OPT_BINDINGS]
  cbnz x0,Lopt_mutate
  ldr x0,[CTX,OPT_DEPTH]
  cbz x0,7f
  ldr x1,[CTX,OPT_RECORD]
  cbnz x1,Lopt_fail
  ldr x1,[CTX,OPT_MUTABLE]
  cbz x1,Lopt_mutate
  b 71f
7:
  // Only calls and method reads count as such in the first graph.
  cmp w28,OP_GetNamed
  mov w1,OP_Binary
  ccmp w28,w1,4,NE
  mov w1,OP_Unary
  ccmp w28,w1,4,NE
  mov w1,OP_Mod
  ccmp w28,w1,4,NE
  b.EQ 72f
  opt_unary_operator w28,w1
  b.EQ 72f
  sub w1,w28,OP_AddAny
  cmp w1,OP_TestSneAny-OP_AddAny
  b.LS 72f
  sub w1,w28,OP_BitOrAny
  cmp w1,OP_ShrAny-OP_BitOrAny
  b.HI 70f
72:
  ldr x1,[CTX,OPT_MUTABLE]
  cbz x1,Lopt_mutate
70:
  // An arm or a branch can get here with the position of an earlier
  // instruction. Exits after the call resume behind this one.
  ldr x1,[CTX,JIT_CODE]
  sub x1,BCP,x1
  stp x1,x1,[CTX,JIT_POS]
71:
  ldr x1,[CTX,OPT_AREA]
  ldrh w9,[BCP,4]
  cmp w28,OP_Call
  ccmp x9,24,0,EQ
  b.HI Lopt_fail
  // A final call can write straight to the bytecode frame. It has
  // no live continuation, so spills and an exit map are unnecessary.
  mov x12,0
  mov x13,0
  cmp w28,OP_New
  b.EQ 8f
  cmp w28,OP_Call
  csel w9,w9,wzr,EQ
  b.NE 8f
  ldr x2,[CTX,OPT_LOOP]
  ldr x3,[CTX,JIT_TRY]
  orr x2,x2,x3
  ldr x3,[CTX,OPT_MCALL]
  orr x2,x2,x3
  orr x2,x2,x0
  cbnz x2,8f
  add x0,BCP,14
  bl Lopt_final
  b.NE 8f
  // The second arm still has to reach the join.
  ldr x2,[CTX,OPT_DIAMOND]
  cbz x2,82f
  ldr x2,[x2,DIAMOND_ELSE]
  cbz x2,8f
82:
  ldrsh x12,[BCP,2]
  lsl x12,x12,3
  ldr x2,[CTX,JIT_FRAME]
  add x12,x2,x12
  cmp x12,x9,lsl 3
  b.LO Lopt_fail
  add x12,x12,80
  b 9f
8:
  mov x0,x9
  cmp w28,OP_New
  b.NE 81f
  // Leave room for the parameters without an argument.
  ldur x2,[BCP,6]
  sub x3,x2,1
  tbnz x3,63,81f
  ldr x2,[x2,FNDESC_NPARAMS]
  cmp x2,24
  b.HI 81f
  cmp x2,x9
  csel x0,x2,x9,HI
81:
  add x0,x0,11
  and x0,x0,-2
  lsl x0,x0,3
  cmp x0,x1
  csel x0,x0,x1,HS
  str x0,[CTX,OPT_AREA]
  str x0,[CTX,OPT_SPILLS]
  cmp w28,OP_Call
  mov w0,OP_New
  ccmp w28,w0,4,NE
  b.NE 30f
9:
  ldrsh x10,[BCP,2]
  neg x10,x10
  add x10,STA,x10,lsl 2
  // For f.call(receiver, ...args), write f, receiver and the forwarded
  // arguments directly to the outgoing frame. Keep the original exit map.
  cmp w28,OP_Call
  b.NE 92f
  cbz x9,92f
  ldur x0,[BCP,6]
  sub x0,x0,JS_TAG
  cmp x0,NativeCall
  b.NE 92f
  ldur w1,[x10,-12]
  cbz w1,Lopt_fail
  mov w0,SSAOP_BUILTIN
  mov w4,NativeCall
  bl Lopt_unary
  ldur w13,[x10,-8]
  cbz w13,Lopt_fail
  sub x9,x9,1
  add x10,x10,4
92:
  mov x11,-3
1:
  // New creates the receiver in the outgoing frame.
  cmp w28,OP_New
  ccmn x11,2,0,EQ
  b.EQ 2f
  cmp x11,-1
  b.EQ 2f
  cmn x11,2
  ccmp x13,0,4,EQ
  cinc x0,x11,NE
  ldr w1,[x10,x0,lsl 2]
  cbz w1,Lopt_fail
  mov w0,SSAOP_ARG
  add x4,x11,11
  lsl x4,x4,3
  cbz x12,11f
  sub x4,x12,x4
  mvn x4,x4
11:
  bl Lopt_unary
2:
  add x11,x11,1
  cmp x11,x9
  b.LT 1b
30:
  // A guard can restart pure instructions. A call that throws needs
  // the exact state at the call, including handler-only inputs.
  bl Lopt_throws
  mov x9,x24
  mov w0,OP_Call
  mov x4,BCP
  bl Lopt_input
  mov x24,x0
  cmp w28,OP_Call
  mov w1,OP_New
  ccmp w28,w1,4,NE
  b.EQ 39f
  mov w0,0
  cmp w28,OP_Unary
  b.EQ 38f
  opt_unary_operator w28,w1
  b.EQ 38f
  bl Lopt_operand
38:
  opt_node x5,x24
  str w0,[x5,NODE_B]
  // Names are constants of this function, not of the frame's.
  add x8,CTX,OPT_KEYS
  add x8,x8,x24,lsl 3
  ldr x10,[CTX,OPT_DESC]
  ldr x11,[CTX,JIT_OPLEN]
  ldrb w11,[x11,x28]
  cmp w11,IC_GET
  b.NE 31f
  ldr x10,[x10,FNDESC_CONSTS]
  ldrh w1,[BCP,4]
  add x10,x10,x1,lsl 3
  str x10,[x8]
  b 6f
31:
  cbz x9,Lopt_fail
  str x10,[x8]
  str w9,[x5,NODE_C]
  cmp w11,IC_SET
  mov w0,OP_SetKeyed
  ccmp w28,w0,4,NE
  b.NE 6f
  mov x24,x9
  cmp w28,OP_SetKeyed
  b.EQ 32f
  // The runtime takes the name from the frame.
  ldr x0,[CTX,OPT_DEPTH]
  cbnz x0,Lopt_fail
  b 6f
32:
  ldrsh x0,[BCP,4]
  bl Lopt_slot
  str w0,[x5,NODE_A]
  b 6f
39:
  cmp w28,OP_New
  b.NE 40f
  // The constructor call returns the resolved NewResult.
  add BCP,BCP,IC_NEW+2
  ldr x0,[CTX,OPT_DEPTH]
  cbnz x0,61f
  ldr x0,[CTX,JIT_POS]
  add x0,x0,IC_NEW+6
  b 51f
40:
  cbz x13,401f
  str w13,[x5,NODE_A]
  b 4f
401:
  // The method load already guarded its receiver as an object.
  ldrsh x10,[BCP,2]
  neg x10,x10
  add x10,STA,x10,lsl 2
  ldur w0,[x10,-12]
  str w0,[x5,NODE_A]
  opt_node x2,x0
  ldrb w1,[x2,NODE_OP]
  cmp w1,SSAOP_CACHED
  b.NE 41f
  // A cached method immediately after a case uses that receiver.
  sub x2,x2,NODE_SIZE
  ldrb w1,[x2,NODE_OP]
  cmp w1,SSAOP_CASE
  b.NE 4f
  ldr w0,[x2,NODE_A]
  b 42f
41:
  cmp w1,SSAOP_CHAIN
  mov w3,SSAOP_DISPATCH
  ccmp w1,w3,4,NE
  b.NE 43f
  ldr w0,[x2,NODE_A]
  cmp w1,SSAOP_DISPATCH
  b.EQ 42f
  opt_node x0,x0
  ldr w0,[x0,NODE_A]
42:
  ldur w1,[x10,-8]
  cmp w0,w1
  b.NE 4f
  opt_mark x24,NODE_CHECKED
  b 4f
43:
  // A plain call has an undefined receiver in the outgoing frame.
  ldur w0,[x10,-8]
  opt_node x1,x0
  ldrb w2,[x1,NODE_OP]
  cmp w2,SSAOP_CONST
  b.NE 4f
  ldr x1,[x1,NODE_IMM]
  cmp x1,JS_TAG
  b.NE 4f
  // Keep the target and undefined receiver live until direct call setup.
  ldr x1,[CTX,OPT_HANDLED]
  cbnz x1,4f
  ldur x1,[BCP,6]
  cbz x1,4f
  ldrh w3,[BCP,4]
  opt_frame_fit x1,x3,x2,4f
  sub x1,x5,x3,lsl 5
  sub x1,x1,64
  ldrb w2,[x1,NODE_OP]
  cmp w2,SSAOP_ARG
  b.NE 4f
  ldrb w2,[x1,NODE_SIZE+NODE_OP]
  cmp w2,SSAOP_ARG
  b.NE 4f
  strb wzr,[x1,NODE_OP]
  strb wzr,[x1,NODE_SIZE+NODE_OP]
  str w0,[x5,NODE_B]
4:
  cbz x12,6f
  opt_mark x24,NODE_WRITTEN
  b Lopt_next
6:
  // A call immediately returned by an inlinee resumes at the outer
  // continuation. Its arguments have already been copied to SSAOP_ARG.
  ldr x0,[CTX,OPT_DEPTH]
  cbz x0,5f
  ldr x1,[CTX,OPT_ARGS]
  cbnz x1,Lopt_argument_call
  cmp x0,1
  b.NE 61f
  ldr x0,[CTX,OPT_MCALL]
  cbnz x0,61f
  ldr w0,[CTX,OPT_RETURNS]
  cbnz w0,61f
  ldrh w0,[BCP,14]
  cmp w0,OP_Return
  mov w0,OP_Call
  ccmp w28,w0,0,EQ
  b.NE 61f
  ldr x0,[sp,8]
  ldrh w0,[x0]
  cmp w0,OP_SetNamed
  b.EQ 61f
  ldr x0,[CTX,OPT_DIAMOND]
  cbz x0,62f
  ldr x0,[x0,DIAMOND_DEPTH]
  cbnz x0,61f
62:
  str xzr,[CTX,OPT_DEPTH]
  ldp STA,BCP,[sp],16
  ldrh w0,[BCP]
  cmp w0,OP_GetNamed
  csel w28,w0,w28,EQ
  ldp x0,x1,[sp],16
  str x0,[CTX,OPT_DESC]
  str x1,[CTX,OPT_NREGS]
5:
  ldr x0,[CTX,JIT_POS]
  ldr x1,[CTX,JIT_OPLEN]
  ldrb w1,[x1,x28]
  add x0,x0,x1
  add x0,x0,2
51:
  str x0,[CTX,JIT_POS]
  bl Lopt_snapshot
  ldr x0,[CTX,OPT_SNAPSHOT]
  str x0,[CTX,OPT_RESTART]
  b 63f
61:
Lopt_guarded_result:
  // Rebuild every inlined frame at its own continuation. The returned
  // value belongs to the innermost accumulator, even if its guard fails.
  str BCP,[sp,-16]!
  ldrh w1,[BCP]
  ldr x0,[CTX,JIT_OPLEN]
  ldrb w1,[x0,x1]
  add BCP,BCP,x1
  add BCP,BCP,2
  str xzr,[CTX,OPT_RESTART]
  bl Lopt_checkpoint
  ldr BCP,[sp],16
63:
  cmp w28,OP_SetKeyed
  b.EQ 64f
  ldr x1,[CTX,JIT_OPLEN]
  ldrb w1,[x1,x28]
  cmp w1,IC_SET
  b.NE Lopt_inlined_result
64:
  // A store has no result to check, but its setter can change a prototype.
  mov w0,OP_GetNamed
  mov x4,0
  bl Lopt_input
  b Lopt_next
Lopt_inlined_result:
  mov w0,SSAOP_UNBOX
  mov x1,x24
  mov x4,0
  bl Lopt_unary
  b Lopt_result

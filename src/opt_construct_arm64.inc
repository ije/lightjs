// Two sites can use one plan when they agree on the constructor,
// initializer and final shape. Clobbers x2 and x3.
.macro opt_same_plan left,right
  ldr x2,[\left]
  ldr x3,[\right]
  cmp x2,x3
  ldr x2,[\left,72]
  ldr x3,[\right,72]
  ccmp x2,x3,0,EQ
  ldr x2,[\left,56]
  ldr x3,[\right,56]
  ccmp x2,x3,0,EQ
.endm

// The only heap writes in a region are to existing data slots. A shape,
// vector and its length therefore stay valid up to the next exit.
Lopt_receiver:
  ldrb w6,[x5,NODE_FLAGS]
  and w6,w6,NODE_PRE|NODE_PHI
  cmp w6,NODE_PRE
  b.NE Lopt_fail
  ldr x8,[CTX,OPT_COUNT]
1:
  opt_node x5,x8
  ldrb w6,[x5,NODE_OP]
  cmp w6,w0
  b.NE 2f
  ldr w6,[x5,NODE_A]
  cmp w6,w1
  b.NE 2f
  ldr x6,[x5,NODE_IMM]
  cmp x6,x4
  b.EQ 3f
  cmp w0,SSAOP_ARRAY
  b.NE 4f
  cbz x6,Lopt_fail
  cbz x4,Lopt_fail
  cmp x4,OPT_VIEW
  b.EQ 3f
  cmp x6,OPT_VIEW
  b.NE Lopt_fail
  // The element opcode supplies the kind for the length's view.
  str x4,[x5,NODE_IMM]
  str x4,[x5,2*NODE_SIZE+NODE_IMM]
  b 3f
4:
  cmp w0,SSAOP_CTOR
  b.NE Lopt_fail
  opt_same_plan x6,x4
  b.NE Lopt_fail
3:
  mov x0,x8
  ret
2:
  subs x8,x8,1
  b.NE 1b
  str x30,[sp,-16]!
  bl Lopt_unary
  mov w1,NODE_PRE
  strb w1,[x5,NODE_FLAGS]
  ldr x30,[sp],16
  ret

// The space for an object can run out.
// In:  x0 = plan
// Out: x0 = node, OPT_SNAPSHOT = 0
// Clobbers: x1-x7 and flags
Lopt_new_object:
  stp x30,x0,[sp,-16]!
  bl Lopt_throws
  ldr x4,[sp,8]
  mov w0,OP_New
  bl Lopt_input
  str xzr,[CTX,OPT_SNAPSHOT]
  ldr x30,[sp],16
  ret

// A literal has a fixed shape and no constructor or prototype guard.
// Reuse the constructor plan's shape and size slots for materialization.
Lopt_new_literal:
  ldr x0,[CTX,OPT_DESC]
  ldr x0,[x0,FNDESC_CONSTS]
  ldrh w1,[BCP,2]
  ldr x10,[x0,x1,lsl 3]
  bl Ljit_literal_shape
  mov x11,0
  b Lopt_private_layout
// A literal without expressions. Long ones share their elements until a write.
#define LITERAL_ARRAY_MAX 8
Lopt_clone_array:
  ldr x0,[CTX,JIT_TRY]
  cbnz x0,Lopt_fail
  ldr x0,[CTX,OPT_DESC]
  ldr x0,[x0,FNDESC_CONSTS]
  ldrh w1,[BCP,2]
  ldr x4,[x0,x1,lsl 3]
  ldp x0,x2,[x4]
  adr x1,Lclone_array
  cmp x0,x1
  ccmp x2,LITERAL_ARRAY_MAX,2,EQ
  b.HS Lopt_fail
  mov w0,w28
  bl Lopt_input
  b Lopt_result

// The length of a literal that nothing has used but initializers.
// In: x1 = node of the literal
Lopt_literal_length:
  ldr x8,[CTX,OPT_COUNT]
1:
  cmp x8,x1
  b.EQ 3f
  opt_node x5,x8
  sub x8,x8,1
  ldrb w6,[x5,NODE_OP]
  .irp op,SSAOP_INIT,SSAOP_CONST,SSAOP_DYNOBJ,SSAOP_FRESH_PROTO,SSAOP_CTOR,SSAOP_TARGET,OP_New,OP_NewContext,OP_StaIn,OP_LdaIn,OP_ClosureIn,OP_CloneArray,OP_LdaGlobal,OP_GetNamedOwn
    cmp w6,\op
    b.EQ 1b
  .endr
  sub w6,w6,OP_Add
  cmp w6,OP_Shr-OP_Add
  b.LS 1b
  b Lopt_array_any
3:
  opt_node x5,x1
  ldr x4,[x5,NODE_IMM]
  ldr d0,[x4,8]
  ucvtf d0,d0
  fmov x4,d0
  bl Lopt_new_constant
  b Lopt_result
Lopt_initializer_end:
  cbz x24,Lopt_fail
  ldr x0,[CTX,OPT_DEPTH]
  cbz x0,Lopt_fail
  // Only a pure initializer has no object until its last store.
  ldr x1,[CTX,OPT_NREGS]
  add x1,x1,1
  ldr w1,[STA,x1,lsl 2]
  cbnz w1,Lopt_last_add
  cmp x0,1
  b.NE Lopt_fail
  ldr x9,[sp,8]
  ldrh w0,[x9]
  cmp w0,OP_New
  b.NE Lopt_fail
  // The initializer returns undefined. Continue after NewResult.
  add x9,x9,IC_NEW+2
  str x9,[sp,8]
  ldur x10,[BCP,18]
  and x9,x10,0xffffffffffff
  ldur x9,[x9,-24]
  ldur x9,[x9,-16]
  add x9,x9,32
  ldur x11,[BCP,26]
Lopt_private_layout:
  mov x0,72
  bl Ljit_alloc
  str xzr,[x0]
  str x11,[x0,24]
  stp x10,x9,[x0,56]
  bl Lopt_new_object
  str x0,[CTX,OPT_ALLOCS]
  opt_mark x0,NODE_CHECKED
  cbz x11,Lopt_result
  mov x2,x24
  mov x24,x0
  mov x1,x0
  mov w0,SSAOP_INIT
  mov x4,32
  bl Lopt_binary
  b Lopt_return

// Object spread or rest of a source with one layout: check it, read the slots
// and initialize a private object that already has the added names.
#define COPY_INLINE_FIELDS 16
#define CHECK_NO_SLOTS 1     // NODE_IMM of an OP_CheckThis
Lopt_copy_fields:
  cbz x24,Lopt_fail
  ldr x0,[CTX,JIT_TRY]
  cbnz x0,Lopt_fail
  ldr x0,[CTX,OPT_BRANCH]
  cbnz x0,Lopt_fail
  add x12,BCP,2
  ldr x0,[x12,COPY_MORE]
  cbnz x0,Lopt_fail
  ldp x4,x9,[x12,COPY_SOURCE]
  lsr x0,x4,48
  cmp x0,SHAPE_KIND
  b.NE Lopt_fail
  fmov d0,x9
  cnt v0.8b,v0.8b
  addv b0,v0.8b
  fmov w0,s0
  cmp w0,COPY_INLINE_FIELDS
  b.HI Lopt_fail
  // No other field of the region can wait in a register.
  ldr x0,[CTX,OPT_MUTABLE]
  cbz x0,Lopt_mutate
  bl Lopt_checkpoint
  mov w0,SSAOP_DYNOBJ
  mov x1,x24
  ldr x4,[BCP,2+COPY_SOURCE]
  bl Lopt_unary
  // The layout does not have the indexes in slots.
  str x0,[sp,-16]!
  mov x1,x0
  mov w0,OP_CheckThis
  mov x4,CHECK_NO_SLOTS
  bl Lopt_unary
  mov x10,x0
  ldr x1,[sp],16
  ldr x9,[BCP,2+COPY_MASK]
1:
  cbz x9,2f
  rbit x11,x9
  clz x11,x11
  sub x0,x9,1
  and x9,x9,x0
  mov w0,OP_GetNamedOwn
  lsl x4,x11,3
  add x4,x4,OBJ_HEADER
  bl Lopt_unary
  // Name the property like Lopt_name.
  ldr x2,[BCP,2+COPY_SOURCE]
  and x2,x2,0xffffffffffff
  add x2,x2,x4
  ldur x2,[x2,8-OBJ_HEADER]
  mov x4,StrTag
  orr x2,x2,x4
  add x4,CTX,OPT_KEYS
  str x2,[x4,x0,lsl 3]
  b 1b
2:
  stp x10,x0,[sp,-16]!
  ldr x10,[BCP,2+COPY_RESULT]
  ldr w9,[BCP,2+COPY_SIZE]
  bl Lopt_private_object
  mov x24,x0
  mov x1,x0
  ldp x2,x9,[sp],16
  mov x4,OBJ_HEADER
3:
  // The reads follow their check.
  cmp x2,x9
  b.EQ Lopt_next
  add x2,x2,1
  mov w0,SSAOP_INIT
  bl Lopt_binary
  add x4,x4,8
  b 3b

// Make a node for an object of this layout that nothing else can see yet.
// In: x9 = bytes, x10 = layout
// Out: x0 = node. Clobbers: x1-x8, x11
Lopt_private_object:
  stp x9,x30,[sp,-32]!
  str x10,[sp,16]
  mov x0,72
  bl Ljit_alloc
  ldr x9,[sp]
  ldr x10,[sp,16]
  str xzr,[x0]
  str xzr,[x0,24]
  stp x10,x9,[x0,56]
  mov x4,x0
  mov w0,OP_New
  bl Lopt_input
  str x0,[CTX,OPT_ALLOCS]
  opt_mark x0,NODE_CHECKED
  ldp x9,x30,[sp],32
  ret

Lopt_init_literal:
  cbz x24,Lopt_fail
  bl Lopt_operand
  opt_node x1,x0
  ldrb w1,[x1,NODE_OP]
  cmp w1,OP_New
  b.NE Lopt_fail
  mov x1,x0
  mov x2,x24
  mov w0,SSAOP_INIT
  ldrh w4,[BCP,4]
  bl Lopt_binary
  b Lopt_next

// Inlinees can construct an empty Array or apply a learned field plan.
// Leave x10 at the NewResult operand for the bytecode scanner.
Lopt_inline_new:
  ldur x1,[x10,4]
  cbnz x1,1f
  ldrh w1,[x10,2]
  cbnz w1,3f
  ldur x1,[x10,12]
  add x2,JS_TAG,ArrayCtor
  cmp x1,x2
  b.NE 3f
  b 2f
1:
  ldur x1,[x10,IC_NEW_PLAN]
  cbz x1,Lopt_invoke
  ldr x2,[x1,56]
  cbz x2,Lopt_invoke
  ldr x1,[x1]
  cbz x1,Lopt_invoke
2:
  add x10,x10,IC_NEW
  ldrh w0,[x10],2
  cmp w0,OP_NewResult
  b.NE Lopt_invoke
  ret
3:
  // A graph with effects can leave at a construction that has not run.
  ldr x1,[CTX,OPT_MUTABLE]
  cbz x1,Lopt_mutate
  b Lopt_invoke

// The baseline learns the final layout and the argument or constant for
// each field. Guard the plan once before using it throughout this region.
Lopt_new:
  ldrh w0,[BCP,IC_NEW+2]
  cmp w0,OP_NewResult
  b.NE Lopt_fail
  ldrsh x0,[BCP,2]
  ldrsh x1,[BCP,IC_NEW+4]
  cmp x0,x1
  b.NE Lopt_fail
  ldur x4,[BCP,6]
  cbnz x4,6f
  // Array() and new Array() use the same guard on the evaluated callee.
  ldrh w0,[BCP,4]
  cbnz w0,Lopt_unknown_new
  ldur x0,[BCP,14]
  add x1,JS_TAG,ArrayCtor
  cmp x0,x1
  b.NE Lopt_unknown_new
  bl Lopt_checkpoint
  mov w4,ArrayCtor
  b Lopt_native_target
6:
  cmn x4,1
  b.EQ Lopt_fail
  ldur x4,[BCP,IC_NEW_PLAN+2]
  cbz x4,60f
  ldr x1,[x4]
  cbz x1,Lopt_fail
  ldr x1,[x4,56]
  cbnz x1,61f
60:
  // Without a field plan, keep the call and its NewResult checkpoint
  // unless the initializer can be inlined.
  ldr x1,[CTX,OPT_DEPTH]
  cbnz x1,Lopt_new_body
  cbz x4,Lopt_new_body
  ldr x1,[CTX,OPT_MUTABLE]
  cbz x1,Lopt_mutate
  bl Lopt_checkpoint
  // Inline a pure initializer ending in this.field = expression.
  // Its receiver is unobservable until the assignment completes.
  mov x0,BCP
  bl Lopt_excluded
  b.EQ Lopt_invoke
  ldur x4,[BCP,IC_NEW_PLAN+2]
  ldr x9,[x4,72]
  ldr x0,[x9,FLAGS]
  mov x1,DERIVED+NEED_TARGET+BOUND+GENERATOR+LEXICAL+RETURNS_CALL
  movk x1,(ASYNC_BODY+ASYNC_GEN)>>16,lsl 16
  tst x0,x1
  b.NE Lopt_new_body
  ldr x0,[x9,FNDESC_NPARAMS]
  ldrh w1,[BCP,4]
  cmp x0,x1
  b.HI Lopt_new_body
  ldr x10,[x9,FNDESC_CODE]
  ldr x11,[x9,FNDESC_CODE_END]
  sub x0,x11,x10
  cmp x0,IC_SET+14
  b.LO Lopt_new_body
  cmp x0,512
  b.HI Lopt_new_body
  ldr w0,[x10]
  mov w1,OP_Ldar
  movk w1,FRAME_THIS/8,lsl 16
  cmp w0,w1
  b.NE Lopt_new_body
  ldrh w0,[x10,4]
  cmp w0,OP_Star
  b.NE Lopt_new_body
  ldrh w8,[x10,6]
  add x10,x10,8
  ldr x12,[CTX,JIT_OPLEN]
80:
  cmp x10,x11
  b.HS Lopt_new_body
  ldrh w0,[x10],2
  cmp w0,OP_SetNamedAdd
  b.EQ 82f
  cmp w0,OP_New
  b.NE 86f
  bl Lopt_inline_new
  b 81f
86:
  cmp w0,OP_LdaConst
  b.LS 81f
  cmp w0,OP_LdaLate
  b.EQ 81f
  cmp w0,OP_LdaGlobal
  b.EQ 81f
  cmp w0,OP_GetNamedSame
  b.EQ 81f
  cmp w0,OP_GetNamedOwn
  b.EQ 81f
  sub w1,w0,OP_Add
  cmp w1,OP_Shr-OP_Add
  b.LS 81f
  sub w1,w0,OP_Ldar
  cmp w1,1
  b.HI Lopt_new_body
  ldrh w1,[x10]
  cmp w1,w8
  b.EQ Lopt_new_body
  tbz w1,15,Lopt_new_body
81:
  ldrb w0,[x12,x0]
  add x10,x10,x0
  b 80b
82:
  sub x0,x11,x10
  cmp x0,IC_SET+4
  b.LO Lopt_new_body
  ldrh w0,[x10]
  cmp w0,w8
  b.NE Lopt_new_body
  ldr w0,[x10,4]
  cmp w0,32
  b.NE Lopt_new_body
  ldr w0,[x10,IC_SET]
  mov w1,OP_LdaUndefined
  movk w1,OP_Return,lsl 16
  cmp w0,w1
  b.NE Lopt_new_body
  ldr x0,[x10,24]
  ldr x1,[x4,24]
  cmp x0,x1
  b.NE Lopt_new_body
  str BCP,[sp,-16]!
  mov BCP,x10
  bl Ljit_watch_add
  ldr BCP,[sp],16
  cbz x0,Lopt_new_body
  ldrsh x10,[BCP,2]
  neg x10,x10
  sub x1,x10,3
  ldr w1,[STA,x1,lsl 2]
  cbz w1,Lopt_fail
  mov w0,SSAOP_CTOR
  bl Lopt_unary
  mov w0,SSAOP_FRESH_PROTO
  bl Lopt_input
  ldr x4,[x4,72]
  b Lopt_inline
61:
  bl Lopt_checkpoint
  ldrsh x9,[BCP,2]
  neg x9,x9
  sub x0,x9,3
  ldr w1,[STA,x0,lsl 2]
  cbz w1,Lopt_fail
  opt_node x5,x1
  ldur x4,[BCP,IC_NEW_PLAN+2]
  // In mutable code the guard belongs here, after any earlier calls.
  mov w0,SSAOP_CTOR
  ldr x2,[CTX,OPT_MUTABLE]
  cbz x2,71f
  ldr x2,[CTX,OPT_LOOP]
  cbz x2,610f
  // A loop can still hoist the guard of an invariant callee.
  ldrb w2,[x5,NODE_FLAGS]
  and w2,w2,NODE_PRE|NODE_PHI
  cmp w2,NODE_PRE
  b.EQ 71f
610:
  // Nested constructions often use the same callee. Only pass reads
  // and initialization of the immediately preceding fresh object.
  ldr x8,[CTX,OPT_COUNT]
  ldr x7,[CTX,OPT_ALLOCS]
  cbz x7,65f
62:
  cmp x8,x7
  b.LO 65f
  opt_node x5,x8
  ldrb w6,[x5,NODE_OP]
  b.EQ 63f
  sub x8,x8,1
  cmp w6,OP_LdaGlobal
  b.EQ 62b
  cmp w6,SSAOP_CONST
  b.EQ 62b
  cmp w6,SSAOP_INIT
  ldr w6,[x5,NODE_A]
  ccmp w6,w7,0,EQ
  b.EQ 62b
  b 65f
63:
  cmp w6,OP_New
  b.NE 65f
  ldurb w6,[x5,NODE_OP-NODE_SIZE]
  cmp w6,SSAOP_CTOR
  ldur w6,[x5,NODE_A-NODE_SIZE]
  ccmp w6,w1,0,EQ
  b.NE 65f
  ldur x6,[x5,NODE_IMM-NODE_SIZE]
  opt_same_plan x6,x4
  b.NE 65f
  sub x5,x5,NODE_SIZE
  str xzr,[CTX,OPT_SNAPSHOT]
  b 72f
65:
  bl Lopt_unary
  str xzr,[CTX,OPT_SNAPSHOT]
  b 72f
71:
  str xzr,[CTX,OPT_SNAPSHOT]
  bl Lopt_receiver
72:
  ldr x10,[x5,NODE_IMM]
  ldr x11,[x10,56]
  cbz x11,Lopt_fail
  and x11,x11,0xffffffffffff
  ldr x11,[x11]
  cbz x11,Lopt_fail
  cmp x11,MAX_SHAPE_FIELDS*8
  b.HI Lopt_fail
  ldrsh x12,[BCP,2]
  neg x12,x12
  ldrh w13,[BCP,4]
  add x14,CTX,0x3000
  add x14,x14,OPT_FIELDS-0x3000
  mov x15,0
  add x16,x10,IC_FIELDS_SIZE
1:
  ldr x3,[x16,x15]
  ldrh w1,[x3]
  cmp w1,OP_Ldar
  b.NE 2f
  ldrsh x1,[x3,2]
  mvn x1,x1
  cmp x1,x13
  b.HS 3f
  add x1,x1,x12
  ldr w0,[STA,x1,lsl 2]
  cbz w0,Lopt_fail
  ldr x2,[x10,IC_FIELDS_ZERO]
  lsr x3,x15,3
  lsr x2,x2,x3
  tbz x2,0,4f
  // A numeric literal needs no run-time test for a falsy default.
  opt_node x1,x0
  ldrb w3,[x1,NODE_OP]
  cmp w3,SSAOP_CONST
  b.NE 11f
  ldr x4,[x1,NODE_IMM]
  cmp x4,JS_TAG
  b.HS 11f
  cbz x4,4f
  fmov d0,x4
  fcmp d0,0.0
  b.EQ 3f
  b.VS 3f
  b 4f
11:
  mov x1,x0
  opt_mark x1,NODE_NUM
  mov w0,SSAOP_DEFAULT
  mov x4,0
  bl Lopt_unary
  b 4f
2:
  ldr x4,[x10,72]
  bl Lopt_literal
  b 4f
3:
  ldr x2,[x10,IC_FIELDS_ZERO]
  lsr x3,x15,3
  lsr x2,x2,x3
  tst x2,1
  csel x4,xzr,JS_TAG,NE
  mov w0,SSAOP_CONST
  bl Lopt_input
  mov w1,NODE_PRE
  strb w1,[x5,NODE_FLAGS]
4:
  str w0,[x14],4
  add x15,x15,8
  cmp x15,x11
  b.LO 1b
  mov x0,x10
  bl Lopt_new_object
  mov x24,x0
  str x0,[CTX,OPT_ALLOCS]
  sub x14,x14,x11,lsr 1
  mov x15,0
5:
  mov w0,SSAOP_INIT
  mov x1,x24
  ldr w2,[x14],4
  add x4,x15,32
  bl Lopt_binary
  add x15,x15,8
  cmp x15,x11
  b.LO 5b
  add BCP,BCP,IC_NEW+2
  b Lopt_next

// The site calls a built-in or has not run. Where other paths avoid it, leave
// for the interpreter. After many such exits the site makes a call.
// In: BCP = New
Lopt_unknown_new:
  ldur x1,[BCP,14]
  cbz x1,2f
  ldr x1,[CTX,OPT_MUTABLE]
  cbz x1,Lopt_mutate
  b Lopt_invoke
2:
  ldr x9,[CTX,OPT_DIAMOND]
  ldr x0,[CTX,OPT_DEPTH]
  orr x1,x0,x9
  cbz x1,Lopt_cold_tail
  ldr x1,[CTX,OPT_MUTABLE]
  cbz x1,Lopt_mutate
  ldr x1,[CTX,OPT_DESC]
  ldr x2,[x1,FNDESC_CODE]
  sub x2,BCP,x2
  mov w3,1
  bl Ljit_marked_at
  cbnz w0,Lopt_invoke
  ldr x0,[CTX,OPT_DEPTH]
  cbz x9,1f
  ldr x1,[x9,DIAMOND_DEPTH]
  cmp x0,x1
  b.EQ Lopt_untrained_arm
  cbz x0,Lopt_fail
1:
  // The body may have returned already.
  ldr x1,[CTX,OPT_BRANCH]
  ldr x2,[CTX,OPT_RECORD]
  orr x1,x1,x2
  cbnz x1,Lopt_invoke
  bl Lopt_shared_result
  cbz w9,Lopt_invoke
  b Lopt_leave_inlined

// Inline any other constructor that ends with its only return. The object
// is real from the start, so an exit inside can show it.
Lopt_new_body:
  ldr x0,[CTX,OPT_ARGS]
  cbnz x0,Lopt_fail
  ldr x0,[CTX,OPT_RECORD]
  ldr x1,[CTX,OPT_BRANCH]
  orr x0,x0,x1
  cbnz x0,Lopt_invoke
  ldr x0,[CTX,OPT_DEPTH]
  cmp x0,4
  b.HS Lopt_invoke
  ldur x4,[BCP,6]
  sub x0,x4,1
  tbnz x0,63,Lopt_invoke
  ldr x0,[x4,FLAGS]
  mov x1,BOUND+GENERATOR+LEXICAL+RETURNS_CALL+NEED_TARGET
  movk x1,(ASYNC_BODY+ASYNC_GEN)>>16,lsl 16
  tst x0,x1
  b.NE Lopt_invoke
  ldr x0,[x4,FNDESC_NPARAMS]
  ldrh w1,[BCP,4]
  cmp x1,x0
  b.LS 1f
  // OP_SuperForward finds all arguments in the caller.
  ldr x0,[x4,FLAGS]
  tst x0,DEFAULT_CTOR
  b.EQ Lopt_invoke
1:
  ldr x0,[x4,FNDESC_CONSTS]
  ldr x0,[x0,CODE_HDR_HANDLERS]
  cbnz x0,Lopt_invoke
  ldr x0,[x4,FNDESC_CODE]
  ldrh w0,[x0]
  cmp w0,OP_SaveArgs
  b.EQ Lopt_invoke
  mov x0,BCP
  bl Lopt_excluded
  b.EQ Lopt_invoke
  ldr x1,[CTX,OPT_MUTABLE]
  cbz x1,Lopt_mutate
  bl Lopt_checkpoint
  ldur x4,[BCP,6]
  ldr x14,[CTX,OPT_MUTABLE]
  b Lopt_inline_body
// x4 = descriptor, x8 and x16 = early return and loop, x10 = position after
// the first return, x11 = end of the code
Lopt_new_receiver:
  bl Lopt_one_return
  b.NE Lopt_invoke
  mov x11,x4
  bl Lopt_uses_frame
  cbz x0,1f
  // Only an object that waits can do without the frame.
  ldr x0,[x11,FLAGS]
  tbnz x0,8,Lopt_invoke
  ldr x0,[CTX,OPT_NODEFER]
  cbnz x0,Lopt_invoke
  mov x0,1
  bl Lopt_can_defer
  cbz x0,Lopt_invoke
1:
  bl Lopt_constructor
  cbz x0,Lopt_invoke
  stp x1,x11,[sp,-32]!
  bl Lopt_instance_plan
  str x4,[sp,16]
  ldrsh x0,[BCP,2]
  neg x0,x0
  sub x0,x0,3
  add x9,STA,x0,lsl 2
  ldr w1,[x9]
  cbz w1,Lopt_fail
  mov w0,SSAOP_CTOR
  bl Lopt_unary
  // The guard makes the callee a constant.
  ldr x4,[sp]
  bl Lopt_new_constant
  str w0,[x9]
  bl Lopt_no_argument
  ldp x4,x0,[sp]
  ldr x0,[x0,FLAGS]
  tbz x0,8,1f
  // A derived constructor gets its object in super().
  and x4,x4,0xffffffffffff
  bl Lopt_new_constant
  b 2f
1:
  ldp x11,x4,[sp,8]
  bl Lopt_defer
  cbnz x0,2f
  ldr x4,[sp,8]
  bl Lopt_uses_frame
  cbz x0,11f
  add sp,sp,32
  b Lopt_invoke
11:
  ldr x4,[sp,16]
  bl Lopt_fresh_object
2:
  str w0,[CTX,OPT_FRESH]
  ldr x4,[sp,8]
  add sp,sp,32
Lopt_inline_constructor:
  ldrsh x10,[BCP,2]
  neg x10,x10
  b Lopt_inline

// The value of a parameter without an argument.
// Out: OPT_FRESH+4
// Clobbers: as Lopt_node
Lopt_no_argument:
  str x30,[sp,-16]!
  mov x4,JS_TAG
  bl Lopt_new_constant
  str w0,[CTX,OPT_FRESH+4]
  ldr x30,[sp],16
  ret

// In: x4 = plan
// Out: x0 = id of an empty object that exists from here on, OPT_SNAPSHOT = 0
// Clobbers: as Lopt_node
Lopt_fresh_object:
  str x30,[sp,-16]!
  mov x0,x4
  bl Lopt_new_object
  opt_mark x0,NODE_WRITTEN
  ldr x30,[sp],16
  ret

// Test if a constructor has only the return at its end. A derived one
// returns its this there.
// In:  x4 = descriptor, x8 and x16 = early return and loop, x10 = position
//      after the first return, x11 = end of the code
// Out: EQ if so
// Clobbers: x0, x1 and flags
Lopt_one_return:
  orr x0,x8,x16
  cmp x0,0
  ccmp x10,x11,0,EQ
  b.NE 2f
  ldr x0,[x4,FLAGS]
  tbz x0,8,1f
  ldur w0,[x10,-6]
  mov w1,OP_Ldar
  movk w1,FRAME_THIS/8,lsl 16
  cmp w0,w1
  ret
1:
  ldurh w0,[x10,-4]
  cmp w0,OP_LdaUndefined
2:
  ret

// Describe an allocation without a constructor that fills it: closure,
// prototype record, prototype, first shape and size.
// In:  x0 = prototype record, x1 = closure, x2 = prototype, x3 = root or 0
// Out: x4 = plan
// Clobbers: x0-x3 and as Ljit_alloc
Lopt_instance_plan:
  stp x30,x0,[sp,-48]!
  stp x1,x2,[sp,16]
  str x3,[sp,32]
  mov x0,72
  bl Ljit_alloc
  mov x4,x0
  ldp x30,x0,[sp]
  ldp x1,x2,[sp,16]
  ldr x3,[sp,32]
  add sp,sp,48
  stp xzr,x1,[x4]
  stp x0,x2,[x4,16]
  str xzr,[x4,IC_FIELDS_KIND]
  mov x1,SHAPE_FIELDS*8
  cbz x3,1f
  ldur x1,[x3,-16]
1:
  add x1,x1,32
  mov x0,EMPTY_KIND
  orr x3,x3,x0
  stp x3,x1,[x4,56]
  ret

// A site that reads several layouts reads only one from an object of this
// region. Return the node of its last initializer.
// In: BCP = operands of the read
// Out: w0 = node, or 0 if the object may have escaped
// Clobbers: x1-x17
// Preserves: x18-x30
Lopt_fresh_field:
  stp x24,x30,[sp,-16]!
  bl Lopt_operand
  mov w24,w0
  opt_node x5,x0
  ldrb w1,[x5,NODE_OP]
  cmp w1,OP_New
  b.NE 9f
  // Initialization must dominate every later use and exit.
  ldr x1,[CTX,OPT_RECORD]
  .irp field,OPT_BRANCH,OPT_ARMS,OPT_FILTER_PC,OPT_DIAMOND
    ldr x2,[CTX,\field]
    orr x1,x1,x2
  .endr
  cbnz x1,9f
  ldr x3,[x5,NODE_IMM]
  ldr x9,[x3,56]
  lsr x1,x9,48
  cmp x1,EMPTY_KIND>>48
  b.EQ 9f
  compare_shape x1
  b.NE 9f
  and x3,x9,0xffffffffffff
  bl Lopt_key
  bl Lshape_find
  cbz x3,9f
  bl Linterp_shape_offset
  ldr x2,[CTX,OPT_COUNT]
1:
  opt_node x5,x2
  ldrb w1,[x5,NODE_OP]
  ldp w6,w7,[x5,NODE_A]
  cmp w1,SSAOP_INIT
  b.NE 2f
  cmp w7,w24
  b.EQ 9f
  cmp w6,w24
  b.NE 3f
  ldr w1,[x5,NODE_IMM]
  cmp w1,w3
  b.NE 3f
  mov w0,w7
  b 10f
2:
  // A context only shows the object to code that ends this search.
  .irp op,SSAOP_FRESH_PROTO,SSAOP_DYNOBJ,OP_StaIn
    cmp w1,\op
    b.EQ 3f
  .endr
  opt_scan_end w1,w8,9f
  cmp w1,OP_SetNamedPoly
  b.EQ 9f
  cmp w1,OP_SetNamedOwn
  b.EQ 4f
  ldr w8,[x5,NODE_C]
  cmp w6,w24
  ccmp w7,w24,4,NE
  ccmp w8,w24,4,NE
  b.EQ 9f
3:
  sub x2,x2,1
  cmp x2,x24
  b.HI 1b
  b 9f
4:
  // A store to this layout changes one field, whichever object it has.
  cmp w7,w24
  b.EQ 9f
  opt_node x8,x6
  ldrb w1,[x8,NODE_OP]
  cmp w1,SSAOP_DYNOBJ
  b.NE 9f
  ldr x1,[x8,NODE_IMM]
  cmp x1,x9
  b.NE 9f
  ldr w1,[x5,NODE_IMM]
  cmp w1,w3
  b.NE 3b
  ldr w1,[x8,NODE_A]
  cmp w1,w24
  b.NE 9f
  mov w0,w7
  b 10f
9:
  mov w0,0
10:
  ldp x24,x30,[sp],16
  ret

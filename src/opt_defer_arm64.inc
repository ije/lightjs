// Constructors whose object nobody else can see before they return. The
// builder keeps the fields behind the slot map, where joins merge them, and
// allocates the finished object at the return. Nothing happens in between that another run could observe, so every
// exit goes back to the New expression.
.macro opt_defer_ops target,list:vararg
  .irp op,\list
    cmp w0,\op
    b.EQ \target
  .endr
.endm
// Bit of register operand off(x10) in tmp, or miss if it is not one.
.macro opt_defer_bit tmp,off,miss
  ldrsh \tmp,[x10,\off]
  mvn \tmp,\tmp
  cmp \tmp,DEFER_REGS
  b.HS \miss
  mov x6,1
  lsl \tmp,x6,\tmp
.endm

// Out: x11 = entries of the slot map with the fields of a waiting object
// Clobbers: x0, x1 and flags
Lopt_map_size:
  ldr x11,[CTX,OPT_NREGS]
  add x11,x11,3
  ldr x0,[CTX,OPT_DEFER]
  cbz x0,1f
  ldr x0,[x0,DEFER_DEPTH]
  ldr x1,[CTX,OPT_DEPTH]
  cmp x0,x1
  b.NE 1f
  add x11,x11,MAX_SHAPE_FIELDS
1:
  ret

// Bits of x13
#define DEFER_PUSHED 40  // the constructor has made its context
#define DEFER_FRESH  41  // this is the waiting object
// Look for anything that could show the object or have another effect.
// In: x0 = 1 if this is the object of a New, 0 if others can see it,
//     x11 = descriptor
// Out: x0 = 1 if the object can wait
// Clobbers: x1-x3, x6-x10, x12
// Preserves: x4, x5, x11, x13-x30
Lopt_can_defer:
  stp x30,x13,[sp,-16]!
  lsl x13,x0,DEFER_FRESH     // and slots of contexts that can hold the object
  bl 1f
  ldp x30,x13,[sp],16
  ret
1:
  ldr x10,[x11,FNDESC_CODE]
  ldr x12,[x11,FNDESC_CODE_END]
  mov x9,0                   // registers that can hold the object
  mov x8,0                   // set if the accumulator does
  mov x7,0                   // furthest target of a jump
1:
  cmp x10,x12
  b.HS 9f
  ldrh w0,[x10]
  cmp w0,OP_LdaConst
  b.LS 20f
  // These replace the accumulator without a look at it.
  opt_defer_ops 13f,OP_LdaContext,OP_StaContext
  opt_defer_ops 14f,OP_PushContext
  opt_defer_ops 15f,OP_Closure,OP_LocalClosure,OP_ClosureIn
  opt_defer_ops 20f,OP_NewContext,OP_LdaOuter,OP_LdaGlobal,OP_LdaLate,OP_NewObject,OP_CloneArray,OP_GetNamedOwn,OP_GetNamedPoly
  opt_defer_ops 55f,OP_GetNamedSame,OP_GetArrayLength
  opt_defer_ops 8f,OP_Call,OP_New
  opt_defer_ops 3f,OP_Ldar
  opt_defer_ops 4f,OP_Star
  opt_defer_ops 11f,OP_LdaIn
  opt_defer_ops 12f,OP_StaIn
  // Other instructions must not see it in the accumulator.
  cbnz x8,9f
  sub w1,w0,OP_Add
  cmp w1,OP_TestSne-OP_Add
  b.LS 5f
  sub w1,w0,OP_AddAny
  cmp w1,OP_TestSneAny-OP_AddAny
  b.LS 5f
  sub w1,w0,OP_BitOrAny
  cmp w1,OP_ShrAny-OP_BitOrAny
  b.LS 5f
  opt_defer_ops 10f,OP_Debug,OP_Inc,OP_Dec,OP_Neg,OP_Not,OP_ToNumeric,OP_TDZ,OP_IsNumber,OP_IsType,OP_Undefs
  opt_defer_ops 5f,OP_GetKeyed,OP_GetText,OP_InitField,OP_NewResult
  opt_defer_ops 6f,OP_SetNamedOwn,OP_SetNamedAdd,OP_SetNamedPoly
  opt_defer_ops 7f,OP_Jmp,OP_JmpIfTrue,OP_JmpIfFalse,OP_JmpIfPresent,OP_JmpIfNullish
  cmp w0,OP_Return
  b.NE 9f
  // The code after a final return only has the implicit one.
  cmp x10,x7
  b.LO 9f
  add x10,x10,2
  cmp x10,x12
  b.EQ 16f
  ldr w0,[x10],4
  mov w1,OP_LdaUndefined
  movk w1,OP_Return,lsl 16
  cmp w0,w1
  ccmp x10,x12,0,EQ
16:
  cset x0,EQ
  ret
20:
  mov x8,0
10:
  ldr x1,[CTX,JIT_OPLEN]
  ldrb w1,[x1,x0]
  add x10,x10,x1
  add x10,x10,2
  b 1b
3:
  ubfx x8,x13,DEFER_FRESH,1
  ldrsh x1,[x10,2]
  cmp x1,FRAME_THIS/8
  b.EQ 10b
  tbz x1,63,9f
  opt_defer_bit x1,2,9f
  tst x9,x1
  cset x8,NE
  b 10b
4:
  opt_defer_bit x1,2,9f
  cbz x8,41f
  orr x9,x9,x1
  b 10b
41:
  // Another path may still leave the object there.
  cmp x10,x7
  b.LO 10b
  bic x9,x9,x1
  b 10b
13:
  // Only the context of the constructor itself can hold the object.
  ldrh w1,[x10,2]
  cbnz w1,131f
  tbz x13,DEFER_PUSHED,131f
  cmp w0,OP_LdaContext
  b.EQ 11f
  b 12f
131:
  cmp w0,OP_LdaContext
  b.EQ 20b
  b 9f
14:
  tbnz x13,DEFER_PUSHED,9f
  cmp x10,x7
  b.LO 9f
  ldrh w1,[x10,2]
  cmp w1,CONTEXT_MAX_SLOTS
  b.HI 9f
  orr x13,x13,1<<DEFER_PUSHED
  b 10b
15:
  ldur x1,[x10,2]
  cmp w0,OP_ClosureIn
  b.NE 151f
  ldur x1,[x10,4]
151:
  ldr x1,[x1,FLAGS]
  mov x2,IS_CLASS+GENERATOR
  movk x2,(ASYNC_BODY+ASYNC_GEN)>>16,lsl 16
  tst x1,x2
  b.NE 9f
  b 20b
11:
  ldrh w1,[x10,4]
  cmp w1,CONTEXT_MAX_SLOTS
  b.HS 9f
  lsr x8,x13,x1
  and x8,x8,1
  b 10b
12:
  ldrh w1,[x10,4]
  cmp w1,CONTEXT_MAX_SLOTS
  b.HS 9f
  lsl x1,x8,x1
  orr x13,x13,x1
  b 10b
55:
  mov x8,0
5:
  opt_defer_bit x1,2,9f
  tst x9,x1
  b.NE 9f
  b 10b
6:
  opt_defer_bit x1,2,9f
  tst x9,x1
  b.EQ 9f
  b 10b
7:
  ldrsw x1,[x10,2]
  tbnz x1,63,9f
  add x1,x10,x1,lsl 1
  add x1,x1,6
  cmp x1,x7
  csel x7,x1,x7,HI
  b 10b
8:
  // The operands are the callee, its receiver and the arguments.
  ldrh w3,[x10,4]
  add w3,w3,2
  ldrsh x1,[x10,2]
  mvn x1,x1
  sub x1,x1,2
81:
  cmp x1,DEFER_REGS
  b.HS 9f
  lsr x2,x9,x1
  tbnz x2,0,9f
  add x1,x1,1
  subs w3,w3,1
  b.NE 81b
  ldur x1,[x10,6]
  cmp w0,OP_New
  b.EQ 82f
  // Only calls of Math functions have no effect.
  sub x1,x1,JS_TAG
  sub x1,x1,NativeRef+Abs
  cmp x1,Max-Abs
  b.LS 20b
9:
  mov x0,0
  ret
82:
  sub x1,x1,1
  tbnz x1,63,9b
  b 20b

// Begin the constructor of the New at BCP.
// In: x4 = plan with the empty shape, x11 = descriptor
// Out: x0 = node that stands for the object, or 0 to allocate it now
// Clobbers: x1-x17
// Preserves: x4, x11, x18-x30
Lopt_defer:
  stp x4,x30,[sp,-32]!
  str x11,[sp,16]
  ldr x0,[CTX,OPT_NODEFER]
  ldr x1,[CTX,OPT_LOOP]
  and x1,x1,2
  orr x0,x0,x1
  cbnz x0,8f
  mov x0,1
  bl Lopt_can_defer
  cbz x0,8f
  // A new property on any prototype can hide a field.
  ldr x10,[x4,24]
  and x10,x10,0xffffffffffff
  mov x8,DEFER_CHAIN
1:
  mov x11,0
  bl Ljit_depend
  cbz x0,8f
  add x0,S,OBJECT_PROTO
  cmp x10,x0
  b.EQ 2f
  ldp x0,x1,[x10]
  cbz x0,8f
  cbnz x1,8f
  ldr x10,[x10,PROTO]
  and x10,x10,0xffffffffffff
  sub x0,x10,S
  cmp x0,COMPACT_SIZE
  b.LO 11f
  mov x1,SCRIPT_BYTES
  cmp x0,x1
  b.HS 8f
12:
  subs x8,x8,1
  b.NE 1b
  b 8f
11:
  cmp x0,OBJECT_PROTO
  b.EQ 12b
  b 8f
2:
  mov x0,DEFER_BYTES
  bl Ljit_alloc
  mov x8,x0
  ldr x4,[sp]
  ldr x1,[x4,56]
  str x1,[x8,DEFER_KIND]
  ldr x1,[CTX,OPT_SNAPSHOT]
  stp x1,x4,[x8,DEFER_SNAPSHOT]
  ldr x1,[CTX,OPT_DEFER]
  stp xzr,x1,[x8,DEFER_COUNT]
  stp xzr,xzr,[x8,DEFER_STORES]
  ldr x1,[CTX,OPT_DEPTH]
  add x1,x1,1
  ldr x2,[CTX,OPT_DIAMOND]
  stp x1,x2,[x8,DEFER_DEPTH]
  ldr x1,[CTX,OPT_ARMS]
  ldr x2,[CTX,OPT_BRANCH]
  stp x1,x2,[x8,DEFER_ARMS]
  // The node only needs a number. It has no use in the graph.
  mov w0,SSAOP_CONST
  mov x4,JS_TAG
  bl Lopt_input
  mov w1,NODE_PRE
  strb w1,[x5,NODE_FLAGS]
  str x0,[x8,DEFER_THIS]
  str x8,[CTX,OPT_DEFER]
  b 9f
8:
  // An outer object cannot wait for one that is real at once.
  ldr x0,[CTX,OPT_DEFER]
  cbnz x0,Lopt_undefer
9:
  ldr x11,[sp,16]
  ldp x4,x30,[sp],32
  ret

// Build the region again with real objects.
Lopt_undefer:
  mov x0,1
  str x0,[CTX,OPT_NODEFER]
  ldr x0,[CTX,OPT_RETRY]
  b Lopt_restart

// Look for instructions that need the context of the frame. They have no
// inlined form unless the function can wait.
// In: x4 = descriptor
// Out: x0 = FRAME_WRITES, or FRAME_SCOPE if it makes a context or a closure
//      of its own, or 0
// Clobbers: x1-x3, x6
// Preserves: x4, x5, x7-x30
#define FRAME_WRITES 1
#define FRAME_SCOPE  2
Lopt_uses_frame:
  ldp x2,x1,[x4,FNDESC_CODE_END]
  mov x6,0
1:
  cmp x1,x2
  b.HS 2f
  ldrh w0,[x1],2
  opt_defer_ops 3f,OP_PushContext,OP_Closure,OP_LocalClosure
  cmp w0,OP_StaContext
  csinc x6,x6,xzr,NE
  ldr x3,[CTX,JIT_OPLEN]
  ldrb w0,[x3,x0]
  add x1,x1,x0
  b 1b
2:
  mov x0,x6
  ret
3:
  mov x0,FRAME_SCOPE
  ret

// A function that only computes and makes objects, closures and contexts is
// like a constructor whose object waits: every exit goes back to the call, so
// no frame needs its context.
// In: x4 = descriptor of the callee at BCP
// Out: OPT_SCOPED
// Clobbers: x0-x3, x5-x12
// Preserves: x4, x13-x30
Lopt_callee_scope:
  stp x4,x30,[sp,-16]!
  str xzr,[CTX,OPT_SCOPED]
  ldrh w0,[BCP]
  cmp w0,OP_Call
  b.NE 9f
  opt_forwarded BCP,0
  b.EQ 9f
  ldrsh x0,[BCP,2]
  mvn x0,x0
  sub x0,x0,2
  ldr w0,[STA,x0,lsl 2]
  cbz w0,1f
  opt_node x5,x0
  ldrb w0,[x5,NODE_OP]
  cmp w0,OP_ClosureIn
  b.NE 1f
  mov x0,SCOPED_KNOWN
  str x0,[CTX,OPT_SCOPED]
1:
  ldr x0,[CTX,OPT_NODEFER]
  ldr x1,[CTX,OPT_LOOP]
  and x1,x1,2
  orr x0,x0,x1
  .irp field,OPT_RECORD,OPT_MCALL,OPT_ARGS
    ldr x1,[CTX,\field]
    orr x0,x0,x1
  .endr
  cbnz x0,9f
  ldr x0,[x4,FLAGS]
  mov x1,IS_CLASS+NEED_TARGET+BOUND+GENERATOR
  movk x1,(ASYNC_BODY+ASYNC_GEN)>>16,lsl 16
  tst x0,x1
  b.NE 9f
  bl Lopt_uses_frame
  cmp x0,FRAME_SCOPE
  b.NE 9f
  mov x11,x4
  mov x0,0
  bl Lopt_can_defer
  cbz x0,9f
  ldr x0,[CTX,OPT_SCOPED]
  orr x0,x0,SCOPED_FACTORY
  str x0,[CTX,OPT_SCOPED]
9:
  ldp x4,x30,[sp],16
  ret

// Begin such a function at the depth in OPT_DEPTH.
// Clobbers: x0-x3, x8
Lopt_defer_factory:
  str x30,[sp,-16]!
  mov x0,DEFER_BYTES
  bl Ljit_alloc
  ldr x30,[sp],16
  mov x8,x0
  // The checkpoint in front of the call.
  ldr x1,[CTX,OPT_RESTART]
  cbz x1,Lopt_fail
  stp xzr,xzr,[x8,DEFER_THIS]
  stp x1,xzr,[x8,DEFER_SNAPSHOT]
  ldr x1,[CTX,OPT_DEFER]
  stp xzr,x1,[x8,DEFER_COUNT]
  stp xzr,xzr,[x8,DEFER_STORES]
  ldr x1,[CTX,OPT_DEPTH]
  ldr x2,[CTX,OPT_DIAMOND]
  stp x1,x2,[x8,DEFER_DEPTH]
  ldr x1,[CTX,OPT_ARMS]
  ldr x2,[CTX,OPT_BRANCH]
  stp x1,x2,[x8,DEFER_ARMS]
  str x8,[CTX,OPT_DEFER]
  ret

// The inlined function at depth x0 + 1 has returned.
// Clobbers: x1-x3
Lopt_finish_factory:
  ldr x1,[CTX,OPT_DEFER]
  cbz x1,1f
  ldr x2,[x1,DEFER_DEPTH]
  sub x2,x2,1
  cmp x2,x0
  b.NE 1f
  ldr x2,[x1,DEFER_OUTER]
  ldr x3,[x1,DEFER_SNAPSHOT]
  str x2,[CTX,OPT_DEFER]
  str x3,[CTX,OPT_RESTART]
1:
  ret

// Handle a field access at BCP if its object is waiting, or an instruction
// that uses the context of the constructor.
// In: w28 = opcode, w24 = accumulator
// Out: returns if it is another instruction or object
// Clobbers: x0-x17
Lopt_deferred_access:
  ldr x8,[CTX,OPT_DEFER]
  cbz x8,9f
  .irp op,OP_GetNamedOwn,OP_GetNamedPoly,OP_SetNamedOwn,OP_SetNamedAdd,OP_SetNamedPoly
    cmp w28,\op
    b.EQ 1f
  .endr
  ldr x0,[x8,DEFER_DEPTH]
  ldr x1,[CTX,OPT_DEPTH]
  cmp x0,x1
  b.NE 9f
  cmp w28,OP_PushContext
  b.EQ Lopt_defer_push
  cmp w28,OP_Closure
  mov w0,OP_LocalClosure
  ccmp w28,w0,4,NE
  b.EQ Lopt_defer_closure
  ldr x0,[x8,DEFER_CONTEXT]
  cbz x0,9f
  cmp w28,OP_LdaContext
  b.EQ Lopt_defer_load
  cmp w28,OP_StaContext
  b.EQ Lopt_defer_store
9:
  ret
1:
  str x30,[sp,-16]!
  bl Lopt_operand
  ldr x30,[sp],16
  ldr x8,[CTX,OPT_DEFER]
  ldr x1,[x8,DEFER_THIS]
  cmp x0,x1
  b.EQ 3f
  ret
3:
  // Only the arms of a diamond merge their fields.
  ldp x0,x1,[x8,DEFER_ARMS]
  ldr x2,[CTX,OPT_ARMS]
  ldr x3,[CTX,OPT_BRANCH]
  cmp x0,x2
  ccmp x1,x3,0,EQ
  b.NE Lopt_undefer
  ldr x0,[CTX,OPT_DESC]
  ldr x0,[x0,FNDESC_CONSTS]
  ldrh w1,[BCP,4]
  ldr x1,[x0,x1,lsl 3]
  and x1,x1,0xffffffffffff
  ldr x9,[x8,DEFER_KIND]
  lsr x0,x9,48
  cmp x0,EMPTY_KIND>>48
  b.EQ 4f
  mov x3,x9
  stp x1,x8,[sp,-16]!
  bl Lshape_find
  ldp x1,x8,[sp],16
  cbz x3,4f
  ldr x9,[x8,DEFER_KIND]
  bl Linterp_shape_offset
  sub x3,x3,32
  lsr x3,x3,3
  ldr x8,[CTX,OPT_NREGS]
  add x8,STA,x8,lsl 2
  add x8,x8,12
  cmp w28,OP_GetNamedOwn
  b.EQ 31f
  cmp w28,OP_GetNamedPoly
  b.EQ 31f
  cbz w24,Lopt_undefer
  str w24,[x8,x3,lsl 2]
  b Lopt_next
31:
  ldr w0,[x8,x3,lsl 2]
  b Lopt_result
4:
  // A new field. The site has the shape that it leads to.
  cbz w24,Lopt_undefer
  ldr x0,[x8,DEFER_DIAMOND]
  ldr x2,[CTX,OPT_DIAMOND]
  cmp x0,x2
  b.NE Lopt_undefer
  ldr x13,[x8,DEFER_PLAN]
  ldr x13,[x13,24]
  add x9,BCP,2
  mov w10,1
  cmp w28,OP_SetNamedAdd
  b.EQ 5f
  cmp w28,OP_SetNamedPoly
  b.NE Lopt_undefer
  ldr x9,[x9,IC_SET_ADD]
  cbz x9,Lopt_undefer
  tbnz x9,0,42f
  ldr w10,[x9]
  cbz w10,Lopt_undefer
  b 5f
42:
  sub x9,x9,1
  ldr x12,[x8,DEFER_KIND]
  interp_transition_index x2,x13,x12
  add x9,x9,x2,lsl 6
  mov w10,1
5:
  ldr x12,[x8,DEFER_KIND]
51:
  ldp x2,x3,[x9,8]
  ldr x4,[x9,24]
  cmp x2,x12
  ccmp x4,x13,0,EQ
  b.EQ 6f
  add x9,x9,64
  subs w10,w10,1
  b.NE 51b
  b Lopt_undefer
6:
  lsr x2,x3,48
  cmp x2,SHAPE_KIND
  b.NE Lopt_undefer
  ldr x10,[x8,DEFER_COUNT]
  ldr w2,[x9,4]
  sub x2,x2,32
  cmp x2,x10,lsl 3
  b.NE Lopt_undefer
  cmp x10,MAX_SHAPE_FIELDS
  b.HS Lopt_undefer
  mov x12,x3
  // The record can be older than a property of a prototype.
  and x2,x13,0xffffffffffff
  add x11,S,OBJECT_PROTO
61:
  bl Lscan_linear
  cbnz x3,Lopt_undefer
  cmp x2,x11
  b.EQ 62f
  ldr x2,[x2,PROTO]
  and x2,x2,0xffffffffffff
  b 61b
62:
  str x12,[x8,DEFER_KIND]
  ldr x2,[CTX,OPT_NREGS]
  add x2,x2,3
  add x2,x2,x10
  str w24,[STA,x2,lsl 2]
  add x10,x10,1
  str x10,[x8,DEFER_COUNT]
  b Lopt_next

// Allocate the object of the constructor that returns.
// In: w2 = its node, x3 = its slot map, OPT_NREGS of its frame
// Out: w24 = the real object if it was waiting, or w2
// Clobbers: x0-x17
// Preserves: x18-x23, x25-x30
Lopt_finish_new:
  mov w24,w2
  ldr x8,[CTX,OPT_DEFER]
  cbz x8,9f
  ldr x0,[x8,DEFER_THIS]
  cmp w0,w2
  b.NE 9f
  ldr x9,[CTX,OPT_NREGS]
  add x9,x3,x9,lsl 2
  add x9,x9,12
  stp x30,x9,[sp,-16]!
  mov x0,72
  bl Ljit_alloc
  ldr x4,[x8,DEFER_PLAN]
  ldp x1,x2,[x4]
  stp x1,x2,[x0]
  ldp x1,x2,[x4,16]
  stp x1,x2,[x0,16]
  str xzr,[x0,IC_FIELDS_KIND]
  ldr x1,[x8,DEFER_KIND]
  ldr x2,[x4,64]
  stp x1,x2,[x0,56]
  mov x4,x0
  str xzr,[CTX,OPT_SNAPSHOT]
  mov w0,OP_New
  bl Lopt_input
  mov x24,x0
  ldr x9,[x8,DEFER_COUNT]
  cbz x9,2f
  str x0,[CTX,OPT_ALLOCS]
  mov x10,0
1:
  ldr x2,[sp,8]
  ldr w2,[x2,x10,lsl 2]
  mov w0,SSAOP_INIT
  mov x1,x24
  lsl x4,x10,3
  add x4,x4,32
  bl Lopt_binary
  add x10,x10,1
  cmp x10,x9
  b.LO 1b
  b 3f
2:
  opt_mark x24,NODE_WRITTEN
3:
  // The contexts that capture this.
  ldr x9,[x8,DEFER_STORES]
4:
  cbz x9,5f
  ldp w1,w4,[x9,8]
  add x0,CTX,OPT_KEYS
  str x24,[x0,x1,lsl 3]
  mov x2,x24
  mov w0,OP_StaIn
  bl Lopt_binary
  ldr x9,[x9]
  b 4b
5:
  ldr x0,[x8,DEFER_OUTER]
  str x0,[CTX,OPT_DEFER]
  ldr x0,[x8,DEFER_SNAPSHOT]
  str x0,[CTX,OPT_RESTART]
  ldr x30,[sp],16
9:
  ret

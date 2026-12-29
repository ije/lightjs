// Super in optimized code. The home object and the parent class of a known
// closure are constants while nobody changes their prototypes.

// NODE_IMM of an SSAOP_PINNED
#define PIN_OBJECT 0
#define PIN_KEY    8
#define PIN_SIZE   16

// Load the object where the lookup of super starts, or the parent class.
Lopt_super_base:
  ldr x0,[CTX,OPT_NREGS]
  add x0,x0,FRAME_CALLEE/8
  ldr w1,[STA,x0,lsl 2]
  cbz w1,Lopt_fail
  opt_node x5,x1
  ldrb w0,[x5,NODE_OP]
  cmp w0,SSAOP_CONST
  b.EQ 1f
  mov x9,x1
  bl Lopt_invariant
  ldrh w4,[BCP,2]
  mov w0,OP_SuperBase
  mov x1,x9
  bl Lopt_unary
  opt_node x1,x9
  bl Lopt_hoist
  b Lopt_result
1:
  ldr x0,[x5,NODE_IMM]
  ldrh w1,[BCP,2]
  bl Lopt_super_holder
  cbz x0,Lopt_fail
  mov x4,x0
  // The key never changes. This only watches the prototype.
  adr x9,Lproto_key
  bl Lopt_pinned
  ldr x4,[x4,PROTO]
  bl Lopt_new_constant
  b Lopt_result

// Find the object whose prototype a SuperBase loads.
// In:  x0 = tagged closure, w1 = SUPER_*
// Out: x0 = raw object or 0
// Clobbers: x2 and flags
Lopt_super_holder:
  and x0,x0,0xffffffffffff
  cmp w1,SUPER_CLASS
  b.HI 1f
  mov x2,HOME_OBJECT
  csel x2,x2,xzr,LO
  b.LO 2f
  mov x2,CLASS_HOME
2:
  ldr x0,[x0,x2]
  mov x2,ObjTag
  eor x0,x0,x2
  lsr x2,x0,48
  cmp x2,0
  csel x0,x0,xzr,EQ
1:
  ret

// Leave the code when the prototype of an object or one of its properties may
// have changed.
// In: x4 = raw object, x9 = raw key
// Clobbers: x0-x3, x5-x15 and flags. Preserves: x4
Lopt_pinned:
  stp x30,x4,[sp,-32]!
  str x9,[sp,16]
  mov x0,PIN_SIZE
  bl Ljit_alloc
  ldr x4,[sp,8]
  ldr x9,[sp,16]
  stp x4,x9,[x0]
  mov x9,x0
  bl Lopt_invariant
  mov w0,SSAOP_PINNED
  mov x4,x9
  bl Lopt_input
  ldr x0,[CTX,OPT_MUTABLE]
  cbnz x0,1f
  mov w0,NODE_PRE
  strb w0,[x5,NODE_FLAGS]
1:
  ldp x30,x4,[sp],32
  ret

// Give the next node an exit, or none if it can move before the loop.
// Clobbers: x0-x7 and flags, see Lopt_checkpoint. Preserves: all others
Lopt_invariant:
  ldr x0,[CTX,OPT_MUTABLE]
  cbnz x0,Lopt_checkpoint
  str xzr,[CTX,OPT_SNAPSHOT]
  ret
// In: x5 = new node, x1 = node of its input
// Clobbers: x1, x2 and flags. Preserves: x0
Lopt_hoist:
  ldr x2,[CTX,OPT_MUTABLE]
  cbnz x2,1f
  ldrb w1,[x1,NODE_FLAGS]
  and w1,w1,NODE_PRE|NODE_PHI
  cmp w1,NODE_PRE
  b.NE Lopt_mutate
  strb w1,[x5,NODE_FLAGS]
1:
  ret

Lopt_check_this:
  cbz x24,Lopt_fail
  opt_node x5,x24
  ldrb w0,[x5,NODE_OP]
  cmp w0,OP_New
  b.EQ Lopt_next
  cmp w0,SSAOP_CONST
  b.EQ Lopt_fail
  bl Lopt_invariant
  mov x1,x24
  mov w0,OP_CheckThis
  mov x4,0
  bl Lopt_unary
  opt_node x1,x24
  bl Lopt_hoist
  b Lopt_next

// Run the parent constructor in place. Only an inlined constructor knows its
// new.target, which is still in this.
Lopt_super_new:
  bl Lopt_super_target
  cbz x1,Lopt_fail
  ldr x0,[CTX,OPT_DEPTH]
  cmp x0,6
  b.HS Lopt_fail
  mov w0,w24
  cmp w28,OP_SuperForward
  b.EQ 1f
  ldrsh x0,[BCP,2]
  neg x0,x0
  sub x0,x0,3
  ldr w0,[STA,x0,lsl 2]
1:
  cbz w0,Lopt_fail
  bl Lopt_known_closure
  cbz x4,Lopt_fail
  mov x10,x0
  ldr x0,[x4,ENTRY_PC]
  far_addr x1,Linterp_enter
  far_addr x2,Linterp_class_enter
  cmp x0,x1
  ccmp x0,x2,4,NE
  b.NE Lopt_fail
  ldr x0,[x4,FLAGS]
  mov x1,LEXICAL+METHOD+BOUND+NEED_TARGET+GENERATOR+RETURNS_CALL
  movk x1,(ASYNC_BODY+ASYNC_GEN)>>16,lsl 16
  tst x0,x1
  b.NE Lopt_fail
  mov x1,DERIVED+ESCAPES
  bics xzr,x1,x0
  b.EQ Lopt_fail
  ldr x0,[x4,FNDESC_NPARAMS]
  ldrh w1,[BCP,4]
  cmp x1,x0
  b.LS 2f
  ldr x0,[x4,FLAGS]
  tst x0,DEFAULT_CTOR
  b.EQ Lopt_fail
2:
  str x4,[sp,-16]!
  bl Lopt_watch_fused
  bl Lopt_checkpoint
  ldr x4,[sp],16
  mov x14,1
  b Lopt_inline_body

// The body of a fused class contains those of its parents. Drop the code
// when Lunfuse takes the body from the class. Nothing else watches a parent.
// In: x10 = raw closure, x4 = its descriptor
// Clobbers: x0, x9-x15 and flags
Lopt_watch_fused:
  ldr x9,[x4,FNDESC_FUSED]
  cmp x9,4096
  b.LT 1f
  str x30,[sp,-16]!
  mov x11,0
  adr x0,Lproto_key
  bl Ljit_depend_key
  ldr x30,[sp],16
  cbz x0,Lopt_fail
1:
  ret
// As at Lopt_new_receiver
Lopt_super_receiver:
  bl Lopt_one_return
  b.NE Lopt_fail
  str x4,[sp,-16]!
  bl Lopt_no_argument
  ldr x4,[sp]
  ldr x0,[x4,FLAGS]
  bl Lopt_super_target
  ldr x4,[sp]
  ldr x2,[x4,FLAGS]
  tbnz x2,8,1f
  // Methods of new.target are no fields. Its last instances tell the size.
  add x0,x1,CLASS_HOME-16
  ldr x2,[x1,CLASS_HOME]
  orr x1,x1,FnTag
  bl Lopt_instance_root
  bl Lopt_instance_plan
  bl Lopt_fresh_object
1:
  str w0,[CTX,OPT_FRESH]
  ldr x4,[sp],16
  ldrh w0,[BCP]
  cmp w0,OP_SuperNew
  b.EQ Lopt_inline_constructor
  bl Lopt_forwarded
  b Lopt_inline

// Collect the arguments of a default constructor for its parent.
// In:  w24 = id of the parent class, BCP = SuperForward, sp = inlined frame
// Out: x10 = index of the first argument from STA. The callee is three words
//      below it, the count one.
// Clobbers: x0-x3, x9 and x11-x13. Preserves: x4
Lopt_forwarded:
  mov x9,sp
  stp x30,x4,[sp,-16]!
  // The caller can be a default constructor itself.
1:
  ldp x11,x12,[x9],32
  ldrh w0,[x12]
  cmp w0,OP_SuperForward
  b.EQ 1b
  ldrsh x0,[x12,2]
  ldrh w13,[x12,4]
  sub x11,x11,x0,lsl 2
  add x0,x13,4
  lsl x0,x0,2
  bl Ljit_alloc
  stp w24,wzr,[x0]
  add x0,x0,12
  stur w13,[x0,-4]
  sub x10,x0,STA
  asr x10,x10,2
  cbz x13,3f
2:
  ldr w1,[x11],4
  str w1,[x0],4
  subs x13,x13,1
  b.NE 2b
3:
  ldp x30,x4,[sp],16
  ret

// Out: x0 = id of this, x1 = raw new.target if this is not bound yet, or 0
// Clobbers: x2 and flags
Lopt_super_target:
  ldr x0,[CTX,OPT_NREGS]
  add x0,x0,FRAME_THIS/8
  ldr w0,[STA,x0,lsl 2]
  opt_node x2,x0
  ldrb w1,[x2,NODE_OP]
  cmp w1,SSAOP_CONST
  b.NE 1f
  ldr x1,[x2,NODE_IMM]
  sub x2,x1,S
  lsr x2,x2,32
  cbz x2,2f
1:
  mov x1,0
2:
  ret

// In:  x0 = id
// Out: x4 = descriptor of a constant bytecode closure or 0
// Clobbers: x0, x1 and flags
Lopt_known_closure:
  mov x4,0
  opt_node x0,x0
  ldrb w1,[x0,NODE_OP]
  cmp w1,SSAOP_CONST
  b.NE 1f
  ldr x0,[x0,NODE_IMM]
  lsr x1,x0,48
  eor x1,x1,0xffff
  cbnz x1,1f
  and x0,x0,0xffffffffffff
  ldr x4,[x0,8]
1:
  ret

// The size of the last instances with a prototype.
// In:  x2 = tagged prototype
// Out: x3 = root shape or 0 for the default
// Clobbers: x4 and x5
Lopt_instance_root:
  shape_hint x4,x2,x5
  ldp x5,x3,[x4]
  cmp x5,x2
  // Only the empty shapes of the script never move.
  sub x4,x3,S
  sub x4,x4,SHAPE_ROOTS
  mov x5,6*32
  ccmp x4,x5,2,EQ
  csel x3,x3,xzr,LO
  ret

// The initializer function of a class with one function for its fields.
Lopt_class_fields:
  ldr x0,[CTX,OPT_NREGS]
  add x0,x0,FRAME_CALLEE/8
  ldr w0,[STA,x0,lsl 2]
  bl Lopt_known_closure
  cbz x4,Lopt_fail
  ldr x9,[x0,INSTANCE_LIST]
  // The codegen puts a JmpIfNullish around the call.
  add BCP,BCP,8
  cbz x9,2f
  ldp x0,x1,[x9]
  orr x0,x0,x1
  ldr x1,[x9,32]
  orr x0,x0,x1
  cbnz x0,Lopt_fail
  ldrb w0,[x9,24]
  and w0,w0,7
  cmp w0,4
  b.NE Lopt_fail
  ldr x4,[x9,16]
  bl Lopt_new_constant
  mov x24,x0
  b Lopt_bytecode
2:
  ldrsw x0,[BCP,-4]
  add BCP,BCP,x0,lsl 1
  mov x4,JS_TAG
  bl Lopt_new_constant
  mov x24,x0
  b Lopt_bytecode

// Bind this to the object of an inlined super(). The caller of Lopt_return
// has restored the frame of the derived constructor.
// In: w24 = id of the object, BCP = SuperNew
Lopt_super_bound:
  ldr x0,[CTX,OPT_NREGS]
  add x0,x0,FRAME_THIS/8
  str w24,[STA,x0,lsl 2]
  add BCP,BCP,IC_SUPER+2
  b Lopt_next

// The setter that a super.x = v calls is a constant while the chain up to it
// stays the same. Any other write stays in the baseline.
Lopt_super_setter:
  bl Lopt_operand
  opt_node x5,x0
  ldrb w1,[x5,NODE_OP]
  ldr x10,[x5,NODE_IMM]
  cmp w1,SSAOP_CONST
  b.EQ 3f
  // The guard makes the last object of this site a constant.
  ldur x10,[BCP,6]
  cbz x10,Lopt_fail
  ldr x10,[x10,SETTER_BASE]
  stp x0,x10,[sp,-16]!
  bl Lopt_invariant
  ldp x1,x4,[sp]
  mov w0,OP_CheckThis
  bl Lopt_unary
  ldp x1,x10,[sp],16
  opt_node x1,x1
  bl Lopt_hoist
3:
  ldr x11,[CTX,OPT_DESC]
  ldr x11,[x11,FNDESC_CONSTS]
  ldrh w0,[BCP,4]
  ldr x11,[x11,x0,lsl 3]
  and x11,x11,0xffffffffffff
1:
  mov x2,ObjTag
  eor x2,x10,x2
  sub x0,x2,S
  cmp x0,COMPACT_SIZE
  b.LO Lopt_fail
  mov x1,SCRIPT_BYTES
  cmp x0,x1
  b.HS Lopt_fail
  ldp x0,x1,[x2]
  cbz x0,Lopt_fail
  cbnz x1,Lopt_fail
  mov x1,x11
  bl Lscan_linear
  mov x10,x2
  mov x12,x3
  stp x11,x12,[sp,-16]!
  mov x4,x2
  mov x9,x11
  bl Lopt_pinned
  ldp x11,x12,[sp],16
  cbnz x12,2f
  ldr x10,[x4,PROTO]
  b 1b
2:
  ldp x0,x1,[x12,PROP_FLAGS]
  tst x0,1
  b.EQ Lopt_fail
  mov x4,x1
  lsr x1,x1,48
  eor x1,x1,0xffff
  cbnz x1,Lopt_fail
  bl Lopt_new_constant
  mov x24,x0
  // The codegen puts a JmpIfNullish around the call.
  add BCP,BCP,IC_SETTER+8
  b Lopt_bytecode

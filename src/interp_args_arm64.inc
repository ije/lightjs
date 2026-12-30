// An overridden apply can retain the arguments object. Give it the same
// context and parameter mapping that CreateArguments would have made.
Linterp_apply_object:
  mov x2,x0
  mov x13,x12
  mov x12,ACC
  b Linterp_forward_object
Linterp_apply_materialize:
  mov x13,x0
  interp_save
  stp ACC,x12,[sp,-16]!
  bl Linterp_saved_arguments
  b Linterp_forward_copy
Linterp_forward_custom:
  interp_save
  stp ACC,x12,[sp,-16]!
  bl Linterp_materialize_args
Linterp_forward_copy:
  ldp x12,x13,[sp],16
Linterp_forward_object:
  sub x11,sp,80
  sub sp,sp,96
  stp x13,x12,[x11,FRAME_THIS]
  ldr x9,[K,FRAME_THIS]
  stp x2,x9,[x11,-16]
  mov x10,2
  b Linterp_call_target
// A missing index may invoke an inherited getter with the object as this.
Linterp_save_args:
  ldrh w10,[PC],2
  ldr x9,[K,FRAME_ARGC]
  cmp x9,2
  b.HI 1f
  sub x10,K,x10,lsl 3
  ldp x11,x12,[K,-16]
  stp x11,x12,[x10,-16]
  str x10,[K,FRAME_ARGS]
  interp_next
1:
  // For longer calls leave all incoming values in place and move the
  // header below them.
  add x10,x9,11
  and x10,x10,-2
  sub x10,K,x10,lsl 3
  ldr x11,[K,FRAME_CONSTS]
  ldr x12,[x11,CODE_HDR_DESC]
  ldr x12,[x12,FNDESC_FRAME]
  sub x12,x10,x12
  add x13,x12,STACK_BUDGET
  cmp x13,BP
  b.LO Linterp_overflow
  mov sp,x12
  ldp x13,x14,[K,FRAME_CONTEXT]
  stp x13,x14,[x10,FRAME_CONTEXT]
  ldr x13,[K,FRAME_CALLEE]
  stp x13,K,[x10,FRAME_CALLEE]
  ldp x13,x14,[K,FRAME_RETURN]
  stp x13,x14,[x10,FRAME_RETURN]
  stp x9,x12,[x10,FRAME_ARGC]
  str x11,[x10,FRAME_CONSTS]
  mov K,x10
  str K,[S,INTERP_TOP]
  interp_next
// Open the record of a plain array whose iteration is the built-in one.
// Both tiers call this without saving registers.
// In: x16 = value, x17 = record
// Out: EQ if the record is ready, NE if Literation_open must finish it
// Clobbers: x16, x30 and flags. Preserves: all others
Linterp_jit_iter_open:
  stp xzr,xzr,[x17]
  stp x16,xzr,[x17,16]
  stp x0,x1,[sp,-48]!
  eor x0,x16,ARRAY_TAG
  sub x1,x0,S
  cmp x1,x24
  b.HS 3f
  ldr x0,[x0,ARR_BACKING]
  ldr x1,[S,ARRAY_PROTO]
  cbnz x0,2f
  cbz x1,4f
  ldr x0,[S,ITER_METHOD]
  cbz x0,3f
  ldr x1,[S,ITER_METHOD_EPOCH]
  ldr x16,[S,MEMBER_EPOCH]
  cmp x1,x16
  b.NE 2f
  ldr x0,[x0,PROP_VALUE]
  add x1,JS_TAG,ArrayValues
  cmp x0,x1
  b.NE 2f
  ldr x0,[S,ITER_ARRAY_PROTO]
  cbz x0,2f
  stp x2,x3,[sp,16]
  stp x4,x5,[sp,32]
  mov x16,x30
  mov C,x0
  add D,JS_TAG,NativeRef+ArrayNext
  bl Literation_untouched
  mov x30,x16
  ldp x2,x3,[sp,16]
  ldp x4,x5,[sp,32]
2:
  // The flags of the last test decide.
  ldp x0,x1,[sp],48
  ret
3:
  cmp sp,0
  b 2b
4:
  cmp x0,x0
  b 2b

// Close a record that has no return method to call.
// In: x17 = record
// Out: EQ if it is closed, NE if Linterp_iterator_close must do it
// Clobbers: x16, x30 and flags. Preserves: all others
Linterp_jit_iter_close:
  ldr x16,[x17,24]
  cmp x16,3
  b.EQ 1f
  cmp x16,2
  ccmp x16,5,4,NE
  b.EQ 2f
  // Only the prototypes of the built-in iterators could have one.
  ldr x16,[S,ITERATION_CHANGED]
  cmp x16,0
1:
  ret
2:
  cmp sp,0
  ret

// Collect the rest arguments. Both tiers call this with the frame's values
// in their homes. Longer calls keep arguments below sp, so nothing can go on
// the stack before sp covers them.
// In: x9 = slot of the first one relative to K, INTERP_PC is set
// Out: x0 = tagged array
// Clobbers: x1-x17, d30, d31 and flags. Preserves: x18-x30 and sp
#define REST_CELL_MAX ((1008-ARR_HEADER)/8)
Linterp_rest_array:
  ldr x10,[K,FRAME_ARGC]
  sub x11,K,x10,lsl 3
  and x11,x11,-16
  mov x14,sp
  cmp x11,x14
  csel x11,x11,x14,LO
  add x10,x10,x9
  adds x10,x10,1
  csel x10,x10,xzr,GE
  sub x12,x11,x10,lsl 4
  add x12,x12,STACK_BUDGET
  cmp x12,BP
  b.LO Lthrow_stack
  mov sp,x11
  stp PC,x30,[sp,-32]!
  str x14,[sp,16]
  // The allocation keeps these registers.
  add x4,K,x9,lsl 3
  mov x3,x10
  cmp x3,REST_CELL_MAX
  b.HI 3f
  lsl x2,x3,3
  add x2,x2,ARR_HEADER
  allocate KIND_OBJECT
  inline_elements x11,x2,x3
  stp x3,x3,[x2,ARR_LENGTH]
  stp x11,xzr,[x2,ARR_ELEMENTS]
  orr x0,x2,ARRAY_TAG
  cbz x3,2f
1:
  ldr x13,[x4],-8
  str x13,[x11],8
  subs x3,x3,1
  b.NE 1b
2:
  ldr x14,[sp,16]
  ldp PC,x30,[sp]
  mov sp,x14
  ret
3:
  mov PC,sp
  mov x0,x3
4:
  ldr x13,[x4],-8
  stp x13,x13,[sp,-16]!
  subs x3,x3,1
  b.NE 4b
  mov x1,sp
  mov x2,ArrayOf
  bl Lunary
  mov sp,PC
  b 2b

Linterp_args_length_slow:
  adr ACC,Llength_name
  mov x9,StrTag
  orr ACC,ACC,x9
  b Linterp_args_property
Linterp_args_at_slow:
  mov x16,ACC
  bl Linterp_jit_argument
  b.NE Linterp_args_property
  mov ACC,x16
  interp_next

// Read an argument that is still in its stack frame. Both tiers call this
// without saving registers.
// In: x16 = key
// Out: EQ with x16 = value, NE if the read needs the arguments object
// Clobbers: x17, x30, d30, d31 and flags. Preserves: all others
Linterp_jit_argument:
  stp x0,x1,[sp,-16]!
  ldr x17,[K,FRAME_ARGS]
  cmp x17,OBJECT_TAG
  b.HS 2f
  fmov d30,x16
  fcvtzu x0,d30
  ucvtf d31,x0
  fcmp d30,d31
  b.NE 3f
  ldr x1,[K,FRAME_ARGC]
  cmp x0,x1
  b.HS 1f
  sub x17,x17,x0,lsl 3
  ldur x16,[x17,-8]
  b 4f
1:
  // An index past the end is undefined unless a prototype has elements.
  add x1,x0,1
  lsr x1,x1,32
  ldr x0,[S,INDEXED_PROTO]
  orr x0,x0,x1
  cbnz x0,2f
  mov x16,JS_TAG
4:
  cmp x0,x0
  b 3f
2:
  cmp sp,0
3:
  ldp x0,x1,[sp],16
  ret

// In: x0 = key, x3 = operands
// Out: x0 = value
Linterp_jit_argument_property:
  stp PC,x30,[sp,-32]!
  stp ACC,xzr,[sp,16]
  mov PC,x3
  mov ACC,x0
  interp_save
  ldr x13,[K,FRAME_ARGS]
  mov x2,x13
  cmp x13,OBJECT_TAG
  b.HS 1f
  bl Linterp_saved_arguments
1:
  mov x1,x2
  mov x0,ACC
  mov x2,At
  bl Lbinary
  ldp ACC,xzr,[sp,16]
  ldp PC,x30,[sp],32
  ret

Linterp_args_property:
  interp_save
  ldr x13,[K,FRAME_ARGS]
  mov x2,x13
  cmp x13,OBJECT_TAG
  b.HS 1f
  // Arbitrary keys and inherited accessors need one object shared by
  // all subsequent reads, including a getter that changes length.
  bl Linterp_saved_arguments
1:
  b Linterp_read_argument
// In: x13 = saved values
// Out: x2 = arguments object
Linterp_saved_arguments:
  str x30,[sp,-16]!
  mov x0,ARGS_SLOTS
  mov x1,0
  bl Linterp_arguments_from
  // Restore lexical lookup after creating the arguments object.
  ldr x9,[K,FRAME_CONTEXT]
  ldr x9,[x9]
  str x9,[K,FRAME_CONTEXT]
  ldr x30,[sp],16
  ret
Linterp_argument_miss:
  interp_save
  sub x9,x9,1
  ucvtf d0,x9
  fmov ACC,d0
  bl Linterp_materialize_args
Linterp_read_argument:
  mov x1,x2
  mov x0,ACC
  mov x2,At
  bl Lbinary
  mov ACC,x0
  interp_next
Linterp_materialize_args:
  str x30,[sp,-16]!
  ldr x9,[K,FRAME_CONSTS]
  ldr x9,[x9,CODE_HDR_DESC]
  ldr x1,[x9,FNDESC_NPARAMS]
  ldr x9,[x9,FLAGS]
  tst x9,STRICT_FN
  csel x1,x1,xzr,EQ
  add x0,x1,ARGS_SLOTS
  bl Linterp_arguments_object
  ldr x9,[K,FRAME_CONTEXT]
  add x9,x9,FIRST_SLOT
  mov x10,K
  cbz x1,2f
1:
  ldr x11,[x10,-8]!
  str x11,[x9],8
  subs x1,x1,1
  b.NE 1b
2:
  ldr x30,[sp],16
  ret

// The context of a function that uses arguments starts like an
// environment: this, the callee, the object, then mapped parameters. The
// object reads mapped parameters there and copies the other arguments.
Linterp_create_arguments:
  ldrh w0,[PC],2
  ldrh w1,[PC],2
Linterp_create_arguments_wide:
  interp_save
  bl Linterp_cover_arguments
  interp_next
// In: x9 = context slots, x10 = mapped parameters
// Out: x0 = accumulator
Linterp_jit_arguments:
  mov x0,x9
  mov x1,x10
// Arguments past the parameters lie below sp. Cover them while allocating.
Linterp_cover_arguments:
  ldr x9,[K,FRAME_ARGC]
  sub x10,K,x9,lsl 3
  and x10,x10,-16
  mov x11,sp
  cmp x10,x11
  csel x10,x10,x11,LO
  mov sp,x10
  stp x30,x11,[sp,-16]!
  bl Linterp_arguments_object
  ldp x30,x11,[sp]
  mov sp,x11
  mov x0,ACC
  ret
Linterp_arguments_object:
  mov x13,K
Linterp_arguments_from:
  stp x30,x1,[sp,-32]!
  str x13,[sp,16]
  add x2,x0,1
  lsl x2,x2,3
  allocate KIND_CONTEXT
  add x11,x2,8+ARGS_SLOTS*8
  subs x0,x0,ARGS_SLOTS
  b.EQ 4f
1:
  str JS_TAG,[x11],8
  subs x0,x0,1
  b.NE 1b
4:
  ldr x10,[K,FRAME_CONTEXT]
  ldp x11,x12,[K,FRAME_THIS]
  stp x10,x11,[x2]
  str x12,[x2,16]
  str x2,[K,FRAME_CONTEXT]
  ldr x9,[K,FRAME_ARGC]
  add x2,x9,ARG_VALUES/8
  lsl x2,x2,3
  allocate KIND_OBJECT
  mov x10,Arguments
  stp xzr,x10,[x2]
  root_proto x10,x11
  stp x10,xzr,[x2,PROTO]
  ldr x10,[K,FRAME_RETURN]
  mov x11,0
  mov x12,0
  cbz x10,1f
  ldr x10,[K,FRAME_CALLER]
  ldp x11,x12,[x10,FRAME_CALLEE]
1:
  stp x11,x12,[x2,32]
  ldr x10,[K,FRAME_CONTEXT]
  ldr x9,[K,FRAME_ARGC]
  stp x10,x9,[x2,ARG_FRAME]
  ldr x13,[sp,16]
  ldp x30,x1,[sp],32
  str x1,[x2,ARG_MAPPED]
  cbz x9,3f
  add x12,x2,ARG_VALUES
2:
  ldr x14,[x13,-8]!
  str x14,[x12],8
  subs x9,x9,1
  b.NE 2b
3:
  orr x2,x2,OBJECT_TAG
  str x2,[K,FRAME_ARGS]
  str x2,[x10,24]
  ret

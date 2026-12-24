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
Linterp_args_length_slow:
  adr ACC,Llength_name
  mov x9,StrTag
  orr ACC,ACC,x9
Linterp_args_at_slow:
  interp_save
  mov x2,x13
  cmp x13,OBJECT_TAG
  b.HS 1f
  // Arbitrary keys and inherited accessors need one object shared by
  // all subsequent reads, including a getter that changes length.
  bl Linterp_saved_arguments
1:
  b Linterp_read_argument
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
  ldr x9,[x9,FNDESC_STRICT]
  cmp x9,0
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
  // Arguments past the parameters lie below sp. Cover them while allocating.
  ldr x9,[K,FRAME_ARGC]
  sub x10,K,x9,lsl 3
  sub x10,x10,16
  and x10,x10,-16
  mov x11,sp
  cmp x10,x11
  csel x10,x10,x11,LO
  mov sp,x10
  bl Linterp_arguments_object
  ldr x9,[K,FRAME_SP]
  mov sp,x9
  interp_next
Linterp_arguments_object:
  mov x13,K
Linterp_arguments_from:
  stp x30,x1,[sp,-32]!
  str x13,[sp,16]
  add x2,x0,1
  lsl x2,x2,3
  bl Lallocate_cell
  add x11,x2,8
1:
  str JS_TAG,[x11],8
  subs x0,x0,1
  b.NE 1b
  ldr x10,[K,FRAME_CONTEXT]
  ldp x11,x12,[K,FRAME_THIS]
  stp x10,x11,[x2]
  str x12,[x2,16]
  str x2,[K,FRAME_CONTEXT]
  ldr x9,[K,FRAME_ARGC]
  add x2,x9,ARG_VALUES/8
  lsl x2,x2,3
  bl Lallocate_cell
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
  add x12,x2,ARG_VALUES
  mov x11,0
2:
  cmp x11,x9
  b.HS 3f
  ldr x14,[x13,-8]!
  str x14,[x12,x11,lsl 3]
  add x11,x11,1
  b 2b
3:
  orr x2,x2,OBJECT_TAG
  str x2,[K,FRAME_ARGS]
  str x2,[x10,24]
  ret

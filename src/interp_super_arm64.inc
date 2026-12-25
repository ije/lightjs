// Calls of a parent constructor.

// The receiver that the dispatch of a derived constructor hides from its body.
.macro interp_hidden dst,frame
  ldr \dst,[\frame,SELF]
  eor \dst,\dst,FUNCTION_TAG
  ldr \dst,[\dst,8]
  ldr \dst,[\dst,FRAME_SIZE]
  add \dst,\dst,\frame
  ldur \dst,[\dst,-8]
.endm

// Outside a repeated super, a plain bytecode parent runs in the frame of the
// call with the hidden receiver as this.
Linterp_super_enter:
  ldrsh x9,[PC],2
  ldrh w10,[PC],2
  ldrsh x12,[PC],2
  add x11,K,x9,lsl 3
  ldr x9,[K,x12,lsl 3]
  ldr x12,[x11,FRAME_CALLEE]
  ldr x0,[x9,RECEIVER]
  eor x13,x12,FUNCTION_TAG
  sub x14,x13,S
  cmp x14,x24
  ccmp x0,JS_TAG,0,LO
  b.NE Linterp_super_generic
  ldr x14,[x13,8]
  adr x15,Linterp_enter
  adr x16,Linterp_class_enter
  ldr x17,[x14,ENTRY_PC]
  cmp x17,x15
  ccmp x17,x16,4,NE
  b.NE Linterp_super_generic
  ldr x15,[x14,FLAGS]
  mov x16,LEXICAL+METHOD+BOUND+DERIVED+NEED_TARGET+NEED_ARGS+REST_PARAM+GENERATOR
  movk x16,(ASYNC_BODY+ASYNC_GEN)>>16,lsl 16
  tst x15,x16
  b.NE Linterp_super_generic
  tst x15,IS_CLASS
  b.EQ 1f
  ldr x0,[x13,INSTANCE_LIST]
  cbnz x0,Linterp_super_generic
1:
  interp_hidden x0,x9
  str x0,[x11,FRAME_THIS]
  b Linterp_call
Linterp_super_generic:
  interp_save
  stp x12,x9,[sp,-16]!
  sub x0,sp,x10,lsl 4
  add x0,x0,STACK_BUDGET
  cmp x0,BP
  b.LO Lthrow_limit
  mov x13,x10
1:
  cbz x13,2f
  ldr x0,[x11,-8]!
  stp x0,x0,[sp,-16]!
  sub x13,x13,1
  b 1b
2:
  mov A,x10
  mov B,sp
  bl Lsuper_construct
  ldr x9,[K,FRAME_SP]
  mov sp,x9
  mov ACC,A
  interp_next

// A parent that returns no object gives the hidden receiver.
Linterp_op_super_bind:
  interp_reg B
  cmp ACC,ARRAY_TAG
  b.HS 2f
  mov A,ACC
  cmp A,JS_TAG
  b.EQ 1f
  bl Lis_object
  b.HS 2f
1:
  interp_hidden ACC,B
2:
  ldr C,[B,RECEIVER]
  ldr D,[B,SELF]
  eor D,D,FUNCTION_TAG
  ldr D,[D,INSTANCE_LIST]
  cmp C,JS_TAG
  ccmp D,0,0,EQ
  b.NE 3f
  str ACC,[B,RECEIVER]
  str ACC,[K,FRAME_THIS]
  interp_next
3:
  interp_save
  mov A,ACC
  bl Lsuper_finish
  mov ACC,A
  interp_next

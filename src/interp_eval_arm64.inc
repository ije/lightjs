// A direct eval: x11 = the callee frame, x10 = argc. Only a string is
// code. The code runs as a function of no arguments with the caller's
// context and this.
Linterp_call_eval:
  tbz x10,15,2f
  and x9,ACC,0xffffffffffff
  ldr x10,[x9]
  ldr x11,[x9,16]
  add x11,x11,8
2:
  mov ACC,JS_TAG
  cbz x10,9f
  ldr ACC,[x11,-8]
  lsr x9,ACC,48
  mov x10,StrTag>>48&65535
  cmp x9,x10
  b.NE 9f
  interp_save
  mov A,ACC
  bl Lflatten
  and A,A,0xffffffffffff
  ldurh w9,[PC,-10]
  mov w10,WIDE_OPERAND
  cmp w9,w10
  b.NE 1f
  ldur w9,[PC,-20]
1:
  ldr x10,[K,FRAME_CONSTS]
  ldr B,[x10,x9,lsl 3]
  bl Lcompile_eval
  mov x14,A
  ldursh x9,[PC,-14]
  add x11,K,x9,lsl 3
  // Direct eval shares its caller's this, arguments and function identity.
  ldp x15,x16,[K,FRAME_CONTEXT]
  stp x15,x16,[x11,FRAME_CONTEXT]
  ldp x15,x16,[K,FRAME_CALLEE]
  stp x15,x16,[x11,FRAME_CALLEE]
  stp PC,K,[x11,FRAME_RETURN]
  str xzr,[x11,FRAME_ARGC]
  ldr x17,[x14,FNDESC_FRAME]
  mov x10,0
  b Linterp_call_size
9:
  interp_next

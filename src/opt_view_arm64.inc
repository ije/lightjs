// DataView methods with a constant byte order. An access is a checked element
// of the kind of the typed array: its byte order is in the high word of
// NODE_IMM, 1 for little and 2 for big endian.

// In: w4 = native id, w8 = argument count, x24 = the accumulator
Lopt_view_method:
  sub w11,w4,NativeRef+ViewMethods+6
  bl Ljit_view_kind
  // BigInt and Float16 elements need more than a load.
  cmp w13,2
  ccmp w13,8,2,NE
  b.HI Lopt_invoke
  sub w8,w8,w14
  sub w8,w8,1
  cmp w8,1
  b.HI Lopt_invoke
  ldrsh x9,[BCP,2]
  neg x9,x9
  add x9,STA,x9,lsl 2
  mov w10,2
  cbz w8,1f
  add x0,x9,x14,lsl 2
  ldr w0,[x0,4]
  cbz w0,Lopt_fail
  opt_node x0,x0
  ldrb w1,[x0,NODE_OP]
  cmp w1,SSAOP_CONST
  b.NE Lopt_invoke
  ldr x0,[x0,NODE_IMM]
  sub x0,x0,JS_TAG
  cmp x0,3
  b.HI Lopt_invoke
  mov w10,1
  cinc w10,w10,NE
1:
  add w13,w13,1
  orr x10,x13,x10,lsl AT_ORDER
  stp x9,x10,[sp,-32]!
  str x14,[sp,16]
  bl Lopt_checkpoint
  ldr x9,[sp]
  ldur w1,[x9,-12]
  cbz w1,Lopt_fail
  mov w0,SSAOP_BUILTIN
  bl Lopt_unary
  ldp x9,x4,[sp]
  ldr x14,[sp,16]
  ldur w1,[x9,-8]
  ldr w2,[x9]
  cbz w1,Lopt_fail
  cbz w2,Lopt_fail
  opt_mark x2,NODE_NUM|NODE_INDEX
  mov w3,0
  cbz x14,2f
  ldr w3,[x9,4]
  cbz w3,Lopt_fail
  opt_mark x3,NODE_NUM
2:
  mov w0,SSAOP_AT
  bl Lopt_node
  ldr x14,[sp,16]
  add sp,sp,32
  cbz x14,Lopt_result
  str xzr,[CTX,OPT_RESTART]
  mov x4,JS_TAG
  bl Lopt_new_constant
  b Lopt_result

// In: w4 = native id of a call without arguments
Lopt_date_method:
  jit_is_date w4,w9
  mov w9,NativeRef+DateSetTime
  ccmp w4,w9,4,EQ
  b.EQ 9f
  bl Lopt_marked
  cbnz w0,Lopt_invoke
  str x4,[sp,-16]!
  bl Lopt_checkpoint
  ldrsh x9,[BCP,2]
  neg x9,x9
  add x9,STA,x9,lsl 2
  ldr x4,[sp]
  ldur w1,[x9,-12]
  cbz w1,Lopt_fail
  mov w0,SSAOP_BUILTIN
  bl Lopt_unary
  ldr x4,[sp],16
  ldur w2,[x9,-8]
  cbz w2,Lopt_fail
  mov w1,0
  b Lopt_new_lookup
9:
  mov w8,0
  jit_native w4,w8,w9,Lopt_native_target,Lopt_invoke

// In: w4 = native id of a call with one argument
Lopt_lookup:
  str x4,[sp,-16]!
  bl Lopt_checkpoint
  ldrsh x9,[BCP,2]
  neg x9,x9
  add x9,STA,x9,lsl 2
  ldr x4,[sp]
  ldur w1,[x9,-12]
  cbz w1,Lopt_fail
  mov w0,SSAOP_BUILTIN
  bl Lopt_unary
  ldr x4,[sp],16
  ldur w1,[x9,-8]
  ldr w2,[x9]
  cbz w2,Lopt_fail
  cmp w4,NativeRef+ArrayIs
  csel w1,w1,wzr,NE
Lopt_new_lookup:
  mov w3,0
  mov w0,SSAOP_LOOKUP
  bl Lopt_node
  mov x24,x0
  b Lopt_inlined_result

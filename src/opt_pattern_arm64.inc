// Array patterns over plain arrays. The four registers of the iterator hold
// what the interpreter would have there: the index of the next element as a
// number, zero, the array and zero for its kind. An exit resumes with this record.

// In: x24 = iterated value
Lopt_iter_open:
  cbz x24,Lopt_fail
  opt_node x0,x24
  ldrb w0,[x0,NODE_OP]
  cmp w0,OP_BindRest
  b.EQ Lopt_pair_open
  ldr x0,[S,ITERATION_CHANGED]
  cbnz x0,Lopt_fail
  bl Lopt_checkpoint
  mov w0,OP_IterOpen
  mov x1,x24
  mov x4,0
  bl Lopt_unary
  mov x4,0
  bl Lopt_new_constant
  bl Lopt_record
  stp w0,w24,[x9,-12]
  stp w0,w0,[x9,-4]
  b Lopt_next

// In: x24 = completion token. Only the end of the pattern gets here.
Lopt_iter_close:
  bl Lopt_record
  ldur w1,[x9,-12]
  bl Lopt_raw
  cbnz x10,Lopt_fail
  mov x1,x24
  bl Lopt_raw
  cbnz x10,Lopt_fail
  bl Lopt_record
  ldur w1,[x9,-8]
  cbz w1,Lopt_fail
  opt_node x1,x1
  ldrb w1,[x1,NODE_OP]
  cmp w1,OP_BindRest
  b.EQ Lopt_pair_close
  // User code may have given the iterator a method to close it.
  bl Lopt_checkpoint
  mov w0,OP_JmpArrays
  mov x1,0
  mov x4,0
  bl Lopt_unary
  b Lopt_next

// The next element. The end of the array and a hole leave.
Lopt_bind_next:
  bl Lopt_record
  ldr w10,[x9]
  cbz w10,Lopt_fail
  opt_node x1,x10
  ldrb w0,[x1,NODE_OP]
  cmp w0,SSAOP_CONST
  b.NE Lopt_fail
  ldr d0,[x1,NODE_IMM]
  fmov d1,1.0
  fadd d1,d0,d1
  fmov x4,d1
  bl Lopt_new_constant
  mov x24,x0
  bl Lopt_record
  ldur w1,[x9,-8]
  cbz w1,Lopt_fail
  opt_node x5,x1
  ldrb w1,[x5,NODE_OP]
  cmp w1,OP_BindRest
  b.EQ Lopt_pair_next
  bl Lopt_checkpoint
  mov x2,x10
  opt_mark x2,NODE_NUM|NODE_INDEX
  bl Lopt_record
  ldur w1,[x9,-8]
  cbz w1,Lopt_fail
  str w24,[x9]
  mov w3,0
  mov x4,0
  mov w0,SSAOP_AT
  bl Lopt_node
  b Lopt_result

// Out: x9 = map entry of the first register of the iterator. The next
//   registers are below it
// Clobbers: x1
Lopt_record:
  ldrsh x1,[BCP,2]
  mvn x1,x1
  add x9,STA,x1,lsl 2
  ret

// In:  x1 = node
// Out: x10 = its raw integer, or -1. Every other value of these registers
//   has a tag or an exponent
// Clobbers: x1, x2
Lopt_raw:
  mov x10,-1
  cbz x1,1f
  opt_node x1,x1
  ldrb w2,[x1,NODE_OP]
  cmp w2,SSAOP_CONST
  b.NE 1f
  ldr x2,[x1,NODE_IMM]
  tst x2,0xffffffff00000000
  csel x10,x2,x10,EQ
1:
  ret

// The rest array of a function that runs in place of its call. Nothing can
// observe the array before it is complete, so a failed guard repeats the
// call. After that the frame no longer needs the arguments.
#define REST_LIMIT 4          // inline elements of an empty array
Lopt_rest:
  ldr x0,[CTX,OPT_DEPTH]
  cbz x0,Lopt_fail
  ldr x0,[CTX,OPT_MUTABLE]
  cbz x0,Lopt_mutate
  ldr x0,[CTX,OPT_RESTART]
  cbz x0,Lopt_fail
  ldr x1,[CTX,OPT_DESC]
  ldr x2,[x1,FNDESC_CODE]
  cmp x2,BCP
  b.NE Lopt_fail
  ldr x9,[CTX,OPT_FRAME]
  ldp x9,x2,[x9]
  ldrh w0,[x2]
  cmp w0,OP_Call
  b.NE Lopt_fail
  opt_forwarded x2,0
  b.EQ Lopt_fail
  ldrsh x0,[x2,2]
  ldrh w10,[x2,4]
  sub x9,x9,x0,lsl 2
  // The operand names the register of the first extra argument.
  ldrsh x0,[BCP,2]
  mvn x0,x0
  add x9,x9,x0,lsl 2
  subs x10,x10,x0
  csel x10,x10,xzr,HI
  cmp x10,REST_LIMIT
  b.HI Lopt_fail
  bl Lopt_checkpoint
  mov w0,SSAOP_INTRINSIC
  mov x4,ArrayCtor
  bl Lopt_input
  mov x24,x0
1:
  cbz x10,Lopt_rest_done
  ldr w2,[x9],4
  cbz w2,Lopt_fail
  mov w0,SSAOP_INTRINSIC
  mov x1,x24
  mov x4,ArrayMethods
  bl Lopt_binary
  sub x10,x10,1
  b 1b
Lopt_rest_done:
  str xzr,[CTX,OPT_RESTART]
  b Lopt_next

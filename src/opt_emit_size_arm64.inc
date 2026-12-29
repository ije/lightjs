// In: STA = SSAOP_SIZE, whose NODE_IMM is the GetNamed
Lopt_emit_size:
  ldr w0,[STA,NODE_SNAP]
  mov w1,0
  bl Lopt_exit
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_src
  cbnz w1,Lopt_fail
  mov w2,w0
  mov w1,16
  bl Lopt_decode_object
  opt_ins cbnz x17,.
  bl Ljit_bcold
  ldr x8,[STA,NODE_IMM]
  opt_emit ldp x17,x15,[x16]
  ldur w2,[x8,10]
  opt_ins cmp x15,0
  orr w0,w0,w2,lsl 10
  str w0,[J],4
  opt_emit ccmp x17,0,0,EQ
  opt_guard NE
  // The code goes when the prototype gets another size.
  ldr x8,[STA,NODE_IMM]
  ldur x2,[x8,18]
  mov w1,17
  bl Ljit_imm
  opt_emit ldr x15,[x16,PROTO]
  opt_emit cmp x15,x17
  opt_guard NE
  mov w1,w24
  mov w2,16
  mov w3,COLLECTION_SIZE
  opt_mem ldr x0,[x0]
  b Lopt_done

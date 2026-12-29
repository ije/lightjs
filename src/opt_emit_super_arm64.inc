Lopt_emit_pinned:
  ldr w0,[STA,NODE_SNAP]
  mov w1,0
  bl Lopt_exit
  ldr x10,[STA,NODE_IMM]
  ldp x10,x0,[x10]
  mov x11,0
  bl Ljit_depend_key
  cbz x0,Lopt_fail
  bl Ljit_valid
  b Lopt_advance

// OP_SuperBase, or OP_CheckThis with an object that the input must be, 0 or
// CHECK_NO_SLOTS for the raw object of a guard
Lopt_emit_super:
  ldr w0,[STA,NODE_SNAP]
  mov w1,0
  bl Lopt_exit
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_src
  mov w2,w0
  cmp w28,OP_CheckThis
  b.NE 11f
  ldr x8,[STA,NODE_IMM]
  cmp x8,CHECK_NO_SLOTS
  b.EQ 5f
11:
  cbnz w1,Lopt_fail
  cmp w28,OP_CheckThis
  b.NE 1f
  cbnz x8,4f
  mov w1,0
  mov w3,0
  opt_rrr cmp x0,x26
  opt_guard LO
  b Lopt_advance
5:
  cmp w1,REP_RAW
  b.NE Lopt_fail
  mov w1,16
  mov w3,NONEXT
  opt_mem ldr x0,[x0]
  opt_emit tst x16,1<<SLOTS_BIT
  opt_guard NE
  b Lopt_advance
4:
  mov w9,w2
  mov w1,16
  mov x2,x8
  bl Ljit_imm
  mov w1,0
  mov w2,w9
  mov w3,16
  opt_rrr cmp x0,x0
  opt_guard NE
  b Lopt_advance
1:
  mov w1,16
  mov w3,0
  opt_rrr and x0,x0,0xffffffffffff
  ldr x8,[STA,NODE_IMM]
  cmp x8,SUPER_CLASS
  b.HI 3f
  b.EQ 2f
  opt_emit ldr x16,[x16,HOME_OBJECT]
  opt_emit cmp x16,0
  opt_guard EQ
  opt_emit and x16,x16,0xffffffffffff
  b 3f
2:
  opt_emit ldr x16,[x16,CLASS_HOME]
  opt_emit eor x16,x16,x27
  opt_emit sub x17,x16,x22
  opt_emit cmp x17,x24
  opt_guard HS
3:
  mov w1,w24
  mov w2,16
  mov w3,PROTO
  opt_mem ldr x0,[x0]
  b Lopt_done

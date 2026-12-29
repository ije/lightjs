// ARM64 lowering. Keep instruction literals near this emitter.
// opt_ins loads the encoding into compiler w0. opt_emit also advances J
// by four bytes. Registers named in op belong to the generated code.
.macro opt_ins op:vararg
  .ifndef "Loptop_\op"
    b 991f
"Loptop_\op":
    \op
991:
  .endif
  ldr w0,"Loptop_\op"
.endm
.macro opt_emit op:vararg
  opt_ins \op
  str w0,[J],4
.endm
// opt_rrr uses w1-w3 as rd/rn/rm. opt_mem uses w1/w2 as rt/base
// and consumes the byte offset in x3. Both advance J and clobber w0, x30.
.macro opt_rrr op:vararg
  opt_ins \op
  bl Ljit_put
.endm
.macro opt_mem op:vararg
  opt_ins \op
  bl Ljit_putm
.endm
.macro opt_guard cc
  opt_ins b.\cc .
  bl Ljit_bcold
.endm
.macro opt_restore
  ldr x0,[CTX,OPT_SAVED]
  cbz x0,989f
  opt_emit mov x24,SCRIPT_BYTES
  opt_emit mov x26,ArrTag
  opt_emit mov x27,ObjTag
  opt_emit mov x28,FnTag
989:
.endm

// w0 node, w1 scratch (12..14). Return register and form in w0,w1.
// A cursor always has a register, so x2 still points to its node.
// May emit a reload at J. Scratch x2-x7, d0 and flags. Keeps x8-x20.
Lopt_src:
  opt_node x2,x0
  ldrb w4,[x2,NODE_REG]
  ldrb w5,[x2,NODE_REP]
  cmp w4,NODE_REG_TAG
  b.NE 4f
  stp x30,x1,[sp,-16]!
  ldrb w0,[x2,NODE_OP]
  ldr x2,[x2,NODE_IMM]
  cmp w0,SSAOP_SLOT
  b.EQ 5f
  cmp w0,SSAOP_ROOT
  b.EQ 51f
  bl Ljit_imm
  b 6f
51:
  mov w2,22
  mov w3,ROOT_ENV+RECEIVER
  opt_mem ldr x0,[x0]
  b 6f
5:
  mov x0,x2
  bl Ljit_homeoff
  mov w2,21
  opt_mem ldr x0,[x0]
6:
  ldp x30,x0,[sp],16
  mov w1,REP_TAG
  ret
4:
  cmp w4,NODE_REG_INT
  b.NE 3f
  stp x30,x1,[sp,-16]!
  ldr d0,[x2,NODE_IMM]
  fcvtzs w2,d0
  bl Ljit_imm
  ldp x30,x0,[sp],16
  mov w1,REP_INT
  ret
3:
  cmp w4,NODE_REG_SPILL
  b.EQ 31f
  // The result of a call can stay in x23.
  cmp w4,23
  ccmp w4,OPT_GP_COUNT,0,NE
  b.HS 2f
  cmp w5,REP_FP
  b.EQ 2f
  // An exit can need a value after its register was given away.
  ssa_interval x3,x27,x0
  ldr w6,[x3,INTERVAL_SPILL]
  tbz w6,INTERVAL_HOME,2f
  sub x6,STA,x26
  add x6,x27,x6,lsr 1
  ldr w6,[x6,INTERVAL_POS]
  ldr w7,[x3,INTERVAL_END]
  cmp w6,w7
  b.LS 2f
31:
  str x30,[sp,-16]!
  ssa_interval x2,x27,x0
  ldr w3,[x2,INTERVAL_SPILL]
  and w3,w3,~(1<<INTERVAL_HOME)
  mov w2,31
  cmp w5,REP_FP
  b.EQ 1f
  opt_mem ldr x0,[x0]
  b 11f
1:
  add w1,w1,14
  opt_mem ldr d0,[x0]
11:
  mov w4,w1
  ldr x30,[sp],16
2:
  mov w0,w4
  mov w1,w5
  ret

// Load and convert a number to double or int32 for an arithmetic use.
Lopt_double:
  stp x30,x1,[sp,-16]!
  opt_node x2,x0
  ldrb w3,[x2,NODE_REG]
  cmp w3,NODE_REG_INT
  b.NE 4f
  ldr x2,[x2,NODE_IMM]
  add w1,w1,14
  bl Ljit_double_const
  ldp x30,x0,[sp],16
  add w0,w0,14
  ret
4:
  bl Lopt_src
  cmp w1,REP_FP
  b.EQ 1f
  cmp w1,REP_INT
  ccmp w1,REP_WIDE,4,NE
  b.NE Lopt_fail
  cmp w1,REP_WIDE
  mov w2,w0
  ldr x1,[sp,8]
  add w1,w1,14
  mov x3,0
  b.EQ 2f
  opt_rrr scvtf d0,w0
  b 3f
2:
  opt_rrr scvtf d0,x0
3:
  mov w0,w1
1:
  ldr x30,[sp],16
  ret
Lopt_int:
  stp x30,x1,[sp,-16]!
  bl Lopt_src
  cmp w1,REP_INT
  ccmp w1,REP_WIDE,4,NE
  b.EQ 1f
  cmp w1,REP_FP
  b.NE Lopt_fail
  mov w2,w0
  ldr x1,[sp,8]
  bl Ljit_double_to_int
1:
  ldr x30,[sp],16
  ret

// w0 node, w1 scratch. Return a tagged register in w0.
Lopt_box:
  opt_node x2,x0
  ldrb w2,[x2,NODE_REP]
  cmp w2,REP_BIG
  b.EQ Lword_box
  stp x30,x1,[sp,-16]!
  bl Lopt_src
  cmp w1,REP_CURSOR
  b.NE 8f
  // Recover the old or incremented index, depending on the snapshot
  // and whether the memory instruction has already advanced the pointer.
  ldr w3,[x2,NODE_BASE]
  ldrb w4,[x2,NODE_OP]
  cmp w4,OP_Inc
  cset w4,EQ
  sub x5,STA,x26
  add x5,x27,x5,lsr 1
  ldr w5,[x5,INTERVAL_POS]
  cmp w5,w3,lsr 8
  cset w5,HI
  mov w1,16
  mov w2,w0
  uxtb w3,w3
  opt_rrr sub x0,x0,x0
  opt_emit lsr x16,x16,3
  cmp w4,w5
  b.EQ 7f
  b.HI 6f
  opt_emit sub w16,w16,1
  b 7f
6:
  opt_emit add w16,w16,1
7:
  mov w0,16
  mov w1,REP_INT
8:
  cbz w1,2f
  mov w2,w0
  mov x3,0
  cmp w1,REP_FP
  b.EQ 1f
  cmp w1,REP_WIDE
  b.NE 3f
  mov w1,31
  opt_rrr scvtf d0,x0
  b 4f
3:
  cmp w1,REP_INT
  b.NE Lopt_fail
  mov w1,31
  opt_rrr scvtf d0,w0
4:
  mov w2,31
1:
  ldr x1,[sp,8]
  opt_rrr fmov x0,d0
  mov w0,w1
2:
  ldr x30,[sp],16
  ret

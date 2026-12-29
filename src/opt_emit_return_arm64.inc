Lopt_ret:
  ldr w0,[STA,NODE_A]
  ldr w1,[CTX,JIT_LEAF]
  tbz w1,0,1f
  opt_node x0,x0
  ldrb w2,[x0,NODE_REG]
  cmp w2,24
  b.EQ 2f
  mov w1,24
  mov w3,0
  opt_rrr fmov d0,d0
2:
  opt_emit ret
  b 3f
1:
  mov w1,12
  bl Lopt_box
  mov w3,w0
  mov w1,23
  mov w2,0
  opt_rrr mov x0,x0
  ldr w0,[CTX,JIT_LEAF]
  cbz w0,11f
  opt_emit cbz x11,.+8
  opt_emit ret x11
11:
  opt_restore
  // Both VM and machine-code returns restore the caller's own sp.
Lopt_exit_function:
  bl Ljit_return_acc
3:
  ldr w0,[STA,NODE_NEXT]
  cbnz w0,Lopt_advance
  b Lopt_finish

// All destinations are live for the whole loop. A move whose source is
// itself a phi is staged so that cycles and fan-out are parallel.
Lopt_back:
  ldr x28,[CTX,OPT_COUNT]
  mov x23,1
  mov x14,0
1:
  ssa_interval x10,x27,x23
  ldr w0,[x10,INTERVAL_MOVE]
  cbz x0,3f
  cmp x0,x23
  b.EQ 3f
  opt_node x1,x0
  ldrb w1,[x1,NODE_FLAGS]
  tbz w1,1,3f
  mov w1,12
  bl Lopt_src
  add x2,x14,1
  lsl x2,x2,3
  cmp x2,2048
  b.HI Lopt_fail
  mov x3,x14
  add x14,x14,1
  ldr x2,[CTX,OPT_SPILLS]
  add x3,x2,x3,lsl 3
  str w3,[x10,INTERVAL_POS]
  mov w2,31
  cmp w1,REP_FP
  mov w1,w0
  b.EQ 2f
  opt_mem str x0,[x0]
  b 3f
2:
  opt_mem str d0,[x0]
3:
  add x23,x23,1
  cmp x23,x28
  b.LS 1b
  mov x23,1
4:
  ssa_interval x10,x27,x23
  ldr w0,[x10,INTERVAL_MOVE]
  cbz x0,9f
  cmp x0,x23
  b.EQ 9f
  opt_node x11,x23
  ldrb w12,[x11,NODE_REP]
  ldrb w13,[x11,NODE_REG]
  opt_node x1,x0
  ldrb w2,[x1,NODE_FLAGS]
  tbz w2,1,5f
  ldrb w1,[x1,NODE_REP]
  ldr w3,[x10,INTERVAL_POS]
  mov w2,31
  cmp w12,REP_FP
  ccmp w1,REP_INT,0,EQ
  b.NE 43f
  mov w1,12
  opt_mem ldr x0,[x0]
  opt_emit scvtf d26,w12
  mov w0,26
  b 7f
43:
  cmp w1,w12
  b.NE Lopt_fail
  cmp w12,REP_FP
  b.EQ 41f
  mov w1,12
  opt_mem ldr x0,[x0]
  b 42f
41:
  mov w1,26
  opt_mem ldr d0,[x0]
42:
  mov w0,w1
  b 7f
5:
  mov w1,12
  cmp w12,REP_FP
  b.EQ 6f
  cbnz w12,51f
  bl Lopt_box
  b 7f
50:
  bl Lword_source
  b 7f
51:
  cmp w12,REP_BIG
  b.EQ 50b
  bl Lopt_src
  cmp w1,w12
  b.NE Lopt_fail
  b 7f
6:
  bl Lopt_double
7:
  cmp w13,NODE_REG_SPILL
  b.NE 8f
  ldr w3,[x10,INTERVAL_SPILL]
  mov w1,w0
  mov w2,31
  cmp w12,REP_FP
  b.EQ 71f
  opt_mem str x0,[x0]
  b 9f
71:
  opt_mem str d0,[x0]
  b 9f
8:
  cmp w0,w13
  b.EQ 9f
  mov w1,w13
  cmp w12,REP_FP
  b.EQ 81f
  mov w2,0
  mov w3,w0
  opt_rrr mov x0,x0
  b 9f
81:
  mov w2,w0
  mov w3,0
  opt_rrr fmov d0,d0
9:
  add x23,x23,1
  cmp x23,x28
  b.LS 4b
  ldr STA,[CTX,OPT_TEST]
  cbz STA,10f
  ldr x0,[CTX,OPT_BODY]
  ldr x1,[CTX,JIT_OUT]
  add x0,x1,x0
  bl Ljit_patch
  ldrb w28,[STA,NODE_OP]
  b Lopt_compare
10:
  bl Ljit_here
  ldr x1,[CTX,OPT_BODY]
  bl Ljit_fix
  opt_emit b .
Lopt_finish:
#ifdef LJS_VM_OPT_DEBUG
  mov x0,x26
  ldr x1,[CTX,OPT_HEAD]
  mov x2,x27
  ldr x3,[CTX,OPT_LOOP]
  and x3,x3,1
  ldr x4,[CTX,JIT_OUT]
  mov x5,J
  ldr x6,[CTX,JIT_DESC]
  ldr x6,[x6,FN_START]
  system(js_vm_opt_dump)
#endif
  // Every conditional jump has its target now.
  ldr x0,[CTX,OPT_NMISS]
  cbnz x0,Lopt_fail
  b Ljit_finish

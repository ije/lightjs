// Emit conditions and the edges between their arms.

// w4 is the condition code for true. A following branch can use
// the flags directly when it is the only consumer.
Lopt_boolean:
  mov x1,STA
1:
  ldr w2,[x1,NODE_NEXT]
  cbz w2,2f
  opt_node x1,x2
  ldrb w0,[x1,NODE_OP]
  cbz w0,1b
  cmp w0,SSAOP_COND
  b.EQ 3f
  // The phis of the branch come first. They and constants have no code here.
  ldrb w3,[x1,NODE_REG]
  sub w3,w3,NODE_REG_TAG
  cmp w3,1
  b.LS 1b
  cmp w0,SSAOP_SELECT
  b.NE 2f
  ldr w0,[x1,NODE_A]
  cbnz w0,2f
  ssa_interval x3,x27,x2
  ldr w3,[x3,INTERVAL_SPILL]
  tbz w3,INTERVAL_HOME,1b
  b 2f
3:
  ldr w0,[x1,NODE_BASE]
  cbnz w0,2f
  ldr w0,[x1,NODE_A]
  cmp w0,w23
  b.NE 2f
  ssa_interval x3,x27,BCP
  ldr w3,[x3,INTERVAL_END]
  ssa_interval x2,x27,x2
  ldr w2,[x2,INTERVAL_POS]
  cmp w2,w3
  b.NE 2f
  mov STA,x1
  cmp w28,OP_InstanceOf
  b.NE Lopt_cond_flags
  ldr w0,[STA,NODE_IMM]
  cmp w0,OP_JmpIfTrue
  b.NE Lopt_cond_flags
  // The walk already tests for a match. Target the true arm directly.
  opt_ins b.EQ .
  str w0,[x8]
  ldrb w1,[STA,NODE_FLAGS]
  tbnz w1,6,4f
  str x8,[CTX,OPT_PATCH]
  b Lopt_advance
4:
  ldr x1,[CTX,OPT_NMISS]
  add x2,CTX,OPT_MISSES
  str x8,[x2,x1,lsl 3]
  add x1,x1,1
  str x1,[CTX,OPT_NMISS]
  b Lopt_advance
2:
  opt_emit add x16,x25,2
  opt_ins csinc x0,x16,x16,EQ
  eor w4,w4,1
  orr w0,w0,w4,lsl 12
  orr w0,w0,w24
  str w0,[J],4
  b Lopt_done

Lopt_condition:
  cmp w28,OP_Not
  b.NE 71f
  ldr w0,[STA,NODE_IMM]
  cbz w0,8f
71:
  ldr w0,[STA,NODE_A]
  opt_node x1,x0
  ldrb w2,[x1,NODE_REP]
  cbnz w2,7f
  ldr w2,[STA,NODE_BASE]
  cbnz w2,7f
  ldrb w2,[x1,NODE_OP]
  cmp w2,OP_InstanceOf
  mov w3,OP_IsNumber
  ccmp w2,w3,4,NE
  mov w3,OP_IsType
  ccmp w2,w3,4,NE
  mov w3,SSAOP_BOOL
  ccmp w2,w3,4,NE
  mov w3,SSAOP_EQUAL
  ccmp w2,w3,4,NE
  mov w3,OP_Not
  ccmp w2,w3,4,NE
  b.NE 74f
  mov w1,12
  bl Lopt_src
  mov w2,w0
  mov w1,0
  mov w3,0
  opt_rrr sub x16,x0,x25
  opt_emit cmp x16,3
  b 73f
74:
  cmp w28,OP_Not
  b.EQ 7f
  cmp w2,OP_GetKeyed
  mov w3,SSAOP_AT
  ccmp w2,w3,4,NE
  b.EQ 8f
7:
  mov w1,12
  bl Lopt_src
  mov w2,w0
  cbz w1,72f
  mov w3,0
  cmp w1,REP_RAW
  b.EQ Lopt_fail
  cmp w1,REP_FP
  mov w1,0
  b.EQ 71f
  b.LO 70f
  // A packed element keeps its tag in the upper half of an int32.
  opt_rrr cmp x0,0
  b 701f
70:
  opt_rrr cmp w0,0
701:
  opt_emit ccmp xzr,xzr,0,NE
  b 73f
71:
  opt_rrr fcmp d0,0.0
  opt_emit cset w16,NE
  opt_emit ccmp w16,1,0,VC
  b 73f
72:
  ldr x1,[CTX,OPT_SAVED]
  cmp x1,14
  b.HS Lopt_fail
  ldr x1,[CTX,JIT_STUB]
  stp x1,xzr,[sp,-16]!
  ldr w1,[STA,NODE_A]
  opt_node x1,x1
  ldrb w1,[x1,NODE_OP]
  cmp w1,SSAOP_SELECT
  b.NE 79f
  // Merged predicates often yield true, false, null or undefined.
  mov w1,0
  mov w3,0
  opt_rrr sub x16,x0,x25
  opt_emit cmp x16,3
  str J,[sp,8]
  opt_emit b.LS .
  mov w0,w2
79:
  bl Ljit_truth
  opt_emit ccmp xzr,xzr,0,NE
  ldp x1,x0,[sp],16
  str x1,[CTX,JIT_STUB]
  cbz x0,73f
  bl Ljit_patch
73:
  cmp w28,OP_Not
  b.NE 74f
  // Z is set for truthy values.
  mov w4,1
  b Lopt_boolean
74:
  ldr w0,[STA,NODE_BASE]
  cbz w0,5f
  mov w1,1
  ldr w0,[STA,NODE_SNAP]
  bl Lopt_exit
  ldr w0,[STA,NODE_IMM]
  sub w0,w0,OP_JmpIfTrue
  mov w1,0x54000000
  orr w0,w0,w1
  bl Ljit_bcold
  b Lopt_advance
8:
  ldr w0,[STA,NODE_SNAP]
  cmp w28,OP_Not
  mov w1,EXIT_COUNTED+1
  csel w1,w1,wzr,EQ
  bl Lopt_exit
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_src
  cbnz w1,Lopt_fail
  mov w2,w0
  cmp w28,OP_Not
  b.NE 3f
  mov w1,0
  mov w3,26
  mov w10,w2
  opt_rrr cmp x0,x0
  opt_guard LO
  ldr x0,[S,REALM_ROOT]
  ldr x0,[x0,HAS_DDA]
  cbz x0,Lopt_advance
  mov w1,16
  mov w2,w10
  mov w3,27
  opt_rrr eor x0,x0,x0
  opt_emit tst x16,0xffff000000000000
  opt_emit b.NE .+16
  opt_emit ldr x17,[x16,8]
  opt_emit cmp x17,HostDDA
  opt_guard EQ
  b Lopt_advance
3:
  mov w1,16
  mov w3,25
  opt_rrr sub x0,x0,x0
  // A tagged array element may be undefined, null, boolean or string.
  // Keep Z set for truthy values, as in the boolean-only path.
  opt_emit cmp x16,3
  // In "if (s) ... s.length", only a string can take the fast path.
  // Let true reach the type guard and reuse the decoded string.
  ldr w0,[STA,NODE_IMM]
  cmp w0,OP_JmpIfFalse
  b.NE 31f
  ldr w0,[STA,NODE_NEXT]
  opt_node x0,x0
  ldrb w1,[x0,NODE_OP]
  cmp w1,OP_GetArrayLength
  b.NE 31f
  ldr w1,[STA,NODE_A]
  ldr w2,[x0,NODE_A]
  cmp w1,w2
  b.NE 31f
  ldr w1,[x0,NODE_IMM]
  cbz w1,31f
  str x0,[CTX,OPT_PREPARED]
  opt_emit b.LO .+32
  b 32f
31:
  opt_emit b.LS .+32
32:
  opt_emit eor x16,x16,0x1000000000000
  opt_emit tst x16,0xffff000000000000
  opt_guard NE
  opt_emit tbnz x16,47,.+16
  opt_emit ldrb w17,[x16]
  opt_emit cmp w17,0
  opt_emit ccmp w17,w17,0,NE
5:
  mov w4,0
Lopt_cond_flags:
  ldr w0,[STA,NODE_IMM]
  sub w0,w0,OP_JmpIfTrue
  eor w0,w0,w4
  ldrb w1,[STA,NODE_FLAGS]
  tbnz w1,6,Lopt_pending_branch
  str J,[CTX,OPT_PATCH]
  mov w1,0x54000000
  orr w0,w0,w1
  str w0,[J],4
  b Lopt_advance
Lopt_skip:
  ldr x9,[CTX,OPT_PATCH]
  str J,[CTX,OPT_PATCH]
  opt_emit b .
  mov x0,x9
  bl Ljit_patch
  ldr x0,[CTX,OPT_PATCH2]
  cbz x0,Lopt_advance
  str xzr,[CTX,OPT_PATCH2]
  bl Ljit_patch
  b Lopt_advance
Lopt_meet:
  // A filter can meet the arms of a region, which patch their own branches.
  ldr x0,[CTX,OPT_PATCH]
  cbz x0,1f
  str xzr,[CTX,OPT_PATCH]
  bl Ljit_patch
1:
  ldr x0,[CTX,OPT_PATCH2]
  cbz x0,Lopt_advance
  str xzr,[CTX,OPT_PATCH2]
  bl Ljit_patch
  b Lopt_advance

Lopt_else:
  ldr x1,[CTX,OPT_NMISS]
  cbz x1,Lopt_fail
  sub x1,x1,1
  str x1,[CTX,OPT_NMISS]
  add x0,CTX,OPT_MISSES
  ldr x0,[x0,x1,lsl 3]
  bl Ljit_patch
  b Lopt_advance

Lopt_join:
  ldr x0,[STA,NODE_IMM]
  tbz x0,63,3f
  neg x0,x0
  opt_node x0,x0
  ldr x0,[x0,NODE_IMM]
1:
  ldr w1,[x0]
  sub x2,J,x0
  lsr w2,w2,2
  mov w3,0x14000000
  orr w2,w2,w3
  str w2,[x0]
  sub x0,x0,x1
  cbnz w1,1b
  b Lopt_advance
3:
  ldr x9,[CTX,OPT_NEDGES]
  add x10,CTX,OPT_EDGES
1:
  cbz x9,Lopt_fail
  sub x9,x9,1
  ldr x0,[x10,x9,lsl 3]
  bl Ljit_patch
  ldr x0,[STA,NODE_IMM]
  cbnz x0,2f
  cbnz x9,1b
2:
  str x9,[CTX,OPT_NEDGES]
  b Lopt_advance

// x === "text". Any other type differs. The first word decides most tests of strings.
// In: STA = node, x10 = flat string
Lopt_equal_literal:
  sub sp,sp,48
  str x10,[sp]
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_box
  mov w2,w0
  opt_emit mov x17,StrTag
  mov w1,16
  mov w3,17
  opt_rrr eor x0,x0,x0
  opt_emit tst x16,0xffff000000000000
  str J,[sp,8]
  opt_emit b.NE .
  opt_emit tst x16,0x800000000000
  opt_guard NE
  ldr x2,[sp]
  untag x2
  bl Ljit_pack_text
  stp x8,x9,[sp,16]
  opt_emit and x17,x16,4095
  opt_emit cmp x17,4088
  str J,[sp,32]
  opt_emit b.HI .
  mov x2,x9
  tbnz x8,6,1f
  // A short text and its end fit in one word.
  mov w0,56
  sub w0,w0,w8
  lsl x2,x9,x0
  opt_emit ldr x16,[x16]
  mov w1,17
  bl Ljit_imm
  opt_ins cmp x17,x16,lsl 0
  ldr w8,[sp,16]
  mov w1,56
  sub w8,w1,w8
  orr w0,w0,w8,lsl 10
  str w0,[J],4
  str J,[sp,40]
  opt_emit b .
  b 2f
1:
  mov w1,17
  bl Ljit_imm
  opt_emit ldr x14,[x16]
  opt_emit cmp x14,x17
  str J,[sp,40]
  opt_emit b.NE .
2:
  ldr x0,[sp,32]
  bl Ljit_patch
  ldr x2,[sp]
  mov w1,17
  bl Ljit_imm
  opt_emit and x17,x17,0xffffffffffff
  opt_emit cmp x16,x17
  str J,[sp,32]
  opt_emit b.EQ .
  bl Lopt_equal_texts
  ldr x0,[sp,8]
  bl Ljit_patch
  ldr x0,[sp,32]
  bl Ljit_patch
  ldr x0,[sp,40]
  bl Ljit_patch
  add sp,sp,48
  ldr w1,[STA,NODE_IMM]
  and w1,w1,1
  b Lopt_compare_boolean
// Emit code that compares the texts at x16 and x17, words within a page.
// A difference counts only if no byte below it ends both strings.
// Out: EQ in the code if they are equal. The code clobbers x12-x17.
// Clobbers: v0. Preserves: everything else but J
Lopt_equal_texts:
  output_begin
1:
    orr x14,x16,x17
    and x14,x14,4095
    cmp x14,4088
    b.HI 2f
    ldr x12,[x16],8
    ldr x13,[x17],8
    mov x14,0x0101010101010101
    sub x14,x12,x14
    bic x14,x14,x12
    and x14,x14,0x8080808080808080
    eor x13,x12,x13
    sub x15,x13,1
    bic x15,x15,x13
    ands x14,x14,x15
    ccmp x13,0,0,EQ
    b.EQ 1b
    cmp x14,0
    // Swap the result: a terminator below the difference means equal.
    cset w14,EQ
    cmp w14,0
    b 3f
2:
    ldrb w14,[x16],1
    ldrb w15,[x17],1
    cmp w14,w15
    b.NE 3f
    cbnz w15,2b
3:
  output_end
  ret

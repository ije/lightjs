// Numeric comparisons are fused with their conditional edge. For floating
// point, unordered is false except for != and !==.
Lopt_compare:
  cmp w28,SSAOP_EQUAL
  b.NE 1f
  ldr w0,[STA,NODE_IMM]
  tst w0,EQUAL_ORDER
  b.NE Lopt_emit_order
1:
  ldr w0,[STA,NODE_SNAP]
  cbz w0,0f
  cmp w28,SSAOP_SELECT
  cset w1,NE
  b.NE 9f
  ldrb w2,[STA,NODE_REP]
  cbz w2,0f
9:
  sub w2,w28,OP_TestLt
  cmp w2,OP_TestEqAny-OP_TestLt
  b.HS 91f
  // NODE_BASE has the kind of exit of an arm that always leaves.
  ldr w2,[STA,NODE_BASE]
  cmp w2,0
  csel w1,w2,w1,NE
91:
  bl Lopt_exit
  ldr x10,[CTX,OPT_DEC]
  cbz x10,0f
  ldr x1,[CTX,OPT_TEST]
  cmp STA,x1
  b.NE 0f
  ldr w0,[x10,NODE_A]
  mov w1,12
  bl Lopt_src
  ldrb w1,[x10,NODE_REG]
  mov w2,w0
  mov w3,0
  opt_rrr subs w0,w0,1
  far_addr x1,Ljit_int_cc
  b Lopt_compare_condition
0:
  cmp w28,SSAOP_EQUAL
  b.NE 15f
  ldr w10,[STA,NODE_IMM]
  tbnz w10,1,14f
  tst w10,EQUAL_NULLISH
  b.NE Lopt_emit_nullish
  tst w10,EQUAL_LOOSE
  b.NE 01f
  ldp w9,w0,[STA,NODE_A]
  bl Lopt_literal_char
  mov w10,w1
  cbnz w1,Lopt_emit_same_char
  mov w0,w9
  ldr w9,[STA,NODE_B]
  bl Lopt_literal_char
  mov w10,w1
  cbnz w1,Lopt_emit_same_char
01:
  // Two numbers compare as doubles, including NaN and signed zeros.
  // Equal bits suffice for other values. Compare flat strings here,
  // leaving ropes and distinct BigInts to the interpreter.
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_box
  mov w10,w0
  ldr w0,[STA,NODE_B]
  mov w1,13
  bl Lopt_box
  mov w11,w0
  mov w1,0
  mov w2,w10
  mov w3,0
  opt_rrr cmp x0,x25
  mov w2,w11
  opt_rrr ccmp x0,x25,2,LO
  opt_emit b.HS .+20
  opt_rrr fmov d30,x0
  mov w2,w10
  opt_rrr fmov d31,x0
  opt_emit fcmp d30,d31
  mov x12,J
  opt_emit b .
  mov w3,w11
  opt_rrr cmp x0,x0
  mov x13,J
  opt_emit b.EQ .
  str xzr,[sp,-16]!
  ldr w0,[STA,NODE_IMM]
  tst w0,EQUAL_LOOSE
  b.EQ 31f
  // Objects differ. Without two objects, null and undefined need a test
  // of the other value. The rest must be two flat strings.
  opt_emit mov x17,ArrTag
  opt_ins cmp x0,x17
  orr w0,w0,w10,lsl 5
  str w0,[J],4
  opt_ins ccmp x0,x17,0,HS
  orr w0,w0,w11,lsl 5
  str w0,[J],4
  mov x14,J
  opt_emit b.HS .
  mov w2,w10
  mov w3,0
  opt_rrr sub x16,x0,x25
  opt_emit cmp x16,1
  mov w3,w11
  opt_rrr csel x15,x0,x0,HI
  mov w2,w11
  mov w3,0
  opt_rrr sub x16,x0,x25
  opt_emit ccmp x16,1,4,HI
  mov x15,J
  opt_emit b.HI .
  opt_emit mov x17,ObjTag
  opt_emit eor x16,x15,x17
  mov w2,15
  bl Ljit_nullish
  str J,[sp]
  opt_emit b .
  mov x0,x15
  bl Ljit_patch
  // Two booleans differ.
  mov w1,0
  mov w2,w10
  mov w3,0
  opt_rrr sub x16,x0,x25
  mov w2,w11
  opt_rrr sub x17,x0,x25
  opt_emit cmp x16,4
  opt_emit ccmp x17,4,2,LO
  str J,[sp,8]
  opt_emit b.LO .
  mov w2,w10
  mov w3,w11
  b 32f
31:
  opt_rrr eor x16,x0,x0
  opt_emit tst x16,0xffff000000000000
  mov x14,J
  opt_emit b.NE .
  mov w3,0
  opt_rrr sub x16,x0,x25
  // Distinct simple tags and object references already differ.
  opt_emit cmp x16,4
  opt_emit mov x17,ArrTag
  opt_rrr ccmp x0,x17,2,HS
  mov x15,J
  opt_emit b.HI .
32:
  mov w1,0
  mov w2,w10
  mov w3,0
  opt_emit mov x17,StrTag
  opt_rrr eor x16,x0,x17
  mov w2,w11
  opt_rrr eor x17,x0,x17
  opt_emit orr x14,x16,x17
  opt_emit tst x14,0xffff800000000000
  opt_guard NE
  // Compare words within a page. A difference counts only if no byte
  // below it ends both strings.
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
  ldr x0,[sp]
  cbz x0,33f
  bl Ljit_patch
  ldr x0,[sp,8]
  bl Ljit_patch
  b 34f
33:
  mov x0,x15
  bl Ljit_patch
34:
  add sp,sp,16
  mov x0,x12
  bl Ljit_patch
  mov x0,x13
  bl Ljit_patch
  mov x0,x14
  bl Ljit_patch
  ldr w1,[STA,NODE_IMM]
  and w1,w1,1
  b Lopt_compare_boolean
Lopt_emit_nullish:
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_box
  mov w2,w0
  opt_emit mov x17,ObjTag
  mov w1,16
  mov w3,17
  opt_rrr eor x0,x0,x0
  bl Ljit_nullish
  ldr w1,[STA,NODE_IMM]
  and w1,w1,1
  b Lopt_compare_boolean
15:
  cmp w28,SSAOP_NIL
  b.NE 11f
  ldr w10,[STA,NODE_IMM]
  tbz w10,1,16f
14:
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_src
  cbz w1,17f
20:
  // No unboxed number equals a primitive tag.
  cmp w1,REP_RAW
  b.EQ Lopt_fail
  opt_emit cmp x25,0
  b 18f
17:
  mov w2,w0
  mov w3,25
  lsr w0,w10,2
  cbz w0,19f
  mov w3,16
  mov w1,w0
  opt_ins add x16,x25,0
  orr w0,w0,w1,lsl 10
  str w0,[J],4
19:
  mov w1,0
  opt_rrr cmp x0,x0
18:
  and w0,w10,1
  cmp w28,SSAOP_EQUAL
  b.NE Lopt_compare_branch
  mov w1,w0
  b Lopt_compare_boolean
21:
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_src
  cmp w1,REP_RAW
  b.EQ Lopt_fail
  cbz w1,22f
  opt_emit cmp x25,0
  b 23f
22:
  mov w2,w0
  mov w1,0
  mov w3,0
  opt_rrr sub x16,x0,x25
  opt_emit cmp x16,1
23:
  // HI or LS.
  and w0,w10,1
  add w0,w0,8
  b Lopt_compare_branch
16:
  tbnz w10,4,21b
  // Only a realm host can create an object that compares equal to null.
  ldr x0,[S,REALM_ROOT]
  ldr x0,[x0,HAS_DDA]
  cbnz x0,161f
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_src
  cbnz w1,20b
  mov w2,w0
  bl Ljit_null_tags
  ldr w0,[STA,NODE_IMM]
  b Lopt_compare_branch
161:
  // The HTMLDDA test reads the shape. A following object check can
  // use that shape and address. Non-objects carry the sentinel zero.
  ldr w0,[STA,NODE_NEXT]
  opt_node x0,x0
  ldrb w1,[x0,NODE_OP]
  cmp w1,SSAOP_DYNOBJ
  b.NE 12f
  ldrb w1,[x0,NODE_FLAGS]
  tbnz w1,6,12f
  ldr w1,[STA,NODE_A]
  ldr w2,[x0,NODE_A]
  cmp w1,w2
  b.NE 12f
  ldr x1,[x0,NODE_IMM]
  cbz x1,12f
  str x0,[CTX,OPT_PREPARED]
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_src
  cbnz w1,Lopt_fail
  mov w1,16
  mov w2,w0
  bl Lopt_decode_object
  opt_emit cbnz x17,.+16
  opt_emit ldr x17,[x16,8]
  opt_emit cmp x17,HostDDA
  opt_emit b .+36
  bl Ljit_nullish
  opt_emit mov x17,0
  ldr w0,[STA,NODE_IMM]
  b Lopt_compare_branch
12:
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_src
  cbnz w1,20b
  mov w2,w0
  mov w3,27
  ldr x1,[CTX,OPT_SAVED]
  cmp x1,15
  b.LO 13f
  mov w3,17
  opt_emit mov x17,ObjTag
13:
  mov w1,16
  opt_rrr eor x0,x0,x0
  bl Ljit_nullish
  ldr w0,[STA,NODE_IMM]
  b Lopt_compare_branch
11:
  cmp w28,OP_BitAndAny
  b.NE 14f
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_src
  mov w10,w0
  ldr w0,[STA,NODE_B]
  mov w1,13
  bl Lopt_src
  mov w3,w0
  mov w2,w10
  mov w1,16
  opt_rrr and w0,w0,w0
  opt_emit tst w16,1
  ldr w0,[STA,NODE_IMM]
  cmp w0,OP_JmpIfTrue
  cset w0,EQ
  b Lopt_compare_branch
14:
  ldp w0,w1,[STA,NODE_A]
  opt_node x2,x0
  opt_node x3,x1
  ldrb w2,[x2,NODE_REP]
  ldrb w3,[x3,NODE_REP]
  orr w2,w2,w3
  mov w1,12
  cmp w28,SSAOP_FSELECT
  b.EQ 1f
  ldrb w11,[STA,NODE_FLAGS]
  tbnz w11,7,15f
  cmp w2,REP_INT
  b.NE 1f
15:
  bl Lopt_int
  mov w10,w0
  ldr w0,[STA,NODE_B]
  opt_node x1,x0
  ldrb w2,[x1,NODE_REG]
  cmp w2,NODE_REG_INT
  b.NE 16f
  ldr d0,[x1,NODE_IMM]
  fcvtzs w2,d0
  cmp w2,4096
  b.HS 16f
  opt_ins cmp w0,0
  orr w0,w0,w2,lsl 10
  orr w0,w0,w10,lsl 5
  str w0,[J],4
  b 17f
16:
  mov w1,13
  bl Lopt_int
  mov w3,w0
  mov w2,w10
  mov w1,0
  opt_rrr cmp w0,w0
17:
  far_addr x1,Ljit_int_cc
  tbz w11,7,Lopt_compare_condition
  far_addr x1,Ljit_uint_cc
  b Lopt_compare_condition
1:
  bl Lopt_double
  mov w10,w0
  ldr w0,[STA,NODE_B]
  opt_node x1,x0
  ldrb w2,[x1,NODE_OP]
  cmp w2,SSAOP_CONST
  b.NE 50f
  ldr x1,[x1,NODE_IMM]
  cbnz x1,50f
  cmp w28,SSAOP_FSELECT
  b.NE 51f
  ldr w1,[STA,NODE_C]
  cbnz w1,50f
51:
  mov w1,0
  mov w2,w10
  mov w3,0
  opt_rrr fcmp d0,0.0
  b 52f
50:
  mov w1,13
  bl Lopt_double
  mov w3,w0
  mov w2,w10
  mov w1,0
  opt_rrr fcmp d0,d0
52:
  ldr x0,[CTX,OPT_PREPARED]
  cmp x0,STA
  b.NE 521f
  opt_guard VS
521:
  cmp w28,SSAOP_FSELECT
  b.NE 18f
  mov w11,w3
  ldr w0,[STA,NODE_C]
  cbnz w0,181f
  mov w11,31
  cmp w10,w24
  csel w11,w11,w24,EQ
  mov w1,w11
  mov w2,w10
  mov w3,0
  opt_rrr fneg d0,d0
  b 19f
181:
  ldr w1,[STA,NODE_A]
  cmp w0,w1
  b.EQ 19f
  mov w1,14
  bl Lopt_double
  mov w10,w0
19:
  ldr w1,[STA,NODE_IMM]
  opt_ins fcsel d0,d0,d0,EQ
  orr w0,w0,w1,lsl 12
  mov w1,w24
  mov w2,w11
  mov w3,w10
  bl Ljit_put
  b Lopt_done
18:
  far_addr x1,Ljit_fp_cc
Lopt_compare_condition:
  cmp w28,SSAOP_SELECT
  b.NE 22f
  ldrb w0,[STA,NODE_IMM]
  ldrb w10,[x1,x0]
  ldrb w0,[STA,NODE_IMM+1]
  eor w10,w10,w0
  ldr w0,[STA,NODE_C]
  mov w1,14
  bl Lopt_src
  mov w3,w0
  ldr w0,[STA,NODE_C]
  opt_node x0,x0
  ldr x0,[x0,NODE_IMM]
  tbz x0,OUTLINE_KIND_BIT,24f
  opt_ins ldr x16,[x0,32]
  orr w0,w0,w3,lsl 5
  str w0,[J],4
  mov w3,16
24:
  ldrh w2,[STA,NODE_IMM+2]
  lsl w11,w2,12
  orr w11,w11,w3,lsl 5
  ldrb w1,[STA,NODE_REP]
  cbnz w1,25f
  // Opposite getters can load both fields straight into their final
  // registers. Only their order depends on the comparison.
  ldr w1,[STA,NODE_NEXT]
  cbz w1,25f
  opt_node x1,x1
  ldrh w2,[x1,NODE_OP]
  cmp w2,SSAOP_SELECT
  b.NE 25f
  ldr w2,[STA]
  ldr w3,[x1]
  eor w4,w2,w3
  tst w4,NODE_UNSIGNED<<16
  b.NE 25f
  lsr w2,w2,24
  lsr w3,w3,24
  cmp w2,NODE_REG_TAG
  b.HS 25f
  cmp w3,NODE_REG_TAG
  b.HS 25f
  cmp w2,w3
  b.EQ 25f
  // The only difference in the three operands and field descriptor
  // must be the condition inversion bit.
  ldur x4,[STA,NODE_A]
  ldur x5,[STA,NODE_C]
  ldur x6,[x1,NODE_A]
  ldur x7,[x1,NODE_C]
  eor x5,x5,x7
  mov x7,(0x100<<32)
  cmp x4,x6
  ccmp x5,x7,0,EQ
  b.NE 25f
  opt_ins b.EQ .+12
  orr w0,w0,w10
  str w0,[J],4
  opt_ins ldp x0,x1,[x0]
  orr w11,w11,w0
  orr w0,w11,w2
  bfi w0,w3,10,5
  str w0,[J],4
  opt_emit b .+8
  orr w0,w11,w3
  bfi w0,w2,10,5
  str w0,[J],4
  mov STA,x1
  b Lopt_advance
25:
  opt_ins ldp x16,x17,[x0]
  orr w0,w11,w0
  str w0,[J],4
  opt_ins csel x0,x17,x16,EQ
  orr w0,w0,w10,lsl 12
  ldrb w1,[STA,NODE_REP]
  cbz w1,23f
  orr w0,w0,16
  str w0,[J],4
  b Lopt_tagged
23:
  orr w0,w0,w24
  str w0,[J],4
  b Lopt_done
22:
  cmp w28,SSAOP_INT_BOOL
  b.NE 23f
  ldr w0,[STA,NODE_IMM]
  ldrb w1,[x1,x0]
  eor w1,w1,1
  opt_ins csinc w0,wzr,wzr,EQ
  orr w0,w0,w1,lsl 12
  orr w0,w0,w24
  str w0,[J],4
  b Lopt_done
23:
  cmp w28,SSAOP_BOOL
  b.NE 21f
  ldr w0,[STA,NODE_IMM]
  ldrb w1,[x1,x0]
  // A short-circuit return used only to select two arms needs neither
  // a boxed boolean nor a merge. Branch directly on the comparison.
  ldr w12,[STA,NODE_BASE]
  cbz w12,Lopt_compare_boolean
  and w12,w12,1
  ldr x8,[CTX,OPT_NMISS]
  cbz x8,Lopt_fail
  sub x8,x8,1
  str x8,[CTX,OPT_NMISS]
  add x9,CTX,OPT_MISSES
  ldr x8,[x9,x8,lsl 3]
  ldr w9,[STA,NODE_NEXT]
  opt_node x10,x9
  ldrb w0,[x10,NODE_OP]
  cmp w0,SSAOP_COND
  b.NE Lopt_fail
  ldr w0,[x10,NODE_IMM]
  sub w0,w0,OP_JmpIfTrue
  eor w1,w1,w0
  str J,[CTX,OPT_PATCH]
  mov w2,0x54000000
  orr w1,w1,w2
  str w1,[J],4
  mov STA,x10
  cmp w12,w0
  b.NE 19f
  mov x0,x8
  bl Ljit_patch
  b Lopt_advance
19:
  str x8,[CTX,OPT_PATCH2]
  b Lopt_advance
Lopt_compare_boolean:
  mov w4,w1
  b Lopt_boolean
21:
  sub w0,w28,OP_TestLt
  ldrb w0,[x1,x0]
  ldr w2,[STA,NODE_IMM]
  cmp w2,OP_JmpIfTrue
  b.EQ Lopt_compare_branch
  eor w0,w0,1
Lopt_compare_branch:
  ldr w1,[STA,NODE_SNAP]
  cbnz w1,5f
  // Select zero or a short, pure integer expression without a branch.
  ldr w1,[STA,NODE_NEXT]
  opt_node x1,x1
  ldrb w2,[x1,NODE_OP]
  cmp w2,SSAOP_EDGE
  b.NE Lopt_pending_branch
  ldp w2,w3,[x1,NODE_A]
  cbz w2,Lopt_pending_branch
  opt_node x3,x3
  ldrb w4,[x3,NODE_OP]
  cmp w4,SSAOP_CONST
  b.NE Lopt_pending_branch
  ldr x3,[x3,NODE_IMM]
  cbnz x3,Lopt_pending_branch
  opt_node x3,x2
  ldrh w4,[x3,NODE_OP]
  cmp w4,SSAOP_SELECT+(REP_INT<<8)
  b.NE Lopt_pending_branch
  ldrb w3,[x3,NODE_REG]
  cmp w3,31
  b.HS Lopt_pending_branch
31:
  ldr x4,[x1,NODE_IMM]
  cbnz x4,311f
  ldr w1,[x1,NODE_NEXT]
  opt_node x1,x1
  ldrb w4,[x1,NODE_OP]
  ldr w5,[x1,NODE_A]
  cmp w4,SSAOP_EDGE
  ccmp w5,0,0,EQ
  b.NE Lopt_pending_branch
  b 31b
311:
  cmp x4,1
  b.NE Lopt_pending_branch
  ldr w1,[x1,NODE_NEXT]
  opt_node x1,x1
  ldrb w4,[x1,NODE_OP]
  ldr w5,[x1,NODE_IMM]
  cmp w4,SSAOP_ELSE
  ccmp w5,w2,0,EQ
  b.NE Lopt_pending_branch
  mov x4,x1
  mov w7,4
32:
  ldr w8,[x4,NODE_NEXT]
  cbz w8,Lopt_pending_branch
  opt_node x4,x8
  ldrb w5,[x4,NODE_OP]
  cbz w5,32b
  cmp w5,SSAOP_EDGE
  b.EQ 33f
  subs w7,w7,1
  b.EQ Lopt_pending_branch
  ldrb w6,[x4,NODE_REP]
  cmp w6,REP_INT
  b.NE Lopt_pending_branch
  ldr w6,[x4,NODE_SNAP]
  cbnz w6,Lopt_pending_branch
  sub w6,w5,OP_Add
  cmp w6,1
  b.LS 32b
  sub w6,w5,OP_BitOr
  cmp w6,OP_Sar-OP_BitOr
  b.LS 32b
  b Lopt_pending_branch
33:
  ldr w5,[x4,NODE_A]
  cmp w5,w2
  b.NE Lopt_pending_branch
  ldr w5,[x4,NODE_NEXT]
  opt_node x5,x5
  ldrb w6,[x5,NODE_OP]
  ldr w7,[x5,NODE_IMM]
  cmp w6,SSAOP_JOIN
  ccmp w7,w2,0,EQ
  b.NE Lopt_pending_branch
  ssa_interval x6,x27,x2
  ssa_interval x7,x27,x8
  ldr w6,[x6,INTERVAL_END]
  ldr w7,[x7,INTERVAL_POS]
  cmp w6,w7
  b.LS Lopt_pending_branch
  // The result is live across both arms. Use its register first as
  // the mask and then as the destination of the final AND.
  eor w2,w0,1
  opt_ins csinv w0,wzr,wzr,EQ
  orr w0,w0,w2,lsl 12
  orr w0,w0,w3
  str w0,[J],4
  mov w2,OP_BitAnd+(REP_INT<<8)
  strh w2,[x4,NODE_OP]
  strb w3,[x4,NODE_REG]
  ldr w2,[x5,NODE_NEXT]
  str w2,[x4,NODE_NEXT]
  mov STA,x1
  b Lopt_advance
Lopt_pending_branch:
  mov w1,0x54000000
  orr w0,w0,w1
  ldr x1,[CTX,OPT_NMISS]
  add x2,CTX,OPT_MISSES
  str J,[x2,x1,lsl 3]
  add x1,x1,1
  str x1,[CTX,OPT_NMISS]
  str w0,[J],4
  b Lopt_advance
5:
  mov w1,0x54000000
  orr w0,w0,w1
  ldr x2,[CTX,OPT_TEST]
  cmp x2,STA
  b.NE 4f
  eor w10,w0,1
  // Copy only an increment and a register comparison. A guard, spill
  // or extra phi move between the join and test keeps the old branch.
  ldr x8,[CTX,OPT_TAIL]
  cbz x8,51f
  ldr w9,[x8]
  and w9,w9,0x3ffffff
  add x9,x8,x9,lsl 2
  add x9,x9,8
  cmp x9,J
  b.NE 51f
  ldp w11,w12,[J,-8]
  and w2,w11,-1024
  opt_ins adds w0,w0,1
  cmp w0,w2
  b.NE 51f
  bic w2,w12,31<<16
  bic w2,w2,31<<5
  opt_ins cmp w0,w0
  cmp w0,w2
  b.NE 51f
  stp w11,w12,[x8]
  str w10,[x8,8]
  ldr x0,[CTX,JIT_OUT]
  sub x0,x8,x0
  add x0,x0,8
  ldr x1,[CTX,OPT_BODY]
  add x1,x1,4
  bl Ljit_fix
  add x0,x0,4
  ldr x1,[CTX,JIT_STUB]
  bl Ljit_fix
  opt_ins b .
  str w0,[x8,12]
51:
  bl Ljit_here
  ldr x1,[CTX,OPT_BODY]
  add x1,x1,4
  bl Ljit_fix
  str w10,[J],4
  opt_ins b .
  bl Ljit_bcold
  b Lopt_finish
4:
  bl Ljit_bcold
  b Lopt_advance

Lopt_length:
  mov w2,w24
  mov w1,0
  mov w3,0
  opt_rrr tst x0,0xffffffff80000000
  opt_guard NE
  b Lopt_done

// Add the length to a negative index of array.at(index).
// In:  STA = node, w1 = register of the length, w10 = register of the index
// Out: w10 = register of the index from the start
// Clobbers: x0, x1. Runtime clobbers: x14
Lopt_relative_index:
  ldr x0,[STA,NODE_IMM]
  tbz x0,AT_RELATIVE,1f
  str x30,[sp,-16]!
  opt_ins sbfx x14,x0,31,1
  orr w0,w0,w10,lsl 5
  str w0,[J],4
  opt_ins and x14,x0,x14
  orr w0,w0,w1,lsl 5
  str w0,[J],4
  opt_ins add x14,x14,w0,sxtw
  orr w0,w0,w10,lsl 16
  str w0,[J],4
  mov w10,14
  ldr x30,[sp],16
1:
  ret

// A changing receiver needs a fresh length and backing pointer.
// Neither survives a call or a resize.
Lopt_at:
  ldr x0,[CTX,OPT_PREPARED]
  cmp STA,x0
  b.NE 12f
  cmp w28,SSAOP_AT
  b.NE 14f
  opt_emit mov x16,x12
  b Lopt_at_value
14:
  opt_emit mov x15,x30
  bl Ljit_raw_text_size
  b 11f
12:
  mov x9,STA
  bl Lword_is_store
  b.NE 17f
  ldrb w0,[STA,NODE_FLAGS]
  tbnz w0,6,Lword_store_checked
17:
  ldr w0,[STA,NODE_SNAP]
  ldrb w1,[STA,NODE_FLAGS]
  tbnz w1,0,0f
  mov w1,0
  cmp w28,SSAOP_AT
  b.NE 15f
  ldr x2,[STA,NODE_IMM]
  opt_word_kind w2,w3
  b.LS 16f
  tbz x2,AT_RELATIVE,15f
16:
  mov w1,EXIT_COUNTED+1
15:
  bl Lopt_exit
  cmp w28,SSAOP_AT
  b.NE 0f
  // Pair adjacent dense reads with the same receiver and exit. The
  // first result must leave the element flags in x15 for the second.
  cmp w24,15
  b.EQ 13f
  ldr w0,[STA,NODE_NEXT]
  cbz w0,13f
  opt_node x9,x0
  ldrb w0,[x9,NODE_OP]
  cmp w0,SSAOP_AT
  b.NE 13f
  ldur x0,[STA,NODE_C]
  ldur x1,[x9,NODE_C]
  orr x0,x0,x1
  cbnz x0,13f
  ldr w0,[STA,NODE_SNAP]
  ldr w1,[x9,NODE_SNAP]
  cmp w0,w1
  ldr w0,[STA,NODE_A]
  ldr w1,[x9,NODE_A]
  ccmp w0,w1,0,EQ
  b.NE 13f
  ldr w0,[STA,NODE_B]
  ldr w1,[x9,NODE_B]
  opt_node x0,x0
  opt_node x1,x1
  ldrb w2,[x0,NODE_REG]
  ldrb w3,[x1,NODE_REG]
  cmp w2,NODE_REG_INT
  ccmp w3,w2,0,EQ
  b.NE 13f
  ldr d0,[x0,NODE_IMM]
  ldr d1,[x1,NODE_IMM]
  fcvtzs w10,d0
  fcvtzs w1,d1
  cmp w10,63
  b.HI 13f
  sub w1,w1,w10
  cmp w1,1
  b.NE 13f
  str x9,[CTX,OPT_PREPARED]
  orr w10,w10,0x80000000
  b 0f
13:
  ldr w0,[STA,NODE_B]
  mov w1,13
  bl Lopt_src
  mov w10,w0
  cmp w1,REP_INT
  b.EQ 0f
  cmp w1,REP_FP
  b.NE Lopt_fail
  mov w1,13
  mov w2,w10
  jit_exact_int w1,0
  opt_guard NE
  mov w10,13
0:
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_src
  cbnz w1,Lopt_fail
  mov w2,w0
  cmp w28,SSAOP_AT
  b.EQ 3f
  cmp w28,OP_GetTypedField
  b.EQ 32f
  ldr w1,[STA,NODE_IMM]
  cbz w1,3f
  mov w3,w2
  mov w2,0
  mov w1,16
  opt_rrr mov x0,x0
  // The shared baseline path uses x30, which can hold a live SSA value.
  opt_emit mov x15,x30
  bl Ljit_text_size
11:
  opt_emit mov x30,x15
  mov w3,17
  mov w2,0
  mov w1,w24
  opt_rrr mov x0,x0
  b Lopt_done
3:
  ldr x0,[STA,NODE_IMM]
  cbz w0,31f
  ubfx x1,x0,AT_ORDER,AT_ORDER_BITS
  cbnz x1,Lopt_data_view
  cmp w0,OPT_MIXED
  b.HS 31f
  ubfx x4,x0,32,AT_CHECKED_BITS
  cbz w4,32f
  mov w12,w0
  mov w1,0
  mov w3,0
  opt_rrr and x16,x0,0xffffffffffff
  ldr w0,[STA,NODE_B]
  cmp w0,w4
  b.EQ Lopt_checked_view
  opt_emit ldr x15,[x16,TYPED_COUNT]
  b Lopt_view_bounds
32:
  ldr x0,[CTX,OPT_CELLS]
  cbz x0,321f
  ldrb w0,[x0,BCP]
  cbz w0,321f
  mov w1,16
  mov w3,0
  opt_rrr and x0,x0,0xffffffffffff
  cmp w28,SSAOP_AT
  b.NE Lopt_view_count
  ldr w12,[STA,NODE_IMM]
  opt_emit ldr x15,[x16,TYPED_COUNT]
  b Lopt_view_bounds
321:
  mov w1,16
  bl Lopt_decode_object
  opt_ins cbnz x17,.
  bl Ljit_bcold
  b Lopt_dynamic_kind
31:
  mov w1,16
  ldr w0,[STA,NODE_IMM]
  ldr x3,[CTX,OPT_CELLS]
  cbnz w0,311f
  cbz x3,311f
  ldrb w3,[x3,BCP]
  cbz w3,311f
  mov w3,0
  opt_rrr and x0,x0,0xffffffffffff
  b 41f
311:
  mov w3,26
  ldr x0,[CTX,OPT_SAVED]
  cmp x0,14
  b.LO 1f
  opt_emit mov x17,ArrTag
  mov w3,17
1:
  opt_rrr eor x0,x0,x0
  opt_emit sub x17,x16,x22
  opt_emit mov x15,SCRIPT_BYTES
  opt_emit cmp x17,x15
  ldr w0,[STA,NODE_IMM]
  cbz w0,4f
  stp xzr,J,[sp,-16]!
  opt_emit b.HS .
  b 2f
4:
  opt_guard HS
41:
  cmp w28,SSAOP_AT
  b.EQ 2f
  output_begin
    array_length x17,x16,x15
  output_end
  mov w1,w24
  mov w2,0
  mov w3,17
  opt_rrr mov x0,x0
  b Lopt_length
2:
  opt_emit ldp x17,x15,[x16]
  tbz w10,31,201f
  opt_ins cmp x17,1
  add w0,w0,w10,lsl 10
  str w0,[J],4
  opt_guard LS
  opt_emit ldr x16,[x16,16]
  opt_ins ldp x16,x12,[x16]
  orr w0,w0,w10,lsl 15
  str w0,[J],4
  b Lopt_at_value
201:
  mov w1,17
  bl Lopt_relative_index
  mov w1,0
  mov w2,0
  mov w3,w10
  opt_rrr cmp x17,w0,sxtw
  opt_guard LS
  ldr w0,[STA,NODE_C]
  cbz w0,21f
  // Only numeric values can be written into specialized storage.
  opt_node x1,x0
  ldrb w1,[x1,NODE_REP]
  cbnz w1,22f
  opt_emit tst x15,FROZEN_FLAG+ELEMENT_KIND+SHARED_ELEMENTS
  b 23f
22:
  opt_emit orr x17,x15,x15,lsr 3
  opt_emit tst x17,FROZEN_FLAG
  opt_guard NE
  opt_emit ldr x12,[x16,16]
  mov w1,16
  mov w2,12
  mov w3,w10
  opt_rrr add x0,x0,w0,uxtw 3
  ldr w0,[STA,NODE_C]
  // Packed integers have no holes. Keep the upper tag.
  opt_node x1,x0
  ldrb w1,[x1,NODE_REP]
  cmp w1,REP_INT
  b.NE 221f
  mov w1,14
  bl Lopt_src
  mov w11,w0
  opt_emit tbz w15,30,.+12
  opt_ins str w0,[x16]
  orr w0,w0,w11
  str w0,[J],4
  str J,[sp,-16]!
  opt_emit b .
  b 222f
221:
  mov w1,14
  bl Lopt_double
  mov w14,w0
  jit_no_jcvt w0,224f
  opt_emit tbz w15,30,.+20
  opt_ins fjcvtzs w17,d0
  orr w0,w0,w14,lsl 5
  str w0,[J],4
#ifndef __ARM_FEATURE_JCVT
  b 225f
224:
  // Compare all bits, because an int32 cannot hold -0. x16 has the address.
  opt_emit tbz w15,30,.+36
  opt_ins fcvtzs w17,d0
  orr w0,w0,w14,lsl 5
  str w0,[J],4
  opt_emit scvtf d31,w17
  opt_ins cmeq d31,d31,d0
  orr w0,w0,w14,lsl 16
  str w0,[J],4
  opt_emit fmov x12,d31
  opt_emit cmn x12,1
225:
#endif
  opt_guard NE
  opt_emit str w17,[x16]
  str J,[sp,-16]!
  opt_emit b .
  mov w11,-1
222:
  opt_emit ldr x17,[x16]
  opt_emit add x12,x25,ArrayHole
  opt_emit cmp x17,x12
  bl Lopt_fill_hole
  tbnz w11,31,223f
  mov w2,w11
  mov w1,31
  mov w3,0
  opt_rrr scvtf d0,w0
  mov w14,31
223:
  opt_ins str d0,[x16]
  orr w0,w0,w14
  str w0,[J],4
  ldr x0,[sp],16
  bl Ljit_patch
  b Lopt_advance
23:
  opt_guard NE
  opt_emit ldr x12,[x16,16]
  mov w11,12
  mov w12,0
  ldr w0,[STA,NODE_C]
  b Lopt_set_checked
21:
  opt_emit ldr x16,[x16,16]
  mov w1,16
  mov w2,16
  mov w3,w10
  opt_rrr ldr x0,[x0,w0,uxtw 3]
Lopt_at_value:
  // w11 = REP_INT if the loaded word becomes an int32 without a tag.
  ldrb w11,[STA,NODE_REP]
#ifndef __ARM_FEATURE_JCVT
  ldr w0,[S,CPU_JCVT]
  cmp w0,0
  csel w11,w11,wzr,NE
#endif
  cmp w11,REP_INT
  b.NE 5f
  // Packed elements already carry an int32. For other arrays, the
  // exact conversion rejects holes, non-numbers and negative zero.
  opt_emit tbnz w15,30,.+16
  opt_emit fmov d31,x16
  opt_emit fjcvtzs w16,d31
  opt_guard NE
  b 6f
5:
  // For a numeric read, convert a packed word straight into its FP
  // register. The ordinary number check rejects holes and other tags.
  ldr w0,[STA,NODE_IMM]
  cbnz w0,51f
  ldrb w0,[STA,NODE_REP]
  cmp w0,REP_FP
  b.NE 51f
  opt_emit tbnz w15,30,.+20
  opt_emit cmp x16,x25
  opt_guard HS
  mov w1,w24
  mov w2,16
  mov w3,0
  opt_rrr fmov d0,x0
  opt_emit b .+8
  opt_rrr scvtf d0,w0
  b Lopt_done
51:
  opt_emit tbz w15,30,.+12
  opt_emit scvtf d31,w16
  opt_emit fmov x16,d31
  opt_emit add x17,x25,ArrayHole
  opt_emit cmp x16,x17
  opt_guard EQ
6:
  // A mixed site may see either a dense array or its
  // profiled integer view. Check both before leaving optimized code.
  ldr w0,[STA,NODE_IMM]
  cbz w0,8f
  str J,[sp]
  opt_emit b .
  ldr x0,[sp,8]
  bl Ljit_patch
  opt_emit eor x16,x16,(ArrTag ^ ObjTag)
  opt_emit sub x17,x16,x22
  opt_emit cmp x17,x15
Lopt_dynamic_view:
  opt_guard HS
Lopt_dynamic_kind:
  opt_emit ldr x17,[x16,8]
  cmp w28,OP_GetTypedField
  b.NE 60f
  ldr x0,[STA,NODE_IMM]
  cmp x0,OPT_VIEW
  b.LO 60f
  bl Lopt_typed_field
Lopt_load_count:
  mov w1,w24
  mov w2,16
  mov w3,TYPED_COUNT
  opt_mem ldr x0,[x0]
  b Lopt_length
// A step of an iterator throws for a view without bytes.
Lopt_view_count:
  opt_emit ldrb w17,[x16,TYPED_BAD]
  opt_emit cmp w17,0
  opt_guard NE
  b Lopt_load_count
60:
  opt_emit cmp x17,TypedMarker
  opt_guard NE
  opt_emit ldp x17,x15,[x16,TYPED_KIND]
  ldr w12,[STA,NODE_IMM]
  and w12,w12,OPT_MIXED-1
  opt_word_kind w12,w1
  add w1,w1,BigIntView
  add w0,w12,TypedMarker-1
  csel w1,w1,w0,LS
  opt_ins cmp x17,0
  add w0,w0,w1,lsl 10
  str w0,[J],4
  opt_guard NE
  cmp w28,OP_GetTypedField
  b.EQ Lopt_view_count
Lopt_view_bounds:
  mov w1,15
  bl Lopt_relative_index
  mov w1,0
  mov w2,0
  mov w3,w10
  opt_rrr cmp x15,w0,sxtw
  opt_guard LS
  ldr w0,[STA,NODE_IMM]
  cmp w0,OPT_MIXED
  b.HS 61f
Lopt_checked_view:
  // Arithmetic cannot detach or resize a view. Pass the checked index
  // to the next access if the receiver and element kind match.
  mov x0,STA
  ldr x1,[STA,NODE_IMM]
  tbnz x1,AT_RELATIVE,64f
62:
  ldr w0,[x0,NODE_NEXT]
  cbz w0,64f
  opt_node x0,x0
  ldrb w1,[x0,NODE_OP]
  cbz w1,62b
  cmp w1,SSAOP_AT
  b.EQ 63f
  // Neither can an operator on BigInts.
  big_operator x0,w1,w2
  b.EQ 62b
  sub w1,w1,OP_Add
  cmp w1,OP_Shr-OP_Add
  b.LS 62b
  b 64f
63:
  ldr w1,[x0,NODE_A]
  ldp w2,w4,[STA,NODE_A]
  ldr x3,[x0,NODE_IMM]
  cmp w1,w2
  ccmp x3,x12,0,EQ
  b.NE 64f
  str w4,[x0,NODE_BASE]
64:
  opt_emit ldr x12,[x16,TYPED_DATA]
  mov w11,12
  ldr w0,[STA,NODE_C]
  cbnz w0,65f
  opt_word_kind w12,w1
  b.HI Lopt_typed_element
  ldrb w1,[STA,NODE_FLAGS]
  tbz w1,7,Lword_load_element
65:
  opt_emit ldr x17,[x16,TYPED_FLAGS]
  opt_emit tst x17,TB_IMMUTABLE
  opt_guard NE
  ldr w0,[STA,NODE_C]
  cbz w0,Lword_load_element
  b Lopt_set_element
61:
  opt_emit ldr x16,[x16,TYPED_DATA]
  adr x0,Lopt_typed_loads-4
  ldr w0,[x0,x12,lsl 2]
  mov w1,16
  mov w2,16
  mov w3,w10
  bl Ljit_put
  cmp w11,REP_INT
  b.EQ 7f
  opt_emit scvtf d31,w16
  opt_emit fmov x16,d31
7:
  ldr x0,[sp],16
  bl Ljit_patch
8:
  cmp w11,REP_INT
  b.NE Lopt_tagged
  mov w1,w24
  mov w2,0
  mov w3,16
  opt_rrr mov w0,w0
  mov w10,REP_INT
  b Lopt_check_factor

Lopt_element:
  ldrb w0,[STA,NODE_FLAGS]
  tbnz w0,6,5f
  ldr w0,[STA,NODE_SNAP]
  cbz w0,5f
  mov w1,0
  bl Lopt_exit
  ldr w0,[STA,NODE_B]
  mov w1,13
  bl Lopt_src
  cmp w1,REP_INT
  b.NE Lopt_fail
  mov w10,w0
  ldrh w0,[STA,NODE_BASE]
  cbnz w0,6f
  ldr w0,[STA,NODE_A]
  sub w0,w0,1
  mov w1,12
  bl Lopt_src
  mov w3,w0
  mov w2,w10
  mov w1,0
  ldrh w4,[STA,NODE_BASE+2]
  cbnz w4,7f
  opt_rrr cmp w0,w0
  b 8f
7:
  tbz w4,15,71f
  opt_rrr cmp w0,w0
  ldrsh w4,[STA,NODE_BASE+2]
  neg w4,w4
  opt_ins ccmp w0,0,0,LO
  orr w0,w0,w4,lsl 16
  orr w0,w0,w10,lsl 5
  str w0,[J],4
  opt_guard LO
  b 6f
71:
  // Zero-extend before adding so neither negative indices nor
  // unsigned wrap can pass the check.
  opt_ins mov w17,w0
  orr w0,w0,w2,lsl 16
  str w0,[J],4
  opt_ins add x17,x17,0
  orr w0,w0,w4,lsl 10
  str w0,[J],4
  mov w2,17
  opt_rrr cmp x0,x0
8:
  opt_guard HS
  b 6f
5:
  ldr w0,[STA,NODE_B]
  mov w1,13
  bl Lopt_src
  mov w10,w0
  cmp w1,REP_CURSOR
  b.NE 6f
  ldr w11,[x2,NODE_BASE]
  ssa_interval x2,x27,BCP
  ldr w2,[x2,INTERVAL_POS]
  cmp w2,w11,lsr 8
  cset w11,EQ
  cmp w28,OP_SetKeyed
  b.EQ 52f
  mov w1,w24
  mov w2,w10
  mov w3,0
  cbz w11,51f
  opt_ins ldr w1,[x0],8
  sub w0,w0,1
  bl Ljit_put
  b Lopt_done
51:
  opt_rrr ldr w0,[x0]
  b Lopt_done
52:
  ldr w0,[STA,NODE_C]
  mov w1,14
  bl Lopt_src
  mov w1,w0
  opt_ins str w0,[x0]
  cbz w11,53f
  opt_ins str w1,[x0],8
  sub w0,w0,1
53:
  orr w0,w0,w10,lsl 5
  orr w0,w0,w1
  bl Ljit_heap_store
  b Lopt_advance
6:
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_src
  mov w11,w0
  ldr w12,[STA,NODE_IMM]
  cbnz x12,1f
  cmp w28,OP_SetKeyed
  b.EQ Lopt_set_element
  mov w2,w11
  mov w3,w10
  ldr w0,[CTX,OPT_ELEMENTS]
  cbz w0,14f
  cmp w0,REP_INT
  b.NE 13f
  // All REP_INT uses read the low word. The high tag lets generic reads
  // distinguish integers without another access to the array header.
  mov w1,w24
  opt_rrr ldr x0,[x0,w0,uxtw 3]
  mov w10,REP_INT
  b Lopt_check_factor
13:
  mov w1,w24
  opt_rrr ldr d0,[x0,w0,uxtw 3]
  b Lopt_done
14:
  ldrb w0,[STA,NODE_REP]
  cmp w0,REP_INT
  b.NE 0f
  jit_no_jcvt w0,0f
  mov w1,31
  opt_rrr ldr d0,[x0,w0,uxtw 3]
  mov w10,REP_INT
  b Lopt_from_double
0:
  ldrb w0,[STA,NODE_REP]
  cmp w0,REP_FP
  b.NE 12f
  mov w1,w24
  opt_rrr ldr d0,[x0,w0,uxtw 3]
Lopt_checked_double:
  // Unordered also rejects tags and holes. Share the comparison
  // only when it leaves the load's exit in place.
  ldr w0,[STA,NODE_NEXT]
  cbz w0,101f
  opt_node x0,x0
  ldrh w1,[x0,NODE_OP]
  cmp w1,SSAOP_SELECT
  b.EQ 102f
  ldr w1,[x0,NODE_SNAP]
  cbnz w1,101f
  ldrb w1,[x0,NODE_OP]
  cmp w1,SSAOP_BOOL
  b.EQ 102f
  sub w1,w1,OP_TestLt
  cmp w1,OP_TestSne-OP_TestLt
  b.HI 101f
102:
  ldrb w1,[x0,NODE_FLAGS]
  tbnz w1,7,101f
  ldp w1,w2,[x0,NODE_A]
  cbz w1,101f
  cmp w1,w23
  ccmp w2,w23,4,NE
  b.NE 101f
  str x0,[CTX,OPT_PREPARED]
  b Lopt_done
101:
  mov w1,0
  mov w2,w24
  mov w3,w24
  opt_rrr fcmp d0,d0
  opt_guard VS
  b Lopt_done
12:
  // The next receiver guard rejects holes too. Both failures must
  // resume at the original element read to see inherited properties.
  ldrb w0,[STA,NODE_REP]
  cbnz w0,121f
  ldr w0,[STA,NODE_NEXT]
  cbz w0,121f
122:
  opt_node x5,x0
  ldrb w0,[x5,NODE_OP]
  cbnz w0,123f
  ldr w0,[x5,NODE_NEXT]
  cbnz w0,122b
  b 121f
123:
  cmp w0,SSAOP_CASE
  mov w1,SSAOP_DYNOBJ
  ccmp w0,w1,4,NE
  b.NE 121f
  ldr w0,[x5,NODE_A]
  cmp w0,w23
  b.NE 121f
  ldr w0,[STA,NODE_SNAP]
  cbz w0,121f
  ldr w1,[x5,NODE_SNAP]
  cmp w0,w1
  b.NE 121f
  mov w1,w24
  opt_rrr ldr x0,[x0,w0,uxtw 3]
  b Lopt_done
121:
  mov w1,16
  opt_rrr ldr x0,[x0,w0,uxtw 3]
  ldrb w0,[STA,NODE_REP]
  cbnz w0,Lopt_tagged
  opt_emit add x17,x25,ArrayHole
  opt_emit cmp x16,x17
  opt_guard EQ
  b Lopt_tagged
1:
  ldrb w0,[STA,NODE_FLAGS]
  tbz w0,6,11f
  ldr w0,[STA,NODE_BASE]
  tst w0,0xffff
  b.NE 11f
  asr w0,w0,16
  cbz w0,11f
  cmp w12,4
  cset w1,HS
  cmp w12,6
  cinc w1,w1,HS
  cmp w12,9
  cinc w1,w1,HS
  lsl w1,w0,w1
  opt_ins add x12,x0,0
  tbz w1,31,12f
  neg w1,w1
  eor w0,w0,0x40000000
12:
  orr w0,w0,w1,lsl 10
  orr w0,w0,w11,lsl 5
  str w0,[J],4
  mov w11,12
11:
  cmp w28,OP_SetKeyed
  b.EQ Lopt_set_element
Lopt_typed_element:
  adr x0,Lopt_typed_loads-4
  ldr w0,[x0,x12,lsl 2]
  mov w1,w24
  mov w2,w11
  mov w3,w10
  ldrb w4,[STA,NODE_REP]
  cmp w4,REP_FP
  ccmp w12,7,0,EQ
  b.NE 2f
  mov w1,16
  bl Ljit_put
  mov w1,w24
  mov w2,16
  mov w3,0
  opt_rrr ucvtf d0,w0
  b Lopt_done
2:
  bl Ljit_put
  cmp x12,8
  b.LO Lopt_done
  b.NE 4f
  mov w1,w24
  mov w2,w24
  mov w3,0
  opt_rrr fcvt d0,s0
4:
Lopt_canonical_nan:
  // A NaN payload from an ArrayBuffer may encode a tag.
  mov w2,w24
  mov w3,w24
  mov w1,0
  opt_rrr fcmp d0,d0
  opt_emit b.VC .+12
  opt_emit mov x16,NaNValue
  mov w1,w24
  mov w2,16
  mov w3,0
  opt_rrr fmov d0,x0
  b Lopt_done
Lopt_typed_loads:
  ldrsb w0,[x0,w0,uxtw]
  ldrb w0,[x0,w0,uxtw]
  ldrb w0,[x0,w0,uxtw]
  ldrsh w0,[x0,w0,uxtw 1]
  ldrh w0,[x0,w0,uxtw 1]
  ldr w0,[x0,w0,uxtw 2]
  ldr w0,[x0,w0,uxtw 2]
  ldr s0,[x0,w0,uxtw 2]
  ldr d0,[x0,w0,uxtw 3]
Lopt_typed_stores:
  strb w0,[x0,w0,uxtw]
  strb w0,[x0,w0,uxtw]
  str b0,[x0,w0,uxtw]
  strh w0,[x0,w0,uxtw 1]
  strh w0,[x0,w0,uxtw 1]
  str w0,[x0,w0,uxtw 2]
  str w0,[x0,w0,uxtw 2]
  str s0,[x0,w0,uxtw 2]
  str d0,[x0,w0,uxtw 3]
Lopt_set_element:
  ldr w0,[STA,NODE_C]
  mov w1,14
  cbnz w12,1f
  ldr w12,[CTX,OPT_ELEMENTS]
  cmp w12,REP_INT
  b.NE 10f
  bl Lopt_src
  mov w14,w0
  mov w1,16
  mov w2,w11
  mov w3,w10
  opt_rrr add x0,x0,w0,uxtw 3
  opt_ins str w0,[x16]
  orr w0,w0,w14
  bl Ljit_heap_store
  b Lopt_advance
10:
Lopt_set_checked:
  bl Lopt_store_value
  mov w2,w11
  mov w3,w10
  mov w1,16
  cbnz w12,11f
  // The guard of a hoisted array allows holes.
  cmp w28,SSAOP_AT
  b.NE 11f
  ldrb w0,[STA,NODE_FLAGS]
  tbnz w0,6,11f
  opt_rrr ldr x0,[x0,w0,uxtw 3]
  opt_emit add x17,x25,ArrayHole
  opt_emit cmp x16,x17
  bl Lopt_fill_hole
11:
  cbnz w15,12f
  opt_ins str x0,[x0,w0,uxtw 3]
  b 4f
12:
  opt_ins str d0,[x0,w0,uxtw 3]
  b 4f
1:
  opt_word_kind w12,w2
  b.LS Lword_store_element
  cmp w12,SSA_UINT8_CLAMPED
  b.NE 13f
  // Round to even. NaN and negative numbers give zero.
  bl Lopt_double
  mov w2,w0
  mov w1,31
  mov w3,0
  opt_rrr fcvtnu d0,d0
  opt_emit uqxtn s31,d31
  opt_emit uqxtn h31,s31
  opt_emit uqxtn b31,h31
  mov w14,31
  b 3f
13:
  cmp w12,8
  b.HS 2f
  bl Lopt_int
  mov w14,w0
  b 3f
2:
  bl Lopt_double
  mov w14,w0
  cmp w12,8
  b.NE 3f
  mov w2,w0
  mov w1,31
  mov w3,0
  opt_rrr fcvt s0,d0
  mov w14,31
3:
  adr x0,Lopt_typed_stores-4
  ldr w0,[x0,x12,lsl 2]
4:
Lopt_put_element:
  orr w0,w0,w11,lsl 5
  orr w0,w0,w10,lsl 16
  orr w0,w0,w14
  bl Ljit_heap_store
  b Lopt_advance

// A double can go straight to an object or array without crossing banks.
// A store can fill a hole when the array is extensible and no prototype
// has an index. Other holes leave before the store.
// In:  run-time flags, EQ = the slot is a hole
// Clobbers: x0-x4, run-time x15 and x17
Lopt_fill_hole:
  stp x30,J,[sp,-16]!
  opt_emit b.NE .
  ldr w0,[STA,NODE_A]
  mov w1,17
  bl Lopt_src
  mov w2,w0
  mov w1,17
  mov w3,0
  opt_rrr and x0,x0,0xffffffffffff
  opt_emit ldr x15,[x17,8]
  opt_emit ldr x17,[x17,24]
  opt_emit and x15,x15,-SEALED_FLAG
  opt_emit orr x15,x15,x17
  opt_emit ldr x17,[x22,INDEXED_PROTO]
  opt_emit orr x15,x15,x17
  opt_emit cmp x15,0
  opt_guard NE
  ldr x0,[sp,8]
  bl Ljit_patch
  ldr x30,[sp],16
  ret
Lopt_store_value:
  // A literal +0 already has the tagged representation in xzr.
  opt_node x1,x0
  ldrb w2,[x1,NODE_OP]
  cmp w2,SSAOP_CONST
  b.NE 9f
  ldr x1,[x1,NODE_IMM]
  cbnz x1,9f
  mov w14,31
  mov w15,0
  ret
9:
  str x30,[sp,-16]!
  mov w1,14
  bl Lopt_src
  mov w14,w0
  mov w15,w1
  cmp w1,REP_WIDE
  b.NE 2f
  mov w2,w0
  mov w1,31
  mov w3,0
  opt_rrr scvtf d0,x0
  mov w14,31
  b 1f
2:
  cmp w1,REP_INT
  b.NE 1f
  mov w2,w0
  mov w1,31
  mov w3,0
  opt_rrr scvtf d0,w0
  mov w14,31
1:
  ldr x30,[sp],16
  ret

Lopt_load_const:
  ldrb w0,[STA,NODE_REP]
  ldr x2,[STA,NODE_IMM]
Lopt_constant:
  mov w1,w24
  cmp w0,REP_WIDE
  b.NE 7f
  fmov d0,x2
  fcvtzs x2,d0
  b 8f
7:
  cmp w0,REP_INT
  b.NE 1f
  fmov d0,x2
  fcvtzs w2,d0
8:
  bl Ljit_imm
  b Lopt_done
1:
  cmp w0,REP_FP
  b.NE 2f
  bl Ljit_double_const
  b Lopt_done
2:
  bl Ljit_imm
  b Lopt_done
Lopt_load_slot:
  ldr w0,[STA,NODE_A]
  cbz w0,7f
  opt_node x0,x0
  ldr x2,[x0,NODE_IMM]
  ldrb w0,[STA,NODE_REP]
  b Lopt_constant
7:
  ldr w0,[CTX,JIT_LEAF]
  tst w0,1
  b.NE Lopt_advance
  ldrb w0,[STA,NODE_REP]
  cmp w0,REP_BIG
  b.EQ Lword_load_slot
  ldr x0,[STA,NODE_IMM]
  bl Ljit_homeoff
  mov w2,21
  b Lopt_load
// Give a load that expects a number its own exit. A tagged load has no check.
// In: STA = node. Out: JIT_STUB. Clobbers and preserves the same as Lopt_exit
Lopt_number_exit:
  ldr w0,[STA,NODE_SNAP]
  cbz w0,1f
  ldrb w1,[STA,NODE_REP]
  cbz w1,1f
  mov w1,0
  b Lopt_exit
1:
  ret
Lopt_load_memory:
  bl Lopt_number_exit
  b Lopt_address
Lopt_store_memory:
  ldr w0,[STA,NODE_B]
  bl Lopt_store_value
Lopt_address:
  cmp w28,OP_SetNamed
  b.NE 9f
  mov w1,16
  ldr x2,[STA,NODE_IMM]
  bl Ljit_imm
  mov w2,16
  mov w3,0
  b Lopt_write_value
9:
  cmp w28,OP_GetNamedOwn
  mov w0,OP_SetNamedOwn
  ccmp w28,w0,4,NE
  b.NE 1f
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_src
  mov w2,w0
  ldr w0,[STA,NODE_A]
  opt_node x0,x0
  ldrb w1,[x0,NODE_OP]
  ldr x0,[x0,NODE_IMM]
  cmp w1,SSAOP_SHAPES
  b.EQ 11f
  tbz x0,OUTLINE_KIND_BIT,11f
  mov w1,16
  mov w3,32
  opt_mem ldr x0,[x0]
  mov w2,16
11:
  ldr w3,[STA,NODE_IMM]
  b 4f
1:
  ldr w3,[STA,NODE_IMM]
  cmp w28,OP_LdaGlobal
  ccmp w28,OP_StaGlobal,4,NE
  b.NE 14f
  lsl x3,x3,3
  // A tagged read must preserve x16, see Lopt_emit_new.
  ldrb w0,[STA,NODE_REP]
  cmp w0,REP_TAG
  ccmp w28,OP_LdaGlobal,0,EQ
  mov w2,16
  csel w2,w24,w2,EQ
  bl Ljit_global_base
  b 4f
14:
  ldp w0,w2,[STA,NODE_B]
  cmp w28,OP_LdaContext
  csel w0,w0,w2,EQ
  cbz w0,11f
  mov w1,16
  bl Lopt_src
  mov w2,w0
  ldr w3,[STA,NODE_IMM]
  b 22f
11:
  ldr w0,[STA,NODE_A]
  bl Lopt_context_base
  ldr w3,[STA,NODE_IMM]
  uxth w2,w3
2:
  cbz w2,21f
  opt_emit ldr x16,[x16]
  sub w2,w2,1
  b 2b
21:
  mov w2,16
22:
  ubfx w0,w3,CONTEXT_CELL,1
  ubfx w3,w3,16,CONTEXT_CELL-16
  add w3,w3,1
  lsl x3,x3,3
  cbz w0,4f
  mov w1,16
  opt_mem ldr x0,[x0]
  mov w2,16
  mov w3,0
4:
Lopt_memory_form:
  ldrb w0,[STA,NODE_REP]
  cmp w0,REP_NONE
  b.NE Lopt_load
Lopt_write_value:
  mov w1,w14
  cbnz w15,41f
  opt_ins str x0,[x0]
  b 42f
41:
  opt_ins str d0,[x0]
42:
#ifdef YOUNG_BYTES
  // No intervening allocation could have promoted this receiver.
  cmp w28,SSAOP_INIT
  b.NE 43f
  ldr w4,[STA,NODE_A]
  ldr w5,[CTX,JIT_YOUNG]
  cmp w4,w5
  b.NE 43f
  str x3,[sp,-16]!
  bl Ljit_heap_init
  ldr x3,[sp],16
  b Lopt_write_fact
43:
#endif
  str x3,[sp,-16]!
  // A number is no reference to a young object.
  cbz w15,44f
  bl Ljit_heap_init
  b 45f
44:
  bl Ljit_heap_offset
45:
  ldr x3,[sp],16
  cmp w28,OP_SetNamedOwn
  mov w0,SSAOP_INIT
  ccmp w28,w0,4,NE
  b.NE Lopt_advance
Lopt_write_fact:
  ldr w0,[STA,NODE_A]
  opt_node x1,x0
  ldrb w2,[x1,NODE_OP]
  cmp w2,SSAOP_SHAPES
  b.EQ 2f
  bl Lopt_holder
  cbz x2,Lopt_fail
  mov w24,w14
  cbnz w15,1f
  bl Ljit_fact_kind
  b Lopt_advance
1:
  mov w13,1
  b 4f
2:
  // Objects of several layouts share this store.
  ldr x12,[x1,NODE_IMM]
  ldr x13,[x12],8
3:
  ldr x2,[x12,8]
  add x12,x12,40
4:
  stp x12,x13,[sp,-32]!
  str x3,[sp,16]
  ldr w0,[STA,NODE_A]
  opt_node x1,x0
  ldrb w0,[x1,NODE_OP]
  cmp w0,SSAOP_SHAPES
  b.NE 5f
  bl Lopt_shapes_offset
5:
  sub w4,w3,OBJ_HEADER
  tst x2,1<<OUTLINE_KIND_BIT
  csel w3,w3,w4,NE
  bl Ljit_fact_any
  ldr x3,[sp,16]
  ldp x12,x13,[sp],32
  subs w13,w13,1
  b.NE 3b
  b Lopt_advance
Lopt_load:
  ldrb w0,[STA,NODE_REP]
  cmp w0,REP_BIG
  b.EQ Lword_load
  cmp w0,REP_WIDE
  b.NE 4f
  // A loop variable that is not a sum gets unsigned words.
  ssa_interval x1,x27,BCP
  ldr w1,[x1,INTERVAL_MOVE]
  opt_node x1,x1
  ldrb w1,[x1,NODE_OP]
  cmp w1,OP_Add
  b.NE Lopt_load_word
4:
  ldrb w1,[STA,NODE_FLAGS]
  tbnz w1,6,1f
  cmp w0,REP_FP
  b.NE 3f
  // A coalesced loop-carried input still belongs to the exit map.
  ssa_interval x1,x27,BCP
  ldr w1,[x1,INTERVAL_SPILL]
  cbnz w1,1f
  cmp w28,OP_GetNamedOwn
  b.NE 30f
  cmp w24,26
  b.HS 30f
  ldr w4,[STA,NODE_BASE]
  cbz w4,30f
  opt_node x5,x4
  ssa_interval x0,x27,x4
  ldr w0,[x0,INTERVAL_SPILL]
  cbnz w0,30f
  ldrb w4,[x5,NODE_REG]
  cmp w4,26
  b.HS 30f
  cmp w4,w24
  b.EQ 30f
  // A pair loads the lower address first, even for y followed by x.
  ldr w0,[x5,NODE_IMM]
  cmp w0,w3
  b.HI 2f
  mov w3,w0
  mov w0,w4
  mov w4,w24
  mov w24,w0
2:
  opt_ins ldp d0,d1,[x0]
  bfi w0,w4,10,5
  orr w0,w0,w24
  orr w0,w0,w2,lsl 5
  orr w0,w0,w3,lsl 12
  str w0,[J],4
  // An unordered comparison rejects a tag or NaN in either field.
  mov STA,x5
  mov w1,0
  mov w2,w24
  mov w3,w4
  opt_rrr fcmp d0,d0
  opt_guard VS
  b Lopt_advance
30:
  mov w1,w24
  opt_mem ldr d0,[x0]
  b Lopt_checked_double
3:
  cmp w0,REP_INT
  ccmp w0,REP_WIDE,4,NE
  b.NE 2f
  jit_no_jcvt w1,2f
  mov w10,w0
  mov w1,31
  opt_mem ldr d0,[x0]
  b Lopt_from_double
2:
  cbnz w0,1f
  mov w1,w24
  opt_mem ldr x0,[x0]
  b Lopt_done
1:
  mov w1,16
  opt_mem ldr x0,[x0]
  ldrb w1,[STA,NODE_FLAGS]
  tbz w1,6,Lopt_tagged
  opt_emit mov x17,0x3ff0000000000000
  opt_emit cmp x16,x17
  opt_guard NE
  b Lopt_tagged
// Load a signed or unsigned word from offset x3 of register w2 into the
// 64-bit register w24. Comparing the bits excludes negative zero and tags.
Lopt_load_word:
  mov w1,16
  opt_mem ldr x0,[x0]
  opt_emit fmov d31,x16
  mov w1,w24
  mov w2,31
  mov w3,0
  opt_rrr fcvtzs x0,d0
  mov w1,31
  mov w2,w24
  opt_rrr scvtf d0,x0
  opt_emit fmov x17,d31
  opt_emit cmp x16,x17
  opt_guard NE
  opt_emit mov x17,JS_WORD_BIAS
  mov w1,17
  mov w2,w24
  opt_rrr add x0,x0,x17
  opt_emit lsr x17,x17,33
  opt_emit cmp x17,0
  opt_guard NE
  b Lopt_done
Lopt_tagged:
  ldrb w10,[STA,NODE_REP]
  cbnz w10,1f
  mov w1,w24
  mov w2,0
  mov w3,16
  opt_rrr mov x0,x0
  b Lopt_done
1:
  cmp w10,REP_INT
  ccmp w10,REP_WIDE,4,NE
  b.NE 11f
  jit_no_jcvt w0,11f
  opt_emit fmov d31,x16
Lopt_from_double:
  mov w1,w24
  mov w2,31
  mov w3,0
  opt_rrr fjcvtzs w0,d0
  opt_guard NE
  b Lopt_check_factor
11:
  opt_emit cmp x16,x25
  opt_guard HS
  cmp w10,REP_INT
  ccmp w10,REP_WIDE,4,NE
  b.EQ 2f
  mov w1,w24
  mov w2,16
  mov w3,0
  opt_rrr fmov d0,x0
  b Lopt_done
2:
  // Compare the original bits so that -0 never becomes +0.
  opt_emit fmov d31,x16
  mov w1,w24
  mov w2,31
  mov w3,0
  opt_rrr fcvtzs w0,d0
  mov w1,31
  mov w2,w24
  opt_rrr scvtf d0,w0
  opt_emit fmov x17,d31
  opt_emit cmp x16,x17
  opt_guard NE
Lopt_check_factor:
  cmp w10,REP_WIDE
  b.NE 1f
  mov w1,w24
  mov w2,w24
  mov w3,0
  opt_rrr sxtw x0,w0
  b Lopt_done
1:
  ldrb w0,[STA,NODE_FLAGS]
  tbz w0,7,Lopt_done
  mov w1,0
  mov w2,w24
  mov w3,0
  opt_rrr tst w0,-32768
  opt_guard NE
  b Lopt_done

Lopt_arg:
  mov w15,0
  ldr w0,[STA,NODE_A]
  opt_node x1,x0
  ldrb w2,[x1,NODE_OP]
  cmp w2,SSAOP_CONST
  b.NE 1f
  ldr x1,[x1,NODE_IMM]
  cmp x1,JS_TAG
  mov w1,25
  b.EQ 2f
1:
  bl Lopt_store_value
  mov w1,w14
2:
  ldr x2,[CTX,OPT_AREA]
  ldr x3,[STA,NODE_IMM]
  cmp x3,0
  sub x2,x2,x3
  csinv x3,x2,x3,GE
  mov w2,31
  mov w4,21
  csel w2,w2,w4,GE
  opt_ins str x0,[x0]
  cbz w15,3f
  opt_ins str d0,[x0]
3:
  bl Ljit_putm
  b Lopt_advance

// x0 = callee node, x1 = expected descriptor. Read only a current
// dictionary slot. Unwatched loads still need an identity check.
Lopt_method_target:
  cbz x0,9f
  opt_node x2,x0
  ldrb w0,[x2,NODE_OP]
  cmp w0,OP_LdaGlobal
  b.NE 0f
  // A global call can guard the current closure without reading its descriptor.
  ldr x2,[x2,NODE_IMM]
  ldr x0,[CTX,JIT_SP]
  ldr x0,[x0]
  ldr x0,[x0,x2,lsl 3]
  b Ljit_pin_method
0:
  cmp w0,SSAOP_CHAIN
  mov w3,SSAOP_CACHED
  ccmp w0,w3,4,NE
  mov w3,OP_GetNamedChain
  ccmp w0,w3,4,NE
  mov w3,OP_GetNamedSame
  ccmp w0,w3,4,NE
  b.NE 9f
  ldr x2,[x2,NODE_IMM]
  ldr w3,[x2,4]
  ldr w4,[S,MEMBER_EPOCH]
  cmp w3,w4
  b.NE 9f
  cmp w0,OP_GetNamedSame
  b.EQ 1f
  ldr x2,[x2,32]
  ldr x2,[x2]
  b 2f
1:
  ldr x2,[x2,24]
2:
  ldr x0,[x2]
  b Ljit_pin_method
9:
  mov x0,0
  ret

// Save and restore adjacent spill slots in pairs within the same register bank.
Lopt_call_regs:
  ldr x1,[CTX,OPT_MASKS]
  ldr x1,[x1,BCP,lsl 3]
  cbz x1,2f
  ldr x2,[CTX,OPT_CALLBASE]
  mov w7,w0
1:
  rbit x3,x1
  clz x3,x3
  sub x4,x1,1
  and x1,x1,x4
  cbz x1,3f
  cmp x2,504
  b.HI 3f
  rbit x4,x1
  clz x4,x4
  eor x5,x3,x4
  tbnz x5,5,3f
  sub x5,x1,1
  and x1,x1,x5
  opt_ins stp x0,x0,[sp]
  tbz x3,5,4f
  opt_ins stp d0,d0,[sp]
4:
  ubfx w5,w7,22,1  // copy the load bit from the single instruction
  bfi w0,w5,22,1
  bfi w0,w4,10,5
  orr w0,w0,w2,lsl 12
  add x2,x2,16
  b 5f
3:
  orr w0,w7,w2,lsl 7
  ubfx w5,w3,5,1
  bfi w0,w5,26,1
  add x2,x2,8
5:
  bfi w0,w3,0,5
  str w0,[J],4
  cbnz x1,1b
2:
  ret

// Write the state for a handler to the frame before node STA can throw.
// A leaf still runs in the frame of its caller and has no handler.
// Clobbers: x0-x7, x10-x14, d0, flags and the scratch registers of the code
Lopt_handler_state:
  ldr w0,[STA,NODE_SNAP]
  ldr x1,[CTX,JIT_TRY]
  cbz x1,1f
  ldr w1,[CTX,JIT_LEAF]
  cbnz w1,1f
  str x30,[sp,-16]!
  bl Lopt_materialize
  ldr x2,[CTX,JIT_CODE]
  add x2,x2,x12
  add x2,x2,2
  bl Ljit_throw_pc
  ldr x30,[sp],16
1:
  ret

// A callee still in a register can bypass its outgoing stack slot.
// Out: w2 = register of the tagged callee
Lopt_callee:
  ldr w0,[STA,NODE_B]
  cbz w0,0f
  mov w2,12
  ret
0:
  ldr w0,[STA,NODE_A]
  cbz w0,1f
  ldr x1,[CTX,OPT_HANDLED]
  cbnz x1,1f
  opt_node x0,x0
  ldrb w2,[x0,NODE_REG]
  cmp w2,10
  b.HS 1f
  ldrb w0,[x0,NODE_REP]
  cbz w0,2f
1:
  opt_emit ldr x12,[x11,FRAME_CALLEE]
  mov w2,12
2:
  ret

// The number of a boolean: its lowest bit.
Lopt_emit_truth:
  ldr x0,[STA,NODE_IMM]
  cbnz x0,Lopt_emit_word
  ldr w0,[STA,NODE_A]
  mov w1,16
  bl Lopt_src
  cbnz w1,Lopt_fail
  mov w2,w0
  mov w1,w24
  mov w3,0
  opt_rrr and w0,w0,1
  b Lopt_done

// A number that has to be a word. -0 counts as 0.
Lopt_emit_word:
  ldr w0,[STA,NODE_SNAP]
  mov w1,0
  bl Lopt_exit
  ldr w0,[STA,NODE_A]
  mov w1,14
  bl Lopt_src
  mov w2,w0
  mov w3,0
  cmp w1,REP_FP
  b.NE 1f
  mov w8,w2
  mov w1,w24
  opt_rrr fcvtzs w0,d0
  mov w1,31
  mov w2,w24
  opt_rrr scvtf d0,w0
  mov w1,0
  mov w2,31
  mov w3,w8
  opt_rrr fcmp d0,d0
  opt_guard NE
  b Lopt_done
1:
  cmp w1,REP_INT
  b.NE Lopt_fail
  mov w1,w24
  mov w2,0
  mov w3,w0
  opt_rrr mov w0,w0
  b Lopt_done

// A keyed access or a named store through the runtime. A dense element
// a property of a function or arithmetic with numbers needs only a call of a
// small routine that keeps the registers.
Lopt_emit_access:
  stp x0,xzr,[sp,-32]!
  bl Lopt_quick_access
  cbz x2,1f
  str x2,[sp,16]
  bl Lopt_slot_access
  str x0,[sp,24]
  bl Ljit_next_stub
  bl Lopt_access_inputs
  ldr x0,[sp]
  ldr x1,[CTX,JIT_OPLEN]
  ldrb w1,[x1,x0]
  cmp w1,IC_SET
  b.NE 11f
  mov w1,12
  ldr x2,[STA,NODE_IMM]
  add x2,x2,2+8
  bl Ljit_imm
11:
  ldr x2,[sp,16]
  mov w1,16
  bl Ljit_imm
  opt_emit blr x16
  opt_guard NE
  ldr x0,[sp,24]
  cbz x0,12f
  bl Ljit_patch
12:
  bl Ljit_here
  str x0,[sp,8]
  bl Ljit_cold_begin
1:
  opt_ins str x0,[sp]
  bl Lopt_call_regs
  bl Lopt_handler_state
  bl Lopt_access_inputs
  opt_restore
  opt_emit mov x0,x14
  ldr w11,[sp]
  ldr x1,[CTX,JIT_OPLEN]
  ldrb w1,[x1,x11]
  cmp w1,IC_SET
  mov w2,OP_SetKeyed
  ccmp w11,w2,4,NE
  b.EQ 4f
  opt_emit mov x1,x13
  bl Lopt_access_token
  mov w1,2
  bl Ljit_imm
  cmp w11,OP_Unary
  b.EQ 41f
  opt_unary_operator w11,w0
  b.EQ 41f
  opt_emit ldr x16,[x22,BINARY]
  b 6f
41:
  opt_emit ldr x16,[x22,UNARY]
  b 6f
4:
  opt_emit mov x2,x13
  cmp w11,OP_SetKeyed
  b.NE 5f
  opt_emit mov x1,x12
  opt_emit ldr x16,[x22,SET_INDEX]
  opt_emit blr x16
  add x0,CTX,OPT_KEYS
  ldr x0,[x0,BCP,lsl 3]
  ldr x0,[x0,FNDESC_STRICT]
  cbz x0,7f
  opt_emit cmn x3,1
  opt_emit b.NE .+16
  opt_emit mov x2,Const
  opt_emit ldr x16,[x22,UNARY]
  b 6f
5:
  mov w1,1
  ldr x2,[STA,NODE_IMM]
  add x2,x2,2
  bl Ljit_imm
  opt_emit ldr x16,[x22,RT_SET]
6:
  opt_emit blr x16
  opt_emit mov x23,x0
7:
  bl Ljit_base
  opt_ins ldr x0,[sp]
  bl Lopt_call_regs
  ldr x1,[sp,8]
  cbz x1,8f
  bl Ljit_here
  ldr x1,[sp,8]
  bl Ljit_fix
  mov w0,0x14000000
  str w0,[J],4
  bl Ljit_cold_end
8:
  add sp,sp,32
  b Lopt_call_result
.macro quick_access op,routine
  far_addr x1,\routine
  cmp w0,\op
  csel x2,x1,x2,EQ
.endm
// In:  w0 = opcode of an access, STA = node
// Out: x2 = routine for its common case, or 0
// Clobbers: x1
Lopt_quick_access:
  // A property of a function.
  ldr x1,[CTX,JIT_OPLEN]
  ldrb w1,[x1,x0]
  cmp w1,IC_SET
  b.NE 2f
  ldr x1,[STA,NODE_IMM]
  ldr x1,[x1,2+8]
  mov x2,FnTag
  cmp x1,x2
  mov x2,0
  b.LO 1f
  far_addr x2,Linterp_static_set
  ret
2:
  mov x2,0
  quick_access OP_GetKeyed,Linterp_dense_get
  quick_access OP_SetKeyed,Linterp_dense_set
  quick_access OP_AddAny,Lquick_AddAny
  quick_access OP_SubAny,Lquick_SubAny
  quick_access OP_MulAny,Lquick_MulAny
  quick_access OP_DivAny,Lquick_DivAny
  quick_access OP_TestLtAny,Lquick_TestLtAny
  quick_access OP_TestGtAny,Lquick_TestGtAny
  quick_access OP_TestLeAny,Lquick_TestLeAny
  quick_access OP_TestGeAny,Lquick_TestGeAny
  quick_access OP_TestEqAny,Lquick_TestEqAny
  quick_access OP_TestNeAny,Lquick_TestNeAny
  quick_access OP_TestSeqAny,Lquick_TestSeqAny
  quick_access OP_TestSneAny,Lquick_TestSneAny
  quick_access OP_BitOrAny,Lquick_BitOrAny
  quick_access OP_BitAndAny,Lquick_BitAndAny
  quick_access OP_BitXorAny,Lquick_BitXorAny
  quick_access OP_ShlAny,Lquick_ShlAny
  quick_access OP_SarAny,Lquick_SarAny
  quick_access OP_Mod,Lquick_remainder
  quick_access OP_Inc,Lquick_increment
  quick_access OP_Dec,Lquick_decrement
  quick_access OP_Neg,Lquick_negate
  quick_access OP_ToNumeric,Lquick_numeric
  cmp w0,OP_Unary
  b.NE 1f
  ldr x0,[STA,NODE_IMM]
  ldrh w0,[x0,2]
  quick_access 43,Lquick_to_number
  quick_access 126,Lquick_invert
  quick_access Template,Lquick_to_string
  and w0,w0,-2
  quick_access TOK_TEXT,Lquick_text
1:
  ret
// In:  w11 = opcode of a read or of an operator, STA = node
// Out: x2 = its operator token
// Clobbers: x0
Lopt_access_token:
  mov x2,At
  cmp w11,OP_GetKeyed
  b.EQ 1f
  ldr x2,[STA,NODE_IMM]
  ldrh w0,[x2,2]
  ldrh w2,[x2,4]
  cmp w11,OP_Unary
  csel w2,w0,w2,EQ
  mov w0,OP_Binary
  ccmp w11,w0,4,NE
  b.EQ 1f
  adr x0,Ljit_optoken
  ldrb w2,[x0,x11]
1:
  ret
// Box the key of a store in x12, the receiver in x13 and the key of a
// read or the stored value in x14.
Lopt_access_inputs:
  str x30,[sp,-16]!
  mov x8,NODE_C
1:
  ldr w0,[STA,x8]
  cbz w0,2f
  lsr w9,w8,2
  add w9,w9,11
  mov w1,w9
  bl Lopt_box
  cmp w0,w9
  b.EQ 2f
  mov w3,w0
  mov w1,w9
  mov w2,0
  opt_rrr mov x0,x0
2:
  subs x8,x8,4
  b.NE 1b
  ldr x30,[sp],16
  ret
// Probe the shared cache of own fields. Only a miss calls the runtime.
Lopt_emit_mega:
  ldr w0,[STA,NODE_B]
  mov w1,12
  bl Lopt_box
  str x0,[sp,-16]!
  bl Ljit_next_stub
  ldr x2,[sp]
  mov w1,16
  bl Lopt_decode_object
  opt_ins cbnz x17,.
  bl Ljit_bcold
  opt_emit ldr x17,[x16,8]
  add x2,CTX,OPT_KEYS
  ldr x2,[x2,BCP,lsl 3]
  ldr x2,[x2]
  bl Ljit_mega_probe
  opt_emit ldr x23,[x16,x23]
  bl Ljit_here
  str x0,[sp,8]
  bl Ljit_cold_begin
  opt_ins str x0,[sp]
  bl Lopt_call_regs
  bl Lopt_handler_state
  // The state of the handler may have used the scratch register.
  ldr w0,[STA,NODE_B]
  mov w1,12
  bl Lopt_box
  mov w3,w0
  mov w1,0
  mov w2,0
  opt_rrr mov x0,x0
  opt_restore
  add x2,CTX,OPT_KEYS
  ldr x2,[x2,BCP,lsl 3]
  mov w1,1
  bl Ljit_imm
  opt_emit ldr x16,[x22,RT_MEGA]
  opt_emit blr x16
  opt_emit mov x23,x0
  bl Ljit_base
  opt_ins ldr x0,[sp]
  bl Lopt_call_regs
  bl Ljit_here
  ldr x1,[sp,8]
  bl Ljit_fix
  mov w0,0x14000000
  str w0,[J],4
  bl Ljit_cold_end
  add sp,sp,16
  b Lopt_call_result
Lopt_emit_call:
  ldr x0,[STA,NODE_IMM]
  ldrh w0,[x0]
  cmp w0,OP_Call
  mov w1,OP_New
  ccmp w0,w1,4,NE
  b.EQ 1f
  ldr x1,[CTX,JIT_OPLEN]
  ldrb w1,[x1,x0]
  cmp w1,IC_GET
  b.EQ Lopt_emit_mega
  b Lopt_emit_access
1:
  opt_ins str x0,[sp]
  bl Lopt_call_regs
  bl Lopt_handler_state
  // Save the callee before x10 and x11 become call arguments.
  ldr w0,[STA,NODE_B]
  cbz w0,19f
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_box
  cmp w0,12
  b.EQ 19f
  mov w3,w0
  mov w1,12
  mov w2,0
  opt_rrr mov x0,x0
19:
  opt_restore
  ldr x10,[STA,NODE_IMM]
  ldrh w2,[x10,4]
  ldur x11,[x10,6]
  // A forwarded call uses the ordinary dynamic closure path.
  add x1,JS_TAG,NativeCall
  cmp x11,x1
  ccmp w2,0,4,EQ
  cset w8,NE
  sub w2,w2,w8
  mov w1,10
  bl Ljit_imm
  ldrb w1,[STA,NODE_FLAGS]
  tbz w1,7,7f
  ldrsh x1,[x10,2]
  neg x1,x1
  opt_ins sub x11,x20,0
  orr w0,w0,w1,lsl 13
  str w0,[J],4
  opt_emit mov sp,x21
  b 8f
7:
  ldr x1,[CTX,OPT_AREA]
  sub x1,x1,80
  opt_ins add x11,sp,0
  orr w0,w0,w1,lsl 10
  str w0,[J],4
8:
  ldrh w0,[x10]
  cmp w0,OP_New
  b.NE 81f
  ldur x2,[x10,IC_NEW_PLAN+2]
  cbz x2,84f
  // A plan without fields or a wrapper leaves an ordinary constructor.
  ldr x0,[x2,56]
  cbnz x0,82f
  ldr x0,[x2,48]
  ldr x1,[x2,72]
  cmp x0,x1
  b.NE 82f
84:
  cbz x11,82f
  ldrh w3,[x10,4]
  opt_new_fit x11,x3,x12,82f
  // The helper prepares the frame of a derived constructor.
  ldr x0,[x11,FLAGS]
  tbnz x0,8,85f
  bl Lopt_constructor
  cbnz x0,Lopt_new_known
85:
  ldur x2,[x10,IC_NEW_PLAN+2]
  ldr x0,[x11,FNDESC_NPARAMS]
  cmp x0,x3
  b.HI 82f
  // Enter the body of a known constructor once it has a receiver.
  opt_emit mov x9,0
  opt_emit ldr x16,[x22,RT_THIS]
  opt_emit blr x16
  str J,[sp,-16]!
  str J,[CTX,JIT_NEWFIX]
  opt_emit cbnz x0,.
  bl Ljit_next_stub
  mov w1,16
  mov x2,x11
  bl Ljit_imm
  opt_emit cmp x14,x16
  mov w0,0x54000000
  add w0,w0,1
  bl Ljit_bcold
  opt_ins sub x0,x11,0
  orr w0,w0,w12,lsl 10
  str w0,[J],4
  opt_emit ldr x16,[x13,32]
  opt_emit str x16,[x11,FRAME_CONTEXT]
  opt_emit str xzr,[x11,FRAME_ARGS]
  mov w1,30
  ldr x2,[x11,FNDESC_CONSTS]
  bl Ljit_imm
  str J,[CTX,JIT_NEWFIX]
  bl Ljit_enter_fit
  str xzr,[CTX,JIT_NEWFIX]
  ldr x9,[sp],16
  sub x0,J,x9
  ldr w1,[x9]
  orr w1,w1,w0,lsl 3
  str w1,[x9]
  b 83f
82:
  bl Ljit_forward_new
83:
  ldr x3,[CTX,OPT_AREA]
  sub x3,x3,80-FRAME_THIS
  mov w1,16
  mov w2,31
  opt_mem ldr x0,[x0]
  opt_emit cmp x23,x26
  opt_emit csel x23,x23,x16,HS
  b Lopt_after_call
81:
  cbnz w8,31f
  cbz x11,4f
  cmn x11,1
  b.NE 3f
  // A polymorphic call site can have one target per method arm.
  ldr w0,[STA,NODE_A]
  cbz w0,31f
  opt_node x0,x0
  ldrb w1,[x0,NODE_OP]
  cmp w1,SSAOP_CACHED
  b.NE 31f
  ldr x4,[x0,NODE_IMM]
  bl Lopt_chain_target
  cbnz x11,3f
31:
  bl Ljit_next_stub
  bl Lopt_callee
  opt_ins eor x13,x0,x28
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  opt_emit sub x14,x13,x22
  opt_emit cmp x14,x24
  opt_guard HS
  opt_emit ldr x14,[x13,8]
  bl Ljit_dynamic_frame
  bl Ljit_enter_frame
  b Lopt_after_call
3:
  ldrh w2,[x10,4]
  opt_frame_fit x11,x2,x12,4f
  bl Ljit_next_stub
  ldr w0,[STA,NODE_A]
  cbz w0,23f
  opt_node x1,x0
  ldrb w0,[x1,NODE_OP]
  cmp w0,SSAOP_CONST
  b.NE 23f
  ldr x0,[x1,NODE_IMM]
  mov x1,x11
  bl Ljit_pin_method
  cbz x0,23f
  mov x8,x0
  b 211f
23:
  ldr w0,[STA,NODE_B]
  cbz w0,20f
  bl Ljit_cold_begin
  opt_emit stp x25,x12,[x11,FRAME_THIS]
  bl Ljit_cold_end
20:
  ldr w0,[STA,NODE_A]
  mov x1,x11
  bl Lopt_method_target
  mov x8,x0
  cbz x0,21f
  bl Lopt_callee
  mov w9,w2
  mov x2,x8
  mov w1,16
  bl Ljit_imm
  mov w1,0
  mov w2,w9
  mov w3,16
  opt_rrr cmp x0,x0
  opt_guard NE
211:
  // The code keeps this closure, and its context never changes.
  mov w1,15
  and x2,x8,0xffffffffffff
  ldr x2,[x2,32]
  bl Ljit_lit64
  mov w1,14
  mov x2,x11
  bl Ljit_imm
  b 22f
21:
  bl Lopt_callee
  opt_ins eor x13,x0,x28
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  opt_emit sub x14,x13,x22
  opt_emit cmp x14,x24
  opt_guard HS
  opt_emit ldr x14,[x13,8]
  mov w1,16
  mov x2,x11
  bl Ljit_imm
  opt_emit cmp x14,x16
  opt_guard NE
  opt_emit ldr x15,[x13,32]
22:
  ldr w1,[STA,NODE_B]
  cbz w1,24f
  opt_ins sub x0,x11,0
  orr w0,w0,w12,lsl 10
  str w0,[J],4
  ldr x1,[x11,FLAGS]
  tbnz x1,14,25f
  opt_emit ldr x1,[x22,ROOT_ENV+RECEIVER]
  opt_emit stp x15,x1,[x11,FRAME_CONTEXT]
  b 26f
25:
  opt_emit stp x15,x25,[x11,FRAME_CONTEXT]
26:
  opt_emit stp x12,xzr,[x11,FRAME_CALLEE]
  b 27f
24:
  ldr x1,[x11,FLAGS]
  tbnz x1,14,1f
  ldrb w1,[STA,NODE_FLAGS]
  tbnz w1,6,1f
  opt_emit ldr x0,[x11,FRAME_THIS]
  opt_emit cmp x0,x26
  opt_emit b.HS .+24
  opt_emit sub x1,x0,x25
  opt_emit cmp x1,1
  opt_guard HI
  opt_emit ldr x0,[x22,ROOT_ENV+RECEIVER]
  opt_emit str x0,[x11,FRAME_THIS]
1:
  opt_ins sub x0,x11,0
  orr w0,w0,w12,lsl 10
  str w0,[J],4
  opt_emit str x15,[x11,FRAME_CONTEXT]
  opt_emit str xzr,[x11,FRAME_ARGS]
27:
  ldr x0,[CTX,OPT_AREA]
  cbz x0,28f
  bl Ljit_enter_fit
  b Lopt_after_call
28:
  bl Ljit_enter_ready
  b Lopt_after_call
4:
  opt_emit ldr x16,[x22,RT_CALL]
  opt_emit blr x16
  b Lopt_after_call

// Create the receiver in place and enter the body. The cold path is for
// another closure or prototype.
// In: x0 = record of prototype, x1 = closure, x2 = prototype, x3 = root
//     shape or 0, x11 = descriptor, x12 = frame size
Lopt_new_known:
  stp x0,x1,[sp,-96]!
  stp x2,x3,[sp,16]
  stp x11,x12,[sp,32]
  opt_emit ldr x12,[x11,FRAME_CALLEE]
  mov w1,16
  ldr x2,[sp,8]
  bl Ljit_imm
  opt_emit cmp x12,x16
  bl Ljit_here
  str x0,[sp,48]
  opt_emit b.NE .
  mov w1,16
  ldr x2,[sp]
  bl Ljit_imm
  opt_emit ldr x15,[x16,16]
  mov w1,17
  ldr x2,[sp,16]
  bl Ljit_imm
  opt_emit cmp x15,x17
  bl Ljit_here
  str x0,[sp,56]
  opt_emit b.NE .
  ldr x0,[sp,24]
  mov x9,SHAPE_FIELDS*8
  cbz x0,1f
  ldur x9,[x0,-16]
1:
  add x9,x9,32
  bl Ljit_bump
  mov w1,15
  ldr x2,[sp,16]
  bl Ljit_imm
  mov w1,17
  ldr x2,[sp,24]
  mov x0,EMPTY_KIND
  orr x2,x2,x0
  bl Ljit_imm
  opt_emit stp xzr,x17,[x16]
  opt_emit stp x15,xzr,[x16,16]
  opt_emit orr x16,x16,x27
  opt_emit str x16,[x11,FRAME_THIS]
  mov w1,13
  ldr x2,[sp,8]
  and x2,x2,0xffffffffffff
  bl Ljit_imm
  bl Ljit_here
  str x0,[sp,64]
  ldp x11,x12,[sp,32]
  // Parameters without an argument are undefined.
  ldr x10,[STA,NODE_IMM]
  ldrh w3,[x10,4]
  ldr x4,[x11,FNDESC_NPARAMS]
1:
  cmp x3,x4
  b.HS 2f
  add x3,x3,1
  neg x1,x3,lsl 3
  and x1,x1,511
  opt_ins stur x25,[x11,0]
  orr w0,w0,w1,lsl 12
  str w0,[J],4
  b 1b
2:
  bl Ljit_next_stub
  opt_ins sub x0,x11,0
  orr w0,w0,w12,lsl 10
  str w0,[J],4
  opt_emit ldr x16,[x13,32]
  opt_emit str x16,[x11,FRAME_CONTEXT]
  opt_emit str xzr,[x11,FRAME_ARGS]
  mov w1,14
  mov x2,x11
  bl Ljit_imm
  mov w1,30
  ldr x2,[sp,32]
  ldr x2,[x2,FNDESC_CONSTS]
  bl Ljit_imm
  str J,[CTX,JIT_NEWFIX]
  bl Ljit_enter_fit
  str xzr,[CTX,JIT_NEWFIX]
  bl Ljit_here
  str x0,[sp,72]
  bl Ljit_cold_begin
  bl Ljit_here
  str x0,[sp,80]
  mov x1,x0
  ldr x0,[sp,48]
  bl Ljit_fix
  ldp x0,x1,[sp,72]
  ldr x0,[sp,56]
  bl Ljit_fix
  opt_emit mov x9,0
  opt_emit ldr x16,[x22,RT_THIS]
  opt_emit blr x16
  bl Ljit_here
  ldr x1,[sp,72]
  bl Ljit_fix
  opt_emit cbnz x0,.
  mov w1,16
  ldr x2,[sp,32]
  bl Ljit_imm
  opt_emit cmp x14,x16
  bl Ljit_here
  ldr x1,[sp,64]
  bl Ljit_fix
  opt_emit b.EQ .
  bl Ljit_construct_entry
  opt_emit blr x16
  bl Ljit_here
  ldr x1,[sp,72]
  bl Ljit_fix
  opt_emit b .
  bl Ljit_cold_end
  add sp,sp,96
  b 83b

// Find the closure and prototype that a constructor last had.
// In:  x11 = descriptor
// Out: x0 = record of prototype or 0, x1 = closure, x2 = prototype,
//      x3 = root shape for the fields of earlier objects or 0
// Clobbers: x4-x9, x13-x17. Preserves: x3 on a miss, x10-x12
Lopt_constructor:
  stp x30,x3,[sp,-32]!
  stp x12,x10,[sp,16]
  mov x4,CTOR_CACHE
  add x4,S,x4
  ldr x5,[S,MEMBER_EPOCH]
  mov x6,16
1:
  ldp x1,x7,[x4],32
  cbz x1,2f
  cmp x7,x5
  b.NE 2f
  and x7,x1,0xffffffffffff
  ldr x7,[x7,8]
  cmp x7,x11
  b.EQ 3f
2:
  subs x6,x6,1
  b.NE 1b
  b 9f
3:
  ldp x0,x2,[x4,-16]
  ldr x7,[x0,16]
  cmp x7,x2
  b.NE 9f
  shape_hint x7,x2,x8
  ldp x8,x3,[x7]
  cmp x8,x2
  b.EQ 4f
  // Without a hint, five to eight fields or an unknown number of them
  // take the default size. The helper picks a root for the others.
  // A derived constructor does not count the fields of its parents.
  ldr x8,[x11,FLAGS]
  tbnz x8,8,41f
  ldr x8,[x11,FNDESC_CTOR_FIELDS]
  sub x8,x8,1
  cmp x8,4
  b.LO 9f
  sub x8,x8,SHAPE_FIELDS
  cmp x8,MAX_SHAPE_FIELDS-SHAPE_FIELDS
  b.LO 9f
41:
  mov x3,0
  b 5f
4:
  // Only the empty shapes of the script never move.
  sub x8,x3,S
  sub x8,x8,SHAPE_ROOTS
  cmp x8,6*32
  b.HS 9f
5:
  and x10,x1,0xffffffffffff
  mov x7,x11
  mov x11,0
  bl Ljit_depend
  mov x11,x7
  cbz x0,9f
  sub x4,x4,32
  ldr x1,[x4]
  orr x1,x1,FnTag
  ldr x0,[x4,16]
  ldr x30,[sp]
  ldp x12,x10,[sp,16]
  add sp,sp,32
  ret
9:
  mov x0,0
  ldp x30,x3,[sp]
  ldp x12,x10,[sp,16]
  add sp,sp,32
  ret
Lopt_after_call:
  ldrb w0,[STA,NODE_FLAGS]
  tbz w0,7,6f
  ldr w0,[STA,NODE_NEXT]
  opt_node STA,x0
  ldrb w0,[STA,NODE_OP]
  cmp w0,OP_Return
  b.NE Lopt_fail
  b Lopt_exit_function
6:
  bl Ljit_base
  opt_ins ldr x0,[sp]
  bl Lopt_call_regs
  // A result that only its check reads needs no register of its own.
  ssa_interval x0,x27,BCP
  ldr w0,[x0,INTERVAL_END]
  ldr w1,[STA,NODE_NEXT]
  opt_node x2,x1
  ldrb w2,[x2,NODE_OP]
  cmp w2,SSAOP_UNBOX
  b.NE 61f
  ssa_interval x1,x27,x1
  ldr w1,[x1,INTERVAL_POS]
  cmp w0,w1
  b.HI 61f
  mov w0,23
  strb w0,[STA,NODE_REG]
  b Lopt_advance
61:
Lopt_call_result:
  mov w1,w24
  mov w2,0
  mov w3,23
  opt_rrr mov x0,x0
  b Lopt_done

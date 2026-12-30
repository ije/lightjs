Lopt_check_globals:
  ldr x0,[CTX,OPT_UNDEFINED]
  cbz x0,3f
  output_begin
    jit_scope
  output_end
  str x30,[sp,-16]!
  opt_guard NE
  ldr x30,[sp],16
3:
  ldr x10,[CTX,OPT_NGLOBALS]
  cbz x10,2f
  str x30,[sp,-16]!
  add x11,CTX,0x3000
  add x11,x11,OPT_GLOBALS-0x3000
1:
  ldr x3,[x11]
  lsl x3,x3,3
  mov w2,16
  bl Ljit_global_base
  mov w1,16
  opt_mem ldr x0,[x0]
  mov w1,17
  ldr x2,[x11,8]
  bl Ljit_imm
  opt_emit cmp x16,x17
  opt_guard NE
  add x11,x11,16
  subs x10,x10,1
  b.NE 1b
  ldr x30,[sp],16
2:
  ret

Lopt_unbox:
  ldr w0,[STA,NODE_SNAP]
  mov w1,0
  bl Lopt_exit
  // A lookup runs no script.
  ldr w0,[STA,NODE_A]
  opt_node x0,x0
  ldrb w0,[x0,NODE_OP]
  cmp w0,SSAOP_LOOKUP
  b.EQ 1f
  bl Ljit_valid
  bl Lopt_check_globals
1:
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_src
  mov w3,w0
  ldrb w2,[STA,NODE_REP]
  cmp w2,0
  mov w1,16
  csel w1,w24,w1,EQ
  mov w2,0
  opt_rrr mov x0,x0
  b.EQ Lopt_done
  b Lopt_tagged

Lopt_cached:
  ldr w0,[STA,NODE_SNAP]
  cbz w0,1f
  mov w1,0
  bl Lopt_exit
1:
  str BCP,[sp,-16]!
  ldr BCP,[STA,NODE_IMM]
  // A watched slot stays valid even if the interpreter replaces the
  // cache record. The case checks the receiver shape and prototype.
  bl Ljit_watch_chain
  cbz x0,3f
  ldr x9,[BCP,32]
  ldr x2,[x9]
  mov w1,16
  bl Ljit_imm
  opt_ins ldr x0,[x16]
  orr w0,w0,w24
  str w0,[J],4
  b 4f
3:
  mov w1,16
  mov x2,BCP
  bl Ljit_imm
  ldrb w0,[STA,NODE_FLAGS]
  tbnz w0,6,1f
  opt_emit ldrh w17,[x16]
  b 2f
1:
  opt_emit ldurh w17,[x16,-2]
2:
  opt_emit cmp w17,OP_GetNamedChain
  opt_guard NE
  opt_emit ldr x17,[x16,16]
  ldr x2,[BCP,16]
  bl Ljit_chain_cmp
  opt_emit ldr x17,[x16,32]
  ldr x2,[BCP,32]
  bl Ljit_chain_cmp
  bl Ljit_get_guards
4:
  ldr BCP,[sp],16
  b Lopt_done

// Before the loop, fill unused registers x11..x8. In the body, a
// constant that did not fit still uses the regular literal pool.
Lopt_shape_reg:
  ldr x5,[CTX,OPT_NSHAPES]
  add x4,CTX,0x3000
  add x4,x4,OPT_SHAPES_AT-0x3000
  mov x3,0
  mov x1,11
1:
  cmp x3,x5
  b.EQ 2f
  ldr x0,[x4,x3,lsl 3]
  cmp x0,x2
  b.EQ 3f
  add x3,x3,1
  sub x1,x1,1
  b 1b
2:
  cmp w28,SSAOP_LABEL
  b.NE 4f
  cmp x1,8
  b.LO 5f
  add x0,CTX,0x1000
  add x0,x0,OPT_REGS-4096
  ldr w0,[x0,x1,lsl 2]
  cbnz w0,5f
  str x2,[x4,x3,lsl 3]
  add x3,x3,1
  str x3,[CTX,OPT_NSHAPES]
  b Ljit_imm
3:
  ret
4:
  mov w1,15
  b Ljit_imm
5:
  mov w1,15
  ret

Lopt_getter:
  ldr w0,[STA,NODE_SNAP]
  mov w1,0
  bl Lopt_exit
  bl Ljit_valid
  b Lopt_advance
// Leave unless the receiver, the epoch and the property are those of the site, and the setter is the
// function whose body follows.
Lopt_emit_setter:
  ldr w0,[STA,NODE_SNAP]
  mov w1,0
  bl Lopt_exit
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_src
  cbnz w1,Lopt_fail
  mov w2,w0
  mov w1,0
  mov w3,0
  opt_emit mov x17,ObjTag
  opt_rrr eor x16,x0,x17
  opt_emit sub x15,x16,x22
  opt_emit mov x14,SCRIPT_BYTES
  opt_emit cmp x15,x14
  opt_guard HS
  mov w1,15
  ldr x2,[STA,NODE_IMM]
  bl Ljit_imm
  opt_emit ldurh w12,[x15,-2]
  opt_emit ldr x30,[x16]
  opt_emit cmp w12,OP_SetNamed
  opt_emit ldp x12,x13,[x16,8]
  opt_emit ldp x14,x17,[x15,8]
  opt_emit ccmp x30,0,0,EQ
  opt_emit ccmp x12,x14,0,EQ
  opt_emit ccmp x13,x17,0,EQ
  opt_guard NE
  opt_emit ldr w12,[x15,4]
  opt_emit ldr x13,[x22,MEMBER_EPOCH]
  opt_emit cmp x12,x13
  mov w0,0x54000000
  add w0,w0,1
  bl Lopt_expired
  opt_emit ldr x12,[x15,24]
  opt_emit ldr x13,[x12,PROP_FLAGS]
  opt_emit ldr x14,[x12,PROP_SETTER]
  mov w1,17
  ldr x2,[STA,NODE_IMM]
  ldr x2,[x2,24]
  ldr x2,[x2,PROP_SETTER]
  bl Ljit_imm
  opt_emit cmp x14,x17
  opt_guard NE
  opt_emit tst x13,ACCESSOR
  opt_guard EQ
  b Lopt_advance
// Store a field that the builder proved to be new. x16 gets the receiver.
Lopt_known_store:
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_src
  cbnz w1,Lopt_fail
  mov w2,w0
  mov w1,16
  mov w3,0
  opt_rrr and x0,x0,0xffffffffffff
Lopt_known_value:
  ldr w0,[STA,NODE_B]
  mov w1,14
  bl Lopt_box
  mov w24,w0
  ldr BCP,[STA,NODE_IMM]
  ldurh w0,[BCP,-2]
  cmp w0,OP_SetNamedAdd
  b.EQ 1f
  ldr BCP,[BCP,IC_SET_ADD]
1:
  bl Ljit_transition
Lopt_known_next:
  ldr w1,[STA,NODE_NEXT]
  cbz w1,Lopt_advance
  opt_node x5,x1
  ldrb w0,[x5,NODE_OP]
  cmp w0,OP_SetNamedPoly
  b.NE Lopt_advance
  ldrb w0,[x5,NODE_FLAGS]
  tbz w0,6,Lopt_advance
  ldr w0,[x5,NODE_A]
  ldr w1,[STA,NODE_A]
  cmp w0,w1
  b.NE Lopt_advance
  mov STA,x5
  b Lopt_known_value
Lopt_check_case:
Lopt_check_dynamic:
  ldrb w2,[STA,NODE_FLAGS]
  cmp w28,OP_SetNamedPoly
  b.NE 1f
  tbnz w2,6,Lopt_known_store
1:
  ldr w0,[STA,NODE_SNAP]
  mov w1,0
  ldrb w2,[STA,NODE_FLAGS]
  tbz w2,6,1f
  mov w1,3
1:
  // A site that has seen several shapes can meet another one now and then.
  // Keep the loop until such exits take too long.
  cbz w0,2f
  ldr x2,[CTX,OPT_LOOP]
  tbz x2,0,2f
  cmp w28,OP_SetNamedPoly
  mov w2,SSAOP_PICK
  ccmp w28,w2,4,NE
  mov w2,SSAOP_SHAPES
  ccmp w28,w2,4,NE
  b.NE 2f
  stp x0,x1,[sp,-16]!
  ldr x1,[CTX,JIT_DESC]
  ldr x2,[CTX,OPT_BLAME]
  ldr w2,[x2,BCP,lsl 2]
  mov w3,1
  bl Ljit_marked_at
  mov w2,w0
  ldp x0,x1,[sp],16
  cmp w2,0
  mov w2,EXIT_COUNTED+1
  csel w1,w1,w2,NE
2:
  bl Lopt_exit
  mov w8,16
  cmp w28,SSAOP_CASE
  b.NE 1f
  ldr x0,[CTX,OPT_NEXTCASE]
  cbz x0,1f
  bl Ljit_patch
  str xzr,[CTX,OPT_NEXTCASE]
  ldr x0,[CTX,OPT_RECV]
  bl Ljit_patch
  ldr w8,[CTX,OPT_RAW]
  b Lopt_check_proto_cases
1:
  ldr x0,[CTX,OPT_PREPARED]
  cmp x0,STA
  b.EQ Lopt_compare_shape
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_src
  cbnz w1,Lopt_fail
  mov w2,w0
  // The raw receiver is the result of an object guard. A spill needs
  // x16 until the last shape comparison releases x15.
  cmp w28,SSAOP_DYNOBJ
  mov w0,SSAOP_CASE
  ccmp w28,w0,4,NE
  ccmp w24,15,4,EQ
  csel w8,w24,w8,NE
  mov w1,w8
  ldr x0,[CTX,OPT_CELLS]
  cbz x0,11f
  ldrb w0,[x0,BCP]
  cbz w0,11f
  mov w3,0
  opt_rrr and x0,x0,0xffffffffffff
  b 12f
11:
  cmp w28,SSAOP_DYNOBJ
  b.NE 111f
  ldrb w0,[STA,NODE_FLAGS]
  tbnz w0,6,111f
  str x2,[sp,-16]!
  ldr w0,[STA,NODE_A]
  ldr x1,[STA,NODE_IMM]
  bl Lopt_proven
  ldr x2,[sp],16
  mov w1,w8
  cbz x0,111f
  mov w3,0
  opt_rrr and x0,x0,0xffffffffffff
#ifdef LJS_FACTS
  opt_ins ldr x17,[x0,8]
  orr w0,w0,w8,lsl 5
  str w0,[J],4
  mov w1,15
  ldr x2,[STA,NODE_IMM]
  bl Ljit_imm
  opt_emit cmp x17,x15
  opt_emit b.EQ .+8
  opt_emit brk 77
#endif
  b 4f
111:
  bl Lopt_decode_object
  opt_ins cbnz x17,.
  bl Ljit_bcold
12:
  cmp w28,SSAOP_DISPATCH
  b.NE 9f
  // When every case is a watched method, read the receiver once.
  // Select the property slot and load its current value after the join.
  str BCP,[sp,-32]!
  ldr x8,[STA,NODE_IMM]
  ldr x8,[x8,40]
  ldr x9,[x8]
  add BCP,x8,8
  str BCP,[sp,8]
  mov x0,40
  madd x8,x9,x0,BCP
10:
  ldrh w0,[BCP]
  cmp w0,OP_GetNamedChain
  b.NE 14f
  bl Ljit_watch_chain
  cbz x0,14f
  add BCP,BCP,40
  cmp BCP,x8
  b.LO 10b
  opt_emit ldr x17,[x16]
  opt_ins cbnz x17,.
  bl Ljit_bcold
  opt_emit ldp x17,x14,[x16,8]
  ldr BCP,[sp,8]
  mov x10,0
11:
  mov w1,30
  ldr x2,[BCP,8]
  bl Ljit_imm
  opt_emit cmp x17,x30
  mov w1,30
  ldr x2,[BCP,16]
  bl Ljit_imm
  opt_emit ccmp x14,x30,0,EQ
  mov w1,30
  ldr x2,[BCP,32]
  ldr x2,[x2]
  bl Ljit_imm
  add BCP,BCP,40
  cmp BCP,x8
  b.HS 12f
  str J,[sp,-16]!
  add x10,x10,1
  opt_emit b.EQ .
  b 11b
12:
  opt_guard NE
13:
  cbz x10,15f
  ldr x0,[sp],16
  bl Ljit_patch
  sub x10,x10,1
  b 13b
15:
  mov w1,w24
  mov w2,30
  mov w3,0
  opt_mem ldr x0,[x0]
  b 16f
14:
  opt_emit ldr x17,[x16,8]
  ldr BCP,[STA,NODE_IMM]
  bl Ljit_poly_load
16:
  ldr BCP,[sp],32
  b Lopt_done
9:
  cmp w28,OP_SetNamedPoly
  b.NE 6f
  ldr w0,[STA,NODE_B]
  mov w1,14
  bl Lopt_box
  mov w24,w0
  opt_emit ldr x17,[x16,8]
  ldr BCP,[STA,NODE_IMM]
  ldurh w0,[BCP,-2]
  cmp w0,OP_SetNamedAdd
  b.NE 91f
  str BCP,[CTX,JIT_CHECKED]
  ldr x2,[BCP,8]
  bl Ljit_chain_cmp
  bl Ljit_add_field
  str xzr,[CTX,JIT_CHECKED]
  // Consecutive additions to the same receiver keep x16 untagged.
  // The new shape and every prototype guard must agree.
92:
  ldr w1,[STA,NODE_NEXT]
  cbz w1,Lopt_advance
  opt_node x5,x1
  ldrb w0,[x5,NODE_OP]
  cmp w0,OP_SetNamedPoly
  b.NE Lopt_advance
  ldr w0,[x5,NODE_A]
  ldr w1,[STA,NODE_A]
  cmp w0,w1
  b.NE Lopt_advance
  ldrb w0,[x5,NODE_FLAGS]
  tbnz w0,6,Lopt_known_next
  ldr x4,[x5,NODE_IMM]
  ldurh w0,[x4,-2]
  cmp w0,OP_SetNamedAdd
  b.NE Lopt_advance
  ldr x0,[BCP,16]
  ldr x1,[x4,8]
  cmp x0,x1
  b.NE Lopt_advance
  ldr x0,[BCP,56]
  tbnz x0,63,Lopt_advance
  mov x0,56
93:
  ldr x1,[BCP,x0]
  ldr x2,[x4,x0]
  cmp x1,x2
  b.NE Lopt_advance
  sub x0,x0,8
  cmp x0,24
  b.HS 93b
  mov STA,x5
  mov BCP,x4
  ldr w0,[STA,NODE_B]
  mov w1,14
  bl Lopt_box
  mov w24,w0
  bl Ljit_transition
  b 92b
91:
  bl Ljit_poly_store
  b Lopt_advance
6:
  cmp w28,SSAOP_PICK
  b.EQ Lopt_pick_load
  cmp w28,SSAOP_SHAPES
  b.NE 7f
  opt_emit ldr x17,[x16,8]
  ldr x10,[STA,NODE_IMM]
  mov w12,15
  bl Ljit_match_shapes
  add x1,CTX,OPT_KEYS
  ldr x11,[x1,BCP,lsl 3]
  bl Ljit_field_base
  mov w8,16
  b 4f
7:
  cmp w28,SSAOP_DYNOBJ
  b.NE 1f
  ldrb w0,[STA,NODE_FLAGS]
  tbnz w0,6,1f
  opt_ins ldr x17,[x0,8]
  orr w0,w0,w8,lsl 5
  str w0,[J],4
Lopt_compare_shape:
  ldr x2,[STA,NODE_IMM]
  bl Lopt_shape_reg
  opt_ins cmp x17,x0
  orr w0,w0,w1,lsl 16
  str w0,[J],4
  opt_guard NE
  b 4f
Lopt_match_proto:
  mov w8,16
1:
  opt_ins ldp x17,x14,[x0,8]
  orr w0,w0,w8,lsl 5
  str w0,[J],4
Lopt_check_proto_cases:
  // Inline shapes have no property list. A miss keeps the receiver,
  // shape and prototype for the next case.
  ldr x2,[STA,NODE_IMM]
  lsr x0,x2,48
  cmp x0,SHAPE_KIND
  b.EQ 8f
  opt_ins ldr x15,[x0]
  orr w0,w0,w8,lsl 5
  str w0,[J],4
  opt_ins cbnz x15,.
  bl Ljit_bcold
  ldr x2,[STA,NODE_IMM]
8:
  bl Lopt_shape_reg
  opt_ins cmp x17,x0
  orr w0,w0,w1,lsl 16
  str w0,[J],4
  // A shape miss can start the next arm without waiting for the
  // prototype comparison. Both branches reuse the loaded receiver.
  ldrb w0,[STA,NODE_FLAGS]
  tbnz w0,6,81f
  str J,[CTX,OPT_NEXTCASE]
  str w8,[CTX,OPT_RAW]
  opt_emit b.NE .
81:
  add x2,CTX,OPT_KEYS
  ldr x2,[x2,BCP,lsl 3]
  bl Lopt_shape_reg
  ldrb w0,[STA,NODE_FLAGS]
  tbnz w0,6,3f
  opt_ins cmp x14,x0
  orr w0,w0,w1,lsl 16
  str w0,[J],4
  str J,[CTX,OPT_RECV]
  opt_emit b.NE .
  b 4f
3:
  opt_ins ccmp x14,x0,0,EQ
  orr w0,w0,w1,lsl 16
  str w0,[J],4
  opt_guard NE
4:
  cmp w24,15
  csel w24,w8,w24,EQ
  cmp w8,w24
  b.EQ Lopt_done
  mov w1,w24
  mov w2,0
  mov w3,w8
  opt_rrr mov x0,x0
  b Lopt_done

// Decode the receiver in w2 into register w1. Small regions keep the
// script size and object tag in x24 and x27.
Lopt_decode_object:
  str x30,[sp,-16]!
  mov w3,27
  ldrb w0,[STA,NODE_FLAGS]
  tbnz w0,0,1f
  ldr x0,[CTX,OPT_SAVED]
  cmp x0,15
  b.LO 1f
  mov w3,17
  opt_emit mov x17,ObjTag
1:
  opt_rrr eor x0,x0,x0
  opt_ins lsr x17,x0,48
  orr w0,w0,w1,lsl 5
  str w0,[J],4
  ldr x30,[sp],16
  ret

Lopt_pick_load:
  ldr x10,[STA,NODE_IMM]
  ldr x11,[x10],8
  opt_emit ldr x17,[x16,8]
1:
  ldrh w9,[x10]
  cmp w9,OP_GetNamedOwn
  mov w1,OP_GetNamedOutline
  ccmp w9,w1,4,NE
  b.NE Lopt_fail
  mov w1,15
  ldr x2,[x10,8]
  bl Ljit_imm
  opt_emit cmp x17,x15
  subs x11,x11,1
  b.EQ 2f
  cmp w9,OP_GetNamedOutline
  b.NE 11f
  opt_emit b.NE .+16
  b 3f
11:
  opt_emit b.NE .+12
  b 4f
2:
  opt_guard NE
3:
  cmp w9,OP_GetNamedOutline
  b.NE 4f
  opt_emit ldr x16,[x16,32]
4:
  mov w1,16
  mov w2,16
  ldr w3,[x10,4]
  opt_mem ldr x0,[x0]
  cbz x11,4f
  str J,[sp,-16]!
  opt_emit b .
  add x10,x10,40
  b 1b
4:
  ldr x0,[STA,NODE_IMM]
  ldr x11,[x0]
5:
  subs x11,x11,1
  b.EQ Lopt_tagged
  ldr x0,[sp],16
  bl Ljit_patch
  b 5b

Lopt_move_result:
  ldr w0,[STA,NODE_A]
  cbz w0,2f
  opt_node x0,x0
  ldrb w10,[x0,NODE_REG]
  ldrb w11,[x0,NODE_REP]
  ldr w0,[STA,NODE_B]
  mov w1,12
  cmp w11,REP_INT
  b.NE 5f
  bl Lopt_src
  cmp w1,REP_INT
  b.NE Lopt_fail
  mov w11,0
  b 6f
5:
  cbnz w11,1f
  bl Lopt_box
6:
  cmp w10,NODE_REG_SPILL
  b.EQ 3f
  cmp w0,w10
  b.EQ 2f
  mov w3,w0
  mov w1,w10
  mov w2,0
  opt_rrr mov x0,x0
  b 2f
1:
  bl Lopt_double
  cmp w10,NODE_REG_SPILL
  b.EQ 3f
  cmp w0,w10
  b.EQ 2f
  mov w2,w0
  mov w1,w10
  mov w3,0
  opt_rrr fmov d0,d0
  b 2f
3:
  ldr w2,[STA,NODE_A]
  ssa_interval x2,x27,x2
  ldr w3,[x2,INTERVAL_SPILL]
  mov w2,31
  mov w1,w0
  cbnz w11,4f
  opt_mem str x0,[x0]
  b 2f
4:
  opt_mem str d0,[x0]
2:
  ldr x0,[STA,NODE_IMM]
  cbz x0,Lopt_advance
  tbz x0,63,7f
  neg x0,x0
  opt_node x0,x0
  ldr x1,[x0,NODE_IMM]
  str J,[x0,NODE_IMM]
  cmp x1,0
  sub x1,J,x1
  csel x1,x1,xzr,NE
  str w1,[J],4
  b Lopt_advance
7:
  add x0,CTX,OPT_EDGES
  ldr x1,[CTX,OPT_NEDGES]
  str J,[x0,x1,lsl 3]
  add x1,x1,1
  str x1,[CTX,OPT_NEDGES]
  opt_emit b .
  // Reserve space for a short loop tail at the first dispatch arm.
  cmp x1,1
  b.NE Lopt_advance
  ldr x0,[CTX,OPT_TEST]
  cbz x0,Lopt_advance
  ldr w0,[STA,NODE_NEXT]
  opt_node x0,x0
  ldrb w0,[x0,NODE_OP]
  cmp w0,SSAOP_CASE
  b.NE Lopt_advance
  ldr x0,[CTX,OPT_COUNT]
  sub x0,x0,1
  opt_node x0,x0
  ldrh w0,[x0,NODE_OP]
  cmp w0,OP_Inc+(REP_INT<<8)
  b.NE Lopt_advance
  sub x0,J,4
  str x0,[CTX,OPT_TAIL]
  stp wzr,wzr,[J],8
  str wzr,[J],4
  b Lopt_advance

Lopt_ref_test:
  ldr w0,[STA,NODE_SNAP]
  cbz w0,1f
  mov w1,0
  bl Lopt_exit
1:
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_src
  cbnz w1,Lopt_fail
  mov w10,w0
  ldr w0,[STA,NODE_B]
  mov w1,13
  bl Lopt_src
  cbnz w1,Lopt_fail
  mov w11,w0
  cmp w28,SSAOP_DISJOINT
  b.EQ 2f
  opt_emit mov x17,ArrTag
  opt_ins cmp x0,x17
  orr w0,w0,w10,lsl 5
  str w0,[J],4
  opt_ins ccmp x0,x17,0,HS
  orr w0,w0,w11,lsl 5
  str w0,[J],4
  // Compare references by identity. If either value is null or
  // undefined, check the other for null, undefined and HTMLDDA.
  mov x12,J
  opt_emit b.HS .
  // So are two booleans.
  mov w1,0
  mov w3,0
  mov w2,w11
  opt_rrr sub x17,x0,x25
  mov w2,w10
  opt_rrr sub x16,x0,x25
  opt_emit orr x15,x16,1
  opt_emit orr x17,x17,1
  opt_emit cmp x15,3
  opt_emit ccmp x17,3,0,EQ
  opt_emit b.EQ .
  opt_emit cmp x16,1
  mov w3,w11
  opt_rrr csel x15,x0,x0,HI
  mov w2,w11
  mov w3,0
  opt_rrr sub x16,x0,x25
  opt_emit ccmp x16,1,4,HI
  opt_guard HI
  opt_emit mov x17,ObjTag
  opt_emit eor x16,x15,x17
  mov w2,15
  bl Ljit_nullish
  opt_emit b .+8
  mov x0,x12
  bl Ljit_patch
  add x0,x12,7*4
  bl Ljit_patch
2:
  mov w1,0
  mov w2,w10
  mov w3,w11
  opt_rrr cmp x0,x0
  cmp w28,SSAOP_DISJOINT
  b.EQ 3f
  ldrb w1,[STA,NODE_FLAGS]
  ldr w0,[STA,NODE_IMM]
  tbnz w1,6,Lopt_pending_branch
  str J,[CTX,OPT_PATCH2]
  opt_emit b.EQ .
  b Lopt_advance
3:
  opt_guard EQ
  b Lopt_advance

Lopt_emit_number:
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_box
  mov w1,0
  mov w2,w0
  mov w3,0
  opt_rrr cmp x0,x25
  mov w4,3
  b Lopt_boolean
Lopt_emit_type:
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_box
  ldr w9,[STA,NODE_IMM]
  bl Ljit_type_test
  mov w4,0
  b Lopt_boolean
Lopt_emit_instance:
  ldr x0,[CTX,OPT_SAVED]
  cmp x0,12
  b.HS Lopt_fail
  ldr w0,[STA,NODE_SNAP]
  mov w1,0
  bl Lopt_exit
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_box
  mov w9,w0
  ldr w0,[STA,NODE_B]
  mov w1,13
  bl Lopt_src
  cbnz w1,Lopt_fail
  mov w10,w0
  ldr x2,[STA,NODE_IMM]
  bl Ljit_instance
  mov w4,0

// Fall through to Lopt_boolean.
#include "opt_emit_condition_arm64.inc"

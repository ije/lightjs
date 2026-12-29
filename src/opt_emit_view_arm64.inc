// Machine code of DataView accesses, see opt_view.
// In: w2 = register of the view, w10 = register of the int32 offset
Lopt_data_view:
  mov w1,16
  bl Lopt_decode_object
  opt_emit cmp x17,0
  opt_guard NE
  opt_emit ldr x17,[x16,8]
  opt_emit cmp x17,ViewMarker
  opt_guard NE
  ldr w0,[STA,NODE_C]
  cbz w0,1f
  opt_emit ldr x17,[x16,TYPED_FLAGS]
  opt_emit tst x17,TB_IMMUTABLE
  opt_guard NE
1:
  // A detached or shortened view has no bytes.
  ldr w12,[STA,NODE_IMM]
  adr x0,Ljit_view_sizes-1
  ldrb w1,[x0,x12]
  opt_emit ldr x17,[x16,TYPED_COUNT]
  opt_ins subs x17,x17,0
  orr w0,w0,w1,lsl 10
  str w0,[J],4
  opt_guard LO
  mov w1,0
  mov w2,0
  mov w3,w10
  opt_rrr cmp x17,w0,sxtw
  opt_guard LO
  opt_emit ldr x16,[x16,TYPED_DATA]
  ldr w0,[STA,NODE_C]
  cbnz w0,Lopt_view_store
  adr x0,Lopt_view_loads-4
  ldr w0,[x0,x12,lsl 2]
  mov w1,17
  mov w2,16
  mov w3,w10
  bl Ljit_put
  mov w2,17
  bl Lopt_view_order
  mov w1,w24
  mov w2,17
  mov w3,0
  cmp w12,8
  b.HS 3f
  cmp w12,4
  b.NE 2f
  opt_rrr sxth w0,w0
  b Lopt_done
2:
  ldrb w0,[STA,NODE_REP]
  cmp w0,REP_FP
  b.EQ 21f
  mov w2,0
  mov w3,17
  opt_rrr mov w0,w0
  b Lopt_done
21:
  opt_rrr ucvtf d0,w0
  b Lopt_done
3:
  b.HI 4f
  opt_rrr fmov s0,w0
  mov w1,w24
  mov w2,w24
  mov w3,0
  opt_rrr fcvt d0,s0
  b Lopt_canonical_nan
4:
  opt_rrr fmov d0,x0
  b Lopt_canonical_nan

Lopt_view_store:
  mov w1,14
  cmp w12,8
  b.HS 1f
  bl Lopt_int
  mov w14,w0
  mov w2,w0
  b 3f
1:
  bl Lopt_double
  mov w2,w0
  mov w3,0
  cmp w12,8
  b.NE 2f
  mov w1,31
  opt_rrr fcvt s0,d0
  opt_emit fmov w17,s31
  b 21f
2:
  mov w1,17
  opt_rrr fmov x0,d0
21:
  mov w14,17
  mov w2,17
3:
  ldr x0,[STA,NODE_IMM]
  ubfx x0,x0,AT_ORDER,AT_ORDER_BITS
  cmp w0,2
  ccmp w12,3,0,EQ
  b.LS 4f
  bl Lopt_view_order
  mov w14,17
4:
  adr x0,Lopt_view_stores-4
  ldr w0,[x0,x12,lsl 2]
  mov w11,16
  b Lopt_put_element

// Reverse the bytes of register w2 into x17 for a big endian element.
// In: w12 = kind. Clobbers: x0, x1
Lopt_view_order:
  ldr x0,[STA,NODE_IMM]
  ubfx x0,x0,AT_ORDER,AT_ORDER_BITS
  cmp w0,2
  b.NE 1f
  cmp w12,3
  b.LS 1f
  adr x0,Lopt_view_reverse-4
  ldr w0,[x0,x12,lsl 2]
  orr w0,w0,w2,lsl 5
  str w0,[J],4
1:
  ret
Lopt_view_loads:
  ldrsb w0,[x0,w0,uxtw]
  ldrb w0,[x0,w0,uxtw]
  ldrb w0,[x0,w0,uxtw]
  ldrh w0,[x0,w0,uxtw]
  ldrh w0,[x0,w0,uxtw]
  ldr w0,[x0,w0,uxtw]
  ldr w0,[x0,w0,uxtw]
  ldr w0,[x0,w0,uxtw]
  ldr x0,[x0,w0,uxtw]
Lopt_view_stores:
  strb w0,[x0,w0,uxtw]
  strb w0,[x0,w0,uxtw]
  strb w0,[x0,w0,uxtw]
  strh w0,[x0,w0,uxtw]
  strh w0,[x0,w0,uxtw]
  str w0,[x0,w0,uxtw]
  str w0,[x0,w0,uxtw]
  str w0,[x0,w0,uxtw]
  str x0,[x0,w0,uxtw]
Lopt_view_reverse:
  rev w17,w0
  rev w17,w0
  rev w17,w0
  rev16 w17,w0
  rev16 w17,w0
  rev w17,w0
  rev w17,w0
  rev w17,w0
  rev x17,x0

// A getter of the date B
Lopt_emit_date:
  ldr w0,[STA,NODE_B]
  mov w1,16
  bl Lopt_box
  mov w2,w0
  ldr w4,[STA,NODE_IMM]
  bl Ljit_date_read
  opt_guard NE
  ldr w4,[STA,NODE_IMM]
  sub w9,w4,NativeRef+DateGet
  cmp w9,DateOffset-DateGet
  b.HS 1f
  stp x24,x9,[sp,-16]!
  mov w24,17
  bl Ljit_date_field
  ldp x24,x9,[sp],16
  opt_emit scvtf d31,w17
  opt_emit fmov x16,d31
  b Lopt_tagged
1:
  bl Ljit_date_number
  b Lopt_tagged

// Look B up in the map or set A, or test if B is an array.
Lopt_emit_lookup:
  ldr w0,[STA,NODE_IMM]
  tbnz w0,16,Lopt_emit_bigint
  ldr w0,[STA,NODE_SNAP]
  mov w1,0
  bl Lopt_exit
  ldr w4,[STA,NODE_IMM]
  jit_is_date w4,w0
  b.EQ Lopt_emit_date
  ldr w0,[STA,NODE_A]
  cbz w0,1f
  mov w1,17
  bl Lopt_box
  mov w3,w0
  mov w1,17
  mov w2,0
  opt_rrr mov x0,x0
1:
  ldr w0,[STA,NODE_B]
  mov w1,13
  bl Lopt_box
  mov w3,w0
  mov w1,13
  mov w2,0
  opt_rrr mov x0,x0
  opt_emit mov x12,x17
  opt_ins str x0,[sp]
  bl Lopt_call_regs
  mov w1,17
  ldr w2,[STA,NODE_IMM]
  sub w2,w2,CollectionMethods
  bl Ljit_imm
  mov w1,16
  far_addr x2,Lopt_stub_lookup
  ldr w0,[STA,NODE_A]
  far_addr x3,Lopt_stub_is_array
  cmp w0,0
  csel x2,x2,x3,NE
  bl Ljit_imm
  opt_emit blr x16
  opt_ins ldr x0,[sp]
  bl Lopt_call_regs
2:
  opt_guard NE
  b Lopt_tagged

// Guard an array without its own way to iterate while no script changed the
// common one.
Lopt_emit_open:
  ldr w0,[STA,NODE_SNAP]
  mov w1,0
  bl Lopt_exit
  ldr x0,[STA,NODE_IMM]
  cbnz x0,1f
  opt_emit ldr x16,[x22,ITERATION_CHANGED]
  opt_emit cmp x16,0
  opt_guard NE
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_box
  mov w3,w0
  mov w1,16
  mov w2,0
  opt_rrr mov x0,x0
  opt_emit eor x16,x16,x26
  opt_emit sub x17,x16,x22
  opt_emit cmp x17,x24
  opt_guard HS
  opt_emit ldr x17,[x16,24]
  opt_emit cmp x17,0
  opt_guard NE
  b Lopt_advance
1:
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_box
  ldr x2,[STA,NODE_IMM]
  tbnz x2,63,2f
  tbnz x2,8,Lopt_check_table
  sub w3,w2,OPEN_KIND
  mov w1,0
  mov w2,w0
  opt_ins cmp x0,0
  orr w0,w0,w2,lsl 5
  orr w0,w0,w3,lsl 10
  str w0,[J],4
  opt_guard NE
  b Lopt_advance
2:
  // The next method
  str w0,[sp,-16]!
  mov w1,17
  bl Ljit_imm
  ldr w2,[sp],16
  mov w1,0
  mov w3,17
  opt_rrr cmp x0,x0
  opt_guard NE
  b Lopt_advance

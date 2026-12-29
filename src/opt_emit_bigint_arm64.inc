// Operators and conversions of BigInts. Words are in x registers. The routines
// keep all registers but x16, x17, x23 and x30.

// Emit a guard for the BigInt in register REG of the generated code.
.macro big_guard reg
  mov w1,17
  mov w2,\reg
  mov w3,0
  opt_rrr eor x0,x0,JS_TAG
  opt_emit eor x17,x17,CellBase
  opt_emit tst x17,BIGINT_MASK
  opt_guard NE
.endm

// Emit a call of LABEL.
.macro big_call label
  mov w1,17
  adr x2,\label
  bl Ljit_imm
  opt_emit blr x17
.endm

Lopt_emit_bigint:
  ldr w0,[STA,NODE_SNAP]
  cbz w0,1f
  mov w1,0
  bl Lopt_exit
1:
  ldr w12,[STA,NODE_IMM]
  ldr x11,[CTX,OPT_BIGINTS]
  add x11,x11,BCP,lsl 2
  ldrb w0,[x11,BIG_FORM]
  cbz w0,Lword_emit_routine
  // The destination is x16 if a cell follows.
  mov w13,w24
  cmp w0,BIG_CELL
  mov w1,16
  csel w13,w1,w13,EQ
  ldp w0,w10,[STA,NODE_A]
  cmp w12,LOOKUP_BIGINT
  b.EQ Lword_emit_number
  tbz w12,17,Lword_emit_bits
  tbnz w12,LOOKUP_PRODUCT_BIT,Lword_emit_product_modulo
  cbz w0,Lword_emit_unary
  and w1,w12,LOOKUP_TOKEN
  mov w2,LeftShift
  cmp w1,w2
  mov w2,RightShift
  ccmp w1,w2,4,NE
  b.EQ Lword_emit_shift
  mov w1,12
  bl Lword_source
  mov w9,w0
  mov w0,w10
  mov w1,13
  bl Lword_source
  mov w3,w0
  mov w2,w9
  mov w1,w13
  and w10,w12,LOOKUP_TOKEN
  .irp token,38,42,43,45,94,124
    cmp w10,\token
    b.EQ Lword_emit_\token
  .endr
  cmp w10,37
  mov w0,47
  ccmp w10,w0,4,NE
  b.EQ Lword_emit_divide
  // A comparison
  mov w1,0
  opt_rrr cmp x0,x0
  ldp w1,w2,[STA,NODE_A]
  ldr x0,[CTX,OPT_BIGINTS]
  ldr w1,[x0,x1,lsl 2]
  uxtb w1,w1
  ldr w2,[x0,x2,lsl 2]
  uxtb w2,w2
  orr w1,w1,w2
  adr x0,Lword_conditions
1:
  ldrb w2,[x0],3
  cbz w2,2f
  cmp w2,w10
  b.NE 1b
2:
  tst w1,BIG_SIGNED
  cset w1,NE
  sub x0,x0,2
  ldrb w4,[x0,x1]
  b Lopt_boolean
// Tokens with their conditions for unsigned and signed words
Lword_conditions:
  .byte 60,3,11, 62,8,12, LessEq,9,13, MoreEq,2,10, Equal,0,0, StrictEq,0,0, 0,1,1
  .p2align 2

.macro big_binary token,op:vararg
Lword_emit_\token:
  opt_rrr \op
  b Lword_emitted
.endm
big_binary 38,and x0,x0,x0
big_binary 42,mul x0,x0,x0
big_binary 43,add x0,x0,x0
big_binary 45,sub x0,x0,x0
big_binary 94,eor x0,x0,x0
big_binary 124,orr x0,x0,x0

// In: w0 = node, w1 = register of the generated code with the divisor
// Clobbers: x0, x1, x3
Lword_guard_zero:
  opt_node x0,x0
  ldrb w0,[x0,NODE_OP]
  cmp w0,SSAOP_CONST
  b.EQ 1f
  str x30,[sp,-16]!
  opt_ins cmp x0,0
  orr w0,w0,w1,lsl 5
  str w0,[J],4
  opt_guard EQ
  ldr x30,[sp],16
1:
  ret

// In: w0 = node
// Out: EQ if its class has no sign
// Clobbers: x0, x1
Lword_is_unsigned:
  ldr x1,[CTX,OPT_BIGINTS]
  ldr w0,[x1,x0,lsl 2]
  tst w0,BIG_SIGNED
  ret

Lword_emit_divide:
  stp x2,x3,[sp,-16]!
  ldr w0,[STA,NODE_B]
  mov w1,w3
  bl Lword_guard_zero
  ldr w0,[STA,NODE_A]
  bl Lword_is_unsigned
  cset w4,NE
  ldr w0,[STA,NODE_B]
  bl Lword_is_unsigned
  csinc w4,w4,wzr,EQ
  ldp x2,x3,[sp],16
  mov w1,16
  cbz w4,1f
  opt_rrr sdiv x0,x0,x0
  b 2f
1:
  opt_rrr udiv x0,x0,x0
2:
  cmp w10,37
  b.EQ 3f
  mov w0,16
  b Lword_emit_copy
3:
  mov w1,w13
  mov w2,16
  opt_ins msub x0,x0,x0,x0
  orr w0,w0,w9,lsl 10
  bl Ljit_put
  b Lword_emitted

// a * b % m. The routine takes the sizes of the values, and the sign of the
// product comes back afterwards.
Lword_emit_product_modulo:
  mov w1,12
  bl Lword_source
  mov w9,w0
  mov w0,w10
  mov w1,13
  bl Lword_source
  mov w10,w0
  ldr w0,[STA,NODE_C]
  mov w1,14
  bl Lword_source
  mov w14,w0
  mov w1,w0
  ldr w0,[STA,NODE_C]
  bl Lword_guard_zero
  ldr w0,[STA,NODE_A]
  mov w1,16
  mov w2,w9
  bl Lword_emit_size
  ldr w0,[STA,NODE_B]
  mov w1,17
  mov w2,w10
  bl Lword_emit_size
  ldr w0,[STA,NODE_C]
  mov w1,23
  mov w2,w14
  bl Lword_emit_size
  mov w1,30
  adr x2,Lbigint_product_modulo
  bl Ljit_imm
  opt_emit blr x30
  // The sign of the first factor, turned by that of the second one
  mov w15,31
  ldr w0,[STA,NODE_A]
  bl Lword_is_unsigned
  csel w9,w15,w9,EQ
  ldr w0,[STA,NODE_B]
  bl Lword_is_unsigned
  csel w10,w15,w10,EQ
  cmp w9,w10
  mov w0,16
  b.EQ Lword_emit_copy
  mov w1,17
  mov w2,w9
  mov w3,w10
  opt_rrr eor x0,x0,x0
  opt_emit cmp x17,0
  mov w1,w13
  mov w2,16
  mov w3,16
  opt_rrr csneg x0,x0,x0,GE
  b Lword_emitted

// Emit the size of a word.
// In: w0 = node, w1 = destination, w2 = register of the generated code
// Clobbers: x0-x3
Lword_emit_size:
  stp x30,x1,[sp,-32]!
  str x2,[sp,16]
  bl Lword_is_unsigned
  b.EQ 1f
  mov w1,0
  mov w3,0
  opt_rrr cmp x0,0
  ldr x1,[sp,8]
  ldr x2,[sp,16]
  mov w3,w2
  opt_rrr csneg x0,x0,x0,GE
  ldp x30,x1,[sp],32
  ret
1:
  ldr x1,[sp,8]
  ldr x3,[sp,16]
  mov w2,0
  opt_rrr mov x0,x0
  ldp x30,x1,[sp],32
  ret

// The class of the operand has the sign that the shift repeats.
Lword_emit_shift:
  mov w1,12
  bl Lword_source
  mov w9,w0
  mov w1,w10
  bl Lword_shift_count
  b.NE Lword_emit_shift_by
  and w0,w12,LOOKUP_TOKEN
  mov w1,LeftShift
  cmp w0,w1
  b.EQ 1f
  ldrb w0,[x11,BIG_CLASS]
  tbnz w0,7,2f
  cmp w4,63
  b.HI Lword_emit_zero
  opt_ins ubfm x0,x0,0,63
  orr w0,w0,w4,lsl 16
  b Lword_emit_field
1:
  cmp w4,63
  b.HI Lword_emit_zero
  // lsl by n is ubfm with a rotation of -n and the last bit 63-n.
  opt_ins ubfm x0,x0,0,0
  neg w1,w4
  and w1,w1,63
  orr w0,w0,w1,lsl 16
  mov w1,63
  sub w1,w1,w4
  orr w0,w0,w1,lsl 10
  b Lword_emit_field
2:
  mov w1,63
  cmp w4,w1
  csel w4,w4,w1,LO
  opt_ins sbfm x0,x0,0,63
  orr w0,w0,w4,lsl 16
Lword_emit_field:
  orr w0,w0,w9,lsl 5
  orr w0,w0,w13
  str w0,[J],4
  b Lword_emitted

// Shift by a number of bits in a register.
Lword_emit_shift_by:
  mov w0,w10
  mov w1,13
  bl Lword_source
  mov w10,w0
  mov x5,x19
  ldr x19,[CTX,OPT_BIGINTS]
  mov x4,x9
  mov x9,x5
  mov w3,w10
  mov w10,w12
  bl Lword_shift_guard
  mov w10,w3
  mov x19,x5
  mov x9,x4
  cset w5,EQ
  and w0,w12,LOOKUP_TOKEN
  mov w1,LeftShift
  cmp w0,w1
  mov w1,0
  mov w2,w10
  mov w3,0
  b.EQ 1f
  cbz w5,4f
  opt_rrr cmp x0,0
  opt_guard LT
4:
  mov w2,w10
  mov w1,0
  mov w3,0
  opt_rrr cmp x0,63
  mov w1,16
  mov w2,w9
  mov w3,w10
  ldrb w0,[x11,BIG_CLASS]
  tbnz w0,7,2f
  opt_rrr lsr x0,x0,x0
  b 3f
1:
  cbz w5,5f
  opt_rrr cmp x0,BIG_MAX_SHIFT
  opt_guard HS
5:
  mov w2,w10
  mov w1,0
  mov w3,0
  opt_rrr cmp x0,63
  mov w1,16
  mov w2,w9
  mov w3,w10
  opt_rrr lsl x0,x0,x0
3:
  mov w1,w13
  mov w2,16
  mov w3,31
  opt_rrr csel x0,x0,x0,LS
  b Lword_emitted
2:
  // A sign repeats for more bits.
  opt_emit mov x17,63
  mov w1,17
  mov w2,w10
  mov w3,17
  opt_rrr csel x0,x0,x0,LS
  mov w1,w13
  mov w2,w9
  mov w3,17
  opt_rrr asr x0,x0,x0
  b Lword_emitted
Lword_emit_zero:
  mov w0,31
  b Lword_emit_copy

Lword_emit_bits:
  mov w0,w10
  mov w1,12
  bl Lword_source
  and w1,w12,LOOKUP_TOKEN
  cmp w1,64
  b.EQ Lword_emit_copy
  mov w9,w0
  sub w4,w1,1
  opt_ins ubfm x0,x0,0,0
  tbz w12,8,1f
  opt_ins sbfm x0,x0,0,0
1:
  orr w0,w0,w4,lsl 10
  b Lword_emit_field

Lword_emit_unary:
  mov w0,w10
  mov w1,12
  bl Lword_source
  and w10,w12,LOOKUP_TOKEN
  mov w2,ToNumber
  cmp w10,w2
  b.EQ 5f
  mov w2,ToNumeric
  cmp w10,w2
  b.EQ Lword_emit_copy
  mov w1,w13
  mov w3,w0
  mov w2,31
  cmp w10,45
  b.EQ 1f
  cmp w10,126
  b.EQ 2f
  mov w2,w0
  mov w3,0
  mov w0,Inc
  cmp w10,w0
  b.EQ 3f
  opt_rrr sub x0,x0,1
  b Lword_emitted
1:
  opt_rrr sub x0,x0,x0
  b Lword_emitted
2:
  opt_rrr orn x0,x0,x0
  b Lword_emitted
3:
  opt_rrr add x0,x0,1
  b Lword_emitted
5:
  ldr w1,[STA,NODE_B]
  ldr x2,[CTX,OPT_BIGINTS]
  ldr w1,[x2,x1,lsl 2]
  uxtb w1,w1
  mov w2,w0
  mov w3,0
  tbnz w1,7,6f
  mov w1,w24
  opt_rrr ucvtf d0,x0
  b Lopt_done
6:
  mov w1,w24
  opt_rrr scvtf d0,x0
  b Lopt_done

// BigInt() of a number
Lword_emit_number:
  mov w0,w10
  mov w1,12
  bl Lopt_src
  mov w2,w0
  mov w3,w0
  cmp w1,REP_FP
  b.EQ 3f
  cmp w1,REP_WIDE
  b.EQ Lword_emit_copy
  cmp w1,REP_INT
  b.NE 2f
  mov w1,w13
  mov w3,0
  opt_rrr sxtw x0,w0
  b Lword_emitted
2:
  mov w0,w10
  mov w1,12
  bl Lopt_box
  mov w9,w0
  mov w2,w0
  mov w1,0
  mov w3,0
  opt_rrr cmp x0,x25
  opt_guard HS
  mov w2,w9
  mov w1,31
  mov w3,0
  opt_rrr fmov d0,x0
  mov w2,31
3:
  mov w9,w2
  mov w1,w13
  mov w3,0
  opt_rrr fcvtzs x0,d0
  mov w2,w13
  mov w1,30
  opt_rrr scvtf d0,x0
  mov w1,0
  mov w2,w9
  mov w3,30
  opt_rrr fcmp d0,d0
  opt_guard NE
  // The conversion saturates to a value that rounds to 2^63.
  mov w1,17
  mov w2,w13
  mov w3,0
  opt_rrr add x0,x0,1
  mov w1,0
  mov w2,17
  mov w3,w13
  opt_rrr cmp x0,x0
  opt_guard LT
  b Lword_emitted

// In: w0 = register of the generated code with the result
Lword_emit_copy:
  cmp w0,w13
  b.EQ Lword_emitted
  mov w1,w13
  mov w3,w0
  mov w2,0
  opt_rrr mov x0,x0
Lword_emitted:
  ldr x11,[CTX,OPT_BIGINTS]
  add x11,x11,BCP,lsl 2
  ldrb w0,[x11,BIG_FORM]
  cmp w0,BIG_CELL
  b.NE Lopt_done
  ldrb w0,[x11,BIG_CLASS]
  bl Lword_emit_cell
  b Lopt_tagged

// Emit the call that makes a cell of the word x16.
// In: w0 = class
// Clobbers: x0-x4 and flags
Lword_emit_cell:
  str x30,[sp,-16]!
  adr x2,Lbigint_quick_signed
  adr x3,Lbigint_quick_unsigned
  tst w0,BIG_SIGNED
  csel x2,x2,x3,NE
  mov w1,17
  bl Ljit_imm
  opt_emit blr x17
  ldr x30,[sp],16
  ret

// Get the low 64 bits of a BigInt, and leave for another value.
// In: w0 = node, w1 = scratch register from 12 to 14
// Out: w0 = register of the generated code
// Clobbers: x1-x7, d0 and flags. The generated code clobbers x16 and x17
Lword_source:
  opt_node x2,x0
  ldrh w3,[x2,NODE_OP]
  lsr w4,w3,8
  cmp w4,REP_BIG
  b.EQ Lopt_src
  stp x30,x1,[sp,-32]!
  ldr x4,[CTX,OPT_BIGINTS]
  add x4,x4,x0,lsl 2
  ldrb w4,[x4,BIG_PROVEN]
  str x4,[sp,16]
  cbz w4,1f
  cmp w3,SSAOP_CONST
  b.NE 1f
  ldr x2,[x2,NODE_IMM]
  and x2,x2,0x7fffffffffff
  ldp x3,x4,[x2,16]
  orr x2,x3,x4,lsl 32
  bl Ljit_imm
  b 3f
1:
  bl Lopt_box
  ldr x4,[sp,16]
  cbnz x4,2f
  str x0,[sp,24]
  big_guard w0
  ldr x0,[sp,24]
2:
  mov w2,w0
  mov w1,16
  mov w3,0
  opt_rrr and x0,x0,0x7fffffffffff
  opt_emit ldp x16,x17,[x16,16]
  ldr x1,[sp,8]
  mov w2,16
  mov w3,17
  opt_rrr orr x0,x0,x0,lsl 32
3:
  ldp x30,x0,[sp],32
  ret

// Load a variable that has to be a BigInt of its class.
Lword_load_slot:
  ldr x0,[STA,NODE_IMM]
  bl Ljit_homeoff
  mov w2,21
// In: w2 = base register of the generated code, x3 = offset
Lword_load:
  mov w1,16
  opt_mem ldr x0,[x0]
  big_guard 16
  opt_emit and x16,x16,0x7fffffffffff
  opt_emit ldp x12,x13,[x16]
  opt_emit ldp x16,x17,[x16,16]
  mov w1,w24
  mov w2,16
  mov w3,17
  opt_rrr orr x0,x0,x0,lsl 32
  opt_emit cmp x12,16
  opt_guard HI
  opt_emit sxtw x13,w13
  ldr x0,[CTX,OPT_BIGINTS]
  ldr w0,[x0,BCP,lsl 2]
  uxtb w0,w0
  mov w1,0
  mov w2,13
  mov w3,w24
  tbnz w0,7,1f
  uxtb w0,w0
  cmp w0,64
  b.EQ 3f
  mov w1,13
  opt_rrr orr x0,x0,x0,lsr 63
3:
  opt_emit cmp x13,0
  b 2f
1:
  opt_rrr cmp x0,x0,asr 63
2:
  opt_guard NE
  b Lopt_done

// In: STA = node of an element of 64 bits, w11 and w10 = registers of the
//     generated code with the data and the index
Lword_load_element:
  ldr x9,[CTX,OPT_BIGINTS]
  ldr w9,[x9,BCP,lsl 2]
  ubfx w9,w9,BIG_FORM*8,8
  cmp w9,BIG_WORD
  mov w1,16
  csel w1,w24,w1,EQ
  mov w2,w11
  mov w3,w10
  opt_rrr ldr x0,[x0,w0,uxtw 3]
  cmp w9,BIG_WORD
  b.EQ Lopt_done
  cmp w12,AT_WORD
  mov w1,BIG_INT64
  csel w0,w1,wzr,EQ
  bl Lword_emit_cell
  b Lopt_tagged

// An earlier access has checked the array and the index, see
// Lword_checked_stores. Only a value of unknown type has an exit.
Lword_store_checked:
  ldr w0,[STA,NODE_SNAP]
  cbz w0,1f
  mov w1,EXIT_COUNTED+1
  bl Lopt_exit
1:
  ldr w0,[STA,NODE_B]
  mov w1,13
  bl Lopt_src
  mov w10,w0
  cmp w1,REP_FP
  b.NE 2f
  mov w1,13
  mov w2,w0
  mov w3,0
  opt_rrr fcvtzs w0,d0
  mov w10,13
2:
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_src
  mov w2,w0
  mov w1,16
  mov w3,0
  opt_rrr and x0,x0,0xffffffffffff
  opt_emit ldr x12,[x16,TYPED_DATA]
  mov w11,12
  ldr w0,[STA,NODE_C]
// In: STA, w10 and w11 = the same as for a load, w0 = node of the value
Lword_store_element:
  mov w1,14
  bl Lword_source
  mov w14,w0
  opt_ins str x0,[x0,w0,uxtw 3]
  b Lopt_put_element

// The word is live in a register or on the stack. Make a cell for an exit or
// a tagged use.
// In: w0 = node, w1 = scratch register from 12 to 14
// Out: w0 = w1
// Clobbers: x1-x7, d0 and flags. The generated code clobbers x16, x17 and x30
Lword_box:
  stp x30,x1,[sp,-32]!
  str x0,[sp,16]
  bl Lopt_src
  mov w3,w0
  mov w1,16
  mov w2,0
  opt_rrr mov x0,x0
  ldr x0,[sp,16]
  ldr x1,[CTX,OPT_BIGINTS]
  ldr w0,[x1,x0,lsl 2]
  uxtb w0,w0
  bl Lword_emit_cell
  ldr x1,[sp,8]
  mov w2,0
  mov w3,16
  opt_rrr mov x0,x0
  ldp x30,x0,[sp],32
  ret

// The operands are tagged.
Lword_emit_routine:
  tbz w12,17,Lword_emit_conversion
  ldp w0,w10,[STA,NODE_A]
  cbz w0,2f
  mov w1,13
  bl Lopt_box
  mov w9,w0
  mov w0,w10
  mov w1,14
  bl Lopt_box
  mov w3,w0
  mov w2,0
  mov w1,17
  opt_rrr mov x0,x0
  mov w3,w9
  mov w2,0
  mov w1,16
  opt_rrr mov x0,x0
  mov w1,23
  and w2,w12,LOOKUP_TOKEN
  bl Ljit_imm
  mov w1,30
  adr x2,Lbigint_quick
  bl Ljit_imm
  opt_emit blr x30
  opt_guard NE
  and w0,w12,LOOKUP_TOKEN
  bigint_test w0,w1
  b.NE Lopt_tagged
  ldrb w0,[STA,NODE_REP]
  cbnz w0,Lopt_tagged
  opt_emit add x17,x25,3
  opt_emit cmp x16,x17
  mov w4,0
  b Lopt_boolean
2:
  mov w0,w10
  mov w1,13
  bl Lopt_box
  mov w9,w0
  ldr x1,[CTX,OPT_BIGINTS]
  add x1,x1,x10,lsl 2
  ldrb w1,[x1,BIG_PROVEN]
  cbnz w1,3f
  big_guard w9
3:
  and w2,w12,LOOKUP_TOKEN
  mov w0,ToNumber
  cmp w2,w0
  b.EQ 4f
  mov w1,23
  bl Ljit_imm
  mov w3,w9
  mov w2,0
  mov w1,16
  opt_rrr mov x0,x0
  big_call Lbigint_quick_unary
  opt_guard NE
  b Lopt_tagged
4:
  // Convert a value of one word and its sign.
  mov w2,w9
  mov w1,16
  mov w3,0
  opt_rrr and x0,x0,0x7fffffffffff
  opt_emit ldp x12,x13,[x16]
  opt_emit cmp x12,16
  opt_guard HI
  opt_emit ldp x16,x17,[x16,16]
  opt_emit orr x16,x16,x17,lsl 32
  opt_emit ucvtf d30,x16
  opt_emit scvtf d31,x16
  opt_emit cmp w13,0
  mov w1,w24
  mov w2,30
  mov w3,31
  opt_rrr fcsel d0,d0,d0,EQ
  opt_emit ccmp x16,0,8,NE
  opt_guard GE
  b Lopt_done
Lword_emit_conversion:
  ldr w0,[STA,NODE_B]
  mov w1,16
  bl Lopt_box
  mov w3,w0
  mov w1,16
  mov w2,0
  opt_rrr mov x0,x0
  and w0,w12,(QUICK_SIGNED<<1)-1
  bl Ljit_bigint_routine
  opt_guard NE
  b Lopt_tagged

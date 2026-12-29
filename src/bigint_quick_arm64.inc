// Operations on short BigInts for machine code. They keep the live registers
// and never throw for their operands. On a miss, the caller runs the general
// operator.

.macro quick_enter
  stp x0,x1,[sp,-112]!
.endm
.macro quick_save
  stp x2,x3,[sp,16]
  stp x4,x5,[sp,32]
  stp x6,x7,[sp,48]
  stp x8,x9,[sp,64]
  stp x10,x30,[sp,80]
  str x16,[sp,96]
.endm

// In: x16 = left, x17 = right operand, x23 = operator
// Out: x16 = result and EQ, or NE and x16 as before
// Clobbers: x17. Preserves: all others and the FP registers
Lbigint_quick:
  quick_enter
  eor x1,x16,x17
  quick_test x16,x0
  and x1,x1,BIGINT_MASK
  ccmp x1,0,0,EQ
  b.NE Lquick_other
  quick_save
  mov A,x17
  mov B,x16
  bl Lbigint_short
Lquick_store:
  cmp T,SHORT_WORDS
  b.LO Lquick_miss
  b.HI Lquick_done
Lquick_cell:
  ldr x9,[S,POOL_TOP]
  ldr x10,[S,POOL_END]
  add x9,x9,BIG_CELL_MAX
  cmp x9,x10
  b.HI Lquick_refill
  bl Lbigint_cell
Lquick_done:
  mov x16,A
  cmp A,A
Lquick_leave:
  ldp x10,x30,[sp,80]
  ldp x8,x9,[sp,64]
  ldp x6,x7,[sp,48]
  ldp x4,x5,[sp,32]
  ldp x2,x3,[sp,16]
Lquick_other:
  ldp x0,x1,[sp],112
  ret
Lquick_miss:
  ldr x16,[sp,96]
  cmp sp,0
  b Lquick_leave

// The open run of the pool may be full. Another one comes from the allocator,
// which keeps the registers. Store all four words.
Lquick_refill:
  mov x16,BIG_CELL_MAX
  bl Lopt_stub_alloc
  mov w9,w0
  lsr x10,A,32
  stp x9,x10,[x16,16]
  mov w9,w2
  lsr x10,C,32
  stp x9,x10,[x16,32]
  mov w10,w4
  // The size leaves out the words that repeat the sign.
  mov x9,32
1:
  add x17,x16,x9
  ldr x17,[x17,8]
  cmp x17,x10
  b.NE 2f
  subs x9,x9,8
  b.NE 1b
2:
  stp x9,x10,[x16]
  orr A,x16,JS_TAG
  orr A,A,CellBase
  b Lquick_done

// The BigInt of a word with or without a sign
// In: x16 = word
// Out: x16 = BigInt
// Clobbers: x17. Preserves: all others and the FP registers
Lbigint_quick_unsigned:
  quick_enter
  quick_save
  mov E,0
  b 1f
Lbigint_quick_signed:
  quick_enter
  quick_save
  asr E,x16,63
1:
  mov A,x16
  mov C,E
  b Lquick_cell

// Divide the two words HIGH:NEXT by the normalized divisor x4, where HIGH is
// below x4 and NEXT has the next 32 bits. x5 and x6 are the halves of x4.
// Out: \high = remainder. Clobbers: x1, x3 and flags
.macro quick_digit high,next
  udiv x1,\high,x5
  msub x3,x1,x5,\high
981:
  // The guess is at most 2 too high.
  lsr x17,x1,32
  cbnz x17,982f
  mul x16,x1,x6
  orr x17,\next,x3,lsl 32
  cmp x16,x17
  b.LS 983f
982:
  sub x1,x1,1
  add x3,x3,x5
  lsr x17,x3,32
  cbz x17,981b
983:
  orr \high,\next,\high,lsl 32
  msub \high,x1,x4,\high
.endm

// The remainder of a product of two words.
// In: x16, x17 = factors, x23 = divisor above 0, all without a sign
// Out: x16 = remainder
// Clobbers: x17 and flags. Preserves: all others and the FP registers
Lbigint_product_modulo:
  quick_enter
  umulh x0,x16,x17
  mul x1,x16,x17
  cbnz x0,1f
  udiv x0,x1,x23
  msub x16,x0,x23,x1
  ldp x0,x1,[sp],112
  ret
1:
  stp x2,x3,[sp,16]
  stp x4,x5,[sp,32]
  stp x6,x7,[sp,48]
  // The quotient fits in a word if the high half is below the divisor.
  cmp x0,x23
  b.LO 2f
  udiv x3,x0,x23
  msub x0,x3,x23,x0
2:
  // Normalize the divisor.
  clz x7,x23
  lsl x4,x23,x7
  lsl x0,x0,x7
  mvn x3,x7
  lsr x2,x1,1
  lsr x2,x2,x3
  orr x0,x0,x2
  lsl x2,x1,x7
  lsr x5,x4,32
  and x6,x4,0xffffffff
  str x2,[sp,64]
  lsr x2,x2,32
  quick_digit x0,x2
  ldr w2,[sp,64]
  quick_digit x0,x2
  lsr x16,x0,x7
  ldp x6,x7,[sp,48]
  ldp x4,x5,[sp,32]
  ldp x2,x3,[sp,16]
  ldp x0,x1,[sp],112
  ret

// BigInt.asUintN and BigInt.asIntN of 1 to 64 bits.
// In: x16 = value, x23 = bits, with QUICK_SIGNED for asIntN
// Out: x16 = result and EQ, or NE and x16 as before
// Clobbers: x17. Preserves: all others and the FP registers
#define QUICK_SIGNED 0x100
Lbigint_quick_bits:
  quick_enter
  quick_test x16,x0
  b.NE Lquick_other
  quick_save
  // Every cell has the two lowest words.
  and x6,x16,0x7fffffffffff
  ldp x9,x10,[x6,16]
  orr x9,x9,x10,lsl 32
  neg w10,w23
  lsl A,x9,x10
  mov E,0
  tbnz w23,8,1f
  lsr A,A,x10
  b 2f
1:
  asr A,A,x10
  asr E,A,63
2:
  mov C,E
  // The value stays if it has the same sign and no more bits.
  ldp x3,x5,[x6]
  sxtw x5,w5
  cmp A,x9
  ccmp E,x5,0,EQ
  ccmp x3,16,2,EQ
  b.HI Lquick_cell
  mov A,x16
  b Lquick_done

// BigInt of a number that is an integer below 2^63, or of a BigInt.
// In: x16 = value
// Out: x16 = result and EQ, or NE and x16 as before
// Clobbers: x17, d30, d31. Preserves: all others
Lbigint_quick_number:
  quick_enter
  cmp x16,JS_TAG
  b.HS 1f
  fmov d30,x16
  fcvtzs x0,d30
  scvtf d31,x0
  fcmp d30,d31
  b.NE Lquick_other
  // The conversion saturates to a value that rounds to 2^63.
  mov x1,0x7fffffffffffffff
  cmp x0,x1
  b.EQ 2f
  quick_save
  asr C,A,63
  mov E,C
  b Lquick_cell
1:
  quick_test x16,x0
  b Lquick_other
2:
  cmp sp,0
  b Lquick_other

// The same for ToNumeric, Inc, Dec, 45 and 126 of the number or BigInt x16.
// Clobbers: x17, d30, d31. Preserves: all others
Lbigint_quick_unary:
  cmp x16,JS_TAG
  b.LO 2f
  quick_enter
  quick_test x16,x0
  b.NE Lquick_other
  cmp x23,ToNumeric
  b.EQ Lquick_other
  quick_save
  mov A,x16
  bl Lbigint_short_unary
  b Lquick_store
2:
  fmov d30,x16
  fmov d31,1.0
  cmp x23,ToNumeric
  b.EQ 4f
  cmp x23,Dec
  b.EQ 3f
  fneg d31,d31
  cmp x23,Inc
  b.EQ 3f
  cmp x23,45
  b.NE 4f
  eor x16,x16,0x8000000000000000
  b 4f
3:
  fsub d30,d30,d31
  fmov x16,d30
  cmp x16,x16
4:
  ret

// The forms for the optimizer.
// In: x13 = left, x14 = right operand
// Out: x23 = result and EQ, or NE
// Clobbers: x16, x17. Preserves: all others
.macro quick_bigint name,token
Lquick_\name:
  mov x23,\token
  b Lquick_bigint
.endm
quick_bigint BitOrAny,124
quick_bigint BitAndAny,38
quick_bigint BitXorAny,94
quick_bigint ShlAny,LeftShift
quick_bigint SarAny,RightShift
quick_bigint remainder,37
quick_bigint TestEqAny,Equal
quick_bigint TestNeAny,Unequal
quick_bigint TestSeqAny,StrictEq
quick_bigint TestSneAny,StrictNe
Lquick_bigint:
  mov x16,x13
  mov x17,x14
  str x30,[sp,-16]!
  bl Lbigint_quick
  mov x23,x16
  ldr x30,[sp],16
  ret

// In: x14 = operand. Clobbers: x16, x17, d30, d31
.macro quick_step name,token
Lquick_\name:
  mov x23,\token
  b Lquick_step
.endm
quick_step increment,Inc
quick_step decrement,Dec
quick_step negate,45
quick_step invert,126
quick_step numeric,ToNumeric
Lquick_step:
  mov x16,x14
  str x30,[sp,-16]!
  bl Lbigint_quick_unary
  mov x23,x16
  ldr x30,[sp],16
  ret

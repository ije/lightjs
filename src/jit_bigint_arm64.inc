// Operators that saw a BigInt. A short one needs only a call of a routine that
// keeps the registers.

// A unary operator on the accumulator
Ljit_bigint_unary:
  stp x30,xzr,[sp,-32]!
  ldr x0,[CTX,JIT_TRY]
  cbz x0,1f
  mov w0,1
  bl Ljit_sync
1:
  bl Ljit_unary_token
  mov w1,23
  bl Ljit_imm
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  mov w3,w0
  mov w2,0
  mov w1,16
  jit_rrr mov x0,x0
  adr x2,Lbigint_quick_unary
  mov w1,17
  bl Ljit_imm
  jit_emit blr x17
  bl Ljit_bigint_miss
  ldr x0,[CTX,JIT_NREGS]
  mov w1,0
  bl Ljit_argslot
  bl Ljit_unary_token
  mov w1,2
  bl Ljit_imm
  jit_emit ldr x16,[x22,UNARY]
  jit_emit blr x16
  b Ljit_text_end

// Out: x2 = token of the unary operator at BCP
// Clobbers: x0
Ljit_unary_token:
  ldurh w0,[BCP,-2]
  mov x2,126
  cmp w0,OP_Unary
  b.EQ 1f
  adr x2,Ljit_optoken
  ldrb w2,[x2,x0]
1:
  ret

// Leave the main code if the routine missed, and save the registers there.
// In: [sp,8] of the caller for the place to come back to
Ljit_bigint_miss:
  str x30,[sp,-16]!
  bl Ljit_next_stub
  jit_ins b.NE .
  bl Ljit_bcold
  bl Ljit_here
  str x0,[sp,24]
  bl Ljit_cold_begin
  ldr x30,[sp],16
  b Ljit_save

// A binary operator on two BigInts, or on others in the cold code.
// In: a frame as in Ljit_generic_binary, w9 = opcode
Ljit_bigint_binary:
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_greg
  str x0,[sp,16]
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  mov w3,w0
  mov w2,0
  mov w1,17
  jit_rrr mov x0,x0
  ldr x3,[sp,16]
  mov w2,0
  mov w1,16
  jit_rrr mov x0,x0
  ldurh w9,[BCP,-2]
  adr x10,Ljit_optoken
  ldrb w2,[x10,x9]
  mov w1,23
  bl Ljit_imm
  adr x2,Lbigint_quick
  mov w1,30
  bl Ljit_imm
  jit_emit blr x30
  bl Ljit_bigint_miss
  b Ljit_binary_saved

// In: x0 = constant
// Out: w0 = the same number if it is a width from 1 to 64, or 0
// Clobbers: w1, d0, d1
Lbigint_width:
  fmov d0,x0
  fcvtzs w0,d0
  scvtf d1,w0
  fcmp d0,d1
  csel w0,w0,wzr,EQ
  sub w1,w0,1
  cmp w1,63
  csel w0,w0,wzr,LS
  ret

// In: w9 = slot of the first argument
// Out: w0 = constant width of BigInt.asIntN or BigInt.asUintN, or 0
// Clobbers: x1, x2, d0, d1
Ljit_bigint_width:
  mov x1,SLOT_SIZE
  madd x1,x9,x1,STA
  ldr w0,[x1,STATE_SLOTS+SLOT_VALUE]
  cbz w0,1f
  ldr x1,[CTX,JIT_VALUES]
  add x1,x1,x0,lsl 4
  mov w0,0
  ldr w2,[x1,JIT_VAL_FLAGS]
  tbz w2,0,1f
  ldr x0,[x1,JIT_VAL_BITS]
  b Lbigint_width
1:
  ret

// Call the routine for BigInt(x16), BigInt.asIntN or BigInt.asUintN.
// Both tiers use this.
// In: w0 = bits, with QUICK_SIGNED for asIntN, or 0 for BigInt()
// Clobbers: x0-x4
Ljit_bigint_routine:
  str x30,[sp,-16]!
  adr x2,Lbigint_quick_number
  cbz w0,1f
  mov w2,w0
  mov w1,23
  bl Ljit_imm
  adr x2,Lbigint_quick_bits
1:
  mov w1,17
  bl Ljit_imm
  jit_emit blr x17
  ldr x30,[sp],16
  ret

// The function is guarded. Another argument leaves before the call.
// In: the frame of Ljit_call_direct
Ljit_bigint_call:
  ldr x0,[sp,8]
  cmp w9,NativeRef+Big
  cinc x0,x0,NE
  bl Ljit_greg
  mov w3,w0
  mov w2,0
  mov w1,16
  jit_rrr mov x0,x0
  ldp x9,x10,[sp,8]
  mov w0,0
  cmp w10,NativeRef+Big
  b.EQ 1f
  bl Ljit_bigint_width
  cmp w10,BigIntN
  orr w1,w0,QUICK_SIGNED
  csel w0,w1,w0,EQ
1:
  bl Ljit_bigint_routine
  mov w0,1
  bl Ljit_guard
  mov w0,0
  ldr x30,[sp],48
  b Ljit_result16

Ljit_int_cc:
  .byte 11,12,13,10,0,1,0,1
Ljit_uint_cc:
  .byte 3,8,9,2,0,1,0,1
Ljit_fp_cc:
  .byte 4,12,9,10,0,1,0,1
// Compare two numbers and fuse a following conditional jump.
Ljit_op_Compare:
  str x30,[sp,-48]!
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_xsrc
  str x0,[sp,16]
  cmn x0,1
  b.EQ 30f
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_xsrc
  str x0,[sp,24]
  cmn x0,1
  b.EQ 30f
  ldr x9,[sp,16]
  and x10,x9,x0
  tbnz x10,62,30f
  eor x11,x9,x0
  tbz x11,61,35f
  // A nonnegative signed immediate can compare as unsigned.
  tst x9,0x2000000000000000
  csel x10,x0,x9,NE
  tbz x10,62,30f
  tbnz w10,31,30f
35:
  orr x10,x9,x0
  str x10,[sp,8]
  ldr x0,[sp,16]
  mov w1,16
  bl Ljit_iemit
  str x0,[sp,16]
  ldr x0,[sp,24]
  tbz x0,62,31f
  cmp w0,4095
  b.HI 31f
  ldr x2,[sp,16]
  mov w5,0x001f
  movk w5,0x7100,lsl 16
  orr w5,w5,w0,lsl 10
  orr w5,w5,w2,lsl 5
  str w5,[J],4
  b 32f
31:
  mov w1,17
  bl Ljit_iemit
  ldr x2,[sp,16]
  mov w5,0x001f
  movk w5,0x6b00,lsl 16
  orr w5,w5,w0,lsl 16
  orr w5,w5,w2,lsl 5
  str w5,[J],4
32:
  ldr x10,[sp,8]
  adr x1,Ljit_int_cc
  ubfx x10,x10,61,1
  add x1,x1,x10,lsl 3
  b 40f
30:
  bl Ljit_operands
  cbz w0,8f
  mov w1,0
  ldp x2,x3,[sp,16]
  jit_rrr fcmp d0,d0
  adr x1,Ljit_fp_cc
40:
  ldurh w0,[BCP,-2]
  sub w0,w0,OP_TestLt
  ldrb w0,[x1,x0]
  str x0,[sp,8]
Ljit_compare_result:
  add x9,BCP,2
Ljit_branch_result:
  mov x15,1
  str x15,[sp,32]
  ldr x10,[CTX,JIT_END]
  cmp x9,x10
  b.HS 5f
  ldrh w11,[x9]
  cmp w11,OP_JmpIfTrue
  b.EQ 1f
  cmp w11,OP_JmpIfFalse
  b.NE 5f
1:
  ldr x12,[CTX,JIT_CODE]
  sub x13,x9,x12
  ldr x14,[CTX,JIT_TARGETS]
  lsr x13,x13,1
  add x14,x14,x13,lsl 3
  ldr x12,[x14]
  cbnz x12,5f
  // A branch over a jump can branch to its destination instead.
  ldur w12,[x9,2]
  cmp w12,3
  b.NE 11f
  add x12,x9,6
  cmp x12,x10
  b.HS 11f
  ldrh w13,[x12]
  cmp w13,OP_Jmp
  b.NE 11f
  ldr x13,[x14,24]
  cbnz x13,11f
  mov x9,x12
  mov w12,OP_JmpIfTrue+OP_JmpIfFalse
  sub w11,w12,w11
  mov x15,2
  str x15,[sp,32]
11:
  str x11,[sp,16]
  ldr x0,[sp,8]
  add x1,JS_TAG,3
  cmp w11,OP_JmpIfTrue
  b.EQ 2f
  eor w0,w0,1
  add x1,JS_TAG,2
2:
  str x0,[sp,8]
  mov w0,JIT_VAL_FLAG_CONST|JIT_VAL_FLAG_BOOL
  bl Ljit_const_acc
  bl Ljit_here
  str x0,[sp,24]
  ldr x0,[sp,8]
  mov w1,0x54000000
  orr w0,w0,w1
  str w0,[J],4
  add x0,x9,2
  bl Ljit_jump_target
  mov x1,x0
  ldr x0,[sp,24]
  bl Ljit_arrive
  ldr x11,[sp,16]
  add x1,JS_TAG,2
  cmp w11,OP_JmpIfTrue
  b.EQ 3f
  add x1,JS_TAG,3
3:
  mov w0,JIT_VAL_FLAG_CONST|JIT_VAL_FLAG_BOOL
  bl Ljit_const_acc
  ldr x9,[sp,32]
  str x9,[CTX,JIT_SKIP]
  ldr x30,[sp],48
  ret
5:
  bl Ljit_allocg
  mov w24,w0
  jit_ins csinc x16,xzr,xzr,EQ
  ldr x1,[sp,8]
  eor w1,w1,1
  orr w0,w0,w1,lsl 12
  str w0,[J],4
  jit_emit add x16,x16,2
  mov w1,w24
  mov w2,0
  mov w3,0
  jit_rrr add x0,x25,x16
  mov w0,JIT_VAL_FLAG_BOOL
  bl Ljit_def_g
  ldr x30,[sp],48
  ret
8:
  ldr x30,[sp],48
  b Ljit_generic_binary

// The generic operator: x1 = left, x0 = right, x2 = token.
// The operands of a join are in consecutive homes.
Ljit_op_Concat:
  stp x30,xzr,[sp,-32]!
  mov w0,1
  bl Ljit_sync
  bl Ljit_save
  ldrsh x1,[BCP]
  jit_ins sub x0,x20,0
  sub w0,w0,w1,lsl 13
  str w0,[J],4
  mov w1,1
  ldrh w2,[BCP,2]
  bl Ljit_imm
  ldurh w2,[BCP,-2]
  sub w2,w2,OP_Concat
  mov w1,2
  bl Ljit_imm
  mov w1,16
  adr x2,Ljoin_values
  bl Ljit_imm
  jit_emit blr x16
  b Ljit_text_end
// Call Linterp_key_place. A miss goes to Ljit_bcold.
// In: w0 = register of the receiver, w1 = register of the key
Ljit_key_place:
  stp x30,x1,[sp,-16]!
  mov w3,w0
  mov w2,0
  mov w1,16
  jit_rrr mov x0,x0
  ldr x3,[sp,8]
  mov w2,0
  mov w1,17
  jit_rrr mov x0,x0
  jit_emit ldr x30,[x22,RT_KEY]
  jit_emit blr x30
  jit_ins b.NE .
  ldr x30,[sp],16
  b Ljit_bcold
// key in object. The frame is the one of Ljit_generic_binary.
Ljit_in:
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_greg
  str x0,[sp,16]
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  str x0,[sp,24]
  bl Ljit_allocg
  mov w24,w0
  bl Ljit_next_stub
  ldr x0,[sp,24]
  ldr x1,[sp,16]
  bl Ljit_key_place
  jit_emit cset x16,CS
  jit_emit add x16,x16,2
  mov w1,w24
  mov w2,0
  mov w3,0
  jit_rrr add x0,x25,x16
  bl Ljit_here
  str x0,[sp,8]
  bl Ljit_cold_begin
  bl Ljit_save
  ldrsh x0,[BCP]
  jit_idx x0
  mov w1,1
  bl Ljit_argslot
  ldr x0,[CTX,JIT_NREGS]
  mov w1,0
  bl Ljit_argslot
  mov w1,16
  adr x2,Lkey_in
  bl Ljit_imm
  jit_emit blr x16
  bl Ljit_restore
  mov w1,w24
  mov w2,0
  mov w3,16
  jit_rrr mov x0,x0
  bl Ljit_here
  ldr x1,[sp,8]
  bl Ljit_fix
  jit_emit b .
  bl Ljit_cold_end
  jit_epoch
  mov w0,JIT_VAL_FLAG_BOOL
  bl Ljit_def_g
  ldr x30,[sp],32
  ret
Ljit_generic_binary:
  str x30,[sp,-32]!
  str xzr,[sp,8]
  ldr x0,[CTX,JIT_TRY]
  cbz x0,2f
  mov w0,1
  bl Ljit_sync
2:
  ldurh w9,[BCP,-2]
  cmp w9,OP_Binary
  b.NE 1f
  ldrh w10,[BCP,2]
  cmp w10,InOp
  b.EQ Ljit_in
  cmp w10,TOK_APPEND
  b.NE Ljit_binary_slow
  b 11f
1:
  cmp w9,OP_Add
  mov w10,OP_AddAny
  ccmp w9,w10,4,NE
  b.NE Ljit_binary_slow
  // For s += a + b, append two Latin-1 cells without a temporary.
  // A miss executes both operators in order with the original prefix.
  ldr x0,[CTX,JIT_END]
  sub x0,x0,BCP
  cmp x0,8
  b.LO 11f
  ldrh w0,[BCP,2]
  cmp w0,OP_Binary
  b.NE 11f
  ldrh w0,[BCP,6]
  cmp w0,TOK_APPEND
  b.NE 11f
  ldr x0,[CTX,JIT_TARGETS]
  ldr x1,[CTX,JIT_POS]
  add x0,x0,x1,lsl 2
  ldr x0,[x0,16]
  cbnz x0,11f
  mov w0,1
  str x0,[CTX,JIT_SKIP]
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_greg
  str x0,[sp,16]
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  str x0,[sp,24]
  ldrsh x0,[BCP,4]
  jit_idx x0
  bl Ljit_greg
  mov w2,w0
  b 16f
11:
  // Guarded charAt and fromCharCode calls produce one Latin-1 cell.
  ldr x0,[CTX,JIT_NREGS]
  add x1,STA,x0,lsl 5
  ldr w1,[x1,STATE_SLOTS+SLOT_VALUE]
  cbz w1,Ljit_binary_check_add
  ldr x2,[CTX,JIT_VALUES]
  add x2,x2,x1,lsl 4
  ldr w2,[x2,JIT_VAL_FLAGS]
  tbnz w2,8,14f
  cmp w9,OP_Binary
  b.NE Ljit_binary_check_add
14:
  str w2,[sp,24]
  bl Ljit_greg
  str x0,[sp,16]
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_greg
  mov w2,w0
  ldurh w9,[BCP,-2]
  cmp w9,OP_Binary
  b.NE 12f
16:
  // A discarded append can keep its prefix open.
  mov w1,0
  mov w3,0
  jit_emit ldr x16,[x22,APPEND_OPEN]
  jit_rrr cmp x0,x16
  jit_emit ccmp x16,0,4,EQ
  bl Ljit_next_stub
  jit_ins b.EQ .
  bl Ljit_bcold
  ldr x9,[CTX,JIT_SKIP]
  ldr w2,[sp,24]
  cbnz x9,17f
  tbnz w2,8,15f
17:
  // Table lookups can return the same Latin-1 cells. Rotate
  // the low bits to the top to check alignment and range together.
  mov w1,17
  adr x2,Lbyte_strings
  mov x3,StrTag
  orr x2,x2,x3
  bl Ljit_imm
  cbz x9,18f
  ldr x2,[sp,24]
  mov w1,23
  mov w3,17
  jit_rrr sub x0,x0,x0
18:
  ldr x2,[sp,16]
  mov w1,17
  mov w3,17
  jit_rrr sub x0,x0,x0
  cbz x9,19f
  jit_emit orr x17,x17,x23
19:
  jit_emit ror x17,x17,CHAR_SHIFT
  jit_emit cmp x17,256
  jit_ins b.HS .
  bl Ljit_bcold
15:
  ldr x2,[sp,16]
  mov w1,0
  mov w3,0
  jit_rrr and x17,x0,0xffffffffffff
  cbz x9,20f
  ldr x2,[sp,24]
  jit_rrr and x21,x0,0xffffffffffff
  output_begin
    interp_append_byte x16,x17,x23,x30,w30,x21,w21,4f,1
    b .+8
4:
  output_end
  jit_ins b .
  bl Ljit_bcold
  bl Ljit_base
  b 31f
20:
  output_begin
    interp_append_byte x16,x17,x23,x30,w30,x21,w21,4f
    b .+8
4:
  output_end
  jit_ins b .
  bl Ljit_bcold
  bl Ljit_base
  b 31f
12:
  // Ordinary addition keeps both inputs immutable. Extend a long rope
  // with the same count and edge flags as Lconcat_pair.
  str x2,[sp,24]
  mov w3,w2
  mov w2,0
  mov w1,16
  jit_rrr mov x0,x0
  ldr x3,[sp,16]
  mov w1,17
  jit_rrr mov x0,x0
  bl Ljit_next_stub
  output_begin
    rope_test x16,x23
    b.NE 4f
    and x23,x16,0x7fffffffffff
    ldr x23,[x23,STR_COUNTS]
    cmp w23,ROPE_MIN
    b.LO 4f
    and x30,x17,0xffffffffffff
    ldur x30,[x30,STR_COUNTS]
    add x23,x23,x30
    tst w23,-POOL_LIMIT
    b.NE 4f
    bic x23,x23,0x2000000000000000
    bic x23,x23,STR_SPAN
    b .+8
4:
  output_end
  jit_ins b .
  bl Ljit_bcold
  mov x9,32
  imm32 x17,KIND_NODE
  bl Ljit_bump_open
  ldp x3,x2,[sp,16]
  jit_ins stp x0,x0,[x16,STR_HEAD+STR_LEFT]
  orr w0,w0,w2
  orr w0,w0,w3,lsl 10
  bl Ljit_heap_store
  jit_emit stp x23,xzr,[x16],STR_HEAD
  jit_emit mov x17,StrTag
  jit_emit orr x16,x16,x17
  jit_emit orr x16,x16,0x800000000000
  b 31f
Ljit_binary_check_add:
  cmp w9,OP_Binary
  b.EQ Ljit_binary_slow
  // The runtime only caches string pairs. Check both identities and the
  // epoch before paying for a full register save on a generic addition.
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_greg
  str x0,[sp,16]
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  mov w2,w0
  mov w1,0
  ldr x3,[sp,16]
  jit_rrr eor x16,x0,x0,lsr 4
  jit_emit and x16,x16,31
  jit_emit mov x17,CONCAT_CACHE
  jit_emit add x17,x22,x17
  jit_emit add x16,x17,x16,lsl 5
  jit_emit ldp x17,x30,[x16]
  jit_ins cmp x0,x17
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  jit_ins ccmp x0,x30,0,EQ
  orr w0,w0,w3,lsl 5
  str w0,[J],4
  jit_emit ldr x17,[x22,MEMBER_EPOCH]
  jit_emit ldp x16,x30,[x16,16]
  jit_emit ccmp x17,x30,0,EQ
  bl Ljit_next_stub
  jit_ins b.NE .
3:
  bl Ljit_bcold
// x16 in the code has the result here. The cold path calls the runtime.
// In: a frame of 32 bytes: x30, the position after the cold path
31:
Ljit_binary_cold:
  bl Ljit_here
  str x0,[sp,8]
  bl Ljit_cold_begin
  // An append uses x21.
  bl Ljit_base
Ljit_binary_slow:
  bl Ljit_save
  ldrsh x0,[BCP]
  jit_idx x0
  mov w1,1
  bl Ljit_argslot
  ldr x0,[CTX,JIT_NREGS]
  mov w1,0
  bl Ljit_argslot
  ldurh w9,[BCP,-2]
  adr x10,Ljit_optoken
  ldrb w2,[x10,x9]
  cmp w9,OP_Binary
  b.NE 1f
  ldrh w2,[BCP,2]
  cmp w2,TOK_APPEND
  b.NE 1f
  jit_emit ldr x16,[x22,APPEND_CALL]
  b 2f
1:
  mov w1,2
  bl Ljit_imm
  jit_emit ldr x16,[x22,BINARY]
2:
  jit_emit blr x16
  ldr x0,[CTX,JIT_SKIP]
  cbz x0,4f
  ldrsh x0,[BCP,4]
  jit_idx x0
  mov w1,1
  bl Ljit_argslot
  jit_emit ldr x16,[x22,APPEND_CALL]
  jit_emit blr x16
4:
Ljit_text_end:
  bl Ljit_restore
  ldr x0,[sp,8]
  cbz x0,3f
  bl Ljit_here
  ldr x1,[sp,8]
  bl Ljit_fix
  jit_emit b .
  bl Ljit_cold_end
3:
  mov w0,0
  bl Ljit_result16
  ldr x30,[sp],32
  ret

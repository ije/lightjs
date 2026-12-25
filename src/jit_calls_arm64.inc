// x0 = callee slot, x1 = expected descriptor. Return a closure for a
// single identity check when the prototype load predicts this target.
Ljit_method_target:
  str x30,[sp,-16]!
  bl Ljit_method_value
  ldr x30,[sp],16
  cbnz x0,Ljit_pin_method
  ret
// Predicted closure in x0, or zero. The caller must guard its identity.
Ljit_method_value:
  mov x2,SLOT_SIZE
  madd x2,x0,x2,STA
  ldr w2,[x2,STATE_SLOTS+SLOT_VALUE]
  cbz w2,9f
  ldr x3,[CTX,JIT_VALUES]
  add x2,x3,x2,lsl 4
  ldr w3,[x2,JIT_VAL_FLAGS]
  tbz w3,6,9f
  ldr x0,[x2,JIT_VAL_BITS]
  ret
9:
  mov x0,0
  ret
// x0 = tagged function. Pin the literal while the code is live so a
// later closure cannot take its address after a method replacement.
Ljit_pin_method:
  mov x2,FnTag
  eor x2,x0,x2
  sub x3,x2,S
  mov x4,SCRIPT_BYTES
  cmp x3,x4
  b.HS 9f
  ldr x3,[x2,8]
  cmp x3,x1
  b.NE 9f
  ldr x3,[x1,ENTRY_PC]
  adr x4,Linterp_enter
  cmp x3,x4
  b.NE 9f
  ldr x3,[CTX,JIT_NDEPS]
  cbz x3,9f
// x0 = tagged function, x3 = number of dependencies. Clobbers x3-x6.
Ljit_pin_function:
  add x4,CTX,0x3000
  add x4,x4,JIT_DEPS-0x3000
  mov x5,0
1:
  add x6,x4,x5,lsl 4
  ldr x6,[x6]
  cmp x6,x0
  b.EQ 2f
  add x5,x5,1
  cmp x5,x3
  b.LO 1b
  cmp x3,JIT_MAX_DEPS
  b.HS 9f
  add x6,x4,x3,lsl 4
  str x0,[x6]
  add x3,x3,1
  str x3,[CTX,JIT_NDEPS]
2:
  ret
9:
  mov x0,0
  ret

// Known bytecode calls can use a register entry or inline a predicate.
Ljit_op_Call:
  ldurh w9,[BCP,-2]
  cmp w9,OP_Call
  b.NE Ljit_call_plain
  ldur x10,[BCP,4]
  cbz x10,Ljit_call_native
  cmn x10,1
  b.EQ Ljit_call_plain
  tbnz x10,63,Ljit_call_native
  ldrh w9,[BCP,2]
  ldr x11,[x10,FNDESC_NPARAMS]
  cmp x9,x11
  b.NE Ljit_call_plain
  ldr w9,[x10,FNDESC_RESUME]
  tbz w9,0,Ljit_call_chars
  // Only numeric leaves can use d24..d31 without a JS frame.
  ldp x9,x11,[STA,STATE_FMAP+24*4]
  ldr x12,[STA,STATE_FMAP+28*4]
  orr x9,x9,x11
  orr x9,x9,x12
  cbnz x9,Ljit_call_plain
  str x30,[sp,-32]!
  bl Ljit_nospec
  cbnz w0,9f
  mov x0,0xff000000
  str x0,[CTX,JIT_FPIN]
  ldrsh x9,[BCP]
  neg x9,x9
  str x9,[sp,8]
  str xzr,[sp,16]
1:
  ldp x0,x1,[sp,8]
  add x0,x0,x1
  bl Ljit_freg
  mov w2,w0
  ldr x9,[sp,16]
  add w1,w9,24
  mov w3,0
  jit_rrr fmov d0,d0
  add x9,x9,1
  str x9,[sp,16]
  ldrh w0,[BCP,2]
  cmp w9,w0
  b.LO 1b
  bl Ljit_check_leaf
  jit_emit ldr w17,[x16,FNDESC_RESUME]
  jit_emit ldr x16,[x16,FNDESC_JIT]
  jit_emit tst w17,1
  jit_ins b.EQ .
  bl Ljit_bcold
  jit_ins cbz x16,.
  bl Ljit_bcold
  // The register entry skips the callee's global undefined check.
  jit_emit tbz w17,1,.+20
  jit_emit ldr x30,[x22,EVAL_BINDINGS]
  jit_ins cbnz x30,.
  bl Ljit_bcold
  jit_emit ldr x30,[x22,SCRIPT_BINDINGS]
  jit_ins cbnz x30,.
  bl Ljit_bcold
  jit_emit and w17,w17,-4
  jit_emit add x16,x16,x17
  jit_emit blr x16
  bl Ljit_cold_begin
  bl Ljit_exit_body
  bl Ljit_cold_end
  bl Ljit_allocf
  mov w24,w0
  mov w1,w24
  mov w2,24
  mov w3,0
  jit_rrr fmov d0,d0
  bl Ljit_def_f
  ldr x30,[sp],32
  ret
9:
  ldr x30,[sp],32
  b Ljit_call_plain

// Both leaf paths guard the evaluated closure and its descriptor.
Ljit_check_leaf:
  str x30,[sp,-16]!
  ldrsh x0,[BCP]
  neg x0,x0
  sub x0,x0,3
  bl Ljit_greg
  mov x2,x0
  bl Ljit_next_stub
  mov w1,16
  mov w3,28
  jit_rrr eor x0,x0,x0
  jit_emit sub x17,x16,x22
  jit_emit cmp x17,x24
  jit_ins b.HS .
  bl Ljit_bcold
  jit_emit ldr x16,[x16,8]
  mov w1,17
  ldur x2,[BCP,4]
  bl Ljit_imm
  jit_emit cmp x16,x17
  jit_ins b.NE .
  bl Ljit_bcold
  ldr x30,[sp],16
  ret

// Inline predicates that compare an argument with a set of characters.
// The call and the string guard share one exit before the call.
Ljit_call_chars:
  cmp x11,1
  b.NE Ljit_call_plain
  ldr x9,[x10,FNDESC_CODE]
  ldr x11,[x10,FNDESC_CODE_END]
  sub x0,x11,x9
  cmp x0,24
  b.LO Ljit_call_plain
  // Skip local initialization and the binding for a named function.
  ldrh w0,[x9]
  cmp w0,OP_Undefs
  b.NE 1f
  ldrsh x0,[x9,2]
  cmn x0,2
  b.NE Ljit_call_plain
  add x9,x9,6
  ldr w0,[x9]
  mov w1,OP_Ldar
  movk w1,FRAME_CALLEE/8,lsl 16
  cmp w0,w1
  b.NE 1f
  ldr w0,[x9,4]
  mov w1,OP_Star
  movk w1,(-2 & 0xffff),lsl 16
  cmp w0,w1
  b.NE Ljit_call_plain
  add x9,x9,8
1:
  ldr x12,[x10,FNDESC_CONSTS]
  mov x13,0
2:
  add x0,x9,10
  cmp x0,x11
  b.HI Ljit_call_plain
  ldrh w0,[x9]
  cmp w0,OP_LdaConst
  b.NE Ljit_call_plain
  ldrh w0,[x9,4]
  cmp w0,OP_TestEqAny
  mov w1,OP_TestSeqAny
  ccmp w0,w1,4,NE
  b.NE Ljit_call_plain
  ldrsh x0,[x9,6]
  cmn x0,1
  b.NE Ljit_call_plain
  ldrh w0,[x9,2]
  ldr x0,[x12,x0,lsl 3]
  mov x1,StrTag
  eor x0,x0,x1
  tst x0,0xffff800000000000
  b.NE Ljit_call_plain
  ldrb w1,[x0]
  cbz w1,Ljit_call_plain
  ldrb w0,[x0,1]
  cbnz w0,Ljit_call_plain
  // One 64-bit mask covers a block of single-byte characters.
  lsr w0,w1,6
  cbz x13,21f
  cmp w14,w0
  b.NE Ljit_call_plain
21:
  mov w14,w0
  mov x0,1
  lsl x0,x0,x1
  orr x13,x13,x0
  ldrh w0,[x9,8]
  cmp w0,OP_Return
  b.EQ 3f
  cmp w0,OP_JmpIfTrue
  b.NE Ljit_call_plain
  add x9,x9,14
  cmp x9,x11
  b.HI Ljit_call_plain
  // Each true edge must skip only the next comparison.
  ldur w0,[x9,-4]
  cmp w0,4
  b.EQ 2b
  b Ljit_call_plain
3:
  stp x30,x13,[sp,-48]!
  str x14,[sp,16]
  bl Ljit_nospec
  cbz w0,4f
  ldr x30,[sp],48
  b Ljit_call_plain
4:
  ldrsh x0,[BCP]
  neg x0,x0
  bl Ljit_greg
  mov w24,w0
  bl Ljit_check_leaf
  jit_emit mov x16,StrTag
  jit_ins eor x16,x0,x16
  orr w0,w0,w24,lsl 5
  str w0,[J],4
  jit_emit tst x16,0xffff800000000000
  jit_ins b.NE .
  bl Ljit_bcold
  bl Ljit_cold_begin
  bl Ljit_exit_body
  bl Ljit_cold_end
  // A second nonzero byte puts a longer string outside the block.
  jit_emit ldrb w17,[x16]
  jit_emit cbz w17,.+8
  jit_emit ldrh w17,[x16]
  mov w1,16
  ldr x2,[sp,8]
  bl Ljit_imm
  jit_emit lsr x16,x16,x17
  jit_emit lsr w17,w17,6
  jit_emit tst x16,1
  ldr w1,[sp,16]
  jit_ins ccmp w17,0,0,NE
  orr w0,w0,w1,lsl 16
  str w0,[J],4
  str xzr,[sp,8]
  add x9,BCP,12
  b Ljit_branch_result

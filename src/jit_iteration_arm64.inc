// The record lives in the frame. Its homes stay the only copy: every step
// updates them in place.
Ljit_op_RecordOpen:
  str x30,[sp,-16]!
  bl Ljit_op_interp
  ldurh w9,[BCP,-2]
  cmp w9,OP_ResourceOpen
  mov x10,4
  csinc x10,x10,xzr,NE
  bl Ljit_new_homes
  ldr x30,[sp],16
  ret
Ljit_op_IterOpen:
  str x30,[sp,-32]!
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  mov w3,w0
  mov w1,16
  mov w2,0
  jit_rrr mov x0,x0
  mov w0,17
  bl Ljit_record
  adr x2,Linterp_jit_iter_open
  bl Ljit_iter_leaf
  bl Ljit_save
  adr x2,Literation_open
  bl Ljit_iter_call
  mov x10,4
  bl Ljit_new_homes
  ldr x30,[sp],32
  ret
Ljit_op_IterClose:
  str x30,[sp,-32]!
  mov w0,17
  bl Ljit_record
  adr x2,Linterp_jit_iter_close
  bl Ljit_iter_leaf
  bl Ljit_save
  // The finally token in the accumulator says if the body threw.
  ldr x0,[CTX,JIT_NREGS]
  mov w1,23
  bl Ljit_argslot
  adr x2,Linterp_iterator_close
  bl Ljit_iter_call
  ldr x30,[sp],32
  ret
Ljit_op_BindRest:
  str x30,[sp,-16]!
  bl Ljit_save
  mov x2,BCP
  bl Ljit_throw_pc
  mov w0,1
  bl Ljit_record
  adr x2,Ldestructure_collect
  mov w1,16
  bl Ljit_imm
  jit_emit blr x16
  bl Ljit_restore
  mov w0,0
  ldr x30,[sp],16
  b Ljit_result16
// The accumulator is the dispatch frame of a derived constructor.
Ljit_op_SuperPrepare:
  mov w1,1
  b 1f
Ljit_op_DerivedThis:
  mov w1,0
1:
  stp x30,x1,[sp,-16]!
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  mov w24,w0
  ldr x1,[sp,8]
  cbz x1,2f
  jit_ins ldr x17,[x0,SELF]
  orr w0,w0,w24,lsl 5
  str w0,[J],4
  jit_emit eor x17,x17,x28
  jit_emit ldr x17,[x17,PROTO]
  b 3f
2:
  jit_ins ldr x17,[x0,RECEIVER]
  orr w0,w0,w24,lsl 5
  str w0,[J],4
  jit_emit str x17,[x20,FRAME_THIS]
3:
  bl Ljit_allocg
  mov w24,w0
  mov w1,w24
  mov w2,0
  mov w3,17
  jit_rrr mov x0,x0
  mov w0,0
  bl Ljit_def_g
  ldr x30,[sp],16
  ret
Ljit_op_SuperCall:
  adr x2,Linterp_jit_super_call
  b Ljit_frame_call
Ljit_op_SpreadAppend:
  adr x2,Linterp_spread_append
  b Ljit_frame_call
Ljit_op_SpreadCall:
  adr x2,Linterp_jit_spread_call
  b Ljit_frame_call
Ljit_op_CreateArguments:
  adr x2,Linterp_jit_arguments
  b Ljit_frame_call
Ljit_op_RestArgs:
  adr x2,Linterp_rest_array
// Call helper x2 with all values in their homes and the registers of up to
// two operands in x9 and x10. Its result is the accumulator.
Ljit_frame_call:
  stp x30,x2,[sp,-16]!
  mov w0,1
  bl Ljit_sync_acc
  mov x2,BCP
  bl Ljit_throw_pc
  ldrsh x2,[BCP]
  mov w1,9
  bl Ljit_imm
  ldurh w0,[BCP,-2]
  cmp w0,OP_SpreadCall
  mov w1,OP_CreateArguments
  ccmp w0,w1,4,NE
  b.NE 1f
  ldrsh x2,[BCP,2]
  mov w1,10
  bl Ljit_imm
1:
  ldr x2,[sp,8]
  mov w1,16
  bl Ljit_imm
  jit_emit blr x16
  jit_emit mov x23,x0
  ldr x30,[sp],16
  b Ljit_resumed

Ljit_op_CopyFields:
  str x30,[sp,-16]!
  mov w0,1
  bl Ljit_sync_acc
  mov x2,BCP
  bl Ljit_throw_pc
  mov w1,1
  mov x2,BCP
  bl Ljit_imm
  mov w1,16
  adr x2,Lcopy_fields
  bl Ljit_imm
  jit_emit mov x0,x23
  jit_emit blr x16
  jit_emit mov x23,x0
  ldr x30,[sp],16
  b Ljit_resumed

// Emit the address of the record that the first operand names.
// In: w0 = output register
// Clobbers: x0-x5 and flags
Ljit_record:
  stp x30,x0,[sp,-16]!
  ldrsh x0,[BCP]
  mvn x0,x0
  bl Ljit_homeoff
  jit_ins add x0,x21,0
  orr w0,w0,w3,lsl 10
  ldr x1,[sp,8]
  orr w0,w0,w1
  str w0,[J],4
  ldr x30,[sp],16
  ret
// Call leaf x2 and start the cold path for NE. [sp,24] of the caller is the
// position after it.
Ljit_iter_leaf:
  stp x30,x2,[sp,-16]!
  bl Ljit_next_stub
  ldr x2,[sp,8]
  mov w1,30
  bl Ljit_imm
  jit_emit blr x30
  jit_ins b.NE .
  bl Ljit_bcold
  bl Ljit_here
  str x0,[sp,40]
  ldr x30,[sp],16
  b Ljit_cold_begin
// Call helper x2 with the record in x1 and end that cold path.
Ljit_iter_call:
  stp x30,x2,[sp,-16]!
  mov x2,BCP
  bl Ljit_throw_pc
  mov w0,1
  bl Ljit_record
  ldr x2,[sp,8]
  mov w1,16
  bl Ljit_imm
  jit_emit blr x16
  bl Ljit_restore
  ldr x0,[sp,40]
  ldr x30,[sp],16
  b Ljit_private_end
// Step a record. An element of a plain array needs no call. x17 is zero
// in the code when the iterator is done.
Ljit_op_BindNext:
Ljit_op_BindSkip:
Ljit_op_IterNext:
  stp x30,x24,[sp,-32]!
  bl Ljit_allocg
  mov w24,w0
  bl Ljit_next_stub
  ldrsh x0,[BCP]
  mvn x0,x0
  bl Ljit_homeoff
  str x3,[sp,16]
  mov w1,w24
  mov w2,21
  add x3,x3,24
  jit_mem ldr x0,[x0]
  jit_ins cbnz x0,.
  orr w0,w0,w24
  bl Ljit_bcold
  mov w1,16
  mov w2,21
  ldr x3,[sp,16]
  add x3,x3,16
  jit_mem ldr x0,[x0]
  mov w1,17
  mov w2,21
  ldr x3,[sp,16]
  jit_mem ldr x0,[x0]
  jit_emit and x16,x16,0xffffffffffff
  jit_emit ldr x30,[x16,ARR_LENGTH]
  jit_emit cmp x17,x30
  jit_ins b.HS .
  bl Ljit_bcold
  jit_emit ldr x30,[x16,ARR_ELEMENTS]
  mov w1,w24
  mov w2,0
  mov w3,0
  jit_rrr ldr x0,[x30,x17,lsl 3]
  jit_array_value
  jit_emit add x17,x17,1
  mov w1,17
  mov w2,21
  ldr x3,[sp,16]
  jit_mem str x0,[x0]
  bl Ljit_here
  str x0,[sp,24]
  bl Ljit_cold_begin
  ldr x3,[sp,16]
  jit_ins add x16,x21,0
  orr w0,w0,w3,lsl 10
  str w0,[J],4
  ldurh w9,[BCP,-2]
  cmp w9,OP_IterNext
  b.NE 3f
  // The end of a plain array.
  output_begin
    ldr x30,[x16,24]
    cbnz x30,1f
    ldr x30,[x16,16]
    and x30,x30,0xffffffffffff
    ldr x17,[x30,ARR_BACKING]
    cbnz x17,1f
    ldr x17,[x16]
    ldr x30,[x30,ARR_LENGTH]
    cmp x17,x30
    b.LO 1f
    mov x17,0
    b .
  1:
  output_end
  bl Ljit_here
  sub x0,x0,4
  ldr x1,[sp,24]
  bl Ljit_fix
3:
  bl Ljit_save
  ldr x3,[sp,16]
  jit_ins add x1,x21,0
  orr w0,w0,w3,lsl 10
  str w0,[J],4
  ldurh w9,[BCP,-2]
  cmp w9,OP_IterNext
  adr x2,Literation_next
  adr x3,Ldestructure_next
  csel x2,x2,x3,EQ
  adr x3,Ldestructure_skip
  cmp w9,OP_BindSkip
  csel x2,x3,x2,EQ
  mov w1,16
  bl Ljit_imm
  jit_emit blr x16
  jit_emit mov x17,x1
  bl Ljit_restore
  mov w1,w24
  mov w2,0
  mov w3,16
  jit_rrr mov x0,x0
  bl Ljit_here
  ldr x1,[sp,24]
  bl Ljit_fix
  jit_emit b .
  bl Ljit_cold_end
  jit_epoch
  mov w0,0
  bl Ljit_def_g
  ldurh w24,[BCP,-2]
  jit_ins cbz x17,.
  mov w9,w0
  cmp w24,OP_IterNext
  b.EQ Ljit_cond_jump
  ldp x30,x24,[sp],32
  ret
Ljit_op_AsyncValue:
  stp x30,x24,[sp,-32]!
  mov w0,1
  bl Ljit_sync_acc
  bl Ljit_try_pc
  jit_emit mov x0,x23
  ldrsh x2,[BCP]
  neg x2,x2
  jit_ins sub x1,x20,0
  orr w0,w0,w2,lsl 13
  str w0,[J],4
  adr x2,Linterp_async_step
  mov w1,16
  bl Ljit_imm
  jit_emit blr x16
  jit_emit mov x23,x0
  jit_emit mov x17,x1
  bl Ljit_resumed
  jit_ins cbz x17,.
  mov w9,w0
  mov w24,OP_AsyncValue
  b Ljit_cond_jump
// Only an async function can wait for the disposal.
Ljit_op_ResourceClose:
  ldr x9,[CTX,JIT_DESC]
  ldr x9,[x9,FLAGS]
  tst x9,GENERATOR
  b.EQ Ljit_op_interp
// The interpreter runs this instruction at its place in the bytecode and
// saves the frame. A resume enters below, with every value in its home.
// Paths that only the interpreter takes, such as a catch, also get here.
Ljit_op_suspend:
  str x30,[sp,-16]!
  // The saved frame needs private closures too.
  mov w0,0
  bl Ljit_sync_acc
  bl Ljit_clear_dead
  mov w1,21
  sub x2,BCP,2
  bl Ljit_imm
  jit_emit ldr x16,[x22,RT_DISPATCH]
  jit_emit br x16
  // The code of a loop has no other entry.
  ldr x9,[CTX,JIT_ENTRY]
  cbnz x9,1f
  mov x0,JIT_MARK_SIZE
  bl Ljit_alloc
  mov x8,x0
  ldurh w9,[BCP,-2]
  adr x10,Lop_length
  ldrb w10,[x10,x9]
  add x10,x10,BCP
  ldr x9,[CTX,JIT_CODE]
  sub x10,x10,x9
  str x10,[x8,JIT_MARK_POS]
  ldr x9,[CTX,JIT_RESUMES]
  str x9,[x8,JIT_MARK_NEXT]
  str x8,[CTX,JIT_RESUMES]
  bl Ljit_here
  str x0,[x8,JIT_MARK_LABEL]
  ldr x10,[CTX,JIT_NREGS]
  cbz x10,2f
  sub x9,x10,1
  bl Ljit_new_slots
2:
  ldr x30,[sp],16
  b Ljit_resumed
1:
  str xzr,[CTX,JIT_LIVE]
  ldr x30,[sp],16
  ret

// Clear the homes that are dead before and after a suspension. The saved
// frame would keep their old values alive.
// In: BCP = operands of the instruction
// Clobbers: x0-x5, x9-x11 and flags
Ljit_clear_dead:
  str x30,[sp,-16]!
  // Dead slots can hold incoming arguments.
  ldr x9,[CTX,JIT_ARGS]
  cbnz x9,9f
  ldr x11,[CTX,JIT_NREGS]
1:
  subs x11,x11,1
  b.MI 9f
  ldr x9,[CTX,JIT_CODE]
  sub x9,BCP,x9
  mov x0,x11
  sub x2,x9,2
  bl Ljit_live_at
  cbnz w0,1b
  ldurh w10,[BCP,-2]
  adr x2,Lop_length
  ldrb w10,[x2,x10]
  mov x0,x11
  add x2,x9,x10
  bl Ljit_live_at
  cbnz w0,1b
  mov x0,x11
  bl Ljit_homeoff
  mov w1,31
  mov w2,21
  jit_mem str x0,[x0]
  b 1b
9:
  ldr x30,[sp],16
  ret

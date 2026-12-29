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
Ljit_op_ForInOpen:
  str x30,[sp,-16]!
  bl Ljit_save
  mov x2,BCP
  bl Ljit_throw_pc
  ldr x0,[CTX,JIT_NREGS]
  mov w1,1
  bl Ljit_argslot
  mov w0,0
  bl Ljit_record
  adr x2,Lfor_in_open
  mov w1,16
  bl Ljit_imm
  jit_emit blr x16
  bl Ljit_restore
  mov x10,4
  bl Ljit_new_homes
  jit_epoch
  ldr x30,[sp],16
  ret
// Read the property that the current key of a for-in loop names in the object of
// that loop. Its layout lists the keys in the order of their slots.
// In: w0 = register of the receiver, w1 = key from Ljit_key_number, w24 = register
//     of the result
// Out: x0 = branch of the code to patch to the end, or zero
// Clobbers: x1-x11 and flags
Ljit_read_enumerated:
  ldr x9,[CTX,JIT_KEYS+8]
  sub w1,w1,64
  cmp BCP,x9
  ccmp w1,31,2,LO
  b.LS 1f
  mov x0,0
  ret
1:
  stp x30,x0,[sp,-32]!
  str x1,[sp,16]
  bl Ljit_keys_record
  jit_emit ldp x17,x30,[x16,FORIN_OBJECT]
  ldr w3,[sp,8]
  mov w1,0
  mov w2,17
  jit_rrr cmp x0,x0
  jit_emit b.NE .+104
  jit_emit and x17,x17,0xffffffffffff
  mov w1,w24
  mov w2,17
  mov w3,OBJ_KIND
  jit_mem ldr x0,[x0]
  mov w1,0
  mov w2,w24
  mov w3,30
  jit_rrr cmp x0,x0
  jit_emit b.NE .+88
  jit_emit ldr x16,[x16,FORIN_CURSOR]
  jit_ins ldr x0,[x16,-8]
  orr w0,w0,w24
  str w0,[J],4
  jit_ins movk x0,StrTag>>48&65535,lsl 48
  orr w0,w0,w24
  str w0,[J],4
  ldr w3,[sp,16]
  mov w1,0
  mov w2,w24
  jit_rrr cmp x0,x0
  jit_emit b.NE .+68
  jit_emit tbnz x30,OUTLINE_KIND_BIT,.+24
  // The slots and the names of a small layout have the same distance.
  jit_emit sub x17,x17,x30
  jit_emit add x17,x17,x16
  jit_emit and x17,x17,0xffffffffffff
  jit_ins ldr x0,[x17,OBJ_HEADER-16]
  orr w0,w0,w24
  str w0,[J],4
  str J,[sp,24]
  jit_emit b .
  // The size and the end of the list give the index of a key in a vector.
  jit_emit and x30,x30,0xffffffffffff
  jit_emit ldr x30,[x30]
  jit_emit add x30,x30,x16
  bl Ljit_keys_record
  jit_emit ldr x16,[x16,FORIN_END]
  jit_emit sub x30,x30,x16
  jit_emit ldr x17,[x17,OBJ_HEADER]
  jit_emit add x17,x17,x30
  jit_emit sub x17,x17,OBJ_HEADER-8
  jit_emit b .-44
  ldr x0,[sp,24]
  ldr x30,[sp],32
  ret
// Emit the address of the record of the innermost for-in loop as x16.
Ljit_keys_record:
  ldr x3,[CTX,JIT_KEYS]
  jit_ins add x16,x21,0
  orr w0,w0,w3,lsl 10
  str w0,[J],4
  ret
// The next key of an object that still has the layout which lends its keys.
Ljit_op_ForIn:
  stp x30,x24,[sp,-32]!
  bl Ljit_allocg
  mov w24,w0
  bl Ljit_next_stub
  mov w0,16
  bl Ljit_record
  jit_emit ldr x17,[x16,FORIN_CURSOR]
  jit_emit ldr x30,[x16,FORIN_END]
  jit_ins mov x0,x25
  orr w0,w0,w24
  str w0,[J],4
  jit_emit cmp x17,x30
  str J,[sp,16]
  jit_emit b.EQ .
  jit_ins ldp x0,x30,[x16,FORIN_OBJECT]
  orr w0,w0,w24
  str w0,[J],4
  mov w1,w24
  mov w2,w24
  mov w3,0
  jit_rrr and x0,x0,0xffffffffffff
  mov w1,w24
  mov w2,w24
  mov w3,OBJ_KIND
  jit_mem ldr x0,[x0]
  jit_ins cmp x30,x0
  orr w0,w0,w24,lsl 16
  str w0,[J],4
  jit_ins b.NE .
  bl Ljit_bcold
  jit_ins ldr x0,[x17],8
  orr w0,w0,w24
  str w0,[J],4
  jit_emit str x17,[x16,FORIN_CURSOR]
  jit_ins movk x0,StrTag>>48&65535,lsl 48
  orr w0,w0,w24
  str w0,[J],4
  ldr x0,[sp,16]
  bl Ljit_patch
  bl Ljit_here
  str x0,[sp,24]
  bl Ljit_cold_begin
  bl Ljit_save
  mov w0,0
  bl Ljit_record
  adr x2,Lfor_in_next
  mov w1,16
  bl Ljit_imm
  jit_emit blr x16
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
  jit_ins cmp x0,x25
  orr w0,w0,w24,lsl 5
  str w0,[J],4
  mov w0,0
  bl Ljit_def_g
  ldrsh x0,[BCP]
  mvn x0,x0
  bl Ljit_homeoff
  ldrsw x9,[BCP,2]
  add x9,BCP,x9,lsl 1
  str x3,[CTX,JIT_KEYS]
  str x9,[CTX,JIT_KEYS+8]
  jit_ins b.EQ .
  mov w9,w0
  mov w24,OP_ForIn
  b Ljit_cond_jump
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
  jit_emit fmov d30,x17
  jit_emit fcvtzu x17,d30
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
  // Adding to the number itself keeps the conversion out of the chain of
  // dependent steps. x17 only has to differ from zero.
  jit_emit add x17,x17,1
  jit_emit fmov d31,1.0
  jit_emit fadd d30,d30,d31
  jit_emit fmov x16,d30
  mov w1,16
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
    ldr d31,[x16]
    fcvtzu x17,d31
    ldr x30,[x30,ARR_LENGTH]
    cmp x17,x30
    b.LO 1f
    mov x17,0
    add x0,x25,2
    b .
  1:
    ldr x17,[x16,8]
    cmp x17,x28
  output_end
  ldr w0,[J,-16]
  orr w0,w0,w24
  str w0,[J,-16]
  bl Ljit_here
  sub x0,x0,12
  ldr x1,[sp,24]
  bl Ljit_fix
  bl Ljit_step_known
  cbnz w0,2f
  // The code has never called a next method. Leave if there is one.
  str J,[sp,16]
  jit_emit b.HS .
  b 3f
2:
  // The code after this step calls a next method that is a function.
  jit_emit b.LO .+16
  mov w1,w24
  mov w2,0
  mov w3,17
  jit_rrr mov x0,x0
  jit_emit mov x17,0
  jit_emit b .
  bl Ljit_here
  sub x0,x0,4
  ldr x1,[sp,24]
  bl Ljit_fix
3:
  bl Ljit_save
  ldrsh x0,[BCP]
  mvn x0,x0
  bl Ljit_homeoff
  jit_ins add x1,x21,0
  orr w0,w0,w3,lsl 10
  str w0,[J],4
  bl Ljit_step_known
  ldurh w9,[BCP,-2]
  cmp w0,0
  adr x2,Literation_next
  adr x3,Literation_step
  csel x2,x2,x3,EQ
  cmp w9,OP_BindNext
  adr x3,Ldestructure_next
  csel x2,x2,x3,NE
  cmp w9,OP_BindSkip
  adr x3,Ldestructure_skip
  csel x2,x2,x3,NE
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
  ldurh w9,[BCP,-2]
  cmp w9,OP_IterNext
  b.NE 4f
  bl Ljit_step_known
  cbnz w0,4f
  ldr x0,[sp,16]
  bl Ljit_patch
  bl Ljit_exit_body
4:
  bl Ljit_cold_end
  jit_epoch
  mov w0,0
  bl Ljit_def_g
  ldurh w24,[BCP,-2]
  jit_ins cbz x17,.
  cmp w24,OP_IterNext
  b.EQ 5f
  ldp x30,x24,[sp],32
  ret
5:
  str x0,[sp,16]
  bl Ljit_step_known
  ldr x9,[sp,16]
  cbz w0,51f
  // An array step keeps the registers that the call of a next method spills.
  add x0,BCP,STEP_JUMP-2
  bl Ljit_jump_target
  ldr x1,[CTX,JIT_TARGETS]
  add x1,x1,x0,lsl 2
  ldr x1,[x1]
  ldr x0,[x1,JIT_MARK_FLAGS]
  orr x0,x0,1<<JIT_MARK_FIRST_BIT
  str x0,[x1,JIT_MARK_FLAGS]
  ldr x9,[sp,16]
  b Ljit_cond_jump
51:
  // Skip the code that calls a next method.
  add x9,BCP,STEP_JUMP-2
  ldrsw x10,[x9],4
  add x10,x9,x10,lsl 1
  sub x9,x9,STEP_END-STEP_JUMP
  adr x11,Lop_length
  mov x13,0
6:
  ldrh w12,[x9],2
  ldrb w12,[x11,x12]
  add x9,x9,x12
  add x13,x13,1
  cmp x9,x10
  b.LO 6b
  str x13,[CTX,JIT_SKIP]
  ldr x9,[sp,16]
  add x0,BCP,STEP_END-2
  b Ljit_cond_jump_at

// Out: w0 = 1 if the code after this IterNext has called a next method
// Clobbers: x1-x3
Ljit_step_known:
  ldr x1,[BCP,STEP_CALL-2]
  cbz x1,Ljit_nospec
  mov w0,1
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

Ljit_op_SaveArgs:
  str x30,[sp,-16]!
  bl Ljit_nospec
  cbnz w0,Ljit_args_slow
  jit_emit ldr x16,[x20,FRAME_ARGC]
  jit_emit cmp x16,2
  mov w0,8
  bl Ljit_guard
  ldrh w2,[BCP]
  jit_ins sub x16,x20,0
  orr w0,w0,w2,lsl 13
  str w0,[J],4
  jit_emit ldp x17,x30,[x20,-16]
  jit_emit stp x17,x30,[x16,-16]
  jit_emit str x16,[x20,FRAME_ARGS]
  ldr x30,[sp],16
  ret
// A site that read past the end. Only other keys need the object.
Ljit_arg_any:
  str x30,[sp,-32]!
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  mov w3,w0
  mov w1,16
  mov w2,0
  jit_rrr mov x0,x0
  bl Ljit_allocg
  mov w24,w0
  bl Ljit_next_stub
  far_addr x2,Linterp_jit_argument
  mov w1,17
  bl Ljit_imm
  jit_emit blr x17
  jit_ins b.NE .
  bl Ljit_bcold
  bl Ljit_here
  str x0,[sp,24]
  bl Ljit_cold_begin
  bl Ljit_save
  ldr x0,[CTX,JIT_NREGS]
  mov w1,0
  bl Ljit_argslot
  far_addr x2,Linterp_jit_argument_property
  bl Ljit_private_call
  ldr x0,[sp,24]
  bl Ljit_private_end
  mov w1,w24
  mov w2,0
  mov w3,16
  jit_rrr mov x0,x0
  mov w0,0
  bl Ljit_def_g
  ldr x30,[sp],32
  ret
Ljit_op_ArgAt:
  str x30,[sp,-16]!
  bl Ljit_nospec
  cbz w0,1f
  ldr x30,[sp],16
  b Ljit_arg_any
1:
  bl Ljit_key_number
  mov w24,w0
  jit_emit ldr x16,[x20,FRAME_ARGC]
  mov w0,w24
  mov w1,16
  bl Ljit_index_reg
  mov w24,w0
  jit_emit ldr x16,[x20,FRAME_ARGS]
  jit_emit cmp x16,x27
  mov w0,2
  bl Ljit_guard
  mov w1,0
  mov w2,0
  mov w3,w24
  jit_rrr sub x16,x16,x0,lsl 3
  bl Ljit_allocg
  mov w24,w0
  mov w1,w0
  mov w2,0
  mov w3,0
  jit_rrr ldur x0,[x16,-8]
  mov w0,0
  bl Ljit_def_g
  ldr x30,[sp],16
  ret
Ljit_args_slow:
  ldr x30,[sp],16
  b Ljit_op_interp
Ljit_op_ArgLength:
  str x30,[sp,-16]!
  bl Ljit_nospec
  cbnz w0,Ljit_args_slow
  jit_emit ldr x16,[x20,FRAME_ARGS]
  jit_emit cmp x16,x27
  mov w0,2
  bl Ljit_guard
  b Ljit_arg_length
Ljit_op_Argument:
  ldrh w9,[BCP]
  cmp w9,31
  b.HI Ljit_op_interp
  str x30,[sp,-16]!
  cbnz w9,1f
Ljit_arg_length:
  bl Ljit_allocg
  mov w24,w0
  jit_ins ldr x0,[x20,FRAME_ARGC]
  orr w0,w0,w24
  str w0,[J],4
  bl Ljit_def_i
  ldr x30,[sp],16
  ret
1:
  bl Ljit_nospec
  cbz w0,2f
  // The count can be too small if no prototype has elements.
  bl Ljit_allocg
  mov w24,w0
  ldrh w9,[BCP]
  neg w9,w9
  and w9,w9,63
  jit_ins ldur x16,[x20,0]
  orr w0,w0,w9,lsl 15
  str w0,[J],4
  jit_emit ldr x17,[x22,INDEXED_PROTO]
  jit_emit ldr x30,[x22,REALM_NEXT]
  jit_emit orr x30,x30,x17
  jit_emit ldr x17,[x20,FRAME_ARGC]
  jit_emit cmp x30,0
  ldrh w9,[BCP]
  jit_ins ccmp x17,0,2,NE
  orr w0,w0,w9,lsl 16
  str w0,[J],4
  mov w0,3
  bl Ljit_guard
  jit_ins cmp x17,0
  ldrh w9,[BCP]
  orr w0,w0,w9,lsl 10
  str w0,[J],4
  mov w1,w24
  mov w2,16
  mov w3,25
  jit_rrr csel x0,x0,x0,HS
  mov w0,0
  bl Ljit_def_g
  ldr x30,[sp],16
  ret
2:
  jit_emit ldr x17,[x20,FRAME_ARGC]
  jit_ins cmp x17,0
  orr w0,w0,w9,lsl 10
  str w0,[J],4
  mov w0,3
  bl Ljit_guard
  bl Ljit_allocg
  mov w24,w0
  ldrh w9,[BCP]
  neg w9,w9
  and w9,w9,63
  jit_ins ldur x0,[x20,0]
  orr w0,w0,w9,lsl 15
  orr w0,w0,w24
  str w0,[J],4
  mov w0,0
  bl Ljit_def_g
  ldr x30,[sp],16
  ret
// Inline an empty method or a straight-line initializer that copies
// arguments into new fields. Any failed guard resumes at apply.
Ljit_op_ApplyArgs:
  str x30,[sp,-64]!
  stp xzr,xzr,[sp,16]
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_method_value
  cbz x0,Ljit_apply_slow
  mov x2,FnTag
  eor x2,x0,x2
  sub x3,x2,S
  mov x4,SCRIPT_BYTES
  cmp x3,x4
  b.HS Ljit_apply_slow
  ldr x1,[x2,8]
  ldr x2,[S,POOL_START]
  cmp x1,x2
  b.HS Ljit_apply_slow
  ldr x2,[x1,ENTRY_PC]
  adr x3,Linterp_enter
  cmp x2,x3
  b.NE Ljit_apply_slow
  // Even an empty generator or async body returns an object.
  ldr x2,[x1,FLAGS]
  tst x2,GENERATOR
  b.NE Ljit_apply_slow
  stp x0,x1,[sp,32]
  ldr x2,[x1,FNDESC_CODE]
  str x2,[sp,48]
  ldr w2,[x2]
  mov w3,OP_LdaUndefined
  movk w3,OP_Return,lsl 16
  cmp w2,w3
  b.EQ 4f
  ldr x2,[x1,FLAGS]
  tst x2,LEXICAL
  b.NE Ljit_apply_slow
  // Leading if (arg === undefined) arg = 0 statements.
1:
  ldp x10,x12,[sp,40]
  ldrh w2,[x12]
  cmp w2,OP_LdaLate
  b.NE 2f
  ldrh w2,[x12,2]
  ldr x3,[x10,FNDESC_CONSTS]
  ldr x3,[x3,x2,lsl 3]
  ldr x2,[x3]
  cbnz x2,Ljit_apply_slow
  ldr x2,[x3,32]
  tst x2,-1-STRICT_FN
  b.NE Ljit_apply_slow
  ldr x4,[x3,16]
  bl Ljit_undefined
  b.NE Ljit_apply_slow
  ldp x10,x12,[sp,40]
  ldrh w2,[x12,4]
  cmp w2,OP_TestSeqAny
  b.NE Ljit_apply_slow
  ldrsh x2,[x12,6]
  mvn x3,x2
  cmp x3,32
  b.HS Ljit_apply_slow
  ldr x4,[x10,FNDESC_NPARAMS]
  cmp x3,x4
  b.HS Ljit_apply_slow
  ldr x4,[x12,8]
  mov x5,OP_JmpIfFalse
  movk x5,4,lsl 16
  movk x5,OP_LdaSmi,lsl 48
  cmp x4,x5
  b.NE Ljit_apply_slow
  ldr w4,[x12,16]
  mov w5,OP_Star
  lsl w5,w5,16
  cmp w4,w5
  ldrsh x4,[x12,20]
  ccmp x4,x2,0,EQ
  b.NE Ljit_apply_slow
  mov x4,1
  ldr x5,[sp,24]
  lsl x4,x4,x3
  orr x5,x5,x4
  str x5,[sp,24]
  add x12,x12,22
  str x12,[sp,48]
  b 1b
2:
  bl Ljit_scan_fields
  cbz x16,Ljit_apply_slow
  cbnz x14,Ljit_apply_slow
  cmp x16,8
  b.HI Ljit_apply_slow
  // Every assignment must share the first transition's prototype guards.
  str x16,[sp,16]
  ldr x0,[x17]
  str x0,[sp,48]
  add x0,x0,6
3:
  sub x16,x16,1
  ldr x1,[x17,x16,lsl 3]
  ldrh w2,[x1]
  cmp w2,OP_Ldar
  b.NE Ljit_apply_slow
  add x1,x1,6
  mov x2,24
31:
  ldr x3,[x0,x2]
  ldr x4,[x1,x2]
  cmp x3,x4
  b.NE Ljit_apply_slow
  add x2,x2,8
  cmp x2,64
  b.LO 31b
  cbnz x16,3b
4:
  ldp x0,x1,[sp,32]
  bl Ljit_pin_method
  cbz x0,Ljit_apply_slow
  str x0,[sp,8]
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  mov w2,w0
  mov w1,0
  mov w3,0
  jit_emit add x17,x25,NativeApply
  jit_rrr cmp x0,x17
  bl Ljit_guard_ne
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_greg
  mov w24,w0
  ldr x2,[sp,8]
  mov w1,16
  bl Ljit_imm
  mov w2,w24
  mov w1,0
  mov w3,0
  jit_rrr cmp x0,x16
  bl Ljit_guard_ne
  jit_emit ldr x17,[x20,FRAME_ARGS]
  jit_emit cmp x17,x27
  mov w0,2
  bl Ljit_guard
  ldr x0,[sp,16]
  cbz x0,8f
  ldr x1,[sp,24]
  cbz x1,51f
  output_begin
    jit_scope
  output_end
  bl Ljit_guard_ne
51:
  bl Ljit_allocg
  mov w24,w0
  jit_emit ldr x16,[x20,FRAME_THIS]
  jit_emit eor x16,x16,x27
  jit_emit sub x17,x16,x22
  jit_emit cmp x17,x24
  mov w0,2
  bl Ljit_guard
  jit_emit ldr x17,[x16,8]
  stp BCP,xzr,[sp,32]
  ldr x2,[sp,48]
  ldur x2,[x2,14]
  bl Ljit_cmp_imm
6:
  ldr x11,[sp,48]
  ldrsh x12,[x11,2]
  add x9,x11,IC_SET+14
  str x9,[sp,48]
  add BCP,x11,6
  mvn x12,x12
  ldr x13,[sp,24]
  lsr x13,x13,x12
  // A missing argument is undefined, including when the retained
  // argument area is shorter than the formal parameter list.
  jit_emit ldr x17,[x20,FRAME_ARGC]
  jit_ins cmp x17,0
  orr w0,w0,w12,lsl 10
  str w0,[J],4
  jit_emit mov x17,x25
  jit_emit b.LS .+12
  jit_emit ldr x17,[x20,FRAME_ARGS]
  add w12,w12,1
  neg w12,w12
  and w12,w12,63
  jit_ins ldur x17,[x17,0]
  orr w0,w0,w12,lsl 15
  str w0,[J],4
  mov w1,w24
  mov w2,17
  mov w3,0
  tbz x13,0,61f
  jit_emit cmp x17,x25
  jit_rrr csel x0,x0,xzr,NE
  b 62f
61:
  jit_ins mov x0,x17
  orr w0,w0,w24
  str w0,[J],4
62:
  ldr x9,[sp,40]
  cbnz x9,63f
  bl Ljit_add_field
  b 64f
63:
  bl Ljit_transition
64:
  ldr x9,[sp,40]
  add x9,x9,1
  str x9,[sp,40]
  ldr x10,[sp,16]
  cmp x9,x10
  b.LO 6b
  ldr BCP,[sp,32]
  jit_epoch
8:
  ldr x30,[sp],64
  b Ljit_op_LdaUndefined
Ljit_apply_slow:
  mov w0,1
  bl Ljit_sync_acc
  bl Ljit_try_pc
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_homeoff
  mov w1,12
  mov w2,21
  jit_mem ldr x0,[x0]
  mov w1,16
  far_addr x2,Linterp_jit_apply
  bl Ljit_imm
  jit_emit blr x16
  ldr x30,[sp],64
  b Ljit_resumed
Ljit_op_Forward:
  str x30,[sp,-16]!
  bl Ljit_try_pc
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  mov w3,w0
  mov w2,0
  mov w1,23
  jit_rrr mov x0,x0
  jit_emit ldr x16,[x22,RT_FORWARD]
  jit_emit blr x16
  ldr x30,[sp],16
  b Ljit_resumed

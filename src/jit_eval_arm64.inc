// Direct eval can declare names in an object of each enclosing function.
// Until it does, the slot of that object is undefined, which costs one test.
// Otherwise a copy of the instruction runs in the interpreter, like in
// Ljit_op_interp, but the machine registers stay on the stack meanwhile.
#define EVAL_LINK     0
#define EVAL_STATE    8
#define EVAL_REGISTER 16   // for the value of a found name
#define EVAL_MODE     24
#define EVAL_REJOIN   32   // where the static access follows
#define EVAL_COPY     40   // address of the copied instruction
#define EVAL_FOUND    48   // position of the branch over the static access
#define EVAL_FRAME    64

Ljit_op_EvalVar:
  ldr x10,[CTX,JIT_DESC]
  ldr x10,[x10,FNDESC_CONSTS]
  ldrh w9,[BCP,2]
  ldr x10,[x10,x9,lsl 3]
  ldr x9,[x10,EVAL_COUNT]
  ldrh w11,[BCP]
  cmn x9,-EVAL_GLOBAL_REF
  b.EQ Ljit_eval_global
  sub w12,w11,EVAL_DECLARE
  cmp w12,EVAL_OWNER-EVAL_DECLARE
  b.LO Ljit_op_interp
  // The object of a with statement can run any code.
  cmp x9,0
  b.LE Ljit_fail
  sub sp,sp,EVAL_FRAME
  stp x30,STA,[sp,EVAL_LINK]
  str x11,[sp,EVAL_MODE]
  bl Ljit_eval_tests
  bl Ljit_allocg
  str x0,[sp,EVAL_REGISTER]
  ldr x11,[sp,EVAL_MODE]
  cmp w11,EVAL_OWNER
  b.NE 1f
  ldr w0,[BCP,4]
  bl Ljit_homeoff
  mov w1,25
  mov w2,21
  jit_mem str x0,[x0]
1:
  bl Ljit_here
  str x0,[sp,EVAL_REJOIN]
  bl Ljit_cold_begin
  bl Ljit_eval_copy
  bl Ljit_eval_rejoin
  ldr x11,[sp,EVAL_MODE]
  cmp w11,EVAL_OWNER
  b.EQ Ljit_eval_owner
  bl Ljit_eval_jump
  bl Ljit_cold_end
  // The other edge has the value of the dynamic binding.
  mov x0,STA
  bl Ljit_state_copy
  mov STA,x0
  ldr x11,[sp,EVAL_MODE]
  jit_eval_loads w11,2f
  b 3f
2:
  ldr w24,[sp,EVAL_REGISTER]
  mov w0,0
  bl Ljit_def_g
3:
  add x0,BCP,4
  bl Ljit_jump_target
  mov x1,x0
  ldr x0,[sp,EVAL_FOUND]
  bl Ljit_arrive
  b 9f
Ljit_eval_owner:
  bl Ljit_cold_end
  ldr w9,[BCP,4]
  mov x10,1
  bl Ljit_new_slots
9:
  ldp x30,STA,[sp,EVAL_LINK]
  add sp,sp,EVAL_FRAME
  ret

// A strict assignment to a name without a declaration only checks that the
// global object has it.
// In: w11 = mode
Ljit_eval_global:
  str x30,[sp,-16]!
  str x11,[sp,8]
  bl Ljit_op_interp
  ldr x11,[sp,8]
  cmp w11,EVAL_OWNER
  b.NE 1f
  ldr w9,[BCP,4]
  mov x10,1
  bl Ljit_new_slots
1:
  ldr x30,[sp],16
  ret

// Branch to the next cold stub if one of the objects exists.
// In:  x10 = record, w11 = mode
// Clobbers: x0-x17 and flags
Ljit_eval_tests:
  stp x30,x24,[sp,-32]!
  str x10,[sp,16]
  subs w0,w11,EVAL_THROUGH
  b.LO 1f
  // The owner is known since the start of the assignment.
  and w0,w0,EVAL_THROUGH_LOAD-1
  bl Ljit_greg
  str w0,[sp,24]
  bl Ljit_next_stub
  ldr w2,[sp,24]
  mov w1,0
  mov w3,0
  jit_rrr cmp x0,x25
  jit_ins b.NE .
  bl Ljit_bcold
  b 9f
1:
  bl Ljit_next_stub
  mov x24,0
2:
  ldr x10,[sp,16]
  add x9,x10,x24,lsl 3
  ldp w9,w3,[x9,EVAL_OBJECTS]
  cmp w3,4094
  b.HI Ljit_fail
  jit_emit ldr x16,[x20]
3:
  cbz w9,4f
  jit_emit ldr x16,[x16]
  sub w9,w9,1
  b 3b
4:
  add w3,w3,1
  lsl w3,w3,3
  mov w1,16
  mov w2,16
  jit_mem ldr x0,[x0]
  jit_emit cmp x16,x25
  jit_ins b.NE .
  bl Ljit_bcold
  add x24,x24,1
  ldr x10,[sp,16]
  ldr x9,[x10,EVAL_COUNT]
  cmp x24,x9
  b.LO 2b
9:
  ldp x30,x24,[sp],32
  ret

// Save the registers and let the interpreter run a copy of the instruction.
// Clobbers: x0-x17 and flags
Ljit_eval_copy:
  str x30,[sp,-16]!
  bl Ljit_save
  ldrh w11,[BCP]
  jit_eval_loads w11,1f
  cmp w11,EVAL_OWNER
  b.EQ 1f
  ldr x0,[CTX,JIT_NREGS]
  mov w1,23
  bl Ljit_argslot
1:
  ldrh w11,[BCP]
  subs w0,w11,EVAL_THROUGH
  b.LO 2f
  // The interpreter reads the owner in its home.
  and w0,w0,EVAL_THROUGH_LOAD-1
  mov w1,16
  bl Ljit_argslot
  ldrh w11,[BCP]
  sub w0,w11,EVAL_THROUGH
  and w0,w0,EVAL_THROUGH_LOAD-1
  bl Ljit_homeoff
  mov w1,16
  mov w2,21
  jit_mem str x0,[x0]
2:
  jit_emit adr x21,.+12
  jit_emit ldr x16,[x22,RT_DISPATCH]
  jit_emit br x16
  str J,[sp,16+EVAL_COPY]
  mov w9,OP_EvalVar
  strh w9,[J]
  ldr x9,[BCP]
  stur x9,[J,2]
  mov w9,OP_JitResume
  strh w9,[J,10]
  add J,J,12
  ldr x30,[sp],16
  ret

// Go on with the static access.
Ljit_eval_rejoin:
  str x30,[sp,-16]!
  bl Ljit_base
  bl Ljit_restore
  bl Ljit_here
  ldr x1,[sp,16+EVAL_REJOIN]
  bl Ljit_fix
  mov w0,0x14000000
  str w0,[J],4
  ldr x30,[sp],16
  ret

// The copy jumps here after it has found the name. Skip the static access.
Ljit_eval_jump:
  str x30,[sp,-16]!
  ldr x9,[sp,16+EVAL_COPY]
  sub x10,J,x9
  sub x10,x10,10
  lsr x10,x10,1
  stur w10,[x9,6]
  mov w9,OP_JitResume
  str w9,[J],4
  jit_emit mov x0,x23
  bl Ljit_base
  bl Ljit_restore
  ldr w1,[sp,16+EVAL_REGISTER]
  mov w2,0
  mov w3,16
  jit_rrr mov x0,x0
  bl Ljit_here
  str x0,[sp,16+EVAL_FOUND]
  mov w0,0x14000000
  str w0,[J],4
  ldr x30,[sp],16
  ret

Ljit_call_plain:
  str x30,[sp,-64]!
Ljit_call_target:
  ldur x10,[BCP,4]
  cbz x10,Ljit_call_generic
  cmn x10,1
  b.EQ 9f
  tbnz x10,63,Ljit_call_generic
  b 10f
9:
  ldurh w9,[BCP,-2]
  cmp w9,OP_Call
  b.NE Ljit_call_generic
  mov x10,0
  b 11f
10:
  ldrh w11,[BCP,2]
  ldr x12,[x10,FNDESC_FRAME]
  ldr x13,[x10,FNDESC_NPARAMS]
  cmp x12,4000
  b.HS Ljit_call_generic
  cmp x12,x11,lsl 3
  b.LO Ljit_call_generic
  cmp x13,30
  b.HI Ljit_call_generic
11:
  str x10,[sp,16]
  bl Ljit_next_stub
  ldr x9,[CTX,JIT_NEWFIX]
  ldr x2,[sp,16]
  mov w24,0
  cbnz x9,12f
  // Keep the callee register across sync unless setting up the call
  // would overwrite it. x10 holds argc and x11 the new frame.
  mov w5,-1
  ldurh w9,[BCP,-2]
  cmp w9,OP_Call
  b.NE 131f
  ldrsh x9,[BCP]
  neg x9,x9
  str x9,[sp,8]
  bl Ljit_tail_site
  cbnz w0,131f
  sub x9,x9,3
  add x8,STA,STATE_SLOTS
  add x8,x8,x9,lsl 5
  ldr w0,[x8,SLOT_VALUE]
  cbz w0,131f
  mov w2,0
  bl Ljit_locate
  cbnz w4,130f
  sub w9,w5,10
  cmp w9,1
  b.LS 130f
  // A plain call can write this and the callee in pairs with the
  // context and arguments slots. A miss needs the original receiver.
  cbz x10,131f
  ldr w9,[x10,FNDESC_RESUME]
  tbnz w9,1,131f
  ldr w9,[x8,SLOT_SIZE+SLOT_VALUE]
  cbz w9,131f
  ldr x3,[CTX,JIT_VALUES]
  add x3,x3,x9,lsl 4
  ldr w4,[x3,JIT_VAL_FLAGS]
  tbz w4,0,131f
  ldr x4,[x3,JIT_VAL_BITS]
  cmp x4,JS_TAG
  b.NE 131f
  mov w24,1
  str wzr,[x8,SLOT_VALUE]
  str wzr,[x8,SLOT_SIZE+SLOT_VALUE]
  b 131f
130:
  mov w5,-1
131:
  str w5,[sp,24]
  bl Ljit_new_frame
  bl Ljit_tail_check
  ldr w5,[sp,24]
  tbnz w5,31,13f
  cbz w24,132f
  // The call setup overwrites the registers from x10.
  cmp w5,10
  b.LO 134f
  mov w3,w5
  mov w1,12
  mov w2,0
  jit_rrr mov x0,x0
  mov w5,12
134:
  str w5,[sp,24]
  bl Ljit_cold_begin
  jit_ins stp x25,x0,[x11,FRAME_THIS]
  ldr w5,[sp,24]
  orr w0,w0,w5,lsl 10
  str w0,[J],4
  bl Ljit_cold_end
  ldr w5,[sp,24]
  b 16f
13:
  mov w5,12
  jit_emit ldr x12,[x11,FRAME_CALLEE]
132:
  str w5,[sp,24]
  ldr x1,[sp,16]
  cbz x1,16f
  ldr x0,[sp,8]
  sub x0,x0,3
  bl Ljit_method_target
  ldr w5,[sp,24]
  cbz x0,16f
  and x2,x0,0xffffffffffff
  jit_ins eor x13,x0,x28
  orr w0,w0,w5,lsl 5
  str w0,[J],4
  mov w1,30
  bl Ljit_imm
  jit_emit cmp x13,x30
  jit_ins b.NE .
  bl Ljit_bcold
  mov w1,14
  ldr x2,[sp,16]
  bl Ljit_imm
  b 17f
16:
  ldr x2,[sp,16]
  cbnz x2,161f
  jit_ins eor x13,x0,x28
  orr w0,w0,w5,lsl 5
  str w0,[J],4
  jit_emit sub x14,x13,x22
  jit_emit cmp x14,x24
  jit_ins b.HS .
  bl Ljit_bcold
  jit_emit ldr x14,[x13,8]
  bl Ljit_dynamic_frame
  b Ljit_call_enter_frame
161:
  bl Ljit_known_callee
  b 17f
// Emit a miss unless a register holds a closure of a known function. Only
// functions have the highest tag, and all of them, also those of another realm
// and proxies, have a word for the descriptor.
// In: w5 = register, x2 = descriptor. The code gets x13 = closure and x14 = x2.
// Clobbers: x0-x5. The code clobbers x30 and flags.
Ljit_known_callee:
  stp x30,x2,[sp,-16]!
  jit_ins subs x13,x0,x28
  orr w0,w0,w5,lsl 5
  str w0,[J],4
  jit_ins b.LO .
  bl Ljit_bcold
  jit_emit ldr x14,[x13,8]
  mov w1,30
  ldr x2,[sp,8]
  bl Ljit_imm
  jit_emit cmp x14,x30
  jit_ins b.NE .
  bl Ljit_bcold
  ldr x30,[sp],16
  ret
// Out: w0 = 1 if only a Return follows the call at BCP in a function whose
// frame can be replaced
// Clobbers: x1, x2, x15-x17, flags
Ljit_tail_site:
  ldurh w0,[BCP,-2]
  cmp w0,OP_Call
  b.NE 9f
  ldr x0,[CTX,JIT_DESC]
  add x1,BCP,CALL_OPERANDS
// In: x0 = descriptor, x1 = instruction after a call
Ljit_only_return:
  ldr x2,[x0,FNDESC_CONSTS]
  mov x0,x30
  bl Linterp_tail_site
  mov x30,x0
  cset w0,EQ
  ret
9:
  mov w0,0
  ret
// After Ljit_new_frame: replace the frame if the stack is deep.
Ljit_tail_check:
  stp x30,x0,[sp,-16]!
  bl Ljit_tail_site
  cbz w0,9f
  jit_emit add x16,sp,TAIL_SPACE
  jit_emit cmp x16,x29
  bl Ljit_here
  str x0,[sp,8]
  jit_emit b.LO .
  bl Ljit_cold_begin
  bl Ljit_here
  mov x1,x0
  ldr x0,[sp,8]
  bl Ljit_fix
  add x2,BCP,CALL_OPERANDS
  mov w1,21
  bl Ljit_imm
  jit_emit ldr x16,[x22,RT_TAIL]
  jit_emit br x16
  bl Ljit_cold_end
9:
  ldp x30,x0,[sp],16
  ret
// Optimized code has no replaceable frames. If the region has a tail call,
// start in the baseline or the interpreter when the stack is deep.
// Clobbers: x0-x5, x16, x17, flags
Ljit_deep_start:
  str x30,[sp,-16]!
  ldp x3,x4,[CTX,JIT_CODE]
  ldr x1,[CTX,JIT_ENTRY]
  add x3,x3,x1
1:
  cmp x3,x4
  b.HS 9f
  ldrh w5,[x3]
  cmp w5,OP_Call
  b.NE 2f
  ldr x0,[CTX,JIT_DESC]
  add x1,x3,CALL_OPERANDS+2
  bl Ljit_only_return
  cbnz w0,3f
2:
  far_addr x1,Lop_length
  ldrb w5,[x1,x5]
  add x3,x3,x5
  add x3,x3,2
  b 1b
3:
  jit_emit add x16,sp,TAIL_SPACE
  jit_emit cmp x16,x29
  str J,[sp,8]
  jit_emit b.HS .
  ldr w1,[CTX,JIT_ENTRY]
  jit_ins mov x21,0
  ubfx w2,w1,0,16
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  jit_ins movk x21,0,lsl 16
  lsr w2,w1,16
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  bl Ljit_word
  jit_emit ldr x17,[x22,RT_DEEP]
  jit_emit br x17
  ldr x0,[sp,8]
  bl Ljit_patch
9:
  ldr x30,[sp],16
  ret
// Any local bytecode closure of the right arity can run directly.
Ljit_dynamic_frame:
  str x30,[sp,-16]!
  jit_emit ldr x0,[x11,FRAME_THIS]
  ldr x9,[CTX,JIT_NEWFIX]
  cbnz x9,1f
  jit_emit ldr x15,[x14,ENTRY_PC]
  mov w1,16
  adr x2,Linterp_enter
  bl Ljit_imm
  jit_emit cmp x15,x16
  jit_ins b.NE .
  bl Ljit_bcold
1:
  jit_emit ldp x17,x12,[x14,FNDESC_FRAME]
  jit_emit cmp x0,x26
  jit_emit ccmp x10,x12,0,HS
  jit_ins b.NE .
  bl Ljit_bcold
  jit_emit ldr x15,[x13,32]
  jit_emit str x15,[x11,FRAME_CONTEXT]
  jit_emit sub x21,x11,x17
  ldr x30,[sp],16
  ret
12:
  mov w1,30
  bl Ljit_imm
  jit_emit cmp x14,x30
  mov w0,0x54000000
  add w0,w0,1
  bl Ljit_bcold
17:
  // A constructor has already allocated this.
  ldr x9,[CTX,JIT_NEWFIX]
  cbnz x9,3f
  cbnz w24,3f
  // A sloppy function gets an object as this.
  ldr x10,[sp,16]
  ldr x9,[x10,FLAGS]
  tbnz x9,14,3f
  ldr x9,[sp,8]
  subs x9,x9,2
  b.LT 1f
  mov x1,SLOT_SIZE
  madd x1,x9,x1,STA
  ldr w0,[x1,STATE_SLOTS+SLOT_VALUE]
  cbz w0,1f
  // An object whose kind was checked stays as it is.
  ldr w6,[x1,STATE_SLOTS+SLOT_KEPOCH]
  ldr w7,[STA,STATE_EPOCH]
  cmp w6,w7
  b.EQ 3f
  ldr x3,[CTX,JIT_VALUES]
  add x3,x3,x0,lsl 4
  ldr w4,[x3,JIT_VAL_FLAGS]
  tbz w4,0,1f
  ldr x5,[x3,JIT_VAL_BITS]
  cmp x5,JS_TAG
  b.EQ 2f
1:
  jit_emit ldr x0,[x11,FRAME_THIS]
  jit_emit cmp x0,x26
  jit_emit b.HS .+24
  jit_emit sub x1,x0,x25
  jit_emit cmp x1,1
  mov w0,0x54000000
  add w0,w0,8
  bl Ljit_bcold
2:
  jit_emit ldr x0,[x22,ROOT_ENV+RECEIVER]
  jit_emit str x0,[x11,FRAME_THIS]
3:
  // Missing arguments are undefined. Ljit_enter_fit writes them.
  ldr x10,[sp,16]
  ldrh w11,[BCP,2]
  ldr x13,[x10,FNDESC_NPARAMS]
  orr x11,x11,x13,lsl 32
  str x11,[CTX,JIT_FILL]
  ldr x12,[x10,FNDESC_FRAME]
  jit_ins sub x21,x11,0
  orr w0,w0,w12,lsl 10
  str w0,[J],4
  ldr w11,[x10,FNDESC_RESUME]
  and w1,w11,3
  cmp w1,2
  b.NE 51f
  cmp w11,4096
  b.HS 51f
  ldrh w2,[BCP,2]
  cmp x13,x2
  b.NE 51f
  // A recompiled or retired leaf must still take its current entry.
  jit_emit ldr w17,[x14,FNDESC_RESUME]
  jit_ins cmp w17,0
  orr w0,w0,w11,lsl 10
  str w0,[J],4
  jit_ins b.NE .
  bl Ljit_bcold
  jit_emit ldr x16,[x14,FNDESC_JIT]
  jit_ins cbz x16,.
  bl Ljit_bcold
  and w11,w11,-4
  jit_ins add x16,x16,0
  orr w0,w0,w11,lsl 10
  str w0,[J],4
  jit_emit blr x16
  bl Ljit_here
  bl Ljit_cold_call
  b 21f
51:
  jit_emit ldr x15,[x13,32]
  cbz w24,53f
  ldr x9,[x10,FLAGS]
  tbnz x9,14,52f
  jit_emit ldr x17,[x22,ROOT_ENV+RECEIVER]
  jit_emit stp x15,x17,[x11,FRAME_CONTEXT]
  b 54f
52:
  jit_emit stp x15,x25,[x11,FRAME_CONTEXT]
54:
  ldr w5,[sp,24]
  jit_ins stp x0,xzr,[x11,FRAME_CALLEE]
  orr w0,w0,w5
  str w0,[J],4
  bl Ljit_enter_ready
  b 21f
53:
  jit_emit str x15,[x11,FRAME_CONTEXT]
Ljit_call_enter_frame:
  bl Ljit_enter_frame
  b 21f
// Load the entry that runs any callee.
Ljit_call_entry:
  ldr x9,[CTX,JIT_NEWFIX]
  cbnz x9,Ljit_construct_entry
  jit_emit ldr x16,[x22,RT_CALL]
  ret
Ljit_cold_call:
  stp x30,x0,[sp,-16]!
  bl Ljit_cold_begin
  bl Ljit_call_entry
  jit_emit blr x16
  bl Ljit_here
  ldr x1,[sp,8]
  bl Ljit_fix
  mov w0,0x14000000
  str w0,[J],4
  ldr x30,[sp],16
  b Ljit_cold_end
Ljit_enter_frame:
  jit_emit str xzr,[x11,FRAME_ARGS]
Ljit_enter_ready:
  str x30,[sp,-16]!
  // The generic call tells an interrupt from a deep stack.
  jit_emit ldr x17,[x22,CALL_LIMIT]
  jit_emit cmp x21,x17
  mov w0,0x54000000
  add w0,w0,3
  bl Ljit_bcold
  b 1f
Ljit_enter_fit:
  str x30,[sp,-16]!
1:
  jit_emit ldp x16,x30,[x14,FNDESC_JIT]
  jit_emit stp x10,x21,[x11,FRAME_ARGC]
  jit_emit str x30,[x11,FRAME_CONSTS]
  jit_emit mov sp,x21
  // Write missing arguments when they are above sp.
  ldr x1,[CTX,JIT_FILL]
  lsr x2,x1,32
  str xzr,[CTX,JIT_FILL]
2:
  cmp w1,w2
  b.HS 3f
  mvn w3,w1
  ubfiz w3,w3,15,6
  jit_ins stur x25,[x11,0]
  orr w0,w0,w3
  str w0,[J],4
  add w1,w1,1
  b 2b
3:
  // Any other callee takes the generic call and comes back after it.
  bl Ljit_here
  add x0,x0,24
  bl Ljit_cold_call
  bl Ljit_next_stub
  jit_emit adr x9,.+25
  jit_emit stp x9,x20,[x11,FRAME_RETURN]
  jit_emit mov x20,x11
  jit_emit str x20,[x22,INTERP_TOP]
  jit_ins cbz x16,.
  bl Ljit_bcold
  jit_emit blr x16
  // A function without machine code starts in the interpreter.
  bl Ljit_cold_begin
  jit_emit ldr x16,[x22,RT_ENTER]
  jit_emit br x16
  bl Ljit_cold_end
  ldr x30,[sp],16
  ret
// Call the direct entry of a built-in function that the site has learned.
// In: x0 = function, w1 = 1 if the callee is a constant. The code has the frame in x11 and
//   the count of arguments in x10, and gets the result as from Ljit_call_entry.
// Clobbers: x0-x6, x13 and flags
Ljit_native_call:
  stp x30,x0,[sp,-32]!
  str x1,[sp,16]
  bl Ljit_next_stub
  ldp x0,x1,[sp,8]
  cbnz x1,1f
  sub x2,x0,JS_TAG
  jit_emit ldr x12,[x11,FRAME_CALLEE]
  jit_ins add x16,x25,0
  orr w0,w0,w2,lsl 10
  str w0,[J],4
  jit_emit cmp x12,x16
  jit_ins b.NE .
  bl Ljit_bcold
1:
  ldr x2,[sp,8]
  sub x2,x2,JS_TAG
  mov w1,2
  bl Ljit_imm
  ldr x2,[sp,8]
  sub x2,x2,JS_TAG
  far_addr x13,Lnative_direct
  ldrsw x2,[x13,x2,lsl 2]
  add x2,x2,x13
  mov w1,16
  bl Ljit_imm
  // The odd return pc of machine code, see Linterp_return_jit
  jit_emit adr x21,.+9
  jit_emit blr x16
  ldr x1,[sp,16]
  cbnz x1,2f
  bl Ljit_here
  bl Ljit_cold_call
2:
  ldr x30,[sp],32
  ret
Ljit_call_generic:
  ldr x9,[CTX,JIT_NEWFIX]
  cbnz x9,201f
  ldrsh x0,[BCP]
  neg x0,x0
  sub x0,x0,3
  bl Ljit_const
  ldur x9,[BCP,4]
  cmp x0,x9
  cset w24,EQ
  bl Ljit_new_frame
  bl Ljit_tail_check
  ldur x9,[BCP,4]
  add x0,JS_TAG,ArrayMethods+25
  cmp x9,x0
  b.NE 203f
  ldurh w0,[BCP,-2]
  cmp w0,OP_Call
  b.NE 203f
  ldrh w0,[BCP,2]
  cmp w0,2
  b.LO 203f
  ldr x0,[CTX,JIT_NREGS]
  ldr x1,[CTX,JIT_CODE]
  sub x2,BCP,x1
  add x2,x2,12
  bl Ljit_live_at
  cbnz w0,203f
  mov w1,16
  adr x2,Linterp_splice
  bl Ljit_imm
  b 202f
203:
  ldurh w0,[BCP,-2]
  cmp w0,OP_Call
  b.NE 201f
  ldur x0,[BCP,4]
  sub x1,x0,JS_TAG
  cmp x1,NATIVE_COUNT
  b.HS 201f
  mov w1,w24
  bl Ljit_native_call
  b 21f
201:
  bl Ljit_call_entry
202:
  jit_emit blr x16
21:
  ldr x0,[CTX,JIT_NEWFIX]
  cbz x0,22f
  str xzr,[CTX,JIT_NEWFIX]
  bl Ljit_patch
22:
Ljit_call_done:
  // In return f(...), the result is already in the return register.
  ldurh w0,[BCP,-2]
  cmp w0,OP_Call
  b.NE 3f
  ldrh w0,[BCP,12]
  cmp w0,OP_Return
  b.NE 3f
  ldr x30,[sp],64
  b Ljit_return_acc
3:
  bl Ljit_forget_frame
  ldr x30,[sp],64
  b Ljit_resumed
// The callee owns its frame: the registers there hold nothing now.
// In: BCP = operands, the first is the frame
// Clobbers: x9-x11 and flags
Ljit_forget_frame:
  ldrsh x9,[BCP]
  mvn x9,x9
  subs x9,x9,FRAME_BCP/8
  csel x9,xzr,x9,LT
  ldr x10,[CTX,JIT_NREGS]
  mov x11,SLOT_SIZE
  madd x11,x9,x11,STA
  add x11,x11,STATE_SLOTS
1:
  cmp x9,x10
  b.HS 2f
  str xzr,[x11,SLOT_VALUE]
  add x11,x11,SLOT_SIZE
  add x9,x9,1
  b 1b
2:
  ret

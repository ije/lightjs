// From machine code: like Linterp_jit_call for a closure that can run in the
// frame x11. This may be a class.
Linterp_jit_construct:
  orr PC,x30,1
  ldr x12,[x11,FRAME_CALLEE]
  eor x13,x12,FUNCTION_TAG
  ldr x14,[x13,8]
  b Linterp_call

// From machine code: x11 = callee frame, x10 = argc. The result comes
// back in the accumulator.
Linterp_jit_call:
  orr PC,x30,1
  ldr x12,[x11,FRAME_CALLEE]
Linterp_call_target:
  eor x13,x12,FUNCTION_TAG
  sub x14,x13,S
  cmp x14,x24
  b.HS Linterp_call_generic
  ldr x14,[x13,8]
  ldr x15,[x14,ENTRY_PC]
  adr x16,Linterp_enter
  cmp x15,x16
  b.NE Linterp_call_bound
// x11 = callee frame, x10 = argc, x13 = closure, x14 = descriptor.
Linterp_call:
  stp PC,K,[x11,FRAME_RETURN]
Linterp_call_body:
  ldr x15,[x13,32]
  ldp x17,x16,[x14,FNDESC_FRAME]
  str x15,[x11,FRAME_CONTEXT]
  str x10,[x11,FRAME_ARGC]
  str xzr,[x11,FRAME_ARGS]
  // The exact arguments of a method fit the declared frame.
  ldr x0,[x11,FRAME_THIS]
  cmp x0,ARRAY_TAG
  ccmp x10,x16,0,HS
  b.NE Linterp_call_adjust
Linterp_call_ready:
  sub x0,x11,x17
  add x1,x0,TAIL_SPACE
  cmp x1,BP
  b.LO Linterp_call_deep
Linterp_call_fits:
  ldr w1,[S,INTERRUPT]
  cbnz w1,Linterp_stop
  ldr x15,[x14,FNDESC_CONSTS]
  stp x0,x15,[x11,FRAME_SP]
  mov sp,x0
  mov K,x11
  str K,[S,INTERP_TOP]
// From machine code: the frame K of the function x14 is ready.
Linterp_jit_enter:
  ldr x9,[x14,FNDESC_JIT]
  ldr w1,[S,DEBUG_ARMED]
  cbz x9,1f
  cbnz w1,3f
  ldr x10,[x14,FNDESC_FRAME]
  sub PC,K,x10
  br x9
1:
  ldr PC,[x14,FNDESC_CODE]
  ldr w10,[x14,FNDESC_COUNTER]
  subs w10,w10,1
  str w10,[x14,FNDESC_COUNTER]
  b.EQ Linterp_tier
  interp_next
3:
  ldr PC,[x14,FNDESC_CODE]
  interp_next
// The new frame x11 ends below TAIL_SPACE, at x0. Move it over the frame of
// a strict caller that only returns the result.
Linterp_call_deep:
  add x1,x0,STACK_BUDGET
  cmp x1,BP
  b.LO Linterp_overflow
  ldp x9,x1,[x11,FRAME_RETURN]
  cbz x9,Linterp_call_fits
  tbnz x9,0,Linterp_call_fits
  // A frame that was moved has the caller of K.
  cmp x1,K
  b.NE Linterp_call_fits
  ldr x1,[K,FRAME_RETURN]
  cbz x1,Linterp_call_fits
  ldr x2,[K,FRAME_CONSTS]
  mov x1,x9
  bl Linterp_tail_site
  b.NE Linterp_call_fits
  // Code of a direct eval has the callee of its caller.
  ldr x12,[x11,FRAME_CALLEE]
  eor x13,x12,FUNCTION_TAG
  ldr x1,[x13,8]
  cmp x1,x14
  b.NE Linterp_call_fits
  ldr x10,[x11,FRAME_ARGC]
  b Linterp_tail_call
// Test if a call is in tail position: strict code, only a Return follows
// and no handler of the function covers it.
// In: x1 = instruction after the call, x2 = constants of its code
// Out: Z = 1 if the frame of the function can be replaced
// Clobbers: x1, x2, x15-x17, flags
Linterp_tail_site:
  ldr x16,[x2,CODE_HDR_DESC]
  ldr x16,[x16,FLAGS]
  eor x16,x16,RETURNS_CALL
  tst x16,RETURNS_CALL
  b.NE 9f
  ldp x16,x15,[x2,CODE_HDR_CODE]
  sub x2,x1,x16
1:
  ldrh w16,[x1]
  cmp w16,OP_Jmp
  b.NE 2f
  ldursw x16,[x1,2]
  add x1,x1,x16,lsl 1
  add x1,x1,6
  b 1b
2:
  cmp w16,OP_Return
  b.NE 9f
  cbz x15,9f
3:
  ldp w16,w17,[x15,RANGE_START]
  cmn w16,1
  b.EQ 9f
  add x15,x15,RANGE_SIZE
  cmp x2,x16
  b.LS 3b
  cmp x2,x17
  b.HI 3b
  // A handler covers the call: Z = 0.
  cmp sp,0
9:
  ret
// Optimized code is too deep in the stack to start.
// In: PC = offset of its first instruction, x16 = valid word, ACC
Linterp_deep:
  cbnz PC,1f
  ldr x9,[x16,JIT_BLOCK_FALLBACK-JIT_BLOCK_VALID]
  cbz x9,1f
  ldr w10,[x9,JIT_BLOCK_VALID]
  cbz w10,1f
  ldr x9,[x9,JIT_BLOCK_START]
  enter_code x9
1:
  ldr x9,[K,FRAME_CONSTS]
  ldr x9,[x9,CODE_HDR_CODE]
  add PC,x9,PC
  interp_next
Linterp_call_adjust:
  // A sloppy function gets an object as this.
  cmp x0,ARRAY_TAG
  b.HS 3f
  ldr x1,[x14,FLAGS]
  tbnz x1,14,3f
  sub x1,x0,JS_TAG
  cmp x1,1
  b.HI Linterp_call_generic
  ldr x0,[S,ROOT_ENV+RECEIVER]
  str x0,[x11,FRAME_THIS]
3:
  // Missing arguments are undefined.
  cmp x10,x16
  b.HS 2f
  sub x0,x11,x16,lsl 3
  and x0,x0,-16
  mov x1,sp
  cmp x0,x1
  csel x0,x0,x1,LO
  mov sp,x0
  sub x0,x11,x10,lsl 3
1:
  str JS_TAG,[x0,-8]!
  add x10,x10,1
  cmp x10,x16
  b.LO 1b
2:
Linterp_call_size:
  // The frame also holds the arguments past the parameters.
  lsl x1,x10,3
  add x1,x1,15
  and x1,x1,-16
  cmp x1,x17
  csel x17,x1,x17,HI
  b Linterp_call_ready
// Compile the function that was just entered.
Linterp_tier:
  ldr w1,[S,DEBUG_ARMED]
  cbnz w1,3f
  // Numeric code needs no feedback from the baseline, but after too many
  // exits only the baseline can stop them.
  ldr w1,[x14,FNDESC_RECOMPILES]
  cmp w1,OPT_TRIES
  b.HS 2f
  ldr x1,[x14,FNDESC_CODE]
  ldr x2,[x14,FNDESC_CODE_END]
  mov x8,x14
  bl Lnum_scan_code
  cbz w0,2f
  mov x0,x14
  mov x1,PC
  add x2,x14,FNDESC_JIT
  bl Lnum_compile
  ldr x14,[K,FRAME_CONSTS]
  ldr x14,[x14,CODE_HDR_DESC]
  cbz x0,2f
  str x0,[x14,FNDESC_JIT]
  enter_code x0
2:
  mov x0,x14
  mov x1,PC
  add x2,x14,FNDESC_JIT
  bl Ljit_compile
  cbz x0,1f
  ldr x10,[K,FRAME_CONSTS]
  ldr x10,[x10,CODE_HDR_DESC]
  str x0,[x10,FNDESC_JIT]
  // One call of a large function does the work of many small ones.
  ldr x12,[x10,FNDESC_CODE]
  ldr x13,[x10,FNDESC_CODE_END]
  sub x12,x13,x12
  mov w11,OPT_CALL_WORK
  udiv w11,w11,w12
  mov w13,OPT_CALL_THRESHOLD
  cmp w11,w13
  csel w11,w11,w13,LO
  add w11,w11,OPT_CALL_MINIMUM
  // Another baseline is no reason to repeat an attempt that failed.
  ldr w12,[x10,FNDESC_DEOPTS]
  mov w13,0x7fffffff
  tst w12,FN_NO_OPT
  csel w11,w11,w13,EQ
  str w11,[x10,FNDESC_COUNTER]
  enter_code x0
3:
  // Count again. The debugger can let go of the code later.
  mov w1,JIT_CALL_THRESHOLD
  str w1,[x14,FNDESC_COUNTER]
1:
  interp_next
// x12 = the operands of a hot JmpLoop. Compile from the loop header.
Linterp_osr:
  ldr w1,[S,DEBUG_ARMED]
  mov w10,JIT_LOOP_THRESHOLD
  cbnz w1,2f
  ldr x10,[K,FRAME_CONSTS]
  ldr x0,[x10,CODE_HDR_DESC]
  bl Linterp_loop_pays
  mov w10,JIT_LOOP_THRESHOLD
  b.LO 2f
  str x12,[sp,-16]!
  mov x1,PC
  add x2,x12,8
  bl Ljit_compile
  ldr x12,[sp],16
  cbz x0,1f
  str x0,[x12,8]
  ldr x10,[K,FRAME_CONSTS]
  ldr x10,[x10,CODE_HDR_DESC]
  bl Linterp_loop_count
  str w10,[x12,4]
  enter_code x0
1:
  // A later whole-function baseline shares this countdown. Keep a
  // rejected loop out of its tier-up path until feedback changes.
  mov w10,0x7fffffff
2:
  str w10,[x12,4]
  interp_next
// The baseline of a loop needs the liveness of its whole function. Let the
// loops of the function run enough code to pay for each of these passes.
// In: x0 = descriptor, x12 = operands of a JmpLoop after JIT_LOOP_THRESHOLD
//     back edges
// Out: LO if the loop has to wait
// Clobbers: x1, x2, x3
// Preserves: all others
Linterp_loop_pays:
  ldrsw x1,[x12]
  mov x2,-2*JIT_LOOP_THRESHOLD
  ldr w3,[x0,FNDESC_WORK]
  madd x1,x1,x2,x3
  mov w3,0x7fffffff
  cmp x1,x3
  csel x1,x1,x3,LO
  ldp x2,x3,[x0,FNDESC_CODE_END]
  sub x2,x2,x3
  lsl x2,x2,JIT_LOOP_WORK
  subs x2,x1,x2
  csel x1,x2,x1,HS
  str w1,[x0,FNDESC_WORK]
  ret
// Optimizing a loop starts with an analysis of its whole function. A short
// loop in a large function has to run for longer to pay for that.
// In: x10 = descriptor, x12 = operands of the JmpLoop
// Out: w10 = back edges before the loop is optimized
// Clobbers: x9, x11 and flags
// Preserves: all others
Linterp_loop_count:
  ldp x9,x10,[x10,FNDESC_CODE_END]
  sub x9,x9,x10
  // The offset counts code units.
  ldrsw x10,[x12]
  neg x10,x10
  lsl x9,x9,OPT_LOOP_WORK-1
  udiv x9,x9,x10
  // One pass of a large loop does the work of many small ones.
  mov x11,OPT_CALL_WORK/2
  udiv x10,x11,x10
  add x10,x10,OPT_CALL_MINIMUM
  mov x11,OPT_LOOP_THRESHOLD
  cmp x10,x11
  csel x10,x10,x11,LO
  cmp x9,x10
  csel x10,x9,x10,HI
  ret
// x15 points at the loop's entry word, or is zero for a whole function.
// The baseline has already put the live values back in their homes.
Linterp_opt_tier:
  ldr x0,[K,FRAME_CONSTS]
  ldr x0,[x0,CODE_HDR_DESC]
  cbnz x15,1f
  add x15,x0,FNDESC_JIT
  ldr PC,[x0,FNDESC_CODE]
  add x12,x0,FNDESC_COUNTER
  b 2f
1:
  sub x12,x15,4
  ldr w10,[x12]
  cbz w10,2f
  // A negative count means the baseline has reached an installed
  // optimized loop. Keep its zero marker for the next entry.
  ldr x9,[x15]
  cbz x9,3f
  str wzr,[x12]
  enter_code x9
2:
  // A loop without a fallback comes back at once after each exit.
  ldr w9,[x0,FNDESC_RECOMPILES]
  cmp w9,OPT_TRIES
  b.HS 3f
  stp x12,x15,[sp,-16]!
  mov x1,PC
  mov x2,x15
  bl Lopt_compile
  cbnz x0,22f
  ldr x0,[K,FRAME_CONSTS]
  ldr x0,[x0,CODE_HDR_DESC]
  mov x1,PC
  ldr x2,[sp,8]
  bl Lnum_compile
22:
  ldp x12,x15,[sp],16
  cbz x0,3f
  str x0,[x15]
  // Rebuild the baseline on the next call so its continuation knows
  // about this loop. No work is needed for a whole function.
  ldr x9,[K,FRAME_CONSTS]
  ldr x9,[x9,CODE_HDR_DESC]
  add x10,x9,FNDESC_JIT
  cmp x15,x10
  b.EQ 21f
  ldr x10,[x9,FNDESC_JIT]
  cbz x10,21f
  str xzr,[x9,FNDESC_JIT]
  mov w10,1
  str w10,[x9,FNDESC_COUNTER]
21:
  enter_code x0
3:
  add x9,x12,FNDESC_JIT-FNDESC_COUNTER
  cmp x9,x15
  b.NE 31f
  ldr w9,[x15,FNDESC_DEOPTS-FNDESC_JIT]
  orr w9,w9,FN_NO_OPT
  str w9,[x15,FNDESC_DEOPTS-FNDESC_JIT]
  stp x12,x15,[sp,-16]!
  ldr x0,[x15]
  system(js_vm_final)
  ldp x12,x15,[sp],16
31:
  mov w10,0x7fffffff
  str w10,[x12]
  ldr x9,[x15]
  cbnz x9,4f
  // A loop reached from a whole-function entry may have no OSR code.
  // Give the interpreter a baseline entry for the next back edge.
  ldr x0,[K,FRAME_CONSTS]
  ldr x0,[x0,CODE_HDR_DESC]
  str x15,[sp,-16]!
  mov x1,PC
  mov x2,x15
  bl Ljit_compile
  ldr x15,[sp],16
  cbz x0,Linterp_dispatch
  str x0,[x15]
  enter_code x0
4:
  enter_code x9
Linterp_dispatch:
  interp_next
Linterp_stop:
  b Linterrupted
Linterp_overflow:
  interp_save
  b Lthrow_stack

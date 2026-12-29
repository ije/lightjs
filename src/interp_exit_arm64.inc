// Resume an inlined call or leave compiled code. Frequent failed guards
// retire the entry so the next compilation sees updated feedback.
Linterp_resume_inline:
  // x15 points at the outer Call, PC counts the frames to restore.
  // Live registers, this, closure and resume PCs are in their homes.
  bl Linterp_nospec_mark
Linterp_leave_inline:
  bl Linterp_inline_frames
  interp_next
// Integer arithmetic of an inlined function failed. Mark the instruction
// itself, so that the next code keeps the call inline.
// In: x15 = instruction, x17 = its descriptor, PC = where to resume
Linterp_blame_math:
  mov x9,x17
  bl Linterp_nospec_function
  mov w15,w14
  bl Linterp_exit_any
  interp_next
// The same for a cold arm of the innermost frame, which resumes at the
// instruction that has no form yet. Bit 31 of PC is set if feedback can help.
Linterp_cold_inline:
  ubfx x17,PC,31,1
  and PC,PC,0x7fffffff
  bl Linterp_inline_frames
  add x15,PC,x17
  b Linterp_cold_exit
// In: x15 = outer Call, PC = depth
// Out: K, PC and sp of the innermost frame
// Clobbers: x9-x12, x15 and flags
Linterp_inline_frames:
1:
  ldrh w9,[x15]
  sub w9,w9,OP_GetNamed
  cmp w9,OP_SetNamed-OP_GetNamed
  b.HI 11f
  // The frame of an accessor lies below that of the function that uses it. A
  // setter has one argument.
  cset x10,EQ
  mov x12,IC_GET+2
  mov x9,IC_SET+2
  csel x12,x9,x12,EQ
  ldr x9,[K,FRAME_CONSTS]
  ldr x9,[x9,CODE_HDR_DESC]
  ldr x9,[x9,FNDESC_FRAME]
  sub x11,K,x9
  sub x11,x11,FRAME_BYTES
  b 12f
11:
  ldrh w9,[x15]
  cmp w9,OP_SuperForward
  b.NE 13f
  // The arguments of a default constructor go below its frame. BindThis
  // reads the object above it.
  ldr x9,[K,FRAME_CONSTS]
  ldr x9,[x9,CODE_HDR_DESC]
  ldr x9,[x9,FNDESC_FRAME]
  sub x11,K,x9
  sub x11,x11,FRAME_BYTES
  ldrsh x9,[x15,2]
  add x9,K,x9,lsl 3
  ldr x10,[x11,FRAME_THIS]
  str x10,[x9,FRAME_THIS]
  ldr x10,[K,FRAME_ARGC]
  mov x12,IC_SUPER+2
  b 12f
13:
  ldrsh x9,[x15,2]
  add x11,K,x9,lsl 3
  ldrh w10,[x15,4]
  // Bit 0 marks a call through f.call, which takes one more argument.
  ldr x9,[x11,FRAME_BCP]
  and x12,x9,1
  sub x10,x10,x12
  sub x9,x9,x12
  str x9,[x11,FRAME_BCP]
  ldrh w12,[x15]
  cmp w12,OP_New
  mov w12,14
  mov w9,IC_NEW+2
  csel x12,x9,x12,EQ
  ldrh w9,[x15]
  cmp w9,OP_SuperNew
  mov w9,IC_SUPER+2
  csel x12,x9,x12,EQ
12:
  add x15,x15,x12
  stp x15,K,[x11,FRAME_RETURN]
  str x10,[x11,FRAME_ARGC]
  str xzr,[x11,FRAME_ARGS]
  ldr x9,[x11,FRAME_CALLEE]
  eor x9,x9,FUNCTION_TAG
  ldr x10,[x9,32]
  str x10,[x11,FRAME_CONTEXT]
  ldr x9,[x9,8]
  // The code of a class can have changed since it was inlined. The exit has
  // stored the constants of the body that it leaves.
  ldr x10,[x9,FLAGS]
  tst x10,IS_CLASS
  b.EQ 14f
  ldr x9,[x11,FRAME_CONSTS]
  ldr x9,[x9,CODE_HDR_DESC]
14:
  // Missing arguments count too, as in Linterp_call_adjust.
  ldr x10,[x9,FNDESC_NPARAMS]
  ldr x12,[x11,FRAME_ARGC]
  cmp x12,x10
  csel x10,x12,x10,HI
  str x10,[x11,FRAME_ARGC]
  ldp x10,x12,[x9,FNDESC_CONSTS]
  sub x12,x11,x12
  stp x12,x10,[x11,FRAME_SP]
  mov K,x11
  ldr x15,[K,FRAME_BCP]
  subs PC,PC,1
  b.NE 1b
  mov PC,x15
  mov sp,x12
  str K,[S,INTERP_TOP]
  ret
// A resumed frame counts like a call. The machine code of the function
// has an entry after each suspension.
Linterp_gen_continue:
  ldr x14,[K,FRAME_CONSTS]
  ldr x14,[x14,CODE_HDR_DESC]
  ldr x9,[x14,FNDESC_JIT]
  cbnz x9,Linterp_loop_end
  ldr w10,[x14,FNDESC_COUNTER]
  subs w10,w10,1
  str w10,[x14,FNDESC_COUNTER]
  b.NE Linterp_dispatch
  mov x0,x14
  ldr x1,[x14,FNDESC_CODE]
  add x2,x14,FNDESC_JIT
  bl Ljit_compile
  cbz x0,Linterp_dispatch
  ldr x9,[K,FRAME_CONSTS]
  ldr x9,[x9,CODE_HDR_DESC]
  str x0,[x9,FNDESC_JIT]
  mov w10,OPT_CALL_THRESHOLD
  str w10,[x9,FNDESC_COUNTER]
// Machine code made for a loop reached the end of that loop.
Linterp_loop_end:
  ldr x9,[K,FRAME_CONSTS]
  ldr x9,[x9,CODE_HDR_DESC]
  ldr w10,[x9,FNDESC_RESUME]
  cbz x10,Linterp_dispatch
  tst w10,3
  b.NE Linterp_dispatch
  ldr x11,[x9,FNDESC_JIT]
  cbz x11,Linterp_dispatch
  ldr x12,[x9,FNDESC_CODE]
  sub x12,PC,x12
  add x10,x11,x10
1:
  ldr w13,[x10],8
  cbz w13,Linterp_dispatch
  cmp x13,x12
  b.HI 1b
  b.NE Linterp_dispatch
  ldur w10,[x10,-4]
  ldr x12,[x9,FNDESC_FRAME]
  add x11,x11,x10
  sub PC,K,x12
  br x11
// Optimized code of a whole function leaves without a failed guess. Go on in
// its baseline. Give a hot exit an entry there with the next compile.
// In: x16 = valid word, PC = where to resume, ACC
Linterp_leave_function:
  ldr x9,[K,FRAME_CONSTS]
  ldr x9,[x9,CODE_HDR_DESC]
  add x10,x9,FNDESC_JIT
  ldr x11,[x16,JIT_BLOCK_SLOT-JIT_BLOCK_VALID]
  cmp x10,x11
  b.NE Linterp_loop_end
  ldr x11,[x16,8-JIT_BLOCK_VALID]
  cbz x11,Linterp_dispatch
  ldr w12,[x11,JIT_BLOCK_VALID]
  cbz w12,Linterp_dispatch
  ldr w10,[x11,JIT_BLOCK_RESUME]
  ldr x11,[x11,JIT_BLOCK_START]
  ldr x12,[x9,FNDESC_CODE]
  sub x12,PC,x12
  cbz w10,2f
  tst w10,3
  b.NE 2f
  add x10,x11,x10
1:
  ldr w13,[x10],8
  cbz w13,2f
  cmp x13,x12
  b.NE 1b
  ldur w10,[x10,-4]
  ldr x12,[x9,FNDESC_FRAME]
  add x11,x11,x10
  sub PC,K,x12
  br x11
2:
  ldr x10,[x9,FNDESC_CONSTS]
  ldr x10,[x10,CODE_HDR_ENTRIES]
  cbnz x10,3f
  mov x15,(JIT_ENTRIES+1)*4
  interp_pool x10,x15,x13,x14,Linterp_dispatch
  ldr x13,[x9,FNDESC_CONSTS]
  str x10,[x13,CODE_HDR_ENTRIES]
3:
  mov x15,0
4:
  ldr w13,[x10,x15,lsl 2]
  cmp w13,w12
  b.EQ 5f
  cbz w13,41f
  add x15,x15,1
  cmp x15,JIT_ENTRIES
  b.LO 4b
  b Linterp_dispatch
41:
  str w12,[x10,x15,lsl 2]
  mov w13,1
  str w13,[x10,JIT_ENTRIES*4]
5:
  ldr w13,[x16,JIT_BLOCK_EXITS-JIT_BLOCK_VALID]
  subs w13,w13,1
  str w13,[x16,JIT_BLOCK_EXITS-JIT_BLOCK_VALID]
  b.NE Linterp_dispatch
  mov w13,JIT_COLD_EXITS
  str w13,[x16,JIT_BLOCK_EXITS-JIT_BLOCK_VALID]
  // The first exit only starts the count.
  ldr x13,[x16,JIT_BLOCK_STAMP-JIT_BLOCK_VALID]
  mrs x14,cntvct_el0
  str x14,[x16,JIT_BLOCK_STAMP-JIT_BLOCK_VALID]
  cbz x13,Linterp_dispatch
  ldr w13,[x10,JIT_ENTRIES*4]
  ldr w14,[x9,FNDESC_RECOMPILES]
  cbz w13,Linterp_dispatch
  cmp w14,JIT_RECOMPILES
  b.HS Linterp_dispatch
  str wzr,[x10,JIT_ENTRIES*4]
  add w14,w14,1
  str w14,[x9,FNDESC_RECOMPILES]
  str xzr,[x9,FNDESC_JIT]
  mov w13,1
  str w13,[x9,FNDESC_COUNTER]
  b Linterp_dispatch
// An exit on an expired record. Only the interpreter renews the record, since
// the baseline can watch the prototypes instead.
// In: PC = depth
Linterp_expired_inline:
  bl Linterp_inline_frames
  mov x15,PC
// In: x16 = valid word, x15 = instruction, PC = where to resume
Linterp_expired_exit:
  ldr w9,[x16,JIT_BLOCK_EXITS-JIT_BLOCK_VALID]
  subs w9,w9,1
  b.EQ Linterp_cold_exit
  str w9,[x16,JIT_BLOCK_EXITS-JIT_BLOCK_VALID]
  b Linterp_dispatch
// The same for an arm that always leaves. The interpreter only finishes the
// iteration, so such exits can be more frequent.
Linterp_leaving_exit:
  mov w17,JIT_COLD_LEAVING
  b 1f
// Count an exit from a cold arm. Retire the code if the arm has feedback now
// or if such exits take more than a few percent of the time.
// In: x16 = valid word, x15 = instruction plus one if it may get new
// feedback, PC = where to resume
Linterp_cold_exit:
  mov w17,0
1:
  ldr w9,[x16,JIT_BLOCK_EXITS-JIT_BLOCK_VALID]
  subs w9,w9,1
  str w9,[x16,JIT_BLOCK_EXITS-JIT_BLOCK_VALID]
  b.NE Linterp_leave_function
  mov w9,JIT_COLD_EXITS
  str w9,[x16,JIT_BLOCK_EXITS-JIT_BLOCK_VALID]
  // An arm that has feedback now can join the graph. That is worth a build
  // at a lower rate, but not for an arm that hardly ever runs.
  mov w13,0
  tbz x15,0,1f
  sub x15,x15,1
  ldrh w9,[x15]
  cmp w9,OP_GetNamed
  mov w10,OP_SetNamed
  ccmp w9,w10,4,NE
  b.EQ 1f
  // A construction has its target or Array in the cache.
  cmp w9,OP_New
  b.NE 10f
  ldur x9,[x15,6]
  ldur x10,[x15,14]
  orr x9,x9,x10
  cbz x9,1f
  b 11f
10:
  cmp w9,OP_Call
  b.NE 11f
  ldur x9,[x15,6]
  cbz x9,1f
11:
  mov w13,JIT_COLD_LEARNT
1:
  mrs x10,cntvct_el0
  mrs x12,cntfrq_el0
  ldr x11,[x16,JIT_BLOCK_STAMP-JIT_BLOCK_VALID]
  str x10,[x16,JIT_BLOCK_STAMP-JIT_BLOCK_VALID]
  sub x10,x10,x11
  // The interpreter may have to finish a long function after each exit.
  ldr x9,[K,FRAME_CONSTS]
  ldr x9,[x9,CODE_HDR_DESC]
  ldr x11,[x9,FNDESC_CODE]
  ldr x9,[x9,FNDESC_CODE_END]
  sub x9,x9,x11
  add x9,x9,JIT_COLD_BYTES
  lsr x9,x9,x17
  lsl x9,x9,x13
  mul x12,x12,x9
  cmp x10,x12,lsr JIT_COLD_SHIFT
  b.HI Linterp_leave_function
  cbnz w13,2f
  // The same graph is no use without new feedback.
  orr x15,x15,1
  bl Linterp_nospec_mark
  // The same graph would fail again.
  mov w17,LOOP_REFUSED
  cbz w14,3f
2:
  mov w17,OPT_LOOP_THRESHOLD
3:
  bl Linterp_retire
  b Linterp_loop_end
// The baseline had no feedback for the keyed access at PC. A typed array or a
// string gives the instruction another form, which has not failed yet.
Linterp_deopt_keyed:
  ldrh w9,[PC]
  cmp w9,OP_GetKeyed
  mov w10,OP_SetKeyed
  ccmp w9,w10,4,NE
  b.NE 1f
  ldrsh x9,[PC,2]
  ldr x9,[K,x9,lsl 3]
  mov x10,StrTag>>48&65535
  cmp x10,x9,lsr 48
  b.EQ 1f
  eor x9,x9,OBJECT_TAG
  sub x10,x9,S
  cmp x10,x24
  b.HS Linterp_deopt
  ldr x9,[x9,8]
  cmp x9,TypedMarker
  b.NE Linterp_deopt
1:
  mov w15,0x80000000
  bl Linterp_exit_any
  interp_next
Linterp_deopt:
  mov x15,PC
// x15 identifies the failed guard. PC identifies where to resume.
Linterp_blame:
#ifdef LJS_VM_DEBUG
  str x15,[sp,-16]!
  mov x0,PC
  system(js_vm_debug_deopt)
  ldr x15,[sp],16
#endif
  bl Linterp_nospec_mark
  mov w15,w14
  bl Linterp_exit_any
  interp_next
// The interpreter learned a case that existing machine code lacks. Its later
// misses at that site teach nothing new, so they must count from now on.
// In: w15 = bit 31 after a new case. Clobbers: x9, x10. Preserves: x0
Linterp_code_stale:
  cbz w15,1f
  ldr x9,[K,FRAME_CONSTS]
  ldr x9,[x9,CODE_HDR_DESC]
  ldr x10,[x9,FNDESC_JIT]
  cbz x10,1f
  ldr w10,[x9,FNDESC_DEOPTS]
  orr w10,w10,w15
  str w10,[x9,FNDESC_DEOPTS]
1:
  ret
// Count an exit of the function in the frame. Keeps x0. The top bit of
// the count says that an exit since the last compile taught something:
// only then is new code worth making.
Linterp_exit_any:
  ldr x9,[K,FRAME_CONSTS]
  ldr x9,[x9,CODE_HDR_DESC]
  ldr w10,[x9,FNDESC_DEOPTS]
  ldr w11,[x9,FNDESC_RECOMPILES]
  orr w10,w10,w15
  tbz w10,31,9f
  cmp w11,JIT_RECOMPILES
  b.HS 9f
  add w10,w10,1
  str w10,[x9,FNDESC_DEOPTS]
  and w10,w10,0x7fffffff
  // Each new code waits twice as long, up to a limit.
  mov w12,JIT_BACKOFF
  cmp w11,w12
  csel w12,w11,w12,LO
  // Wait for more feedback before rebuilding a large function.
  mov w13,JIT_DEOPTS
  ldr x14,[x9,FNDESC_CODE]
  ldr x15,[x9,FNDESC_CODE_END]
  sub x14,x15,x14
  lsr x14,x14,8
  cmp w14,w13
  csel w13,w13,w14,LO
  lsl w13,w13,w12
  cmp w10,w13
  b.LO 9f
  add w11,w11,1
  stp wzr,w11,[x9,FNDESC_DEOPTS]
  str xzr,[x9,FNDESC_JIT]
  mov w15,2
  str w15,[x9,FNDESC_COUNTER]
  ldr x10,[x9,FNDESC_CODE]
  ldr x11,[x9,FNDESC_CODE_END]
  adr x12,Lop_length
1:
  cmp x10,x11
  b.HS 9f
  ldrh w13,[x10],2
  ldrb w14,[x12,x13]
  cmp w13,OP_JmpLoop
  b.NE 2f
  // A separate optimized loop remains live until its own guard fails.
  ldr w16,[x10,4]
  cmp w16,0
  b.LE 2f
  str w15,[x10,4]
  str xzr,[x10,8]
2:
  add x10,x10,x14
  b 1b
9:
  ret

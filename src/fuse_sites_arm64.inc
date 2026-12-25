// Array callbacks in place. A hot function gets a copy of its bytecode where
// a call like a.forEach(x => ...) is a loop around the body of the callback:
//
//   if (IsMethod(a, forEach)) { for (...) { ... } } else Unfuse
//
// The loop only handles plain arrays. Unfuse sends the frame back to the
// original code for every other receiver, and a function that often needs it
// gets its original code back. If all closures of the function are callbacks
// like this, nothing else can see its contexts. Then the captured variables
// stay in registers, and Unfuse is behind code that builds the contexts. These
// registers follow the parameters, since a callee owns the end of the frame.
//
// The copy has its own descriptor, as fused classes do. FNDESC_FUSED links
// the original descriptor and the copy both ways.
#define SITE_CODE_BYTES  640      // largest callback
#define SITE_ROOM        1024     // code of a loop without the callback
#define SITE_MAX_PARAMS  8
#define SITE_ARGS        4        // instructions between the callback and the call
#define SITE_REGISTERS   5        // index, length, item, result and count
#define SITE_FRAME       6        // the same, with aligned call frames above
#define SITE_REFUSE (ESCAPES+NEED_ARGS+BOUND+NEED_TARGET+GENERATOR+IS_CLASS+DERIVED+ASYNC_BODY+ASYNC_GEN)
#define SITE_MAX_LEVELS  8
#define SITE_MAX_SLOTS   16
#define SITE_UNFUSED     8        // Unfuse counts as this many compilations
#define SITE_CLOSURE     10       // bytes of OP_Closure
#define SITE_STAR        4
#define SITE_CALL        14

// Fuse the array callbacks of a function that is about to be compiled.
// In: x0 = its raw closure, x1 = PC
// Out: x0 = descriptor for new code of the closure, x1 = the same place in
//      it, or x0 = 0
// Clobbers: x2-x17
// Preserves: P, K, J, S, R
Lfuse_sites:
  entry
  keep(P,J)
  keep(K,K)
  mov P,x0
  ldr x3,[P,8]
  // Code of an eval can go away before the copy.
  ldr x4,[S,POOL_START]
  cmp x3,x4
  b.HS Lfuse_no
  cmp x3,S
  b.LO Lfuse_no
  ldr x4,[x3,ENTRY_PC]
  far_addr x5,Linterp_enter
  cmp x4,x5
  b.NE Lfuse_no
  ldr x4,[x3,FLAGS]
  imm32 x5,SITE_REFUSE
  tst x4,x5
  b.NE Lfuse_no
  ldr x5,[x3,FNDESC_CODE]
  cbz x5,Lfuse_no
  ldr x4,[x3,FNDESC_FUSED]
  cbz x4,2f
  cmn x4,1
  b.EQ Lfuse_no
  add x6,x3,FNDESC_SIZE
  cmp x5,x6
  b.EQ Lfuse_no
  // Another closure of the function has the new code already.
  cmp x1,x5
  b.NE Lfuse_no
  mov w5,1
  str w5,[x3,FNDESC_COUNTER]
  str x4,[P,8]
  mov x0,x4
  ldr x1,[x4,FNDESC_CODE]
  b Lfuse_done
2:
  ldr R,[S,HEAP_START]
  sub R,R,FUSE_SCRATCH
  str P,[R,FU_SELF]
  sub x1,x1,x5
  str x1,[R,FU_SITE_PC]
  mov P,x5
  ldr K,[x3,FNDESC_CODE_END]
  str xzr,[R,FU_LEVELS]
  str xzr,[R,FU_CELLS]
  str wzr,[R,FU_REFUSED]
  mov J,0                    // sites
3:
  cmp P,K
  b.HS 5f
  bl Lsite_scan
  add J,J,x0
  ldrh w0,[P]
  cmp w0,OP_COUNT
  b.HS Lfuse_no
  adr x1,Lop_length
  ldrb w1,[x1,x0]
  add P,P,x1
  add P,P,2
  b 3b
5:
  cbz J,Lfuse_no
  ldr w4,[R,FU_REFUSED]
  ldr x5,[R,FU_SELF]
  ldr x5,[x5,8]
  ldr x5,[x5,FLAGS]
  and x5,x5,REST_PARAM
  orr x4,x4,x5
  cbz x4,6f
  str xzr,[R,FU_LEVELS]
6:
  fuse_cursor J
  ldr J,[J]
  add x4,J,FNDESC_SIZE+FUSE_ROOM
  cmp x4,R
  b.HS Lfuse_no
  ldr P,[R,FU_SELF]
  ldr x3,[P,8]
  mov x4,-1
  str x4,[x3,FNDESC_FUSED]
  mov x4,sp
  str x4,[R,FU_SP]
  add J,J,FNDESC_SIZE
  str J,[R,FU_OUT]
  str xzr,[R,FU_NCONST]
  str xzr,[R,FU_REGISTERS]
  ldr x4,[x3,FNDESC_FRAME]
  lsr x4,x4,3
  ldr w5,[R,FU_SLOTS]
  ldr x6,[x3,FNDESC_NPARAMS]
  str w6,[R,FU_SLOT_BASE]
  // Call frames stay aligned.
  add x5,x5,1
  and x5,x5,-2
  str w5,[R,FU_SHIFT]
  add x4,x4,x5
  str x4,[R,FU_NEXT_BASE]
  mov A,P
  mov B,0
  mov C,FUSE_SITES
  bl Lfuse_function
  ldr x4,[R,FU_SITE_PC]
  add x4,x4,R
  add x4,x4,FU_MAPS
  ldrh w4,[x4]
  cmp x4,FUSE_POSITIONS
  b.HS Lfuse_fail
  str x4,[R,FU_SITE_PC]
  bl Lfuse_build
  str H,[D,FNDESC_FUSED]
  str H,[P,8]
  // The next closure of the function comes here when it is called.
  mov w4,1
  str w4,[D,FNDESC_COUNTER]
  forget_descriptors C,D
  mov x0,H
  ldr x1,[H,FNDESC_CODE]
  ldr x4,[R,FU_SITE_PC]
  add x1,x1,x4,lsl 1
  b Lfuse_done

// Look for callbacks and for contexts that can stay in registers.
// In: P = instruction, K = end of the code, R = state
// Out: x0 = 1 for a callback that can run in place, or 0
// Clobbers: x1-x17
// Preserves: P, K, J, S, R
Lsite_scan:
  ldrh w0,[P]
  cmp w0,OP_Closure
  b.EQ 3f
  cmp w0,OP_ResetIteration
  b.EQ 2f
  cmp w0,OP_PushContext
  b.NE 9f
  // Only the entry of a function creates contexts.
  ldr x1,[R,FU_SELF]
  ldr x1,[x1,8]
  ldr x1,[x1,FNDESC_CODE]
1:
  cmp x1,P
  b.EQ 11f
  ldrh w2,[x1]
  mov x3,4
  cmp w2,OP_PushContext
  b.EQ 12f
  mov x3,6
  cmp w2,OP_Undefs
  b.NE 8f
12:
  add x1,x1,x3
  b 1b
11:
  ldrh w2,[P,2]
  ldr w3,[R,FU_LEVELS]
  ldr w4,[R,FU_SLOTS]
  cmp w3,SITE_MAX_LEVELS
  b.HS 8f
  add x5,R,x3,lsl 2
  strh w4,[x5,FU_LEVEL_LIST]
  strh w2,[x5,FU_LEVEL_LIST+2]
  add w3,w3,1
  add w4,w4,w2
  cmp w4,SITE_MAX_SLOTS
  b.HI 8f
  str w3,[R,FU_LEVELS]
  str w4,[R,FU_SLOTS]
  b 9f
2:
  // The innermost context has a variable of a loop.
  ldr w3,[R,FU_LEVELS]
  cbz w3,8f
  sub w3,w3,1
  add x5,R,x3,lsl 2
  ldrh w4,[x5,FU_LEVEL_LIST]
  ldrh w5,[x5,FU_LEVEL_LIST+2]
  ldrh w2,[P,2]
  and w3,w2,32767
  cmp w3,w5
  b.HS 8f
  add w4,w4,w3
  mov w5,1
  lsl w5,w5,w4
  ldr w4,[R,FU_CELLS]
  orr w4,w4,w5
  str w4,[R,FU_CELLS]
  tbnz w2,15,9f
  // A new variable has to be written at once.
  ldrh w4,[P,6]
  ldrh w5,[P,10]
  cmp w4,OP_LdaConst
  mov w4,OP_StaCell
  ccmp w5,w4,0,EQ
  b.NE 8f
  ldrh w4,[P,12]
  ldrh w5,[P,14]
  cmp w4,0
  ccmp w5,w3,0,EQ
  b.EQ 9f
8:
  mov w0,1
  str w0,[R,FU_REFUSED]
9:
  mov x0,0
  ret
3:
  entry
  str wzr,[R,FU_SITE_VALUE]
  bl Lfuse_site_ready
  ldr w1,[R,FU_SITE_VALUE]
  cmp x0,0
  csinc w1,w1,wzr,NE
  cbz w1,4f
  str w1,[R,FU_REFUSED]
4:
  leave

// Recognize the call of an array method with a callback made for it.
// In: P = Closure instruction, K = end of the code, R = state
// Out: x0 = 1 and the FU_SITE words if the callback can run in place, or 0.
//      FU_SITE_VALUE is 1 if the callback creates closures.
// Clobbers: x1-x17
// Preserves: P, K, J, S, R
Lfuse_site_ready:
  add x9,P,SITE_CLOSURE+SITE_STAR
  add x10,x9,SITE_CALL
  cmp x10,K
  b.HS 9f
  ldrh w10,[P,SITE_CLOSURE]
  cmp w10,OP_Star
  b.NE 9f
  ldrh w10,[P,SITE_CLOSURE+2]
  mov x11,0
  mov w12,0
1:
  // Only simple instructions compute the second argument.
  ldrh w13,[x9]
  cmp w13,OP_COUNT
  b.HS 9f
  cmp w13,OP_Call
  b.EQ 2f
  cmp x11,SITE_ARGS
  b.HS 9f
  cmp w13,OP_Closure
  mov w14,OP_Return
  ccmp w13,w14,4,NE
  b.EQ 9f
  adr x14,Lfuse_table
  ldrh w14,[x14,x13,lsl 1]
  cbz w14,9f
  mov w15,FT_JUMP+FT_RANGE+FT_OWN+FT_SITE
  tst w14,w15
  b.NE 9f
  ldrh w12,[x9,2]
  cmp w13,OP_Star
  csel w12,w12,wzr,EQ
  adr x14,Lop_length
  ldrb w14,[x14,x13]
  add x9,x9,x14
  add x9,x9,2
  add x11,x11,1
  add x14,x9,SITE_CALL
  cmp x14,K
  b.HS 9f
  b 1b
2:
  ldrh w14,[x9,2]
  ldrh w13,[x9,4]
  sub w15,w14,1
  cmp w10,w15,uxth
  b.NE 9f
  cmp x13,1
  ccmp x11,0,0,EQ
  b.EQ 3f
  cmp x13,2
  b.NE 9f
  sub w15,w14,2
  cmp w12,w15,uxth
  b.NE 9f
3:
  ldur x15,[x9,6]
  mov x16,Tag
  sub x15,x15,x16
  sub x16,x15,ARRAY_METHOD_map
  cmp x16,ARRAY_METHOD_reduce-ARRAY_METHOD_map
  b.LS 4f
  sub x16,x15,ARRAY_METHOD_find
  cmp x16,ARRAY_METHOD_findIndex-ARRAY_METHOD_find
  b.HI 9f
4:
  stp x9,x13,[R,FU_SITE_CALL]
  str x15,[R,FU_SITE_ID]
  add w14,w14,1
  str w14,[R,FU_SITE_THIS]
  // The callback has to be compiled and to need no frame of its own.
  ldur x10,[P,2]
  str x10,[R,FU_SITE_DESC]
  ldr x11,[x10,ENTRY_PC]
  far_addr x12,Linterp_enter
  cmp x11,x12
  b.NE 9f
  ldr x11,[x10,FLAGS]
  imm32 x12,SITE_REFUSE+REST_PARAM
  tst x11,x12
  b.NE 9f
  ldr x11,[x10,FNDESC_NPARAMS]
  cmp x11,SITE_MAX_PARAMS
  b.HI 9f
  ldr x9,[x10,FNDESC_CODE]
  cbz x9,9f
  ldr x11,[x10,FNDESC_CONSTS]
  cbz x11,9f
  ldr x11,[x11,CODE_HDR_HANDLERS]
  cbnz x11,9f
  ldr x17,[x10,FNDESC_SKIP]
  ldr x10,[x10,FNDESC_CODE_END]
  sub x11,x10,x9
  cmp x11,SITE_CODE_BYTES
  b.HI 9f
  mov x11,0                  // furthest target of a jump
  mov x12,0                  // last three instructions
  mov x13,0
  mov x14,0
5:
  cmp x9,x10
  b.HS 7f
  mov x12,x13
  mov x13,x14
  mov x14,x9
  ldrh w0,[x9]
  cmp w0,OP_COUNT
  b.HS 9f
  adr x1,Lfuse_table
  ldrh w1,[x1,x0,lsl 1]
  cbz w1,9f
  mov w2,FT_OWN+FT_SITE
  tst w1,w2
  b.NE 9f
  cmp w0,OP_Closure
  b.NE 50f
  cbnz x17,9f
  str w0,[R,FU_SITE_VALUE]
50:
  // It cannot read this or the callee.
  tbz w1,1,51f
  ldrsh w2,[x9,2]
  tbz w2,31,9f
51:
  tbz w1,2,52f
  ldrsh w2,[x9,4]
  tbz w2,31,9f
52:
  tst w1,FT_JUMP
  b.EQ 6f
  ldursw x2,[x9,2]
  add x2,x9,x2,lsl 1
  add x2,x2,6
  cmp x2,x11
  csel x11,x2,x11,HI
6:
  adr x1,Lop_length
  ldrb w1,[x1,x0]
  add x9,x9,x1
  add x9,x9,2
  b 5b
7:
  // Leave out the return at the end if the code returns before it.
  cbz x12,8f
  ldrh w0,[x12]
  ldrh w1,[x13]
  cmp w0,OP_Return
  mov w0,OP_LdaUndefined
  ccmp w1,w0,0,EQ
  b.NE 8f
  cmp x11,x13
  csel x10,x13,x10,LO
8:
  str x10,[R,FU_SITE_END]
  mov x0,1
  ret
9:
  mov x0,0
  ret

.macro site_op op
  mov w9,\op
  strh w9,[J],2
.endm
// An instruction with one register operand.
.macro site_put op,field
  site_op \op
  ldr w9,[R,\field]
  strh w9,[J],2
.endm
.macro site_number n
  site_op OP_LdaSmi
  mov w9,\n
  strh w9,[J],2
.endm
// A forward jump that site_land completes.
.macro site_jump op,field
  str J,[R,\field]
  site_op \op
  str wzr,[J],4
.endm
.macro site_land field
  ldr x9,[R,\field]
  sub x10,J,x9
  sub x10,x10,6
  lsr x10,x10,1
  stur w10,[x9,2]
.endm

// The registers of the function itself, behind Lfuse_register.
// In: A = register operand. Out: A = the operand in the copy
// Clobbers: B, C. Preserves: all others
Lsite_register:
  tbz w0,15,1f
  mov w1,65535
  sub w1,w1,w0
  ldr x2,[R,FU_DESC]
  ldr x2,[x2,FNDESC_NPARAMS]
  cmp x1,x2
  b.LO 1f
  ldr w2,[R,FU_SHIFT]
  sub x0,x0,x2
1:
  ret

// The register operand of a slot that is not in a context.
.macro site_slot dst,slot
  ldr \dst,[R,FU_SLOT_BASE]
  add \dst,\dst,\slot
  mvn \dst,\dst
.endm

// Continue behind the call.
// In: J = output. Clobbers: x0-x4, x9, x10. Preserves: P, K, S, R
Lsite_done:
  entry
  ldr A,[R,FU_SITE_CALL]
  add A,A,SITE_CALL
  mov B,P
  bl Lfuse_fix
  site_op OP_Jmp
  str wzr,[J],4
  leave

// Copy instructions of the function.
// In: P = first, x0 = end, J = output, R = state
// Out: P = end. Clobbers: x0-x17. Preserves: K, S, R
Lsite_copy:
  entry
  keep(K,K)
  mov K,x0
1:
  cmp P,K
  b.HS 2f
  ldrh w0,[P]
  adr x1,Lfuse_table
  ldrh w6,[x1,x0,lsl 1]
  bl Lfuse_copy
  b 1b
2:
  take(K,x9)
  leave

// Go back to the original code, which makes the call.
// In: P = Closure instruction. Clobbers: x0-x4, x9-x12. Preserves: P, K, S, R
Lsite_leave:
  mov x10,0
1:
  // Build the contexts, the outermost first.
  ldr w11,[R,FU_LEVELS]
  cmp x10,x11
  b.HS 5f
  add x9,R,x10,lsl 2
  ldrh w0,[x9,FU_LEVEL_LIST]
  ldrh w1,[x9,FU_LEVEL_LIST+2]
  add x10,x10,1
  site_op OP_PushContext
  strh w1,[J],2
  mov w2,0
2:
  cmp w2,w1
  b.HS 1b
  add w3,w0,w2
  mov w4,OP_StaContext
  ldr w12,[R,FU_CELLS]
  lsr w12,w12,w3
  tbz w12,0,3f
  site_op OP_ResetIteration
  strh w2,[J],2
  strh w1,[J],2
  mov w4,OP_StaCell
3:
  site_op OP_Ldar
  site_slot w9,w3
  strh w9,[J],2
  strh w4,[J],2
  strh wzr,[J],2
  strh w2,[J],2
  add w2,w2,1
  b 2b
5:
  site_op OP_Unfuse
  mov w9,65535
  strh w9,[J],2
  // The call needs the registers up to the receiver.
  ldr w10,[R,FU_SITE_THIS]
  sub w9,w9,w10
  add w9,w9,1
  strh w9,[J],2
  ldr x9,[R,FU_CODE]
  sub x9,P,x9
  str w9,[J],4
  ldr w9,[R,FU_SHIFT]
  strh w9,[J],2
  ret

// Copy an instruction that uses a context whose variables are in registers.
// In: A = opcode, P = source, J = output, R = state
// Out: A = 0 if the instruction is done, or unchanged
// Clobbers: B, C, D, E, x9. Preserves: F, G, H, T, K, S, R
Lsite_context:
  ldr w1,[R,FU_KIND]
  cmp w1,FUSE_SITES
  b.LO 9f
  ldr w2,[R,FU_LEVELS]
  cbz w2,9f
  mov w3,OP_Ldar
  cmp w0,OP_LdaContext
  mov w9,OP_LdaCell
  ccmp w0,w9,4,NE
  b.EQ 1f
  mov w3,OP_Star
  cmp w0,OP_StaContext
  mov w9,OP_StaCell
  ccmp w0,w9,4,NE
  b.EQ 1f
  cmp w0,OP_PushContext
  b.EQ 3f
  cmp w0,OP_Closure
  b.EQ Lfuse_fail
  cmp w0,OP_ResetIteration
  b.NE 9f
  // The variable has one register in all iterations.
  add P,P,6
  mov x0,0
  ret
1:
  ldrh w4,[P,2]
  cmp w1,FUSE_CALLBACK
  b.NE 2f
  ldr x1,[R,FU_DESC]
  ldr x1,[x1,FNDESC_SKIP]
  add w4,w4,w1
2:
  ldrh w1,[P,4]
  add P,P,6
  cmp w4,w2
  b.HS 4f
  sub w2,w2,w4
  add x2,R,x2,lsl 2
  ldrh w2,[x2,FU_LEVEL_LIST-4]
  add w1,w1,w2
  strh w3,[J],2
  site_slot w9,w1
  strh w9,[J],2
  mov x0,0
  ret
3:
  add P,P,4
  site_op OP_Undefs
  site_slot w9,wzr
  strh w9,[J],2
  ldr w9,[R,FU_SLOTS]
  strh w9,[J],2
  mov x0,0
  ret
4:
  // A context of an outer function.
  sub w4,w4,w2
  strh w0,[J],2
  strh w4,[J],2
  strh w1,[J],2
  mov x0,0
9:
  ret

// Write the length as an operand, then room for a cache.
// In: x0 = bytes behind the opcode. Clobbers: x0-x4, x9. Preserves: P, K, S, R
Lsite_length:
  entry
  keep(P,A)
  far_addr x1,Llength_name
  mov x9,StrTag
  orr B,B,x9
  bl Lfuse_constant_value
  strh w0,[J],2
  take(P,A)
  sub A,A,4
1:
  strh wzr,[J],2
  subs A,A,2
  b.NE 1b
  leave

// Replace the call of an array method by a loop.
// In: P = Closure instruction, K = end of the code, J = output, R = state
// Out: A = 1 and P behind the call, or A = 0 if the callback is not ready
// Clobbers: B, C, D, E, F, G, H, T and x9-x17
// Preserves: K, S, R
Lfuse_site:
  entry
  add x9,J,SITE_ROOM
  cmp x9,R
  b.HS Lfuse_fail
  bl Lfuse_site_ready
  cbz x0,9f
  ldr w0,[R,FU_SITE_THIS]
  bl Lsite_register
  str w0,[R,FU_SITE_THIS]
  ldr w9,[R,FU_NEXT_BASE]
  mov w10,65535
  sub w9,w10,w9
  add x10,R,FU_SITE_INDEX
  mov x11,SITE_REGISTERS
1:
  str w9,[x10],4
  sub w9,w9,1
  subs x11,x11,1
  b.NE 1b
  // The callee is above the receiver.
  site_op OP_Ldar
  ldr w9,[R,FU_SITE_THIS]
  add w9,w9,1
  strh w9,[J],2
  site_put OP_IsMethod,FU_SITE_THIS
  ldr w9,[R,FU_SITE_ID]
  strh w9,[J],2
  site_jump OP_JmpIfTrue,FU_SITE_NEXT
  bl Lsite_leave
  site_land FU_SITE_NEXT
  // The second argument.
  keep(P,P)
  add P,P,SITE_CLOSURE+SITE_STAR
  ldr x0,[R,FU_SITE_CALL]
  bl Lsite_copy
  take(P,x9)
  site_put OP_GetArrayLength,FU_SITE_THIS
  mov x0,IC_GET
  bl Lsite_length
  site_put OP_Star,FU_SITE_LENGTH
  bl Lsite_begin
  bl Lsite_element
  bl Lsite_body
  bl Lsite_result
  ldr x9,[R,FU_SITE_NEXT]
  cbz x9,2f
  site_land FU_SITE_NEXT
2:
  ldr x9,[R,FU_SITE_SKIP]
  cbz x9,3f
  site_land FU_SITE_SKIP
3:
  site_put OP_Ldar,FU_SITE_INDEX
  site_op OP_Inc
  site_put OP_Star,FU_SITE_INDEX
  ldr x11,[R,FU_SITE_HEAD]
  sub x11,x11,J
  sub x11,x11,6
  asr x11,x11,1
  site_op OP_JmpLoop
  mov w10,JIT_LOOP_THRESHOLD
  stp w11,w10,[J],8
  str xzr,[J],8
  bl Lsite_end
  ldr P,[R,FU_SITE_CALL]
  add P,P,SITE_CALL
  mov A,1
9:
  leave

// Set up the result and the index, and test the index.
// In: P = Closure instruction. Clobbers: x0-x17. Preserves: P, K, S, R
Lsite_begin:
  entry
  ldr x11,[R,FU_SITE_ID]
  cmp x11,ARRAY_METHOD_reduce
  b.NE 3f
  ldr x9,[R,FU_SITE_ARGC]
  cmp x9,1
  b.EQ 1f
  // The initial value is the second argument.
  site_op OP_Ldar
  ldr w9,[R,FU_SITE_THIS]
  sub w9,w9,3
  strh w9,[J],2
  site_put OP_Star,FU_SITE_VALUE
  b 3f
1:
  // Without one, the first element has to be there.
  site_number 0
  site_put OP_GetKeyed,FU_SITE_THIS
  site_put OP_Star,FU_SITE_VALUE
  site_jump OP_JmpIfPresent,FU_SITE_NEXT
  bl Lsite_leave
  site_land FU_SITE_NEXT
  site_number 1
  b 5f
3:
  cmp x11,ARRAY_METHOD_filter
  b.HI 4f
  site_put OP_Array,FU_SITE_VALUE
  strh wzr,[J],2
  site_put OP_Star,FU_SITE_VALUE
4:
  site_number 0
  ldr x11,[R,FU_SITE_ID]
  cmp x11,ARRAY_METHOD_filter
  b.NE 5f
  site_put OP_Star,FU_SITE_COUNT
5:
  site_put OP_Star,FU_SITE_INDEX
  str J,[R,FU_SITE_HEAD]
  site_put OP_Ldar,FU_SITE_LENGTH
  site_put OP_TestLt,FU_SITE_INDEX
  site_jump OP_JmpIfFalse,FU_SITE_LOOP_END
  leave

// Read the element and skip a hole.
// Clobbers: x0-x17. Preserves: P, K, S, R
Lsite_element:
  entry
  str xzr,[R,FU_SITE_SKIP]
  site_put OP_Ldar,FU_SITE_INDEX
  site_put OP_GetKeyed,FU_SITE_THIS
  site_put OP_Star,FU_SITE_ITEM
  ldr x11,[R,FU_SITE_ID]
  cmp x11,ARRAY_METHOD_find
  b.HS 9f
  site_jump OP_JmpIfPresent,FU_SITE_NEXT
  site_put OP_Ldar,FU_SITE_THIS
  site_put OP_Binary,FU_SITE_INDEX
  mov w9,InOp
  strh w9,[J],2
  ldr x11,[R,FU_SITE_ID]
  cmp x11,ARRAY_METHOD_map
  b.EQ 1f
  site_jump OP_JmpIfFalse,FU_SITE_SKIP
  b 2f
1:
  // The result has the same hole.
  site_op OP_JmpIfTrue
  str wzr,[J],4
  mov x12,J
  site_put OP_Ldar,FU_SITE_INDEX
  site_op OP_Inc
  site_put OP_SetNamed,FU_SITE_VALUE
  mov x0,IC_SET
  keep(P,x12)
  bl Lsite_length
  take(P,x12)
  site_jump OP_Jmp,FU_SITE_SKIP
  sub x9,J,x12
  lsr x9,x9,1
  stur w9,[x12,-4]
2:
  site_land FU_SITE_NEXT
9:
  leave

// Copy the callback. Its value is in the accumulator at the end.
// Clobbers: x0-x17. Preserves: P, K, S, R
Lsite_body:
  entry
  keep(P,P)
  add x9,R,FU_ARGS
  mov x10,0
  ldr x11,[R,FU_SITE_ID]
  cmp x11,ARRAY_METHOD_reduce
  b.NE 1f
  ldr w12,[R,FU_SITE_VALUE]
  str x12,[x9],8
  mov x10,1
1:
  ldr w12,[R,FU_SITE_ITEM]
  ldr w13,[R,FU_SITE_INDEX]
  stp x12,x13,[x9],16
  ldr w12,[R,FU_SITE_THIS]
  str x12,[x9]
  add x10,x10,3
  str x10,[R,FU_ARGC]
  ldr x11,[R,FU_NEXT_BASE]
  keep(x11,x11)
  add x11,x11,SITE_FRAME
  str x11,[R,FU_NEXT_BASE]
  ldr P,[R,FU_SITE_DESC]
  // Missing arguments are undefined.
  ldr x12,[P,FNDESC_NPARAMS]
  subs x12,x12,x10
  b.LS 2f
  site_op OP_Undefs
  add x11,x11,x10
  add x11,x11,1
  neg w11,w11
  strh w11,[J],2
  strh w12,[J],2
2:
  bl Lfuse_writes
  mov A,P
  ldr B,[R,FU_NEXT_BASE]
  mov C,FUSE_CALLBACK
  bl Lfuse_function
  take(x11,x12)
  str x11,[R,FU_NEXT_BASE]
  take(P,x9)
  leave

// Use the value of the callback.
// Clobbers: x0-x17. Preserves: P, K, S, R
Lsite_result:
  entry
  str xzr,[R,FU_SITE_NEXT]
  ldr x11,[R,FU_SITE_ID]
  cmp x11,ARRAY_METHOD_reduce
  b.NE 1f
  site_put OP_Star,FU_SITE_VALUE
  b 9f
1:
  cmp x11,ARRAY_METHOD_map
  b.NE 2f
  site_put OP_SetKeyed,FU_SITE_VALUE
  ldr w9,[R,FU_SITE_INDEX]
  strh w9,[J],2
  b 9f
2:
  cmp x11,ARRAY_METHOD_forEach
  b.EQ 9f
  cmp x11,ARRAY_METHOD_every
  b.NE 3f
  site_jump OP_JmpIfTrue,FU_SITE_NEXT
  site_op OP_LdaFalse
  b 8f
3:
  site_jump OP_JmpIfFalse,FU_SITE_NEXT
  ldr x11,[R,FU_SITE_ID]
  cmp x11,ARRAY_METHOD_filter
  b.NE 4f
  site_put OP_Ldar,FU_SITE_ITEM
  site_put OP_SetKeyed,FU_SITE_VALUE
  ldr w9,[R,FU_SITE_COUNT]
  strh w9,[J],2
  site_put OP_Ldar,FU_SITE_COUNT
  site_op OP_Inc
  site_put OP_Star,FU_SITE_COUNT
  b 9f
4:
  cmp x11,ARRAY_METHOD_some
  b.NE 5f
  site_op OP_LdaTrue
  b 8f
5:
  cmp x11,ARRAY_METHOD_find
  b.NE 6f
  site_put OP_Ldar,FU_SITE_ITEM
  b 8f
6:
  site_put OP_Ldar,FU_SITE_INDEX
8:
  bl Lsite_done
9:
  leave

// The value of the call after the last element.
// Clobbers: x9-x11. Preserves: P, K, S, R
Lsite_end:
  site_land FU_SITE_LOOP_END
  ldr x11,[R,FU_SITE_ID]
  cmp x11,ARRAY_METHOD_filter
  mov x9,ARRAY_METHOD_reduce
  ccmp x11,x9,4,HI
  b.NE 1f
  site_put OP_Ldar,FU_SITE_VALUE
  ret
1:
  cmp x11,ARRAY_METHOD_findIndex
  b.NE 2f
  site_number 65535
  ret
2:
  mov w10,OP_LdaUndefined
  mov w9,OP_LdaFalse
  cmp x11,ARRAY_METHOD_some
  csel w10,w9,w10,EQ
  mov w9,OP_LdaTrue
  cmp x11,ARRAY_METHOD_every
  csel w10,w9,w10,EQ
  strh w10,[J],2
  ret

// Fuse the function of a frame and move the frame to the new code. The code
// has no feedback yet, so the interpreter continues with it.
// In: K = frame, PC, sp at the end of the frame
// Out: NE if the frame moved, or EQ and x12, x14
// Clobbers: x0-x17. Preserves: P, S, ACC
Linterp_fuse:
  stp x30,x12,[sp,-32]!
  str x14,[sp,16]
  ldr x0,[K,FRAME_CALLEE]
  cmp x0,FUNCTION_TAG
  b.LO 1f
  and x0,x0,0xffffffffffff
  sub x1,x0,S
  cmp x1,SCRIPT_SIZE
  b.HS 1f
  ldr x1,[x0,8]
  ldr x2,[K,FRAME_CONSTS]
  ldr x2,[x2,CODE_HDR_DESC]
  cmp x1,x2
  b.NE 1f
  mov x1,PC
  bl Lfuse_sites
  cbnz x0,2f
1:
  ldr x14,[sp,16]
  ldp x30,x12,[sp],32
  cmp x0,x0
  ret
2:
  ldp x30,x12,[sp],32
  ldr x2,[x0,FNDESC_FRAME]
  ldr x3,[K,FRAME_ARGC]
  lsl x3,x3,3
  add x3,x3,15
  and x3,x3,-16
  cmp x3,x2
  csel x2,x3,x2,HI
  sub x2,K,x2
  add x3,x2,STACK_BUDGET
  cmp x3,BP
  b.LO 3f
  mov PC,x1
  ldr x4,[x0,FNDESC_CONSTS]
  stp x2,x4,[K,FRAME_SP]
  mov sp,x2
  // A running loop has its variables in contexts.
  ldr x2,[x0,FNDESC_CODE]
  cmp x1,x2
  b.NE Linterp_load_contexts
3:
  cmp sp,0
  ret
// Move the variables of the contexts to their registers, right after the code
// of the frame K was fused. The contexts are not used any more.
// Out: NE. Clobbers: x0-x9. Preserves: all others
Linterp_load_contexts:
  ldr x0,[S,HEAP_START]
  sub x0,x0,FUSE_SCRATCH
  ldr w1,[x0,FU_LEVELS]
  ldr w2,[x0,FU_SLOT_BASE]
  ldr w3,[x0,FU_CELLS]
  // Open the gap behind the parameters, the last register first.
  ldr w8,[x0,FU_SHIFT]
  cbz w8,1f
  ldr x4,[K,FRAME_CONSTS]
  ldr x4,[x4,CODE_HDR_DESC]
  ldr x4,[x4,FNDESC_FUSED]
  ldr x4,[x4,FNDESC_FRAME]
  sub x4,K,x4
  sub x5,K,x2,lsl 3
0:
  cmp x4,x5
  b.HS 1f
  ldr x6,[x4]
  sub x7,x4,x8,lsl 3
  str x6,[x7]
  add x4,x4,8
  b 0b
1:
  sub x2,K,x2,lsl 3
  ldr x4,[K,FRAME_CONTEXT]
5:
  cbz w1,9f
  sub w1,w1,1
  add x5,x0,x1,lsl 2
  ldrh w6,[x5,FU_LEVEL_LIST]
  ldrh w5,[x5,FU_LEVEL_LIST+2]
  ldr x9,[x4],8
2:
  cbz w5,4f
  ldr x7,[x4],8
  // A variable that no iteration has created yet stays undefined.
  lsr w8,w3,w6
  tbz w8,0,3f
  cmp x7,JS_TAG
  b.EQ 3f
  ldr x7,[x7]
3:
  mvn x8,x6
  str x7,[x2,x8,lsl 3]
  add w6,w6,1
  sub w5,w5,1
  b 2b
4:
  mov x4,x9
  b 5b
9:
  str x4,[K,FRAME_CONTEXT]
  cmp sp,0
  ret

// Go on in the original code of a function. All values are in the frame.
Linterp_unfuse:
  ldr x9,[K,FRAME_CONSTS]
  ldr w11,[PC,4]
  ldr x9,[x9,CODE_HDR_DESC]
  ldr x10,[x9,FNDESC_FUSED]
  ldr x12,[x10,FNDESC_CODE]
  ldr x13,[x10,FNDESC_CONSTS]
  str x13,[K,FRAME_CONSTS]
  // Close the gap behind the parameters.
  ldrh w14,[PC,8]
  ldrh w15,[PC,2]
  cbz w14,3f
  ldr x13,[x10,FNDESC_NPARAMS]
  sub x15,x15,x14
  sub x16,K,x13,lsl 3
2:
  cmp x13,x15
  b.HS 3f
  sub x17,x16,x14,lsl 3
  ldur x17,[x17,-8]
  str x17,[x16,-8]!
  add x13,x13,1
  b 2b
3:
  add PC,x12,x11
  ldr w11,[x9,FNDESC_RECOMPILES]
  add w11,w11,SITE_UNFUSED
  str w11,[x9,FNDESC_RECOMPILES]
  cmp w11,JIT_RECOMPILES
  b.LO 1f
  // The copy does not fit this function.
  mov x11,-1
  str x11,[x10,FNDESC_FUSED]
  ldr x12,[K,FRAME_CALLEE]
  and x12,x12,0xffffffffffff
  ldr x13,[x12,8]
  cmp x13,x9
  b.NE 1f
  str x10,[x12,8]
1:
  interp_next

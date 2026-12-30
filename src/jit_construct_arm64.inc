// A call: the callee, this and the arguments are in their homes, which
// are the callee's frame. A call that reached one function so far builds
// the frame here and enters the machine code of that function.
// A plain function gets its this and is called like any function. Any
// other constructor runs in the helper, which skips the call.
Ljit_new_frame:
  stp x30,x2,[sp,-16]!
  mov w0,1
  bl Ljit_sync
  bl Ljit_try_pc
  ldrsh x9,[BCP]
  neg x9,x9
  jit_ins sub x11,x20,0
  orr w0,w0,w9,lsl 13
  str w0,[J],4
  ldrh w2,[BCP,2]
  mov w1,10
  bl Ljit_imm
  ldp x30,x2,[sp],16
  ret
Ljit_empty_array:
  str x30,[sp,-16]!
  mov x9,64
  imm32 x17,KIND_OBJECT
  bl Ljit_bump_open
  jit_emit mov x17,4
  jit_emit add x30,x16,32
  jit_emit stp xzr,x17,[x16]
  jit_emit stp x30,xzr,[x16,16]
  ldr x30,[sp],16
  ret
Ljit_op_New:
  str x30,[sp,-64]!
  str xzr,[sp,16]
  // Recognize a sequence of this.key = argument or constant. Follow
  // the learned transitions from an empty object to its final shape.
  ldur x10,[BCP,4]
  cbnz x10,90f
  ldrh w0,[BCP,2]
  cbnz w0,Ljit_new_generic
  ldur x0,[BCP,12]
  add x1,JS_TAG,ArrayCtor
  cmp x0,x1
  b.NE Ljit_new_generic
  bl Ljit_nospec
  cbnz w0,Ljit_new_generic
  // Guard the evaluated callee. A miss resumes before construction.
  ldrsh x0,[BCP]
  neg x0,x0
  sub x0,x0,3
  bl Ljit_greg
  mov w2,w0
  mov w1,0
  mov w3,0
  jit_emit add x17,x25,ArrayCtor
  jit_rrr cmp x0,x17
  mov w0,1
  bl Ljit_guard
  bl Ljit_empty_array
  jit_emit orr x16,x16,x26
  mov w0,JIT_VAL_FLAG_CREATED
  ldr x30,[sp],64
  b Ljit_result16
90:
  cmn x10,1
  b.EQ Ljit_new_generic
  mov x11,x10
  ldur x0,[BCP,IC_NEW_PLAN]
  cbz x0,10f
  ldr x10,[x0,72]
  ldr x1,[x0,56]
  cbnz x1,11f
  mov x2,x0
  b Ljit_new_use_plan
10:
  ldr x12,[x10,FNDESC_CODE]
  // Different closures can share a wrapper and have different initializers.
  // Use the prototype observed at this new expression.
  ldr x1,[x10,FNDESC_CODE_END]
  sub x1,x1,x12
  cmp x1,18+2*IC_GET
  b.LO 0f
  ldr w0,[x12]
  mov w1,OP_Ldar
  movk w1,FRAME_THIS/8,lsl 16
  cmp w0,w1
  b.NE 0f
  ldr w0,[x12,4]
  mov w1,OP_Star
  movk w1,FRAME_ARGS/8,lsl 16
  cmp w0,w1
  b.NE 0f
  ldr w0,[x12,10+IC_GET]
  cmp w0,w1
  b.NE Ljit_new_initializer
  ldrh w0,[x12,16+2*IC_GET]
  cmp w0,OP_Forward
  b.NE Ljit_new_initializer
  ldur x0,[BCP,20]
  ldr x1,[S,MEMBER_EPOCH]
  cmp x0,x1
  b.NE Ljit_new_initializer
  ldur x2,[BCP,12]
  cbz x2,Ljit_new_initializer
  and x2,x2,0xffffffffffff
  ldr x0,[x10,FNDESC_CONSTS]
  ldrh w1,[x12,12]
  ldr x1,[x0,x1,lsl 3]
  and x1,x1,0xffffffffffff
  bl Linterp_init_slot
  cbz x3,Ljit_new_initializer
  ldr x0,[x3]
  mov x1,FnTag
  eor x0,x0,x1
  sub x1,x0,S
  mov x2,SCRIPT_BYTES
  cmp x1,x2
  b.HS Ljit_new_initializer
  ldr x10,[x0,8]
  ldr x0,[x10,ENTRY_PC]
  adr x1,Linterp_enter
  cmp x0,x1
  b.NE Ljit_new_initializer
  // A forwarding wrapper's prototype can refer to another eval unit.
  ldr x0,[S,POOL_START]
  cmp x10,x0
  b.HS Ljit_new_initializer
  ldr x0,[x10,FLAGS]
  mov x1,LEXICAL+RETURNS_CALL
  tst x0,x1
  b.NE Ljit_new_initializer
  cmp x10,x11
  b.EQ Ljit_new_initializer
  stp x10,x11,[sp,16]
11:
  ldr x12,[x10,FNDESC_CODE]
0:
  bl Ljit_scan_fields
  b Ljit_new_plan
// x10 = descriptor, x12 = start of the initializer. Return the number
// of fields in x16, their source instructions at x17, final shape in x15
// and zero defaults in x14. Clobbers x0-x4, x8 and x12-x17.
Ljit_scan_fields:
  ldr x13,[x10,FNDESC_NPARAMS]
  mov x16,0
  add x17,CTX,JIT_PLAN
  mov x8,0
  mov x14,0
  // Leading if (!arg) arg = 0 statements.
01:
  ldrh w0,[x12]
  cmp w0,OP_Ldar
  b.NE 1f
  ldrsh x0,[x12,2]
  mvn x0,x0
  cmp x0,x13
  b.HS 1f
  cmp x0,32
  b.HS Ljit_scan_field_fail
  ldr x1,[x12,4]
  mov x2,OP_Not
  movk x2,OP_JmpIfFalse,lsl 16
  movk x2,4,lsl 32
  cmp x1,x2
  b.NE Ljit_scan_field_fail
  ldr w1,[x12,12]
  cmp w1,OP_LdaSmi
  b.NE Ljit_scan_field_fail
  ldr w1,[x12,16]
  ldr w2,[x12]
  add w2,w2,OP_Star-OP_Ldar
  cmp w1,w2
  b.NE Ljit_scan_field_fail
  mov x1,1
  lsl x1,x1,x0
  orr x8,x8,x1
  add x12,x12,20
  b 01b
1:
  ldr w0,[x12]
  mov w1,OP_LdaUndefined
  movk w1,OP_Return,lsl 16
  cmp w0,w1
  b.EQ 4f
  mov w1,OP_Ldar
  movk w1,FRAME_THIS/8,lsl 16
  cmp w0,w1
  b.NE Ljit_scan_field_fail
  cmp x16,MAX_SHAPE_FIELDS
  b.HS Ljit_scan_field_fail
  ldrh w0,[x12,4]
  cmp w0,OP_Star
  b.NE Ljit_scan_field_fail
  ldrsh x1,[x12,6]
  mvn x2,x1
  cmp x2,x13
  b.LO Ljit_scan_field_fail
  add x12,x12,8
  str x12,[x17,x16,lsl 3]
  ldrh w0,[x12],2
  cmp w0,OP_LdaUndefined
  b.LO Ljit_scan_field_fail
  cmp w0,OP_LdaFalse
  b.LS 2f
  cmp w0,OP_Ldar
  b.HI Ljit_scan_field_fail
  ldrsh x2,[x12],2
  b.NE 2f
  mvn x2,x2
  cmp x2,x13
  b.HS Ljit_scan_field_fail
  cmp x2,32
  b.HS Ljit_scan_field_fail
  lsr x3,x8,x2
  tbnz x3,0,21f
  // Also accept this.key = arg ? arg : 0.
  ldrh w3,[x12]
  cmp w3,OP_JmpIfFalse
  b.NE 2f
  ldur w3,[x12,2]
  cmp w3,5
  b.NE Ljit_scan_field_fail
  ldur w3,[x12,-4]
  ldur w4,[x12,6]
  cmp w3,w4
  b.NE Ljit_scan_field_fail
  ldurh w3,[x12,10]
  cmp w3,OP_Jmp
  b.NE Ljit_scan_field_fail
  ldr w3,[x12,12]
  cmp w3,2
  b.NE Ljit_scan_field_fail
  ldr w3,[x12,16]
  cmp w3,OP_LdaSmi
  b.NE Ljit_scan_field_fail
  add x12,x12,20
21:
  mov x3,1
  lsl x3,x3,x16
  orr x14,x14,x3
2:
  ldrh w0,[x12],2
  ldrsh x2,[x12]
  cmp x1,x2
  b.NE Ljit_scan_field_fail
  mov x3,x12
  cmp w0,OP_SetNamedAdd
  b.EQ 22f
  // Below a longer prototype chain the last record has the transition.
  cmp w0,OP_SetNamedPoly
  b.NE Ljit_scan_field_fail
  ldr w0,[x12,4]
  cbnz w0,Ljit_scan_field_fail
  ldr x3,[x12,IC_SET_ADD]
  cbz x3,Ljit_scan_field_fail
  tbnz x3,0,Ljit_scan_field_fail
  ldr w0,[x3]
  cbz w0,Ljit_scan_field_fail
  sub x0,x0,1
  add x3,x3,x0,lsl 6
22:
  ldr w0,[x3,4]
  sub x0,x0,32
  cmp x0,x16,lsl 3
  b.NE Ljit_scan_field_fail
  ldp x0,x1,[x3,8]
  cbnz x16,3f
  lsr x0,x0,48
  cmp x0,SHAPE_KIND+1
  b.NE Ljit_scan_field_fail
  b 31f
3:
  cmp x0,x15
  b.NE Ljit_scan_field_fail
31:
  mov x15,x1
  add x16,x16,1
  add x12,x12,IC_SET
  b 1b
4:
  ret
Ljit_scan_field_fail:
  mov x16,0
  ret
Ljit_new_plan:
  cbz x16,Ljit_new_initializer
  ldur x2,[BCP,IC_NEW_PLAN]
  cbnz x2,5f
  lsl x3,x16,3
  add x3,x3,IC_FIELDS_SIZE
  ldr x5,[CTX,JIT_DESC]
  function_record x2,x3,x4,x5,Ljit_new_initializer
  stur x2,[BCP,IC_NEW_PLAN]
  stp xzr,xzr,[x2]
  stp xzr,x14,[x2,IC_FIELDS_KIND]
  stp x11,x15,[x2,48]
  add x3,x2,IC_FIELDS_SIZE
  mov x4,0
41:
  ldr x5,[x17,x4,lsl 3]
  str x5,[x3,x4,lsl 3]
  add x4,x4,1
  cmp x4,x16
  b.LO 41b
  // Later additions can fill the whole inline capacity of this root.
  and x3,x15,0xffffffffffff
  ldr x3,[x3,-24]
  ldr x3,[x3,-16]
  add x3,x3,32
  stp x3,x10,[x2,64]
  cmp x10,x11
  b.EQ 5f
Ljit_new_check_forward:
  ldr x3,[x11,FNDESC_CODE]
  ldr x4,[x11,FNDESC_CONSTS]
  ldrh w5,[x3,12]
  ldrh w6,[x3,18+IC_GET]
  ldr x5,[x4,x5,lsl 3]
  ldr x6,[x4,x6,lsl 3]
  and x5,x5,0xffffffffffff
  and x6,x6,0xffffffffffff
  stp x5,x6,[x2,80]
  cbz x15,Ljit_new_check_return
5:
  ldr x3,[x2,72]
  cmp x3,x10
  b.NE Ljit_new_initializer
  // Small direct constructors can keep the caller's registers live.
  cmp x16,6
  b.HI 50f
  ldrh w4,[BCP,2]
  mov x3,0
53:
  ldr x5,[x17,x3,lsl 3]
  ldrh w6,[x5]
  cmp w6,OP_Ldar
  b.NE 50f
  ldrsh x6,[x5,2]
  mvn x6,x6
  cmp x6,x4
  b.HS 50f
  add x3,x3,1
  cmp x3,x16
  b.LO 53b
  str x2,[sp,32]
  bl Ljit_nospec
  ldr x2,[sp,32]
  cbz w0,Ljit_direct_new
50:
  str x16,[sp,32]
  bl Ljit_new_frame
  ldr x16,[sp,32]
  add x17,x2,IC_FIELDS_SIZE
  ldr x14,[x2,IC_FIELDS_ZERO]
  ldr x10,[x2,72]
  mov w1,9
  bl Ljit_imm
  // A nonnumeric argument with a default uses the ordinary constructor.
  mov x12,x14
  cbz x12,52f
51:
  rbit x1,x12
  clz x1,x1
  ldr x2,[x17,x1,lsl 3]
  ldrsh x1,[x2,2]
  mvn x2,x1
  ldrh w3,[BCP,2]
  cmp x2,x3
  b.HS 511f
  and w1,w1,63
  jit_ins ldur x16,[x11,0]
  orr w0,w0,w1,lsl 15
  str w0,[J],4
  jit_emit cmp x16,x25
  jit_emit csel x9,x9,xzr,LO
511:
  sub x1,x12,1
  ands x12,x12,x1
  b.NE 51b
52:
  mov x13,x14
  jit_emit ldr x16,[x22,RT_THIS]
  jit_emit blr x16
  jit_emit cmp x0,2
  str J,[sp,8]
  jit_emit b.NE .
  jit_emit mov x23,x2
  jit_emit eor x2,x2,x27
  mov x12,0
6:
  ldr x14,[x17,x12,lsl 3]
  ldrh w0,[x14]
  cmp w0,OP_Ldar
  b.NE 7f
  ldrsh x1,[x14,2]
  mvn x2,x1
  ldrh w3,[BCP,2]
  cmp x2,x3
  b.HS 70f
  and w1,w1,63
  jit_ins ldur x9,[x11,0]
  orr w0,w0,w1,lsl 15
  str w0,[J],4
  lsr x1,x13,x12
  tbz x1,0,8f
  jit_emit fmov d31,x9
  jit_emit fcmp d31,0.0
  jit_emit csel x9,xzr,x9,EQ
  jit_emit csel x9,xzr,x9,VS
  b 8f
70:
  lsr x1,x13,x12
  tbz x1,0,701f
  jit_emit mov x9,0
  b 8f
701:
  jit_emit mov x9,x25
  b 8f
7:
  cmp w0,OP_LdaConst
  b.NE 71f
  ldrh w1,[x14,2]
  ldr x2,[x10,FNDESC_CONSTS]
  ldr x2,[x2,x1,lsl 3]
  b 73f
71:
  cmp w0,OP_LdaSmi
  b.NE 72f
  ldrsh x1,[x14,2]
  scvtf d0,x1
  fmov x2,d0
  b 73f
72:
  sub w0,w0,OP_LdaUndefined
  eor w1,w0,1
  cmp w0,2
  csel w0,w1,w0,HS
  add x2,JS_TAG,x0
73:
  mov w1,9
  bl Ljit_imm
8:
  add w1,w12,4
  jit_ins str x9,[x2]
  orr w0,w0,w1,lsl 10
  bl Ljit_heap_store
  ldur x2,[x17,56-IC_FIELDS_SIZE]
  lsl x3,x12,3
  mov w1,9
  bl Ljit_fact
  add x12,x12,1
  cmp x12,x16
  b.LO 6b
  jit_emit b .+16
  ldr x0,[sp,8]
  bl Ljit_patch
  // A changed prototype or callee takes the ordinary constructor path.
89:
  bl Ljit_fallback_new
  b Ljit_call_done
Ljit_new_initializer:
  // An arbitrary initializer still runs in the constructor's outgoing
  // frame. A zero final shape distinguishes it from a field plan.
  ldp x10,x11,[sp,16]
  cbnz x10,90f
  // Record a direct initializer for the optimizer when it ends in
  // a single field assignment with a computed value.
  ldur x11,[BCP,4]
  ldr x0,[x11,FNDESC_CODE]
  ldr x1,[x11,FNDESC_CODE_END]
  sub x3,x1,x0
  cmp x3,IC_SET+14
  b.LO Ljit_new_generic
  cmp x3,512
  b.HI Ljit_new_generic
  ldurh w3,[x1,-IC_SET-6]
  cmp w3,OP_SetNamedAdd
  b.NE Ljit_new_generic
  ldur w3,[x1,-IC_SET]
  cmp w3,32
  b.NE Ljit_new_generic
  mov x10,x11
90:
  mov x3,IC_FIELDS_SIZE
  ldr x5,[CTX,JIT_DESC]
  function_record x2,x3,x4,x5,Ljit_new_generic
  stur x2,[BCP,IC_NEW_PLAN]
  stp xzr,xzr,[x2]
  stp x11,xzr,[x2,48]
  stp xzr,x10,[x2,64]
  cmp x10,x11
  b.EQ Ljit_new_use_plan
  mov x15,0
  b Ljit_new_check_forward
Ljit_new_check_return:
  ldr x0,[x11,FNDESC_CODE]
  ldrh w0,[x0,18+2*IC_GET]
  cmp w0,OP_LdaUndefined
  cset x0,EQ
  add x0,x0,x0,lsl 1
  str x0,[x2,64]
Ljit_new_use_plan:
  bl Ljit_new_frame
  bl Ljit_forward_new
  b Ljit_call_done
Ljit_forward_new:
  str x30,[sp,-16]!
  mov w1,9
  bl Ljit_imm
  jit_emit ldr x16,[x22,RT_THIS]
  jit_emit blr x16
  // An expression statement in the wrapper discards the return value.
  jit_emit cmp x0,3
  jit_emit b.NE .+20
  bl Ljit_construct_entry
  jit_emit blr x16
  jit_emit mov x23,x25
  jit_emit b .+16
  bl Ljit_fallback_new
  ldr x30,[sp],16
  ret
// Call the function that Linterp_jit_new has checked, unless it ran.
// Clobbers: x0-x5 and flags
Ljit_fallback_new:
  str x30,[sp,-16]!
  jit_emit cbnz x0,.+12
  bl Ljit_construct_entry
  jit_emit blr x16
  ldr x30,[sp],16
  ret
// Load the entry of a checked constructor in one instruction.
Ljit_construct_entry:
  mov w1,16
  adr x2,Linterp_jit_construct
  b Ljit_lit64
Ljit_new_generic:
  bl Ljit_new_frame
  jit_emit mov x9,0
  jit_emit ldr x16,[x22,RT_THIS]
  jit_emit blr x16
  str J,[CTX,JIT_NEWFIX]
  jit_emit cbnz x0,.
  // Linterp_new_this leaves the callee frame, argument count, raw closure
  // and descriptor in x11, x10, x13 and x14 on the ordinary call path.
  b Ljit_call_target

// Check the constructor before using its prototype and final shape.
// Only a miss or an allocation refill needs to save the registers.
Ljit_direct_new:
  str x16,[sp,40]
  ldrsh x0,[BCP]
  neg x0,x0
  sub x0,x0,3
  str x0,[sp,48]
  bl Ljit_greg
  str x0,[sp,56]
  // Pin the inputs before any guard or refill. A numeric default can
  // leave to the interpreter only before the allocation.
  mov x24,0
1:
  ldr x1,[sp,32]
  ldr x2,[x1,IC_FIELDS_ZERO]
  lsr x2,x2,x24
  add x1,x1,IC_FIELDS_SIZE
  ldr x0,[x1,x24,lsl 3]
  ldrsh x0,[x0,2]
  mvn x0,x0
  ldr x1,[sp,48]
  add x0,x0,x1
  add x0,x0,3
  // Literal +0 can be stored from xzr, even with a falsy default.
  mov x1,SLOT_SIZE
  madd x1,x0,x1,STA
  ldr w1,[x1,STATE_SLOTS+SLOT_VALUE]
  cbz w1,Ljit_fail
  ldr x3,[CTX,JIT_VALUES]
  add x3,x3,x1,lsl 4
  ldr w4,[x3,JIT_VAL_FLAGS]
  tbz w4,0,11f
  ldr x4,[x3,JIT_VAL_BITS]
  cbnz x4,11f
  mov w0,31
  b 3f
11:
  tbz x2,0,2f
  bl Ljit_freg
  orr w0,w0,128
  b 3f
2:
  bl Ljit_greg
3:
  add x1,sp,16
  strb w0,[x1,x24]
  add x24,x24,1
  ldr x0,[sp,40]
  cmp x24,x0
  b.LO 1b
  bl Ljit_next_stub
  mov w1,16
  ldr x2,[sp,32]
  bl Ljit_imm
  jit_emit ldp x17,x30,[x16]
  ldr x2,[sp,56]
  mov w1,0
  mov w3,0
  jit_rrr cmp x0,x17
  jit_emit ldr x17,[x22,MEMBER_EPOCH]
  jit_emit ccmp x17,x30,0,EQ
  jit_ins b.NE .
  bl Ljit_bcold
  jit_emit ldp x17,x30,[x16,16]
  jit_emit ldr x17,[x17,16]
  jit_emit cmp x17,x30
  jit_emit and x17,x30,0xffffffffffff
  jit_emit ldr x17,[x17,8]
  jit_emit ldr x30,[x16,IC_FIELDS_KIND]
  jit_emit ccmp x17,x30,0,EQ
  jit_ins b.NE .
  bl Ljit_bcold
  ldr x0,[sp,32]
  ldr x1,[x0,48]
  ldr x2,[x0,72]
  cmp x1,x2
  b.EQ 4f
  // A wrapper also relies on the initializer and its inherited apply.
  jit_emit ldp x17,x30,[x16,96]
  jit_emit ldr x17,[x17]
  jit_emit cmp x17,x30
  jit_emit ldr x30,[x16,IC_FIELDS_APPLY]
  jit_emit ldr x30,[x30,16]
  jit_emit add x23,x25,NativeApply
  jit_emit ccmp x30,x23,0,EQ
  jit_ins b.NE .
  bl Ljit_bcold
  ldr x0,[sp,32]
4:
  ldr x10,[x0,64]
  cmp x10,SMALL_MAX
  b.LS 1f
  // The helper allocates longer objects.
  jit_ins b .
  bl Ljit_bcold
  b 2f
1:
  lsr x11,x10,1
  jit_ins ldr x17,[x22,KIND_OBJECT>>8]
  add w0,w0,w11,lsl 10
  str w0,[J],4
  jit_ins ldr x30,[x22,(KIND_OBJECT>>8)+BIN_END]
  add w0,w0,w11,lsl 10
  str w0,[J],4
  jit_ins add x23,x17,0
  orr w0,w0,w10,lsl 10
  str w0,[J],4
  jit_emit cmp x23,x30
  jit_ins b.HI .
  bl Ljit_bcold
  jit_ins str x23,[x22,KIND_OBJECT>>8]
  add w0,w0,w11,lsl 10
  str w0,[J],4
2:
  jit_emit ldr x30,[x16,56]
  jit_emit ldr x23,[x16,24]
  jit_emit stp xzr,x30,[x17]
  jit_emit stp x23,xzr,[x17,PROTO]
  jit_emit mov x16,x17
  bl Ljit_here
  str x0,[sp,8]
  bl Ljit_cold_begin
  bl Ljit_save
  ldr x0,[sp,48]
  mov w1,0
  bl Ljit_argslot
  mov w1,1
  ldr x2,[sp,32]
  bl Ljit_imm
  jit_emit ldr x16,[x22,RT_PLAN]
  jit_emit blr x16
  bl Ljit_restore
  jit_emit cmp x16,0
  mov w0,0
  bl Ljit_guard
  bl Ljit_here
  ldr x1,[sp,8]
  bl Ljit_fix
  jit_emit b .
  bl Ljit_cold_end
  jit_emit mov x23,x16
  mov x24,0
1:
  add x1,sp,16
  ldrb w1,[x1,x24]
  tbnz w1,7,2f
  jit_ins str x0,[x23,32]
  orr w0,w0,w1
  b 3f
2:
  and w2,w1,31
  mov w1,30
  bl Ljit_default
  jit_ins str d30,[x23,32]
3:
  add w0,w0,w24,lsl 10
  bl Ljit_heap_store
  ldr x2,[sp,32]
  ldr x2,[x2,56]
  lsl x3,x24,3
  add x1,sp,16
  ldrb w1,[x1,x24]
  tbnz w1,7,31f
  bl Ljit_fact
  b 32f
31:
  bl Ljit_fact_any
32:
  add x24,x24,1
  ldr x0,[sp,40]
  cmp x24,x0
  b.LO 1b
  bl Ljit_allocg
  mov w24,w0
  jit_ins orr x0,x23,x27
  orr w0,w0,w24
  str w0,[J],4
  mov w0,JIT_VAL_FLAG_CREATED
  bl Ljit_def_g
  ldr x30,[sp],64
  ret
// For a numeric x ? x : 0, |x| > 0 keeps the bits of x. The mask
// clears both signs of zero and every NaN to positive zero.
Ljit_default:
  jit_emit fmov d31,xzr
  jit_ins facgt d30,d0,d31
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  mov w3,0
  jit_ins and v0.8b,v0.8b,v30.8b
  b Ljit_put
Ljit_op_BindThis:
  str x30,[sp,-16]!
  bl Ljit_op_NewResult
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  str x0,[sp,8]
  mov w2,w0
  mov w1,0
  mov w3,0
  jit_rrr cmp x0,x26
  mov w0,3
  bl Ljit_guard
  // An unbound this is undefined or a number of the engine, as in this_unbound.
  jit_emit ldr x17,[x20,FRAME_THIS]
  jit_emit lsr x30,x17,48
  jit_emit cmp x17,x25
  jit_emit ccmp x30,0,4,NE
  mov w0,1
  bl Ljit_guard
  ldr x1,[sp,8]
  jit_ins str x0,[x20,FRAME_THIS]
  orr w0,w0,w1
  str w0,[J],4
  // Other instructions read this from the frame.
  ldr x0,[CTX,JIT_NREGS]
  add x0,x0,FRAME_THIS/8
  mov x1,SLOT_SIZE
  madd x1,x0,x1,STA
  str xzr,[x1,STATE_SLOTS+SLOT_VALUE]
  jit_epoch
  ldr x30,[sp],16
  ret
Ljit_op_NewResult:
  str x30,[sp,-32]!
  ldr x0,[CTX,JIT_NREGS]
  mov x1,SLOT_SIZE
  madd x1,x0,x1,STA
  ldr w1,[x1,STATE_SLOTS+SLOT_VALUE]
  ldr x2,[CTX,JIT_VALUES]
  add x2,x2,x1,lsl 4
  ldr w1,[x2,JIT_VAL_FLAGS]
  tbnz w1,7,1f
  bl Ljit_greg
  str x0,[sp,8]
  // The interpreter tells other primitives from built-in functions.
  mov w2,w0
  mov w1,0
  mov w3,0
  jit_rrr cmp x0,x25
  ldr x2,[sp,8]
  jit_ins ccmp x0,x26,2,NE
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  mov w0,3
  bl Ljit_guard
  bl Ljit_allocg
  mov w24,w0
  ldrsh x9,[BCP]
  neg x9,x9
  jit_ins sub x16,x20,0
  orr w0,w0,w9,lsl 13
  str w0,[J],4
  jit_emit ldr x16,[x16,FRAME_THIS]
  ldr x2,[sp,8]
  mov w1,0
  mov w3,0
  jit_rrr cmp x0,x26
  ldr x2,[sp,8]
  mov w1,w24
  mov w3,16
  jit_rrr csel x0,x0,x16,HS
  mov w0,0
  bl Ljit_def_g
1:
  ldr x30,[sp],32
  ret

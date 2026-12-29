// Interpreter slots: calls, closures, contexts and property access. Keep opcode order.

interp_op Call,OP_Call
  ldrsh x9,[PC],2
  ldrh w10,[PC],10
Linterp_call_any:
  add x11,K,x9,lsl 3
  ldr x12,[x11,FRAME_CALLEE]
  eor x13,x12,FUNCTION_TAG
  sub x14,x13,S
  cmp x14,x24
  b.HS Linterp_record_native
  ldr x14,[x13,8]
  ldr x15,[x14,ENTRY_PC]
  adr x16,Linterp_enter
  cmp x15,x16
  b.NE Linterp_call_bound
  // Tell the machine code which function this call reaches: -1 for many.
  ldur x15,[PC,-8]
  cmp x15,x14
  b.EQ Linterp_call
  sub x9,PC,8
  b Linterp_record_target
interp_op Return,OP_Return
Linterp_return:
  ldr x9,[K,FRAME_RETURN]
  cbz x9,Linterp_leave
  ldr K,[K,FRAME_CALLER]
  mov PC,x9
  ldr x10,[K,FRAME_SP]
  str K,[S,INTERP_TOP]
  mov sp,x10
  tbnz x9,0,Linterp_return_jit
  interp_next
interp_op Undefs,OP_Undefs
  ldrsh x9,[PC],2
  ldrh w10,[PC],2
  add x11,K,x9,lsl 3
1:
  str JS_TAG,[x11],-8
  subs w10,w10,1
  b.NE 1b
  interp_next
interp_op Closure,OP_Closure
  ldr A,[PC],8
  interp_save
  bl Lclosure
  and x9,A,0xffffffffffff
  ldr x10,[K,FRAME_CONTEXT]
Linterp_closure_context:
  ldr x11,[x9,8]
  ldr w11,[x11,FNDESC_SKIP]
  cbz x11,2f
1:
  ldr x10,[x10]
  subs x11,x11,1
  b.NE 1b
2:
  str x10,[x9,32]
  mov ACC,A
  interp_next
interp_op LdaContext,OP_LdaContext
  ldrh w9,[PC],2
  ldrh w10,[PC],2
Linterp_load_context:
  ldr x11,[K,FRAME_CONTEXT]
Linterp_load_from:
  cbz x9,2f
1:
  ldr x11,[x11]
  subs x9,x9,1
  b.NE 1b
2:
  add x11,x11,x10,lsl 3
  ldr ACC,[x11,8]
  interp_next
interp_op StaContext,OP_StaContext
  ldrh w9,[PC],2
  ldrh w10,[PC],2
Linterp_store_context:
  ldr x11,[K,FRAME_CONTEXT]
Linterp_store_from:
  cbz x9,2f
1:
  ldr x11,[x11]
  subs x9,x9,1
  b.NE 1b
2:
  add x11,x11,x10,lsl 3
  str ACC,[x11,8]
  interp_next
interp_op PushContext,OP_PushContext
  ldrh w0,[PC],2
Linterp_push_context:
  interp_save
  add x2,x0,1
  lsl x2,x2,3
  allocate KIND_CONTEXT
  ldr x10,[K,FRAME_CONTEXT]
  str x10,[x2]
  add x11,x2,8
1:
  str JS_TAG,[x11],8
  subs x0,x0,1
  b.NE 1b
  str x2,[K,FRAME_CONTEXT]
  interp_next
interp_op GetNamed,OP_GetNamed
  b Linterp_get_miss
interp_op SetNamed,OP_SetNamed
  b Linterp_set_miss
interp_op GetKeyed,OP_GetKeyed
  // A dense array element.
  ldrsh x9,[PC]
  ldr x0,[K,x9,lsl 3]
  eor x1,x0,ARRAY_TAG
  sub x2,x1,S
  cmp x2,x24
  b.HS Linterp_get_keyed
  fmov d0,ACC
  fcvtzu x9,d0
  ucvtf d1,x9
  fcmp d0,d1
  b.NE Linterp_get_keyed
  ldr x10,[x1]
  cmp x9,x10
  b.HS Linterp_get_keyed
  ldr x11,[x1,16]
  add x13,JS_TAG,ArrayHole
  ldr x12,[x11,x9,lsl 3]
  cmp x12,x13
  b.EQ Linterp_get_keyed
  array_value x12
  mov ACC,x12
  add PC,PC,2
  interp_next
interp_op SetKeyed,OP_SetKeyed
  ldrsh x9,[PC]
  ldrsh x10,[PC,2]
  ldr x0,[K,x9,lsl 3]
  ldr x3,[K,x10,lsl 3]
  eor x1,x0,ARRAY_TAG
  sub x2,x1,S
  cmp x2,x24
  b.HS Linterp_set_keyed
  fmov d0,x3
  fcvtzu x9,d0
  ucvtf d1,x9
  fcmp d0,d1
  b.NE Linterp_set_keyed
  ldp x10,x11,[x1]
  cmp x9,x10
  b.HS Linterp_set_keyed
  tbnz x11,32,Linterp_set_keyed_far
  tst x11,FROZEN_FLAG
  b.NE Linterp_set_keyed
  ldr x12,[x1,16]
  tst x11,ELEMENT_KIND
  b.NE Linterp_set_number
  add x13,JS_TAG,ArrayHole
  ldr x14,[x12,x9,lsl 3]
  cmp x14,x13
  b.EQ Linterp_set_hole
Linterp_set_value:
  str ACC,[x12,x9,lsl 3]
  add PC,PC,4
  interp_next
interp_op New,OP_New
  b Linterp_new
interp_op Array,OP_Array
  b Linterp_array
interp_op Object,OP_Object
  interp_save
  mov A,JS_TAG
  mov C,Object
  bl Lunary
  mov ACC,A
  interp_next
interp_op DefineNamed,OP_DefineNamed
  interp_reg x4
  interp_const x1
  interp_save
  mov x0,ACC
  and x9,x1,0xffffffffffff
  str x9,[S,NAMED_STORE]
  mov x2,OwnData
  bl Lbinary
  str xzr,[S,NAMED_STORE]
  interp_next
interp_op GetNamedOwn,OP_GetNamedOwn
  ldrsh x9,[PC]
  ldr x11,[PC,8]
  ldr x0,[K,x9,lsl 3]
  eor x1,x0,OBJECT_TAG
  sub x2,x1,S
  cmp x2,x24
  b.HS Linterp_get_miss
  ldr x12,[x1,8]
  ldr w13,[PC,4]
  cmp x12,x11
  b.NE Linterp_get_miss
  ldr ACC,[x1,x13]
  add PC,PC,IC_GET
  interp_next
interp_op GetNamedProto,OP_GetNamedProto
  ldrsh x9,[PC]
  ldp x11,x12,[PC,8]
  ldr x0,[K,x9,lsl 3]
  eor x1,x0,OBJECT_TAG
  sub x2,x1,S
  cmp x2,x24
  b.HS Linterp_get_miss
  ldp x13,x14,[x1,8]
  ldr x15,[x1]
  cmp x13,x11
  ccmp x14,x12,0,EQ
  ccmp x15,0,0,EQ
  b.NE Linterp_get_miss
  ldr x11,[PC,24]
  eor x12,x12,OBJECT_TAG
  ldr w14,[PC,4]
  ldr x13,[x12,8]
  cmp x13,x11
  b.NE Linterp_get_miss
  ldr ACC,[x12,x14]
  add PC,PC,IC_GET
  interp_next
interp_op SetNamedOwn,OP_SetNamedOwn
  ldrsh x9,[PC]
  ldr x11,[PC,8]
  ldr x0,[K,x9,lsl 3]
  eor x1,x0,OBJECT_TAG
  sub x2,x1,S
  cmp x2,x24
  b.HS Linterp_set_miss
  ldr x12,[x1,8]
  ldr w13,[PC,4]
  cmp x12,x11
  b.NE Linterp_set_miss
  str ACC,[x1,x13]
  sub x10,x13,OBJ_HEADER
  b Linterp_store_fact
interp_op SetNamedAdd,OP_SetNamedAdd
  // Add a field: the receiver and its prototypes are as they were.
  ldrsh x9,[PC]
  ldp x11,x12,[PC,8]
  ldr x0,[K,x9,lsl 3]
  eor x1,x0,OBJECT_TAG
  sub x2,x1,S
  cmp x2,x24
  b.HS Linterp_set_miss
  ldp x13,x14,[x1,8]
  ldp x15,x16,[PC,24]
  cmp x13,x11
  ccmp x14,x15,0,EQ
  b.NE Linterp_set_miss
  ldr x9,[x1]
  ldr x10,[x1,NONEXT]
  eor x15,x15,OBJECT_TAG
  and x10,x10,1
  orr x9,x9,x10
  cbnz x9,Linterp_set_miss
  mov x11,PC
  b Linterp_set_add
// The record is four registers: key cursor, key end, object, current
// object in the prototype chain. The acc is undefined at the end.
interp_op ForIn,OP_ForIn
  ldrsh x9,[PC],2
  add x0,K,x9,lsl 3
  interp_save
  bl Lfor_in_next
  mov ACC,x0
  ldrsw x11,[PC],4
  cmp x0,JS_TAG
  b.NE 1f
  add PC,PC,x11,lsl 1
1:
  interp_next
interp_op JmpIfNotSmi,OP_JmpIfNotSmi
  ldrsh x9,[PC],2
  ldrsw x11,[PC],4
  scvtf d0,x9
  fmov x10,d0
  cmp x10,ACC
  b.EQ 1f
  add PC,PC,x11,lsl 1
1:
  interp_next
interp_op JitResume,OP_JitResume
  add x9,PC,3
  and x9,x9,-4
  br x9

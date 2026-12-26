// Interpreter slots: rewritten forms chosen from feedback. Keep opcode order.

.macro interp_any name,number,token
interp_op \name,\number
  interp_reg x0
  mov x2,\token
  b Linterp_binary_slow
.endm
interp_any AddAny,OP_AddAny,43
interp_any SubAny,OP_SubAny,45
interp_any MulAny,OP_MulAny,42
interp_any DivAny,OP_DivAny,47
interp_any TestLtAny,OP_TestLtAny,60
interp_any TestGtAny,OP_TestGtAny,62
interp_any TestLeAny,OP_TestLeAny,165
interp_any TestGeAny,OP_TestGeAny,166
interp_any TestEqAny,OP_TestEqAny,161
interp_any TestNeAny,OP_TestNeAny,162
interp_any TestSeqAny,OP_TestSeqAny,163
interp_any TestSneAny,OP_TestSneAny,164
interp_op RegExp,OP_RegExp
  interp_const A
Linterp_new_regexp:
  interp_save
  bl Lregexp_new
  mov ACC,A
  interp_next
interp_op DefineOwn,OP_DefineOwn
  interp_reg x4
  interp_const x1
Linterp_define_own:
  ldrh w2,[PC],2
  interp_save
  mov x0,ACC
  bl Lbinary
  interp_next
interp_op CreateArguments,OP_CreateArguments
  b Linterp_create_arguments
interp_op SetNamedStrict,OP_SetNamedStrict
  interp_reg x2
  interp_const x1
  interp_save
  mov x0,ACC
  and x9,x1,0xffffffffffff
  str x9,[S,NAMED_STORE]
  bl Lset_index_value
  str xzr,[S,NAMED_STORE]
  add PC,PC,IC_SET-4
  cmn x3,1
  b.EQ Linterp_write_failed
  interp_next
interp_op SetKeyedStrict,OP_SetKeyedStrict
  interp_reg C
  interp_reg B
  interp_save
  mov A,ACC
  bl Lset_index_value
  cmn D,1
  b.EQ Linterp_write_failed
  interp_next
interp_op GetNamedChain,OP_GetNamedChain
  b Linterp_get_chain
interp_op GetNamedPoly,OP_GetNamedPoly
  b Linterp_get_poly
interp_op GetNamedMega,OP_GetNamedMega
  interp_save
  ldrsh x9,[PC]
  ldrh w10,[PC,2]
  ldr x11,[K,FRAME_CONSTS]
  ldr x0,[K,x9,lsl 3]
  add x1,x11,x10,lsl 3
  bl Linterp_get_mega
  mov ACC,x0
  add PC,PC,IC_GET
  interp_next
interp_op GetArrayLength,OP_GetArrayLength
  ldrsh x9,[PC]
  ldr x0,[K,x9,lsl 3]
  eor x1,x0,ARRAY_TAG
  sub x2,x1,S
  cmp x2,x24
  b.HS Linterp_length_other
  array_length x9,x1,x10
  ucvtf d0,x9
  fmov ACC,d0
  add PC,PC,IC_GET
  interp_next
interp_op GetNamedOutline,OP_GetNamedOutline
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
  ldr x14,[x1,32]
  ldr ACC,[x14,x13]
  add PC,PC,IC_GET
  interp_next
interp_op GetNamedSame,OP_GetNamedSame
  ldrsh x9,[PC]
  ldr x11,[PC,16]
  ldr w13,[PC,4]
  ldr x0,[K,x9,lsl 3]
  ldr x14,[S,MEMBER_EPOCH]
  ldr x15,[PC,24]
  cmp x0,x11
  b.NE Linterp_get_miss
  cmp w13,w14
  b.NE Linterp_get_miss
  ldr ACC,[x15]
  add PC,PC,IC_GET
  interp_next
interp_op NewObject,OP_NewObject
  interp_const B
  interp_save
  bl Lnew_shape
  mov ACC,A
  interp_next
interp_op InitField,OP_InitField
  interp_reg x9
  ldrh w10,[PC],2
  and x9,x9,0xffffffffffff
  str ACC,[x9,x10]
  interp_next
interp_op GetNamedArray,OP_GetNamedArray
  b Linterp_get_array
interp_op GetNamedOne,OP_GetNamedOne
  b Linterp_get_one
interp_op GetNamedFn,OP_GetNamedFn
  b Linterp_get_fn
interp_op CallEval,OP_CallEval
  ldrsh x9,[PC],2
  ldrh w10,[PC],12
  add x11,K,x9,lsl 3
  ldr x12,[x11,FRAME_CALLEE]
  tagged x13,NativeRef+Eval
  cmp x12,x13
  b.EQ Linterp_call_eval
  tbz x10,15,Linterp_call_any
  ldr x13,[x11,FRAME_THIS]
  adr x15,Ldispatch
  interp_save
  bl Linterp_spread_call
  interp_next
interp_op EvalVar,OP_EvalVar
  b Linterp_eval_var
interp_op SetNamedOutline,OP_SetNamedOutline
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
  ldr x14,[x1,32]
  str ACC,[x14,x13]
  mov x10,x13
  b Linterp_store_fact
interp_any BitOrAny,OP_BitOrAny,124
interp_any BitAndAny,OP_BitAndAny,38
interp_any BitXorAny,OP_BitXorAny,94
interp_any ShlAny,OP_ShlAny,168
interp_any SarAny,OP_SarAny,169
interp_any ShrAny,OP_ShrAny,170
.macro interp_typed_get k,nan,load:vararg
interp_op GetTyped\k,OP_GetTyped+\k
  mov w12,TypedMarker+\k
  bl Linterp_typed_get
  \load
  .if \nan
  fcmp d0,d0
  mov x13,NaNValue
  fmov ACC,d0
  csel ACC,ACC,x13,VC
  .else
  scvtf d0,x12
  fmov ACC,d0
  .endif
  add PC,PC,2
  interp_next
.endm
interp_typed_get 0,0,ldrsb x12,[x11,x9]
interp_typed_get 1,0,ldrb w12,[x11,x9]
interp_typed_get 2,0,ldrb w12,[x11,x9]
interp_typed_get 3,0,ldrsh x12,[x11,x9,lsl 1]
interp_typed_get 4,0,ldrh w12,[x11,x9,lsl 1]
interp_typed_get 5,0,ldrsw x12,[x11,x9,lsl 2]
interp_typed_get 6,0,ldr w12,[x11,x9,lsl 2]
interp_op GetTyped7,OP_GetTyped+7
  mov w12,TypedMarker+7
  bl Linterp_typed_get
  ldr s0,[x11,x9,lsl 2]
  fcvt d0,s0
  fcmp d0,d0
  mov x13,NaNValue
  fmov ACC,d0
  csel ACC,ACC,x13,VC
  add PC,PC,2
  interp_next
interp_typed_get 8,1,ldr d0,[x11,x9,lsl 3]
.macro interp_typed_set k,store:vararg
interp_op SetTyped\k,OP_SetTyped+\k
  mov w12,TypedMarker+\k
  bl Linterp_typed_set
#ifdef __ARM_FEATURE_JCVT
  fjcvtzs w12,d0
#else
  mov A,ACC
  bl Lto_int32
  mov w12,w0
#endif
  \store
  add PC,PC,4
  interp_next
.endm
interp_typed_set 0,strb w12,[x11,x9]
interp_typed_set 1,strb w12,[x11,x9]
interp_op SetTyped2,OP_SetTyped+2
  mov w12,TypedMarker+2
  bl Linterp_typed_set
  // Round to even. NaN and negative numbers give zero.
  fcvtnu d0,d0
  uqxtn s0,d0
  uqxtn h0,s0
  uqxtn b0,h0
  str b0,[x11,x9]
  add PC,PC,4
  interp_next
interp_typed_set 3,strh w12,[x11,x9,lsl 1]
interp_typed_set 4,strh w12,[x11,x9,lsl 1]
interp_typed_set 5,str w12,[x11,x9,lsl 2]
interp_typed_set 6,str w12,[x11,x9,lsl 2]
interp_op SetTyped7,OP_SetTyped+7
  mov w12,TypedMarker+7
  bl Linterp_typed_set
  fcvt s0,d0
  str s0,[x11,x9,lsl 2]
  add PC,PC,4
  interp_next
interp_op SetTyped8,OP_SetTyped+8
  mov w12,TypedMarker+8
  bl Linterp_typed_set
  str d0,[x11,x9,lsl 3]
  add PC,PC,4
  interp_next

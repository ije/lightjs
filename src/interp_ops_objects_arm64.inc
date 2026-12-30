// Interpreter slots: allocation, spread, classes, generators and arguments. Keep opcode order.

interp_op NewResult,OP_NewResult
  ldrsh x9,[PC],2
  cmp ACC,ARRAY_TAG
  b.HS 1f
  cmp ACC,JS_TAG
  b.NE Linterp_new_primitive
  add x9,K,x9,lsl 3
  ldr ACC,[x9,FRAME_THIS]
  cmp ACC,ARRAY_TAG
  b.LO Linterp_new_unbound
1:
  interp_next
interp_op InstanceOf,OP_InstanceOf
  ldrsh x9,[PC]
  interp_save
  mov x0,ACC
  ldr x1,[K,x9,lsl 3]
  mov x2,PC
  bl Linterp_instance
  mov ACC,x0
  add PC,PC,IC_INSTANCE
  interp_next
interp_op GetTypedField,OP_GetTypedField
  ldrsh x9,[PC]
  ldr x0,[K,x9,lsl 3]
  eor x1,x0,OBJECT_TAG
  sub x2,x1,S
  cmp x2,x24
  b.HS Linterp_get_miss
  ldp x10,x11,[x1]
  ldr x14,[x1,PROTO]
  ldr w12,[PC,4]
  ldr x13,[S,MEMBER_EPOCH]
  ldp x16,x15,[PC,8]
  cmp x11,TypedMarker
  ccmp x10,0,0,EQ
  ccmp w12,w13,0,EQ
  ccmp x14,x15,0,EQ
  b.NE Linterp_get_miss
  cmp x16,364
  b.NE Linterp_get_typed_info
  ldr x9,[x1,TYPED_COUNT]
Linterp_get_typed_number:
  ucvtf d0,x9
  fmov ACC,d0
Linterp_get_typed_done:
  add PC,PC,IC_GET
  interp_next
interp_op GetNamedStr,OP_GetNamedStr
  ldrsh x9,[PC]
  ldr x0,[K,x9,lsl 3]
  lsr x9,x0,48
  mov w10,0xfffa
  cmp w9,w10
  b.NE Linterp_get_miss
  b Linterp_get_guards
interp_op GetNamedKind,OP_GetNamedKind
  b Linterp_get_kind
interp_op SetNamedPoly,OP_SetNamedPoly
  ldrsh x9,[PC]
  ldr w10,[PC,4]
  ldr x0,[K,x9,lsl 3]
  eor x1,x0,OBJECT_TAG
  sub x2,x1,S
  cmp x2,x24
  b.HS Linterp_set_miss
  ldr x12,[x1,8]
  cbz w10,Linterp_poly_add
  add x11,PC,IC_SET_KINDS
  mov x13,0
1:
  ldr x14,[x11,x13,lsl 3]
  cmp x12,x14
  b.EQ 2f
  add x13,x13,1
  cmp x13,x10
  b.LO 1b
  b Linterp_poly_add
2:
  add x11,PC,IC_SET_OFFSETS
  ldr w10,[x11,x13,lsl 2]
  mov x11,OUTLINE_KIND
  cmp x11,x12,lsr 48
  b.NE 3f
  ldr x1,[x1,OBJ_HEADER]
  str ACC,[x1,x10]
  b Linterp_store_fact
3:
  str ACC,[x1,x10]
  sub x10,x10,OBJ_HEADER
  b Linterp_store_fact
interp_op Forward,OP_Forward
  ldr x12,[K,FRAME_ARGS]
  mov x9,NativeApply
  add x9,x9,JS_TAG
  cmp ACC,x9
  b.NE Linterp_forward_custom
  mov x0,K
Linterp_forward_values:
  // Put the callee below all saved inputs.
  ldr x10,[K,FRAME_ARGC]
  sub x11,sp,80
  sub x9,x11,x10,lsl 3
  and x9,x9,-16
  add x16,x9,STACK_BUDGET
  cmp x16,BP
  b.LO Linterp_overflow
  mov sp,x9
  ldr x9,[K,FRAME_THIS]
  stp x9,x12,[x11,FRAME_THIS]
  mov x1,x11
  mov x2,x10
  cbz x2,Linterp_call_target
1:
  ldr x9,[x0,-8]!
  str x9,[x1,-8]!
  subs x2,x2,1
  b.NE 1b
  b Linterp_call_target
interp_op Argument,OP_Argument
  ldrh w9,[PC],2
  ldr x10,[K,FRAME_ARGC]
  cbz w9,1f
  cmp x9,x10
  b.HI 2f
  sub x9,K,x9,lsl 3
  ldr ACC,[x9]
  interp_next
1:
  ucvtf d0,x10
  fmov ACC,d0
  interp_next
2:
  ldr x10,[S,INDEXED_PROTO]
  cbnz x10,Linterp_argument_miss
  mov ACC,JS_TAG
  interp_next
interp_op CloneArray,OP_CloneArray
  interp_const A
  interp_save
  ldr x9,[A]
  blr x9
  mov ACC,A
  interp_next
interp_op DefineKeyed,OP_DefineKeyed
  interp_reg x4
  interp_reg x1
  b Linterp_define_own
interp_op KeyPrimitive,OP_KeyPrimitive
  interp_reg x1
  cmp ACC,JS_TAG
  b.LO 1f
  interp_save
  sub x1,x1,JS_TAG
  cmp x1,1
  b.LS Lthrow_key_primitive
  mov A,ACC
  mov B,2
  bl Lto_primitive
  mov ACC,A
1:
  interp_next
interp_op SpreadAppend,OP_SpreadAppend
  ldrsh x9,[PC],2
  interp_save
  bl Linterp_spread_append
  interp_next
interp_op SpreadCall,OP_SpreadCall
  interp_reg x12
  interp_reg x13
  adr x15,Ldispatch
  interp_save
  bl Linterp_spread_call
  interp_next
interp_op SpreadNew,OP_SpreadNew
  interp_reg x12
  mov x13,JS_TAG
  adr x15,Lconstruct
  interp_save
  bl Linterp_spread_call
  interp_next
interp_op NewTarget,OP_NewTarget
  // Only construction through Ldispatch has a target in its host frame.
  ldr x10,[K,FRAME_CONSTS]
  ldr x10,[x10,CODE_HDR_DESC]
  ldr x9,[x10,FLAGS]
  ldr ACC,[K,FRAME_CALLEE]
  tst x9,FUSED_TARGET
  b.NE 1f
  mov ACC,JS_TAG
  ldr x9,[K,FRAME_RETURN]
  cbnz x9,1f
  ldr x9,[K,FRAME_CALLER]
  ldr x10,[x10,FRAME_SIZE]
  add x9,x9,x10
  ldur ACC,[x9,-16]
1:
  interp_next
interp_op TailEval,OP_TailEval
  ldrsh x9,[PC],2
  ldrh w10,[PC],12
  add x11,K,x9,lsl 3
  ldr x12,[x11,FRAME_CALLEE]
  tagged x13,NativeRef+Eval
  cmp x12,x13
  b.EQ Linterp_call_eval
  tbz x10,15,Linterp_tail_call
  ldr x13,[x11,FRAME_THIS]
  b Linterp_spread_tail
interp_op SpreadTail,OP_SpreadTail
  interp_reg x12
  interp_reg x13
Linterp_spread_tail:
  and x9,ACC,0xffffffffffff
  ldr x10,[x9]
  ldr x14,[x9,16]
  sub x11,sp,80
  sub x9,x11,x10,lsl 3
  and x9,x9,-16
  add x16,x9,STACK_BUDGET
  cmp x16,BP
  b.LO Linterp_overflow
  mov sp,x9
  stp x13,x12,[x11,FRAME_THIS]
  mov x0,x11
  mov x1,x10
  cbz x1,Linterp_tail_call
1:
  ldr x9,[x14],8
  str x9,[x0,-8]!
  subs x1,x1,1
  b.NE 1b
  b Linterp_tail_call
interp_op With,OP_With
  interp_save
  mov A,ACC
  bl Lwith_object
  mov ACC,A
  interp_next
interp_op IterOpen,OP_IterOpen
  ldrsh x9,[PC],2
  add x17,K,x9,lsl 3
  mov x16,ACC
  bl Linterp_jit_iter_open
  b.EQ 1f
  mov B,x17
  interp_save
  bl Literation_open
1:
  interp_next
interp_op IterNext,OP_IterNext
  ldrsh x9,[PC],2
  add B,K,x9,lsl 3
  interp_save
  bl Literation_next
  mov ACC,A
  ldrsw x9,[PC],4
  cbnz B,1f
  add PC,PC,x9,lsl 1
1:
  interp_next
interp_op IterClose,OP_IterClose
  ldrsh x9,[PC],2
  add x17,K,x9,lsl 3
  bl Linterp_jit_iter_close
  b.EQ 1f
  mov B,x17
  interp_save
  bl Linterp_iterator_close
1:
  interp_next
interp_op RequireObject,OP_RequireObject
  sub x9,ACC,JS_TAG
  cmp x9,1
  b.HI 1f
  interp_save
  b Lthrow_destructure
1:
  interp_next
.macro interp_bind_op name,op,helper
  interp_op \name,\op
  ldrsh x9,[PC],2
  add B,K,x9,lsl 3
  interp_save
  bl \helper
  mov ACC,A
  interp_next
.endm
  interp_bind_op BindNext,OP_BindNext,Ldestructure_next
  interp_bind_op BindSkip,OP_BindSkip,Ldestructure_skip
  interp_bind_op BindRest,OP_BindRest,Ldestructure_collect
  interp_bind_op CopyRest,OP_CopyRest,Ldestructure_rest
interp_op TDZ,OP_TDZ
  add x9,JS_TAG,ArrayHole
  cmp ACC,x9
  b.NE 1f
  interp_save
  b Lthrow_uninitialized
1:
  interp_next
interp_op RestArgs,OP_RestArgs
  ldrsh x9,[PC],2
Linterp_rest_args:
  interp_save
  bl Linterp_rest_array
  mov ACC,A
  interp_next
interp_op ClassStart,OP_ClassStart
  and x9,ACC,0xffffffffffff
  ldr x9,[x9]
  str xzr,[x9,24]
  ldr ACC,[x9,16]
  interp_next
interp_op ClassMember,OP_ClassMember
  interp_reg E
  sub x9,x9,1
  ldr F,[K,x9,lsl 3]
  add G,K,x9,lsl 3
  interp_reg B
  ldrh w2,[PC],2
  mov A,ACC
  interp_save
  cmp C,32
  b.LO 1f
  add D,K,x9,lsl 3
  b Linterp_decorate
1:
  bl Lclass_member
  interp_next
interp_op ClassFinish,OP_ClassFinish
  interp_reg E
  sub x9,x9,1
  ldr C,[K,x9,lsl 3]
  and E,E,0xffffffffffff
  ldr B,[E,STATIC_LIST]
  str C,[E,CLASS_HOME]
  cbz B,1f
  mov A,ACC
  interp_save
  bl Lclass_fields
  mov ACC,A
1:
  interp_next
interp_op JmpIfPresent,OP_JmpIfPresent
  sub x9,ACC,JS_TAG
  cmp x9,1
  b.HI Linterp_op_Jmp
  add PC,PC,4
  interp_next
interp_op JmpIfNullish,OP_JmpIfNullish
  sub x9,ACC,JS_TAG
  cmp x9,1
  b.LS Linterp_op_Jmp
  add PC,PC,4
  interp_next
interp_op SuperRead,OP_SuperRead
  b Linterp_super_read
interp_op SuperPrepare,OP_SuperPrepare
  ldr x9,[ACC,SELF]
  eor x9,x9,FUNCTION_TAG
  ldr ACC,[x9,PROTO]
  interp_next
interp_op SuperCall,OP_SuperCall
  ldrsh x9,[PC],2
  interp_save
  bl Linterp_jit_super_call
  interp_next
interp_op GenStart,OP_GenStart
  interp_save
  b Linterp_gen_start
interp_op GenYield,OP_GenYield
  b Linterp_gen_yield
interp_op GenDelegate,OP_GenDelegate
  interp_save
  b Linterp_gen_delegate
Linterp_gen_next:
  interp_next
interp_op SuperRef,OP_SuperRef
  ldrsh x9,[PC],2
  add E,K,x9,lsl 3
  b Linterp_super_ref
interp_op SuperSet,OP_SuperSet
  ldrsh x9,[PC],2
  add E,K,x9,lsl 3
  b Linterp_super_set
interp_op AsyncYield,OP_AsyncYield
  b Linterp_async_yield
interp_op PrivateBrand,OP_PrivateBrand
  interp_save
  mov A,ACC
  bl Lprivate_new
  mov ACC,A
  interp_next
interp_op AsyncOpen,OP_AsyncOpen
  interp_save
  b Linterp_async_open
interp_op AsyncNext,OP_AsyncNext
  interp_save
  b Linterp_async_next
interp_op AsyncValue,OP_AsyncValue
  interp_save
  b Linterp_async_value
interp_op AsyncClose,OP_AsyncClose
  interp_save
  b Linterp_async_close
interp_op AsyncClosed,OP_AsyncClosed
  interp_save
  b Linterp_async_closed
interp_op Import,OP_Import
  interp_reg A
  mov B,ACC
  interp_const C
  interp_save
  bl Ldynamic_import
  mov ACC,A
  interp_next
interp_op Indirect,OP_Indirect
  ldr ACC,[ACC]
  interp_next
interp_op ResetIteration,OP_ResetIteration
  b Linterp_reset_iteration
interp_op LdaCell,OP_LdaCell
  b Linterp_load_cell
interp_op StaCell,OP_StaCell
  b Linterp_store_cell
interp_op ResourceOpen,OP_ResourceOpen
  interp_save
  b Linterp_resource_open
interp_op ResourceUse,OP_ResourceUse
  interp_save
  b Linterp_resource_use
interp_op ResourceClose,OP_ResourceClose
  interp_save
  b Linterp_resource_close
interp_op DerivedThis,OP_DerivedThis
  ldr ACC,[ACC,RECEIVER]
  str ACC,[K,FRAME_THIS]
  interp_next
interp_op WrapArray,OP_WrapArray
  interp_save
  ldr w1,[PC],4
  mov A,ACC
  bl Larray_wrap
  mov ACC,A
  interp_next
interp_op SaveArgs,OP_SaveArgs
  b Linterp_save_args
interp_op ArgLength,OP_ArgLength
  ldr x13,[K,FRAME_ARGS]
  cmp x13,OBJECT_TAG
  b.HS Linterp_args_length_slow
  ldr x10,[K,FRAME_ARGC]
  ucvtf d0,x10
  fmov ACC,d0
  interp_next
interp_op ArgAt,OP_ArgAt
  ldr x13,[K,FRAME_ARGS]
  cmp x13,OBJECT_TAG
  b.HS Linterp_args_at_slow
  fmov d0,ACC
  fcvtzu x9,d0
  ucvtf d1,x9
  fcmp d0,d1
  ldr x10,[K,FRAME_ARGC]
  ccmp x9,x10,2,EQ
  b.HS Linterp_args_at_slow
  sub x9,x13,x9,lsl 3
  ldur ACC,[x9,-8]
  interp_next
interp_op LdaWide,OP_LdaWide
  ldr w9,[PC],4
  ldr x10,[K,FRAME_CONSTS]
  ldr ACC,[x10,x9,lsl 3]
  interp_next
interp_op Wide,OP_Wide
  b Linterp_wide
interp_op IsNumber,OP_IsNumber
  cmp ACC,JS_TAG
  interp_bool LO
  interp_next
interp_op JmpArrays,OP_JmpArrays
  ldr x9,[S,ITERATION_CHANGED]
  cbz x9,Linterp_op_Jmp
  add PC,PC,4
  interp_next
interp_op GetPrivate,OP_GetPrivate
  ldrsh x9,[PC]
  ldr x0,[K,x9,lsl 3]
  private_field ACC,Linterp_private_other
  ldrh w10,[PC,PRIVATE_SITE_RECORD]
  cbnz w10,Linterp_private_other
  ldr ACC,[x1,x5]
  add PC,PC,GET_PRIVATE_BYTES
  interp_next
interp_op SetPrivate,OP_SetPrivate
  ldrsh x9,[PC]
  ldrsh x10,[PC,2]
  ldr x0,[K,x9,lsl 3]
  ldr x5,[K,x10,lsl 3]
  private_field x5,Linterp_private_other_set
  str ACC,[x1,x5]
  add PC,PC,SET_PRIVATE_BYTES
  interp_next
interp_op HasPrivate,OP_HasPrivate
  interp_reg B
  mov C,ACC
  bl Lprivate_test
  cmp D,1
  b.HI Linterp_private_has
  interp_bool EQ
  interp_next
interp_op Debug,OP_Debug
  b Linterp_debug
interp_op SuperBase,OP_SuperBase
  ldrh w9,[PC],2
  ldr x2,[K,FRAME_CALLEE]
  and x10,x2,0xffffffffffff
  cmp w9,SUPER_CLASS
  b.HI 1f
  b.EQ 2f
  ldr x10,[x10,HOME_OBJECT]
  cbz x10,Linterp_super_homeless
  and x10,x10,0xffffffffffff
1:
  ldr ACC,[x10,PROTO]
  interp_next
2:
  ldr x10,[x10,CLASS_HOME]
  eor x10,x10,OBJECT_TAG
  sub x11,x10,S
  cmp x11,x24
  b.LO 1b
  b Linterp_class_home
interp_op SuperNew,OP_SuperNew
  ldrsh x9,[PC],2
  ldrh w10,[PC],10
  add x11,K,x9,lsl 3
  b Linterp_super_new
interp_op SuperForward,OP_SuperForward
  ldrsh x9,[PC],IC_SUPER
  add x11,K,x9,lsl 3
  b Linterp_super_forward
interp_op BindThis,OP_BindThis
  ldrsh x9,[PC],2
  add x9,K,x9,lsl 3
  ldr E,[x9,FRAME_THIS]
  cmp ACC,JS_TAG
  csel x9,E,ACC,EQ
  cmp x9,ARRAY_TAG
  b.LO Linterp_bind_this
  ldr x10,[K,FRAME_THIS]
  lsr x11,x10,48
  cmp x10,JS_TAG
  ccmp x11,0,4,NE
  b.NE Linterp_bind_this
  mov ACC,x9
  str ACC,[K,FRAME_THIS]
  interp_next
interp_op CheckThis,OP_CheckThis
  cmp ACC,ARRAY_TAG
  b.LO Linterp_check_this
  interp_next
interp_op ClassFields,OP_ClassFields
  b Linterp_class_fields
interp_op IsType,OP_IsType
  ldrh w9,[PC],2
  mov x16,ACC
  bl Linterp_jit_type
  cmp x17,x9
  interp_bool EQ
  interp_next
interp_op JmpFused,OP_JmpFused
  ldr x9,[K,FRAME_CONSTS]
  ldr x9,[x9,CODE_HDR_UNFUSED]
  cbz x9,Linterp_op_Jmp
  add PC,PC,4
  interp_next
interp_op NewContext,OP_NewContext
  ldrh w9,[PC],2
  ldrh w0,[PC],2
  ldr x10,[K,FRAME_CONSTS]
  ldr ACC,[x10,x9,lsl 3]
  cbz w0,2f
  interp_save
  add x2,x0,1
  lsl x2,x2,3
  allocate KIND_CONTEXT
  str ACC,[x2]
  add x11,x2,8
1:
  str JS_TAG,[x11],8
  subs x0,x0,1
  b.NE 1b
  mov ACC,x2
2:
  interp_next
interp_op LdaIn,OP_LdaIn
  ldrsh x9,[PC],2
  ldrh w10,[PC],2
  ldr x11,[K,x9,lsl 3]
  add x11,x11,x10,lsl 3
  ldr ACC,[x11,8]
  interp_next
interp_op StaIn,OP_StaIn
  ldrsh x9,[PC],2
  ldrh w10,[PC],2
  ldr x11,[K,x9,lsl 3]
  add x11,x11,x10,lsl 3
  str ACC,[x11,8]
  interp_next
interp_op ClosureIn,OP_ClosureIn
  ldur A,[PC,2]
  interp_save
  bl Lclosure
  ldrsh x10,[PC],10
  and x9,A,0xffffffffffff
  ldr x10,[K,x10,lsl 3]
  b Linterp_closure_context
interp_op ApplyArgs,OP_ApplyArgs
  interp_reg x12
Linterp_apply_values:
  ldr x0,[K,FRAME_ARGS]
  cmp x0,OBJECT_TAG
  b.HS Linterp_apply_object
  mov x9,NativeApply
  add x9,x9,JS_TAG
  cmp ACC,x9
  b.EQ Linterp_forward_values
  b Linterp_apply_materialize
interp_op LocalClosure,OP_LocalClosure
  b Linterp_op_Closure
interp_op LdaOuter,OP_LdaOuter
  ldrh w0,[PC],2
  bl Linterp_outer_context
  b Linterp_load_from
interp_op StaOuter,OP_StaOuter
  ldrh w0,[PC],2
  bl Linterp_outer_context
  b Linterp_store_from
interp_op SuperSetter,OP_SuperSetter
  ldr x12,[PC,4]
  ldrsh x9,[PC]
  ldr C,[K,x9,lsl 3]
  cbz x12,Linterp_find_setter
  ldp x13,x14,[x12]
  ldr x16,[S,MEMBER_EPOCH]
  cmp C,x13
  ccmp x14,x16,0,EQ
  b.NE Linterp_find_setter
  ldr D,[x12,SETTER_SLOT]
  cbz D,Linterp_super_store
  ldr x9,[D,PROP_FLAGS]
  tbz x9,0,Linterp_find_setter
  ldr x9,[D,PROP_SETTER]
  cmp x9,FUNCTION_TAG
  b.LO Linterp_find_setter
  mov ACC,x9
  add PC,PC,IC_SETTER
  interp_next
interp_op SuperSpread,OP_SuperSpread
  ldrsh x9,[PC],IC_SUPER
  add x11,K,x9,lsl 3
  ldr x12,[x11,FRAME_CALLEE]
  mov x13,JS_TAG
  adr x15,Lsuper_new
  interp_save
  bl Linterp_spread_call
  interp_next
interp_op DefinePrivate,OP_DefinePrivate
  interp_const x5
  ldrh w10,[PC],2
  ldrh w11,[PC],2
  bl Linterp_define_private
  interp_next
interp_op SpreadGuard,OP_SpreadGuard
  interp_save
  ldr A,[K,FRAME_CALLEE]
  untag A
  bl Lspread_guard
  mov ACC,A
  interp_next
interp_op Require,OP_Require
  interp_save
  b Linterp_require
// In reach of the test in SetKeyed.
Linterp_set_keyed_far:
  b Linterp_set_keyed
interp_op Suppress,OP_Suppress
  interp_save
  b Linterp_suppress
interp_op Concat,OP_Concat
  mov C,JOIN_NEW
  b Linterp_join
interp_op Append,OP_Append
  mov C,JOIN_APPEND
Linterp_join:
  ldrsh x9,[PC],2
  ldrh wb,[PC],2
  interp_save
  add A,K,x9,lsl 3
  bl Ljoin_values
  mov ACC,A
  interp_next
interp_op CaseIndex,OP_CaseIndex
  ldrh w9,[PC],2
  ldr x10,[K,FRAME_CONSTS]
  add x1,x10,x9,lsl 3
  interp_save
  mov x0,ACC
  bl Lcase_index
  mov ACC,x0
  interp_next
interp_op CopyFields,OP_CopyFields
  interp_save
  mov A,ACC
  mov B,PC
  bl Lcopy_fields
  mov ACC,A
  add PC,PC,IC_COPY
  interp_next
interp_op GetText,OP_GetText
  ldrsh x9,[PC]
  ldr x16,[K,x9,lsl 3]
  // Another receiver keeps the form for the next string and for machine code.
  asr x9,x16,47
  add x9,x9,12
  cmp x9,1
  b.HI Linterp_op_GetKeyed
  fmov d0,ACC
  fcvtzu x17,d0
  ucvtf d1,x17
  fcmp d0,d1
  b.NE Linterp_get_keyed
  mov x0,ACC
  bl Linterp_text_at
  csel ACC,x16,x0,LO
  b.HS Linterp_get_keyed
  add PC,PC,2
  interp_next
.p2align INTERP_SLOT_SHIFT
Linterp_ops_end:
// The slots must match the opcode numbers in engine.h.
Linterp_ops_size:
  .long Linterp_ops_end-Linterp_ops
  .long OP_COUNT<<INTERP_SLOT_SHIFT

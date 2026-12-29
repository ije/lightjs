// x64 bytecode interpreter. K is the frame, J the pc, and R the accumulator.
// Dispatch leaves J and INTERP_PC at the operands (opcode at J-2).
.macro interp_const dst
  movzx edi,word ptr [J]
  add J,2
  mov H,[K+FRAME_CONSTS]
  mov \dst,[H+T*8]
.endm
.macro interp_reg dst
  movsx T,word ptr [J]
  add J,2
  mov \dst,[K+T*8]
.endm
// Bytes that Linterp_run puts between its return address and the registers
#define RUN_RECORD 144
// Ldispatch supplies the receiver, callee, argument count and argument pairs.
wasm_entry js_interp_start
Linterp_main:
  mov E,[S+PRELUDE_DESC]
  test E,E
  jz 1f
  entry
  xor A,A
  call Linterp_run
  call Lscript_globals
  pop R
1:
  mov E,[S+SCRIPT_DESC]
  xor A,A
  jmp Linterp_run
Linterp_class_enter:
  mov E,[K+SELF]
  mov F,E
  untag E
  mov E,[E+8]
  test qword ptr [E+FLAGS],FUSED_TARGET
  jz Linterp_run
  mov G,[E+FRAME_SIZE]
  cmp F,[K+G-16]
  je Linterp_run
  mov E,[E+FNDESC_FUSED]
  jmp Linterp_run
Linterp_enter:
  mov E,[K+SELF]
  untag E
  mov E,[E+8]
// Run a function in a new frame with a handler. Nothing changes before the
// stack check, as the handler needs a complete frame.
// In: E = descriptor, A = argument count, D = end of the argument pairs,
//     K = environment, which has the callee and this
// Out: A = result
Linterp_run:
  entry
  mov G,[E+FNDESC_FRAME]
  lea H,[A*8+15]
  and H,-16
  cmp G,H
  cmovb G,H
  lea T,[SP+STACK_BUDGET-RUN_RECORD]
  sub T,G
  cmp T,BP
  jb Lthrow_stack
  interrupted Linterrupted
  keep(K,J)
  mov T,[S+INTERP_TOP]
  mov H,[S+INTERP_PC]
  keep(T,H)
  mov T,A
  addr(A,Linterp_caught)
  protect
  mov A,T
  sub SP,80
  mov H,SP
  sub SP,G
  mov B,[K+PARENT]
  test qword ptr [E+FLAGS],NEED_ARGS
  cmovnz B,K
  mov [H+FRAME_CONTEXT],B
  mov B,[K+RECEIVER]
  mov [H+FRAME_THIS],B
  mov B,[K+SELF]
  mov [H+FRAME_CALLEE],B
  mov B,[K+ARGS]
  mov [H+FRAME_ARGS],B
  mov [H+FRAME_CALLER],K
  mov [H+FRAME_RETURN],D
  mov [H+FRAME_BCP],R
  mov [H+FRAME_ARGC],A
  mov [H+FRAME_SP],SP
  mov B,[E+FNDESC_CONSTS]
  mov [H+FRAME_CONSTS],B
  mov J,[E+FNDESC_CODE]
  mov F,[E+FNDESC_NPARAMS]
  mov K,H
  mov [S+INTERP_TOP],K
  xor G,G
1:
  cmp G,A
  jae 2f
  sub D,16
  mov B,[D]
  sub H,8
  mov [H],B
  inc G
  jmp 1b
2:
  mov B,Tag
3:
  cmp G,F
#ifndef LJS_VM_NOJIT
  jae Ljit_function
#else
  jae Linterp_dispatch
#endif
  sub H,8
  mov [H],B
  inc G
  jmp 3b
Linterp_gen_next:
Linterp_gen_continue:
Linterp_dispatch:
#ifndef LJS_VM_NOJIT
  cmp SP,[K+FRAME_SP]
  jne Ljit_resume
Linterp_fetch:
#endif
  movzx eax,word ptr [J]
  add J,2
  mov [S+INTERP_PC],J
  lea H,[rip+Linterp_ops]
  movsxd T,dword ptr [H+A*4]
  add H,T
  jmp H
Linterp_bad:
  jmp Lthrow_limit
Linterp_op_TDZ:
  mov B,Tag+ArrayHole
  cmp R,B
  je Lthrow_uninitialized
  jmp Linterp_dispatch

// Offset from SP in the area of the object tier: the instruction of the
// function with the area, if it has try blocks
#define FLOW_PC 16

// A runtime helper or nested call threw. The frame of this entry is still
// above SP.
// In: A = exception, B = record of this entry, T = status
wasm_entry js_op_caught
Linterp_caught:
  mov P,[B+32]
  interrupted Linterp_caught_rethrow
  // The record is above its frame. INTERP_TOP can be a function that the
  // object tier runs in place.
  lea K,[B-80]
  mov J,[S+INTERP_PC]
  mov H,[K+FRAME_CONSTS]
  mov G,[H+CODE_HDR_HANDLERS]
  test G,G
  jz Linterp_caught_rethrow
  // B = SP of the frame without the area of the object tier. T is the status.
  mov C,[H+CODE_HDR_DESC]
  mov B,[K+FRAME_ARGC]
  lea B,[B*8+15]
  and B,-16
  cmp B,[C+FNDESC_FRAME]
  cmovb B,[C+FNDESC_FRAME]
  neg B
  add B,K
  mov C,[K+FRAME_SP]
  cmp C,B
  jae 1f
  mov J,[C+FLOW_PC]
  add J,2
1:
  mov H,[H+CODE_HDR_CODE]
  sub J,H
Linterp_caught_range:
  cmp dword ptr [G+RANGE_START],-1
  je Linterp_caught_rethrow
  cmp dj,[G+RANGE_START]
  jbe Linterp_caught_next
  cmp dj,[G+RANGE_END]
  ja Linterp_caught_next
  mov dj,[G+RANGE_HANDLER]
  add J,H
  mov [S+INTERP_TOP],K
  mov [K+FRAME_SP],B
  mov SP,B
  mov C,B
  clear_unwound
  jmp Linterp_result
Linterp_caught_next:
  add G,RANGE_SIZE
  jmp Linterp_caught_range
Linterp_caught_rethrow:
  mov SP,[S+HANDLER]
  pop B
  mov [S+HANDLER],B
  add SP,40
  take(B,C)
  mov [S+INTERP_TOP],B
  mov [S+INTERP_PC],C
  take(K,J)
  pop R
  add SP,8
  jmp Lraise_status

Linterp_op_Return:
Linterp_return:
  mov A,R
  lea SP,[K+80]
  pop B
  mov [S+HANDLER],B
  add SP,40
  take(B,C)
  mov [S+INTERP_TOP],B
  mov [S+INTERP_PC],C
  take(K,J)
  leave

#include "interp_ops_core_x64.inc"
#include "interp_ops_class_x64.inc"
#include "interp_context.inc"
#include "interp_class.inc"
#include "interp_eval.inc"
#include "interp_debug.inc"
#undef interp_next

#include "interp_ops_call_x64.inc"
#include "interp_fields_x64.inc"
#include "interp_private_x64.inc"
#include "interp_ops_object_x64.inc"

.macro interp_case op,name,count=1
  .rept \op-Linterp_seq
    .long Linterp_bad-Linterp_ops
  .endr
  .rept \count
    .long \name-Linterp_ops
  .endr
  .set Linterp_seq,\op+\count
.endm
Linterp_ops:
  interp_case OP_LdaUndefined,Linterp_op_LdaUndefined
  interp_case OP_LdaNull,Linterp_op_LdaNull
  interp_case OP_LdaTrue,Linterp_op_LdaTrue
  interp_case OP_LdaFalse,Linterp_op_LdaFalse
  interp_case OP_LdaSmi,Linterp_op_LdaSmi
  interp_case OP_LdaConst,Linterp_op_LdaConst
  interp_case OP_Ldar,Linterp_op_Ldar
  interp_case OP_Star,Linterp_op_Star
  interp_case OP_Mov,Linterp_op_Mov
  interp_case OP_LdaGlobal,Linterp_op_LdaGlobal
  interp_case OP_StaGlobal,Linterp_op_StaGlobal
  interp_case OP_LdaLate,Linterp_op_LdaLate
  interp_case OP_StaLate,Linterp_op_StaLate
  interp_case OP_Add,Linterp_op_Add
  interp_case OP_Sub,Linterp_op_Sub
  interp_case OP_Mul,Linterp_op_Mul
  interp_case OP_Div,Linterp_op_Div
  interp_case OP_Mod,Linterp_op_Mod
  interp_case OP_BitOr,Linterp_op_BitOr
  interp_case OP_BitAnd,Linterp_op_BitAnd
  interp_case OP_BitXor,Linterp_op_BitXor
  interp_case OP_Shl,Linterp_op_Shl
  interp_case OP_Sar,Linterp_op_Sar
  interp_case OP_Shr,Linterp_op_Shr
  interp_case OP_TestLt,Linterp_op_TestLt
  interp_case OP_TestGt,Linterp_op_TestGt
  interp_case OP_TestLe,Linterp_op_TestLe
  interp_case OP_TestGe,Linterp_op_TestGe
  interp_case OP_TestEq,Linterp_op_TestEq
  interp_case OP_TestNe,Linterp_op_TestNe
  interp_case OP_TestSeq,Linterp_op_TestSeq
  interp_case OP_TestSne,Linterp_op_TestSne
  interp_case OP_Binary,Linterp_op_Binary
  interp_case OP_Inc,Linterp_op_Inc
  interp_case OP_Dec,Linterp_op_Dec
  interp_case OP_Neg,Linterp_op_Neg
  interp_case OP_Not,Linterp_op_Not
  interp_case OP_Unary,Linterp_op_Unary
  interp_case OP_ToNumeric,Linterp_op_ToNumeric
  interp_case OP_Jmp,Linterp_op_Jmp
  interp_case OP_JmpIfTrue,Linterp_op_JmpIfTrue
  interp_case OP_JmpIfFalse,Linterp_op_JmpIfFalse
  interp_case OP_JmpLoop,Linterp_op_JmpLoop
  interp_case OP_Call,Linterp_op_Call
  interp_case OP_Return,Linterp_op_Return
  interp_case OP_Undefs,Linterp_op_Undefs
  interp_case OP_Closure,Linterp_op_Closure
  interp_case OP_LdaContext,Linterp_op_LdaContext
  interp_case OP_StaContext,Linterp_op_StaContext
  interp_case OP_PushContext,Linterp_op_PushContext
  interp_case OP_GetNamed,Linterp_op_GetNamed
  interp_case OP_SetNamed,Linterp_op_SetNamed
  interp_case OP_GetKeyed,Linterp_op_GetKeyed
  interp_case OP_SetKeyed,Linterp_op_SetKeyed
  interp_case OP_New,Linterp_op_New
  interp_case OP_Array,Linterp_op_Array
  interp_case OP_Object,Linterp_op_Object
  interp_case OP_DefineNamed,Linterp_op_DefineNamed
  interp_case OP_ForIn,Linterp_op_ForIn
  interp_case OP_JmpIfNotSmi,Linterp_op_JmpIfNotSmi
  interp_case OP_RegExp,Linterp_op_RegExp
  interp_case OP_DefineOwn,Linterp_op_DefineOwn
  interp_case OP_SetKeyedStrict,Linterp_op_SetKeyedStrict
  interp_case OP_GetArrayLength,Linterp_op_GetArrayLength
  interp_case OP_NewObject,Linterp_op_NewObject
  interp_case OP_InitField,Linterp_op_InitField
  interp_case OP_CallEval,Linterp_op_CallEval
  interp_case OP_EvalVar,Linterp_eval_var
  interp_case OP_GetTyped,Linterp_op_GetKeyed,9
  interp_case OP_SetTyped,Linterp_op_SetKeyed,9
  interp_case OP_NewResult,Linterp_op_NewResult
  interp_case OP_InstanceOf,Linterp_op_InstanceOf
  interp_case OP_CloneArray,Linterp_op_CloneArray
  interp_case OP_DefineKeyed,Linterp_op_DefineKeyed
  interp_case OP_KeyPrimitive,Linterp_op_KeyPrimitive
  interp_case OP_SpreadAppend,Linterp_op_SpreadAppend
  interp_case OP_SpreadCall,Linterp_op_SpreadCall
  interp_case OP_SpreadNew,Linterp_op_SpreadNew
  interp_case OP_NewTarget,Linterp_op_NewTarget
  interp_case OP_TailEval,Linterp_op_CallEval
  interp_case OP_SpreadTail,Linterp_op_SpreadCall
  interp_case OP_With,Linterp_op_With
  interp_case OP_IterOpen,Linterp_op_IterOpen
  interp_case OP_IterNext,Linterp_op_IterNext
  interp_case OP_IterClose,Linterp_op_IterClose
  interp_case OP_RequireObject,Linterp_op_RequireObject
  interp_case OP_BindNext,Linterp_op_BindNext
  interp_case OP_BindSkip,Linterp_op_BindSkip
  interp_case OP_BindRest,Linterp_op_BindRest
  interp_case OP_CopyRest,Linterp_op_CopyRest
  interp_case OP_TDZ,Linterp_op_TDZ
  interp_case OP_RestArgs,Linterp_op_RestArgs
  interp_case OP_ClassStart,Linterp_op_ClassStart
  interp_case OP_ClassMember,Linterp_op_ClassMember
  interp_case OP_ClassFinish,Linterp_op_ClassFinish
  interp_case OP_JmpIfPresent,Linterp_op_JmpIfPresent
  interp_case OP_JmpIfNullish,Linterp_op_JmpIfNullish
  interp_case OP_SuperRead,Linterp_super_read
  interp_case OP_SuperPrepare,Linterp_op_SuperPrepare
  interp_case OP_SuperCall,Linterp_op_SuperCall
  interp_case OP_GenStart,Linterp_gen_start
  interp_case OP_GenYield,Linterp_gen_yield
  interp_case OP_GenDelegate,Linterp_gen_delegate
  interp_case OP_SuperRef,Linterp_op_SuperRef
  interp_case OP_SuperSet,Linterp_op_SuperSet
  interp_case OP_AsyncYield,Linterp_async_yield
  interp_case OP_PrivateBrand,Linterp_op_PrivateBrand
  interp_case OP_AsyncOpen,Linterp_async_open
  interp_case OP_AsyncNext,Linterp_async_next
  interp_case OP_AsyncValue,Linterp_async_value
  interp_case OP_AsyncClose,Linterp_async_close
  interp_case OP_AsyncClosed,Linterp_async_closed
  interp_case OP_Import,Linterp_op_Import
  interp_case OP_Indirect,Linterp_op_Indirect
  interp_case OP_ResetIteration,Linterp_reset_iteration
  interp_case OP_LdaCell,Linterp_load_cell
  interp_case OP_StaCell,Linterp_store_cell
  interp_case OP_ResourceOpen,Linterp_resource_open
  interp_case OP_ResourceUse,Linterp_resource_use
  interp_case OP_ResourceClose,Linterp_resource_close
  interp_case OP_DerivedThis,Linterp_op_DerivedThis
  interp_case OP_WrapArray,Linterp_op_WrapArray
  interp_case OP_SaveArgs,Linterp_op_SaveArgs
  interp_case OP_ArgLength,Linterp_op_ArgLength
  interp_case OP_ArgAt,Linterp_op_ArgAt
  interp_case OP_LdaWide,Linterp_op_LdaWide
  interp_case OP_Wide,Linterp_op_Wide
  interp_case OP_IsNumber,Linterp_op_IsNumber
  interp_case OP_JmpArrays,Linterp_op_JmpArrays
  interp_case OP_GetPrivate,Linterp_op_GetPrivate
  interp_case OP_SetPrivate,Linterp_op_SetPrivate
  interp_case OP_HasPrivate,Linterp_op_HasPrivate
  interp_case OP_Debug,Linterp_debug
  interp_case OP_SuperBase,Linterp_op_SuperBase
  interp_case OP_SuperNew,Linterp_op_New
  interp_case OP_SuperForward,Linterp_op_SuperForward
  interp_case OP_BindThis,Linterp_op_BindThis
  interp_case OP_CheckThis,Linterp_check_this
  interp_case OP_ClassFields,Linterp_class_fields
  interp_case OP_IsType,Linterp_op_IsType
  interp_case OP_JmpFused,Linterp_op_JmpFused
  interp_case OP_NewContext,Linterp_op_NewContext
  interp_case OP_LdaIn,Linterp_op_LdaIn
  interp_case OP_StaIn,Linterp_op_StaIn
  interp_case OP_ClosureIn,Linterp_op_ClosureIn
  interp_case OP_SuperSetter,Linterp_op_SuperSetter
  interp_case OP_SuperSpread,Linterp_op_SuperSpread
  interp_case OP_DefinePrivate,Linterp_op_DefinePrivate
  interp_case OP_SpreadGuard,Linterp_op_SpreadGuard
  interp_case OP_Require,Linterp_require
  interp_case OP_Suppress,Linterp_suppress
  interp_case OP_Concat,Linterp_op_Concat,2
  interp_case OP_LdaArg,Linterp_op_LdaArg
  interp_case OP_StaArg,Linterp_op_StaArg
  interp_case OP_ForInOpen,Linterp_op_ForInOpen
  .rept OP_COUNT-Linterp_seq
    .long Linterp_bad-Linterp_ops
  .endr
wasm_entry js_interp_end

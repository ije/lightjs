.macro op_check id
  .if (\id) != Lop_row
  .error "opcode order"
  .endif
  .set Lop_row,Lop_row+1
.endm

// Opcode, operand bytes, register format, accumulator, token, handler, optimizer flags.
// Only the first two columns are used on x64.
.macro op_list row
  .set Lop_row,0
  \row OP_Halt,0,0,1,0,0,2
  \row OP_LdaUndefined,0,0,2,0,Ljit_op_LdaUndefined,3
  \row OP_LdaNull,0,0,2,0,Ljit_op_LdaNull,3
  \row OP_LdaTrue,0,0,2,0,Ljit_op_LdaTrue,3
  \row OP_LdaFalse,0,0,2,0,Ljit_op_LdaFalse,3
  \row OP_LdaSmi,2,0,2,0,Ljit_op_LdaSmi,3
  \row OP_LdaConst,2,0,2,0,Ljit_op_LdaConst,3
  \row OP_Ldar,2,1,2,0,Ljit_op_Ldar,3
  \row OP_Star,2,1,1,0,Ljit_op_Star,3
  \row OP_Mov,4,2,0,0,Ljit_op_Mov,2
  \row OP_LdaGlobal,4,0,2,0,Ljit_op_LdaGlobal,3
  \row OP_StaGlobal,4,0,1,0,Ljit_op_StaGlobal,2
  \row OP_LdaLate,2,0,2,0,Ljit_op_LdaLate,2
  \row OP_StaLate,2,0,1,0,Ljit_op_interp,0
  \row OP_Add,2,1,1,43,Ljit_op_Add,3
  \row OP_Sub,2,1,1,45,Ljit_op_Sub,3
  \row OP_Mul,2,1,1,42,Ljit_op_Mul,3
  \row OP_Div,2,1,1,47,Ljit_op_Div,3
  \row OP_Mod,2,1,1,37,Ljit_op_Mod,3
  \row OP_BitOr,2,1,1,124,Ljit_bitop,3
  \row OP_BitAnd,2,1,1,38,Ljit_bitop,3
  \row OP_BitXor,2,1,1,94,Ljit_bitop,3
  \row OP_Shl,2,1,1,168,Ljit_bitop,3
  \row OP_Sar,2,1,1,169,Ljit_bitop,3
  \row OP_Shr,2,1,1,170,Ljit_bitop,3
  \row OP_TestLt,2,1,1,60,Ljit_op_Compare,3
  \row OP_TestGt,2,1,1,62,Ljit_op_Compare,3
  \row OP_TestLe,2,1,1,165,Ljit_op_Compare,3
  \row OP_TestGe,2,1,1,166,Ljit_op_Compare,3
  \row OP_TestEq,2,1,1,161,Ljit_op_Compare,3
  \row OP_TestNe,2,1,1,162,Ljit_op_Compare,3
  \row OP_TestSeq,2,1,1,163,Ljit_op_Compare,3
  \row OP_TestSne,2,1,1,164,Ljit_op_Compare,3
  \row OP_Binary,4,1,1,0,Ljit_generic_binary,2
  \row OP_Inc,0,0,1,151,Ljit_op_Inc,3
  \row OP_Dec,0,0,1,152,Ljit_op_Dec,3
  \row OP_Neg,0,0,1,45,Ljit_op_Neg,3
  \row OP_Not,0,0,1,0,Ljit_op_Not,3
  \row OP_Unary,2,0,1,0,Ljit_op_Unary,2
  \row OP_ToNumeric,0,0,1,240,Ljit_op_ToNumeric,3
  \row OP_Jmp,4,5,1,0,Ljit_op_Jmp,2
  \row OP_JmpIfTrue,JMPIF_SIZE,5,1,0,Ljit_op_JmpIf,2
  \row OP_JmpIfFalse,JMPIF_SIZE,5,1,0,Ljit_op_JmpIf,2
  \row OP_JmpLoop,JMPLOOP_SIZE,5,1,0,Ljit_op_JmpLoop,2
  \row OP_Call,12,3,2,0,Ljit_op_Call,3
  \row OP_Return,0,0,1,0,Ljit_op_Return,2
  \row OP_Undefs,4,4,0,0,Ljit_op_Undefs,3
  \row OP_Closure,8,0,2,0,Ljit_op_Closure,0
  \row OP_LdaContext,4,0,2,0,Ljit_op_LdaContext,2
  \row OP_StaContext,4,0,1,0,Ljit_op_StaContext,2
  \row OP_PushContext,2,0,0,0,Ljit_op_PushContext,2
  \row OP_GetNamed,IC_GET,1,2,0,Ljit_op_GetNamed,2
  \row OP_SetNamed,IC_SET,1,1,0,Ljit_op_SetNamed,2
  \row OP_GetKeyed,2,1,1,0,Ljit_op_GetKeyed,3
  \row OP_SetKeyed,4,2,1,0,Ljit_op_SetKeyed,2
  \row OP_New,IC_NEW,3,2,0,Ljit_op_New,2
  \row OP_Array,4,4,2,0,Ljit_op_Array,0
  \row OP_Object,0,0,2,0,Ljit_op_Object,0
  \row OP_DefineNamed,4,1,1,0,Ljit_op_interp,0
  \row OP_GetNamedOwn,IC_GET,1,2,0,Ljit_op_GetNamedOwn,3
  \row OP_GetNamedProto,IC_GET,1,2,0,Ljit_op_GetNamedProto,3
  \row OP_SetNamedOwn,IC_SET,1,1,0,Ljit_op_SetNamedOwn,19
  \row OP_SetNamedAdd,IC_SET,1,1,0,Ljit_op_SetNamedAdd,2
  \row OP_ForIn,6,8,2,0,Ljit_op_ForIn,0
  \row OP_JmpIfNotSmi,6,5,1,0,Ljit_op_JmpIfNotSmi,0
  \row OP_JitResume,0,0,1,0,0,0
  \row OP_AddAny,2,1,1,43,Ljit_generic_binary,3
  \row OP_SubAny,2,1,1,45,Ljit_generic_binary,3
  \row OP_MulAny,2,1,1,42,Ljit_generic_binary,3
  \row OP_DivAny,2,1,1,47,Ljit_generic_binary,3
  \row OP_TestLtAny,2,1,1,60,Ljit_generic_binary,3
  \row OP_TestGtAny,2,1,1,62,Ljit_generic_binary,3
  \row OP_TestLeAny,2,1,1,165,Ljit_generic_binary,3
  \row OP_TestGeAny,2,1,1,166,Ljit_generic_binary,3
  \row OP_TestEqAny,2,1,1,161,Ljit_equal_any,2
  \row OP_TestNeAny,2,1,1,162,Ljit_equal_any,2
  \row OP_TestSeqAny,2,1,1,163,Ljit_equal_any,2
  \row OP_TestSneAny,2,1,1,164,Ljit_equal_any,2
  \row OP_RegExp,2,0,2,0,Ljit_op_interp,0
  \row OP_DefineOwn,6,1,1,0,Ljit_op_interp,0
  \row OP_CreateArguments,4,0,1,0,Ljit_op_interp,0
  \row OP_SetNamedStrict,IC_SET,1,1,0,0,0
  \row OP_SetKeyedStrict,4,2,1,0,Ljit_op_interp,2
  \row OP_GetNamedChain,IC_GET,1,2,0,Ljit_op_GetNamedChain,3
  \row OP_GetNamedPoly,IC_GET,1,2,0,Ljit_op_GetNamedPoly,2
  \row OP_GetNamedMega,IC_GET,1,2,0,Ljit_op_GetNamedMega,2
  \row OP_GetArrayLength,IC_GET,1,2,0,Ljit_op_GetArrayLength,3
  \row OP_GetNamedOutline,IC_GET,1,2,0,Ljit_op_GetNamedOutline,3
  \row OP_GetNamedSame,IC_GET,1,2,0,Ljit_op_GetNamedSame,3
  \row OP_NewObject,2,0,2,0,Ljit_op_NewObject,2
  \row OP_InitField,4,1,1,0,Ljit_op_InitField,2
  \row OP_GetNamedArray,IC_GET,1,2,0,Ljit_op_GetNamedArray,3
  \row OP_GetNamedOne,IC_GET,1,2,0,Ljit_op_GetNamedOne,3
  \row OP_GetNamedFn,IC_GET,1,2,0,Ljit_op_GetNamedFn,3
  \row OP_CallEval,14,3,1,0,Ljit_op_interp,0
  \row OP_EvalVar,8,0,1,0,Ljit_op_EvalVar,3
  \row OP_SetNamedOutline,IC_SET,1,1,0,Ljit_op_SetNamedOutline,19
  \row OP_BitOrAny,2,1,1,124,Ljit_bitop,3
  \row OP_BitAndAny,2,1,1,38,Ljit_bitop,3
  \row OP_BitXorAny,2,1,1,94,Ljit_bitop,3
  \row OP_ShlAny,2,1,1,168,Ljit_bitop,3
  \row OP_SarAny,2,1,1,169,Ljit_bitop,3
  \row OP_ShrAny,2,1,1,170,Ljit_bitop,3
  \row OP_GetTyped,2,1,1,0,Ljit_op_GetTyped,3
  \row OP_GetTyped+1,2,1,1,0,Ljit_op_GetTyped,3
  \row OP_GetTyped+2,2,1,1,0,Ljit_op_GetTyped,3
  \row OP_GetTyped+3,2,1,1,0,Ljit_op_GetTyped,3
  \row OP_GetTyped+4,2,1,1,0,Ljit_op_GetTyped,3
  \row OP_GetTyped+5,2,1,1,0,Ljit_op_GetTyped,3
  \row OP_GetTyped+6,2,1,1,0,Ljit_op_GetTyped,3
  \row OP_GetTyped+7,2,1,1,0,Ljit_op_GetTyped,3
  \row OP_GetTyped+8,2,1,1,0,Ljit_op_GetTyped,3
  \row OP_SetTyped,4,2,1,0,Ljit_op_SetTyped,2
  \row OP_SetTyped+1,4,2,1,0,Ljit_op_SetTyped,2
  \row OP_SetTyped+2,4,2,1,0,Ljit_op_SetTyped,2
  \row OP_SetTyped+3,4,2,1,0,Ljit_op_SetTyped,2
  \row OP_SetTyped+4,4,2,1,0,Ljit_op_SetTyped,2
  \row OP_SetTyped+5,4,2,1,0,Ljit_op_SetTyped,2
  \row OP_SetTyped+6,4,2,1,0,Ljit_op_SetTyped,2
  \row OP_SetTyped+7,4,2,1,0,Ljit_op_SetTyped,2
  \row OP_SetTyped+8,4,2,1,0,Ljit_op_SetTyped,2
  \row OP_NewResult,2,0,1,0,Ljit_op_NewResult,2
  \row OP_InstanceOf,IC_INSTANCE,1,1,0,Ljit_op_InstanceOf,2
  \row OP_GetTypedField,IC_GET,1,2,0,Ljit_op_GetTypedField,3
  \row OP_GetNamedStr,IC_GET,1,2,0,Ljit_op_GetNamedStr,3
  \row OP_GetNamedKind,IC_GET,1,2,0,Ljit_op_GetNamedKind,3
  \row OP_SetNamedPoly,IC_SET,1,1,0,Ljit_op_SetNamedPoly,19
  \row OP_Forward,0,0,1,0,Ljit_op_Forward,0
  \row OP_Argument,2,0,2,0,Ljit_op_Argument,0
  \row OP_CloneArray,2,0,2,0,Ljit_op_CloneArray,3
  \row OP_DefineKeyed,6,2,1,0,Ljit_op_interp,0
  \row OP_KeyPrimitive,2,1,1,0,Ljit_op_KeyPrimitive,2
  \row OP_SpreadAppend,2,1,1,0,Ljit_op_SpreadAppend,0
  \row OP_SpreadCall,4,2,1,0,Ljit_op_SpreadCall,0
  \row OP_SpreadNew,2,1,1,0,Ljit_op_interp,0
  \row OP_NewTarget,0,0,2,0,Ljit_op_NewTarget,2
  \row OP_TailEval,14,3,1,0,Ljit_op_interp,0
  \row OP_SpreadTail,4,2,1,0,Ljit_op_interp,0
  \row OP_With,0,0,1,0,Ljit_op_interp,0
  \row OP_IterOpen,2,7,1,0,Ljit_op_IterOpen,3
  \row OP_IterNext,6,8,2,0,Ljit_op_IterNext,3
  \row OP_IterClose,2,7,1,0,Ljit_op_IterClose,3
  \row OP_RequireObject,0,0,1,0,Ljit_op_interp,0
  \row OP_BindNext,2,7,2,0,Ljit_op_BindNext,3
  \row OP_BindSkip,2,7,2,0,Ljit_op_BindSkip,3
  \row OP_BindRest,2,7,2,0,Ljit_op_BindRest,0
  \row OP_CopyRest,2,1,2,0,Ljit_op_interp,0
  \row OP_TDZ,0,0,1,0,Ljit_op_TDZ,3
  \row OP_RestArgs,2,1,2,0,Ljit_op_RestArgs,3
  \row OP_ClassStart,0,0,1,0,Ljit_op_interp,0
  \row OP_ClassMember,6,2,1,0,Ljit_op_interp,0
  \row OP_ClassFinish,2,1,1,0,Ljit_op_interp,0
  \row OP_JmpIfPresent,4,5,1,0,Ljit_op_JmpNullish,3
  \row OP_JmpIfNullish,4,5,1,0,Ljit_op_JmpNullish,3
  \row OP_SuperRead,0,0,1,0,Ljit_op_interp,0
  \row OP_SuperPrepare,0,0,1,0,Ljit_op_SuperPrepare,0
  \row OP_SuperCall,2,1,1,0,Ljit_op_SuperCall,0
  \row OP_GenStart,2,0,2,0,Ljit_op_suspend,0
  \row OP_GenYield,0,0,1,0,Ljit_op_suspend,0
  \row OP_GenDelegate,2,7,1,0,Ljit_op_suspend,0
  \row OP_SuperRef,4,1,1,0,Ljit_op_interp,0
  \row OP_SuperSet,4,1,1,0,Ljit_op_interp,0
  \row OP_AsyncYield,0,0,1,0,Ljit_op_suspend,0
  \row OP_PrivateBrand,0,0,1,0,Ljit_op_interp,0
  \row OP_AsyncOpen,2,7,1,0,Ljit_op_RecordOpen,0
  \row OP_AsyncNext,2,7,2,0,Ljit_op_suspend,0
  \row OP_AsyncValue,6,8,1,0,Ljit_op_AsyncValue,0
  \row OP_AsyncClose,2,7,1,0,Ljit_op_suspend,0
  \row OP_AsyncClosed,2,7,1,0,Ljit_op_interp,0
  \row OP_Import,4,1,1,0,Ljit_op_interp,0
  \row OP_Indirect,0,0,1,0,Ljit_op_interp,0
  \row OP_ResetIteration,4,0,0,0,Ljit_op_ResetIteration,0
  \row OP_LdaCell,4,0,2,0,Ljit_op_LdaCell,2
  \row OP_StaCell,4,0,1,0,Ljit_op_StaCell,2
  \row OP_ResourceOpen,2,1,0,0,Ljit_op_RecordOpen,0
  \row OP_ResourceUse,4,1,1,0,Ljit_op_interp,0
  \row OP_ResourceClose,4,2,1,0,Ljit_op_ResourceClose,0
  \row OP_DerivedThis,0,0,1,0,Ljit_op_DerivedThis,0
  \row OP_WrapArray,4,0,1,0,Ljit_op_interp,0
#ifdef __aarch64__
  \row OP_SaveArgs,2,0,0,0,Ljit_op_SaveArgs,0
#else
  \row OP_SaveArgs,0,0,0,0,Ljit_op_SaveArgs,0
#endif
  \row OP_ArgLength,0,0,2,0,Ljit_op_ArgLength,0
  \row OP_ArgAt,0,0,1,0,Ljit_op_ArgAt,0
  \row OP_LdaWide,4,0,2,0,Ljit_op_interp,0
  \row OP_Wide,4,0,1,0,0,0
  \row OP_IsNumber,0,0,1,0,Ljit_op_IsNumber,3
  \row OP_JmpArrays,4,5,0,0,Ljit_op_JmpArrays,2
  \row OP_GetPrivate,GET_PRIVATE_BYTES,1,1,0,Ljit_op_GetPrivate,3
  \row OP_SetPrivate,SET_PRIVATE_BYTES,2,1,0,Ljit_op_SetPrivate,3
  \row OP_HasPrivate,2,1,1,0,Ljit_op_HasPrivate,0
  \row OP_Debug,4,0,0,0,Ljit_op_Debug,3
  \row OP_SuperBase,2,0,2,0,Ljit_op_interp,3
  \row OP_SuperNew,IC_SUPER,3,2,0,Ljit_op_interp,1
  \row OP_SuperForward,IC_SUPER,0,1,0,Ljit_op_interp,1
  \row OP_BindThis,2,0,1,0,Ljit_op_interp,1
  \row OP_CheckThis,0,0,1,0,Ljit_op_interp,3
  \row OP_ClassFields,0,0,2,0,Ljit_op_interp,1
  \row OP_IsType,2,0,1,0,Ljit_op_IsType,3
  \row OP_JmpFused,4,5,0,0,Ljit_op_JmpFused,2
  \row OP_NewContext,4,0,2,0,Ljit_op_NewContext,3
  \row OP_LdaIn,4,1,2,0,Ljit_op_LdaIn,3
  \row OP_StaIn,4,1,1,0,Ljit_op_StaIn,3
  \row OP_ClosureIn,10,1,2,0,Ljit_op_ClosureIn,3
#ifdef __aarch64__
  \row OP_ApplyArgs,2,1,1,0,Ljit_op_ApplyArgs,0
  \row OP_LocalClosure,8,0,2,0,Ljit_op_LocalClosure,2
  \row OP_LdaOuter,6,0,2,0,Ljit_op_LdaOuter,2
  \row OP_StaOuter,6,0,1,0,Ljit_op_StaOuter,2
#endif
  \row OP_SuperSetter,IC_SETTER,1,1,0,Ljit_op_interp,1
  \row OP_SuperSpread,IC_SUPER,3,1,0,Ljit_op_interp,0
  \row OP_DefinePrivate,6,0,1,0,Ljit_op_interp,0
  \row OP_SpreadGuard,0,0,2,0,Ljit_op_interp,0
  \row OP_Require,2,0,1,0,Ljit_op_Require,0
  \row OP_Suppress,4,2,1,0,Ljit_op_interp,0
  \row OP_Concat,4,4,2,0,Ljit_op_Concat,3
  \row OP_Append,4,4,2,0,Ljit_op_Concat,3
#ifdef __aarch64__
  \row OP_CopyFields,IC_COPY,0,1,0,Ljit_op_CopyFields,3
  \row OP_GetText,2,1,1,0,Ljit_op_GetText,3
#else
  \row OP_LdaArg,2,1,2,0,0,0
  \row OP_StaArg,2,1,1,0,0,0
#endif
  \row OP_ForInOpen,2,7,1,0,Ljit_op_ForInOpen,0
  .if Lop_row != OP_COUNT
  .error "opcode count"
  .endif
.endm

// Decode LdaUndefined through LdaConst into A for both JIT tiers.
.macro op_literal pc,desc
  ld16(a,\pc,0)
  cmp A,OP_LdaSmi
  eq 982f
  hi 983f
  minus(A,1)
  cmp A,OP_LdaTrue-1
  lo 981f
  xorq(A,1)
981:
  imm(C,Tag)
  plus(A,C)
  jump 984f
982:
#ifdef __aarch64__
  ldrsh A,[\pc,2]
  scvtf d0,A
  fmov A,d0
#else
  movsx A,word ptr [\pc+2]
  to_double A
#endif
  jump 984f
983:
  ld(C,\desc,FNDESC_CONSTS)
  ld16(a,\pc,2)
  shlq(A,3)
  plus(A,C)
  ld(A,A,0)
984:
.endm

// Operand bytes of each opcode.
.macro op_length_row id,len,fmt,acc,token,handler,inline
  op_check \id
  .byte \len
.endm
wasm_entry js_op_length
Lop_length:
  op_list op_length_row
.purgem op_length_row
.p2align 2

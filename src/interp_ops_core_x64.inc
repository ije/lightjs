// Handlers for loads, arithmetic, comparisons and jumps.

Linterp_op_LdaUndefined:
  mov R,Tag
  jmp Linterp_dispatch
Linterp_op_LdaNull:
  mov R,Tag+1
  jmp Linterp_dispatch
Linterp_op_LdaTrue:
  mov R,Tag+3
  jmp Linterp_dispatch
Linterp_op_LdaFalse:
  mov R,Tag+2
  jmp Linterp_dispatch
Linterp_op_LdaSmi:
  movsx R,word ptr [J]
  add J,2
  to_double R
  jmp Linterp_dispatch
Linterp_op_LdaConst:
  interp_const R
  jmp Linterp_dispatch
Linterp_op_LdaWide:
  mov edi,[J]
  add J,4
  mov H,[K+FRAME_CONSTS]
  mov R,[H+T*8]
  jmp Linterp_dispatch
// The instruction after a prefix takes its operand from the prefix.
Linterp_op_Wide:
  mov edx,[J]
  movzx eax,word ptr [J+4]
  add J,6
  cmp A,OP_Ldar
  je 1f
  cmp A,OP_RestArgs
  je 4f
  cmp A,OP_LdaContext
  je Linterp_context_slot
  cmp A,OP_StaContext
  je Linterp_context_slot
  cmp A,OP_PushContext
  je 2f
  cmp A,OP_ResetIteration
  je 3f
  mov T,A
  mov H,[K+FRAME_CONSTS]
  sub A,OP_LdaCell
  cmp A,OP_StaCell-OP_LdaCell
  jbe Linterp_cell_slot
  mov F,[H+C*8]
  cmp T,OP_EvalVar
  je Linterp_eval_record
  mov A,F
  add J,2
  cmp T,OP_StaLate
  jb Linterp_load_late
  je Linterp_store_late
  cmp T,OP_RegExp
  je Linterp_new_regexp
  // A direct eval reads the prefix itself.
  sub J,4
  jmp Linterp_dispatch
1:
  add J,2
  not C
  mov R,[K+C*8]
  jmp Linterp_dispatch
4:
  not C
  mov T,C
  jmp Linterp_rest_args
2:
  mov A,C
  jmp Linterp_push_context
3:
  mov [S+INTERP_PC],J
  mov T,C
  shr T,31
  mov A,C
  and A,0x7fffffff
  mov esi,[J]
  jmp Linterp_reset_slot
Linterp_op_Ldar:
  interp_reg R
  jmp Linterp_dispatch
Linterp_op_Star:
  movsx T,word ptr [J]
  add J,2
  mov [K+T*8],R
  jmp Linterp_dispatch
Linterp_op_Mov:
  interp_reg B
  movsx T,word ptr [J]
  mov [K+T*8],B
  add J,2
  jmp Linterp_dispatch
Linterp_op_LdaGlobal:
  mov edi,[J]
  add J,4
  mov R,[P+T*8]
  jmp Linterp_dispatch
Linterp_op_StaGlobal:
  mov edi,[J]
  add J,4
  mov [P+T*8],R
  jmp Linterp_dispatch
Linterp_op_StaLate:
  interp_const A
Linterp_store_late:
  mov B,R
  mov C,1
  call Llate_binding
  jmp Linterp_dispatch
Linterp_tokens:
  .byte 43,45,42,47,37,124,38,94,168,169,170,60,62,165,166,161,162,163,164

// Keep the source operands intact for coercion or BigInt operations.
.macro interp_numbers
  interp_reg B
  mov T,Tag
  cmp B,T
  jae Linterp_number_slow
  cmp R,T
  jae Linterp_number_slow
  movq xmm0,B
  movq xmm1,R
.endm
.macro interp_math name,insn
Linterp_op_\name:
  interp_numbers
  \insn xmm0,xmm1
  jmp Linterp_number
.endm
interp_math Add,addsd
interp_math Sub,subsd
interp_math Mul,mulsd
interp_math Div,divsd
Linterp_number:
  ucomisd xmm0,xmm0
  movq R,xmm0
  jnp Linterp_dispatch
  mov R,NaNValue
  jmp Linterp_dispatch

.macro interp_rel name,cond,left,right
Linterp_op_\name:
  interp_numbers
  ucomisd \left,\right
  \cond dl
  jmp Linterp_bool
.endm
interp_rel TestLt,seta,xmm1,xmm0
interp_rel TestGt,seta,xmm0,xmm1
interp_rel TestLe,setae,xmm1,xmm0
interp_rel TestGe,setae,xmm0,xmm1
Linterp_op_TestSeq:
Linterp_op_TestEq:
  interp_numbers
  ucomisd xmm0,xmm1
  sete dl
  setnp cl
  and dl,cl
  jmp Linterp_bool
Linterp_op_TestSne:
Linterp_op_TestNe:
  interp_numbers
  ucomisd xmm0,xmm1
  setne dl
  setp cl
  or dl,cl
Linterp_bool:
  movzx eax,dl
  mov R,Tag+2
  add R,A
  jmp Linterp_dispatch

// cvttsd2si returns INT64_MIN for tagged values, NaNs and overflows.
// Lbinary handles the full ToInt32 range in those cases.
.macro interp_bits name,insn,arg
Linterp_op_\name:
  interp_reg B
  movq xmm0,B
  movq xmm1,R
  cvttsd2si H,xmm0
  cvttsd2si D,xmm1
  mov T,0x8000000000000000
  cmp H,T
  je Linterp_number_slow
  cmp D,T
  je Linterp_number_slow
  \insn dh,\arg
  .ifc \name,Shr
    mov dr,dh
  .else
    movsxd R,dh
  .endif
  to_double R
  jmp Linterp_dispatch
.endm
interp_bits BitOr,or,ecx
interp_bits BitAnd,and,ecx
interp_bits BitXor,xor,ecx
interp_bits Shl,shl,cl
interp_bits Sar,sar,cl
interp_bits Shr,shr,cl
Linterp_op_Mod:
  interp_reg B
Linterp_number_slow:
  lea C,[rip+Linterp_tokens]
  movzx edx,byte ptr [C+A-OP_Add]
  jmp Linterp_bin
Linterp_op_Binary:
  interp_reg B
  movzx edx,word ptr [J]
  add J,2
Linterp_bin:
  mov A,R
  call Loperate
Linterp_result:
  mov R,A
  jmp Linterp_dispatch

// Lbinary with a short way for BigInts
// In: A = right operand, B = left operand, C = operator
// Out: A = result
// Preserves: P, K, J, S, R
Loperate:
  // Every BigInt has bit 47.
  bt A,47
  jnc Lbinary
  big_test A,D
  jne Lbinary
  big_test B,D
  jne Lbinary
  push R
  mov R,C
#if !defined(LJS_VM_NOJIT) && !defined(LJS_VM_NOOPT)
  call Ljit_saw_bigint
#endif
  call Lbigint_short
  cmp T,SHORT_WORDS
  jb 1f
  ja 2f
  call Lbigint_cell
2:
  pop R
  ret
1:
  mov C,R
  pop R
  jmp Lbinary

Linterp_op_Concat:
  movsx A,word ptr [J]
  lea A,[K+A*8]
  movzx esi,word ptr [J+2]
  movzx edx,word ptr [J-2]
  sub edx,OP_Concat
  add J,4
  call Ljoin_values
  jmp Linterp_result
Linterp_op_Inc:
Linterp_op_Dec:
  mov T,Tag
  cmp R,T
  jae 1f
  mov T,One
  movq xmm0,R
  movq xmm1,T
  cmp A,OP_Inc
  jne 2f
  addsd xmm0,xmm1
  jmp Linterp_number
2:
  subsd xmm0,xmm1
  jmp Linterp_number
1:
  mov C,Inc
  cmp word ptr [J-2],OP_Inc
  je Linterp_unary_slow
  mov C,Dec
  jmp Linterp_unary_slow
Linterp_op_Neg:
  mov C,45
// Unary operator C on a value that can be a BigInt
Linterp_unary_slow:
#if !defined(LJS_VM_NOJIT) && !defined(LJS_VM_NOOPT)
  big_test R,D
  jne Linterp_unary
  push C
  call Ljit_saw_bigint
  pop C
#endif
  jmp Linterp_unary
Linterp_op_Not:
  mov A,R
  call Lis_truthy
  xor A,1
  mov R,Tag+2
  add R,A
  jmp Linterp_dispatch
Linterp_op_IsNumber:
  mov T,Tag
  cmp R,T
  setb dl
  jmp Linterp_bool
Linterp_op_IsType:
  mov A,R
  call Ltype_index
  cmp si,word ptr [J]
  sete dl
  add J,2
  jmp Linterp_bool
Linterp_op_ToNumeric:
  mov C,ToNumeric
  jmp Linterp_unary_slow
Linterp_op_Unary:
  movzx edx,word ptr [J]
  add J,2
  cmp C,126
  je Linterp_unary_slow
Linterp_unary:
  mov A,R
  call Lunary_code
  jmp Linterp_result
Linterp_op_JmpIfFalse:
  mov A,R
  call Lis_truthy
  test A,A
  jz Linterp_op_Jmp
  add J,JMPIF_SIZE
  jmp Linterp_dispatch
Linterp_op_JmpIfTrue:
  mov A,R
  call Lis_truthy
  test A,A
  jnz Linterp_op_Jmp
  add J,JMPIF_SIZE
  jmp Linterp_dispatch
Linterp_op_JmpIfPresent:
  mov A,Tag
  mov B,R
  sub B,A
  cmp B,1
  ja Linterp_op_Jmp
  add J,4
  jmp Linterp_dispatch
Linterp_op_JmpIfNullish:
  mov A,Tag
  mov B,R
  sub B,A
  cmp B,1
  jbe Linterp_op_Jmp
  add J,4
  jmp Linterp_dispatch
Linterp_op_JmpArrays:
  cmp qword ptr [S+ITERATION_CHANGED],0
  je Linterp_op_Jmp
  add J,4
  jmp Linterp_dispatch
Linterp_op_JmpFused:
  mov A,[K+FRAME_CONSTS]
  mov A,[A+CODE_HDR_DESC]
  cmp qword ptr [A+FNDESC_UNFUSED],0
  je Linterp_op_Jmp
  add J,4
  jmp Linterp_dispatch
Linterp_op_JmpLoop:
  interrupted Linterrupted
#ifndef LJS_VM_NOJIT
  lea C,[J+8]
  movsxd T,dword ptr [J]
  lea J,[J+4+T*2]
  mov E,[K+FRAME_CONSTS]
  mov E,[E+CODE_HDR_DESC]
  lea D,[C-4]
  jmp Ljit_entry
#endif
Linterp_op_Jmp:
  movsxd T,dword ptr [J]
  lea J,[J+4+T*2]
  jmp Linterp_dispatch
Linterp_op_Undefs:
  movsx T,word ptr [J]
  movzx eax,word ptr [J+2]
  add J,4
  mov B,Tag
1:
  mov [K+T*8],B
  dec T
  dec A
  jnz 1b
  jmp Linterp_dispatch

// The code from here on belongs to the instruction at offset A in frame D.
// Clobbers: B, C, T, flags
Ljit_place:
  mov esi,[R+JIT_LOG+LOG_COUNT]
  cmp B,(JIT_LOG_END-JIT_LOG-LOG_ITEMS)/16
  jae 1f
  inc dword ptr [R+JIT_LOG+LOG_COUNT]
  shl B,4
  lea T,[R+B+JIT_LOG+LOG_ITEMS]
  lea B,[R+JIT_CODE]
  mov C,J
  sub C,B
  mov [T],edx
  mov dword ptr [T+4],0
  mov [T+8],eax
  mov [T+12],ecx
1:
  ret

Ljit_baseline:
  cmp J,[R+JIT_LIMIT]
  ja Ljit_fail
  mov A,K
  sub A,[R+JIT_FIRST]
#ifndef LJS_VM_NOOPT
  mov H,[R+A*4+JIT_MAP]
#endif
  mov [R+A*4+JIT_MAP],J
  cmp K,[R+JIT_END]
  jae Ljit_finish
  mov A,K
  sub A,[P+FNDESC_CODE]
  xor ecx,ecx
  call Ljit_place
#ifndef LJS_VM_NOOPT
  test H,H
  jz 2f
  jit_movabs JIT_MOV_A,H
  jit_template_begin
    mov H,[A]
    test H,H
    jz 1f
    jmp H
1:
  jit_template_end
2:
#endif
  movzx eax,word ptr [K]
  mov [R+JIT_OP],A
  lea C,[rip+Lop_length]
  movzx edx,byte ptr [C+A]
  lea C,[K+C+2]
  mov [R+JIT_NEXT],C
  cmp A,OP_LdaConst
  jbe Ljit_const
  cmp A,OP_Ldar
  je Ljit_load
  cmp A,OP_Star
  je Ljit_store
  cmp A,OP_Mov
  je Ljit_move
  cmp A,OP_LdaGlobal
  je Ljit_global
  cmp A,OP_StaGlobal
  je Ljit_global
  cmp A,OP_LdaLate
  je Ljit_late
  cmp A,OP_Add
  jb Ljit_generic
  cmp A,OP_TestSne
  jbe Ljit_binary
  cmp A,OP_Inc
  je Ljit_increment
  cmp A,OP_Dec
  je Ljit_increment
  cmp A,OP_Neg
  je Ljit_negate
  cmp A,OP_Not
  je Ljit_invert
  cmp A,OP_ToNumeric
  je Ljit_to_numeric
  cmp A,OP_Jmp
  jb Ljit_generic
  cmp A,OP_JmpLoop
  jbe Ljit_jump
  cmp A,OP_Call
  je Ljit_emit_call
  cmp A,OP_Return
  je Ljit_return
  cmp A,OP_New
  je Ljit_emit_call
  cmp A,OP_Array
  je Ljit_emit_call
  cmp A,OP_CloneArray
  je Ljit_literal
  cmp A,OP_NewObject
  je Ljit_literal
  cmp A,OP_Object
  je Ljit_literal
  cmp A,OP_GetArrayLength
  je Ljit_length
  cmp A,OP_GetNamed
  je Ljit_field
  cmp A,OP_SetNamed
  je Ljit_field
  cmp A,OP_GetKeyed
  je Ljit_element
  cmp A,OP_SetKeyed
  je Ljit_element
  cmp A,OP_SetKeyedStrict
  je Ljit_element
  cmp A,OP_GetTyped
  jb 2f
  cmp A,OP_NewResult
  jb Ljit_typed
2:
  cmp A,OP_InitField
  je Ljit_init
  cmp A,OP_KeyPrimitive
  je Ljit_to_numeric
  cmp A,OP_LdaContext
  je Ljit_context
  cmp A,OP_StaContext
  je Ljit_context
  cmp A,OP_Undefs
  je Ljit_undefs
  cmp A,OP_JmpIfPresent
  je Ljit_nullish
  cmp A,OP_JmpIfNullish
  je Ljit_nullish
  cmp A,OP_IterNext
  je Ljit_iteration
  cmp A,OP_IterOpen
  je Ljit_emit_pattern
  cmp A,OP_IterClose
  je Ljit_emit_pattern
  cmp A,OP_BindNext
  je Ljit_emit_pattern
  cmp A,OP_BindSkip
  je Ljit_emit_pattern
  cmp A,OP_RestArgs
  je Ljit_emit_pattern
  cmp A,OP_ForIn
  je Ljit_iteration
  cmp A,OP_ForInOpen
  je Ljit_emit_pattern
  cmp A,OP_TDZ
  je Ljit_tdz
  cmp A,OP_Debug
  je Ljit_debug
  cmp A,OP_Require
  je Ljit_require
  cmp A,OP_SaveArgs
  je Ljit_save_args
  cmp A,OP_InstanceOf
  je Ljit_instance_of
  cmp A,OP_ArgLength
  je Ljit_saved_length
  cmp A,OP_ArgAt
  je Ljit_saved_at
  cmp A,OP_LdaArg
  je Ljit_saved_parameter
  cmp A,OP_NewResult
  je Ljit_next
  cmp A,OP_IsNumber
  je Ljit_is_number
  cmp A,OP_IsType
  je Ljit_is_type
  cmp A,OP_GetPrivate
  je Ljit_private
  cmp A,OP_SetPrivate
  je Ljit_private
  cmp A,OP_HasPrivate
  je Ljit_private_in
  cmp A,OP_DefinePrivate
  je Ljit_generic
  cmp A,OP_SpreadGuard
  je Ljit_generic
  cmp A,OP_Concat
  jae Ljit_generic
  cmp A,OP_JmpFused
  je Ljit_fused
  cmp A,OP_JmpArrays
  je Ljit_arrays
  .irp op,OP_NewContext,OP_LdaIn,OP_StaIn,OP_ClosureIn
    cmp A,\op
    je Ljit_generic
  .endr
  cmp A,OP_SpreadCall
  je Ljit_emit_spread
  cmp A,OP_SpreadNew
  je Ljit_emit_spread
  cmp A,OP_CallEval
  je Ljit_exit
  cmp A,OP_SuperBase
  je Ljit_emit_base
  cmp A,OP_SuperForward
  jbe 3f
  cmp A,OP_CheckThis
  jb Ljit_emit_bind
  je Ljit_emit_check
  cmp A,OP_ClassFields
  je Ljit_generic
  cmp A,OP_SuperSetter
  je Ljit_emit_check
3:
  cmp A,OP_SuperNew
  jae Ljit_emit_super
  cmp A,OP_TailEval
  jae Ljit_exit
Ljit_generic:
  jit_step
Ljit_next:
  mov K,[R+JIT_NEXT]
  jmp Ljit_baseline
Ljit_saved_length:
  jit_pc K
  jit_runtime Ljit_arg_length
  jmp Ljit_next
Ljit_saved_at:
  jit_pc K
  jit_runtime Ljit_arg_at
  jmp Ljit_next
Ljit_late:
  jit_pc K
  jit_runtime Ljit_load_late
  jmp Ljit_next
Ljit_emit_pattern:
  jit_pc K
  jit_runtime Ljit_pattern
  jmp Ljit_next
Ljit_exit:
  jit_leave K
  jmp Ljit_next
Ljit_return:
  jit_runtime Linterp_return,JIT_JUMP
  jmp Ljit_next
Ljit_emit_base:
  jit_pc K
  jit_runtime Ljit_super_base
  jmp Ljit_next
Ljit_emit_bind:
  jit_pc K
  jit_runtime Ljit_bind_this
  jmp Ljit_next
Ljit_emit_check:
  jit_pc K
  jit_runtime Ljit_super_value
  jmp Ljit_next
Ljit_emit_super:
  jit_pc K
  jit_runtime Ljit_super
  jmp Ljit_result
Ljit_emit_spread:
  jit_pc K
  jit_runtime Ljit_spread
  jmp Ljit_result
Ljit_emit_call:
  jit_pc K
  call Ljit_call_code
  jmp Ljit_next

// Emit the call at K. At run time J has its address and R gets the result.
Ljit_call_code:
#ifndef LJS_VM_NOOPT
  cmp word ptr [K],OP_Call
  jne 8f
  // Keep the indirect call at its own site. Check the live closure and
  // current entry before lending the caller's slots to the callee.
  jit_template_begin
    lea G,[K+JIT_DISP32]
  jit_template_end
  jit_slot
  jit_template_begin
    mov E,[J+6]
    test E,E
    jz 1f
    mov B,[G+FRAME_CALLEE]
    sub B,[S+JIT_AT_FUNCTION]
    cmp B,SCRIPT_SIZE
    jae 1f
    add B,S
    cmp E,[B+8]
    jne 1f
    mov A,[E+FNDESC_JIT]
    test A,A
    jz 1f
    mov T,[E+FNDESC_DIRECT]
    and T,-3
    cmp A,T
    jne 1f
    keep(K,R)
    mov K,G
    mov D,1
    add A,2
    call A
    take(K,T)
    test A,A
    jnz 1f
1:
  jit_template_end
  mov byte ptr [J-1],JIT_RUNTIME_SIZE+3  // skip dispatch and mov R,A
8:
#endif
  jit_runtime Ljit_call
  jit_template_begin
    mov R,A
  jit_template_end
  ret
Ljit_result:
  jit_template_begin
    mov R,A
  jit_template_end
  jmp Ljit_next

Ljit_literal:
  lea C,[K+2]
  jit_pc C
  jit_template_begin
    mov [S+INTERP_PC],J
  jit_template_end
  cmp A,OP_Object
  je 1f
  op_literal K,P
  cmp word ptr [K],OP_CloneArray
  je 2f
  mov B,EMPTY_KIND
  cmp A,B
  je 1f
  // Shapes carry a tag above the address.
  jit_movabs JIT_MOV_B,A
  jit_runtime Lnew_shape
  jmp Ljit_result
1:
  jit_runtime Lnew_object
  jmp Ljit_result
2:
  jit_movabs JIT_MOV_A,A
  jit_template_begin
    call qword ptr [A]
  jit_template_end
  jmp Ljit_result

Ljit_save_args:
  jit_template_begin
    mov A,[K+FRAME_RETURN]
    mov [K+FRAME_ARGS],A
  jit_template_end
  jmp Ljit_next
// The register has the value until there is an arguments object.
Ljit_saved_parameter:
  jit_template_begin
    mov A,[K+FRAME_ARGS]
    cmp A,[S+JIT_TAGS]
    cmovb R,[K+JIT_DISP32]
  jit_template_end
  jit_slot
  jit_template_begin
    jb 1f
1:
  jit_template_end
  jmp Ljit_fast
// The interpreter goes on while the debugger can stop.
Ljit_debug:
  jit_template_begin
    cmp dword ptr [S+DEBUG_ARMED],0
    je 1f
1:
  jit_template_end
  push J
  jit_leave K
  pop A
  mov C,J
  sub C,A
  mov [A-1],dl
  jmp Ljit_next
Ljit_tdz:
  jit_template_begin
    cmp R,[S+JIT_AT_HOLE]
    jne 1f
1:
  jit_template_end
  jmp Ljit_fast
Ljit_require:
  cmp word ptr [K+2],REQUIRE_CALLABLE
  je 1f
  jit_template_begin
    mov A,ArrTag
    cmp R,A
    jae 2f
2:
  jit_template_end
  jmp Ljit_fast
1:
  jit_template_begin
    mov A,FnTag
    cmp R,A
    jae 2f
2:
  jit_template_end
  jmp Ljit_fast
Ljit_instance_of:
  jit_pc K
  jit_runtime Ljit_instance
  jmp Ljit_next
Ljit_private_in:
  jit_pc K
  jit_runtime Ljit_has_private
  jmp Ljit_next
Ljit_is_number:
  jit_template_begin
    mov A,Tag
    cmp R,A
    setb al
    movzx eax,al
    mov R,Tag+2
    add R,A
  jit_template_end
  jmp Ljit_next
Ljit_is_type:
  jit_template_begin
    mov A,R
  jit_template_end
  jit_runtime Ljit_type_index
  jit_template_begin
    cmp al,0
  jit_template_end
  mov al,[K+2]
  mov [J-1],al
  jit_template_begin
    sete al
    movzx eax,al
    mov R,Tag+2
    add R,A
  jit_template_end
  jmp Ljit_next
Ljit_to_numeric:
  jit_template_begin
    cmp R,[S+JIT_AT_TAG]
    jb 1f
1:
  jit_template_end
  jmp Ljit_fast
Ljit_undefs:
  movzx eax,word ptr [K+4]
  cmp A,16
  ja Ljit_generic
  movsx C,word ptr [K+2]
  shl C,3
  jit_template_begin
    mov H,[S+JIT_AT_TAG]
  jit_template_end
1:
  jit_template_begin
    mov [K+JIT_DISP32],H
  jit_template_end
  mov [J-4],edx
  sub C,8
  dec A
  jnz 1b
  jmp Ljit_next

Ljit_context:
  cmp word ptr [K+2],8
  ja Ljit_generic
  jit_template_begin
    mov H,[K+FRAME_CONTEXT]
  jit_template_end
  movzx eax,word ptr [K+2]
1:
  test A,A
  jz 2f
  jit_template_begin
    mov H,[H]
  jit_template_end
  dec A
  jmp 1b
2:
  jit_template_begin
    mov R,[H+JIT_DISP32]
  jit_template_end
  cmp word ptr [K],OP_LdaContext
  je 3f
  mov byte ptr [J-6],0x89
3:
  movzx eax,word ptr [K+4]
  lea A,[A*8+8]
  mov [J-4],eax
  jmp Ljit_next
Ljit_init:
  jit_template_begin
    mov B,[K+JIT_DISP32]
  jit_template_end
  jit_slot
  jit_template_begin
    untag B
    mov [B+JIT_DISP32],R
  jit_template_end
  movzx eax,word ptr [K+4]
  mov [J-4],eax
  jmp Ljit_next

Ljit_length:
  jit_template_begin
    mov C,[K+JIT_DISP32]
  jit_template_end
  jit_slot
  jit_template_begin
    sub C,[S+JIT_AT_ARRAY]
    cmp C,SCRIPT_SIZE
    jae 1f
    cmp qword ptr [S+C+ARR_BACKING],0
    jne 1f
    mov R,[S+C+ARR_LENGTH]
    to_double R
    jmp 1f
1:
  jit_template_end
  mov byte ptr [J-1],JIT_STEP_SIZE
  jit_pc K
  jit_runtime Ljit_text_length
  jmp Ljit_next

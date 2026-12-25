// Handlers for closures, classes, contexts and modules.

Linterp_op_Closure:
  mov A,[J]
  add J,8
  call Lclosure
  mov B,A
  untag B
  mov C,[K+FRAME_CONTEXT]
Linterp_closure_context:
  mov D,[B+8]
  mov D,[D+FNDESC_SKIP]
1:
  test D,D
  jz 2f
  mov C,[C]
  dec D
  jmp 1b
2:
  mov [B+32],C
  jmp Linterp_result
Linterp_op_ClassStart:
  untag R
  mov B,[R]
  mov qword ptr [B+24],0
  mov R,[B+16]
  jmp Linterp_dispatch
Linterp_op_ClassMember:
  interp_reg E
  mov F,[K+T*8-8]
  lea G,[K+T*8-8]
  interp_reg B
  movzx edx,word ptr [J]
  add J,2
  mov A,R
  cmp C,32
  jb 1f
  lea D,[K+T*8]
  jmp Linterp_decorate
1:
  call Lclass_member
  jmp Linterp_dispatch
Linterp_op_ClassFinish:
  interp_reg B
  untag B
  mov B,[B+STATIC_LIST]
  test B,B
  jz Linterp_dispatch
  mov A,R
  call Lclass_fields
  jmp Linterp_result
Linterp_op_ClosureIn:
  mov A,[J+2]
  call Lclosure
  mov B,A
  untag B
  movsx T,word ptr [J]
  mov C,[K+T*8]
  add J,10
  jmp Linterp_closure_context
Linterp_op_NewContext:
  interp_const R
  movzx eax,word ptr [J]
  add J,2
  test A,A
  jz Linterp_dispatch
  lea C,[A*8+8]
  call Lallocate_cell
  mov [C],R
  mov B,Tag
1:
  mov [C+A*8],B
  dec A
  jnz 1b
  mov R,C
  jmp Linterp_dispatch
Linterp_op_LdaIn:
  interp_reg C
  movzx eax,word ptr [J]
  add J,2
  mov R,[C+A*8+8]
  jmp Linterp_dispatch
Linterp_op_StaIn:
  interp_reg C
  movzx eax,word ptr [J]
  add J,2
  mov [C+A*8+8],R
  jmp Linterp_dispatch
Linterp_op_SuperBase:
  call Linterp_super_load
  mov R,C
  jmp Linterp_dispatch
Linterp_op_GetSuper:
  movzx eax,word ptr [J+2]
  mov B,[K+FRAME_CONSTS]
  mov A,[B+A*8]
  movsx T,word ptr [J]
  mov C,[K+T*8]
  call Linterp_super_value
  mov R,A
  add J,IC_GET
  jmp Linterp_dispatch
Linterp_op_SuperPrepare:
  mov R,[R+SELF]
  untag R
  mov R,[R+PROTO]
  jmp Linterp_dispatch
Linterp_op_Import:
  interp_reg A
  mov B,R
  interp_const C
  call Ldynamic_import
  mov R,A
  jmp Linterp_dispatch
Linterp_op_Indirect:
  mov R,[R]
  jmp Linterp_dispatch
Linterp_op_PrivateBrand:
  mov A,R
  mov C,SymbolFn
  call Lunary
  or A,PrivateBase
  jmp Linterp_result
Linterp_op_SpreadGuard:
  mov A,[K+FRAME_CALLEE]
  untag A
  call Lspread_guard
  jmp Linterp_result
Linterp_op_SuperCall:
  interp_reg B
  mov C,[K+T*8+8]
  jmp Linterp_super_call
Linterp_op_DerivedThis:
  mov R,[R+RECEIVER]
  mov [K+FRAME_THIS],R
  jmp Linterp_dispatch
Linterp_op_SuperRef:
  movsx T,word ptr [J]
  add J,2
  lea E,[K+T*8]
  jmp Linterp_super_ref
Linterp_op_SuperSet:
  movsx T,word ptr [J]
  add J,2
  lea E,[K+T*8]
  jmp Linterp_super_set

Linterp_op_LdaContext:
Linterp_op_StaContext:
  movzx edx,word ptr [J+2]
// In: A = opcode, C = slot
Linterp_context_slot:
  movzx edi,word ptr [J]
  add J,4
  mov H,[K+FRAME_CONTEXT]
1:
  test T,T
  jz 2f
  mov H,[H]
  dec T
  jmp 1b
2:
  cmp A,OP_StaContext
  je 3f
  mov R,[H+C*8+8]
  jmp Linterp_dispatch
3:
  mov [H+C*8+8],R
  jmp Linterp_dispatch
Linterp_op_PushContext:
  movzx eax,word ptr [J]
Linterp_push_context:
  add J,2
  lea C,[A*8+8]
  call Lallocate_cell
  mov B,[K+FRAME_CONTEXT]
  mov [C],B
  mov B,Tag
1:
  mov [C+A*8],B
  dec A
  jnz 1b
  mov [K+FRAME_CONTEXT],C
  jmp Linterp_dispatch

Linterp_op_NewTarget:
  mov H,[K+FRAME_CONSTS]
  mov H,[H+CODE_HDR_DESC]
  mov R,[K+FRAME_CALLEE]
  test qword ptr [H+FLAGS],FUSED_TARGET
  jnz Linterp_dispatch
  mov T,[K+FRAME_CALLER]
  add T,[H+FRAME_SIZE]
  mov R,[T-16]
  jmp Linterp_dispatch
Linterp_op_SpreadAppend:
  interp_reg B
  mov A,R
  call Lspread_append
  jmp Linterp_result

#define interp_next jmp Linterp_dispatch

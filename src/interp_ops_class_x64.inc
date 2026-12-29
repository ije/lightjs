// Load the cached setter of an OP_SuperSetter to R. Go to none if the cache
// knows that there is none.
// In: J = operands
// Clobbers: A, B, C, D, H, T, flags. \miss has the raw key in B.
.macro super_setter miss,none
  movsx T,word ptr [J]
  mov C,[K+T*8]
  untag C
  movzx edi,word ptr [J+2]
  mov H,[K+FRAME_CONSTS]
  mov B,[H+T*8]
  untag B
  mov D,[J+SETTER_EPOCH]
  cmp D,[S+MEMBER_EPOCH]
  jne \miss
  cmp C,[J+SETTER_BASE]
  jne \miss
  mov D,[J+SETTER_SLOT]
  test D,D
  jz \none
  test byte ptr [D+PROP_FLAGS],ACCESSOR
  jz \miss
  mov A,[D+PROP_SETTER]
  mov T,A
  sub T,[S+JIT_AT_FUNCTION]
  cmp T,SCRIPT_SIZE
  jae \miss
  mov R,A
.endm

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
  interp_reg E
  mov C,[K+T*8-8]
  untag E
  mov B,[E+STATIC_LIST]
  mov [E+CLASS_HOME],C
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
  allocate KIND_CONTEXT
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
Linterp_op_SuperPrepare:
  mov R,[R+SELF]
  untag R
  mov R,[R+PROTO]
  jmp Linterp_dispatch
Linterp_op_SuperBase:
  movzx edx,word ptr [J]
  add J,2
  mov D,[K+FRAME_CALLEE]
  mov H,D
  untag H
  cmp C,SUPER_CLASS
  ja 1f
  je 2f
  mov H,[H+HOME_OBJECT]
  test H,H
  jz Linterp_super_homeless
  untag H
1:
  mov R,[H+PROTO]
  jmp Linterp_dispatch
2:
  mov C,ObjTag
  xor C,[H+CLASS_HOME]
  mov H,C
  sub C,S
  cmp C,SCRIPT_SIZE
  jb 1b
  mov C,D
  jmp Linterp_class_home
Linterp_op_BindThis:
  movsx T,word ptr [J]
  add J,2
  mov E,[K+T*8+FRAME_THIS]
  jmp Linterp_bind_this
Linterp_op_SuperSetter:
  super_setter Linterp_find_setter,Linterp_super_store
  add J,IC_SETTER
  jmp Linterp_dispatch
// In: B = raw key, D = raw object where the lookup starts, J = operands
Linterp_find_setter:
  movsx T,word ptr [J]
  push [K+T*8]
  lea C,[SP-PROTO]
  call Linterp_watch_absent
  pop C
  je 1f
  test D,D
  jz Linterp_super_store
  test byte ptr [D+PROP_FLAGS],ACCESSOR
  jz 1f
  mov T,[D+PROP_SETTER]
  sub T,[S+JIT_AT_FUNCTION]
  cmp T,SCRIPT_SIZE
  jb 2f
1:
  xor D,D
2:
  untag C
  mov [J+SETTER_BASE],C
  mov [J+SETTER_SLOT],D
  mov A,[S+MEMBER_EPOCH]
  mov [J+SETTER_EPOCH],A
  test D,D
  jz Linterp_super_store
  mov R,[D+PROP_SETTER]
  add J,IC_SETTER
  jmp Linterp_dispatch
// Write R and leave undefined.
Linterp_super_store:
  mov [S+INTERP_PC],J
  movsx T,word ptr [J]
  mov A,[K+T*8]
  movzx edi,word ptr [J+2]
  mov H,[K+FRAME_CONSTS]
  mov B,[H+T*8]
  mov G,[K+FRAME_THIS]
  mov E,R
  call Lsuper_set
  mov A,[K+FRAME_CONSTS]
  mov A,[A+CODE_HDR_DESC]
  test qword ptr [A+FLAGS],STRICT_FN
  jz 1f
  test D,1
  jnz Lthrow_denied_super
1:
  mov R,Tag
  add J,IC_SETTER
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
  allocate KIND_CONTEXT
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

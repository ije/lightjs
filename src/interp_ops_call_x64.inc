// Handlers for calls, spread and arguments.

Linterp_op_CallEval:
  movsx T,word ptr [J]
  lea G,[K+T*8]
  mov C,A
  movzx eax,word ptr [J+2]
  add J,14
  mov F,-8
  tagged T,NativeRef+Eval
  cmp [G+FRAME_CALLEE],T
  je 1f
  cmp A,65535
  jne Linterp_call_frame
  mov B,[G+FRAME_CALLEE]
  mov H,[G+FRAME_THIS]
  jmp Linterp_spread_slots
1:
  cmp A,65535
  jne 2f
  untag R
  mov A,[R]
  mov G,[R+16]
  add G,8
2:
  mov R,Tag
  test A,A
  jz Linterp_dispatch
  mov R,[G-8]
  mov A,R
  shr A,48
  cmp A,(StrTag>>48)&65535
  jne Linterp_dispatch
  mov A,R
  call Lflatten
  untag A
  movzx edi,word ptr [J-10]
  cmp T,WIDE_OPERAND
  jne 1f
  mov edi,[J-20]
1:
  mov H,[K+FRAME_CONSTS]
  mov B,[H+T*8]
  call Lcompile_eval
  // Linterp_run copies the caller's context, this, callee and arguments.
  mov E,A
  xor A,A
  call Linterp_run
  jmp Linterp_result

// Stage VM slots or a dense spread array as generic argument pairs.
Linterp_op_SpreadCall:
  mov C,A
  interp_reg B
  interp_reg H
  jmp 1f
Linterp_op_SpreadNew:
  interp_reg B
  mov H,Tag
  mov C,OP_New
1:
Linterp_spread_slots:
  keep(B,H)
  untag R
  mov A,[R]
  mov G,[R+16]
  mov F,8
  jmp 2f
Linterp_op_SuperSpread:
  mov C,A
  movsx T,word ptr [J]
  add J,IC_SUPER
  mov B,[K+T*8+FRAME_CALLEE]
  jmp Linterp_spread_slots
Linterp_op_SuperForward:
  // Lsuper_new takes the parent class from the pair above the arguments.
  mov C,A
  add J,IC_SUPER
  keep(R,R)
  lea G,[K-8]
  mov A,[K+FRAME_ARGC]
  mov F,-8
  jmp Linterp_stage
Linterp_op_RestArgs:
  movsx T,word ptr [J]
Linterp_rest_args:
  add J,2
  lea G,[K+T*8]
  mov A,[K+FRAME_ARGC]
  xor H,H
  add A,T
  add A,1
  cmovl A,H
  mov F,-8
  mov C,OP_Array
  jmp Linterp_stage
Linterp_op_Call:
Linterp_op_New:
Linterp_op_Array:
  movsx T,word ptr [J]
  lea G,[K+T*8]
  movzx eax,word ptr [J+2]
  mov F,-8
  movzx edx,word ptr [J-2]
  add J,4
  cmp C,OP_Array
  je 2f
  add J,8
Linterp_call_frame:
  mov B,[G+FRAME_CALLEE]
  mov H,Tag
  cmp C,OP_New
  je 1f
  mov H,[G+FRAME_THIS]
  mov T,FnTag
  cmp B,T
  jae 1f
  cmp C,OP_Call
  jne 1f
  // A built-in function can read its arguments in place.
  mov C,B
  call Lnative_try
  jnc Linterp_result
  mov B,C
  mov C,OP_Call
  mov F,-8
  mov H,[G+FRAME_THIS]
1:
  keep(B,H)
  sub G,8
2:
Linterp_stage:
  mov T,A
  shl T,4
  neg T
  lea T,[SP+T+TAIL_SPACE]
  cmp T,BP
  jb Linterp_stage_deep
Linterp_stage_ready:
  mov D,SP
  mov H,A
3:
  test H,H
  jz 4f
  mov B,[G]
  keep(B,B)
  add G,F
  dec H
  jmp 3b
4:
  mov B,SP
  cmp C,OP_Array
  je 5f
  cmp C,OP_New
  je 6f
  cmp C,OP_SuperNew
  jae 8f
  cmp C,OP_TailEval
  jae Linterp_tail_call
  call Ldispatch
  jmp 7f
5:
  mov C,ArrayOf
  call Lunary
  jmp 7f
8:
  call Lsuper_new
  jmp 7f
6:
  call Lconstruct
7:
  mov SP,[K+FRAME_SP]
  jmp Linterp_result
Linterp_stage_deep:
  add T,STACK_BUDGET-TAIL_SPACE
  cmp T,BP
  jb Lthrow_stack
  cmp C,OP_Call
  jne Linterp_stage_ready
  mov T,J
  call Linterp_replaceable
  jne Linterp_stage_ready
  mov C,OP_TailEval
  jmp Linterp_stage_ready
// Test if a call can replace the frame K, which must be below TAIL_SPACE.
// In: T = instruction after the call
// Out: ZF = 1 if the call is in tail position
// Clobbers: H, T
Linterp_replaceable:
  lea H,[SP+TAIL_SPACE]
  cmp H,BP
  jae 3f
  // The frame of a call that the object tier made in place has no dispatch
  // frame to reuse.
  cmp qword ptr [K+160],0
  je 3f
  mov H,[K+FRAME_CONSTS]
// Test if a call is in tail position: strict code, only a Return follows
// and no handler of the function covers it.
// In: T = instruction after the call, H = constants of its code
// Out: ZF = 1 if the frame of the function can be replaced
// Clobbers: H, T
Linterp_tail_site:
  keep(A,H)
  mov A,[H+CODE_HDR_DESC]
  test dword ptr [A+FLAGS],RETURNS_CALL
  jz 5f
  mov A,T
1:
  cmp word ptr [T],OP_Jmp
  jne 2f
  movsxd H,dword ptr [T+2]
  lea T,[T+H*2+6]
  jmp 1b
2:
  cmp word ptr [T],OP_Return
  jne 6f
  mov H,[SP+8]
  sub A,[H+CODE_HDR_CODE]
  mov H,[H+CODE_HDR_HANDLERS]
  test H,H
  jz 6f
4:
  cmp dword ptr [H+RANGE_START],-1
  je 6f
  add H,RANGE_SIZE
  cmp da,[H-RANGE_SIZE+RANGE_START]
  jbe 4b
  cmp da,[H-RANGE_SIZE+RANGE_END]
  ja 4b
5:
  test SP,SP
6:
  take(A,H)
  ret
3:
  test SP,SP
  ret
Linterp_tail_call:
  // Keep the staged pairs while dropping the entry and its handler.
  // The dispatch frame then belongs to the callee.
  mov H,[K+80]
  mov [S+HANDLER],H
  mov H,[K+128]
  mov [S+INTERP_TOP],H
  mov H,[K+136]
  mov [S+INTERP_PC],H
  mov J,[K+152]
  mov R,[K+160]
  mov K,[R]
  jmp Ltail_target
Linterp_op_With:
  mov A,R
  call Lwith_object
  jmp Linterp_result
Linterp_op_NewResult:
  // Lconstruct already selected the result.
  add J,2
  jmp Linterp_dispatch

// Dispatch keeps the original argument pairs above this frame.
Linterp_op_SaveArgs:
  mov A,[K+FRAME_RETURN]
  mov [K+FRAME_ARGS],A
  jmp Linterp_dispatch
Linterp_op_ArgLength:
  mov B,[K+FRAME_ARGS]
  mov A,ObjTag
  cmp B,A
  jae 1f
  cvtsi2sd xmm0,qword ptr [K+FRAME_ARGC]
  movq R,xmm0
  jmp Linterp_dispatch
1:
  addr(R,Llength_name)
  mov A,StrTag
  or R,A
  jmp Linterp_arg_property
Linterp_op_ArgAt:
  mov B,[K+FRAME_ARGS]
  mov A,ObjTag
  cmp B,A
  jae Linterp_arg_property
  movq xmm0,R
  cvttsd2si A,xmm0
  cvtsi2sd xmm1,A
  ucomisd xmm1,xmm0
  jne 1f
  jp 1f
  cmp A,[K+FRAME_ARGC]
  jae 2f
  shl A,4
  sub B,A
  mov R,[B-16]
  jmp Linterp_dispatch
2:
  call Largument_absent
  mov R,[S+JIT_AT_TAG]
  je Linterp_dispatch
  // The key is an exact integer. Restore it.
  movq R,xmm0
1:
  mov B,[K+FRAME_ARGS]
  keep(R,K)
  mov R,[K+FRAME_BCP]
  mov D,B
  mov A,[K+FRAME_ARGC]
  mov E,[K+FRAME_CONSTS]
  mov E,[E+CODE_HDR_DESC]
  mov K,[K+FRAME_CALLER]
  // The environment can be on the stack. Do not refer to it later.
  keep(D,E)
  lea B,[A*8+ARG_VALUES]
  reserve KIND_OBJECT
  take(D,E)
  call Larguments_init
  call Larguments_expand
  mov B,[K+ARGS]
  take(R,K)
  mov [K+FRAME_ARGS],B
Linterp_arg_property:
  mov A,R
  mov C,At
  call Lbinary
  jmp Linterp_result

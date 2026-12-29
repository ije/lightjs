// Handlers for objects, arrays, iteration and destructuring.

Linterp_op_Object:
  call Lnew_object
  jmp Linterp_result
Linterp_op_CloneArray:
  interp_const A
  call qword ptr [A]
  jmp Linterp_result
Linterp_op_WrapArray:
  mov esi,[J]
  add J,4
  mov A,R
  call Larray_wrap
  jmp Linterp_result
Linterp_op_NewObject:
  interp_const B
  mov A,EMPTY_KIND
  cmp B,A
  je Linterp_op_Object
  call Lnew_shape
  jmp Linterp_result
Linterp_op_InitField:
  interp_reg B
  untag B
  movzx edi,word ptr [J]
  add J,2
  mov [B+T],R
  jmp Linterp_dispatch
Linterp_op_DefineNamed:
  interp_reg E
  interp_const B
  mov C,OwnData
  jmp 2f
Linterp_op_DefineOwn:
  interp_reg E
  interp_const B
  jmp 1f
Linterp_op_DefineKeyed:
  interp_reg E
  interp_reg B
1:
  movzx edx,word ptr [J]
  add J,2
2:
  mov A,R
  call Lbinary
  jmp Linterp_dispatch
Linterp_op_KeyPrimitive:
  interp_reg B
  mov T,Tag
  cmp R,T
  jb Linterp_dispatch
  sub B,T
  cmp B,1
  jbe Lthrow_key_primitive
  mov A,R
  mov B,2
  call Lto_primitive
  jmp Linterp_result
Linterp_op_RegExp:
  interp_const A
Linterp_new_regexp:
  call Lregexp_new
  jmp Linterp_result
Linterp_op_InstanceOf:
  interp_reg B
  add J,IC_INSTANCE-2
  mov C,InstanceOf
  jmp Linterp_bin
Linterp_op_ForInOpen:
  movsx T,word ptr [J]
  lea A,[K+T*8]
  mov B,R
  add J,2
  call Lfor_in_open
  jmp Linterp_dispatch
Linterp_op_ForIn:
  movsx T,word ptr [J]
  lea A,[K+T*8]
  add J,2
  call Lfor_in_next
  mov R,A
  mov B,Tag
  cmp A,B
  je Linterp_op_Jmp
  add J,4
  jmp Linterp_dispatch
Linterp_op_IterOpen:
  movsx T,word ptr [J]
  lea B,[K+T*8]
  add J,2
  mov qword ptr [B],0
  mov qword ptr [B+8],0
  mov [B+16],R
  mov qword ptr [B+24],0
  call Literation_open
  jmp Linterp_dispatch
Linterp_op_IterNext:
  movsx T,word ptr [J]
  lea B,[K+T*8]
  add J,2
  call Literation_step
  mov R,A
  test B,B
  jz Linterp_op_Jmp
  add J,4
  jmp Linterp_dispatch
Linterp_op_IterClose:
  movsx T,word ptr [J]
  lea B,[K+T*8]
  add J,2
  call Linterp_iterator_close
  jmp Linterp_dispatch
Linterp_op_RequireObject:
  mov A,Tag
  mov B,R
  sub B,A
  cmp B,1
  jbe Lthrow_destructure
  jmp Linterp_dispatch
.macro interp_bind_op name,helper
Linterp_op_\name:
  movsx T,word ptr [J]
  lea B,[K+T*8]
  add J,2
  call \helper
  jmp Linterp_result
.endm
  interp_bind_op BindNext,Ldestructure_next
  interp_bind_op BindSkip,Ldestructure_skip
  interp_bind_op BindRest,Ldestructure_collect
  interp_bind_op CopyRest,Ldestructure_rest
Linterp_op_JmpIfNotSmi:
  movsx A,word ptr [J]
  add J,2
  to_double A
  cmp R,A
  jne Linterp_op_Jmp
  add J,4
  jmp Linterp_dispatch

.p2align 2
.set Linterp_seq,0

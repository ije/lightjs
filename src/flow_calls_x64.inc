// Calls of the object tier. An inlined function has no frame at run time,
// but its homes are where a real call would put them. An exit only adds the
// frame header, the handler record and the return address.

// Check a call at K for inlining.
// In: C = expected descriptor, D = flags of functions that cannot be inlined
// Out: A = new FR_* record with the scan of the function, or 0
// Clobbers: B, C, D, T, xmm0, flags
Lflow_can_inline:
  keep(E,F)
  keep(G,H)
  mov E,C
  cmp qword ptr [R+FL_TRIED],0
  jne 9f
  test E,E
  jz 9f
  cmp E,[S+HEAP_START]
  jae 9f
  mov A,[R+FL_DEPTH]
  cmp A,FLOW_DEPTH-1
  jae 9f
  lea T,[rip+Linterp_enter]
  cmp [E+ENTRY_PC],T
  je 1f
  lea T,[rip+Linterp_class_enter]
  cmp [E+ENTRY_PC],T
  jne 9f
1:
  test [E+FLAGS],D
  jnz 9f
  mov F,[E+FNDESC_CODE]
  mov G,[E+FNDESC_CODE_END]
  mov C,G
  sub C,F
  cmp C,FLOW_INLINE
  ja 9f
  cmp C,[R+FL_BUDGET]
  ja 9f
  // Arguments beyond the frame would have no homes.
  mov D,[E+FNDESC_NPARAMS]
  shl D,3
  cmp D,[E+FNDESC_FRAME]
  ja 9f
  lea H,[R+FL_FRAMES]
1:
  cmp E,[H+FR_DESC]
  je 9f
  add H,1<<FR_SHIFT
  dec A
  jns 1b
  mov C,[H+FR_AREA-(1<<FR_SHIFT)]
  sub C,[E+FNDESC_FRAME]
  cmp C,FLOW_LINK-FLOW_STACK
  jl 9f
  call Lflow_scan
  test A,A
  jz 8f
  mov C,G
  sub C,F
  sub [R+FL_BUDGET],C
  mov A,H
  jmp 8f
9:
  xor eax,eax
8:
  take(G,H)
  take(E,F)
  ret

// The callee value is A. Guard that its code is descriptor C.
Lflow_callee:
  keep(E,F)
  keep(G,H)
  mov G,C
  mov C,VT_FUNCTION
  call Lflow_raw
  mov E,A
  mov F,D
  test byte ptr [F+V_FLAGS],VF_KIND
  jz 1f
  cmp G,[F+V_KIND]
  jne Lflow_bail
  jmp 9f
1:
  mov T,G
  mov B,E
  mov C,8
  call Lflow_same_word
  mov [F+V_KIND],G
  or byte ptr [F+V_FLAGS],VF_KIND
9:
  take(G,H)
  take(E,F)
  ret

Lflow_op_call:
  call Lflow_nospec
  test D,D
  jnz Lflow_op_generic
  test A,A
  jnz Lflow_call_ways
  flow_slot 2
  sub A,2
  call Lflow_get
  flow_value C,A
  test byte ptr [C+V_FLAGS],VF_CONST
  mov C,[C+V_CONST]
  jnz Lflow_native
  mov C,[K+6]
  and C,~CALL_SHORT
  jz Lflow_op_generic
  mov D,FLOW_NO_INLINE-LEXICAL
  call Lflow_can_inline
  test A,A
  jz Lflow_op_generic
  mov G,A
  mov H,[A+FR_DESC]
// Inline descriptor H, the record of which is G.
Lflow_op_inline:
  flow_slot 2
  lea E,[A-2]
  // A sloppy function gets an object as this.
  lea C,[A-1]
  mov A,C
  call Lflow_get
  mov [R+FT_A],A
  flow_value F,A
  test qword ptr [H+FLAGS],STRICT_FN+LEXICAL
  jnz 3f
  movzx eax,byte ptr [F+V_TYPE]
  cmp A,VT_ANY
  je 1f
  cmp A,VT_NIL
  je 2f
  cmp A,VT_OBJECT
  jb Lflow_op_generic
  cmp A,VT_FUNCTION
  jbe 3f
  jmp Lflow_op_generic
1:
  test byte ptr [F+V_FLAGS],VF_CONST
  jnz Lflow_op_generic
  mov A,[R+FT_A]
  mov C,VT_OBJECT
  call Lflow_raw
  jmp 3f
2:
  call Lflow_result
  mov [R+FT_A],A
  mov A,B
  flow_mem FX_LOAD,A,RG_S,ROOT_ENV+RECEIVER
3:
  mov A,E
  call Lflow_get
  mov [R+FT_B],A
  mov C,H
  call Lflow_callee
  test qword ptr [H+FLAGS],LEXICAL
  jz 4f
  call Lflow_lexical_this
  mov [R+FT_A],A
4:
  mov qword ptr [G+FR_KIND],FRAME_CALL
  mov qword ptr [G+FR_OBJECT],0
Lflow_enter:
  call Lflow_passed
  mov [G+FR_ARGC],A
  call Lflow_params
  call Lflow_push
  jmp Lflow_next

// Out: A = value of this in the arrow function G with the closure FT_B
Lflow_lexical_this:
  call Lflow_new
  mov byte ptr [C+V_TYPE],VT_NIL
  mov byte ptr [C+V_FLAGS],VF_CONST
  mov D,Tag
  mov [C+V_CONST],D
  mov D,[G+FR_LIVE]
  mov D,[D]
  bt D,FS_THIS
  jnc 1f
  mov eax,[R+FT_B]
  flow_value C,A
  movzx eax,byte ptr [C+V_REG]
  dec A
  mov B,A
  flow_mem FX_LOAD,RG_C,B,32
  call Lflow_result
  push A
  flow_mem FX_LOAD,B,RG_C,RECEIVER
  pop A
1:
  ret

// Put the operands of the call at K and undefined for the other parameters of
// descriptor H into FL_ARGV. In: G = record with FR_ARGC. Clobbers E, F too.
Lflow_params:
  keep(G,H)
  call Lflow_filled
  mov H,A
  mov G,[G+FR_ARGC]
  xor F,F
  cmp word ptr [K],OP_SuperForward
  je 1f
  // A setter gets the value of the assignment.
  mov F,FS_ACC
  cmp word ptr [K],OP_SetNamed
  je 1f
  flow_slot 2
  lea F,[A+1]
  jmp 1f
// The same for the read of a getter, which passes no arguments.
Lflow_no_params:
  keep(G,H)
  mov H,[H+FNDESC_NPARAMS]
  xor G,G
1:
  xor E,E
2:
  cmp E,H
  jae 5f
  cmp E,G
  jae 3f
  lea A,[F+E]
  call Lflow_get
  jmp 4f
3:
  call Lflow_new
  mov byte ptr [C+V_TYPE],VT_NIL
  mov byte ptr [C+V_FLAGS],VF_CONST
  mov D,Tag
  mov [C+V_CONST],D
4:
  mov [R+FL_ARGV+E*2],ax
  inc E
  jmp 2b
5:
  take(G,H)
  ret

// Set the place of the frame G for descriptor H below the current frame. Its
// size is that of a real frame, see Linterp_run.
Lflow_room:
  mov A,[G+FR_AREA-(1<<FR_SHIFT)]
  flow_saves_args H
  jne 1f
  mov C,[G+FR_ARGC]
  shl C,4
  sub A,C
1:
  sub A,FLOW_LINK
  mov [G+FR_HOME],A
  mov C,[G+FR_ARGC]
  lea C,[C*8+15]
  and C,-16
  cmp C,[H+FNDESC_FRAME]
  cmovb C,[H+FNDESC_FRAME]
  sub A,C
  mov [G+FR_AREA],A
  neg A
  cmp A,FLOW_STACK
  ja Lflow_fail
  cmp A,[R+FL_AREA]
  jbe 1f
  mov [R+FL_AREA],A
1:
  ret

// Make G the current frame, with K at its first instruction.
// In: G = record with FR_ARGC, FR_KIND and FR_OBJECT, H = descriptor,
//     K = call, FT_A = this, FT_B = callee, FL_ARGV = parameters
// Clobbers E, F too.
Lflow_push:
  mov E,[R+FL_FRAME]
  mov [E+FR_CALL],K
  call Lflow_after
  mov [E+FR_AFTER],A
  // Both frames keep the accumulator in the same word.
  mov F,[R+FL_DEPTH]
  shl F,6
  add F,FS_ACC
  call Lflow_vacate
  call Lflow_room
  call Lflow_store_pairs
  jmp 7f
// Out: A = slots that the current frame needs after the call at K
// Clobbers: B, C, D, T, flags
Lflow_after:
  keep(E,F)
  mov E,[R+FL_FRAME]
  movzx eax,word ptr [K]
  lea C,[rip+Lop_length]
  movzx eax,byte ptr [C+A]
  lea C,[K+A+2]
  sub C,[E+FR_CODE]
  shl C,2
  add C,[E+FR_LIVE]
  mov C,[C]
  btr C,FS_ACC
  cmp qword ptr [R+FL_DEPTH],0
  je 1f
  bts C,FS_THIS
  bts C,FS_CALLEE
1:
  // A handler can need more than the code after the call.
  push H
  mov H,E
  mov A,C
  mov F,[H+FR_CODE]
  mov E,[H+FR_DESC]
  call Lflow_handled
  pop H
  or A,[R+FL_KEEP]
  mov qword ptr [R+FL_KEEP],0
  take(E,F)
  ret
7:
  // The maps of the new frame
  mov T,[R+FL_MAP]
  add T,FLOW_MAP
  mov E,T
  xor eax,eax
  mov D,FLOW_MAP/8
  rep stosq
  lea T,[E+FLOW_TO_HOMES]
  mov D,FLOW_MAP/8
  rep stosq
  mov A,[R+FT_A]
  mov [E+FS_THIS*2],ax
  mov A,[R+FT_B]
  mov [E+FS_CALLEE*2],ax
  call Lflow_filled
  mov D,A
  lea B,[R+FL_ARGV]
  mov T,E
  rep movsw
  // Free the operands of the call.
  mov A,[R+FL_FRAME]
  mov F,[A+FR_AFTER]
  mov C,[R+FL_MAP]
  xor D,D
4:
  bt F,D
  jc 5f
  mov word ptr [C+D*2],0
5:
  inc D
  cmp D,64
  jb 4b
  mov qword ptr [G+FR_JOIN],0
  mov A,[R+FL_WAYS]
  mov [G+FR_WAYS],A
  mov qword ptr [R+FL_WAYS],0
  test A,A
  jz 5f
  mov A,[A+WY_JOIN]
  mov [G+FR_JOIN],A
  jmp 6f
5:
  cmp qword ptr [G+FR_RETURNS],1
  je 6f
  mov B,LB_SIZE
  call Lflow_reserve
  mov [G+FR_JOIN],C
  mov A,[G+FR_RETURNS]
  mov [C+LB_PREDS],A
6:
  // Errors need the whole chain of calls.
  mov eax,[R+JIT_LOG+LOG_FRAMES]
  cmp A,JIT_LOG_FRAMES
  jae Lflow_fail
  inc dword ptr [R+JIT_LOG+LOG_FRAMES]
  mov D,[R+FL_DEPTH]
  mov esi,[R+FL_CHAIN+D*4]
  mov [R+FL_CHAIN+D*4+4],eax
  shl A,4
  mov [R+A+JIT_LOG+LOG_FRAME],H
  mov [R+A+JIT_LOG+LOG_FRAME+8],esi
  mov C,[G-(1<<FR_SHIFT)+FR_CALL]
  sub C,[G-(1<<FR_SHIFT)+FR_CODE]
  mov [R+A+JIT_LOG+LOG_FRAME+12],edx
  inc qword ptr [R+FL_DEPTH]
  mov [R+FL_FRAME],G
  mov [R+FL_MAP],E
  mov K,[H+FNDESC_CODE]
  ret

// Make the caller the current frame again. Out: G = record of the callee
Lflow_leave:
  mov G,[R+FL_FRAME]
  dec qword ptr [R+FL_DEPTH]
  sub qword ptr [R+FL_MAP],FLOW_MAP
  lea A,[G-(1<<FR_SHIFT)]
  mov [R+FL_FRAME],A
  mov K,[A+FR_CALL]
  mov qword ptr [R+FL_EXIT],0
  ret

// Load the values that only have a home in the current frame but are still in
// use after it. In: E = result. Clobbers A, B, C, D, T, F, H, xmm0, xmm1, flags
Lflow_rescue:
  mov F,[R+FL_MAP]
  add F,FLOW_TO_HOMES
  mov H,64
1:
  movzx eax,word ptr [F]
  test A,A
  jz 3f
  flow_value C,A
  test byte ptr [C+V_FLAGS],VF_CONST
  jnz 3f
  cmp byte ptr [C+V_REG],0
  jne 3f
  cmp byte ptr [C+V_XMM],0
  jne 3f
  dec qword ptr [R+FL_DEPTH]
  call Lflow_kept
  jnz 2f
  cmp A,E
  je 21f
  call Lflow_used
  jnz 21f
2:
  inc qword ptr [R+FL_DEPTH]
  jmp 3f
21:
  inc qword ptr [R+FL_DEPTH]
  call Lflow_gpr
  push A
  mov B,A
  movzx eax,word ptr [F]
  call Lflow_tagged
  pop C
  movzx eax,word ptr [F]
  call Lflow_assign
3:
  add F,2
  dec H
  jnz 1b
  ret

Lflow_op_return:
  flow_acc
  mov E,A
  mov G,[R+FL_FRAME]
  cmp qword ptr [R+FL_DEPTH],0
  je 5f
  cmp qword ptr [G+FR_KIND],FRAME_NEW
  jne 2f
  // A constructor returns its object instead of a primitive.
  flow_value C,E
  movzx eax,byte ptr [C+V_TYPE]
  cmp A,VT_ANY
  je Lflow_bail
  cmp A,VT_OBJECT
  jb 1f
  cmp A,VT_FUNCTION
  jbe 2f
1:
  // A derived class throws.
  cmp qword ptr [G+FR_OBJECT],0
  je Lflow_bail
  mov E,[G+FR_OBJECT]
2:
  call Lflow_rescue
  cmp qword ptr [G+FR_JOIN],0
  jne 3f
  call Lflow_leave
  cmp qword ptr [G+FR_KIND],FRAME_EACH
  je Lflow_each_next
  mov A,E
  jmp Lflow_define
3:
  mov F,K
  mov H,[G+FR_JOIN]
  call Lflow_leave
  mov A,E
  mov C,FS_ACC
  call Lflow_put
  mov A,[R+FL_FRAME]
  mov C,[A+FR_AFTER]
  bts C,FS_ACC
  mov A,H
  call Lflow_arrive
  mov A,CC_ALWAYS
  mov C,H
  call Lflow_jump
  // Continue behind the return with the next label.
  inc qword ptr [R+FL_DEPTH]
  add qword ptr [R+FL_MAP],FLOW_MAP
  mov [R+FL_FRAME],G
  mov K,F
  mov qword ptr [R+FL_DEAD],1
  jmp Lflow_advance
5:
  mov A,E
  mov B,RG_R
  call Lflow_tagged
  flow_emit
    jmp qword ptr [S+JIT_AT_Linterp_return]
  flow_done
  mov qword ptr [R+FL_DEAD],1
  jmp Lflow_advance

// The end of the region or of an inlined function
Lflow_end:
  cmp qword ptr [R+FL_DEPTH],0
  je Lflow_finish
  mov qword ptr [R+FL_DEAD],1
  call Lflow_leave
  cmp qword ptr [G+FR_WAYS],0
  jne Lflow_end_way
  mov A,[G+FR_JOIN]
  test A,A
  jz 1f
  call Lflow_bind
1:
  // The loop around a callback needs its end even if no path returns.
  cmp qword ptr [G+FR_KIND],FRAME_EACH
  jne Lflow_advance
  cmp qword ptr [R+FL_DEAD],0
  jne Lflow_each_next
  flow_acc
  mov E,A
  jmp Lflow_each_next

// new F(...) with a plain function. The guard is on the code of F, and the
// prototype comes from its closure at run time.
Lflow_op_new:
  call Lflow_nospec
  test A,A
  jnz Lflow_op_generic
  mov edx,[K+6]
  test C,C
  jz Lflow_op_generic
  add C,S
  call Lflow_find_constructor
  test A,A
  jz Lflow_op_forward
  test qword ptr [H+FLAGS],DERIVED
  jnz Lflow_new_derived
  call Lflow_guard_throw
  flow_slot 2
  sub A,2
  call Lflow_get
  mov [R+FT_B],A
  mov C,H
  call Lflow_callee
  mov A,[R+FT_B]
  flow_value C,A
  movzx eax,byte ptr [C+V_REG]
  dec A
  mov B,A
  flow_reg FX_LOAD,RG_C,B
  flow_call Lflow_construct
  flow_guard CC_NE
  call Lflow_made
  mov byte ptr [C+V_FLAGS],VF_PLAIN+VF_HEAD
  mov [R+FT_A],E
  mov qword ptr [G+FR_KIND],FRAME_NEW
  mov [G+FR_OBJECT],E
  jmp Lflow_enter

// new F(...) with F = function() { this.f.apply(this, arguments) }. The call
// site knows the code of f. Enter both functions.
Lflow_op_forward:
  cmp dword ptr [K+10],0
  je Lflow_op_generic
  mov edx,[K+6]
  add C,S
  mov D,FLOW_NO_INLINE-NEED_ARGS
  call Lflow_can_inline
  test A,A
  jz Lflow_op_generic
  mov G,A
  mov H,[G+FR_DESC]
  cmp qword ptr [G+FR_RETURNS],1
  jne Lflow_op_generic
  mov E,H
  call Lflow_forwarder
  test A,A
  jz Lflow_op_generic
  mov [R+FT_C],A
  mov [R+FT_D],C
  call Lflow_passed
  mov [G+FR_ARGC],A
  call Lflow_room
  inc qword ptr [R+FL_DEPTH]
  mov edx,[K+10]
  add C,S
  mov D,FLOW_NO_INLINE
  call Lflow_can_inline
  dec qword ptr [R+FL_DEPTH]
  test A,A
  jz Lflow_op_generic
  mov [R+FT_E],A
  call Lflow_guard_throw
  flow_slot 2
  sub A,2
  call Lflow_get
  mov [R+FT_B],A
  mov C,VT_FUNCTION
  call Lflow_raw
  mov E,A
  mov C,[R+FT_D]
  mov ecx,[K+10]
  add D,S
  call Lflow_forward_record
  mov F,A
  flow_reg FX_LOAD,RG_C,E
  mov C,F
  mov A,RG_A
  call Lflow_const32
  flow_call Lflow_run_forward
  flow_guard CC_NE
  call Lflow_made
  mov byte ptr [C+V_FLAGS],VF_PLAIN+VF_HEAD
  mov [R+FT_A],E
  mov qword ptr [G+FR_KIND],FRAME_NEW
  mov [G+FR_OBJECT],E
  call Lflow_result
  mov [R+FT_F],A
  mov byte ptr [C+V_TYPE],VT_FUNCTION
  mov byte ptr [C+V_RAW],1
  mov byte ptr [C+V_FLAGS],VF_KIND
  mov eax,[K+10]
  add A,S
  mov [C+V_KIND],A
  flow_reg FX_LOAD,B,RG_D
  movzx eax,word ptr [K+4]
  mov [G+FR_ARGC],A
  push A
  mov A,[R+FT_E]
  mov H,[A+FR_DESC]
  call Lflow_params
  mov H,[G+FR_DESC]
  call Lflow_push
  mov K,[R+FT_C]
  mov G,[R+FT_E]
  pop qword ptr [G+FR_ARGC]
  mov H,[G+FR_DESC]
  mov qword ptr [G+FR_KIND],FRAME_CALL
  mov A,[R+FT_F]
  mov [R+FT_B],A
  call Lflow_push
  jmp Lflow_next

// Run the bytecode through the shared routines. All live values go to their
// homes first and all facts about objects end.
Lflow_op_generic:
  // Helpers of a handler can come here, too.
  mov SP,[R+FL_SP]
  call Lflow_flush
  movzx eax,word ptr [K]
  cmp A,OP_Call
  je 1f
  cmp A,OP_New
  je 1f
  cmp A,OP_Array
  jne 2f
1:
  call Ljit_call_code
  jmp Lflow_resume
13:
  cmp qword ptr [R+FL_DEPTH],0
  je 14f
  // Ljit_super reads the number of arguments that it forwards.
  mov F,[R+FL_FRAME]
  mov C,[F+FR_ARGC]
  mov A,RG_A
  call Lflow_const32
  mov C,[F+FR_HOME]
  add C,FRAME_ARGC
  flow_mem FX_STORE,RG_A,RG_SP,C
14:
  flow_call Ljit_super
  flow_emit
    mov R,A
  flow_done
  jmp Lflow_resume
12:
  flow_call Ljit_spread
  flow_emit
    mov R,A
  flow_done
  jmp Lflow_resume
2:
  cmp A,OP_SpreadCall
  je 12b
  cmp A,OP_SpreadNew
  je 12b
  lea C,[A-OP_SuperNew]
  cmp C,OP_SuperForward-OP_SuperNew
  jbe 13b
  cmp A,OP_SuperSpread
  je 13b
  cmp A,OP_GetNamed
  je 3f
  cmp A,OP_SetNamed
  je 4f
  cmp A,OP_LdaLate
  je 5f
  cmp A,OP_GetKeyed
  je 15f
  cmp A,OP_SetKeyed
  je 16f
  cmp A,OP_SetKeyedStrict
  je 16f
  cmp A,OP_InstanceOf
  je 8f
  cmp A,OP_GetPrivate
  je 9f
  cmp A,OP_SetPrivate
  je 10f
  cmp A,OP_HasPrivate
  je 11f
  cmp A,OP_Add
  jb 6f
  cmp A,OP_Shr
  jbe 7f
  cmp A,OP_TestEq
  jb 6f
  cmp A,OP_TestSne
  ja 6f
  flow_call Lflow_step_equal
  jmp Lflow_resume
3:
  call Lflow_operand
  flow_call Ljit_get_field
  jmp Lflow_resume
4:
  call Lflow_operand
  flow_call Ljit_set_field
  jmp Lflow_resume
5:
  flow_call Ljit_load_late
  jmp Lflow_resume
6:
  flow_call Ljit_step
  jmp Lflow_resume
15:
  flow_call Ljit_get_element
  jmp Lflow_resume
16:
  flow_call Ljit_set_element
  jmp Lflow_resume
9:
  flow_call Ljit_get_private
  jmp Lflow_resume
10:
  flow_call Ljit_set_private
  jmp Lflow_resume
11:
  flow_call Ljit_has_private
  jmp Lflow_resume
8:
  flow_call Ljit_instance
  jmp Lflow_resume
7:
  flow_call Ljit_operate
Lflow_resume:
  call Lflow_back
  cmp qword ptr [R+FL_WAYS],0
  jne Lflow_last_way
  mov A,E
  jmp Lflow_define
// Load the first operand into rdx, relative to the run time K.
Lflow_operand:
  movsx G,word ptr [K+2]
  shl G,3
  flow_mem FX_LOAD,RG_C,RG_K,G
  ret

// The code of a new closure is known.
Lflow_op_closure:
  call Lflow_flush
  flow_call Ljit_step
  call Lflow_back
  flow_value C,E
  mov byte ptr [C+V_TYPE],VT_FUNCTION
  or byte ptr [C+V_FLAGS],VF_KIND
  mov A,[K+2]
  mov [C+V_KIND],A
  mov A,E
  jmp Lflow_define

// Before a call: write the homes, load the accumulator and let K and J name
// the current frame and instruction.
Lflow_flush:
  mov F,[R+FL_FRAME]
  mov C,K
  sub C,[F+FR_CODE]
  shl C,2
  add C,[F+FR_LIVE]
  mov G,[C]
  cmp qword ptr [R+FL_DEPTH],0
  je 1f
  bts G,FS_THIS
  bts G,FS_CALLEE
1:
  mov C,G
  call Lflow_sync
  bt G,FS_ACC
  jnc 2f
  flow_acc
  mov B,RG_R
  call Lflow_tagged
2:
  cmp qword ptr [R+FL_DEPTH],0
  je 3f
  // The header that a runtime routine can read.
  mov G,[F+FR_HOME]
  lea C,[G+FRAME_CALLEE]
  flow_mem FX_LOAD,RG_C,RG_SP,C
  flow_emit
    sub C,[S+JIT_AT_FUNCTION]
    mov C,[S+C+32]
  flow_done
  lea C,[G+FRAME_CONTEXT]
  flow_mem FX_STORE,RG_C,RG_SP,C
  mov A,[F+FR_DESC]
  mov C,[A+FNDESC_CONSTS]
  mov A,RG_C
  call Lflow_const
  lea C,[G+FRAME_CONSTS]
  flow_mem FX_STORE,RG_C,RG_SP,C
  lea C,[G+FRAME_SP]
  flow_mem FX_STORE,RG_SP,RG_SP,C
  flow_mem FX_LEA,RG_K,RG_SP,G
3:
  call Lflow_name_pc
  jit_pc K
  ret
// Write the instruction of the first frame where Linterp_caught finds it.
// Clobbers: A, B, D, T, flags. At run time A.
Lflow_name_pc:
  cmp qword ptr [R+FL_TRY],0
  je 9f
  call Lflow_outer
  jit_address JIT_LEA_A,A
  flow_emit
    mov [SP+FLOW_PC],A
  flow_done
9:
  ret
// Out: A = instruction of the first frame
Lflow_outer:
  mov A,K
  cmp qword ptr [R+FL_DEPTH],0
  je 1f
  mov A,[R+FL_FRAMES+FR_CALL]
1:
  ret
// Before an allocation that keeps the values in registers: a handler of this
// function can catch its RangeError. Clobbers: A, B, C, D, T, xmm0, flags
Lflow_guard_throw:
  mov C,[R+FL_TRY]
  test C,C
  jz 9f
  call Lflow_outer
  sub A,[P+FNDESC_CODE]
1:
  mov ecx,[C+RANGE_START]
  cmp ecx,-1
  je 9f
  cmp eax,ecx
  jb 2f
  cmp eax,[C+RANGE_END]
  jb 3f
2:
  add C,RANGE_SIZE
  jmp 1b
3:
  mov D,[R+FL_FRAME]
  mov C,K
  sub C,[D+FR_CODE]
  shl C,2
  add C,[D+FR_LIVE]
  mov C,[C]
  call Lflow_sync
  call Lflow_name_pc
9:
  ret
// After it. Out: E = id of the accumulator, in rbx
Lflow_back:
  cmp qword ptr [R+FL_DEPTH],0
  je 1f
  flow_emit
    mov K,[SP+8]
    mov [S+INTERP_TOP],K
  flow_done
1:
  call Lflow_clear
  call Lflow_forget
  call Lflow_new
  mov E,A
  mov byte ptr [C+V_REG],RG_R+1
  mov [R+FL_REGS+RG_R*4],eax
  ret

// An operation that can change slots of the first frame
Lflow_op_unknown:
  call Lflow_flush
  cmp word ptr [K],OP_ForIn
  je 1f
  cmp word ptr [K],OP_ForInOpen
  je 2f
  flow_call Ljit_step
  jmp 3f
2:
  flow_call Ljit_pattern
3:
  call Lflow_back
  call Lflow_unmap
  mov A,E
  jmp Lflow_define
1:
  flow_call Ljit_enumerate
  call Lflow_back
  call Lflow_unmap
  mov A,E
  mov C,FS_ACC
  call Lflow_put
  movsxd A,dword ptr [K+4]
  lea A,[K+A*2+8]
  call Lflow_target
  mov G,A
  // All other slots are in their homes. This only stores rbx, which leaves
  // the flags of the call alone.
  call Lflow_arrive
  mov A,CC_E
  mov C,G
  call Lflow_jump
  jmp Lflow_advance
Lflow_unmap:
  xor eax,eax
  lea T,[R+FL_SLOTS]
  mov D,FLOW_MAP/8
  rep stosq
  lea T,[R+FL_HOMES]
  mov D,FLOW_MAP/8
  rep stosq
  ret

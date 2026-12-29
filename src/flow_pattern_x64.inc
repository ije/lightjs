// Iterators of plain arrays in the object tier. The four registers of a
// record hold what the interpreter has there: the index of the next element
// as a number, zero, the array and zero for its kind. An exit continues with this
// record. ITERATION_CHANGED tells if a script changed how arrays iterate.
#define RECORD_SOURCE 2     // registers below the first one
#define RECORD_KIND   3

// Uses and definitions of the iterator instruction A at K.
// Out: C = uses, D = definitions
// Clobbers: A, B, T, flags
Lflow_record_operands:
  mov T,A
  flow_slot 2
  lea D,[A-RECORD_KIND]
  mov edx,15
  shl C,cl                   // all registers of the record
  mov esi,1<<RECORD_KIND
  shl B,cl                   // its index
  mov eax,1
  shl A,cl                   // its kind
  xor D,D
  bts D,FS_ACC
  cmp T,OP_IterNext
  je 1f
  jb 2f
  cmp T,OP_IterClose
  je 3f
  // The kind changes at the end of an array pattern.
  or D,A
1:
  or D,B
  ret
2:
  xchg C,D
  ret
3:
  or C,D
  xor D,D
  ret

// Give the registers that the instruction at K wrote to their homes new
// values. Clobbers: E, F, G
Lflow_record_changed:
  movzx eax,word ptr [K]
  call Lflow_record_operands
  btr D,FS_ACC
  mov E,D
1:
  test E,E
  jz 2f
  bsf F,E
  lea A,[E-1]
  and E,A
  call Lflow_new
  mov C,[R+FL_MAP]
  mov [C+F*2],ax
  mov [C+F*2+FLOW_TO_HOMES],ax
  jmp 1b
2:
  ret

// Run the iterator instruction at K in the runtime.
Lflow_record_runtime:
  mov SP,[R+FL_SP]
  call Lflow_flush
  movzx eax,word ptr [K]
  cmp A,OP_IterNext
  je 1f
  flow_call Ljit_pattern
  call Lflow_back
  push E
  call Lflow_record_changed
  pop A
  jmp Lflow_define
1:
  flow_call Ljit_iterate
  call Lflow_back
  push E
  call Lflow_step_at
  test D,D
  jnz 2f
  // Leave with a function. The step has changed nothing then.
  mov [R+FL_EXIT],D
  flow_guard CC_B
  mov qword ptr [R+FL_EXIT],0
2:
  call Lflow_record_changed
  pop A
  mov C,FS_ACC
  call Lflow_put
  call Lflow_step_at
  mov A,B
  call Lflow_target
  mov G,A
  // All other slots are in their homes. This only stores rbx, which leaves
  // the flags of the call alone.
  call Lflow_arrive
  mov A,CC_E
  mov C,G
  call Lflow_jump
Lflow_step_next:
  call Lflow_step_at
  mov K,C
  jmp Lflow_next

// Find out where the IterNext at K continues. The code that follows it calls
// a next method, see Lgen_iterator_step.
// In: T = descriptor of its function
// Out: D = STEP_*, B = branch target or 0, C = next instruction
// Clobbers: T, flags
// Preserves: A, E, F, G, H, P, K, J, R
#define STEP_NATIVE 0       // it has not called a function: skip the call
#define STEP_CLOSURE 1      // it has: go to the call
#define STEP_ANY    2       // one of these guesses was wrong
Lflow_step_at:
  mov D,[R+FL_FRAME]
  mov T,[D+FR_DESC]
Lflow_step_ways:
  push A
  call Lflow_failed
  mov ecx,STEP_ANY
  movsxd B,dword ptr [K+4]
  lea B,[K+B*2+8]
  lea C,[K+8]
  test A,A
  jnz 1f
  mov ecx,STEP_CLOSURE
  xor B,B
  lea C,[K+STEP_CODE]
  cmp qword ptr [K+STEP_CALL],0
  jne 1f
  xor D,D
  movsxd B,dword ptr [K+STEP_END]
  lea B,[K+B*2+STEP_END+4]
  movsxd C,dword ptr [K+STEP_JUMP]
  lea C,[K+C*2+STEP_JUMP+4]
1:
  pop A
  ret

// Leave if a script changed how arrays iterate.
Lflow_iteration:
  keep(E,E)
  mov E,RG_S
  mov eax,ITERATION_CHANGED
  call Lflow_zero
  take(E,E)
  ret

Lflow_op_iter_open:
  call Lflow_nospec
  or A,[S+ITERATION_CHANGED]
  jnz Lflow_record_runtime
  flow_acc
  mov F,A
  call Lflow_maybe_array
  jne Lflow_record_runtime
  call Lflow_iteration
  mov A,F
  mov C,VT_ARRAY
  call Lflow_raw
  mov E,A
  call Lflow_plain_array
  flow_slot 2
  mov G,A
  mov A,F
  lea C,[G-RECORD_SOURCE]
  call Lflow_put
  call Lflow_new
  mov byte ptr [C+V_FLAGS],VF_CONST
  mov byte ptr [C+V_TYPE],VT_NUMBER
  mov C,G
  call Lflow_put
  lea C,[G-1]
  call Lflow_put
  lea C,[G-RECORD_KIND]
  call Lflow_put
  jmp Lflow_advance

// Out: ZF = 1 if value A can be an array. Clobbers: C
Lflow_maybe_array:
  flow_value C,A
  test byte ptr [C+V_FLAGS],VF_CONST
  jnz 1f
  cmp byte ptr [C+V_TYPE],VT_ANY
  je 1f
  cmp byte ptr [C+V_TYPE],VT_ARRAY
1:
  ret

// Out: ZF = 1 if the record at K has the constant kind of an array, F = slot
//      of its index
Lflow_array_record:
  flow_slot 2
  mov F,A
  lea A,[F-RECORD_KIND]
  call Lflow_get
  flow_value C,A
  test byte ptr [C+V_FLAGS],VF_CONST
  jz 1f
  cmp qword ptr [C+V_CONST],0
  ret
1:
  test SP,SP
  ret

// Load the array of the record in slot F. Out: E = register
Lflow_record_source:
  lea A,[F-RECORD_SOURCE]
  call Lflow_get
  mov C,VT_ARRAY
  call Lflow_raw
  mov E,A
  ret

// The next element of a pattern. The end of the array and a hole leave.
Lflow_op_bind_next:
  call Lflow_nospec
  test A,A
  jnz Lflow_record_runtime
  call Lflow_array_record
  jne Lflow_record_runtime
  mov A,F
  call Lflow_get
  flow_value C,A
  test byte ptr [C+V_FLAGS],VF_CONST
  jz Lflow_record_runtime
  cvttsd2si G,qword ptr [C+V_CONST]
  cmp G,127
  ja Lflow_record_runtime
  call Lflow_record_source
  // cmp qword ptr [E+ARR_LENGTH],G
  flow_mem (FX_W+0x83),7,E,ARR_LENGTH
  mov [J],wg
  inc J
  flow_guard CC_BE
  flow_mem FX_LOAD,RG_D,E,ARR_ELEMENTS
  shl G,3
  flow_mem FX_LOAD,RG_D,RG_D,G
  shr G,3
  call Lflow_element_value
  mov E,A
  call Lflow_new
  inc G
  cvtsi2sd xmm0,G
  movsd qword ptr [C+V_CONST],xmm0
  mov byte ptr [C+V_FLAGS],VF_CONST
  mov byte ptr [C+V_TYPE],VT_NUMBER
  mov C,F
  call Lflow_put
  mov A,E
  jmp Lflow_define

// Such an iterator only has something to close if a script changed it.
Lflow_op_iter_close:
  call Lflow_nospec
  or A,[S+ITERATION_CHANGED]
  jnz Lflow_record_runtime
  call Lflow_array_record
  jne Lflow_record_runtime
  call Lflow_iteration
  jmp Lflow_advance

// The step of a loop over an array. Its end branches, a hole leaves.
Lflow_op_iter_next:
  call Lflow_step_at
  cmp D,STEP_CLOSURE
  ja Lflow_record_runtime
  je Lflow_step_closure
  mov G,B
  flow_slot 2
  mov F,A
  lea A,[F-RECORD_SOURCE]
  call Lflow_get
  call Lflow_maybe_array
  jne Lflow_record_runtime
  mov A,G
  call Lflow_target
  mov G,A
  mov H,C
  call Lflow_array_record
  je 1f
  lea A,[F-RECORD_KIND]
  call Lflow_get
  flow_value C,A
  test byte ptr [C+V_FLAGS],VF_CONST
  jnz Lflow_record_runtime
  mov B,RG_A
  call Lflow_tagged
  flow_emit
    test A,A
  flow_done
  flow_guard CC_NE
1:
  call Lflow_record_source
  mov A,F
  call Lflow_get
  flow_value C,A
  mov byte ptr [C+V_TYPE],VT_NUMBER
  call Lflow_number
  push A
  // The next index
  call Lflow_result_number
  mov [R+FT_A],A
  mov [R+FT_B],B
  // Finish the state of the exit before the flags are set.
  mov A,G
  mov C,H
  call Lflow_arrive
  mov B,[SP]
  mov A,RG_A
  mov D,FX_CVTT
  call Lflow_reg
  flow_mem FX_CMP,RG_A,E,ARR_LENGTH
  mov word ptr [J],0x0072    // jb to the element
  add J,2
  mov H,J
  mov eax,ARR_BACKING
  call Lflow_zero
  mov A,CC_ALWAYS
  mov C,G
  call Lflow_jump
  mov A,J
  sub A,H
  cmp A,127
  ja Lflow_fail
  mov [H-1],al
  flow_mem FX_LOAD,RG_D,E,ARR_ELEMENTS
  flow_emit
    mov D,[D+A*8]
  flow_done
  pop B
  mov G,[R+FT_B]
  mov A,G
  mov D,FX_MOVAPD
  call Lflow_reg
  mov A,RG_A
  mov C,One
  call Lflow_const
  flow_reg FX_TO_XMM,0,RG_A
  flow_reg FX_ARITH+0x58,G,0
  call Lflow_element_value
  mov E,A
  mov A,[R+FT_A]
  mov C,F
  call Lflow_put
  mov A,E
  mov C,FS_ACC
  call Lflow_put
  jmp Lflow_step_next
Lflow_step_closure:
  // Load the next method.
  flow_slot 2
  dec A
  call Lflow_get
  mov E,A
  mov B,RG_A
  call Lflow_tagged
  flow_emit
    cmp A,[S+JIT_TAGS+16]
  flow_done
  flow_guard CC_B
  mov A,E
  mov C,FS_ACC
  call Lflow_put
  jmp Lflow_step_next

// Reject null and undefined.
Lflow_op_require_object:
  call Lflow_nospec
  test A,A
  jnz Lflow_op_generic
  flow_acc
  flow_value C,A
  movzx edx,byte ptr [C+V_TYPE]
  cmp C,VT_NIL
  je Lflow_op_generic
  cmp C,VT_ANY
  jne Lflow_advance
  mov B,RG_A
  call Lflow_tagged
  flow_emit
    sub A,[S+JIT_AT_TAG]
    cmp A,1
  flow_done
  flow_guard CC_BE
  jmp Lflow_advance

// Skip the slow way of an assignment of a list to a pattern.
Lflow_op_arrays:
  cmp qword ptr [S+ITERATION_CHANGED],0
  jne Lflow_advance
  call Lflow_iteration
  jmp Lflow_jump_forward

// Arguments of inlined functions. All passed arguments get the first slots of
// the frame, like in a real call, where RestArgs reads them. A function that
// starts with SaveArgs only reads arguments.length and arguments[i]. Its
// arguments also go to pairs above its frame, where a dispatch has them.
#define FLOW_PASSED 16      // arguments of one inlined call

// Out: ZF = 1 if descriptor H needs the pairs. Clobbers: C
.macro flow_saves_args desc
  mov C,[\desc+FNDESC_CODE]
  cmp word ptr [C],OP_SaveArgs
.endm

// Leave the compiler if descriptor H reads arguments that the call does not
// put in place: more than FLOW_PASSED, or an unknown number.
// Clobbers: A, C, D, flags
Lflow_reads_args:
  mov C,[H+FNDESC_CODE]
1:
  movzx eax,word ptr [C]
  cmp A,OP_SaveArgs
  je Lflow_fail
  cmp A,OP_RestArgs
  je Lflow_fail
  lea D,[rip+Lop_length]
  movzx eax,byte ptr [D+A]
  lea C,[C+A+2]
  cmp C,[H+FNDESC_CODE_END]
  jb 1b
  ret

// Out: A = number of slots of frame G with descriptor H that the call fills
// Clobbers: C
Lflow_filled:
  mov C,[G+FR_ARGC]
  mov A,C
  test qword ptr [H+FLAGS],DEFAULT_CTOR
  jnz 1f
  mov A,[H+FNDESC_NPARAMS]
  cmp C,FLOW_PASSED
  ja 1f
  cmp A,C
  cmovb A,C
1:
  ret

// Out: C = displacement of the pair of the first argument of frame G
Lflow_first_pair:
  mov C,[G+FR_ARGC]
  dec C
  shl C,4
  add C,[G+FR_HOME]
  add C,FLOW_LINK
  ret

// Store the arguments of the new frame G for descriptor H as pairs.
// Clobbers: A, B, C, D, T, xmm0, xmm1, flags
Lflow_store_pairs:
  cmp qword ptr [G+FR_ARGC],FLOW_PASSED
  ja Lflow_reads_args
  flow_saves_args H
  jne 9f
  keep(E,F)
  call Lflow_first_pair
  mov F,C
  xor E,E
1:
  cmp E,[G+FR_ARGC]
  jae 2f
  movzx eax,word ptr [R+FL_ARGV+E*2]
  mov B,RG_A
  call Lflow_tagged
  flow_mem FX_STORE,RG_A,RG_SP,F
  sub F,16
  inc E
  jmp 1b
2:
  take(E,F)
9:
  ret

// Slots that RestArgs at K can read. Out: C = uses, D = definitions
// Clobbers: A, flags
Lflow_rest_operands:
  flow_slot 2
  mov D,A
  mov edx,1
  shl C,cl
  neg C
  mov A,1<<FS_ACC
  dec A
  and C,A
  xor D,D
  bts D,FS_ACC
  ret

Lflow_op_rest:
  call Lflow_flush
  cmp qword ptr [R+FL_DEPTH],0
  je 2f
  mov F,[R+FL_FRAME]
  mov C,[F+FR_ARGC]
  mov A,RG_A
  call Lflow_const32
  mov C,[F+FR_HOME]
  add C,FRAME_ARGC
  flow_mem FX_STORE,RG_A,RG_SP,C
2:
  flow_call Ljit_pattern
  call Lflow_back
  flow_value C,E
  mov byte ptr [C+V_TYPE],VT_ARRAY
  mov A,E
  jmp Lflow_define

// The first frame keeps the address of its pairs, others have it in the code.
Lflow_op_save_args:
  cmp qword ptr [R+FL_DEPTH],0
  jne Lflow_advance
  flow_mem FX_LOAD,RG_A,RG_K,FRAME_RETURN
  flow_mem FX_STORE,RG_A,RG_K,FRAME_ARGS
  jmp Lflow_advance

// A parameter stays in its slot until there is an arguments object, which only
// the first frame can get.
Lflow_op_parameter:
  cmp qword ptr [R+FL_DEPTH],0
  jne Lflow_op_ldar
  call Lflow_nospec
  test A,A
  jnz Lflow_op_generic
  call Lflow_no_object
  jmp Lflow_op_ldar

// Load the end of the saved arguments of the first frame into rcx and exit if
// it is an object.
Lflow_no_object:
  flow_mem FX_LOAD,RG_D,RG_K,FRAME_ARGS
  flow_emit
    cmp D,[S+JIT_TAGS]
  flow_done
  flow_guard CC_AE
  ret

// The saved argument changes with the parameter. After an exit the bytecode
// runs in the interpreter, which finds the parameter.
Lflow_op_set_parameter:
  flow_slot 2
  mov F,A
  flow_acc
  mov E,A
  cmp qword ptr [R+FL_DEPTH],0
  jne 1f
  call Lflow_nospec
  test A,A
  jnz Lflow_give_up
  call Lflow_no_object
  mov A,E
  mov B,RG_A
  call Lflow_tagged
  flow_mem FX_LOAD,RG_D,RG_K,FRAME_ARGS
  // cmp qword ptr [r13+FRAME_ARGC],index ; jbe
  mov dword ptr [J],0x7d8349+(FRAME_ARGC<<24)
  mov A,F
  mov [J+4],al
  mov word ptr [J+5],0x0076
  add J,7
  push J
  mov C,F
  inc C
  shl C,4
  neg C
  mov F,C
  flow_mem FX_STORE,RG_A,RG_D,F
  pop C
  mov A,J
  sub A,C
  mov [C-1],al
  jmp 2f
1:
  mov G,[R+FL_FRAME]
  cmp F,[G+FR_ARGC]
  jae 2f
  mov A,E
  mov B,RG_A
  call Lflow_tagged
  call Lflow_first_pair
  shl F,4
  sub C,F
  mov F,C
  flow_mem FX_STORE,RG_A,RG_SP,F
2:
  flow_slot 2
  mov C,A
  mov A,E
  call Lflow_put
  jmp Lflow_advance

// Load the address of the first pair into rcx. Displacements from SP have to
// be negative, so the address behind the pairs has none.
Lflow_pairs:
  cmp qword ptr [R+FL_DEPTH],0
  jne 1f
  flow_mem FX_LOAD,RG_D,RG_K,FRAME_ARGS
  // An object with the arguments replaces them after an unusual read.
  flow_emit
    cmp D,[S+JIT_TAGS]
  flow_done
  flow_guard CC_AE
  flow_emit
    sub D,16
  flow_done
  ret
1:
  mov G,[R+FL_FRAME]
  call Lflow_first_pair
  flow_mem FX_LEA,RG_D,RG_SP,C
  ret

Lflow_op_arg_length:
  cmp qword ptr [R+FL_DEPTH],0
  je 1f
  call Lflow_new
  mov D,[R+FL_FRAME]
  cvtsi2sd xmm0,qword ptr [D+FR_ARGC]
  movsd [C+V_CONST],xmm0
  mov byte ptr [C+V_TYPE],VT_NUMBER
  mov byte ptr [C+V_FLAGS],VF_CONST
  jmp Lflow_define
1:
  call Lflow_nospec
  test A,A
  jnz Lflow_op_generic
  call Lflow_pairs
  call Lflow_result_number
  mov E,A
  mov F,B
  flow_reg FX_XORPD,F,F
  flow_mem FX_CVT,F,RG_K,FRAME_ARGC
  mov A,E
  jmp Lflow_define

// An index that is no number or not known to be in range. The runtime needs a
// real frame. After an exit Lflow_scan no longer takes the function.
Lflow_arg_other:
  cmp qword ptr [R+FL_DEPTH],0
  je Lflow_op_generic
  jmp Lflow_bail

Lflow_op_arg_at:
  call Lflow_nospec
  test A,A
  jnz Lflow_arg_other
  flow_acc
  flow_value C,A
  cmp byte ptr [C+V_TYPE],VT_NUMBER
  ja Lflow_arg_other
  cmp qword ptr [R+FL_DEPTH],0
  je 1f
  test byte ptr [C+V_FLAGS],VF_CONST
  jz 1f
  // A constant index in a call with a known number of arguments
  movsd xmm0,[C+V_CONST]
  cvttsd2si E,xmm0
  cvtsi2sd xmm14,E
  ucomisd xmm0,xmm14
  jne Lflow_arg_other
  jp Lflow_arg_other
  mov G,[R+FL_FRAME]
  cmp E,[G+FR_ARGC]
  jae 3f
  call Lflow_first_pair
  shl E,4
  sub C,E
  mov D,FX_LOAD
  mov A,RG_D
  mov B,RG_SP
  call Lflow_mem
  jmp 4f
3:
  // Prototypes can have an element with a larger index.
  mov A,E
  shr A,31
  jnz Lflow_arg_other
  mov E,RG_S
  mov eax,INDEXED_PROTO
  call Lflow_zero
  call Lflow_each_undefined
  jmp Lflow_define
1:
  call Lflow_number
  mov F,A
  flow_reg FX_CVTT,RG_A,F
  cmp qword ptr [R+FL_DEPTH],0
  jne 1f
  flow_mem FX_CMP,RG_A,RG_K,FRAME_ARGC
  jmp 2f
1:
  // cmp rax,count
  mov D,[R+FL_FRAME]
  mov A,[D+FR_ARGC]
  mov dword ptr [J],0xf88348
  mov [J+3],al
  add J,4
2:
  flow_guard CC_AE
  flow_emit
    xorpd xmm0,xmm0
    cvtsi2sd xmm0,A
  flow_done
  flow_reg FX_UCOMISD,0,F
  flow_guard CC_NE
  call Lflow_pairs
  flow_emit
    shl A,4
    sub D,A
    mov D,[D]
  flow_done
4:
  call Lflow_result
  mov E,A
  flow_reg FX_LOAD,B,RG_D
  mov A,E
  jmp Lflow_define

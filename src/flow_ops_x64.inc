// Handlers of the object tier. K points at the instruction. A handler reads
// slots, emits code and guards, and then defines the result, so that every
// exit repeats the whole instruction. It ends at Lflow_advance.
#define FT_A   (FL_TEMP)
#define FT_B   (FL_TEMP+8)
#define FT_C   (FL_TEMP+16)
#define FT_D   (FL_TEMP+24)
#define FT_E   (FL_TEMP+32)
#define FT_F   (FL_TEMP+40)
#define FT_G   (FL_TEMP+48)
#define FT_H   (FL_TEMP+56)

.macro flow_emit
  jit_template_begin
.endm
.macro flow_done
  jit_template_end
.endm
.macro flow_call name
  jit_runtime \name
.endm

// The exit of this instruction, if the code gets here.
Lflow_bail:
  mov SP,[R+FL_SP]
  mov qword ptr [R+FL_WAYS],0
  flow_guard CC_ALWAYS
  mov qword ptr [R+FL_DEAD],1
Lflow_advance:
  movzx eax,word ptr [K]
  lea C,[rip+Lop_length]
  movzx eax,byte ptr [C+A]
  lea K,[K+A+2]
Lflow_next:
  cmp J,[R+JIT_LIMIT]
  ja Lflow_fail
  mov E,[R+FL_FRAME]
  cmp K,[E+FR_END]
  jae Lflow_end
  mov F,K
  sub F,[E+FR_CODE]
  shl F,2
  mov A,[E+FR_LABELS]
  mov A,[A+F]
  test A,A
  jz 1f
  call Lflow_bind
1:
  cmp qword ptr [R+FL_DEAD],0
  jne Lflow_advance
  mov A,K
  sub A,[E+FR_CODE]
  mov D,[R+FL_DEPTH]
  mov ecx,[R+FL_CHAIN+D*4]
  call Ljit_place
  inc qword ptr [R+FL_STAMP]
  mov qword ptr [R+FL_PIN],0
  mov qword ptr [R+FL_EXIT],0
  mov qword ptr [R+FL_COLD],0
  // Forget the slots that nothing reads any more.
  mov G,[E+FR_LIVE]
  mov G,[G+F]
  cmp qword ptr [R+FL_DEPTH],0
  je 2f
  bts G,FS_THIS
  bts G,FS_CALLEE
2:
  mov C,[R+FL_MAP]
  xor D,D
3:
  bt G,D
  jc 4f
  mov word ptr [C+D*2],0
4:
  inc D
  cmp D,64
  jb 3b
  movzx de,word ptr [K]
  lea C,[rip+Lflow_ops]
  movsxd A,dword ptr [C+E*4]
  add A,C
  jmp A

// Out: A = 1 if a guess failed here, D = 1 if a path without a cache ran
// Clobbers: C, T, flags
Lflow_nospec:
  mov D,[R+FL_FRAME]
  mov T,[D+FR_DESC]
// The same for the function with descriptor T.
Lflow_failed:
  mov C,[T+FNDESC_CONSTS]
  mov C,[C+CODE_HDR_NOSPEC]
  xor eax,eax
  xor ecx,ecx
  test C,C
  jz 1f
  mov D,K
  sub D,[T+FNDESC_CODE]
  shr D,1
  mov T,D
  shr T,2
  movzx eax,byte ptr [C+T]
  and D,3
  add D,D
  shr eax,cl
  mov ecx,eax
  shr ecx,1
  and ecx,1
  and eax,1
1:
  ret

// A = value of the accumulator
.macro flow_acc
  mov eax,FS_ACC
  call Lflow_get
.endm
// The result of the instruction is value A.
Lflow_define:
  mov C,FS_ACC
  call Lflow_put
  jmp Lflow_advance

Lflow_op_const:
  mov D,[R+FL_FRAME]
  mov E,[D+FR_DESC]
  op_literal K,E
  mov E,A
  call Lflow_new
  mov [C+V_CONST],E
  mov byte ptr [C+V_FLAGS],VF_CONST
  mov D,E
  mov T,Tag
  mov esi,VT_NUMBER
  sub D,T
  jb 1f
  mov esi,VT_NIL
  cmp D,1
  jbe 1f
  mov esi,VT_BOOL
  cmp D,3
  jbe 1f
  mov D,E
  shr D,48
  mov esi,VT_STRING
  cmp D,(StrTag>>48)&65535
  je 1f
  mov esi,VT_BIGINT
  big_test E,D
  je 1f
  mov esi,VT_ANY
1:
  mov [C+V_TYPE],sil
  jmp Lflow_define
Lflow_op_ldar:
  flow_slot 2
  call Lflow_get
  jmp Lflow_define
Lflow_op_star:
  flow_acc
  mov E,A
  flow_slot 2
  mov C,A
  mov A,E
  call Lflow_put
  jmp Lflow_advance
Lflow_op_mov:
  flow_slot 2
  call Lflow_get
  mov E,A
  flow_slot 4
  mov C,A
  mov A,E
  call Lflow_put
  jmp Lflow_advance
Lflow_op_undefs:
  call Lflow_new
  mov E,A
  mov byte ptr [C+V_FLAGS],VF_CONST
  mov byte ptr [C+V_TYPE],VT_NIL
  mov A,Tag
  mov [C+V_CONST],A
  flow_slot 2
  mov C,A
  movzx df,word ptr [K+4]
1:
  mov A,E
  call Lflow_put
  inc C
  dec F
  jnz 1b
  jmp Lflow_advance
Lflow_op_global:
  mov de,[K+2]
  shl E,3
  call Lflow_result
  mov F,A
  mov A,B
  flow_mem FX_LOAD,A,RG_P,E
  mov A,F
  jmp Lflow_define
Lflow_op_set_global:
  mov de,[K+2]
  shl E,3
  flow_acc
  mov B,RG_A
  call Lflow_tagged
  flow_mem FX_STORE,RG_A,RG_P,E
  jmp Lflow_advance

// Load the context that the instruction names into register rdx.
Lflow_context:
  mov eax,FS_CONTEXT
  cmp qword ptr [R+FL_DEPTH],0
  jne 1f
  call Lflow_get
  mov B,RG_C
  call Lflow_tagged
  jmp 2f
1:
  mov eax,FS_CALLEE
  call Lflow_get
  mov C,VT_FUNCTION
  call Lflow_raw
  mov F,A
  flow_mem FX_LOAD,RG_C,F,32
2:
  movzx df,word ptr [K+2]
3:
  test F,F
  jz 4f
  flow_mem FX_LOAD,RG_C,RG_C,0
  dec F
  jmp 3b
4:
  ret
Lflow_op_context:
  cmp word ptr [K+2],8
  ja Lflow_op_generic
  call Lflow_context
  call Lflow_result
  mov E,A
  mov F,B
  movzx dg,word ptr [K+4]
  lea G,[G*8+8]
  flow_mem FX_LOAD,F,RG_C,G
  mov A,E
  jmp Lflow_define
Lflow_op_set_context:
  cmp word ptr [K+2],8
  ja Lflow_op_generic
  call Lflow_context
  flow_acc
  mov B,RG_A
  call Lflow_tagged
  movzx dg,word ptr [K+4]
  lea G,[G*8+8]
  flow_mem FX_STORE,RG_A,RG_C,G
  jmp Lflow_advance
Lflow_op_tdz:
  flow_acc
  flow_value E,A
  cmp byte ptr [E+V_TYPE],VT_ANY
  jne Lflow_advance
  test byte ptr [E+V_FLAGS],VF_CONST
  jnz Lflow_op_generic
  mov B,RG_A
  call Lflow_tagged
  flow_mem FX_CMP,RG_A,RG_S,JIT_AT_HOLE
  flow_guard CC_E
  jmp Lflow_advance
Lflow_op_skip:
  jmp Lflow_advance

// Numbers. A guess that failed before runs the bytecode.
Lflow_op_math:
  flow_slot 2
  call Lflow_get
  mov E,A
  flow_acc
  mov F,A
  call Lflow_nospec
  call Lflow_try_bigint
  cmp word ptr [K],OP_Add
  jne 2f
  test D,D
  jnz Lflow_op_generic
  test A,A
  jz 1f
  mov qword ptr [R+FL_COLD],1
  jmp Lflow_add_text
1:
  call Lflow_has_text
  je Lflow_add_text
2:
  test A,A
  jnz Lflow_op_generic
  flow_value C,E
  cmp byte ptr [C+V_TYPE],VT_NUMBER
  ja Lflow_op_generic
  flow_value C,F
  cmp byte ptr [C+V_TYPE],VT_NUMBER
  ja Lflow_op_generic
  mov A,E
  call Lflow_number
  mov G,A
  mov A,F
  call Lflow_number
  mov H,A
  call Lflow_result_number
  mov E,A
  mov F,B
  or byte ptr [C+V_FLAGS],VF_NAN
  flow_reg FX_MOVAPD,F,G
  movzx eax,word ptr [K]
  lea C,[rip+Ljit_math_ops-OP_Add]
  movzx eax,byte ptr [C+A]
Lflow_math_last:
  mov D,FX_ARITH
  or D,A
  mov A,F
  mov B,H
  call Lflow_reg
  mov A,E
  jmp Lflow_define
Lflow_op_step:
  call Lflow_nospec
  call Lflow_try_bigint_unary
  test A,A
  jnz Lflow_op_generic
  flow_acc
  flow_value C,A
  cmp byte ptr [C+V_TYPE],VT_NUMBER
  ja Lflow_op_generic
  call Lflow_number
  mov G,A
  call Lflow_result_number
  mov E,A
  mov F,B
  or byte ptr [C+V_FLAGS],VF_NAN
  flow_reg FX_MOVAPD,F,G
  mov A,RG_A
  mov C,One
  call Lflow_const
  flow_reg FX_TO_XMM,0,RG_A
  xor H,H
  mov eax,0x58
  cmp word ptr [K],OP_Inc
  je Lflow_math_last
  mov eax,0x5c
  jmp Lflow_math_last
Lflow_op_negate:
  call Lflow_nospec
  call Lflow_try_bigint_unary
  test A,A
  jnz Lflow_op_generic
  flow_acc
  flow_value C,A
  cmp byte ptr [C+V_TYPE],VT_NUMBER
  ja Lflow_op_generic
  call Lflow_number
  mov G,A
  call Lflow_result_number
  mov E,A
  mov F,B
  or byte ptr [C+V_FLAGS],VF_NAN
  mov A,RG_A
  mov C,0x8000000000000000
  call Lflow_const
  flow_reg FX_TO_XMM,F,RG_A
  flow_reg FX_XORPD,F,G
  mov A,E
  jmp Lflow_define
Lflow_op_numeric:
  call Lflow_nospec
  call Lflow_try_bigint_unary
  test A,A
  jnz Lflow_op_generic
  flow_acc
  flow_value C,A
  cmp byte ptr [C+V_TYPE],VT_NUMBER
  je Lflow_advance
  ja Lflow_op_generic
  call Lflow_number
  jmp Lflow_advance

// Load value A as a 64-bit integer into rcx or rdx (RG_* in G). It must
// convert without the full ToInt32.
Lflow_integer:
  mov E,A
  flow_value C,A
  test byte ptr [C+V_FLAGS],VF_CONST
  jz 1f
  mov A,[C+V_CONST]
  movq xmm0,A
  mov D,Tag
  cmp A,D
  jae Lflow_bail
  cvttsd2si C,xmm0
  mov D,0x8000000000000000
  cmp C,D
  je 1f
  mov A,G
  call Lflow_const32
  ret
1:
  mov A,E
  call Lflow_number
  mov E,A
// Convert XMM register A to a 64-bit integer in register G below 8. Leave
// if it does not fit.
Lflow_to_integer:
  mov B,A
  mov D,FX_CVTT
  mov A,G
  call Lflow_reg
  // cmp reg,1 overflows only for the value of a failed conversion.
  mov byte ptr [J],0x48
  mov byte ptr [J+1],0x83
  lea A,[G+0xf8]
  mov [J+2],al
  mov byte ptr [J+3],1
  add J,4
  flow_guard 0
  ret
// Load the low half of C into register A below 8. Clobbers A.
Lflow_const32:
  add A,0xb8
  mov [J],al
  mov [J+1],edx
  add J,5
  ret
Lflow_op_bits:
  call Lflow_nospec
  call Lflow_try_bigint
  test A,A
  jnz Lflow_op_generic
  flow_slot 2
  call Lflow_get
  mov H,A
  flow_value C,A
  cmp byte ptr [C+V_TYPE],VT_NUMBER
  ja Lflow_op_generic
  flow_acc
  mov F,A
  flow_value C,A
  cmp byte ptr [C+V_TYPE],VT_NUMBER
  ja Lflow_op_generic
  // Load both numbers first, so that no exit is between the conversions.
  mov A,H
  call Lflow_number
  mov A,F
  call Lflow_number
  mov A,H
  mov G,RG_C
  call Lflow_integer
  mov A,F
  mov G,RG_D
  call Lflow_integer
  call Lflow_result_number
  mov E,A
  mov F,B
  movzx eax,word ptr [K]
  lea C,[rip+Lflow_bit_ops-2*OP_BitOr]
  mov cx,[C+A*2]
  mov [J],cx
  add J,2
  cmp A,OP_Shr
  je 1f
  flow_emit
    movsxd C,edx
  flow_done
  jmp 2f
1:
  flow_emit
    mov edx,edx
  flow_done
2:
  flow_reg FX_XORPD,F,F
  flow_reg FX_CVT,F,RG_C
  mov A,E
  jmp Lflow_define
Lflow_bit_ops:
  .word 0xca09,0xca21,0xca31,0xe2d3,0xfad3,0xead3

// The remainder of small integers. rax and rdx take part in the division.
Lflow_op_mod:
  call Lflow_nospec
  call Lflow_try_bigint
  test A,A
  jnz Lflow_op_generic
  flow_slot 2
  call Lflow_get
  mov H,A
  flow_value C,A
  cmp byte ptr [C+V_TYPE],VT_NUMBER
  ja Lflow_op_generic
  flow_acc
  flow_value C,A
  cmp byte ptr [C+V_TYPE],VT_NUMBER
  ja Lflow_op_generic
  call Lflow_number
  mov G,A
  mov A,H
  call Lflow_number
  mov H,A
  call Lflow_result_number
  mov E,A
  mov F,B
  flow_reg FX_MOVAPD,0,H
  flow_reg FX_MOVAPD,14,G
  flow_emit
    cvttsd2si eax,xmm0
    cvttsd2si ecx,xmm14
    xorpd xmm15,xmm15
    cvtsi2sd xmm15,eax
    ucomisd xmm0,xmm15
  flow_done
  flow_guard CC_NE
  flow_guard CC_P
  flow_emit
    xorpd xmm15,xmm15
    cvtsi2sd xmm15,ecx
    ucomisd xmm14,xmm15
  flow_done
  flow_guard CC_NE
  flow_guard CC_P
  flow_emit
    test ecx,ecx
  flow_done
  flow_guard 14              // le
  flow_emit
    movq C,xmm0
    test C,C
  flow_done
  flow_guard 8               // sign, also of -0
  flow_emit
    xor edx,edx
    div ecx
    mov edx,edx
  flow_done
  flow_reg FX_XORPD,F,F
  flow_reg FX_CVT,F,RG_C
  mov A,E
  jmp Lflow_define

// Comparisons. The next instruction can use the flags if it is a branch and
// nothing else needs the boolean.
Lflow_op_test:
  call Lflow_nospec
  call Lflow_try_bigint
  test A,A
  jnz Lflow_op_generic
  flow_slot 2
  call Lflow_get
  mov E,A
  flow_acc
  mov F,A
  movzx eax,word ptr [K]
  cmp A,OP_TestEq
  jae Lflow_equality
  flow_value C,E
  cmp byte ptr [C+V_TYPE],VT_NUMBER
  ja Lflow_op_generic
  flow_value C,F
  cmp byte ptr [C+V_TYPE],VT_NUMBER
  ja Lflow_op_generic
Lflow_compare_numbers:
  mov A,E
  call Lflow_number
  mov E,A
  mov A,F
  call Lflow_number
  mov F,A
  call Lflow_condition
  movzx eax,word ptr [K]
  mov G,CC_A
  cmp A,OP_TestLe
  jb 1f
  mov G,CC_AE
1:
  cmp A,OP_TestEq
  jae 2f
  // a < b is b > a, which is false for NaN.
  cmp A,OP_TestGt
  je 3f
  cmp A,OP_TestGe
  je 3f
  xchg E,F
  jmp 3f
2:
  mov G,CC_EQ
  test A,1
  jnz 3f
  mov G,CC_DIFFER
3:
  flow_reg FX_UCOMISD,E,F
  mov A,G
  jmp Lflow_decide

// Operands are in E and F, their types decide.
Lflow_equality:
  flow_value G,E
  flow_value H,F
  movzx eax,byte ptr [G+V_TYPE]
  movzx edx,byte ptr [H+V_TYPE]
  cmp A,VT_NUMBER
  jne 1f
  cmp C,VT_NUMBER
  je Lflow_compare_numbers
1:
  // Put a constant or null second.
  cmp A,VT_NIL
  jne 1f
  xchg E,F
  xchg G,H
  xchg A,C
1:
  cmp C,VT_NIL
  jne 3f
  test byte ptr [H+V_FLAGS],VF_CONST
  jz 5f
  cmp word ptr [K],OP_TestSeq
  jae 2f
  cmp qword ptr [S+HAS_DDA],0
  jne 5f
  // Loose: undefined or null
  mov A,E
  mov B,RG_C
  call Lflow_tagged
  call Lflow_condition
  flow_emit
    sub C,[S+JIT_AT_TAG]
    cmp C,1
  flow_done
  mov A,CC_BE
  mov esi,CC_A
  jmp 6f
2:
  // Compare with one bit pattern.
  mov A,E
  mov B,RG_C
  call Lflow_tagged
  mov C,[H+V_CONST]
  mov A,RG_D
  call Lflow_const
  jmp 4f
3:
  cmp word ptr [K],OP_TestSeq
  jb 31f
  cmp A,VT_BOOL
  jb 32f
  cmp A,VT_FUNCTION
  jbe 33f
32:
  cmp C,VT_BOOL
  jb 5f
  cmp C,VT_FUNCTION
  ja 5f
33:
  // Identity decides if one side is a boolean or an object.
  mov A,E
  mov B,RG_C
  call Lflow_tagged
  mov A,F
  mov B,RG_D
  call Lflow_tagged
4:
  call Lflow_condition
  flow_emit
    cmp C,D
  flow_done
  mov A,CC_E
  mov esi,CC_NE
  jmp 6f
31:
  // Loose: two objects
  cmp A,VT_OBJECT
  jb 5f
  cmp A,VT_FUNCTION
  ja 5f
  cmp C,VT_OBJECT
  jb 5f
  cmp C,VT_FUNCTION
  jbe 33b
5:
  mov A,E
  mov B,RG_C
  call Lflow_tagged
  mov A,F
  mov B,RG_D
  call Lflow_tagged
  xor C,C
  cmp word ptr [K],OP_TestSeq
  setae dl
  mov A,RG_A
  call Lflow_const32
  flow_call Lflow_run_equal
  flow_emit
    mov edx,eax
    cmp eax,1
  flow_done
  // The exit must see the state before the branch.
  flow_guard CC_A
  call Lflow_condition
  flow_emit
    cmp edx,1
  flow_done
  mov A,CC_E
  mov esi,CC_NE
6:
  movzx ecx,word ptr [K]
  test ecx,1
  jnz Lflow_decide
  mov A,B

// The flags are set and A holds the condition for a true result.
Lflow_decide:
  mov E,[R+FT_A]
  test E,E
  jz 1f
  // Lflow_condition chose the branch.
  mov D,[R+FT_B]
  test D,D
  jz 2f
  call Lflow_inverse
2:
  mov C,E
  call Lflow_jump
  mov K,[R+FT_C]
  jmp Lflow_advance
1:
  // A = Tag + 2 or 3
  cmp A,CC_EQ
  jb 3f
  ja 4f
  flow_emit
    sete al
    setnp cl
    and al,cl
  flow_done
  jmp 5f
4:
  flow_emit
    setne al
    setp cl
    or al,cl
  flow_done
  jmp 5f
3:
  mov byte ptr [J],0x0f
  add A,0x90
  mov [J+1],al
  mov byte ptr [J+2],0xc0
  add J,3
5:
  // A spill uses rax.
  flow_emit
    movzx ecx,al
    add D,[S+JIT_AT_FALSE]
  flow_done
  call Lflow_result
  mov E,A
  mov F,B
  mov byte ptr [C+V_TYPE],VT_BOOL
  flow_reg FX_LOAD,F,RG_D
  mov A,E
  jmp Lflow_define
// The opposite of condition A. Unordered comparisons are false.
Lflow_inverse:
  cmp A,CC_EQ
  je 1f
  cmp A,CC_DIFFER
  je 2f
  xor A,1
  ret
1:
  mov A,CC_DIFFER
  ret
2:
  mov A,CC_EQ
  ret

// Look for a branch behind the comparison at K. If there is one, finish the
// state at its target. This can emit code that changes rax and the flags.
// Out: FT_A = label or 0, FT_B = 1 to branch if false, FT_C = branch
// Clobbers: A, B, C, D, T
Lflow_condition:
  mov qword ptr [R+FT_A],0
  movzx eax,word ptr [K]
  lea C,[rip+Lop_length]
  movzx eax,byte ptr [C+A]
  lea C,[K+A+2]
  mov [R+FT_C],C
  xor D,D
  cmp word ptr [C],OP_JmpIfTrue
  je 1f
  inc D
  cmp word ptr [C],OP_JmpIfFalse
  jne 9f
1:
  mov [R+FT_B],D
  mov D,[R+FL_FRAME]
  mov A,C
  sub A,[D+FR_CODE]
  shl A,2
  mov T,[D+FR_LABELS]
  cmp qword ptr [T+A],0
  jne 9f
  // Neither path may read the boolean.
  mov T,[D+FR_LIVE]
  mov A,[T+A+4*(JMPIF_SIZE+2)]
  bt A,FS_ACC
  jc 9f
  movsxd A,dword ptr [C+2]
  lea A,[C+A*2+6]
  call Lflow_target
  bt C,FS_ACC
  jc 9f
  mov [R+FT_A],A
  // The operands stay in their registers.
  push A
  push C
  mov C,[R+FL_MAP]
  mov word ptr [C+FS_ACC*2],0
  mov qword ptr [R+FL_EXIT],0
  pop C
  pop A
  call Lflow_arrive
9:
  ret

Lflow_op_not:
  flow_acc
  call Lflow_truth
  call Lflow_inverse
  mov qword ptr [R+FT_A],0
  jmp Lflow_decide
// Set the flags for the truth of value A. Out: A = condition if true.
Lflow_truth:
  mov E,A
  flow_value F,A
  movzx eax,byte ptr [F+V_TYPE]
  cmp A,VT_BOOL
  jne 1f
  mov A,E
  mov B,RG_A
  call Lflow_tagged
  flow_emit
    test al,1
  flow_done
  mov A,CC_NE
  ret
1:
  big_is_word F,2f
  mov A,E
  call Lflow_big_truth
  flow_emit
    test D,D
  flow_done
  mov A,CC_NE
  ret
2:
  mov A,E
  mov B,RG_A
  call Lflow_tagged
  flow_call Lflow_run_truthy
  mov A,CC_NE
  ret
Lflow_op_is_number:
  flow_acc
  mov B,RG_A
  call Lflow_tagged
  flow_emit
    cmp A,[S+JIT_AT_TAG]
  flow_done
  mov A,CC_B
  mov qword ptr [R+FT_A],0
  jmp Lflow_decide
Lflow_op_is_type:
  flow_acc
  mov B,RG_A
  call Lflow_tagged
  flow_call Ljit_type_index
  flow_emit
    cmp al,0
  flow_done
  mov al,[K+2]
  mov [J-1],al
  mov A,CC_E
  mov qword ptr [R+FT_A],0
  jmp Lflow_decide
#define BRANCH_WORD 256     // instead of a VT_*
Lflow_op_branch:
  // Finish the state before the flags are set.
  movsxd A,dword ptr [K+2]
  lea A,[K+A*2+6]
  call Lflow_target
  mov G,A
  mov H,C
  // The condition goes to rax first: the join can move its register.
  flow_acc
  mov E,A
  flow_value F,A
  movzx eax,byte ptr [F+V_TYPE]
  mov [R+FT_D],A
  big_is_word F,1f
  mov qword ptr [R+FT_D],BRANCH_WORD
  mov A,E
  call Lflow_big_truth
  jmp 11f
1:
  mov A,E
  mov B,RG_A
  call Lflow_tagged
  // Stores in the join use rax.
  flow_reg FX_LOAD,RG_D,RG_A
11:
  mov A,G
  mov C,H
  call Lflow_arrive
  cmp qword ptr [R+FT_D],VT_BOOL
  jne 2f
  flow_emit
    test cl,1
  flow_done
  jmp 3f
2:
  cmp qword ptr [R+FT_D],BRANCH_WORD
  jne 2f
  flow_emit
    test D,D
  flow_done
  jmp 3f
2:
  flow_emit
    mov A,D
  flow_done
  flow_call Lflow_run_truthy
3:
  mov A,CC_NE
  cmp word ptr [K],OP_JmpIfTrue
  je 4f
  mov A,CC_E
4:
  mov C,G
  call Lflow_jump
  jmp Lflow_advance
Lflow_op_nullish:
  movsxd A,dword ptr [K+2]
  lea A,[K+A*2+6]
  call Lflow_target
  mov G,A
  mov H,C
  flow_acc
  mov B,RG_D
  call Lflow_tagged
  mov A,G
  mov C,H
  call Lflow_arrive
  flow_emit
    sub D,[S+JIT_AT_TAG]
    cmp D,1
  flow_done
  mov A,CC_BE
  cmp word ptr [K],OP_JmpIfNullish
  je 1f
  mov A,CC_A
1:
  mov C,G
  call Lflow_jump
  jmp Lflow_advance
// The dispatch after a finally block. Most tokens are known here.
Lflow_op_token:
  movsxd A,dword ptr [K+4]
  lea A,[K+A*2+8]
  call Lflow_target
  mov G,A
  mov H,C
  movsx eax,word ptr [K+2]
  cvtsi2sd xmm0,eax
  movq E,xmm0
  flow_acc
  mov F,A
  flow_value C,A
  test byte ptr [C+V_FLAGS],VF_CONST
  jz 1f
  cmp E,[C+V_CONST]
  je Lflow_advance
  mov A,G
  mov C,H
  jmp Lflow_go
1:
  mov A,G
  mov C,H
  call Lflow_arrive
  mov A,F
  mov B,RG_C
  call Lflow_tagged
  mov A,RG_A
  mov C,E
  call Lflow_const
  flow_emit
    cmp C,A
  flow_done
  mov A,CC_NE
  mov C,G
  call Lflow_jump
  jmp Lflow_advance
// Exit if a class of the fused code got another parent.
Lflow_op_debug:
  mov qword ptr [R+FL_COLD],2
  flow_emit
    cmp dword ptr [S+DEBUG_ARMED],0
  flow_done
  flow_guard CC_NE
  jmp Lflow_advance
Lflow_op_fused:
  mov C,[R+FL_FRAME]
  mov C,[C+FR_DESC]
  mov C,[C+FNDESC_CONSTS]
  add C,CODE_HDR_UNFUSED
  mov A,RG_A
  call Lflow_const
  flow_mem FX_LOAD,RG_A,RG_A,0
  flow_emit
    test A,A
  flow_done
  flow_guard CC_NE
  jmp Lflow_jump_forward
Lflow_op_jump:
  cmp word ptr [K],OP_JmpLoop
  jne Lflow_jump_forward
  jit_poll
  cmp qword ptr [R+FL_DEPTH],0
  je Lflow_jump_forward
  call Lflow_is_numeric
  jnc Lflow_jump_forward
  flow_emit
    dec qword ptr [SP+FLOW_TRIPS]
  flow_done
  flow_guard CC_S
Lflow_jump_forward:
  movsxd A,dword ptr [K+2]
  lea A,[K+A*2+6]
  call Lflow_target
// Go to label A, where C is live.
Lflow_go:
  mov G,A
  call Lflow_arrive
  mov A,CC_ALWAYS
  mov C,G
  call Lflow_jump
  mov qword ptr [R+FL_DEAD],1
  jmp Lflow_advance

Lflow_op_length:
  call Lflow_nospec
  test D,D
  jnz Lflow_op_generic
  mov G,A
  flow_slot 2
  call Lflow_get
  flow_value C,A
  cmp byte ptr [C+V_TYPE],VT_STRING
  je Lflow_text_length
  test G,G
  jnz Lflow_text_length
  mov C,VT_ARRAY
  call Lflow_raw
  mov E,A
  call Lflow_plain_array
  call Lflow_result_number
  mov F,A
  mov G,B
  flow_reg FX_XORPD,G,G
  flow_mem FX_CVT,G,E,ARR_LENGTH
  mov A,F
  jmp Lflow_define
// Guard that the array in register E has no named properties.
Lflow_plain_array:
  mov eax,ARR_BACKING
Lflow_zero:
  // cmp qword ptr [E+A],0
  push A
  mov A,7
  mov B,E
  mov C,[SP]
  mov D,FX_W+0x83
  call Lflow_mem
  mov byte ptr [J],0
  inc J
  pop A
  flow_guard CC_NE
  ret

// Load the index in value A into rax after a check against the length of
// the array in register E.
// Clobbers: G and what other Lflow_* routines clobber
Lflow_index:
  mov C,ARR_LENGTH
// The same with the length at offset C.
Lflow_index_at:
  push C
  call Lflow_number
  mov G,A
  flow_reg FX_CVTT,RG_A,G
  pop C
  mov D,FX_CMP
  mov A,RG_A
  mov B,E
  call Lflow_mem
  flow_guard CC_AE
  flow_emit
    xorpd xmm0,xmm0
    cvtsi2sd xmm0,A
  flow_done
  flow_reg FX_UCOMISD,0,G
  flow_guard CC_NE
  ret
Lflow_op_element:
  call Lflow_nospec
  test D,D
  jnz Lflow_op_generic
  mov G,A
  flow_acc
  mov F,A
  flow_value C,A
  cmp byte ptr [C+V_TYPE],VT_NUMBER
  ja Lflow_op_generic
  flow_slot 2
  call Lflow_get
  flow_value C,A
  cmp byte ptr [C+V_TYPE],VT_STRING
  je Lflow_text_element
  test G,G
  jnz Lflow_text_element
  mov C,VT_ARRAY
  call Lflow_raw
  mov E,A
  mov A,F
  call Lflow_index
  flow_mem FX_LOAD,RG_D,E,ARR_ELEMENTS
  flow_emit
    mov D,[D+A*8]
  flow_done
  call Lflow_element_value
  jmp Lflow_define
// Turn the element in rcx into a value. A hole leaves.
// Out: A = value
Lflow_element_value:
  flow_emit
    cmp D,[S+JIT_AT_HOLE]
  flow_done
  flow_guard CC_E
  // Packed integers
  flow_emit
    mov A,D
    sar A,32
    cmp A,IntTag>>32
    jne 1f
    movsxd A,ecx
    xorpd xmm0,xmm0
    cvtsi2sd xmm0,A
    movq D,xmm0
1:
  flow_done
  call Lflow_result
  push A
  flow_reg FX_LOAD,B,RG_D
  pop A
  ret
Lflow_op_set_element:
  call Lflow_nospec
  test D,D
  jnz Lflow_op_generic
  mov H,A
  flow_slot 4
  call Lflow_get
  mov F,A
  flow_value C,A
  cmp byte ptr [C+V_TYPE],VT_NUMBER
  ja Lflow_op_generic
  flow_slot 2
  call Lflow_get
  mov C,VT_ARRAY
  call Lflow_raw
  mov E,A
  test H,H
  jnz Lflow_store_other
  mov A,F
  call Lflow_index
  // test dword ptr [E+ARR_CAPACITY],flags
  mov A,0
  mov B,E
  mov C,ARR_CAPACITY
  mov D,0xf7
  call Lflow_mem
  mov dword ptr [J],FROZEN_FLAG
  add J,4
  flow_guard CC_NE
  flow_mem FX_LOAD,RG_D,E,ARR_ELEMENTS
  flow_emit
    lea D,[D+A*8]
    mov A,[S+JIT_AT_HOLE]
    cmp A,[D]
  flow_done
  flow_guard CC_E
  flow_acc
  mov F,A
  flow_value G,A
  mov B,RG_A
  call Lflow_tagged
  call Lflow_store_packed
  cmp byte ptr [G+V_TYPE],VT_NUMBER
  je 2f
  // and dword ptr [E+ARR_CAPACITY],~DOUBLE_ELEMENTS
  flow_emit
    cmp A,[S+JIT_AT_TAG]
  flow_done
  mov word ptr [J],0x0072    // jb over the next instruction
  add J,2
  mov G,J
  mov A,4
  mov B,E
  mov C,ARR_CAPACITY
  mov D,0x81
  call Lflow_mem
  mov dword ptr [J],~DOUBLE_ELEMENTS
  add J,4
  mov A,J
  sub A,G
  mov [G-1],al
2:
  flow_emit
    mov [D],A
  flow_done
  mov A,J
  sub A,H
  mov [H-4],eax
  jmp Lflow_advance
// Store the tagged value in rax at rcx if the array in register E has packed
// integers, which another integer does not change.
// Out: H = end of a jump to the code after the ordinary store
Lflow_store_packed:
  // test dword ptr [E+ARR_CAPACITY],INT_ELEMENTS
  mov A,0
  mov B,E
  mov C,ARR_CAPACITY
  mov D,0xf7
  call Lflow_mem
  mov dword ptr [J],INT_ELEMENTS
  add J,4
  mov word ptr [J],0x0074    // jz to the ordinary store
  add J,2
  mov H,J
  flow_emit
    movq xmm0,A
    cvttsd2si edx,xmm0
    cvtsi2sd xmm0,edx
    movq T,xmm0
    cmp T,A
  flow_done
  flow_guard CC_NE
  flow_emit
    mov [D],edx
  flow_done
  mov byte ptr [J],0xe9
  add J,5
  mov A,J
  sub A,H
  mov [H-1],al
  mov H,J
  ret

// Check that value A is a view of the kind in the opcode, which the
// interpreter learned, and that value F is an index in it.
// Out: E = register of the view, G = kind, H as before. At run time rax =
// index
Lflow_view:
  mov C,VT_OBJECT
  call Lflow_raw
  mov E,A
  mov A,TypedMarker
  mov C,8
  call Lflow_is_word
  movzx eax,word ptr [K]
  sub A,OP_GetTyped
  cmp A,9
  jb 1f
  sub A,9
1:
  push A
  add A,TypedMarker
  mov C,TYPED_KIND
  call Lflow_is_word
  mov A,F
  mov C,TYPED_COUNT
  call Lflow_index_at
  pop G
  ret
// Guard that the word at offset C of the object in register E is A.
Lflow_is_word:
  push A
  mov A,7
  mov B,E
  mov D,FX_W+0x81
  call Lflow_mem
  pop A
  mov [J],eax
  add J,4
  flow_guard CC_NE
  ret
Lflow_op_typed:
  call Lflow_nospec
  test A,A
  jnz Lflow_op_generic
  flow_acc
  mov F,A
  flow_value C,A
  cmp byte ptr [C+V_TYPE],VT_NUMBER
  ja Lflow_op_generic
  flow_slot 2
  call Lflow_get
  call Lflow_view
  flow_mem FX_LOAD,RG_D,E,TYPED_DATA
  cmp G,7
  jae 1f
  jit_view_int D,ecx,D,A,G
  call Lflow_result_number
  mov E,A
  mov F,B
  flow_reg FX_XORPD,F,F
  flow_reg FX_CVT,F,RG_D
  mov A,E
  jmp Lflow_define
1:
  jne 2f
  flow_emit
    cvtss2sd xmm0,dword ptr [D+A*4]
  flow_done
  jmp 3f
2:
  flow_emit
    movsd xmm0,qword ptr [D+A*8]
  flow_done
3:
  call Lflow_result_number
  or byte ptr [C+V_FLAGS],VF_NAN
  mov E,A
  mov F,B
  flow_reg FX_MOVAPD,F,0
  mov A,E
  jmp Lflow_define
Lflow_op_set_typed:
  call Lflow_nospec
  test A,A
  jnz Lflow_op_generic
  flow_slot 4
  call Lflow_get
  mov F,A
  flow_value C,A
  cmp byte ptr [C+V_TYPE],VT_NUMBER
  ja Lflow_op_generic
  flow_acc
  flow_value C,A
  cmp byte ptr [C+V_TYPE],VT_NUMBER
  ja Lflow_op_generic
  // The index stays in rax, which a spill would overwrite.
  call Lflow_number
  mov H,A
  flow_slot 2
  call Lflow_get
  call Lflow_view
  // test byte ptr [E+TYPED_FLAGS],TB_IMMUTABLE
  flow_mem 0xf6,0,E,TYPED_FLAGS
  mov byte ptr [J],TB_IMMUTABLE
  inc J
  flow_guard CC_NE
  cmp G,7
  jae 1f
  mov A,H
  push G
  mov G,RG_D
  call Lflow_to_integer
  pop G
1:
  flow_mem FX_LOAD,RG_C,E,TYPED_DATA
  cmp G,7
  je 5f
  ja 6f
  cmp G,3
  jb 2f
  cmp G,5
  jb 3f
  flow_emit
    mov [C+A*4],ecx
  flow_done
  jmp Lflow_advance
2:
  flow_emit
    mov [C+A],cl
  flow_done
  jmp Lflow_advance
3:
  flow_emit
    mov [C+A*2],cx
  flow_done
  jmp Lflow_advance
5:
  flow_reg FX_TO_FLOAT,0,H
  flow_emit
    movss dword ptr [C+A*4],xmm0
  flow_done
  jmp Lflow_advance
6:
  flow_reg FX_MOVAPD,0,H
  flow_emit
    movsd qword ptr [C+A*8],xmm0
  flow_done
  jmp Lflow_advance

// One row per opcode without a default: opcode, handler and class.
.macro flow_list row
  .set Lflow_seq,0
  .irp op,OP_LdaUndefined,OP_LdaNull,OP_LdaTrue,OP_LdaFalse,OP_LdaSmi,OP_LdaConst
    \row \op,Lflow_op_const
  .endr
  \row OP_Ldar,Lflow_op_ldar
  \row OP_Star,Lflow_op_star
  \row OP_Mov,Lflow_op_mov
  \row OP_LdaGlobal,Lflow_op_global
  \row OP_StaGlobal,Lflow_op_set_global
  \row OP_LdaLate,Lflow_op_late
  \row OP_StaLate,Lflow_op_generic
  \row OP_Add,Lflow_op_math,FC_PLAIN,4
  \row OP_Mod,Lflow_op_mod
  \row OP_BitOr,Lflow_op_bits,FC_PLAIN,6
  \row OP_TestLt,Lflow_op_test,FC_PLAIN,8
  \row OP_Binary,Lflow_op_binary
  \row OP_Inc,Lflow_op_step,FC_PLAIN,2
  \row OP_Neg,Lflow_op_negate
  \row OP_Not,Lflow_op_not
  \row OP_Unary,Lflow_op_unary
  \row OP_ToNumeric,Lflow_op_numeric
  \row OP_Jmp,Lflow_op_jump
  \row OP_JmpIfTrue,Lflow_op_branch,FC_PLAIN,2
  \row OP_JmpLoop,Lflow_op_jump,FC_LOOP
  \row OP_Call,Lflow_op_call
  \row OP_Return,Lflow_op_return
  \row OP_Undefs,Lflow_op_undefs
  \row OP_Closure,Lflow_op_closure
  \row OP_LdaContext,Lflow_op_context
  \row OP_StaContext,Lflow_op_set_context
  \row OP_PushContext,Lflow_op_unknown,FC_UNKNOWN
  \row OP_GetNamed,Lflow_op_get
  \row OP_SetNamed,Lflow_op_set
  \row OP_GetKeyed,Lflow_op_element
  \row OP_SetKeyed,Lflow_op_set_element
  \row OP_New,Lflow_op_new
  \row OP_Array,Lflow_op_generic
  \row OP_Object,Lflow_op_object
  \row OP_DefineNamed,Lflow_op_generic
  \row OP_ForIn,Lflow_op_unknown,FC_UNKNOWN
  \row OP_JmpIfNotSmi,Lflow_op_token
  \row OP_RegExp,Lflow_op_generic,FC_PLAIN,2
  \row OP_SetKeyedStrict,Lflow_op_set_element
  \row OP_GetArrayLength,Lflow_op_length
  \row OP_NewObject,Lflow_op_object
  \row OP_InitField,Lflow_op_init
  \row OP_GetTyped,Lflow_op_typed,FC_PLAIN,9
  \row OP_SetTyped,Lflow_op_set_typed,FC_PLAIN,9
  \row OP_NewResult,Lflow_op_skip
  \row OP_InstanceOf,Lflow_op_generic
  \row OP_CloneArray,Lflow_op_generic,FC_PLAIN,3
  \row OP_SpreadAppend,Lflow_op_unknown,FC_UNKNOWN
  \row OP_SpreadCall,Lflow_op_generic,FC_PLAIN,2
  \row OP_IterOpen,Lflow_op_iter_open
  \row OP_IterNext,Lflow_op_iter_next
  \row OP_IterClose,Lflow_op_iter_close
  \row OP_RequireObject,Lflow_op_require_object
  \row OP_BindNext,Lflow_op_bind_next,FC_PLAIN,2
  \row OP_BindRest,Lflow_record_runtime
  \row OP_TDZ,Lflow_op_tdz
  \row OP_RestArgs,Lflow_op_rest
  \row OP_JmpIfPresent,Lflow_op_nullish,FC_PLAIN,2
  \row OP_ResetIteration,Lflow_op_unknown,FC_UNKNOWN
  \row OP_LdaCell,Lflow_op_generic,FC_PLAIN,2
  \row OP_SaveArgs,Lflow_op_save_args
  \row OP_ArgLength,Lflow_op_arg_length
  \row OP_ArgAt,Lflow_op_arg_at
  \row OP_IsNumber,Lflow_op_is_number
  \row OP_JmpArrays,Lflow_op_arrays
  \row OP_GetPrivate,Lflow_op_generic,FC_PLAIN,3
  \row OP_Debug,Lflow_op_debug
  \row OP_SuperBase,Lflow_op_super_base
  \row OP_SuperNew,Lflow_op_super
  \row OP_SuperForward,Lflow_op_super
  \row OP_BindThis,Lflow_op_bind_this
  \row OP_CheckThis,Lflow_op_check_this
  \row OP_ClassFields,Lflow_op_class_fields
  \row OP_IsType,Lflow_op_is_type
  \row OP_JmpFused,Lflow_op_fused
  \row OP_SuperSetter,Lflow_op_super_setter
  \row OP_SuperSpread,Lflow_op_generic
  \row OP_Require,Lflow_op_require
  \row OP_Concat,Lflow_op_generic,FC_PLAIN,2
  \row OP_LdaArg,Lflow_op_parameter
  \row OP_StaArg,Lflow_op_set_parameter
  \row OP_ForInOpen,Lflow_op_unknown,FC_UNKNOWN
.endm
.macro flow_handler_row op,name,class=FC_PLAIN,count=1
  .rept \op-Lflow_seq
    .long Lflow_give_up-Lflow_ops
  .endr
  .rept \count
    .long \name-Lflow_ops
  .endr
  .set Lflow_seq,\op+\count
.endm
.macro flow_class_row op,name,class=FC_PLAIN,count=1
  .rept \op-Lflow_seq
    .byte FC_NONE
  .endr
  .rept \count
    .byte \class
  .endr
  .set Lflow_seq,\op+\count
.endm
.macro flow_format_row id,len,fmt,acc,token,handler,inline
  op_check \id
  .byte \acc*16+\fmt
.endm
.p2align 2
Lflow_ops:
  flow_list flow_handler_row
  .rept OP_COUNT-Lflow_seq
    .long Lflow_give_up-Lflow_ops
  .endr
Lflow_classes:
  flow_list flow_class_row
  .rept OP_COUNT-Lflow_seq
    .byte FC_NONE
  .endr
Lflow_formats:
  op_list flow_format_row
.purgem flow_format_row
.p2align 2

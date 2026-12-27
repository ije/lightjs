// Type tests without a call. The row of the actual type has the supertype of
// each depth, so a test compares one word.

LTtest:
  mov eax,Patch32
LTtest_null:
  test rcx,rcx
  .byte 0x0f,0x84
  .long 0
LTtest_end:
// A small integer and the cell of a JS value have no type.
LTtest_object:
  xor eax,eax
  test cl,1
  .byte 0x0f,0x85
  .long 0
LTtest_small:
  mov rsi,[rcx]
  mov rdx,rsi
  shr rdx,OwnerShift
  and rdx,-16
  .byte 0x0f,0x84
  .long 0
LTtest_value:
  and esi,TypeIndexMask
  shl esi,SuperShift
  mov rdx,[rdx+VmSupers]
  add rdx,rsi
LTtest_object_end:
LTtest_func:
  mov rdx,[rcx+FuncSupers]
LTtest_func_end:
LTtest_row:
  cmp dword ptr [rdx+0x12],Patch32
LTtest_id:
  sete al
  movzx eax,al
LTtest_row_end:
LTtest_i31:
  mov eax,ecx
  and eax,1
LTtest_i31_end:
LTtest_trap:
  test eax,eax
  jnz 1f
  jmp qword ptr [rbp+TrapAt]
1:
LTtest_trap_end:
LTtest_not:
  xor eax,1
LTtest_not_end:
LTis_null:
  xor eax,eax
  test rcx,rcx
  sete al
LTis_null_end:

// Let the branch that ends AFTER bytes before the code cursor skip LTtest_row too.
.macro test_skip after
  .byte 0xb8                 // mov eax,imm32
  .long LTtest_row_end-LTtest_row+\after
  stub_field \after
.endm

// Load the reference in slot r10d into rcx in the generated code.
// Clobbers: rax, rcx, rdx, rsi
Ltest_operand:
  mov eax,r10d
  mov edx,126
  call Lloc
  mov ecx,MovLoad
  mov edx,1
  jmp Lrm

// Emit a test of the reference in slot r10d. The operand stays where it is.
// In: RefForm, RefField, RefObject, bit 0 of RefOpcode = accept null
// Out (generated code): eax = 1 if the type matches, clobbers rcx, rdx, rsi
// Clobbers: rax, rcx, rdx, rsi, rdi
Lemit_type_test:
  call Ltest_operand
  emit LTtest,LTtest_end
  mov eax,[r14+RefOpcode]
  and eax,1
  stub_field LTtest_end-LTtest_null
  push r15
  mov eax,[r14+RefForm]
  cmp eax,CAST_I31
  je 3f
  cmp eax,CAST_FUNC
  je 1f
  emit LTtest_object,LTtest_object_end
  test_skip LTtest_object_end-LTtest_small
  test_skip LTtest_object_end-LTtest_value
  jmp 2f
1:
  emit LTtest_func,LTtest_func_end
2:
  emit LTtest_row,LTtest_row_end
  mov eax,[r14+RefObject]
  stub_field LTtest_row_end-LTtest_id
  mov eax,[r14+RefField]
  .att_syntax
  movb %al,LTtest_row-LTtest_row_end+2(%r15)
  .intel_syntax noprefix
  jmp 4f
3:
  emit LTtest_i31,LTtest_i31_end
4:
  pop rcx
  patch_here
  ret

// ref.test
Lemit_test:
  take(G,H)
  mov r10d,ebx
  call Lemit_type_test
  mov eax,127
  call Lpush_rax
  jmp Lop

// ref.cast
Lemit_cast:
  take(G,H)
  mov r10d,ebx
  call Lemit_type_test
  emit LTtest_trap,LTtest_trap_end
  mov eax,[r14+RefResult]
  push_type
  jmp Lop

// br_on_null, br_on_cast and their opposites. eax selects the branch.
// Lemit_flag_branch expects the slot of the operand on the stack.
Lemit_test_branch:
  mov r10d,ebx
  push rbx
  cmp dword ptr [r14+RefForm],CAST_NULL
  jne 1f
  call Ltest_operand
  emit LTis_null,LTis_null_end
  cmp dword ptr [r14+RefOpcode],RtBrOnNull
  je 3f
  jmp 2f
1:
  call Lemit_type_test
  cmp dword ptr [r14+RefOpcode],RtBrOnCastFail
  jb 3f
2:
  emit LTtest_not,LTtest_not_end
3:
  jmp Lemit_flag_branch

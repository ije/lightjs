// Emit an operation on references that needs no memory.
// In: B = RefOpcode - RtAnyConvertExtern, operands in the slots [ebx, r10), RefResult
Lemit_simple:
  mov eax,esi
  take(G,H)
  cmp r10d,ebx
  mov r10d,ebx
  mov ebx,eax
  je 1f
  cmp ebx,RtRefI31-RtAnyConvertExtern
  jb Lsimple_done
  cmp ebx,RtRefEq-RtAnyConvertExtern
  je Lsimple_eq
  call Ltest_operand
1:
  lea rcx,[rip+Lsimple]
  movsxd rax,dword ptr [rcx+rbx*4]
  add rax,rcx
  jmp rax
.p2align 2
Lsimple:
  .long Lsimple_done-Lsimple, Lsimple_done-Lsimple, Lsimple_i31-Lsimple, Lsimple_get-Lsimple
  .long Lsimple_get-Lsimple, Lbad-Lsimple, Lsimple_null-Lsimple, Lbad-Lsimple
  .long Lsimple_func-Lsimple, Lbad-Lsimple, Lsimple_trap-Lsimple
Lsimple_trap:
  emit LTobject,LTobject_end
Lsimple_done:
  mov eax,[r14+RefResult]
  push_type
  jmp Lop
Lsimple_i31:
  emit LTi31,LTi31_end
  jmp Lsimple_rax
Lsimple_get:
  emit LTobject,LTobject_end
  cmp ebx,RtI31GetU-RtAnyConvertExtern
  je 1f
  emit LTi31_s,LTi31_s_end
  jmp Lsimple_rax
1:
  emit LTi31_u,LTi31_u_end
  jmp Lsimple_rax
Lsimple_null:
  emit LTnull,LTnull_end
  jmp Lsimple_rax
Lsimple_func:
  emit LTfunc_ref,LTfunc_ref_end
  mov eax,[r14+RefImm]
  dec eax
  shl eax,FuncShift
  mov [r15-4],eax
Lsimple_rax:
  mov eax,[r14+RefResult]
  call Lpush_rax
  jmp Lop
Lsimple_eq:
  lea r9,[rip+Loperations]
  add r9,(OpI64Eq-OpI32Eqz)*8
  jmp Lnumeric_popped

LTi31:
  lea eax,[rcx+rcx+1]
LTi31_end:
LTi31_s:
  mov eax,ecx
  sar eax,1
LTi31_s_end:
LTi31_u:
  mov eax,ecx
  shr eax,1
LTi31_u_end:
LTnull:
  xor eax,eax
LTnull_end:
LTfunc_ref:
  mov rax,[rdi+AtFuncs]
  add rax,Patch32
LTfunc_ref_end:

// Emit code that cuts a new object from the window of the guest heap, as
// Lgc_allocate does. The runtime allocates if the object does not fit.
// The generated code keeps the state record in rdx, the object in rcx and its end in rsi.
LTwindow:
  mov rdx,[rdi+GcOwner]
  mov rax,[rdx+GcNext]
  lea rsi,[rax+Patch32]
LTwindow_size:
  cmp rsi,[rdx+GcStop]
  .byte 0x0f,0x87
  .long 0
LTwindow_end:
// ecx = length
LTfilled:
  cmp ecx,Patch32
LTfilled_max:
  .byte 0x0f,0x87
  .long 0
LTfilled_slow:
  movd xmm1,ecx
  mov esi,ecx
  .byte 0x48,0xc1,0xe6,0     // shl rsi,imm8
LTfilled_shift:
  add rsi,GcOverhead+15
  and rsi,-16
  mov rdx,[rdi+GcOwner]
  mov rax,[rdx+GcNext]
  add rsi,rax
  cmp rsi,[rdx+GcStop]
  .byte 0x0f,0x87
  .long 0
LTfilled_end:
size_is LTfilled_slow,LTfilled_end,48
LTtake:
  mov [rdx+GcNext],rsi
  mov rcx,rax
  shr rax,GcShift
  add rax,[rdx+GcMap]
  mov rdx,rsi
  sub rdx,rcx
  mov [rcx-GcSize],rdx
  shr edx,GcShift
  cmp edx,GcUnits
  jbe 1f
  mov edx,GcUnits
1:
  or edx,Patch32
LTtake_leaf:
  mov [rax],dl
  xor eax,eax
  mov [rcx-GcLink],rax
  mov [rcx-GcWrapper],rax
  mov rax,rdi
  shl rax,OwnerShift
  or rax,Patch32
LTtake_type:
  mov [rcx],rax
LTtake_end:
LTcount:
  mov eax,Patch32
LTcount_length:
  mov [rcx+GcLength],eax
  mov [rcx+GcOpen],eax
LTcount_end:
LTlength_new:
  movd dword ptr [rcx+GcLength],xmm1
  movd dword ptr [rcx+GcOpen],xmm1
LTlength_new_end:
// Repeat the value in rax in xmm0.
LTrepeat8:
  movzx eax,al
  imul eax,eax,0x01010101
LTrepeat8_end:
LTrepeat16:
  movzx eax,ax
  imul eax,eax,0x10001
LTrepeat16_end:
LTrepeat32:
  movd xmm0,eax
  pshufd xmm0,xmm0,0
LTrepeat32_end:
LTrepeat64:
  movq xmm0,rax
  punpcklqdq xmm0,xmm0
LTrepeat64_end:
LTclear:
  pxor xmm0,xmm0
LTclear_end:
LTfill:
  sub rsi,GcHeader
  lea rdx,[rcx+16]
  jmp 2f
1:
  sub rsi,16
  movdqu [rsi],xmm0
2:
  cmp rsi,rdx
  ja 1b
LTfill_end:

// In: operands in the slots [ebx, end), RefOpcode, RefImm and RefResult. The end is on
// the stack. Later that holds the payload size, the end and the chain of slow paths.
Lemit_new:
  mov eax,[r14+RefOpcode]
  mov esi,[r14+RefImm]
  shl rsi,5
  lea rsi,[r14+rsi+VmTypes]
  mov ecx,3
  mov edx,[rsi+12]
  cmp eax,RtStructNewDefault
  jbe 1f
  cmp eax,RtArrayNewData
  jae Lref_emit
  mov r10,[rsi]
  mov r10d,[r10]
  and r10d,0x7fffffff
  call Lelement_shift
  mov edx,[r14+RefImm+4]
  cmp eax,RtArrayNewFixed
  jne Lnew_filled
1:
  // ecx = log2 of the element size, edx = number of elements
  mov esi,edx
  shl esi,cl
  cmp esi,NewFields
  ja Lref_emit
  take(G,H)
  mov r8d,ecx
  mov r9d,edx
  push rsi
  push r10
  push 0
  emit LTwindow,LTwindow_end
  mov eax,[rsp+16]
  add eax,GcOverhead+15
  and eax,-16
  stub_field LTwindow_end-LTwindow_size
  mov rcx,r15
  call Lslow_link
  call Lnew_take
  emit LTcount,LTcount_end
  mov eax,r9d
  stub_field LTcount_end-LTcount_length
  mov byte ptr [rbp+IndexScale],0x21
  mov edi,AtIndex+16
  cmp dword ptr [r14+RefOpcode],RtStructNewDefault
  jne Lnew_operands
  push rdi
  emit LTclear,LTclear_end
  pop rdi
2:
  lea eax,[rdi-AtIndex-16]
  cmp eax,[rsp+16]
  jae Lnew_done
  mov ecx,MovdquStore
  xor edx,edx
  mov eax,edi
  call Lrm
  add edi,16
  jmp 2b

// Store the operands as elements of 1 << r8 bytes from location edi on.
Lnew_operands:
  mov r9d,ebx
1:
  cmp r9d,[rsp+8]
  jae Lnew_done
  space
  mov eax,r9d
  inc r9d
  call Lslot
  mov ecx,edx
  mov edx,edi
  cmp ecx,V128
  jne 2f
  inc r9d
  add edi,16
  call Lmove
  jmp 1b
2:
  cmp r8d,3
  jne 3f
  add edi,8
  call Lmove
  jmp 1b
3:
  cmp eax,16
  jb 4f
  mov ecx,MovLoad
  xor edx,edx
  call Lrm
  xor eax,eax
  mov ecx,127
4:
  mov edx,eax
  sub ecx,124
  cmp ecx,1
  mov ecx,0x7e|X0F|P66
  jbe 5f
  lea rcx,[rip+Lnew_stores]
  mov ecx,[rcx+r8*4]
5:
  mov eax,edi
  call Lrm
  mov ecx,r8d
  mov eax,1
  shl eax,cl
  add edi,eax
  jmp 1b
.p2align 2
Lnew_stores: .long 0x88, 0x89|P66, 0x89

// array.new and array.new_default
Lnew_filled:
  take(G,H)
  mov r8d,ecx
  push 0
  push r10
  push 0
  lea eax,[r10-1]
  mov edx,127
  call Lloc
  mov ecx,0x8b
  mov edx,1
  call Lrm
  emit LTfilled,LTfilled_end
  mov ecx,r8d
  mov eax,NewFilled
  shr eax,cl
  stub_field LTfilled_end-LTfilled_max
  .att_syntax
  movb %r8b,LTfilled_shift-LTfilled_end-1(%r15)
  .intel_syntax noprefix
  lea rcx,[r15-48]
  call Lslow_link
  mov rcx,r15
  call Lslow_link
  call Lnew_take
  emit LTlength_new,LTlength_new_end
  cmp dword ptr [r14+RefOpcode],RtArrayNewDefault
  jne 1f
  emit LTclear,LTclear_end
  jmp Lnew_fill
1:
  mov eax,ebx
  call Lslot
  cmp edx,V128
  jne 2f
  mov ecx,edx
  xor edx,edx
  call Lmove
  jmp Lnew_fill
2:
  mov ecx,MovLoad
  sub edx,124
  cmp edx,1
  mov edx,0
  ja 3f
  cmp eax,16
  jae 3f
  mov ecx,MovqFrom
  xchg eax,edx
3:
  call Lrm
  cmp r8d,3
  je 6f
  cmp r8d,1
  ja 5f
  je 4f
  emit LTrepeat8,LTrepeat8_end
  jmp 5f
4:
  emit LTrepeat16,LTrepeat16_end
5:
  emit LTrepeat32,LTrepeat32_end
  jmp Lnew_fill
6:
  emit LTrepeat64,LTrepeat64_end
Lnew_fill:
  emit LTfill,LTfill_end

// Emit the slow path and move the object from rcx to its slot in both.
Lnew_done:
  mov eax,ebx
  mov edx,126
  call Lloc
  mov edx,eax
  mov eax,1
  mov ecx,126
  call Lmove
  mov byte ptr [r15],0xe9
  add r15,5
  pop rcx
  push r15
  mov rdx,r15
  call Lpatch_chain
  mov eax,[rsp+8]
  call Lspill
  mov r10d,ebx
  call Lref_call
  mov eax,[r14+RefResult]
  push_type
  mov eax,r10d
  call Lreload
  pop rcx
  patch_here
  add rsp,16
  jmp Lop

// Emit the part of an allocation after the size check.
// Clobbers: rax, rcx, rsi, rdi
Lnew_take:
  emit LTtake,LTtake_end
  mov eax,[r14+RefImm]
  mov ecx,eax
  shl ecx,5
  cmp dword ptr [r14+rcx+VmTypes+TypeTraced],1
  sbb eax,eax
  and eax,GcLeaf
  stub_field LTtake_end-LTtake_leaf
  mov eax,[r14+RefImm]
  stub_field LTtake_end-LTtake_type
  ret

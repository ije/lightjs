.set Signature, -48
// Guest code runs in the frame of js_wasm_invoke and reads these through rbp.
.set StackFloor, -48
.set Runtime, -56
.set TrapAt, -64
.set Overflow, -72

.macro enter_vm
  push rbp
  mov rbp,rsp
  push rbx
  push r12
  push r13
  push r14
  push r15
  sub rsp,136
.endm

.macro leave_vm
  lea rsp,[rbp-40]
  pop r15
  pop r14
  pop r13
  pop r12
  pop rbx
  pop rbp
  ret
.endm

// Guest code: rdi instance, rbx value frame, rax rcx rdx rsi scratch. Value
// slots from the window base live in r8..r15 or xmm8..xmm15.
wasm_entry js_wasm_invoke
  enter_vm
Lcall_index:
  lea rsp,[rbp-80]
  mov eax,esi
  shl eax,FuncShift
  mov rcx,[rdi+Module]
  add rax,[rcx+AtFuncs]
  mov rax,[rax+FuncEntry]
  mov rsi,[rdi+VmNext]
  mov rcx,[rdi+VmCaller]
  mov rcx,[rcx+16]
  sub rcx,CALL_BUDGET
  mov [rbp+StackFloor],rcx
  lea rcx,[rip+Lruntime]
  mov [rbp+Runtime],rcx
  lea rcx,[rip+Ltrap]
  mov [rbp+TrapAt],rcx
  lea rcx,[rip+Loverflow]
  mov [rbp+Overflow],rcx
  call rax
  jmp Lsuccess

Loverflow:
  mov qword ptr [rdi+Thrown],1
  jmp Ltrap

// rsi operands, ecx opcode, rax immediate, with the window saved. The frame
// pushed here and the return address form the same pair as a guest call.
Lruntime:
  push rbx
  mov rbx,rsp
  mov r13,rsi
  mov r14,rdi
  and rsp,-16
  mov rdx,rax
  mov eax,ecx
  mov rcx,rdi
  mov rdi,rsi
  mov esi,eax
  cmp esi,RtThrow
  je Lraise_wasm
  cmp esi,OpCall
  je Lcall_import
  cmp esi,OpCallIndirect
  je 4f
  cmp esi,OpReturnCallIndirect
  je 4f
  and eax,RtOpcodeMask
  cmp eax,RtGcBase
  jb 2f
  call Lref_runtime
  jmp 3f
2:
  call ext(js_wasm_memory)
3:
  test eax,eax
  jnz Ltrap
  mov rsp,rbx
  pop rbx
  mov rdi,r14
  ret
4:
  push rsi
  push rsi
  call Lresolve
  pop rcx
  pop rcx
  test rax,rax
  jz 5f
  // A tail call skips the memory entry frame and enters at its call target.
  cmp ecx,OpReturnCallIndirect
  jne 7f
  movsxd rcx,dword ptr [rax+5]
  lea rax,[rax+rcx+9]
7:
  mov rsp,rbx
  pop rbx
  mov rsi,r13
  mov rdi,r14
  jmp rax
5:
  mov rdi,r13
  mov rcx,r14
Lcall_import:
  call ext(js_wasm_import)
  cmp rax,-2
  je Ltrap
  test rax,rax
  jnz 6f
  // Results also return in the window registers, like a guest callee.
  mov rsp,rbx
  pop rbx
  mov rdi,r14
  mov rax,r13
  jmp Lload_window
6:
  mov rdi,rsi
  mov rdx,rax
  mov rcx,r14
Lraise_wasm:
  call Lmake_exception
  test rax,rax
  jz Ltrap
  cmp rax,-2
  je Ltrap
  // The outermost pair is the call from js_wasm_invoke.
1:
  lea rcx,[rbx+96]
  cmp rcx,rbp
  jae 2f
  mov rsi,[rbx+8]
  mov rcx,[rbx]
  mov rdx,r14
  call Lfind_catch
  add rbx,16
  test rsi,rsi
  jz 1b
  mov rax,rbx
  mov rbx,[rbx-16]
  mov rsp,rax
  mov rdi,r14
  lea rax,[rbx+rcx*8]
  push rsi
Lload_window:
  .irp n,8,9,10,11,12,13,14,15
    movdqu xmm\n,[rax+(\n-8)*8]
  .endr
  .irp n,8,9,10,11,12,13,14,15
    mov r\n,[rax+(\n-8)*8]
  .endr
  ret
2:
  mov [r14+Thrown],rax
  jmp Ltrap

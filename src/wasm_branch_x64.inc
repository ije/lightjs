LTswitch:
  mov ecx,Patch32
  cmp eax,ecx
  cmovae eax,ecx
  lea rcx,[rip+LTswitch_end]
  movsxd rax,dword ptr [rcx+rax*4]
  add rax,rcx
  jmp rax
LTswitch_end:
size_is LTswitch,LTswitch_end,26

Lbranch:
  mov ebx,eax
  cmp bl,OpBrIf
  jb Lbr
  cmp bl,OpReturn
  je Lbr
  test dword ptr [rbp+Cond],FusedCond
  jnz 1f
  mov eax,127
  pop_type
  cmp bl,OpBrTable
  je Lbr_table
  mov eax,r10d
  call Lslot
  call Ltest
1:
  mov eax,[rbp+Cond]
  and eax,15
  mov [rbp+Cond],eax
  call Ltarget
  call Llabel_types
  call Lpop_types
  mov eax,[r8+FrameHeight]
  mov edx,[r9+12]
  test edx,edx
  jz 2f
  cmp eax,r10d
  je 2f
  mov ecx,[rbp+Cond]
  xor ecx,1
  add cl,0x80
  mov byte ptr [r15],0x0f
  mov [r15+1],cl
  mov dword ptr [r15+2],0
  add r15,6
  push r15
  call Ljump
  pop rcx
  patch_here
  jmp 3f
2:
  mov ecx,[rbp+Cond]
  call Lgoto
3:
  call Lpush_types
  jmp Lop
Lbr:
  lea r8,[r14+VmBlocks]
  cmp bl,OpReturn
  je 1f
  call Ltarget
1:
  call Llabel_types
  call Lpop_types
  call Ljump
  jmp Ldead

// Each case jumps through a table to its own result moves and jump.
Lbr_table:
  call Lu32
  cmp eax,MaxBranches
  ja Llimit
  mov ebx,eax
  mov eax,r10d
  call Lslot
  mov ecx,0x8b
  xor edx,edx
  call Lrm
  push r10
  push 0
  test ebx,ebx
  jz 1f
  emit LTswitch,LTswitch_end
  mov [r15-25],ebx
  lea rax,[r15+rbx*4+4]
  cmp rax,[r14+WritableEnd]
  ja Llimit
  push r15
  push r15
  mov r15,rax
  jmp Lbranch_table_case
1:
  push 0
  push 0
Lbranch_table_case:
  space
  call Ltarget
  call Llabel_types
  mov eax,[r9+8]
  inc eax
  cmp dword ptr [rsp+16],0
  je 3f
  cmp eax,[rsp+16]
  jne Lbad
3:
  mov [rsp+16],eax
  mov r10,[rsp+24]
  call Lpop_types
  mov rcx,[rsp]
  test rcx,rcx
  jz 4f
  mov rax,r15
  sub rax,[rsp+8]
  mov [rcx],eax
  add qword ptr [rsp],4
4:
  call Ljump
  test ebx,ebx
  jz Lbranch_table_done
  dec ebx
  jmp Lbranch_table_case
Lbranch_table_done:
  add rsp,32
  jmp Ldead

Ltarget:
  call Lu32
Ltarget_depth:
  lea rcx,[r14+VmBlocks]
  mov r8,r11
  sub r8,rcx
  shl rax,FrameShift
  cmp r8,rax
  jb Lbad
  mov r8,r11
  sub r8,rax
  ret
Llabel_types:
  lea r9,[r8+FrameResult]
  cmp byte ptr [r8+FrameKind],OpLoop
  jne 1f
  sub r9,16
1:
  ret
// Move label values r9 to frame r8 and jump there.
Ljump:
  mov eax,[r8+FrameHeight]
  mov edx,[r9+12]
  call Lmove_results
  mov ecx,-1
// Jump to frame r8 on condition ecx, or always when it is negative.
Lgoto:
  test ecx,ecx
  js Lforward_jump
  mov byte ptr [r15],0x0f
  add cl,0x80
  mov [r15+1],cl
  add r15,2
  jmp 1f
Lforward_jump:
  mov byte ptr [r15],0xe9
  inc r15
1:
  cmp byte ptr [r8+FrameKind],OpLoop
  jne 2f
  mov rax,[r8+FrameTarget]
  sub rax,r15
  sub rax,4
  mov [r15],eax
  add r15,4
  ret
2:
  lea rsi,[r8+FrameJumps]
  jmp Llink
Lforward:
  mov byte ptr [r15],0xe9
  inc r15
  jmp 2b
Lemit_branch:
  mov byte ptr [r15],0xe9
  mov [r15+1],eax
  add r15,5
  ret

// Copy edx value slots from r10 up to slot eax, low slots first for overlap.
Lmove_results:
  cmp eax,r10d
  je 9f
  test edx,edx
  jz 9f
  push rbx
  push rdi
  mov ebx,r10d
  mov edi,eax
  add edx,r10d
  push rdx
1:
  cmp ebx,[rsp]
  jae 8f
  mov ecx,[r14+rbx*4+VmSlots]
  push rcx
  mov eax,ebx
  mov edx,edi
  call Lcopy
  pop rcx
  inc ebx
  inc edi
  cmp ecx,V128
  jne 1b
  inc ebx
  inc edi
  jmp 1b
8:
  pop rdx
  pop rdi
  pop rbx
9:
  ret
// Test the i32 at location eax.
Ltest:
  mov ecx,0x85
  mov edx,eax
  cmp eax,16
  jb 1f
  mov ecx,0x83|Imm8
  mov edx,7
1:
  call Lrm
  mov dword ptr [rbp+Cond],5
  ret

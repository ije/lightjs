// r9 points to a type vector. Pop in reverse and push in declaration order.
// Update r10d and VmSlots. Scratch rax, rcx, rdx, rsi and flags.
Lpop_types:
  mov ecx,[r9+8]
  mov rdx,[r9]
  test ecx,ecx
  jz 2f
1:
  dec ecx
  mov eax,[rdx+rcx*4]
  pop_type
  test ecx,ecx
  jnz 1b
2:
  ret
Lpush_types:
  mov ecx,[r9+8]
  mov rsi,[r9]
  test ecx,ecx
  jz 2f
1:
  mov eax,[rsi]
  push_type
  add rsi,4
  dec ecx
  jnz 1b
2:
  ret
Lmatch_types:
  mov ecx,[r9+8]
  cmp ecx,[r8+8]
  jne Lbad
  test ecx,ecx
  jz 2f
  mov rdx,[r8]
  mov rdi,[r9]
1:
  dec ecx
  mov eax,[rdx+rcx*4]
  mov esi,[rdi+rcx*4]
  call Lmatch_type
  test ecx,ecx
  jnz 1b
2:
  ret

Lselect:
  xor ebx,ebx
  cmp al,OpSelectTyped
  jne 1f
  call Lu32
  cmp eax,1
  jne Lbad
  call Lnumeric
  mov ebx,eax
1:
  mov eax,127
  pop_type
  push r10
  test ebx,ebx
  jnz 2f
  cmp r10d,[r11+FrameHeight]
  jbe 2f
  mov ebx,[r14+r10*4+VmSlots-4]
  test ebx,ebx
  jz 2f
  lea eax,[rbx-V128]
  cmp eax,4
  ja Lbad
2:
  mov eax,ebx
  pop_type
  pop_type
  pop rax
  call Lslot
  call Ltest
  mov eax,ebx
  push_type
  mov eax,r10d
  mov edx,ebx
  call Lloc
  push rax
  call Ltop
  mov edx,ebx
  call Lloc
  pop rcx
  lea edx,[rbx-124]
  cmp edx,1
  jbe 3f
  cmp ebx,V128
  je 3f
  push rcx
  mov ecx,0x44|X0F|RexW
  cmp ebx,127
  jne 4f
  mov ecx,0x44|X0F
4:
  pop rbx
  call Lalu_op
  jmp Lop
3:
  mov word ptr [r15],0x0075
  add r15,2
  push r15
  mov edx,eax
  mov eax,ecx
  mov ecx,ebx
  call Lmove
  pop rcx
  mov rax,r15
  sub rax,rcx
  mov [rcx-1],al
  jmp Lop

LTtrap:
  jmp qword ptr [rbp+TrapAt]
LTtrap_end:

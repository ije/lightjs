Lconst:
  mov ebx,0xc0
  sub ebx,eax
  call Lconstant
  mov rdi,rax
  mov eax,ebx
  push_type
  call Ltop
  mov edx,ebx
  call Lloc
  push r15
  push rax
  call Lconstant_to
  pop rdx
  pop rcx
  // A following integer operation may take it as an immediate instead.
  cmp edx,16
  jae Lop
  cmp ebx,126
  jb Lop
  movsxd rax,edi
  cmp ebx,127
  je 1f
  cmp rax,rdi
  jne Lop
1:
  mov [rbp+ConstStart],rcx
  mov [rbp+ConstEnd],r15
  mov [rbp+ConstValue],rax
  mov [rbp+ConstAt],edx
  jmp Lop
// Remove the constant at location eax when it was the last code. Return
// with ZF set and the value in rdx.
Lfold:
  cmp eax,16
  jae 1f
  cmp r15,[rbp+ConstEnd]
  jne 1f
  cmp eax,[rbp+ConstAt]
  jne 1f
  mov r15,[rbp+ConstStart]
  mov rdx,[rbp+ConstValue]
  // New code can end at the same address.
  mov qword ptr [rbp+ConstEnd],0
  cmp eax,eax
  ret
1:
  test rsp,rsp
  ret
// Append the 32-bit immediate edx.
Limm32:
  mov [r15],edx
  add r15,4
  ret
// Load constant rdi of type edx into location eax.
Lconstant_to:
  cmp eax,16
  jae 5f
  sub edx,124
  cmp edx,1
  jbe 3f
  test rdi,rdi
  jnz 1f
  mov ecx,0x31
  mov edx,eax
  jmp Lrm
1:
  mov rcx,rdi
  shr rcx,32
  jnz 2f
  // mov r32,imm32
  mov byte ptr [r15],0x41
  add al,0xb0
  mov [r15+1],al
  mov [r15+2],edi
  add r15,6
  ret
2:
  // movabs r64,imm64
  mov byte ptr [r15],0x49
  add al,0xb0
  mov [r15+1],al
  mov [r15+2],rdi
  add r15,10
  ret
3:
  test rdi,rdi
  jnz 4f
  mov ecx,0x57|X0F
  mov edx,eax
  jmp Lrm
4:
  push rax
  call Lrax_constant
  pop rdx
  mov ecx,MovqTo
  xor eax,eax
  jmp Lrm
5:
  movsxd rcx,edi
  cmp rcx,rdi
  jne 6f
  mov ecx,0xc7|RexW
  xor edx,edx
  call Lrm
  mov [r15],edi
  add r15,4
  ret
6:
  push rax
  call Lrax_constant
  pop rax
  mov ecx,MovStore
  xor edx,edx
  jmp Lrm
// Load constant rdi into rax.
Lrax_constant:
  mov rcx,rdi
  shr rcx,32
  jnz 1f
  mov byte ptr [r15],0xb8
  mov [r15+1],edi
  add r15,5
  ret
1:
  mov word ptr [r15],0xb848
  mov [r15+2],rdi
  add r15,10
  ret

Llocal:
  mov ebx,eax
  call Lu32
  cmp eax,[r14+Locals]
  jae Lbad
  movzx eax,word ptr [r14+rax*2+LocalSlots]
  mov edx,[r14+rax*4+VmSlots]
  test dl,128
  jz 2f
  cmp byte ptr [r14+rax+InitFlags],0
  jne 2f
  cmp ebx,OpLocalGet
  je Lbad
  mov byte ptr [r14+rax+InitFlags],1
  mov ecx,[r14+InitCount]
  mov [r14+rcx*2+InitList],ax
  inc dword ptr [r14+InitCount]
2:
  push rax
  push rdx
  cmp ebx,OpLocalGet
  jne 1f
  mov eax,edx
  push_type
  pop rdx
  pop rax
  call Lloc
  push rdx
  push rax
  call Ltop
  mov edx,[rsp+8]
  call Lloc
  mov edx,eax
  pop rax
  pop rcx
  // Later operations may read the local in place of this copy.
  movdqu xmm0,[rbp+GetFrom]
  movdqu [rbp+PrevFrom],xmm0
  mov rsi,[rbp+GetEnd]
  mov [rbp+PrevEnd],rsi
  mov [rbp+GetStart],r15
  mov [rbp+GetAt],edx
  mov [rbp+GetFrom],eax
  call Lmove
  mov [rbp+GetEnd],r15
  jmp Lop
// If location eax is the last local.get copy, remove it and return the
// local's location with ZF set.
Lfold_get:
  cmp r15,[rbp+GetEnd]
  jne 9f
  cmp eax,[rbp+GetAt]
  jne 9f
  mov r15,[rbp+GetStart]
  mov eax,[rbp+GetFrom]
  push rax
  movdqu xmm0,[rbp+PrevFrom]
  movdqu [rbp+GetFrom],xmm0
  mov rax,[rbp+PrevEnd]
  mov [rbp+GetEnd],rax
  mov qword ptr [rbp+PrevEnd],0
  pop rax
  cmp eax,eax
  ret
9:
  test rsp,rsp
  ret
1:
  mov eax,edx
  pop_type
  pop rcx
  pop rdx
  mov eax,r10d
  push rcx
  call Lcopy
  pop rax
  cmp ebx,OpLocalTee
  jne Lop
  push_type
  jmp Lop

Lglobal:
  mov ebx,eax
  call Lu32
  cmp eax,[r14+Globals]
  jae Lbad
  mov rdx,[r14+AtGlobalTypes]
  movzx ecx,byte ptr [rdx+rax*8+4]
  mov edx,[rdx+rax*8]
  mov esi,eax
  shl eax,4
  add eax,VmGlobals+AtRdi
  cmp esi,[r14+ImportGlobals]
  jae 2f
  // The slot of an imported global holds its address.
  space
  push rcx
  push rdx
  mov ecx,MovLoad
  mov edx,1
  call Lrm
  pop rdx
  pop rcx
  mov byte ptr [rbp+IndexScale],0x21
  mov eax,AtIndex
2:
  push rax
  push rdx
  cmp ebx,OpGlobalGet
  jne 1f
  mov eax,edx
  push_type
  call Ltop
  mov edx,[rsp]
  call Lloc
  mov edx,eax
  pop rcx
  pop rax
  call Lmove
  jmp Lop
1:
  test ecx,ecx
  jz Lbad
  mov eax,edx
  pop_type
  mov eax,r10d
  mov edx,[rsp]
  call Lloc
  pop rcx
  pop rdx
  call Lmove
  jmp Lop

// Emit form ecx with ModRM reg edx and r/m location eax: a register below 16,
// 16 + n for slot n, AtRdi + d for [rdi + d] or AtIndex + d for [rcx + rax + d],
// where IndexScale is the SIB byte.
// Clobbers esi.
Lrm:
  test ch,ch
  jz 1f
  mov esi,ecx
  shr esi,8
  mov [r15],sil
  inc r15
1:
  mov esi,ecx
  shr esi,13
  and esi,8
  test dl,8
  jz 2f
  or esi,4
2:
  cmp eax,16
  jae 3f
  test al,8
  jz 3f
  or esi,1
3:
  test esi,esi
  jz 4f
  or esi,0x40
  mov [r15],sil
  inc r15
4:
  mov esi,ecx
  shr esi,17
  and esi,3
  jz 6f
  mov byte ptr [r15],0x0f
  inc r15
  cmp esi,1
  je 6f
  lea esi,[rsi*2+0x34]
  mov [r15],sil
  inc r15
6:
  mov [r15],cl
  push rax
  mov esi,edx
  and esi,7
  shl esi,3
  cmp eax,16
  jae 7f
  and eax,7
  lea esi,[rsi+rax+0xc0]
  mov [r15+1],sil
  add r15,2
  jmp 9f
7:
  bt eax,30
  jc 10f
  bt eax,29
  jc 11f
  lea eax,[rax*8-128]
  cmp eax,128
  jae 8f
  or esi,0x43
  mov [r15+1],sil
  mov [r15+2],al
  add r15,3
  jmp 9f
8:
  or esi,0x83
  mov [r15+1],sil
  mov [r15+2],eax
  add r15,6
  jmp 9f
10:
  btr eax,30
  or esi,0x87
  mov [r15+1],sil
  mov [r15+2],eax
  add r15,6
  jmp 9f
11:
  btr eax,29
  or esi,0x84
  mov [r15+1],sil
  mov sil,[rbp+IndexScale]
  mov [r15+2],sil
  mov [r15+3],eax
  add r15,7
9:
  pop rax
  bt ecx,19
  jnc 12f
  mov esi,ecx
  shr esi,24
  mov [r15],sil
  inc r15
12:
  ret

// Location of slot eax with type edx.
Lloc:
  sub eax,[rbp+WindowBase]
  cmp eax,Window
  jae 2f
  add eax,8
  ret
2:
  add eax,[rbp+WindowBase]
  add eax,16
  ret
// Location of slot eax with its current type in edx.
Lslot:
  mov edx,[r14+rax*4+VmSlots]
  jmp Lloc
// The lowest slot of the top value.
Ltop:
  lea eax,[r10-1]
  cmp dword ptr [r14+rax*4+VmSlots],V128
  jne 1f
  dec eax
1:
  ret

// Copy a value of type ecx from location eax to location edx. Clobbers
// rax, rcx, rdx and rsi.
Lmove:
  space
  cmp eax,edx
  je 9f
  push rbx
  mov ebx,edx
  cmp ecx,V128
  je 6f
  lea edx,[rcx-124]
  cmp edx,1
  jbe 4f
  mov ecx,MovLoad
  mov edx,ebx
  cmp ebx,16
  jb 7f
  mov ecx,MovStore
  cmp eax,16
  jb 3f
2:
  mov ecx,MovLoad
  xor edx,edx
  call Lrm
  xor eax,eax
  mov ecx,MovStore
3:
  mov edx,eax
  mov eax,ebx
7:
  call Lrm
  pop rbx
9:
  ret
4:
  mov edx,ebx
  mov ecx,Movaps
  cmp eax,16
  jb 5f
  mov ecx,MovqLoad
5:
  cmp ebx,16
  jb 7b
  mov ecx,MovqStore
  cmp eax,16
  jb 3b
  jmp 2b
6:
  mov edx,ebx
  cmp eax,16
  jb 8f
  mov ecx,MovdquLoad
  cmp ebx,16
  jb 7b
  xor edx,edx
  call Lrm
  xor eax,eax
8:
  mov ecx,Movaps
  cmp ebx,16
  jb 7b
  mov ecx,MovdquStore
  jmp 3b
// Copy slot eax to slot edx, both of type ecx.
Lcopy:
  push rcx
  push rdx
  mov edx,ecx
  call Lloc
  pop rdx
  push rax
  mov eax,edx
  mov edx,[rsp+8]
  call Lloc
  mov edx,eax
  pop rax
  pop rcx
  jmp Lmove
// Move rax to slot eax of type edx.
Lfrom_rax:
  call Lloc
  cmp eax,16
  jae 2f
  mov ecx,MovLoad
  lea esi,[rdx-124]
  cmp esi,1
  ja 1f
  mov ecx,MovqTo
1:
  mov edx,eax
  xor eax,eax
  jmp Lrm
2:
  mov ecx,MovStore
  xor edx,edx
  jmp Lrm
// Push type eax and move rax into it.
Lpush_rax:
  push rax
  push_type
  call Ltop
  pop rdx
  jmp Lfrom_rax

// Store (ebx = 1) or load (ebx = 0) window slots [ecx, eax).
Lstore_slots:
  push rbx
  mov ebx,1
  jmp 1f
Lspill:
  mov ecx,[rbp+WindowBase]
  jmp Lstore_slots
Lreload:
  mov ecx,[rbp+WindowBase]
Lload_slots:
  push rbx
  xor ebx,ebx
1:
  space
  push rdi
  push r9
  mov r9d,[rbp+WindowBase]
  cmp ecx,r9d
  cmovb ecx,r9d
  lea edi,[r9+Window]
  cmp eax,edi
  cmovb edi,eax
  mov r9d,ecx
2:
  cmp r9d,edi
  jae 5f
  mov edx,[r14+r9*4+VmSlots]
  cmp edx,V128
  je 7f
  mov ecx,MovLoad
  test ebx,ebx
  jz 6f
  mov ecx,MovStore
6:
  lea eax,[rdx-124]
  cmp eax,1
  ja 3f
  mov ecx,MovqLoad
  test ebx,ebx
  jz 3f
  mov ecx,MovqStore
3:
  mov edx,r9d
  sub edx,[rbp+WindowBase]
  add edx,8
  lea eax,[r9+16]
  call Lrm
  inc r9d
  jmp 2b
7:
  mov ecx,MovdquLoad
  test ebx,ebx
  jz 4f
  mov ecx,MovdquStore
4:
  mov edx,r9d
  sub edx,[rbp+WindowBase]
  add edx,8
  lea eax,[r9+16]
  call Lrm
  add r9d,2
  jmp 2b
5:
  pop r9
  pop rdi
  pop rbx
  ret

// Emit loads (ecx = MovLoad) or stores of the slots of types r9 that pass in
// registers, the first eight.
Lconvention:
  push rbx
  push rdi
  mov edi,ecx
  xor ebx,ebx
  mov r8,[r9]
  mov r9d,[r9+8]
1:
  test r9d,r9d
  jz 9f
  cmp ebx,Window
  jae 9f
  mov edx,[r8]
  add r8,4
  dec r9d
  cmp edx,V128
  je 3f
  mov ecx,edi
  lea eax,[rdx-124]
  cmp eax,1
  ja 2f
  mov ecx,MovqLoad
  cmp edi,MovLoad
  je 2f
  mov ecx,MovqStore
2:
  lea edx,[rbx+8]
  lea eax,[rbx+16]
  call Lrm
  inc ebx
  jmp 1b
3:
  mov ecx,MovdquLoad
  cmp edi,MovLoad
  je 4f
  mov ecx,MovdquStore
4:
  lea edx,[rbx+8]
  lea eax,[rbx+16]
  call Lrm
  add ebx,2
  jmp 1b
9:
  pop rdi
  pop rbx
  ret

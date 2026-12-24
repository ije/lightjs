#undef wd
// Templates take their operands in xmm0, xmm1 and xmm2, a shift count in ecx and
// an address in rdx. They leave xmm0 or rax. Lane operations use the operands in
// memory at rsi and the byte offset of the lane in rcx.
Lvector_push:
  mov eax,V128
  push_type
  call Ltop
  mov edx,V128
  call Lloc
  mov edx,eax
  xor eax,eax
  mov ecx,V128
  call Lmove
  jmp Lop
// Store window operands from slot r10 spanning edx bytes and point rsi past them.
Lvector_operands:
  push rdx
  shr edx,3
  lea eax,[r10+rdx]
  push rax
  mov ecx,r10d
  call Lstore_slots
  pop rax
  add eax,16
  mov ecx,LeaQ
  mov edx,6
  call Lrm
  pop rdx
  ret

Lsimd:
  call Lu32
  cmp eax,0x113
  ja Lbad
  mov ebx,eax
  cmp eax,11
  jbe Lvmemory
  lea ecx,[rax-84]
  cmp ecx,9
  jbe Lvmemory
  cmp eax,13
  ja Lvector_op
  lea rcx,[r12+16]
  cmp rcx,r13
  ja Lbad
  mov word ptr [r15],0xb848
  mov [r15+2],r12
  add r15,10
  add r12,16
  cmp ebx,13
  je 1f
  emit LTvconst,LTvconst_end
  jmp Lvector_push
1:
  mov ecx,16
2:
  cmp byte ptr [r12+rcx-17],32
  jae Lbad
  dec ecx
  jnz 2b
Lvector_op:
  lea r9,[rip+Lvector_table]
  lea r9,[r9+rbx*8]
  movzx ecx,byte ptr [r9]
  test ecx,ecx
  jz Lbad
  movzx eax,byte ptr [r9+1]
  mov edx,ecx
  shl edx,4
  cmp eax,V128
  je 1f
  sub edx,8
1:
  pop_type
  mov eax,V128
  dec ecx
  jnz 1b
  movzx ecx,byte ptr [r9+3]
  test ecx,ecx
  jz 1f
  call Lvector_operands
  emit LTvargs,LTvargs_end
  mov [r15-1],dl
  movzx ecx,byte ptr [r9+3]
  call Lvlane
  jmp Lvemit
1:
  // A template with the single instruction "op xmm0,xmm1" runs on the registers
  // of the operands. The result replaces the first one.
  movzx ebx,byte ptr [r9]
  cmp ebx,2
  jne 1f
  movzx edx,word ptr [r9+4]
  lea rsi,[rip+Lvector_code]
  add rsi,rdx
  movzx edx,word ptr [r9+6]
  add rdx,rsi
  xor ecx,ecx
  cmp byte ptr [rsi],0x66
  jne 7f
  mov ecx,P66
  inc rsi
7:
  lea rax,[rsi+3]
  cmp rax,rdx
  jne 1f
  cmp byte ptr [rsi+2],0xc1
  jne 1f
  movzx eax,byte ptr [rsi+1]
  lea edi,[rcx+rax+X0F]
  mov eax,r10d
  mov edx,V128
  call Lloc
  cmp eax,16
  jae 1f
  push rax
  lea eax,[r10+2]
  call Lloc
  call Lfold_get
  cmp eax,16
  jb 7f
  xor edx,edx
  mov ecx,MovdquLoad
  call Lrm
  xor eax,eax
7:
  pop rdx
  mov ecx,edi
  call Lrm
  mov eax,V128
  push_type
  jmp Lop
1:
  // Find the operands from the last to the first, then load them in order.
  mov edi,ebx
  movzx edx,byte ptr [r9+1]
2:
  dec edi
  lea eax,[r10+rdi*2]
  call Lloc
  call Lfold_get
  push rax
  mov edx,V128
  test edi,edi
  jnz 2b
3:
  pop rax
  mov edx,edi
  mov ecx,V128
  inc edi
  cmp edi,ebx
  jne 5f
  movzx ecx,byte ptr [r9+1]
  cmp ecx,126
  jb 5f
  // An integer to splat, or a shift count.
  mov ecx,MovqLoad
  cmp eax,16
  jae 4f
  mov ecx,MovqTo
4:
  cmp ebx,1
  je 6f
  mov ecx,0x8b
6:
  call Lrm
  jmp Lvemit
5:
  call Lmove
  cmp edi,ebx
  jb 3b
  jmp Lvemit
Lvlane:
  read(a)
  imul eax,ecx
  cmp eax,16
  jae Lbad
  mov byte ptr [r15],0xb9
  mov [r15+1],eax
  add r15,5
  ret
Lvmemory:
  call Lmemarg
  lea r9,[rip+Lvector_table]
  lea r9,[r9+rbx*8]
  movzx ecx,byte ptr [r9+1]
  cmp [rbp+MemAlign],ecx
  ja Lbad
  mov edx,8
  cmp byte ptr [r9],1
  je 1f
  mov eax,V128
  pop_type
  mov edx,24
1:
  mov eax,[rbp+MemType]
  pop_type
  movzx ecx,byte ptr [r9+1]
  mov r8d,1
  shl r8d,cl
  push rdx
  cmp byte ptr [r9+3],0
  jne 2f
  push rbx
  call Lplain_address
  pop rdi
  jnc 3f
2:
  pop rdx
  call Lvector_operands
  mov eax,[rbp+MemType]
  call Lemit_address
  cmp byte ptr [r9+3],0
  je Lvemit
  mov ecx,r8d
  call Lvlane
  jmp Lvemit
3:
  pop rdx
  mov ecx,edi
  mov edi,MovdquLoad
  mov eax,V128
  test ecx,ecx
  jz Lload_indexed
  mov edi,MovdquStore
  mov edx,V128
  lea eax,[r10+1]
  cmp ecx,11
  je 4f
  mov ecx,LeaQ
  mov edx,2
  mov eax,ebx
  call Lrm
  jmp Lvemit
4:
  call Lloc
  jmp Lstore_indexed
Lvemit:
  movzx edx,word ptr [r9+4]
  lea rsi,[rip+Lvector_code]
  add rsi,rdx
  mov rdi,r15
  movzx ecx,word ptr [r9+6]
  rep movsb
  mov r15,rdi
  movzx eax,byte ptr [r9+2]
  test eax,eax
  jz Lop
  cmp eax,V128
  je Lvector_push
  call Lpush_rax
  jmp Lop

LTvconst:
  movdqu xmm0,[rax]
LTvconst_end:
LTvargs:
  sub rsi,16
LTvargs_end:
size_is LTvargs,LTvargs_end,4

#include "wasm_simd_table_x64.inc"

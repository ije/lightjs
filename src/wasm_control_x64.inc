// Control frame: height, unreachable, opcode, pending branches, loop or if
// target, parameter vector and result vector. The outer frame is the function.
Lcontrol:
  reset_folds
  test eax,eax
  jnz 1f
  emit LTtrap,LTtrap_end
Ldead:
  mov r10d,[r11+FrameHeight]
  mov byte ptr [r11+FrameUnreachable],1
  jmp Lop
1:
  cmp eax,OpNop
  je Lop
  cmp eax,OpIf
  jbe Lblock
  cmp eax,OpElse
  je Lend
  cmp eax,OpThrow
  je Lthrow
  cmp eax,OpThrowRef
  je Lthrow_ref
  cmp eax,OpEnd
  jb Lbad
  je Lend
  jmp Lbranch

Lthrow_ref:
  mov eax,0x69
  pop_type
  xor ebx,ebx
  mov edx,8
  jmp Lemit_throw
Lthrow:
  call Lu32
  cmp eax,[r14+TagCount]
  jae Lbad
  lea ebx,[rax+1]
  mov r9,[r14+AtTags]
  mov r9,[r9+rax*8]
  call Lpop_types
  mov edx,[r9+12]
  shl edx,3
Lemit_throw:
  mov [rbp+MemImm],rbx
  mov eax,edx
  shr eax,3
  add eax,r10d
  call Lspill
  mov ebx,RtThrow
  call Lemit_runtime
  jmp Ldead

Lblock:
  reset_folds
  lea rbx,[r11+FrameSize]
  lea rcx,[r14+VmBlocksEnd]
  cmp rbx,rcx
  jae Llimit
  mov [rbx+FrameKind],rax
  pxor xmm0,xmm0
  movdqu [rbx+FrameJumps],xmm0
  movdqu [rbx+FrameParams],xmm0
  movdqu [rbx+FrameResult],xmm0
  cmp eax,OpIf
  jne 1f
  test dword ptr [rbp+Cond],FusedCond
  jnz 2f
  mov eax,127
  pop_type
  mov eax,r10d
  call Lslot
  call Ltest
2:
  mov ecx,[rbp+Cond]
  and ecx,15
  mov [rbp+Cond],ecx
  xor ecx,1
  add cl,0x80
  mov byte ptr [r15],0x0f
  mov [r15+1],cl
  mov dword ptr [r15+2],0
  add r15,6
  mov [rbx+FrameTarget],r15
1:
  read(a)
  cmp al,0x40
  je 4f
  cmp al,0x63
  jb 2f
  cmp al,0x7f
  ja 2f
  dec r12
  call Lnumeric
  mov [rbx+FrameSingleType],eax
  cmp eax,V128
  sete al
  movzx eax,al
  inc eax
  mov [rbx+FrameResult+12],eax
  lea rax,[rbx+FrameSingleType]
  mov [rbx+FrameResult],rax
  mov dword ptr [rbx+FrameResult+8],1
  jmp 4f
2:
  cmp al,0x40
  jb 3f
  cmp al,128
  jb Lbad
  mov r8d,33
  mov r9d,1
  call Lleb
3:
  mov ecx,[r14+Types]
  cmp rax,rcx
  jae Lbad
  mov rcx,[r14+AtTypeInfo]
  cmp byte ptr [rcx+rax*8],0x60
  jne Lbad
  shl eax,5
  movdqu xmm0,[r14+rax+VmTypes]
  movdqu xmm1,[r14+rax+VmTypes+16]
  movdqu [rbx+FrameParams],xmm0
  movdqu [rbx+FrameResult],xmm1
  lea r9,[rbx+FrameParams]
  call Lpop_types
4:
  mov r11,rbx
  mov [r11+FrameHeight],r10
  mov ax,[r14+InitCount]
  mov [r11+FrameInit],ax
  cmp byte ptr [r11+FrameKind],OpTryTable
  jne 5f
  mov byte ptr [r15],0xe9
  add r15,5
  push r15
  keep(G,H)
  mov rax,r11
  call Lcatch_table
  take(G,H)
  pop rcx
  patch_here
  jmp Lparams
5:
  cmp byte ptr [r11+FrameKind],OpLoop
  jne Lparams
  emit LTstop,LTstop_end
  mov [r11+FrameTarget],r15
  emit LTpoll,LTpoll_end
Lparams:
  lea r9,[r11+FrameParams]
  call Lpush_types
  jmp Lop

Lend:
  mov ebx,eax
  mov ecx,[r14+InitCount]
Lblock_reset_locals:
  cmp cx,[r11+FrameInit]
  je Lblock_locals_done
  dec ecx
  movzx eax,word ptr [r14+rcx*2+InitList]
  mov byte ptr [r14+rax+InitFlags],0
  jmp Lblock_reset_locals
Lblock_locals_done:
  mov [r14+InitCount],ecx
  cmp byte ptr [r11+FrameKind],OpTryTable
  jne 6f
  mov rcx,[r11+FrameTarget]
  mov [rcx+16],r15
6:
  lea r9,[r11+FrameResult]
  call Lpop_types
  cmp r10d,[r11+FrameHeight]
  jne Lbad
  cmp byte ptr [r11+FrameKind],OpIf
  jne 2f
  cmp ebx,OpElse
  jne 1f
  mov byte ptr [r11+FrameKind],OpElse
  mov byte ptr [r11+FrameUnreachable],0
  mov r8,r11
  call Lforward
  mov rax,r15
  sub rax,[r11+FrameTarget]
  mov rcx,[r11+FrameTarget]
  mov [rcx-4],eax
  jmp Lparams
1:
  mov r8,r9
  lea r9,[r11+FrameParams]
  call Lmatch_types
  mov r9,r8
  mov rcx,[r11+FrameTarget]
  patch_here
2:
  cmp ebx,OpElse
  je Lbad
  mov rcx,[r11+FrameJumps]
Lblock_patch_next:
  test rcx,rcx
  jz Lblock_patched
  mov rax,r15
  sub rax,rcx
  mov edx,[rcx-4]
  mov [rcx-4],eax
  test edx,edx
  jz Lblock_patched
  sub rcx,rdx
  jmp Lblock_patch_next
Lblock_patched:
  cmp byte ptr [r11+FrameKind],0
  je 5f
  sub r11,FrameSize
  call Lpush_types
  jmp Lop
5:
  // Slot types may be stale after unreachable code.
  call Lpush_types
  mov r10d,[r11+FrameHeight]
  mov ecx,[r9+12]
  mov eax,Window
  mov r8d,r10d
  call Largs
  emit LTreturn,LTreturn_end
  jmp Lbody_end

#include "wasm_branch_x64.inc"
#include "wasm_stack_x64.inc"

// Emit a runtime call with operands at slot r10, opcode ebx and immediate
// [rbp+MemImm]. The caller saves the window.
Lemit_runtime:
  call Llea_operands
  emit LTruntime,LTruntime_end
  mov [r15-17],ebx
  mov rax,[rbp+MemImm]
  mov [r15-11],rax
  ret
Llea_operands:
  lea eax,[r10+16]
  mov ecx,LeaQ
  mov edx,6
  jmp Lrm

// Move argument slots [r10, r10 + ecx) to the register convention for the
// first eax slots. Other slots go to memory at slot - r8d.
Largs:
  push rbx
  push rdi
  push r9
  mov r9d,eax
  mov ebx,r10d
  lea edi,[r10+rcx]
1:
  cmp ebx,edi
  jae 9f
  mov ecx,[r14+rbx*4+VmSlots]
  push rcx
  mov eax,ebx
  mov edx,ecx
  call Lloc
  pop rcx
  mov edx,ebx
  sub edx,r10d
  cmp edx,r9d
  jae 2f
  add edx,8
  jmp 3f
2:
  mov edx,ebx
  sub edx,r8d
  add edx,16
3:
  push rcx
  call Lmove
  pop rcx
  inc ebx
  cmp ecx,V128
  jne 1b
  inc ebx
  jmp 1b
9:
  pop r9
  pop rdi
  pop rbx
  ret

// Push results r9 of a call with operands at slot r10. They arrive in the
// register convention and move to their slots top first.
Lcall_results:
  mov ebx,r10d
  call Lpush_types
  mov edi,r10d
1:
  dec edi
  cmp edi,ebx
  jl 3f
  mov ecx,[r14+rdi*4+VmSlots]
  cmp ecx,V128
  jne 2f
  dec edi
2:
  push rcx
  mov eax,edi
  mov edx,ecx
  call Lloc
  mov edx,eax
  pop rcx
  mov eax,edi
  sub eax,ebx
  add eax,8
  cmp eax,16
  jb 4f
  lea eax,[rdi+16]
4:
  call Lmove
  jmp 1b
3:
  mov eax,ebx
  jmp Lreload

LTtable:
  mov rcx,[rdi+Patch32]
LTtable_d:
  cmp rax,[rcx]
  .byte 0x0f,0x83
  .long 0
LTtable_j:
  mov rcx,[rcx+TableData]
  mov rcx,[rcx+rax*8]
LTtable_end:
size_is LTtable_d,LTtable_end,17
size_is LTtable_j,LTtable_end,8
LTfunc:
  test rcx,rcx
  .byte 0x0f,0x84
  .long 0
LTfunc_j1:
  cmp [rcx],rdi
  .byte 0x0f,0x85
  .long 0
LTfunc_j2:
  mov eax,[rcx+8]
  mov rcx,[rdi+Module]
  cmp eax,[rcx+Imports]
  .byte 0x0f,0x82
  .long 0
LTfunc_j3:
  shl eax,FuncShift
LTfunc_end:
size_is LTfunc_j1,LTfunc_end,28
size_is LTfunc_j2,LTfunc_end,19
size_is LTfunc_j3,LTfunc_end,3
LTsig:
  lea rdx,[rcx+Patch32]
LTsig_d:
  cmp rdx,[rcx+rax+Patch32]
  .byte 0x0f,0x85
  .long 0
LTsig_j:
LTsig_end:
size_is LTsig_d,LTsig_end,14
LTtarget:
  movsxd rdx,dword ptr [rcx+rax+Patch32]
  add rdx,[rcx+rax+Patch32]
LTtarget_end:
LTcall_rdx:
  call rdx
  .byte 0xe9
  .long 0
LTcall_rdx_end:
LTtail:
  mov rsi,rbx
  pop rbx
LTtail_end:
LTjump_runtime:
  mov ecx,OpReturnCallIndirect
  movabs rax,Patch64
  jmp qword ptr [rbp+Runtime]
LTjump_runtime_end:
size_is LTjump_runtime,LTjump_runtime_end,18

Lcall:
  mov ebx,eax
  call Lu32
  cmp ebx,OpCallRef
  jae 1f
  test bl,1
  jz Ldirect
1:
  cmp eax,[r14+Types]
  jae Lbad
  mov rcx,[r14+AtTypeInfo]
  cmp byte ptr [rcx+rax*8],0x60
  jne Lbad
  // Function records have the first index of a type.
  mov rcx,[r14+AtTypeIds]
  mov edi,[rcx+rax*8+TypeFirst]
  cmp ebx,OpCallRef
  jb 2f
  lea ebx,[rbx*2-23]
  push rax
  lea eax,[rdi+1]
  shl eax,8
  jmp 3f
2:
  call Lu32
  cmp eax,[r14+Tables]
  jae Lbad
  lea edx,[rax+1]
  shl rdx,TypeBits
  or rdx,rdi
  push rdx
  call Lcheck_call_table
3:
  shl edi,5
  lea r9,[r14+rdi+VmTypes]
  pop_type
  call Lpop_types
  add r9,16
  pop rax
  mov [rbp+MemImm],rax
  cmp ebx,OpReturnCallIndirect
  jne Lindirect
  lea r8,[r14+VmBlocks+FrameResult]
  call Lmatch_types
  mov ecx,[r9-4]
  inc ecx
  xor eax,eax
  mov r8d,r10d
  call Largs
  emit LTtail,LTtail_end
  mov ebx,OpCallIndirect
  emit LTjump_runtime,LTjump_runtime_end
  mov rax,[rbp+MemImm]
  mov [r15-11],rax
  jmp Ldead

// A function of this instance with the exact type takes the register entry.
// Anything else goes through the runtime with the same results.
Lindirect:
  mov eax,r10d
  call Lspill
  push 0
  mov eax,[r9-4]
  add eax,r10d
  call Lslot
  mov rcx,[rbp+MemImm]
  shr rcx,TypeBits
  jz 4f
  mov ecx,0x8b
  cmp edx,126
  jne 5f
  or ecx,RexW
5:
  xor edx,edx
  call Lrm
  emit LTtable,LTtable_end
  mov rdi,[rbp+MemImm]
  shr rdi,TypeBits
  dec edi
  call Ltable_offset
  mov [r15-21],eax
  lea rcx,[r15-8]
  call Lslow_link
  jmp 6f
4:
  mov ecx,MovLoad
  mov edx,1
  call Lrm
6:
  emit LTfunc,LTfunc_end
  lea rcx,[r15-28]
  call Lslow_link
  lea rcx,[r15-19]
  call Lslow_link
  lea rcx,[r15-3]
  call Lslow_link
  mov rcx,[rbp+MemImm]
  shr rcx,TypeBits
  jz 7f
  emit LTsig,LTsig_end
  mov eax,[rbp+MemImm]
  and eax,TypeIndexMask
  shl eax,5
  add eax,VmTypes
  mov [r15-18],eax
  call Lfuncs_offset
  mov [r15-10],eax
  lea rcx,[r15]
  call Lslow_link
7:
  emit LTtarget,LTtarget_end
  call Lfuncs_offset
  add eax,FuncEntry
  mov [r15-4],eax
  add eax,FuncRegOffset-FuncEntry
  mov [r15-12],eax
  mov ecx,[r9-4]
  mov eax,Window
  xor r8d,r8d
  call Largs
  call Llea_operands
  emit LTcall_rdx,LTcall_rdx_end
  pop rcx
  mov rdx,r15
  call Lpatch_chain
  push r15
  mov eax,[r9-4]
  lea eax,[r10+rax+1]
  mov ecx,r10d
  call Lstore_slots
  mov ebx,OpCallIndirect
  call Lemit_runtime
  pop rcx
  patch_here
  call Lcall_results
  jmp Lop
// Set eax to the offset of the address of table edi. The tables follow the
// globals of the instance. Clobbers edi and flags.
Ltable_offset:
  shl edi,6
  mov eax,[r14+Globals]
  shl eax,GlobalShift
  lea eax,[rax+rdi+VmGlobals+TableInit]
  ret
// Link the slow path jump ending at rcx to the chain at [rsp + 8].
Lslow_link:
  xor eax,eax
  mov rdx,[rsp+8]
  test rdx,rdx
  jz 1f
  mov rax,rcx
  sub rax,rdx
1:
  mov [rcx-4],eax
  mov [rsp+8],rcx
  ret

Ldirect:
  cmp eax,[r14+Funcs]
  jae Lbad
  shl eax,FuncShift
  mov r9,[r14+AtFuncs]
  add r9,rax
  push r9
  mov r9,[r9+FuncType]
  call Lpop_types
  add r9,16
  cmp ebx,OpReturnCall
  je Ltail_direct
  call Lfunc_index
  cmp edx,[r14+Imports]
  jb 2f
  mov eax,r10d
  push rcx
  call Lspill
  pop rcx
  mov eax,Window
  xor r8d,r8d
  call Largs
  call Llea_operands
  pop rdx
  mov byte ptr [r15],0xe8
  inc r15
  mov rax,[rdx+FuncEntry]
  test rax,rax
  jz 1f
  movsxd rcx,dword ptr [rdx+FuncRegOffset]
  add rax,rcx
3:
  sub rax,r15
  sub rax,4
  mov [r15],eax
  add r15,4
4:
  call Lcall_results
  jmp Lop
1:
  lea rsi,[rdx+FuncCalls]
  call Llink
  jmp 4b
2:
  lea eax,[r10+rcx]
  call Lspill
  call Llea_operands
  pop rdx
  mov byte ptr [r15],0xe8
  inc r15
  mov rax,[rdx+FuncEntry]
  jmp 3b

// Set rax to the offset of the function records in the module.
Lfuncs_offset:
  mov rax,[r14+AtFuncs]
  sub rax,r14
  ret

// Index edx and parameter slots ecx of the callee record at [rsp + 8].
Lfunc_index:
  mov rdx,[rsp+8]
  sub rdx,[r14+AtFuncs]
  shr edx,FuncShift
  mov ecx,[r9-4]
  ret
Ltail_direct:
  lea r8,[r14+VmBlocks+FrameResult]
  call Lmatch_types
  call Lfunc_index
  mov r8d,r10d
  cmp edx,[r14+Imports]
  jb 2f
  mov eax,Window
  call Largs
  pop rdx
  mov byte ptr [r15],0xe9
  inc r15
  mov rax,[rdx+FuncEntry]
  test rax,rax
  jz 1f
  mov rax,[rdx+FuncTailEntry]
3:
  sub rax,r15
  sub rax,4
  mov [r15],eax
  add r15,4
  jmp Ldead
1:
  lea rsi,[rdx+FuncTails]
  call Llink
  jmp Ldead
2:
  xor eax,eax
  call Largs
  emit LTtail,LTtail_end
  pop rdx
  mov byte ptr [r15],0xe9
  inc r15
  mov rax,[rdx+FuncEntry]
  jmp 3b

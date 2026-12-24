.set MemIndex, -56
.set MemType, -60
.set MemAlign, -64
.set MemImm, -72

// Decode a memarg. Bit 6 introduces an explicit memory index.
Lmemarg:
  call Lu32
  mov edi,eax
  and edi,-65
  mov [rbp+MemAlign],edi
  test al,64
  mov eax,0
  jz 1f
  call Lu32
1:
  call Lselect_memory
  call Lu64
  mov [rbp+MemImm],rax
  cmp dword ptr [rbp+MemType],126
  je 2f
  shr rax,32
  jnz Lbad
2:
  ret
Lmemory_index:
  call Lu32
Lselect_memory:
  cmp eax,[r14+HasMemory]
  jae Lbad
  mov [rbp+MemIndex],eax
  shl eax,6
  mov ecx,127
  sub ecx,[r14+rax+MemSpecs+Memory64]
  mov [rbp+MemType],ecx
  ret

Lmemory_size:
  mov ebx,eax
  call Lmemory_index
  cmp ebx,OpMemorySize
  jne 1f
  emit LTpages,LTpages_end
  mov eax,[rbp+MemIndex]
  lea eax,[rax*8+MemStates]
  mov [r15-7],eax
  mov eax,[rbp+MemType]
  call Lpush_rax
  jmp Lop
1:
  mov eax,ecx
  mov qword ptr [rbp+MemImm],0
  pop_type
  mov edi,8
  jmp Lhelper

Lbulk:
  call Lu32
  cmp eax,12
  jb 2f
  cmp eax,17
  ja Lbad
  add eax,MiscBase
  jmp Lreference
2:
  cmp eax,8
  jae 1f
  add eax,128
  jmp Lnumeric_op
1:
  sub eax,8
  cmp eax,3
  ja Lbad
  lea ebx,[rax+RtMemoryInit]
  mov qword ptr [rbp+MemImm],0
  cmp ebx,RtDataDrop
  ja 1f
  call Lu32
  lea rcx,[rax+1]
  cmp ecx,[r14+DataCount]
  jae Lbad
  test ecx,ecx
  jz Lbad
  mov [rbp+MemImm],rax
  cmp ebx,RtDataDrop
  jne 1f
  mov dword ptr [rbp+MemIndex],0
  xor edi,edi
  xor eax,eax
  jmp Lhelper
1:
  call Lmemory_index
  mov edx,127
  mov eax,127
  cmp ebx,RtMemoryInit
  je 2f
  mov eax,ecx
  cmp ebx,RtMemoryFill
  je 2f
  call Lu32
  cmp eax,[r14+HasMemory]
  jae Lbad
  mov [rbp+MemImm],rax
  shl eax,6
  mov edx,127
  sub edx,[r14+rax+MemSpecs+Memory64]
  mov eax,[rbp+MemType]
  or eax,edx
2:
  pop_type
  mov eax,edx
  pop_type
  mov eax,[rbp+MemType]
  pop_type
  mov edi,24
  xor eax,eax
  jmp Lhelper

Latomic:
  call Lu32
  cmp eax,3
  jb Lwait
  jne 1f
  read(a)
  test eax,eax
  jnz Lbad
  emit LTfence,LTfence_end
  jmp Lop
1:
  sub eax,16
  cmp eax,62
  ja Lbad
  add eax,23
  jmp Lmemop
Lwait:
  lea ebx,[rax+RtAtomicNotify]
  call Lmemarg
  xor ecx,ecx
  cmp ebx,RtAtomicWait64
  sete cl
  add ecx,2
  cmp ecx,[rbp+MemAlign]
  jne Lbad
  mov edi,16
  mov eax,126
  cmp ebx,RtAtomicNotify
  je 1f
  pop_type
  mov edi,24
1:
  cmp ebx,RtAtomicWait64
  je 2f
  inc eax
2:
  pop_type
  mov eax,[rbp+MemType]
  pop_type
  mov eax,127
Lhelper:
  push rax
  mov eax,edi
  shr eax,3
  add eax,r10d
  call Lspill
  mov edx,[rbp+MemIndex]
  shl edx,RtMemoryShift
  or ebx,edx
  call Lemit_runtime
  pop rax
  test eax,eax
  jz 1f
  push_type
1:
  mov eax,r10d
  call Lreload
  jmp Lop
LTpages:
  mov rcx,[rdi+Patch32]
  mov eax,[rcx+Pages]
LTpages_end:
size_is LTpages,LTpages_end,10
LTfence:
  mfence
LTfence_end:

LTbase:
  mov rcx,[rdi+Patch32]
LTbase_m:
  mov edx,[rcx+Pages]
  shl rdx,16
  lea rsi,[rax+Patch32]
LTbase_e:
  cmp rsi,rdx
  .byte 0x76,3
  jmp qword ptr [rbp+TrapAt]
LTbase_end:
size_is LTbase_m,LTbase_end,22
size_is LTbase_e,LTbase_end,8

Laccess:
  sub eax,40
Lmemop:
  mov ebx,eax
  call Lmemarg
  lea r9,[rip+Lmemops]
  lea r9,[r9+rbx*8]
  movzx ecx,byte ptr [r9]
  cmp [rbp+MemAlign],ecx
  ja Lbad
  je 1f
  cmp ebx,23
  jae Lbad
1:
  movzx eax,byte ptr [r9+1]
  movzx edx,byte ptr [r9+2]
  cmp edx,24
  jne 2f
  pop_type
2:
  cmp edx,8
  je 3f
  pop_type
3:
  mov eax,[rbp+MemType]
  pop_type
  movzx ecx,byte ptr [r9]
  mov r8d,1
  shl r8d,cl
  cmp ebx,23
  jae Lmem_template
  push rbx
  call Lplain_address
  pop rax
  cmovc ebx,eax
  jc Lmem_template
  lea rcx,[rip+Lmem_forms]
  mov edi,[rcx+rax*4]
  movzx eax,byte ptr [r9+3]
  test eax,eax
  jnz Lload_indexed
  lea eax,[r10+1]
  call Lslot
  jmp Lstore_indexed

// Plain accesses of 32-bit memories address [record + MemBytes + offset].
// Check r8d bytes at the index in slot r10 and return their location in ebx.
// Set the carry flag for other memories and large offsets. Keeps r8 and r9.
Lplain_address:
  cmp dword ptr [rbp+MemType],127
  jne 1f
  cmp qword ptr [rbp+MemImm],0x1fff0000
  jae 1f
  mov eax,r10d
  mov edx,127
  call Lloc
  mov ecx,0x8b
  xor edx,edx
  call Lrm
  emit LTbase,LTbase_end
  mov eax,[rbp+MemIndex]
  lea eax,[rax*8+MemStates]
  mov [r15-26],eax
  mov rax,[rbp+MemImm]
  lea ebx,[rax+MemBytes+AtIndex]
  mov byte ptr [rbp+IndexScale],1
  add eax,r8d
  mov [r15-12],eax
  clc
  ret
1:
  stc
  ret

// Load type eax with form edi from location ebx and push it.
Lload_indexed:
  push rax
  push_type
  call Ltop
  mov edx,[rsp]
  call Lloc
  mov ecx,edi
  mov edx,eax
  cmp eax,16
  jb 4f
  xor edx,edx
4:
  push rax
  mov eax,ebx
  call Lrm
  pop rax
  pop rdx
  cmp eax,16
  jb Lop
  mov ecx,MovdquStore
  cmp edx,V128
  je 6f
  mov ecx,MovStore
  sub edx,124
  cmp edx,1
  ja 6f
  mov ecx,MovqStore
6:
  xor edx,edx
  call Lrm
  jmp Lop
// Store location eax of type edx with form edi to location ebx.
Lstore_indexed:
  cmp eax,16
  jb 7f
  mov ecx,MovdquLoad
  sub edx,V128
  je 8f
  mov ecx,MovqLoad
  cmp edx,2
  mov edx,0
  jbe 8f
  mov ecx,MovLoad
  mov edx,2
8:
  push rdx
  call Lrm
  pop rax
7:
  mov edx,eax
  mov eax,ebx
  mov ecx,edi
  call Lrm
  jmp Lop
Lmem_template:
  movzx edx,byte ptr [r9+2]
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
  movzx edx,byte ptr [r9+2]
  mov eax,[rbp+MemType]
  call Lemit_address
  cmp ebx,23
  jb 5f
  dec r8d
  jz 5f
  emit LTaligned,LTaligned_end
  mov [r15-6],r8b
5:
  movzx edx,word ptr [r9+4]
  lea rsi,[rip+LTmem]
  add rsi,rdx
  mov rdi,r15
  movzx ecx,word ptr [r9+6]
  rep movsb
  mov r15,rdi
  movzx eax,byte ptr [r9+3]
  test eax,eax
  jz Lop
  call Lpush_rax
  jmp Lop

// Operands start at rsi - edx. Leave the address in rdx.
Lemit_address:
  emit LTaddress,LTaddress_end
  mov [r15-21],dl
  mov ecx,[rbp+MemIndex]
  lea ecx,[rcx*8+MemStates]
  mov [r15-17],ecx
  mov rcx,[rbp+MemImm]
  mov [r15-11],rcx
  cmp eax,126
  je 4f
  // Drop REX.W for the address load in a 32-bit memory.
  mov byte ptr [r15-3],0x40
4:
  emit LTbounds,LTwidth
  mov [r15-1],r8b
  emit LTwidth,LTbounds_end
  ret

LTaddress:
  sub rsi,0x7f
  mov rdx,[rdi+Patch32]
  movabs rcx,Patch64
  mov rax,[rsi]
LTaddress_end:
size_is LTaddress,LTaddress_end,24
LTbounds:
  add rax,rcx
  jc 1f
  mov ecx,[rdx+Pages]
  shl rcx,16
  sub rcx,rax
  jb 1f
  cmp rcx,8
LTwidth:
  jae 2f
1:
  jmp qword ptr [rbp+TrapAt]
2:
  add rax,[rdx+Memory]
  mov rdx,rax
LTbounds_end:
LTaligned:
  test dl,7
  jz 1f
  jmp qword ptr [rbp+TrapAt]
1:
LTaligned_end:
Lmem_forms:
  .long 0x8b,0x8b|RexW,0x6e|X0F|P66,0x7e|X0F|PF3
  .long 0xbe|X0F,0xb6|X0F,0xbf|X0F,0xb7|X0F
  .long 0xbe|X0F|RexW,0xb6|X0F,0xbf|X0F|RexW,0xb7|X0F,0x63|RexW,0x8b
  .long 0x89,0x89|RexW,0x7e|X0F|P66,0xd6|X0F|P66
  .long 0x88,0x89|P66,0x88,0x89|P66,0x89

// Each entry gives the alignment, operand type, stack bytes, result and code.
.macro access id,align,type,n,out
  .byte \align,\type,\n,\out
  .short LTmem\id-LTmem,LTend\id-LTmem\id
.endm
.macro widths op,n,returns=1
  access \op\()32,2,127,\n,127*\returns
  access \op\()64,3,126,\n,126*\returns
  access \op\()8,0,127,\n,127*\returns
  access \op\()16,1,127,\n,127*\returns
  access \op\()8,0,126,\n,126*\returns
  access \op\()16,1,126,\n,126*\returns
  access \op\()32,2,126,\n,126*\returns
.endm
Lmemops:
  access load32,2,0,8,127
  access load64,3,0,8,126
  access load32,2,0,8,125
  access load64,3,0,8,124
  access s8w,0,0,8,127
  access load8,0,0,8,127
  access s16w,1,0,8,127
  access load16,1,0,8,127
  access s8q,0,0,8,126
  access load8,0,0,8,126
  access s16q,1,0,8,126
  access load16,1,0,8,126
  access s32q,2,0,8,126
  access load32,2,0,8,126
  access put32,2,127,16,0
  access put64,3,126,16,0
  access put32,2,125,16,0
  access put64,3,124,16,0
  access put8,0,127,16,0
  access put16,1,127,16,0
  access put8,0,126,16,0
  access put16,1,126,16,0
  access put32,2,126,16,0
  widths load,8
  widths store,16,0
  widths add,16
  widths sub,16
  widths and,16
  widths or,16
  widths xor,16
  widths xchg,16
  widths cas,24
LTmem:
.macro load id,op,dst,size
LTmem\id:
  \op \dst,\size ptr [rdx]
LTend\id:
.endm
load load8,movzx,eax,byte
load load16,movzx,eax,word
load load32,mov,eax,dword
load load64,mov,rax,qword
load s8w,movsx,eax,byte
load s16w,movsx,eax,word
load s8q,movsx,rax,byte
load s16q,movsx,rax,word
load s32q,movsxd,rax,dword

.macro logic op,n,reg,tmp
LTmem\op\n:
  mov \reg,[rdx]
1:
  mov \tmp,\reg
  \op \tmp,[rsi+8]
  lock cmpxchg [rdx],\tmp
  jne 1b
  extend \n,\reg
LTend\op\n:
.endm
.macro extend n,reg
  .if \n < 32
    movzx eax,\reg
  .endif
.endm
.macro stores n,reg,tmp
LTmemput\n:
  mov \reg,[rsi+8]
  mov [rdx],\reg
LTendput\n:
LTmemstore\n:
LTmemxchg\n:
  mov \reg,[rsi+8]
  xchg [rdx],\reg
LTendstore\n:
  extend \n,\reg
LTendxchg\n:
LTmemadd\n:
  mov \reg,[rsi+8]
  lock xadd [rdx],\reg
  extend \n,\reg
LTendadd\n:
LTmemsub\n:
  mov \reg,[rsi+8]
  neg \reg
  lock xadd [rdx],\reg
  extend \n,\reg
LTendsub\n:
LTmemcas\n:
  mov \reg,[rsi+8]
  mov \tmp,[rsi+16]
  lock cmpxchg [rdx],\tmp
  extend \n,\reg
LTendcas\n:
  logic and,\n,\reg,\tmp
  logic or,\n,\reg,\tmp
  logic xor,\n,\reg,\tmp
.endm
stores 8,al,cl
stores 16,ax,cx
stores 32,eax,ecx
stores 64,rax,rcx

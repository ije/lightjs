// Numeric operations. Kinds: 0 template on memory operands, 1 integer ALU,
// 2 shift, 3 integer compare, 4 float arithmetic, 5 float compare, 6 float
// square root or rounding, 7 conversion, 8 reinterpretation.
Lbinary:
  cmp eax,OpI64Extend32S
  ja Lbad
  sub eax,69
Lnumeric_op:
  lea r9,[rip+Loperations]
  lea r9,[r9+rax*8]
  movzx eax,byte ptr [r9]
  pop_type
  cmp byte ptr [r9+2],1
  je Lnumeric_popped
  pop_type
Lnumeric_popped:
  movzx eax,byte ptr [r9+3]
  movzx edi,byte ptr [r9+7]
  movzx ebx,byte ptr [r9]
  xor r8d,r8d
  cmp ebx,126
  je 2f
  cmp ebx,124
  jne 3f
2:
  mov r8d,RexW
3:
  dec eax
  cmp eax,7
  ja Ltemplate_op
  lea rcx,[rip+Lkinds]
  movsxd rax,dword ptr [rcx+rax*4]
  add rax,rcx
  jmp rax
Lkinds:
  .long Lalu-Lkinds,Lshift-Lkinds,Licompare-Lkinds,Lfloat-Lkinds
  .long Lfcompare-Lkinds,Lfunary-Lkinds,Lconvert-Lkinds,Lbits-Lkinds

// ebx input type, edi parameter, r8d REX.W for 64-bit integers.
Lalu:
  cmp edi,0xaf
  jne 1f
  or edi,X0F
1:
  or edi,r8d
  lea eax,[r10+1]
  call Lslot
  push rax
  mov eax,ebx
  push_type
  call Ltop
  call Lslot
  pop rbx
  cmp eax,16
  jae 2f
  push rax
  mov eax,ebx
  call Lfold
  pop rax
  jne 2f
  // Immediate forms: group 0x81 by opcode / 8, or imul r, r/m, imm32.
  mov ecx,edi
  and ecx,~0xff
  push rdx
  movzx edx,dil
  cmp edx,0xaf
  je 3f
  shr edx,3
  or ecx,0x81
  jmp 4f
3:
  and ecx,~X0F
  or ecx,0x69
  mov edx,eax
4:
  call Lrm
  pop rdx
  call Limm32
  jmp Lop
2:
  xchg eax,ebx
  call Lfold_get
  xchg eax,ebx
  mov ecx,edi
  call Lalu_op
  jmp Lop
// Emit form ecx with destination eax and source ebx, through rax when the
// destination is in memory.
Lalu_op:
  cmp eax,16
  jae 1f
  mov edx,eax
  mov eax,ebx
  jmp Lrm
1:
  push rax
  push rcx
  mov ecx,MovLoad
  xor edx,edx
  call Lrm
  pop rcx
  mov eax,ebx
  xor edx,edx
  call Lrm
  pop rax
  mov ecx,MovStore
  xor edx,edx
  jmp Lrm
// The same with xmm0 for floats.
Lfloat_op:
  cmp eax,16
  jae 1f
  mov edx,eax
  mov eax,ebx
  jmp Lrm
1:
  push rax
  push rcx
  mov ecx,MovqLoad
  xor edx,edx
  call Lrm
  pop rcx
  mov eax,ebx
  xor edx,edx
  call Lrm
  pop rax
  mov ecx,MovqStore
  xor edx,edx
  jmp Lrm

Lshift:
  lea eax,[r10+1]
  call Lslot
  call Lfold
  jne 1f
  push rdx
  mov eax,ebx
  push_type
  call Ltop
  call Lslot
  pop rdx
  shl edx,24
  lea ecx,[r8+rdx+0xc1+Imm8]
  mov edx,edi
  call Lrm
  jmp Lop
1:
  mov ecx,0x8b
  mov edx,1
  call Lrm
  mov eax,ebx
  push_type
  call Ltop
  call Lslot
  lea ecx,[r8+0xd3]
  mov edx,edi
  call Lrm
  jmp Lop

Licompare:
  lea ecx,[r8+0x85]
  mov eax,r10d
  call Lslot
  test edi,16
  jz 1f
  call Lfold_get
  mov edx,eax
  cmp eax,16
  jb 3f
  lea ecx,[r8+0x83+Imm8]
  mov edx,7
  jmp 3f
1:
  mov ebx,eax
  lea eax,[r10+1]
  call Lslot
  call Lfold
  jne 5f
  lea ecx,[r8+0x81]
  mov eax,ebx
  call Lfold_get
  push rdx
  mov edx,7
  call Lrm
  pop rdx
  call Limm32
  jmp 6f
5:
  call Lfold_get
  xchg eax,ebx
  call Lfold_get
  xchg eax,ebx
  lea ecx,[r8+0x3b]
  cmp ebx,16
  jb 2f
  lea ecx,[r8+0x39]
  cmp eax,16
  jb 4f
  push rax
  mov ecx,MovLoad
  xor edx,edx
  mov eax,ebx
  call Lrm
  pop rax
  lea ecx,[r8+0x3b]
  xor ebx,ebx
2:
  mov edx,ebx
  jmp 3f
4:
  mov edx,eax
  mov eax,ebx
3:
  call Lrm
6:
  mov ecx,edi
  and ecx,15
  jmp Lflags

// Fuse the condition ecx into a following br_if or if, or produce an i32.
Lflags:
  cmp r12,r13
  jae 1f
  movzx eax,byte ptr [r12]
  cmp eax,OpBrIf
  je 2f
  cmp eax,OpIf
  jne 1f
2:
  inc r12
  or ecx,FusedCond
  mov [rbp+Cond],ecx
  cmp eax,OpIf
  je Lblock
  jmp Lbranch
1:
  mov byte ptr [r15],0x0f
  add cl,0x90
  mov [r15+1],cl
  mov dword ptr [r15+2],0xc0b60fc0
  add r15,6
Lbool:
  mov eax,127
  call Lpush_rax
  jmp Lop

Lfloat:
  or edi,X0F|PF2
  cmp ebx,125
  jne 1f
  xor edi,(PF2^PF3)
1:
  lea eax,[r10+1]
  call Lslot
  push rax
  mov eax,ebx
  push_type
  call Ltop
  call Lslot
  pop rbx
  xchg eax,ebx
  call Lfold_get
  xchg eax,ebx
  mov ecx,edi
  call Lfloat_op
  jmp Lop

Lfunary:
  mov eax,r10d
  call Lslot
  mov ecx,0x51|X0F|PF3
  cmp edi,0x51
  je 1f
  shl edi,24
  lea ecx,[rdi+0x0a+X3A+P66+Imm8]
1:
  cmp ebx,124
  jne 2f
  xor ecx,PF2^PF3
  cmp edi,0x51
  je 2f
  xor ecx,PF2^PF3^1
2:
  push rbx
  mov ebx,eax
  call Lfloat_op
  pop rax
  push_type
  jmp Lop

LTfeq:
  sete al
  setnp cl
  and al,cl
  movzx eax,al
LTfne:
size_is LTfeq,LTfne,11
  setne al
  setp cl
  or al,cl
  movzx eax,al

Lfcompare:
  mov ecx,0x2e|X0F
  cmp ebx,124
  jne 2f
  or ecx,P66
2:
  push rcx
  mov eax,r10d
  call Lslot
  mov ebx,eax
  lea eax,[r10+1]
  call Lslot
  pop rcx
  test edi,32
  jz 1f
  xchg eax,ebx
1:
  cmp ebx,16
  jb 3f
  push rax
  push rcx
  mov ecx,MovqLoad
  xor edx,edx
  mov eax,ebx
  call Lrm
  pop rcx
  pop rax
  xor ebx,ebx
3:
  mov edx,ebx
  call Lrm
  mov ecx,edi
  and ecx,31
  test ecx,16
  jz Lflags
  lea rsi,[rip+LTfeq]
  test ecx,1
  jz 4f
  lea rsi,[rip+LTfne]
4:
  mov ecx,11
  mov rdi,r15
  rep movsb
  mov r15,rdi
  jmp Lbool

// Conversions keep the slot and change the register file.
Lconvert:
  cmp edi,10
  jae Lconvert_u64
  lea rax,[rip+Lconversions]
  mov edi,[rax+rdi*4]
  mov eax,r10d
  mov edx,ebx
  call Lloc
  push rax
  movzx eax,byte ptr [r9+1]
  push_type
  call Ltop
  movzx edx,byte ptr [r9+1]
  call Lloc
  pop rbx
  cmp byte ptr [r9+1],125
  ja 3f
  // Unsigned i32 sources convert from rax as i64. Clearing the destination
  // removes the dependency on its old value.
  test edi,0x80
  jz 4f
  and edi,~0x80
  push rax
  mov ecx,0x8b
  mov eax,ebx
  xor edx,edx
  call Lrm
  pop rax
  xor ebx,ebx
4:
  xor edx,edx
  cmp eax,16
  cmovb edx,eax
  cmp byte ptr [r9],125
  ja 5f
  cmp edx,ebx
  je 3f
5:
  push rax
  mov eax,edx
  mov ecx,0x57|X0F
  call Lrm
  pop rax
3:
  mov ecx,edi
  cmp eax,16
  jae 2f
  call Lalu_op
  jmp Lop
2:
  push rax
  mov eax,ebx
  xor edx,edx
  call Lrm
  pop rax
  xor edx,edx
  mov ecx,MovStore
  movzx esi,byte ptr [r9+1]
  sub esi,124
  cmp esi,1
  ja 1f
  mov ecx,MovqStore
1:
  call Lrm
  jmp Lop
// Unsigned i64 to float goes through rax and xmm0.
Lconvert_u64:
  mov eax,r10d
  call Lslot
  mov ecx,MovLoad
  xor edx,edx
  call Lrm
  mov ebx,edi
  emit LTu64,LTu64_end
  cmp ebx,10
  jne 1f
  // The f32 form: cvtsi2ss and addss.
  mov byte ptr [r15-28],0xf3
  mov byte ptr [r15-9],0xf3
  mov byte ptr [r15-4],0xf3
1:
  movzx eax,byte ptr [r9+1]
  push_type
  call Ltop
  movzx edx,byte ptr [r9+1]
  push rdx
  call Lloc
  mov edx,eax
  xor eax,eax
  pop rcx
  call Lmove
  jmp Lop
LTu64:
  xorps xmm0,xmm0
  test rax,rax
  .byte 0x78,7
LTu64_a:
  cvtsi2sd xmm0,rax
  .byte 0xeb,21
  mov rcx,rax
  shr rax,1
  and ecx,1
  or rax,rcx
LTu64_b:
  cvtsi2sd xmm0,rax
  addsd xmm0,xmm0
LTu64_end:
size_is LTu64_a,LTu64_end,28
size_is LTu64_b,LTu64_end,9
Lconversions:
  .long 0x63|RexW,0x8b,0x2a|X0F|PF3,0x2a|X0F|PF3|RexW
  .long 0x5a|X0F|PF2,0x2a|X0F|PF2,0x2a|X0F|PF2|RexW,0x5a|X0F|PF3
  .long 0x2a|X0F|PF3|RexW|0x80,0x2a|X0F|PF2|RexW|0x80

// Reinterpretations move bits between register files. An i32 from memory
// is zero-extended like every i32.
Lbits:
  mov qword ptr [rbp+GetEnd],0
  mov eax,r10d
  mov edx,ebx
  call Lloc
  push rax
  movzx eax,byte ptr [r9+1]
  push_type
  call Ltop
  movzx edx,byte ptr [r9+1]
  call Lloc
  pop rdx
  cmp ebx,125
  ja 5f
  // float to integer
  lea ecx,[r8+0x7e+X0F+P66]
  cmp edx,16
  jae 2f
  cmp eax,16
  jb 1f
  push rax
  xor eax,eax
  call Lrm
  pop rax
  mov ecx,MovStore
  xor edx,edx
1:
  call Lrm
  jmp Lop
2:
  lea ecx,[r8+0x8b]
  cmp eax,16
  jae 3f
  xchg eax,edx
  jmp 1b
3:
  test r8d,r8d
  jnz Lop
  push rax
  mov ecx,0x8b
  xor edx,edx
  call Lrm
  pop rax
  mov ecx,MovStore
  xor edx,edx
  jmp 1b
5:
  // integer to float
  lea ecx,[r8+0x6e+X0F+P66]
  cmp eax,16
  jb 6f
  cmp edx,16
  jae Lop
  mov ecx,MovStore
  jmp 1b
6:
  xchg eax,edx
  jmp 1b

#include "wasm_numeric_templates_x64.inc"

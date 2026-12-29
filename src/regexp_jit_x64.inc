// x64 output of the regexp compiler. Branches and addresses end in a 32-bit
// displacement. Input registers are those of the ARM64 file.

// Append the bytes of up to 32 bytes of instructions. CLOBBERS v0, v1.
.macro rxo_end_long
999:
  movdqu xmm0,[rip+998b]
  movdqu xmm1,[rip+998b+16]
  movdqu [J],xmm0
  movdqu [J+16],xmm1
.att_syntax
  addq $(999b-998b),%r14
.intel_syntax noprefix
.endm
// Append the bytes of up to 16 bytes of instructions. CLOBBERS v0.
.macro rxo_code
  jmp 999f
998:
.endm
.macro rxo_end
999:
  movdqu xmm0,[rip+998b]
  movdqu [J],xmm0
.att_syntax
  addq $(999b-998b),%r14
.intel_syntax noprefix
.endm

Lrxo_patch:
  sub B,A
  mov [A-4],esi
  ret
Lrxo_branch:
  cmp C,RXC_ALWAYS
  je 1f
  mov byte ptr [J],0x0f
  or dl,0x80
  mov [J+1],dl
  add J,6
  ret
1:
  mov byte ptr [J],0xe9
  add J,5
  ret
Lrxo_address:
  rxo_code
  lea rdi,[rip]
  rxo_end
  ret

Lrxo_imm:
  mov C,A
  shr C,3
  and al,7
  or al,0xb8
  mov D,B
  shr D,32
  jnz 1f
  or dl,0x40
  mov [J],dl
  mov [J+1],al
  mov [J+2],esi
  add J,6
  ret
1:
  or dl,0x48
  mov [J],dl
  mov [J+1],al
  mov [J+2],B
  add J,10
  ret

Lrxo_store:
  mov D,0x89
  jmp 1f
Lrxo_load_slot:
  mov D,0x8b
1:
  // REX, opcode and an operand [K+disp32]
  mov C,A
  shr C,3
  shl C,2
  or dl,0x49
  mov [J],dl
  mov [J+1],cl
  and al,7
  shl al,3
  or al,0x85
  mov [J+2],al
  mov [J+3],esi
  add J,7
  ret
// In: A, B = registers, C = frame offset of the first one. Clobbers: D, T
Lrxo_store_pair:
  mov T,B
  mov B,C
  call Lrxo_store
  mov A,T
  add B,8
  jmp Lrxo_store
Lrxo_load_pair:
  mov T,B
  mov B,C
  call Lrxo_load_slot
  mov A,T
  add B,8
  jmp Lrxo_load_slot
Lrxo_zero:
  mov word ptr [J],0xc749
  mov byte ptr [J+2],0x85
  mov [J+3],esi
  mov dword ptr [J+7],0
  add J,11
  ret
Lrxo_restore:
  rxo_code
  mov [P],E
  mov [P+8],F
  rxo_end
  ret
Lrxo_cmp:
  mov C,B
  shr C,3
  shl C,2
  mov D,A
  shr D,3
  or C,D
  or dl,0x48
  mov [J],dl
  mov byte ptr [J+1],0x39
  and al,7
  and sil,7
  shl sil,3
  or al,sil
  or al,0xc0
  mov [J+2],al
  add J,3
  ret
// Compare the end of a copy of the text from C to D with that of the input.
Lrxo_behind:
  rxo_code
  mov rdi,rcx
  sub rdi,rdx
  add rdi,P
  cmp rdi,R
  rxo_end
  ret
// Compare the text from C to D with the input, which has room for it. The last
// comparison is equal if all units are.
Lrxo_copy:
  rxo_code
1:
  cmp rdx,rcx
  jae 2f
  movzx eax,word ptr [rdx]
  add rdx,2
  add P,2
  cmp ax,[P-2]
  je 1b
2:
  rxo_end_long
  ret
Lrxo_push:
  xchg A,B
  mov cl,0x50
  jmp 1f
Lrxo_pop:
  mov cl,0x58
1:
  mov C,A
  call 2f
  mov C,B
2:
  mov T,C
  shr T,3
  or dil,0x40
  mov [J],dil
  and dl,7
  or dl,cl
  mov [J+1],dl
  add J,2
  ret
Lrxo_compare:
  mov D,A
  shr D,3
  or cl,0x48
  mov [J],cl
  and al,7
  or al,0xf8
  mov [J+2],al
  cmp B,127
  ja 1f
  mov byte ptr [J+1],0x83
  mov [J+3],sil
  add J,4
  ret
1:
  mov byte ptr [J+1],0x81
  mov [J+3],esi
  add J,7
  ret
// lea A,[B+C]
Lrxo_add:
  mov D,A
  shr D,3
  shl D,2
  mov T,B
  shr T,3
  or D,T
  or cl,0x48
  mov [J],cl
  mov byte ptr [J+1],0x8d
  and al,7
  shl al,3
  and sil,7
  or al,sil
  movsx T,dl
  cmp T,C
  jne 1f
  or al,0x40
  mov [J+2],al
  add J,3
  cmp sil,4
  jne 2f
  mov byte ptr [J],0x24
  inc J
2:
  mov [J],dl
  inc J
  ret
1:
  or al,0x80
  mov [J+2],al
  add J,3
  cmp sil,4
  jne 2f
  mov byte ptr [J],0x24
  inc J
2:
  mov [J],edx
  add J,4
  ret

Lrxo_load:
  rxo_code
  movzx eax,word ptr [P+127]
  rxo_end
  mov [J-1],dl
  ret
// Ignore the case of the letter in register A.
Lrxo_lower:
  rxo_code
  or eax,32
  rxo_end
  ret
Lrxo_test:
  mov A,[R+RXJ_SHAPE]
  mov C,RXC_ALWAYS
  cmp A,SHAPE_ANY
  je 9f
  mov C,RXC_NEVER
  ja 9f
  mov D,[R+RXJ_LOW]
  mov E,[R+RXJ_SPAN]
  test E,E
  js 3f
  jnz 1f
  mov word ptr [J],0xf883
  mov [J+2],cl
  add J,3
  mov C,RXC_EQ
  ret
1:
  test D,D
  jz 2f
  neg D
  rxo_code
  lea esi,[rax+127]
  cmp esi,127
  rxo_end
  mov [J-4],cl
  mov [J-1],r8b
  mov C,RXC_LS
  ret
2:
  mov word ptr [J],0xf883
  mov [J+2],r8b
  add J,3
  mov C,RXC_LS
  ret
3:
  // lea rsi,[rip+table] and test byte ptr [rsi+rax],bit
  mov dword ptr [J],0x358d48
  call Lrxo_table
  mov dword ptr [J],0x0604f6
  add J,3
  call Lrxo_bit
  mov C,RXC_NE
9:
  ret
// Finish a lea of the table of the described set.
Lrxo_table:
  mov A,D
  shr A,3
  shl A,7
  add A,[R+RXJ_BASE]
  add J,7
  sub A,J
  mov [J-4],eax
  ret
Lrxo_bit:
  mov D,[R+RXJ_LOW]
  and ecx,7
  mov eax,1
  shl eax,cl
  mov [J],al
  inc J
  ret

// Test the block of register A. In: B = bitmap of blocks. Out: C = condition of
// a member
Lrxo_block:
  mov C,RXC_NEVER
  test B,B
  jz 9f
  mov C,RXC_ALWAYS
  cmp B,-1
  je 9f
  mov A,RR_B
  call Lrxo_imm
  rxo_code
  mov edx,eax
  shr edx,START_BLOCK
  bt rsi,rdx
  rxo_end
  mov C,RXC_LO  // carry
9:
  ret

Lrxo_literal:
  entry
  cmp D,16
  jne 2f
  keep(E,H)
  cmp qword ptr [R+RXJ_LOADED],0
  jne 1f
  rxj_check_end
  rxj_fail RXC_HS
  mov C,0
  call Lrxo_load
1:
  take(B,H)
  test H,H
  jz 1f
  call Lrxo_lower
1:
  mov A,RR_A
  call Lrxo_compare
  rxj_fail RXC_NE
  rxj_move 2
  leave
2:
  keep(E,H)
  keep(D,D)
  mov A,RR_T
  mov B,RR_P
  mov C,D
  shr C,3
  call Lrxo_add
  rxj_out cmp,RR_T,RR_R
  rxj_fail RXC_HI
  take(D,B)
  cmp D,48
  ja 1f
  je 2f
  rxo_code
  mov eax,[P]
  rxo_end
  jmp 3f
2:
  rxo_code
  mov eax,[P]
  movzx esi,word ptr [P+4]
  shl rsi,32
  rxo_end
  jmp 4f
  jmp 3f
1:
  rxo_code
  mov rax,[P]
  rxo_end
  jmp 3f
4:
  call Lrxo_or
3:
  mov B,[SP+8]
  test B,B
  jz 4f
  mov A,RR_B
  call Lrxo_imm
  call Lrxo_or
4:
  take(B,A)
  mov A,RR_B
  call Lrxo_imm
  rxj_out cmp,RR_A,RR_B
  rxj_fail RXC_NE
  rxo_code
  mov P,rdi
  rxo_end
  leave

Lrxo_or:
  rxo_code
  or rax,rsi
  rxo_end
  ret

Lrxo_call:
  push A
  mov A,RR_B
  call Lrxo_imm
  pop B
1:
  mov A,RR_T
  call Lrxo_imm
  rxo_code
  call rdi
  test eax,eax
  rxo_end
  ret
// The same with register B as it is.
Lrxo_invoke:
  mov B,A
  jmp 1b
// Load the address of data that follows. Patch it like a branch.
Lrxo_data:
  rxo_code
  lea rsi,[rip]
  rxo_end
  ret

Lrxo_save_sp:
  mov dword ptr [J],0xa58949
  mov [J+3],esi
  add J,7
  ret
Lrxo_load_sp:
  mov dword ptr [J],0xa58b49
  mov [J+3],esi
  add J,7
  test C,C
  jnz Lrxo_drop
  ret
Lrxo_drop:
  rxo_code
  add rsp,16
  rxo_end
  mov [J-1],dl
  ret
// Compare the address from Lrxo_address with that of the newest entry.
Lrxo_top:
  rxo_code
  cmp rdi,[rsp]
  rxo_end
  ret
Lrxo_stack:
  rxo_code
  lea rdi,[rsp+STACK_BUDGET]
  cmp rdi,rbp
  rxo_end
  ret

Lrxo_run:
  rxo_code
  mov D,P
  rxo_end
Lrxo_limit:
  cmp B,0x7fffffff
  jne 1f
  rxo_code
  mov G,R
  rxo_end
  ret
1:
  lea C,[B+B]
  mov A,RR_G
  mov B,RR_D
  call Lrxo_add
  rxo_code
  cmp G,R
  cmova G,R
  rxo_end
  ret

// Set the limit G to a few units behind the input.
Lrxo_near:
  rxo_code
  lea G,[P+RXJ_SCALAR*2]
  cmp G,R
  cmova G,R
  rxo_end
  ret

// Compare the word bits of the units around the input. They differ at a
// boundary. The described set has the word characters.
Lrxo_bound:
  entry
  mov D,[R+RXJ_LOW]
  mov dword ptr [J],0x3d8d48
  call Lrxo_table
  rxo_code
  xor edx,edx
  cmp P,[K]
  rxo_end
  rxj_ahead RXC_EQ
  rxo_code
  movzx ecx,word ptr [P-2]
  cmp ecx,128
  rxo_end
  rxj_rare RXC_HS,atom_slow
  rxo_code
  movzx edx,byte ptr [rdi+rcx]
  rxo_end
  rxj_here
  cmp qword ptr [R+RXJ_LOADED],0
  jne 1f
  rxo_code
  xor esi,esi
  rxo_end
  rxj_check_end
  rxj_ahead RXC_HS
  rxo_code
  movzx eax,word ptr [P]
  cmp eax,128
  rxo_end
  rxj_rare RXC_HS,atom_slow
  rxo_code
  movzx esi,byte ptr [rdi+rax]
  rxo_end
  rxj_here
  jmp 2f
1:
  rxo_code
  movzx esi,byte ptr [rdi+rax]
  rxo_end
2:
  rxo_code
  xor esi,edx
  test sil,1
  rxo_end
  dec J
  call Lrxo_bit
  leave

// Go to one of the branches behind the table of 128 bytes that comes next.
// They have five bytes, and SWITCH_ENTRY is the first.
Lrxo_switch:
  rxo_code
  lea rdi,[rip+18]
  movzx esi,byte ptr [rdi+rax]
  lea rsi,[rsi+rsi*4]
  rxo_end
  mov dword ptr [J],0x37bc8d48  // lea rdi,[rdi+rsi+disp32]
  mov dword ptr [J+4],128-SWITCH_ENTRY*5
  mov word ptr [J+8],0xe7ff  // jmp rdi
  add J,10
  ret

// Take the newest choice.
Lrxo_next:
  rxo_code
  pop rax
  pop P
  jmp rax
  rxo_end
  ret

Lrxo_start:
  mov [R+RXJ_FAIL],J
  // Endless backtracking comes here again and again.
  rxo_code
  dec J
  jz 1f
  pop rax
  pop P
  jmp rax
1:
  rxo_end
  lea B,[rip+Lregexp_tired]
  mov A,RR_A
  call Lrxo_imm
  rxo_code
  call rax
  pop rax
  pop P
  jmp rax
  rxo_end
  mov [R+RXJ_OVER],J
  lea B,[rip+Lregexp_overflow]
  mov A,RR_A
  call Lrxo_imm
  rxo_code
  jmp rax
  rxo_end
  mov [R+RXJ_ENTRY],J
  rxo_code
  mov R,[K+8]
  rxo_end
  ret
Lrxo_return:
  push C
  mov A,14
  mov B,[R+RXJ_SLOT]
  add B,MATCH_SAVED
  call Lrxo_load_slot
  pop C
  rxo_code
  mov eax,1
  pop R
  ret
  rxo_end
  mov [J-6],edx
  ret

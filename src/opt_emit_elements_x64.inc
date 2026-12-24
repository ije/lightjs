Lopt_load_element:
  // Check the exact integer index and tagged element before use.
  // An exceptional case restarts this iteration in baseline code.
  mov F,[K+NODE_IMM]
  cmp E,OP_SetKeyed
  jne 3f
  mov eax,[K+NODE_B]
  call Lopt_box_reg
3:
  cmp dword ptr [F+NODE_NEXT],0
  jne 6f
  test byte ptr [K+NODE_FLAGS],OPT_RANGE
  jz 6f
  cmp E,OP_SetKeyed
  je Lopt_write_element
  cmp byte ptr [K+NODE_NEXT],0
  jne 1f
  // Load checked numeric elements directly into XMM.
  movzx dg,byte ptr [K+NODE_REG]
  mov edx,[K+NODE_C]
  mov H,0x10
  cmp G,OPT_SPILL_BASE
  jb 4f
  mov G,15
  jmp Lopt_dense
4:
  // A checked load used only by the next operation can be its
  // memory operand. The left input must already be in the result.
  lea A,[K+NODE_SIZE]
  cmp A,[R+OPT_END]
  jae Lopt_dense
  movzx de,byte ptr [A+NODE_OP]
  sub E,OP_Add
  cmp E,OP_Div-OP_Add
  ja Lopt_dense
  cmp dg,[A+NODE_B]
  jne Lopt_dense
  cmp dg,[A+NODE_A]
  je Lopt_dense
  movzx esi,byte ptr [A+NODE_REG]
  cmp esi,[A+NODE_A]
  jne Lopt_dense
  cmp B,OPT_XMM_LAST
  ja Lopt_dense
  mov T,K
  sub T,R
  sub T,OPT_NODES
  shr T,NODE_SHIFT
  lea D,[T+1]
  shl T,INTERVAL_SHIFT
  cmp ecx,[R+OPT_INTERVAL+T+INTERVAL_END]
  jne Lopt_dense
  mov K,A
  mov G,B
  lea T,[rip+Ljit_math_ops]
  movzx dh,byte ptr [T+E]
Lopt_dense:
  mov dword ptr [J],0x100f41f2
  mov [J+3],wh
  test G,8
  jz 4f
  or byte ptr [J+1],4
4:
  test C,8
  jz 5f
  or byte ptr [J+1],2
5:
  and G,7
  lea G,[G*8+0x44]
  mov [J+4],wg
  add J,5
  call Lopt_sib
  jmp Lopt_next
1:
  mov A,0x8b4d
  call Lopt_indexed
  jmp Lopt_read_element
6:
  mov edx,[K+NODE_C]
  test C,C
  jz 4f
  // lea rax,[index + 0 or 1]
  mov word ptr [J],0x8d48
  test C,8
  jz 6f
  inc byte ptr [J]
6:
  mov A,C
  and A,7
  or A,0x40
  mov [J+2],al
  shr C,4
  mov [J+3],dl
  add J,4
  jmp 5f
4:
  mov esi,[K+NODE_A]
  xor eax,eax
  test byte ptr [K+NODE_FLAGS],NODE_CHECKED
  jz 4f
  mov C,SSE_CVTTSD2SI
  call Lopt_xmm
  jmp 5f
4:
  mov C,SSE_MOVAPD
  call Lopt_xmm
  jit_template_begin
    cvttsd2si A,xmm0
    movq B,xmm0
    cvtsi2sd xmm0,A
    movq H,xmm0
    cmp H,B
    je 1f
    mov A,-1
1:
  jit_template_end
5:
  cmp byte ptr [R+OPT_INTS],0
  jne Lopt_view_element
  cmp dword ptr [F+NODE_NEXT],0
  jne Lopt_view_element
  mov dg,[F+NODE_C]
  cmp G,2
  jb 6f
  shl G,4
  add G,OPT_VIEWS
  jit_template_begin
    mov H,[SP+JIT_DISP32]
  jit_template_end
  lea A,[G+8]
  mov [J-4],eax
  jit_template_begin
    cmp A,[SP+JIT_DISP32]
  jit_template_end
  mov [J-4],dg
  jit_template_begin
    jae 1f
    mov H,[H+A*8]
    cmp H,T
    jb 2f
1:
    .byte 0xe9
    .long 0
2:
  jit_template_end
  jmp Lopt_checked
6:
  jit_template_begin
    cmp A,G
Lopt_bound_end:
    jae 1f
    mov H,[F+A*8]
Lopt_data_end:
    cmp H,T
    jb 2f
1:
    .byte 0xe9
    .long 0
2:
  jit_template_end
  cmp F,[R+OPT_ARRAY2]
  jne 3f
  .set Lopt_bound,Lopt_bound_end-999b-3
  .set Lopt_data,Lopt_data_end-999b-1
  mov byte ptr [J+Lopt_bound],0x48
  mov byte ptr [J+Lopt_data],0xc0
3:
  jmp Lopt_checked
Lopt_bail:
  mov A,[R+OPT_BAILS]
  mov [R+OPT_PATCH+A*8],J
  inc qword ptr [R+OPT_BAILS]
  ret
Lopt_checked:
  call Lopt_bail
  cmp E,OP_SetKeyed
  jne Lopt_read_element
Lopt_write_element:
  cmp qword ptr [R+OPT_STORE],1
  jne Lopt_delay
  cmp byte ptr [R+OPT_DISJOINT],0
  jne Lopt_delay
  cmp dword ptr [F+NODE_C],2
  jae Lopt_delay
  test byte ptr [K+NODE_FLAGS],OPT_RANGE
  jz 1f
  mov A,0x8949
  call Lopt_indexed
  jmp Lopt_next
1:
  jit_template_begin
    mov [F+A*8],R
  jit_template_end
  cmp F,[R+OPT_ARRAY2]
  jne Lopt_next
  mov byte ptr [J-1],0xc0
  jmp Lopt_next
Lopt_read_element:
  cmp byte ptr [K+NODE_NEXT],0
  jne Lopt_delay
Lopt_from_h:
  mov B,11
  jmp 1f
Lopt_from_a:
  xor esi,esi
1:
  movzx eax,byte ptr [K+NODE_REG]
  mov C,SSE_MOVQ_TO_XMM
  call Lopt_xmm
  jmp Lopt_next

Lopt_view_element:
  test byte ptr [K+NODE_FLAGS],OPT_RANGE
  jnz 1f
  jit_template_begin
    cmp A,G
  jit_template_end
  cmp F,[R+OPT_ARRAY2]
  jne 2f
  mov byte ptr [J-3],0x48
2:
  jit_template_begin
    .word 0x830f
    .long 0
  jit_template_end
  call Lopt_bail
1:
  mov dg,[F+NODE_NEXT]
  test G,G
  jnz 3f
  jit_template_begin
    mov dh,[F+A*8]
  jit_template_end
  cmp F,[R+OPT_ARRAY2]
  jne Lopt_from_h
  dec byte ptr [J-1]
  jmp Lopt_from_h
3:
  dec G
  cmp E,OP_SetKeyed
  je Lopt_view_store
  cmp G,7
  jae 2f
  jit_view_int H,dh,F,A,G
  cmp F,[R+OPT_ARRAY2]
  jne 3f
  dec byte ptr [J-1]
3:
  mov B,11
  mov C,SSE_CVTSI2SD
  jmp 4f
2:
  jne 5f
  jit_template_begin
    cvtss2sd xmm0,dword ptr [F+A*4]
  jit_template_end
  jmp 6f
5:
  jit_template_begin
    movsd xmm0,qword ptr [F+A*8]
  jit_template_end
6:
  cmp F,[R+OPT_ARRAY2]
  jne 7f
  dec byte ptr [J-1]
7:
  xor esi,esi
  mov C,SSE_MOVAPD
4:
  movzx eax,byte ptr [K+NODE_REG]
  call Lopt_xmm
  jmp Lopt_next

Lopt_view_store:
  cmp G,7
  jae 4f
  jit_template_begin
    movq xmm0,R
    cvttsd2si R,xmm0
    mov H,0x8000000000000000
    cmp R,H
    .word 0x840f
    .long 0
  jit_template_end
  call Lopt_bail
  cmp G,3
  jae 1f
  jit_template_begin
    mov [F+A],bl
  jit_template_end
  jmp 6f
1:
  cmp G,5
  jae 2f
  jit_template_begin
    mov [F+A*2],bx
  jit_template_end
  jmp 6f
2:
  jit_template_begin
    mov [F+A*4],dr
  jit_template_end
  jmp 6f
4:
  jne 5f
  jit_template_begin
    movq xmm0,R
    cvtsd2ss xmm0,xmm0
    movss dword ptr [F+A*4],xmm0
  jit_template_end
  jmp 6f
5:
  jit_template_begin
    mov [F+A*8],R
  jit_template_end
6:
  cmp F,[R+OPT_ARRAY2]
  jne Lopt_next
  dec byte ptr [J-1]
  jmp Lopt_next

// Keep effects private until all guards in an iteration have passed.
Lopt_delay:
  test byte ptr [K+NODE_FLAGS],OPT_RANGE
  jz 1f
  mov A,0x8d49
  call Lopt_indexed
  jmp 3f
1:
  mov eax,[F+NODE_C]
  cmp A,2
  jb 2f
  shl A,4
  add A,OPT_VIEWS+8
  jit_template_begin
    movq xmm0,H
  jit_template_end
  jit_template_begin
    mov H,[SP+JIT_DISP32]
  jit_template_end
  mov [J-4],eax
  jit_template_begin
    lea A,[H+A*8]
    movq H,xmm0
  jit_template_end
  jmp 3f
2:
  jit_template_begin
    lea A,[F+A*8]
  jit_template_end
  cmp F,[R+OPT_ARRAY2]
  jne 3f
  mov byte ptr [J-1],0xc0
3:
  cmp E,OP_GetKeyed
  je Lopt_forward
  mov A,[R+OPT_PENDING]
  add A,OPT_WRITES
  jit_template_begin
    mov [SP+JIT_DISP32],A
  jit_template_end
  mov [J-4],eax
  add A,8
  jit_template_begin
    mov [SP+JIT_DISP32],R
  jit_template_end
  mov [J-4],eax
  add qword ptr [R+OPT_PENDING],16
  jmp Lopt_next

Lopt_forward:
  xor G,G
1:
  jit_template_begin
    cmp A,[SP+JIT_DISP32]
Lopt_match:
    cmove H,[SP+JIT_DISP32]
  jit_template_end
  .set Lopt_pending_address,Lopt_match-999b-4
  lea A,[G+OPT_WRITES]
  mov [J+Lopt_pending_address],eax
  add A,8
  mov [J-4],eax
  add G,16
  cmp G,[R+OPT_PENDING]
  jb 1b
  jmp Lopt_from_h

// Load H, store R or form the address at [data + index*8 + displacement].
Lopt_indexed:
  mov edx,[K+NODE_C]
  test C,8
  jz 1f
  or A,2
1:
  mov [J],ax
  mov byte ptr [J+2],0x5c
  cmp byte ptr [J+1],0x8d
  jne 3f
  mov byte ptr [J+2],0x44
3:
  add J,3
Lopt_sib:
  mov A,C
  and A,7
  shl A,3
  or A,0xc0
  cmp F,[R+OPT_ARRAY2]
  je 2f
  inc A
2:
  mov [J],al
  shr C,1
  and C,8
  mov [J+1],dl
  add J,2
  ret

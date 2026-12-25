Lopt_ready:
  // Shifts use CL. Save the direct entry flag across the body.
  cmp byte ptr [R+OPT_BITS],0
  je 1f
  jit_template_begin
    mov F,D
  jit_template_end
1:
  mov [R+OPT_BACK],J
  jit_poll
  mov [R+OPT_HEAD],J
  lea K,[R+OPT_NODES+NODE_SIZE]
// K = node with allocated operands. Advance J and keep R and P.
// A fused pair leaves K at its last node. Lopt_next handles spills.
Lopt_body:
  cmp byte ptr [K+NODE_OP],0
  je Lopt_skip
  test byte ptr [K+NODE_FLAGS],NODE_PRE
  jnz Lopt_skip
  cmp byte ptr [K+NODE_REP],REP_INT
  je Lopt_skip
  movzx de,byte ptr [K+NODE_OP]
  mov esi,[K+NODE_A]
  cmp E,SSAOP_CONST
  je Lopt_immediate
  ssa_element E,Lopt_load_element
  cmp E,OP_Neg
  je Lopt_negate
  cmp E,SSAOP_BOOL
  je Lopt_bool
  cmp E,OP_TestLt
  jae Lopt_compare
  cmp E,OP_Mod
  je Lopt_modulo
  cmp E,OP_BitOr
  jae Lopt_bits
  movzx eax,byte ptr [K+NODE_REG]
  cmp A,B
  je 1f
  mov C,SSE_MOVAPD
  call Lopt_xmm
1:
  lea A,[rip+Ljit_math_ops-OP_Add]
  movzx edx,byte ptr [A+E]
  shl C,8
  or C,0xf2
  movzx eax,byte ptr [K+NODE_REG]
  mov esi,[K+NODE_B]
  call Lopt_xmm
Lopt_next:
  movzx eax,byte ptr [K+NODE_REG]
  cmp A,OPT_SPILL_BASE
  jb Lopt_skip
  jit_template_begin
    movsd qword ptr [SP+JIT_DISP32],xmm15
  jit_template_end
  lea A,[A*8-OPT_SPILL_BASE*8]
  mov [J-4],eax
Lopt_skip:
  add K,NODE_SIZE
  cmp K,[R+OPT_END]
  jb Lopt_body
  cmp byte ptr [R+OPT_LOOP],0
  jne Lopt_latch
  mov A,[R+OPT_RESULT]
  test A,A
  jz 1f
  mov H,[R+OPT_METHOD]
  test H,H
  jnz Lopt_method
  mov H,[R+OPT_INDEX]
  test H,H
  jnz Lopt_read_array
  jit_template_begin
    mov R,[E+JIT_DISP32]
  jit_template_end
  opt_tagged A
  jmp 2f
1:
  mov A,[R+OPT_ACC]
  call Lopt_box
2:
Lopt_result:
  cmp byte ptr [R+OPT_BITS],0
  je 1f
  jit_template_begin
    mov D,F
  jit_template_end
1:
  mov H,[R+OPT_EFFECT]
  test H,H
  jz 1f
  mov A,[R+OPT_COMMIT]
  test A,A
  jz 2f
  jit_template_begin
    mov [E+JIT_DISP32],R
  jit_template_end
  mov [J-4],eax
  jmp 4f
2:
  movsx A,word ptr [H+2]
  neg A
  movzx eax,byte ptr [R+OPT_SLOTS+A]
  shl A,NODE_SHIFT
  jit_template_begin
    mov C,[SP+8]
  jit_template_end
  mov al,[R+OPT_NODES+A+NODE_C]
  mov [J-1],al
  lea A,[H+2]
  jit_movabs JIT_MOV_B,A
  jit_template_begin
    interp_field 2f,0
    jmp 3f
2:
    xor eax,eax
    ret
3:
    mov D,1
  jit_template_end
4:
  cmp word ptr [H+IC_SET+2],OP_LdaUndefined
  jne 1f
  jit_template_begin
    mov R,Tag
  jit_template_end
1:
  jit_template_begin
    test D,D
    jz 1f
    mov eax,1
    ret
1:
  jit_template_end
  jit_runtime Linterp_return,JIT_JUMP
  jmp Lopt_bails

Lopt_bool:
  mov dh,[K+NODE_IMM]
  mov eax,[K+NODE_A]
  mov esi,[K+NODE_B]
  cmp H,OP_TestEq
  jae 1f
  test H,1
  jz 1f
  xchg A,B
1:
  mov C,SSE_UCOMISD
  call Lopt_xmm
  cmp H,OP_TestEq
  jae 2f
  mov word ptr [J],0x970f
  cmp H,OP_TestLe
  jb 1f
  mov byte ptr [J+1],0x93
1:
  mov byte ptr [J+2],0xc0
  add J,3
  jmp 3f
2:
  jit_template_begin
    sete al
    setnp dl
    and al,dl
  jit_template_end
  test H,1
  jnz 3f
  jit_template_begin
    xor al,1
  jit_template_end
3:
  // A short-circuit edge already holds the result in AL.
  cmp dword ptr [K+NODE_BASE],0
  je 1f
  jit_template_begin
    test al,al
    .word 0x850f
    .long 0
  jit_template_end
  cmp dword ptr [K+NODE_BASE],OP_JmpIfTrue
  je 2f
  mov byte ptr [J-5],0x84
2:
  mov [R+OPT_FIX],J
  jmp Lopt_skip
1:
  mov A,[R+OPT_FIX]
  test A,A
  jz 1f
  mov B,J
  sub B,A
  mov [A-4],esi
1:
  mov H,[R+OPT_TRUE]
  test H,H
  jnz 4f
  jit_template_begin
    movzx eax,al
    mov R,Tag+2
    add R,A
  jit_template_end
  jmp Lopt_result
4:
  jit_template_begin
    test al,al
    mov R,[E+JIT_DISP32]
  jit_template_end
  opt_tagged H
  jit_template_begin
    cmovz R,[E+JIT_DISP32]
  jit_template_end
  mov H,[R+OPT_RESULT]
  opt_tagged H
  jmp Lopt_result

Lopt_method:
  jit_template_begin
    test D,D
    jnz 1f
    opt_jump_baseline
1:
  jit_template_end
  opt_fallback
  jit_template_begin
    mov C,[E+JIT_DISP32]
  jit_template_end
  mov A,[R+OPT_RESULT]
  mov eax,[A+NODE_IMM]
  mov [J-4],eax
  add H,2
  mov word ptr [J],JIT_MOV_B
  mov [J+2],H
  mov word ptr [J+10],0xba41
  mov eax,[P+FNDESC_NPARAMS]
  mov [J+12],eax
  add J,16
  cmp dword ptr [H+4],IC_ARRAY_SLOT
  jne 2f
  cmp word ptr [H+A*8+IC_GET+18],OP_LdaUndefined
  jne 1f
  // The high byte of the argument count requests an undefined result.
  mov byte ptr [J-3],1
1:
  jit_runtime Ljit_array_forward,JIT_JUMP
  jmp Ljit_publish
2:
  mov A,[P+FNDESC_CONSTS]
  jit_movabs JIT_MOV_H,A
  jit_runtime Ljit_forward,JIT_JUMP
  jmp Ljit_publish

Lopt_read_array:
  jit_template_begin
    mov F,D
    mov B,[K+JIT_DISP32]
  jit_template_end
  cmp byte ptr [A+NODE_OP],SSAOP_PICK
  jne 1f
  mov byte ptr [J-5],0xb0
1:
  mov eax,[A+NODE_IMM]
  mov [J-4],eax
  cmp H,1
  je 2f
  jit_template_begin
    mov C,[K+JIT_DISP32]
  jit_template_end
  mov eax,[H+NODE_IMM]
  mov [J-4],eax
  jit_template_begin
    interp_element 3f,0
    mov R,[B+T*8]
    array_value R
    jmp 4f
3:
    opt_miss F
4:
  jit_template_end
  opt_fallback
  jit_template_begin
    mov D,F
  jit_template_end
  jmp Lopt_result
2:
  jit_template_begin
    mov A,ArrTag
    xor B,A
    mov A,B
    sub A,S
    cmp A,SCRIPT_SIZE
    jae 3f
    cmp qword ptr [B+24],0
    jne 3f
    mov R,[B]
    to_double R
    jmp 4f
3:
    opt_miss F
4:
  jit_template_end
  opt_fallback
  jmp Lopt_result

// Integers with a positive divisor. Other inputs, and a negative dividend
// that can give -0, leave the loop. RDX can hold an index or a count.
Lopt_modulo:
  xor eax,eax
  mov C,SSE_MOVAPD
  call Lopt_xmm
  jit_template_begin
    movmskpd eax,xmm0
    cvttsd2si r11d,xmm0
    pxor xmm15,xmm15
    cvtsi2sd xmm15,r11d
    ucomisd xmm15,xmm0
    jne 1f
    jp 1f
    test al,1
    jz 2f
1:
    .byte 0xe9
    .long 0
2:
  jit_template_end
  call Lopt_bail
  jit_template_begin
    mov eax,r11d
  jit_template_end
  xor eax,eax
  mov esi,[K+NODE_B]
  mov C,SSE_MOVAPD
  call Lopt_xmm
  jit_template_begin
    cvttsd2si r11d,xmm0
    pxor xmm15,xmm15
    cvtsi2sd xmm15,r11d
    ucomisd xmm15,xmm0
    jne 1f
    jp 1f
    test r11d,r11d
    jg 2f
1:
    .byte 0xe9
    .long 0
2:
  jit_template_end
  call Lopt_bail
  jit_template_begin
    movq xmm15,C
    xor edx,edx
    div r11d
    mov eax,edx
    movq C,xmm15
  jit_template_end
  movzx eax,byte ptr [K+NODE_REG]
  xor esi,esi
  mov C,SSE_CVTSI2SD
  call Lopt_xmm
  jmp Lopt_next

Lopt_negate:
  mov A,B
  mov B,11
  mov C,SSE_MOVQ_FROM_XMM
  call Lopt_xmm
  jit_template_begin
    btc H,63
  jit_template_end
  jmp Lopt_from_h
Lopt_immediate:
  mov A,[K+NODE_IMM]
  jit_movabs JIT_MOV_A,A
  jmp Lopt_from_a

Lopt_bits:
  mov A,11
  mov C,SSE_CVTTSD2SI
  test byte ptr [K+NODE_BASE],1
  jz 1f
  xchg A,B
  mov C,SSE_MOVQ_FROM_XMM
1:
  call Lopt_xmm
  test byte ptr [K+NODE_BASE],4
  jz 2f
  test byte ptr [K+NODE_BASE],1
  jnz Lopt_bit_imm
  jit_template_begin
    mov B,0x8000000000000000
    cmp H,B
    .word 0x840f
    .long 0
  jit_template_end
  jmp 3f
2:
  mov A,1
  mov esi,[K+NODE_B]
  mov C,SSE_CVTTSD2SI
  test byte ptr [K+NODE_BASE],2
  jz 4f
  xchg A,B
  mov C,SSE_MOVQ_FROM_XMM
4:
  call Lopt_xmm
  cmp byte ptr [K+NODE_BASE],3
  je 5f
  jit_template_begin
    mov B,0x8000000000000000
    cmp H,B
    je 1f
    cmp D,B
    jne 2f
1:
    .byte 0xe9
    .long 0
2:
  jit_template_end
3:
  call Lopt_bail
  test byte ptr [K+NODE_BASE],4
  jnz Lopt_bit_imm
5:
  jit_template_begin
    or r11d,ecx
  jit_template_end
  lea B,[rip+Ljit_bit_ops-2*OP_BitOr]
  movzx edx,word ptr [B+E*2]
  mov [J-2],dx
  jmp Lopt_word
Lopt_bit_imm:
  lea B,[rip+Lopt_bit_ops-2*OP_BitOr]
  movzx edx,word ptr [B+E*2]
  mov byte ptr [J],0x41
  mov [J+1],dx
  mov eax,[K+NODE_IMM]
  mov [J+3],eax
  add J,4
  cmp E,OP_Shl
  jae Lopt_word
  add J,3
Lopt_word:
  test byte ptr [K+NODE_FLAGS],NODE_CHECKED
  jz 3f
  movzx eax,byte ptr [K+NODE_REG]
  mov B,11
  mov C,SSE_MOVQ_TO_XMM
  call Lopt_xmm
  jmp Lopt_next
3:
  cmp E,OP_Shr
  je 1f
  jit_template_begin
    movsxd A,r11d
  jit_template_end
  jmp 2f
1:
  jit_template_begin
    mov eax,r11d
  jit_template_end
2:
  movzx eax,byte ptr [K+NODE_REG]
  xor esi,esi
  mov C,SSE_CVTSI2SD
  call Lopt_xmm
  jmp Lopt_next
Lopt_bit_ops:
  .word 0xcb81,0xe381,0xf381,0xe3c1,0xfbc1,0xebc1

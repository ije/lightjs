Lopt_reserve:
  cmp byte ptr [R+OPT_SPILL],0
  je Lopt_ready
  jit_template_begin
    lea A,[SP+CALL_BUDGET-OPT_STACK]
    cmp A,BP
    jae 2f
    opt_jump_baseline
2:
  jit_template_end
  opt_fallback
  jit_template_begin
    sub SP,OPT_STACK
  jit_template_end
  mov E,2
1:
  cmp E,[R+OPT_ARRAYS]
  jae Lopt_ready
  mov A,[R+OPT_ARRAY+E*8]
  mov A,[A+NODE_IMM]
  jit_template_begin
    mov H,[K+JIT_DISP32]
  jit_template_end
  mov [J-4],eax
  jit_template_begin
    untag H
    mov A,[H]
    mov [SP+JIT_DISP32],A
  jit_template_end
  mov A,E
  shl A,4
  add A,OPT_VIEWS
  mov [J-4],eax
  jit_template_begin
    mov H,[H+16]
    mov [SP+JIT_DISP32],H
  jit_template_end
  add A,8
  mov [J-4],eax
  inc E
  jmp 1b
Lopt_stream_regs:
  // A read-only field has reached its numeric home. Its address
  // register can now hold the data of a second array.
  cmp qword ptr [R+OPT_FIELD],0
  je 3f
  mov H,[R+OPT_ARRAY2]
  test H,H
  jz 3f
  mov A,[H+NODE_IMM]
  jit_template_begin
    mov E,[K+JIT_DISP32]
  jit_template_end
  mov [J-4],eax
  jit_template_begin
    untag E
    mov E,[E+16]
  jit_template_end
  cmp dword ptr [H+NODE_NEXT],0
  je 3f
  mov byte ptr [J-1],TYPED_DATA
3:
  cmp qword ptr [R+OPT_STREAMS],0
  je Lopt_reserve
  mov E,1
1:
  movzx eax,byte ptr [R+OPT_INT+E]
  test A,A
  jz 2f
  cmp A,2
  je 2f
  cmp A,16
  jae 2f
  movzx esi,byte ptr [R+OPT_REGS+E]
  mov C,SSE_CVTTSD2SI
  call Lopt_xmm
2:
  inc E
  cmp E,[R+OPT_COUNT]
  jbe 1b
  mov K,[R+OPT_TRIP]
  test K,K
  jz Lopt_reserve
  mov A,11
  mov esi,[K+NODE_B]
  mov C,SSE_CVTTSD2SI
  call Lopt_xmm
  xor eax,eax
  mov esi,[K+NODE_A]
  mov C,SSE_CVTTSD2SI
  call Lopt_xmm
  jit_template_begin
    sub H,A
  jit_template_end
  cmp byte ptr [K+NODE_OP],OP_TestLt
  je 1f
  jit_template_begin
    inc H
  jit_template_end
1:
  jit_template_begin
    test H,H
    jg 2f
    opt_jump_baseline
2:
  jit_template_end
  opt_fallback
  lea K,[R+OPT_NODES+NODE_SIZE]
Lopt_bounds:
  ssa_require_element K,3f
  mov A,[K+NODE_IMM]
  cmp dword ptr [A+NODE_C],2
  jae 3f
  mov edx,[K+NODE_C]
  test C,C
  jnz 4f
  cmp qword ptr [R+OPT_COUNTER],0
  jne Ljit_fail
  jmp 3f
4:
  or byte ptr [K+NODE_FLAGS],OPT_RANGE
  // lea rax,[index + trip count - 1 + displacement]
  mov dword ptr [J],0x18448d4a
  test C,8
  jz 2f
  inc byte ptr [J]
2:
  mov A,C
  and A,7
  or [J+3],al
  shr C,4
  dec C
  mov [J+4],dl
  add J,5
  jit_template_begin
    cmp A,G
  jit_template_end
  mov A,[K+NODE_IMM]
  cmp A,[R+OPT_ARRAY2]
  jne 2f
  mov byte ptr [J-3],0x48
2:
  jit_template_begin
    jb 1f
    opt_jump_baseline
1:
  jit_template_end
  opt_fallback
3:
  add K,NODE_SIZE
  cmp K,[R+OPT_END]
  jb Lopt_bounds
  cmp qword ptr [R+OPT_COUNTER],0
  je Lopt_reserve
  // With every access checked, the first length register is free.
  jit_template_begin
    mov G,H
  jit_template_end
  mov A,[R+OPT_COUNTER]
  cmp byte ptr [R+OPT_INT+A],2
  jne Lopt_reserve
  movzx esi,byte ptr [R+OPT_REGS+A]
  mov A,2
  mov C,SSE_CVTTSD2SI
  call Lopt_xmm
  jit_template_begin
    add C,G
  jit_template_end
  jmp Lopt_reserve

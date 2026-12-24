// Link guard branches to J. Loops restore phis before falling back.
// Keep R and advance J through the stub. Tail jump to Ljit_publish.
Lopt_bails:
  mov D,[R+OPT_BAILS]
  test D,D
  jz Ljit_publish
1:
  dec D
  mov C,[R+OPT_PATCH+D*8]
  mov A,J
  sub A,C
  mov [C-4],eax
  test D,D
  jnz 1b
  cmp byte ptr [R+OPT_LOOP],0
  jne 1f
  jit_template_begin
    opt_miss F
  jit_template_end
  opt_fallback
  jmp Ljit_publish
1:
  mov E,1
2:
  movzx eax,byte ptr [R+OPT_PHI+E]
  test A,A
  jz 3f
  call Lopt_spill
3:
  inc E
  cmp E,OPT_SLOT_COUNT
  jb 2b
  cmp byte ptr [R+OPT_SPILL],0
  je 4f
  jit_template_begin
    add SP,OPT_STACK
  jit_template_end
4:
  mov H,[R+JIT_SLOT]
  jit_address JIT_LEA_B,H
  mov A,[H]
  jit_movabs JIT_MOV_H,A
  jit_runtime Ljit_loop_exit,JIT_JUMP
  jmp Ljit_publish

// A = id, E = slot. Emit a write to its home only if needed.
// Keeps E, K, P and R. Advances J. Scratch A-D, T and flags.
Lopt_spill:
  cmp al,[R+OPT_PHI+E]
  jne 3f
  cmp al,[R+OPT_SLOTS+E]
  je 2f
3:
  cmp E,OPT_PROP
  jb 1f
  cmp byte ptr [R+OPT_WRITTEN-OPT_PROP+E],0
  je 2f
  call Lopt_box
  jit_template_begin
    mov [E+JIT_DISP32],R
  jit_template_end
  mov A,[R+OPT_FIELD-OPT_PROP*8+E*8]
  mov eax,[A+6]
  mov [J-4],eax
2:
  ret
1:
  call Lopt_box
  jit_template_begin
    mov [K+JIT_DISP32],R
  jit_template_end
  mov A,E
  neg A
  shl A,3
  mov [J-4],eax
  ret
// A = id. Emit its tagged value into runtime R. The compiler keeps R
// and E, advances J and clobbers A-D, T and flags.
Lopt_box:
  movzx esi,byte ptr [R+OPT_INT+A]
  test B,B
  jz 1f
  cmp B,2
  jne 4f
  // A count-only induction value is its final value less the
  // iterations left. This also recovers it on an early bailout.
  jit_template_begin
    mov A,C
    sub A,G
  jit_template_end
  xor esi,esi
4:
  xor eax,eax
  mov C,SSE_CVTSI2SD
  call Lopt_xmm
  jit_template_begin
    movq R,xmm0
  jit_template_end
  ret
1:
  movzx esi,byte ptr [R+OPT_REGS+A]
  test B,B
  jnz 2f
  cmp A,[R+OPT_PARENT_ID]
  jne 3f
  jit_template_begin
    mov R,[K+JIT_DISP32]
  jit_template_end
  mov eax,[R+OPT_RECEIVER]
  mov [J-4],eax
  jit_template_begin
    untag R
    mov R,[R+JIT_DISP32]
  jit_template_end
  mov A,[R+OPT_PARENT]
  mov eax,[A+6]
  mov [J-4],eax
  ret
3:
  shl A,NODE_SHIFT
  mov eax,[R+OPT_NODES+A+NODE_IMM]
  jit_template_begin
    mov R,[K+JIT_DISP32]
  jit_template_end
  mov [J-4],eax
  ret
2:
  mov A,B
Lopt_box_reg:
  keep(A,A)
  mov B,3
  mov C,SSE_MOVQ_FROM_XMM
  call Lopt_xmm
  take(A,B)
  cmp A,OPT_SPILL_BASE
  jb 1f
  mov A,15
  mov B,A
1:
  mov C,SSE_UCOMISD
  call Lopt_xmm
  jit_template_begin
    jnp 1f
    mov R,NaNValue
1:
  jit_template_end
  ret

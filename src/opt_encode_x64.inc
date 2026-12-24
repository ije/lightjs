// C = SSE_* encoding, A = ModRM.reg, B = ModRM.r/m.
// Advance J past the encoding. Scratch A-D, T and flags. Keep E-H,
// K, P and R even when a spill needs an extra template.
Lopt_xmm:
  // Spilled definitions use xmm15. A spilled source can use the
  // memory form of the instruction, including a scalar move.
  cmp A,OPT_SPILL_BASE
  jb Lopt_xmm_source
  cmp C,SSE_MOVQ_FROM_XMM
  je Lopt_xmm_reload
  cmp C,SSE_UCOMISD
  jne Lopt_xmm_scratch
// A is also an input for movq from XMM and ucomisd.
Lopt_xmm_reload:
  keep(A,B)
  lea B,[A-OPT_SPILL_BASE]
  shl B,NODE_SHIFT
  cmp byte ptr [R+OPT_NODES+B+NODE_OP],SSAOP_SLOT
  jne Lopt_xmm_reload_spill
  mov eax,[R+OPT_NODES+B+NODE_IMM]
  jit_template_begin
    movsd xmm15,qword ptr [K+JIT_DISP32]
  jit_template_end
  jmp Lopt_xmm_patch_reload
Lopt_xmm_reload_spill:
  jit_template_begin
    movsd xmm15,qword ptr [SP+JIT_DISP32]
  jit_template_end
  lea A,[A*8-OPT_SPILL_BASE*8]
Lopt_xmm_patch_reload:
  mov [J-4],eax
  take(A,B)
Lopt_xmm_scratch:
  mov A,15
Lopt_xmm_source:
  cmp B,OPT_SPILL_BASE
  jb Lopt_xmm_registers
  cmp C,SSE_MOVAPD
  jne Lopt_xmm_memory
  mov C,SSE_MOVSD
// Use [K+disp32] for a slot or [SP+disp32] for a spill.
Lopt_xmm_memory:
  mov [J],dl
  mov D,A
  shr D,3
  shl D,2
  or D,0x40
  cmp C,SSE_CVTTSD2SI
  jne 2f
  or D,8
2:
  mov [J+1],cl
  mov byte ptr [J+2],0x0f
  shr C,8
  mov [J+3],dl
  and A,7
  lea C,[B-OPT_SPILL_BASE]
  shl C,NODE_SHIFT
  cmp byte ptr [R+OPT_NODES+C+NODE_OP],SSAOP_SLOT
  jne Lopt_xmm_stack
  or byte ptr [J+1],1
  lea A,[A*8+0x85]
  mov [J+4],al
  mov eax,[R+OPT_NODES+C+NODE_IMM]
  mov [J+5],eax
  add J,9
  ret
Lopt_xmm_stack:
  lea A,[A*8+0x84]
  mov [J+4],al
  mov byte ptr [J+5],0x24
  lea B,[B*8-OPT_SPILL_BASE*8]
  mov [J+6],esi
  add J,10
  ret
Lopt_xmm_registers:
  cmp C,SSE_CVTSI2SD
  jne Lopt_xmm_prefix
  // cvtsi2sd preserves the high half of its destination. Break
  // any dependency on a previous use of the same register.
  keep(A,B)
  mov B,A
  mov C,SSE_PXOR
  call Lopt_xmm
  take(A,B)
  mov C,SSE_CVTSI2SD
Lopt_xmm_prefix:
  mov [J],dl
  mov D,A
  shr D,3
  shl D,2
  or D,0x40
  test B,8
  jz 1f
  or D,1
1:
  cmp C,SSE_MOVQ_TO_XMM
  je Lopt_xmm_rex_w
  cmp C,SSE_CVTTSD2SI
  je Lopt_xmm_rex_w
  cmp C,SSE_CVTSI2SD
  je Lopt_xmm_rex_w
  cmp C,SSE_MOVQ_FROM_XMM
  jne Lopt_xmm_opcode
Lopt_xmm_rex_w:
  or D,8
Lopt_xmm_opcode:
  mov [J+1],cl
  mov byte ptr [J+2],0x0f
  shr C,8
  mov [J+3],dl
  and A,7
  shl A,3
  and B,7
  or A,B
  or A,0xc0
  mov [J+4],al
  add J,5
  ret

Lopt_compare:
  cmp dword ptr [K+NODE_SNAP],OPT_PHI
  je 1f
  cmp qword ptr [R+OPT_COUNTER],0
  je 1f
  // A checked positive trip count lets the latch own the only test
  // when the header itself has no instructions to replay at exit.
  cmp J,[R+OPT_HEAD]
  je Lopt_next
  jit_template_begin
    test G,G
  jit_template_end
  mov word ptr [J],0x840f
  jmp 3f
1:
  mov eax,[K+NODE_B]
  cmp E,OP_TestGe
  ja Lopt_equality
  test E,1
  jnz 1f
  xchg A,B
1:
  mov C,SSE_UCOMISD
  call Lopt_xmm
  cmp E,OP_TestLe
  mov word ptr [J],0x870f
  jb 2f
  mov byte ptr [J+1],0x83
2:
  cmp dword ptr [K+NODE_SNAP],OPT_PHI
  jne 4f
  cmp qword ptr [K+NODE_IMM],OP_JmpIfFalse
  je 5f
  xor byte ptr [J+1],1
5:
  add J,6
  call Lopt_bail
  jmp Lopt_next
4:
  cmp qword ptr [R+OPT_EDGE],OP_JmpIfTrue
  je 3f
  xor byte ptr [J+1],1
3:
  add J,2
  mov [R+OPT_FIX],J
  add J,4
  jmp Lopt_next

// Exit unless the branch on == or != goes the hot way. Unordered inputs
// set ZF and PF. A truth test treats them as zero.
Lopt_equality:
  mov C,SSE_UCOMISD
  call Lopt_xmm
  mov dh,[K+NODE_BASE]
  mov esi,[K+NODE_IMM]
  xor B,E
  // Equal inputs stay in the loop if both opcodes are odd or even.
  and B,1
  jz 4f
  test H,H
  jnz 2f
  // Stay on NaN, exit on equal numbers.
  jit_template_begin
    jp 1f
    .word 0x840f
    .long 0
1:
  jit_template_end
  call Lopt_bail
  jmp Lopt_next
2:
  mov word ptr [J],0x840f
  jmp 3f
4:
  mov word ptr [J],0x850f
  test H,H
  jnz 3f
  add J,6
  call Lopt_bail
  mov word ptr [J],0x8a0f
3:
  add J,6
  call Lopt_bail
  jmp Lopt_next

Lopt_latch:
  xor E,E
1:
  cmp E,[R+OPT_PENDING]
  jae 2f
  lea A,[E+OPT_WRITES]
  jit_template_begin
    mov A,[SP+JIT_DISP32]
  jit_template_end
  mov [J-4],eax
  add A,8
  jit_template_begin
    mov H,[SP+JIT_DISP32]
  jit_template_end
  mov [J-4],eax
  jit_template_begin
    mov [A],H
  jit_template_end
  add E,16
  jmp 1b
2:
  // Schedule simultaneous phi moves. Save any incoming phi source
  // before overwriting its register, including cycles such as a swap.
  mov E,1
1:
  movzx esi,byte ptr [R+OPT_SLOTS+E]
  test B,B
  jz 3f
  movzx eax,byte ptr [R+OPT_PHI+E]
  cmp A,B
  je 3f
  test A,A
  jnz 2f
  cmp qword ptr [R+OPT_BAILS],0
  jne 6f
  cmp byte ptr [R+OPT_SNAP+E],0
  jne 3f
6:
  // A write after the branch that is not read in the region is
  // visible on the next exit. Commit it before the back edge.
  mov A,B
  call Lopt_spill
  jmp 3f
2:
  mov A,B
  shl A,NODE_SHIFT
  test byte ptr [R+OPT_NODES+A+NODE_FLAGS],NODE_PHI
  jz 3f
  inc qword ptr [R+OPT_COUNT]
  mov A,[R+OPT_COUNT]
  cmp A,OPT_MAX
  ja Ljit_fail
  mov [R+OPT_SLOTS+E],al
  movzx esi,byte ptr [R+OPT_REGS+B]
  mov C,1
7:
  cmp byte ptr [R+OPT_BUSY+C],OPT_LIVE_OUT
  jne 8f
  inc C
  cmp C,OPT_XMM_LAST
  jbe 7b
  jmp Ljit_fail
8:
  mov byte ptr [R+OPT_BUSY+C],OPT_LIVE_OUT
  mov [R+OPT_REGS+A],dl
  mov A,C
  mov C,SSE_MOVAPD
  call Lopt_xmm
3:
  inc E
  cmp E,OPT_SLOT_COUNT
  jb 1b
  mov E,1
4:
  movzx eax,byte ptr [R+OPT_PHI+E]
  test A,A
  jz 5f
  movzx esi,byte ptr [R+OPT_SLOTS+E]
  cmp A,B
  je 5f
  movzx edx,byte ptr [R+OPT_INT+A]
  test C,C
  jz 7f
  cmp C,2
  je 5f
  mov word ptr [J],0xff48
  test C,8
  jz 8f
  inc byte ptr [J]
8:
  and C,7
  or C,0xc0
  mov [J+2],dl
  add J,3
  jmp 5f
7:
  movzx eax,byte ptr [R+OPT_REGS+A]
  movzx esi,byte ptr [R+OPT_REGS+B]
  mov C,SSE_MOVAPD
  call Lopt_xmm
5:
  inc E
  cmp E,OPT_SLOT_COUNT
  jb 4b
  cmp qword ptr [R+OPT_COUNTER],0
  je 6f
  jit_template_begin
    dec G
  jit_template_end
  cmp qword ptr [R+OPT_FIX],0
  jne 6f
  mov A,[R+OPT_BACK]
  sub A,J
  sub A,6
  mov word ptr [J],0x850f
  mov [J+2],eax
  add J,6
  jmp 7f
6:
  mov A,[R+OPT_BACK]
  sub A,J
  sub A,5
  mov byte ptr [J],0xe9
  mov [J+1],eax
  add J,5
  mov C,[R+OPT_FIX]
  mov A,J
  sub A,C
  sub A,4
  mov [C],eax
7:
  mov E,1
6:
  movzx eax,byte ptr [R+OPT_SNAP+E]
  test A,A
  jz 7f
  call Lopt_spill
7:
  inc E
  cmp E,OPT_SLOT_COUNT
  jb 6b
  mov A,Tag+2
  cmp qword ptr [R+OPT_EDGE],OP_JmpIfFalse
  je 8f
  inc A
8:
  jit_movabs JIT_MOV_R,A
  mov K,[R+OPT_EXIT]
  cmp byte ptr [R+OPT_SPILL],0
  je 9f
  jit_template_begin
    add SP,OPT_STACK
  jit_template_end
9:
  jit_continue K

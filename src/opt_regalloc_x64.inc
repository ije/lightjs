  mov F,NODE_PRE
// F selects preheader first, then body. K = node, E = id. Replace
// input ids with locations and record each result in NODE_REG and OPT_REGS.
// Keep P, J and R. Scratch A-D and flags.
Lopt_assign:
  mov E,1
  lea K,[R+OPT_NODES+NODE_SIZE]
Lopt_alloc_node:
  cmp byte ptr [K+NODE_OP],0
  je Lopt_alloc_next
  movzx eax,byte ptr [K+NODE_FLAGS]
  and A,NODE_PRE
  cmp A,F
  jne Lopt_alloc_next
  test F,F
  jnz 2f
  cmp byte ptr [K+NODE_OP],SSAOP_CONST
  je 2f
  cmp byte ptr [K+NODE_OP],OP_GetKeyed
  jne 7f
  mov al,[R+OPT_INTS]
  mov [R+OPT_WORD+E],al
  jmp 8f
7:
  ssa_bitwise 8f,8f,byte ptr [K+NODE_OP]
  // NODE_BASE records integer inputs (bits 0 and 1) and an immediate
  // right operand (bit 2). Only a double needs a conversion guard.
  mov eax,[K+NODE_A]
  movzx edx,byte ptr [R+OPT_WORD+A]
  mov eax,[K+NODE_B]
  movzx esi,byte ptr [R+OPT_WORD+A]
  lea C,[C+B*2]
  or [K+NODE_BASE],edx
8:
  mov eax,[K+NODE_A]
  movzx edx,byte ptr [R+OPT_INT+A]
  mov [K+NODE_C],edx
  movzx eax,byte ptr [R+OPT_REGS+A]
  test A,A
  jz Ljit_fail
  mov [K+NODE_A],eax
  test byte ptr [R+OPT_INT+E],16
  jz 9f
  mov [R+OPT_REGS+E],al
  mov byte ptr [K+NODE_REP],REP_INT
  jmp Lopt_alloc_next
9:
  mov eax,[K+NODE_B]
  test A,A
  jz 2f
  movzx eax,byte ptr [R+OPT_REGS+A]
  test A,A
  jz Ljit_fail
  mov [K+NODE_B],eax
2:
  cmp byte ptr [K+NODE_REP],REP_FP
  jne Lopt_alloc_next
  test F,F
  jz 9f
  // Keep some registers for the body. An unchanged, checked slot
  // already has a spill location in the incoming frame.
  cmp qword ptr [R+OPT_PINNED],8
  jbe 8f
  cmp byte ptr [R+OPT_LOOP],0
  je 8f
  cmp byte ptr [K+NODE_OP],SSAOP_SLOT
  jne 8f
  test byte ptr [K+NODE_FLAGS],NODE_CHECKED
  jnz 8f
  mov A,[K+NODE_IMM]
  neg A
  shr A,3
  cmp [R+OPT_SLOTS+A],we
  jne 8f
  cmp [R+OPT_SNAP+A],we
  jne 8f
  dec qword ptr [R+OPT_PINNED]
  jmp Lopt_memory
9:
  // A two-address instruction can overwrite a dying input. Numeric
  // add and multiply can use either operand as the destination.
  mov eax,[K+NODE_A]
  test A,A
  jz 8f
  cmp A,OPT_XMM_LAST
  ja 9f
  cmp [R+OPT_BUSY+A],we
  je 6f
9:
  cmp byte ptr [K+NODE_OP],OP_Add
  je 7f
  cmp byte ptr [K+NODE_OP],OP_Mul
  jne 8f
7:
  mov eax,[K+NODE_B]
  cmp A,OPT_XMM_LAST
  ja 8f
  cmp [R+OPT_BUSY+A],we
  jne 8f
  mov edx,[K+NODE_A]
  mov [K+NODE_A],eax
  mov [K+NODE_B],edx
  jmp 6f
8:
  mov A,1
3:
  cmp [R+OPT_BUSY+A],we
  jb 6f
  inc A
  cmp A,OPT_XMM_LAST
  jbe 3b
  test F,F
  jnz Ljit_fail
  cmp byte ptr [R+OPT_LOOP],0
  je Ljit_fail
  mov byte ptr [R+OPT_SPILL],1
Lopt_memory:
  lea A,[E+OPT_SPILL_BASE]
  mov [K+NODE_REG],al
  mov [R+OPT_REGS+E],al
  jmp Lopt_alloc_next
6:
  mov [K+NODE_REG],al
  mov [R+OPT_REGS+E],al
  mov D,E
  shl D,INTERVAL_SHIFT
  mov edx,[R+OPT_INTERVAL+D+INTERVAL_END]
  test F,F
  jz 7f
  mov edx,OPT_LIVE_OUT
7:
  mov [R+OPT_BUSY+A],dl
Lopt_alloc_next:
  inc E
  add K,NODE_SIZE
  cmp K,[R+OPT_END]
  jb Lopt_alloc_node
  xor F,NODE_PRE
  jz Lopt_assign

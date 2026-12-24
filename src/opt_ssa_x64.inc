// K points at the opcode. E receives its id. Handlers update OPT_ACC
// and OPT_SLOTS, then advance K. Keep P, R and J. Scratch A-H, T, xmm0 and flags.
  cmp E,OP_GetNamed
  je Lopt_field
  cmp E,OP_SetNamed
  je Lopt_field
  cmp E,OP_LdaContext
  je Lopt_context
  cmp E,OP_LdaGlobal
  je Lopt_global
  // Numeric input guards already reject the uninitialized sentinel.
  cmp E,OP_TDZ
  je Lopt_convert
  cmp byte ptr [R+OPT_LOOP],0
  je Ljit_fail
  cmp E,OP_Jmp
  je Lopt_jump
  ssa_branch 1f,Ljit_fail,E
1:
  // A number is falsy if it equals zero or is NaN.
  mov G,[R+OPT_ACC]
  test G,G
  jz Ljit_fail
  cmp G,OPT_MAX
  ja Ljit_fail
  opt_node SSAOP_CONST
  mov byte ptr [C+NODE_FLAGS],NODE_PRE
  mov F,A
  opt_node OP_TestNe
  mov [C+NODE_A],dg
  mov [C+NODE_B],df
  lea T,[R+OPT_NODES]
  mov dword ptr [C+NODE_BASE],1
  mov B,G
  ssa_mark T,B,NODE_NUM
  jmp Lopt_branch
// The hot arm of an if ends with a jump over the other arm.
Lopt_jump:
  movsxd A,dword ptr [K+2]
  lea H,[K+6]
  lea A,[H+A*2]
  cmp A,H
  jb Ljit_fail
  cmp A,[R+JIT_END]
  jae Ljit_fail
  call Lopt_live
  mov K,A
  jmp Lopt_bytecode
Lssa_key:
  add K,2
  jmp Lopt_convert
Lopt_math:
  cmp E,OP_Div
  jbe Lopt_register
  cmp byte ptr [R+OPT_LOOP],0
  jne 2f
  cmp E,OP_Mod
  je Ljit_fail
  mov byte ptr [R+OPT_BITS],1
  jmp Lopt_register
2:
  cmp qword ptr [R+OPT_STORE],0
  je Lopt_register
  mov byte ptr [R+OPT_DISJOINT],1
  mov byte ptr [R+OPT_SPILL],1
Lopt_test:
Lopt_ldar:
Lopt_mov:
Lopt_register:
  // A read before the first definition is live at entry and may
  // have a different incoming value at the back edge.
  cmp word ptr [K+2],FRAME_CALLEE/8
  jne 5f
  cmp E,OP_Ldar
  jne Ljit_fail
  cmp byte ptr [R+OPT_LOOP],0
  jne Ljit_fail
  xor A,A
  jmp Lopt_acc
5:
  cmp word ptr [K+2],FRAME_THIS/8
  jne 8f
  cmp E,OP_Ldar
  jne Ljit_fail
  test qword ptr [P+FLAGS],LEXICAL
  jnz Ljit_fail
  mov A,[R+OPT_THIS]
  test A,A
  jnz Lopt_acc
  opt_node SSAOP_THIS
  mov byte ptr [C+NODE_REP],REP_RAW
  mov byte ptr [C+NODE_FLAGS],NODE_PRE
  mov qword ptr [C+NODE_IMM],FRAME_THIS
  mov [R+OPT_THIS],A
  jmp Lopt_acc
8:
  opt_slot 2
Lopt_read:
  movzx eax,byte ptr [R+OPT_SLOTS+T]
  test A,A
  jnz 2f
  cmp byte ptr [R+OPT_LOOP],0
  jne 6f
  cmp T,OPT_PROP
  jae 6f
  cmp T,[P+FNDESC_NPARAMS]
  ja Ljit_fail
6:
  opt_node SSAOP_SLOT
  mov byte ptr [C+NODE_FLAGS],NODE_PRE
  mov [R+OPT_SLOTS+T],al
  mov D,T
  neg D
  shl D,3
  cmp T,OPT_PROP
  jb 7f
  mov byte ptr [C+NODE_OP],SSAOP_PICK
  mov ecx,[K+6]
7:
  mov [C+NODE_IMM],D
  cmp byte ptr [R+OPT_LOOP],0
  je 2f
  or byte ptr [C+NODE_FLAGS],NODE_PHI
  mov [R+OPT_PHI+T],al
  mov [R+OPT_SNAP+T],al
2:
  cmp E,OP_GetKeyed
  je Lopt_array
  cmp E,OP_GetArrayLength
  je Lopt_array
  ssa_keyed_store E,Lopt_array
  cmp E,OP_GetNamed
  je Lopt_get
  cmp E,OP_SetNamed
  je Lopt_set
  cmp E,OP_Ldar
  je Lopt_acc
  cmp E,OP_Mov
  jne 3f
  opt_slot 4
  mov [R+OPT_SLOTS+T],al
  add K,6
  jmp Lopt_bytecode
3:
  mov F,A
  mov G,[R+OPT_ACC]
Lopt_binary:
  test G,G
  jz Ljit_fail
  cmp G,OPT_MAX
  ja Ljit_fail
  cmp F,OPT_MAX
  ja Ljit_fail
  opt_node we
  mov [C+NODE_A],df
  mov [C+NODE_B],dg
  mov B,G
  lea T,[R+OPT_NODES]
  ssa_math F,B,E
  cmp E,OP_TestLt
  jb Lopt_acc
  // Fuse a loop comparison with the conditional branch. Snapshot
  // all versions at the exit, before parsing the rest of the body.
  cmp byte ptr [R+OPT_LOOP],0
  je Lopt_predicate
  add K,4
// C = comparison, K = the branch that uses it.
Lopt_branch:
  movzx eax,word ptr [K]
  ssa_branch 1f,Ljit_fail,A
1:
  mov [C+NODE_IMM],eax
  mov byte ptr [C+NODE_REP],REP_NONE
  movsxd A,dword ptr [K+2]
  lea A,[K+A*2+6]
  cmp A,[R+JIT_END]
  jb Lopt_guard
  cmp qword ptr [R+OPT_EXIT],0
  jne Lopt_stay
  cmp byte ptr [C+NODE_OP],OP_TestGe
  ja Ljit_fail
  mov H,[C+NODE_IMM]
  mov [R+OPT_EDGE],H
  mov [R+OPT_EXIT],A
  mov dword ptr [C+NODE_SNAP],OPT_SNAP
  cmp byte ptr [R+OPT_ACCESSED],0
  jne 1f
  mov [R+OPT_TEST],C
1:
  lea T,[R+OPT_SLOTS]
  mov D,OPT_SLOT_COUNT
  mov al,OPT_UNDEFINED
  repne scasb
  je Ljit_fail
  lea B,[R+OPT_SLOTS]
  lea T,[R+OPT_SNAP]
  mov D,OPT_SLOT_COUNT/8
  rep movsq
  mov qword ptr [R+OPT_ACC],0
  add K,JMPIF_SIZE+2
  jmp Lopt_bytecode

// A comparison can choose between guarded fields and parameters.
// Keep the incoming local versions for the second arm.
Lopt_predicate:
  mov [R+OPT_PRED],C
  mov [R+OPT_ACC],A
  mov byte ptr [C+NODE_OP],SSAOP_BOOL
  mov byte ptr [C+NODE_REP],REP_NONE
  mov [C+NODE_IMM],E
  add K,4
  cmp word ptr [K],OP_Return
  je Lopt_return
  cmp qword ptr [R+OPT_SHORT],0
  jne Ljit_fail
  ssa_branch 1f,Ljit_fail,word ptr [K]
1:
  movsxd A,dword ptr [K+2]
  lea A,[K+A*2+6]
  add K,JMPIF_SIZE+2
  cmp A,K
  jbe Ljit_fail
  cmp A,[R+JIT_END]
  jae Ljit_fail
  cmp word ptr [A],OP_Return
  jne 1f
  // Both comparisons return a boolean. Guard their pure inputs together.
  mov [R+OPT_SHORT],A
  mov qword ptr [R+OPT_PRED],0
  mov qword ptr [R+OPT_ACC],0
  movzx eax,word ptr [K-JMPIF_SIZE-2]
  mov [C+NODE_BASE],eax
  jmp Lopt_bytecode
1:
  cmp word ptr [K-JMPIF_SIZE-2],OP_JmpIfFalse
  jne Ljit_fail
  mov [R+OPT_EDGE],A
  lea B,[R+OPT_SLOTS]
  lea T,[R+OPT_SNAP]
  mov D,OPT_PROP
  rep movsb
  mov qword ptr [R+OPT_ACC],0
  jmp Lopt_bytecode
Lopt_else:
  movsxd A,dword ptr [K+2]
  add K,6
  cmp K,[R+OPT_EDGE]
  jne Ljit_fail
  lea A,[K+A*2]
  mov [R+OPT_EXIT],A
  lea B,[R+OPT_SNAP]
  lea T,[R+OPT_SLOTS]
  mov D,OPT_PROP
  rep movsb
  call Lopt_selected
  mov [R+OPT_TRUE],A
  mov qword ptr [R+OPT_ACC],0
  jmp Lopt_bytecode
Lopt_selected:
  mov A,[R+OPT_ACC]
  cmp A,OPT_MAX
  ja 2f
  opt_address A,A
  cmp byte ptr [A+NODE_OP],SSAOP_PICK
  je 3f
  cmp byte ptr [A+NODE_OP],SSAOP_SLOT
  jne 2f
3:
  test byte ptr [A+NODE_FLAGS],NODE_NUM
  jnz 1f
  mov byte ptr [A+NODE_REP],REP_RAW
1:
  ret
2:
  add SP,8
  jmp Ljit_fail

// Follow the hot arm of a forward branch inside a loop. The other
// outcome replays the current iteration before any pending store.
Lopt_guard:
  cmp qword ptr [R+OPT_EXIT],0
  je Ljit_fail
  lea H,[K+JMPIF_SIZE+2]
  cmp A,H
  jbe Ljit_fail
  xor ecx,ecx
  xchg ecx,[K+6]
  mov B,[R+OPT_PROFILE]
  lea T,[D*2]
  cmp T,B
  ja Lopt_hot
  mov G,D
  sub B,D
  mov [R+OPT_PROFILE],B
  cmp qword ptr [R+OPT_STORE],0
  je 2f
  mov byte ptr [R+OPT_DISJOINT],1
  mov byte ptr [R+OPT_SPILL],1
2:
  // Do not speculate away an entire nested loop.
  lea T,[rip+Lop_length]
1:
  movzx ecx,word ptr [H]
  cmp D,OP_JmpLoop
  je Ljit_fail
  cmp D,OP_Jmp
  jne 2f
  // An arm that ends the loop exits only once.
  movsxd F,dword ptr [H+2]
  lea F,[H+F*2+6]
  cmp F,[R+JIT_END]
  jb 2f
  xor G,G
2:
  movzx ecx,byte ptr [T+D]
  lea H,[H+D+2]
  cmp H,A
  jb 1b
  // The baseline is better if both arms are common.
  cmp G,OPT_COLD_LIMIT
  ja Lopt_mixed
  lea H,[K+JMPIF_SIZE+2]
  call Lopt_live
  mov dword ptr [C+NODE_SNAP],OPT_PHI
  mov qword ptr [R+OPT_ACC],0
  mov K,A
  jmp Lopt_bytecode
// The program can change its behavior. Profile the loop again later.
Lopt_mixed:
  mov A,[R+JIT_SLOT]
  mov dword ptr [A+8],LOOP_MIXED
  mov dword ptr [A-4],LOOP_REVIEW
  jmp Ljit_fail
// Exit if the branch is taken.
Lopt_hot:
  sub B,D
  cmp B,OPT_COLD_LIMIT
  jg Lopt_mixed
  mov [R+OPT_PROFILE],D
Lopt_stay:
  xor dword ptr [C+NODE_IMM],OP_JmpIfTrue^OP_JmpIfFalse
  mov dword ptr [C+NODE_SNAP],OPT_PHI
  mov qword ptr [R+OPT_ACC],0
  add K,JMPIF_SIZE+2
  cmp qword ptr [R+OPT_STORE],0
  je Lopt_bytecode
  mov byte ptr [R+OPT_DISJOINT],1
  mov byte ptr [R+OPT_SPILL],1
  jmp Lopt_bytecode

// Guarded fields of one object become independent loop-carried values.
// The shape and all inline keys are checked before the first iteration.
Lopt_field:
  opt_slot 2
  movsx D,word ptr [K+2]
  shl D,3
  movzx eax,byte ptr [R+OPT_SLOTS+T]
  cmp A,OPT_MAX
  ja Ljit_fail
  cmp byte ptr [R+OPT_LOOP],0
  jne 5f
  test A,A
  jnz 5f
  cmp T,[P+FNDESC_NPARAMS]
  ja Ljit_fail
5:
  test A,A
  jz 3f
  mov B,A
  opt_address B,B
  cmp byte ptr [B+NODE_OP],OP_Call
  jne 4f
  cmp E,OP_SetNamed
  je Lopt_effect
  jmp Lopt_call_field
4:
  cmp byte ptr [B+NODE_OP],SSAOP_THIS
  je Lopt_this_field
  cmp byte ptr [B+NODE_OP],SSAOP_OBJECT
  je Lopt_root_field
  cmp byte ptr [B+NODE_OP],OP_LdaGlobal
  je Lopt_global_field
  cmp byte ptr [B+NODE_OP],SSAOP_SLOT
  jne Lopt_nested
  mov byte ptr [B+NODE_OP],SSAOP_OBJECT
  mov byte ptr [B+NODE_REP],REP_RAW
Lopt_root_field:
  mov D,[B+NODE_IMM]
3:
  cmp qword ptr [R+OPT_FIELDS],0
  jne 1f
  mov [R+OPT_RECEIVER],D
1:
  cmp D,[R+OPT_RECEIVER]
  jne Lopt_extra_field
  mov B,[R+OPT_PARENT]
  test B,B
  jz Lopt_own
  cmp E,OP_GetNamed
  jne Ljit_fail
  mov cx,[K+4]
  cmp cx,[B+4]
  jne Ljit_fail
  mov A,[R+OPT_PARENT_ID]
  jmp Lopt_get

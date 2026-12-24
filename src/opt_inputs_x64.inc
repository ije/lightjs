Lopt_get:
  mov [R+OPT_ACC],A
  add K,IC_GET+2
  jmp Lopt_bytecode
Lopt_set:
  mov A,[R+OPT_ACC]
  test A,A
  jz Ljit_fail
  mov [R+OPT_SLOTS+T],al
  mov byte ptr [R+OPT_WRITTEN-OPT_PROP+T],1
  add K,IC_SET+2
  jmp Lopt_bytecode

Lssa_element:
  xor G,G
  jmp 1f
Lssa_typed:
  mov G,E
  sub G,OP_GetTyped-1
  mov E,OP_GetKeyed
  ssa_typed_kind G,1f
  mov E,OP_SetKeyed
1:
  cmp byte ptr [R+OPT_LOOP],0
  jne 2f
  test G,G
  jnz Ljit_fail
  cmp E,OP_GetKeyed
  je 2f
  cmp E,OP_GetArrayLength
  jne Ljit_fail
2:
  opt_slot 2
  jmp Lopt_read
Lopt_array:
  // Moves of an invariant object can feed several indexing sites.
  cmp A,OPT_MAX
  ja Ljit_fail
  mov H,A
  opt_address H,H
  cmp byte ptr [R+OPT_LOOP],0
  je Lopt_getter
  cmp byte ptr [H+NODE_OP],SSAOP_ARRAY
  jne 2f
  cmp [H+NODE_NEXT],dg
  jne Ljit_fail
  jmp 3f
2:
  cmp byte ptr [H+NODE_OP],SSAOP_SLOT
  je 1f
  cmp byte ptr [H+NODE_OP],SSAOP_THIS
  jne Ljit_fail
1:
  test byte ptr [H+NODE_FLAGS],NODE_NUM
  jnz Ljit_fail
  mov byte ptr [H+NODE_OP],SSAOP_ARRAY
  mov byte ptr [H+NODE_REP],REP_RAW
  mov [H+NODE_NEXT],dg
  mov A,[R+OPT_ARRAYS]
  cmp A,8
  jae Ljit_fail
  mov [H+NODE_C],eax
  mov [R+OPT_ARRAY+A*8],H
  inc qword ptr [R+OPT_ARRAYS]
  cmp A,2
  jb 3f
  test G,G
  jnz Ljit_fail
  mov byte ptr [R+OPT_SPILL],1
3:
  cmp E,OP_GetArrayLength
  jne 2f
  // In-bounds stores cannot change length. Any resizing access
  // leaves this region before its first effect.
  cmp dword ptr [H+NODE_C],2
  jae Ljit_fail
  opt_node SSAOP_LENGTH
  mov byte ptr [C+NODE_FLAGS],NODE_PRE
  mov [C+NODE_IMM],H
  jmp Lopt_get
2:
  mov byte ptr [R+OPT_ACCESSED],1
  mov F,[R+OPT_ACC]
  test F,F
  jz Ljit_fail
  cmp F,OPT_MAX
  ja Ljit_fail
  cmp E,OP_GetKeyed
  jne 4f
  // A repeated read with the same index can reuse the preceding
  // load until a store to any potentially aliasing input.
  movzx eax,byte ptr [H+NODE_SNAP]
  test A,A
  jz 2f
  mov D,A
  shl D,NODE_SHIFT
  cmp df,[R+OPT_NODES+D+NODE_A]
  jne 2f
  mov cl,[H+NODE_SNAP+1]
  cmp cl,[R+OPT_STORE]
  je Lopt_acc
2:
  cmp qword ptr [R+OPT_STORE],0
  je 1f
  // Different array inputs must be disjoint. Forward writes to
  // this input by address, preserving their program order.
  mov byte ptr [R+OPT_DISJOINT],1
  mov byte ptr [R+OPT_SPILL],1
1:
  opt_node OP_GetKeyed
  mov [H+NODE_SNAP],al
  mov cl,[R+OPT_STORE]
  mov [H+NODE_SNAP+1],cl
  mov [C+NODE_A],df
  mov [C+NODE_IMM],H
  test byte ptr [H+NODE_FLAGS],NODE_WRITTEN
  setnz byte ptr [C+NODE_NEXT]
  mov dword ptr [C+NODE_SNAP],OPT_PHI
  jmp Lopt_acc
4:
  cmp qword ptr [R+OPT_EXIT],0
  je Ljit_fail
  opt_slot 4
  movzx dg,byte ptr [R+OPT_SLOTS+T]
  test G,G
  jz Ljit_fail
  cmp G,OPT_MAX
  ja Ljit_fail
  or byte ptr [H+NODE_FLAGS],NODE_WRITTEN
  inc qword ptr [R+OPT_STORE]
  cmp qword ptr [R+OPT_STORE],4
  ja Ljit_fail
  cmp qword ptr [R+OPT_STORE],1
  je 5f
  mov byte ptr [R+OPT_SPILL],1
5:
  opt_node OP_SetKeyed
  mov byte ptr [C+NODE_REP],REP_NONE
  mov [C+NODE_A],dg
  mov [C+NODE_B],df
  mov [C+NODE_IMM],H
  mov dword ptr [C+NODE_SNAP],OPT_PHI
  add K,6
  jmp Lopt_bytecode

// An array getter can return the tagged element directly. On a miss,
// re-enter through normal dispatch before any result becomes visible.
Lopt_getter:
  cmp byte ptr [H+NODE_OP],SSAOP_SLOT
  je 1f
  cmp byte ptr [H+NODE_OP],SSAOP_THIS
  je 1f
  cmp byte ptr [H+NODE_OP],SSAOP_PICK
  jne Ljit_fail
1:
  mov byte ptr [H+NODE_REP],REP_RAW
  mov [R+OPT_RESULT],H
  mov B,1
  cmp E,OP_GetArrayLength
  jne 2f
  add K,IC_GET+2
  jmp 3f
2:
  mov B,[R+OPT_ACC]
  cmp B,OPT_MAX
  ja Ljit_fail
  opt_address B,B
  cmp byte ptr [B+NODE_OP],SSAOP_SLOT
  jne Ljit_fail
  mov byte ptr [B+NODE_REP],REP_RAW
  add K,4
3:
  mov [R+OPT_ACC],A
  mov [R+OPT_INDEX],B
  cmp word ptr [K],OP_Return
  jne Ljit_fail
  jmp Lopt_return

Lopt_global:
  // Numeric loops cannot write a global binding.
  mov de,[K+2]
  add K,2
  shl E,3
  ssa_invariant OP_LdaGlobal,Lopt_acc
  opt_node OP_LdaGlobal
  mov byte ptr [C+NODE_FLAGS],NODE_PRE
  mov [C+NODE_IMM],E
  jmp Lopt_acc
Lopt_global_field:
  cmp byte ptr [R+OPT_LOOP],0
  jne Ljit_fail
  mov byte ptr [B+NODE_REP],REP_RAW
Lopt_call_field:
  mov F,A
  jmp 1f
Lopt_extra_field:
  cmp byte ptr [R+OPT_LOOP],0
  jne Ljit_fail
  xor F,F
1:
  cmp E,OP_GetNamed
  jne Ljit_fail
  cmp qword ptr [R+OPT_PRED],0
  jne Ljit_fail
  opt_node OP_GetNamed
  mov [C+NODE_A],df
  mov [C+NODE_C],ecx
  mov byte ptr [C+NODE_FLAGS],NODE_PRE
  mov [C+NODE_IMM],K
  jmp Lopt_get

Lopt_context:
  cmp byte ptr [R+OPT_LOOP],0
  jne 1f
  // A forwarded leaf has no callee slot from which to read its closure.
  mov qword ptr [R+JIT_LOCAL],2
1:
  movzx de,word ptr [K+2]
  cmp E,8
  ja Ljit_fail
  shl E,32
  movzx eax,word ptr [K+4]
  lea E,[E+A*8+8]
  add K,2
  ssa_invariant OP_LdaContext,Lopt_acc
  opt_node OP_LdaContext
  mov byte ptr [C+NODE_FLAGS],NODE_PRE
  mov [C+NODE_IMM],E
  jmp Lopt_acc

// Function entry initializes locals, including a possible copy of
// the callee. Leave these as nonnumeric versions until overwritten.
Lopt_undefs:
  cmp byte ptr [R+OPT_LOOP],0
  jne Ljit_fail
  opt_slot 2
  movzx ecx,word ptr [K+4]
  lea A,[T+D]
  cmp A,OPT_PROP
  ja Ljit_fail
  lea T,[R+OPT_SLOTS+T]
  mov al,OPT_UNDEFINED
  rep stosb
  add K,6
  jmp Lopt_bytecode
Lopt_star:
  opt_slot 2
  mov A,[R+OPT_ACC]
  test A,A
  jnz 1f
  cmp byte ptr [R+OPT_LOOP],0
  jne Ljit_fail
  mov al,OPT_UNDEFINED
1:
  mov [R+OPT_SLOTS+T],al
  add K,4
  jmp Lopt_bytecode
Lopt_step:
  mov G,[R+OPT_ONE]
  test G,G
  jnz 1f
  opt_node SSAOP_CONST
  mov G,One
  mov [C+NODE_IMM],G
  mov byte ptr [C+NODE_FLAGS],NODE_PRE
  mov G,A
  mov [R+OPT_ONE],A
1:
  mov F,[R+OPT_ACC]
  test F,F
  jz Ljit_fail
  sub E,OP_Inc-OP_Add
  sub K,2
  jmp Lopt_binary
Lssa_negate:
Lopt_convert:
  cmp qword ptr [R+OPT_ACC],0
  je Ljit_fail
  cmp qword ptr [R+OPT_ACC],OPT_MAX
  ja Ljit_fail
  mov A,[R+OPT_ACC]
  shl A,NODE_SHIFT
  cmp byte ptr [R+OPT_NODES+A+NODE_REP],REP_FP
  jne Ljit_fail
  or byte ptr [R+OPT_NODES+A+NODE_FLAGS],NODE_NUM
  cmp E,OP_Neg
  jne 1f
  mov F,[R+OPT_ACC]
  opt_node OP_Neg
  mov [C+NODE_A],df
  mov [R+OPT_ACC],A
1:
  add K,2
  jmp Lopt_bytecode

Lopt_return:
  test qword ptr [P+FLAGS],ESCAPES+NEED_ARGS+BOUND+NEED_TARGET+IS_CLASS+DERIVED+REST_PARAM
  jnz Ljit_fail
  cmp byte ptr [R+OPT_LOOP],0
  jne Ljit_fail
  cmp qword ptr [R+OPT_SHORT],0
  je 1f
  cmp K,[R+OPT_SHORT]
  jne Ljit_fail
  cmp qword ptr [R+OPT_PRED],0
  je Ljit_fail
1:
  cmp qword ptr [R+OPT_PRED],0
  je 2f
  cmp qword ptr [R+OPT_EDGE],0
  je Lopt_passes
  cmp K,[R+OPT_EXIT]
  jne Ljit_fail
  call Lopt_selected
  mov [R+OPT_RESULT],A
  jmp Lopt_passes
2:
  cmp qword ptr [R+OPT_RESULT],0
  je 1f
  // Array and forwarding getters use their own direct call paths.
  cmp byte ptr [R+OPT_BITS],0
  jne Ljit_fail
  jmp Lopt_passes
1:
  cmp qword ptr [R+OPT_ACC],0
  je Ljit_fail
  cmp qword ptr [R+OPT_ACC],OPT_MAX
  ja Ljit_fail
  mov A,[R+OPT_ACC]
  opt_address A,A
  cmp byte ptr [A+NODE_OP],SSAOP_PICK
  je 2f
  cmp byte ptr [A+NODE_OP],SSAOP_SLOT
  jne 1f
2:
  test byte ptr [A+NODE_FLAGS],NODE_NUM
  jnz Lopt_passes
  mov byte ptr [A+NODE_REP],REP_RAW
  mov [R+OPT_RESULT],A
  jmp Lopt_passes
1:
  cmp byte ptr [A+NODE_REP],REP_RAW
  je Ljit_fail
  jmp Lopt_passes

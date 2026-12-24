  shl A,NODE_SHIFT
  add A,K
  mov [R+OPT_END],A
  xor F,F
  // Hoisted definitions are needed every iteration. Other intervals
  // end at their last instruction, the latch, or an exit.
1:
  cmp byte ptr [K+NODE_REP],REP_RAW
  jne 3f
  test byte ptr [K+NODE_FLAGS],NODE_NUM
  jnz Ljit_fail
3:
  cmp byte ptr [K+NODE_REP],REP_FP
  jne 2f
  test byte ptr [K+NODE_FLAGS],NODE_PRE
  jz 2f
  inc F
2:
  // A guarded integer remains integral under a unit step. Check the
  // phi once and omit index round trips on all matching accesses.
  ssa_require_element K,6f
  mov eax,[K+NODE_A]
  opt_address B,A
  cmp byte ptr [B+NODE_OP],SSAOP_SLOT
  je 5f
  movzx eax,byte ptr [B+NODE_OP]
  ssa_index_step A,6f
  mov eax,[B+NODE_B]
  cmp A,[R+OPT_ONE]
  jne 6f
  mov eax,[B+NODE_A]
  opt_address B,A
  cmp byte ptr [B+NODE_OP],SSAOP_SLOT
  jne 6f
5:
  mov C,[B+NODE_IMM]
  neg C
  shr C,3
  movzx eax,byte ptr [R+OPT_SLOTS+C]
  movzx ecx,byte ptr [R+OPT_PHI+C]
  cmp A,D
  je 7f
  opt_address H,A
  movzx eax,byte ptr [H+NODE_OP]
  ssa_index_step A,6f
  cmp ecx,[H+NODE_A]
  jne 6f
  mov eax,[H+NODE_B]
  cmp A,[R+OPT_ONE]
  jne 6f
7:
  or byte ptr [B+NODE_FLAGS],NODE_CHECKED
  or byte ptr [K+NODE_FLAGS],NODE_CHECKED
6:
  add K,NODE_SIZE
  cmp K,[R+OPT_END]
  jb 1b
  // Rematerialize constants in long loops if invariants alone would
  // use the entire register file.
  cmp F,13
  jbe 1f
  lea K,[R+OPT_NODES+NODE_SIZE]
2:
  cmp byte ptr [K+NODE_OP],SSAOP_CONST
  jne 3f
  mov byte ptr [K+NODE_FLAGS],0
  dec F
  cmp F,13
  jbe 1f
3:
  add K,NODE_SIZE
  cmp K,[R+OPT_END]
  jb 2b
1:
  mov A,[R+OPT_ACC]
  cmp byte ptr [R+OPT_LOOP],0
  jne 2f
  ssa_set_end A,A,OPT_LIVE_OUT
  jmp Lopt_liveness
2:
  cmp qword ptr [R+OPT_ARRAY],0
  je Lopt_intervals
  // Pure unit-step indices can live in integer registers. Keep the
  // numeric representation if a value also escapes into arithmetic,
  // an assignment, or a snapshot other than its entry slot.
  mov E,1
Lopt_stream:
  movzx eax,byte ptr [R+OPT_PHI+E]
  movzx esi,byte ptr [R+OPT_SLOTS+E]
  cmp A,B
  je Lopt_stream_next
  cmp al,[R+OPT_SNAP+E]
  jne Lopt_stream_next
  mov C,A
  shl C,NODE_SHIFT
  test byte ptr [R+OPT_NODES+C+NODE_FLAGS],NODE_CHECKED
  jz 3f
  cmp qword ptr [R+OPT_STREAMS],3
  jae Lopt_stream_next
  jmp 4f
3:
  mov D,[R+OPT_TEST]
  test D,D
  jz Lopt_stream_next
  cmp eax,[D+NODE_A]
  jne Lopt_stream_next
4:
  mov C,B
  shl C,NODE_SHIFT
  cmp byte ptr [R+OPT_NODES+C+NODE_OP],OP_Add
  jne Lopt_stream_next
  mov C,1
1:
  cmp C,E
  je 2f
  cmp al,[R+OPT_SLOTS+C]
  je Lopt_stream_next
  cmp sil,[R+OPT_SLOTS+C]
  je Lopt_stream_next
  cmp al,[R+OPT_SNAP+C]
  je Lopt_stream_next
  cmp sil,[R+OPT_SNAP+C]
  je Lopt_stream_next
2:
  inc C
  cmp C,OPT_SLOT_COUNT
  jb 1b
  lea K,[R+OPT_NODES+NODE_SIZE]
  xor F,F
  mov C,1
3:
  movzx ecx,byte ptr [K+NODE_OP]
  // Dynamic indices and shifts use the two scratch registers but
  // leave the first induction register available.
  cmp qword ptr [R+OPT_STREAMS],0
  je 4f
  cmp D,OP_BitOr
  jb 4f
  cmp D,OP_Shr
  jbe Lopt_stream_next
4:
  cmp eax,[K+NODE_B]
  je Lopt_stream_next
  cmp esi,[K+NODE_B]
  je Lopt_stream_next
  cmp C,B
  je 6f
  ssa_element D,5f
  cmp K,[R+OPT_TEST]
  jne 7f
  cmp eax,[K+NODE_A]
  jne 7f
  mov F,A
  jmp 6f
7:
  cmp eax,[K+NODE_A]
  je Lopt_stream_next
  cmp esi,[K+NODE_A]
  je Lopt_stream_next
  jmp 6f
5:
  test byte ptr [K+NODE_FLAGS],NODE_CHECKED
  jnz 6f
  cmp qword ptr [R+OPT_STREAMS],0
  jne Lopt_stream_next
6:
  add K,NODE_SIZE
  inc C
  cmp K,[R+OPT_END]
  jb 3b
  test F,F
  jz 1f
  mov [R+OPT_COUNTER],F
  shl F,NODE_SHIFT
  test byte ptr [R+OPT_NODES+F+NODE_FLAGS],NODE_CHECKED
  jnz 1f
  // A count used only by the test can reuse the second length
  // register once all index ranges have been checked.
  mov byte ptr [R+OPT_INT+A],2
  mov byte ptr [R+OPT_INT+B],18
  jmp Lopt_stream_next
1:
  mov C,[R+OPT_STREAMS]
  lea D,[rip+Lopt_gpr]
  movzx ecx,byte ptr [D+C]
  mov [R+OPT_INT+A],cl
  or D,16
  mov [R+OPT_INT+B],cl
  inc qword ptr [R+OPT_STREAMS]
Lopt_stream_next:
  inc E
  cmp E,OPT_PROP
  jb Lopt_stream
  jmp Lopt_intervals
Lopt_gpr:
  .byte 14,1,6
Lopt_intervals:
  // A pre-tested i < n or i <= n with an invariant bound gives
  // the exact number of accesses to each unit-step index.
  cmp qword ptr [R+OPT_STREAMS],0
  je 2f
  mov K,[R+OPT_TEST]
  test K,K
  jz 2f
  cmp qword ptr [R+OPT_EDGE],OP_JmpIfFalse
  jne 2f
  ssa_ascending K,2f,byte ptr [K+NODE_OP]
  mov eax,[K+NODE_B]
  opt_address C,A
  cmp byte ptr [C+NODE_OP],OP_LdaContext
  je 3f
  cmp byte ptr [C+NODE_OP],OP_LdaGlobal
  je 3f
  cmp byte ptr [C+NODE_OP],SSAOP_LENGTH
  je 3f
  cmp byte ptr [C+NODE_OP],SSAOP_PICK
  jne 4f
  cmp dword ptr [R+OPT_WRITTEN],0
  je 3f
  jmp 2f
4:
  cmp byte ptr [C+NODE_OP],SSAOP_SLOT
  jne 2f
  mov A,[C+NODE_IMM]
  neg A
  shr A,3
  movzx eax,byte ptr [R+OPT_SLOTS+A]
  cmp eax,[K+NODE_B]
  jne 2f
3:
  or byte ptr [B+NODE_FLAGS],NODE_CHECKED
  or byte ptr [C+NODE_FLAGS],NODE_CHECKED
  mov [R+OPT_TRIP],K
2:
  cmp qword ptr [R+OPT_COUNTER],0
  je 1f
  cmp qword ptr [R+OPT_TRIP],0
  je 4f
  // Keep length registers for every input still checked in the loop.
  lea K,[R+OPT_NODES+NODE_SIZE]
2:
  ssa_require_element K,5f
  mov A,[K+NODE_IMM]
  cmp dword ptr [A+NODE_C],2
  jae 5f
  mov eax,[K+NODE_A]
  cmp byte ptr [R+OPT_INT+A],0
  je 4f
5:
  add K,NODE_SIZE
  cmp K,[R+OPT_END]
  jb 2b
  jmp 1f
4:
  mov A,[R+OPT_COUNTER]
  mov byte ptr [R+OPT_INT+A],0
  shl A,NODE_SHIFT
  mov A,[R+OPT_NODES+A+NODE_IMM]
  neg A
  shr A,3
  movzx eax,byte ptr [R+OPT_SLOTS+A]
  mov byte ptr [R+OPT_INT+A],0
  mov qword ptr [R+OPT_COUNTER],0
1:
  mov E,1
3:
  movzx eax,byte ptr [R+OPT_SLOTS+E]
  movzx esi,byte ptr [R+OPT_SNAP+E]
  movzx edx,byte ptr [R+OPT_PHI+E]
  ssa_set_end D,A,OPT_LIVE_OUT
  ssa_set_end D,B,OPT_LIVE_OUT
  test C,C
  jz 4f
  mov D,C
  shl D,NODE_SHIFT
  cmp byte ptr [R+OPT_NODES+D+NODE_REP],REP_RAW
  jne 6f
  cmp A,C
  jne Ljit_fail
  cmp B,C
  jne Ljit_fail
  jmp 4f
6:
  shl A,NODE_SHIFT
  cmp byte ptr [R+OPT_NODES+A+NODE_REP],REP_RAW
  je Ljit_fail
4:
  inc E
  cmp E,OPT_SLOT_COUNT
  jb 3b
  // A read-only loop can keep its element loads as int32 when
  // every use truncates and no snapshot needs the full number.
  cmp qword ptr [R+OPT_STORE],0
  jne 4f
  cmp qword ptr [R+OPT_ARRAYS],2
  ja 4f
  cmp qword ptr [R+OPT_TRIP],0
  jne 4f
  mov A,[R+OPT_ACCESSED]
  mov [R+OPT_INTS],A
4:

// A zero-argument call on this may feed another property access. Only
// a guarded leaf can run before the last store, so misses can replay.
Lopt_this_field:
  cmp E,OP_SetNamed
  je Lopt_root_field
  cmp byte ptr [R+OPT_LOOP],0
  jne Lopt_root_field
  lea H,[K+IC_GET+2]
  lea F,[H+18]
  cmp F,[R+JIT_END]
  ja Lopt_root_field
  cmp word ptr [H],OP_Star
  jne Lopt_root_field
  cmp word ptr [H+4],OP_Call
  jne Lopt_root_field
  cmp word ptr [H+8],0
  jne Ljit_fail
  cmp qword ptr [R+OPT_PRED],0
  jne Ljit_fail
  movsx D,word ptr [H+6]
  lea T,[D+FRAME_THIS/8]
  cmp di,[K+2]
  jne Ljit_fail
  lea T,[D+FRAME_CALLEE/8]
  cmp di,[H+2]
  jne Ljit_fail
  neg T
  cmp T,OPT_PROP
  jae Ljit_fail
  mov byte ptr [R+OPT_SLOTS+T],OPT_UNDEFINED
  mov D,[R+OPT_CALLS]
  cmp D,4
  jae Ljit_fail
  opt_node OP_Call
  mov byte ptr [C+NODE_REP],REP_RAW
  mov byte ptr [C+NODE_FLAGS],NODE_PRE
  mov [C+NODE_IMM],K
  mov [R+OPT_SITES+D*8],C
  lea T,[D*8+8]
  mov [C+NODE_C],edi
  inc qword ptr [R+OPT_CALLS]
  mov qword ptr [R+JIT_LOCAL],2
  mov [R+OPT_ACC],A
  mov K,F
  jmp Lopt_bytecode
Lopt_effect:
  mov qword ptr [R+JIT_LOCAL],2
  mov [R+OPT_EFFECT],K
  add K,IC_SET+2
  cmp word ptr [K],OP_LdaUndefined
  jne 1f
  add K,2
1:
  cmp word ptr [K],OP_Return
  jne Ljit_fail
  jmp Lopt_return
Lopt_own:
  xor T,T
  mov cx,[K+4]
1:
  cmp T,[R+OPT_FIELDS]
  jae 3f
  mov A,[R+OPT_FIELD+T*8]
  cmp cx,[A+4]
  je 2f
  mov B,[K+10]
  cmp B,[A+10]
  jne Ljit_fail
  mov esi,[K+6]
  cmp esi,[A+6]
  je Ljit_fail
  inc T
  jmp 1b
3:
  cmp T,OPT_SLOT_COUNT-OPT_PROP
  jae Ljit_fail
  cmp dword ptr [K+6],0
  jle Ljit_fail
  mov [R+OPT_FIELD+T*8],K
  inc qword ptr [R+OPT_FIELDS]
2:
  cmp E,OP_SetNamed
  jne 4f
  cmp byte ptr [R+OPT_LOOP],0
  jne 4f
  // A final store shares the input shape guard and field offset.
  mov A,[R+OPT_FIELD+T*8]
  mov eax,[A+6]
  mov [R+OPT_COMMIT],A
  jmp Lopt_effect
4:
  add T,OPT_PROP
  jmp Lopt_read
Lopt_nested:
  // A second guarded load may consume the object from the first.
  // Neither link can be mutated by this region.
  cmp E,OP_GetNamed
  jne Ljit_fail
  cmp qword ptr [R+OPT_PRED],0
  jne Ljit_fail
  cmp A,[R+OPT_PARENT_ID]
  jne 3f
  jmp Lopt_own
3:
  cmp al,[R+OPT_SLOTS+OPT_PROP]
  jne Ljit_fail
  cmp qword ptr [R+OPT_FIELDS],1
  jne Ljit_fail
  cmp qword ptr [R+OPT_PARENT],0
  jne Ljit_fail
  cmp byte ptr [R+OPT_WRITTEN],0
  jne Ljit_fail
  cmp byte ptr [R+OPT_LOOP],0
  jne 4f
  // A tail method call may reuse the incoming arguments when each
  // formal is forwarded in order. Check every move before eliding it.
  mov F,[P+FNDESC_NPARAMS]
  cmp F,8
  ja 4f
  lea H,[K+IC_GET+2]
  lea T,[H+F*8+20]
  cmp T,[R+JIT_END]
  ja 4f
  cmp dword ptr [K+6],IC_ARRAY_SLOT
  jne 7f
  cmp F,1
  ja 4f
  cmp word ptr [T-2],OP_LdaUndefined
  jne 7f
  cmp T,[R+JIT_END]
  jae 4f
  cmp word ptr [T],OP_Return
  jne 4f
  jmp 8f
7:
  cmp word ptr [T-2],OP_Return
  jne 4f
8:
  cmp word ptr [T-16],OP_Call
  jne 4f
  cmp word ptr [H],OP_Star
  jne Ljit_fail
  movsx D,word ptr [T-14]
  lea B,[D+FRAME_THIS/8]
  cmp si,[K+2]
  jne Ljit_fail
  lea B,[D+FRAME_CALLEE/8]
  cmp si,[H+2]
  jne Ljit_fail
  cmp [T-12],xf
  jne Ljit_fail
  xor C,C
  add H,4
5:
  test F,F
  jz 6f
  dec C
  dec D
  cmp word ptr [H],OP_Ldar
  jne Ljit_fail
  cmp dx,[H+2]
  jne Ljit_fail
  cmp word ptr [H+4],OP_Star
  jne Ljit_fail
  cmp cx,[H+6]
  jne Ljit_fail
  mov B,C
  neg B
  cmp byte ptr [R+OPT_SLOTS+B],0
  jne Ljit_fail
  add H,8
  dec F
  jmp 5b
6:
  mov [R+OPT_ACC],A
  opt_address B,A
  mov byte ptr [B+NODE_REP],REP_RAW
  mov [R+OPT_RESULT],B
  mov [R+OPT_METHOD],K
  mov qword ptr [R+JIT_LOCAL],2
  jmp Lopt_return
4:
  cmp dword ptr [K+6],0
  jle Ljit_fail
  mov [R+OPT_PARENT_ID],A
  opt_address B,A
  mov byte ptr [B+NODE_OP],SSAOP_CHAIN
  mov byte ptr [B+NODE_REP],REP_RAW
  and byte ptr [B+NODE_FLAGS],~NODE_PHI
  mov A,[R+OPT_FIELD]
  mov [R+OPT_PARENT],A
  mov [R+OPT_FIELD],K
  mov byte ptr [R+OPT_SLOTS+OPT_PROP],0
  mov T,OPT_PROP
  jmp Lopt_read

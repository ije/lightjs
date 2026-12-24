// H..A is code outside the optimized path. Count every possible
// register operand, even when an immediate has the same encoding.
// Sets OPT_LIVE bits by slot. Preserves A and R. Clobbers H, D and flags.
Lopt_live:
  cmp H,A
  jae 2f
1:
  movzx ecx,word ptr [H]
  neg cx
  cmp D,OPT_PROP
  jae 3f
  mov byte ptr [R+OPT_LIVE+D],1
3:
  add H,2
  cmp H,A
  jb 1b
2:
  ret

Lssa_latch:
  cmp qword ptr [R+OPT_EXIT],0
  je Ljit_fail
  lea A,[K+JMPLOOP_SIZE+2]
  cmp A,[R+JIT_END]
  jne Ljit_fail
  movsxd A,dword ptr [K+2]
  lea A,[K+A*2+6]
  cmp A,[R+JIT_FIRST]
  jne Ljit_fail
  lea T,[R+OPT_SLOTS]
  mov D,OPT_SLOT_COUNT
  mov al,OPT_UNDEFINED
  repne scasb
  je Ljit_fail
  mov A,[R+OPT_FIELD]
  test A,A
  jz 1f
  cmp qword ptr [R+OPT_ARRAY2],0
  je 2f
  cmp dword ptr [R+OPT_WRITTEN],0
  jne Ljit_fail
2:
  mov T,[R+OPT_RECEIVER]
  cmp T,FRAME_THIS
  je 1f
  neg T
  shr T,3
  mov al,[R+OPT_SLOTS+T]
  cmp al,[R+OPT_PHI+T]
  jne Ljit_fail
1:
  // Named locals after the parameters have only explicit references.
  // Above them are expression temporaries. Keep loop inputs, but drop
  // final definitions never needed by an exit or a skipped arm.
  mov A,[P+FNDESC_CODE]
  cmp word ptr [A],OP_Undefs
  jne 2f
  mov C,[P+FNDESC_CONSTS]
  cmp qword ptr [C+CODE_HDR_HANDLERS],0
  jne 2f
  movzx de,word ptr [A+4]
  add E,[P+FNDESC_NPARAMS]
  mov H,A
  mov A,[R+JIT_FIRST]
  call Lopt_live
  mov H,[R+JIT_END]
  mov A,[P+FNDESC_CODE_END]
  call Lopt_live
  mov C,[P+FNDESC_NPARAMS]
1:
  inc C
  cmp C,OPT_PROP
  jae 2f
  cmp byte ptr [R+OPT_PHI+C],0
  jne 1b
  cmp C,E
  ja 3f
  cmp byte ptr [R+OPT_LIVE+C],0
  jne 1b
3:
  mov byte ptr [R+OPT_SLOTS+C],0
  mov byte ptr [R+OPT_SNAP+C],0
  jmp 1b
2:
  // Fall through to Lopt_passes.

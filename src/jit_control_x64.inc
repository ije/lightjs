// K points to the branch, A holds its opcode. Internal edges are
// linked in Ljit_finish. External edges leave with the target PC in J.
Ljit_jump:
  movsxd B,dword ptr [K+2]
  lea B,[K+B*2+6]
  mov [R+JIT_TMP],B
  cmp A,OP_Jmp
  je Ljit_unconditional
  cmp A,OP_JmpLoop
  jne Ljit_conditional
#ifndef LJS_VM_NOOPT
  // Record this loop's fallthrough alongside the branch fixups.
  mov B,[R+JIT_NEXT]
  cmp B,[R+JIT_END]
  jae Ljit_loop_tick
  jit_edge 0
Ljit_loop_tick:
  // The interpreter owns the last tick, including the tier-up attempt.
  lea A,[K+6]
  sub A,S
  jit_template_begin
    dec dword ptr [S+JIT_DISP32]
    jnz 1f
    inc dword ptr [S+JIT_DISP32]
1:
  jit_template_end
  mov [J-4],eax
  mov [J-13],eax
  add byte ptr [J-8],JIT_STEP_SIZE
  jit_leave K
#endif
  jit_poll
  jmp Ljit_unconditional
Ljit_conditional:
  jit_boolean
  jit_template_begin
    test eax,eax
  jit_template_end
  mov word ptr [J],0x850f
  cmp word ptr [K],OP_JmpIfTrue
  je 1f
  mov byte ptr [J+1],0x84
1:
  add J,2
  jmp Ljit_jump_target
Ljit_fused:
  movsxd B,dword ptr [K+2]
  lea B,[K+B*2+6]
  mov [R+JIT_TMP],B
  jit_template_begin
    mov A,[K+FRAME_CONSTS]
    mov A,[A+CODE_HDR_DESC]
    cmp qword ptr [A+FNDESC_UNFUSED],0
  jit_template_end
  mov word ptr [J],0x840f
  add J,2
  jmp Ljit_jump_target
Ljit_arrays:
  movsxd B,dword ptr [K+2]
  lea B,[K+B*2+6]
  mov [R+JIT_TMP],B
  jit_template_begin
    cmp qword ptr [S+ITERATION_CHANGED],0
  jit_template_end
  mov word ptr [J],0x840f
  add J,2
  jmp Ljit_jump_target
// Branch on a nullish accumulator.
Ljit_nullish:
  movsxd B,dword ptr [K+2]
  lea B,[K+B*2+6]
  mov [R+JIT_TMP],B
  jit_template_begin
    mov A,R
    sub A,[S+JIT_AT_TAG]
    cmp A,1
  jit_template_end
  mov word ptr [J],0x860f
  cmp word ptr [K],OP_JmpIfNullish
  je 1f
  mov byte ptr [J+1],0x87
1:
  add J,2
  jmp Ljit_jump_target
// The helper leaves ZF set at the end of the iteration.
Ljit_iteration:
  movsxd B,dword ptr [K+4]
  lea B,[K+B*2+8]
  mov [R+JIT_TMP],B
  jit_pc K
  cmp A,OP_IterNext
  jne 1f
  jit_runtime Ljit_iterate
  jmp 2f
1:
  jit_runtime Ljit_enumerate
2:
  mov word ptr [J],0x840f
  add J,2
  jmp Ljit_jump_target
Ljit_unconditional:
  mov byte ptr [J],0xe9
  inc J
Ljit_jump_target:
  mov B,[R+JIT_TMP]
  cmp B,[R+JIT_FIRST]
  jb Ljit_external_jump
  cmp B,[R+JIT_END]
  ja Ljit_external_jump
  jit_edge J
  add J,4
#ifndef LJS_VM_NOOPT
  cmp word ptr [K],OP_JmpIfTrue
  jb Ljit_next
  cmp word ptr [K],OP_JmpIfFalse
  ja Ljit_next
  // Profile for Lopt_guard.
  lea A,[K+6]
  sub A,S
  jit_template_begin
    inc dword ptr [S+JIT_DISP32]
  jit_template_end
  mov [J-4],eax
#endif
  jmp Ljit_next
Ljit_external_jump:
  mov A,[R+JIT_OP]
  cmp A,OP_Jmp
  je Ljit_drop_jump
  cmp A,OP_JmpLoop
  je Ljit_drop_jump
  xor byte ptr [J-1],1
  mov dword ptr [J],JIT_STEP_SIZE
  add J,4
  jmp Ljit_jump_exit
Ljit_drop_jump:
  dec J
Ljit_jump_exit:
  jit_continue B
  jmp Ljit_next

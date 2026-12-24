// K = node, T = nodes. Scratch A-C, xmm0 and flags.
.macro opt_fold_inputs
  ssa_bitwise 6f,6f,byte ptr [K+NODE_OP]
  mov eax,[K+NODE_B]
  shl A,NODE_SHIFT
  cmp byte ptr [T+A+NODE_OP],SSAOP_CONST
  jne 6f
  mov A,[T+A+NODE_IMM]
  ssa_int32
  jne 6f
  mov [K+NODE_IMM],esi
  mov byte ptr [K+NODE_BASE],4
  mov dword ptr [K+NODE_B],0
6:
.endm

.macro opt_unused
  cmp A,SSAOP_CONST
  eq Lssa_drop_unused
.endm

// Track integer-only uses after dead results and immediate inputs are gone.
.macro opt_live_uses
  ssa_uses K,2f
  cmp byte ptr [K+NODE_OP],OP_GetKeyed
  jne Lssa_live_next
  mov A,[K+NODE_IMM]
  cmp dword ptr [A+NODE_NEXT],0
  jne 4f
  movzx eax,byte ptr [K+NODE_FLAGS]
  ssa_low_only A,4f
  ssa_interval G,F,E
  cmp dword ptr [G+INTERVAL_END],OPT_LIVE_OUT
  jne Lssa_live_next
4:
  mov byte ptr [R+OPT_INTS],0
  jmp Lssa_live_next
2:
  // A snapshot, phi or numeric use observes the full double.
  test byte ptr [K+NODE_FLAGS],NODE_FULL
  jnz Lssa_live_next
  ssa_interval G,F,E
  cmp dword ptr [G+INTERVAL_END],OPT_LIVE_OUT
  je Lssa_live_next
  mov byte ptr [R+OPT_WORD+E],1
  or byte ptr [K+NODE_FLAGS],NODE_CHECKED
.endm

// Pinned preheader values occupy registers throughout the loop.
.macro opt_count_pinned
  cmp byte ptr [K+NODE_REP],REP_FP
  jne 4f
  test byte ptr [K+NODE_FLAGS],NODE_PRE
  jz 4f
  inc qword ptr [R+OPT_PINNED]
4:
.endm

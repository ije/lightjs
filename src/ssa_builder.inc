// The count is the highest allocated id. Check the next id before
// publishing it. Zero remains the missing-input sentinel.
// Clobbers id, node and flags. Keep op outside both outputs.
.macro ssa_append id,node,op
  ld(\id,SSA_CONTEXT,OPT_COUNT)
  plus(\id,1)
#ifdef __aarch64__
  ld(\node,CTX,OPT_LIMIT)
  cmp \id,\node
#else
  cmp \id,OPT_MAX+1
#endif
  hs SSA_FAIL
  st(\id,SSA_CONTEXT,OPT_COUNT)
#ifdef __aarch64__
  ssa_address \node,x26,\id
  strb \op,[\node,NODE_OP]
#else
  mov \node,\id
  opt_address \node,\node
  mov byte ptr [\node+NODE_OP],\op
#endif
.endm

// kind starts at opcode - OP_GetTyped + 1. Loads and stores share
// one-based kinds. On x64 clamped stores need the generic conversion.
// Stores update kind in place. Only kind and flags can change.
.macro ssa_typed_kind kind,load
  cmp \kind,SSA_TYPED_KINDS
  ls \load
  minus(\kind,SSA_TYPED_KINDS)
#ifndef __aarch64__
  cmp \kind,SSA_UINT8_CLAMPED
  eq SSA_FAIL
#endif
.endm

// Search recent invariants by opcode and exact payload E, including
// the sign of zero. On hit, A = id. Scratch A-D, F, flags and x64 T.
#define SSA_LOOKBACK 64
.macro ssa_invariant op,hit
#ifndef __aarch64__
  lea T,[R+OPT_NODES]
#endif
  ld(A,SSA_CONTEXT,OPT_COUNT)
  mov F,A
  shlq(F,NODE_SHIFT)
  plus(F,SSA_NODES)
  imm(D,SSA_LOOKBACK)
981:
  jz(A,983f)
  byte(b,F,NODE_OP)
  cmp B,\op
  ne 982f
  ld(C,F,NODE_IMM)
  cmp C,E
  eq \hit
982:
  minus(F,NODE_SIZE)
  minus(A,1)
  minus(D,1)
  jnz(D,981b)
983:
.endm

// A numeric guard must survive deletion of its arithmetic result.
// Keep both ids and op live across marks. Clobbers G, H and flags.
.macro ssa_math lhs,rhs,op
  ssa_mark_pair SSA_NODES,\lhs,\rhs,NODE_NUM
  cmp \op,OP_Mod
  ne 986f
  ssa_mark_pair SSA_NODES,\lhs,\rhs,NODE_INDEX
986:
.endm

// Return the literal id in A. Only numbers can reuse a constant.
// Scratch A-H, flags and d0/xmm0. x64 also uses T for the node base.
Lopt_const:
#ifdef __aarch64__
  mov x3,BCP
  ldr x4,[CTX,OPT_DESC]
  bl Lopt_literal
  b Lopt_result
// Constructors also decode literals from a different descriptor.
Lopt_literal:
  op_literal x3,x4
  mov E,A
  cmp E,JS_TAG
  hs Lopt_new_constant
#else
  cmp E,OP_LdaSmi
  jae 1f
  cmp E,OP_LdaUndefined
  jne Ljit_fail
  sub K,2
  jmp 2f
1:
  op_literal K,P
  mov E,A
  mov A,Tag
  cmp E,A
  jb 1f
  // A declaration in a loop body resets its variable. It has no value
  // that the graph can use until the next assignment.
2:
  cmp byte ptr [R+OPT_LOOP],0
  je Ljit_fail
  mov A,OPT_UNDEFINED
  jmp Lopt_acc
1:
#endif
  ssa_invariant SSAOP_CONST,Lssa_constant_id
Lopt_new_constant:
#ifdef __aarch64__
  str x30,[sp,-16]!
  mov w0,SSAOP_CONST
  bl Lopt_input
  mov w1,NODE_PRE
  strb w1,[x5,NODE_FLAGS]
  ldr x30,[sp],16
#else
  opt_node SSAOP_CONST
  mov [C+NODE_IMM],E
  mov byte ptr [C+NODE_FLAGS],NODE_PRE
#endif
Lssa_constant_id:
#ifdef __aarch64__
  ret
#else
  // Inc and Dec use a binary operation with this constant.
  mov C,One
  cmp E,C
  jne Lopt_acc
  mov [R+OPT_ONE],A
Lopt_acc:
  mov [R+OPT_ACC],A
  add K,4
  jmp Lopt_bytecode
#endif

#if OP_Shr+1 != OP_TestLt || OP_Inc+1 != OP_Dec
#error "SSA dispatch needs contiguous arithmetic, comparison and step ranges"
#endif

#ifdef __aarch64__
#define SSA_OPCODE w28
#include "opt_ssa_arm64.inc"
#else
#define SSA_OPCODE E
// Ljit_compile passes K at the first opcode, J at the output and R at
// the arena. Ljit_fail returns the entry pointed to by JIT_SLOT. At run
// time opt_miss can return to a direct caller or jump to the baseline.
Lopt_build:
  lea T,[R+OPT_COUNT]
  xor eax,eax
  mov D,(JIT_MAP-OPT_COUNT)/8
  rep stosq
  lea A,[P+FNDESC_JIT]
  cmp A,[R+JIT_SLOT]
  setne byte ptr [R+OPT_LOOP]
  mov qword ptr [R+OPT_PROFILE],OPT_LOOP_THRESHOLD
#endif

// BCP (ARM64) or K (x64) points at the opcode. Check the active
// region before decoding. Handlers advance the PC and return here.
// Returns and loop latches finish the graph at Lopt_passes.
Lopt_bytecode:
#ifdef __aarch64__
  ldr x9,[CTX,OPT_DESC]
  ldr x9,[x9,FNDESC_CODE_END]
  cmp BCP,x9
#else
  cmp K,[R+JIT_END]
#endif
  hs SSA_FAIL
#ifdef __aarch64__
#include "opt_region_arm64.inc"
#else
  movzx de,word ptr [K]
  // Only a short list of instructions can extend a pending predicate.
  cmp qword ptr [R+OPT_PRED],0
  je Lssa_dispatch
  cmp E,OP_Jmp
  je Lopt_else
  cmp E,OP_Star
  je Lopt_star
  cmp E,OP_Ldar
  je Lopt_register
  cmp E,OP_GetNamed
  je Lopt_field
  cmp E,OP_Return
  je Lopt_return
  jmp Ljit_fail
#endif
Lssa_dispatch:
  cmp SSA_OPCODE,OP_LdaConst
  ls Lopt_const
  cmp SSA_OPCODE,OP_Ldar
  eq Lopt_ldar
  cmp SSA_OPCODE,OP_Star
  eq Lopt_star
  cmp SSA_OPCODE,OP_Mov
  eq Lopt_mov
  cmp SSA_OPCODE,OP_Undefs
  eq Lopt_undefs
  cmp SSA_OPCODE,OP_Add
  lo Lssa_extended
  cmp SSA_OPCODE,OP_Shr
  ls Lopt_math
  cmp SSA_OPCODE,OP_TestSne
  ls Lopt_test
  cmp SSA_OPCODE,OP_Inc
  lo Lssa_extended
  cmp SSA_OPCODE,OP_Dec
  ls Lopt_step
  cmp SSA_OPCODE,OP_Neg
  eq Lssa_negate
  cmp SSA_OPCODE,OP_ToNumeric
  eq Lopt_convert
  cmp SSA_OPCODE,OP_KeyPrimitive
  eq Lssa_key
  cmp SSA_OPCODE,OP_JmpLoop
  eq Lssa_latch
  cmp SSA_OPCODE,OP_Return
  eq Lopt_return
  cmp SSA_OPCODE,OP_GetArrayLength
  eq Lssa_element
  cmp SSA_OPCODE,OP_GetKeyed
  eq Lssa_element
  ssa_keyed_store SSA_OPCODE,Lssa_element
  cmp SSA_OPCODE,OP_GetTyped
  lo Lssa_extended
  cmp SSA_OPCODE,OP_SetTyped+SSA_TYPED_KINDS
  lo Lssa_typed
#undef SSA_OPCODE

Lssa_extended:
#ifdef __aarch64__
#include "opt_bytecode_arm64.inc"
#include "opt_control_arm64.inc"
#include "opt_loop_build_arm64.inc"
#include "opt_construct_arm64.inc"
#include "opt_inline_arm64.inc"
#include "opt_methods_arm64.inc"
#include "opt_getters_arm64.inc"
#include "opt_ways_arm64.inc"
#include "opt_size_arm64.inc"
#include "opt_super_arm64.inc"
#include "opt_fields_arm64.inc"
#include "opt_scope_arm64.inc"
#include "opt_view_arm64.inc"
#include "opt_pattern_arm64.inc"
#include "opt_iterate_arm64.inc"
#include "opt_renew_arm64.inc"
#include "opt_arguments_arm64.inc"
#include "opt_elements_arm64.inc"
#include "opt_guess_arm64.inc"
#include "opt_bigint_arm64.inc"
#else
#include "opt_ssa_x64.inc"
#include "opt_inline_x64.inc"
#include "opt_inputs_x64.inc"
#include "opt_loop_build_x64.inc"
#endif

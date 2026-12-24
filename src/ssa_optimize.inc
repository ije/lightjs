// Record a use by a snapshot, loop edge or scheduled instruction.
// Position is explicit on ARM64. x64 uses OPT_LIVE_OUT for escaping ids.
// Scratch dst (may alias id) and x64 flags.
.macro ssa_set_end dst,id,pos
#ifdef __aarch64__
  ssa_interval \dst,x27,\id
  str \pos,[\dst,INTERVAL_END]
#else
  .ifnc \dst,\id
    mov \dst,\id
  .endif
  shl \dst,INTERVAL_SHIFT
  mov dword ptr [R+OPT_INTERVAL+\dst+INTERVAL_END],\pos
#endif
.endm

// Bitwise OR through unsigned shift truncate both inputs. Only flags change.
.macro ssa_bitwise below,above,op:vararg
  cmp \op,OP_BitOr
  lo \below
  cmp \op,OP_Shr
  hi \above
.endm

// Consume NODE_FLAGS. A full-width use overrides any low-word uses.
.macro ssa_low_only flags,other
  mask(\flags,NODE_LOW|NODE_FULL)
  cmp \flags,NODE_LOW
  ne \other
.endm

// Propagate uses backward. ARM64 needs these flags before widening.
// x64 does this in the liveness walk after folding immediate operands.
// Keep node and SSA_NODES. Scratch A-D, G, H and flags.
.macro ssa_uses node,done
  byte(a,\node,NODE_OP)
  ld32(b,\node,NODE_A)
  ld32(c,\node,NODE_B)
  ssa_bitwise 971f,972f,A
  ssa_mark SSA_NODES,B,NODE_LOW
#ifndef __aarch64__
  jz(C,\done) // Folded immediate.
#endif
  ssa_mark SSA_NODES,C,NODE_LOW
  jump \done
972:
  cmp A,OP_TestGe
  hi 974f
  // An index use of a shared literal says nothing about the other input.
  ssa_address G,SSA_NODES,B
  byte(d,G,NODE_OP)
  cmp D,SSAOP_CONST
  eq 974f
  byte(d,G,NODE_FLAGS)
  ssa_address G,SSA_NODES,C
  byte(h,G,NODE_OP)
  cmp H,SSAOP_CONST
  eq 974f
  byte(h,G,NODE_FLAGS)
  bits(D,H)
  mask(D,NODE_INDEX)
  jump 973f
971:
  cmp A,OP_Add
  lo 974f
  cmp A,OP_Mul
  hi 974f
  byte(d,\node,NODE_FLAGS)
  mask(D,NODE_INDEX|NODE_LOW)
973:
  jz(D,977f)
  ssa_mark_pair SSA_NODES,B,C,NODE_INDEX
977:
#ifdef __aarch64__
  // A sum can stay narrow until its representation is selected.
  cmp A,OP_Mul
  lo \done
#endif
974:
  jz(B,975f)
  ssa_mark SSA_NODES,B,NODE_FULL
975:
  jz(C,976f)
  ssa_mark SSA_NODES,C,NODE_FULL
976:
.endm

// Match i < bound or i <= bound with a back edge that writes i + 1.
// ARM64 records the back edge in INTERVAL_MOVE. x64 finds it by slot
// and keeps the slot node in B for the range guard. Scratch A-D and flags.
.macro ssa_ascending test,other,op:vararg
  cmp \op,OP_TestLt
#ifdef __aarch64__
  ccmp \op,OP_TestLe,4,NE
#else
  eq 985f
  cmp \op,OP_TestLe
#endif
  ne \other
985:
  ld32(a,\test,NODE_A)
#ifdef __aarch64__
  ssa_interval C,x27,A
  ld32(c,C,INTERVAL_MOVE)
  opt_node C,C
  ldrb w3,[C,NODE_OP]
  cmp w3,OP_Inc
#else
  mov D,A
  opt_address B,D
  cmp byte ptr [B+NODE_OP],SSAOP_SLOT
  jne \other
  mov C,[B+NODE_IMM]
  neg C
  shr C,3
  movzx edx,byte ptr [R+OPT_SLOTS+C]
  opt_address C,C
  cmp byte ptr [C+NODE_OP],OP_Add
#endif
  ne \other
  ld32(d,C,NODE_A)
  cmp D,A
  ne \other
#ifndef __aarch64__
  mov eax,[C+NODE_B]
  cmp A,[R+OPT_ONE]
  jne \other
#endif
.endm

#if OP_Sub != OP_Add+1 || OP_SetKeyed != OP_GetKeyed+1
#error "SSA index and element tests require adjacent opcodes"
#endif

// For an index of the form i +/- offset, check the operator first.
// Scratch tmp and flags. On x64 tmp holds the opcode on entry.
.macro ssa_index_step tmp,other,op
#ifdef __aarch64__
  sub \tmp,\op,OP_Add
#else
  sub \tmp,OP_Add
#endif
  cmp \tmp,OP_Sub-OP_Add
  hi \other
.endm

// Skip non-element nodes. Preserve node. Scratch flags and ARM64 w0
// (0 for a load, 1 for a store).
.macro ssa_require_element node,other
#ifdef __aarch64__
  ldrb w0,[\node,NODE_OP]
  sub w0,w0,OP_GetKeyed
  cmp w0,OP_SetKeyed-OP_GetKeyed
  hi \other
#else
  cmp byte ptr [\node+NODE_OP],OP_GetKeyed
  eq 985f
  cmp byte ptr [\node+NODE_OP],OP_SetKeyed
  ne \other
985:
#endif
.endm

// The graph is closed. Read the final id once before
// choosing representations and seeding live-out intervals.
Lopt_passes:
#ifdef __aarch64__
  ldr x0,[CTX,OPT_DIAMOND]
  cbnz x0,Lopt_fail
  ldr x0,[CTX,OPT_ARMS]
  cbnz x0,Lopt_fail
  ld(x28,SSA_CONTEXT,OPT_COUNT)
#include "opt_reuse_arm64.inc"
#include "opt_passes_arm64.inc"
#include "opt_forms_arm64.inc"
#include "opt_loops_arm64.inc"
#include "opt_virtual_arm64.inc"
#else
  // K switches from bytecode to nodes. Keep P, J and R.
  lea K,[R+OPT_NODES+NODE_SIZE]
  ld(A,SSA_CONTEXT,OPT_COUNT)
#include "opt_loops_x64.inc"
#endif

// The backward walk also removes dead results. Fold live nodes before
// extending their inputs so a folded operand cannot keep its definition.
// Scratch A-D, G, H, flags and the target's fold registers.
#ifdef __aarch64__
#include "opt_liveness_arm64.inc"
#define SSA_ID x8
#define SSA_NODE x9
#define SSA_INTERVALS x27
#define SSA_INPUTS NODE_A,NODE_B,NODE_C
#else
#include "opt_liveness_x64.inc"
#define SSA_ID E
#define SSA_NODE K
#define SSA_INTERVALS F
// NODE_C is backend metadata on x64.
#define SSA_INPUTS NODE_A,NODE_B
#endif

Lopt_liveness:
#ifdef __aarch64__
  // Seed the back edge before any earlier use can shorten its range.
  mov x8,x28
1:
  ssa_interval x0,x27,x8
  str wzr,[x0,INTERVAL_SPILL]
  ldr w0,[x0,INTERVAL_MOVE]
  cbz x0,2f
  ssa_set_end x0,x0,w8
2:
  subs x8,x8,1
  b.NE 1b
  mov x8,x28
#else
  // Exit and latch intervals already contain OPT_LIVE_OUT.
  lea T,[R+OPT_NODES]
  lea F,[R+OPT_INTERVAL]
  mov K,[R+OPT_END]
  mov E,[R+OPT_COUNT]
#endif
Lssa_live_node:
#ifdef __aarch64__
  opt_node SSA_NODE,SSA_ID
#else
  minus(SSA_NODE,NODE_SIZE)
#endif
  ssa_interval G,SSA_INTERVALS,SSA_ID
#ifdef __aarch64__
  // Scheduling will rebuild the endpoints.
  ldr w1,[G,INTERVAL_END]
  str wzr,[G,INTERVAL_END]
  cbnz w1,Lssa_live_inputs
#else
  cmp dword ptr [G+INTERVAL_END],0
  jne Lssa_live_inputs
  mov [G+INTERVAL_END],de
#endif
  byte(a,SSA_NODE,NODE_OP)
  opt_unused
  // Remove pure arithmetic. Keep guards and effects even without uses.
  cmp A,OP_Add
  lo Lssa_live_inputs
  cmp A,OP_Shr
  ls Lssa_drop_unused
  cmp A,OP_Neg
  eq Lssa_drop_unused
  cmp A,SSAOP_SUM3
  ne Lssa_live_inputs
Lssa_drop_unused:
  ssa_drop SSA_NODE
  jump Lssa_live_next
Lssa_live_inputs:
  opt_fold_inputs
  // The first use seen is the last use. Keep any later exit or latch.
  mov D,SSA_ID
  .irp offset,SSA_INPUTS
    ld32(a,SSA_NODE,\offset)
    jz(A,984f)
    ssa_interval G,SSA_INTERVALS,A
    ld32(h,G,INTERVAL_END)
    jnz(H,984f)
    st32(d,G,INTERVAL_END)
984:
  .endr
#ifdef __aarch64__
  ldr w0,[x9,NODE_SNAP]
  cbz w0,Lssa_live_next
  mov w7,w8
  bl Lopt_snapshot_uses
#else
  opt_live_uses
#endif
Lssa_live_next:
#ifdef __aarch64__
  subs SSA_ID,SSA_ID,1
#else
  opt_count_pinned
  dec SSA_ID
#endif
  ne Lssa_live_node

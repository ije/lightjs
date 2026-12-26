// Both targets optimize the region selected by the baseline JIT.
// Include order is execution order where a pass falls through.
#include "ssa.inc"
#ifdef __aarch64__
#include "opt_arm64.inc"
#define SSA_CONTEXT CTX
#define SSA_NODES x26
#define SSA_FAIL Lopt_fail
#else
#include "opt_x64.inc"
#define SSA_CONTEXT R
#define SSA_NODES T
#define SSA_FAIL Ljit_fail
#endif

#include "ssa_builder.inc"
#include "ssa_optimize.inc"
#include "ssa_liveness.inc"

// From here the backend owns scheduling, allocation, exits and emission.
#ifdef __aarch64__
#include "opt_schedule_arm64.inc"
#include "opt_regalloc_arm64.inc"
#include "opt_operands_arm64.inc"
#include "opt_exit_arm64.inc"
#include "opt_facts_arm64.inc"
#include "opt_emit_arm64.inc"
#include "opt_defer_arm64.inc"
#include "num_arm64.inc"
#else
#include "opt_regalloc_x64.inc"
#include "opt_emit_guards_x64.inc"
#include "opt_emit_bounds_x64.inc"
#include "opt_emit_x64.inc"
#include "opt_emit_elements_x64.inc"
#include "opt_emit_control_x64.inc"
#include "opt_exit_x64.inc"
#include "opt_encode_x64.inc"
#endif

// A full collection for the host. Finish a pending sweep so the new marks
// start from clean tags.
Lhost_gc:
  imm(A,POOL_IDLE)
  st(A,S,POOL_KEEP)
  invoke(Lcollect)
  imm(A,Tag)
  jump Ldispatch_done

// Clobbers: A, B, C, D, E, F, G, H, T
Lcollect:
  entry
  keep(P,K)
  keep(J,R)
  ld(A,S,POOL_FREE)
  cmp A,-1
  eq 2f
1:
  ld(A,S,POOL_SWEEP)
  cmp A,0
  eq 1f
  invoke(Lpool_sweep)
  jump 1b
1:
  invoke(Lpool_mark)
2:
  take(J,R)
  take(P,K)
  leave

#include "gc_allocate.inc"
#include "gc_mark.inc"
#include "gc_drain.inc"
#include "gc_sweep.inc"
#include "gc_trim.inc"
#if POOL_WORKERS
#include "gc_copy_arm64.inc"
#endif

// A full collection for the host. It does nothing before the first cell.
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
  ld(A,S,POOL_START)
  ld(B,S,POOL_FRESH)
  cmp A,B
  eq 2f
  invoke(Lpool_mark)
2:
  take(J,R)
  take(P,K)
  leave

#include "gc_allocate.inc"
#include "gc_mark.inc"
#include "gc_drain.inc"
#include "gc_trim.inc"
#if POOL_COPY
#include "gc_copy_arm64.inc"
#endif

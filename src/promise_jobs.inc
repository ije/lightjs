// The microtask queue.

// Allocate a promise job that keeps the async context.
// In: nothing
// Out: C = raw cell with state 0, for the caller to fill
// Clobbers: A, B, D, E
// Preserves: F, G, H, T, P, K, J, S, R
Lallocate_job:
  ld(E,S,REALM_ROOT)
  ld(E,E,TASK_CONTEXT)
  imm(B,48)
  imm32 D,KIND_UNKNOWN
  jz(E,Lallocate_as)
  entry
  keep(E,E)
  imm(B,JOB_CONTEXT+8)
  allocate_object KIND_UNKNOWN
  take(E,D)
  st(E,C,JOB_CONTEXT)
  imm(D,JOB_SCOPED)
  st(D,C,JOB_STATE)
  leave

Lqueue_microtask:
  keep(A,A)
  invoke(Lallocate_job)
  take(A,B)
  mov D,C
  st(A,D,JOB_VALUE)
  ld(B,D,JOB_STATE)
  plus(B,JOB_MICROTASK)
  st(B,D,JOB_STATE)
  invoke(Lenqueue_job)
  imm(A,Tag)
  jump Ldispatch_done

// Realms share their agent's FIFO. Each job belongs to its allocating realm.
Lenqueue_job:
  imm(E,0)
  st(E,D,0)
  ld(F,S,REALM_ROOT)
  ld(E,F,JOBS_TAIL)
  st(D,F,JOBS_TAIL)
  cmp E,0
  eq 1f
  st(D,E,0)
  ret
1:
  st(D,F,JOBS_HEAD)
  ret

// In: nothing
// Out: the microtask queue is empty
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Ldrain_jobs:
  entry
  keep(S,P)
  keep(K,K)
1:
  // Each job ends the lifetime of objects kept by WeakRef.
  ld(D,S,REALM_ROOT)
  ld(R,D,WEAK_EPOCH)
  plus(R,1)
  st(R,D,WEAK_EPOCH)
  ld(R,D,JOBS_HEAD)
  cmp R,0
  eq 9f
  ld(A,R,0)
  st(A,D,JOBS_HEAD)
  cmp A,0
  ne 2f
  st(A,D,JOBS_TAIL)
2:
  ld(B,D,REALM_NEXT)
  cmp B,0
  eq 2f
  mov B,R
  invoke(Lrealm_find)
  mov S,E
  mov P,S
  plus(P,GLOBALS)
  mov K,S
  plus(K,ROOT_ENV)
2:
  ld(D,S,REALM_ROOT)
  ld(B,R,JOB_STATE)
  imm(E,0)
  cmp B,JOB_SCOPED
  lo 4f
  minus(B,JOB_SCOPED)
  ld(E,R,JOB_CONTEXT)
4:
  st(E,D,TASK_CONTEXT)
  cmp B,JOB_MICROTASK
  ne 8f
  // Call directly so exceptions propagate to the host.
  ld(A,R,JOB_VALUE)
  imm(B,Tag)
  keep(A,B)
  mov B,SP
  imm(A,0)
  invoke(Ldispatch)
  plus(SP,16)
  jump 1b
8:
  cmp B,JOB_FINAL
  ne 8f
  invoke(Lfinal_job)
  jump 1b
8:
  ld(A,R,JOB_FULFILLED)
  cmp B,JOB_SHADOW_IMPORT
  ne 8f
  invoke(Lshadow_import_job)
  jump 1b
8:
  cmp B,3
  ne 8f
  invoke(Limport_job)
  jump 1b
8:
  cmp B,0
  ne 3f
  ld(B,R,JOB_VALUE)
  ld(C,R,JOB_TARGET)
  invoke(Lpromise_execute)
  jump 1b
3:
  ld(C,R,JOB_TARGET)
  imm(D,Tag)
  cmp C,D
  hs 7f
  ld(A,R,JOB_VALUE)
  ld(D,C,8)
  // An async-from-sync step already resolved its value.
  cmp D,PromiseCtor
  ne 6f
  invoke(Lpromise_settle)
  jump 1b
6:
  cmp D,ModuleMarker
  ne 6f
  invoke(Lmodule_resume)
  jump 1b
6:
  cmp D,DeferredMarker
  ne 6f
  invoke(Limport_resume)
  jump 1b
6:
  cmp D,JOB_SHADOW_IMPORT
  ne 6f
  invoke(Lshadow_import_resume)
  jump 1b
6:
  cmp D,SyncIteratorStep
  ne 6f
  invoke(Lasync_sync_settle)
  jump 1b
6:
  cmp D,ArrayFromAsync
  ne 6f
  invoke(Larray_from_resume)
  jump 1b
6:
  cmp D,AsyncDisposableCtor
  ne 6f
  invoke(Ldispose_resume)
  jump 1b
6:
  invoke(Lasync_resume)
  jump 1b
7:
  cmp B,1
  eq 4f
  ld(A,R,JOB_REJECTED)
4:
  invoke(Lcallable)
  eq 5f
  ld(A,R,JOB_VALUE)
  ld(C,R,JOB_TARGET)
  imm(D,ObjTag)
  cmp C,D
  lo 8f
  cmp B,1
  eq Lreaction_resolve
  invoke(Lpromise_settle)
  jump 1b
5:
  mov D,A
  addr(A,6f)
  protect
  imm(B,Tag)
  keep(D,B)
  ld(A,R,JOB_VALUE)
  keep(A,A)
  mov B,SP
  imm(A,1)
  invoke(Ldispatch)
  plus(SP,32)
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  ld(C,R,JOB_TARGET)
  imm(D,ObjTag)
  cmp C,D
  lo 7f
Lreaction_resolve:
  invoke(Lpromise_resolve)
  jump 1b
6:
  ld(C,R,JOB_TARGET)
  imm(B,2)
  imm(D,ObjTag)
  cmp C,D
  lo 8f
  invoke(Lpromise_settle)
  jump 1b
7:
  imm(B,1)
8:
  untag C
  cmp B,1
  ne 8f
  invoke(Lpromise_cap_resolve)
  jump 1b
8:
  invoke(Lpromise_cap_reject)
  jump 1b
9:
  take(K,B)
  take(S,P)
  leave

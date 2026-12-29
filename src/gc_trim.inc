// Collect the realms that opened memory since their last mark while nothing else is running, and
// release all free pages. Above HEAP there is only scratch space of finished operations.
// Clobbers: A, B, C, D, E, F, G, H, T
Lcollect_idle:
  entry
  keep(S,K)
  ld(S,S,REALM_ROOT)
1:
  // A realm that was stopped before its first script ran has no pool.
  ld(A,S,POOL_START)
  jz(A,2f)
  mov A,S
  system(js_idle_marks)
  jz(A,2f)
  imm(A,POOL_IDLE)
  st(A,S,POOL_KEEP)
  // These are caches of the last string read and of eval code.
  imm(A,0)
  .irp cache,INDIRECT_SOURCE,INDIRECT_CODE,HOSTED_METHODS
    st(A,S,\cache)
  .endr
  invoke(Lcollect)
  ld(B,S,HEAP)
  mov C,S
  plus(C,SCRIPT_SIZE)
  mov A,S
  system(js_release_pages)
  mov A,S
  system(js_release_tables)
2:
  ld(S,S,REALM_NEXT)
  jnz(S,1b)
  take(S,K)
  leave

// Return free pages to the system. A free run needs only its first words:
// Lpool_refill clears a run when it opens it.

// Sweep the whole pool after a mark. The first runs stay as they are.
// Longer later ones lose their pages and move to POOL_COLD. If the pool ends
// with free space, it gets shorter.
// In: A = free bytes that keep their pages, 0 when idle
// Clobbers: A, B, C, D, E, F, G, H, T, P, K, J
// Preserves: S, R
Lpool_trim:
  entry
  mov R,A
  // A run starts at a multiple of 8, and the budget can be any number.
  mask(R,-8)
  imm(A,0)
  // [SP] is the first kept run, [SP+8] the last one, [SP+16] the last cold run.
  keep(A,R)
  keep(A,A)
1:
  ld(A,S,POOL_SWEEP)
  jz(A,8f)
  invoke(Lpool_sweep)
  ld(K,S,POOL_FREE)
2:
  jz(K,1b)
  ld(J,K,0)
3:
  ld(P,K,8)
  mov D,P
  minus(D,K)
  cmp D,GC_RELEASE
  lo 40f
  cmp R,GC_RELEASE
  lo 6f
  mov A,R
  plus(A,GC_RELEASE)
  cmp D,A
  lo 4f
  // Keep the start of this run.
  mov B,K
  plus(B,R)
  st(P,B,8)
  st(B,K,8)
  imm(R,0)
  mov P,B
  jump 5f
40:
  // Give back the whole pages of a shorter run when idle. It stays in the list. Its third
  // word is the end plus 1 once the pages are gone.
  ld(A,SP,24)
  jnz(A,4f)
  mov B,K
  plus(B,23)
  plus(B,PAGE_MAX)
  mask(B,-PAGE_MAX)
  mov C,P
  mask(C,-PAGE_MAX)
  cmp B,C
  hs 4f
  ld(A,K,16)
  minus(A,1)
  cmp A,P
  eq 4f
  mov A,P
  plus(A,1)
  st(A,K,16)
  mov A,S
  system(js_release_pages)
4:
  // R is what is still to keep.
  cmp R,D
  hs 41f
  mov R,D
41:
  minus(R,D)
  imm(P,0)
5:
  imm(A,0)
  st(A,K,0)
  ld(A,SP,8)
  st(K,SP,8)
  jz(A,51f)
  st(K,A,0)
  jump 52f
51:
  st(K,SP,0)
52:
  mov K,P
  jnz(K,3b)
  mov K,J
  jump 2b
6:
  ld(A,S,POOL_FRESH)
  cmp A,P
  eq 7f
  ld(A,SP,16)
  st(K,SP,16)
  jz(A,61f)
  st(K,A,0)
  jump 62f
61:
  st(K,S,POOL_COLD)
62:
  imm(A,0)
  st(A,K,0)
  // The third word repeats the end in a run that has no pages.
  ld(A,K,16)
  cmp A,P
  eq 63f
  mov B,K
  plus(B,24)
  mov C,P
  mov A,S
  system(js_release_pages)
  st(P,K,16)
63:
  // The next mark reads all tags again, so give back whole pages of them only when idle.
  ld(A,SP,24)
  jnz(A,64f)
  ld(A,S,POOL_TAG_BASE)
  mov B,K
  shrq(B,3)
  plus(B,A)
  plus(B,PAGE_MAX)
  minus(B,1)
  mask(B,-PAGE_MAX)
  mov C,P
  shrq(C,3)
  plus(C,A)
  mask(C,-PAGE_MAX)
  cmp B,C
  hs 64f
  mov A,S
  system(js_release_pages)
64:
  mov K,J
  jump 2b
7:
  // End the pool here. The sweep needs whole blocks of 32 tags.
  ld(A,S,POOL_START)
  mov B,K
  minus(B,A)
  plus(B,255)
  mask(B,-256)
  minus(P,A)
  mov K,B
  plus(B,A)
  st(B,S,POOL_FRESH)
  mov C,A
  plus(C,P)
  mov A,S
  system(js_release_pages)
  ld(C,S,POOL_MARK)
  mov B,K
  shrq(B,3)
  plus(B,C)
  shrq(P,3)
  plus(C,P)
  mov A,S
  system(js_release_pages)
  mov K,J
  jump 2b
8:
  // The mark stack.
  ld(B,S,POOL_MARK)
  imm(A,POOL_TAGS+POOL_RANGES)
  plus(B,A)
  mov C,B
  imm(A,POOL_BYTES/4+POOL_WORKERS*0x100000-POOL_RANGES)
  plus(C,A)
  mov A,S
  system(js_release_pages)
  take(A,B)
  take(B,C)
  st(A,S,POOL_FREE)
  leave

// Collect all realms while nothing else is running and release all free pages. Above
// HEAP there is only scratch space of finished operations.
// Clobbers: A, B, C, D, E, F, G, H, T
Lcollect_idle:
  entry
  keep(S,K)
  ld(S,S,REALM_ROOT)
1:
  // A realm that was stopped before its first script ran has no pool.
  ld(A,S,POOL_START)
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

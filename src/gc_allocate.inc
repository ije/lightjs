// Allocation from the pool and the linear heap.

// Pooled allocations use one size byte per eight
// bytes, with the high bit reserved for marking.
// In: B = size in bytes
// Out: C = uninitialized cell
// Clobbers: B, D
// Preserves: A, E, F, G, H, T, P, K, J, S, R
Lreserve:
  ld(C,S,HEAP)
  ld(D,S,POOL_AT)
  cmp C,D
  lo Lreserve_heap
  imm(D,POOL_LIMIT)
  cmp B,D
  hi Lreserve_heap
  cmp B,32
  lo Lreserve_heap
  plus(B,7)
  mask(B,-8)
  cmp B,1008
#ifdef __aarch64__
  ls 3f
#else
  ja 2f
  reserve_cell 3f
  ret
2:
#endif
  plus(B,8)
3:
#ifdef __aarch64__
  // Give larger cells their own runs. A live small object between two dead ones
  // would otherwise prevent the collector from joining them, and a request that
  // does not fit would waste the short gaps.
  cmp B,POOL_SMALL_MAX
  hi Lreserve_large
  ldr C,[S,POOL_TOP]
  ldr D,[S,POOL_END]
  add x16,C,B
  cmp x16,D
  hi 1f
  str x16,[S,POOL_TOP]
Lreserve_tag:
  ldr D,[S,POOL_TAG_BASE]
  add D,D,C,lsr 3
  lsr B,B,3
  cmp B,127
  lo 3f
  str B,[C],8
  mov B,127
3:
  strb wb,[D]
  ret
1:
  ldr C,[S,POOL_SMALL]
  cbz C,2f
  ldp x16,D,[C]
  str x16,[S,POOL_SMALL]
  b 4f
2:
  ldr C,[S,POOL_FREE]
  cbz C,5f
  cmp C,1
  b.lt 3f
  ldp x16,D,[C]
  str x16,[S,POOL_FREE]
4:
  add x16,C,B
  cmp x16,D
  hi 1b
  b 3f
5:
  // Once the list is empty, both sizes can use the last available run. Make it
  // the current one for the inline paths.
  ldr C,[S,POOL_LARGE]
  ldr D,[S,POOL_LARGE_END]
  add x16,C,B
  cmp x16,D
  hi 6f
  str x16,[S,POOL_TOP]
  str D,[S,POOL_END]
  str xzr,[S,POOL_LARGE]
  str xzr,[S,POOL_LARGE_END]
  b Lreserve_tag
Lreserve_large:
  ldr C,[S,POOL_LARGE]
  ldr D,[S,POOL_LARGE_END]
  add x16,C,B
  cmp x16,D
  hi 2f
  str x16,[S,POOL_LARGE]
  b Lreserve_tag
2:
  ldr C,[S,POOL_FREE]
  cbz C,5f
  cmp C,1
  b.lt 3f
  cmp B,GC_CHUNK
  hs 6f
  ldp x16,D,[C]
  str x16,[S,POOL_FREE]
  add x16,C,B
  cmp x16,D
  ls 3f
  // Leave smaller gaps available for ordinary object allocations.
  ldr x16,[S,POOL_SMALL]
  str x16,[C]
  str C,[S,POOL_SMALL]
  b 2b
5:
  ldr C,[S,POOL_TOP]
  ldr D,[S,POOL_END]
  add x16,C,B
  cmp x16,D
  hi 6f
  str x16,[S,POOL_TOP]
  b Lreserve_tag
6:
  mov C,0
3:
  entry
  mov R,B
  b Lpool_refill
#else
  entry
  mov R,B
  cmp R,POOL_SMALL_MAX
  hi 6f
  ld(C,S,POOL_TOP)
  ld(D,S,POOL_END)
  mov B,C
  plus(B,R)
  cmp B,D
  hi 2f
  st(B,S,POOL_TOP)
Lreserve_tag:
  mov B,C
  shrq(B,3)
  add B,[S+POOL_TAG_BASE]
  shrq(R,3)
  cmp R,127
  lo 3f
  st(R,C,0)
  plus(C,8)
  imm(R,127)
3:
  put(r,B,0)
  leave
2:
  ld(C,S,POOL_SMALL)
  cmp C,0
  eq 4f
  ld(B,C,0)
  st(B,S,POOL_SMALL)
  jump 5f
4:
  ld(C,S,POOL_FREE)
  cmp C,0
  eq 7f
  negv Lpool_refill
  ld(B,C,0)
  st(B,S,POOL_FREE)
5:
  ld(D,C,8)
  mov B,C
  plus(B,R)
  cmp B,D
  hi 2b
  jump Lpool_refill
7:
  // Once the lists are empty, both sizes can use the last large run.
  ld(C,S,POOL_LARGE)
  ld(D,S,POOL_LARGE_END)
  mov B,C
  plus(B,R)
  cmp B,D
  hi 8f
  st(B,S,POOL_TOP)
  st(D,S,POOL_END)
  imm(D,0)
  st(D,S,POOL_LARGE)
  st(D,S,POOL_LARGE_END)
  jump Lreserve_tag
8:
  imm(C,0)
  jump Lpool_refill
6:
  // Give larger cells their own runs. A live small object between two dead ones
  // would otherwise prevent the collector from joining them, and a request that
  // does not fit would waste the short gaps.
  ld(C,S,POOL_LARGE)
  ld(D,S,POOL_LARGE_END)
  mov B,C
  plus(B,R)
  cmp B,D
  hi 2f
  st(B,S,POOL_LARGE)
  jump Lreserve_tag
2:
  ld(C,S,POOL_FREE)
  cmp C,0
  eq 5f
  negv Lpool_refill
  cmp R,GC_CHUNK
  hs 8b
  ld(B,C,0)
  st(B,S,POOL_FREE)
  ld(D,C,8)
  mov B,C
  plus(B,R)
  cmp B,D
  ls Lpool_refill
  // Leave smaller gaps available for ordinary object allocations.
  ld(B,S,POOL_SMALL)
  st(B,C,0)
  st(C,S,POOL_SMALL)
  jump 2b
5:
  ld(C,S,POOL_TOP)
  ld(D,S,POOL_END)
  mov B,C
  plus(B,R)
  cmp B,D
  hi 8b
  st(B,S,POOL_TOP)
  jump Lreserve_tag
#endif

Lreserve_heap:
  plus(B,C)
  heap_end D
  cmp B,D
  hi Lthrow_limit
  st(B,S,HEAP)
  ret

// Allocate C bytes for a runtime record and return them in C.
// Every other register is kept.
// In: C = size in bytes
// Out: C = uninitialized cell
// Clobbers: none
// Preserves: A, B, D, E, F, G, H, T, P, K, J, S, R
Lallocate_cell:
#ifdef __aarch64__
  stp A,B,[sp,-32]!
  str D,[sp,16]
  mov x16,32
  add B,C,7
  and B,B,-8
  cmp B,x16
  csel B,B,x16,HS
  cmp B,1008
  hi 1f
  ldr A,[S,POOL_TOP]
  ldr D,[S,POOL_END]
  add x16,A,B
  cmp x16,D
  hi 1f
  str x16,[S,POOL_TOP]
  ldr D,[S,POOL_TAG_BASE]
  add D,D,A,lsr 3
  lsr B,B,3
  strb wb,[D]
  mov C,A
  ldr D,[sp,16]
  ldp A,B,[sp],32
  ret
1:
  ldr D,[sp,16]
  ldp A,B,[sp],32
#else
  cmp C,1008
  ja 2f
  keep(B,D)
  lea B,[C+7]
  and B,-8
  mov D,32
  cmp B,D
  cmovb B,D
  reserve_cell 1f
  take(B,D)
  ret
1:
  take(B,D)
2:
#endif
  cmp C,0
  negv Lweak_cell
  entry
  keep(A,B)
  keep(D,E)
  keep(F,G)
  keep(H,T)
  ld(D,S,HEAP)
  plus(D,7)
  mask(D,-8)
  st(D,S,HEAP)
  mov B,C
  cmp B,32
  hs 1f
  imm(B,32)
1:
  invoke(Lreserve)
  take(H,T)
  take(F,G)
  take(D,E)
  take(A,B)
  leave

// Allocate a runtime record that the collector can free.
// In: B = size in bytes, a multiple of 8
// Out: A = zeroed cell
// Clobbers: C, D
// Preserves: B, E, F, G, H, T, P, K, J, S, R
Lzero_cell:
  entry
  mov C,B
  invoke(Lallocate_cell)
  mov A,C
  plus(C,B)
  imm(D,0)
1:
  minus(C,8)
  st(D,C,0)
  cmp C,A
  ne 1b
  leave

// Allocate a cell without references. The marks do not read it.
// In: C = size in bytes
// Out: C = uninitialized cell
// Clobbers: none
// Preserves: A, B, D, E, F, G, H, T, P, K, J, S, R
Lallocate_text:
  entry
  keep(A,B)
  keep(D,E)
  mov R,C
  cmp C,1008
  hi 2f
  mov B,C
  plus(B,7)
  mask(B,-8)
  cmp B,32
  hs 1f
  imm(B,32)
1:
  reserve_cell 2f,,TEXT_TOP,TEXT_END
  take(D,E)
  take(A,B)
  leave
2:
  mov C,R
  invoke(Lallocate_cell)
  ld(A,S,POOL_START)
  mov B,C
  minus(B,A)
  imm(A,POOL_BYTES)
  cmp B,A
  hs 5f
  keep(F,G)
  keep(H,T)
  keep(C,C)
  mov B,C
  mov C,B
  plus(C,32)
  cmp R,1008
  ls 3f
  // A long cell has its size before it.
  minus(B,8)
  jump 4f
3:
  // Take up to half of what is left of the current run for the next texts. The
  // inline paths need the rest.
  ld(D,S,POOL_TOP)
  mov A,D
  minus(A,B)
  cmp A,R
  lo 4f
  minus(A,31)
  cmp A,R
  hi 4f
  ld(A,S,POOL_END)
  minus(A,D)
  shrq(A,1)
  mask(A,-8)
  cmp A,TEXT_RUN_MIN
  lo 4f
  cmp A,TEXT_RUN_MAX
  ls 31f
  imm(A,TEXT_RUN_MAX)
31:
  st(D,S,TEXT_TOP)
  plus(D,A)
  st(D,S,TEXT_END)
  st(D,S,POOL_TOP)
  mov C,D
4:
  mov A,S
  imm(D,1)
  system(js_leaf)
  take(C,D)
  take(H,T)
  take(F,G)
5:
  take(D,E)
  take(A,B)
  leave

// Move bytes just built at the end of the linear heap into the pool.
// In: A = first byte. The heap top is their end.
// Out: A = the pool copy, or the same bytes if they do not fit
// Clobbers: none
// Preserves: B, C, D, E, F, G, H, T, P, K, J, S, R
Lpool_bytes:
  entry
  keep(B,C)
  keep(D,E)
  keep(F,G)
  keep(H,T)
  ld(C,S,HEAP)
  ld(D,S,POOL_AT)
  cmp C,D
  lo 2f
  minus(C,A)
  imm(D,POOL_LIMIT)
  cmp C,D
  hi 2f
  st(A,S,HEAP)
  keep(A,C)
  invoke(Lallocate_text)
  mov A,C
  take(B,C)
  // In a full pool the copy can overlap the scratch.
  cmp C,32
  hi 1f
#ifdef __aarch64__
  ldp q0,q1,[B]
  stp q0,q1,[A]
#else
  movdqu xmm0,[B]
  movdqu xmm1,[B+16]
  movdqu [A],xmm0
  movdqu [A+16],xmm1
#endif
  jump 2f
1:
  system(memmove)
2:
  take(H,T)
  take(F,G)
  take(D,E)
  take(B,C)
  leave

// R bytes. C is a free run ending at D, 0 when none fits or -1 before
// the first allocation of a run.
Lpool_refill:
  keep(A,E)
  keep(F,G)
  keep(H,T)
  keep(P,K)
  keep(J,R)
  cmp C,0
#if POOL_COPY
  b.LT 9f
  add x9,S,CACHE_PAGE
  ldr x9,[x9,GC_COPY_AT-CACHE_PAGE]
  ldr x10,[S,POOL_USED]
  sub x9,x9,1
  cmp x9,x10
  b.LO Lcopy_refill
Lcopy_opened:
  cbz C,Lpool_fresh
  // The next copy needs a complete sweep. js_copy_plan spreads its parts.
  add x10,S,CACHE_PAGE
  ldr x9,[x10,GC_SWEEP_AT-CACHE_PAGE]
  ldr x10,[x10,GC_SWEEP_STEP-CACHE_PAGE]
  ldr x11,[S,POOL_USED]
  cbz x10,Lpool_split
  cmp x11,x9
  b.LO Lpool_split
  ldr x11,[S,POOL_SWEEP]
  cbz x11,Lpool_split
  add x9,x9,x10
  add x10,S,CACHE_PAGE
  str x9,[x10,GC_SWEEP_AT-CACHE_PAGE]
  stp C,D,[sp,-16]!
  bl Lsweep_ahead
  ldp C,D,[sp],16
#else
  eq 1f
  negv 9f
#endif
Lpool_split:
  // Clear reclaimed space on demand. Leave the tail linked so a
  // later large allocation can still take the whole remaining run.
  imm(B,0x10000)
  cmp R,B
  ls 2f
  mov B,R
2:
  mov A,C
  plus(A,B)
  mov E,D
  minus(E,A)
  cmp E,32
  negv 3f
  ld(E,S,POOL_FREE)
  st(E,A,0)
  st(D,A,8)
  st(A,S,POOL_FREE)
  mov D,A
3:
  mov A,C
  mov H,C
  mov C,D
  minus(C,A)
  ld(E,S,POOL_USED)
  plus(E,C)
  st(E,S,POOL_USED)
  jump Lpool_open
#if POOL_COPY
Lcopy_refill:
  add x9,S,CACHE_PAGE
  ldr x9,[x9,HEAP_COPY-CACHE_PAGE]
  cbz x9,1f
  stp C,D,[sp,-16]!
  mov A,S
  system(js_copy_pace)
  ldp C,D,[sp],16
  cbz A,Lcopy_opened
1:
  cbz C,2f
  // Link the run again. A mark can move it to another list.
  ldr x9,[S,POOL_FREE]
  stp x9,D,[C]
  str C,[S,POOL_FREE]
2:
  ldr x9,[S,POOL_SWEEP]
  cbz x9,3f
  bl Lsweep_ahead
  b 2b
3:
  add x9,S,CACHE_PAGE
  ldr x9,[x9,HEAP_COPY-CACHE_PAGE]
  cbnz x9,81f
  bl Lpool_copied
  b 82f
#endif
9:
  imm(A,0)
  st(A,S,POOL_FREE)
  st(A,S,POOL_SPARE)
  st(A,S,POOL_SWEEP)
  st(A,S,POOL_USED)
  st(A,S,POOL_STATE)
  st(A,S,LIMIT_ERROR)
  mark_ticks A
  st(A,S,GC_CLOCK)
  imm(A,GC_MIN_BUDGET)
  st(A,S,POOL_BUDGET)
  ld(A,S,POOL_START)
  st(A,S,POOL_FRESH)
1:
Lpool_fresh:
  ld(A,S,POOL_SWEEP)
  cmp A,0
  ne 6f
  // Take the shortest long run that fits. One without pages comes last, and
  // counts as new space.
  ld(E,S,POOL_COLD)
  jz(E,14f)
  mov B,S
  imm(A,POOL_COLD)
  plus(B,A)
  imm(K,0)
  imm(J,-1)
11:
  ld(D,E,8)
  mov C,D
  minus(C,E)
  cmp C,R
  lo 12f
  ld(F,E,16)
  cmp F,D
  ne 10f
  imm(F,COLD_RUN)
  plus(C,F)
10:
  cmp C,J
  hs 12f
  mov J,C
  mov K,B
12:
  mov B,E
  ld(E,E,0)
  jnz(E,11b)
  jz(K,14f)
  mov C,J
  imm(F,COLD_RUN)
  cmp C,F
  lo 10f
  minus(C,F)
  ld(A,S,POOL_USED)
  ld(B,S,POOL_BUDGET)
  cmp A,B
  hs 8f
10:
  mov B,K
  ld(E,B,0)
  ld(D,E,8)
  ld(F,E,0)
  imm(A,GC_CHUNK)
  cmp A,R
  hs 13f
  mov A,R
13:
  imm(G,GC_RELEASE)
  plus(G,A)
  cmp C,G
  lo 13f
  // The third word tells if the rest has no pages.
  plus(A,E)
  st(F,A,0)
  st(D,A,8)
  ld(F,E,16)
  st(F,A,16)
  mov D,A
  mov F,A
13:
  st(F,B,0)
  mov C,E
  jump Lpool_split
14:
  // The next fresh chunk has a page of tags in a new pool, then reaches
  // the next MiB of tags.
  ld(D,S,POOL_FRESH)
  ld(C,S,POOL_START)
  mov A,D
  minus(A,C)
  shrq(A,3)
  imm(B,0x100000)
  mov T,A
  mask(T,0xfffff)
  minus(B,T)
  cmp A,0
  ne 3f
  cmp R,0x20000
  hi 3f
  // POOL_MARK has the same offset in its page as POOL_START. End the tags
  // with a page, unless that leaves too few.
  imm(B,0x4000)
  mov T,C
  mask(T,0x3fff)
  minus(B,T)
  mov T,R
  shrq(T,3)
  plus(T,0x800)
  cmp B,T
  hs 3f
  plus(B,0x4000)
3:
  mov T,R
  shrq(T,3)
4:
  cmp B,T
  hs 4f
  plus(B,0x100000)
  jump 4b
4:
  mov H,D
  shlq(B,3)
  plus(D,B)
  ld(T,S,POOL_MARK)
  minus(T,GC_RECLAIM)
  cmp D,T
  ls 4f
  mov D,T
4:
  cmp D,H
  hs 4f
  mov D,H
4:
  mov B,D
  minus(B,H)
  ld(E,S,POOL_USED)
  ld(F,S,POOL_BUDGET)
  cmp B,R
  lo 4f
  cmp E,F
  lo 7f
  jump 8f
4:
  // The pool is full except for the reserve.
  cmp E,GC_RECLAIM
  hs 42f
  ld(A,S,POOL_STATE)
  // The request can be for the RangeError of the last one.
  ld(D,S,LIMIT_RAISED)
  jz(D,40f)
  cmp A,POOL_TIGHT
  hi Lthrow_limit
40:
  cmp A,POOL_RETRIED
  eq 41f
  cmp A,POOL_TIGHT
  ne 42f
  // Small runs cannot keep a program with this much live data going. It can
  // have dropped references since the last mark, so ask a new one.
  forget_texts
  invoke(Lpool_collect)
  ld(A,S,POOL_LIVE)
  imm(F,POOL_BYTES-2*GC_RECLAIM)
  cmp A,F
  lo 43f
  // The sweep must not reach the cells of the handler.
  invoke(Lpool_gather)
41:
  // The handler can drop references, so the next request marks again.
  mov A,SP
  st(A,S,POOL_STATE)
  // Give the error and the handler the reserve.
  ld(D,S,POOL_FRESH)
  ld(C,S,POOL_MARK)
  st(C,S,POOL_FRESH)
  mov A,C
  minus(C,D)
  cmp C,32
  lo 45f
  ld(E,S,POOL_FREE)
  st(E,D,0)
  st(A,D,8)
  st(D,S,POOL_FREE)
  ld(A,S,POOL_TAG_BASE)
  shrq(D,3)
  plus(A,D)
  shrq(C,3)
  imm(B,0)
  system(memset)
45:
  ld(A,S,POOL_FREE)
  ld(B,S,POOL_SPARE)
  st(B,S,POOL_FREE)
  imm(B,0)
  st(B,S,POOL_SPARE)
  // The handler can need long cells too.
  imm(G,GC_CHUNK)
  invoke(Lpool_shelve)
  jump Lthrow_limit
42:
  forget_texts
  invoke(Lpool_collect)
43:
  imm(A,POOL_RETRIED)
  st(A,S,POOL_STATE)
  jump 82f
7:
  plus(E,B)
  st(E,S,POOL_USED)
  st(D,S,POOL_FRESH)
  // The first run gets zeroes from mmap. Reopen old pages with the
  // same invariant, including the JIT slots of dynamic functions.
  ld(C,S,POOL_PRIOR)
  jz(C,73f)
  ld(E,S,POOL_START)
  plus(C,E)
  cmp C,H
  ls 73f
  cmp C,D
  ls 72f
  mov C,D
72:
  minus(C,H)
  keep(A,B)
  keep(H,D)
  mov A,H
  imm(B,0)
  system(memset)
  take(H,D)
  take(A,B)
  jump 71f
73:
  // These tags are still zero too.
  imm(B,0)
71:
  ld(C,S,POOL_MARK)
  plus(A,C)
  mov C,B
  shrq(C,3)
Lpool_open:
  ld(E,S,POOL_STATE)
  cmp E,POOL_RETRIED
  ne 3f
  imm(E,POOL_TIGHT)
  st(E,S,POOL_STATE)
3:
  cmp R,POOL_SMALL_MAX
  ls 4f
  st(H,S,POOL_LARGE)
  st(D,S,POOL_LARGE_END)
  jump 5f
4:
  st(H,S,POOL_TOP)
  st(D,S,POOL_END)
5:
  imm(B,0)
  keep(H,D)
  system(memset)
  take(B,C)
#ifdef __aarch64__
  // Most holes have their bits of POOL_LEAF in one word.
  ldr A,[S,POOL_START]
  sub D,B,A
  sub E,C,A
  lsr F,D,11
  cmp F,E,lsr 11
  b.NE 51f
  mov G,-1
  lsr D,D,5
  lsr E,E,5
  lsl H,G,D
  lsl G,G,E
  bic H,H,G
  mov G,POOL_BYTES+POOL_LEAF
  add A,A,G
  ldr G,[A,F,lsl 3]
  tst G,H
  b.EQ 2f
  bic G,G,H
  str G,[A,F,lsl 3]
  b 2f
51:
#endif
  mov A,S
  imm(D,0)
  system(js_leaf)
  jump 2f
8:
  // Mark a new pool early only if that is cheap.
  ld(A,S,POOL_STATE)
  jnz(A,81f)
  ld(A,S,POOL_BUDGET)
  imm(B,GC_MIN_BUDGET)
  cmp A,B
  ne 81f
  invoke(Lpool_probe)
  jnz(A,81f)
  imm(A,GC_FIRST_BUDGET)
  st(A,S,POOL_BUDGET)
  jump 1b
81:
  invoke(Lpool_collect)
82:
  ld(A,S,POOL_SWEEP)
  jz(A,2f)
6:
  ld(A,S,POOL_FREE)
  keep(A,A)
  invoke(Lpool_sweep)
  take(A,B)
  // Put long runs of a large pool aside. Small cells would split them, and the
  // next large cell would need new space.
  ld(B,S,POOL_FRESH)
  ld(C,S,POOL_START)
  minus(B,C)
  imm(C,GC_PARALLEL)
  imm(G,GC_CHUNK)
  cmp B,C
  hs 60f
  jz(A,2f)
  imm(G,POOL_BYTES)
60:
  invoke(Lpool_shelve)
2:
  take(J,R)
  take(P,K)
  take(H,T)
  take(F,G)
  take(A,E)
  mov B,R
  cmp B,1008
  ls 3f
  minus(B,8)
3:
#ifdef __aarch64__
  take(R,x30)
#else
  pop R
#endif
  jump Lreserve

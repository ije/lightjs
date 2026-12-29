// Mark a copy-on-write copy of the pool in other threads while the script
// runs. What is dead in the copy stays dead, so no store needs a barrier.
// Blocks that are newer than the copy count as live. js_copy_begin in host.c
// makes the copy and js_copy_end moves its marks to the pool.
// Start to mark a copy, or finish a mark that has started.
// In: S = realm
// Out: A = 0 if the script has to stop for the whole mark
// Clobbers: everything else
// Preserves: S, R
Lpool_copied:
  entry
  add x9,S,CACHE_PAGE
  ldr x9,[x9,HEAP_COPY-CACHE_PAGE]
  cbnz x9,1f
  mov A,S
  system(js_copy_ready)
  cbz A,3f
  // The copy must not find objects that only a cache still refers to.
  pool_close
  mov A,S
  mov B,sp
  mov C,BP
  system(js_copy_begin)
2:
  leave
3:
  add x9,S,CACHE_PAGE
  str xzr,[x9,GC_COPY_AT-CACHE_PAGE]
  leave
1:
  pool_close
  mov A,S
  mov B,sp
  mov C,BP
  system(js_copy_end)
  cbz A,2b
  mov J,0
  ldr C,[S,POOL_START]
  ldr D,[S,POOL_FRESH]
  sub D,D,C
  pool_rows E
  // Only a mark that stops the script sets this.
  add x9,S,CACHE_PAGE
  ldr x9,[x9,FULL_LIVE-CACHE_PAGE]
  keep(x9,x9)
  adr A,3f
  // Lpool_mark ends with leave.
  stp R,A,[sp,-16]!
  b Lpool_marked
3:
  take(x9,x10)
  add x10,S,CACHE_PAGE
  str x9,[x10,FULL_LIVE-CACHE_PAGE]
  mov A,1
  leave

// Trace what the new roots of a copy reach.
// In: A = struct heap_copy
wasm_entry js_copy_mark
  entry
  keep(P,K)
  keep(J,S)
  keep(A,A)
  ldp S,C,[A]
  ldp D,E,[A,16]
  ldp x17,P,[A,32]
  ldr K,[A,COPY_ROOTS+8]
  lsr x9,C,32
  lsl x9,x9,1
  dup v4.8h,w9
  mov R,POOL_STACK-POOL_ROWS
  add R,E,R
  mov F,R
1:
  cbz K,3f
  sub K,K,1
  ldp A,B,[P],24
  ldr x9,[P,-8]
  cmp x9,1
  b.EQ 2f
  bl Lpool_words
  b 1b
2:
  bl Lpool_packed
  b 1b
3:
  cmp R,F
  b.HS 4f
  bl Lpool_parallel
4:
  ldr T,[sp]
  ldr T,[T,COPY_WEAK]
1:
  keep(T,T)
2:
  bl Lpool_drain_copy
  // Machine code keeps its objects while its function is live.
  ldr x9,[sp,16]
  ldp P,K,[x9,COPY_CODE]
3:
  cbz K,5f
  sub K,K,1
  ldr G,[P,8]
  add P,P,16
  cbz G,3b
  bl Lweak_block
  cmp H,128
  b.LO 3b
  str xzr,[P,-8]
  sub A,P,16
  add B,A,8
  bl Lpool_words
  b 3b
5:
  cmp R,F
  b.LO 2b
  take(T,K)
  ldr K,[S,POOL_WEAK]
  cmp K,T
  b.EQ 6f
  pool_ephemerons x17
  b 1b
6:
  take(A,B)
  str T,[A,COPY_WEAK]
  take(J,S)
  take(P,K)
  leave

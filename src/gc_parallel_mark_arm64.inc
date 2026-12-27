// The mutator stays stopped. Workers claim roots from the main mark
// stack and publish one branch each for other workers to take.
pool_scan shared,8,1,x17

// In: x17 = pool or its copy. C, D, E, R, F and J are as in Lpool_drain.
// Clobbers: A, B, G, H, T
Lpool_parallel:
  entry
  // Pool span and root cursor, then a separate cache line per worker.
  sub sp,sp,128*(POOL_WORKERS+1)
  stp C,D,[sp]
  stp E,R,[sp,16]
  stp F,x17,[sp,32]
  add x9,sp,128
  add x10,x9,128*POOL_WORKERS
1:
  stp xzr,xzr,[x9],128
  cmp x9,x10
  b.LO 1b
  mov A,POOL_WORKERS
  mov B,0
  mov C,sp
  adr D,Lpool_worker
  system(dispatch_apply_f)
  // Join before processing weak references. Merge each worker's
  // remaining stack and its deferred blocks into the main stack.
  ldp C,D,[sp]
  ldp E,R,[sp,16]
  ldp F,x17,[sp,32]
  cmp F,R
  csel F,F,R,HS
  add x9,sp,128
  add x10,x9,128*POOL_WORKERS
1:
  ldp x11,x12,[x9,16]
  ldp x13,x14,[x9,32]
  add J,J,x11
  add x15,x14,(0x100000-POOL_RANGES)
2:
  cmp x14,x12
  b.HS 3f
  ldr A,[x14],8
  str A,[F],8
  b 2b
3:
  cmp x13,x15
  b.HS 4f
  ldr A,[x13],8
  str A,[F],8
  b 3b
4:
  add x9,x9,128
  cmp x9,x10
  b.LO 1b
  add sp,sp,128*(POOL_WORKERS+1)
  lsr x9,C,32
  lsl x9,x9,1
  dup v4.8h,w9
  leave

Lpool_worker:
  entry
  keep(P,K)
  keep(J,S)
  mov T,A
  add P,T,128
  add P,P,B,lsl 7
  ldp C,D,[T]
  ldp E,R,[T,16]
  ldr x17,[T,40]
  // Each MiB holds a range cache, an upward stack (F) and a
  // downward stack (K) for what the main thread has to trace.
  mov S,POOL_BYTES/4
  add R,R,S
  add R,R,B,lsl 20
  add F,R,POOL_RANGES
1:
  stp xzr,xzr,[R],16
  cmp R,F
  b.LO 1b
  lsr x9,C,32
  lsl x9,x9,1
  dup v4.8h,w9
  add K,R,(0x100000-POOL_RANGES)
  str R,[P,40]
  mov J,0
  b Lpool_steal
Lpool_trace:
  // A small block can enqueue at most 126 children.
  add x9,F,1024
  cmp x9,K
  b.HS Lpool_return
  cmp R,F
  b.HS Lpool_steal
  // Offer an older branch. Keep small subtrees local.
  ldr x9,[P]
  cbnz x9,1f
  add x9,R,32
  cmp F,x9
  b.LS 1f
  ldr x10,[F,-8]!
  ldr x9,[R,16]
  str x10,[R,16]
  stlr x9,[P]
1:
  ldr A,[F,-8]!
  ldrb wb,[A]
Lpool_visit:
  and B,B,127
  cmp B,127
  b.EQ Lpool_defer
  sub A,A,E
  add A,x17,A,lsl 3
  add J,J,B,lsl 3
  add B,A,B,lsl 3
  // Skip four words only when all are below the pool.
  ldp x9,x10,[A]
  ldp x11,x12,[A,16]
  orr x9,x9,x12
  and x10,x10,0x7fffffffffff
  and x11,x11,0x7fffffffffff
  cmp x9,C
  ccmp x10,C,2,LO
  ccmp x11,C,2,LO
  b.HS 2f
  add A,A,32
  cmp A,B
  b.EQ Lpool_trace
  add x9,A,16
  cmp B,x9
  b.NE 2f
  // Trace a pair of direct heap links together. Fall back for interiors.
  ldp x9,x10,[A]
  and x9,x9,0x7fffffffffff
  and x10,x10,0x7fffffffffff
  sub x9,x9,C
  sub x10,x10,C
  cmp x9,D
  ccmp x10,D,2,LO
  b.HS 2f
  // Fetch both children while claiming their mark bytes.
  prfm pldl1keep,[x17,x9]
  prfm pldl1keep,[x17,x10]
  add x9,E,x9,lsr 3
  add x10,E,x10,lsr 3
  ldrb w11,[x9]
  ldrb w12,[x10]
  cbz w11,2f
  cbz w12,2f
  mov w13,128
  tbnz w12,7,4f
  ldsetb w13,w12,[x10]
  tbnz w12,7,4f
  str x10,[F],8
4:
  tbnz w11,7,Lpool_trace
  ldsetb w13,w11,[x9]
  tbnz w11,7,Lpool_trace
  // Queue the right child and follow the left while space remains.
  add x12,F,1024
  cmp x12,K
  b.HS 5f
  mov A,x9
  mov B,x11
  b Lpool_visit
5:
  str x9,[F],8
  b Lpool_return
2:
  bl Lpool_shared
  b Lpool_trace
Lpool_defer:
  // Leave weak containers, and blocks with more words than this stack has
  // room for, to the main thread.
  sub x9,A,E
  ldr B,[x17,x9,lsl 3]
  tbnz B,63,1f
  sub x10,K,F
  sub x10,x10,1024
  cmp x10,B,lsl 3
  b.LT 1f
  add A,x17,x9,lsl 3
  add J,J,B,lsl 3
  add B,A,B,lsl 3
  bl Lpool_shared
  b Lpool_trace
1:
  str A,[K,-8]!
  b Lpool_trace
Lpool_steal:
  // The last simultaneous claims may move the cursor below R.
  ldp x9,x10,[T,24]
  cmp x10,x9
  b.LS 1f
  mov x11,-8
  add x12,T,32
  ldadd x11,x10,[x12]
  cmp x10,x9
  b.LS 1f
  ldr A,[x10,-8]
  b 4f
1:
  // A busy flag is only a hint. Bound the wait even if another
  // worker is descheduled. The owner takes back any unclaimed work.
  str xzr,[P,8]
  mov S,4096
2:
  add x9,T,128
  add x10,x9,128*POOL_WORKERS
  mov x12,0
3:
  ldp x11,x13,[x9]
  orr x12,x12,x13
  cbz x11,5f
  swpa xzr,A,[x9]
  cbnz A,4f
5:
  add x9,x9,128
  cmp x9,x10
  b.LO 3b
  cbz x12,Lpool_return
  subs S,S,1
  b.NE 2b
  b Lpool_return
4:
  str P,[P,8]
  str A,[F],8
  b Lpool_trace
Lpool_return:
  swpa xzr,A,[P]
  cbz A,Lpool_stop
  str A,[F],8
Lpool_stop:
  str xzr,[P,8]
  stp J,F,[P,16]
  str K,[P,32]
  take(J,S)
  take(P,K)
  leave

// The mutator stays stopped. Each worker has a stack of its own. The main mark
// stack holds the work that anyone can take: first the roots, then what busy
// workers give to waiting ones or have no room for.
pool_scan shared,8,1,x17

// The frame of Lpool_parallel. Its parts do not share cache lines.
#define SHARED_SPAN     0    // C, D, E and R of Lpool_drain, then the pool or its copy
#define SHARED_TOP      128  // end of the main stack
#define SHARED_WAITING  136  // workers that wait for work
#define SHARED_BUSY     144  // workers that have work
#define SHARED_LOCK     256  // guards the main stack
#define SHARED_LIVE     264  // bytes found
#define SHARED_DEFERRED 384  // K of each worker at its end
#define SHARED_SIZE     512

// Each worker has 1 MB for its range cache, an upward stack from R and a
// downward stack for weak containers.
#define WORKER_BYTES    0x100000
#define WORKER_STACK    (WORKER_BYTES - POOL_RANGES)
// Trace large blocks in parts. The top 16 bits of an entry are the next part.
#define PART_SHIFT      14
#define PART_WORDS      (1 << (PART_SHIFT - 3))
#define WORKER_ROOM     0x5000  // more than the children of one part
#define WORKER_WAIT     0x4000  // polls until a waiting worker gives up

#if SHARED_DEFERRED + 8*POOL_WORKERS > SHARED_SIZE
#error Too many workers
#endif

// In: x17 = pool or its copy. C, D, E, R, F and J are as in Lpool_drain.
// Clobbers: A, B, G, H, T
Lpool_parallel:
  entry
  sub sp,sp,SHARED_SIZE
  stp C,D,[sp,SHARED_SPAN]
  stp E,R,[sp,SHARED_SPAN+16]
  str x17,[sp,SHARED_SPAN+32]
  stp F,xzr,[sp,SHARED_TOP]
  str xzr,[sp,SHARED_BUSY]
  stp xzr,xzr,[sp,SHARED_LOCK]
  mov A,POOL_WORKERS
#ifdef __APPLE__
  mov B,0
  mov C,sp
  adr D,Lpool_worker
  system(dispatch_apply_f)
#else
  mov B,sp
  adr C,Lpool_worker
  system(js_apply)
#endif
  ldp C,D,[sp,SHARED_SPAN]
  ldp E,R,[sp,SHARED_SPAN+16]
  ldr x17,[sp,SHARED_SPAN+32]
  ldr F,[sp,SHARED_TOP]
  ldr x9,[sp,SHARED_LIVE]
  add J,J,x9
  // Work is left only if weak containers filled the stacks. Lpool_drain traces
  // whole blocks. A block counts as live after its last part.
  mov x9,R
1:
  cmp x9,F
  b.HS 2f
  ldr A,[x9]
  and A,A,0xffffffffffff
  str A,[x9],8
  b 1b
2:
  // Add the weak containers.
  add x9,sp,SHARED_DEFERRED
  add x10,x9,8*POOL_WORKERS
  // X11 is the end of the stack of a worker.
  mov x11,POOL_BYTES/4
  mov x12,POOL_RANGES+WORKER_STACK
  add x11,x11,x12
  add x11,R,x11
3:
  ldr x12,[x9],8
4:
  cmp x12,x11
  b.HS 5f
  ldr A,[x12],8
  str A,[F],8
  b 4b
5:
  add x11,x11,WORKER_BYTES
  cmp x9,x10
  b.LO 3b
  add sp,sp,SHARED_SIZE
  lsr x9,C,32
  lsl x9,x9,1
  dup v4.8h,w9
  leave

// In: A = frame of Lpool_parallel, B = index of this worker
// In the loop T is the frame, P the slot for K and S the oldest entry of the
// own stack, which starts at R and ends at F.
Lpool_worker:
  entry
  keep(P,K)
  keep(J,S)
  mov T,A
  add P,T,SHARED_DEFERRED
  add P,P,B,lsl 3
  ldp C,D,[T,SHARED_SPAN]
  ldp E,R,[T,SHARED_SPAN+16]
  ldr x17,[T,SHARED_SPAN+32]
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
  add K,R,WORKER_STACK
  mov J,0
  b Lpool_wait

Lpool_trace:
  mov x9,WORKER_ROOM
  add x9,F,x9
  cmp x9,K
  b.HS Lpool_full
  cmp S,F
  b.HS Lpool_empty
  ldr x9,[T,SHARED_WAITING]
  cbnz x9,Lpool_share
Lpool_next:
  ldr A,[F,-8]!
  lsr x10,A,48
  cbnz x10,Lpool_part
  ldrb wb,[A]
Lpool_visit:
  and B,B,127
  sub x9,A,E
  if_leaf x9,x11,x12,x13,Lpool_leaf
  cmp B,127
  b.EQ Lpool_part
  add A,x17,x9,lsl 3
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
  // Queue the second word of a pair and follow the first, as Lpool_drain does.
  // Fall back for interiors.
  ldp x9,x10,[A]
  and x9,x9,0x7fffffffffff
  and x10,x10,0x7fffffffffff
  sub x9,x9,C
  sub x10,x10,C
  mov w13,128
  cmp x10,D
  b.HS 1f
  prfm pldl1keep,[x17,x10]
  add x10,E,x10,lsr 3
  ldrb w12,[x10]
  cbz w12,2f
  tbnz w12,7,1f
  ldsetb w13,w12,[x10]
  tbnz w12,7,1f
  str x10,[F],8
1:
  cmp x9,D
  b.HS Lpool_trace
  add x9,E,x9,lsr 3
  ldrb w11,[x9]
  cbz w11,2f
  tbnz w11,7,Lpool_trace
  ldsetb w13,w11,[x9]
  tbnz w11,7,Lpool_trace
  // Follow it at once unless another worker waits or the stack is full.
  ldr x10,[T,SHARED_WAITING]
  mov x12,WORKER_ROOM
  add x12,F,x12
  cmp x12,K
  ccmp x10,0,0,LO
  b.NE 3f
  mov A,x9
  mov B,x11
  b Lpool_visit
3:
  str x9,[F],8
  b Lpool_trace
2:
  bl Lpool_shared
  b Lpool_trace

// Count the bytes of a cell without references.
Lpool_leaf:
  cmp B,127
  b.NE 1f
  ldr B,[x17,x9,lsl 3]
1:
  add J,J,B,lsl 3
  b Lpool_trace

// Trace a part of the large block at tag A. X10 is not zero for later parts.
Lpool_part:
  lsr x10,A,48
  and A,A,0xffffffffffff
  sub x9,A,E
  add x9,x17,x9,lsl 3
  ldr B,[x9]
  tbnz B,63,Lpool_defer
  lsl x11,x10,PART_SHIFT-3
  add x12,x11,PART_WORDS
  cmp x12,B
  b.HS 1f
  // Below the children, the rest is the first thing to give away.
  add x10,x10,1
  orr A,A,x10,lsl 48
  str A,[F],8
  mov B,x12
  b 2f
1:
  add J,J,B,lsl 3
2:
  add A,x9,x11,lsl 3
  add B,x9,B,lsl 3
  bl Lpool_shared
  b Lpool_trace
Lpool_defer:
  // Only the main thread traces weak containers.
  str A,[K,-8]!
  b Lpool_trace

// Give old entries away, since they lead to more work than new ones: one for
// each waiting worker or an eighth of many, but at most half.
// In: x9 = number of waiting workers
Lpool_share:
  ldr x10,[T,SHARED_TOP]
  ldr x11,[T,SHARED_SPAN+24]
  cmp x10,x11
  b.HI Lpool_next
  sub x10,F,S
  cmp x10,32
  b.LS Lpool_next
  lsr x14,x10,6
  cmp x14,x9
  csel x14,x14,x9,HS
  lsr x10,x10,4
  cmp x14,x10
  csel x14,x14,x10,LO
  bl Lpool_give
  b Lpool_next

// Make room. Give away half of the stack and move the rest down.
Lpool_full:
  sub x9,K,R
  cmp x9,WORKER_STACK/2
  b.LO Lpool_crowded
  sub x14,F,S
  lsr x14,x14,4
  bl Lpool_give
  mov x9,R
1:
  cmp S,F
  b.HS 2f
  ldr x10,[S],8
  str x10,[x9],8
  b 1b
2:
  mov F,x9
  mov S,R
  b Lpool_trace

// Weak containers fill the stack. Leave the rest to the others.
Lpool_crowded:
  sub x14,F,S
  lsr x14,x14,3
  bl Lpool_give
  add x9,T,SHARED_BUSY
  mov x10,-1
  ldaddl x10,xzr,[x9]
  b Lpool_stop

Lpool_empty:
  add x9,T,SHARED_BUSY
  mov x10,-1
  ldaddl x10,xzr,[x9]
Lpool_wait:
  mov S,R
  mov F,R
  add x9,T,SHARED_WAITING
  mov x10,1
  ldadd x10,xzr,[x9]
  mov x14,WORKER_WAIT
  ldr x13,[T,SHARED_SPAN+24]
  add x15,T,SHARED_BUSY
1:
  // No worker takes work without tracing it, so one that leaves too early
  // only makes the mark slower.
  ldar x11,[x15]
  ldr x10,[T,SHARED_TOP]
  cmp x10,x13
  b.HI 3f
  cbz x11,2f
  isb
  subs x14,x14,1
  b.NE 1b
2:
  add x9,T,SHARED_WAITING
  mov x10,-1
  ldadd x10,xzr,[x9]
Lpool_stop:
  str K,[P]
  add x9,T,SHARED_LIVE
  ldadd J,xzr,[x9]
  take(J,S)
  take(P,K)
  leave
3:
  bl Lpool_lock
  ldr x10,[T,SHARED_TOP]
  subs x11,x10,x13
  b.HI 4f
  stlr wzr,[x9]
  b 1b
4:
  // Take a share of the entries, 1 to 64.
  lsr x11,x11,3
  mov x12,POOL_WORKERS
  udiv x11,x11,x12
  cmp x11,64
  mov x12,64
  csel x11,x11,x12,LO
  cmp x11,0
  csinc x11,x11,xzr,NE
5:
  ldr x12,[x10,-8]!
  str x12,[F],8
  subs x11,x11,1
  b.NE 5b
  mov x12,1
  ldadd x12,xzr,[x15]
  add x11,T,SHARED_WAITING
  mov x12,-1
  ldadd x12,xzr,[x11]
  str x10,[T,SHARED_TOP]
  stlr wzr,[x9]
  b Lpool_trace

// Move the X14 oldest entries of this worker to the main stack. It has room for
// every block of the pool, and no block is on two stacks.
// Clobbers: x9 to x14
Lpool_give:
  mov x13,x30
  bl Lpool_lock
  ldr x10,[T,SHARED_TOP]
1:
  cbz x14,2f
  ldr x11,[S],8
  str x11,[x10],8
  sub x14,x14,1
  b 1b
2:
  str x10,[T,SHARED_TOP]
  stlr wzr,[x9]
  ret x13

// Out: x9 = address of the lock
// Clobbers: x11, x12
Lpool_lock:
  add x9,T,SHARED_LOCK
  mov w12,1
1:
  swpa w12,w11,[x9]
  cbz w11,3f
2:
  isb
  ldr w11,[x9]
  cbnz w11,2b
  b 1b
3:
  ret

// TIMERS_HEAD holds the capacity, used table slots, a binary heap ordered
// by due time and sequence, then a handle table with twice the capacity.
// Table entries are 0 when empty, 1 when removed, or the timer. Both keep
// callbacks and arguments visible to the GC.
#define TIMER_INDEX 0
#define TIMER_DUE 8
#define TIMER_HANDLE 16
#define TIMER_REPEAT 24
#define TIMER_CALLBACK 32
#define TIMER_COUNT 40
#define TIMER_SEQ 48
#define TIMER_ARGS 56

Lhost_timer:
  cmp C,PerformanceNow
  ne 1f
  system(js_monotonic_now)
#ifdef __aarch64__
  ldr d1,[S,CLOCK_ORIGIN]
  fsub d0,d0,d1
#else
  subsd xmm0,[S+CLOCK_ORIGIN]
#endif
  fpout(A)
  jump Ldispatch_done
1:
  cmp C,ClearTimeout
  lo 1f
  cmp C,ClearInterval
  ls Lclear_timer
1:
  cmp F,0
  eq Lthrow_no_callback
  ld(A,D,-16)
  invoke(Lcallable)
  ne Lthrow_value_callback
  cmp C,QueueMicrotask
  eq Lqueue_microtask
  imm(A,0)
  cmp F,2
  hs 1f
  imm(F,0)
  jump 2f
1:
  minus(F,2)
  keep(C,D)
  keep(F,F)
  ld(A,D,-32)
  invoke(Larray_integer)
  take(F,B)
  take(C,D)
  imm(B,0x7fffffff)
  cmp A,B
  ls 2f
  imm(A,0)
2:
  imm(E,0)
  cmp C,SetInterval
  ne 3f
  cmp A,0
  ne 1f
  imm(A,1)
1:
  mov E,A
3:
  cmp F,4096
  hi Lthrow_limit
  keep(D,F)
  mov B,F
  shlq(B,3)
  plus(B,TIMER_ARGS)
  invoke(Lreserve)
  take(D,F)
  st(E,C,TIMER_REPEAT)
  ld(B,D,-16)
  st(B,C,TIMER_CALLBACK)
  st(F,C,TIMER_COUNT)
  minus(D,32)
  mov E,C
1:
  cmp F,0
  eq 2f
  minus(D,16)
  ld(B,D,0)
  st(B,E,TIMER_ARGS)
  plus(E,8)
  minus(F,1)
  jump 1b
2:
  ld(D,S,REALM_ROOT)
  ld(B,D,TIMER_ID)
  plus(B,1)
  st(B,D,TIMER_ID)
  st(B,D,HOST_PENDING)
  st(B,C,TIMER_HANDLE)
  ld(B,D,TIMERS_HEAD)
  cmp B,0
  eq 1f
  ld(E,B,8)
  ld(B,B,0)
  cmp E,B
  lo 2f
1:
  invoke(Ltimer_grow)
2:
  invoke(Ltimer_insert)
  ld(A,C,TIMER_HANDLE)
  invoke(Ltimer_probe)
  st(C,B,0)
  ld(B,D,TIMERS_HEAD)
  ld(E,B,8)
  plus(E,1)
  st(E,B,8)
  ld(A,C,TIMER_HANDLE)
  jump Lbuffer_number

// C is the timer, A the delay in ms. Equal deadlines run in FIFO order.
Ltimer_insert:
  entry
  keep(C,A)
  system(js_monotonic_now)
  take(C,A)
#ifdef __aarch64__
  scvtf d1,A
  fadd d0,d0,d1
#else
  cvtsi2sd xmm1,A
  addsd xmm0,xmm1
#endif
  fpout(A)
  st(A,C,TIMER_DUE)
  ld(D,S,REALM_ROOT)
  ld(B,D,TIMER_ID)
  plus(B,1)
  st(B,D,TIMER_ID)
  st(B,C,TIMER_SEQ)
  ld(B,D,TIMERS_TAIL)
  mov E,B
  plus(E,1)
  st(E,D,TIMERS_TAIL)
  invoke(Ltimer_sift)
  leave

// Remove timer C from the heap. D is the root realm.
Ltimer_remove:
  ld(B,C,TIMER_INDEX)
  ld(E,D,TIMERS_TAIL)
  minus(E,1)
  st(E,D,TIMERS_TAIL)
  mov F,E
  ld(A,D,TIMERS_HEAD)
  shlq(E,3)
  plus(E,A)
  ld(C,E,16)
  // The collector scans the whole heap, including unused slots.
  imm(H,0)
  st(H,E,16)
  cmp B,F
  ne Ltimer_sift
  ret

// Place timer C at heap index B, moving parents down or children up.
Ltimer_sift:
  entry
  ld(A,D,TIMERS_HEAD)
  plus(A,16)
1:
  cmp B,0
  eq 3f
  mov E,B
  minus(E,1)
  shrq(E,1)
  mov F,E
  shlq(F,3)
  ld(F,A,F)
  mov G,C
  invoke(Ltimer_compare)
  ls 3f
  mov H,B
  shlq(H,3)
  st(F,A,H)
  st(B,F,TIMER_INDEX)
  mov B,E
  jump 1b
3:
  mov E,B
  shlq(E,1)
  plus(E,1)
  ld(H,D,TIMERS_TAIL)
  cmp E,H
  hs 5f
  mov F,E
  shlq(F,3)
  ld(F,A,F)
  plus(E,1)
  cmp E,H
  hs 4f
  mov G,E
  shlq(G,3)
  ld(G,A,G)
  invoke(Ltimer_compare)
  lo 4f
  mov F,G
  plus(E,1)
4:
  minus(E,1)
  mov G,C
  invoke(Ltimer_compare)
  hs 5f
  mov H,B
  shlq(H,3)
  st(F,A,H)
  st(B,F,TIMER_INDEX)
  mov B,E
  jump 3b
5:
  mov H,B
  shlq(H,3)
  st(C,A,H)
  st(B,C,TIMER_INDEX)
  leave

// Flags compare timer F with G by due time, then by sequence.
Ltimer_compare:
  ld(H,F,TIMER_DUE)
  ld(T,G,TIMER_DUE)
  cmp H,T
  ne 1f
  ld(H,F,TIMER_SEQ)
  ld(T,G,TIMER_SEQ)
  cmp H,T
1:
  ret

// Find handle A in root D. B is its table slot or the first empty one,
// and E is the timer or zero.
Ltimer_probe:
  ld(G,D,TIMERS_HEAD)
  ld(F,G,0)
  mov E,F
  shlq(E,3)
  plus(G,E)
  shlq(F,1)
  minus(F,1)
  mov B,A
1:
  mask(B,F)
  mov H,B
  shlq(H,3)
  plus(H,G)
  ld(E,H,16)
  cmp E,1
  lo 2f
  eq 3f
  ld(T,E,TIMER_HANDLE)
  cmp T,A
  eq 2f
3:
  plus(B,1)
  jump 1b
2:
  mov B,H
  plus(B,16)
  ret

// Rebuild the heap and table in root D with room for twice the timers.
// Keeps A and C.
Ltimer_grow:
  entry
  keep(C,A)
  ld(E,D,TIMERS_TAIL)
  shlq(E,1)
  imm(F,16)
1:
  cmp F,E
  hi 2f
  shlq(F,1)
  jump 1b
2:
  mov G,F
  shlq(G,3)
  mov B,G
  shlq(B,1)
  plus(B,G)
  plus(B,16)
  keep(F,G)
  invoke(Lreserve)
  take(F,G)
  ld(D,S,REALM_ROOT)
  st(F,C,0)
  ld(E,D,TIMERS_TAIL)
  st(E,C,8)
  mov B,C
  plus(B,G)
  plus(B,G)
  plus(B,G)
  mov A,E
  shlq(A,3)
  plus(A,C)
  imm(H,0)
3:
  cmp A,B
  hs 4f
  st(H,A,16)
  plus(A,8)
  jump 3b
4:
  ld(A,D,TIMERS_HEAD)
  st(C,D,TIMERS_HEAD)
  mov B,C
5:
  cmp E,0
  eq 6f
  ld(H,A,16)
  st(H,B,16)
  plus(A,8)
  plus(B,8)
  minus(E,1)
  jump 5b
6:
  mov C,B
7:
  ld(A,D,TIMERS_HEAD)
  cmp C,A
  eq 8f
  minus(C,8)
  ld(A,C,16)
  ld(A,A,TIMER_HANDLE)
  invoke(Ltimer_probe)
  ld(E,C,16)
  st(E,B,0)
  jump 7b
8:
  take(C,A)
  leave

Lclear_timer:
  cmp F,0
  eq 4f
  ld(A,D,-16)
  invoke(Larray_integer)
  ld(D,S,REALM_ROOT)
  ld(B,D,TIMERS_HEAD)
  cmp B,0
  eq 4f
  invoke(Ltimer_probe)
  cmp E,0
  eq 4f
  imm(C,1)
  st(C,B,0)
  mov C,E
  invoke(Ltimer_remove)
4:
  imm(A,Tag)
  jump Ldispatch_done

// Keep outstanding Promises reachable from the script until delivery.
// Each node holds next, previous and the tagged Promise.
Lasync_op:
  cmp F,0
  eq Lthrow_string_argument
  ld(A,D,-16)
  imm(B,StrTag)
  cmp A,B
  lo Lthrow_string_argument
  imm(E,ArrTag)
  cmp A,E
  hs Lthrow_string_argument
  untag A
  addr(C,Lempty)
  cmp F,2
  lo 1f
  ld(F,D,-32)
  imm(G,Tag)
  cmp F,G
  eq 1f
  cmp F,B
  lo Lthrow_string_argument
  cmp F,E
  hs Lthrow_string_argument
  mov C,F
  untag C
1:
  keep(A,C)
  invoke(Lpromise_new)
  keep(A,A)
  imm(B,32)
  invoke(Lreserve)
  mov D,C
  take(A,E)
  take(B,C)
  keep(A,D)
  mov A,S
  system(js_async_request)
  cmp A,0
  eq Lthrow_limit
  cmp A,1
  ne Lthrow_unsupported
  take(A,D)
  ld(B,S,ASYNC_ROOTS)
  st(B,D,0)
  imm(C,0)
  st(C,D,8)
  st(A,D,16)
  cmp B,0
  eq 1f
  st(D,B,8)
1:
  st(D,S,ASYNC_ROOTS)
  imm(B,1)
  st(B,S,HOST_PENDING)
  jump Ldispatch_done

Lhost_event:
  entry
  keep(A,A)
  imm(A,Inf)
  ld(B,S,TIMERS_TAIL)
  cmp B,0
  eq 1f
  ld(B,S,TIMERS_HEAD)
  ld(B,B,16)
  ld(A,B,TIMER_DUE)
1:
  argfp(A)
  mov A,S
  mov B,SP
  system(js_thread_event)
  cmp A,0
  eq 5f
  cmp A,EVENT_PENDING
  eq Lpending
  cmp A,EVENT_IDLE
  ne 11f
  invoke(Lcollect_idle)
  imm(A,1)
  jump 5f
11:
  cmp A,EVENT_TIMER
  eq 1f
  hi Lop_complete
  invoke(Latomic_status)
  imm(B,1)
  jump Lasync_settle
1:
  mov D,S
  ld(C,S,TIMERS_HEAD)
  ld(C,C,16)
  keep(C,D)
  invoke(Ltimer_remove)
  take(C,D)
  // Reinsert before dispatch so the callback can cancel its own interval.
  ld(A,C,TIMER_REPEAT)
  cmp A,0
  eq 1f
  invoke(Ltimer_insert)
  jump 2f
1:
  ld(A,C,TIMER_HANDLE)
  invoke(Ltimer_probe)
  imm(E,1)
  st(E,B,0)
2:
  keep(S,P)
  keep(K,K)
  mov R,SP
  mov B,C
  invoke(Lrealm_find)
  mov S,E
  mov P,S
  plus(P,GLOBALS)
  mov K,S
  plus(K,ROOT_ENV)
  ld(A,C,TIMER_CALLBACK)
  ld(B,K,RECEIVER)
  keep(A,B)
  ld(A,C,TIMER_COUNT)
  mov D,A
2:
  cmp D,0
  eq 3f
  ld(B,C,TIMER_ARGS)
  keep(B,B)
  plus(C,8)
  minus(D,1)
  jump 2b
3:
  mov B,SP
  invoke(Ldispatch)
  mov SP,R
  take(K,B)
  take(S,P)
4:
  imm(A,1)
5:
  plus(SP,16)
  leave

// The response belongs to the host queue until the next event or cleanup.
Lop_complete:
  mov R,A
  ld(B,SP,8)
  ld(B,B,0)
  invoke(Lreserve)
  mov A,C
  ld(B,SP,8)
  ld(C,B,0)
  plus(B,8)
  system(memcpy)
  imm(B,StrTag)
  bits(A,B)
  imm(B,1)
  cmp R,EVENT_REJECT
  ne 1f
  mov D,SP
  keep(A,A)
  imm(F,1)
  imm(C,Error)
  invoke(Lerror_new)
  plus(SP,16)
  imm(B,2)
1:
Lasync_settle:
  take(C,D)
  ld(D,C,0)
  ld(E,C,8)
  ld(C,C,16)
  cmp D,0
  eq 2f
  st(E,D,8)
2:
  cmp E,0
  eq 3f
  st(D,E,0)
  jump 4f
3:
  st(D,S,ASYNC_ROOTS)
4:
  invoke(Lpromise_settle)
  imm(A,1)
  leave

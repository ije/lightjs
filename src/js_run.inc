// Only yield between turns. No native frame or caller's output pointer
// survives a poll.
.globl ext(js_resume)
ext(js_resume):
  start_engine 1
  st(B,S,OUTPUT)
  mov P,S
  plus(P,GLOBALS)
  mov K,S
  plus(K,ROOT_ENV)
  ld(R,S,RUN_MODULE)
  jump Lrun_event

.globl ext(js_run)
ext(js_run):
  start_engine
Lrun_script:
  st(B,S,OUTPUT)
  ld(A,S,MODULE_HOST)
  cmp A,0
  eq 1f
  ld(B,A,48)
  st(B,S,SLOTS)
  ld(B,A,32)
  st(B,S,MODULE_ROOT)
  ld(B,A,40)
  st(B,S,MODULE_LAST)
  cmp B,0
  eq 1f
  imm(C,0)
  st(C,B,0)
1:
  forget_views
  mov P,S
  plus(P,GLOBALS)
  ld(A,S,HEAP_START)
  plus(A,7)
  mask(A,-8)
  st(A,S,POOL_START)
  st(A,S,POOL_TOP)
  st(A,S,POOL_END)
  // Even a short intervening run can leave older pages above its end.
  ld(B,S,POOL_FRESH)
  cmp B,A
  ls 1f
  minus(B,A)
  ld(C,S,POOL_PRIOR)
  cmp B,C
  ls 1f
  st(B,S,POOL_PRIOR)
1:
  st(A,S,POOL_FRESH)
#ifdef __aarch64__
  clear_instance_runs
#ifdef YOUNG_BYTES
  str xzr,[S,YOUNG_START]
  str xzr,[S,YOUNG_TOP]
  str xzr,[S,YOUNG_END]
#endif
  str xzr,[S,POOL_SWEEP]
  str xzr,[S,POOL_GAP]
  str xzr,[S,POOL_SMALL]
  str xzr,[S,POOL_LARGE]
  str xzr,[S,POOL_LARGE_END]
  // Shape transitions use only compiled keys. Keep their identity across
  // runs in the last 16 MiB of the pool, beyond the mark queue.
  mov B,POOL_SPACE-0x1000000
  add B,B,A
  ldr C,[S,SHAPE_BASE]
  cbnz C,1f
  str B,[S,SHAPE_BASE]
  mov C,B
  symbol_begin C,D
  str C,[S,SHAPE_NEXT]
  str xzr,[S,MERGE_TABLE]
  // Each root holds its own address, capacity, first transition and length.
  add C,S,SHAPE_ROOTS
  add C,C,24
  mov D,2*8
2:
  stp C,D,[C,-24]
  add C,C,32
  lsl D,D,1
  cmp D,MAX_SHAPE_FIELDS*8
  ls 2b
1:
  sub B,B,0x40000
  str B,[S,MEMBER_TABLE]
  forget_members S,B,1
#else
  // Keep constructor layouts outside the collected pool. Each node has its
  // root, the capacity, a sibling and a child link before its immutable key
  // vector. A root has the layout of its literal instead of the sibling.
  // The roots are followed by the hints of fresh_layout.
  lea B,[A+POOL_SPACE-0x1000000]
  cmp qword ptr [S+SHAPE_BASE],0
  jne 1f
  lea C,[B+32]
  st(C,S,SHAPE_BASE)
  mov qword ptr [C-24],SHAPE_FIELDS*8
  mov qword ptr [C+LAYOUT_ROOT-24],LAYOUT_WIDE
  mov qword ptr [C+2*LAYOUT_ROOT-24],LAYOUT_WIDEST
  mov [C-32],C
  lea D,[C+LAYOUT_ROOT]
  mov [D-32],D
  add D,LAYOUT_ROOT
  mov [D-32],D
  // Loops read the first key before they look at the length.
  lea D,[rip+Llayout_none]
  mov [C+LAYOUT_ROOT+8],D
  mov [C+2*LAYOUT_ROOT+8],D
  plus(C,LAYOUT_SYMBOLS)
  symbol_begin C,D
  st(C,S,SHAPE_NEXT)
1:
  minus(B,0x40000)
  st(B,S,MEMBER_TABLE)
  forget_members S,B
  imm(B,0)
  st(B,S,POOL_SMALL)
  st(B,S,POOL_LARGE)
  st(B,S,POOL_LARGE_END)
#endif
  imm(B,POOL_BYTES)
  plus(B,A)
  st(B,S,POOL_MARK)
#ifdef __aarch64__
  sub C,B,A,lsr 3
#else
  mov C,A
  shr C,3
  neg C
  add C,B
#endif
  st(C,S,POOL_TAG_BASE)
  imm(B,POOL_SPACE)
  plus(A,B)
  st(A,S,HEAP)
  st(A,S,POOL_AT)
  imm(A,-1)
  st(A,S,POOL_FREE)
  imm(A,0)
  st(A,S,POOL_COLD)
  st(A,S,POOL_KEEP)
  st(A,S,IDLE_SINCE)
  // This address in the pool would keep a large buffer alive.
  st(A,S,COMPILE_HEAP_LIMIT)
  mov B,S
  plus(B,STRINGS)
  ld(A,B,8)
  st(A,B,0)
  imm(A,Tag)
  st(A,S,COMPLETION)
  ld(B,S,PRELUDE_END)
  st(B,S,GLOBAL_END)
  imm(B,0)
  st(B,S,GLOBAL_THIS)
  imm(C,GlobalThis)
  st(C,S,GLOBAL_THIS+8)
  st(B,S,GLOBAL_THIS+NONEXT)
  st(B,S,OBJECT_PROTO)
  st(B,S,INDEXED_PROTO)
  st(B,S,SLOTS_BARE)
  st(B,S,VIEW_BUFFERS)
  st(B,S,READ_OWNER)
  st(B,S,OBJECT_PROTO+NONEXT)
  st(B,S,REFLECT_THIS+8)
  st(B,S,REGEXP_PROTO+8)
  st(B,S,REGEXP_EXEC_SLOT)
  st(B,S,APPEND_OPEN)
  st(B,S,APPEND_TOP)
  st(B,S,APPEND_END)
  st(B,S,ASCII_BASE)
  st(B,S,UNITS_SOURCE)
  st(B,S,LENGTH_SOURCE)
  st(B,S,VIEW_SOURCE)
  st(B,S,ZONE_CACHE)
  st(B,S,CURRENCY_NAMES)
  st(B,S,DATE_PROTO)
  st(B,S,DATE_ZONE)
  st(B,S,INTL_FALLBACK)
  st(B,S,LOCAL_FORMATS)
  ld(C,S,REALM_ROOT)
  forget_clean C,B
  st(B,C,JOIN_ACTIVE)
  mov C,S
  plus(C,SCRIPT_SIZE)
  st(C,S,CONCAT_TOP)
  st(B,S,ARRAY_PROTO)
  st(B,S,ARRAY_PROTO+8)
  st(B,S,STRING_PROTO)
  st(B,S,STRING_PROTO+8)
  st(B,S,INDEXED_STRING_PROTO)
  .irp field,INDEXED_PROTO,INDEXED_STRING_PROTO
    ld(C,S,REALM_ROOT)
    ld(C,C,\field)
    st(C,S,\field)
  .endr
  mov C,A
  plus(C,1)
  st(C,S,OBJECT_PROTO+PROTO)
  root_proto C,D
  st(C,S,GLOBAL_THIS+PROTO)
  st(B,S,HANDLER)
  st(B,S,UNCAUGHT)
  st(B,S,NATIVE_CACHE)
  st(B,S,ARRAY_NATIVE)
  mov D,S
  plus(D,CACHE_PAGE)
  imm(C,RUN_CACHES-CACHE_PAGE)
  plus(D,C)
  imm(C,(RUN_CACHES_END-RUN_CACHES)/8)
1:
  st(B,D,0)
  plus(D,8)
  minus(C,1)
  jnz(C,1b)
  st(B,S,MODULE_SOURCE_PROTO)
  st(B,S,LAZY_CACHE)
  st(B,S,HOSTED_METHODS)
  st(B,S,EVAL_CACHE)
  st(B,S,EVAL_BINDINGS)
  st(B,S,SCRIPT_BINDINGS)
  st(B,S,WITH_CLOSURES)
  st(B,S,SYMBOL_REGISTRY)
  st(B,S,SYMBOL_PROTO+8)
  st(B,S,NUMBER_PROTO)
  st(B,S,BOOL_PROTO)
  st(B,S,BIG_PROTO)
  st(B,S,GENERATOR_PROTO)
  st(B,S,GENERATOR_FN_PROTO)
  st(B,S,JOBS_HEAD)
  st(B,S,UNHANDLED)
  st(B,S,HOST_PENDING)
  st(B,S,ASYNC_ROOTS)
  st(B,S,RUN_VALUE)
  st(B,S,RUN_MODULE)
  st(B,S,TIMERS_HEAD)
  st(B,S,TIMERS_TAIL)
  st(B,S,TIMER_ID)
  st(B,S,JOBS_TAIL)
  st(B,S,PROMISE_CALLBACK)
  st(B,S,PROMISE_PROTO)
  st(B,S,ASYNC_GEN_PROTO)
  st(B,S,ASYNC_FN_PROTO)
  st(B,S,ASYNC_GEN_FN_PROTO)
  st(B,S,RANDOM_STATE)
  st(B,S,RANDOM_STATE+8)
  st(B,S,SET_ITER_PROTO)
  st(B,S,MAP_ITER_PROTO)
  st(B,S,ITER_PROTO)
  st(B,S,ITER_ARRAY_PROTO)
  st(B,S,ITER_HELPER_PROTO)
  st(B,S,ITER_WRAP_PROTO)
  st(B,S,ITER_STRING_PROTO)
  system(js_monotonic_now)
  fpout(A)
  st(A,S,CLOCK_ORIGIN)
  mov K,S
  plus(K,ROOT_ENV)
  // The last context links to itself: a call of an arrow reads RECEIVER there.
  st(K,K,PARENT)
  mov B,S
  plus(B,GLOBAL_THIS)
  imm(C,ObjTag)
  bits(B,C)
  st(B,K,RECEIVER)
  invoke(Linit_proto)
  ld(A,S,REALM_SETUP)
  cmp A,0
  eq 1f
  invoke(Lrealm_init)
1:
  imm(A,Tag)
  ld(B,S,SLOTS)
  mov C,P
  plus(C,B)
1:
  cmp C,P
  eq 2f
  st(A,C,0)
  minus(C,8)
  jump 1b
2:
  mov A,S
  plus_far A,SYMBOLS
  ld(B,S,GLOBAL_END)
  jnz(B,2f)
  ld(B,S,NEXT_NAME)
2:
  // A global var can read the existing property in its initializer.
  mov C,S
  plus(C,GLOBAL_THIS)
  ld(D,C,8)
  cmp D,GlobalThis
  ne 1f
4:
  cmp A,B
  hs 1f
  ld(D,A,16)
  plus(A,40)
  cmp D,Var
  ne 4b
  invoke(Lglobal_init)
1:
  entry_frame A,B,1f
  invoke(Lhost_install)
1:
  invoke(Linterp_main)
  // A host that creates a child realm reads its script completion here.
  st(A,S,COMPLETION)
  ld(R,S,MODULE_ROOT)
  cmp R,0
  ne Lmodule_run
Lrun_jobs:
  // An entry runs the jobs later and keeps the realm.
  entry_frame B,C,1f
  st(A,S,HOST_VALUE)
  jump Lok
1:
  ld(B,S,JOBS_HEAD)
  jnz(B,1f)
  // End the script's WeakRef lifetime before the first host event.
  ld(B,S,HOST_PENDING)
  jz(B,Lrun_output)
1:
  keep(A,A)
  invoke(Ldrain_jobs)
  take(A,B)
  ld(B,S,HOST_PENDING)
  jz(B,Lrun_output)
  st(A,S,RUN_VALUE)
  imm(R,0)
// R holds the root module while top-level await is pending.
Lrun_event:
  invoke(Lhost_event)
  cmp A,0
  eq 1f
  invoke(Ldrain_jobs)
  cmp R,0
  ne Lmodule_check
  jump Lrun_event
1:
  cmp R,0
  ne Lthrow_limit
  ld(A,S,RUN_VALUE)
Lrun_output:
  ld(B,S,OUTPUT)
  cmp B,0
  eq Lok
  invoke(Lto_text)
  ld(B,S,OUTPUT)
  st(A,B,0)

// Fall through to Lok.
#include "runtime_errors.inc"

#include "gc_cells.inc"

// REG = end of the records of what can still die.
.macro wait_end reg
  imm(\reg,WAIT_END-POOL_ROWS)
  plus(\reg,E)
.endm

// Keep the entry ITEM of a weak map or set.
.macro keep_entry item,data
  mov G,\item
.ifnc \data,C
  sub G,G,\data
  add G,G,C
.endif
  invoke(Lweak_keep)
.endm

#if POOL_WORKERS
#include "gc_parallel_mark_arm64.inc"
#endif

.macro pool_forget
  // Lplace_forget looks for the dead places.
  forget_descriptors A,B,1,0
  ld(A,S,GC_COUNT)
  plus(A,1)
  st(A,S,GC_COUNT)
  forget_views
  imm(A,0)
  st(A,S,INDEX_OWNER)
  st(A,S,INDEX_HEAD)
  st(A,S,SITE_KEY)
  ld(C,S,REALM_ROOT)
  st(A,C,FORIN_CLEAN)
  st(A,C,FORIN_CLEAN+8)
.endm

// Close the pages in use before a mark. Sets A to zero.
.macro pool_close
#ifdef __x86_64__
  mov A,S
  system(js_forget_sites)
#endif
  mov A,S
  system(js_page_close)
  pool_forget
.endm

// Branch if the current mark has not reached the shadow realm REG.
.macro if_waiting reg,tmp,label
  mov \tmp,\reg
  plus(\tmp,CACHE_PAGE)
  ld(\tmp,\tmp,REALM_STATE-CACHE_PAGE)
  cmp \tmp,REALM_WAITING
  eq \label
.endm

// Branch if REG is another realm than S and opened enough memory since its mark:
// GC_RECLAIM, or an eighth of this pool, or any if this pool has 512 MB of live cells.
.macro if_collectable reg,tmp,limit,label
  cmp \reg,S
  eq 9f
  ld(\tmp,\reg,POOL_USED)
  jz(\tmp,9f)
  ld(\limit,S,POOL_LIVE)
  shrq(\limit,29)
  jnz(\limit,\label)
  ld(\limit,S,POOL_LIVE)
  shrq(\limit,3)
  cmp \limit,GC_RECLAIM
  lo 8f
  imm(\limit,GC_RECLAIM)
8:
  cmp \tmp,\limit
  hs \label
9:
.endm

// Call C during a mark. Set the vector constant of Lpool_words again.
.macro mark_system name,words=0
  keep(C,D)
  keep(E,F)
.if \words
  mov C,B
  mov B,A
.endif
  mov A,S
  system(\name)
  take(E,F)
  take(C,D)
#ifdef __aarch64__
  lsr x9,C,32
  lsl x9,x9,1
  dup v4.8h,w9
#endif
.endm

// All roots outside the current pool. C,D,E describe the selected span.
Lpool_roots:
  imm(R,POOL_STACK-POOL_ROWS)
  plus(R,E)
#ifdef __aarch64__
  lsr x9,C,32
  lsl x9,x9,1
  dup v4.8h,w9
#endif
  entry
  mov F,R
  mov A,SP
  mov B,BP
  invoke(Lpool_words)
  mov K,S
  invoke(Lheader_roots)
  mov A,S
  plus(A,STRINGS)
  ld(B,A,0)
  invoke(Lpool_packed)
  // Compiled constants cannot refer to runtime objects. Modules also
  // keep mutable namespace and binding records in the compiled arena.
  ld(A,S,MODULE_HOST)
  cmp A,0
  eq 1f
  mov A,S
  plus_far A,COMPILED_START
  ld(B,S,COMPILED_END)
  invoke(Lpool_packed)
1:
  ld(A,S,POOL_START)
  imm(B,POOL_SPACE)
  plus(A,B)
  ld(B,S,HEAP)
  invoke(Lpool_packed)
  leave

// Scan the header and the global variables of realm K. Do not touch unused
// parts. Reading a new page would commit it.
// Clobbers: A, B, G, H, T
Lheader_roots:
  entry
  mov A,K
  mov B,K
  plus(B,HEADER_BYTES)
  invoke(Lpool_words)
  mov A,K
  plus(A,GLOBALS)
  mov B,A
  ld(G,K,SLOTS)
  plus(B,G)
  plus(B,8)
  invoke(Lpool_words)
  mov B,K
  plus(B,CACHE_PAGE)
  ld(B,B,STAGED_NAMES-CACHE_PAGE)
  ld(G,K,NEXT_NAME)
  cmp B,G
  hs 1f
  mov B,G
1:
  mov A,K
  plus_far A,SYMBOLS
  invoke(Lpool_words)
  leave

// Other realms of the group can refer to this pool and its guests from everywhere, and
// no store between realms is recorded, so all their live cells are roots. A shadow realm
// waits until the mark finds a reference to it.
// In: K = state record of S, or zero to leave guests alone
// Clobbers: A, B, G, H, T
Lgroup_roots:
  entry
  keep(P,K)
  ld(P,S,REALM_ROOT)
1:
  cmp P,S
  eq 2f
  if_waiting P,A,2f
  invoke(Lrealm_roots)
2:
  ld(P,P,REALM_NEXT)
  jnz(P,1b)
  take(P,K)
  leave

// Scan the memory, the machine code and the guests of realm P once for references to
// the pool of S, its guests and waiting realms.
// In: K = state record of S, or zero to leave guests alone
// Clobbers: A, B, G, H, T
Lrealm_roots:
  entry
  keep(P,K)
  mov K,P
  invoke(Lheader_roots)
  mov A,K
  plus(A,STRINGS)
  ld(B,A,0)
  invoke(Lpool_packed)
  ld(A,K,MODULE_HOST)
  jz(A,1f)
  mov A,K
  plus_far A,COMPILED_START
  ld(B,K,COMPILED_END)
  invoke(Lpool_packed)
1:
  // A realm whose first script was stopped before it ran has no pool.
  ld(A,K,POOL_START)
  jz(A,4f)
  imm(B,POOL_SPACE)
  plus(A,B)
  ld(B,K,HEAP)
  invoke(Lpool_packed)
  ld(K,SP,8)
  mov A,P
  mov B,K
  mark_system js_realm_refs,1
  keep(A,A)
  jz(A,2f)
  ld(B,A,0)
  plus(A,8)
  jump 3f
2:
  // There is no memory for a list. Dead cells can keep others alive this time.
  ld(A,P,POOL_START)
  ld(B,P,POOL_FRESH)
3:
  invoke(Lwasm_words)
  take(A,B)
  mark_system js_refs_free,1
4:
  take(P,K)
  invoke(Lcode_roots)
  jump Lwasm_guests

// Keep everything that the machine code of realm P refers to: watched
// prototypes and function literals in vm_cell.object, and the eval code in
// vm_block.slot.
Lcode_roots:
  entry
  keep(P,K)
  mov K,P
  plus(K,CACHE_PAGE)
  ld(K,K,JIT_PROTO_CELLS-CACHE_PAGE)
1:
  jz(K,2f)
  mov A,K
  mov B,K
  plus(A,8)
  plus(B,16)
  invoke(Lpool_words)
  ld(K,K,0)
  jump 1b
2:
  ld(K,SP,0)
  plus(K,CACHE_PAGE)
  ld(K,K,JIT_CHUNKS-CACHE_PAGE)
3:
  jz(K,6f)
  ld(P,K,8)
4:
  jz(P,5f)
  mov A,P
  plus(A,JIT_BLOCK_SLOT)
  mov B,A
  plus(B,8)
  invoke(Lpool_words)
  ld(P,P,0)
  jump 4b
5:
  ld(K,K,0)
  jump 3b
6:
  take(P,K)
  leave

// A major mark keeps the objects of vm_cell only for code whose slot is live.
// Set JIT_BLOCK_LIVE in this code. Slots outside the
// pool belong to static code. Marked objects go to the work list.
Lcode_trace:
  entry
  keep(P,K)
  mov K,S
  plus(K,CACHE_PAGE)
  ld(K,K,JIT_CHUNKS-CACHE_PAGE)
1:
  jz(K,4f)
  ld(P,K,8)
2:
  jz(P,3f)
  ld(G,P,JIT_BLOCK_SLOT)
  invoke(Lweak_block)
  cmp H,128
  lo 21f
  imm(A,1)
  st32(a,P,JIT_BLOCK_LIVE)
21:
  ld(P,P,0)
  jump 2b
3:
  ld(K,K,0)
  jump 1b
4:
  mov K,S
  plus(K,CACHE_PAGE)
  ld(K,K,JIT_PROTO_CELLS-CACHE_PAGE)
5:
  jz(K,8f)
  ld(P,K,16)
6:
  jz(P,7f)
  ld(A,P,8)
  ld(P,P,0)
  ld32(a,A,JIT_BLOCK_LIVE)
  cmp A,0
  eq 6b
  mov A,K
  mov B,K
  plus(A,8)
  plus(B,16)
  invoke(Lpool_words)
7:
  ld(K,K,0)
  jump 5b
8:
  take(P,K)
  leave

// The mark is complete. Forget the slots and objects of dead eval code.
// The next vm_sweep frees its machine code.
Lcode_forget:
  entry
  keep(P,K)
  mov K,S
  plus(K,CACHE_PAGE)
  ld(K,K,JIT_CHUNKS-CACHE_PAGE)
1:
  jz(K,4f)
  ld(P,K,8)
2:
  jz(P,3f)
  imm(B,0)
  ld32(a,P,JIT_BLOCK_LIVE)
  st32(b,P,JIT_BLOCK_LIVE)
  cmp A,0
  ne 21f
  st(B,P,JIT_BLOCK_SLOT)
21:
  ld(P,P,0)
  jump 2b
3:
  ld(K,K,0)
  jump 1b
4:
  mov K,S
  plus(K,CACHE_PAGE)
  ld(K,K,JIT_PROTO_CELLS-CACHE_PAGE)
5:
  jz(K,7f)
  ld(G,K,8)
#ifdef __aarch64__
  // Layouts are permanent.
  lsr A,G,48
  cmp A,SHAPE_KIND
  eq 6f
#endif
  invoke(Lweak_block)
  cmp H,128
  hs 6f
  imm(A,Tag)
  st(A,K,8)
6:
  ld(K,K,0)
  jump 5b
7:
#ifdef __aarch64__
  mark_system js_forget_records
#endif
  invoke(Lplace_forget)
  take(P,K)
  leave

// Find out whether a first mark would be short. Trace a limited number of
// cells, then clear their marks. Weak references count as strong.
// Out: A = 1 if little memory is reachable, else 0
// Clobbers: B, C, D, E, F, G, H, T, P, K, J
// Preserves: S, R
Lpool_probe:
  entry
  ld(C,S,POOL_START)
  ld(D,S,POOL_FRESH)
  minus(D,C)
  pool_rows E
  invoke(Lpool_roots)
  imm(K,0)
  invoke(Lgroup_roots)
  // J counts bytes and P traced cells.
  imm(J,0)
  imm(P,0)
1:
  cmp R,F
  hs 5f
  minus(F,8)
  ld(A,F,0)
  mov B,A
  shlq(B,64-2*CELL_BITS)
  shrq(B,64-CELL_BITS)
  shlq(A,64-CELL_BITS)
  shrq(A,64-CELL_BITS-3)
  plus(A,C)
  shlq(B,3)
  plus(P,1)
  plus(J,B)
  cmp J,GC_PROBE_BYTES
  hi 6f
  mov K,A
  plus(B,A)
3:
  // One large array can reach many cells, so check the limit often.
  mov A,B
  minus(A,4096)
  cmp A,K
  hs 4f
  mov A,K
4:
  keep(A,A)
  invoke(Lpool_words)
  take(B,A)
  mov G,F
  minus(G,R)
  shrq(G,3)
  plus(G,P)
  cmp G,GC_PROBE_CELLS
  hi 6f
  cmp B,K
  ne 3b
  jump 1b
5:
  // The cells without references are not on the stack.
  mov A,S
  system(js_page_unmark)
  cmp A,GC_PROBE_BYTES
  hi 7f
  imm(A,1)
  leave
6:
  mov A,S
  system(js_page_unmark)
7:
  imm(A,0)
  leave

// Mark this pool. Dead cells of realms that opened memory since their last
// mark would keep ours alive, and ours would keep theirs. If more than twice the
// cells of the last time stay live, mark those realms and then this pool again.
// In: S = realm
// Clobbers: everything else
// Preserves: S, R
Lpool_collect:
  entry
#if POOL_COPY
  bl Lpool_copied
  cbnz A,Lreturn_value
#endif
  ld(K,S,REALM_ROOT)
  ld(A,K,REALM_NEXT)
  jz(A,Lcollect_last)
  // The setup of a new realm runs on a stack without the callers' frames.
  ld(A,K,STACK_TOP)
  minus(A,BP)
  cmp A,LAUNCH_SPACE
  hi Lcollect_last
1:
  if_collectable K,A,B,2f
  ld(K,K,REALM_NEXT)
  jnz(K,1b)
  jump Lcollect_last
2:
  invoke(Lpool_mark)
  ld(A,S,POOL_LIVE)
  mov B,S
  plus(B,CACHE_PAGE)
  ld(B,B,GROUP_LIVE-CACHE_PAGE)
  shlq(B,1)
  imm(C,GC_MAX_BUDGET)
  plus(B,C)
  // A pool that is almost full needs all it can get.
  imm(C,0x20000000)
  cmp A,C
  hs 21f
  cmp A,B
  ls Lreturn_value
21:
  ld(K,S,REALM_ROOT)
  keep(S,S)
1:
  ld(S,SP,0)
  if_collectable K,A,B,2f
  jump 3f
2:
  keep(K,K)
  mov S,K
  invoke(Lpool_mark)
  take(K,A)
3:
  ld(K,K,REALM_NEXT)
  jnz(K,1b)
  take(S,A)
  // The budget depends on the work since the first mark of this pool.
  mark_ticks A
  ld(B,S,GC_TICKS)
  minus(A,B)
  st(A,S,GC_CLOCK)
  ld(A,S,GC_OPENED)
  st(A,S,POOL_USED)
Lcollect_last:
  invoke(Lpool_mark)
  ld(A,S,POOL_LIVE)
  mov B,S
  plus(B,CACHE_PAGE)
  st(A,B,GROUP_LIVE-CACHE_PAGE)
  leave

// An entry of a weak map or set with a live key keeps its value. That of a set is the key. Other
// entries get a record and wait on their key: its first word is the address of the first record
// (COLLECTION_SAVED), and the drain keeps the entries when it reaches the key. Each entry is
// visited once, so chains cost linear time.
// In: K = first container, T = first one that was visited before
// Out: T = K
// Clobbers: A, B, G, H, P, K
.macro pool_ephemerons data=C
  keep(K,T)
2:
  ld(G,K,COLLECTION_TABLE)
  invoke(Lweak_keep)
  mov P,K
  plus(P,COLLECTION_HEAD)
3:
  ld(P,P,COLLECTION_NEXT)
  jz(P,5f)
  in_copy P,\data
  ld(G,P,COLLECTION_KEY)
  invoke(Lweak_block)
  cmp H,128
  lo 4f
  keep_entry P,\data
  mov A,P
  plus(A,COLLECTION_VALUE)
  mov B,A
  plus(B,8)
  invoke(Lpool_words)
  jump 3b
4:
  // A cell that died in an earlier mark cannot be a key.
  jz(G,3b)
  mov T,G
  in_copy T,\data
  invoke(Lweak_wait)
  // A = first word of the record, T = cell of the key.
  mov A,K
  minus(A,\data)
  shlq(A,29)
  mov B,P
  minus(B,\data)
  shrq(B,3)
  bits(A,B)
  jnz(H,42f)
  ld(G,T,0)
  st(G,P,COLLECTION_SAVED)
  imm(B,0)
  invoke(Lweak_record)
  st(G,T,0)
  jump 3b
42:
  // Link the record behind the first one of this key.
  ld(T,T,0)
  ld(B,T,8)
  invoke(Lweak_record)
  st(G,T,8)
  jump 3b
5:
  ld(K,K,72)
  ld(T,SP,8)
  cmp K,T
  ne 2b
  take(T,K)
.endm

// Mark everything reachable, then free the rest.
Lpool_mark:
  entry
#if POOL_COPY
  add x9,S,CACHE_PAGE
  ldr x9,[x9,HEAP_COPY-CACHE_PAGE]
  cbz x9,1f
  mov A,S
  system(js_copy_drop)
1:
#endif
  mark_ticks A
  ld(B,S,GC_CLOCK)
  st(A,S,GC_CLOCK)
  minus(A,B)
  st(A,S,GC_TICKS)
  ld(A,S,POOL_USED)
  st(A,S,GC_OPENED)
  pool_close
  st(A,S,POOL_USED)
  ld(A,S,REALM_ROOT)
  ld(A,A,REALM_NEXT)
  jz(A,1f)
  mov A,S
  mov B,SP
  mov C,BP
  system(js_realm_begin)
1:
  imm(J,0)
  ld(C,S,POOL_START)
  ld(D,S,POOL_FRESH)
  minus(D,C)
  pool_rows E
  invoke(Lpool_roots)
  imm(A,0)
  st(A,S,POOL_WEAK)
  wait_end A
  st(A,S,POOL_WAIT)
  invoke(Lwasm_roots)
#if POOL_WORKERS
  // Share the first full pool too. Later marks use the previous live size.
  ldr A,[S,POOL_LIVE]
  mov B,GC_PARALLEL
  cmp A,B,lsr 2
  b.HI 7f
  ldr A,[S,POOL_STATE]
  cbnz A,1f
  cmp D,B
  b.LO 1f
7:
  cmp R,F
  b.HS 1f
#ifdef __linux__
  ldr w9,[S,MARK_THREADS]
  cbz w9,1f
#endif
  mov x17,C
  bl Lpool_parallel
#endif
1:
  imm(T,0)
1:
  keep(T,T)
11:
  invoke(Lpool_drain)
  invoke(Lwasm_trace)
  invoke(Lcode_trace)
  cmp R,F
  lo 11b
  take(T,K)
  // New containers are linked in front of those already visited.
  ld(K,S,POOL_WEAK)
  cmp K,T
  eq 6f
  pool_ephemerons
  jump 1b
6:
  // This pool is marked. Continue with a shadow realm that it refers to.
  ld(A,S,REALM_TRACE)
  jz(A,6f)
  mark_system js_realm_next
  jz(A,6f)
  mov P,A
  ld(K,S,WASM_STATE)
  invoke(Lrealm_roots)
  ld(T,S,POOL_WEAK)
  jump 1b
6:
#if POOL_COPY
Lpool_marked:
#endif
  // Drop the weak targets, tokens and entries that died. Link the WeakRefs to report
  // again, as this mark can drop some of them.
  imm(A,0)
  st(A,S,WEAK_REPORTS)
  ld(P,S,POOL_WAIT)
Lpool_weak_next:
  wait_end A
  cmp P,A
  hs Lpool_mark_done
  ld(K,P,0)
  mov T,K
  shrq(T,32)
  low32 K
  shlq(K,3)
  plus(K,C)
  plus(P,16)
  jnz(T,1f)
  ld(G,P,-8)
  imm(A,-1)
  cmp G,A
  eq 11f
  shlq(G,3)
  plus(G,C)
  invoke(Lweak_block)
  cmp H,128
  hs Lpool_weak_next
11:
  imm(A,Tag)
  st(A,K,32)
  ld(G,K,WEAK_NUMBER)
  cmp G,A
  eq Lpool_weak_next
  ld(G,S,WEAK_REPORTS)
  st(G,K,WEAK_REPORT)
  st(K,S,WEAK_REPORTS)
  jump Lpool_weak_next
1:
  imm(A,WAIT_REGISTRY)
  cmp T,A
  eq Lpool_weak_registry
  ld(G,K,COLLECTION_KEY)
  invoke(Lweak_block)
  cmp H,128
  hs Lpool_weak_next
  // Unlink the entry K of the container T.
  shlq(T,3)
  plus(T,C)
  ld(A,K,COLLECTION_PREV)
  ld(B,K,COLLECTION_NEXT)
  st(B,A,COLLECTION_NEXT)
  jz(B,2f)
  st(A,B,COLLECTION_PREV)
  jump 3f
2:
  st(A,T,COLLECTION_TAIL)
3:
  ld(B,T,COLLECTION_MASK)
  ld(A,K,COLLECTION_HASH)
  mask(A,B)
  shlq(A,3)
  ld(H,T,COLLECTION_TABLE)
  plus(A,H)
4:
  ld(H,A,0)
  cmp H,K
  eq 5f
  mov A,H
  plus(A,COLLECTION_CHAIN)
  jump 4b
5:
  ld(H,K,COLLECTION_CHAIN)
  st(H,A,0)
  ld(G,T,COLLECTION_SIZE)
  minus(G,1)
  st(G,T,COLLECTION_SIZE)
  // Shrink a sparse table in place so it can grow again from a small one. The
  // new one is at most half full.
  shlq(G,3)
  cmp G,B
  hs Lpool_weak_next
  cmp B,7
  ls Lpool_weak_next
  shrq(B,2)
  st(B,T,COLLECTION_MASK)
  mov K,T
  ld(A,K,COLLECTION_TABLE)
  mov G,B
  plus(G,1)
  shlq(G,3)
  plus(G,A)
  imm(H,0)
  mov T,A
6:
  st(H,T,0)
  plus(T,8)
  cmp T,G
  lo 6b
  mov T,K
  plus(T,COLLECTION_HEAD)
7:
  ld(T,T,COLLECTION_NEXT)
  jz(T,Lpool_weak_next)
  ld(G,T,COLLECTION_HASH)
  mask(G,B)
  shlq(G,3)
  plus(G,A)
  ld(H,G,0)
  st(H,T,COLLECTION_CHAIN)
  st(T,G,0)
  jump 7b
Lpool_weak_registry:
  keep(P,P)
  imm(T,0)
  st(T,K,64)
  mov B,K
  plus(B,40)
3:
  ld(P,B,0)
  cmp P,0
  eq 4f
  // Unlink an unregistered cell. The cleanup job then starts again.
  ld(G,P,8)
  tagged A,ArrayHole
  cmp G,A
  ne 31f
  ld(A,P,0)
  st(A,B,0)
  ld(A,K,56)
  plus(A,1)
  st(A,K,56)
  minus(J,48)
  jump 3b
31:
  ld(G,P,24)
  invoke(Lweak_block)
  cmp H,128
  hs 6f
  imm(A,Tag)
  st(A,P,24)
6:
  ld(G,P,8)
  imm(A,Tag)
  cmp G,A
  eq 61f
  invoke(Lweak_block)
  cmp H,128
  hs 6f
  imm(A,Tag)
  st(A,P,8)
  imm(T,1)
61:
  // The cleanup job drops this cell. Counted as live, it would only
  // delay the mark that frees it.
  minus(J,48)
6:
  mov B,P
  jump 3b
4:
  jz(T,5f)
  ld(A,K,48)
  ld(B,A,24)
  jnz(B,5f)
  imm(B,1)
  st(B,A,24)
  keep(D,E)
  mov D,A
  invoke(Lenqueue_job)
  take(D,E)
5:
  take(P,A)
  jump Lpool_weak_next
Lpool_mark_done:
  invoke(Lcode_forget)
  invoke(Lwasm_sweep)
  // Drop dead buffers and views before the sweep can reuse them. Another
  // agent may walk the views of a shared buffer.
  ld(P,S,REALM_ROOT)
  imm(A,VIEW_BUFFERS)
  plus(P,A)
  ld(A,P,0)
  cmp A,0
  eq 6f
  keep(C,D)
  keep(E,E)
  mov A,S
  system(js_shared_lock)
  take(E,F)
  take(C,D)
Lview_buffers:
  ld(K,P,0)
  view_link K,A
  cmp K,0
  eq 5f
  mov G,K
  invoke(Lweak_block)
  cmp H,128
  hs 2f
  ld(A,K,TB_LINK)
  st(A,P,0)
  jump Lview_buffers
2:
  ld(A,K,OBJ_KIND)
  cmp A,BufferMarker
  ne 2f
  ld(A,K,TB_VIEWS)
  cmp A,0
  eq 2f
  // Link the live views again without a look at the dead ones.
  ld(B,A,VIEWS_COUNT)
  plus(A,VIEWS_START)
  shlq(B,3)
  plus(B,A)
  imm(F,-1)
8:
  cmp A,B
  hs 9f
  ld(G,A,0)
  invoke(Lweak_block)
  cmp H,128
  lo 1f
  ld(G,A,0)
  st(F,G,TYPED_NEXT)
  imm(F,-1)
  xorq(F,G)
1:
  plus(A,8)
  jump 8b
9:
  st(F,K,TB_HEAD)
  imm(G,0)
  st(G,K,TB_VIEWS)
  jump 4f
2:
  mov B,K
  plus(B,TB_HEAD)
3:
  ld(A,B,0)
  view_link A,G
  cmp A,0
  eq 4f
  mov G,A
  invoke(Lweak_block)
  cmp H,128
  hs 7f
  ld(A,A,TYPED_NEXT)
  st(A,B,0)
  jump 3b
7:
  mov B,A
  plus(B,TYPED_NEXT)
  jump 3b
4:
  mov P,K
  plus(P,TB_LINK)
  jump Lview_buffers
5:
  keep(C,D)
  keep(E,E)
  mov A,S
  system(js_shared_unlock)
  take(E,F)
  take(C,D)
6:
  mov A,S
  system(js_page_sweep)
  mov P,A
  plus(P,J)
  st(P,S,POOL_LIVE)
#if POOL_COPY
  add x9,S,CACHE_PAGE
  str P,[x9,FULL_LIVE-CACHE_PAGE]
#endif
  mark_ticks A
  st(A,S,GC_CLOCK)
  mov A,P
  shrq(A,GC_LIVE_SHIFT)
  imm(B,GC_GROWTH)
  plus(A,B)
  mov B,P
  shlq(B,2)
  cmp A,B
  ls 1f
  mov A,B
1:
  imm(B,GC_MIN_BUDGET)
  cmp A,B
  hs 1f
  mov A,B
1:
  st(A,S,POOL_BUDGET)
#if POOL_COPY
  mov A,S
  system(js_copy_plan)
#endif
  // Keep the stack pointer until the handler has cleared the stack.
  ld(A,S,POOL_STATE)
  cmp A,POOL_TIGHT
  hi 3f
  imm(A,POOL_MARKED)
  st(A,S,POOL_STATE)
3:
  ld(A,S,REALM_TRACE)
  jz(A,4f)
  mov A,S
  system(js_realm_end)
  ld(B,S,POOL_BUDGET)
  plus(B,A)
  st(B,S,POOL_BUDGET)
  // A new realm can get the address of a dead one. No cache may match it.
  keep(S,S)
  ld(S,S,REALM_ROOT)
3:
  pool_forget
  ld(S,S,REALM_NEXT)
  jnz(S,3b)
  take(S,A)
4:
  // Release pages if the pool is twice as large as it is likely to need. This
  // size falls by an eighth per mark, so a program that allocates in waves
  // keeps its pages.
  ld(A,S,POOL_KEEP)
  ld(K,S,POOL_BUDGET)
  plus(K,P)
  cmp A,POOL_IDLE
  eq 6f
  mov B,A
  shrq(B,3)
  minus(A,B)
  mask(A,-8)
  cmp K,A
  hs 5f
  mov K,A
5:
  st(K,S,POOL_KEEP)
  mov A,K
  plus(A,A)
  ld(C,S,POOL_FRESH)
  ld(D,S,POOL_START)
  minus(C,D)
  cmp C,A
  ls 7f
  mov B,K
  minus(B,P)
  jump 61f
6:
  st(K,S,POOL_KEEP)
  imm(B,0)
61:
  mov A,S
  system(js_page_trim)
7:
  leave

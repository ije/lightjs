// Accept raw, tagged and interior pointers. Only the first word of an
// allocation has a size byte. The work list has one entry per live block.
// DATA is the address of the pool or of its copy. C is always that of the pool.
.macro pool_scan name,step,shared=0,data=C
Lpool_\name:
#ifdef __aarch64__
.if \step == 1
  sub B,B,7
  // Bits 24..39 of every pool address are within POOL_BYTES >> 24
  // of the base, modulo 65536. Test both byte alignments in parallel.
  lsr x9,C,24
  dup v2.8h,w9
  mov x10,B
  sub x11,B,16
5:
  cmp A,x11
  hi 1f
  ldur q0,[A,3]
  ldur q1,[A,4]
  sub v0.8h,v0.8h,v2.8h
  sub v1.8h,v1.8h,v2.8h
  umin v0.8h,v0.8h,v1.8h
  uminv h0,v0.8h
  umov w9,v0.h[0]
  add B,A,16
  cmp w9,POOL_BYTES >> 24
  ls 1f
  mov A,B
  mov B,x10
  b 5b
.else
  // Skip eight words at a time in the numeric tail of arrays and buffers.
  // A pool is smaller than 4 GiB. Bits 32..46 of any candidate thus
  // equal the base's or the next value. Discard the string tag at bit 47.
  mov x16,B
  add x10,A,64
  cmp B,x10
  lo 1f
5:
  sub x9,B,64
  ld4 {v0.8h-v3.8h},[x9]
  shl v2.8h,v2.8h,1
  sub v2.8h,v2.8h,v4.8h
  uminv h2,v2.8h
  umov w11,v2.h[0]
  cmp w11,2
  ls 1f
  mov B,x9
  cmp B,x10
  hs 5b
.endif
#else
  minus(B,7)
#endif
1:
  cmp A,B
  hs 4f
#ifdef __aarch64__
.if \step == 1
  ldr G,[A],1
.else
  // Push children in reverse order to visit fields in allocation order.
  ldr G,[B,-8]!
.endif
  and G,G,0x7fffffffffff
  sub G,G,C
  cmp G,D
  hs 1b
  add G,E,G,lsr 3
  ldrb wh,[G]
  cbnz H,3f
.if \step != 1
  // Aligned scans are outside this pool or inside one live block.
  // Its own interior links (such as inline array data) are already live.
  sub x12,G,E
  add x12,\data,x12,lsl 3
  cmp x12,A
  ccmp x12,x16,2,HS
  lo 1b
.endif
  // Many interior pointers share a bytecode or string allocation. The
  // cache holds only ranges already marked by this collection.
  ubfx x13,G,9,12
  add x13,R,x13,lsl 4
  sub x13,x13,POOL_RANGES
  ldp x14,x15,[x13]
  cmp G,x14
  ccmp G,x15,2,HS
  lo 1b
  // Find the allocation containing an interior pointer. Search eight
  // tags at a time and pick the last nonzero byte in address order.
  mov x9,G
2:
  sub x12,G,E
  cmp x12,8
  lo 6f
  ldr H,[G,-8]!
  cbz H,2b
  clz x12,H
  add G,G,7
  sub G,G,x12,lsr 3
  ldrb wh,[G]
  b 7f
6:
  cmp G,E
  eq 1b
  ldrb wh,[G,-1]!
  cbz H,6b
7:
  // Ignore pointers past the end of the allocation, into free space.
  and x12,H,127
  cmp x12,127
  ne 8f
  sub x12,G,E
  ldr x12,[\data,x12,lsl 3]
  mov w12,w12
8:
  sub H,x9,G
  cmp H,x12
  hs 1b
  add x12,G,x12
  // Cache each page of a large allocation, up to one table. Otherwise
  // views at different offsets walk back to the same header repeatedly.
  sub x14,x12,G
  cmp x14,512
  b.LO 9f
  and x14,G,-512
  add x13,x14,POOL_RANGES*32
  cmp x13,x12
  csel x13,x13,x12,LO
  sub x15,R,POOL_RANGES
8:
  ubfx H,x14,9,12
  add H,x15,H,lsl 4
  stp G,x12,[H]
  add x14,x14,512
  cmp x14,x13
  b.LO 8b
  b 91f
9:
  stp G,x12,[x13]
91:
  ldrb wh,[G]
3:
  tbnz H,7,1b
  .if \shared
  // Only the worker that sets the mark bit queues this block.
  mov w9,128
  ldsetb w9,w9,[G]
  tbnz w9,7,1b
  .else
  orr H,H,128
  strb wh,[G]
  .endif
  str G,[F],8
#else
  ld(G,A,0)
  plus(A,\step)
  shlq(G,17)
  shrq(G,17)
  minus(G,C)
  cmp G,D
  hs 1b
  shrq(G,3)
  plus(G,E)
  byte(h,G,0)
  cmp H,0
  ne 3f
  // Cache marked allocation ranges using a page of data as the key.
  keep(T,P)
  mov P,G
  shr P,5
  and P,POOL_RANGES-16
  lea P,[R+P-POOL_RANGES]
  cmp G,[P]
  jb 5f
  cmp G,[P+8]
  jb 9f
5:
  // Search backward eight tags at a time for the last size byte.
  mov T,G
2:
  mov H,G
  sub H,E
  cmp H,8
  jb 6f
  sub G,8
  bsr H,[G]
  jz 2b
  shr H,3
  add G,H
  movzx dh,byte ptr [G]
  jmp 7f
6:
  cmp G,E
  je 9f
  dec G
  movzx dh,byte ptr [G]
  test H,H
  jz 6b
7:
  and H,127
  cmp H,127
  jne 8f
  mov H,G
  sub H,E
  mov dh,[C+H*8]
8:
  // Ignore pointers into the gap after the allocation.
  add H,G
  cmp T,H
  jae 9f
  // Cover each page, up to one pass through the range table.
  lea T,[G+512]
  cmp T,H
  ja 8f
  push K
  mov T,G
  and T,-512
  lea K,[T+POOL_RANGES*32]
  cmp K,H
  cmova K,H
7:
  mov P,T
  shr P,5
  and P,POOL_RANGES-16
  mov [R+P-POOL_RANGES],G
  mov [R+P-POOL_RANGES+8],H
  add T,512
  cmp T,K
  jb 7b
  pop K
  jmp 81f
8:
  mov [P],G
  mov [P+8],H
81:
  take(T,P)
  byte(h,G,0)
  jump 3f
9:
  take(T,P)
  jump 1b
3:
  cmp H,128
  hs 1b
  bits(H,128)
  put(h,G,0)
  st(G,F,0)
  plus(F,8)
#endif
  jump 1b
4:
#ifdef __aarch64__
.if \step == 1
  mov B,x10
  cmp A,B
  lo 5b
.endif
#endif
  ret
.endm
pool_scan packed,1
pool_scan words,8

#if POOL_COPY
pool_scan copy,8,0,x17
#endif
#if POOL_WORKERS
#include "gc_parallel_mark_arm64.inc"
#endif

// The header of a realm is a root: each word of it keeps the cell that it points
// into, also if it is only a hint, the start of a free run or the end of a cell.
// So a field that can point into the pool is one of these:
// - A part of the state of the script, such as a prototype or the queue of jobs.
// - A cache for any object or function. Clear it here, on both CPUs, even if an
//   epoch guards it: this epoch ends now, but the word would keep the object.
// - A cache that would cost too much to fill after each collection. It holds a
//   bounded number of texts or functions. List it in forget_texts, or let
//   Lhosted_age drop the rows that were not used since the last mark.
// - An operand of the last operation, such as NEW_TARGET or DELETE_OBJECT. An
//   operation can collect before it reads this, so only Lcollect_idle clears it.
// - A list of the collector. pool_close clears it before the roots are read.
// The run caches of CACHE_PAGE are no roots. Only the epoch makes them safe.
// Clobbers: A, B, C, x16, v0
.macro pool_forget
  forget_descriptors A,B,1
  ld(A,S,GC_COUNT)
  plus(A,1)
  st(A,S,GC_COUNT)
  forget_views
  imm(A,0)
  .irp cache,READ_OWNER,READ_KEY,READ_SLOT,READ_PROTO,SLOTS_BARE,SITE_KEY,GROW_LIMIT,FORIN_KEY
    st(A,S,\cache)
  .endr
  st(A,S,PROMISE_SPECIES_CACHE)
  st(A,S,PROMISE_SPECIES_CACHE+8)
  ld(C,S,REALM_ROOT)
  forget_clean C,A
#ifdef __aarch64__
  clear_rows CTOR_CACHE,512
  clear_rows TEXT_LAYOUTS,8*TEXT_LAYOUT_ROW
#endif
.endm

// Forget the free space. The sweep finds it again. Sets A to zero.
.macro pool_close
  invoke(Lhosted_age)
#ifdef __x86_64__
  mov A,S
  system(js_forget_sites)
#endif
  pool_forget
  st(A,S,POOL_SMALL)
  st(A,S,POOL_LARGE)
  st(A,S,POOL_LARGE_END)
  st(A,S,POOL_TOP)
  st(A,S,POOL_END)
  st(A,S,POOL_FREE)
  st(A,S,POOL_COLD)
  st(A,S,POOL_SPARE)
  st(A,S,POOL_WEAK)
  // The header is a root. An old gap would keep the first new cell alive.
  st(A,S,POOL_GAP)
#ifdef __aarch64__
  clear_instance_runs
#endif
#ifdef YOUNG_BYTES
  st(A,S,YOUNG_START)
  st(A,S,YOUNG_TOP)
  st(A,S,YOUNG_END)
#endif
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
  ld(\tmp,\reg,POOL_FREE)
  cmp \tmp,-1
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
  imm(R,POOL_TAGS)
  ld(A,S,POOL_MARK)
  plus(R,A)
#ifdef __aarch64__
  lsr x9,C,32
  lsl x9,x9,1
  dup v4.8h,w9
  add F,R,POOL_RANGES
1:
  stp xzr,xzr,[R],16
  cmp R,F
  lo 1b
#else
  lea F,[R+POOL_RANGES]
  pxor xmm0,xmm0
1:
  movdqu [R],xmm0
  add R,16
  cmp R,F
  jb 1b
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
  // Other realms of the group can refer to this pool from their headers,
  // strings, linear heaps and pools. They share this stack.
  ld(K,S,REALM_ROOT)
1:
  cmp K,S
  eq 2f
  if_waiting K,A,2f
  invoke(Lrealm_roots)
2:
  ld(K,K,REALM_NEXT)
  cmp K,0
  ne 1b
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
  // Symbols that are keys of layouts.
  ld(A,K,SHAPE_BASE)
  jz(A,Lreturn_value)
#ifndef __aarch64__
  plus(A,LAYOUT_SYMBOLS)
#endif
  ld(B,A,0)
  plus(B,1)
  shlq(B,SYMBOL_ENTRY_SHIFT)
  plus(B,A)
  invoke(Lpool_words)
  leave

// Scan the memory of realm K that can refer to this pool.
// Clobbers: A, B, G, H, T
Lrealm_roots:
  entry
  invoke(Lheader_roots)
  mov A,K
  plus(A,STRINGS)
  ld(B,A,0)
  invoke(Lpool_packed)
  ld(A,K,MODULE_HOST)
  cmp A,0
  eq 2f
  mov A,K
  plus_far A,COMPILED_START
  ld(B,K,COMPILED_END)
  invoke(Lpool_packed)
2:
  // A realm whose first script was stopped before it ran has no pool.
  ld(A,K,POOL_START)
  jz(A,Lreturn_value)
  imm(B,POOL_SPACE)
  plus(A,B)
  ld(B,K,HEAP)
  invoke(Lpool_packed)
  imm(A,0)
  invoke(Lrealm_pool)
  leave

// Scan the live cells of realm K.
// In: A = 0 for references to this pool, else for those to the guests of S
// Clobbers: A, B, G, H, T
Lrealm_pool:
  entry
  ld(B,K,POOL_FREE)
  cmp B,-1
  eq Lreturn_value
  // ljs_gc keeps the words that the last scan of K found.
  ld(G,S,REALM_ROOT)
  plus(G,CACHE_PAGE)
  ld(G,G,REALM_GROUP-CACHE_PAGE)
  jz(G,1f)
  keep(A,A)
  mov B,A
  mov A,K
  mark_system js_group_refs,1
  take(G,H)
  jz(A,5f)
  ld(B,A,8)
  ld(A,A,0)
  jnz(G,6f)
  invoke(Lpool_words)
  leave
6:
  invoke(Lwasm_scan)
  leave
5:
  mov A,G
1:
#if POOL_WORKERS
  ldr B,[K,POOL_FRESH]
  ldr G,[K,POOL_START]
  sub B,B,G
  mov G,GC_PARALLEL
  cmp B,G
  lo 1f
  keep(A,A)
  mov B,A
  mov A,K
  mark_system js_realm_refs,1
  take(G,H)
  cbz A,2f
  keep(A,A)
  cbnz G,3f
  invoke(Lpool_words)
  b 4f
3:
  invoke(Lwasm_scan)
4:
  take(A,B)
  mark_system js_refs_free,1
  leave
2:
  mov A,G
1:
#endif
  keep(P,J)
  keep(A,A)
  ld(P,K,POOL_MARK)
  ld(A,K,POOL_FRESH)
  ld(B,K,POOL_START)
  minus(A,B)
  shrq(A,3)
  plus(A,P)
  keep(A,A)
  // P is the next tag and J the start of a run of live cells, or 0.
  imm(J,0)
Lrealm_cell:
  ld(A,SP,0)
  cmp P,A
  hs Lrealm_flush
  byte(h,P,0)
  cmp H,0
  eq Lrealm_flush
  cmp H,128
  hs 1f
  // The sweep has not freed the dead cells from here on.
  ld(T,K,POOL_SWEEP)
  cmp T,0
  eq 1f
  cmp P,T
  hs Lrealm_flush
1:
  invoke(Lrealm_address)
  cmp J,0
  ne 2f
  mov J,B
2:
  mask(H,127)
  cmp H,127
  ne 3f
  ld32(h,B,0)
3:
  plus(P,H)
  jump Lrealm_cell
Lrealm_flush:
  cmp J,0
  eq 4f
  mov A,J
  invoke(Lrealm_address)
  ld(J,SP,16)
  jnz(J,3f)
  invoke(Lpool_words)
  jump 4f
3:
  invoke(Lwasm_scan)
  imm(J,0)
4:
  ld(A,SP,0)
  cmp P,A
  hs 6f
  ld(B,P,0)
  cmp B,0
  eq 5f
  plus(P,1)
  jump Lrealm_cell
5:
  plus(P,8)
  jump Lrealm_cell
6:
  take(A,B)
  take(A,B)
  take(P,J)
  leave

// Out: B = cell of tag P in realm K
// Clobbers: T, flags
Lrealm_address:
  mov B,P
  ld(T,K,POOL_MARK)
  minus(B,T)
  shlq(B,3)
  ld(T,K,POOL_START)
  plus(B,T)
  ret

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
  bl Lfeedback_forget
#endif
  take(P,K)
  leave

#ifdef __aarch64__
// Free the records of dead functions. No code can use them any more.
// Clobbers: A, B, G, H, T, P, K
// Preserves: C, D, E, F, J, S, R
Lfeedback_forget:
  entry
  mov P,FUNCTION_RECORDS
  add P,P,S
  // The list of dead records.
  mov B,0
1:
  ldr K,[P]
  cbz K,3f
  ldr G,[K,8]
  bl Lweak_block
  cmp H,128
  b.LO 2f
  mov P,K
  b 1b
2:
  ldr A,[K]
  str A,[P]
  str B,[K]
  mov B,K
  b 1b
3:
  cbz B,4f
  keep(C,D)
  keep(E,F)
  mov A,B
  system(js_free_records)
  take(E,F)
  take(C,D)
4:
  leave
#endif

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
  ld(E,S,POOL_MARK)
  invoke(Lpool_roots)
  // J counts bytes and P traced cells.
  imm(J,0)
  imm(P,0)
1:
  cmp R,F
  hs 5f
  minus(F,8)
  ld(A,F,0)
  byte(b,A,0)
  mask(B,127)
  minus(A,E)
  shlq(A,3)
  plus(A,C)
  plus(P,1)
  cmp B,127
  ne 2f
  // The top bits of a size word can hold flags.
  ld(B,A,0)
  shlq(B,32)
  shrq(B,32)
2:
  shlq(B,3)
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
  imm(J,1)
  jump 7f
6:
  imm(J,0)
7:
  mov A,E
  shrq(D,3)
  plus(D,E)
  imm(H,0x7f7f7f7f7f7f7f7f)
8:
  ld(G,A,0)
  mask(G,H)
  st(G,A,0)
  plus(A,8)
  cmp A,D
  lo 8b
  mov A,J
  leave

// Mark this pool. Dead cells of realms that opened memory since their last
// mark would keep ours alive, and ours would keep theirs. If more than twice the
// cells of the last time stay live, mark those realms and then this pool again.
// In: S = realm with no pending sweep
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
  invoke(Lsweep_rest)
  ld(K,S,REALM_ROOT)
  keep(S,S)
1:
  ld(S,SP,0)
  if_collectable K,A,B,2f
  jump 3f
2:
  keep(K,K)
  mov S,K
  invoke(Lsweep_rest)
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

// Finish a pending sweep so the new marks start from clean tags.
// Preserves: S, R
Lsweep_rest:
  entry
1:
  ld(A,S,POOL_SWEEP)
  jz(A,Lreturn_value)
  invoke(Lpool_sweep)
  jump 1b

// Make the address REG point into the copy at DATA.
.macro in_copy reg,data
.ifnc \data,C
  add \reg,\reg,\data
  sub \reg,\reg,C
.endif
.endm

// A weak map entry with a live key keeps its value. Other entries wait on
// their key: its block gets a size word that names the entry, and the
// drain traces the value when it reaches the key. Each entry is visited
// once, so chains cost linear time.
// In: K = first container, T = first one that was visited before
// Out: T = K
// Clobbers: A, B, G, H, P, K
.macro pool_ephemerons words,data=C
  keep(K,T)
2:
  ld(G,K,8)
  cmp G,WeakMapCtor
  ne 5f
  mov P,K
  plus(P,COLLECTION_HEAD)
3:
  ld(P,P,COLLECTION_NEXT)
  cmp P,0
  eq 5f
  in_copy P,\data
  ld(G,P,COLLECTION_KEY)
  invoke(Lweak_block)
  cmp H,128
  lo 4f
  mov A,P
  plus(A,COLLECTION_VALUE)
  mov B,A
  plus(B,8)
  invoke(Lpool_\words)
  jump 3b
4:
  mov A,G
  minus(A,E)
  shlq(A,3)
  plus(A,\data)
  ld(B,A,0)
  imm(T,0)
  cmp H,127
  ne 41f
  mov T,B
  shrq(T,61)
  cmp T,WEAK_WAITING
  eq 42f
  mov H,B
  shlq(H,32)
  shrq(H,32)
  imm(T,1)
41:
  st(B,P,COLLECTION_SAVED)
  st(T,P,COLLECTION_PREV)
  // Bits 32 to 60 hold the entry offset in words.
  mov B,P
  minus(B,\data)
  shlq(B,29)
  bits(H,B)
  imm(B,WEAK_WAITING)
  shlq(B,61)
  bits(H,B)
  st(H,A,0)
  imm(A,127)
  put(a,G,0)
  jump 3b
42:
  // Another entry already waits for this key.
  shlq(B,3)
  shrq(B,35)
  shlq(B,3)
  plus(B,\data)
  ld(A,B,COLLECTION_PREV)
  mov T,A
  mask(T,1)
  minus(A,T)
  st(A,P,COLLECTION_PREV)
  bits(T,P)
  st(T,B,COLLECTION_PREV)
  jump 3b
5:
  ld(K,K,72)
  ld(T,SP,8)
  cmp K,T
  ne 2b
  take(T,K)
.endm

// Mark everything reachable and start a lazy sweep.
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
  ld(E,S,POOL_MARK)
  invoke(Lpool_roots)
  invoke(Lwasm_roots)
#if POOL_WORKERS
  // Share the first full pool too. Later marks use the previous live size.
  ldr A,[S,POOL_BUDGET]
  mov B,GC_PARALLEL
  cmp A,B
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
  pool_ephemerons words
  jump 1b
6:
  // This pool is marked. Continue with a shadow realm that it refers to.
  ld(A,S,REALM_TRACE)
  jz(A,6f)
  mark_system js_realm_next
  jz(A,6f)
  mov K,A
  invoke(Lrealm_roots)
  mov P,K
  ld(K,S,WASM_STATE)
  invoke(Lwasm_realm)
  ld(T,S,POOL_WEAK)
  jump 1b
6:
#if POOL_COPY
  add x9,S,CACHE_PAGE
  str J,[x9,FULL_LIVE-CACHE_PAGE]
Lpool_marked:
#endif
  // Drop dead weak entries, targets and tokens. Keep live entries.
  ld(K,S,POOL_WEAK)
Lpool_weak_list:
  cmp K,0
  eq Lpool_mark_done
  ld(G,K,8)
  cmp G,WeakRefCtor
  ne 3f
  ld(G,K,32)
  invoke(Lweak_block)
  cmp H,128
  hs Lpool_weak_next
  imm(A,Tag)
  st(A,K,32)
  jump Lpool_weak_next
3:
  cmp G,FinalCtor
  ne 5f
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
61:
  imm(T,1)
  // The cleanup job drops this cell. Counted as live, it would only
  // delay the mark that frees it.
  minus(J,48)
6:
  mov B,P
  jump 3b
4:
  cmp T,0
  eq Lpool_weak_next
  ld(A,K,48)
  ld(B,A,24)
  cmp B,0
  ne Lpool_weak_next
  imm(B,1)
  st(B,A,24)
  keep(D,E)
  mov D,A
  invoke(Lenqueue_job)
  take(D,E)
  jump Lpool_weak_next
5:
  // Unlink entries with dead keys, then rebuild the buckets.
  imm(T,0)
  mov P,K
  plus(P,COLLECTION_HEAD)
3:
  ld(A,P,COLLECTION_NEXT)
  cmp A,0
  eq 4f
  ld(G,A,COLLECTION_KEY)
  invoke(Lweak_block)
  cmp H,128
  hs 6f
  ld(B,A,COLLECTION_NEXT)
  st(B,P,COLLECTION_NEXT)
  imm(T,1)
  ld(G,K,COLLECTION_SIZE)
  minus(G,1)
  st(G,K,COLLECTION_SIZE)
  cmp B,0
  eq 7f
  st(P,B,COLLECTION_PREV)
  jump 3b
7:
  st(P,K,COLLECTION_TAIL)
  jump 4f
6:
  st(P,A,COLLECTION_PREV)
  plus(J,COLLECTION_WEAK_ENTRY+8)
  mov G,A
  invoke(Lweak_block)
  bits(H,128)
  cmp G,0
  eq 6f
  put(h,G,0)
6:
  mov P,A
  jump 3b
4:
  ld(G,K,COLLECTION_TABLE)
  invoke(Lweak_block)
  bits(H,128)
  cmp G,0
  eq 4f
  put(h,G,0)
4:
  cmp T,0
  eq Lpool_weak_next
  ld(A,K,COLLECTION_TABLE)
  cmp A,0
  eq Lpool_weak_next
  ld(B,K,COLLECTION_MASK)
  // Shrink a sparse table in place so it can grow again from a small one.
  ld(G,K,COLLECTION_SIZE)
  plus(G,G)
  imm(H,7)
7:
  cmp H,G
  hs 8f
  plus(H,H)
  plus(H,1)
  jump 7b
8:
  cmp H,B
  hs 8f
  mov B,H
  st(B,K,COLLECTION_MASK)
8:
  mov G,B
  plus(G,1)
  shlq(G,3)
  plus(G,A)
  imm(H,0)
  mov P,A
4:
  st(H,P,0)
  plus(P,8)
  cmp P,G
  lo 4b
  mov P,K
  plus(P,COLLECTION_HEAD)
4:
  ld(P,P,COLLECTION_NEXT)
  cmp P,0
  eq Lpool_weak_next
  ld(G,P,COLLECTION_HASH)
  mask(G,B)
  shlq(G,3)
  plus(G,A)
  ld(H,G,0)
  st(H,P,COLLECTION_CHAIN)
  st(P,G,0)
  jump 4b
Lpool_weak_next:
  ld(K,K,72)
  jump Lpool_weak_list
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
  // C and E stay in use. J is the most that the budget can be. Later A is
  // what the time of this mark asks for.
  mov P,J
  st(J,S,POOL_LIVE)
  mov A,J
  shrq(A,1)
  imm(B,GC_GROWTH)
  plus(A,B)
  shlq(J,2)
  cmp J,A
  ls 3f
  mov J,A
3:
  keep(C,D)
  mark_ticks A
  take(C,D)
  ld(B,S,GC_CLOCK)
  st(A,S,GC_CLOCK)
  minus(A,B)
  // A large heap would save little for its longer marks.
  imm(B,GC_MAX_BUDGET)
  cmp J,B
  hi 4f
  mov J,B
  ld(B,S,GC_TICKS)
  ld(D,S,GC_OPENED)
#ifdef __aarch64__
  ucvtf d0,A
  ucvtf d1,D
  ucvtf d2,B
  fmul d0,d0,d1
  fdiv d0,d0,d2
  // This saturates.
  fcvtzu A,d0
  mov B,1<<40
  cmp A,B
  csel A,A,B,LO
#else
  cvtsi2sd xmm0,A
  cvtsi2sd xmm1,D
  cvtsi2sd xmm2,B
  mulsd xmm0,xmm1
  divsd xmm0,xmm2
  mov B,1<<40
  cvtsi2sd xmm1,B
  minsd xmm0,xmm1
  cvttsd2si A,xmm0
#endif
  shlq(A,GC_MUTATOR_SHIFT)
  imm(B,GC_MIN_BUDGET)
  cmp A,B
  hs 3f
  mov A,B
3:
  cmp J,A
  ls 4f
  mov J,A
4:
  st(J,S,POOL_BUDGET)
#if POOL_COPY
  keep(C,E)
  mov A,S
  system(js_copy_plan)
  take(C,E)
#endif
  // Keep the stack pointer until the handler has cleared the stack.
  ld(A,S,POOL_STATE)
  cmp A,POOL_TIGHT
  hi 3f
  imm(A,POOL_MARKED)
  st(A,S,POOL_STATE)
3:
  st(E,S,POOL_SWEEP)
  st(C,S,POOL_GAP)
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
  mov A,K
  minus(A,P)
  invoke(Lpool_trim)
  jump 7f
6:
  st(K,S,POOL_KEEP)
  imm(A,0)
  invoke(Lpool_trim)
7:
  invoke(Lpool_reserve)
  leave

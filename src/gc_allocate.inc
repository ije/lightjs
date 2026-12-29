// Allocation from the pool and the linear heap. The pool has pages with cells of one size,
// see pages.c. The bin of a size and kind has the free run in use, from BIN_CURSOR to BIN_END.

// Words of the cells in each class above SMALL_MAX, and the class for a number of words.
.p2align 1
wasm_entry js_page_words
Lpage_words:
.irp words,22,24,28,32,36,40,48,56,64,73,85,97,113,128,157,186,227,256,341,409,512,682,1024
  .short \words
.endr
Lpage_class:
.set Lpage_word,0
.set Lpage_next,0
.irp words,22,24,28,32,36,40,48,56,64,73,85,97,113,128,157,186,227,256,341,409,512,682,1024
  .fill \words+1-Lpage_word,1,Lpage_next
  .set Lpage_word,\words+1
  .set Lpage_next,Lpage_next+1
.endr
.p2align 2

// In: B = size in bytes, D = KIND_*
// Out: C = cell, clear unless its kind is a leaf
// Clobbers: B, D, x15 to x17 on ARM64
// Preserves: A, E, F, G, H, T, P, K, J, S, R
Lreserve:
#ifdef __aarch64__
  ldr C,[S,HEAP]
  ldr x16,[S,POOL_AT]
  cmp C,x16
  b.LO Lreserve_heap
  cmp B,SMALL_MIN
  b.LO Lreserve_least
  add B,B,7
  and B,B,-8
  cmp B,SMALL_MAX
  b.HI Lreserve_wide
  lsr x17,D,8
  add x17,x17,B,lsl 2
  add x17,x17,S
  ldp C,x16,[x17]
  sub x16,x16,C
  cmp x16,B
  b.LO Lreserve_step
  add x16,C,B
  str x16,[x17]
  ret
Lreserve_step:
  // Go on with the next free run. Its first word has the one after it and its length.
  ldr C,[x17,BIN_NEXT]
  cbz C,Lreserve_page
  ldr x16,[C]
  str xzr,[C]
  lsr D,x16,48
  and x16,x16,0xffffffffffff
  add D,C,D,lsl 3
  str x16,[x17,BIN_NEXT]
  add x16,C,B
  stp x16,D,[x17]
  ret
Lreserve_wide:
  cmp B,WIDE_MAX
  b.HI Lreserve_page
  adr x16,Lpage_class
  add x16,x16,B,lsr 3
  ldrb w16,[x16]
  adr C,Lpage_words
  ldrh wb,[C,x16,lsl 1]
  lsl B,B,3
  mov x17,BINS+KINDS*SMALL_SIZES*BIN_BYTES
  add x17,x17,x16,lsl 5
  add x17,x17,S
  ldp C,x16,[x17]
  sub x16,x16,C
  cmp x16,B
  b.HS 1f
  ldr C,[x17,BIN_NEXT]
  cbz C,Lreserve_page
  ldr x16,[C]
  str xzr,[C]
  lsr x15,x16,48
  and x16,x16,0xffffffffffff
  add x15,C,x15,lsl 3
  str x16,[x17,BIN_NEXT]
  str x15,[x17,BIN_END]
1:
  add x16,C,B
  str x16,[x17]
  // Store the kind of this cell in the row of its page.
  ldr B,[S,POOL_START]
  sub B,C,B
  lsr x17,B,PAGE_BITS
  ldr x15,[S,POOL_MARK]
  mov x16,POOL_ROWS
  add x15,x15,x16
  sub x16,x15,x17,lsl 4
  ldr w16,[x16,-16]
  and B,B,PAGE_BYTES-1
  umull B,wb,w16
  add x15,x15,x17,lsl ROW_SHIFT
  add x15,x15,B,lsr 32
  strb wd,[x15,ROW_KINDS]
  ret
#else
  ld(C,S,HEAP)
  cmp C,[S+POOL_AT]
  jb Lreserve_heap
  cmp B,SMALL_MIN
  jb Lreserve_least
  plus(B,7)
  mask(B,-8)
  cmp B,SMALL_MAX
  ja Lreserve_wide
  push D
  shr D,8
  lea D,[D+B*4]
  add D,S
  mov C,[D]
  add B,C
  cmp B,[D+BIN_END]
  ja Lreserve_step
  mov [D],B
  pop D
  ret
Lreserve_step:
  // Go on with the next free run. Its first word has the one after it and its length.
  sub B,C
  mov C,[D+BIN_NEXT]
  test C,C
  jz 2f
  add B,C
  mov [D],B
  mov B,[C]
  mov qword ptr [C],0
  push B
  shl B,16
  shr B,16
  mov [D+BIN_NEXT],B
  pop B
  shr B,48
  lea B,[C+B*8]
  mov [D+BIN_END],B
  pop D
  ret
2:
  pop D
  jump Lreserve_page
Lreserve_wide:
  cmp B,WIDE_MAX
  ja Lreserve_page
  push E
  shr B,3
  lea C,[rip+Lpage_class]
  movzx edx,byte ptr [C+B]
  lea E,[rip+Lpage_words]
  movzx esi,word ptr [E+C*2]
  shl B,3
  shl C,5
  lea E,[S+C+BINS+KINDS*SMALL_SIZES*BIN_BYTES]
  mov C,[E]
  add B,C
  cmp B,[E+BIN_END]
  jbe 1f
  sub B,C
  mov C,[E+BIN_NEXT]
  test C,C
  jz 2f
  push B
  mov B,[C]
  mov qword ptr [C],0
  push B
  shl B,16
  shr B,16
  mov [E+BIN_NEXT],B
  pop B
  shr B,48
  lea B,[C+B*8]
  mov [E+BIN_END],B
  pop B
  add B,C
1:
  mov [E],B
  // Store the kind of this cell in the row of its page.
  push A
  mov B,C
  sub B,[S+POOL_START]
  mov A,B
  shr A,PAGE_BITS
  mov E,[S+POOL_MARK]
  add E,POOL_ROWS
  push A
  shl A,4
  neg A
  mov eax,[E+A-16]
  and esi,PAGE_BYTES-1
  imul B,A
  shr B,32
  pop A
  shl A,ROW_SHIFT
  add E,A
  mov [E+B+ROW_KINDS],cl
  pop A
  pop E
  ret
2:
  pop E
  jump Lreserve_page
#endif

Lreserve_least:
  imm(B,SMALL_MIN)
  jump Lreserve

// The bin has no free run, or the cell needs pages of its own.
// In: B and D as for Lreserve
Lreserve_page:
  imm(C,POOL_LIMIT)
  cmp B,C
  hi Lreserve_heap
  entry
  keep(A,E)
  keep(F,G)
  keep(H,T)
  keep(P,K)
  keep(J,R)
  keep(B,D)
Lpool_refill:
#if POOL_COPY
  add x9,S,CACHE_PAGE
  ldr x10,[x9,GC_COPY_AT-CACHE_PAGE]
  ldr x11,[S,POOL_USED]
  sub x10,x10,1
  cmp x10,x11
  b.HS 1f
  ldr x9,[x9,HEAP_COPY-CACHE_PAGE]
  cbz x9,2f
  mov A,S
  system(js_copy_pace)
  cbz A,1f
  bl Lpool_collect
  b Lpool_refill
2:
  bl Lpool_copied
1:
#endif
  ld(B,SP,0)
  ld(C,SP,8)
  mov A,S
  system(js_page_open)
  cmp A,1
  hi 2f
  lo 3f
  // The bin has a free run now.
  take(B,D)
  take(J,R)
  take(P,K)
  take(H,T)
  take(F,G)
  take(A,E)
#ifdef __aarch64__
  take(R,x30)
#else
  pop R
#endif
  jump Lreserve
2:
  cmp A,2
  eq 4f
  mov C,A
  take(B,D)
  take(J,R)
  take(P,K)
  take(H,T)
  take(F,G)
  take(A,E)
  leave
3:
#if GC_FIRST_BUDGET > GC_MIN_BUDGET
  // Mark a new pool early only if that is cheap.
  ld(A,S,POOL_STATE)
  jnz(A,31f)
  ld(A,S,POOL_BUDGET)
  imm(B,GC_MIN_BUDGET)
  cmp A,B
  ne 31f
  invoke(Lpool_probe)
  jnz(A,31f)
  imm(A,GC_FIRST_BUDGET)
  st(A,S,POOL_BUDGET)
  jump Lpool_refill
31:
#endif
  invoke(Lpool_collect)
  jump Lpool_refill
4:
  // The pool is full except for the reserve.
  ld(E,S,POOL_USED)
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
  // A few pages cannot keep a program with this much live data going. It can
  // have dropped references since the last mark, so ask a new one.
  invoke(Lpool_collect)
  ld(A,S,POOL_LIVE)
  imm(F,POOL_BYTES-2*GC_RECLAIM)
  cmp A,F
  lo 43f
41:
  // The handler can drop references, so the next request marks again. This state also
  // gives the error and the handler the last GC_RECLAIM bytes of the pool.
  mov A,SP
  st(A,S,POOL_STATE)
  jump Lthrow_limit
42:
  invoke(Lpool_collect)
43:
  imm(A,POOL_RETRIED)
  st(A,S,POOL_STATE)
  jump Lpool_refill

// In: B = size in bytes
// Out: C = uninitialized cell
// Clobbers: B, D
Lreserve_heap:
  ld(C,S,HEAP)
  plus(C,7)
  mask(C,-8)
  plus(B,C)
  heap_end D
  cmp B,D
  hi Lthrow_limit
  st(B,S,HEAP)
  ret

// Allocate a cell without references. The marks do not read it.
// In and Out: as Lallocate_cell without a kind
Lallocate_text:
  cell_kind KIND_LEAF
// Allocate C bytes for a runtime record and return them in C. The macro allocate passes
// the kind. Every other register is kept.
// In: C = size in bytes, x17 or [S,POOL_KIND] = kind
// Out: C = cell, clear unless its kind is a leaf
// Clobbers: x15 to x17 on ARM64
// Preserves: A, B, D, E, F, G, H, T, P, K, J, S, R
Lallocate_cell:
#ifdef __aarch64__
  ldr x15,[S,HEAP]
  ldr x16,[S,POOL_AT]
  cmp x15,x16
  b.LO 1f
  mov x16,SMALL_MIN
  add C,C,7
  and C,C,-8
  cmp C,x16
  csel C,C,x16,HS
  cmp C,SMALL_MAX
  b.HI 1f
  // The slow path needs C and x17, so compute the bin again for the store.
  lsr x16,x17,8
  add x16,x16,C,lsl 2
  add x16,x16,S
  ldp x15,x16,[x16]
  sub x16,x16,x15
  cmp x16,C
  b.LO 1f
  lsr x16,x17,8
  add x16,x16,C,lsl 2
  add x17,x15,C
  mov C,x15
  str x17,[S,x16]
  ret
1:
  stp B,D,[sp,-32]!
  str x30,[sp,16]
  mov D,x17
  mov B,SMALL_MIN
  cmp C,B
  csel B,C,B,HS
  bl Lreserve
  ldr x30,[sp,16]
  ldp B,D,[sp],32
  ret
#else
  push B
  push D
  ld32(d,S,POOL_KIND)
  mov B,SMALL_MIN
  cmp C,B
  cmovae B,C
  call Lreserve
  pop D
  pop B
  ret
#endif

// Allocate a runtime record that the collector can free.
// In: B = size in bytes, a multiple of 8, and the kind as for Lallocate_cell
// Out: A = zeroed cell
// Clobbers: C, D
// Preserves: B, E, F, G, H, T, P, K, J, S, R
Lzero_cell:
  entry
  mov C,B
  invoke(Lallocate_cell)
  mov A,C
  // The linear heap can hold old data.
  plus(C,B)
  imm(D,0)
1:
  minus(C,8)
  st(D,C,0)
  cmp C,A
  ne 1b
  leave

// Allocate an object that is a weak container of B bytes, with a link word after it.
// In: B = size in bytes, 72
// Out: A = tagged object, C = raw object
// Clobbers: B, D, E
// Preserves: F, G, H, T, P, K, J, S, R
Lweak_object:
  entry
  plus(B,8)
  reserve KIND_WEAK
  // The mark visits only the containers in the pool.
  ld(E,S,POOL_START)
  mov D,C
  minus(D,E)
  imm(E,POOL_BYTES)
  cmp D,E
  hs Lthrow_limit
  invoke(Linit_object)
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


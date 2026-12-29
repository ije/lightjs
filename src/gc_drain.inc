// Trace the work list from R to F. The weak fields of weak containers are handled after
// tracing. Weak maps and sets are linked through [72].
// P = the entry of record K.
.macro wait_cell item,data
  ld32(p,K,0)
  shlq(\item,3)
  plus(\item,\data)
.endm

// The copied pool is at DATA. The addresses in it are those of the pool.
.macro pool_drain data=C,name=
Lpool_drain\name:
  entry
  keep(P,K)
Lpool_drain_next\name:
  cmp R,F
  hs Lpool_drain_done\name
  // Visit children before siblings to keep nearby allocations hot.
#ifdef __aarch64__
  ldr x9,[F,-8]!
Lpool_drain_ready\name:
  and A,x9,(1<<CELL_BITS)-1
  ubfx B,x9,CELL_BITS,CELL_BITS
  add A,\data,A,lsl 3
  add B,A,B,lsl 3
  lsr x10,x9,CELL_FLAGS
  cbnz x10,Lweak_found\name
  // Skip a four-word header only if it has no other pool references.
  // A+32 is an interior pointer only for a cell longer than its header.
  ldp x9,x10,[A]
  ldp x11,x12,[A,16]
  orr x9,x9,x12
  cmp x9,C
  b.HS 41f
  and x10,x10,0x7fffffffffff
  sub x10,x10,C
  cmp x10,D
  b.LO 41f
  add x9,A,32
  and x11,x11,0x7fffffffffff
.ifnc \data,C
  sub x13,x9,\data
  add x13,x13,C
  cmp x9,B
  ccmp x11,x13,0,LO
.else
  cmp x9,B
  ccmp x11,x9,0,LO
.endif
  ccmp x11,C,0,NE
  b.HS 41f
  cmp x9,B
  b.EQ Lpool_drain_next\name
  mov A,x9
41:
  // Trace field pairs together. Queue the second and go to the first directly.
  sub x9,B,A
  cmp x9,16
  ne 43f
  ldp B,G,[A]
  and B,B,0x7fffffffffff
  and G,G,0x7fffffffffff
  sub B,B,C
  sub G,G,C
  cmp G,D
  hs 42f
  mark_cell G,42f,45f,46f
44:
  str x9,[F],8
  // Fetch the queued child while tracing its sibling.
  and x9,x9,(1<<CELL_BITS)-1
  prfm pldl1keep,[\data,x9,lsl 3]
42:
  cmp B,D
  hs Lpool_drain_next\name
  mark_cell B,Lpool_drain_next\name,47f,48f
  b Lpool_drain_ready\name
  mark_rest 42b,44b,45,46
  mark_rest Lpool_drain_next\name,Lpool_drain_ready\name,47,48
43:
  bl Lpool_words
  b Lpool_drain_next\name
#else
  minus(F,8)
  ld(G,F,0)
Lpool_drain_ready\name:
  mov B,G
  mov A,G
  shl B,64-2*CELL_BITS
  shr B,64-CELL_BITS
  and A,(1<<CELL_BITS)-1
  lea A,[C+A*8]
  lea B,[A+B*8]
  mov H,G
  shr H,CELL_FLAGS
  jnz Lweak_found\name
  // Skip the header only when none of its words can reach another cell.
  mov G,[A]
  or G,[A+24]
  cmp G,C
  jae 41f
  mov G,[A+8]
  shl G,17
  shr G,17
  sub G,C
  cmp G,D
  jb 41f
  mov G,[A+16]
  shl G,17
  shr G,17
  cmp G,C
  jb 40f
  lea H,[A+32]
  cmp G,H
  jne 41f
  cmp H,B
  jae 41f
40:
  add A,32
  cmp A,B
  je Lpool_drain_next\name
41:
  // Trace field pairs together, as above.
  lea G,[A+16]
  cmp G,B
  jne 43f
  mov G,[A+8]
  shl G,17
  shr G,17
  sub G,C
  cmp G,D
  jae 42f
  mark_cell 42f,45f,46f,K
44:
  mov [F],G
  add F,8
  and G,(1<<CELL_BITS)-1
  prefetcht0 [C+G*8]
42:
  mov G,[A]
  shl G,17
  shr G,17
  sub G,C
  cmp G,D
  jae Lpool_drain_next\name
  mark_cell Lpool_drain_next\name,47f,48f,K
  jmp Lpool_drain_ready\name
  mark_rest 42b,44b,45,46
  mark_rest Lpool_drain_next\name,Lpool_drain_ready\name,47,48
43:
  call Lpool_words
  jmp Lpool_drain_next\name
#endif
Lpool_drain_done\name:
  take(P,K)
  leave

// A = cell, B = its end, x9 or G = its word, x10 or H = its flags
Lweak_found\name:
#ifdef __aarch64__
  tbnz x10,1,Lweak_waited\name
#else
  bt H,1
  jc Lweak_waited\name
#endif
  mov K,A
  ld(G,K,8)
  imm(B,56)
  cmp G,WasmGcMarker
  eq 1f
  cmp G,WasmModule
  lo 2f
  cmp G,WasmException
  hi 2f
1:
.ifc \data,C
  // Lwasm_trace handles the guest pointer.
  ld(H,S,WASM_FOUND)
  st(H,K,72)
  st(K,S,WASM_FOUND)
.endif
  // js_copy_begin has the guests of a copy.
  jump 4f
2:
  cmp G,FinalCtor
  eq 4f
  cmp G,WeakRefCtor
  eq 3f
  // Weak maps and sets keep only their header. The weak pass handles the rest.
  ld(H,S,POOL_WEAK)
  st(H,K,72)
  st(K,S,POOL_WEAK)
  imm(B,40)
  jump 4f
3:
  // A WeakRef created or read in the current job keeps its target.
  imm(B,32)
  ld(G,K,40)
.ifc \data,C
  ld(H,S,REALM_ROOT)
  ld(H,H,WEAK_EPOCH)
.else
  // js_copy_begin stored that of the root realm.
  ld(H,S,WEAK_EPOCH)
.endif
  cmp G,H
  ne 4f
  imm(B,40)
4:
  plus(B,K)
  invoke(Lpool_words)
  ld(B,K,8)
  mov A,K
  minus(A,\data)
  shrq(A,3)
  cmp B,WeakRefCtor
  ne 41f
  ld(G,K,32)
  invoke(Lweak_block)
  jz(H,31f)
  jnz(G,Lpool_drain_next\name)
  // A cleared one stays recorded until the host has taken its number.
  imm(H,Tag)
  ld(G,K,32)
  cmp G,H
  ne Lpool_drain_next\name
  ld(G,K,WEAK_NUMBER)
  cmp G,H
  eq Lpool_drain_next\name
  imm(B,-1)
  jump 32f
31:
  mov B,G
  minus(B,C)
  shrq(B,3)
32:
  invoke(Lweak_record)
  jump Lpool_drain_next\name
41:
  cmp B,FinalCtor
  ne Lpool_drain_next\name
  imm(G,WAIT_REGISTRY)
  shlq(G,32)
  bits(A,G)
  invoke(Lweak_record)
  // Registry cells are kept with their held values.
  ld(P,K,40)
5:
  cmp P,0
  eq Lpool_drain_next\name
  mov G,P
  invoke(Lweak_keep)
  in_copy P,\data
  mov A,P
  plus(A,16)
  mov B,A
  plus(B,8)
  invoke(Lpool_words)
  ld(P,P,0)
  jump 5b

// Entries wait for the key at A. Its first word is the address of their first record. Restore
// this word, keep the entries, queue their values, then trace the key itself.
Lweak_waited\name:
#ifdef __aarch64__
  and x9,x9,~(CELL_WAITED<<CELL_FLAGS)
  keep(x9,x9)
#else
  btr G,CELL_FLAGS+1
  push G
#endif
  ld(K,A,0)
  wait_cell P,\data
  ld(G,P,COLLECTION_SAVED)
  st(G,A,0)
2:
  keep_entry P,\data
  mov A,P
  plus(A,COLLECTION_VALUE)
  mov B,A
  plus(B,8)
  invoke(Lpool_words)
  ld(K,K,8)
  jz(K,3f)
  wait_cell P,\data
  jump 2b
3:
#ifdef __aarch64__
  take(x9,x10)
#else
  pop G
#endif
  jump Lpool_drain_ready\name
.endm

pool_drain
#if POOL_COPY
pool_drain x17,_copy
#endif

// Add a record of what can still die, see POOL_WAIT.
// In: A, B = words of the record
// Out: G = its address
Lweak_record:
  ld(G,S,POOL_WAIT)
  minus(G,16)
  st(G,S,POOL_WAIT)
  st(A,G,0)
  st(B,G,8)
  ret

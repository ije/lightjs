// Trace the work list. Weak containers have a flagged size word. Their
// weak fields are handled after tracing. Maps and sets link through [72].
// The copied pool is at DATA. The addresses in it are those of the pool.
.macro pool_drain words,data=C,name=
Lpool_drain\name:
#ifdef __aarch64__
  entry
#endif
  keep(P,K)
Lpool_drain_next\name:
  cmp R,F
  hs Lpool_drain_done\name
  // Visit children before siblings to keep nearby allocations hot.
#ifdef __aarch64__
  ldr A,[F,-8]!
  ldrb wb,[A]
  and B,B,127
  sub A,A,E
Lpool_drain_ready\name:
  if_leaf A,x9,x10,x11,Lpool_drain_leaf\name
  add A,\data,A,lsl 3
  cmp B,127
  ne 3f
  ldr B,[A]
  tbnz B,63,Lweak_found\name
3:
  add J,J,B,lsl 3
  // Skip a four-word header only if it has no other pool references.
  // A+32 is an interior pointer only for a block longer than its header.
  cmp B,4
  add B,A,B,lsl 3
  b.LO 41f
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
  // Trace field pairs together. Queue the second and descend into the
  // first directly. Interior pointers use the general range lookup.
  sub x9,B,A
  cmp x9,16
  ne 43f
  ldp x9,x10,[A]
  and x10,x10,0x7fffffffffff
  and x13,x9,0x7fffffffffff
  sub x10,x10,C
  sub x9,x13,C
  cmp x10,D
  hs 42f
  add x10,E,x10,lsr 3
  ldrb w11,[x10]
  cbz x11,43f
  tbnz x11,7,42f
  orr x11,x11,128
  strb w11,[x10]
  str x10,[F],8
  // Fetch the queued child while tracing its sibling.
  sub x10,x10,E
  prfm pldl1keep,[\data,x10,lsl 3]
42:
  cmp x9,D
  hs Lpool_drain_next\name
  add x9,E,x9,lsr 3
  ldrb w11,[x9]
  cbz x11,43f
  tbnz x11,7,Lpool_drain_next\name
  orr x12,x11,128
  strb w12,[x9]
  // The first child already has a decoded address and size.
  sub A,x9,E
  mov B,x11
  b Lpool_drain_ready\name
43:
#else
  minus(F,8)
  ld(A,F,0)
  byte(b,A,0)
  mask(B,127)
  minus(A,E)
Lpool_drain_ready\name:
  if_leaf A,G,H,,Lpool_drain_leaf\name
  shlq(A,3)
  plus(A,C)
  cmp B,127
  ne 3f
  ld(B,A,0)
  cmp B,0
  negv Lweak_found\name
3:
  shlq(B,3)
  plus(J,B)
  plus(B,A)
  // Skip the header only when none of its words can reach another block.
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
  // For field pairs, queue the second child and trace the first directly.
  lea G,[A+16]
  cmp G,B
  jne 41f
  mov G,[A+8]
  shl G,17
  shr G,17
  sub G,C
  cmp G,D
  jae 42f
  shr G,3
  add G,E
  movzx dh,byte ptr [G]
  test H,H
  jz 41f
  cmp H,128
  jae 42f
  or H,128
  mov [G],wh
  mov [F],G
  add F,8
42:
  mov G,[A]
  shl G,17
  shr G,17
  sub G,C
  cmp G,D
  jae Lpool_drain_next\name
  shr G,3
  lea H,[E+G]
  movzx dp,byte ptr [H]
  test P,P
  jz 41f
  cmp P,128
  jae Lpool_drain_next\name
  or byte ptr [H],128
  mov B,P
  mov A,G
  jmp Lpool_drain_ready\name
41:
#endif
  invoke(Lpool_\words)
  jump Lpool_drain_next\name
Lpool_drain_leaf\name:
  // Only count its bytes. Those of a long cell are in its first word. A leaf is
  // never a weak key.
  cmp B,127
  ne 1f
#ifdef __aarch64__
  ldr B,[\data,A,lsl 3]
#else
  mov esi,[C+A*8]
#endif
1:
  shlq(B,3)
  plus(J,B)
  jump Lpool_drain_next\name
Lpool_drain_done\name:
  take(P,K)
#ifdef __aarch64__
  leave
#else
  ret
#endif
// B = flagged size word of the block at A.
Lweak_found\name:
  mov G,B
  shrq(G,61)
  cmp G,WEAK_WAITING
  eq Lweak_waiting\name
  // Weak records are opaque. Containers trace their strong fields.
  mov G,B
  shlq(G,1)
  shlq(B,3)
  cmp G,0
  negv Lpool_drain_next\name
  plus(J,B)
  plus(A,8)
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
  invoke(Lpool_\words)
  ld(B,K,8)
  mov A,K
  minus(A,\data)
  shrq(A,3)
  cmp B,WeakRefCtor
  ne 41f
  ld(G,K,32)
  invoke(Lweak_block)
  cmp H,128
  hi Lpool_drain_next\name
  lo 31f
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
  minus(B,E)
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
  plus(J,48)
  mov G,P
  invoke(Lweak_block)
  bits(H,128)
  cmp G,0
  eq 6f
  put(h,G,0)
6:
  in_copy P,\data
  mov A,P
  plus(A,16)
  mov B,A
  plus(B,8)
  invoke(Lpool_\words)
  ld(P,P,0)
  jump 5b

// Entries wait for the key at A. Restore its first word and tag, keep the
// entries, queue their values, then trace the key itself.
Lweak_waiting\name:
  mov T,B
  shlq(T,3)
  shrq(T,35)
  shlq(T,4)
  wait_end K
  minus(K,T)
  ld(P,K,0)
  low32 P
  shlq(P,3)
  plus(P,\data)
  ld(G,P,COLLECTION_SAVED)
  st(G,A,0)
  shlq(B,32)
  shrq(B,32)
  ld(G,K,8)
  mask(G,1)
  cmp G,0
  eq 1f
  imm(B,127)
1:
  mov G,A
  minus(G,\data)
  shrq(G,3)
  plus(G,E)
  mov H,B
  bits(H,128)
  put(h,G,0)
  keep(A,B)
2:
  keep_entry P,\data
  mov A,P
  plus(A,COLLECTION_VALUE)
  mov B,A
  plus(B,8)
  invoke(Lpool_\words)
  ld(T,K,8)
  shrq(T,1)
  jz(T,3f)
  shlq(T,4)
  wait_end K
  minus(K,T)
  ld(P,K,0)
  low32 P
  shlq(P,3)
  plus(P,\data)
  jump 2b
3:
  take(A,B)
  minus(A,\data)
  shrq(A,3)
  jump Lpool_drain_ready\name
.endm
pool_drain words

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

// G is a value or address. Return the tag address of its pool allocation
// in G and the tag in H. Outside the pool G is 0 and H is 128.
Lweak_block:
  shlq(G,17)
  shrq(G,17)
  minus(G,C)
  cmp G,D
  hs 2f
  shrq(G,3)
  plus(G,E)
1:
  byte(h,G,0)
  cmp H,0
  ne 3f
  cmp G,E
  eq 2f
  minus(G,1)
  jump 1b
2:
  imm(G,0)
  imm(H,128)
3:
  ret

// Allocate a weak container of B bytes with a link word after it.
Lweak_object:
  entry
  plus(B,16)
  invoke(Lreserve)
  // The mark visits only the containers in the pool.
  ld(E,S,POOL_START)
  mov D,C
  minus(D,E)
  imm(E,POOL_BYTES)
  cmp D,E
  hs Lthrow_limit
  imm(B,1)
  shlq(B,63)
  invoke(Lweak_flag)
  invoke(Linit_object)
  leave

// Lallocate_cell with -C bytes for a weak record that the collector does not trace.
Lweak_cell:
  entry
  keep(A,B)
  keep(D,E)
  imm(A,8)
  minus(A,C)
  mov C,A
  invoke(Lallocate_cell)
  imm(B,3)
  shlq(B,62)
  invoke(Lweak_flag)
  take(D,E)
  take(A,B)
  leave

// Give the pool allocation at C a size word with flags B and skip it.
Lweak_flag:
  ld(A,S,POOL_START)
  mov E,C
  minus(E,A)
  imm(A,POOL_BYTES)
  cmp E,A
  hs 1f
  shrq(E,3)
  ld(A,S,POOL_MARK)
  plus(E,A)
  byte(d,E,0)
  jz(D,2f)
  bits(B,D)
  st(B,C,0)
  imm(D,127)
  put(d,E,0)
  plus(C,8)
1:
  ret
2:
  // A long cell has its size before C.
  ld(D,C,-8)
  bits(B,D)
  st(B,C,-8)
  ret

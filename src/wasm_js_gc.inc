// Trace references between JS and Wasm during a full mark. A JS cell that
// holds a guest pointer is made by Lwasm_cell, so the mark finds it and puts
// it on WASM_FOUND. The guest pointer keeps its mapping or guest object, and
// those keep the JS cells they refer to. A mark frees what belongs to its own
// realm. Everything in the other realms is a root. The register use follows
// Lpool_drain: C, D and E describe the pool, [R,F) is the work list and J the
// live size. K is the state record of the realm, or zero if it has none.

// Mark what the words in [A,B) refer to.
// Clobbers: A, B, G, H, T
// Preserves: C, D, E, J, P, K, S, R
Lwasm_words:
  cmp A,B
  hs 3f
  ld(G,S,REALM_TRACE)
  jnz(G,4f)
5:
  jz(K,Lpool_words)
  entry
  keep(P,J)
  keep(A,B)
  mov P,A
  mov J,B
1:
  cmp P,J
  hs 2f
  ld(A,P,0)
  plus(P,8)
  invoke(Lwasm_ref)
  jump 1b
2:
  take(A,B)
  invoke(Lpool_words)
  take(P,J)
  leave
3:
  ret
4:
  // A guest value can also refer to a shadow realm.
  entry
  keep(A,B)
  mark_system js_realm_words,1
  take(A,B)
#ifdef __aarch64__
  take(R,x30)
#else
  pop R
#endif
  jump 5b

// Mark the guests of S that the words in [A,B) point to.
// Clobbers: A, B, G, H, T
Lwasm_scan:
  entry
  keep(K,K)
  ld(K,S,WASM_STATE)
1:
  ld(H,K,MapLow)
  ld(T,K,MapHigh)
  minus(T,H)
2:
  cmp A,B
  hs 3f
  ld(G,A,0)
  plus(A,8)
  minus(G,H)
  cmp G,T
  hs 2b
  keep(A,B)
  ld(A,A,-8)
  invoke(Lwasm_ref)
  take(A,B)
  jump 1b
3:
  take(K,A)
  leave

// Mark the guest object or mapping that the word A points to.
// Clobbers: A, B, G, H, T
Lwasm_ref:
  ld(B,K,GcBase)
  ld(H,K,GcCursor)
  mov G,A
  minus(G,B)
  minus(H,B)
  cmp G,H
  hs 1f
  mov B,G
  mask(B,15)
  cmp B,0
  ne 5f
  ld(B,K,GcMarks)
  shrq(G,GcShift)
  plus(G,B)
  byte(b,G,0)
  gc_if_unmarked B,T,5f
  bits(B,GcMarked)
  put(b,G,0)
  gc_units T,B,A
  plus(G,T)
  imm(B,GcLast)
  put(b,G,-1)
  ld(B,K,GcFound)
  bits(B,GcOldBit)
  st(B,A,-GcLink)
  imm(B,0)
  st32(b,A,GcOpen)
  st(A,K,GcFound)
  ret
1:
  ld(B,K,MapLow)
  ld(H,K,MapHigh)
  mov G,A
  minus(G,B)
  minus(H,B)
  cmp G,H
  hs 5f
  // Find the last mapping at or below A.
  ld(B,K,MapItems)
  ld(G,K,MapCount)
2:
  cmp G,0
  eq 4f
  mov T,G
  shrq(T,1)
  mov H,T
  shlq(H,3)
  ld(H,B,H)
  cmp H,A
  hi 3f
  minus(G,T)
  minus(G,1)
  shlq(T,3)
  plus(B,T)
  plus(B,8)
  jump 2b
3:
  mov G,T
  jump 2b
4:
  ld(B,B,-8)
  ld(G,B,0)
  plus(G,B)
  cmp A,G
  hs 5f
  plus(B,WASM_MAP_DATA)
  ld32(g,B,MAP_LIVE)
  cmp G,0
  ne 5f
  imm(G,1)
  st32(g,B,MAP_LIVE)
  ld(G,K,MapFound)
  st(G,B,MAP_LINK)
  st(B,K,MapFound)
5:
  ret

// Raw guest pointers on the machine stack, and all that the code and the
// guests of the other realms refer to.
Lwasm_roots:
  entry
  keep(P,K)
  imm(A,0)
  st(A,S,WASM_FOUND)
  ld(K,S,WASM_STATE)
  jz(K,1f)
  ld(A,K,GcBase)
  jz(A,4f)
  keep(C,D)
  keep(E,F)
  mov A,K
  system(js_wasm_unmark)
  take(E,F)
  take(C,D)
4:
  mov A,SP
  mov B,BP
  invoke(Lwasm_words)
1:
  ld(P,S,REALM_ROOT)
2:
  cmp P,S
  eq 3f
  if_waiting P,A,3f
  invoke(Lwasm_realm)
3:
  ld(P,P,REALM_NEXT)
  jnz(P,2b)
  take(P,K)
  leave

// Scan the code and the guests of realm P. K is the state record of S.
// Clobbers: A, B, G, H, T
Lwasm_realm:
  entry
  invoke(Lcode_roots)
  // Lpool_roots has scanned this pool, but not for guest pointers.
  jz(K,3f)
  ld(A,K,MapCount)
  jz(A,3f)
  ld(A,P,POOL_START)
  jz(A,3f)
  keep(K,K)
  mov K,P
  imm(A,1)
  invoke(Lrealm_pool)
  take(K,A)
3:
  ld(B,P,WASM_STATE)
  jz(B,6f)
  keep(P,P)
  ld(P,B,MapItems)
  ld(A,B,MapCount)
  keep(P,A)
  ld(A,B,GcBase)
  ld(B,B,GcCursor)
  cmp A,0
  eq 4f
  minus(A,GcHeader)
  invoke(Lwasm_words)
4:
  take(P,A)
  cmp A,0
  eq 5f
  minus(A,1)
  ld(B,P,0)
  plus(P,8)
  keep(P,A)
  mov P,B
  plus(P,WASM_MAP_DATA)
  invoke(Lwasm_mapping)
  jump 4b
5:
  take(P,A)
6:
  leave

// Trace the cells, mappings and guest objects found so far, then drain the
// work list, until nothing is left.
Lwasm_trace:
  entry
  keep(P,K)
  ld(K,S,WASM_STATE)
1:
  ld(P,S,WASM_FOUND)
  cmp P,0
  eq 2f
  ld(A,P,72)
  st(A,S,WASM_FOUND)
  ld(A,P,WASM_POINTER)
  ld(B,P,WASM_BYTES)
  plus(B,A)
  keep(A,B)
  mov A,P
  plus(A,WASM_POINTER)
  mov B,A
  plus(B,8)
  invoke(Lwasm_words)
  take(A,B)
  invoke(Lwasm_words)
  jump 1b
2:
  jz(K,4f)
  ld(P,K,MapFound)
  cmp P,0
  eq 3f
  ld(A,P,MAP_LINK)
  st(A,K,MapFound)
  invoke(Lwasm_mapping)
  jump 2b
3:
  ld(P,K,GcFound)
  mask(P,-2)
  cmp P,0
  eq 4f
  ld(A,P,-GcLink)
  st(A,K,GcFound)
  ld(A,P,0)
  shrq(A,TypeBits)
  shlq(A,4)
  invoke(Lwasm_ref)
  mov A,P
  minus(A,GcWrapper)
  mov B,A
  plus(B,8)
  invoke(Lpool_words)
  ld(B,P,-GcSize)
  plus(J,B)
  ld(A,K,GcLive)
  plus(A,B)
  st(A,K,GcLive)
  minus(B,GcOverhead)
  mov A,P
  plus(A,16)
  plus(B,A)
  invoke(Lwasm_words)
  jump 2b
4:
  cmp R,F
  hs 5f
  invoke(Lpool_drain)
  jump 1b
5:
  ld(A,S,WASM_FOUND)
  cmp A,0
  ne 1b
  jz(K,9f)
  ld(A,K,MapFound)
  ld(B,K,GcFound)
  mask(B,-2)
  bits(A,B)
  cmp A,0
  ne 2b
9:
  take(P,K)
  leave

.macro wasm_span from,count,shift
  mov A,P
  plus(A,\from)
  wasm_count \count,\shift
.endm
.macro wasm_table_span at,count,shift
  ld(A,P,\at)
  wasm_count \count,\shift
.endm
.macro wasm_count count,shift
  ld(B,P,Module)
  ld32(b,B,\count)
  shlq(B,\shift)
  plus(B,A)
  invoke(Lwasm_words)
.endm

// Trace a mapping. P = its data, K = state record or zero.
// Clobbers: A, B, G, H, T, P
Lwasm_mapping:
  ld32(a,P,MAP_KIND)
  cmp A,MAP_TABLE
  eq Lwasm_table_words
  cmp A,MAP_INSTANCE
  eq 1f
  mov A,P
  mov B,P
  plus(B,GLOBAL_BYTES)
  ld32(g,P,MAP_KIND)
  cmp G,MAP_GLOBAL
  eq Lwasm_words
  // The buffer and the wrapper in the handle of a memory.
  plus(A,MemBuffer)
  plus(B,MemObject+8-GLOBAL_BYTES)
  cmp G,MAP_MEMORY
  eq Lwasm_words
  ret
1:
  ld(A,P,Module)
  jz(A,3f)
  entry
  mov A,P
  plus(A,Module)
  mov B,A
  plus(B,8)
  invoke(Lwasm_words)
  wasm_table_span AtMemories,HasMemory,3
  wasm_table_span AtBindings,Imports,BindShift
  wasm_span VmGlobals,Globals,GlobalShift
  wasm_table_span AtGlobalObjects,Globals,3
  wasm_table_span AtTagObjects,TagCount,3
  wasm_table_span AtFuncs,Funcs,5
  mov A,P
  plus(A,VmAnchor)
  mov B,A
  plus(B,VmException+8-VmAnchor)
  invoke(Lwasm_words)
  ld(A,P,AtStack)
  ld(B,P,VmNext)
  invoke(Lwasm_words)
  // Imported globals hold the address of their slot.
  imm(A,0)
1:
  ld(B,P,Module)
  ld32(b,B,ImportGlobals)
  cmp A,B
  hs 1f
  keep(A,A)
  shlq(A,GlobalShift)
  plus(A,VmGlobals)
  ld(A,P,A)
  mov B,A
  plus(B,8)
  jz(A,2f)
  invoke(Lwasm_words)
2:
  take(A,B)
  plus(A,1)
  jump 1b
1:
  imm(A,0)
1:
  ld(B,P,Module)
  ld32(b,B,Tables)
  cmp A,B
  hs 1f
  keep(A,P)
  shlq(A,6)
  ld(P,P,AtTables)
  plus(P,A)
  invoke(Lwasm_table_words)
  take(A,P)
  plus(A,1)
  jump 1b
1:
  imm(A,0)
1:
  ld(B,P,Module)
  ld32(b,B,Elements)
  cmp A,B
  hs 1f
  keep(A,A)
  shlq(A,5)
  plus_at A,P,AtElements
  ld(B,A,8)
  ld(A,A,0)
  shlq(B,3)
  plus(B,A)
  invoke(Lwasm_words)
  take(A,B)
  plus(A,1)
  jump 1b
1:
  leave
3:
  ret

// P = a table record. Its owner traces the entries.
// An imported table only refers to the record of another owner.
Lwasm_table_words:
  entry
  mov A,P
  mov B,P
  plus(B,64)
  invoke(Lwasm_words)
  ld(A,P,TableData)
  ld(B,P,TableSize)
  shlq(B,3)
  plus(B,A)
  invoke(Lwasm_words)
  leave

// The mark is complete. Unpin guest objects without a live JS wrapper, then
// free the guest objects and mappings that nothing reached.
Lwasm_sweep:
  entry
  keep(P,K)
  ld(K,S,WASM_STATE)
  jz(K,9f)
  mov P,K
  plus(P,GcPinned)
1:
  ld(A,P,0)
  cmp A,0
  eq 3f
  // The mark reaches an object of this heap whenever it reaches its wrapper.
  ld(H,K,GcBase)
  mov G,A
  minus(G,H)
  imm(H,GcCapacity)
  cmp G,H
  hs 6f
  ld(H,K,GcMarks)
  shrq(G,GcShift)
  plus(G,H)
  byte(h,G,0)
  cmp H,GcMarked
  hs 2f
  jump 7f
6:
  ld(G,A,-GcWrapper)
  invoke(Lweak_block)
  cmp H,128
  hs 2f
7:
  ld(B,A,-GcPin)
  st(B,P,0)
  jump 1b
2:
  mov P,A
  minus(P,GcPin)
  jump 1b
3:
  // A live buffer keeps its mapping until a transfer clears TB_DATA.
  ld(P,K,MapCount)
4:
  jz(P,5f)
  minus(P,1)
  ld(A,K,MapItems)
  mov B,P
  shlq(B,3)
  ld(A,A,B)
  plus(A,WASM_MAP_DATA)
  ld32(b,A,MAP_KIND)
  ld(G,A,0)
  cmp B,MAP_EXTERNAL
  hs 6f
  cmp B,MAP_BUFFER
  ne 4b
  ld(B,G,TB_DATA)
  minus(B,A)
  cmp B,16
  ne 4b
  jump 7f
6:
  ld(B,G,TB_DATA)
  jz(B,4b)
7:
  invoke(Lweak_block)
  cmp H,128
  lo 4b
  imm(B,1)
  st32(b,A,MAP_LIVE)
  jump 4b
5:
  keep(C,D)
  keep(E,F)
  ld(A,K,GcBase)
  cmp A,0
  eq 4f
  mov A,K
  system(js_wasm_sweep)
4:
  mov A,K
  system(js_wasm_release)
  take(E,F)
  take(C,D)
9:
  take(P,K)
  leave

// Allocate a JS cell for the guest pointer A. WASM_BYTES can cover a
// record at A whose words are guest values.
// In: A = guest pointer, B = object kind
// Out: C = cell, A = tagged cell
// Clobbers: B, D, E, F, G, H, T
Lwasm_cell:
  entry
  keep(A,B)
  imm(B,72)
  invoke(Lweak_object)
  take(B,D)
  st(D,C,8)
  st(B,C,WASM_POINTER)
  imm(D,0)
  st(D,C,WASM_BYTES)
  st(D,C,WASM_BYTES+8)
  st(D,C,WASM_BYTES+16)
  st(D,C,WASM_BYTES+24)
  leave

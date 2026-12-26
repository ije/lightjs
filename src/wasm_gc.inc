// Non-moving heap. Each 16-byte boundary has a byte in a sparse start map.
// Headers before the value hold size, work list link, JS wrapper and pin link.
// Free chunks below 1 KiB sit in exact 16-byte size lists, larger ones in
// four lists per power of two, all in GcLists of the script's state record.
#define GcLargeBin 64
#define GcBins (GcLargeBin + 4 * 22) // up to GcCapacity
#define GcTries 8 // chunks to try in a list that can hold smaller ones

// Turn the size in C into the number of its list. Clobbers D and flags.
.macro gc_bin
  shrq(C,GcShift)
  cmp C,GcLargeBin
  lo 991f
  // The two bits below the highest one select the list.
#ifdef __aarch64__
  clz D,C
  eor D,D,63
  minus(D,2)
  lsr C,C,D
#else
  bsr D,C
  minus(D,2)
  shr C,cl
#endif
  shlq(D,2)
  plus(C,D)
  plus(C,44)
991:
.endm

// S = instance, B = aligned size, D = end of the live operand stack.
// Return the object in A. Keep S, J, P, K and R. Scratch B-H, T and flags.
Lgc_allocate:
  entry
  keep(S,J)
  keep(B,D)
  mov R,S
  ld(S,S,GcOwner)
  ld(A,S,GcCursor)
  mov C,A
  plus(C,B)
  ld(E,S,GcEnd)
  cmp C,E
  ls Lgc_bump
  imm(T,0)
  cmp A,0
  ne Lgc_find
  ld(A,S,VmScript)
  imm(B,GcCapacity)
  mov C,B
  shrq(C,GcShift)
  plus(B,C)
  plus(B,GcHeader)
  imm(C,MAP_HEAP)
  imm(D,0)
  system(js_wasm_alloc)
  ld(B,SP,0)
  cmp A,0
  eq Ltrap
  plus(A,GcHeader)
  st(A,S,GcBase)
  st(A,S,GcCursor)
  imm(E,GcCapacity)
  plus(E,A)
  st(E,S,GcMarks)
  imm(E,GcMinLimit)
  st(E,S,GcLimit)
  mov E,A
  plus(E,65536)
  st(E,S,GcEnd)
  jump Lgc_extend
Lgc_collect:
  // Only the JS collector sees the references from other realms.
  imm(T,1)
  ld(A,S,VmScript)
  ld(A,A,REALM_ROOT)
  ld(A,A,REALM_NEXT)
  cmp A,0
  ne Lgc_retry
  // Instances in a script can exchange references through calls and tables.
  // Scan each suspended stack and the active stack up to this allocation.
  imm(T,0)
  ld(G,S,GcBase)
  ld(H,S,GcMarks)
  ld(J,S,VmPrevious)
Lgc_roots:
  ld(D,J,VmNext)
  cmp J,R
  ne 1f
  ld(D,SP,8)
1:
  ld(C,J,AtStack)
  invoke(Lgc_scan)
  mov C,J
  plus(C,VmGlobals)
  ld(E,J,Module)
  ld32(d,E,Globals)
  shlq(D,GlobalShift)
  plus(D,C)
  invoke(Lgc_scan)
  ld(E,J,Module)
  ld32(f,E,ImportGlobals)
  mov E,J
  plus(E,VmGlobals)
Lgc_imported_global:
  cmp F,0
  eq Lgc_tables
  ld(C,E,0)
  mov D,C
  plus(D,8)
  keep(E,F)
  invoke(Lgc_scan)
  take(E,F)
  plus(E,16)
  minus(F,1)
  jump Lgc_imported_global
Lgc_tables:
  ld(E,J,Module)
  ld32(f,E,Tables)
  ld(E,J,AtTables)
Lgc_table:
  cmp F,0
  eq Lgc_elements
  ld(D,E,TableInit)
  cmp D,0
  eq Lgc_next_table
  ld(C,D,TableData)
  ld(D,D,TableSize)
  shlq(D,3)
  plus(D,C)
  keep(E,F)
  invoke(Lgc_scan)
  take(E,F)
Lgc_next_table:
  plus(E,64)
  minus(F,1)
  jump Lgc_table
Lgc_elements:
  ld(E,J,Module)
  ld32(f,E,Elements)
  ld(E,J,AtElements)
Lgc_element:
  cmp F,0
  eq Lgc_next_instance
  ld(C,E,0)
  ld(D,E,8)
  shlq(D,3)
  plus(D,C)
  keep(E,F)
  invoke(Lgc_scan)
  take(E,F)
  plus(E,32)
  minus(F,1)
  jump Lgc_element
Lgc_next_instance:
  ld(J,J,VmPrevious)
  cmp J,0
  ne Lgc_roots
  // Tables and globals made by JS can outlive the instances that use them.
  ld(J,S,MapItems)
  ld(F,S,MapCount)
Lgc_mapping:
  cmp F,0
  eq Lgc_pins
  ld(D,J,0)
  plus(J,8)
  minus(F,1)
  ld32(e,D,WASM_MAP_DATA+MAP_KIND)
  plus(D,WASM_MAP_DATA)
  mov C,D
  plus(C,GlobalValue)
  cmp E,MAP_TABLE
  lo Lgc_mapping
  ne 1f
  ld(C,D,TableData)
  ld(D,D,TableSize)
  shlq(D,3)
  plus(D,C)
  jump 2f
1:
  cmp E,MAP_GLOBAL
  ne Lgc_mapping
  mov D,C
  plus(D,8)
2:
  keep(F,F)
  invoke(Lgc_scan)
  take(F,E)
  jump Lgc_mapping
Lgc_pins:
  mov C,S
  plus(C,GcPinned)
Lgc_pin:
  mov D,C
  plus(D,8)
  invoke(Lgc_scan)
  ld(C,C,-GcPin)
  cmp C,0
  eq Lgc_mark_children
  minus(C,GcPin)
  jump Lgc_pin
Lgc_mark_children:
  cmp T,0
  eq Lgc_marked
  mov C,T
  ld(T,C,-GcLink)
  ld(D,C,-GcSize)
  minus(D,GcOverhead)
  plus(C,16)
  plus(D,C)
  invoke(Lgc_scan)
  jump Lgc_mark_children
Lgc_marked:
  invoke(Lgc_sweep)
  // Leave room for as much as is live, so that collections stay rare. The
  // JS collector sets a new limit when too little is free below this one.
  imm(T,1)
  ld(B,SP,0)
  ld(D,S,GcLimit)
  mov C,D
  shrq(C,2)
  minus(D,C)
  mov C,J
  cmp C,D
  hi Lgc_ask
  ld(D,S,GcLimit)
  plus(C,C)
  cmp C,D
  ls 1f
  mov C,D
1:
  ld(D,S,GcBase)
  plus(C,D)
  ld(D,S,GcMarks)
  cmp C,D
  ls 1f
  mov C,D
1:
  ld(D,S,GcEnd)
  cmp C,D
  ls Lgc_find
  st(C,S,GcEnd)
  jump Lgc_find

// Scan [C,D) for object starts. G is the heap base, H the mark map.
// Prepend each newly marked object to T. Scratch A, B, C, E and flags.
Lgc_scan:
  cmp C,D
  hs 3f
1:
  ld(A,C,0)
  mov B,A
  mask(B,15)
  cmp B,0
  ne 2f
  mov B,A
  minus(B,G)
  imm(E,GcCapacity)
  cmp B,E
  hs 2f
  shrq(B,GcShift)
  plus(B,H)
  byte(e,B,0)
  cmp E,GcOccupied
  ne 2f
  imm(E,GcMarked)
  put(e,B,0)
  st(T,A,-GcLink)
  mov T,A
2:
  plus(C,8)
  cmp C,D
  lo 1b
3:
  ret

// Free the unmarked objects of the state S. T is zero, G is the heap base
// and H the mark map. Return the live size in J. Scratch A-F, T and flags.
Lgc_sweep:
  entry
  mov A,S
  plus(A,GcLists)
  imm(E,0)
  imm(F,GcBins)
1:
  st(E,A,0)
  plus(A,8)
  minus(F,1)
  cmp F,0
  ne 1b
  imm(J,0)
  // Merge dead neighbours into runs. A run that reaches the cursor frees it.
  mov A,G
  ld(D,S,GcCursor)
Lgc_sweep_chunk:
  cmp A,D
  hs Lgc_trim
  mov B,A
  minus(B,G)
  shrq(B,GcShift)
  plus(B,H)
  byte(e,B,0)
  cmp E,GcMarked
  ne Lgc_free_chunk
  imm(E,GcOccupied)
  put(e,B,0)
  ld(C,A,-GcSize)
  plus(J,C)
  cmp T,0
  eq Lgc_next_chunk
  mov F,T
  invoke(Lgc_push)
  imm(T,0)
  jump Lgc_next_chunk
Lgc_free_chunk:
  imm(E,0)
  put(e,B,0)
  cmp T,0
  ne Lgc_merge_chunk
  mov T,A
  jump Lgc_next_chunk
Lgc_merge_chunk:
  ld(C,A,-GcSize)
  ld(B,T,-GcSize)
  plus(B,C)
  st(B,T,-GcSize)
Lgc_next_chunk:
  ld(C,A,-GcSize)
  plus(A,C)
  jump Lgc_sweep_chunk
Lgc_trim:
  cmp T,0
  eq 1f
  st(T,S,GcCursor)
1:
  leave

Lgc_retry:
  ld(B,SP,0)
Lgc_find:
  mov C,B
  gc_bin
  mov G,C
  cmp G,GcLargeBin
  lo Lgc_find_bin
  // Only this list can hold chunks that are too small. A bounded search
  // keeps allocation fast when there are many.
  mov E,G
  shlq(E,3)
  plus(E,S)
  plus(E,GcLists)
  imm(H,GcTries)
1:
  ld(F,E,0)
  cmp F,0
  eq 2f
  ld(C,F,-GcSize)
  cmp C,B
  hs Lgc_unlink
  mov E,F
  minus(E,GcLink)
  minus(H,1)
  cmp H,0
  ne 1b
2:
  plus(G,1)
Lgc_find_bin:
  cmp G,GcBins
  hs Lgc_no_fit
  mov E,G
  shlq(E,3)
  plus(E,S)
  plus(E,GcLists)
  ld(F,E,0)
  cmp F,0
  ne Lgc_unlink
  plus(G,1)
  jump Lgc_find_bin
Lgc_unlink:
  ld(C,F,-GcLink)
  st(C,E,0)
  mov A,F
  ld(C,A,-GcSize)
  mov D,C
  minus(D,B)
  cmp D,GcOverhead
  lo Lgc_use_chunk
  mov F,A
  plus(F,B)
  st(D,F,-GcSize)
  invoke(Lgc_push)
  mov C,B
Lgc_use_chunk:
  mov B,C
  jump Lgc_store
Lgc_no_fit:
  cmp T,0
  eq Lgc_collect
  ld(A,S,GcCursor)
  mov C,A
  plus(C,B)
  ld(D,S,GcBase)
  minus(C,D)
  ld(D,S,GcLimit)
  cmp C,D
  ls Lgc_extend
  cmp T,2
  eq Lgc_extend
Lgc_ask:
  // Objects seen by JS are pinned. Let the JS collector find the dead ones.
  // It sets a new limit unless it has to keep everything.
  plus(C,C)
  st(C,S,GcLimit)
  mov A,R
  ld(B,SP,8)
  system(js_wasm_collect)
  imm(T,2)
  jump Lgc_retry
Lgc_extend:
  mov C,A
  plus(C,B)
  ld(E,S,GcEnd)
  cmp C,E
  ls Lgc_bump
  ld(F,S,GcMarks)
  cmp C,F
  hi Ltrap
  // Double the heap, but stop once at the limit.
  ld(D,S,GcBase)
  minus(E,D)
  plus(E,C)
  ld(T,S,GcLimit)
  plus(D,T)
  cmp C,D
  hi 1f
  cmp E,D
  ls 1f
  mov E,D
1:
  cmp E,F
  ls 1f
  mov E,F
1:
  st(E,S,GcEnd)
Lgc_bump:
  st(C,S,GcCursor)
Lgc_store:
  st(B,A,-GcSize)
  imm(B,0)
  st(B,A,-GcWrapper)
  ld(C,S,GcBase)
  mov D,A
  minus(D,C)
  shrq(D,GcShift)
  ld(C,S,GcMarks)
  plus(D,C)
  imm(E,GcOccupied)
  put(e,D,0)
  plus(SP,16)
  take(S,J)
  leave

// Push the free chunk F on its size list. Clobbers C, E and flags.
Lgc_push:
  ld(C,F,-GcSize)
  keep(D,D)
  gc_bin
  take(D,E)
  shlq(C,3)
  plus(C,S)
  plus(C,GcLists)
  ld(E,C,0)
  st(E,F,-GcLink)
  st(F,C,0)
  ret

// Finish a mark by the JS collector. arg0 = state record.
wasm_entry js_wasm_sweep
  enter_vm
  mov S,arg0
  ld(G,S,GcBase)
  ld(H,S,GcMarks)
  imm(T,0)
  invoke(Lgc_sweep)
  // Collect again when the heap needs twice the live size.
  ld(A,S,GcLive)
  plus(A,A)
  imm(B,GcMinLimit)
  cmp A,B
  hs 1f
  mov A,B
1:
  st(A,S,GcLimit)
  imm(A,0)
  st(A,S,GcLive)
  leave_vm

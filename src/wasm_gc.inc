// Non-moving heap with two generations. Each 16-byte boundary has a byte in a map.
// The byte at the start of an object holds its size and flags, see GcUnits. The last
// byte of a marked object is GcLast. All other bytes are zero, so the map alone tells
// a sweep where the free runs are. Headers before the value hold size, work list link,
// JS wrapper and pin link.
//
// A mark survives the sweep: marked objects are old, and a partial collection starts
// from the roots and from the old objects in GcOld. Those got a new reference since
// the last collection. GcOldBit in the link word of an old object is set until then
// (Lemit_barrier, Lgc_remember). Objects without references (GcLeaf) are never traced.
// A full collection clears the marks first.
//
// The sweep is lazy. It goes from GcSweep to the cursor while objects are allocated,
// and a collection only starts when it is complete.
//
// Objects are cut from the start of a free run, the window, mostly by compiled code
// (Lemit_new), until one does not fit. The map has no bytes for the window, and it has
// no size word. Runs that were too small are in lists: below 1 KiB in one for each
// size, larger ones in four per power of two, all in GcLists of the state record.
#define GcLargeBin 64
#define GcBins (GcLargeBin + 4 * 22) // up to GcCapacity
#define GcTries 8 // chunks to try in a list that can hold smaller ones
#define GcWindow 0x10000 // bytes to cut from the end of the used part
#define GcWindowMax 0x1000 // larger objects leave the window open
#define GcFirstEnd 0x80000 // size of the heap before the first collection, a power of two
#define GcSkipMax 15 // full collections in a row before the next partial one, 2^n - 1
#define GcPartial 3 // the last collection was partial. T is 0 before one, 1 or 2 after a full one.
#define GcMarkedBytes 0x8080808080808080
#define GcObjectBytes 0x3f3f3f3f3f3f3f3f

#include "wasm_map.inc"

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

// Turn REG into the index of its lowest set byte. All bytes are 0 or 128.
.macro first_byte reg
#ifdef __aarch64__
  rbit \reg,\reg
  clz \reg,\reg
#else
  bsf \reg,\reg
#endif
  shrq(\reg,3)
.endm

// REG = the byte in the map for the cursor of the state record S.
.macro gc_map_end reg,tmp
  ld(\reg,S,GcCursor)
  shrq(\reg,GcShift)
  ld(\tmp,S,GcMap)
  plus(\reg,\tmp)
.endm

// S = instance, B = aligned size, C = GcLeaf or zero, D = end of the live operand stack.
// Return the object in A. Keep S, J, P, K and R. Scratch B-H, T and flags.
Lgc_allocate:
  entry
  keep(C,C)
  keep(S,J)
  keep(B,D)
  mov R,S
  ld(S,S,GcOwner)
  imm(T,0)
Lgc_cut:
  ld(A,S,GcNext)
  mov C,A
  plus(C,B)
  ld(D,S,GcStop)
  cmp C,D
  hi 1f
  st(C,S,GcNext)
  jump Lgc_store
1:
Lgc_hole:
  invoke(Lgc_next_run)
  cmp C,GcOverhead
  lo 1f
  st(C,F,-GcSize)
  cmp C,B
  hs Lgc_use_run
  invoke(Lgc_push)
  jump Lgc_hole
1:
  cmp C,0
  ne Lgc_hole
  ld(A,S,GcCursor)
  mov C,A
  plus(C,B)
  ld(E,S,GcEnd)
  cmp C,E
  ls Lgc_bump
  cmp A,0
  ne Lgc_find
  ld(A,S,VmScript)
  imm(B,GcCapacity)
  mov C,B
  shrq(C,GcShift)
  plus(B,C)
  plus(B,GcHeader+16)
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
  mov D,A
  shrq(D,GcShift)
  minus(E,D)
  st(E,S,GcMap)
  imm(E,GcMinLimit)
  st(E,S,GcLimit)
  mov E,A
  plus(E,GcFirstEnd)
  st(E,S,GcEnd)
  jump Lgc_extend
Lgc_collect:
  invoke(Lgc_heap_size)
  // The free memory can be in pieces that are too small. If little was allocated since
  // the last collection, another one of its kind would soon follow the next. So find the
  // old objects that died after a partial collection, and grow the heap after a full one.
  mov E,D
  shrq(E,3)
  ld(F,S,GcGiven)
  ld(G,S,GcYoung)
  cmp F,E
  hs 1f
  cmp G,0
  ne Lgc_collect_all
  invoke(Lgc_grow)
  cmp A,0
  ne Lgc_hole
1:
  // Only the JS collector sees the references from other realms.
  imm(T,1)
  ld(A,S,VmScript)
  ld(A,A,REALM_ROOT)
  ld(A,A,REALM_NEXT)
  cmp A,0
  ne Lgc_retry
  cmp G,0
  ne Lgc_collect_young
  // A full collection that has little to mark is the better one, as it keeps no garbage.
  invoke(Lgc_heap_size)
  ld(A,S,GcLive)
  mov B,A
  plus(A,A)
  plus(A,B)
  cmp A,D
  ls Lgc_collect_all
  ld(A,S,GcSkip)
  cmp A,0
  eq Lgc_collect_young
  minus(A,1)
  st(A,S,GcSkip)
  jump Lgc_collect_all
Lgc_collect_young:
  imm(A,1)
  st(A,S,GcYoung)
  ld(D,SP,8)
  ld(E,S,GcGiven)
  ld(C,S,GcLive)
  keep(E,C)
  invoke(Lgc_mark)
  take(E,C)
  invoke(Lgc_heap_size)
  // F = twice the size of the objects that became old
  ld(A,S,GcLive)
  mov F,A
  minus(F,C)
  plus(F,F)
  mov B,D
  plus(B,D)
  plus(B,D)
  shrq(B,2)
  cmp A,B
  ls 2f
  // Less than a quarter is free. Make room for more if most new objects live. Else find
  // the old ones that died.
  mov B,E
  shrq(B,1)
  plus(B,E)
  cmp F,B
  lo Lgc_collect_all
  invoke(Lgc_grow_young)
  jnz(A,3f)
  jump Lgc_collect_all
2:
  imm(A,0)
  st(A,S,GcSkips)
  // Collect less often if much has to be marked for what is allocated.
  cmp F,E
  ls 3f
  invoke(Lgc_grow_young)
3:
  imm(T,GcPartial)
  jump Lgc_retry
Lgc_collect_all:
  ld(E,S,GcGiven)
  imm(C,0)
  ld(A,S,GcYoung)
  jz(A,1f)
  ld(C,S,GcLive)
1:
  keep(E,C)
  invoke(Lgc_clear)
  ld(D,SP,24)
  invoke(Lgc_mark)
  take(E,C)
  // Partial collections were of no use if more than a quarter of what they kept is
  // dead. When this happens each time, skip more and more of them.
  ld(A,S,GcLive)
  mov B,C
  shrq(B,2)
  minus(C,B)
  cmp A,C
  hs 1f
  ld(A,S,GcSkips)
  plus(A,A)
  plus(A,1)
  mask(A,GcSkipMax)
  st(A,S,GcSkips)
  st(A,S,GcSkip)
1:
  // The JS collector sets a new limit when too little is free below this one.
  imm(T,1)
  ld(B,SP,0)
  ld(C,S,GcLive)
  st(C,S,GcFull)
  ld(D,S,GcLimit)
  mov A,D
  shrq(A,2)
  minus(D,A)
  cmp C,D
  hi Lgc_ask
  plus(C,C)
  cmp C,E
  ls Lgc_hole
  invoke(Lgc_grow_young)
  jump Lgc_retry

// In: S = state record
// Out: D = size of the heap
// Clobbers: A, flags
Lgc_heap_size:
  ld(D,S,GcEnd)
  ld(A,S,GcBase)
  minus(D,A)
  ret

// Grow the heap by a step unless it has room for three quarters of what was live
// after the last full collection.
// In: S = state record
// Out: A = 0 if it did not grow
// Clobbers: C, D, flags
Lgc_grow_young:
  ld(C,S,GcFull)
  mov A,C
  shrq(A,2)
  minus(C,A)
  ld(A,S,GcFull)
  plus(C,A)
  ld(A,S,GcEnd)
  ld(D,S,GcBase)
  minus(A,D)
  cmp A,C
  lo Lgc_grow
  imm(A,0)
  ret
// Sizes of the heap are 4, 5, 6 or 7 times a power of two. A program that builds and
// drops structures of one size is then likely to have a heap that they just fit into,
// and each full collection comes when one is dead.
// In: S = state record
// Out: A = 0 if the heap is at its limit, or else it grew to the next size
// Clobbers: C, D, flags
Lgc_grow:
  ld(A,S,GcEnd)
  ld(C,S,GcBase)
  minus(A,C)
#ifdef __aarch64__
  clz D,A
  eor D,D,63
  minus(D,2)
  lsr A,A,D
  plus(A,1)
  lsl A,A,D
#else
  bsr D,A
  minus(D,2)
  shr A,cl
  plus(A,1)
  shl A,cl
#endif
  ld(D,S,GcLimit)
  cmp A,D
  ls 1f
  mov A,D
1:
  plus(A,C)
  ld(D,S,GcMarks)
  cmp A,D
  ls 1f
  mov A,D
1:
  ld(D,S,GcEnd)
  cmp A,D
  ls 1f
  st(A,S,GcEnd)
  ret
1:
  imm(A,0)
  ret

// Mark what the roots of the script, old objects with new references and newly marked
// objects refer to. Objects that are marked already are not visited.
// In: S = state record, R = instance that runs, D = end of its live operand stack
// Clobbers: A-H, T, flags
// Preserves: S, P, K, J, R
Lgc_mark:
  entry
  keep(D,P)
  keep(J,K)
  // Instances in a script can exchange references through calls and tables.
  // Scan each suspended stack and the active stack up to this allocation.
  ld(K,S,GcLive)
  imm(P,GcCapacity>>GcShift)
  ld(C,S,GcOld)
  imm(T,0)
  st(T,S,GcOld)
Lgc_old:
  cmp C,0
  eq 1f
  ld(A,C,-GcLink)
  bits(T,GcOldBit)
  st(T,C,-GcLink)
  imm(B,0)
  st32(b,C,GcOpen)
  mov T,C
  mov C,A
  jump Lgc_old
1:
  ld(G,S,GcBase)
  ld(H,S,GcMarks)
  ld(J,S,VmPrevious)
Lgc_roots:
  ld(D,J,VmNext)
  cmp J,R
  ne 1f
  ld(D,SP,16)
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
  // The last collection marked the older pinned objects.
  mov C,S
  plus(C,GcPinned)
Lgc_pin:
  ld(A,C,0)
  ld(B,S,GcOldPins)
  cmp A,B
  eq Lgc_mark_children
  mov D,C
  plus(D,8)
  invoke(Lgc_scan)
  ld(C,C,-GcPin)
  minus(C,GcPin)
  jump Lgc_pin
Lgc_mark_children:
  mask(T,-2)
  cmp T,0
  eq 1f
  mov C,T
  ld(T,C,-GcLink)
  ld(D,C,-GcSize)
  minus(D,GcOverhead)
  plus(C,16)
  plus(D,C)
  invoke(Lgc_scan)
  jump Lgc_mark_children
1:
  st(K,S,GcLive)
  invoke(Lgc_start_sweep)
  take(J,K)
  take(D,P)
  leave

// Scan [C,D) for objects. G is the heap base, H the map, P = GcCapacity >> GcShift.
// Prepend each newly marked object with references to T and add its size to K.
// Scratch A, B, C, E, F and flags.
Lgc_scan:
  cmp C,D
  hs 3f
1:
  ld(A,C,0)
  plus(C,8)
  // An unaligned address becomes a large number.
  mov B,A
  minus(B,G)
#ifdef __aarch64__
  ror B,B,GcShift
#else
  ror B,GcShift
#endif
  cmp B,P
  hs 2f
  byte(e,H,B)
  gc_if_unmarked E,F,2f
  mov F,E
  bits(F,GcMarked)
  put(f,H,B)
  gc_units F,E,A
  plus(B,H)
  plus(B,F)
  shlq(F,GcShift)
  plus(K,F)
  imm(F,GcLast)
  put(f,B,-1)
  mask(E,GcLeaf)
  cmp E,0
  ne 2f
  bits(T,GcOldBit)
  st(T,A,-GcLink)
  st32(e,A,GcOpen)
  mov T,A
2:
  cmp C,D
  lo 1b
3:
  ret

// Clear all marks before a full collection. The sweep must be complete.
// In: S = state record
// Clobbers: A, B, C, D, flags
Lgc_clear:
  imm(A,0)
  st(A,S,GcLive)
  st(A,S,GcOld)
  st(A,S,GcOldPins)
  st(A,S,GcYoung)
  imm(D,GcObjectBytes)
  ld(A,S,GcMarks)
  gc_map_end B,C
1:
  cmp A,B
  hs 2f
  ld(C,A,0)
  mask(C,D)
  st(C,A,0)
  plus(A,8)
  jump 1b
2:
  ret

// Free what is not marked: forget the window and the lists and start a sweep.
// In: S = state record
// Clobbers: A, E, F, flags
Lgc_start_sweep:
  imm(E,0)
  st(E,S,GcNext)
  st(E,S,GcStop)
  st(E,S,GcGiven)
  mov A,S
  plus(A,GcLists)
  imm(F,GcBins)
1:
  st(E,A,0)
  plus(A,8)
  minus(F,1)
  cmp F,0
  ne 1b
  ld(A,S,GcMarks)
  st(A,S,GcSweep)
  ld(A,S,GcPinned)
  st(A,S,GcOldPins)
  ret

// Sweep up to the end of the next free run. A run that reaches the cursor frees it.
// In: S = state record
// Out: F = run, C = its size, which is zero when the sweep is complete
// Clobbers: A, D, E, G, H, flags
// Preserves: B, T
Lgc_next_run:
  ld(A,S,GcSweep)
  cmp A,0
  eq 4f
  gc_map_end H,D
  imm(E,GcMarkedBytes)
  // Skip objects without a gap. The bytes after the ends of objects are compared with
  // the starts of objects. G = 128 if the byte before A is an end.
  imm(G,128)
1:
  cmp A,H
  hs 4f
  ld(D,A,0)
  mov C,D
  mask(C,E)
  mov F,D
  plus(F,D)
  mask(F,E)
  mov D,F
  shlq(D,8)
  bits(D,G)
  mov G,F
  shrq(G,56)
  plus(A,8)
  xorq(C,D)
  jz(C,1b)
  first_byte C
  plus(A,C)
  minus(A,8)
  cmp A,H
  hs 4f
  mov F,A
  // Clear the bytes of dead objects up to the next marked one.
2:
  ld(D,A,0)
  mov C,D
  mask(C,E)
  jnz(C,3f)
  st(C,A,0)
  plus(A,8)
  cmp A,H
  lo 2b
  ld(D,S,GcMap)
  minus(F,D)
  shlq(F,GcShift)
  st(F,S,GcCursor)
  jump 4f
3:
  mov G,C
  minus(G,1)
  xorq(G,C)
  shrq(G,8)
  bits(D,G)
  xorq(D,G)
  st(D,A,0)
  first_byte C
  plus(A,C)
  st(A,S,GcSweep)
  mov C,A
  minus(C,F)
  shlq(C,GcShift)
  ld(D,S,GcMap)
  minus(F,D)
  shlq(F,GcShift)
  ret
4:
  imm(C,0)
  st(C,S,GcSweep)
  ret

Lgc_retry:
  ld(B,SP,0)
  jump Lgc_hole
Lgc_use_run:
  // F = a run off the lists, C = its size
  mov A,F
  jump Lgc_carve
Lgc_find:
  mov C,B
  gc_bin
  mov G,C
  mov E,G
  shlq(E,3)
  plus(E,S)
  plus(E,GcLists)
  // Only a list of large chunks can hold some that are too small. A bounded
  // search keeps allocation fast when there are many.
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
Lgc_next_bin:
  plus(G,1)
  cmp G,GcBins
  hs Lgc_no_fit
  mov E,G
  shlq(E,3)
  plus(E,S)
  plus(E,GcLists)
  ld(F,E,0)
  cmp F,0
  ne Lgc_unlink
  jump Lgc_next_bin
Lgc_unlink:
  ld(C,F,-GcLink)
  st(C,E,0)
  mov A,F
  ld(C,A,-GcSize)
Lgc_carve:
  mov D,C
  minus(D,B)
  cmp D,GcOverhead
  lo Lgc_use_chunk
  mov F,A
  plus(F,B)
  st(D,F,-GcSize)
  // The rest becomes the window if it is larger.
  ld(C,S,GcStop)
  ld(E,S,GcNext)
  minus(C,E)
  cmp C,D
  hs 1f
  mov C,F
  plus(C,D)
  invoke(Lgc_open)
  jump 2f
1:
  invoke(Lgc_push)
2:
  mov C,B
Lgc_use_chunk:
  mov B,C
  jump Lgc_count
Lgc_no_fit:
  cmp T,0
  eq Lgc_collect
  cmp T,GcPartial
  eq Lgc_collect_all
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
  invoke(Lgc_grow)
  mov T,A
  ld(A,S,GcCursor)
  jnz(T,Lgc_extend)
  // Beyond the limit, double the heap.
  mov C,A
  plus(C,B)
  ld(E,S,GcEnd)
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
// The object A ends the used part at C.
Lgc_bump:
  cmp B,GcWindowMax
  hi 2f
  mov F,A
  plus(A,GcWindow)
  ld(C,S,GcEnd)
  cmp A,C
  hs 1f
  mov C,A
1:
  st(C,S,GcCursor)
  invoke(Lgc_open)
  jump Lgc_cut
2:
  st(C,S,GcCursor)
Lgc_count:
  ld(C,S,GcGiven)
  plus(C,B)
  st(C,S,GcGiven)
Lgc_store:
  st(B,A,-GcSize)
  shrq(B,GcShift)
  cmp B,GcUnits
  ls 1f
  imm(B,GcUnits)
1:
  imm(D,0)
  st(D,A,-GcLink)
  st(D,A,-GcWrapper)
  plus(SP,16)
  mov D,A
  shrq(D,GcShift)
  ld(C,S,GcMap)
  plus(D,C)
  take(S,J)
  take(C,E)
  bits(B,C)
  put(b,D,0)
  leave

// Remember the old object C, which gets new references, for the next collection.
// Compiled code does the same (Lemit_barrier). C can be from the heap of another realm.
// Clobbers: A, B, flags
Lgc_remember:
  ld(A,C,-GcLink)
  mask(A,GcOldBit)
  cmp A,0
  eq 1f
  ld(A,C,0)
  shrq(A,TypeBits)
  shlq(A,4)
  ld(A,A,GcOwner)
  ld(B,A,GcOld)
  st(B,C,-GcLink)
  st(C,A,GcOld)
  ld32(b,C,GcLength)
  st32(b,C,GcOpen)
1:
  ret

// Make the free chunk [F,C) the window.
// In: S = state record, F = first object, C = end
// Clobbers: C, E, F, flags
// Preserves: A, B, D, G, H, T
Lgc_open:
  entry
  keep(F,C)
  invoke(Lgc_close)
  cmp C,GcOverhead
  lo 1f
  invoke(Lgc_push)
1:
  take(F,C)
  st(F,S,GcNext)
  st(C,S,GcStop)
  minus(C,F)
  ld(E,S,GcGiven)
  plus(E,C)
  st(E,S,GcGiven)
  leave

// Turn what is left of the window into a free chunk on no list.
// In: S = state record
// Out: F = chunk, C = its size, which can be zero
// Clobbers: E, flags
// Preserves: A, B, D, G, H, T
Lgc_close:
  ld(F,S,GcNext)
  ld(C,S,GcStop)
  minus(C,F)
  imm(E,0)
  st(E,S,GcNext)
  st(E,S,GcStop)
  ld(E,S,GcGiven)
  minus(E,C)
  st(E,S,GcGiven)
  cmp C,0
  eq 1f
  st(C,F,-GcSize)
1:
  ret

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

// Prepare a mark by the JS collector, which is always full. arg0 = state record.
wasm_entry js_wasm_unmark
  enter_vm
  mov S,arg0
1:
  invoke(Lgc_next_run)
  cmp C,0
  ne 1b
  invoke(Lgc_clear)
  leave_vm

// Finish a mark by the JS collector. arg0 = state record.
wasm_entry js_wasm_sweep
  enter_vm
  mov S,arg0
  invoke(Lgc_start_sweep)
  // Collect again when the heap needs twice the live size.
  ld(A,S,GcLive)
  st(A,S,GcFull)
  plus(A,A)
  imm(B,GcMinLimit)
  cmp A,B
  hs 1f
  mov A,B
1:
  st(A,S,GcLimit)
  leave_vm

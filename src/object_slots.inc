// Array indexes of ordinary objects.
//
// An object keeps its layout or property list and can have slots beside it.
// NONEXT is then SLOTS_TAG | address of the slots | flag bits, and the slots
// hold the property index that NONEXT has otherwise (SLOTS_ASIDE). Load them
// with object_slots and the index with property_index.
//
//   ARR_LENGTH    slots in use, which can have holes
//   ARR_CAPACITY  slots that fit
//   ARR_ELEMENTS  address of the first slot, tagged values or ArrayHole
//   SLOTS_USED    slots without a hole
//   SLOTS_BASE    index of the first slot
//
// Code can read index I inline: if I - SLOTS_BASE is below ARR_LENGTH, unsigned,
// and the slot has no hole, it is the value. It can overwrite such a slot. A
// store to a hole or behind the last slot also needs an extensible object, no
// index in a prototype (Lslots_bare) and a new SLOTS_USED.
//
// All indexes of an object with slots are there, with the default attributes. No
// key of its layout or list is an index, but only the lack of slots proves that
// a layout or list has all own properties. Each index moves to the list if one
// is far from the rest or gets other attributes (Lslots_expand). A growing list
// tries the other way (Lslots_gather). Built-in objects and those of other
// realms have no slots. No cache may hold a key that starts with a digit, as a
// new slot changes neither the list nor the layout.

// In: B = raw key or symbol
// Out: D = index, negative for another key
// Clobbers: E, F, G, H, T
// Preserves: A, B, C, P, K, J, S, R
Lslots_name:
  imm(D,Tag)
  cmp B,D
  hs 1f
  byte(d,B,0)
  minus(D,48)
  cmp D,9
  hi 1f
  entry
  mov R,B
  imm(D,StrTag)
  bits(B,D)
  invoke(Larray_index)
  mov B,R
  leave
1:
  imm(D,-1)
  ret

// Write the key of a slot.
// In: A = index
// Out: A = raw text in a cell of its own
// Clobbers: B, C, D, E, T, x16, vector registers
// Preserves: F, G, H, P, K, J, S, R
Lslots_text:
  entry
  mov E,A
  shrq(E,31)
  jnz(E,1f)
  mov R,J
  mov B,A
  imm(C,10)
  invoke(Ltext_cell)
  mov J,C
  mov T,C
  invoke(Lwrite_int)
  imm(E,0)
  put(e,J,0)
  mov J,R
  mov A,T
  invoke(Ltext_seal)
  leave
1:
  // Lwrite_int takes the index as signed.
  keep(F,G)
  keep(H,T)
  invoke(Llength_number_value)
  invoke(Lpool_text)
  untag A
  take(H,T)
  take(F,G)
  leave

// In: C = raw object with slots, D = index
// Out: D = its slot, 0 if the object does not have the index
// Clobbers: E, F
// Preserves: A, B, C, G, H, T, P, K, J, S, R
Lslots_find:
  object_slots E,C,1f
  ld(F,E,SLOTS_BASE)
  minus(D,F)
  ld(F,E,ARR_LENGTH)
  cmp D,F
  hs 1f
  ld(E,E,ARR_ELEMENTS)
  shlq(D,3)
  plus(D,E)
  ld(E,D,0)
  tagged F,ArrayHole
  cmp E,F
  eq 1f
  ret
1:
  imm(D,0)
  ret

// Test if no prototype of an object has an index.
// In: C = raw object
// Out: EQ if so, NE if that is unknown
// Clobbers: E, F, G, H, T
// Preserves: A, B, C, D, P, K, J, S, R
Lslots_bare:
  root_proto F,T
  ld(E,C,PROTO)
  cmp E,F
  ne 1f
  ld(E,S,INDEXED_PROTO)
  cmp E,0
  ret
1:
  entry
6:
  cmp E,F
  eq 4f
  tagged T,1
  cmp E,T
  eq 5f
  imm(T,ObjTag)
  xorq(E,T)
  mov T,E
  minus(T,S)
  cmp T,SCRIPT_SIZE
  hs 5f
  object_slots G,E,1f
  cmp S,0
  leave
1:
  // A new index changes the list or the kind.
  ld(G,E,OBJ_HEAD)
  ld(H,E,OBJ_KIND)
  jz(H,2f)
  cmp G,0
  ne 5f
  mov G,H
  shrq(H,48)
  cmp H,SHAPE_KIND+1
  eq 3f
  cmp H,SHAPE_KIND
  ne 5f
2:
  jz(G,3f)
  ld(T,S,SLOTS_BARE)
  cmp G,T
  eq 3f
  keep(E,G)
  invoke(Lslots_free)
  take(E,G)
  ne 5f
  st(G,S,SLOTS_BARE)
3:
  ld(E,E,PROTO)
  jump 6b
4:
  ld(E,S,INDEXED_PROTO)
  cmp E,0
5:
  leave

// Search the keys of a prototype for one that starts with a digit.
// In: E = raw object with a list or a layout that is not a vector
// Out: EQ if there is none
// Clobbers: E, G, H, T
// Preserves: A, B, C, D, F, P, K, J, S, R
Lslots_free:
  ld(H,E,OBJ_KIND)
  jnz(H,3f)
1:
  ld(E,E,PROP_NEXT)
  cmp E,0
  eq 5f
  ld(G,E,PROP_KEY)
  imm(T,Tag)
  cmp G,T
  hs 1b
  byte(t,G,0)
  minus(T,48)
  cmp T,9
  hi 1b
2:
  cmp S,0
  ret
3:
  untag H
  ld(E,H,0)
#ifdef __aarch64__
  shape_keys H,E
#endif
  plus(E,H)
4:
  cmp H,E
  eq 5f
  plus(H,8)
  ld(G,H,0)
  imm(T,Tag)
  cmp G,T
  hs 4b
  byte(t,G,0)
  minus(T,48)
  cmp T,9
  hi 4b
  jump 2b
5:
  ret

// Give an object without own indexes an empty table.
// In: C = raw object that passed Lslots_plain and has no slots
// Clobbers: E, F, T
// Preserves: A, B, C, D, G, H, P, K, J, S, R
Lslots_new:
  entry
  keep(B,D)
  mov R,C
  ld(E,C,NONEXT)
  cmp E,0
  gev 1f
  invoke(Lprivate_spill)
1:
  imm(B,SLOTS_HEADER+SLOTS_FIRST*8)
  invoke(Lreserve)
  imm(E,0)
  st(E,C,ARR_LENGTH)
  st(E,C,SLOTS_USED)
  st(E,C,SLOTS_BASE)
  imm(E,SLOTS_FIRST)
  st(E,C,ARR_CAPACITY)
  mov E,C
  plus(E,SLOTS_HEADER)
  st(E,C,ARR_ELEMENTS)
  ld(E,R,NONEXT)
  mask(E,-8)
  invoke(Lslots_attach)
  mov C,R
  take(B,D)
  leave
// In: C = slots, E = property index or 0, R = raw object without slots
// Clobbers: E, F
Lslots_attach:
  st(E,C,SLOTS_ASIDE)
  ld(E,R,NONEXT)
  mask(E,7)
  bits(E,C)
  imm(F,SLOTS_TAG)
  bits(E,F)
  st(E,R,NONEXT)
  ret

// Write a slot. The caller has checked that the object is extensible.
// In: A = value, C = raw object with slots, D = index
// Out: D = 0, or -1 without a change if the index is too far from the rest
// Clobbers: E, F, G, H, T
// Preserves: A, B, C, P, K, J, S, R
Lslots_set:
  entry
  keep(B,C)
  mov R,D
  ld(C,C,NONEXT)
  untag C
  mask(C,-8)
  ld(F,C,SLOTS_USED)
  jnz(F,1f)
  // The first index selects the base.
  st(F,C,ARR_LENGTH)
  st(F,C,SLOTS_BASE)
  cmp D,SLOTS_FIRST
  lo 1f
  st(D,C,SLOTS_BASE)
1:
  ld(F,C,SLOTS_BASE)
  minus(D,F)
  ld(F,C,ARR_LENGTH)
  cmp D,F
  hs 2f
  ld(E,C,ARR_ELEMENTS)
  shlq(D,3)
  plus(D,E)
  ld(E,D,0)
  st(A,D,0)
  tagged F,ArrayHole
  cmp E,F
  ne 5f
  jump 4f
2:
  ld(F,C,ARR_CAPACITY)
  cmp D,F
  lo 3f
  mov D,R
  ld(F,C,SLOTS_USED)
  invoke(Lslots_fit)
  cmp D,0
  negv 6f
3:
  mov B,D
  invoke(Lslots_store)
4:
  ld(E,C,SLOTS_USED)
  plus(E,1)
  st(E,C,SLOTS_USED)
5:
  imm(D,0)
6:
  take(B,C)
  leave
Lslots_store:
  entry
  imm(R,0)
  jump Lstore_index

// Prepare slots for an index outside of their capacity. If the index is before
// the first one, leave room for more to come. If it is behind the last one, drop
// many holes at the start, as in a queue.
// In: C = slots, D = index, F = SLOTS_USED
// Out: D = its place, or -1 if it is too far from the rest
// Clobbers: E, F, G, H, T
// Preserves: A, B, C, P, K, J, S, R
#define FIT_VALUE  0
#define FIT_INDEX  16
#define FIT_BASE   24
#define FIT_START  32    // the first index that is present and the slots up to
#define FIT_COUNT  40    // the last one
#define FIT_FRAME  48
Lslots_fit:
  entry
  minus(SP,FIT_FRAME)
  st(A,SP,FIT_VALUE)
  st(B,SP,FIT_VALUE+8)
  st(D,SP,FIT_INDEX)
  mov R,C
  jz(F,9f)
  ld(E,C,ARR_ELEMENTS)
  tagged T,ArrayHole
  mov A,E
1:
  ld(H,A,0)
  plus(A,8)
  cmp H,T
  eq 1b
  minus(A,8)
  ld(B,C,ARR_LENGTH)
  shlq(B,3)
  plus(B,E)
2:
  minus(B,8)
  ld(H,B,0)
  cmp H,T
  eq 2b
  // A and B become the first and the last index.
  minus(A,E)
  shrq(A,3)
  minus(B,E)
  shrq(B,3)
  ld(G,C,SLOTS_BASE)
  plus(A,G)
  plus(B,G)
  st(A,SP,FIT_START)
  mov E,B
  minus(E,A)
  plus(E,1)
  st(E,SP,FIT_COUNT)
  // T = distance of the ends with the new index
  mov T,B
  cmp D,T
  lo 3f
  mov T,D
3:
  mov H,A
  cmp D,H
  hs 4f
  mov H,D
4:
  minus(T,H)
  shlq(F,3)
  plus(F,SLOTS_ROOM+8)
  cmp T,F
  hs 9f
  imm(F,DENSE_MAX)
  cmp T,F
  hs 9f
  cmp D,A
  hs 6f
  // H = new base
  mov F,T
  plus(F,SLOTS_FIRST)
  cmp F,H
  ls 5f
  mov F,H
5:
  minus(H,F)
  jump 7f
6:
  mov E,A
  minus(E,G)
  shlq(E,2)
  ld(F,C,ARR_CAPACITY)
  cmp E,F
  hs 7f
  mov H,G
  jump 8f
7:
  st(H,SP,FIT_BASE)
  invoke(Lslots_move)
  ld(H,SP,FIT_BASE)
8:
  ld(D,SP,FIT_INDEX)
  minus(D,H)
  jump 1f
9:
  imm(D,-1)
1:
  ld(A,SP,FIT_VALUE)
  ld(B,SP,FIT_VALUE+8)
  mov C,R
  plus(SP,FIT_FRAME)
  leave

// Give slots another base. Those of the caller's frame, above the saved
// registers here, say which.
// In: R = slots, A = first index, B = last index, D = the new one, H = base
// Clobbers: A-H, T
// Preserves: P, K, J, S, R
#define MOVE_FRAME 16    // return address and R
Lslots_move:
  entry
  // F = slots that the new range needs, G = their capacity
  mov F,B
  cmp D,F
  lo 1f
  mov F,D
1:
  minus(F,H)
  plus(F,1)
  minus(A,H)
  shlq(A,3)
  mov E,F
  shlq(E,2)
  ld(G,R,ARR_CAPACITY)
  mov T,G
  shlq(T,1)
  plus(T,G)
  cmp E,T
  hi 2f
  ld(C,R,ARR_ELEMENTS)
  jump 3f
2:
  mov G,F
  shrq(G,1)
  plus(G,F)
  plus(G,SLOTS_FIRST)
  mov B,G
  shlq(B,3)
  keep(A,G)
  invoke(Lreserve)
  take(A,G)
3:
  // A = offset of the first value, C = new vector, G = its capacity
  ld(B,SP,MOVE_FRAME+FIT_START)
  ld(D,R,SLOTS_BASE)
  minus(B,D)
  shlq(B,3)
  ld(D,R,ARR_ELEMENTS)
  plus(B,D)
  ld(D,SP,MOVE_FRAME+FIT_COUNT)
  keep(C,D)
  keep(A,G)
  plus(A,C)
  mov C,D
  shlq(C,3)
  system(memmove)
  take(A,G)
  take(C,D)
  // Fill what is before the values, and after them in the same vector.
  tagged T,ArrayHole
  mov E,A
  plus(E,C)
  mov F,C
4:
  cmp F,E
  hs 5f
  st(T,F,0)
  plus(F,8)
  jump 4b
5:
  shrq(A,3)
  plus(D,A)
  ld(E,R,ARR_ELEMENTS)
  cmp E,C
  ne 7f
  ld(F,R,ARR_LENGTH)
  shlq(F,3)
  plus(F,E)
  mov A,D
  shlq(A,3)
  plus(A,E)
6:
  cmp A,F
  hs 7f
  st(T,A,0)
  plus(A,8)
  jump 6b
7:
  st(C,R,ARR_ELEMENTS)
  st(D,R,ARR_LENGTH)
  st(G,R,ARR_CAPACITY)
  ld(H,SP,MOVE_FRAME+FIT_BASE)
  st(H,R,SLOTS_BASE)
  leave

// Define an index with the default attributes in the slots of an object.
// In: A = value, C = raw extensible object, D = index
// Out: D = 0, or -1 if the index must become a descriptor
// Clobbers: E, F, G, H, T
// Preserves: A, B, C, P, K, J, S, R
Lslots_put:
  entry
  mov R,D
  object_slots E,C,1f
  invoke(Lslots_set)
  jz(D,9f)
  invoke(Lslots_expand)
  jump 8f
1:
  // Accessors and attributes stay in descriptors beside the slots.
  ld(E,C,OBJ_KIND)
  if_attributes E,F,3f
  invoke(Lslots_plain)
  ne 8f
  ld(F,C,OBJ_HEAD)
  jnz(F,4f)
  ld(E,C,OBJ_KIND)
  jz(E,2f)
  mov F,E
  shrq(F,48)
  cmp F,SHAPE_KIND+1
  eq 2f
  jz(F,3f)
  // A layout without indexes stays.
  ld(F,S,SLOTS_BARE)
  cmp E,F
  eq 2f
  keep(E,E)
  mov E,C
  invoke(Lslots_free)
  take(E,F)
  ne 3f
  st(E,S,SLOTS_BARE)
2:
  cmp R,SLOTS_START
  hs 8f
  invoke(Lslots_new)
  jump 7f
3:
  invoke(Lslots_expand_layout)
  jump 6f
4:
  // The size of the hash index bounds how often this walks a long list.
  property_index E,C,5f
  ld(E,E,IX_BALANCE)
  mov F,E
  minus(F,1)
  mask(F,E)
  jnz(F,8f)
5:
  invoke(Lslots_expand_layout)
6:
  mov D,R
  invoke(Lslots_gather)
  object_slots E,C,8f
7:
  mov D,R
  invoke(Lslots_set)
  jz(D,9f)
  invoke(Lslots_expand)
8:
  imm(D,-1)
9:
  leave

// Test for a local object that can have slots.
// In: C = raw object
// Out: EQ if its properties are a list or a layout and it is not permanent
// Clobbers: E, F
// Preserves: A, B, C, D, G, H, T, P, K, J, S, R
Lslots_plain:
  mov E,C
  minus(E,S)
  cmp E,4096
  lo 1f
  cmp E,SCRIPT_SIZE
  hs 1f
  ld(E,C,OBJ_KIND)
  jz(E,2f)
  mov F,E
  shrq(F,48)
  minus(F,SHAPE_KIND)
  cmp F,OUTLINE_KIND-SHAPE_KIND
  ls 2f
  minus(E,INLINE_BASE)
  cmp E,INLINE_BYTES
  ls 2f
1:
  cmp S,0
  ret
2:
  cmp S,S
  ret

// Give an object with a layout descriptors.
// In: C = raw object that passed Lslots_plain
// Clobbers: D, E, F, T
// Preserves: A, B, C, G, H, P, K, J, S, R
Lslots_expand_layout:
  ld(E,C,OBJ_KIND)
  jz(E,2f)
  mov F,E
  shrq(F,48)
  jz(F,1f)
  cmp F,SHAPE_KIND+1
  ne Lshape_expand
  imm(E,0)
  st(E,C,OBJ_KIND)
2:
  ret
1:
  mov D,E
  minus(D,INLINE_BASE)
  jump Linline_expand

// Find an index in a descriptor list without a string for it.
// In: C = raw object of kind zero that is not permanent, D = index
// Out: D = its descriptor, or 0
// Clobbers: E, F, G, H, T
// Preserves: A, B, C, P, K, J, S, R
Lslots_listed:
  entry
  keep(A,B)
  keep(J,C)
  imm(E,0x100000000)
  mov B,D
  imm(D,0)
  cmp B,E
  hs 1f
  minus(SP,32)
  // Lwrite_int takes the index as signed.
  mov J,SP
  mov R,B
  shrq(R,31)
  jnz(R,2f)
  invoke(Lwrite_int)
  imm(E,0)
  put(e,J,0)
  ld(C,SP,40)
  mov B,SP
  invoke(Lscan_plain)
  jump 3f
2:
  mov A,B
  invoke(Llength_number_value)
  invoke(Lpool_text)
  mov B,A
  untag B
  ld(C,SP,40)
  invoke(Lscan_plain)
3:
  plus(SP,32)
1:
  take(J,C)
  take(A,B)
  leave

// Move the indexes of a descriptor list to slots, unless one is far from the
// rest or does not have the default attributes. Then nothing changes.
// In: C = raw object of kind zero without slots, D = an index to make room
//     for, or -1 if a list without indexes stays as it is
// Out: the object has slots if they fit
// Clobbers: D, E, F, G, H, T
// Preserves: A, B, C, P, K, J, S, R
#define GATHER_VALUE  0
#define GATHER_COUNT  16  // indexes
#define GATHER_LOW    24  // the least and the greatest one
#define GATHER_HIGH   32
#define GATHER_LIMIT  40  // their greatest distance if all keys are indexes
#define GATHER_FRAME  48
Lslots_gather:
  entry
  minus(SP,GATHER_FRAME)
  st(A,SP,GATHER_VALUE)
  st(B,SP,GATHER_VALUE+8)
  mov R,C
  imm(E,1)
  mov F,D
  cmp D,0
  gev 1f
  imm(D,0)
  imm(E,0)
  imm(F,0x100000000)
1:
  st(E,SP,GATHER_COUNT)
  st(F,SP,GATHER_LOW)
  st(D,SP,GATHER_HIGH)
  imm(E,DENSE_MAX)
  property_index F,C,1f
  ld(F,F,IX_BALANCE)
  shlq(F,3)
  plus(F,SLOTS_ROOM+8)
  cmp F,E
  hs 1f
  mov E,F
1:
  st(E,SP,GATHER_LIMIT)
  ld(A,R,OBJ_HEAD)
  jump 3f
2:
  ld(B,A,PROP_KEY)
  ld(A,A,PROP_NEXT)
  invoke(Lslots_name)
  cmp D,0
  negv 3f
  ld(E,SP,GATHER_COUNT)
  plus(E,1)
  st(E,SP,GATHER_COUNT)
  ld(E,SP,GATHER_LOW)
  ld(F,SP,GATHER_HIGH)
  cmp D,E
  hs 1f
  mov E,D
  st(E,SP,GATHER_LOW)
1:
  cmp D,F
  ls 1f
  mov F,D
  st(F,SP,GATHER_HIGH)
1:
  minus(F,E)
  ld(E,SP,GATHER_LIMIT)
  cmp F,E
  hs Lslots_keep
3:
  jnz(A,2b)
  ld(A,SP,GATHER_COUNT)
  jz(A,Lslots_keep)
  shlq(A,3)
  plus(A,SLOTS_ROOM)
  ld(B,SP,GATHER_HIGH)
  ld(D,SP,GATHER_LOW)
  mov F,B
  minus(F,D)
  cmp F,A
  hs Lslots_keep
  imm(A,DENSE_MAX)
  cmp F,A
  hs Lslots_keep
  // Start at zero if at most half of the slots are holes for that.
  plus(F,SLOTS_FIRST)
  cmp D,F
  hi 1f
  imm(D,0)
1:
  mov G,D
  minus(B,D)
  plus(B,1)
  mov H,B
  cmp B,SLOTS_FIRST
  hs 1f
  imm(B,SLOTS_FIRST)
1:
  // G = base, H = length, T = capacity
  mov T,B
  shlq(B,3)
  plus(B,SLOTS_HEADER)
  keep(G,H)
  keep(T,B)
  invoke(Lreserve)
  take(T,B)
  take(G,H)
  st(G,C,SLOTS_BASE)
  st(H,C,ARR_LENGTH)
  st(T,C,ARR_CAPACITY)
  mov D,C
  plus(D,SLOTS_HEADER)
  st(D,C,ARR_ELEMENTS)
  tagged F,ArrayHole
1:
  st(F,D,0)
  plus(D,8)
  minus(T,1)
  jnz(T,1b)
  st(T,C,SLOTS_USED)
  // Check every index before the list changes.
  ld(A,R,OBJ_HEAD)
  jump 3f
2:
  ld(B,A,PROP_KEY)
  invoke(Lslots_name)
  mov B,A
  ld(A,A,PROP_NEXT)
  cmp D,0
  negv 3f
  ld(E,B,PROP_FLAGS)
  cmp E,WRITABLE+ENUMERABLE+CONFIG
  ne Lslots_keep
  ld(E,C,SLOTS_BASE)
  minus(D,E)
  ld(E,C,ARR_ELEMENTS)
  shlq(D,3)
  plus(D,E)
  ld(E,B,PROP_VALUE)
  st(E,D,0)
  ld(E,C,SLOTS_USED)
  plus(E,1)
  st(E,C,SLOTS_USED)
3:
  jnz(A,2b)
  keep(C,C)
  mov C,R
  invoke(Lprivate_spill)
  take(C,E)
  // Unlink them, and what deletions left in the list. A = link to the next one
  mov A,R
4:
  ld(B,A,PROP_NEXT)
  jz(B,6f)
  keep(A,B)
  ld(B,B,PROP_KEY)
  invoke(Lslots_name)
  dead_key E,F
  cmp B,E
  take(A,B)
  eq 5f
  cmp D,0
  gev 5f
  mov A,B
  jump 4b
5:
  ld(B,B,PROP_NEXT)
  st(B,A,PROP_NEXT)
  jump 4b
6:
  // A property index holds descriptors that are gone.
  imm(E,0)
  invoke(Lslots_attach)
Lslots_keep:
  mov C,R
  ld(A,SP,GATHER_VALUE)
  ld(B,SP,GATHER_VALUE+8)
  plus(SP,GATHER_FRAME)
  leave

// Turn a layout and all slots into descriptors. The slots go last, so that a
// failed allocation loses nothing.
// In: C = raw object with slots
// Clobbers: D, E, F, T
// Preserves: A, B, C, G, H, P, K, J, S, R
Lslots_expand:
  entry
  keep(A,B)
  keep(G,H)
  keep(P,K)
  mov R,C
  invoke(Lslots_expand_layout)
  ld(P,R,NONEXT)
  untag P
  mask(P,-8)
  imm(K,0)
1:
  ld(A,P,ARR_LENGTH)
  cmp K,A
  hs 3f
  ld(A,P,ARR_ELEMENTS)
  mov B,K
  shlq(B,3)
  plus(A,B)
  ld(A,A,0)
  tagged B,ArrayHole
  cmp A,B
  eq 2f
  keep(A,A)
  ld(A,P,SLOTS_BASE)
  plus(A,K)
  invoke(Lslots_text)
  mov B,A
  take(A,C)
  mov C,R
  invoke(Lproperty_append)
2:
  plus(K,1)
  jump 1b
3:
  ld(A,R,NONEXT)
  mask(A,7)
  ld(B,P,SLOTS_ASIDE)
  bits(A,B)
  st(A,R,NONEXT)
  mov C,R
  take(P,K)
  take(G,H)
  take(A,B)
  leave

// List the names of an object with a layout and slots, indexes first.
// In: C = raw object, R = operation but OwnSymbols, open entry frame
// Out: A = new array, with the symbols last for DefineMany
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S
#define NAMES_OPERATION 24  // R of the caller, behind the array and J
Lslots_names:
  keep(P,K)
  keep(J,R)
  mov R,C
  imm(C,91)
  invoke(Lunary)
  keep(A,A)
  ld(P,R,NONEXT)
  untag P
  mask(P,-8)
  ld(D,R,OBJ_KIND)
  untag D
  ld(D,D,0)
  ld(E,P,SLOTS_USED)
  shlq(E,3)
  plus(D,E)
  plus(D,8)
  record_cell E,D
  // Keep the cell alive while the index strings are created.
  ld(B,SP,0)
  untag B
  st(E,B,ARR_ELEMENTS)
  mov K,E
  imm(J,0)
1:
  ld(A,P,ARR_LENGTH)
  cmp J,A
  hs 3f
  mov B,J
  shlq(B,3)
  ld(A,P,ARR_ELEMENTS)
  plus(A,B)
  ld(A,A,0)
  tagged B,ArrayHole
  cmp A,B
  eq 2f
  ld(A,P,SLOTS_BASE)
  plus(A,J)
  invoke(Lslots_text)
  imm(B,StrTag)
  bits(A,B)
  st(A,K,0)
  plus(K,8)
2:
  plus(J,1)
  jump 1b
3:
  ld(E,R,OBJ_KIND)
  untag E
  ld(D,E,0)
#ifdef __aarch64__
  shape_keys E,D
#endif
  imm(B,StrTag)
4:
  jz(D,5f)
  plus(E,8)
  minus(D,8)
  ld(A,E,0)
  if_hidden A,C,wc,42f
  bits(A,B)
41:
  st(A,K,0)
  plus(K,8)
  jump 4b
42:
  // Leave out private names, and symbols if the operation does not list them.
  if_private_key A,C,wc,4b
  ld(C,SP,NAMES_OPERATION)
  cmp C,DefineMany
  ne 4b
  ld(A,A,-SYMBOL_TEXT)
  jump 41b
5:
  take(A,B)
  mov B,A
  untag B
  ld(C,B,ARR_ELEMENTS)
  mov D,K
  minus(D,C)
  shrq(D,3)
  st(D,B,ARR_LENGTH)
  st(D,B,ARR_CAPACITY)
  take(J,R)
  take(P,K)
  cmp R,DefineMany
  ne Lreturn_value
  mov F,C
  mov H,D
  jump Lsort_keys

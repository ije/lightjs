// Flattening a string that grows between reads copies and decodes all of it
// each time. Keep its UTF-16 units in a cell with spare room instead and add
// only the new text. The cell is weak: VIEW_SOURCE and GROW_* refer to it.
#define GROWN_ROPE 0
#define GROWN_BASE 8
#define GROWN_DATA 16
#define GROWN_LIMIT 24
#define GROWN_FRAME 32

// The UTF-16 count of the string node that REG points to.
.macro node_units dst,node
  ld(\dst,\node,STR_COUNTS)
  shlq(\dst,3)
  shrq(\dst,35)
.endm

// Decode a rope that extends the last one read by index.
// In: A = tagged rope or view
// Out: A = units, or 0 if the caller should flatten the rope, B = count
// Clobbers: C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lgrown_units:
  entry
  minus(SP,GROWN_FRAME)
  st(A,SP,GROWN_ROPE)
  mov E,A
  ld(F,S,GROW_NODE)
  ld(G,S,GROW_LAST)
1:
  cmp E,F
  eq 3f
  rope_test E,D
  ne 9f
  mov C,E
  rope_node C
  ld(D,C,STR_DATA)
  jnz(D,2f)
  ld(D,C,STR_LEFT)
  mov E,D
  cmp D,0
  negv 1b
  jump 9f
2:
  cmp E,G
  ne 9f
3:
  st(E,SP,GROWN_BASE)
  invoke(Lgrown_room)
  jz(A,9f)
  ld(R,SP,GROWN_ROPE)
  // The count of each left side gives the place of the right one.
4:
  ld(A,SP,GROWN_BASE)
  cmp A,R
  eq 5f
  // A right child can share nodes with the left chain. Its flattening then
  // turned them into flat text or views.
  rope_test R,C
  ne 9f
  mov C,R
  rope_node C
  ld(A,C,STR_DATA)
  jnz(A,9f)
  ld(A,C,STR_LEFT)
  cmp A,0
  negv 41f
  jump 9f
41:
  ld(A,C,STR_RIGHT)
  invoke(Lflatten)
  untag A
  mov B,A
  mov D,R
  rope_node D
  node_units C,D
  ld(R,D,STR_LEFT)
  mov D,R
  rope_node D
  node_units H,D
  ld(A,SP,GROWN_DATA)
  shlq(C,1)
  plus(C,A)
  plus(C,4)
  shlq(H,1)
  plus(H,A)
  mov D,H
  invoke(Lstring_decode_bytes)
  jnz(A,4b)
9:
  // Expect the text to grow after this read.
  ld(A,SP,GROWN_ROPE)
  st(A,S,GROW_LAST)
  imm(A,0)
  jump 6f
5:
  ld(D,SP,GROWN_ROPE)
  ld(A,SP,GROWN_DATA)
  ld(C,SP,GROWN_LIMIT)
  st(D,S,GROW_NODE)
  st(A,S,GROW_DATA)
  st(C,S,GROW_LIMIT)
  mov C,D
  rope_node C
  node_units B,C
  st(D,S,VIEW_SOURCE)
  st(A,S,LENGTH_DATA)
  st(B,S,VIEW_UNITS)
6:
  plus(SP,GROWN_FRAME)
  leave

// Get text to search. A rope that grows between searches has units.
// In: A = tagged string
// Out: A = units and B = count, or A = 0 and B = flat string
// Clobbers: C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lsearch_units:
  entry
  mov R,A
  rope_test A,B
  ne 2f
  mov C,A
  rope_node C
  ld(D,C,STR_DATA)
  jnz(D,1f)
  ld(D,C,STR_LEFT)
  cmp D,0
  gev 1f
  invoke(Lgrown_units)
  jnz(A,3f)
1:
  mov A,R
  invoke(Lflatten)
  mov R,A
2:
  mov B,R
  imm(A,0)
3:
  leave

// Find room for the units of GROWN_ROPE behind those of GROWN_BASE.
// In: the frame of Lgrown_units with GROWN_ROPE and GROWN_BASE
// Out: A = 0 if there is none, GROWN_DATA, GROWN_LIMIT
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lgrown_room:
  mov T,SP
  entry
#ifndef __aarch64__
  plus(T,8)
#endif
  mov R,T
  ld(C,R,GROWN_ROPE)
  rope_node C
  node_units B,C
  shlq(B,1)
  plus(B,4)
  imm(E,0)
  ld(C,R,GROWN_BASE)
  ld(D,S,GROW_NODE)
  cmp C,D
  ne 1f
  ld(E,S,GROW_DATA)
  ld(D,S,GROW_LIMIT)
  mov C,E
  plus(C,B)
  cmp C,D
  hi 1f
  st(E,R,GROWN_DATA)
  st(D,R,GROWN_LIMIT)
  mov A,E
  leave
1:
  shlq(B,1)
  plus(B,7)
  mask(B,-8)
  imm(D,POOL_LIMIT)
  cmp B,D
  hi 9f
  // Allocation can clear GROW_DATA, but this frame keeps the old cell.
  keep(E,B)
  invoke(Lreserve)
  take(E,B)
  ld(D,S,POOL_MARK)
  cmp C,D
  hs 9f
  plus(B,C)
  st(C,R,GROWN_DATA)
  st(B,R,GROWN_LIMIT)
  ld(F,R,GROWN_BASE)
  rope_node F
  jz(E,3f)
  node_units A,F
  shlq(A,1)
  plus(A,C)
2:
  ld(D,E,0)
  st(D,C,0)
  plus(E,8)
  plus(C,8)
  cmp C,A
  lo 2b
  leave
3:
  mov H,C
  mov D,C
  mov C,B
  ld(B,F,STR_DATA)
  invoke(Lstring_decode_bytes)
  leave
9:
  imm(A,0)
  leave

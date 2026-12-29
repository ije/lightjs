Ldestructure_skip:
  ld(A,B,24)
  cmp A,2
  ne Ldestructure_next
  entry
  mov R,B
  ld(A,R,8)
  ld(B,R,16)
  invoke(Literation_call)
  mov B,A
  addr(A,Literation_done_key)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  invoke(Lis_truthy)
  jz(A,1f)
  imm(A,3)
  st(A,R,24)
1:
  imm(A,Tag)
  leave

// Cache completion. Later elements use undefined without advancing again.
Ldestructure_next:
  entry
  mov R,B
  ld(A,R,24)
  cmp A,3
  eq 1f
  invoke(Literation_next)
  cmp B,0
  ne 2f
  imm(A,3)
  st(A,R,24)
1:
  imm(A,Tag)
  imm(B,0)
2:
  leave

#define COLLECT_LONG 32

// Collect the remaining elements. A plain array is copied at once.
// In: B = record
// Out: A = new array
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Ldestructure_collect:
  entry
  mov R,B
  ld(A,R,24)
  jnz(A,9f)
  // A hole reads the prototypes.
  ld(A,S,INDEXED_PROTO)
  jnz(A,9f)
  ld(B,R,16)
  untag B
  ld(E,B,ARR_BACKING)
  jnz(E,9f)
  ld(D,B,ARR_LENGTH)
  cursor_index E,R
  cmp E,D
  hi 9f
  cursor_move R,D
  minus(D,E)
  ld(F,B,ARR_ELEMENTS)
  shlq(E,3)
  plus(F,E)
  mov C,D
  shlq(C,3)
  plus(C,ARR_HEADER)
  invoke(Lallocate_cell)
  st(D,C,ARR_LENGTH)
  st(D,C,ARR_CAPACITY)
  inline_elements E,C,D
  st(E,C,ARR_ELEMENTS)
  imm(G,0)
  st(G,C,ARR_BACKING)
  tag_array A,C
  tagged G,ArrayHole
  cmp D,COLLECT_LONG
  lo 6f
  // Copy a long array without holes with its kind of numbers.
  keep(A,C)
  mov B,F
  mov C,D
  mov D,G
  invoke(Lfind_word)
  mov D,C
  cmp A,D
  take(A,C)
  ne 6f
  ld(B,R,16)
  untag B
  ld(G,B,ARR_CAPACITY)
  imm(B,ELEMENT_KIND)
  mask(G,B)
  bits(G,D)
  st(G,C,ARR_CAPACITY)
  keep(A,A)
  mov A,E
  mov B,F
  mov C,D
  shlq(C,3)
  system(memcpy)
  take(A,B)
  jump 8f
6:
  jz(D,8f)
  ld(C,F,0)
  cmp C,G
  ne 7f
  imm(C,Tag)
7:
  array_value C
  st(C,E,0)
  plus(F,8)
  plus(E,8)
  minus(D,1)
  jump 6b
8:
  imm(B,3)
  st(B,R,24)
  leave
9:
  imm(C,91)
  invoke(Lunary)
1:
  keep(A,A)
  mov B,R
  invoke(Ldestructure_next)
  cmp B,0
  eq 2f
  take(B,C)
  imm(C,91)
  invoke(Lbinary)
  jump 1b
2:
  take(A,B)
  leave

Ldestructure_rest:
  entry
  mov R,B
  invoke(Lnew_fields)
  mov B,A
  ld(A,R,0)
  ld(D,R,8)
  imm(C,OwnSpread)
  invoke(Lcopy_own)
  leave

// Reserve one incoming argument slot per pattern. Bind its names only once
// all formal slots are known and the function prologue has been emitted.

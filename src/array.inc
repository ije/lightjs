// Append the values of an iterable to an array.
// In: A = iterable, B = tagged dense array, or undefined for a new one
// Out: A = the array
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lspread_append:
  entry
  mov R,B
  imm(D,Tag)
  cmp B,D
  ne 3f
  keep(A,A)
  imm(A,0)
  imm(C,91)
  invoke(Lunary)
  mov R,A
  take(A,B)
3:
  imm(D,0)
  keep(A,D)
  keep(D,D)
  mov B,SP
  invoke(Literation_open)
  mov B,SP
  mov C,R
  invoke(Literation_bulk)
  eq 2f
1:
  mov B,SP
  invoke(Literation_next)
  cmp B,0
  eq 2f
  mov B,R
  invoke(Larray_append)
  jump 1b
2:
  plus(SP,32)
  mov A,R
  leave

// Append all values of a dense array to another one at once.
// In: B = record from Literation_open, C = tagged target
// Out: EQ if the iteration is finished, NE if nothing was done
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Literation_bulk:
  ld(A,B,24)
  cmp A,0
  ne 9f
  entry
  keep(P,K)
  ld(P,B,16)
  untag P
  mov R,C
  untag R
  // Holes read the prototypes.
  ld(A,S,INDEXED_PROTO)
  cmp A,0
  ne 8f
  ld(K,P,ARR_LENGTH)
  ld(A,P,ARR_BACKING)
  cmp A,0
  ne 8f
  cmp K,0
  eq 8f
  ld(F,R,ARR_LENGTH)
  mov B,F
  plus(B,K)
  imm(A,DENSE_MAX)
  cmp B,A
  hi 8f
  array_widen R
  ld(F,R,ARR_LENGTH)
  mov B,F
  plus(B,K)
  minus(B,1)
  mov C,R
  ld(D,C,ARR_CAPACITY)
  mov G,D
  mask(G,-SEALED_FLAG)
  mask(D,SEALED_FLAG-1)
  ld(E,C,ARR_ELEMENTS)
  cmp B,D
  lo 1f
  invoke(Lgrow_elements)
1:
  plus(B,1)
  st(B,R,ARR_LENGTH)
  shlq(F,3)
  plus(E,F)
  ld(C,P,ARR_ELEMENTS)
  imm(H,Tag)
  tagged G,ArrayHole
2:
  ld(A,C,0)
  cmp A,H
  lo 4f
  cmp A,G
  ne 3f
  mov A,H
3:
  array_value A
4:
  st(A,E,0)
  plus(C,8)
  plus(E,8)
  minus(K,1)
  jnz(K,2b)
  cmp K,0
8:
  take(P,K)
  leave
9:
  ret

Lis_array:
  if_proxy A,B,C,Lproxy_array
  imm(B,ArrTag)
  cmp A,B
  lo Lreturn_false
  imm(B,ErrorTag)
  cmp A,B
  lo Lreturn_true
  mov B,S
  plus(B,ARRAY_PROTO)
  imm(C,ObjTag)
  bits(B,C)
  cmp A,B
  eq Lreturn_true
  jump Lreturn_false

// B is a number. D receives an exact array length or index.
.macro array_uint invalid
#ifdef __aarch64__
  fmov d0,B
  fcvtzu wd,d0
  ucvtf d1,wd
  fcmp d0,d1
  ne \invalid
#else
  movq xmm0,B
  cvttsd2si D,xmm0
  cvtsi2sd xmm1,D
  ucomisd xmm0,xmm1
  jp \invalid
  jne \invalid
  mov E,D
  shrq(E,32)
  cmp E,0
  ne \invalid
#endif
.endm

// D elements, allocated together with their array header.
.macro dense_array extra
  ld(C,S,HEAP)
  plus(C,7)
  mask(C,-8)
  st(C,S,HEAP)
  keep(D,F)
  array_bytes B,D
  .ifnb \extra
    plus(B,\extra)
  .endif
  reserve KIND_OBJECT
  take(D,F)
  inline_elements E,C,D
  st(D,C,ARR_LENGTH)
  st(D,C,ARR_CAPACITY)
  st(E,C,ARR_ELEMENTS)
  imm(H,0)
  st(H,C,ARR_BACKING)
.endm

#include "array_representation.inc"

// In: A, B = values
// Out: A = [A, B]
// Clobbers: B, C, D, E
// Preserves: F, G, H, T, P, K, J, S, R
Larray_pair:
  entry
  imm(C,ARR_HEADER+16)
  allocate KIND_OBJECT
  mov D,C
  plus(D,ARR_HEADER)
  st(D,C,ARR_ELEMENTS)
  st(A,D,0)
  st(B,D,8)
  imm(D,2)
  st(D,C,ARR_LENGTH)
  st(D,C,ARR_CAPACITY)
  imm(D,0)
  st(D,C,ARR_BACKING)
  tag_array A,C
  leave

// A is the innermost value, B the number of one-element arrays.
Larray_wrap:
  entry
  mov R,B
1:
  imm(C,ARR_HEADER+8)
  allocate KIND_OBJECT
  st(A,C,ARR_HEADER)
  imm(B,1)
  st(B,C,ARR_LENGTH)
  st(B,C,ARR_CAPACITY)
  mov D,C
  plus(D,ARR_HEADER)
  st(D,C,ARR_ELEMENTS)
  imm(B,0)
  st(B,C,ARR_BACKING)
  imm(A,ArrTag)
  bits(A,C)
  minus(R,1)
  jnz(R,1b)
  leave

// Copy an immutable literal payload, cloning each nested array in turn.
Larray_clone_tree:
  entry
  check_stack
  mov R,A
  ld(D,R,8)
  array_bytes C,D
  allocate KIND_OBJECT
  st(D,C,ARR_LENGTH)
  st(D,C,ARR_CAPACITY)
  inline_elements E,C,D
  st(E,C,ARR_ELEMENTS)
  imm(B,0)
  st(B,C,ARR_BACKING)
  plus(R,16)
1:
  jz(D,3f)
  ld(A,R,0)
  imm(B,ArrTag)
  cmp A,B
  lo 2f
  imm(B,ErrorTag)
  cmp A,B
  hs 2f
  keep(C,D)
  keep(E,E)
  untag A
  ld(B,A,0)
  indirect(B)
  take(E,B)
  take(C,D)
2:
  st(A,E,0)
  plus(R,8)
  plus(E,8)
  minus(D,1)
  jump 1b
3:
  imm(A,ArrTag)
  bits(A,C)
  leave

// F restores the caller's stack.
// In: A = count, B = arguments on the stack
// Out: A = tagged array
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S
// Frame: branch here with an entry frame open. The exit restores R.
Lmake_array:
  mov F,A
  shlq(F,4)
  plus(F,B)
  mov G,F
  mov D,A
  cmp R,ArrayCtor
  ne 1f
  cmp A,1
  ne 1f
  ld(B,B,0)
  imm(E,Tag)
  cmp B,E
  hs 1f
  array_uint Lthrow_array_length
Lmake_holes:
  imm(G,0)
  cmp D,DENSE_LIMIT
  lo 1f
  keep(D,F)
  imm(C,91)
  invoke(Lunary)
  keep(A,C)
  invoke(Larray_backing)
  untag C
  ld(D,SP,16)
  st(D,C,SPARSE_LENGTH)
  take(A,C)
  take(D,F)
  leave
1:
// In: D = length, G = 0 for holes or the end of the arguments
// Out, Preserves and Frame: as Lmake_array
Lmake_dense:
  dense_array
  tagged H,ArrayHole
#ifdef __aarch64__
  cbnz G,5f
  dup v0.2d,H
1:
  cmp D,8
  lo 2f
  stp q0,q0,[E],32
  stp q0,q0,[E],32
  sub D,D,8
  b 1b
5:
  cmp D,4
  lo 2f
  ldr x9,[G,-16]
  ldr x10,[G,-32]
  ldr x11,[G,-48]
  ldr x12,[G,-64]!
  stp x9,x10,[E],16
  stp x11,x12,[E],16
  sub D,D,4
  b 5b
#endif
2:
  cmp D,0
  eq 4f
  cmp G,0
  eq 3f
  minus(G,16)
  ld(H,G,0)
3:
  st(H,E,0)
  plus(E,8)
  minus(D,1)
  jump 2b
4:
  // E points behind the array, where an old cell can start. The collector
  // scans saved registers.
  imm(E,0)
  tag_array A,C
  leave

// Allocate named properties separately, only on the first write.
// Return the ordinary object in C, preserving A and B.
// In: C = tagged array
// Out: C = tagged object with its named properties
// Clobbers: D, E, F, G, H, T
// Preserves: A, B, P, K, J, S, R
Larray_backing:
  entry
  mov R,C
  untag R
  array_widen R
  ld(C,R,ARR_BACKING)
  cmp C,0
  ne 1f
  keep(A,B)
  mov A,R
  invoke(Lrealm_array_proto)
  keep(A,A)
  imm(B,SPARSE_SIZE)
  invoke(Lallocate_object)
  imm(D,0)
  st(D,C,SPARSE_LENGTH)
  st(D,C,SPARSE_COUNT)
  take(D,E)
  st(D,C,PROTO)
  st(A,R,ARR_BACKING)
  mov C,A
  take(A,B)
1:
  leave

Larray_index_rope:
  entry
  invoke(Lflatten_b)
  invoke(Larray_index)
  leave
// Preserve A and C. D is an index, -2 for length or -1 for another key.
// In: B = key, C = array
// Out: D = index, -2 for length, -1 for another key
// Clobbers: B, E, F, G, H, T
// Preserves: A, C, P, K, J, S, R
Larray_index:
  imm(D,Tag)
  cmp B,D
  hs 1f
  array_uint 8f
Larray_check_index:
  imm(E,0xffffffff)
  cmp D,E
  eq 8f
  ret
1:
  imm(D,ArrTag)
  cmp B,D
  lo 2f
  entry
  keep(A,C)
  mov A,B
  imm(B,2)
  invoke(Lto_primitive)
  mov B,A
  take(A,C)
  invoke(Larray_index)
  leave
2:
  imm(D,StrTag)
  cmp B,D
  hs 3f
  big_test B,D
  ne 8f
  entry
  keep(A,C)
  mov A,B
  invoke(Lto_text)
  imm(B,StrTag)
  bits(B,A)
  take(A,C)
  invoke(Larray_index)
  leave
3:
  if_rope B,Larray_index_rope
  mov E,B
  untag E
  byte(f,E,0)
  cmp F,108
  eq 6f
  cmp F,48
  ne 3f
  byte(f,E,1)
  cmp F,0
  ne 8f
  imm(D,0)
  ret
3:
  imm(D,0)
4:
  minus(F,48)
  cmp F,9
  hi 8f
  mov G,D
  shlq(G,3)
  shlq(D,1)
  plus(D,G)
  plus(D,F)
  mov G,D
  shrq(G,32)
  cmp G,0
  ne 8f
  plus(E,1)
  byte(f,E,0)
  cmp F,0
  ne 4b
  jump Larray_check_index
6:
  addr(G,Llength_name)
7:
  byte(f,E,0)
  byte(h,G,0)
  cmp F,H
  ne 8f
  plus(E,1)
  plus(G,1)
  cmp F,0
  ne 7b
  imm(D,-2)
  ret
8:
  imm(D,-1)
  ret

.macro array_element missing
  ld(E,C,ARR_LENGTH)
  cmp D,E
  hs \missing
  ld(E,C,ARR_ELEMENTS)
  shlq(D,3)
  plus(D,E)
  ld(E,D,0)
  tagged D,ArrayHole
  cmp E,D
  eq \missing
  array_value E
.endm

// Branch if raw array C may inherit numeric keys.
.macro inherits_indexes where
  ld(D,C,ARR_BACKING)
  ld(E,S,INDEXED_PROTO)
  bits(D,E)
  jnz(D,\where)
.endm

// A numeric key needs no property conversion on a dense hit.
Larray_number:
  mov C,D
  mov B,A
  array_uint Lindex_missing
  array_element 1f
  mov A,E
  leave
1:
  // A local array without a backing object inherits no numeric keys
  // until Array.prototype or Object.prototype gains one.
  inherits_indexes Lindex_missing
  jump Lreturn_undefined

// In: B = key, C = tagged array
// Out: A = 1 if own, else 0; then D = 1 for an element or 0 for length, E =
//   value
// Clobbers: B, C, F, G, H, T
// Preserves: P, K, J, S, R
Larray_own:
  entry
  invoke(Larray_index)
  imm(A,1)
  untag C
  cmp D,-2
  ne 3f
  array_length E,C,F
  jump 2f
3:
  array_element 1f
  imm(D,1)
  leave
1:
  imm(A,0)
2:
  imm(D,0)
  leave

// Dense elements inherited by ordinary objects need a descriptor for
// the property walk. Their values remain on the array.
Linherited_slot:
  imm(F,WRITABLE+ENUMERABLE+CONFIG)
  ld(G,C,ARR_CAPACITY)
  cmp D,0
  ne 1f
  imm(F,WRITABLE)
#ifdef __aarch64__
  ucvtf d0,E
#else
  cvtsi2sd xmm0,E
#endif
  fpout(E)
  mov H,G
  mask(H,LENGTH_LOCK)
  cmp H,0
  ne 2f
1:
  mask(G,FROZEN_FLAG)
  cmp G,0
  eq 3f
2:
  imm(F,0)
3:
Linherited_fields:
  record_cell D,PROP_SIZE,KIND_STORAGE
  st(E,D,PROP_VALUE)
  st(F,D,PROP_FLAGS)
  mov E,C
  ret

#include "array_storage.inc"

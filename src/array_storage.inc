// Array length, growth and sparse storage.

Larray_resize:
  ld(E,C,ARR_CAPACITY)
  mask(E,LENGTH_LOCK)
  cmp E,0
  ne Lset_denied
  invoke(Larray_length_value)
  ld(E,C,ARR_CAPACITY)
  mask(E,LENGTH_LOCK+FROZEN_FLAG)
  cmp E,0
  ne Lset_denied
  invoke(Lresize_array)
  leave

Larray_length_value:
  entry
  keep(A,C)
  imm(B,ArrTag)
  cmp A,B
  lo 2f
  // A length object is converted independently to uint32 and number.
  invoke(Lto_number)
  invoke(Lto_int32)
  shlq(A,32)
  shrq(A,32)
  mov R,A
  ld(A,SP,0)
2:
  invoke(Lto_number)
  mov B,A
  array_uint Lthrow_array_length
  take(A,C)
  imm(B,ArrTag)
  cmp A,B
  lo 2f
  cmp R,D
  ne Lthrow_array_length
2:
  leave

// In: C = untagged array, D = new length
// Out: D unchanged, or -1 if an element could not be deleted
// Clobbers: B, E, F, G, H, T, v0 on ARM64
// Preserves: A, C, P, K, J, S, R
Lresize_array:
  entry
  ld(B,C,ARR_LENGTH)
  ld(E,C,ARR_BACKING)
  cmp E,0
  eq 3f
  untag E
  ld(F,E,SPARSE_LENGTH)
  cmp F,B
  hi 1f
  // The dense part has outgrown the sparse one.
  imm(F,0)
  st(F,E,SPARSE_LENGTH)
  jump 3f
1:
  cmp D,F
  hs 4f
  keep(B,C)
  invoke(Ltrim_array)
  take(B,C)
  ld(E,C,ARR_BACKING)
  untag E
  ld(F,C,ARR_LENGTH)
  st(F,E,SPARSE_LENGTH)
  cmp F,B
  ls 2f
  st(B,C,ARR_LENGTH)
  leave
2:
  imm(F,0)
  st(F,E,SPARSE_LENGTH)
  jump 5f
3:
  cmp D,B
  hi 1f
  eq 2f
  ld(E,C,ARR_BACKING)
  cmp E,0
  eq 2f
  keep(B,C)
  invoke(Ltrim_array)
  take(B,C)
  jump 5f
2:
  st(D,C,ARR_LENGTH)
5:
  // The collector scans the whole element cell. Drop the values cut off,
  // except numbers and the immutable slots of a literal.
  ld(E,C,ARR_CAPACITY)
  imm(F,ELEMENT_KIND+SHARED_ELEMENTS)
  mask(E,F)
  cmp E,0
  ne 7f
  ld(E,C,ARR_ELEMENTS)
  ld(F,C,ARR_LENGTH)
  shlq(B,3)
  plus(B,E)
  shlq(F,3)
  plus(F,E)
  tagged H,ArrayHole
#ifdef __aarch64__
  dup v0.2d,H
6:
  add G,F,32
  cmp G,B
  hi 6f
  stp q0,q0,[F],32
  b 6b
#endif
6:
  cmp F,B
  hs 7f
  st(H,F,0)
  plus(F,8)
  jump 6b
7:
  leave
1:
  cmp D,SPARSE_MIN
  lo 3f
  keep(A,C)
  keep(D,D)
  invoke(Larray_backing)
  mov E,C
  untag E
  take(D,B)
  take(A,C)
4:
  st(D,E,SPARSE_LENGTH)
  leave
Larray_extend:
3:
  keep(A,C)
  mov B,D
  minus(B,1)
  imm(R,1)
  literal Tag+ArrayHole
  jump Lstore_index

// Far-apart elements use ordinary descriptors instead of filling the gap.
// The backing counts them and returns them to dense storage once they
// fill a sixteenth of the indexes past the dense part, or the dense part
// fills a sixteenth of all.
Lsparse_index:
  keep(A,D)
  keep(C,C)
  invoke(Larray_backing)
  ld(A,SP,24)
  invoke(Llength_number_value)
  mov B,A
  ld(A,SP,16)
  invoke(Lput_property)
  take(C,D)
  take(A,D)
  ld(E,C,ARR_BACKING)
  untag E
  ld(F,E,SPARSE_LENGTH)
  cmp D,F
  lo 1f
  plus(D,1)
  st(D,E,SPARSE_LENGTH)
  mov F,D
1:
  ld(G,E,SPARSE_COUNT)
  plus(G,1)
  st(G,E,SPARSE_COUNT)
  shlq(G,4)
  ld(D,C,ARR_LENGTH)
  plus(D,G)
  cmp D,F
  lo 1f
  keep(A,A)
  invoke(Larray_densify)
  take(A,B)
1:
  leave

// C is the array, E its backing and F the length. Plain index descriptors
// move into dense storage. Drop the backing once nothing else needs it.
Larray_densify:
  entry
  imm(D,DENSE_MAX)
  cmp F,D
  hs 9f
  ld(D,C,ARR_CAPACITY)
  mask(D,-SEALED_FLAG)
  cmp D,0
  ne 9f
  keep(C,E)
  keep(F,F)
  imm(R,0)
  mov G,E
1:
  ld(G,G,PROP_NEXT)
  cmp G,0
  eq 3f
  ld(B,G,PROP_KEY)
  invoke(Ldescriptor_rank)
  hs 1b
  ld(D,G,PROP_FLAGS)
  cmp D,WRITABLE+ENUMERABLE+CONFIG
  ne 8f
  plus(R,1)
  jump 1b
3:
  ld(C,SP,16)
  ld(E,SP,24)
  st(R,E,SPARSE_COUNT)
  mov D,R
  ld(B,C,ARR_LENGTH)
  plus(D,B)
  shlq(D,4)
  ld(F,SP,0)
  cmp D,F
  lo 8f
  mov D,F
  invoke(Larray_grow)
  ld(G,SP,24)
1:
  ld(H,G,PROP_NEXT)
  cmp H,0
  eq 3f
  ld(B,H,PROP_KEY)
  invoke(Ldescriptor_rank)
  hs 2f
  ld(C,SP,16)
  ld(D,C,ARR_ELEMENTS)
  shlq(A,3)
  plus(D,A)
  ld(A,H,PROP_VALUE)
  st(A,D,0)
  ld(A,H,PROP_NEXT)
  st(A,G,PROP_NEXT)
  dead_key A,D
  st(A,H,PROP_KEY)
  jump 1b
2:
  mov G,H
  jump 1b
3:
  ld(E,S,REALM_ROOT)
  imm(B,0)
  st(B,E,INDEX_OWNER)
  st(B,E,READ_OWNER)
  forget_members E,B,1
  // Named properties can keep the backing. No index is left in it.
  ld(E,SP,24)
  imm(B,0)
  st(B,E,SPARSE_LENGTH)
  st(B,E,SPARSE_COUNT)
  ld(B,E,OBJ_HEAD)
  cmp B,0
  ne 8f
  sealed_object B,E
  ne 8f
  ld(A,SP,16)
  invoke(Lrealm_array_proto)
  ld(E,SP,24)
  ld(B,E,PROTO)
  cmp A,B
  ne 8f
  ld(C,SP,16)
  imm(B,0)
  st(B,C,ARR_BACKING)
8:
  plus(SP,32)
9:
  leave
Larray_grow:
  entry
  jump Larray_extend

// A is the index named by descriptor key B, unless HS is set.
Ldescriptor_rank:
  imm(D,Tag)
  cmp B,D
  hs 1f
  entry
  imm(D,StrTag)
  bits(B,D)
  invoke(Lkey_rank)
  imm(D,0xffffffff)
  cmp A,D
  leave
1:
  ret

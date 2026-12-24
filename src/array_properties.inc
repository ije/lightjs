// A dense slot has default attributes. Move only the slots that need
// descriptors into the ordinary property list, leaving holes behind.
Lapply_array_descriptor:
  entry
  mov R,A
  invoke(Larray_index)
  cmp D,-2
  eq Ldefine_length
  keep(C,D)
  invoke(Larray_backing)
  invoke(Lfind_own)
  ld(E,SP,0)
  untag E
  ld(F,SP,8)
  cmp F,-1
  eq 2f
  ld(G,E,ARR_LENGTH)
  cmp F,G
  lo 1f
  // A sparse index below a locked length is an ordinary property.
  array_length G,E,H
  cmp F,G
  lo 2f
  ld(G,E,ARR_CAPACITY)
  mask(G,LENGTH_LOCK+FROZEN_FLAG)
  cmp G,0
  ne 4f
  jump 2f
1:
  ld(G,E,ARR_ELEMENTS)
  shlq(F,3)
  plus(G,F)
  tagged A,ArrayHole
  ld(F,G,0)
  cmp F,A
  eq 2f
  st(A,G,0)
  mov A,F
  ld(H,E,ARR_CAPACITY)
  invoke(Ladd_property)
  mov E,H
  mask(E,FROZEN_FLAG)
  cmp E,0
  eq 1f
  imm(E,ENUMERABLE)
  st(E,D,PROP_FLAGS)
  jump 2f
1:
  mask(H,SEALED_FLAG)
  cmp H,0
  eq 2f
  imm(E,WRITABLE+ENUMERABLE)
  st(E,D,PROP_FLAGS)
2:
  mov A,R
  invoke(Lapply_descriptor)
  take(C,D)
  cmp D,-1
  eq 3f
  tagged B,3
  cmp A,B
  ne 3f
  untag C
  array_length E,C,F
  cmp D,E
  lo 3f
  plus(D,1)
  invoke(Lresize_array)
  jump Lreturn_true
3:
  leave
4:
  plus(SP,16)
  jump Lreturn_false

Ldefine_length:
  untag C
  ld(D,R,DESC_PRESENT)
  mask(D,HAS_VALUE)
  cmp D,0
  eq 1f
  ld(A,R,DESC_VALUE)
  invoke(Larray_length_value)
1:
  ld(E,R,DESC_FLAGS)
  mov F,E
  mask(F,CONFIG+ENUMERABLE)
  cmp F,0
  ne Lreturn_false
  mov F,E
  mask(F,ACCESSOR)
  cmp F,0
  ne Lreturn_false
  ld(F,C,ARR_CAPACITY)
  mask(F,FROZEN_FLAG+LENGTH_LOCK)
  cmp F,0
  eq 2f
  mask(E,WRITABLE)
  cmp E,0
  ne Lreturn_false
  ld(E,R,DESC_PRESENT)
  mask(E,HAS_VALUE)
  cmp E,0
  eq Lreturn_true
  ld(E,C,ARR_LENGTH)
  cmp D,E
  ne Lreturn_false
  jump Lreturn_true
2:
  ld(E,R,DESC_PRESENT)
  mask(E,HAS_VALUE)
  cmp E,0
  eq 3f
  keep(C,R)
  invoke(Lresize_array)
  take(C,R)
3:
  ld(E,R,DESC_FLAGS)
  ld(F,R,DESC_PRESENT)
  xorq(E,F)
  mask(E,WRITABLE)
  cmp E,0
  eq 4f
  ld(E,C,ARR_CAPACITY)
  bits(E,LENGTH_LOCK)
  st(E,C,ARR_CAPACITY)
4:
  cmp D,-1
  eq Lreturn_false
  jump Lreturn_true

// Preserve the largest non-configurable index on a failed truncation.
// First find the cutoff, then unlink all descriptors above it.
Ltrim_array:
  entry
  mov R,D
  keep(A,C)
  ld(E,C,ARR_CAPACITY)
  mask(E,SEALED_FLAG)
  cmp E,0
  eq 2f
  ld(F,C,ARR_ELEMENTS)
  tagged H,ArrayHole
1:
  cmp B,D
  ls 2f
  mov E,B
  shlq(E,3)
  plus(E,F)
  ld(E,E,-8)
  cmp E,H
  ne 1f
  minus(B,1)
  jump 1b
1:
  mov D,B
2:
  ld(G,C,ARR_BACKING)
  cmp G,0
  eq 8f
  untag G
  keep(G,D)
  imm(F,0)
3:
  ld(H,G,PROP_NEXT)
  cmp H,0
  eq 7f
  ld(B,H,PROP_KEY)
  imm(E,Tag)
  cmp B,E
  hs 6f
  imm(E,StrTag)
  bits(B,E)
  keep(G,H)
  invoke(Lkey_rank)
  take(G,H)
  imm(E,0xffffffff)
  cmp A,E
  hs 6f
  ld(D,SP,8)
  cmp A,D
  lo 6f
  cmp F,0
  ne 5f
  ld(E,H,PROP_FLAGS)
  mask(E,CONFIG)
  cmp E,0
  ne 6f
  plus(A,1)
  st(A,SP,8)
  jump 6f
5:
  ld(E,S,REALM_ROOT)
  imm(B,0)
  st(B,E,INDEX_OWNER)
  st(B,E,READ_OWNER)
  forget_members E,B,1
  ld(E,H,PROP_NEXT)
  st(E,G,PROP_NEXT)
  dead_key E,B
  st(E,H,PROP_KEY)
  jump 3b
6:
  mov G,H
  jump 3b
7:
  ld(G,SP,0)
  cmp F,0
  ne 7f
  imm(F,1)
  jump 3b
7:
  take(G,D)
8:
  take(A,C)
  st(D,C,ARR_LENGTH)
  cmp R,D
  eq 9f
  imm(D,-1)
9:
  leave

// Dense writes continue straight to Lstore_index. A hole can instead name a
// descriptor on the receiver or a setter inherited from the prototype.
Larray_set_slow:
  ld(E,C,ARR_LENGTH)
  cmp D,E
  hs 1f
  ld(E,C,ARR_ELEMENTS)
  mov F,D
  shlq(F,3)
  plus(E,F)
  ld(E,E,0)
  tagged F,ArrayHole
  cmp E,F
  eq 1f
  ld(F,C,ARR_CAPACITY)
  mask(F,FROZEN_FLAG)
  cmp F,0
  ne Lset_denied
  jump Larray_set_dense
1:
  ld(E,C,ARR_BACKING)
  cmp E,0
  ne 2f
  ld(E,S,ARRAY_PROTO)
  cmp E,0
  ne 1f
  root_proto E,F
  jump 2f
1:
  mov E,S
  plus(E,ARRAY_PROTO)
  imm(F,ObjTag)
  bits(E,F)
2:
  keep(A,B)
  keep(C,D)
  mov C,E
  ld(G,S,HEAP)
  keep(G,G)
  invoke(Lfind_property)
  take(G,H)
  imm(F,ObjTag)
  cmp E,F
  hs 2f
  cmp D,0
  ne 1f
  // An index built in a full pool follows the key. Keep it.
  ld(F,S,HEAP)
  minus(F,G)
  cmp F,64
  hs 4f
  st(G,S,HEAP)
4:
  ld(F,E,OBJ_KIND)
  cmp F,TypedMarker
  eq 2f
  jump 3f
1:
  ld(F,D,PROP_FLAGS)
  mask(F,ACCESSOR+WRITABLE)
  cmp F,WRITABLE
  ne 2f
  cmp E,C
  ne 3f
  ld(F,SP,0)
  ld(F,F,ARR_BACKING)
  cmp F,0
  eq 3f
2:
  take(R,D)
  take(A,B)
  imm(E,ArrTag)
  bits(R,E)
  imm(E,ObjTag)
  bits(C,E)
  jump Lset_property_receiver
3:
  take(C,D)
  take(A,B)
  ld(E,C,ARR_BACKING)
  cmp E,0
  eq 4f
  untag E
  sealed_object E,E
  ne Lset_denied
4:
  ld(E,C,ARR_CAPACITY)
  mask(E,FROZEN_FLAG)
  cmp E,0
  ne Lset_denied
  ld(E,C,ARR_LENGTH)
  cmp D,E
  lo Larray_set_dense
  array_length E,C,F
  cmp D,E
  lo Larray_set_dense
  ld(E,C,ARR_CAPACITY)
  mask(E,LENGTH_LOCK)
  cmp E,0
  ne Lset_denied
  jump Larray_set_dense

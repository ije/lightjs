// Preserve absent elements during moves and throw on failed deletions.
Larray_write:
  array_method_number B
  ld(C,R,ARRAY_METHOD_OBJ)
  tagged D,ArrayHole
  cmp A,D
  ne Larray_set
  entry
  mov A,B
  mov B,C
  keep(A,B)
  imm(C,Delete)
  invoke(Lbinary)
  take(D,E)
  tagged B,2
  cmp A,B
  eq Lthrow_array_delete
  leave

Larray_set_length:
  array_method_number A
  ld(C,R,ARRAY_METHOD_OBJ)
  string_key Llength_name
Larray_set:
  entry
  imm(D,ErrorTag)
  cmp C,D
  lo 4f
  if_proxy C,D,E,5f
  // The indices of a typed array ignore its prototypes and extensibility.
  imm(D,Tag)
  cmp B,D
  hs 1f
  imm(D,ObjTag)
  cmp C,D
  lo 1f
  mov D,C
  untag D
  ld(D,D,OBJ_KIND)
  cmp D,TypedMarker
  eq 4f
1:
  keep(B,C)
  invoke(Lfind_property)
  cmp D,0
  eq 2f
  ld(F,D,24)
  mask(F,ACCESSOR+WRITABLE)
  cmp F,0
  eq Lthrow_array_write
  cmp F,ACCESSOR
  ne 1f
  ld(D,D,32)
  imm(E,Tag)
  cmp D,E
  eq Lthrow_array_write
  jump 3f
1:
  cmp C,E
  eq 3f
2:
  sealed_object D,C
  ne Lthrow_array_write
3:
  take(B,C)
4:
  keep(B,C)
  invoke(Lset_index_value)
  cmp D,-1
  eq Lthrow_array_write
  plus(SP,16)
  leave
5:
  mov E,A
  mov A,C
  mov G,C
  imm(C,RefSet)
  invoke(Lproxy_call)
  tagged B,3
  cmp A,B
  ne Lthrow_set_trap_name
  leave

Larray_push:
  ld(B,R,ARRAY_METHOD_N)
  plus(A,B)
  imm(C,0x1fffffffffffff)
  cmp A,C
  hi Lthrow_push_size
  st(A,R,ARRAY_METHOD_STOP)
1:
  ld(B,R,ARRAY_METHOD_LEN)
  ld(A,R,ARRAY_METHOD_STOP)
  cmp B,A
  eq 2f
  ld(D,R,ARRAY_METHOD_ARGS)
  minus(D,16)
  st(D,R,ARRAY_METHOD_ARGS)
  ld(A,D,0)
  mov C,B
  plus(C,1)
  st(C,R,ARRAY_METHOD_LEN)
  invoke(Larray_write)
  jump 1b
2:
  invoke(Larray_set_length)
  ld(A,R,ARRAY_METHOD_LEN)
  jump Larray_return_number

Larray_end:
  imm(B,Tag)
  cmp A,B
  ne Larray_relative
  ld(A,R,ARRAY_METHOD_LEN)
  ret

Larray_slice:
  ld(A,R,ARRAY_METHOD_X)
  invoke(Larray_relative)
  st(A,R,ARRAY_METHOD_I)
  ld(A,R,ARRAY_METHOD_Y)
  invoke(Larray_end)
  st(A,R,ARRAY_METHOD_STOP)
  ld(B,R,ARRAY_METHOD_I)
  cmp A,B
  hs 1f
  mov A,B
1:
  minus(A,B)
  invoke(Larray_species)
  jnz(A,Larray_out)
  ld(E,R,ARRAY_METHOD_VIEW)
  cmp E,0
  eq Larray_read_copy
  ld(A,R,ARRAY_METHOD_I)
  ld(B,R,ARRAY_METHOD_STOP)
  cmp A,B
  hs Larray_out
  byte(d,E,TYPED_BAD)
  cmp D,0
  ne Lthrow_array_detached
  ld(D,E,TYPED_COUNT)
  cmp D,B
  hs 1f
  st(D,R,ARRAY_METHOD_STOP)
  mov B,D
1:
  cmp A,B
  hs Larray_out
  ld(D,R,ARRAY_METHOD_OUT)
  untag D
  ld(F,D,TYPED_KIND)
  ld(G,E,TYPED_KIND)
  cmp F,G
  ne Larray_read_copy
  mov C,A
  mov A,B
  minus(A,C)
  imm(B,0)
  imm(F,1)
  invoke(Ltyped_move)
  jump Larray_out
Larray_copy_array:
  ld(A,R,ARRAY_METHOD_LEN)
  invoke(Larray_new)
  st(A,R,ARRAY_METHOD_OUT)
  ld(C,R,ARRAY_METHOD_ID)
  cmp C,ARRAY_METHOD_toReversed
  ne 1f
  ld(A,R,ARRAY_METHOD_LEN)
  minus(A,1)
  st(A,R,ARRAY_METHOD_I)
  imm(B,-1)
  st(B,R,ARRAY_METHOD_STEP)
  st(B,R,ARRAY_METHOD_STOP)
1:
  ld(A,R,ARRAY_METHOD_I)
  ld(B,R,ARRAY_METHOD_STEP)
  ld(D,R,ARRAY_METHOD_LEN)
  imm(F,0)
  invoke(Larray_copy_slots)
  jz(A,Larray_read_copy)
  ld(C,R,ARRAY_METHOD_ID)
  cmp C,ARRAY_METHOD_with
  ne Larray_out
  ld(A,R,ARRAY_METHOD_Y)
  ld(D,R,ARRAY_METHOD_POS)
  shlq(D,3)
  plus(D,G)
  st(A,D,0)
  jump Larray_out

// Copy elements of a plain array to slots of the result, which has enough of
// them. A hole becomes undefined.
// In: R = frame, A = first element, B = step, D = count, F = first slot
// Out: A = 0 if a read or write needs the general path, else G = slots
// Clobbers: B, C, D, E, F, H, T
// Preserves: P, K, J, S, R
Larray_copy_slots:
  entry
  ld(C,R,ARRAY_METHOD_OUT)
  untag C
  ld(E,C,ARR_BACKING)
  jnz(E,4f)
  ld(G,C,16)
  shlq(F,3)
  plus(F,G)
  ld(C,R,ARRAY_METHOD_OBJ)
  invoke(Larray_plain)
  ne 4f
  ld(E,C,ARR_LENGTH)
  ld(H,R,ARRAY_METHOD_LEN)
  cmp E,H
  lo 4f
  ld(E,C,16)
  shlq(A,3)
  plus(E,A)
  shlq(B,3)
  tagged H,ArrayHole
1:
  jz(D,3f)
  ld(A,E,0)
  cmp A,H
  ne 2f
  imm(A,Tag)
2:
  st(A,F,0)
  plus(E,B)
  plus(F,8)
  minus(D,1)
  jump 1b
3:
  imm(A,1)
  leave
4:
  imm(A,0)
  leave

Larray_read_copy:
  ld(A,R,ARRAY_METHOD_I)
  ld(B,R,ARRAY_METHOD_STOP)
  ld(C,R,ARRAY_METHOD_ID)
  cmp C,ARRAY_METHOD_slice
  ne 1f
  cmp A,B
  lo 4f
  ld(D,R,ARRAY_METHOD_VIEW)
  cmp D,0
  ne Larray_out
  invoke(Larray_finish_length)
  jump Larray_out
4:
  invoke(Larray_read)
  jump 3f
1:
  cmp A,B
  eq Larray_out
  cmp C,ARRAY_METHOD_with
  ne 2f
  ld(B,R,ARRAY_METHOD_POS)
  cmp A,B
  ne 2f
  ld(A,R,ARRAY_METHOD_Y)
  jump 3f
2:
  invoke(Larray_read)
  array_method_present
3:
  invoke(Larray_append_filled)
  ld(A,R,ARRAY_METHOD_I)
  ld(B,R,ARRAY_METHOD_STEP)
  plus(A,B)
  st(A,R,ARRAY_METHOD_I)
  jump Larray_read_copy

Larray_fill:
  ld(E,R,ARRAY_METHOD_VIEW)
  cmp E,0
  eq 1f
  ld(A,R,ARRAY_METHOD_X)
  invoke(Ltyped_value)
  st(A,R,ARRAY_METHOD_X)
1:
  ld(A,R,ARRAY_METHOD_Y)
  invoke(Larray_relative)
  st(A,R,ARRAY_METHOD_I)
  ld(A,R,ARRAY_METHOD_Z)
  invoke(Larray_end)
  ld(E,R,ARRAY_METHOD_VIEW)
  cmp E,0
  eq 2f
  byte(b,E,TYPED_BAD)
  cmp B,0
  ne Lthrow_array_detached
  ld(B,E,TYPED_COUNT)
  cmp A,B
  ls 2f
  mov A,B
2:
  st(A,R,ARRAY_METHOD_STOP)
  // Bounds are final. Store the first element, then double the filled
  // bytes with each copy.
  ld(D,R,ARRAY_METHOD_I)
  cmp D,A
  hs Larray_receiver
  invoke(Larray_storage)
  cmp H,0
  eq 1f
  ld(B,R,ARRAY_METHOD_STOP)
  cmp B,F
  hi 1f
  ld(A,R,ARRAY_METHOD_X)
  ld(C,R,ARRAY_METHOD_VIEW)
  cmp C,0
  eq 3f
  keep(G,H)
  invoke(Ltyped_write)
  take(G,H)
  jump 4f
3:
  mov T,D
  shlq(T,3)
  plus(T,H)
  st(A,T,0)
4:
  ld(D,R,ARRAY_METHOD_I)
  ld(B,R,ARRAY_METHOD_STOP)
  mov E,G
3:
  cmp G,1
  eq 4f
  shrq(G,1)
  shlq(D,1)
  shlq(B,1)
  jump 3b
4:
  plus(H,D)
  minus(B,D)
3:
  cmp E,B
  hs Larray_receiver
  mov C,B
  minus(C,E)
  cmp C,E
  ls 4f
  mov C,E
4:
  keep(B,E)
  keep(H,C)
  mov A,H
  plus(A,E)
  mov B,H
  system(memmove)
  take(H,C)
  take(B,E)
  plus(E,C)
  jump 3b
1:
  ld(B,R,ARRAY_METHOD_I)
  ld(C,R,ARRAY_METHOD_STOP)
  cmp B,C
  hs Larray_receiver
  mov C,B
  plus(C,1)
  st(C,R,ARRAY_METHOD_I)
  ld(A,R,ARRAY_METHOD_X)
  invoke(Larray_write)
  jump 1b

// Find storage that ignores accesses: H is the first element or zero,
// G the element size and F the element count.
Larray_storage:
  entry
  imm(G,8)
  imm(H,0)
  ld(E,R,ARRAY_METHOD_VIEW)
  cmp E,0
  eq 1f
  byte(f,E,TYPED_BAD)
  cmp F,0
  ne 2f
  typed_immutable E,F
  ne 2f
  ld(G,E,TYPED_KIND)
  addr(H,Ltyped_sizes)
  plus(H,G)
  minus(H,Float16View)
  byte(g,H,0)
  ld(H,E,TYPED_DATA)
  ld(F,E,TYPED_COUNT)
  leave
1:
  ld(C,R,ARRAY_METHOD_OBJ)
  invoke(Larray_plain)
  ne 2f
  ld(F,C,ARR_CAPACITY)
  mask(F,FROZEN_FLAG+LENGTH_LOCK+SEALED_FLAG)
  cmp F,0
  ne 2f
  ld(F,C,0)
  ld(H,C,16)
2:
  leave

Larray_reverse:
  // Swap storage in place when no access can be observed.
  invoke(Larray_storage)
  cmp H,0
  eq 6f
  ld(B,R,ARRAY_METHOD_LEN)
  mov T,G
3:
  cmp T,1
  eq 3f
  shrq(T,1)
  shlq(B,1)
  jump 3b
3:
  plus(B,H)
  minus(B,G)
3:
  cmp H,B
  hs Larray_receiver
  cmp G,8
  ne 4f
  ld(C,H,0)
  ld(D,B,0)
  st(D,H,0)
  st(C,B,0)
  jump 5f
4:
  mov F,G
7:
  minus(F,1)
  mov T,H
  plus(T,F)
  byte(c,T,0)
  mov E,B
  plus(E,F)
  byte(d,E,0)
  put(d,T,0)
  put(c,E,0)
  cmp F,0
  ne 7b
5:
  plus(H,G)
  minus(B,G)
  jump 3b
6:
  ld(A,R,ARRAY_METHOD_I)
  ld(B,R,ARRAY_METHOD_STOP)
  minus(B,1)
  cmp B,0
  negv Larray_receiver
  cmp A,B
  hs Larray_receiver
  st(B,R,ARRAY_METHOD_STOP)
  invoke(Larray_read)
  st(A,R,ARRAY_METHOD_ITEM)
  ld(A,R,ARRAY_METHOD_STOP)
  invoke(Larray_read)
  tagged B,ArrayHole
  cmp A,B
  ne 1f
  ld(C,R,ARRAY_METHOD_ITEM)
  cmp C,B
  eq 2f
1:
  ld(B,R,ARRAY_METHOD_I)
  invoke(Larray_write)
  ld(A,R,ARRAY_METHOD_ITEM)
  ld(B,R,ARRAY_METHOD_STOP)
  invoke(Larray_write)
2:
  ld(A,R,ARRAY_METHOD_I)
  plus(A,1)
  st(A,R,ARRAY_METHOD_I)
  jump 6b

Larray_copy:
  ld(A,R,ARRAY_METHOD_X)
  invoke(Larray_relative)
  st(A,R,ARRAY_METHOD_DEST)
  ld(A,R,ARRAY_METHOD_Y)
  invoke(Larray_relative)
  st(A,R,ARRAY_METHOD_SRC)
  ld(A,R,ARRAY_METHOD_Z)
  invoke(Larray_end)
  ld(B,R,ARRAY_METHOD_SRC)
  cmp A,B
  ls Larray_receiver
  minus(A,B)
  ld(B,R,ARRAY_METHOD_LEN)
  ld(C,R,ARRAY_METHOD_DEST)
  minus(B,C)
  cmp A,B
  ls 1f
  mov A,B
1:
  ld(E,R,ARRAY_METHOD_VIEW)
  cmp E,0
  eq 2f
  cmp A,0
  eq Larray_receiver
  byte(b,E,TYPED_BAD)
  cmp B,0
  ne Lthrow_array_detached
  ld(B,R,ARRAY_METHOD_DEST)
  ld(C,R,ARRAY_METHOD_SRC)
  ld(D,E,TYPED_COUNT)
  cmp B,D
  hs Larray_receiver
  cmp C,D
  hs Larray_receiver
  mov F,B
  cmp F,C
  hs 1f
  mov F,C
1:
  minus(D,F)
  cmp A,D
  ls 1f
  mov A,D
1:
  mov D,E
  imm(F,0)
  invoke(Ltyped_move)
  jump Larray_receiver
2:
  invoke(Larray_move)
  jump Larray_receiver

// Copy A positions between two ranges, in reverse when they overlap.
Larray_move:
  entry
  cmp A,0
  eq 5f
  st(A,R,ARRAY_METHOD_COUNT)
  ld(B,R,ARRAY_METHOD_DEST)
  ld(C,R,ARRAY_METHOD_SRC)
  // Recheck the live length after coercing the bounds.
  ld(D,R,ARRAY_METHOD_OBJ)
  imm(E,ArrTag)
  xorq(D,E)
  mov F,D
  minus(F,S)
  cmp F,SCRIPT_SIZE
  hs 8f
  ld(E,D,0)
  array_flags F,D
  imm(G,SEALED_FLAG)
  cmp F,G
  hs 8f
  ld(G,D,16)
  ld(H,D,24)
  ld(F,S,INDEXED_PROTO)
  ld(T,S,REALM_NEXT)
  bits(H,F)
  bits(H,T)
  jnz(H,8f)
  mov H,B
  cmp B,C
  hs 1f
  mov H,C
1:
  plus(H,A)
  cmp H,E
  hi 8f
  mov D,B
  shlq(D,3)
  plus(D,G)
  mov B,C
  shlq(B,3)
  plus(B,G)
  mov C,A
  shlq(C,3)
  mov A,D
  system(memmove)
  leave
8:
  imm(D,1)
  cmp B,C
  ls 1f
  ld(E,R,ARRAY_METHOD_ID)
  cmp E,ARRAY_METHOD_copyWithin
  ne 3f
  mov E,C
  plus(E,A)
  cmp B,E
  hs 1f
3:
  minus(A,1)
  plus(B,A)
  plus(C,A)
  st(B,R,ARRAY_METHOD_DEST)
  st(C,R,ARRAY_METHOD_SRC)
  imm(D,-1)
1:
  st(D,R,ARRAY_METHOD_STEP)
2:
  ld(A,R,ARRAY_METHOD_SRC)
  invoke(Larray_read)
  ld(B,R,ARRAY_METHOD_DEST)
  invoke(Larray_write)
  ld(D,R,ARRAY_METHOD_STEP)
  ld(B,R,ARRAY_METHOD_DEST)
  ld(C,R,ARRAY_METHOD_SRC)
  plus(B,D)
  plus(C,D)
  st(B,R,ARRAY_METHOD_DEST)
  st(C,R,ARRAY_METHOD_SRC)
  ld(A,R,ARRAY_METHOD_COUNT)
  minus(A,1)
  st(A,R,ARRAY_METHOD_COUNT)
  cmp A,0
  ne 2b
5:
  leave

Larray_splice:
  cmp C,ARRAY_METHOD_unshift
  eq 3f
  cmp C,ARRAY_METHOD_pop
  eq 1f
  cmp C,ARRAY_METHOD_shift
  ne 4f
1:
  cmp A,0
  ne 1f
  invoke(Larray_set_length)
  jump Larray_undefined
1:
  minus(A,1)
  st(A,R,ARRAY_METHOD_POS)
  cmp C,ARRAY_METHOD_pop
  eq 2f
  imm(A,0)
2:
  st(A,R,ARRAY_METHOD_START)
  invoke(Larray_read)
  array_method_present
  st(A,R,ARRAY_METHOD_OUT)
  imm(B,1)
  st(B,R,ARRAY_METHOD_COUNT)
  jump Larray_shift_tail
3:
  imm(A,0)
  st(A,R,ARRAY_METHOD_START)
  st(A,R,ARRAY_METHOD_COUNT)
  ld(B,R,ARRAY_METHOD_N)
  st(B,R,ARRAY_METHOD_EXTRA)
  jump Larray_check_size
4:
  ld(A,R,ARRAY_METHOD_X)
  invoke(Larray_relative)
  st(A,R,ARRAY_METHOD_START)
  ld(C,R,ARRAY_METHOD_N)
  cmp C,0
  ne 5f
  imm(B,0)
  jump 8f
5:
  cmp C,1
  ne 6f
  ld(B,R,ARRAY_METHOD_LEN)
  minus(B,A)
  jump 8f
6:
  minus(C,2)
  st(C,R,ARRAY_METHOD_EXTRA)
  ld(B,R,ARRAY_METHOD_ARGS)
  minus(B,32)
  st(B,R,ARRAY_METHOD_ARGS)
  ld(A,R,ARRAY_METHOD_Y)
  invoke(Larray_integer)
  ld(B,R,ARRAY_METHOD_LEN)
  ld(C,R,ARRAY_METHOD_START)
  minus(B,C)
  cmp A,0
  negv 7f
  cmp A,B
  hs 8f
  mov B,A
  jump 8f
7:
  imm(B,0)
8:
  st(B,R,ARRAY_METHOD_COUNT)
Larray_check_size:
  ld(A,R,ARRAY_METHOD_LEN)
  ld(B,R,ARRAY_METHOD_COUNT)
  ld(C,R,ARRAY_METHOD_EXTRA)
  minus(A,B)
  plus(A,C)
  imm(D,0x1fffffffffffff)
  cmp A,D
  hi Lthrow_array_size
  st(A,R,ARRAY_METHOD_POS)
  ld(D,R,ARRAY_METHOD_ID)
  cmp D,ARRAY_METHOD_unshift
  eq Larray_shift_tail
  cmp D,ARRAY_METHOD_toSpliced
  eq Larray_spliced
  ld(A,R,ARRAY_METHOD_COUNT)
  invoke(Larray_species)
  jnz(A,Larray_shift_tail)
1:
  ld(A,R,ARRAY_METHOD_I)
  ld(B,R,ARRAY_METHOD_COUNT)
  cmp A,B
  lo 2f
  invoke(Larray_finish_length)
  jump Larray_shift_tail
2:
  ld(B,R,ARRAY_METHOD_START)
  plus(A,B)
  invoke(Larray_read)
  invoke(Larray_append_filled)
  ld(A,R,ARRAY_METHOD_I)
  plus(A,1)
  st(A,R,ARRAY_METHOD_I)
  jump 1b
Larray_shift_tail:
  // Coercion and species lookup can change the receiver. Recheck its
  // length before moving a plain tail and writing all insertions at once.
  ld(A,R,ARRAY_METHOD_POS)
  imm(B,DENSE_MAX)
  cmp A,B
  hs 9f
  ld(C,R,ARRAY_METHOD_OBJ)
  imm(B,ArrTag)
  xorq(C,B)
  mov E,C
  minus(E,S)
  cmp E,SCRIPT_SIZE
  hs 9f
  ld(F,C,0)
  array_flags D,C
  // Elements of any kind can move. Only insertions need tagged slots.
  ld(G,R,ARRAY_METHOD_EXTRA)
  jnz(G,1f)
#ifdef __aarch64__
  and D,D,~ELEMENT_KIND
#else
  and D,~INT_ELEMENTS
#endif
1:
  imm(H,SEALED_FLAG)
  cmp D,H
  hs 9f
  cmp F,D
  hi 9f
  ld(E,C,16)
  ld(G,C,24)
  ld(H,S,INDEXED_PROTO)
  bits(G,H)
  jnz(G,9f)
  ld(T,R,ARRAY_METHOD_LEN)
  cmp T,F
  ne 9f
  // Take the first element off a longer array by moving its start. The next
  // growth copies the rest, which keeps queues linear.
  ld(T,R,ARRAY_METHOD_ID)
  cmp T,ARRAY_METHOD_shift
  ne 3f
  cmp F,16
  lo 3f
  imm(T,0)
  st(T,E,0)
  plus(E,8)
  st(E,C,ARR_ELEMENTS)
  ld(T,C,ARR_CAPACITY)
  minus(T,1)
  st(T,C,ARR_CAPACITY)
  st(A,C,ARR_LENGTH)
  jump Larray_out
3:
  cmp A,D
  ls 4f
  mov B,A
  minus(B,1)
  invoke(Lgrow_elements)
4:
  ld(H,R,ARRAY_METHOD_START)
  ld(T,R,ARRAY_METHOD_COUNT)
  ld(G,R,ARRAY_METHOD_EXTRA)
  cmp G,T
  eq 5f
  plus(T,H)
  minus(F,T)
  jz(F,5f)
  mov A,H
  plus(A,G)
  shlq(A,3)
  plus(A,E)
  mov B,T
  shlq(B,3)
  plus(B,E)
  mov C,F
  shlq(C,3)
  system(memmove)
  ld(C,R,ARRAY_METHOD_OBJ)
  untag C
  ld(E,C,16)
  ld(H,R,ARRAY_METHOD_START)
  ld(G,R,ARRAY_METHOD_EXTRA)
5:
  mov F,G
  shlq(H,3)
  plus(H,E)
  ld(D,R,ARRAY_METHOD_ARGS)
  array_method_widen C
  array_method_copy_args
  ld(A,R,ARRAY_METHOD_POS)
  ld(D,R,ARRAY_METHOD_LEN)
  st(A,C,0)
  cmp D,A
  ls 8f
  minus(D,A)
  mov H,A
  shlq(H,3)
  plus(H,E)
  tagged T,ArrayHole
7:
  st(T,H,0)
  plus(H,8)
  minus(D,1)
  jnz(D,7b)
8:
  ld(C,R,ARRAY_METHOD_ID)
  cmp C,ARRAY_METHOD_unshift
  eq Larray_return_number
  jump Larray_out
9:
  ld(A,R,ARRAY_METHOD_START)
  ld(B,R,ARRAY_METHOD_COUNT)
  ld(C,R,ARRAY_METHOD_EXTRA)
  cmp B,C
  eq 2f
  plus(B,A)
  plus(C,A)
  st(B,R,ARRAY_METHOD_SRC)
  st(C,R,ARRAY_METHOD_DEST)
  ld(A,R,ARRAY_METHOD_LEN)
  minus(A,B)
  invoke(Larray_move)
1:
  ld(B,R,ARRAY_METHOD_LEN)
  ld(C,R,ARRAY_METHOD_POS)
  cmp B,C
  ls 2f
  minus(B,1)
  st(B,R,ARRAY_METHOD_LEN)
  tagged A,ArrayHole
  invoke(Larray_write)
  jump 1b
2:
  ld(C,R,ARRAY_METHOD_EXTRA)
  cmp C,0
  eq 3f
  minus(C,1)
  st(C,R,ARRAY_METHOD_EXTRA)
  ld(D,R,ARRAY_METHOD_ARGS)
  minus(D,16)
  st(D,R,ARRAY_METHOD_ARGS)
  ld(A,D,0)
  ld(B,R,ARRAY_METHOD_START)
  mov C,B
  plus(C,1)
  st(C,R,ARRAY_METHOD_START)
  invoke(Larray_write)
  jump 2b
3:
  ld(A,R,ARRAY_METHOD_POS)
  invoke(Larray_set_length)
  ld(C,R,ARRAY_METHOD_ID)
  cmp C,ARRAY_METHOD_unshift
  ne Larray_out
  ld(A,R,ARRAY_METHOD_POS)
  jump Larray_return_number

Larray_spliced:
  imm(B,0xffffffff)
  cmp A,B
  hi Lthrow_array_length
  invoke(Larray_new)
  st(A,R,ARRAY_METHOD_OUT)
  // Copy the elements before and after the insertions of a plain array.
  imm(A,0)
  imm(B,1)
  ld(D,R,ARRAY_METHOD_START)
  imm(F,0)
  invoke(Larray_copy_slots)
  jz(A,1f)
  ld(F,R,ARRAY_METHOD_START)
  st(F,R,ARRAY_METHOD_I)
  st(F,R,ARRAY_METHOD_FILLED)
  ld(A,R,ARRAY_METHOD_COUNT)
  plus(A,F)
  ld(D,R,ARRAY_METHOD_LEN)
  minus(D,A)
  ld(B,R,ARRAY_METHOD_EXTRA)
  plus(F,B)
  st(F,R,ARRAY_METHOD_POS)
  imm(B,1)
  invoke(Larray_copy_slots)
1:
  ld(A,R,ARRAY_METHOD_I)
  ld(B,R,ARRAY_METHOD_POS)
  cmp A,B
  hs Larray_out
  ld(C,R,ARRAY_METHOD_START)
  cmp A,C
  lo 3f
  ld(B,R,ARRAY_METHOD_EXTRA)
  plus(C,B)
  cmp A,C
  hs 2f
  ld(D,R,ARRAY_METHOD_ARGS)
  minus(D,16)
  st(D,R,ARRAY_METHOD_ARGS)
  ld(A,D,0)
  jump 4f
2:
  minus(A,B)
  ld(B,R,ARRAY_METHOD_COUNT)
  plus(A,B)
3:
  invoke(Larray_read)
  array_method_present
4:
  invoke(Larray_append_filled)
  ld(A,R,ARRAY_METHOD_I)
  plus(A,1)
  st(A,R,ARRAY_METHOD_I)
  jump 1b

Larray_concat:
  imm(A,0)
  invoke(Larray_species)
  ld(A,R,ARRAY_METHOD_OBJ)
1:
  invoke(Larray_spread)
  ld(C,R,ARRAY_METHOD_N)
  cmp C,0
  ne 2f
  invoke(Larray_finish_length)
  jump Larray_out
2:
  minus(C,1)
  st(C,R,ARRAY_METHOD_N)
  ld(D,R,ARRAY_METHOD_ARGS)
  minus(D,16)
  st(D,R,ARRAY_METHOD_ARGS)
  ld(A,D,0)
  jump 1b

Larray_spread:
  entry
  imm(B,ArrTag)
  cmp A,B
  hs 1f
  invoke(Lcallable)
  eq 1f
  invoke(Larray_append_filled)
  leave
1:
  keep(A,A)
  mov B,A
  tagged A,IteratorSymbol+10
  imm(C,At)
  invoke(Lbinary)
  imm(B,Tag)
  cmp A,B
  ne 2f
  ld(A,SP,0)
  imm(C,ArrayIs)
  invoke(Lunary)
2:
  invoke(Lis_truthy)
  cmp A,0
  ne 3f
  take(A,B)
  invoke(Larray_append_filled)
  leave
3:
  ld(A,SP,0)
  invoke(Larray_length)
  ld(B,R,ARRAY_METHOD_FILLED)
  plus(B,A)
  imm(D,0x1fffffffffffff)
  cmp B,D
  hi Lthrow_array_size
  mov D,A
  // Without indexed prototypes or accessors, copy the dense part as a
  // block and visit only the indices a sparse source defines.
  st(D,SP,8)
  ld(C,R,ARRAY_METHOD_OUT)
  invoke(Larray_plain)
  ne 6f
  ld(F,R,ARRAY_METHOD_CUSTOM)
  cmp F,0
  ne 6f
  ld(C,SP,0)
  imm(E,ArrTag)
  xorq(C,E)
  mov F,C
  minus(F,S)
  cmp F,SCRIPT_SIZE
  hs 6f
  ld(E,C,24)
  cmp E,0
  eq 7f
  untag E
  ld(F,E,PROTO)
  mov G,S
  plus(G,ARRAY_PROTO)
  imm(H,ObjTag)
  bits(G,H)
  cmp F,G
  ne 6f
8:
  ld(E,E,0)
  cmp E,0
  eq 7f
  ld(F,E,24)
  mask(F,ACCESSOR)
  cmp F,0
  eq 8b
  jump 6f
7:
  ld(B,R,ARRAY_METHOD_FILLED)
  st(B,R,ARRAY_METHOD_POS)
  ld(D,C,0)
  plus(B,D)
  imm(E,DENSE_MAX)
  cmp B,E
  hs 6f
  cmp D,0
  eq 7f
  minus(B,1)
  ld(C,R,ARRAY_METHOD_OUT)
  imm(E,ArrTag)
  xorq(C,E)
  invoke(Larray_reserve)
  ld(C,SP,0)
  imm(E,ArrTag)
  xorq(C,E)
  array_widen C
  ld(B,C,16)
  ld(D,C,0)
  ld(A,R,ARRAY_METHOD_OUT)
  xorq(A,E)
  ld(A,A,16)
  ld(E,R,ARRAY_METHOD_POS)
  shlq(E,3)
  plus(A,E)
  mov C,D
  shlq(C,3)
  system(memmove)
7:
  ld(C,SP,0)
  imm(E,ArrTag)
  xorq(C,E)
  ld(C,C,24)
  cmp C,0
  eq 9f
8:
  untag C
  ld(C,C,0)
  cmp C,0
  eq 9f
  ld(B,C,8)
  imm(D,Tag)
  cmp B,D
  hs 8b
  imm(D,StrTag)
  bits(B,D)
  keep(C,C)
  invoke(Lkey_rank)
  take(C,D)
  ld(B,SP,8)
  cmp A,B
  hs 8b
  ld(B,R,ARRAY_METHOD_POS)
  plus(A,B)
  st(A,R,ARRAY_METHOD_FILLED)
  ld(A,C,16)
  keep(C,C)
  invoke(Larray_append_filled)
  take(C,D)
  jump 8b
9:
  ld(A,R,ARRAY_METHOD_POS)
  ld(B,SP,8)
  plus(A,B)
  st(A,R,ARRAY_METHOD_FILLED)
  jump 5f
6:
  ld(D,SP,8)
  imm(B,0)
4:
  cmp B,D
  hs 5f
  ld(C,SP,0)
  keep(B,D)
  mov A,B
  invoke(Larray_get)
  invoke(Larray_append_filled)
  take(B,D)
  plus(B,1)
  jump 4b
5:
  plus(SP,16)
  leave
Larray_reserve:
  entry
  tagged A,ArrayHole
  imm(R,0)
  jump Lstore_index

Larray_flat:
  ld(A,R,ARRAY_METHOD_X)
  imm(B,Tag)
  cmp A,B
  ne 1f
  imm(A,1)
  jump 2f
1:
  invoke(Larray_integer)
  cmp A,0
  negv 1f
  jump 2f
1:
  imm(A,0)
2:
  st(A,R,ARRAY_METHOD_AUX)
  imm(A,0)
  invoke(Larray_species)
3:
  ld(A,R,ARRAY_METHOD_I)
  ld(B,R,ARRAY_METHOD_LEN)
  cmp A,B
  hs Larray_out
  mov B,A
  plus(B,1)
  st(B,R,ARRAY_METHOD_I)
  invoke(Larray_read)
  tagged B,ArrayHole
  cmp A,B
  eq 3b
  ld(B,R,ARRAY_METHOD_AUX)
  invoke(Larray_flatten)
  jump 3b
Larray_flatten_one:
  imm(B,1)
  invoke(Larray_flatten)
  jump Larray_advance

// Flatten arrays up to depth B, skipping missing elements.
Larray_flatten:
  cmp B,0
  eq Larray_append_filled
  imm(C,ArrTag)
  cmp A,C
  lo Larray_append_filled
  entry
  check_stack
  minus(B,1)
  keep(A,B)
  imm(C,ArrayIs)
  invoke(Lunary)
  tagged B,3
  cmp A,B
  eq 1f
  take(A,B)
  invoke(Larray_append_filled)
  leave
1:
  ld(A,SP,0)
  invoke(Larray_length)
  mov D,A
  imm(B,0)
1:
  cmp B,D
  eq 3f
  ld(C,SP,0)
  keep(B,D)
  mov A,B
  invoke(Larray_get)
  tagged B,ArrayHole
  cmp A,B
  eq 4f
2:
  ld(B,SP,24)
  invoke(Larray_flatten)
4:
  take(B,D)
  plus(B,1)
  jump 1b
3:
  plus(SP,16)
  leave

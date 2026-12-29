  js_text Larray_comma,","
.p2align 2
Larray_to_string:
  mov B,A
  addr(A,Ljoin_key)
  imm(D,StrTag)
  bits(A,D)
  imm(C,At)
  invoke(Lbinary)
  invoke(Lcallable)
  eq 1f
  tagged A,NativeObjectText
1:
  ld(B,R,ARRAY_METHOD_OBJ)
  keep(A,B)
  mov B,SP
  imm(A,0)
  invoke(Ldispatch)
  jump Larray_done

Larray_string:
  imm(B,StrTag)
  xorq(B,A)
  mov C,B
  shrq(C,47)
  jnz(C,1f)
  mov A,B
  ret
1:
  entry
  imm(B,2)
  invoke(Lto_primitive)
  invoke(Lis_symbol)
  eq Lthrow_symbol_string
  invoke(Lpool_text)
  untag A
  leave

// Complete all coercions before copying any output bytes. Getters may allocate.
// An array that is already being joined gives an empty string. JOIN_ACTIVE
// links the frames of the running joins through ARRAY_METHOD_SRC.
Larray_join:
  ld(A,R,ARRAY_METHOD_X)
  imm(B,Tag)
  ld(C,R,ARRAY_METHOD_ID)
  cmp C,ARRAY_METHOD_locale
  ne 1f
  mov A,B
1:
  cmp A,B
  ne 1f
  addr(A,Larray_comma)
  jump 2f
1:
  invoke(Larray_string)
2:
  st(A,R,ARRAY_METHOD_AUX)
  ld(A,R,ARRAY_METHOD_LEN)
  jz(A,Larray_join_empty)
  ld(C,S,REALM_ROOT)
  ld(A,C,JOIN_ACTIVE)
  st(A,R,ARRAY_METHOD_SRC)
  ld(B,R,ARRAY_METHOD_OBJ)
1:
  jz(A,2f)
  ld(D,A,ARRAY_METHOD_OBJ)
  ld(A,A,ARRAY_METHOD_SRC)
  cmp D,B
  ne 1b
Larray_join_empty:
  addr(A,Lempty)
  imm(B,StrTag)
  bits(A,B)
  jump Larray_done
Larray_join_throw:
  ld(C,S,REALM_ROOT)
  ld(B,R,ARRAY_METHOD_SRC)
  st(B,C,JOIN_ACTIVE)
  jump Lraise
2:
  st(R,C,JOIN_ACTIVE)
  addr(A,Larray_join_throw)
  protect
  ld(C,R,ARRAY_METHOD_LEN)
  shlq(C,3)
  record_cell C,C,KIND_STORAGE
  st(C,R,ARRAY_METHOD_DEST)
3:
  ld(A,R,ARRAY_METHOD_I)
  ld(B,R,ARRAY_METHOD_LEN)
  cmp A,B
  hs 6f
  invoke(Larray_read)
  imm(B,Tag)
  mov C,A
  minus(C,B)
  cmp C,1
  ls 4f
  cmp C,ArrayHole
  eq 4f
  ld(B,R,ARRAY_METHOD_ID)
  cmp B,ARRAY_METHOD_locale
  ne 8f
  keep(A,A)
  mov B,A
  addr(A,Larray_locale_key)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  take(B,C)
  imm(C,Tag)
  cmp A,C
  ne 9f
  imm(C,ArrTag)
  cmp B,C
  hs Lthrow_callback
  mov A,B
  jump 8f
9:
  invoke(Lcallable)
  ne Lthrow_callback
  keep(A,B)
#ifndef LJS_NO_INTL
  ld(A,R,ARRAY_METHOD_X)
  keep(A,A)
  ld(A,R,ARRAY_METHOD_Y)
  keep(A,A)
  mov B,SP
  imm(A,2)
  invoke(Ldispatch)
  plus(SP,48)
#else
  // Only ECMA-402 passes the arguments on.
  mov B,SP
  imm(A,0)
  invoke(Ldispatch)
  plus(SP,16)
#endif
8:
  invoke(Larray_string)
  jump 5f
4:
  addr(A,Lempty)
5:
  ld(B,R,ARRAY_METHOD_I)
  mov C,B
  plus(B,1)
  st(B,R,ARRAY_METHOD_I)
  ld(D,R,ARRAY_METHOD_DEST)
  shlq(C,3)
  plus(D,C)
  st(A,D,0)
  jump 3b
6:
  take(B,C)
  st(B,S,HANDLER)
  ld(C,S,REALM_ROOT)
  ld(B,R,ARRAY_METHOD_SRC)
  st(B,C,JOIN_ACTIVE)
  ld(A,S,HEAP)
  mov B,A
  mov C,S
  plus(C,SCRIPT_SIZE)
  ld(D,R,ARRAY_METHOD_DEST)
  ld(E,R,ARRAY_METHOD_LEN)
7:
  ld(F,D,0)
  plus(D,8)
  invoke(Larray_copy_text)
  minus(E,1)
  cmp E,0
  eq 9f
  ld(F,R,ARRAY_METHOD_AUX)
  invoke(Larray_copy_text)
  jump 7b
9:
  cmp B,C
  hs Lthrow_limit
  imm(G,0)
  put(g,B,0)
  plus(B,1)
  st(B,S,HEAP)
  invoke(Lpool_string)
  imm(B,StrTag)
  bits(A,B)
  jump Larray_done
  js_text Larray_locale_key,"toLocaleString"
.p2align 2
// A is the start of the output, B the next byte and F the source text.
Larray_copy_text:
  byte(g,F,0)
  jz(G,1f)
  cmp G,237
  ne Larray_copy_bytes
  entry
  keep(A,D)
  keep(E,E)
  mov D,B
  mov B,A
  mov A,F
  invoke(Lstring_boundary)
  mov F,A
  mov B,D
  take(E,D)
  take(A,D)
  invoke(Larray_copy_bytes)
  leave
Larray_copy_bytes:
#ifdef __aarch64__
  copy_text F,B,G,1f
#endif
  byte(g,F,0)
  plus(F,1)
  cmp G,0
  eq 1f
  cmp B,C
  hs Lthrow_limit
  put(g,B,0)
  plus(B,1)
  jump Larray_copy_bytes
1:
  ret

// Take a snapshot, move the values that need a comparison to its front and
// sort them. Undefined values and then holes follow.
Larray_sort:
  cmp C,ARRAY_METHOD_toSorted
  ne 1f
  imm(B,0xffffffff)
  cmp A,B
  hi Lthrow_array_length
1:
  imm(B,DENSE_MAX)
  cmp A,B
  hi Lthrow_array_length
  // A typed array sorts its numbers without calls.
  ld(E,R,ARRAY_METHOD_VIEW)
  jz(E,1f)
  ld(B,R,ARRAY_METHOD_X)
  imm(C,Tag)
  cmp B,C
  ne 1f
  cmp A,2
  lo Larray_receiver
  jump Ltyped_sort
1:
  // A longer array can be mostly holes. Append what is present.
  cmp A,DENSE_LIMIT
  lo 1f
  imm(A,0)
1:
  invoke(Larray_new)
  st(A,R,ARRAY_METHOD_OUT)
  ld(C,R,ARRAY_METHOD_OBJ)
  invoke(Larray_plain)
  ne 2f
  ld(B,C,ARR_LENGTH)
  cmp B,DENSE_LIMIT
  lo 7f
2:
  ld(A,R,ARRAY_METHOD_I)
  ld(B,R,ARRAY_METHOD_LEN)
  cmp A,B
  hs 6f
  invoke(Larray_read)
  ld(B,R,ARRAY_METHOD_OUT)
  ld(C,R,ARRAY_METHOD_LEN)
  cmp C,DENSE_LIMIT
  lo 3f
  ld(C,R,ARRAY_METHOD_ID)
  cmp C,ARRAY_METHOD_sort
  eq 4f
  array_method_present
4:
  tagged C,ArrayHole
  cmp A,C
  eq 5f
  invoke(Larray_append)
  jump 5f
3:
  untag B
  ld(B,B,ARR_ELEMENTS)
  ld(C,R,ARRAY_METHOD_I)
  shlq(C,3)
  plus(B,C)
  st(A,B,0)
5:
  ld(B,R,ARRAY_METHOD_I)
  plus(B,1)
  st(B,R,ARRAY_METHOD_I)
  jump 2b
6:
  ld(C,R,ARRAY_METHOD_OUT)
  untag C
7:
  // E and D are the source and the end of the values, G counts undefined
  // values and H keeps the largest bits of a value.
  ld(E,C,ARR_ELEMENTS)
  ld(F,C,ARR_LENGTH)
  shlq(F,3)
  plus(F,E)
  ld(C,R,ARRAY_METHOD_OUT)
  untag C
  ld(D,C,ARR_ELEMENTS)
  st(D,R,ARRAY_METHOD_DEST)
  imm(G,0)
  imm(H,0)
  imm(B,Tag)
  tagged C,ArrayHole
  jump 3f
1:
  ld(A,E,0)
  plus(E,8)
  cmp A,C
  eq 4f
  cmp A,B
  eq 5f
  st(A,D,0)
  plus(D,8)
  cmp A,H
  ls 3f
  mov H,A
3:
  cmp E,F
  lo 1b
  jump 6f
4:
  ld(A,R,ARRAY_METHOD_ID)
  cmp A,ARRAY_METHOD_sort
  eq 3b
5:
  plus(G,1)
  jump 3b
6:
  ld(A,R,ARRAY_METHOD_DEST)
  minus(D,A)
  st(D,R,ARRAY_METHOD_AUX)
  st(G,R,SORT_UNDEFINED)
  cmp D,16
  lo Larray_sorted
  st(H,R,ARRAY_METHOD_ITEM)
  ld(A,R,ARRAY_METHOD_X)
  cmp A,B
  eq Larray_sort_text
#ifdef __aarch64__
  ld(C,R,ARRAY_METHOD_OUT)
  untag C
  ld(A,C,ARR_LENGTH)
  cmp A,DENSE_LIMIT
  hs Larray_sort_native
  imm(C,HOSTED_SORT)
  ld(D,R,ARRAY_METHOD_AUX)
  shrq(D,3)
  invoke(Lhosted_function)
  ne Larray_sort_native
  keep(E,A)
  ld(C,R,ARRAY_METHOD_OUT)
  untag C
  ld(A,C,ARR_LENGTH)
  invoke(Larray_new)
  mov E,A
  untag E
  ld(A,E,ARR_ELEMENTS)
  ld(B,R,ARRAY_METHOD_DEST)
  ld(C,R,ARRAY_METHOD_AUX)
  mov D,C
  shrq(D,3)
  st(D,E,ARR_LENGTH)
  ld(F,R,ARRAY_METHOD_OUT)
  untag F
  ld(G,F,ARR_LENGTH)
  st(G,R,ARRAY_METHOD_COUNT)
  st(D,F,ARR_LENGTH)
  st(E,R,ARRAY_METHOD_SRC)
  system(memcpy)
  take(E,A)
  imm(A,Tag)
  keep(E,A)
  ld(A,R,ARRAY_METHOD_X)
  keep(A,A)
  ld(A,R,ARRAY_METHOD_OUT)
  keep(A,A)
  ld(B,R,ARRAY_METHOD_SRC)
  tag_array A,B
  keep(A,A)
  mov B,SP
  imm(A,3)
  invoke(Ldispatch)
  mov SP,R
  st(A,R,ARRAY_METHOD_OUT)
  mov C,A
  untag C
  array_widen C
  ld(A,R,ARRAY_METHOD_COUNT)
  st(A,C,ARR_LENGTH)
  jump Larray_sorted
#endif

// Merge adjacent runs, taking the left on ties. Two runs that are in order
// or in reverse order are copied after one comparison. A pass without enough
// of them turns this test off.
Larray_sort_native:
  ld(A,R,ARRAY_METHOD_OUT)
  untag A
  ld(A,A,ARR_LENGTH)
  shlq(A,3)
  record_cell B,A,KIND_STORAGE
  st(B,R,ARRAY_METHOD_SRC)
  imm(A,0)
  st(A,R,SORT_TEST)
  imm(A,SORT_ORDERED)
  st(A,R,SORT_CHECK)
  imm(A,0)
  st(A,R,SORT_HITS)
  imm(B,8)
Larray_sort_pass:
  st(B,R,ARRAY_METHOD_COUNT)
  ld(A,R,ARRAY_METHOD_DEST)
  ld(C,R,ARRAY_METHOD_SRC)
  st(C,R,ARRAY_METHOD_POS)
  ld(D,R,ARRAY_METHOD_AUX)
  cmp B,D
  hs Larray_sort_end
Larray_sort_pair:
  ld(D,R,ARRAY_METHOD_DEST)
  ld(B,R,ARRAY_METHOD_AUX)
  plus(D,B)
  cmp A,D
  hs Larray_sort_swap
  st(A,R,ARRAY_METHOD_I)
  ld(B,R,ARRAY_METHOD_COUNT)
  plus(A,B)
  cmp A,D
  ls 1f
  mov A,D
1:
  st(A,R,ARRAY_METHOD_STOP)
  st(A,R,ARRAY_METHOD_START)
  plus(A,B)
  cmp A,D
  ls 2f
  mov A,D
2:
  st(A,R,ARRAY_METHOD_EXTRA)
  ld(E,R,SORT_CHECK)
  jz(E,Larray_sort_compare)
  ld(B,R,ARRAY_METHOD_STOP)
  cmp B,A
  hs Larray_sort_compare
  st(E,R,SORT_TEST)
  ld(C,B,0)
  ld(D,B,-8)
  cmp E,SORT_ORDERED
  mov E,A
  mov A,D
  eq Larray_sort_values
  ld(B,R,ARRAY_METHOD_I)
  ld(A,B,0)
  ld(C,E,-8)
  jump Larray_sort_values
Larray_sort_compare:
  ld(B,R,ARRAY_METHOD_I)
  ld(C,R,ARRAY_METHOD_STOP)
  cmp B,C
  lo 1f
  ld(A,R,ARRAY_METHOD_START)
  ld(D,R,ARRAY_METHOD_EXTRA)
  cmp A,D
  hs Larray_sort_pair
  jump Larray_sort_right
1:
  ld(C,R,ARRAY_METHOD_START)
  ld(D,R,ARRAY_METHOD_EXTRA)
  cmp C,D
  hs Larray_sort_left
  ld(A,B,0)
  ld(C,C,0)
Larray_sort_values:
  ld(B,R,ARRAY_METHOD_X)
  imm(D,Tag)
  keep(B,D)
  keep(A,A)
  keep(C,C)
  mov B,SP
  imm(A,2)
  invoke(Ldispatch)
  mov SP,R
  imm(B,Tag)
  cmp A,B
  lo 1f
  invoke(Lto_number)
1:
  imm(B,Inf)
  cmp A,B
  hi Larray_sort_left
  cmp A,0
  eq Larray_sort_left
Larray_sort_right:
  ld(B,R,SORT_TEST)
  jz(B,1f)
  imm(C,0)
  st(C,R,SORT_TEST)
  cmp B,SORT_REVERSED
  eq Larray_sort_reverse
  // The test was the whole comparison for two runs of one element.
  ld(B,R,ARRAY_METHOD_COUNT)
  cmp B,8
  ne Larray_sort_compare
1:
  ld(B,R,ARRAY_METHOD_START)
  ld(A,B,0)
  plus(B,8)
  st(B,R,ARRAY_METHOD_START)
  jump 1f
Larray_sort_left:
  ld(B,R,SORT_TEST)
  jnz(B,Larray_sort_tested)
  ld(B,R,ARRAY_METHOD_I)
  ld(A,B,0)
  plus(B,8)
  st(B,R,ARRAY_METHOD_I)
1:
  ld(C,R,ARRAY_METHOD_POS)
  st(A,C,0)
  plus(C,8)
  st(C,R,ARRAY_METHOD_POS)
  jump Larray_sort_compare
Larray_sort_tested:
  imm(C,0)
  st(C,R,SORT_TEST)
  cmp B,SORT_REVERSED
  eq Larray_sort_compare
  ld(B,R,ARRAY_METHOD_I)
  jump 1f
Larray_sort_reverse:
  ld(A,R,ARRAY_METHOD_POS)
  ld(B,R,ARRAY_METHOD_STOP)
  ld(C,R,ARRAY_METHOD_EXTRA)
  minus(C,B)
  mov D,A
  plus(D,C)
  st(D,R,ARRAY_METHOD_POS)
  system(memcpy)
  ld(B,R,ARRAY_METHOD_I)
  ld(C,R,ARRAY_METHOD_STOP)
  jump 2f
1:
  ld(C,R,ARRAY_METHOD_EXTRA)
2:
  ld(A,R,ARRAY_METHOD_POS)
  minus(C,B)
  mov D,A
  plus(D,C)
  st(D,R,ARRAY_METHOD_POS)
  system(memcpy)
  ld(B,R,SORT_HITS)
  plus(B,1)
  st(B,R,SORT_HITS)
  ld(A,R,ARRAY_METHOD_EXTRA)
  jump Larray_sort_pair
Larray_sort_swap:
  ld(B,R,ARRAY_METHOD_DEST)
  ld(C,R,ARRAY_METHOD_SRC)
  st(C,R,ARRAY_METHOD_DEST)
  st(B,R,ARRAY_METHOD_SRC)
  ld(B,R,ARRAY_METHOD_COUNT)
  shlq(B,1)
  ld(A,R,SORT_HITS)
  imm(D,0)
  st(D,R,SORT_HITS)
  jnz(A,1f)
  // Every pair of elements was in reverse order.
  imm(D,SORT_REVERSED)
  cmp B,16
  eq 2f
  imm(D,0)
  jump 2f
1:
  // Go on if at least a quarter of the pairs passed.
  product A,B
  shlq(A,2)
  ld(C,R,ARRAY_METHOD_AUX)
  cmp A,C
  hs 3f
2:
  st(D,R,SORT_CHECK)
3:
  jump Larray_sort_pass
Larray_sort_end:
  ld(A,R,ARRAY_METHOD_OUT)
  untag A
  ld(B,R,ARRAY_METHOD_DEST)
  st(B,A,ARR_ELEMENTS)
  // An array that grew has more room than this buffer.
  ld(B,A,ARR_LENGTH)
  st32(b,A,ARR_CAPACITY)
Larray_sorted:
  ld(B,R,ARRAY_METHOD_OUT)
  untag B
  ld(E,B,ARR_ELEMENTS)
  ld(F,B,ARR_LENGTH)
  shlq(F,3)
  plus(F,E)
  ld(D,R,ARRAY_METHOD_AUX)
  plus(E,D)
  ld(G,R,SORT_UNDEFINED)
  imm(A,Tag)
1:
  cmp E,F
  hs 3f
  jnz(G,2f)
  tagged A,ArrayHole
  plus(G,1)
2:
  st(A,E,0)
  plus(E,8)
  minus(G,1)
  jump 1b
3:
  ld(A,R,ARRAY_METHOD_ID)
  cmp A,ARRAY_METHOD_toSorted
  eq Larray_out
  // Copy to a plain array that still has its length.
  ld(C,R,ARRAY_METHOD_OBJ)
  invoke(Larray_plain)
  ne 4f
  array_flags D,C
  imm(A,SEALED_FLAG)
  cmp D,A
  hs 4f
  ld(D,C,ARR_LENGTH)
  ld(A,R,ARRAY_METHOD_LEN)
  cmp A,D
  ne 4f
  ld(B,R,ARRAY_METHOD_OUT)
  untag B
  ld(A,B,ARR_LENGTH)
  cmp A,D
  ne 4f
  ld(A,C,ARR_ELEMENTS)
  ld(B,B,ARR_ELEMENTS)
  mov C,D
  shlq(C,3)
  system(memcpy)
  jump Larray_receiver
4:
  imm(B,0)
1:
  ld(A,R,ARRAY_METHOD_LEN)
  cmp B,A
  hs Larray_receiver
  st(B,R,ARRAY_METHOD_I)
  ld(C,R,ARRAY_METHOD_OUT)
  untag C
  ld(D,C,ARR_LENGTH)
  tagged A,ArrayHole
  cmp B,D
  hs 2f
  ld(C,C,ARR_ELEMENTS)
  mov D,B
  shlq(D,3)
  plus(D,C)
  ld(A,D,0)
2:
  invoke(Larray_write)
  ld(B,R,ARRAY_METHOD_I)
  plus(B,1)
  jump 1b

// Explicit iterator objects observe length again on each call to next.
Larray_iterator:
  imm(E,Tag)
  mov B,A
  minus(B,E)
  cmp B,1
  ls Lthrow_to_object
  keep(A,C)
  imm(B,56)
  invoke(Lallocate_object)
  take(B,D)
  st(B,C,32)
  st(D,C,48)
  imm(E,0)
  st(E,C,40)
  imm(E,ArrayNext)
  st(E,C,8)
  keep(A,C)
  mov A,E
  invoke(Literator_child)
  take(A,C)
  leave

Larray_iterator_next:
  invoke(Larray_iterator_step)
  jump Lgenerator_result

// In: A = array iterator
// Out: A = value, B = tagged done flag
// Clobbers: C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Larray_iterator_step:
  entry
  imm(B,ObjTag)
  cmp A,B
  lo Lthrow_array_next
  untag A
  ld(B,A,8)
  cmp B,ArrayNext
  ne Lthrow_array_next_raw
  mov E,A
  ld(A,E,32)
  imm(B,Tag)
  cmp A,B
  eq 2f
  imm(B,ObjTag)
  cmp A,B
  lo 1f
  mov B,A
  untag B
  ld(C,B,8)
  cmp C,TypedMarker
  ne 1f
  byte(c,B,TYPED_BAD)
  cmp C,0
  ne Lthrow_detached
  ld(C,B,TYPED_COUNT)
  mov B,A
  mov A,C
  ld(C,E,40)
  jump 4f
1:
  ld(C,E,40)
  keep(E,A)
  keep(C,C)
  invoke(Larray_length)
  take(C,D)
  take(E,B)
4:
  cmp C,A
  hs 2f
  mov A,C
  plus(C,1)
  st(C,E,40)
  array_method_number A
  ld(C,E,48)
  cmp C,ArrayKeys
  eq 1f
  keep(A,C)
  imm(C,At)
  invoke(Lbinary)
  take(B,C)
  cmp C,ArrayEntries
  ne 1f
  mov D,A
  mov A,B
  mov B,D
  invoke(Larray_pair)
1:
  tagged B,2
  jump 3f
2:
  imm(A,Tag)
  st(A,E,32)
  mov B,A
  plus(B,3)
3:
  leave

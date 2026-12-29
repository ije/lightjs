Literator_consume:
  cmp C,IterIncludes
  ne 1f
8:
  ld(A,R,ITER_HELPER_INDEX)
  cmp A,0
  eq 2f
  minus(A,1)
  st(A,R,ITER_HELPER_INDEX)
  mov B,R
  plus(B,ITER_HELPER_REC)
  invoke(Literator_skip_step)
  cmp A,0
  ne Literator_end
  jump 8b
1:
  cmp C,IterToArray
  eq 1f
  cmp C,IterJoin
  ne 2f
1:
  imm(C,91)
  invoke(Lunary)
  st(A,R,ITER_HELPER_OUT)
2:
  mov B,R
  plus(B,ITER_HELPER_REC)
  invoke(Literation_next)
  cmp B,0
  eq Literator_end
  ld(C,R,ITER_HELPER_OP)
  cmp C,IterToArray
  eq 3f
  cmp C,IterJoin
  ne 4f
  imm(B,Tag)
  mov C,A
  minus(C,B)
  cmp C,1
  ls 3f
  mov E,A
  addr(A,Literator_abrupt)
  protect
  mov A,E
  invoke(Larray_string)
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  imm(B,StrTag)
  bits(A,B)
3:
  ld(B,R,ITER_HELPER_OUT)
  imm(C,91)
  invoke(Lbinary)
  jump 2b
4:
  cmp C,IterIncludes
  ne 5f
  ld(B,R,ITER_HELPER_ARG)
  mov D,A
  bits(D,B)
  shlq(D,1)
  cmp D,0
  eq 4f
  imm(C,Is)
  invoke(Lbinary)
  invoke(Lis_truthy)
  cmp A,0
  eq 2b
4:
  tagged A,3
  jump Literator_stop
5:
  cmp C,IterReduce
  ne 6f
  ld(B,R,ITER_HELPER_OUT)
  tagged C,ArrayHole
  cmp B,C
  ne 6f
  st(A,R,ITER_HELPER_OUT)
  imm(A,1)
  st(A,R,ITER_HELPER_INDEX)
  jump 2b
6:
  invoke(Literator_invoke)
  ld(C,R,ITER_HELPER_OP)
  cmp C,IterForEach
  eq 2b
  cmp C,IterReduce
  ne 7f
  st(A,R,ITER_HELPER_OUT)
  jump 2b
7:
  invoke(Lis_truthy)
  ld(C,R,ITER_HELPER_OP)
  cmp C,IterEvery
  ne 8f
  cmp A,0
  ne 2b
  tagged A,2
  jump Literator_stop
8:
  cmp A,0
  eq 2b
  cmp C,IterFind
  eq 9f
  tagged A,3
  jump Literator_stop
9:
  ld(A,R,ITER_HELPER_ITEM)
Literator_stop:
  keep(A,A)
  mov B,R
  plus(B,ITER_HELPER_REC)
  invoke(Literation_close)
  take(A,B)
  jump Literator_done
Literator_end:
  ld(C,R,ITER_HELPER_OP)
  ld(A,R,ITER_HELPER_OUT)
  cmp C,IterJoin
  ne 1f
  ld(B,R,ITER_HELPER_ARG)
  mov D,SP
  keep(B,B)
  imm(C,ARRAY_METHOD_join)
  imm(F,1)
  invoke(Larray_methods)
  plus(SP,16)
  jump Literator_done
1:
  cmp C,IterReduce
  ne 1f
  tagged B,ArrayHole
  cmp A,B
  eq Lthrow_reduce_iterator
  jump Literator_done
1:
  cmp C,IterSome
  eq 2f
  cmp C,IterIncludes
  eq 2f
  cmp C,IterEvery
  ne Literator_done
  tagged A,3
  jump Literator_done
2:
  tagged A,2
  jump Literator_done

Literator_resume:
  entry
  check_stack
  imm(B,ObjTag)
  cmp A,B
  lo Lthrow_helper_next
  mov R,A
  untag R
  ld(A,R,8)
  cmp A,IterNext
  ne Lthrow_helper_receiver
  ld(D,R,ITER_HELPER_STATE)
  cmp D,ITER_HELPER_EXECUTING
  eq Lthrow_generator_running
  hi Literator_already_done
  imm(A,ITER_HELPER_EXECUTING)
  st(A,R,ITER_HELPER_STATE)
  addr(A,Literator_failed)
  protect
  cmp C,IterReturn
  eq Literator_return
Literator_resume_next:
  ld(C,R,ITER_HELPER_OP)
  cmp C,IterZip
  hs Lzip_next
  cmp C,IterConcat
  eq Literator_concat_next
  cmp C,IterChunks
  hs Literator_chunk
  cmp C,IterFlatMap
  eq Literator_flat
  cmp C,IterDrop
  ne 2f
3:
  ld(A,R,ITER_HELPER_ARG)
  cmp A,0
  eq 1f
  minus(A,1)
  st(A,R,ITER_HELPER_ARG)
  mov B,R
  plus(B,ITER_HELPER_REC)
  invoke(Literator_skip_step)
  cmp A,0
  ne Literator_complete
  jump 3b
2:
  cmp C,IterTake
  ne 1f
  ld(A,R,ITER_HELPER_ARG)
  cmp A,0
  eq Literator_close
  minus(A,1)
  st(A,R,ITER_HELPER_ARG)
1:
  mov B,R
  plus(B,ITER_HELPER_REC)
  invoke(Literation_next)
  cmp B,0
  eq Literator_complete
  ld(C,R,ITER_HELPER_OP)
  cmp C,IterTake
  eq Literator_yield
  cmp C,IterDrop
  eq Literator_yield
  invoke(Literator_invoke)
  ld(C,R,ITER_HELPER_OP)
  cmp C,IterMap
  eq Literator_yield
  invoke(Lis_truthy)
  cmp A,0
  eq Literator_resume_next
  ld(A,R,ITER_HELPER_ITEM)
  jump Literator_yield

Literator_flat:
  ld(C,R,ITER_HELPER_INNER+24)
  cmp C,0
  ne 2f
1:
  mov B,R
  plus(B,ITER_HELPER_REC)
  invoke(Literation_next)
  cmp B,0
  eq Literator_complete
  invoke(Literator_invoke)
  mov E,A
  addr(A,Literator_abrupt)
  protect
  mov A,E
  invoke(Lis_object)
  lo Lthrow_not_object
  mov A,E
  mov B,R
  plus(B,ITER_HELPER_INNER)
  invoke(Literator_flatten)
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
2:
  addr(A,Literator_abrupt)
  protect
  mov B,R
  plus(B,ITER_HELPER_INNER)
  invoke(Literation_next)
  take(C,D)
  st(C,S,HANDLER)
  plus(SP,32)
  cmp B,0
  ne Literator_yield
  st(B,R,ITER_HELPER_INNER+24)
  jump 1b

Literator_return:
  // Before the first yield, return completes the helper before IteratorClose.
  cmp D,0
  ne 1f
  imm(C,ITER_HELPER_COMPLETED)
  st(C,R,ITER_HELPER_STATE)
1:
  ld(C,R,ITER_HELPER_OP)
  cmp C,IterZip
  lo 1f
  invoke(Lzip_close_all)
  cmp B,0
  ne Lraise
  jump Literator_complete
1:
  ld(C,R,ITER_HELPER_INNER+24)
  cmp C,2
  ne Literator_close
  addr(A,Literator_abrupt)
  protect
  mov B,R
  plus(B,ITER_HELPER_INNER)
  invoke(Literation_close)
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
Literator_close:
  mov B,R
  plus(B,ITER_HELPER_REC)
  invoke(Literation_close)
Literator_complete:
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  imm(C,ITER_HELPER_COMPLETED)
  st(C,R,ITER_HELPER_STATE)
Literator_already_done:
  imm(A,Tag)
  mov B,A
  plus(B,3)
  leave
Literator_yield:
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  imm(C,ITER_HELPER_YIELDED)
  st(C,R,ITER_HELPER_STATE)
  tagged B,2
  leave
Literator_failed:
  imm(C,ITER_HELPER_COMPLETED)
  st(C,R,ITER_HELPER_STATE)
  jump Lraise


// Iterator.concat snapshots methods now, but opens each iterable on demand.
Literator_concat:
  keep(D,F)
  mov B,F
  shlq(B,4)
  plus(B,ITER_HELPER_SIZE)
  invoke(Lallocate_object)
  take(D,F)
  keep(A,C)
  imm(B,IterNext)
  st(B,C,8)
  imm(B,IterConcat)
  st(B,C,ITER_HELPER_OP)
  imm(B,0)
  st(B,C,ITER_HELPER_STATE)
  st(B,C,ITER_HELPER_KIND)
  st(B,C,ITER_HELPER_INNER+24)
  mov G,C
  plus(G,ITER_HELPER_SIZE)
  st(G,C,ITER_HELPER_INDEX)
1:
  cmp F,0
  eq 2f
  minus(F,1)
  minus(D,16)
  ld(B,D,0)
  mov A,B
  invoke(Lis_object)
  lo Lthrow_not_object
  keep(D,F)
  keep(G,B)
  tagged A,IteratorSymbol
  imm(C,At)
  invoke(Lbinary)
  invoke(Lcallable)
  ne Lthrow_callback
  take(G,B)
  take(D,F)
  st(A,G,0)
  st(B,G,8)
  plus(G,16)
  jump 1b
2:
  ld(C,SP,8)
  st(G,C,ITER_HELPER_ARG)
  imm(A,IterNext)
  invoke(Literator_child)
  take(A,C)
  jump Ldispatch_done

Literator_concat_next:
  ld(B,R,ITER_HELPER_KIND)
  cmp B,2
  eq 2f
1:
  ld(C,R,ITER_HELPER_INDEX)
  ld(D,R,ITER_HELPER_ARG)
  cmp C,D
  hs Literator_complete
  ld(A,C,0)
  ld(B,C,8)
  plus(C,16)
  st(C,R,ITER_HELPER_INDEX)
  invoke(Literation_call)
  mov B,R
  plus(B,ITER_HELPER_REC)
  invoke(Literator_record)
2:
  mov B,R
  plus(B,ITER_HELPER_REC)
  invoke(Literation_next)
  cmp B,0
  ne Literator_yield
  st(B,R,ITER_HELPER_KIND)
  jump 1b

// Advancing past discarded elements must not observe their value getters.
// In: B = record of an iterator object
// Out: A = 1 at the end, or 0
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Literator_skip_step:
  entry
  ld(A,B,8)
  ld(B,B,16)
  invoke(Literation_call)
  mov B,A
  addr(A,Literation_done_key)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  invoke(Lis_truthy)
  leave

  js_text Literator_only_full,"only-full"
  js_text Literator_allow_partial,"allow-partial"
.p2align 2

// Copy a window without reading Array's public species.
// In: A = private dense array, B = first index to copy
// Out: A = tagged array
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Literator_copy:
  entry
  mov R,A
  untag R
  ld(A,R,ARR_LENGTH)
  minus(A,B)
  array_bytes C,A
  invoke(Lallocate_cell)
  st(A,C,ARR_LENGTH)
  ld(D,R,ARR_CAPACITY)
  imm(E,ELEMENT_KIND)
  mask(D,E)
  bits(D,A)
  st(D,C,ARR_CAPACITY)
  inline_elements D,C,A
  st(D,C,ARR_ELEMENTS)
  imm(E,0)
  st(E,C,ARR_BACKING)
  ld(E,R,ARR_ELEMENTS)
  shlq(B,3)
  plus(B,E)
  mov R,C
  mov C,A
  shlq(C,3)
  mov A,D
  system(memcpy)
  tag_array A,R
  leave

Literator_chunk:
  ld(A,R,ITER_HELPER_OUT)
  imm(B,Tag)
  cmp A,B
  eq 1f
  imm(B,1)
  invoke(Literator_copy)
  jump 2f
1:
  imm(C,91)
  invoke(Lunary)
2:
  st(A,R,ITER_HELPER_ITEM)
3:
  mov B,R
  plus(B,ITER_HELPER_REC)
  invoke(Literation_next)
  cmp B,0
  eq 6f
  ld(B,R,ITER_HELPER_ITEM)
  imm(C,91)
  invoke(Lbinary)
  mov B,A
  untag B
  ld(B,B,0)
  ld(C,R,ITER_HELPER_ARG)
  cmp B,C
  lo 3b
  ld(C,R,ITER_HELPER_OP)
  cmp C,IterChunks
  eq Literator_yield
  st(A,R,ITER_HELPER_OUT)
  imm(B,0)
  invoke(Literator_copy)
  jump Literator_yield
6:
  ld(A,R,ITER_HELPER_ITEM)
  mov B,A
  untag B
  ld(B,B,0)
  cmp B,0
  eq Literator_complete
  ld(C,R,ITER_HELPER_OP)
  cmp C,IterChunks
  eq 7f
  ld(B,R,ITER_HELPER_OUT)
  imm(C,Tag)
  cmp B,C
  ne Literator_complete
  ld(B,R,ITER_HELPER_INNER)
  cmp B,1
  ne Literator_complete
7:
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  imm(B,ITER_HELPER_COMPLETED)
  st(B,R,ITER_HELPER_STATE)
  tagged B,2
  leave

  js_text Lzip_mode_key,"mode"
  js_text Lzip_padding_key,"padding"
  js_text Lzip_shortest,"shortest"
  js_text Lzip_longest,"longest"
  js_text Lzip_strict,"strict"
.p2align 2

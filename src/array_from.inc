// The array factories and ArraySpeciesCreate share constructor handling.
// A is the constructor, B is the length (-1 for iterables), C requires a
// constructor. Return B=1 if the result needs ordinary property definitions.
Larray_result:
  entry
  mov R,B
  tagged D,ArrayCtor
  cmp A,D
  eq 4f
  minus(D,ArrayCtor-Object)
  cmp A,D
  ne 1f
  imm(A,Tag)
  cmp R,-1
  eq 6f
  mov A,R
  array_method_number A
6:
  imm(C,Wrap)
  invoke(Lunary)
  imm(B,1)
  leave
1:
  cmp C,0
  ne 1f
  invoke(Lcallable)
  ne 4f
  mov D,A
  addr(A,4f)
  protect
  mov A,D
  invoke(Lrequire_ctor)
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  jump 2f
1:
  invoke(Lrequire_ctor)
2:
  imm(B,Tag)
  keep(A,B)
  imm(A,0)
  cmp R,-1
  eq 3f
  array_method_number R
  keep(R,R)
  imm(A,1)
3:
  mov B,SP
  invoke(Lconstruct)
  mov SP,D
  plus(SP,16)
  imm(B,1)
  leave
4:
  mov A,R
  cmp R,-1
  ne 5f
  imm(A,0)
5:
  invoke(Larray_new)
  imm(B,0)
  leave

Larray_data:
  cmp D,0
  ne 1f
  entry
  untag C
  mov D,B
  jump Larray_set_dense
1:
  entry
  array_method_number B
  invoke(Lcreate_data_property)
  tagged B,3
  cmp A,B
  ne Lthrow_element
  leave

// For async factories the frame stays on the heap across promise reactions.
#define ARRAY_FROM_ITER 32
#define ARRAY_FROM_KIND 56
#define ARRAY_FROM_N 64
#define ARRAY_FROM_I 72
#define ARRAY_FROM_SOURCE 80
#define ARRAY_FROM_OUT 88
#define ARRAY_FROM_MAP 96
#define ARRAY_FROM_THIS 104
#define ARRAY_FROM_CTOR 112
#define ARRAY_FROM_PROMISE 120
#define ARRAY_FROM_PHASE 128
#define ARRAY_FROM_CLOSE 136
#define ARRAY_FROM_ERROR 144
#define ARRAY_FROM_CUSTOM 152
#define ARRAY_FROM_SIZE 160
#define ARRAY_FROM_ARRAYLIKE 6
#define ARRAY_FROM_STEP 1
#define ARRAY_FROM_VALUE 2
#define ARRAY_FROM_MAPPED 3
#define ARRAY_FROM_CLOSING 4

Larray_factory:
  entry
  check_stack
  cmp C,ArrayFromAsync
  ne 1f
  keep(A,C)
  keep(D,F)
  imm(B,ARRAY_FROM_SIZE)
  allocate_object KIND_UNKNOWN
  mov R,C
  invoke(Lpromise_new)
  st(A,R,ARRAY_FROM_PROMISE)
  take(D,F)
  take(A,C)
  jump 2f
1:
  minus(SP,ARRAY_FROM_SIZE)
  mov R,SP
2:
  st(C,R,8)
  st(A,R,ARRAY_FROM_CTOR)
  imm(B,0)
  st(B,R,ARRAY_FROM_I)
  st(B,R,ARRAY_FROM_CLOSE)
  cmp C,NativeRef+ArrayOf
  eq Larray_from_of
  imm(A,Tag)
  st(A,R,ARRAY_FROM_MAP)
  st(A,R,ARRAY_FROM_THIS)
  cmp F,0
  eq 1f
  ld(A,D,-16)
  cmp F,2
  lo 1f
  ld(B,D,-32)
  st(B,R,ARRAY_FROM_MAP)
  cmp F,3
  lo 1f
  ld(B,D,-48)
  st(B,R,ARRAY_FROM_THIS)
1:
  st(A,R,ARRAY_FROM_SOURCE)
  addr(A,Larray_from_failure)
  protect
  ld(A,R,ARRAY_FROM_MAP)
  imm(B,Tag)
  cmp A,B
  eq 1f
  invoke(Lcallable)
  ne Lthrow_callback
1:
  ld(B,R,ARRAY_FROM_SOURCE)
  imm(A,Tag)
  mov D,B
  minus(D,A)
  cmp D,1
  ls Lthrow_no_iterable
  ld(C,R,8)
  cmp C,ArrayFromAsync
  ne 2f
  tagged A,IteratorSymbol+4
  imm(C,At)
  invoke(Lbinary)
  imm(B,Tag)
  mov D,A
  minus(D,B)
  imm(C,5)
  cmp D,1
  hi 3f
  ld(B,R,ARRAY_FROM_SOURCE)
2:
  tagged A,IteratorSymbol
  imm(C,At)
  invoke(Lbinary)
  imm(B,Tag)
  mov D,A
  minus(D,B)
  imm(C,2)
  cmp D,1
  ls 4f
3:
  invoke(Lcallable)
  ne Lthrow_from_iterator
  keep(A,C)
  ld(A,R,ARRAY_FROM_CTOR)
  imm(B,-1)
  imm(C,0)
  invoke(Larray_result)
  st(A,R,ARRAY_FROM_OUT)
  st(B,R,ARRAY_FROM_CUSTOM)
  ld(A,SP,0)
  ld(B,R,ARRAY_FROM_SOURCE)
  ld(C,R,8)
  cmp C,ArrayFromAsync
  ne 5f
  invoke(Literation_begin)
  mov B,R
  plus(B,ARRAY_FROM_ITER)
  invoke(Literator_record)
  take(A,C)
  st(C,R,ARRAY_FROM_KIND)
  jump Larray_from_next
5:
  // Native array, string and typed array iterators step in place.
  imm(C,0)
  imm(D,StrTag)
  cmp B,D
  lo 6f
  imm(D,ArrTag)
  cmp B,D
  hs 6f
  mov C,B
  untag C
6:
  st(C,R,ARRAY_FROM_ITER)
  st(B,R,ARRAY_FROM_ITER+16)
  imm(D,0)
  cmp C,0
  eq 6f
  imm(D,1)
6:
  st(D,R,ARRAY_FROM_KIND)
  mov B,R
  plus(B,ARRAY_FROM_ITER)
  invoke(Larray_from_open)
  plus(SP,16)
  ld(A,R,ARRAY_FROM_MAP)
  imm(B,Tag)
  cmp A,B
  ne Larray_from_next
  ld(A,R,ARRAY_FROM_CUSTOM)
  jnz(A,Larray_from_next)
  mov B,R
  plus(B,ARRAY_FROM_ITER)
  ld(C,R,ARRAY_FROM_OUT)
  invoke(Literation_bulk)
  ne Larray_from_next
  jump Larray_from_done
Larray_from_open:
  entry
  mov R,B
  ld(B,R,16)
  jump Literation_method
4:
  imm(C,ARRAY_FROM_ARRAYLIKE)
  st(C,R,ARRAY_FROM_KIND)
  ld(A,R,ARRAY_FROM_SOURCE)
  invoke(Larray_length)
  st(A,R,ARRAY_FROM_N)
  mov B,A
  ld(A,R,ARRAY_FROM_CTOR)
  imm(C,0)
  invoke(Larray_result)
  st(A,R,ARRAY_FROM_OUT)
  st(B,R,ARRAY_FROM_CUSTOM)

Larray_from_next:
  imm(D,0)
  st(D,R,ARRAY_FROM_CLOSE)
  ld(C,R,ARRAY_FROM_KIND)
  cmp C,ARRAY_FROM_ARRAYLIKE
  eq 3f
  mov B,R
  plus(B,ARRAY_FROM_ITER)
  ld(D,R,8)
  cmp D,ArrayFromAsync
  eq 1f
  invoke(Literation_next)
  cmp B,0
  eq Larray_from_done
  jump Larray_from_map
1:
  invoke(Lasync_next)
  ld(D,R,ARRAY_FROM_KIND)
  cmp D,5
  ne 2f
  imm(B,ARRAY_FROM_STEP)
  jump Larray_from_wait
2:
  imm(B,1)
  st(B,R,ARRAY_FROM_CLOSE)
  imm(B,ARRAY_FROM_VALUE)
  jump Larray_from_wait
3:
  ld(A,R,ARRAY_FROM_I)
  ld(B,R,ARRAY_FROM_N)
  cmp A,B
  hs Larray_from_done
  array_method_number A
  ld(B,R,ARRAY_FROM_SOURCE)
  imm(C,At)
  invoke(Lbinary)
  ld(D,R,8)
  cmp D,ArrayFromAsync
  ne Larray_from_map
  imm(B,ARRAY_FROM_VALUE)
  jump Larray_from_wait

Larray_from_resume:
  entry
  mov R,C
  mov E,A
  mov F,B
  addr(A,Larray_from_failure)
  protect
  mov A,E
  ld(D,R,ARRAY_FROM_PHASE)
  cmp D,ARRAY_FROM_CLOSING
  eq Larray_from_rethrow
  cmp F,2
  eq Lraise
  cmp D,ARRAY_FROM_MAPPED
  eq Larray_from_write
  cmp D,ARRAY_FROM_STEP
  ne 1f
  invoke(Lasync_value)
  cmp B,0
  eq Larray_from_done
  jump Larray_from_map
1:
  ld(B,R,ARRAY_FROM_KIND)
  cmp B,3
  eq Larray_from_done
Larray_from_map:
  imm(B,1)
  st(B,R,ARRAY_FROM_CLOSE)
  ld(B,R,ARRAY_FROM_MAP)
  imm(C,Tag)
  cmp B,C
  eq Larray_from_write
  ld(C,R,ARRAY_FROM_THIS)
  keep(B,C)
  keep(A,A)
  ld(D,R,ARRAY_FROM_I)
  array_method_number D
  keep(D,D)
  mov B,SP
  imm(A,2)
  invoke(Ldispatch)
  plus(SP,48)
  ld(D,R,8)
  cmp D,ArrayFromAsync
  ne Larray_from_write
  imm(B,ARRAY_FROM_MAPPED)
  jump Larray_from_wait

Larray_from_write:
  ld(B,R,ARRAY_FROM_I)
  ld(C,R,ARRAY_FROM_OUT)
  ld(D,R,ARRAY_FROM_CUSTOM)
  invoke(Larray_data)
  ld(B,R,ARRAY_FROM_I)
  plus(B,1)
  st(B,R,ARRAY_FROM_I)
  jump Larray_from_next

Larray_from_done:
  imm(B,0)
  st(B,R,ARRAY_FROM_CLOSE)
  ld(B,R,ARRAY_FROM_CUSTOM)
  cmp B,0
  eq 1f
  ld(A,R,ARRAY_FROM_I)
  array_method_number A
  ld(C,R,ARRAY_FROM_OUT)
  string_key Llength_name
  invoke(Larray_set)
1:
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  ld(A,R,ARRAY_FROM_OUT)
  ld(B,R,8)
  cmp B,ArrayFromAsync
  ne Larray_from_finish_sync
  ld(C,R,ARRAY_FROM_PROMISE)
  invoke(Lpromise_resolve)
  leave

Larray_from_wait:
  st(B,R,ARRAY_FROM_PHASE)
  mov E,A
  tagged A,NativeRef+PromiseCtor
  invoke(Lpromise_static_resolve)
  mov C,R
  invoke(Lasync_attach)
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  ld(A,R,ARRAY_FROM_PROMISE)
  leave

// IteratorClose preserves the original abrupt completion.
Larray_from_failure:
  st(A,R,ARRAY_FROM_ERROR)
  ld(C,R,ARRAY_FROM_CLOSE)
  cmp C,0
  eq Larray_from_reject
  ld(C,R,ARRAY_FROM_KIND)
  cmp C,ARRAY_FROM_ARRAYLIKE
  eq Larray_from_reject
  addr(A,Larray_from_reject)
  protect
  mov B,R
  plus(B,ARRAY_FROM_ITER)
  ld(C,R,8)
  cmp C,ArrayFromAsync
  eq 1f
  invoke(Literation_close)
  jump Larray_from_rethrow
1:
  invoke(Lasync_close)
  cmp B,0
  eq Larray_from_rethrow
  imm(B,ARRAY_FROM_CLOSING)
  jump Larray_from_wait
Larray_from_rethrow:
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
Larray_from_reject:
  ld(A,R,ARRAY_FROM_ERROR)
  ld(B,R,8)
  cmp B,ArrayFromAsync
  ne Lraise
  ld(C,R,ARRAY_FROM_PROMISE)
  imm(B,2)
  invoke(Lpromise_settle)
  leave

Larray_from_of:
  st(D,R,ARRAY_FROM_SOURCE)
  st(F,R,ARRAY_FROM_N)
  mov B,F
  imm(C,0)
  invoke(Larray_result)
  st(A,R,ARRAY_FROM_OUT)
  st(B,R,ARRAY_FROM_CUSTOM)
  addr(A,Larray_from_failure)
  protect
1:
  ld(B,R,ARRAY_FROM_I)
  ld(C,R,ARRAY_FROM_N)
  cmp B,C
  hs Larray_from_done
  ld(D,R,ARRAY_FROM_SOURCE)
  minus(D,16)
  st(D,R,ARRAY_FROM_SOURCE)
  ld(A,D,0)
  ld(C,R,ARRAY_FROM_OUT)
  ld(D,R,ARRAY_FROM_CUSTOM)
  invoke(Larray_data)
  ld(B,R,ARRAY_FROM_I)
  plus(B,1)
  st(B,R,ARRAY_FROM_I)
  jump 1b
Larray_from_finish_sync:
  plus(SP,ARRAY_FROM_SIZE)
  leave

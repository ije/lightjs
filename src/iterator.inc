  js_text Literator_name,"Iterator"
  js_text Literator_array_tag,"Array Iterator"
  js_text Literator_helper_tag,"Iterator Helper"
  js_text Literator_string_tag,"String Iterator"
.p2align 2

// Return the shared iterator prototype in A, preserving C.
Literator_proto:
  ld(A,S,ITER_PROTO)
  cmp A,0
  ne 4f
  entry
  keep(B,C)
  invoke(Lnew_object)
  st(A,S,ITER_PROTO)
  tagged A,IteratorSymbol+12
  mov B,A
  tagged A,NativeRef+IterDispose
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
  tagged A,IteratorSymbol
  mov B,A
  tagged A,NativeIterator
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
  tagged A,NativeRef+IterCtorGetter
  addr(B,Lconstructor_key)
  invoke(Ladd_property)
  imm(E,ACCESSOR+CONFIG)
  st(E,D,24)
  tagged A,NativeRef+IterCtorSetter
  st(A,D,32)
  tagged A,ToStringTagSymbol
  mov B,A
  tagged A,NativeRef+IterTagGetter
  invoke(Ladd_property)
  imm(E,ACCESSOR+CONFIG)
  st(E,D,24)
  tagged A,NativeRef+IterTagSetter
  st(A,D,32)
  addr(G,Lbuiltins)
1:
  ld(A,G,0)
  mov H,A
  mask(H,65535)
  cmp H,0
  eq 3f
  plus(G,5)
  shrq(A,16)
  mask(A,65535)
  cmp A,IteratorCtor
  ne 2f
  imm(A,Tag)
  plus(A,H)
  mov B,G
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
2:
  invoke(Lskip_name)
  jump 1b
3:
  take(B,C)
  ld(A,S,ITER_PROTO)
  leave
4:
  ret

// Install the specialized prototype on the new iterator in C.
Literator_child:
  entry
  mov R,A
  keep(B,C)
  mov B,S
  plus(B,ITER_ARRAY_PROTO)
  cmp R,ArrayNext
  eq 1f
  plus(B,8)
  cmp R,IterNext
  eq 1f
  plus(B,8)
  cmp R,IterWrapNext
  eq 1f
  plus(B,8)
1:
  ld(A,B,0)
  cmp A,0
  ne 5f
  keep(B,B)
  invoke(Lnew_object)
  take(B,D)
  st(A,B,0)
  keep(A,C)
  invoke(Literator_proto)
  st(A,C,PROTO)
  tagged A,NativeRef
  plus(A,R)
  addr(B,Literation_next_key)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  cmp R,ArrayNext
  ne 2f
  imm(E,WRITABLE+CONFIG+ITERATION_SLOT)
2:
  st(E,D,24)
  addr(G,Literator_array_tag)
  cmp R,ArrayNext
  eq 3f
  addr(G,Literator_string_tag)
  cmp R,IterStringNext
  eq 3f
  tagged A,NativeRef+1
  plus(A,R)
  addr(B,Literation_return_key)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
  cmp R,IterWrapNext
  eq 4f
  addr(G,Literator_helper_tag)
3:
  tagged A,ToStringTagSymbol
  mov B,A
  mov A,G
  key_value A
  invoke(Ladd_property)
  imm(E,CONFIG)
  st(E,D,24)
4:
  take(A,C)
5:
  take(B,C)
  st(A,C,PROTO)
  leave

Literator_method:
  cmp C,IterDispose
  eq Literator_dispose
  cmp C,IterZip
  lo 1f
  invoke(Literator_zip)
  jump Ldispatch_done
1:
  cmp C,IterCtorGetter
  lo Literator_dispatch
  cmp C,IterTagGetter
  eq 1f
  cmp C,IterCtorGetter
  ne 2f
  tagged A,NativeRef+IteratorCtor
  jump Ldispatch_done
1:
  addr(A,Literator_name)
  imm(B,StrTag)
  bits(A,B)
  jump Ldispatch_done
2:
  imm(B,ObjTag)
  cmp A,B
  lo Lthrow_receiver
  ld(B,S,ITER_PROTO)
  cmp A,B
  eq Lthrow_receiver
  mov E,C
  mov C,A
  imm(A,Tag)
  cmp F,0
  eq 2f
  ld(A,D,-16)
2:
  string_key Lconstructor_key
  cmp E,IterCtorSetter
  eq 3f
  tagged B,65536
  plus(B,2)
3:
  invoke(Lshadow_property)
  imm(A,Tag)
  jump Ldispatch_done
// The record at +32 is shared with for-of. Lazy helpers also carry an
// inner record for flatMap and start in state zero until the first resume.
#define ITER_HELPER_REC 32
#define ITER_HELPER_NEXT 40
#define ITER_HELPER_SRC 48
#define ITER_HELPER_KIND 56
#define ITER_HELPER_OP 64
#define ITER_HELPER_ARG 72
#define ITER_HELPER_INDEX 80
#define ITER_HELPER_STATE 88
#define ITER_HELPER_INNER 96
#define ITER_HELPER_OUT 128
#define ITER_HELPER_ITEM 136
#define ITER_HELPER_SIZE 144
#define ITER_HELPER_YIELDED 1
#define ITER_HELPER_EXECUTING 2
#define ITER_HELPER_COMPLETED 3

Literator_dispatch:
  cmp C,IterConcat
  eq Literator_concat
  cmp C,IteratorCtor
  eq Lthrow_needs_new_ref
  cmp C,IterFrom
  eq Literator_from
  cmp C,IterString
  eq Literator_string
  cmp C,IterStringNext
  eq Literator_string_next
  cmp C,IterWrapNext
  eq Literator_wrapper
  cmp C,IterWrapReturn
  eq Literator_wrapper
  cmp C,IterNext
  eq 1f
  cmp C,IterReturn
  eq 1f
  invoke(Literator_start)
  jump Ldispatch_done
1:
  invoke(Literator_resume)
  jump Lgenerator_result

Literator_string:
  imm(B,Tag)
  mov E,A
  minus(E,B)
  cmp E,1
  ls Lthrow_string_iterator
  invoke(Larray_string)
  keep(A,A)
  imm(B,64)
  invoke(Lallocate_object)
  take(B,D)
  st(B,C,32)
  imm(B,1)
  st(B,C,56)
  imm(B,IterStringNext)
  st(B,C,8)
  keep(A,C)
  mov A,B
  invoke(Literator_child)
  take(A,C)
  jump Ldispatch_done

Literator_string_next:
  imm(B,ObjTag)
  cmp A,B
  lo Lthrow_string_next
  untag A
  ld(C,A,8)
  cmp C,IterStringNext
  ne Lthrow_string_next_raw
  mov B,A
  plus(B,32)
  invoke(Literation_next)
  cmp B,0
  eq Literator_finished
  tagged B,2
  jump Lgenerator_result

Literator_from:
  cmp F,0
  eq Lthrow_iterator_from
  ld(A,D,-16)
  imm(B,StrTag)
  cmp A,B
  hs 1f
  invoke(Lis_object)
  lo Lthrow_iterator_from
1:
  minus(SP,32)
  mov B,SP
  invoke(Literator_flatten)
  invoke(Literator_proto)
  mov B,A
  ld(A,SP,16)
  invoke(Lhas_proto)
  cmp A,0
  eq 1f
  ld(A,SP,16)
  jump Ldispatch_done
1:
  imm(B,64)
  invoke(Lallocate_object)
  ld(B,SP,8)
  st(B,C,ITER_HELPER_NEXT)
  ld(B,SP,16)
  st(B,C,ITER_HELPER_SRC)
  imm(B,IterWrapNext)
  st(B,C,8)
  keep(A,C)
  mov A,B
  invoke(Literator_child)
  take(A,C)
  jump Ldispatch_done

Literator_wrapper:
  imm(B,ObjTag)
  cmp A,B
  lo Lthrow_receiver
  untag A
  ld(B,A,8)
  cmp B,IterWrapNext
  ne Lthrow_receiver_raw
  ld(B,A,ITER_HELPER_SRC)
  cmp C,IterWrapNext
  ne 1f
  ld(A,A,ITER_HELPER_NEXT)
  jump 2f
1:
  keep(B,B)
  addr(A,Literation_return_key)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  take(B,C)
  imm(C,Tag)
  mov D,A
  minus(D,C)
  cmp D,1
  ls Literator_finished
2:
  invoke(Lcallable)
  ne Lthrow_callback
  keep(A,B)
  mov B,SP
  imm(A,0)
  invoke(Ldispatch)
  jump Ldispatch_done
Literator_finished:
  imm(A,Tag)
  mov B,A
  plus(B,3)
  jump Lgenerator_result

// Prefer @@iterator when present, then cache the first next method.
Literator_flatten:
  entry
  mov R,B
  keep(A,A)
  mov B,A
  tagged A,IteratorSymbol
  imm(C,At)
  invoke(Lbinary)
  take(B,C)
  imm(D,Tag)
  mov E,A
  minus(E,D)
  cmp E,1
  hi 1f
  mov A,B
  jump 2f
1:
  invoke(Literation_call)
2:
  mov B,R
  invoke(Literator_record)
  leave

Literator_record:
  entry
  mov R,B
  invoke(Lis_object)
  lo Lthrow_iterator_from
  st(A,R,16)
  mov B,A
  addr(A,Literation_next_key)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  st(A,R,8)
  imm(B,2)
  st(B,R,24)
  leave

Literator_start:
  entry
  check_stack
  invoke(Lis_object)
  lo Lthrow_iterator_receiver
  minus(SP,ITER_HELPER_SIZE)
  mov R,SP
  st(A,R,ITER_HELPER_SRC)
  st(C,R,ITER_HELPER_OP)
  imm(A,2)
  st(A,R,ITER_HELPER_KIND)
  imm(A,0)
  st(A,R,ITER_HELPER_INDEX)
  st(A,R,ITER_HELPER_STATE)
  st(A,R,ITER_HELPER_INNER+24)
  imm(A,Tag)
  st(A,R,ITER_HELPER_OUT)
  st(A,R,ITER_HELPER_INNER)
  cmp F,2
  lo 1f
  ld(B,D,-32)
  st(B,R,ITER_HELPER_INNER)
1:
  cmp F,0
  eq 1f
  ld(A,D,-16)
1:
  st(A,R,ITER_HELPER_ARG)
  cmp C,IterToArray
  eq Literator_start_source
  cmp C,IterIncludes
  eq 3f
  cmp C,IterJoin
  eq 3f
  cmp C,IterTake
  eq 3f
  cmp C,IterDrop
  eq 3f
  cmp C,IterChunks
  hs 3f
  invoke(Lcallable)
  ne Literator_bad
  cmp C,IterReduce
  ne Literator_start_source
  tagged A,ArrayHole
  cmp F,2
  lo 2f
  ld(A,D,-32)
2:
  st(A,R,ITER_HELPER_OUT)
  jump Literator_start_source
3:
  mov E,A
  addr(A,Literator_abrupt)
  protect
  mov A,E
  cmp C,IterJoin
  ne 5f
  imm(B,Tag)
  cmp A,B
  eq 8f
  invoke(Larray_string)
  imm(B,StrTag)
  bits(A,B)
  st(A,R,ITER_HELPER_ARG)
  jump 8f
5:
  cmp C,IterIncludes
  ne 5f
  ld(A,R,ITER_HELPER_INNER)
  imm(B,Tag)
  cmp A,B
  eq 8f
  jump 6f
5:
  cmp C,IterChunks
  lo 7f
6:
  imm(B,Tag)
  cmp A,B
  hs Lthrow_iterator_argument
  imm(B,Inf)
  cmp A,B
  eq Literation_positive_infinity
  mov B,A
  shlq(B,1)
  imm(D,0xffe0000000000000)
  cmp B,D
  hi Lthrow_iterator_argument
  ne 6f
  cmp C,IterIncludes
  eq Lthrow_positive
  jump Lthrow_iterator_argument
6:
  imm(D,0x8680000000000000)
  cmp B,D
  hs Lthrow_positive
  keep(A,C)
  invoke(Larray_integer)
  take(B,C)
  mov E,A
  array_method_number E
  shlq(E,1)
  shlq(B,1)
  cmp E,B
  ne Lthrow_iterator_argument
  cmp A,0
  negv Lthrow_positive_integer
  cmp C,IterIncludes
  eq 9f
  cmp A,0
  eq Lthrow_positive_integer
  mov B,A
  shrq(B,32)
  cmp B,0
  ne Lthrow_positive_integer
  st(A,R,ITER_HELPER_ARG)
  cmp C,IterWindows
  ne 8f
  ld(A,R,ITER_HELPER_INNER)
  imm(B,Tag)
  cmp A,B
  eq 8f
  imm(B,StrTag)
  cmp A,B
  lo Lthrow_iterator_argument
  imm(B,ArrTag)
  cmp A,B
  hs Lthrow_iterator_argument
  untag A
  addr(B,Literator_only_full)
  system(strcmp)
  cmp A,0
  eq 8f
  ld(A,R,ITER_HELPER_INNER)
  untag A
  addr(B,Literator_allow_partial)
  system(strcmp)
  cmp A,0
  ne Lthrow_iterator_argument
  imm(A,1)
  st(A,R,ITER_HELPER_INNER)
  jump 8f
Literation_positive_infinity:
  cmp C,IterIncludes
  ne Lthrow_iterator_argument
  imm(A,0x1fffffffffffff)
9:
  st(A,R,ITER_HELPER_INDEX)
  jump 8f
7:
  invoke(Lto_number)
  mov B,A
  shlq(B,1)
  imm(C,0xffe0000000000000)
  cmp B,C
  hi Lthrow_positive
  eq 7f
  imm(C,0x8680000000000000)
  cmp B,C
  hs Lthrow_positive
7:
  invoke(Larray_integer)
  cmp A,0
  negv Lthrow_positive_integer
  ld(C,R,ITER_HELPER_OP)
  cmp C,IterChunks
  lo 3f
  cmp A,0
  eq Lthrow_positive_integer
3:
  st(A,R,ITER_HELPER_ARG)
8:
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
Literator_start_source:
  ld(A,R,ITER_HELPER_SRC)
  mov B,R
  plus(B,ITER_HELPER_REC)
  invoke(Literator_record)
  ld(C,R,ITER_HELPER_OP)
  cmp C,IterFlatMap
  ls 5f
  cmp C,IterChunks
  lo Literator_consume
5:
  imm(B,ITER_HELPER_SIZE)
  invoke(Lallocate_object)
  mov D,C
  plus(D,ITER_HELPER_REC)
  mov E,R
  plus(E,ITER_HELPER_REC)
  mov F,R
  plus(F,ITER_HELPER_SIZE)
6:
  ld(G,E,0)
  st(G,D,0)
  plus(D,8)
  plus(E,8)
  cmp E,F
  lo 6b
  imm(B,IterNext)
  st(B,C,8)
  keep(A,C)
  mov A,B
  invoke(Literator_child)
  take(A,C)
Literator_done:
  plus(SP,ITER_HELPER_SIZE)
  leave

Literator_bad:
  addr(A,Literator_abrupt)
  protect
  jump Lthrow_iterator_callback
Literator_abrupt:
  ld(C,R,ITER_HELPER_SRC)
  ld(D,R,ITER_HELPER_KIND)
  keep(C,D)
  ld(C,R,ITER_HELPER_NEXT)
  keep(C,C)
  jump Literation_throw

Literator_invoke:
  entry
  st(A,R,ITER_HELPER_ITEM)
  addr(A,Literator_abrupt)
  protect
  ld(A,R,ITER_HELPER_ARG)
  imm(B,Tag)
  keep(A,B)
  imm(F,2)
  ld(B,R,ITER_HELPER_OP)
  cmp B,IterReduce
  ne 1f
  ld(A,R,ITER_HELPER_OUT)
  keep(A,A)
  imm(F,3)
1:
  ld(A,R,ITER_HELPER_ITEM)
  keep(A,A)
  ld(A,R,ITER_HELPER_INDEX)
  mov B,A
  plus(B,1)
  st(B,R,ITER_HELPER_INDEX)
  array_method_number A
  keep(A,A)
  mov A,F
  mov B,SP
  invoke(Ldispatch)
  mov SP,D
  plus(SP,16)
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  leave

#include "iterator_helpers.inc"
#include "iterator_zip.inc"

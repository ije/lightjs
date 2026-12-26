#ifdef __aarch64__
#include "array_callback_arm64.inc"
#endif

Larray_callback:
  ld(A,R,ARRAY_METHOD_X)
  invoke(Lcallable)
  ne Lthrow_array_callback
  ld(A,R,ARRAY_METHOD_LEN)
  cmp C,ARRAY_METHOD_reduceRight
  eq 2f
  cmp C,ARRAY_METHOD_findLast
  eq 2f
  cmp C,ARRAY_METHOD_findLastIndex
  ne 3f
2:
  minus(A,1)
  st(A,R,ARRAY_METHOD_I)
  imm(B,-1)
  st(B,R,ARRAY_METHOD_STEP)
  st(B,R,ARRAY_METHOD_STOP)
3:
#ifdef __aarch64__
  bl Larray_prepare
  ldr A,[R,ARRAY_METHOD_LEN]
#endif
  cmp C,ARRAY_METHOD_reduce
  eq 4f
  cmp C,ARRAY_METHOD_reduceRight
  ne 5f
4:
  ld(B,R,ARRAY_METHOD_N)
  ld(A,R,ARRAY_METHOD_Y)
  cmp B,2
  hs 4f
  tagged A,ArrayHole
4:
  st(A,R,ARRAY_METHOD_OUT)
  imm(A,Tag)
  st(A,R,ARRAY_METHOD_Y)
  jump Larray_hosted
5:
  cmp C,ARRAY_METHOD_map
  eq 6f
  imm(A,0)
  cmp C,ARRAY_METHOD_filter
  eq 6f
  cmp C,ARRAY_METHOD_flatMap
  ne Larray_hosted
6:
  invoke(Larray_species)

#include "array_hosted.inc"
Larray_next:
  ld(A,R,ARRAY_METHOD_I)
  ld(B,R,ARRAY_METHOD_STOP)
  cmp A,B
  eq Larray_callback_end
#ifdef __aarch64__
  ldr x9,[R,ARRAY_RUN_DESC]
  cbnz x9,Larray_run
Larray_visit:
#endif
  invoke(Larray_read)
  ld(C,R,ARRAY_METHOD_ID)
  tagged D,ArrayHole
  cmp A,D
  ne 1f
  cmp C,ARRAY_METHOD_find
  lo Larray_advance
  cmp C,ARRAY_METHOD_findLastIndex
  hi Larray_advance
  imm(A,Tag)
1:
  st(A,R,ARRAY_METHOD_ITEM)
  ld(B,R,ARRAY_METHOD_Y)
  cmp C,ARRAY_METHOD_reduce
  eq 1f
  cmp C,ARRAY_METHOD_reduceRight
  ne 2f
1:
  imm(B,Tag)
2:
  ld(E,R,ARRAY_METHOD_X)
  keep(E,B)
  imm(F,3)
  cmp C,ARRAY_METHOD_reduce
  eq 3f
  cmp C,ARRAY_METHOD_reduceRight
  ne 4f
3:
  ld(B,R,ARRAY_METHOD_OUT)
  cmp B,D
  ne 3f
  plus(SP,16)
  jump Larray_accumulate
3:
  keep(B,B)
  imm(F,4)
4:
  keep(A,A)
  ld(B,R,ARRAY_METHOD_I)
  array_method_number B
  keep(B,B)
  ld(B,R,ARRAY_METHOD_OBJ)
  keep(B,B)
  mov B,SP
  mov A,F
  invoke(Ldispatch)
Larray_called:
  mov SP,R
  ld(C,R,ARRAY_METHOD_ID)
  cmp C,ARRAY_METHOD_forEach
  eq Larray_advance
  cmp C,ARRAY_METHOD_reduce
  eq Larray_accumulate
  cmp C,ARRAY_METHOD_reduceRight
  eq Larray_accumulate
  cmp C,ARRAY_METHOD_flatMap
  eq Larray_flatten_one
  cmp C,ARRAY_METHOD_map
  ne 5f
  ld(B,R,ARRAY_METHOD_I)
  invoke(Larray_define)
  jump Larray_advance
5:
  invoke(Lis_truthy)
  ld(C,R,ARRAY_METHOD_ID)
  cmp A,0
  ne 6f
  cmp C,ARRAY_METHOD_every
  eq Larray_false
  jump Larray_advance
6:
  cmp C,ARRAY_METHOD_some
  eq Larray_true
  cmp C,ARRAY_METHOD_every
  eq Larray_advance
  cmp C,ARRAY_METHOD_filter
  ne 7f
  ld(A,R,ARRAY_METHOD_ITEM)
  invoke(Larray_append_filled)
  jump Larray_advance
7:
  cmp C,ARRAY_METHOD_findIndex
  eq Larray_found
  cmp C,ARRAY_METHOD_findLastIndex
  eq Larray_found
  ld(A,R,ARRAY_METHOD_ITEM)
  jump Larray_done
Larray_accumulate:
  st(A,R,ARRAY_METHOD_OUT)
Larray_advance:
  ld(A,R,ARRAY_METHOD_I)
  ld(B,R,ARRAY_METHOD_STEP)
  plus(A,B)
  st(A,R,ARRAY_METHOD_I)
  jump Larray_next
Larray_callback_end:
  ld(C,R,ARRAY_METHOD_ID)
  cmp C,ARRAY_METHOD_some
  eq Larray_false
  cmp C,ARRAY_METHOD_every
  eq Larray_true
  cmp C,ARRAY_METHOD_findIndex
  eq Larray_minus_one
  cmp C,ARRAY_METHOD_findLastIndex
  eq Larray_minus_one
  ld(A,R,ARRAY_METHOD_OUT)
  tagged B,ArrayHole
  cmp A,B
  eq Lthrow_reduce
  jump Larray_done
Larray_found:
  ld(A,R,ARRAY_METHOD_I)
  jump Larray_return_number
.macro array_method_present
  tagged D,ArrayHole
  cmp A,D
  ne 983f
  imm(A,Tag)
983:
.endm

Larray_at:
  ld(A,R,ARRAY_METHOD_X)
  invoke(Larray_integer)
  ld(B,R,ARRAY_METHOD_LEN)
  cmp A,0
  negv 1f
  jump 2f
1:
  plus(A,B)
2:
  ld(C,R,ARRAY_METHOD_ID)
  cmp C,ARRAY_METHOD_with
  ne 3f
  ld(E,R,ARRAY_METHOD_VIEW)
  cmp E,0
  eq 1f
  keep(A,E)
  ld(A,R,ARRAY_METHOD_Y)
  invoke(Ltyped_value)
  st(A,R,ARRAY_METHOD_Y)
  take(A,E)
  ld(B,E,TYPED_COUNT)
1:
  cmp A,B
  hs Lthrow_array_index
  st(A,R,ARRAY_METHOD_POS)
  ld(E,R,ARRAY_METHOD_VIEW)
  jz(E,Larray_copy_array)
  // A conversion can have changed the length of the view.
  ld(A,R,ARRAY_METHOD_LEN)
  cmp A,B
  ne Larray_copy_array
  ld(A,R,ARRAY_METHOD_OBJ)
  ld(C,E,TYPED_KIND)
  mov D,SP
  keep(A,A)
  imm(F,1)
  invoke(Ltyped_create)
  plus(SP,16)
  st(A,R,ARRAY_METHOD_OUT)
  mov C,A
  untag C
  ld(A,R,ARRAY_METHOD_Y)
  ld(D,R,ARRAY_METHOD_POS)
  invoke(Ltyped_write)
  jump Larray_out
3:
  cmp A,B
  hs Larray_undefined
  invoke(Larray_read)
  array_method_present
  jump Larray_done

Larray_search:
  cmp A,0
  eq Larray_not_found
  cmp C,ARRAY_METHOD_lastIndexOf
  ne 3f
  ld(B,R,ARRAY_METHOD_N)
  cmp B,2
  hs 1f
  minus(A,1)
  jump 2f
1:
  ld(A,R,ARRAY_METHOD_Y)
  invoke(Larray_integer)
  ld(B,R,ARRAY_METHOD_LEN)
  cmp A,0
  negv 1f
  cmp A,B
  lo 2f
  mov A,B
  minus(A,1)
  jump 2f
1:
  plus(A,B)
  cmp A,B
  hs Larray_minus_one
2:
  imm(B,-1)
  st(B,R,ARRAY_METHOD_STEP)
  st(B,R,ARRAY_METHOD_STOP)
  jump 4f
3:
  ld(A,R,ARRAY_METHOD_Y)
  invoke(Larray_relative)
4:
  ld(E,R,ARRAY_METHOD_VIEW)
  jnz(E,Ltyped_search)
  // Without indexed properties on the array or its prototypes, scan the
  // dense storage directly. Strict equality runs no user code.
  ld(C,R,ARRAY_METHOD_OBJ)
  invoke(Larray_plain)
  ne 4f
  ld(B,R,ARRAY_METHOD_X)
  big_test B,D
  eq 4f
  // Equal numbers share bits except for zeros and NaN.
  imm(D,Tag)
  cmp B,D
  hs 5f
  mov D,B
  shlq(D,1)
  cmp D,0
  ne 1f
  imm(B,0)
1:
  imm(E,0xffe0000000000000)
  cmp D,E
  ls 5f
  ld(F,R,ARRAY_METHOD_ID)
  cmp F,ARRAY_METHOD_includes
  ne Larray_minus_one
  ld(F,C,0)
  ld(G,C,16)
  imm(H,Tag)
  jump 2f
1:
  mov T,A
  shlq(T,3)
  plus(T,G)
  ld(B,T,0)
  plus(A,1)
  cmp B,H
  hs 2f
  shlq(B,1)
  cmp B,E
  hi Larray_true
2:
  cmp A,F
  lo 1b
  jump Larray_false
5:
  ld(F,R,ARRAY_METHOD_STOP)
  ld(G,R,ARRAY_METHOD_STEP)
  tagged H,ArrayHole
  ld(E,R,ARRAY_METHOD_ID)
  cmp E,ARRAY_METHOD_includes
  ne 1f
  imm(H,Tag)
1:
  cmp A,F
  eq Larray_not_found
  mov E,H
  ld(D,C,0)
  cmp A,D
  hs 2f
  ld(D,C,16)
  mov T,A
  shlq(T,3)
  plus(T,D)
  ld(E,T,0)
  tagged D,ArrayHole
  cmp E,D
  ne 2f
  mov E,H
2:
  cmp E,B
  eq 8f
  imm(D,StrTag)
  cmp E,D
  hs 3f
  cmp B,0
  ne 7f
  shlq(E,1)
  cmp E,0
  eq 8f
  jump 7f
3:
  cmp B,D
  lo 7f
  imm(D,ArrTag)
  cmp E,D
  hs 7f
  cmp B,D
  hs 7f
  // Views and ropes are not the address of their bytes.
  if_rope E,4f
  if_rope B,4f
  mov D,B
  untag D
  untag E
2:
  byte(t,E,0)
  byte(g,D,0)
  cmp T,G
  ne 6f
  plus(E,1)
  plus(D,1)
  cmp T,0
  ne 2b
  jump 8f
6:
  ld(G,R,ARRAY_METHOD_STEP)
7:
  plus(A,G)
  jump 1b
Larray_scan_found:
8:
  st(A,R,ARRAY_METHOD_I)
  jump 9f
Larray_scan_generic:
4:
  st(A,R,ARRAY_METHOD_I)
  ld(B,R,ARRAY_METHOD_STOP)
  cmp A,B
  eq Larray_not_found
  invoke(Larray_read)
  ld(C,R,ARRAY_METHOD_ID)
  cmp C,ARRAY_METHOD_includes
  ne 5f
  array_method_present
  ld(B,R,ARRAY_METHOD_X)
  imm(C,Tag)
  cmp A,C
  hs 6f
  cmp B,C
  hs 6f
  mov D,A
  shlq(D,1)
  mov E,B
  shlq(E,1)
  imm(C,0xffe0000000000000)
  cmp D,C
  ls 6f
  cmp E,C
  hi Larray_true
  jump 6f
5:
  tagged D,ArrayHole
  cmp A,D
  eq 7f
  ld(B,R,ARRAY_METHOD_X)
6:
  imm(C,StrictEq)
  invoke(Lbinary)
  tagged B,3
  cmp A,B
  ne 7f
9:
  ld(C,R,ARRAY_METHOD_ID)
  cmp C,ARRAY_METHOD_includes
  eq Larray_true
  jump Larray_found
7:
  ld(A,R,ARRAY_METHOD_I)
  ld(B,R,ARRAY_METHOD_STEP)
  plus(A,B)
  jump 4b
Larray_not_found:
  ld(C,R,ARRAY_METHOD_ID)
  cmp C,ARRAY_METHOD_includes
  eq Larray_false
  jump Larray_minus_one

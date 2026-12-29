// The keys of a layout need their counts.
.p2align 3
.set Lunscopable_names,.+STR_HEAD
  js_text_row Lunscopable_at,"at"
  js_text_row Lunscopable_copyWithin,"copyWithin"
  js_text_row Lunscopable_entries,"entries"
  js_text_row Lunscopable_fill,"fill"
  js_text_row Lunscopable_find,"find"
  js_text_row Lunscopable_findIndex,"findIndex"
  js_text_row Lunscopable_findLast,"findLast"
  js_text_row Lunscopable_findLastIndex,"findLastIndex"
  js_text_row Lunscopable_flat,"flat"
  js_text_row Lunscopable_flatMap,"flatMap"
  js_text_row Lunscopable_includes,"includes"
  js_text_row Lunscopable_keys,"keys"
  js_text_row Lunscopable_toReversed,"toReversed"
  js_text_row Lunscopable_toSorted,"toSorted"
  js_text_row Lunscopable_toSpliced,"toSpliced"
  js_text_row Lunscopable_values,"values"
  js_text_row Lunscopable_end,""
Larray_names:
  .byte 0,1
  .asciz "push"
  .byte 1,1
  .asciz "join"
  .byte 2,0
  .asciz "pop"
  .byte 3,0
  .asciz "shift"
  .byte 4,1
  .asciz "unshift"
  .byte 5,0
  .asciz "reverse"
  .byte 6,2
  .asciz "slice"
  .byte 7,1
  .asciz "fill"
  .byte 8,2
  .asciz "copyWithin"
  .byte 9,1
  .asciz "at"
  .byte 10,1
  .asciz "includes"
  .byte 11,1
  .asciz "indexOf"
  .byte 12,1
  .asciz "lastIndexOf"
  .byte 13,1
  .asciz "map"
  .byte 14,1
  .asciz "filter"
  .byte 15,1
  .asciz "some"
  .byte 16,1
  .asciz "every"
  .byte 17,1
  .asciz "forEach"
  .byte 18,1
  .asciz "reduce"
  .byte 19,1
  .asciz "reduceRight"
  .byte 20,1
  .asciz "find"
  .byte 21,1
  .asciz "findIndex"
  .byte 22,1
  .asciz "findLast"
  .byte 23,1
  .asciz "findLastIndex"
  .byte 24,1
  .asciz "concat"
  .byte 25,2
  .asciz "splice"
  .byte 26,0
  .asciz "toReversed"
  .byte 27,2
  .asciz "with"
  .byte 28,1
  .asciz "flatMap"
  .byte 29,0
  .asciz "flat"
  .byte 30,2
  .asciz "toSpliced"
  .byte 31,1
  .asciz "sort"
  .byte 32,1
  .asciz "toSorted"
  .byte 33,0
  .asciz "toString"
  .byte 34,0
  .asciz "values"
  .byte 35,0
  .asciz "keys"
  .byte 36,0
  .asciz "entries"
  .byte 37,0
  .asciz "toLocaleString"
  .byte 255
Larray_names_end:
.p2align 2

// One frame holds the fixed iteration bounds and the live receiver.
#define ARRAY_METHOD_OBJ   0
#define ARRAY_METHOD_LEN   8
#define ARRAY_METHOD_ID    16
#define ARRAY_METHOD_N     24
#define ARRAY_METHOD_ARGS  32
#define ARRAY_METHOD_X     40
#define ARRAY_METHOD_Y     48
#define ARRAY_METHOD_Z     56
#define ARRAY_METHOD_I     64
#define ARRAY_METHOD_STOP  72
#define ARRAY_METHOD_STEP  80
#define ARRAY_METHOD_OUT   88
#define ARRAY_METHOD_ITEM  96
#define ARRAY_METHOD_POS   104
#define ARRAY_METHOD_START 112
#define ARRAY_METHOD_COUNT 120
#define ARRAY_METHOD_AUX   128
#define ARRAY_METHOD_DEST  136
#define ARRAY_METHOD_SRC   144
#define ARRAY_METHOD_EXTRA 152
#define ARRAY_METHOD_CUSTOM 160
#define ARRAY_METHOD_FILLED 168
#define ARRAY_METHOD_VIEW 176
#define ARRAY_METHOD_FRAME 192
// The fields of a sort that it shares with other methods
#define SORT_UNDEFINED ARRAY_METHOD_Z // number of undefined values
#define SORT_CHECK ARRAY_METHOD_ITEM // test in this pass, see SORT_*
#define SORT_TEST  ARRAY_METHOD_N    // test that waits for a comparison
#define SORT_HITS  ARRAY_METHOD_STEP // pairs of this pass that passed it
#define SORT_ORDERED  1 // the right run follows the left one
#define SORT_REVERSED 2 // the left run follows the right one

.macro array_method_number reg
#ifdef __aarch64__
  scvtf d0,\reg
#else
  cvtsi2sd xmm0,\reg
#endif
  fpout(\reg)
.endm

// Copying F arguments from D into array base. One number at most keeps the
// slots of an x64 array known as doubles.
.macro array_method_widen base
#ifndef __aarch64__
  test F,F
  jz 992f
  cmp F,1
  jne 991f
  mov T,Tag
  cmp [D-16],T
  jb 992f
991:
  and dword ptr [\base+ARR_CAPACITY],~DOUBLE_ELEMENTS
992:
#endif
.endm
.macro array_method_copy_args
  jz(F,2f)
1:
  minus(D,16)
  ld(A,D,0)
  st(A,H,0)
  plus(H,8)
  minus(F,1)
  jnz(F,1b)
2:
.endm

Larray_methods:
#ifdef __aarch64__
  // A plain array with a present last element needs no property walk
  // to read, delete and shorten it.
  cmp C,ARRAY_METHOD_pop
  ne 1f
  eor B,A,ARRAY_TAG
  sub E,B,S
  cmp E,SCRIPT_SIZE
  hs 3f
  ldp G,H,[B]
  tst H,-SEALED_FLAG
  ne 3f
  ldp E,T,[B,16]
  cbnz T,3f
  cbz G,2f
  sub G,G,1
  ldr H,[E,G,lsl 3]
  add T,JS_TAG,ArrayHole
  cmp H,T
  eq 3f
  str T,[E,G,lsl 3]
  str G,[B]
  mov A,H
  ret
2:
  mov A,JS_TAG
  ret
#else
  cmp C,ARRAY_METHOD_pop
  ne 1f
  mov B,ArrTag
  xor B,A
  mov E,B
  sub E,S
  cmp E,SCRIPT_SIZE
  jae 3f
  test dword ptr [B+ARR_CAPACITY],FROZEN_FLAG+LENGTH_LOCK+SEALED_FLAG
  jnz 3f
  cmp qword ptr [B+ARR_BACKING],0
  jne 3f
  mov G,[B+ARR_LENGTH]
  mov H,Tag
  test G,G
  jz 2f
  dec G
  mov E,[B+ARR_ELEMENTS]
  mov H,[E+G*8]
  mov T,Tag+ArrayHole
  cmp H,T
  je 3f
  mov [E+G*8],T
  mov [B+ARR_LENGTH],G
2:
  mov A,H
  array_value A
  ret
#endif
1:
  // Append in place only when every store is an ordinary new element.
  cmp C,ARRAY_METHOD_push
  ne 3f
#ifdef __aarch64__
  eor B,A,ARRAY_TAG
  sub E,B,S
  cmp E,SCRIPT_SIZE
  hs 3f
  ldp H,E,[B]
  ldp x9,T,[B,16]
  tst E,-SEALED_FLAG
  ne 3f
  cbnz T,3f
  ldr G,[S,INDEXED_PROTO]
  cbnz G,3f
  add G,H,F
  mov T,DENSE_MAX
  cmp G,T
  hi 3f
  cmp G,E
  ls 1f
  // Reserve the whole batch before publishing its new length.
  keep(D,G)
  keep(F,x30)
  mov C,B
  sub B,G,1
  mov D,E
  mov E,x9
  mov F,H
  mov G,0
  bl Lgrow_elements
  mov B,C
  mov H,F
  mov x9,E
  take(F,x30)
  take(D,G)
1:
  str G,[B]
  add H,x9,H,lsl 3
#else
  mov B,A
  imm(E,ArrTag)
  minus(B,E)
  mov H,B
  minus(H,S)
  cmp H,SCRIPT_SIZE
  hs 3f
  mov de,[B+ARR_CAPACITY]
  and de,~DOUBLE_ELEMENTS
  cmp E,SEALED_FLAG
  jae 3f
  ld(G,B,0)
  mov H,G
  plus(G,F)
  cmp G,E
  hi 3f
  ld(E,B,24)
  ld(T,S,INDEXED_PROTO)
  bits(E,T)
  cmp E,0
  ne 3f
  array_method_widen B
  st(G,B,0)
  ld(E,B,16)
  shlq(H,3)
  plus(H,E)
#endif
  array_method_copy_args
  mov A,G
  array_method_number A
  ret
3:
  imm(E,0)
Ltyped_array_methods:
  entry
  check_stack
  cmp C,ArrayValues
  lo 1f
  cmp C,ArrayEntries
  ls Larray_iterator
1:
  minus(SP,ARRAY_METHOD_FRAME)
  mov R,SP
  st(E,R,ARRAY_METHOD_VIEW)
  st(A,R,ARRAY_METHOD_OBJ)
  st(C,R,ARRAY_METHOD_ID)
  st(F,R,ARRAY_METHOD_N)
  st(D,R,ARRAY_METHOD_ARGS)
  imm(B,0)
  st(B,R,ARRAY_METHOD_CUSTOM)
  st(B,R,ARRAY_METHOD_FILLED)
  imm(B,Tag)
  st(B,R,ARRAY_METHOD_X)
  st(B,R,ARRAY_METHOD_Y)
  st(B,R,ARRAY_METHOD_Z)
  st(B,R,ARRAY_METHOD_OUT)
  cmp F,0
  eq 1f
  ld(B,D,-16)
  st(B,R,ARRAY_METHOD_X)
  cmp F,1
  eq 1f
  ld(B,D,-32)
  st(B,R,ARRAY_METHOD_Y)
  cmp F,2
  eq 1f
  ld(B,D,-48)
  st(B,R,ARRAY_METHOD_Z)
1:
  imm(B,Tag)
  mov E,A
  minus(E,B)
  cmp E,1
  ls Lthrow_array_receiver
  imm(E,ArrTag)
  cmp A,E
  hs 3f
  imm(C,Wrap)
  invoke(Lunary)
  st(A,R,ARRAY_METHOD_OBJ)
  ld(C,R,ARRAY_METHOD_ID)
3:
  cmp C,ARRAY_METHOD_toString
  eq Larray_to_string
  cmp C,ARRAY_METHOD_concat
  eq Larray_concat
  cmp C,ARRAY_METHOD_locale
  eq 2f
  cmp C,ARRAY_METHOD_sort
  lo 2f
  ld(A,R,ARRAY_METHOD_X)
  imm(B,Tag)
  cmp A,B
  eq 1f
  invoke(Lcallable)
  ne Lthrow_comparator
1:
  ld(A,R,ARRAY_METHOD_OBJ)
2:
  ld(B,R,ARRAY_METHOD_VIEW)
  cmp B,0
  eq 1f
  ld(A,B,TYPED_COUNT)
  jump 2f
1:
  invoke(Larray_length)
2:
  st(A,R,ARRAY_METHOD_LEN)
  st(A,R,ARRAY_METHOD_STOP)
  imm(B,0)
  st(B,R,ARRAY_METHOD_I)
  st(B,R,ARRAY_METHOD_POS)
  st(B,R,ARRAY_METHOD_EXTRA)
  imm(B,1)
  st(B,R,ARRAY_METHOD_STEP)
  ld(C,R,ARRAY_METHOD_ID)
  // Go to the method with A = length and C = id.
  addr(E,Larray_entries)
#ifdef __aarch64__
  sub F,C,ARRAY_METHOD_push
  ldrsw F,[E,F,lsl 2]
#else
  movsxd F,dword ptr [E+C*4-ARRAY_METHOD_push*4]
#endif
  plus(E,F)
  goto(E)
.macro array_entry first,last,label
  .rept \last-\first+1
    .long \label-Larray_entries
  .endr
.endm
Larray_entries:
  array_entry ARRAY_METHOD_push,ARRAY_METHOD_push,Larray_push
  array_entry ARRAY_METHOD_join,ARRAY_METHOD_join,Larray_join
  array_entry ARRAY_METHOD_pop,ARRAY_METHOD_unshift,Larray_splice
  array_entry ARRAY_METHOD_reverse,ARRAY_METHOD_reverse,Larray_reverse
  array_entry ARRAY_METHOD_slice,ARRAY_METHOD_slice,Larray_slice
  array_entry ARRAY_METHOD_fill,ARRAY_METHOD_fill,Larray_fill
  array_entry ARRAY_METHOD_copyWithin,ARRAY_METHOD_copyWithin,Larray_copy
  array_entry ARRAY_METHOD_at,ARRAY_METHOD_at,Larray_at
  array_entry ARRAY_METHOD_includes,ARRAY_METHOD_lastIndexOf,Larray_search
  array_entry ARRAY_METHOD_map,ARRAY_METHOD_findLastIndex,Larray_callback
  array_entry ARRAY_METHOD_concat,ARRAY_METHOD_concat,Larray_concat
  array_entry ARRAY_METHOD_splice,ARRAY_METHOD_splice,Larray_splice
  array_entry ARRAY_METHOD_toReversed,ARRAY_METHOD_toReversed,Larray_copy_array
  array_entry ARRAY_METHOD_with,ARRAY_METHOD_with,Larray_at
  array_entry ARRAY_METHOD_flatMap,ARRAY_METHOD_flatMap,Larray_callback
  array_entry ARRAY_METHOD_flat,ARRAY_METHOD_flat,Larray_flat
  array_entry ARRAY_METHOD_toSpliced,ARRAY_METHOD_toSpliced,Larray_splice
  array_entry ARRAY_METHOD_sort,ARRAY_METHOD_sort,Larray_sort_two
  array_entry ARRAY_METHOD_toSorted,ARRAY_METHOD_toSorted,Larray_sort
  .rept ARRAY_METHOD_locale-ARRAY_METHOD_toString
    .long Larray_to_string-Larray_entries
  .endr
  array_entry ARRAY_METHOD_locale,ARRAY_METHOD_locale,Larray_join

Larray_sort_two:
  // Fewer than two elements have an order.
  cmp A,1
  hi Larray_sort

Larray_receiver:
  ld(A,R,ARRAY_METHOD_OBJ)
  jump Larray_done
Larray_out:
  ld(A,R,ARRAY_METHOD_OUT)
  jump Larray_done
Larray_undefined:
  imm(A,Tag)
  jump Larray_done
Larray_false:
  tagged A,2
  jump Larray_done
Larray_true:
  tagged A,3
  jump Larray_done
Larray_minus_one:
  imm(A,-1)
Larray_return_number:
  array_method_number A
Larray_done:
  mov SP,R
  plus(SP,ARRAY_METHOD_FRAME)
  leave

#include "array_methods_read.inc"
#include "array_methods_search.inc"
#include "array_methods_write.inc"
#include "array_methods_splice.inc"
#include "array_methods_join_sort.inc"
#include "array_sort_text.inc"

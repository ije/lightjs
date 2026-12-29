// Keep records linked in both directions. Yield in source order and close
// in reverse order, including when a later source fails to open.
Literator_zip:
  entry
  check_stack
  cmp F,0
  eq Lthrow_no_iterable
  ld(A,D,-16)
  invoke(Lis_object)
  lo Lthrow_not_object
  keep(A,C)
  imm(B,Tag)
  cmp F,2
  lo 1f
  ld(B,D,-32)
1:
  keep(B,B)
  imm(B,ITER_HELPER_SIZE)
  invoke(Lallocate_object)
  mov R,C
  take(B,E)
  take(E,F)
  st(E,R,ITER_HELPER_SRC)
  st(F,R,ITER_HELPER_OP)
  imm(A,0)
  st(A,R,ITER_HELPER_ARG)
  st(A,R,ITER_HELPER_INDEX)
  st(A,R,ITER_HELPER_OUT)
  st(A,R,ITER_HELPER_STATE)
  st(A,R,ITER_HELPER_KIND)
  st(A,R,ITER_HELPER_INNER+24)
  st(A,R,ITER_HELPER_REC)
  imm(A,IterNext)
  st(A,R,8)
  invoke(Literator_child)
  imm(A,Tag)
  st(A,R,ITER_HELPER_ITEM)
  cmp B,A
  eq 4f
  mov A,B
  invoke(Lis_object)
  lo Lthrow_not_object
  keep(B,B)
  addr(A,Lzip_mode_key)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  take(B,C)
  imm(C,Tag)
  cmp A,C
  eq 4f
  imm(C,StrTag)
  cmp A,C
  lo Lthrow_option_value
  imm(C,ArrTag)
  cmp A,C
  hs Lthrow_option_value
  flat_leaf
  untag A
  keep(A,B)
  addr(B,Lzip_shortest)
  system(strcmp)
  cmp A,0
  ne 2f
  plus(SP,16)
  jump 4f
2:
  ld(A,SP,0)
  addr(B,Lzip_strict)
  system(strcmp)
  cmp A,0
  ne 3f
  plus(SP,16)
  imm(A,2)
  st(A,R,ITER_HELPER_ARG)
  jump 4f
3:
  ld(A,SP,0)
  addr(B,Lzip_longest)
  system(strcmp)
  cmp A,0
  ne Lthrow_option_value
  take(A,B)
  imm(A,1)
  st(A,R,ITER_HELPER_ARG)
  addr(A,Lzip_padding_key)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  imm(B,Tag)
  cmp A,B
  eq 4f
  invoke(Lis_object)
  lo Lthrow_not_object
  st(A,R,ITER_HELPER_ITEM)
4:
  addr(A,Lzip_open_failed)
  protect
  ld(C,R,ITER_HELPER_OP)
  cmp C,IterZip
  ne Lzip_keyed
  mov B,R
  plus(B,ITER_HELPER_REC)
  invoke(Literation_open)
1:
  mov B,R
  plus(B,ITER_HELPER_REC)
  invoke(Literation_next)
  cmp B,0
  eq 2f
  st(B,R,ITER_HELPER_INNER+24)
  imm(B,0)
  invoke(Lzip_add)
  imm(B,0)
  st(B,R,ITER_HELPER_INNER+24)
  jump 1b
2:
  imm(A,0)
  st(A,R,ITER_HELPER_KIND)
  ld(A,R,ITER_HELPER_ITEM)
  imm(B,Tag)
  cmp A,B
  eq Lzip_ready
  st(A,R,ITER_HELPER_SRC)
  st(B,R,ITER_HELPER_NEXT)
  imm(A,0)
  st(A,R,ITER_HELPER_REC)
  mov B,R
  plus(B,ITER_HELPER_REC)
  invoke(Literation_open)
  ld(E,R,ITER_HELPER_INDEX)
3:
  cmp E,0
  eq 4f
  keep(E,E)
  mov B,R
  plus(B,ITER_HELPER_REC)
  invoke(Literation_next)
  take(E,F)
  cmp B,0
  eq Lzip_ready
  st(A,E,40)
  ld(E,E,56)
  jump 3b
4:
  mov B,R
  plus(B,ITER_HELPER_REC)
  invoke(Literation_close)
  jump Lzip_ready

Lzip_keyed:
  ld(A,R,ITER_HELPER_SRC)
  imm(C,DefineMany)
  invoke(Lunary)
  untag A
  ld(B,A,0)
  ld(A,A,16)
  shlq(B,3)
  plus(B,A)
1:
  cmp A,B
  eq 3f
  ld(C,A,0)
  plus(A,8)
  keep(A,B)
  keep(C,C)
  mov A,C
  ld(B,R,ITER_HELPER_SRC)
  imm(C,Enumerable)
  invoke(Lbinary)
  tagged B,3
  cmp A,B
  ne 2f
  ld(A,SP,0)
  ld(B,R,ITER_HELPER_SRC)
  imm(C,At)
  invoke(Lbinary)
  imm(B,Tag)
  cmp A,B
  eq 2f
  ld(B,SP,0)
  invoke(Lzip_add)
2:
  plus(SP,16)
  take(A,B)
  jump 1b
3:
  ld(B,R,ITER_HELPER_ITEM)
  imm(C,Tag)
  cmp B,C
  eq Lzip_ready
  ld(E,R,ITER_HELPER_INDEX)
4:
  cmp E,0
  eq Lzip_ready
  keep(E,B)
  ld(A,E,32)
  imm(C,At)
  invoke(Lbinary)
  take(E,B)
  st(A,E,40)
  ld(E,E,56)
  jump 4b
Lzip_ready:
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  tag_object A,R
  leave

Lzip_add:
  entry
  invoke(Lis_object)
  lo Lthrow_not_object
  record_cell C,64
  st(B,C,32)
  imm(D,Tag)
  st(D,C,40)
  imm(D,0)
  st(D,C,56)
  keep(C,C)
  mov B,C
  invoke(Literator_flatten)
  take(C,D)
  ld(B,R,ITER_HELPER_OUT)
  st(B,C,48)
  st(C,R,ITER_HELPER_OUT)
  cmp B,0
  ne 1f
  st(C,R,ITER_HELPER_INDEX)
  leave
1:
  st(C,B,56)
  leave

Lzip_open_failed:
  keep(A,A)
  invoke(Lzip_close_all)
  take(A,B)
  ld(B,R,ITER_HELPER_INNER+24)
  cmp B,0
  eq Lraise
  jump Literator_abrupt

Lzip_close_all:
  entry
  imm(A,0)
  keep(A,A)
  ld(R,R,ITER_HELPER_OUT)
1:
  cmp R,0
  eq 2f
  addr(A,Lzip_close_next)
  protect
  mov B,R
  invoke(Literation_close)
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  jump 3f
Lzip_close_next:
  ld(B,SP,8)
  cmp B,0
  ne 3f
  st(A,SP,0)
  imm(B,1)
  st(B,SP,8)
3:
  ld(R,R,48)
  jump 1b
2:
  take(A,B)
  leave
Lzip_next:
  ld(E,R,ITER_HELPER_INDEX)
  cmp E,0
  eq Literator_complete
  ld(C,R,ITER_HELPER_OP)
  cmp C,IterZip
  ne 1f
  imm(C,91)
  invoke(Lunary)
  jump 2f
1:
  invoke(Lnew_object)
  tagged B,1
  st(B,C,PROTO)
2:
  st(A,R,ITER_HELPER_ITEM)
  imm(A,0)
  st(A,R,ITER_HELPER_INNER)
  st(A,R,ITER_HELPER_INNER+8)
  st(A,R,ITER_HELPER_INNER+16)
  addr(A,Lzip_step_failed)
  protect
  ld(E,R,ITER_HELPER_INDEX)
3:
  cmp E,0
  eq 8f
  ld(B,E,24)
  cmp B,0
  eq 5f
  keep(E,E)
  st(E,R,ITER_HELPER_INNER+16)
  mov B,E
  ld(C,R,ITER_HELPER_INNER+8)
  ld(D,R,ITER_HELPER_ARG)
  cmp D,2
  ne 2f
  // After the end of the first iterator, the others only need to be at theirs.
  jz(C,2f)
  invoke(Literator_skip_step)
  imm(B,1)
  xorq(B,A)
  jump 1f
2:
  invoke(Literation_next)
1:
  imm(C,0)
  st(C,R,ITER_HELPER_INNER+16)
  take(E,F)
  cmp B,0
  eq 4f
  ld(C,R,ITER_HELPER_ARG)
  cmp C,2
  ne 2f
  ld(C,R,ITER_HELPER_INNER+8)
  cmp C,0
  ne Lthrow_zip_length
2:
  st(B,R,ITER_HELPER_INNER)
  jump 6f
4:
  st(B,E,24)
  ld(C,R,ITER_HELPER_ARG)
  cmp C,0
  eq 9f
  cmp C,2
  ne 4f
  ld(C,R,ITER_HELPER_INNER)
  cmp C,0
  ne Lthrow_zip_length
4:
  imm(B,1)
  st(B,R,ITER_HELPER_INNER+8)
5:
  ld(A,E,40)
6:
  keep(E,E)
  ld(C,R,ITER_HELPER_OP)
  cmp C,IterZip
  ne 6f
  ld(B,R,ITER_HELPER_ITEM)
  imm(C,91)
  invoke(Lbinary)
  jump 7f
6:
  ld(B,E,32)
  ld(C,R,ITER_HELPER_ITEM)
  invoke(Lput_property)
7:
  take(E,F)
  ld(E,E,56)
  jump 3b
8:
  ld(B,R,ITER_HELPER_INNER)
  cmp B,0
  eq 9f
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  ld(A,R,ITER_HELPER_ITEM)
  jump Literator_yield
9:
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  invoke(Lzip_close_all)
  cmp B,0
  ne Lraise
  jump Literator_complete
Lzip_step_failed:
  ld(B,R,ITER_HELPER_INNER+16)
  cmp B,0
  eq 1f
  imm(C,0)
  st(C,B,24)
1:
  keep(A,A)
  invoke(Lzip_close_all)
  take(A,B)
  jump Lraise

Literator_dispose:
  mov B,A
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
  ls 1f
  invoke(Lcallable)
  ne Lthrow_callback
  keep(A,B)
  mov B,SP
  imm(A,0)
  invoke(Ldispatch)
1:
  imm(A,Tag)
  jump Ldispatch_done

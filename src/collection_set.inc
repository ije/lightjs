// Set methods such as union and isSubsetOf.

Lhas_key: .asciz "has"
.p2align 2
#define SET_UNION 8
#define SET_INTERSECTION 9
#define SET_DIFFERENCE 10
#define SET_SYMMETRIC 11
#define SET_SUBSET 12
#define SET_SUPERSET 13
#define SET_DISJOINT 14

// Internal Set add/has/delete and Map get already have a checked receiver.
Lset_intrinsic:
  entry
  check_stack 1
  keep(K,D)
  mov R,SP
  mov C,A
  mask(C,15)
  untag B
  mov G,E
  jump Lcollection_key

// Frame holds this, operation, other, size, has, keys, result, cursor,
// current key, receiver size and a 32-byte iterator record.
Lset_operation:
  cmp F,0
  eq Lthrow_type_error
  ld(E,D,-16)
  keep(A,C)
  mov A,E
  invoke(Lis_object)
  take(A,C)
  lo Lthrow_type_error
  keep(R,R)
  minus(SP,112)
  mov R,SP
  st(A,R,0)
  st(C,R,8)
  st(E,R,16)
  mov B,E
  addr(A,Lsize_key)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  invoke(Lto_number)
  mov B,A
  shlq(B,1)
  imm(C,0xffe0000000000000)
  cmp B,C
  hi Lthrow_type_error
  invoke(Lstring_integer)
  cmp A,0
  negv Lthrow_range_error
  st(A,R,24)
  addr(A,Lhas_key)
  imm(C,StrTag)
  bits(A,C)
  ld(B,R,16)
  imm(C,At)
  invoke(Lbinary)
  invoke(Lcallable)
  ne Lthrow_type_error
  st(A,R,32)
  addr(A,Lkeys_key)
  imm(C,StrTag)
  bits(A,C)
  ld(B,R,16)
  imm(C,At)
  invoke(Lbinary)
  invoke(Lcallable)
  ne Lthrow_type_error
  st(A,R,40)
  ld(B,R,0)
  untag B
  ld(E,B,COLLECTION_SIZE)
  st(E,R,72)
  ld(D,R,24)
  ld(C,R,8)
  cmp C,SET_SUBSET
  ne 1f
  cmp E,D
  hi Lset_false
  jump Lset_scan_receiver
1:
  cmp C,SET_SUPERSET
  ne 2f
  cmp E,D
  lo Lset_false
  jump Lset_scan_other
2:
  cmp C,SET_DISJOINT
  ne 3f
  cmp E,D
  ls Lset_scan_receiver
  jump Lset_scan_other
3:
  literal Tag+NativeRef+SetCtor
  keep(A,A)
  mov B,SP
  imm(A,0)
  invoke(Lconstruct)
  plus(SP,16)
  st(A,R,48)
  ld(C,R,8)
  cmp C,SET_INTERSECTION
  eq 6f
  cmp C,SET_DIFFERENCE
  eq 4f
  invoke(Lset_open_other)
4:
  ld(B,R,0)
  untag B
  plus(B,COLLECTION_HEAD)
4:
  collection_step B,E,A
  cmp B,0
  eq 5f
  ld(E,B,COLLECTION_KEY)
  st(B,R,56)
  imm(A,0)
  ld(B,R,48)
  invoke(Lset_intrinsic)
  ld(B,R,56)
  jump 4b
5:
  ld(C,R,8)
  cmp C,SET_UNION
  eq Lset_other_next
  cmp C,SET_SYMMETRIC
  eq Lset_other_next
6:
  ld(E,R,72)
  ld(D,R,24)
  cmp E,D
  hi Lset_scan_other

Lset_scan_receiver:
  ld(B,R,0)
  ld(C,R,8)
  cmp C,SET_DIFFERENCE
  ne 1f
  ld(B,R,48)
1:
  untag B
  plus(B,COLLECTION_HEAD)
2:
  collection_step B,E,A
  cmp B,0
  eq Lset_complete
  ld(E,B,COLLECTION_KEY)
  st(B,R,56)
  st(E,R,64)
  ld(A,R,32)
  ld(B,R,16)
  keep(A,B)
  keep(E,E)
  mov B,SP
  imm(A,1)
  invoke(Ldispatch)
  plus(SP,32)
  invoke(Lis_truthy)
  ld(C,R,8)
  cmp C,SET_SUBSET
  ne 3f
  cmp A,0
  eq Lset_false
  jump 5f
3:
  cmp A,0
  eq 5f
  cmp C,SET_DISJOINT
  eq Lset_false
  imm(A,0)
  cmp C,SET_INTERSECTION
  eq 4f
  imm(A,2)
4:
  ld(B,R,48)
  ld(E,R,64)
  invoke(Lset_intrinsic)
5:
  ld(B,R,56)
  jump 2b

Lset_open_other:
  entry
  ld(A,R,40)
  ld(B,R,16)
  invoke(Literation_call)
  st(A,R,96)
  mov B,A
  addr(A,Literation_next_key)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  st(A,R,88)
  imm(A,2)
  st(A,R,104)
  leave

Lset_scan_other:
  invoke(Lset_open_other)
Lset_other_next:
1:
  mov B,R
  plus(B,80)
  invoke(Literation_next)
  cmp B,0
  eq Lset_complete
  st(A,R,64)
  mov E,A
  ld(C,R,8)
  cmp C,SET_UNION
  eq 4f
  cmp C,SET_DIFFERENCE
  eq 5f
  ld(B,R,0)
  imm(A,1)
  invoke(Lset_intrinsic)
  ld(E,R,64)
  ld(C,R,8)
  tagged D,3
  cmp A,D
  ne 3f
  cmp C,SET_SUPERSET
  eq 1b
  cmp C,SET_DISJOINT
  eq 7f
  cmp C,SET_SYMMETRIC
  eq 5f
  jump 4f
3:
  cmp C,SET_SUPERSET
  eq 7f
  cmp C,SET_SYMMETRIC
  ne 1b
4:
  imm(A,0)
  jump 6f
5:
  imm(A,2)
6:
  ld(B,R,48)
  invoke(Lset_intrinsic)
  jump 1b
7:
  mov B,R
  plus(B,80)
  invoke(Literation_close)
Lset_false:
  literal Tag+2
  jump Lset_finish
Lset_complete:
  ld(C,R,8)
  literal Tag+3
  cmp C,SET_SUBSET
  hs Lset_finish
  ld(A,R,48)
Lset_finish:
  ld(R,R,112)
  jump Ldispatch_done

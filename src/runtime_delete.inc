// Property deletion.

Ldelete_native:
  take(A,B)
  mov C,B
  mov B,A
  invoke(Lnative_object)
  jump Ldelete_property
Ldelete_array:
  imm(C,ErrorTag)
  cmp B,C
  hs Ldelete_object
  mov C,B
  mov B,A
  invoke(Larray_index)
  cmp D,-2
  eq Lreturn_false
  untag C
  cmp D,-1
  ne Ldelete_element
Ldelete_backing:
  ld(C,C,ARR_BACKING)
  cmp C,0
  eq Lreturn_true
  jump Ldelete_property
Ldelete_element:
  ld(E,C,ARR_LENGTH)
  cmp D,E
  hs Ldelete_backing
  array_widen C
  ld(E,C,ARR_ELEMENTS)
  shlq(D,3)
  plus(D,E)
  literal Tag+ArrayHole
  ld(E,D,0)
  cmp E,A
  eq Ldelete_backing
  ld(E,C,ARR_CAPACITY)
  mask(E,FROZEN_FLAG)
  cmp E,0
  ne Lreturn_false
  ld(E,C,ARR_CAPACITY)
  mask(E,SEALED_FLAG)
  cmp E,0
  ne Lreturn_false
  st(A,D,0)
  jump Lreturn_true
Ldelete_object:
  imm(C,ObjTag)
  cmp B,C
  lo Lthrow_type_error
  mov C,B
  mov B,A
  mov D,C
  untag D
  ld(D,D,OBJ_KIND)
  cmp D,TypedMarker
  ne Ldelete_property
  invoke(Ltyped_index)
  cmp D,0
  negv Ldelete_property
  untag C
  ld(E,C,TYPED_COUNT)
  cmp D,E
  lo Lreturn_false
  jump Lreturn_true
Ldelete_property:
  invoke(Lfind_own)
  cmp D,0
  eq Lreturn_true
  ld(E,D,PROP_FLAGS)
  mask(E,CONFIG)
  cmp E,0
  eq Lreturn_false
  invalidate_prototype C
  invalidate_iteration D,E
  ld(E,S,REALM_ROOT)
  imm(F,0)
  st(F,E,INDEX_OWNER)
  st(F,E,READ_OWNER)
  forget_members E,F
  mov F,S
  plus(F,REGEXP_PROTO)
  cmp C,F
  ne 2f
  imm(F,0)
  st(F,S,REGEXP_EXEC_SLOT)
2:
  // Finding the previous descriptor takes a walk, so an indexed object
  // keeps dead ones until they outnumber the rest.
  ld(E,C,NONEXT)
  cmp E,8
  negv Ldelete_find_link
  mask(E,-8)
  dead_key F,G
  st(F,D,PROP_KEY)
  imm(F,Tag)
  st(F,D,PROP_VALUE)
  st(F,D,PROP_SETTER)
  ld(F,E,IX_BALANCE)
  minus(F,2)
  st(F,E,IX_BALANCE)
  cmp F,0
  negv Ldelete_compact
  jump Lreturn_true
Ldelete_compact:
  mov R,C
  ld(E,R,NONEXT)
  mask(E,1)
  st(E,R,NONEXT)
  invoke(Lindex_compact)
  jump Lreturn_true
// C points to the link to rewrite, initially the object head.
Ldelete_find_link:
  ld(E,C,0)
  cmp E,D
  eq Ldelete_unlink
  mov C,E
  jump Ldelete_find_link
Ldelete_unlink:
  ld(E,D,PROP_NEXT)
  st(E,C,0)
  jump Lreturn_true

// Private elements are own slots, never inherited and never proxy traps.
Lprivate_read:
  mov C,B
  mov B,A
  imm(R,At)
  jump Lprivate_element
Lprivate_has:
  mov C,A
  imm(R,InOp)
  jump Lprivate_element
Lprivate_write:
  imm(R,61)
Lprivate_element:
  keep(C,R)
  // An instance method is found through the brand of its class.
  mov E,B
  cell_ptr E
  ld(D,E,SYMBOL_BRAND)
  imm(R,0)
  jz(D,1f)
  mov B,D
  ld(R,E,SYMBOL_METHOD)
1:
  imm(D,ObjTag)
  cmp C,D
  hs 1f
  imm(D,ArrTag)
  cmp C,D
  lo 3f
  imm(D,ErrorTag)
  cmp C,D
  hs 2f
  untag C
  ld(C,C,24)
  cmp C,0
  eq 2f
1:
  untag C
  invoke(Lscan_own)
  jz(R,4f)
  jz(D,4f)
  ld(D,D,PROP_VALUE)
  plus(D,R)
  minus(D,PROP_VALUE)
  jump 4f
3:
  keep(A,B)
  mov A,C
  invoke(Lcallable)
  take(A,B)
  ne Lthrow_type_error
  invoke(Lnative_object)
  jump 1b
2:
  imm(D,0)
4:
  take(C,R)
  cmp R,InOp
  ne 1f
  cmp D,0
  ne Lreturn_true
  jump Lreturn_false
1:
  cmp D,0
  eq Lthrow_type_error
  ld(E,D,24)
  mov F,E
  mask(F,ACCESSOR)
  cmp F,0
  ne 2f
  cmp R,At
  ne 1f
  ld(A,D,16)
  leave
1:
  mask(E,WRITABLE)
  cmp E,0
  eq Lthrow_type_error
  st(A,D,16)
  leave
2:
  imm(F,Tag)
  cmp R,At
  ne 3f
  ld(A,D,16)
  cmp A,F
  eq Lthrow_type_error
  keep(A,C)
  mov B,SP
  imm(A,0)
  invoke(Ldispatch)
  plus(SP,16)
  leave
3:
  ld(E,D,32)
  cmp E,F
  eq Lthrow_type_error
  keep(E,C)
  keep(A,A)
  mov B,SP
  imm(A,1)
  invoke(Ldispatch)
  take(A,B)
  plus(SP,16)
  leave

Lwith_object:
  imm(B,Tag)
  mov C,A
  minus(C,B)
  cmp C,1
  ls Lthrow_to_object
  st(B,S,COMPLETION)
  jump Lto_object

// Extend only references compiled under a with statement. Retain a copy
// of the spelling independently of the ordinary lexical fallback.
Lwith_resolve:
  entry
  ld(A,R,40)
1:
  ld(B,R,64)
  cmp A,B
  eq Lreturn_undefined
  ld(B,A,24)
  ld(C,A,32)
  cmp C,0
  negv 10f
  ld(D,R,56)
  minus(D,C)
  mov F,K
3:
  cmp D,0
  eq 3f
  ld(G,F,SELF)
  ld(F,F,PARENT)
  cmp F,0
  eq Lthrow_undefined_with
  minus(D,1)
  cmp D,0
  ne 3b
  ld(E,S,WITH_CLOSURES)
8:
  cmp E,0
  eq 3f
  ld(H,E,8)
  cmp H,G
  ne 9f
  ld(H,E,16)
  cmp H,A
  ne 9f
  ld(B,E,24)
  jump 8f
9:
  ld(E,E,0)
  jump 8b
3:
  cmp C,0
  ne 4f
  mov F,S
4:
  plus(B,F)
  ld(B,B,0)
8:
  keep(A,B)
  mov A,B
  ld(B,R,48)
  imm(C,InOp)
  invoke(Lbinary)
  tagged B,3
  cmp A,B
  ne 6f
  literal Tag+IteratorSymbol+11
  ld(B,SP,8)
  imm(C,At)
  invoke(Lbinary)
  imm(B,ArrTag)
  cmp A,B
  hs 5f
  invoke(Lcallable)
  ne 7f
5:
  mov B,A
  ld(A,R,48)
  imm(C,At)
  invoke(Lbinary)
  invoke(Lis_truthy)
  cmp A,0
  eq 7f
6:
  take(A,B)
  ld(A,A,0)
  jump 1b
7:
  take(B,A)
  leave
10:
  // A captured VM environment lives in a closure context.
  mov F,K
11:
  ld(F,F,PARENT)
  plus(C,1)
  jnz(C,11b)
  ld(G,A,16)
  jz(G,4b)
  // A sloppy eval declaration object contributes only its own bindings.
  plus(B,F)
  ld(B,B,0)
  keep(A,B)
  imm(C,Tag)
  cmp B,C
  eq 6b
  ld(A,R,48)
  imm(C,HasOwn)
  invoke(Lbinary)
  tagged B,3
  cmp A,B
  eq 7b
  jump 6b

// GetBindingValue and SetMutableBinding must check the property again,
// since a getter, proxy trap or the RHS can delete it after resolution.
Lwith_runtime:
  cmp C,4
  eq 2f
  cmp C,3
  ne 1f
  mov E,B
  imm(C,0)
  jump 2f
1:
  keep(B,C)
  invoke(Lwith_resolve)
  take(B,C)
  cmp C,2
  eq Lreturn_value
  mov E,A
2:
  imm(A,Tag)
  cmp E,A
  ne 3f
  mov A,R
  invoke(Llate_plain)
  imm(B,Tag)
  leave
3:
  ld(D,R,32)
  mask(D,-32769)
  cmp D,Delete
  ne 4f
  mov B,E
  ld(A,R,48)
  imm(C,Delete)
  invoke(Lbinary)
  leave
4:
  keep(B,C)
  keep(E,D)
  mov A,E
  ld(B,R,48)
  imm(C,InOp)
  invoke(Lbinary)
  take(E,D)
  take(B,C)
  tagged F,3
  cmp A,F
  eq 5f
  cmp D,STRICT_FN
  eq Lthrow_undefined_with
  cmp C,0
  eq Lreturn_undefined
5:
  cmp C,0
  ne 6f
  keep(E,E)
  mov B,E
  ld(A,R,48)
  imm(C,At)
  invoke(Lbinary)
  take(B,C)
  leave
6:
  mov A,B
  ld(B,R,48)
  mov C,E
  keep(E,E)
  invoke(Lset_index_value)
  take(E,F)
  cmp D,-1
  ne Lreturn_value
  ld(D,R,32)
  mask(D,STRICT_FN)
  cmp D,0
  ne Lthrow_denied_with
  leave

// Intrinsic shortcuts can also be ordinary identifiers.
Lwith_capture:
  ld(C,A,32)
  mov D,K
  cmp C,0
  ne 1f
  mov D,S
1:
  record_cell E,32,KIND_TABLE
  ld(F,S,WITH_CLOSURES)
  st(F,E,0)
  st(B,E,8)
  st(A,E,16)
  ld(F,A,24)
  plus(F,D)
  ld(F,F,0)
  st(F,E,24)
  st(E,S,WITH_CLOSURES)
  ld(A,A,0)
  cmp A,0
  eq 2f
  ld(F,A,32)
  cmp F,C
  eq 1b
2:
  mov A,B
  ret

Ldestructure_skip:
  ld(A,B,24)
  cmp A,2
  ne Ldestructure_next
  entry
  mov R,B
  ld(A,R,8)
  ld(B,R,16)
  invoke(Literation_call)
  mov B,A
  addr(A,Literation_done_key)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  invoke(Lis_truthy)
  jz(A,1f)
  imm(A,3)
  st(A,R,24)
1:
  imm(A,Tag)
  leave

// Cache completion. Later elements use undefined without advancing again.
Ldestructure_next:
  entry
  mov R,B
  ld(A,R,24)
  cmp A,3
  eq 1f
  invoke(Literation_next)
  cmp B,0
  ne 2f
  imm(A,3)
  st(A,R,24)
1:
  imm(A,Tag)
  imm(B,0)
2:
  leave

Ldestructure_collect:
  entry
  mov R,B
  imm(C,91)
  invoke(Lunary)
1:
  keep(A,A)
  mov B,R
  invoke(Ldestructure_next)
  cmp B,0
  eq 2f
  take(B,C)
  imm(C,91)
  invoke(Lbinary)
  jump 1b
2:
  take(A,B)
  leave

Ldestructure_rest:
  entry
  mov R,B
  invoke(Lnew_fields)
  mov B,A
  ld(A,R,0)
  ld(D,R,8)
  imm(C,OwnSpread)
  invoke(Lcopy_own)
  leave

// Reserve one incoming argument slot per pattern. Bind its names only once
// all formal slots are known and the function prologue has been emitted.

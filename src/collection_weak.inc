// WeakRef, FinalizationRegistry and weak keys.

Lweak_deref:
  imm(B,ObjTag)
  cmp A,B
  lo Lthrow_deref_receiver
  untag A
  ld(B,A,8)
  cmp B,WeakRefCtor
  ne Lthrow_deref_receiver_raw
  ld(B,S,REALM_ROOT)
  ld(B,B,WEAK_EPOCH)
  st(B,A,40)
  ld(A,A,32)
  jump Ldispatch_done

// R is a registry job. Call the callback once for each cell whose target
// was collected. The collector marks those targets undefined. After an error
// the job goes back to the queue for the other cells.
Lfinal_job:
  entry
  imm(A,0)
  st(A,R,24)
  addr(A,Lfinal_failed)
  protect
  keep(R,R)
1:
  ld(R,SP,0)
  ld(G,R,16)
  untag G
  mov B,G
  plus(B,40)
2:
  ld(C,B,0)
  cmp C,0
  eq 9f
  ld(D,C,8)
  imm(E,Tag)
  cmp D,E
  eq 3f
  mov B,C
  jump 2b
3:
  // Continue after the callback unless a collection unlinked a cell.
  ld(D,C,0)
  st(D,B,0)
  tagged D,ArrayHole
  st(D,C,8)
  ld(A,C,16)
  ld(D,G,32)
  ld(H,G,56)
  keep(B,H)
  keep(D,E)
  keep(A,A)
  mov B,SP
  imm(A,1)
  invoke(Ldispatch)
  plus(SP,32)
  take(B,H)
  ld(R,SP,0)
  ld(G,R,16)
  untag G
  ld(D,G,56)
  cmp D,H
  ne 1b
  jump 2b
9:
  plus(SP,16)
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  leave
Lfinal_failed:
  ld(B,R,24)
  jnz(B,1f)
  imm(B,1)
  st(B,R,24)
  mov D,R
  invoke(Lenqueue_job)
1:
  jump Lraise_status

// Cells store next, target, held value, unregister token and the next cell
// of the same bucket. The registry finds tokens in a table of buckets after
// a mask and a count. The first unregister after a collection builds it.
// An unregistered cell leaves its bucket, gets a hole as target and stays in
// the list until a collection.
.macro token_bucket token,table,dst
  mov \dst,\token
  shrq(\dst,14)
  xorq(\dst,\token)
  shrq(\dst,4)
  ld(H,\table,0)
  mask(\dst,H)
  shlq(\dst,3)
  plus(\dst,\table)
  plus(\dst,16)
.endm
Lfinal_method:
  imm(B,ObjTag)
  cmp A,B
  lo Lthrow_final_receiver
  mov G,A
  untag G
  ld(B,G,8)
  cmp B,FinalCtor
  ne Lthrow_final_receiver
  cmp F,0
  eq Lthrow_final_target
  mov H,D
  ld(E,H,-16)
  invoke(Lweak_key)
  ne Lthrow_final_target
  cmp C,FinalUnregister
  eq 5f
  mov B,E
  imm(A,Tag)
  mov E,A
  cmp F,2
  lo 1f
  ld(A,H,-32)
  cmp A,B
  eq Lthrow_final_holdings
  cmp F,3
  lo 1f
  ld(E,H,-48)
  imm(D,Tag)
  cmp E,D
  eq 1f
  invoke(Lweak_key)
  ne Lthrow_final_token
  ld(A,H,-32)
1:
  record_cell D,40,KIND_RECORD
  ld(F,G,40)
  st(F,D,0)
  st(B,D,8)
  st(A,D,16)
  st(E,D,24)
  st(D,G,40)
  ld(F,G,64)
  jz(F,2f)
  ld(A,F,8)
  ld(H,F,0)
  plus(A,1)
  st(A,F,8)
  cmp A,H
  ls 1f
  // Build a larger table for the next token.
  imm(A,0)
  st(A,G,64)
  jump 2f
1:
  token_bucket E,F,A
  ld(F,A,0)
  st(F,D,32)
  st(D,A,0)
2:
  imm(A,Tag)
  jump Ldispatch_done
5:
  ld(F,G,64)
  jnz(F,4f)
  imm(B,8)
  ld(C,G,40)
1:
  jz(C,2f)
  plus(B,1)
  ld(C,C,0)
  jump 1b
2:
  imm(C,16)
3:
  cmp C,B
  hs 3f
  shlq(C,1)
  jump 3b
3:
  // Leave room for as many cells again.
  mov B,C
  shlq(B,4)
  plus(B,16)
  keep(E,C)
  keep(G,G)
  allocate KIND_TABLE,Lzero_cell
  take(G,B)
  take(E,C)
  mov F,A
  st(F,G,64)
  shlq(C,1)
  minus(C,1)
  st(C,F,0)
  ld(C,G,40)
  imm(B,0)
1:
  jz(C,2f)
  ld(D,C,24)
  token_bucket D,F,A
  ld(H,A,0)
  st(H,C,32)
  st(C,A,0)
  plus(B,1)
  ld(C,C,0)
  jump 1b
2:
  st(B,F,8)
4:
  token_bucket E,F,B
  literal Tag+2
  tagged D,ArrayHole
6:
  ld(C,B,0)
  cmp C,0
  eq Ldispatch_done
  ld(F,C,24)
  cmp F,E
  eq 7f
  mov B,C
  plus(B,32)
  jump 6b
7:
  ld(F,C,32)
  st(F,B,0)
  ld(F,C,8)
  cmp F,D
  eq 6b
  st(D,C,8)
  imm(F,Tag)
  st(F,C,16)
  literal Tag+3
  jump 6b

Lweak_key:
  entry
  imm(D,ArrTag)
  cmp E,D
  hs 3f
  mov A,E
  invoke(Lcallable)
  eq 3f
  invoke(Lis_symbol)
  ne 2f
  invoke(Lsymbol_registered)
  eq 3f
2:
  imm(D,1)
  cmp D,0
  leave
3:
  cmp D,D
  leave

// PromiseCapability records and executors.

// NewPromiseCapability accepts constructors that return an arbitrary object.
Lpromise_capability:
  entry
  tagged B,NativeRef+PromiseCtor
  cmp A,B
  ne 1f
  invoke(Lpromise_new)
  invoke(Lpromise_pair)
  ld(A,D,CAP_PROMISE)
  leave
1:
  keep(A,A)
  invoke(Lpromise_pair)
  mov R,D
  imm(B,1)
  st(B,R,CAP_KIND)
  imm(B,Tag)
  st(B,R,CAP_RESOLVE)
  st(B,R,CAP_REJECT)
  mov C,A
  untag C
  invoke(Lclosure_expand)
  ld(C,C,0)
  ld(C,C,0)
  imm(B,0x4000000000000000)
  st(B,C,16)
  keep(A,A)
  mov B,SP
  imm(A,1)
  invoke(Lconstruct)
  plus(SP,32)
  st(A,R,CAP_PROMISE)
  ld(A,R,CAP_RESOLVE)
  invoke(Lcallable)
  ne Lthrow_promise_callable
  ld(A,R,CAP_REJECT)
  invoke(Lcallable)
  ne Lthrow_promise_callable
  ld(A,R,CAP_PROMISE)
  mov D,R
  leave

Lpromise_cap_executor:
  imm(A,Tag)
  ld(B,D,CAP_RESOLVE)
  cmp B,A
  ne Lthrow_promise_executor
  ld(B,D,CAP_REJECT)
  cmp B,A
  ne Lthrow_promise_executor
  ld(B,K,FIRST_SLOT)
  st(B,D,CAP_RESOLVE)
  ld(B,K,FIRST_SLOT+8)
  st(B,D,CAP_REJECT)
  leave

Lpromise_cap_reject:
  ld(B,C,CAP_REJECT)
  jump Lpromise_cap_call
Lpromise_cap_resolve:
  ld(B,C,CAP_RESOLVE)
Lpromise_cap_call:
  entry
  mov R,C
  imm(C,Tag)
  keep(B,C)
  keep(A,A)
  mov B,SP
  imm(A,1)
  invoke(Ldispatch)
  plus(SP,32)
  ld(A,R,CAP_PROMISE)
  leave

// Call an executor or thenable with a fresh resolving pair.
Lpromise_execute:
  entry
  mov R,C
  keep(A,B)
  mov A,C
  invoke(Lpromise_pair)
  take(E,F)
  keep(D,D)
  keep(A,B)
  addr(A,Lpromise_threw)
  protect
  keep(E,F)
  ld(A,SP,64)
  ld(B,SP,72)
  keep(A,A)
  keep(B,B)
  mov B,SP
  imm(A,2)
  invoke(Ldispatch)
  plus(SP,48)
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,64)
  mov A,R
  leave
Lpromise_threw:
  plus(SP,16)
  take(D,F)
  ld(E,D,0)
  cmp E,0
  ne 1f
  imm(E,1)
  st(E,D,0)
  mov C,R
  imm(B,2)
  invoke(Lpromise_settle)
1:
  mov A,R
  leave

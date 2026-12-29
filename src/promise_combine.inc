// Promise.all, allSettled, any and race.

  js_text Lstatus_key,"status"
  js_text Lreason_key,"reason"
  js_text Lerrors_key,"errors"
  js_text Lfulfilled,"fulfilled"
  js_text Lrejected,"rejected"
.p2align 2

// One extra count keeps synchronous thenables from finishing before iteration.
Lpromise_combine:
  keep(A,E)
  invoke(Lpromise_capability)
  keep(D,R)
  imm(B,56)
  allocate_object KIND_UNKNOWN
  mov R,C
  take(D,B)
  st(D,R,GROUP_CAP)
  st(B,R,GROUP_OP)
  take(A,E)
  st(A,R,GROUP_CTOR)
  imm(B,0)
  st(B,R,GROUP_INDEX)
  plus(B,1)
  st(B,R,GROUP_LEFT)
  addr(A,Lpromise_iteration_failed)
  protect
  imm(B,0)
  keep(E,B)
  keep(B,B)
  ld(B,R,GROUP_CTOR)
  addr(A,Lresolve_key)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  invoke(Lcallable)
  ne Lthrow_promise_callable
  st(A,R,GROUP_RESOLVE)
  ld(B,R,GROUP_OP)
  cmp B,PromiseAllKeyed
  hs Lpromise_keys
  imm(C,91)
  invoke(Lunary)
  st(A,R,GROUP_VALUES)
  mov B,SP
  invoke(Literation_open)
Lpromise_next:
  mov B,SP
  invoke(Literation_next)
  cmp B,0
  eq Lpromise_finished
  mov E,A
  addr(A,Literation_throw)
  protect
Lpromise_item:
  ld(A,R,GROUP_RESOLVE)
  ld(B,R,GROUP_CTOR)
  keep(A,B)
  keep(E,E)
  mov B,SP
  imm(A,1)
  invoke(Ldispatch)
  plus(SP,32)
  ld(B,R,GROUP_OP)
  cmp B,PromiseRace
  ne 2f
  ld(B,R,GROUP_CAP)
  ld(E,B,CAP_RESOLVE)
  ld(G,B,CAP_REJECT)
  jump 5f
2:
  keep(A,A)
  imm(A,Tag)
  cmp B,PromiseAllKeyed
  lo 2f
  ld(B,R,GROUP_INDEX)
  ld(C,R,GROUP_VALUES)
  invoke(Lput_property)
  jump 7f
2:
  ld(B,R,GROUP_VALUES)
  imm(C,91)
  invoke(Lbinary)
7:
  mov A,R
  ld(B,R,GROUP_OP)
  cmp B,PromiseAll
  eq 71f
  cmp B,PromiseAllKeyed
  eq 71f
  invoke(Lpromise_pair)
  jump 72f
71:
  invoke(Lpromise_single)
72:
  imm(C,2)
  st(C,D,CAP_KIND)
  ld(C,R,GROUP_INDEX)
  st(C,D,CAP_EXTRA)
  ld(B,R,GROUP_OP)
  cmp B,PromiseAllKeyed
  hs 8f
  plus(C,1)
  st(C,R,GROUP_INDEX)
8:
  ld(C,R,GROUP_LEFT)
  plus(C,1)
  st(C,R,GROUP_LEFT)
  mov E,A
  ld(G,D,CAP_REJECT)
  ld(B,R,GROUP_CAP)
  ld(C,R,GROUP_OP)
  cmp C,PromiseAll
  eq 9f
  cmp C,PromiseAllKeyed
  ne 3f
9:
  ld(G,B,CAP_REJECT)
3:
  cmp C,PromiseAny
  ne 4f
  ld(E,B,CAP_RESOLVE)
4:
  take(A,B)
5:
  invoke(Lcall_then)
  ld(B,R,GROUP_OP)
  cmp B,PromiseAllKeyed
  hs Lpromise_next_key
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  jump Lpromise_next
Lpromise_finished:
  plus(SP,32)
  ld(B,R,GROUP_OP)
  cmp B,PromiseRace
  eq 7f
  invoke(Lpromise_decrement)
7:
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  ld(C,R,GROUP_CAP)
  ld(A,C,CAP_PROMISE)
  leave
Lpromise_iteration_failed:
  ld(C,R,GROUP_CAP)
  invoke(Lpromise_cap_reject)
  leave

Lpromise_keys:
  ld(A,SP,16)
  imm(B,ArrTag)
  cmp A,B
  hs 1f
  invoke(Lcallable)
  ne Lthrow_not_object
1:
  imm(C,DefineMany)
  invoke(Lunary)
  untag A
  ld(B,A,0)
  ld(A,A,16)
  shlq(B,3)
  plus(B,A)
  st(A,SP,0)
  st(B,SP,8)
  invoke(Lnew_object)
  tagged D,1
  st(D,C,PROTO)
  st(A,R,GROUP_VALUES)
Lpromise_next_key:
  ld(B,SP,0)
  ld(C,SP,8)
  cmp B,C
  eq Lpromise_finished
  ld(A,B,0)
  plus(B,8)
  st(B,SP,0)
  st(A,R,GROUP_INDEX)
  ld(B,SP,16)
  imm(C,Enumerable)
  invoke(Lbinary)
  tagged B,3
  cmp A,B
  ne Lpromise_next_key
  ld(A,R,GROUP_INDEX)
  ld(B,SP,16)
  imm(C,At)
  invoke(Lbinary)
  mov E,A
  jump Lpromise_item

Lpromise_element:
  mov R,C
  ld(B,D,CAP_EXTRA)
  keep(A,B)
  ld(B,R,GROUP_OP)
  cmp B,PromiseAllSettled
  eq 4f
  cmp B,PromiseAllSettledKeyed
  ne 3f
4:
  cmp E,F
  ne 1f
  addr(A,Lfulfilled)
  addr(B,Ldata_key)
  jump 2f
1:
  addr(A,Lrejected)
  addr(B,Lreason_key)
2:
  keep(A,B)
  invoke(Lnew_object)
  take(A,G)
  imm(E,StrTag)
  bits(A,E)
  addr(B,Lstatus_key)
  invoke(Ladd_property)
  ld(A,SP,0)
  mov B,G
  invoke(Ladd_property)
  tag_object A,C
  st(A,SP,0)
3:
  take(A,B)
  ld(C,R,GROUP_VALUES)
  ld(D,R,GROUP_OP)
  cmp D,PromiseAllKeyed
  lo 4f
  invoke(Lput_property)
  jump 5f
4:
  untag C
  ld(C,C,16)
  shlq(B,3)
  plus(C,B)
  st(A,C,0)
5:
  invoke(Lpromise_decrement)
  jump Lreturn_undefined

Lpromise_decrement:
  entry
  ld(B,R,GROUP_LEFT)
  minus(B,1)
  st(B,R,GROUP_LEFT)
  cmp B,0
  ne 2f
  ld(A,R,GROUP_VALUES)
  ld(C,R,GROUP_CAP)
  ld(B,R,GROUP_OP)
  cmp B,PromiseAny
  eq 1f
  invoke(Lpromise_cap_resolve)
  leave
1:
  invoke(Laggregate_new)
  ld(A,R,GROUP_VALUES)
  invoke(Laggregate_errors)
  ld(C,R,GROUP_CAP)
  invoke(Lpromise_cap_reject)
2:
  leave

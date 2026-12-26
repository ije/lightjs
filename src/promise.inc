#define JOB_STATE 8
#define JOB_VALUE 16
#define JOB_TARGET 24
#define JOB_FULFILLED 32
#define JOB_REJECTED 40
#define JOB_SHADOW_IMPORT 4
#define JOB_MICROTASK 5
// A cell with a context is larger and has this bit in its state.
#define JOB_SCOPED 8
#define JOB_CONTEXT 48
#define CAP_CALLED 0
#define CAP_PROMISE 8
#define CAP_RESOLVE 16
#define CAP_REJECT 24
#define CAP_KIND 32
#define CAP_EXTRA 40
Lthen_key: .asciz "then"
Lresolve_key: .asciz "resolve"
Lreject_key: .asciz "reject"
Lpromise_key: .asciz "promise"
.p2align 2

// The prototype property of %Promise% is fixed.
// In: nothing
// Out: A = tagged pending promise
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lpromise_new:
  entry
  ld(A,S,PROMISE_PROTO)
  cmp A,0
  ne Lpromise_allocate
  literal Tag+NativeRef+PromiseCtor
  mov C,A
  string_key Lproto_key
  invoke(Llookup)
  st(A,S,PROMISE_PROTO)
Lpromise_allocate:
  mov R,A
  imm(B,64)
  invoke(Lallocate_object)
  st(R,C,PROTO)
  imm(E,PromiseCtor)
  st(E,C,8)
  imm(E,0)
  st(E,C,PROMISE_STATE)
  st(E,C,PROMISE_HEAD)
  st(E,C,PROMISE_TAIL)
  leave

// The two resolving functions share a single already-resolved flag.
// In: A = tagged promise or the target of CAP_KIND
// Out: A = resolve, B = reject, D = record
// Clobbers: C, E, F, G, H, T
// Preserves: P, K, J, S, R
Lpromise_pair:
  entry
  invoke(Lpromise_single)
  mov R,D
  ld(A,S,PROMISE_CALLBACK)
  invoke(Lclosure)
  mov B,A
  untag B
  st(R,B,32)
  mov B,A
  st(B,R,CAP_REJECT)
  ld(A,R,CAP_RESOLVE)
  mov D,R
  leave

// The same without the reject function.
Lpromise_single:
  entry
  mov R,A
  ld(A,S,PROMISE_CALLBACK)
  cmp A,0
  ne 1f
  imm(B,64)
  invoke(Lallocate_object)
  st(C,S,PROMISE_CALLBACK)
  addr(A,Lpromise_callback)
  st(A,C,ENTRY_PC)
  imm(A,2)
  st(A,C,ARITY)
  imm(A,48)
  st(A,C,FRAME_SIZE)
  literal METHOD+STRICT_FN+(2<<LENGTH_SHIFT)
  st(A,C,FLAGS)
  addr(A,Lempty)
  st(A,C,FN_NAME)
  imm(A,0)
  st(A,C,FAST_ONE)
  st(A,C,FN_SIZE)
  st(A,C,FN_START)
1:
  imm(B,48)
  invoke(Lallocate_object)
  st(R,C,CAP_PROMISE)
  imm(A,0)
  st(A,C,CAP_KIND)
  mov R,C
  ld(A,S,PROMISE_CALLBACK)
  invoke(Lclosure)
  mov B,A
  untag B
  st(R,B,32)
  st(A,R,CAP_RESOLVE)
  mov D,R
  leave

Lpromise_callback:
  entry
  ld(D,K,PARENT)
  ld(B,D,CAP_KIND)
  cmp B,1
  eq Lpromise_cap_executor
  cmp B,3
  hs Lfinally_callback
  ld(A,D,CAP_CALLED)
  cmp A,0
  ne Lreturn_undefined
  imm(A,1)
  st(A,D,CAP_CALLED)
  ld(A,K,FIRST_SLOT)
  ld(C,D,CAP_PROMISE)
  ld(E,D,CAP_RESOLVE)
  ld(F,K,SELF)
  cmp B,2
  eq Lpromise_element
  cmp E,F
  ne 1f
  invoke(Lpromise_resolve)
  jump Lreturn_undefined
1:
  imm(B,2)
  invoke(Lpromise_settle)
  jump Lreturn_undefined

Lpromise_construct:
  imm(C,0)
Lpromise_derived:
  cmp A,0
  eq Lthrow_no_resolver
  ld(A,R,-16)
  invoke(Lcallable)
  ne Lthrow_resolver
  keep(A,C)
  cmp C,0
  eq 1f
  mov A,C
  invoke(Lpromise_with_proto)
  jump 2f
1:
  invoke(Lpromise_new)
2:
  mov C,A
  take(A,B)
  imm(B,Tag)
  invoke(Lpromise_execute)
  mov D,R
  leave

Lpromise_with_proto:
  entry
  jump Lpromise_allocate

#include "promise_capability.inc"

Lpromise_resolve:
  entry
  mov R,C
  cmp A,R
  ne 1f
  addr(A,Ltext_promise_cycle)
  imm(B,TypeErr)
  invoke(Lmake_error)
  jump Lpromise_reject
1:
  imm(B,ArrTag)
  cmp A,B
  hs 2f
  invoke(Lcallable)
  ne Lpromise_fulfill
2:
  keep(A,A)
  addr(A,Lpromise_get_error)
  protect
  ld(B,SP,48)
  addr(A,Lthen_key)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  mov F,A
  invoke(Lcallable)
  take(A,B)
  ne Lpromise_fulfill
  keep(A,F)
  invoke(Lallocate_job)
  take(A,F)
  mov D,C
  st(A,D,JOB_VALUE)
  st(F,D,JOB_FULFILLED)
  st(R,D,JOB_TARGET)
  invoke(Lenqueue_job)
  mov A,R
  leave
Lpromise_get_error:
  plus(SP,16)
Lpromise_reject:
  imm(B,2)
  jump 1f
Lpromise_fulfill:
  imm(B,1)
1:
  mov C,R
  invoke(Lpromise_settle)
  mov A,R
  leave

// A holds the resolution, B the state and C the destination promise.
// In: A = value, B = state: 1 fulfilled, 2 rejected, C = tagged promise
// Out: reactions are queued
// Clobbers: A, C, D, E, F, G
// Preserves: B, H, T, P, K, J, S, R
Lpromise_settle:
  entry
  untag C
  ld(E,C,PROMISE_STATE)
  cmp E,0
  ne 2f
  st(B,C,PROMISE_STATE)
  st(A,C,PROMISE_VALUE)
  ld(D,C,PROMISE_HEAD)
  st(E,C,PROMISE_HEAD)
  st(E,C,PROMISE_TAIL)
  cmp D,0
  ne 1f
  cmp B,2
  ne 2f
  ld(E,S,REALM_ROOT)
  ld(F,E,UNHANDLED)
  plus(F,1)
  st(F,E,UNHANDLED)
  st(E,C,PROMISE_TAIL)
  ld(F,E,HOST_STATE)
  jz(F,2f)
  // Keep it until the jobs are done. The entry then looks for a handler.
  mov R,E
  keep(B,B)
  keep(C,D)
  imm(B,32)
  invoke(Lreserve)
  mov F,C
  take(C,D)
  take(B,E)
  ld(D,R,REJECTIONS)
  st(D,F,0)
  st(C,F,8)
  st(F,R,REJECTIONS)
  jump 2f
1:
  ld(G,D,0)
  ld(F,D,JOB_STATE)
  bits(F,B)
  st(F,D,JOB_STATE)
  st(A,D,JOB_VALUE)
  invoke(Lenqueue_job)
  mov D,G
  cmp D,0
  ne 1b
2:
  tag_object A,C
  leave

#include "promise_jobs.inc"

// Attach a reaction or schedule it immediately for an already settled source.
Lpromise_then:
  entry
  mov R,A
  imm(A,ObjTag)
  cmp R,A
  lo Lthrow_promise_receiver
  untag R
  ld(A,R,8)
  cmp A,PromiseCtor
  ne Lthrow_promise_receiver
  keep(E,G)
  mov C,R
  invoke(Lpromise_default_species)
  tagged B,NativeRef+PromiseCtor
  mov A,B
  eq 1f
  imm(A,ObjTag)
  bits(C,A)
  invoke(Lpromise_species)
1:
  tagged B,NativeRef+PromiseCtor
  cmp A,B
  ne 1f
  invoke(Lpromise_new)
  jump Lpromise_attach
1:
  invoke(Lpromise_capability)
  imm(A,Tag)
  bits(A,D)
Lpromise_attach:
  keep(A,A)
  invoke(Lallocate_job)
  take(A,B)
  take(E,G)
  mov D,C
  st(A,D,JOB_TARGET)
  st(E,D,JOB_FULFILLED)
  st(G,D,JOB_REJECTED)
  imm(B,Tag)
  cmp A,B
  lo 3f
  imm(B,ObjTag)
  cmp A,B
  hs 3f
  untag A
  ld(A,A,CAP_PROMISE)
3:
  ld(B,R,PROMISE_STATE)
  cmp B,0
  ne 2f
  ld(B,R,PROMISE_TAIL)
  st(D,R,PROMISE_TAIL)
  cmp B,0
  eq 1f
  st(D,B,0)
  leave
1:
  st(D,R,PROMISE_HEAD)
  leave
2:
  observe_rejection R
  ld(E,D,JOB_STATE)
  bits(E,B)
  st(E,D,JOB_STATE)
  ld(B,R,PROMISE_VALUE)
  st(B,D,JOB_VALUE)
  invoke(Lenqueue_job)
  leave

// In: C = raw promise
// Out: EQ if its constructor and @@species are the built-in ones
// Clobbers: A, B, D, E, F, G, H, T
// Preserves: C, P, K, J, S, R
Lpromise_default_species:
  entry
  ld(A,C,OBJ_HEAD)
  cmp A,0
  ne 9f
  ld(A,C,PROTO)
  ld(B,S,PROMISE_PROTO)
  cmp A,B
  ne 9f
  ld(A,S,REALM_NEXT)
  cmp A,0
  ne 9f
  ld(A,S,REALM_ROOT)
  cmp A,S
  ne 9f
  // Check the values each time. An assignment keeps the descriptor.
  ld(D,S,PROMISE_SPECIES_CACHE)
  ld(E,S,PROMISE_SPECIES_CACHE+8)
  ld(A,S,PROMISE_SPECIES_CACHE+16)
  ld(F,S,MEMBER_EPOCH)
  jz(D,1f)
  cmp A,F
  eq 2f
1:
  keep(C,C)
  tagged C,NativeRef+PromiseCtor
  tagged B,IteratorSymbol+2
  invoke(Lfind_property)
  mov R,D
  ld(C,S,PROMISE_PROTO)
  string_key Lconstructor_key
  invoke(Lfind_property)
  mov E,R
  take(C,F)
  jz(E,8f)
  jz(D,8f)
  st(D,S,PROMISE_SPECIES_CACHE)
  st(E,S,PROMISE_SPECIES_CACHE+8)
  ld(F,S,MEMBER_EPOCH)
  st(F,S,PROMISE_SPECIES_CACHE+16)
2:
  ld(A,D,PROP_VALUE)
  tagged B,NativeRef+PromiseCtor
  cmp A,B
  ne 9f
  ld(A,E,PROP_FLAGS)
  cmp A,ACCESSOR+CONFIG
  ne 9f
  ld(A,E,PROP_VALUE)
  tagged B,CollectionSpecies
  cmp A,B
  jump 9f
8:
  cmp S,0
9:
  leave

Lpromise_species:
  entry
  string_key Lconstructor_key
  invoke(Llookup)
  invoke(Lpromise_constructor_species)
  leave
Lpromise_constructor_species:
  entry
  imm(B,Tag)
  cmp A,B
  eq 2f
  imm(B,ArrTag)
  cmp A,B
  hs 1f
  invoke(Lcallable)
  ne Lthrow_promise_constructor
1:
  mov B,A
  literal Tag+IteratorSymbol+2
  imm(C,At)
  invoke(Lbinary)
  imm(C,Tag)
  mov D,A
  minus(D,C)
  cmp D,1
  ls 2f
  invoke(Lcallable)
  ne Lthrow_species
  leave
2:
  literal Tag+NativeRef+PromiseCtor
  leave

Lpromise_method:
  entry
  mov R,C
  imm(E,Tag)
  mov G,E
  cmp F,0
  eq 1f
  ld(E,D,-16)
  cmp F,1
  eq 1f
  ld(G,D,-32)
1:
  cmp R,PromiseThen
  ne 1f
  invoke(Lpromise_then)
  leave
1:
  cmp R,PromiseCatch
  ne 2f
  mov G,E
  imm(E,Tag)
  jump Lpromise_invoke_then
2:
  cmp R,PromiseFinally
  eq Lpromise_finally
  cmp R,PromiseTry
  eq Lpromise_try
  cmp R,PromiseAll
  hs Lpromise_combine
  cmp R,PromiseResolve
  ne 3f
  invoke(Lpromise_static_resolve)
  leave
3:
  keep(E,E)
  invoke(Lpromise_capability)
  take(E,G)
  cmp R,PromiseResolvers
  eq 4f
  mov C,D
  mov A,E
  invoke(Lpromise_cap_reject)
  leave
4:
  mov R,D
  invoke(Lnew_object)
  keep(A,A)
  ld(A,R,CAP_PROMISE)
  addr(B,Lpromise_key)
  invoke(Ladd_property)
  ld(A,R,CAP_RESOLVE)
  addr(B,Lresolve_key)
  invoke(Ladd_property)
  ld(A,R,CAP_REJECT)
  addr(B,Lreject_key)
  invoke(Ladd_property)
  take(A,E)
  leave

Lpromise_static_resolve:
  entry
  mov R,A
  imm(B,ArrTag)
  cmp A,B
  hs 1f
  invoke(Lcallable)
  ne Lthrow_promise_resolve
1:
  imm(B,ObjTag)
  cmp E,B
  lo 2f
  mov C,E
  untag C
  ld(B,C,8)
  cmp B,PromiseCtor
  ne 2f
  // Without own properties, a native promise of this realm finds the
  // constructor on %Promise.prototype% unless that slot changed.
  ld(B,C,0)
  ld(D,C,PROTO)
  ld(F,S,PROMISE_PROTO)
  cmp B,0
  ne 5f
  cmp D,F
  ne 5f
  untag D
  addr(F,Lconstructor_key)
4:
  ld(D,D,0)
  cmp D,0
  eq 5f
  ld(G,D,8)
  cmp G,F
  ne 4b
  ld(G,D,24)
  mask(G,ACCESSOR)
  ld(B,D,16)
  cmp G,0
  ne 5f
  cmp B,R
  ne 5f
  mov A,E
  leave
5:
  keep(E,E)
  mov C,E
  string_key Lconstructor_key
  invoke(Llookup)
  take(E,G)
  cmp A,R
  ne 2f
  mov A,E
  leave
2:
  keep(E,E)
  tagged B,NativeRef+PromiseCtor
  cmp R,B
  ne 3f
  invoke(Lpromise_new)
  mov C,A
  take(A,B)
  invoke(Lpromise_resolve)
  leave
3:
  mov A,R
  invoke(Lpromise_capability)
  mov C,D
  take(A,B)
  invoke(Lpromise_cap_resolve)
  leave

Lpromise_try:
  mov R,A
  imm(B,ArrTag)
  cmp A,B
  hs 1f
  invoke(Lcallable)
  ne Lthrow_not_object
1:
  addr(A,Lpromise_try_failed)
  protect
  imm(B,Tag)
  keep(E,B)
  mov G,SP
  cmp F,1
  ls 2f
  minus(D,16)
1:
  minus(D,16)
  ld(A,D,0)
  keep(A,A)
  minus(F,1)
  cmp F,1
  hi 1b
2:
  mov A,G
  mov B,SP
  minus(A,B)
  shrq(A,4)
  invoke(Ldispatch)
  mov SP,D
  plus(SP,16)
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  mov E,A
  mov A,R
  invoke(Lpromise_static_resolve)
  leave
Lpromise_try_failed:
  keep(A,A)
  mov A,R
  invoke(Lpromise_capability)
  take(A,B)
  mov C,D
  invoke(Lpromise_cap_reject)
  leave

Lpromise_finally:
  imm(B,ArrTag)
  cmp A,B
  hs 1f
  invoke(Lcallable)
  ne Lthrow_not_object
1:
  keep(A,E)
  mov B,A
  addr(A,Lconstructor_key)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  invoke(Lpromise_constructor_species)
  mov R,A
  take(B,A)
  invoke(Lcallable)
  ne 2f
  keep(B,A)
  mov A,R
  invoke(Lpromise_pair)
  imm(C,3)
  st(C,D,CAP_KIND)
  mov E,A
  mov G,B
  take(A,C)
  st(C,D,CAP_EXTRA)
  jump Lpromise_invoke_then
2:
  mov E,A
  mov G,A
  mov A,B
Lpromise_invoke_then:
  invoke(Lcall_then)
  leave

Lfinally_callback:
  ld(A,D,CAP_PROMISE)
  cmp B,4
  eq 1f
  hi Lraise
  mov R,D
  ld(A,D,CAP_EXTRA)
  imm(B,Tag)
  keep(A,B)
  mov B,SP
  imm(A,0)
  invoke(Ldispatch)
  plus(SP,16)
  mov E,A
  ld(A,R,CAP_PROMISE)
  invoke(Lpromise_static_resolve)
  keep(A,A)
  ld(A,K,FIRST_SLOT)
  invoke(Lpromise_pair)
  ld(B,K,SELF)
  ld(C,R,CAP_RESOLVE)
  imm(E,4)
  cmp B,C
  eq 2f
  plus(E,1)
2:
  st(E,D,CAP_KIND)
  mov C,A
  untag C
  invoke(Lclosure_expand)
  mov E,A
  ld(C,C,0)
  ld(C,C,0)
  imm(A,0)
  st(A,C,16)
  take(A,B)
  keep(A,E)
  mov B,A
  addr(A,Lthen_key)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  take(B,E)
  keep(A,B)
  keep(E,E)
  mov B,SP
  imm(A,1)
  invoke(Ldispatch)
  plus(SP,32)
1:
  leave

Lcall_then:
  entry
  mov R,A
  keep(E,G)
  mov B,A
  addr(A,Lthen_key)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  take(E,G)
  keep(A,R)
  keep(E,E)
  keep(G,G)
  mov B,SP
  imm(A,2)
  invoke(Ldispatch)
  plus(SP,48)
  leave

#define GROUP_LEFT 0
#define GROUP_CAP 8
#define GROUP_VALUES 16
#define GROUP_OP 24
#define GROUP_CTOR 32
#define GROUP_RESOLVE 40
#define GROUP_INDEX 48

#include "promise_combine.inc"

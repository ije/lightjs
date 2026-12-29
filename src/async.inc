#define GENERATOR_PROMISE GENERATOR_FRAME
#define GENERATOR_FIRST (GENERATOR_PROMISE + 8)
#define GENERATOR_LAST (GENERATOR_FIRST + 8)
#define GENERATOR_READY (GENERATOR_LAST + 8)
#define ASYNC_FRAME (GENERATOR_READY + 8)

// C = function. Return its async frame in C and the public result in A.
Lasync_create:
  entry
  mov R,C
  imm(B,ASYNC_FRAME)
  invoke(Lallocate_object)
  addr(D,Lgenerator_name)
  st(D,C,8)
  imm(D,0)
  st(D,C,GENERATOR_FIRST)
  st(D,C,GENERATOR_LAST)
  st(D,C,GENERATOR_READY)
  mov E,R
  mov R,C
  mov C,E
  untag E
  ld(E,E,8)
  ld(E,E,FLAGS)
  mask(E,ASYNC_GEN)
  cmp E,0
  eq 1f
  addr(D,Lasync_gen_name)
  st(D,R,8)
  string_key Lproto_key
  invoke(Llookup)
  imm(B,ObjTag)
  cmp A,B
  hs 2f
  ld(A,S,ASYNC_GEN_PROTO)
2:
  st(A,R,PROTO)
  tag_object A,R
  jump 3f
1:
  invoke(Lpromise_new)
  st(A,R,GENERATOR_PROMISE)
3:
  mov C,R
  leave

// Run the async function of the frame K up to its first await or its end.
// Out: A = its promise
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lasync_start:
  entry
  imm(A,0)
  keep(A,A)
  mov R,SP
  invoke(Lasync_first)
  take(A,B)
  leave
Lasync_first:
  entry
  keep(R,R)
  addr(A,Lasync_first_threw)
  protect
  imm(C,NativeNext)
  invoke(Linterp_gen_first)
  ld(B,S,ASYNC_OWNER)
  jz(B,1f)
  imm(C,0)
  st(C,S,ASYNC_OWNER)
  // Go on like Lasync_continue. R is the object now, also for the handler.
  ld(C,B,GENERATOR_PROMISE)
  st(C,R,0)
  mov R,B
  st(R,SP,24)
  addr(C,Lasync_threw)
  st(C,SP,8)
  jump Lasync_suspended
1:
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  keep(A,A)
  invoke(Lpromise_new)
  st(A,R,0)
  mov C,A
  take(A,B)
  invoke(Lpromise_resolve)
  plus(SP,16)
  leave
Lasync_first_threw:
  plus(SP,16)
  keep(A,A)
  invoke(Lpromise_new)
  st(A,R,0)
  mov C,A
  take(A,B)
  imm(B,2)
  invoke(Lpromise_settle)
  leave

// Run an async function immediately. An async generator waits for next.
Lasync_begin:
  ld(D,C,8)
  addr(E,Lasync_gen_name)
  cmp D,E
  eq 1f
  entry
  mov R,A
  imm(A,Tag)
  imm(B,1)
  invoke(Lasync_resume)
  mov A,R
  leave
1:
  ret

// A resumed await receives either a normal value or a thrown rejection.
Lasync_resume:
  entry
  mov R,C
  ld(E,R,GENERATOR_READY)
  cmp E,2
  ne Lasync_turn
  cmp B,1
  ne Lasync_continue
  imm(B,3)
  jump Lasync_continue
Lasync_turn:
  cmp B,3
  ne Lasync_continue
  // Await the return argument before injecting the completion, including
  // when the generator has never started or has already completed.
  mov E,A
  addr(A,Lasync_return_error)
  protect
  literal Tag+NativeRef+PromiseCtor
  invoke(Lpromise_static_resolve)
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  imm(E,2)
  st(E,R,GENERATOR_READY)
  mov C,R
  invoke(Lasync_attach)
  leave
Lasync_return_error:
  imm(B,2)
Lasync_continue:
  imm(E,0)
  st(E,R,GENERATOR_READY)
  keep(A,B)
  addr(A,Lasync_threw)
  protect
  // Resume the body directly. Only an async generator request needs
  // an iterator result.
  ld(B,SP,56)
  imm(C,NativeNext)
  cmp B,1
  eq 1f
  imm(C,NativeThrow)
  cmp B,2
  eq 1f
  imm(C,NativeReturn)
1:
  ld(A,SP,48)
  ld(D,R,OBJ_KIND)
  addr(E,Lasync_gen_name)
  cmp D,E
  eq 1f
  // An async function needs neither the checks nor the result of next.
  mov B,R
  invoke(Linterp_gen_resume)
  ld(E,R,GENERATOR_STATE)
  cmp E,GENERATOR_SUSPENDED
  eq Lasync_suspended
  imm(E,GENERATOR_CLOSED)
  st(E,R,GENERATOR_STATE)
  jump 3f
1:
  keep(A,A)
  mov D,SP
  plus(D,16)
  imm(F,1)
  tag_object A,R
  invoke(Lgenerator_direct)
  plus(SP,16)
  imm(E,0)
  mov D,B
  cmp B,0
  ne 1f
  mov E,A
  untag A
  ld(D,A,40)
  ld(A,A,32)
1:
  ld(B,R,GENERATOR_FIRST)
  cmp B,0
  eq 1f
  ld(B,R,GENERATOR_READY)
  cmp B,0
  ne 6f
  tagged B,3
  cmp D,B
  ne 1f
6:
  cmp E,0
  ne 6f
  mov B,D
  invoke(Lgenerator_object)
  mov E,A
6:
  mov A,E
  jump 3f
1:
  tagged B,3
  cmp D,B
  eq 3f
Lasync_suspended:
  // A fulfilled promise for a non-thenable would only queue this job.
  imm(B,ArrTag)
  cmp A,B
  hs 1f
  invoke(Lcallable)
  eq 1f
  keep(A,A)
  invoke(Lallocate_job)
  take(A,B)
  st(A,C,JOB_VALUE)
  st(R,C,JOB_TARGET)
  ld(B,C,JOB_STATE)
  plus(B,1)
  st(B,C,JOB_STATE)
  imm(B,0)
  st(B,C,JOB_FULFILLED)
  st(B,C,JOB_REJECTED)
  mov D,C
  invoke(Lenqueue_job)
  jump 5f
1:
  // A throwing constructor getter belongs to the suspended await.
  addr(B,Lasync_await_error)
  st(B,SP,8)
  mov E,A
  literal Tag+NativeRef+PromiseCtor
  invoke(Lpromise_static_resolve)
  mov C,R
  invoke(Lasync_attach)
  jump 5f
3:
  ld(C,R,GENERATOR_PROMISE)
  invoke(Lpromise_resolve)
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,48)
  jump Lasync_advance
5:
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,48)
  leave
Lasync_await_error:
  plus(SP,16)
  imm(B,2)
  jump Lasync_continue
Lasync_threw:
  plus(SP,16)
  imm(B,GENERATOR_CLOSED)
  st(B,R,GENERATOR_STATE)
  ld(C,R,GENERATOR_PROMISE)
  imm(B,2)
  invoke(Lpromise_settle)
Lasync_advance:
  ld(D,R,GENERATOR_FIRST)
  cmp D,0
  eq 2f
  ld(D,D,0)
  st(D,R,GENERATOR_FIRST)
  cmp D,0
  ne 1f
  st(D,R,GENERATOR_LAST)
  jump 2f
1:
  ld(A,D,16)
  ld(B,D,8)
  ld(C,D,24)
  st(C,R,GENERATOR_PROMISE)
  jump Lasync_turn
2:
  leave

Lasync_attach:
  entry
  mov R,A
  untag R
  mov A,C
  imm(E,0)
  keep(E,E)
  jump Lpromise_attach

  js_text Lasync_gen_name,"AsyncGenerator"
  js_text Lasync_fn_name,"AsyncFunction"
  js_text Lasync_gen_fn_name,"AsyncGeneratorFunction"
.p2align 2
Lasync_function:
  entry
  mov R,A
  imm(E,AsyncFnCtor)
  invoke(Lasync_fn_proto)
  mov B,R
  untag B
  st(A,B,PROTO)
  mov A,R
  leave

// In: E = AsyncFnCtor or AsyncGenFnCtor
// Out: A = prototype of its functions in this realm
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lasync_fn_proto:
  ld(A,S,ASYNC_FN_PROTO)
  cmp E,AsyncFnCtor
  eq 1f
  ld(A,S,ASYNC_GEN_FN_PROTO)
1:
  cmp A,0
  eq 2f
  ret
2:
  entry
  mov R,E
  cmp R,AsyncGenFnCtor
  ne 3f
  invoke(Lasync_gen_proto)
3:
  invoke(Lnew_object)
  keep(A,R)
  mov D,S
  plus(D,FUNCTION_PROTO)
  imm(E,ObjTag)
  bits(D,E)
  st(D,C,PROTO)
  imm(A,Tag)
  plus(A,R)
  addr(B,Lconstructor_key)
  invoke(Ladd_property)
  imm(E,CONFIG)
  st(E,D,24)
  ld(A,SP,0)
  cmp R,AsyncFnCtor
  ne 3f
  st(A,S,ASYNC_FN_PROTO)
  addr(A,Lasync_fn_name)
  jump 4f
3:
  st(A,S,ASYNC_GEN_FN_PROTO)
  ld(A,S,ASYNC_GEN_PROTO)
  addr(B,Lproto_key)
  invoke(Ladd_property)
  imm(E,CONFIG)
  st(E,D,24)
  keep(C,R)
  mov C,A
  untag C
  ld(A,SP,16)
  addr(B,Lconstructor_key)
  invoke(Ladd_property)
  imm(E,CONFIG)
  st(E,D,24)
  take(C,R)
  addr(A,Lasync_gen_fn_name)
4:
  imm(E,StrTag)
  bits(A,E)
  tagged B,65536
  plus(B,2)
  invoke(Ladd_property)
  imm(E,CONFIG)
  st(E,D,24)
  take(A,R)
  leave

// Create %AsyncGeneratorFunction.prototype.prototype%.
Lasync_gen_proto:
  entry
  invoke(Lnew_object)
  literal Tag+IteratorSymbol+4
  mov B,A
  literal Tag+AsyncIterSelf
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
  literal Tag+IteratorSymbol+13
  mov B,A
  literal Tag+AsyncIterDispose
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
  keep(C,C)
  invoke(Lnew_object)
  take(B,D)
  imm(E,ObjTag)
  bits(B,E)
  st(B,C,PROTO)
  st(A,S,ASYNC_GEN_PROTO)
  proto_method Literation_next_key,AsyncNext
  proto_method Literation_return_key,AsyncReturn
  proto_method Lgenerator_throw_key,AsyncThrow
  literal Tag+ToStringTagSymbol
  mov B,A
  addr(A,Lasync_gen_name)
  imm(E,StrTag)
  bits(A,E)
  invoke(Ladd_property)
  imm(E,CONFIG)
  st(E,D,24)
  leave

Lasync_gen_function:
  entry
  mov R,A
  imm(E,AsyncGenFnCtor)
  invoke(Lasync_fn_proto)
  mov B,R
  untag B
  st(A,B,PROTO)
  invoke(Lnew_object)
  ld(B,S,ASYNC_GEN_PROTO)
  st(B,C,PROTO)
  mov C,R
  untag C
  addr(B,Lproto_key)
  invoke(Ladd_property)
  imm(E,WRITABLE)
  st(E,D,24)
  mov A,R
  leave

Lasync_iter_dispose:
  entry
  mov R,A
  invoke(Lpromise_new)
  keep(A,A)
  addr(A,Lasync_dispose_failed)
  protect
  mov B,R
  addr(A,Literation_return_key)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  imm(B,Tag)
  mov C,A
  minus(C,B)
  cmp C,1
  hi 1f
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  take(C,D)
  imm(A,Tag)
  imm(B,1)
  invoke(Lpromise_settle)
  leave
1:
  invoke(Lcallable)
  ne Lthrow_callback
  keep(A,R)
  mov B,SP
  imm(A,0)
  invoke(Ldispatch)
  plus(SP,16)
  mov E,A
  literal Tag+NativeRef+PromiseCtor
  invoke(Lpromise_static_resolve)
  mov R,A
  untag R
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  take(A,B)
  // Function.prototype discards the fulfillment value and returns undefined.
  imm(E,ObjTag)
  plus(E,S)
  plus(E,FUNCTION_PROTO)
  imm(G,Tag)
  keep(E,G)
  jump Lpromise_attach
Lasync_dispose_failed:
  take(C,D)
  imm(B,2)
  invoke(Lpromise_settle)
  leave

Lasync_request:
  entry
  mov R,A
  imm(E,Tag)
  cmp F,0
  eq 1f
  ld(E,D,-16)
1:
  keep(C,E)
  invoke(Lpromise_new)
  take(C,E)
  imm(B,ObjTag)
  cmp R,B
  lo 4f
  untag R
  ld(B,R,8)
  addr(D,Lasync_gen_name)
  cmp B,D
  ne 4f
  keep(A,E)
  minus(C,AsyncNext-1)
  cmp C,1
  eq 2f
  xorq(C,1)
2:
  keep(A,C)
  invoke(Lnew_object)
  take(A,D)
  ld(E,SP,8)
  st(D,C,8)
  st(E,C,16)
  st(A,C,24)
  ld(B,R,GENERATOR_LAST)
  st(C,R,GENERATOR_LAST)
  cmp B,0
  eq 3f
  st(C,B,0)
  take(A,B)
  leave
3:
  st(C,R,GENERATOR_FIRST)
  st(A,R,GENERATOR_PROMISE)
  mov A,E
  mov B,D
  mov C,R
  invoke(Lasync_resume)
  take(A,B)
  leave
4:
  mov R,A
  addr(A,Ltext_async_receiver)
  imm(B,TypeErr)
  invoke(Lmake_error)
  mov C,R
  imm(B,2)
  invoke(Lpromise_settle)
  leave

Lasync_open:
  entry
  mov R,B
  ld(B,R,16)
  literal Tag+IteratorSymbol+4
  imm(C,At)
  invoke(Lbinary)
  imm(B,Tag)
  mov D,A
  minus(D,B)
  cmp D,1
  hi 1f
  mov B,R
  invoke(Literation_open)
  leave
1:
  ld(B,R,16)
  invoke(Literation_begin)
  st(A,R,16)
  mov B,A
  addr(A,Literation_next_key)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  st(A,R,8)
  addr(A,Lasync_value)
  st(A,R,0)
  imm(A,5)
  st(A,R,24)
  leave

// Async-from-sync return awaits the value, even when done is true.
Lasync_close:
  ld(A,B,24)
  cmp A,5
  eq Literation_return
  entry
  mov R,B
  addr(A,Lasync_step_error)
  protect
  mov B,R
  invoke(Literation_return)
  cmp B,0
  eq 1f
  invoke(Lis_object)
  lo Lthrow_iterator_result
  mov R,A
  mov B,R
  addr(A,Literation_done_key)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  mov B,R
  addr(A,Ldata_key)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  imm(B,Tag)
  invoke(Lasync_sync_value)
  jump 2f
1:
  imm(A,Tag)
2:
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  imm(B,1)
  leave

Lasync_next:
  ld(A,B,24)
  cmp A,5
  ne Lasync_from_sync
  entry
  ld(A,B,8)
  ld(B,B,16)
  invoke(Literation_invoke)
  imm(B,1)
  leave

// Await the value first. The outer await observes a separate promise for
// the wrapped step, including the step that completes the iterator.
Lasync_from_sync:
  entry
  mov R,B
  addr(A,Lasync_step_error)
  protect
  mov B,R
  invoke(Literation_next)
  cmp B,0
  ne 1f
  ld(B,R,24)
  imm(D,3)
  st(D,R,24)
  cmp C,0
  ne 2f
  // Only a generator returns a value without a result object.
  cmp B,2
  eq 1f
  imm(A,Tag)
  jump 1f
2:
  mov B,A
  addr(A,Ldata_key)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
1:
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  imm(B,Tag)
  ld(C,R,24)
  cmp C,2
  ne 1f
  ld(B,R,16)
1:
  invoke(Lasync_sync_value)
  imm(B,1)
  leave
Lasync_step_failed:
  plus(SP,16)
  imm(R,9)
  jump 1f
Lasync_step_error:
  imm(R,1)
1:
  keep(A,R)
  invoke(Lpromise_new)
  mov C,A
  take(A,R)
  imm(B,2)
  invoke(Lpromise_settle)
  mov B,R
  leave

// B is the synchronous iterator to close on rejected values, or undefined.
Lasync_sync_value:
  entry
  mov R,A
  keep(B,B)
  invoke(Lpromise_new)
  st(A,SP,0)
  mov E,R
  addr(A,Lsync_resolve_failed)
  protect
  literal Tag+NativeRef+PromiseCtor
  invoke(Lpromise_static_resolve)
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  mov R,A
  untag R
  ld(B,SP,8)
  imm(C,Tag)
  cmp B,C
  eq 1f
  ld(B,R,PROMISE_STATE)
  cmp B,1
  eq 1f
  invoke(Lnew_object)
  imm(B,SyncIteratorStep)
  st(B,C,8)
  ld(B,SP,0)
  st(B,C,16)
  ld(B,SP,8)
  st(B,C,24)
  jump 2f
1:
  ld(C,SP,0)
  untag C
2:
  mov A,R
  invoke(Lasync_attach)
  take(A,B)
  leave
Lsync_resolve_failed:
  take(R,B)
  jump Lsync_reject

Lasync_sync_settle:
  entry
  ld(R,C,16)
  cmp B,1
  ne 1f
  mov C,R
  invoke(Lpromise_settle)
  leave
1:
  ld(B,C,24)
Lsync_reject:
  imm(C,Tag)
  cmp B,C
  eq 2f
  keep(A,B)
  addr(A,Lsync_close_failed)
  protect
  ld(B,SP,56)
  imm(C,2)
  keep(B,C)
  keep(C,C)
  mov B,SP
  invoke(Literation_close)
  plus(SP,32)
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
Lsync_close_failed:
  take(A,B)
2:
  imm(B,2)
  mov C,R
  invoke(Lpromise_settle)
  leave

Lasync_value:
  entry
  invoke(Lis_object)
  lo Lthrow_iterator_result
  jump Literation_check

// A sync iterator awaits its value. An async iterator awaits the step result.
Lasync_step:
  entry
  cmp B,4
  hs 7f
  ld(D,E,24)
  cmp D,5
  ne 1f
  mov B,E
  invoke(Lgenerator_step)
  cmp B,3
  ne 2f
  imm(B,11)
  leave
2:
  cmp C,NativeReturn
  ne 3f
  imm(B,6)
3:
  leave
1:
  keep(C,E)
  mov D,A
  addr(A,Lasync_step_failed)
  protect
  mov A,D
  mov B,E
  invoke(Lgenerator_step)
  cmp B,2
  ne 2f
  mov B,A
  addr(A,Ldata_key)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  imm(B,2)
2:
  mov E,B
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  take(C,D)
  imm(B,11)
  cmp E,3
  eq 6f
  ld(G,D,16)
  imm(D,Tag)
  imm(B,9)
  cmp E,0
  ne 3f
  imm(B,8)
  cmp C,NativeReturn
  ne 4f
  imm(B,11)
  jump 4f
3:
  cmp E,1
  eq 4f
  cmp C,NativeReturn
  eq 4f
  mov D,G
4:
  keep(B,B)
  mov B,D
  invoke(Lasync_sync_value)
  take(B,C)
6:
  leave
7:
  // The inner iterator had no throw method and is closed now.
  cmp B,7
  eq Lthrow_iterator_throw
  invoke(Lis_object)
  lo Lthrow_iterator_result
  keep(B,R)
  mov B,A
  mov R,A
  addr(A,Literation_done_key)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  invoke(Lis_truthy)
  take(C,B)
  cmp A,0
  imm(A,1)
  eq 3f
  cmp C,6
  imm(A,0)
  ne 3f
  imm(A,3)
3:
  keep(A,A)
  mov B,R
  addr(A,Ldata_key)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  take(B,C)
  leave

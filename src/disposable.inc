  js_text Ldispose_use_key,"use"
  js_text Ldispose_adopt_key,"adopt"
  js_text Ldispose_defer_key,"defer"
  js_text Ldispose_move_key,"move"
  js_text Ldispose_now_key,"dispose"
  js_text Ldispose_async_key,"disposeAsync"
  js_text Ldispose_state_key,"disposed"
  js_text Ldispose_error_key,"error"
  js_text Ldispose_suppressed_key,"suppressed"
.p2align 2

Lresource_proto:
  keep(G,H)
  keep(C,R)
  invoke(Lnew_object)
  imm(A,Tag)
  plus(A,R)
  addr(B,Lconstructor_key)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
  cmp R,SuppressedCtor
  ne 1f
  literal Tag+Error
  keep(C,R)
  mov C,A
  string_key Lproto_key
  invoke(Llookup)
  take(C,R)
  st(A,C,PROTO)
  addr(A,Lempty)
  imm(E,StrTag)
  bits(A,E)
  addr(B,Lmessage_key)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
  addr(B,Lname_key)
  jump 4f
1:
  cmp R,AsyncDisposableCtor
  eq 2f
  proto_method Ldispose_use_key,DisposeUse
  proto_method Ldispose_adopt_key,DisposeAdopt
  proto_method Ldispose_defer_key,DisposeDefer
  proto_method Ldispose_move_key,DisposeMove
  proto_method Ldispose_now_key,DisposeNow
  literal Tag+DisposeNow
  tagged B,65536
  plus(B,13)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
  literal Tag+DisposeState
  jump 3f
2:
  proto_method Ldispose_use_key,AsyncDisposeUse
  proto_method Ldispose_adopt_key,AsyncDisposeAdopt
  proto_method Ldispose_defer_key,AsyncDisposeDefer
  proto_method Ldispose_move_key,AsyncDisposeMove
  proto_method Ldispose_async_key,AsyncDisposeNow
  literal Tag+AsyncDisposeNow
  tagged B,65536
  plus(B,14)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
  literal Tag+AsyncDisposeState
3:
  addr(B,Ldispose_state_key)
  invoke(Ladd_property)
  imm(E,ACCESSOR+CONFIG)
  st(E,D,24)
  literal Tag+ToStringTagSymbol
  mov B,A
4:
  ld(A,SP,16)
  key_value A
  invoke(Ladd_property)
  imm(E,CONFIG)
  cmp R,SuppressedCtor
  ne 5f
  imm(E,WRITABLE+CONFIG)
5:
  st(E,D,24)
  tag_object A,C
  take(C,R)
  take(G,H)
  cmp R,SuppressedCtor
  ne Lnative_proto
  tagged B,Error
  st(B,C,PROTO)
  jump Lnative_proto

#define DISPOSE_HEAD 32
#define DISPOSE_DONE 40
#define DISPOSE_ABRUPT 48
#define DISPOSE_ERROR 56
#define DISPOSE_PROMISE 64
#define DISPOSE_AWAIT 72 // DisposeResources: 1 = needsAwait, 2 = hasAwaited
#define DISPOSE_SIZE 80

// Constructors share ordinary prototypes with derived instances.
Lresource_new:
  entry
  mov R,C
  keep(D,F)
  imm(A,Tag)
  plus(A,C)
  mov C,A
  string_key Lproto_key
  invoke(Llookup)
  keep(A,R)
  imm(B,DISPOSE_SIZE)
  invoke(Lallocate_object)
  take(B,R)
  st(B,C,PROTO)
  st(R,C,8)
  take(D,F)
  cmp R,SuppressedCtor
  ne 5f
  keep(D,F)
  invoke(Lerror_frame)
  take(D,F)
  mov R,C
  imm(A,Tag)
  mov B,A
  cmp F,0
  eq 1f
  ld(A,D,-16)
  cmp F,1
  eq 1f
  ld(B,D,-32)
1:
  keep(A,B)
  cmp F,3
  lo 2f
  ld(A,D,-48)
  imm(B,Tag)
  cmp A,B
  eq 2f
  imm(B,2)
  invoke(Lto_primitive)
  invoke(Lis_symbol)
  eq Lthrow_disposable_type
  invoke(Lprimitive_text)
  imm(B,StrTag)
  bits(A,B)
  mov C,R
  addr(B,Lmessage_key)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
2:
  ld(A,SP,0)
  addr(B,Ldispose_error_key)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
  take(B,A)
  addr(B,Ldispose_suppressed_key)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
  tag_object A,R
  leave
5:
  imm(D,0)
  st(D,C,DISPOSE_HEAD)
  st(D,C,DISPOSE_DONE)
  st(D,C,DISPOSE_ABRUPT)
  st(D,C,DISPOSE_AWAIT)
  leave

Lresource_method:
  entry
  mov R,A
  imm(B,ObjTag)
  cmp R,B
  lo 9f
  untag R
  ld(B,R,8)
  imm(E,DisposableCtor)
  cmp C,AsyncDisposeUse
  lo 1f
  imm(E,AsyncDisposableCtor)
1:
  cmp B,E
  ne 9f
  minus(B,DisposableCtor)
  cmp B,0
  eq 1f
  minus(C,AsyncDisposeUse-DisposeUse)
1:
  cmp C,DisposeState
  ne 1f
  ld(A,R,DISPOSE_DONE)
  cmp A,0
  eq Lreturn_false
  jump Lreturn_true
1:
  cmp C,DisposeNow
  ne 2f
  mov C,R
  invoke(Ldispose_start)
  leave
2:
  ld(A,R,DISPOSE_DONE)
  cmp A,0
  ne Lthrow_disposed
  cmp C,DisposeMove
  eq 5f
  imm(A,Tag)
  cmp F,0
  eq 2f
  ld(A,D,-16)
2:
  cmp C,DisposeUse
  ne 3f
  mov C,R
  invoke(Lresource_use)
  leave
3:
  cmp C,DisposeDefer
  ne 4f
  invoke(Lcallable)
  ne Lthrow_value_callback
  mov E,B
  imm(B,Tag)
  mov D,B
  mov C,R
  invoke(Lresource_add)
  jump Lreturn_undefined
4:
  cmp F,2
  lo Lthrow_no_callback
  mov E,B
  plus(E,3)
  mov F,A
  ld(A,D,-32)
  invoke(Lcallable)
  ne Lthrow_value_callback
  mov D,F
  keep(D,R)
  imm(B,Tag)
  mov C,R
  invoke(Lresource_add)
  take(A,R)
  leave
5:
  mov C,E
  invoke(Lresource_new)
  ld(D,R,DISPOSE_HEAD)
  st(D,C,DISPOSE_HEAD)
  imm(D,0)
  st(D,R,DISPOSE_HEAD)
  imm(D,1)
  st(D,R,DISPOSE_DONE)
  leave
9:
  cmp C,AsyncDisposeNow
  ne Lthrow_async_receiver
  invoke(Lpromise_new)
  mov R,A
  addr(A,Ltext_async_receiver)
  imm(B,TypeErr)
  invoke(Lmake_error)
  mov C,R
  imm(B,2)
  invoke(Lpromise_settle)
  mov A,R
  leave

// Each record stores next, method, receiver, optional argument, and mode.
Lresource_add:
  record_cell F,40
  ld(G,C,DISPOSE_HEAD)
  st(G,F,0)
  st(A,F,8)
  st(B,F,16)
  st(D,F,24)
  st(E,F,32)
  st(F,C,DISPOSE_HEAD)
  ret

// Read @@asyncDispose or @@dispose exactly once, at registration time.
Lresource_use:
  entry
  mov R,C
  mov E,A
  imm(D,Tag)
  minus(E,D)
  cmp E,1
  hi 1f
  cmp B,0
  eq 5f
  keep(A,R)
  imm(E,5)
  mov D,A
  mov B,A
  jump 4f
1:
  imm(E,ArrTag)
  cmp A,E
  hs 1f
  invoke(Lcallable)
  ne Lthrow_disposable_type
1:
  keep(A,B)
  cmp B,0
  eq 2f
  mov B,A
  literal Tag+IteratorSymbol+13
  imm(C,At)
  invoke(Lbinary)
  imm(E,Tag)
  mov D,A
  minus(D,E)
  imm(E,1)
  cmp D,1
  hi 3f
  imm(E,2)
  st(E,SP,8)
2:
  ld(B,SP,0)
  literal Tag+IteratorSymbol+12
  imm(C,At)
  invoke(Lbinary)
  ld(E,SP,8)
3:
  invoke(Lcallable)
  ne Lthrow_disposable_type
  ld(B,SP,0)
  imm(D,Tag)
4:
  mov C,R
  invoke(Lresource_add)
  take(A,B)
5:
  leave

Ldispose_start:
  entry
  mov R,C
  ld(D,R,8)
  cmp D,AsyncDisposableCtor
  ne 1f
  invoke(Lpromise_new)
  ld(D,R,DISPOSE_DONE)
  cmp D,0
  eq 2f
  mov C,A
  imm(A,Tag)
  invoke(Lpromise_resolve)
  leave
2:
  st(A,R,DISPOSE_PROMISE)
  jump 2f
1:
  ld(D,R,DISPOSE_DONE)
  cmp D,0
  ne Lreturn_undefined
2:
  imm(D,1)
  st(D,R,DISPOSE_DONE)
  jump Ldispose_next

// A reaction resumes the same stack after the awaited value settles.
Ldispose_resume:
  entry
  mov R,C
  cmp B,2
  ne Ldispose_next
Ldispose_rejected:
  mov C,R
  invoke(Ldispose_error)
Ldispose_next:
  mov C,R
  invoke(Ldispose_run)
  jz(B,Ldispose_done)
  mov E,A
  addr(A,Ldispose_rejected)
  protect
  literal Tag+NativeRef+PromiseCtor
  invoke(Lpromise_static_resolve)
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  mov C,R
  invoke(Lasync_attach)
  ld(A,R,DISPOSE_PROMISE)
  leave

// Call disposers until one needs an await. Errors stay in the record.
// In: C = record
// Out: B = 1 and A = value to await, or B = 0 when all are done
Ldispose_run:
  entry
  mov R,C
Ldispose_loop:
  ld(D,R,DISPOSE_HEAD)
  ld(F,R,DISPOSE_AWAIT)
  jz(D,6f)
  ld(E,D,32)
  cmp E,5
  ne 4f
  // Null and undefined only ask for one await.
  ld(D,D,0)
  st(D,R,DISPOSE_HEAD)
  jnz(F,Ldispose_loop)
  imm(F,1)
  st(F,R,DISPOSE_AWAIT)
  jump Ldispose_loop
4:
  cmp F,1
  ne 5f
  cmp E,0
  eq 6f
  cmp E,3
  eq 6f
5:
  ld(C,D,0)
  st(C,R,DISPOSE_HEAD)
  addr(A,Ldispose_failed)
  cmp E,2
  ne 7f
  addr(A,Ldispose_fallback_failed)
7:
  protect
  keep(E,R)
  ld(A,D,8)
  ld(B,D,16)
  keep(A,B)
  cmp E,3
  lo 1f
  ld(A,D,24)
  keep(A,A)
  mov B,SP
  imm(A,1)
  invoke(Ldispatch)
  plus(SP,16)
  jump 2f
1:
  mov B,SP
  imm(A,0)
  invoke(Ldispatch)
2:
  plus(SP,16)
  take(E,R)
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  cmp E,0
  eq Ldispose_loop
  cmp E,3
  eq Ldispose_loop
  cmp E,2
  ne 3f
  imm(A,Tag)
3:
  imm(B,2)
  st(B,R,DISPOSE_AWAIT)
  imm(B,1)
  leave
  // Await undefined before a synchronous disposer or at the end.
6:
  imm(B,0)
  st(B,R,DISPOSE_AWAIT)
  cmp F,1
  ne 7f
  imm(A,Tag)
  imm(B,1)
7:
  leave
// The wrapper of a synchronous method rejects instead of throwing.
Ldispose_fallback_failed:
  keep(A,A)
  invoke(Lpromise_new)
  mov C,A
  take(A,B)
  imm(B,2)
  invoke(Lpromise_settle)
  jump 3b
Ldispose_failed:
  mov C,R
  invoke(Ldispose_error)
  jump Ldispose_loop

// In: A = error, C = record. A later error suppresses the previous one.
Ldispose_error:
  entry
  mov R,C
  ld(B,R,DISPOSE_ABRUPT)
  cmp B,0
  eq 1f
  ld(B,R,DISPOSE_ERROR)
  mov D,SP
  keep(A,A)
  keep(B,B)
  imm(C,SuppressedCtor)
  imm(F,2)
  invoke(Lresource_new)
  plus(SP,32)
1:
  imm(B,1)
  st(B,R,DISPOSE_ABRUPT)
  st(A,R,DISPOSE_ERROR)
  leave

Ldispose_done:
  ld(B,R,DISPOSE_ABRUPT)
  ld(D,R,8)
  cmp D,AsyncDisposableCtor
  eq 1f
  cmp B,0
  eq Lreturn_undefined
  ld(A,R,DISPOSE_ERROR)
  jump Lraise
1:
  ld(C,R,DISPOSE_PROMISE)
  imm(A,Tag)
  cmp B,0
  eq 2f
  ld(A,R,DISPOSE_ERROR)
2:
  plus(B,1)
  invoke(Lpromise_settle)
  ld(A,R,DISPOSE_PROMISE)
  leave

  js_text Lusing_word,"using"
.p2align 2
// Keep both words contextual. A for-of head can also assign to "using".
Lresource_open:
  entry
  imm(B,DISPOSE_SIZE)
  invoke(Lallocate_object)
  imm(A,DisposableCtor)
  st(A,C,8)
  imm(A,0)
  st(A,C,DISPOSE_HEAD)
  st(A,C,DISPOSE_DONE)
  st(A,C,DISPOSE_ABRUPT)
  st(A,C,DISPOSE_AWAIT)
  leave

Linterp_require:
  ld16(b,J,0)
  plus(J,2)
  mov A,R
  cmp B,REQUIRE_CALLABLE
  eq 1f
  invoke(Lis_object)
  hs Linterp_gen_next
  jz(B,Lthrow_not_object)
  jump Lthrow_iterator_result
1:
  invoke(Lcallable)
  ne Lthrow_value_callback
  jump Linterp_gen_next

Linterp_suppress:
  interp_frame_slot
  ld(C,B,0)
  plus(J,2)
  interp_frame_slot
  ld(D,B,0)
  plus(J,2)
  imm(A,0x3ff0000000000000)
  cmp D,A
  ne Linterp_gen_next
  mov D,SP
  keep(R,R)
  keep(C,C)
  imm(C,SuppressedCtor)
  imm(F,2)
  invoke(Lresource_new)
  plus(SP,32)
  mov R,A
  jump Linterp_gen_next

Linterp_resource_open:
  invoke(Lresource_open)
  interp_frame_slot
  plus(J,2)
  st(C,B,0)
  jump Linterp_gen_next

Linterp_resource_use:
  interp_frame_slot
  ld(C,B,0)
  ld16(b,J,2)
  plus(J,4)
  mov A,R
  invoke(Lresource_use)
  jump Linterp_gen_next

Linterp_resource_close:
  interp_frame_slot
  ld(C,B,0)
  plus(J,2)
  imm(A,0x3ff0000000000000)
  cmp R,A
  ne 1f
  interp_frame_slot
  ld(A,B,0)
  imm(B,1)
  st(B,C,DISPOSE_ABRUPT)
  st(A,C,DISPOSE_ERROR)
1:
  minus(J,2)
  jump 3f
// An awaited disposer settled. A = value, C = next or throw.
Linterp_resource_resume:
  interp_frame_slot
  mov D,C
  ld(C,B,0)
  cmp D,NativeThrow
  ne 3f
  keep(C,C)
  invoke(Ldispose_error)
  take(C,D)
3:
  keep(C,C)
  invoke(Ldispose_run)
  take(C,D)
  jz(B,4f)
  // Stay on the operands while suspended.
  mov R,A
  invoke(Linterp_gen_owner)
  imm(D,GENERATOR_DISPOSING)
  st(D,B,GENERATOR_DELEGATED)
  jump Linterp_gen_yield
4:
  plus(J,4)
  ld(B,C,DISPOSE_ABRUPT)
  jz(B,Linterp_gen_continue)
  ld(A,C,DISPOSE_ERROR)
  jump Lraise

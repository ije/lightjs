  js_text Lgenerator_name,"Generator"
  js_text Lgenerator_fn_name,"GeneratorFunction"
  js_text Lgenerator_throw_key,"throw"
.p2align 2

// Out: A = %GeneratorFunction.prototype% of this realm
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lgenerator_fn_proto:
  entry
  ld(A,S,GENERATOR_FN_PROTO)
  cmp A,0
  ne 1f
  invoke(Lnew_object)
  st(A,S,GENERATOR_PROTO)
  invoke(Literator_proto)
  st(A,C,PROTO)
  proto_method Literation_next_key,NativeNext
  proto_method Literation_return_key,NativeReturn
  proto_method Lgenerator_throw_key,NativeThrow
  literal Tag+ToStringTagSymbol
  mov B,A
  addr(A,Lgenerator_name)
  imm(E,StrTag)
  bits(A,E)
  invoke(Ladd_property)
  imm(E,CONFIG)
  st(E,D,24)
  keep(C,R)
  invoke(Lnew_object)
  st(A,S,GENERATOR_FN_PROTO)
  literal Tag+GenFnCtor
  addr(B,Lconstructor_key)
  invoke(Ladd_property)
  imm(E,CONFIG)
  st(E,D,24)
  mov A,S
  plus(A,FUNCTION_PROTO)
  imm(E,ObjTag)
  bits(A,E)
  st(A,C,PROTO)
  ld(A,S,GENERATOR_PROTO)
  addr(B,Lproto_key)
  invoke(Ladd_property)
  imm(E,CONFIG)
  st(E,D,24)
  literal Tag+ToStringTagSymbol
  mov B,A
  addr(A,Lgenerator_fn_name)
  imm(E,StrTag)
  bits(A,E)
  invoke(Ladd_property)
  imm(E,CONFIG)
  st(E,D,24)
  take(C,R)
  ld(A,S,GENERATOR_FN_PROTO)
  addr(B,Lconstructor_key)
  invoke(Ladd_property)
  imm(E,CONFIG)
  st(E,D,24)
  ld(A,S,GENERATOR_FN_PROTO)
1:
  leave

Lgenerator_function:
  entry
  mov R,A
  invoke(Lgenerator_fn_proto)
  mov C,R
  untag C
  st(A,C,PROTO)
  invoke(Lnew_object)
  ld(B,S,GENERATOR_PROTO)
  st(B,C,PROTO)
  mov C,R
  untag C
  addr(B,Lproto_key)
  invoke(Ladd_property)
  imm(E,WRITABLE)
  st(E,D,24)
  mov A,R
  leave

#define GENERATOR_PC 32
#define GENERATOR_STATE 40
#define GENERATOR_SIZE 48
#define GENERATOR_STACK 56
#define GENERATOR_DELEGATED 64 // step of a delegated yield
#define GENERATOR_DISPOSING 12 // or an await between two disposers
#define GENERATOR_FRAME 72
#define GENERATOR_RETURN 6 // offset of the return path from GENERATOR_PC

#define GENERATOR_CLOSED 0
#define GENERATOR_RUNNING 1
#define GENERATOR_NEW 2
#define GENERATOR_SUSPENDED 3

// C is the generator function. Return its new iterator in A and C.
Lgenerator_create:
  entry
  mov E,C
  untag E
  ld(E,E,OBJ_HEAD)
  addr(F,Lproto_key)
2:
  jz(E,3f)
  ld(D,E,PROP_KEY)
  mov G,E
  ld(E,E,PROP_NEXT)
  cmp D,F
  ne 2b
  ld(D,G,PROP_FLAGS)
  cmp D,WRITABLE
  ne 3f
  ld(A,G,PROP_VALUE)
  jump 4f
3:
  string_key Lproto_key
  invoke(Llookup)
4:
  imm(B,ObjTag)
  cmp A,B
  hs 1f
  ld(A,S,GENERATOR_PROTO)
1:
  keep(A,R)
  imm(B,GENERATOR_FRAME)
  invoke(Lallocate_object)
  take(B,R)
  st(B,C,PROTO)
  addr(D,Lgenerator_name)
  st(D,C,8)
  leave

Lgenerator_method:
  imm(B,ObjTag)
  cmp A,B
  lo Lthrow_generator_receiver
  untag A
  ld(B,A,8)
  addr(E,Lgenerator_name)
  cmp B,E
  eq 1f
  addr(E,Lasync_gen_name)
  cmp B,E
  ne Lthrow_generator_receiver_raw
1:
Lgenerator_checked:
  mov B,A
  imm(A,Tag)
  cmp F,0
  eq 1f
  ld(A,D,-16)
1:
  ld(E,B,GENERATOR_STATE)
  cmp E,GENERATOR_RUNNING
  eq Lthrow_generator_running
  cmp E,GENERATOR_SUSPENDED
  eq 3f
  // A return or throw before the first next never enters the body.
  cmp C,NativeNext
  ne 2f
  cmp E,GENERATOR_NEW
  eq 4f
  imm(A,Tag)
  jump Lgenerator_done
2:
  imm(E,GENERATOR_CLOSED)
  st(E,B,GENERATOR_STATE)
  cmp C,NativeThrow
  eq Lraise
  jump Lgenerator_done
3:
  // A body whose return path is only a return has no finally block to run.
  cmp C,NativeReturn
  ne 4f
  ld(E,B,GENERATOR_DELEGATED)
  jnz(E,4f)
  ld(E,B,GENERATOR_PC)
  plus(E,GENERATOR_RETURN)
  ld16(e,E,0)
  cmp E,OP_Return
  eq 2b
4:
  keep(B,A)
  addr(A,Lgenerator_uncaught)
  protect
  ld(B,SP,48)
  keep(B,C)
  ld(A,SP,72)
  invoke(Linterp_gen_resume)
  take(B,C)
  take(D,F)
  st(D,S,HANDLER)
  plus(SP,48)
  ld(E,B,GENERATOR_STATE)
  cmp E,GENERATOR_SUSPENDED
  eq 5f
  imm(E,GENERATOR_CLOSED)
  st(E,B,GENERATOR_STATE)
Lgenerator_done:
  tagged B,3
  jump Lgenerator_result
5:
  ld(C,B,GENERATOR_DELEGATED)
  imm(B,0)
  cmp C,2
  eq Ldispatch_done
  tagged B,2
// A direct resume has no callee slot. It returns the value in A and the
// done tag in B, or 0 in B if A is already a result object.
Lgenerator_result:
  ld(C,R,8)
  cmp C,0
  eq Ldispatch_done
  invoke(Lgenerator_object)
  jump Ldispatch_done
// In: A = tagged object that is known to be a generator
Lgenerator_direct:
  entry
  imm(G,0)
  keep(K,G)
  mov R,SP
  untag A
  jump Lgenerator_checked
// Iterator results share one literal shape with the script's own names.
Lresult_shape:
  entry
#ifdef __aarch64__
  adr C,Ldata_key
  add F,C,5
  bl Lintern_name
  mov R,A
  adr C,Literation_done_key
  add F,C,4
  bl Lintern_name
  mov B,R
#else
  addr(B,Ldata_key)
  addr(A,Literation_done_key)
#endif
  ld(C,S,HEAP)
  plus(C,7)
  mask(C,-8)
  imm(D,0)
  st(D,C,0)
  imm(D,16)
  st(D,C,8)
  st(B,C,16)
  st(A,C,24)
  mov D,C
  plus(D,32)
  st(D,S,HEAP)
  plus(C,8)
  imm(D,SHAPE_TAG)
  bits(D,C)
  st(D,S,RESULT_SHAPE)
  leave

// Return {value: A, done: B}.
Lgenerator_object:
  entry
  keep(A,B)
  ld(B,S,RESULT_SHAPE)
  invoke(Lnew_shape)
  take(D,E)
  st(D,C,32)
  st(E,C,40)
  leave
Lgenerator_uncaught:
  take(B,C)
  imm(E,GENERATOR_CLOSED)
  st(E,B,GENERATOR_STATE)
  jump Lraise

// Forward the completion to the inner iterator. A yielded iterator result
// passes through unchanged, including any getters on its value property.
Lgenerator_step:
  entry
  ld(D,R,16)
  imm(E,0)
  st(E,D,GENERATOR_DELEGATED)
  ld(G,D,8)
  ld(D,B,24)
  cmp D,2
  eq 3f
  cmp D,5
  eq 3f
  cmp C,NativeReturn
  eq Lgenerator_fast_return
  cmp C,NativeThrow
  eq Lgenerator_fast_throw
  invoke(Literation_next)
  cmp B,0
  ne 1f
  imm(A,Tag)
1:
  leave
2:
  imm(B,3)
  leave
// The iterator of an array or a string has no throw, and a return only if a prototype got one.
Lgenerator_fast_throw:
  invoke(Literation_close)
  jump Lthrow_iterator_throw
Lgenerator_fast_return:
  keep(A,C)
  invoke(Literation_return)
  jnz(B,Lgenerator_forwarded)
  take(A,C)
  jump 2b
3:
  mov R,B
  keep(A,C)
  ld(B,R,16)
  cmp C,NativeNext
  ne 4f
  ld(A,R,8)
  // A native generator step has no result object to forward to a
  // synchronous generator.
  addr(E,Lgenerator_name)
  cmp G,E
  ne 6f
  cmp D,2
  ne 6f
  tagged E,NativeNext
  cmp A,E
  ne 6f
  imm(E,ObjTag)
  cmp B,E
  lo 6f
  mov E,B
  untag E
  ld(E,E,8)
  addr(F,Lgenerator_name)
  cmp E,F
  ne 6f
  mov A,B
  mov D,SP
  plus(D,16)
  imm(F,1)
  invoke(Lgenerator_direct)
  plus(SP,16)
  imm(C,0)
  tagged E,3
  cmp B,E
  eq 8f
  imm(C,2)
  cmp B,0
  eq 8f
  imm(C,1)
8:
  mov B,C
  leave
4:
  addr(A,Literation_return_key)
  cmp C,NativeReturn
  eq 5f
  addr(A,Lgenerator_throw_key)
5:
  imm(D,StrTag)
  bits(A,D)
  imm(C,At)
  invoke(Lbinary)
  imm(D,Tag)
  mov F,A
  minus(F,D)
  cmp F,1
  hi 6f
  take(A,C)
  cmp C,NativeReturn
  eq 2b
  mov B,R
  ld(D,R,24)
  cmp D,5
  eq 5f
  invoke(Literation_close)
  jump Lthrow_iterator_throw
5:
  // Await the result of return before the TypeError.
  invoke(Literation_return)
  cmp B,0
  eq Lthrow_iterator_throw
  imm(B,7)
  imm(C,0)
  leave
6:
  invoke(Lcallable)
  ne Lthrow_callback
  ld(B,R,16)
  ld(C,SP,0)
  keep(A,B)
  keep(C,C)
  mov B,SP
  imm(A,1)
  invoke(Ldispatch)
  plus(SP,32)
  ld(B,R,24)
  cmp B,5
  ne 1f
  take(B,C)
  imm(B,4)
  leave
1:
Lgenerator_forwarded:
  invoke(Lis_object)
  lo Lthrow_iterator_result
  mov R,A
  mov B,R
  addr(A,Literation_done_key)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  invoke(Lis_truthy)
  cmp A,0
  ne 7f
  take(B,C)
  mov A,R
  imm(B,2)
  leave
7:
  mov B,R
  addr(A,Ldata_key)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  take(B,C)
  imm(B,0)
  leave

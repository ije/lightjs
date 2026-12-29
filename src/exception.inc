// In: A = raw message, B = constructor ID
Lraise_error:
#ifdef __aarch64__
  // A helper without a frame has its return address only here.
  str x30,[sp,-16]!
#endif
  invoke(Lmake_error)
// Unwind to the innermost handler.
// In: A = thrown value, [S,HANDLER] = handler record
// Out: does not return; restores P, K, J and R from the record.
//      Linterp_caught gets the record in B, and sp below all frames.
Lraise:
  invoke(Ldebug_throw)
  mov T,0
Lraise_status:
  ld(B,S,HANDLER)
  cmp B,0
  eq Luncaught
  // The interpreter still needs the frames below its record. A signal could
  // overwrite them below sp.
  ld(C,B,8)
  addr(D,Linterp_caught)
  cmp C,D
  eq Linterp_caught
  mov SP,B
  take(B,C)
  st(B,S,HANDLER)
  take(K,R)
  take(P,J)
#ifdef __aarch64__
  br C
#else
  jmp C
#endif

Luncaught:
  entry_frame B,C,2f
  mov SP,B
  jump Lentry_caught
2:
  jz(T,1f)
  mov A,T
  jump Lexit
1:
  // Only read the constructor on host request. Protect against a
  // second throw from a getter or proxy trap.
  ld(B,S,REPORT_UNCAUGHT)
  cmp B,0
  eq Ltrap
  mov SP,BP
  mov P,S
  plus(P,GLOBALS)
  mov K,S
  plus(K,ROOT_ENV)
  mov R,A
  addr(A,Ltrap)
  protect
  mov B,R
  addr(A,Lconstructor_key)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  mov B,A
  addr(A,Lname_key)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  flat_leaf
  imm(B,0)
  st(B,S,HANDLER)
  imm(B,StrTag)
  cmp A,B
  lo Ltrap
  imm(B,ArrTag)
  cmp A,B
  hs Ltrap
  untag A
  st(A,S,UNCAUGHT)
  jump Ltrap

Lerror_name:
  addr(A,Lwasm_compile_name)
  cmp B,WasmCompileError
  eq 1f
  addr(A,Lwasm_link_name)
  cmp B,WasmLinkError
  eq 1f
  addr(A,Lwasm_runtime_name)
  cmp B,WasmRuntimeError
  eq 1f
  addr(A,Laggregate_name)
  cmp B,AggregateCtor
  eq 1f
  addr(A,Lsuppressed_name)
  cmp B,SuppressedCtor
  eq 1f
  addr(A,Ltype_name)
  cmp B,TypeErr
  eq 1f
  addr(A,Lreference_name)
  cmp B,RefErr
  eq 1f
  addr(A,Lrange_name)
  cmp B,RangeErr
  eq 1f
  addr(A,Lsyntax_name)
  cmp B,SyntaxErr
  eq 1f
  addr(A,Luri_name)
  cmp B,UriErr
  eq 1f
  addr(A,Leval_name)
  cmp B,EvalErr
  eq 1f
  addr(A,Lerror_type)
1:
  ret
  js_text Ltype_name,"TypeError"
  js_text Lreference_name,"ReferenceError"
  js_text Lrange_name,"RangeError"
  js_text Lsyntax_name,"SyntaxError"
  js_text Luri_name,"URIError"
  js_text Leval_name,"EvalError"
  js_text Lsuppressed_name,"SuppressedError"
  js_text Lerror_sep,": "
  js_text Lstack_key,"stack"
  js_text Lstack_limit_key,"stackTraceLimit"
  js_text Lerror_type,"Error"
  js_text Laggregate_name,"AggregateError"
  js_text Lcause_key,"cause"
.p2align 2

// In: A = raw message, B = constructor ID such as TypeErr
// Out: A = tagged error
//      C = raw error
// Clobbers: B, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lmake_error:
  entry
  mov C,B
  mov D,A
  imm(F,0)
  invoke(Lerror_new)
  mov R,A
  mov A,D
  key_value A
  addr(B,Lmessage_key)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,PROP_FLAGS)
  mov A,R
  leave

Lerror_new:
  entry
  keep(D,F)
  mov R,C
  imm(B,Tag)
  plus(C,B)
  string_key Lproto_key
  invoke(Llookup)
  keep(A,R)
  imm(B,ERROR_SIZE)
  invoke(Lallocate_object)
  imm(B,0)
  st(B,C,ERROR_TRAP)
  take(B,R)
  st(B,C,PROTO)
  st(R,C,8)
  invoke(Lerror_frame)
  take(D,F)
  cmp F,0
  eq 1f
  mov R,A
  invoke(Lerror_fields)
  mov A,R
1:
  leave

Laggregate_new:
  imm(C,NativeRef+AggregateCtor)
  entry
  imm(F,0)
  invoke(Lerror_new)
  imm(E,AggregateCtor)
  st(E,C,8)
  leave

Laggregate_error:
  entry
  cmp F,0
  eq Lthrow_no_iterable
  keep(D,F)
  invoke(Laggregate_new)
  mov R,C
  take(D,F)
  keep(D,F)
  minus(D,16)
  minus(F,1)
  invoke(Lerror_fields)
  imm(C,91)
  invoke(Lunary)
  mov B,A
  take(D,F)
  ld(A,D,-16)
  invoke(Lspread_append)
  mov C,R
  invoke(Laggregate_errors)
  leave

// In: A = value
// Out: ZF = 1 and A = raw object if it is an error
// Clobbers: B, flags
// Preserves: C, D, E, F, G, H, T, P, K, J, S, R
Lerror_object:
  imm(B,ObjTag)
  cmp A,B
  lo 1f
  imm(B,BoxTag)
  cmp A,B
  hs 1f
  untag A
  ld(B,A,OBJ_KIND)
  .irp kind,Error,AggregateCtor,SuppressedCtor,WasmCompileError,WasmLinkError,WasmRuntimeError,DomException
    cmp B,\kind
    eq 2f
  .endr
  cmp B,TypeErr
  lo 1f
  cmp B,UriErr
  hi 1f
  cmp B,B
2:
  ret
1:
  cmp S,0
  ret

Lerror_method:
  entry
  mov R,A
  cmp C,ErrorIs
  ne 1f
  cmp F,0
  eq Lreturn_false
  ld(A,D,-16)
  jump 3f
1:
  imm(B,ArrTag)
  cmp A,B
  hs 2f
  invoke(Lcallable)
  ne Lthrow_this_error
2:
  cmp C,ErrorString
  eq 7f
  cmp C,ErrorStackSet
  eq Lerror_set_stack
3:
  invoke(Lerror_object)
  ne 5f
  cmp C,ErrorIs
  eq Lreturn_true
  ld(C,A,ERROR_FRAME)
  invoke(Lstack_text)
  leave
5:
  cmp C,ErrorIs
  eq Lreturn_false
  jump Lreturn_undefined
7:
  string_key Lname_key
  mov A,B
  mov B,R
  imm(C,At)
  invoke(Lbinary)
  imm(B,Tag)
  cmp A,B
  ne 2f
  addr(A,Lerror_type)
  imm(B,StrTag)
  bits(A,B)
  jump 3f
2:
  invoke(Lerror_string)
3:
  keep(A,R)
  string_key Lmessage_key
  mov A,B
  mov B,R
  imm(C,At)
  invoke(Lbinary)
  imm(B,Tag)
  cmp A,B
  eq 4f
  invoke(Lerror_string)
  mov C,A
  untag C
  byte(c,C,0)
  cmp C,0
  ne 5f
4:
  take(A,R)
  leave
5:
  take(B,R)
  mov C,B
  untag C
  byte(c,C,0)
  cmp C,0
  eq 6f
  keep(A,R)
  addr(A,Lerror_sep)
  key_value A
  imm(C,43)
  invoke(Lbinary)
  mov B,A
  take(A,R)
  imm(C,43)
  invoke(Lbinary)
6:
  leave

Lerror_set_stack:
  cmp F,0
  eq Lthrow_type_error
  ld(A,D,-16)
  imm(B,StrTag)
  cmp A,B
  lo Lthrow_type_error
  imm(B,ArrTag)
  cmp A,B
  hs Lthrow_type_error
  keep(A,R)
  literal Tag+Error
  mov C,A
  string_key Lproto_key
  invoke(Llookup)
  cmp A,R
  eq Lthrow_type_error
  take(A,C)
  string_key Lstack_key
  invoke(Lshadow_property)
  jump Lreturn_undefined

// SetterThatIgnoresPrototypeProperties for Error and Iterator accessors.
Lshadow_property:
  entry
  mov D,SP
  keep(C,B)
  keep(B,A)
  imm(C,RefDescriptor)
  imm(F,2)
  invoke(Lreflect)
  take(B,E)
  take(C,D)
  imm(D,Tag)
  cmp A,D
  ne 1f
  mov A,E
  imm(D,ArrTag)
  cmp C,D
  hs 2f
  invoke(Lnative_object)
2:
  invoke(Lcreate_data_property)
  jump 3f
1:
  mov D,SP
  keep(C,B)
  keep(B,A)
  keep(E,A)
  imm(C,RefSet)
  imm(F,3)
  invoke(Lreflect)
  plus(SP,48)
3:
  tagged D,3
  cmp A,D
  ne Lthrow_type_error
  leave

Lerror_string:
  entry
  imm(B,2)
  invoke(Lto_primitive)
  invoke(Lis_symbol)
  eq Lthrow_symbol_string
  jump Lbox_text

Lerror_fields:
  entry
  mov R,C
  keep(D,F)
  ld(F,SP,8)
  cmp F,1
  lo 2f
  ld(D,SP,0)
  ld(A,D,-16)
  imm(B,Tag)
  cmp A,B
  eq 1f
  invoke(Lerror_string)
  mov C,R
  addr(B,Lmessage_key)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
1:
  ld(F,SP,8)
  cmp F,2
  lo 2f
  ld(D,SP,0)
  ld(A,D,-32)
  invoke(Lis_object)
  lo 2f
  string_key Lcause_key
  imm(C,InOp)
  invoke(Lbinary)
  tagged B,3
  cmp A,B
  ne 2f
  ld(D,SP,0)
  ld(B,D,-32)
  addr(A,Lcause_key)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  mov C,R
  addr(B,Lcause_key)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
2:
  take(D,F)
  leave

Laggregate_errors:
  entry
  addr(B,Lerrors_key)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
  tag_object A,C
  leave

// The callback must throw an instance of the expected constructor.
Lassert_throws:
  imm(C,FnTag)
  cmp A,C
  lo Ltrap
  keep(B,A)
  addr(A,Lassert_throws_caught)
  protect
  ld(A,SP,56)
  imm(B,Tag)
  keep(A,B)
  mov B,SP
  imm(A,0)
  invoke(Ldispatch)
  jump Ltrap
Lassert_throws_caught:
  take(B,C)
  invoke(Linstance)
  cmp A,0
  eq Ltrap
  jump Lreturn_undefined

#include "exception_instance.inc"
#include "exception_construct.inc"

#include "stack.inc"

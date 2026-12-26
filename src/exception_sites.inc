// Errors whose values are not in the registers of the site. Each part ends in a
// row of exception_text.inc.

// Make a string of a number.
// In: B = key
// Out: B = tagged key
// Clobbers: A, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lerror_key:
  imm(D,Tag)
  cmp B,D
  hs 1f
  entry
  mov A,B
  invoke(Lto_text)
  imm(B,StrTag)
  bits(B,A)
  leave
1:
  ret

// In: B = key, C = receiver, both are values
Lthrow_define:
  mov P,C
  invoke(Lerror_key)
  mov C,P
  imm(D,ArrTag)
  cmp C,D
  lo 1f
  imm(D,ErrorTag)
  cmp C,D
  hs 1f
  keep(B,C)
  invoke(Larray_index)
  take(B,E)
  cmp D,-1
  eq 1f
  untag C
  array_length E,C,F
  cmp D,-2
  eq Lthrow_redefine
  cmp D,E
  lo Lthrow_redefine
  jump Lthrow_not_definable
1:
  invoke(Ltext_find)
  jnz(D,Lthrow_redefine)
  jump Lthrow_not_definable
Lthrow_define_failed:
  ld(B,SP,DESC_SIZE)
  mov C,R
  imm(D,ErrorTag)
  cmp C,D
  lo Lthrow_define
  jump 1f
Lthrow_define_many:
  ld(B,E,DESC_SIZE)
  mov C,R
1:
  // The key is a raw string or a symbol.
  imm(D,Tag)
  cmp B,D
  hs Lthrow_define
  imm(D,StrTag)
  bits(B,D)
  jump Lthrow_define

Lthrow_denied_super:
  mov B,F
  ld(C,K,FRAME_THIS)
// Say why a store failed.
// In: B = key, C = receiver, both are values
Lthrow_denied:
  // A global variable has no receiver.
  imm(D,Tag)
  cmp C,D
  hs 1f
  mov C,S
  plus(C,GLOBAL_THIS)
  imm(D,ObjTag)
  bits(C,D)
1:
  mov P,B
  mov R,C
  imm(D,ArrTag)
  cmp B,D
  hs Lthrow_read_only
  invoke(Lerror_key)
  mov P,B
  mov C,R
  imm(D,ArrTag)
  cmp C,D
  hs 1f
  mov A,C
  invoke(Lcallable)
  eq 4f
  imm(D,StrTag)
  cmp C,D
  lo Lthrow_not_creatable
  invoke(Larray_index)
  cmp D,-1
  eq Lthrow_not_creatable
  jump Lthrow_read_only
1:
  imm(D,ErrorTag)
  cmp C,D
  hs 2f
  mov A,B
  invoke(Larray_index)
  cmp D,-2
  eq Lthrow_read_only
  untag C
  array_length E,C,F
  cmp D,E
  lo Lthrow_read_only
  jump Lthrow_not_extensible
4:
  invoke(Lnative_object)
2:
  mov D,C
  untag D
  ld(D,D,OBJ_KIND)
  cmp D,ModuleMarker
  eq Lthrow_read_only
  cmp D,DeferredMarker
  eq Lthrow_read_only
  invoke(Ltext_find)
  cmp D,1
  lo Lthrow_not_extensible
  eq Lthrow_set_trap
  ld(E,D,PROP_FLAGS)
  mask(E,ACCESSOR)
  jnz(E,Lthrow_getter_only)
  jump Lthrow_read_only
Lthrow_denied_name:
  ld(B,R,16)
  jump Lthrow_denied
Lthrow_denied_with:
  mov C,E
  ld(B,R,48)
  jump Lthrow_denied

Lthrow_key_primitive:
  tagged T,0
  plus(B,T)
  mov A,R
  jump Lthrow_read
Lthrow_super_read:
  ld(A,R,0)
Lthrow_super_value:
  mov B,C
  jump Lthrow_read
Lthrow_super_write:
  mov C,A
  jump Lthrow_write

// An operator met a symbol. R = 43 for a plus, which can want a string.
Lthrow_symbol_operand:
  cmp R,43
  ne Lthrow_symbol_number
  imm(C,StrTag)
  cmp A,C
  hs Lthrow_symbol_string
  cmp B,C
  hs Lthrow_symbol_string
  jump Lthrow_symbol_number
// A = value less Tag
Lthrow_to_number:
  tagged B,0
  plus(A,B)
  invoke(Lis_symbol)
  eq Lthrow_symbol_number
  jump Lthrow_bigint_number

Lthrow_uninitialized_property:
  ld(B,D,PROP_KEY)
  jump Lthrow_uninitialized_key
// R = reference record. A resolved one has no name.
Lthrow_uninitialized_name:
  ld(B,R,16)
  imm(A,StrTag)
  cmp B,A
  hs Lthrow_uninitialized_key
  tagged R,ArrayHole
  jump Lthrow_uninitialized
Lthrow_undefined_name:
  ld(B,R,16)
  jump Lthrow_undefined
Lthrow_undefined_with:
  ld(B,R,48)
  jump Lthrow_undefined
Lthrow_undefined_eval:
  ld(B,F,16)
  jump Lthrow_undefined

// B = raw function
Lthrow_class_call:
  imm(A,FnTag)
  bits(B,A)
  jump Lthrow_class_function
// The callee is the first argument value of a call.
Lthrow_not_callable:
  ld(C,D,0)
  jump Lthrow_not_function
Lthrow_needs_new_ref:
  plus(C,NativeRef)
  jump Lthrow_needs_new
Lthrow_not_changeable:
  tag_object A,B
  ld(C,B,NONEXT)
  mask(C,1)
  jnz(C,Lthrow_not_extensible_proto)
  minus(B,S)
  cmp B,OBJECT_PROTO
  eq Lthrow_immutable_proto
  jump Lthrow_cyclic_proto
Lthrow_uninitialized_entry:
  mov D,C
  jump Lthrow_uninitialized_property
// A lookup of a property of null or undefined.
// In: A = key, B = value
Lthrow_read:
  tagged D,IteratorSymbol
  cmp A,D
  ne Lthrow_read_key
  mov A,B
  jump Lthrow_no_iterator
// Bytecode has its record in a register of the frame.
// In: R = record
Lthrow_iteration:
  ld(B,R,16)
// B = source
Lthrow_iteration_method:
  mov A,B
  ld(D,K,FRAME_SP)
  cmp R,D
  lo Lthrow_no_iterator
  cmp R,K
  hs Lthrow_no_iterator
  jump Lthrow_not_iterable
Lthrow_no_iterable:
  imm(A,Tag)
  jump Lthrow_no_iterator
Lthrow_no_resolver:
  imm(A,Tag)
  jump Lthrow_resolver
Lthrow_iterator_callback:
  ld(A,R,ITER_HELPER_ARG)
  jump Lthrow_callback
Lthrow_helper_receiver:
  tag_object A,R
  jump Lthrow_helper_next
Lthrow_promise_receiver:
  mov A,R
  imm(B,Tag)
  minus(R,S)
  cmp R,SCRIPT_SIZE
  hs Lthrow_then_receiver
  jump Lthrow_then_receiver_raw

.macro raw_receiver name
Lthrow_\name\()_raw:
  imm(B,ObjTag)
  bits(A,B)
  jump Lthrow_\name
.endm
  .irp name,receiver,array_next,string_next,generator_receiver,then_receiver,deref_receiver,collection_next
    raw_receiver \name
  .endr
  .irp name,view_receiver,buffer_receiver,integer_view,wait_view,shared_view
    raw_receiver \name
  .endr

// In: C = private name or brand, R = At, InOp or 61, both on the stack
Lthrow_private_value:
  take(C,R)
Lthrow_private:
  ld(B,S,ERROR_NAME)
  cmp R,At
  eq Lthrow_private_read
  cmp R,InOp
  ne Lthrow_private_write
  mov A,B
  mov B,C
  jump Lthrow_in
.irp name,constant,getter,setter
Lthrow_private_\name:
  ld(B,S,ERROR_NAME)
  jump Lthrow_private_no_\name
.endr

// In: C = id of the method, A = receiver
Lthrow_primitive_receiver:
  cmp C,NumberFixed
  hs Lthrow_this_number
  cmp C,NativeNumberLocale
  eq Lthrow_this_number
  cmp C,NativeBigLocale
  eq Lthrow_this_bigint
  cmp C,NativeBoolValue
  eq Lthrow_this_boolean
  cmp C,NativeBoolText
  eq Lthrow_this_boolean
  cmp C,NativeNumberValue
  eq Lthrow_this_number
  cmp C,NativeNumberText
  eq Lthrow_this_number
  jump Lthrow_this_bigint
Lthrow_digits:
  ld(C,R,8)
  cmp C,NumberPrecision
  eq Lthrow_digits_precision
  jump Lthrow_digits_exponent
Lthrow_string_receiver:
  mov C,R
  plus(C,StringMethods)
  jump Lthrow_this_string

// R = frame of an array method
Lthrow_array_receiver:
  ld(C,R,ARRAY_METHOD_ID)
  jump Lthrow_array_null
Lthrow_array_callback:
  ld(E,R,ARRAY_METHOD_VIEW)
  jnz(E,Lthrow_value_callback)
  jump Lthrow_callback
Lthrow_array_index:
  ld(E,R,ARRAY_METHOD_VIEW)
  jnz(E,Lthrow_view_index)
  jump Lthrow_index
Lthrow_array_detached:
  ld(C,R,ARRAY_METHOD_ID)
  jump Lthrow_view_detached
Lthrow_array_delete:
  mov P,D
  mov R,E
  jump Lthrow_not_deletable
Lthrow_array_write:
  take(B,C)
  jump Lthrow_denied
Lthrow_push_size:
  minus(A,B)
  jump Lthrow_push_total
Lthrow_assign:
  ld(B,SP,0)
  ld(C,R,8)
  jump Lthrow_denied

// An argument of Reflect must be an object. Its method is in the R that
// Lnative_object saved.
Lthrow_native_object:
  mov A,R
  ld(C,SP,16)
  cmp C,InOp
  eq 1f
  mov D,C
  minus(D,RefApply)
  cmp D,RefSetProto-RefApply
  hi Lthrow_not_object
  jump Lthrow_reflect_receiver
1:
  mov B,A
  ld(A,SP,8)
  jump Lthrow_in
Lthrow_reflect_receiver:
  cmp C,RefApply
  eq Lthrow_no_function
  jump Lthrow_reflect_object
Lthrow_no_function:
  imm(A,Tag)
  jump Lthrow_apply

// Strict code gets here right after the delete.
Lthrow_undeleted:
  ld(P,S,DELETE_KEY)
  ld(R,S,DELETE_OBJECT)
  mov B,R
  if_proxy B,C,D,Lthrow_delete_trap
  jump Lthrow_not_deletable

// Broken invariants of proxies. R = frame of Lproxy_op
Lthrow_revoked_target:
  imm(C,RefConstruct)
  jump Lthrow_revoked
Lthrow_proxy_revoked:
  ld(C,R,32)
  jump Lthrow_revoked
Lthrow_proxy_trap:
  ld(C,R,32)
  ld(E,R,40)
  jump Lthrow_trap_type
Lthrow_proxy_call_revoked:
  invoke(1f)
  jump Lthrow_revoked
Lthrow_proxy_call_trap:
  ld(H,SP,24)
  ld(E,SP,8)
  invoke(1f)
  jump Lthrow_trap_type
1:
  imm(C,RefApply)
  jnz(H,2f)
  imm(C,RefConstruct)
2:
  ret
// In: C = operation, D = key
Lthrow_proxy_mutate:
  mov P,D
  cmp C,RefDefine
  eq Lthrow_trap_key
  jump Lthrow_trap_false
Lthrow_proxy_prevent:
  imm(C,RefPrevent)
  jump Lthrow_trap_false
Lthrow_proxy_freeze:
  ld(P,SP,0)
  ld(P,P,0)
  imm(C,RefDefine)
  jump Lthrow_trap_key
Lthrow_proxy_config:
  ld(P,R,8)
  cmp E,RefHas
  eq Lthrow_has_config
  cmp E,RefDelete
  eq Lthrow_delete_config
  jump Lthrow_descriptor_config
Lthrow_proxy_extensible:
  ld(P,R,8)
  ld(E,R,32)
  cmp E,RefHas
  eq Lthrow_has_extensible
  cmp E,RefDelete
  eq Lthrow_delete_extensible
  jump Lthrow_descriptor_extensible
Lthrow_proxy_set_accessor:
  ld(P,R,8)
  jump Lthrow_set_accessor
Lthrow_proxy_get_accessor:
  ld(P,R,8)
  jump Lthrow_get_accessor
Lthrow_proxy_value:
  ld(P,R,8)
  ld(C,R,32)
  cmp C,RefSet
  eq Lthrow_set_value
  mov B,P
  ld(C,R,0)
  invoke(Ltext_find)
  ld(A,R,40)
  imm(B,Tag)
  jz(D,Lthrow_get_value)
  ld(B,D,PROP_VALUE)
  jump Lthrow_get_value
Lthrow_proxy_extensible_result:
  cmp C,RefPrevent
  eq Lthrow_prevent_extensible
  jump Lthrow_extensible_value
Lthrow_proxy_proto:
  ld(C,R,32)
  cmp C,RefGetProto
  eq Lthrow_proto_value
  jump Lthrow_proto_change
Lthrow_proxy_adding:
  ld(P,R,8)
  ld(C,R,32)
  cmp C,RefDefine
  eq Lthrow_define_adding
  jump Lthrow_descriptor_value
Lthrow_proxy_incompatible:
  ld(P,R,8)
  ld(C,R,32)
  cmp C,RefDefine
  eq Lthrow_define_value
  jump Lthrow_descriptor_value
Lthrow_proxy_configurable:
  ld(P,R,8)
  ld(C,R,32)
  cmp C,RefDefine
  eq Lthrow_define_config
  jump Lthrow_descriptor_reports

// In: C = id of the method, A = receiver
Lthrow_collection_receiver:
  minus(C,CollectionMethods)
  mov H,C
  shrq(H,4)
  plus(H,SetCtor)
Lthrow_collection_kind:
  plus(C,CollectionMethods)
  jump Lthrow_method_receiver
Lthrow_view_receiver:
  imm(H,ViewMarker)
  plus(C,NativeRef)
  jump Lthrow_method_receiver
Lthrow_weak_value:
  cmp H,WeakSetCtor
  eq Lthrow_weak_set
  jump Lthrow_weak_key
Lthrow_set_other:
  plus(C,CollectionMethods)
  jump Lthrow_set_argument
Lthrow_set_has:
  addr(A,Lhas_key)
  jump Lthrow_set_method
Lthrow_set_keys:
  addr(A,Lkeys_key)
  jump Lthrow_set_method
Lthrow_no_callback:
  imm(A,Tag)
  jump Lthrow_value_callback
Lthrow_no_callback_type:
  imm(A,Tag)
  jump Lthrow_callback
Lthrow_no_hint:
  imm(A,Tag)
  jump Lthrow_hint
Lthrow_write_failed:
  mov P,B
  mov R,C
  jump Lthrow_not_creatable
// A = value less the tag of false
Lthrow_to_bigint_lost:
  tagged B,2
  plus(A,B)
  jump Lthrow_to_bigint
Lthrow_regexp_argument_name:
  mov C,R
  plus(C,StringMethods)
  jump Lthrow_regexp_argument
Lthrow_regexp_global_name:
  mov C,R
  plus(C,StringMethods)
  jump Lthrow_regexp_global

// R = descriptor of an Intl option
Lthrow_option:
  mov B,R
  plus(B,8)
  jump Lthrow_option_range
Lthrow_no_intl_key:
  imm(R,Tag)
  jump Lthrow_intl_key
Lthrow_relative_unit:
  ld(A,R,112)
  jump Lthrow_unit_argument
// In: C = id of the method, R = its number in the class, A = receiver
Lthrow_intl_receiver:
  minus(C,R)
  jump 1f
// In: C = id of the class, A = raw receiver
Lthrow_intl_kind:
  imm(B,ObjTag)
  bits(A,B)
1:
  mov H,C
  plus(C,R)
  jump Lthrow_intl_receiver_text
Lthrow_view_method:
  plus(C,NativeRef)
  jump Lthrow_view_detached
Lthrow_clone_value:
  mov R,A
  jump Lthrow_clone_error

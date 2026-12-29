// Validate ordinary objects and functions before reading their headers.
Lrequire_object:
  imm(D,ObjTag)
  cmp A,D
  lo Lthrow_not_object
  ret

Lobject_unary:
  cmp R,ArrayProto
  eq Lbuiltin_proto
  cmp R,StringProto
  eq Lbuiltin_proto
  if_proxy A,D,H,Lproxy_object_unary
  imm(B,ArrTag)
  cmp A,B
  hs 1f
  invoke(Lcallable)
  ne 3f
  mov C,A
  invoke(Lnative_object)
  cmp R,Prevent
  lo 2f
  cmp R,Freeze
  hi 2f
  // Change the object behind a built-in function, but return the function.
  keep(A,A)
  mov A,C
  mov C,R
  invoke(Lunary)
  take(A,B)
  leave
2:
  mov A,C
  jump 1f
3:
  cmp R,GetProto
  ne 2f
  invoke(Lprimitive_proto)
  leave
2:
  cmp R,Keys
  lo 3f
  imm(C,Box)
  invoke(Lunary)
  jump 1f
3:
  cmp R,IsExtensible
  eq Lreturn_false
  cmp R,IsSealed
  eq Lreturn_true
  cmp R,IsFrozen
  eq Lreturn_true
  cmp R,Prevent
  lo Lthrow_to_object
  cmp R,Freeze
  hi Lthrow_to_object
  leave
1:
  imm(B,ErrorTag)
  cmp A,B
  hs Lintegrity_nonarray
  cmp R,GetProto
  ne 3f
  mov C,A
  untag C
  ld(D,C,ARR_BACKING)
  cmp D,0
  eq 4f
  untag D
  ld(A,D,PROTO)
  leave
4:
  minus(C,S)
  cmp C,SCRIPT_SIZE
  lo 8f
  invoke(Lrealm_array_proto)
  leave
8:
  imm(R,ArrayProto)
  jump Lbuiltin_proto
3:
  cmp R,Keys
  lo Larray_integrity
  cmp R,OwnSymbols
  ls Larray_keys
  cmp R,DefineMany
  eq Larray_keys
  jump Lthrow_to_object
Larray_integrity:
  mov C,A
  untag C
  ld(D,C,ARR_CAPACITY)
  cmp R,IsExtensible
  ne 1f
  mask(D,FROZEN_FLAG)
  cmp D,0
  ne Lreturn_false
  ld(C,C,ARR_BACKING)
  cmp C,0
  eq Lreturn_true
  untag C
  jump Lintegrity
1:
  cmp R,IsSealed
  hs 6f
  cmp R,Seal
  lo 5f
  bits(D,SEALED_FLAG)
  cmp R,Freeze
  ne 1f
  bits(D,FROZEN_FLAG+LENGTH_LOCK)
1:
  st(D,C,ARR_CAPACITY)
5:
  mov C,A
  invoke(Larray_backing)
  untag C
  jump Lintegrity
6:
  mov E,D
  mask(D,FROZEN_FLAG)
  cmp D,0
  ne Lreturn_true
  ld(D,C,ARR_BACKING)
  cmp D,0
  eq Lreturn_false
  cmp R,IsSealed
  eq 6f
  mask(E,LENGTH_LOCK)
  cmp E,0
  eq Lreturn_false
  jump 7f
6:
  mask(E,SEALED_FLAG)
  cmp E,0
  ne 8f
7:
  ld(F,C,ARR_LENGTH)
  ld(C,C,ARR_ELEMENTS)
  tagged H,ArrayHole
7:
  cmp F,0
  eq 8f
  ld(G,C,0)
  cmp G,H
  ne Lreturn_false
  plus(C,8)
  minus(F,1)
  jump 7b
8:
  mov C,D
  untag C
  jump Lintegrity
Lintegrity_nonarray:
  imm(C,ObjTag)
  cmp A,C
  hs 1f
  cmp R,GetProto
  ne Lthrow_to_object
  untag A
  ld(C,A,0)
  mov B,A
  minus(A,S)
  cmp A,SCRIPT_SIZE
  lo 8f
  mov A,C
  invoke(Lrealm_value)
  mov C,A
8:
  string_key Lproto_key
  invoke(Llookup)
  leave
1:
  invoke(Lrequire_object)
  mov C,A
  untag C
  ld(D,C,OBJ_KIND)
  cmp D,GlobalThis
  ne 2f
  invoke(Lglobal_init)
2:
  cmp R,GetProto
  ne 1f
  ld(A,C,PROTO)
  imm(B,Tag)
  cmp A,B
  lo 2f
  imm(B,StrTag)
  cmp A,B
  hs 2f
  mov B,C
  minus(B,S)
  cmp B,SCRIPT_SIZE
  lo 2f
  mov B,C
  invoke(Lrealm_value)
2:
  leave
1:
  ld(D,C,OBJ_KIND)
  cmp D,Arguments
  ne 2f
  invoke(Larguments_expand)
  jump 1f
2:
  cmp D,StringBox
  ne 2f
  invoke(Lbox_expand)
  jump 1f
2:
  // Slots have no attributes. Only a sealed or frozen object needs any.
  object_slots E,C,4f
  cmp R,Seal
  eq 3f
  cmp R,Freeze
  eq 3f
  cmp R,IsSealed
  lo 4f
  cmp R,IsFrozen
  hi 4f
  sealed_object E,C
  eq 4f
3:
  invoke(Lslots_expand)
  jump 1f
4:
  if_attributes D,E,Lattr_integrity
  shrq(D,48)
  compare_shape D
  ne 1f
  cmp R,Keys
  hs Lshape_names
  jump Lintegrity_layout
Lintegrity_expand:
  invoke(Lshape_expand)
  jump 1f
1:
  cmp R,Keys
  hs Lobject_keys
Lintegrity:
  inline_size C,D,1f
  invoke(Linline_expand)
1:
  ld(D,C,NONEXT)
  mask(D,1)
  cmp R,IsExtensible
  ne 1f
  cmp D,0
  eq Lreturn_true
  jump Lreturn_false
1:
  ld(E,C,OBJ_KIND)
  cmp E,TypedMarker
  ne 1f
  invoke(Ltyped_variable)
  eq 3f
  cmp R,IsSealed
  hs Lreturn_false
  jump Lthrow_freeze_view
3:
  cmp R,Prevent
  eq 1f
  ld(F,C,TYPED_COUNT)
  cmp F,0
  eq 1f
  typed_immutable C,F
  ne 1f
  cmp R,IsSealed
  hs Lreturn_false
  seal_object C,D
  jump Lthrow_freeze_view
1:
  keep(D,D)
  invoke(Lclosure_expand)
  take(D,E)
  imm(B,CONFIG)
  cmp R,Freeze
  eq 2f
  cmp R,IsFrozen
  ne 3f
2:
  bits(B,WRITABLE)
3:
  cmp R,IsSealed
  hs 5f
  invalidate_prototype C
  seal_object C,D
  cmp R,Prevent
  eq 4f
  invoke(Lforget_properties)
  imm(D,-1)
  xorq(B,D)
1:
  ld(C,C,PROP_NEXT)
  cmp C,0
  eq 4f
  ld(E,C,PROP_KEY)
  if_private E,D,1b
  ld(D,C,PROP_FLAGS)
  cmp R,Freeze
  ne 2f
  mov E,D
  mask(E,MODULE_ALIAS)
  cmp E,0
  ne Lthrow_freeze_module
  // Freezing a mapped argument captures its current parameter value.
  mov E,D
  mask(E,ARGUMENT_ALIAS)
  cmp E,0
  eq 2f
  ld(E,C,PROP_ALIAS)
  ld(E,E,0)
  st(E,C,PROP_VALUE)
  imm(E,Tag)
  st(E,C,PROP_ALIAS)
  mask(D,-ARGUMENT_ALIAS-1)
  mask(D,-GLOBAL_ALIAS-1)
2:
  mask(D,B)
  st(D,C,PROP_FLAGS)
  jump 1b
4:
  leave
5:
  cmp D,0
  eq Lreturn_false
6:
  ld(C,C,PROP_NEXT)
  cmp C,0
  eq Lreturn_true
  ld(E,C,PROP_KEY)
  if_private E,D,6b
  ld(D,C,PROP_FLAGS)
  mask(D,B)
  cmp D,0
  ne Lreturn_false
  jump 6b

// The same for an object with a layout, which keeps one.
// In: A = tagged object, C = raw object, R = operation
Lintegrity_layout:
  ld(D,C,NONEXT)
  mask(D,1)
  cmp R,IsExtensible
  ne 1f
  jz(D,Lreturn_true)
  jump Lreturn_false
1:
  cmp R,IsSealed
  hs 2f
  cmp R,Prevent
  lo Lintegrity_expand
  invalidate_prototype C
  invoke(Lfix_layout)
  jz(D,Lintegrity_expand)
  seal_object C,D
  leave
2:
  jz(D,Lreturn_false)
  ld(D,C,OBJ_KIND)
  untag D
  fixed_level E,D
  plus(E,IsSealed-FIXED_SEAL)
  cmp E,R
  hs Lreturn_true
  // Only private fields are left out.
  ld(E,D,0)
#ifdef __aarch64__
  shape_keys D,E
#endif
3:
  mov F,D
  plus(F,E)
  ld(F,F,0)
  if_private_key F,G,wg,4f
  jump Lreturn_false
4:
  minus(E,8)
  jnz(E,3b)
  jump Lreturn_true

Lhas_property:
  if_private B,D,Lprivate_has
  if_proxy A,C,D,Lproxy_has
  mov C,A
  imm(D,ArrTag)
  cmp C,D
  lo 1f
  imm(D,ErrorTag)
  cmp C,D
  lo Larray_has
1:
  jump Lindexed_query
Lhas_property_chain:
  invoke(Lfind_property)
  imm(F,ObjTag)
  cmp E,F
  hs Lproxy_has_chain
  cmp D,0
  ne Lreturn_true
  jump Lreturn_false

Lbuiltin_get:
  // The caller has already ruled out own indices and length.
  mov D,S
  cmp C,ArrayProto
  mov R,B
  imm(B,ObjTag)
  ne 1f
  plus(D,ARRAY_PROTO-STRING_PROTO)
1:
  plus(D,STRING_PROTO)
  bits(B,D)
  keep(A,C)
  mov A,R
  invoke(Lplace_load)
  eq 2f
  take(A,C)
  mov B,R
  jump 1f
2:
  plus(SP,16)
  leave
1:
  keep(A,B)
  invoke(Lunary)
  mov C,A
  take(A,B)
  invoke(Llookup_receiver)
  leave

// Initialize a prototype on its first use in each execution.
Lbuiltin_proto:
  mov C,S
  cmp R,ArrayProto
  ne 1f
  plus(C,ARRAY_PROTO)
  addr(G,Larray_names)
  imm(H,ArrayMethods)
  jump 2f
1:
  plus(C,STRING_PROTO)
  addr(G,Lstring_names)
  imm(H,StringMethods)
2:
  ld(D,C,OBJ_KIND)
  cmp D,0
  ne Lbuiltin_proto_done
  st(R,C,OBJ_KIND)
  st(D,C,NONEXT)
  root_proto D,E
  st(D,C,PROTO)
  tagged A,ArrayCtor
  cmp R,ArrayProto
  eq 1f
  tagged A,NativeRef+ToString
1:
  addr(B,Lconstructor_key)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,PROP_FLAGS)
  imm(A,0)
  addr(B,Llength_name)
  invoke(Ladd_property)
  imm(E,0)
  cmp R,ArrayProto
  ne 1f
  imm(E,WRITABLE+ARRAY_LENGTH_FLAG)
1:
  st(E,D,PROP_FLAGS)
  tagged A,IteratorSymbol
  mov B,A
  tagged A,ArrayValues
  cmp R,ArrayProto
  eq 2f
  tagged A,NativeRef+IterString
2:
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  cmp R,ArrayProto
  ne 2f
  imm(E,WRITABLE+CONFIG+ITERATION_SLOT)
2:
  st(E,D,PROP_FLAGS)
  cmp R,ArrayProto
  ne 2f
  keep(G,H)
  keep(C,R)
  invoke(Lnew_object)
  tagged A,1
  st(A,C,PROTO)
  addr(G,Lunscopable_names)
6:
  tagged A,3
  mov B,G
  invoke(Ladd_property)
  plus(G,1<<TEXT_ROW_SHIFT)
  byte(e,G,0)
  cmp E,0
  ne 6b
  tagged A,IteratorSymbol+11
  mov B,A
  tag_object A,C
  take(C,R)
  take(G,H)
  invoke(Ladd_property)
  imm(E,CONFIG)
  st(E,D,PROP_FLAGS)
2:
  imm(A,Tag)
  plus(H,A)
3:
  byte(a,G,0)
  cmp A,255
  eq Lbuiltin_proto_done
  plus(A,H)
  plus(G,2)
  mov B,G
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,PROP_FLAGS)
4:
  byte(e,G,0)
  plus(G,1)
  cmp E,0
  ne 4b
  jump 3b
Lbuiltin_proto_done:
  tag_object A,C
  leave

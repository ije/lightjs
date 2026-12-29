  js_text Lproto_key,"prototype"
  js_text Lliteral_proto_key,"__proto__"
  js_text Lconstructor_key,"constructor"
  js_text Lset_key,"set"
  js_text Lwritable_key,"writable"
  js_text Lenumerable_key,"enumerable"
  js_text Lconfig_key,"configurable"
  js_text Lown_key,"hasOwnProperty"
  js_text Lenum_key,"propertyIsEnumerable"
  js_text Lhas_proto_key,"isPrototypeOf"
  js_text Lcall_key,"call"
  js_text Lbind_key,"bind"
  js_text Lapply_key,"apply"
  js_text Lcaller_key,"caller"
  js_text Ldef_getter_key,"__defineGetter__"
  js_text Ldef_setter_key,"__defineSetter__"
  js_text Llookup_getter_key,"__lookupGetter__"
  js_text Llookup_setter_key,"__lookupSetter__"
.p2align 2

.macro proto_method key,op
  tagged A,\op
  addr(B,\key)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,PROP_FLAGS)
.endm

Linit_proto:
  entry
  mov C,S
  plus(C,OBJECT_PROTO)
  proto_method Lconstructor_key,Object
  proto_method Lown_key,NativeOwn
  proto_method Lhas_proto_key,NativeProto
  proto_method Lenum_key,NativeEnumerable
  proto_method Lstring_key,NativeObjectText
  proto_method Lvalue_key,NativeValue
  proto_method Larray_locale_key,NativeObjectLocale
  proto_method Ldef_getter_key,LegacyDefGetter
  proto_method Ldef_setter_key,LegacyDefSetter
  proto_method Llookup_getter_key,LegacyGetGetter
  proto_method Llookup_setter_key,LegacyGetSetter
  tagged A,LegacyGetProto
  addr(B,Lliteral_proto_key)
  invoke(Ladd_property)
  imm(E,ACCESSOR+CONFIG)
  st(E,D,PROP_FLAGS)
  tagged A,LegacySetProto
  st(A,D,PROP_SETTER)
  st(D,S,INITIAL_PROTO_HEAD)
  mov C,S
  plus(C,FUNCTION_PROTO)
  imm(A,FnPrototype)
  st(A,C,OBJ_KIND)
  imm(A,0)
  st(A,C,OBJ_HEAD)
  st(A,C,NONEXT)
  root_proto A,B
  st(A,C,PROTO)
  imm(A,0)
  addr(B,Llength_name)
  invoke(Ladd_property)
  imm(E,CONFIG)
  st(E,D,PROP_FLAGS)
  addr(A,Lempty)
  imm(B,StrTag)
  bits(A,B)
  addr(B,Lname_key)
  invoke(Ladd_property)
  imm(E,CONFIG)
  st(E,D,PROP_FLAGS)
  proto_method Lcall_key,NativeCall
  proto_method Lbind_key,NativeBind
  proto_method Lapply_key,NativeApply
  proto_method Lconstructor_key,NativeRef+Function
  proto_method Lstring_key,NativeString
  tagged A,IteratorSymbol+3
  mov B,A
  tagged A,NativeHasInstance
  invoke(Ladd_property)
  imm(E,0)
  st(E,D,PROP_FLAGS)
  tagged A,NativeTypeThrow
  addr(B,Lcaller_key)
  invoke(Ladd_property)
  imm(E,ACCESSOR+CONFIG)
  st(E,D,PROP_FLAGS)
  st(A,D,PROP_SETTER)
  addr(B,Larguments_name)
  invoke(Ladd_property)
  imm(E,ACCESSOR+CONFIG)
  st(E,D,PROP_FLAGS)
  st(A,D,PROP_SETTER)
  leave

Lobject_legacy:
  entry
  mov R,C
  imm(B,Tag)
  mov C,A
  minus(C,B)
  cmp C,1
  ls Lthrow_to_object
  cmp R,NativeValue
  ne 1f
  imm(C,Wrap)
  invoke(Lunary)
  leave
1:
  cmp R,NativeObjectLocale
  ne 1f
  keep(A,A)
  mov B,A
  addr(A,Lstring_key)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  st(A,SP,0)
  mov B,SP
  imm(A,0)
  invoke(Ldispatch)
  plus(SP,16)
  leave
1:
  cmp R,LegacyGetProto
  ne 1f
  imm(C,GetProto)
  invoke(Lunary)
  leave
1:
  cmp F,0
  eq 2f
  ld(B,D,-16)
2:
  cmp R,LegacySetProto
  ne 3f
  mov E,A
  mov A,B
  imm(C,ArrTag)
  cmp A,C
  hs 2f
  tagged C,1
  cmp A,C
  eq 2f
  invoke(Lcallable)
  ne Lreturn_undefined
2:
  mov B,E
  imm(C,SetProto)
  invoke(Lbinary)
  jump Lreturn_undefined
3:
  keep(B,R)
  keep(D,F)
  imm(C,Wrap)
  invoke(Lunary)
  take(D,F)
  take(B,R)
  cmp R,LegacyGetGetter
  hs 5f
  cmp F,2
  lo Lthrow_expecting_function
  keep(B,A)
  ld(A,D,-32)
  invoke(Lcallable)
  ne Lthrow_expecting_function
  keep(A,R)
  invoke(Lnew_object)
  mov R,A
  take(A,D)
  addr(B,Lget_key)
  cmp D,LegacyDefGetter
  eq 4f
  addr(B,Lset_key)
4:
  invoke(Ladd_property)
  tagged A,3
  addr(B,Lenumerable_key)
  invoke(Ladd_property)
  addr(B,Lconfig_key)
  invoke(Ladd_property)
  mov A,R
  drop_proto A,C,D
  take(B,E)
  invoke(Llegacy_define)
  jump Lreturn_undefined
5:
  // ToPropertyKey happens once, even when a proxy changes the prototype.
  root_proto C,D
  invoke(Lfind_own)
  imm(C,Tag)
  cmp B,C
  hs 6f
  imm(C,StrTag)
  bits(B,C)
6:
  keep(A,B)
  mov C,A
  mov A,B
  mov B,C
  imm(C,Descriptor)
  invoke(Lbinary)
  take(C,B)
  imm(D,Tag)
  cmp A,D
  ne 7f
  mov A,C
  keep(B,R)
  imm(C,GetProto)
  invoke(Lunary)
  take(B,R)
  tagged D,1
  cmp A,D
  ne 6b
  jump Lreturn_undefined
7:
  mov C,A
  untag C
  addr(B,Lget_key)
  cmp R,LegacyGetGetter
  eq 8f
  addr(B,Lset_key)
8:
  invoke(Lscan_own)
  cmp D,0
  eq Lreturn_undefined
  ld(A,D,PROP_VALUE)
  leave
Llegacy_define:
  entry
  jump Ldefine_property

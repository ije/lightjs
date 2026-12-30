// The record holds the key cursor, the end of the keys, the object and the
// mode: zero before the first key, the object itself while it is the only
// source of keys, or null for a list with the keys of its prototypes too.
// On ARM64 the mode is the kind word of the object if its layout lends the
// keys. While the object keeps this word, it has all of them.
// In: A = record
// Out: A = next key, or undefined at the end
// Clobbers: B, C, D, E, F, G, H, T, on ARM64 also x9-x17
// Preserves: P, K, J, S, R
Lfor_in_next:
#ifdef __aarch64__
  // The next own key of a layout, see Lfor_next_key
  ldp x9,x10,[x0]
  ldp x11,x12,[x0,16]
  cmp x9,x10
  b.EQ 2f
  cmp x12,JS_TAG
  b.HS 1f
  and x11,x11,0xffffffffffff
  ldr x13,[x11,OBJ_KIND]
  cmp x13,x12
  b.NE 1f
  ldr x10,[x9],8
  cmp x10,JS_TAG
  b.HS 1f
  str x9,[x0]
  mov x0,StrTag
  orr x0,x0,x10
  ret
2:
  cbz x12,3f
  mov x0,JS_TAG
  ret
3:
  // Start with the keys that the row of the layout has, see Llent_keys. The only
  // prototype must be Object.prototype, and FORIN_CLEAN tells that no key there
  // is enumerable.
  eor x13,x11,OBJECT_TAG
  sub x14,x13,S
  cmp x14,SCRIPT_SIZE
  b.HS 1f
  ldp x14,x15,[x13,OBJ_KIND]
  add x16,S,OBJECT_PROTO
  eor x17,x16,OBJECT_TAG
  cmp x15,x17
  b.NE 1f
  ldp x15,x17,[x16]
  cbnz x17,1f
  ldr x16,[S,REALM_ROOT]
  add x16,x16,FORIN_CLEAN&~4095
  ldr x17,[x16,FORIN_CLEAN&4095]
  ldr x16,[x16,(FORIN_CLEAN&4095)+8]
  cmp x15,x17
  ccmp x15,x16,4,NE
  b.NE 1f
  ldr x15,[S,MEMBER_TABLE]
  cbz x15,1f
  adr x9,Llent_keys
  field_row x10,x9,x14,x15
  ldp x15,x16,[x10,FIELD_KEY]
  cmp x15,x9
  ccmp x16,x14,0,EQ
  b.NE 1f
  ldp x9,x10,[x10,FIELD_NAME]
  ldr x11,[x9],8
  stp x9,x10,[x0]
  str x14,[x0,24]
  mov x0,StrTag
  orr x0,x0,x11
  ret
// The key of a row of Lshape_find for a layout that lends its keys to for-in and
// starts with a string. FIELD_NAME is the address of the first key and FIELD_AT
// the end of the keys.
.p2align 3
Llent_keys: .quad 0
1:
#else
  mov B,[A]
  cmp B,[A+8]
  je 1f
  mov C,[A+16]
  cmp C,[A+24]
  jne 1f
  untag C
  mov D,[C+OBJ_KIND]
  mov E,D
  shr E,48
  cmp E,SHAPE_KIND
  jne 1f
  untag D
  mov E,B
  sub E,D
  sub E,8
  cmp E,[D]
  jae 1f
  mov D,[B]
  mov E,Tag
  cmp D,E
  jae 1f
  add B,8
  mov [A],B
  mov A,StrTag
  or A,D
  ret
1:
#endif
  entry
  mov R,A
Lfor_next_key:
  ld(B,R,0)
  ld(E,R,8)
  cmp B,E
  eq Lfor_next_end
  ld(A,B,0)
  plus(B,8)
  st(B,R,0)
  ld(C,R,16)
  ld(D,R,24)
  imm(E,Tag)
#ifdef __aarch64__
  cmp D,E
  csel D,C,D,LO
#endif
  cmp A,E
  hs 7f
  imm(E,StrTag)
  bits(A,E)
7:
  cmp C,D
  ne Lfor_next_chain
  // An own key is still present while its layout holds the key slot.
  untag D
  ld(D,D,OBJ_KIND)
  mov E,D
  shrq(E,48)
  compare_shape E
  ne 7f
  untag D
  ld(E,D,0)
#ifdef __aarch64__
  shape_keys D,E
#endif
  minus(B,16)
  minus(B,D)
  cmp B,E
  lo 8f
7:
  mov B,C
Lfor_next_own:
  keep(A,B)
  imm(C,Enumerable)
  invoke(Lbinary)
  tagged B,3
  cmp A,B
  take(A,B)
  ne Lfor_next_key
8:
  leave

// The first owner on the chain decides whether the key is enumerable.
Lfor_next_chain:
  imm(D,FORIN_PROXIES)
  keep(D,D)
1:
  mov B,C
  if_proxy B,D,E,4f
  keep(A,B)
  imm(C,HasOwn)
  invoke(Lbinary)
  tagged B,3
  cmp A,B
  take(A,B)
  ne 2f
  plus(SP,16)
  jump Lfor_next_own
4:
  ld(D,SP,0)
  minus(D,1)
  st(D,SP,0)
  cmp D,0
  eq Lthrow_limit
  // Ask a proxy for the descriptor only once.
  keep(A,B)
  imm(C,Descriptor)
  invoke(Lbinary)
  imm(B,Tag)
  cmp A,B
  eq 3f
  mov C,A
  string_key Lenumerable_key
  invoke(Llookup)
  invoke(Lis_truthy)
  mov D,A
  take(A,B)
  plus(SP,16)
  cmp D,0
  eq Lfor_next_key
  leave
3:
  take(A,B)
2:
  keep(A,B)
  mov A,B
  imm(C,GetProto)
  invoke(Lunary)
  mov C,A
  take(A,B)
  tagged B,1
  cmp C,B
  ne 1b
  plus(SP,16)
  jump Lfor_next_key

Lfor_next_end:
  ld(A,R,24)
  cmp A,0
  ne Lreturn_undefined
  ld(A,R,16)
  invoke(Lis_object)
  hs 1f
  imm(C,Tag)
  mov D,A
  minus(D,C)
  cmp D,1
  ls Lreturn_undefined
  imm(C,Wrap)
  invoke(Lunary)
1:
  // A built-in function keeps its properties in a separate object.
  mov C,A
  imm(D,ArrTag)
  cmp C,D
  hs 1f
  invoke(Lnative_object)
1:
  st(C,R,16)
  if_proxy C,D,E,Lfor_in_chain
  // Most prototypes have no enumerable properties.
1:
  // A plain local object has its prototype in its cell.
  mov A,C
  mov D,C
  shrq(D,48)
  imm(E,0xfffd)
  cmp D,E
  ne 2f
  untag C
  mov D,C
  minus(D,S)
  cmp D,SCRIPT_SIZE
  hs 2f
  ld(D,C,OBJ_KIND)
  jz(D,3f)
  shrq(D,48)
  cmp D,SHAPE_KIND+1
  eq 3f
  compare_shape D
  ne 2f
3:
  ld(A,C,PROTO)
  jump 4f
2:
  imm(C,GetProto)
  invoke(Lunary)
4:
  invoke(Lfor_in_empty)
  ne Lfor_in_chain
  cmp C,0
  ne 1b
  ld(A,R,16)
  st(A,R,24)
  // A shaped object without index keys lends its key list.
  mov C,A
  shrq(C,48)
  imm(D,0xfffd)
  cmp C,D
  ne 5f
  mov C,A
  untag C
  ld(D,C,OBJ_KIND)
  mov E,D
  shrq(E,48)
  compare_shape E
  ne 6f
  untag D
  ld(E,D,0)
#ifdef __aarch64__
  shape_keys D,E
#endif
  plus(D,8)
  plus(E,D)
  mov F,D
  cmp D,E
  eq Lreturn_undefined
7:
  ld(G,F,0)
  byte(g,G,0)
#ifdef __aarch64__
  cmp G,HIDDEN_NAME
  eq 5f
  // Machine code relies on the absence of this key, see Ljit_forin_own.
  cmp G,'h'
  ne 9f
  ldr x9,[F]
  if_own_key x9,x10,w11,w12,5f
9:
#endif
  minus(G,48)
  cmp G,9
  ls 5f
  plus(F,8)
  cmp F,E
  lo 7b
  st(D,R,0)
  st(E,R,8)
#ifdef __aarch64__
  ldr x9,[C,OBJ_KIND]
  str x9,[R,24]
  ldr x10,[D]
  cmp x10,JS_TAG
  b.HS Lfor_next_key
  ldr x10,[S,MEMBER_TABLE]
  cbz x10,Lfor_next_key
  adr x10,Llent_keys
  field_row x11,x10,x9,x12
  ldr x12,[x11,FIELD_KEY]
  cbz x12,8f
  cache_replace x12,x13
8:
  stp x10,x9,[x11,FIELD_KEY]
  stp D,E,[x11,FIELD_NAME]
#endif
  jump Lfor_next_key
6:
  // A plain object without properties
  cmp E,SHAPE_KIND+1
  eq Lreturn_undefined
  cmp D,0
  ne 5f
  ld(D,C,OBJ_HEAD)
  jz(D,Lreturn_undefined)
5:
  imm(C,Keys)
  invoke(Lunary)
Lfor_in_list:
  untag A
  ld(B,A,ARR_ELEMENTS)
  ld(C,A,ARR_LENGTH)
  shlq(C,3)
  plus(C,B)
  st(B,R,0)
  st(C,R,8)
  jump Lfor_next_key

// List the own names of each object on the chain once, in chain order.
// Enumerability is checked when a key is returned.
Lfor_in_chain:
  imm(C,91)
  invoke(Lunary)
  keep(A,A)
  invoke(Lnew_object)
  st(A,SP,8)
  imm(D,FORIN_PROXIES)
  ld(C,R,16)
  keep(C,D)
1:
  if_proxy C,D,E,2f
  mov A,C
  invoke(Lfor_in_empty)
  eq 5f
  jump 3f
2:
  ld(D,SP,8)
  minus(D,1)
  st(D,SP,8)
  cmp D,0
  eq Lthrow_limit
3:
  ld(A,SP,0)
  imm(C,OwnNames)
  invoke(Lunary)
  untag A
  ld(B,A,ARR_ELEMENTS)
  ld(D,A,ARR_LENGTH)
  keep(A,D)
4:
  ld(D,SP,8)
  cmp D,0
  eq 6f
  minus(D,1)
  st(D,SP,8)
  ld(A,B,0)
  plus(B,8)
  keep(A,B)
  mov B,A
  ld(C,SP,56)
  invoke(Lfind_own)
  cmp D,0
  ne 7f
  invoke(Ladd_property)
  ld(A,SP,0)
  ld(B,SP,48)
  invoke(Larray_append)
7:
  take(A,B)
  jump 4b
6:
  plus(SP,16)
5:
  ld(A,SP,0)
  imm(C,GetProto)
  invoke(Lunary)
  mov C,A
  st(C,SP,0)
  tagged D,1
  cmp C,D
  ne 1b
  plus(SP,16)
  take(A,B)
  st(D,R,24)
  jump Lfor_in_list

// Test for an object without enumerable string properties. The root realm
// remembers two property lists that have none.
// In: A = object that is not a proxy, or null
// Out: EQ if it has none, C = the object or zero for null
// Clobbers: A, B, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lfor_in_empty:
  mov C,A
  tagged D,1
  cmp C,D
  eq 6f
  if_proxy C,D,E,7f
  mov D,C
  shrq(D,48)
  imm(E,0xfffd)
  cmp D,E
  ne 5f
  mov D,C
  untag D
  ld(E,D,OBJ_KIND)
  cmp E,0
  eq 1f
  cmp E,ArrayProto
  ne 4f
1:
  ld(D,D,OBJ_HEAD)
  ld(F,S,REALM_ROOT)
  ld(E,F,FORIN_CLEAN)
  cmp D,E
  eq 9f
  ld(E,F,FORIN_CLEAN+8)
  cmp D,E
  eq 9f
  mov G,D
2:
  cmp D,0
  eq 3f
  ld(E,D,PROP_FLAGS)
  mask(E,ENUMERABLE)
  cmp E,0
  ne 9f
  ld(D,D,PROP_NEXT)
  jump 2b
3:
  ld(D,F,FORIN_CLEAN)
  st(D,F,FORIN_CLEAN+8)
  st(G,F,FORIN_CLEAN)
  cmp G,G
  ret
4:
  shrq(E,48)
  cmp E,SHAPE_KIND+1
  eq 9f
  compare_shape E
  ne 5f
7:
  cmp C,0
  ret
5:
  entry
  mov R,C
  mov A,C
  imm(C,Keys)
  invoke(Lunary)
  untag A
  ld(A,A,ARR_LENGTH)
  mov C,R
  cmp A,0
  leave
6:
  imm(C,0)
  cmp C,0
9:
  ret

// Resizable buffers can shrink. On a growable shared buffer only a
// length-tracking view can change its set of indexed own properties.
Ltyped_variable:
  ld(E,C,TYPED_BUFFER)
  untag E
  ld(F,E,TB_FLAGS)
  mask(F,1)
  cmp F,0
  eq 1f
  ld(F,E,8)
  cmp F,SharedMarker
  ne 1f
  ld(F,C,TYPED_LIMIT)
  shrq(F,63)
  cmp F,0
1:
  ret

Lobject_binary:
  cmp R,Create
  eq Lobject_create
  cmp R,SetProto
  eq Lset_proto
  cmp R,DefineMany
  eq Ldefine_many
Lown_key_query:
  mov C,B
  mov B,A
  imm(D,ArrTag)
  cmp C,D
  hs 2f
  keep(B,R)
  mov A,C
  invoke(Lcallable)
  eq 3f
  imm(C,Box)
  invoke(Lunary)
  mov C,A
3:
  take(B,R)
  jump 1f
2:
  imm(D,ErrorTag)
  cmp C,D
  lo Larray_has
1:
Lown_query:
  if_proxy C,D,H,Lproxy_own
Lindexed_query:
  imm(D,ObjTag)
  cmp C,D
  lo 1f
  mov D,C
  untag D
  ld(E,D,OBJ_KIND)
  cmp E,TypedMarker
  ne 1f
  mov C,D
  invoke(Ltyped_read)
  cmp A,0
  ne 2f
  cmp D,0
  negv 3f
  cmp R,Descriptor
  eq Lreturn_undefined
  jump Lreturn_false
2:
  cmp R,Descriptor
  ne Lreturn_true
  imm(F,WRITABLE+ENUMERABLE+CONFIG)
  typed_immutable C,D
  eq 2f
  imm(F,ENUMERABLE)
2:
  imm(D,Tag)
  jump Ldescribe_fields
3:
  imm(D,ObjTag)
  bits(C,D)
1:
  // Answer from a shape's keys without materializing descriptors.
  cmp R,Descriptor
  eq 1f
  mov D,C
  shrq(D,48)
  imm(E,0xfffd)
  cmp D,E
  ne 1f
  imm(E,StrTag)
  cmp B,E
  lo 1f
  imm(E,ArrTag)
  cmp B,E
  hs 1f
  mov F,C
  untag F
  ld(D,F,8)
  mov E,D
  shrq(E,48)
  compare_shape E
  ne 1f
  keep(B,C)
  untag B
  invoke(Lshape_find)
  take(B,C)
  cmp D,0
  ne Lreturn_true
  cmp R,InOp
  ne Lreturn_false
1:
  cmp R,InOp
  eq Lhas_property_chain
  invoke(Lfind_own)
  cmp D,0
  eq 4f
  ld(E,D,PROP_VALUE)
  tagged F,ArrayHole
  cmp E,F
  eq Lthrow_uninitialized_property
  cmp R,Descriptor
  ne 4f
  invoke(Lown_stack)
4:
  cmp R,Descriptor
  eq Lmake_descriptor
  cmp D,0
  eq Lreturn_false
  cmp R,HasOwn
  eq Lreturn_true
  ld(A,D,PROP_FLAGS)
  mask(A,ENUMERABLE)
  cmp A,0
  ne Lreturn_true
  jump Lreturn_false

Larray_has:
  cmp R,InOp
  ne 2f
  imm(D,Tag)
  cmp B,D
  hs 2f
  array_uint 2f
  mov G,C
  untag C
  array_element 1f
  jump Lreturn_true
1:
  inherits_indexes 1f
  jump Lreturn_false
1:
  mov C,G
2:
  invoke(Larray_own)
  cmp A,0
  ne 1f
  ld(C,C,ARR_BACKING)
  cmp R,InOp
  ne 4f
  cmp C,0
  ne 5f
  keep(B,R)
  imm(C,ArrayProto)
  invoke(Lunary)
  mov C,A
  take(B,R)
5:
  jump Lhas_property_chain
4:
  cmp C,0
  ne Lown_query
  cmp R,Descriptor
  eq Lreturn_undefined
  jump Lreturn_false
1:
  cmp R,Descriptor
  ne 2f
  imm(F,WRITABLE+ENUMERABLE+CONFIG)
  cmp D,0
  ne 3f
#ifdef __aarch64__
  ucvtf d0,E
#else
  cvtsi2sd xmm0,E
#endif
  fpout(E)
  imm(F,WRITABLE)
  ld(D,C,ARR_CAPACITY)
  mask(D,LENGTH_LOCK)
  cmp D,0
  eq 5f
  imm(F,0)
  jump 4f
3:
  ld(D,C,ARR_CAPACITY)
  mask(D,SEALED_FLAG)
  cmp D,0
  eq 5f
  imm(F,WRITABLE+ENUMERABLE)
5:
  ld(D,C,ARR_CAPACITY)
  mask(D,FROZEN_FLAG)
  cmp D,0
  eq 4f
  mask(F,ENUMERABLE)
4:
  imm(D,Tag)
  jump Ldescribe_fields
2:
  cmp R,Enumerable
  ne Lreturn_true
  cmp D,0
  ne Lreturn_true
  jump Lreturn_false

Lobject_create:
  keep(A,B)
  tagged A,1
  cmp B,A
  eq 1f
  mov A,B
  imm(C,ArrTag)
  cmp A,C
  hs 1f
  invoke(Lcallable)
  ne Lthrow_prototype
  imm(B,0)
1:
  // An object without a prototype is most likely a map.
  tagged A,1
  cmp B,A
  eq 1f
  invoke(Lnew_fields)
  jump 2f
1:
  invoke(Lnew_object)
2:
  take(D,B)
  st(B,C,PROTO)
  imm(E,Tag)
  cmp D,E
  ne 1f
  leave
1:
  mov B,A
  mov A,D
  jump Ldefine_many

Lset_proto:
  if_proxy B,C,D,Lproxy_setproto
  mov E,A
  tagged A,1
  cmp E,A
  eq 1f
  mov A,E
  imm(D,ArrTag)
  cmp A,D
  hs 1f
  invoke(Lcallable)
  ne Lthrow_prototype
1:
  mov A,B
  imm(D,ArrTag)
  cmp A,D
  hs 2f
  imm(D,Tag)
  mov C,A
  minus(C,D)
  cmp C,1
  ls Lthrow_set_proto
  invoke(Lcallable)
  eq 1f
  leave
1:
  mov C,A
  keep(E,R)
  invoke(Lnative_object)
  jump 5f
2:
  imm(D,ErrorTag)
  cmp A,D
  hs 2f
  mov C,A
  keep(E,R)
  invoke(Larray_backing)
5:
  take(E,R)
  mov B,C
  jump 6f
2:
  invoke(Lrequire_object)
6:
  untag B
  ld(C,B,PROTO)
  cmp C,E
  eq 4f
  sealed_object C,B
  ne 5f
  mov C,S
  plus(C,OBJECT_PROTO)
  cmp B,C
  eq 5f
  mov C,S
  plus(C,GLOBAL_THIS)
  cmp B,C
  ne 21f
  ld(C,S,GLOBAL_FIXED)
  jnz(C,5f)
21:
  mov C,E
3:
  cmp C,A
  eq 5f
  imm(D,ObjTag)
  cmp C,D
  lo 31f
  untag C
  cmp C,B
  eq 5f
  ld(C,C,PROTO)
  jump 3b
31:
  tagged D,1
  cmp C,D
  ls 4f
  keep(E,F)
  imm(D,ArrTag)
  cmp C,D
  hs 32f
  // Reflect passes the property object of a built-in function.
  invoke(Lnative_object)
  take(E,F)
  jump 3b
32:
  keep(A,B)
  mov A,C
  imm(C,GetProto)
  invoke(Lunary)
  mov C,A
  take(A,B)
  take(E,F)
  jump 3b
4:
  invoke(Lunfuse_object)
  invalidate_prototype B
  st(E,B,PROTO)
  keep(A,B)
  mov C,B
  imm(B,0)
  invoke(Literation_inherit)
  take(A,B)
  mov C,B
  invoke(Lplace_changed)
  forget_descriptors C,D,0,0
  ld(C,S,REALM_ROOT)
7:
  mov D,B
  minus(D,C)
  cmp D,STRING_PROTO
  eq 8f
  cmp D,ARRAY_PROTO
  eq 9f
  ld(C,C,REALM_NEXT)
  jnz(C,7b)
  jump 6f
8:
  flag_realms INDEXED_STRING_PROTO,D,C
  jump 6f
9:
  flag_realms INDEXED_PROTO,D,C
6:
  cmp R,RefSetProto
  eq Lreturn_true
  leave
5:
  cmp R,RefSetProto
  eq Lreturn_false
  jump Lthrow_not_changeable

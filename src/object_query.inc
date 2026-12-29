// Step the record of a for-in loop, see FORIN_CURSOR.
// In: A = record
// Out: A = next key, or undefined at the end
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lfor_in_next:
#ifdef __aarch64__
  // The next key of a layout that the object still has, see Lfor_in_lend
  ldp x9,x10,[x0,FORIN_CURSOR]
  ldp x11,x12,[x0,FORIN_OBJECT]
  cmp x9,x10
  b.EQ 1f
  and x11,x11,0xffffffffffff
  ldr x11,[x11,OBJ_KIND]
  cmp x11,x12
  b.NE 1f
  ldr x10,[x9],8
  str x9,[x0,FORIN_CURSOR]
  mov x0,StrTag
  orr x0,x0,x10
  ret
1:
#else
  mov B,[A+FORIN_CURSOR]
  cmp B,[A+FORIN_END]
  je 1f
  mov C,[A+FORIN_OBJECT]
  untag C
  mov C,[C+OBJ_KIND]
  cmp C,[A+FORIN_SOURCE]
  jne 1f
  mov D,[B]
  add B,8
  mov [A+FORIN_CURSOR],B
  mov A,StrTag
  or A,D
  ret
1:
#endif
  entry
  mov R,A
Lfor_next_key:
  ld(B,R,FORIN_CURSOR)
  ld(E,R,FORIN_END)
  cmp B,E
  eq Lreturn_undefined
  ld(A,B,0)
  plus(B,8)
  st(B,R,FORIN_CURSOR)
  ld(C,R,FORIN_OBJECT)
  ld(D,R,FORIN_SOURCE)
  imm(E,Tag)
  cmp A,E
  hs 7f
  imm(E,StrTag)
  bits(A,E)
7:
  cmp C,D
  eq 7f
  mov E,D
  shrq(E,48)
  fold_attributes E
  compare_shape E
  ne Lfor_next_chain
  // The object has a key of its layout. A layout that it changed to can
  // share the list.
  mov E,C
  untag E
  ld(E,E,OBJ_KIND)
  cmp D,E
  eq 8f
  plus(E,FORIN_LISTED)
  cmp D,E
  eq 8f
  mask(D,FORIN_LISTED)
  jnz(D,7f)
  minus(E,FORIN_LISTED)
  mov D,E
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
  // Only a text that starts with a digit can be in the slots.
  mov D,A
  untag D
  byte(d,D,0)
  minus(D,48)
  cmp D,9
  hi Lfor_next_changed
  invoke(Lfor_next_slot)
  eq Lfor_next_changed
8:
  leave

// Look for a key in an array or the slots of an object.
// In: A = flat tagged string, C = any object
// Out: NE if it is there, EQ if that is unknown
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: A, P, K, J, S, R
Lfor_next_slot:
  mov D,C
  untag C
  shrq(D,48)
  imm(E,(ArrTag>>48)&65535)
  cmp D,E
  eq 3f
  imm(E,(ObjTag>>48)&65535)
  cmp D,E
  ne 1f
  object_slots E,C,1f
  entry
  mov B,A
  invoke(Larray_index)
  cmp D,0
  negv 2f
  invoke(Lslots_find)
  cmp D,0
  leave
2:
  cmp S,S
  leave
3:
  entry
  mov B,A
  invoke(Larray_index)
  ld(E,C,ARR_LENGTH)
  cmp D,E
  hs 2b
  ld(E,C,ARR_ELEMENTS)
  shlq(D,3)
  plus(D,E)
  ld(E,D,0)
  tagged D,ArrayHole
  cmp E,D
  leave
1:
  cmp S,S
  ret

// Visit a key that is still on the chain. Its attributes were read when the loop
// began. Only the traps of a proxy are called here.
Lfor_next_changed:
  ld(B,R,FORIN_OBJECT)
  keep(A,B)
  imm(C,HasOwn)
  invoke(Lown_state)
  tagged B,3
  cmp A,B
  take(A,C)
  ne Lfor_next_chain
  leave
Lfor_next_chain:
  imm(D,FORIN_PROXIES)
  keep(D,D)
1:
  mov B,C
  if_proxy B,D,E,4f
  keep(A,B)
  imm(C,HasOwn)
  invoke(Lown_state)
  tagged B,3
  cmp A,B
  take(A,B)
  ne 2f
  plus(SP,16)
  leave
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

// Open a for-in loop.
// In: A = record, B = value of the loop head
// Out: nothing
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lfor_in_open:
  // Most loops visit a layout below prototypes that FORIN_CLEAN knows.
  mov C,B
  imm(E,ObjTag)
  xorq(C,E)
  mov D,C
  shrq(D,48)
  jnz(D,Lfor_in_walk)
  ld(D,C,OBJ_KIND)
  mov E,D
  shrq(E,48)
  fold_attributes E
  compare_shape E
  ne Lfor_in_walk
  if_slots C,Lfor_in_walk
  ld(H,S,REALM_ROOT)
1:
  ld(C,C,PROTO)
  tagged E,1
  cmp C,E
  eq Lfor_in_lend
  imm(E,ObjTag)
  xorq(C,E)
  mov E,C
  shrq(E,48)
  jnz(E,Lfor_in_walk)
  ld(E,C,OBJ_KIND)
  jnz(E,Lfor_in_walk)
  if_slots C,Lfor_in_walk
  ld(E,C,OBJ_HEAD)
  clean_row G,E,H
  ld(T,G,FORIN_CLEAN)
  cmp E,T
  eq 1b
  ld(T,G,FORIN_CLEAN+8)
  cmp E,T
  eq 1b
Lfor_in_walk:
  entry
  mov R,A
  mov A,B
  tagged B,1
  st(A,R,FORIN_OBJECT)
  st(B,R,FORIN_SOURCE)
  imm(B,0)
  st(B,R,FORIN_CURSOR)
  st(B,R,FORIN_END)
  invoke(Lis_object)
  hs 1f
  imm(C,Tag)
  mov D,A
  minus(D,C)
  cmp D,1
  ls Lfor_in_done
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
  st(C,R,FORIN_OBJECT)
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
  ld(A,R,FORIN_OBJECT)
  st(A,R,FORIN_SOURCE)
  // A layout without index keys lends its list.
  mov C,A
  shrq(C,48)
  imm(D,0xfffd)
  cmp C,D
  ne 5f
  mov C,A
  untag C
  invoke(Llayout_keys)
  ne 4f
  st(D,R,FORIN_CURSOR)
  st(E,R,FORIN_END)
  st(B,R,FORIN_SOURCE)
Lfor_in_done:
  leave
4:
  // A plain object without properties
  if_slots C,6f
  ld(D,C,OBJ_HEAD)
  jnz(D,6f)
  ld(D,C,OBJ_KIND)
  jz(D,Lfor_in_done)
  shrq(D,48)
  cmp D,SHAPE_KIND+1
  eq Lfor_in_done
6:
  invoke(Lfor_in_listed)
5:
  imm(C,Keys)
  invoke(Lunary)
Lfor_in_list:
  untag A
  ld(B,A,ARR_ELEMENTS)
  ld(C,A,ARR_LENGTH)
  shlq(C,3)
  plus(C,B)
  st(B,R,FORIN_CURSOR)
  st(C,R,FORIN_END)
  leave

// Lend the keys of a layout to a loop.
// In: A = record, B = value of the loop head, D = its layout
// Out: the record
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lfor_in_lend:
  ld(E,S,KEYS_LAYOUT)
  cmp D,E
  ne 1f
  st(D,A,FORIN_SOURCE)
  st(B,A,FORIN_OBJECT)
  untag D
  ld(E,D,0)
#ifdef __aarch64__
  shape_keys D,E
#endif
  plus(D,8)
  plus(E,D)
  st(D,A,FORIN_CURSOR)
  st(E,A,FORIN_END)
  ret
1:
  entry
  mov R,A
  mov H,B
  mov C,B
  untag C
  invoke(Llayout_keys)
  ne 2f
  st(D,R,FORIN_CURSOR)
  st(E,R,FORIN_END)
  st(H,R,FORIN_OBJECT)
  st(B,R,FORIN_SOURCE)
  leave
2:
  st(H,R,FORIN_OBJECT)
  st(H,R,FORIN_SOURCE)
  mov A,H
  invoke(Lfor_in_listed)
  imm(C,Keys)
  invoke(Lunary)
  jump Lfor_in_list

// Remember the layout of an object whose keys are in an array. While the object
// keeps it, it has all of them. The mark tells the array from a lent list.
// In: C = raw ordinary object, R = record
// Clobbers: D, E and flags
// Preserves: all others
Lfor_in_listed:
  if_slots C,1f
  ld(D,C,OBJ_KIND)
  mov E,D
  shrq(E,48)
  fold_attributes E
  compare_shape E
  ne 1f
  plus(D,FORIN_LISTED)
  st(D,R,FORIN_SOURCE)
1:
  ret

// Test for a layout whose keys are the names that a loop visits, in order. Private
// names, symbols and names that could be an index need Lunary.
// In: C = raw ordinary object
// Out: EQ if so, B = its kind, D = first key, E = end of the keys
// Clobbers: F, G, T
// Preserves: A, C, H, P, K, J, S, R
Llayout_keys:
  // The indexes in slots come first. If the object gets some later, it still has
  // all names of the layout.
  object_slots D,C,1f
  jump 8f
1:
  ld(B,C,OBJ_KIND)
  mov D,B
  shrq(D,48)
  compare_shape D
  ne 9f
  mov D,B
  untag D
  ld(E,D,0)
#ifdef __aarch64__
  shape_keys D,E
#endif
  plus(D,8)
  plus(E,D)
  ld(F,S,KEYS_LAYOUT)
  cmp F,B
  eq 9f
  mov F,D
1:
  cmp F,E
  hs 2f
  ld(G,F,0)
  byte(g,G,0)
  cmp G,SYMBOL_NAME
  hs 8f
  plus(F,8)
  minus(G,48)
  cmp G,9
  hi 1b
8:
  cmp SP,0
  ret
2:
  st(B,S,KEYS_LAYOUT)
  cmp B,B
9:
  ret

// List the enumerable names on the chain, in chain order. The first owner of a
// name hides those behind it. A proxy gives the attributes later.
Lfor_in_chain:
  imm(C,91)
  invoke(Lunary)
  keep(A,A)
  invoke(Lnew_object)
  st(A,SP,8)
  imm(D,FORIN_PROXIES)
  ld(C,R,FORIN_OBJECT)
  keep(C,D)
1:
  if_proxy C,D,E,2f
  invoke(Lfor_in_rest)
  eq 8f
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
  ld(B,SP,32)
  if_proxy B,D,E,71f
  ld(A,SP,0)
  imm(C,Enumerable)
  invoke(Lown_state)
  tagged B,3
  cmp A,B
  ne 7f
71:
  ld(A,SP,0)
  ld(B,SP,48)
  invoke(Larray_append)
7:
  take(A,B)
  jump 4b
6:
  plus(SP,16)
  ld(A,SP,0)
  imm(C,GetProto)
  invoke(Lunary)
  mov C,A
  st(C,SP,0)
  tagged D,1
  cmp C,D
  ne 1b
8:
  tagged D,1
  plus(SP,16)
  take(A,B)
  st(D,R,FORIN_SOURCE)
  jump Lfor_in_list

// Test an object and its prototypes.
// In: C = object that is not a proxy
// Out: EQ if none has enumerable string properties, NE also before a proxy
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lfor_in_rest:
  entry
1:
  mov A,C
  invoke(Lfor_in_empty)
  ne 2f
  cmp C,0
  eq 2f
  mov A,C
  imm(C,GetProto)
  invoke(Lunary)
  mov C,A
  jump 1b
2:
  leave

// Test for an object without enumerable string properties. The root realm
// remembers property lists that have none.
// In: A = object or null
// Out: EQ if it has none, NE for a proxy, C = the object or zero for null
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
  object_slots E,D,1f
  jump 5f
1:
  ld(E,D,OBJ_KIND)
  cmp E,0
  eq 1f
  cmp E,ArrayProto
  ne 4f
1:
  ld(D,D,OBJ_HEAD)
  ld(F,S,REALM_ROOT)
  clean_row G,D,F
  ld(E,G,FORIN_CLEAN)
  cmp D,E
  eq 9f
  ld(E,G,FORIN_CLEAN+8)
  cmp D,E
  eq 9f
  mov F,D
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
  ld(D,G,FORIN_CLEAN)
  st(D,G,FORIN_CLEAN+8)
  st(F,G,FORIN_CLEAN)
  cmp F,F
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

// Lbinary(HasOwn) or Lbinary(Enumerable) for a flat key.
// In: A = key, B = any object, also a built-in function without a cell, C = operation
// Out: A = tagged true if the object owns the property, and it is enumerable
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lown_state:
  entry
  mov R,C
  mov C,B
  mov B,A
  jump 4f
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
4:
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
  object_slots F,D,4f
  minus(D,S)
  cmp D,SCRIPT_SIZE
  hs 1f
  // Only a number or a text that starts with a digit can be in the slots.
  maybe_index B,1f
  jump Lown_slot
4:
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
  mov D,C
  shrq(D,48)
  imm(E,0xfffd)
  cmp D,E
  ne 1f
  imm(E,ArrTag)
  cmp B,E
  hs 1f
  imm(E,Tag)
  cmp B,E
  lo 1f
  mov F,C
  untag F
  ld(D,F,8)
  cmp R,Descriptor
  eq Lattr_own
  if_attributes D,E,Lattr_own
  mov E,D
  shrq(E,48)
  compare_shape E
  ne 1f
  keep(B,C)
  untag_key B
  invoke(Lshape_find)
  take(B,C)
  cmp D,0
  ne Lreturn_true
  cmp R,InOp
  ne Lreturn_false
1:
Lown_general:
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

Lown_slot:
  keep(B,C)
  untag C
  invoke(Larray_index)
  cmp D,0
  negv 6f
  invoke(Lslots_find)
  jz(D,5f)
  plus(SP,16)
  cmp R,Descriptor
  ne Lreturn_true
  ld(E,D,0)
  imm(F,WRITABLE+ENUMERABLE+CONFIG)
  imm(D,Tag)
  jump Ldescribe_fields
5:
  cmp R,InOp
  ne 5f
  invoke(Lslots_bare)
  ne 6f
5:
  plus(SP,16)
  cmp R,Descriptor
  eq Lreturn_undefined
  jump Lreturn_false
6:
  take(B,C)
  jump 1b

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
#ifdef __aarch64__
  bl Lnew_fields
#else
  tagged A,1
  cmp B,A
  je 1f
  call Lnew_object
  jmp 2f
1:
  fresh_layout A
  push D
  call Lallocate_object
  pop D
  mov [C+OBJ_KIND],D
2:
#endif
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

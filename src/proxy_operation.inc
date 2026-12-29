// Call a trap and check its invariants.

Lproxy_op:
  check_stack
  // R+48 holds a define descriptor, R+80 a target property record and
  // R+120 the target's extensibility.
  minus(SP,80)
  keep(C,C)
  keep(G,E)
  keep(A,B)
  mov R,SP
  cmp C,RefGetProto
  eq 1f
  cmp C,RefSet
  eq 3f
  cmp C,RefExtensible
  hs 1f
  cmp C,RefGet
  ne 2f
3:
  // Flat text is a property key already. An index becomes text.
  imm(D,StrTag)
  xorq(D,B)
  shrq(D,47)
  jz(D,1f)
2:
  mov C,A
  invoke(Lfind_own)
  imm(A,Tag)
  cmp B,A
  hs 2f
  imm(A,StrTag)
  bits(B,A)
2:
  st(B,R,8)
  ld(C,R,32)
  cmp C,RefDefine
  ne 1f
  ld(A,R,24)
  invoke(Lread_descriptor)
  st(A,R,48)
  st(B,R,56)
  st(C,R,64)
  st(D,R,72)
  mov A,R
  plus(A,48)
  invoke(Lpartial_descriptor)
  st(A,R,24)
1:
  ld(A,R,0)
  untag A
  ld(B,A,56)
  cmp B,0
  eq Lthrow_proxy_revoked
  ld(A,A,48)
  st(A,R,0)
  st(B,R,40)
  ld(C,R,32)
  minus(C,RefApply)
  addr(D,Ltrap_offsets)
  plus(D,C)
  byte(c,D,0)
  addr(A,Lreflect_names)
  plus(A,C)
  imm(D,StrTag)
  bits(A,D)
  imm(C,At)
  invoke(Lbinary)
  imm(B,Tag)
  mov D,A
  minus(D,B)
  cmp D,1
  ls Lproxy_forward
  invoke(Lcallable)
  ne Lthrow_proxy_trap
  ld(B,R,40)
  keep(A,B)
  ld(A,R,0)
  keep(A,A)
  ld(C,R,32)
  imm(A,1)
  cmp C,RefGetProto
  eq 4f
  cmp C,RefExtensible
  lo 1f
  cmp C,RefPrevent
  ls 4f
1:
  ld(B,R,8)
  keep(B,B)
  imm(A,2)
  cmp C,RefGet
  eq 3f
  cmp C,RefDefine
  eq 2f
  cmp C,RefSet
  ne 4f
2:
  ld(B,R,24)
  keep(B,B)
  imm(A,3)
  cmp C,RefSet
  ne 4f
3:
  ld(B,R,16)
  keep(B,B)
  plus(A,1)
4:
  mov B,SP
  invoke(Ldispatch)
  mov SP,R
  ld(C,R,32)
  cmp C,RefKeys
  eq Lproxy_keys
  cmp C,RefGet
  eq 1f
  cmp C,RefDescriptor
  ne 3f
  // Reject a wrong result before the target is read.
  imm(B,Tag)
  cmp A,B
  eq 1f
  invoke(Lis_object)
  hs 1f
  jump Lthrow_descriptor
3:
  cmp C,RefGetProto
  eq Lproxy_proto
  invoke(Lis_truthy)
  tagged B,2
  plus(A,B)
  st(A,R,40)
  cmp C,RefExtensible
  eq Lproxy_extensible
  cmp C,RefHas
  ne 2f
  cmp A,B
  ne Lproxy_done
  jump 1f
2:
  cmp A,B
  eq Lproxy_done
  cmp C,RefSetProto
  eq Lproxy_proto
  cmp C,RefPrevent
  eq Lproxy_extensible
1:
  st(A,R,40)
  // Invariants use the target's own [[GetOwnProperty]]. Proxies, arrays and
  // typed arrays describe it in a record at R+80.
  ld(C,R,0)
  ld(B,R,8)
  if_proxy C,D,H,6f
  imm(D,ErrorTag)
  cmp C,D
  lo 6f
  imm(D,ObjTag)
  cmp C,D
  lo 5f
  mov D,C
  untag D
  ld(D,D,8)
  cmp D,TypedMarker
  eq 6f
5:
  invoke(Lfind_own)
  jump 7f
6:
  mov A,B
  mov B,C
  imm(C,Descriptor)
  invoke(Lbinary)
  imm(D,0)
  imm(B,Tag)
  cmp A,B
  eq 7f
  // The fresh descriptor is private. Read only its own fields.
  drop_proto A,B,C
  invoke(Lread_descriptor)
  mov D,R
  plus(D,80)
  st(A,D,16)
  st(C,D,24)
  st(B,D,32)
7:
  ld(A,R,40)
  ld(E,R,32)
  cmp E,RefDefine
  eq 1f
  cmp E,RefDescriptor
  ne 2f
  imm(F,Tag)
  cmp A,F
  eq 2f
1:
  keep(D,D)
  ld(A,R,0)
  imm(C,IsExtensible)
  invoke(Lunary)
  st(A,R,120)
  take(D,E)
  ld(E,R,32)
  ld(A,R,40)
  jump Lproxy_desc
2:
  cmp D,0
  eq Lproxy_done
  ld(F,D,24)
  mov G,F
  mask(G,CONFIG)
  cmp E,RefGet
  eq 2f
  cmp E,RefSet
  eq 2f
  cmp G,0
  eq Lthrow_proxy_config
  ld(A,R,0)
  imm(C,IsExtensible)
  invoke(Lunary)
  tagged B,3
  cmp A,B
  ne Lthrow_proxy_extensible
  jump Lproxy_done
2:
  imm(G,CONFIG+WRITABLE+ACCESSOR)
  mask(F,G)
  cmp F,ACCESSOR
  ne 3f
  ld(B,D,16)
  cmp E,RefGet
  eq 4f
  ld(B,D,32)
4:
  imm(C,Tag)
  cmp B,C
  ne Lproxy_done
  cmp E,RefSet
  eq Lthrow_proxy_set_accessor
  cmp A,C
  ne Lthrow_proxy_get_accessor
  jump Lproxy_done
3:
  cmp F,0
  ne Lproxy_done
  cmp E,RefGet
  eq 4f
  ld(A,R,24)
4:
  // The error message shows the value.
  ld(B,D,16)
  st(B,R,0)
  imm(C,Is)
  invoke(Lbinary)
  tagged B,3
  cmp A,B
  ne Lthrow_proxy_value
Lproxy_done:
  ld(A,R,40)
  plus(SP,128)
  leave

Lproxy_extensible:
  ld(A,R,0)
  imm(C,IsExtensible)
  invoke(Lunary)
  ld(B,R,40)
  ld(C,R,32)
  cmp C,RefPrevent
  ne 1f
  minus(B,1)
1:
  cmp A,B
  ne Lthrow_proxy_extensible_result
  jump Lproxy_done

Lproxy_proto:
  st(A,R,40)
  cmp C,RefSetProto
  ne 1f
  ld(A,R,8)
1:
  tagged B,1
  cmp A,B
  eq 2f
  invoke(Lis_object)
  lo Lthrow_proxy_proto_type
2:
  keep(A,A)
  ld(A,R,0)
  imm(C,IsExtensible)
  invoke(Lunary)
  tagged B,3
  cmp A,B
  eq 3f
  ld(A,R,0)
  imm(C,GetProto)
  invoke(Lunary)
  ld(B,SP,0)
  cmp A,B
  ne Lthrow_proxy_proto
3:
  plus(SP,16)
  jump Lproxy_done

Lproxy_desc:
  mov F,D
  cmp E,RefDefine
  ne 1f
  ld(A,R,48)
  ld(B,R,56)
  ld(C,R,64)
  ld(D,R,72)
  jump 2f
1:
  keep(D,D)
  invoke(Lread_descriptor)
  // The checks see the completed descriptor. Absent fields read as defaults.
  bits(D,CONFIG+ENUMERABLE)
  mov E,C
  mask(E,ACCESSOR)
  cmp E,0
  eq 3f
  bits(D,HAS_GET+HAS_SET)
  jump 1f
3:
  bits(D,HAS_VALUE)
  bits(D,WRITABLE)
1:
  take(E,F)
2:
  cmp F,0
  ne 2f
  ld(E,R,120)
  tagged G,3
  cmp E,G
  ne Lthrow_proxy_adding
  imm(E,CONFIG)
  jump 3f
2:
  ld(E,F,24)
  mov G,E
  mask(G,CONFIG)
  cmp G,0
  ne 3f
  mov G,E
  xorq(G,C)
  mask(G,D)
  mask(G,CONFIG+ENUMERABLE+WRITABLE)
  cmp G,0
  ne Lthrow_proxy_incompatible
  mov G,E
  mask(G,ACCESSOR)
  cmp G,0
  eq 6f
  imm(G,HAS_VALUE+WRITABLE)
  mask(G,D)
  cmp G,0
  ne Lthrow_proxy_incompatible
  mov G,D
  mask(G,HAS_GET)
  cmp G,0
  eq 7f
  ld(G,F,16)
  cmp A,G
  ne Lthrow_proxy_incompatible
7:
  mask(D,HAS_SET)
  cmp D,0
  eq 4f
  ld(G,F,32)
  cmp B,G
  ne Lthrow_proxy_incompatible
  jump 4f
6:
  mov G,D
  mask(G,HAS_GET+HAS_SET)
  cmp G,0
  ne Lthrow_proxy_incompatible
  mask(E,WRITABLE)
  cmp E,0
  ne 4f
  mask(D,HAS_VALUE)
  cmp D,0
  eq 4f
  keep(A,B)
  keep(C,D)
  ld(B,F,16)
  imm(C,Is)
  invoke(Lbinary)
  tagged B,3
  cmp A,B
  ne Lthrow_proxy_incompatible
  take(C,D)
  take(A,B)
  jump 4f
3:
  mov G,D
  mask(G,CONFIG)
  cmp G,0
  ne 5f
  ld(G,R,32)
  cmp G,RefDefine
  eq Lproxy_done
5:
  mov G,C
  mask(G,CONFIG)
  cmp G,0
  eq Lthrow_proxy_configurable
4:
  ld(G,R,32)
  cmp G,RefDefine
  eq Lproxy_done
  mov F,C
  mov E,A
  mov D,B
  plus(SP,128)
  jump Ldescribe_fields

Lproxy_keys:
  invoke(Lis_object)
  lo Lthrow_array_like
  // The trap returns an array-like. Build a fresh key list in index order.
  keep(A,A)
  invoke(Larray_length)
  imm(B,DENSE_MAX)
  cmp A,B
  hi Lthrow_limit
  invoke(Larray_new)
  st(A,R,40)
  untag A
  ld(D,A,16)
  ld(C,A,0)
  imm(E,0)
  imm(G,0)
  ld(B,SP,0)
  imm(H,ArrTag)
  cmp B,H
  lo 5f
  imm(H,ErrorTag)
  cmp B,H
  hs 5f
  untag B
  ld(H,B,24)
  cmp H,0
  ne 5f
  ld(G,B,16)
5:
  cmp E,C
  hs 6f
  cmp G,0
  eq 1f
  ld(A,G,0)
  plus(G,8)
  tagged H,ArrayHole
  cmp A,H
  ne 3f
  // An inherited getter can change the remaining elements.
1:
  ld(B,SP,0)
  keep(C,D)
  keep(E,E)
  mov A,E
  invoke(Llength_number_value)
  imm(C,At)
  invoke(Lbinary)
  take(E,F)
  take(C,D)
  imm(G,0)
3:
  imm(B,ArrTag)
  cmp A,B
  hs Lthrow_property_name
  imm(B,StrTag)
  cmp A,B
  hs 2f
  invoke(Lis_symbol)
  ne Lthrow_property_name
2:
  st(A,D,0)
  plus(D,8)
  plus(E,1)
  jump 5b
6:
  plus(SP,16)
  // All observable reads are complete. Use a temporary intrinsic Set
  // for duplicate and membership checks without reordering the trap result.
  collection_allocate
  imm(B,SetCtor)
  st(B,C,8)
  collection_init
  keep(A,C)
  ld(A,R,40)
  untag A
  ld(C,A,0)
  ld(D,A,16)
  mov F,C
1:
  cmp F,0
  eq 2f
  ld(E,D,0)
  ld(B,SP,0)
  keep(C,D)
  keep(F,F)
  imm(A,0)
  invoke(Lset_intrinsic)
  take(F,G)
  take(C,D)
  plus(D,8)
  minus(F,1)
  jump 1b
2:
  ld(B,SP,8)
  ld(B,B,COLLECTION_SIZE)
  cmp B,C
  ne Lproxy_keys_fail

// A non-extensible target requires an exact key set. Other targets must
// expose every non-configurable own key.
  ld(A,R,0)
  imm(B,ObjTag)
  cmp A,B
  lo Lproxy_keys_exotic
  if_proxy A,D,H,Lproxy_keys_exotic
  untag A
  // Other kinds can have properties that are not in the list yet.
  ld(B,A,OBJ_KIND)
  cmp B,0
  ne Lproxy_keys_exotic
  object_slots B,A,11f
  jump Lproxy_keys_exotic
11:
  ld(E,A,NONEXT)
  mask(E,1)
  ld(D,A,0)
1:
  cmp D,0
  eq 5f
  ld(B,D,8)
  if_private B,F,4f
  cmp E,0
  ne 2f
  ld(F,D,24)
  mask(F,CONFIG)
  cmp F,0
  ne 4f
2:
  cmp C,0
  eq Lproxy_keys_fail
  minus(C,1)
  imm(A,Tag)
  cmp B,A
  hs 3f
  imm(A,StrTag)
  bits(B,A)
3:
  keep(C,D)
  keep(E,E)
  mov E,B
  ld(B,SP,32)
  imm(A,1)
  invoke(Lset_intrinsic)
  take(E,F)
  take(C,D)
  tagged H,3
  cmp A,H
  ne Lproxy_keys_fail
4:
  ld(D,D,0)
  jump 1b
5:
  cmp E,0
  eq Lproxy_keys_done
  cmp C,0
  ne Lproxy_keys_fail
Lproxy_keys_done:
  plus(SP,16)
  jump Lproxy_done
Lproxy_keys_fail:
  plus(SP,16)
  jump Lthrow_proxy_keys

// Indexed targets have keys outside the descriptor list. Nested proxies
// can also run user code. Visit every descriptor before reporting a
// missing key, and keep allocations made by traps.
Lproxy_keys_exotic:
  st(C,R,8)
  imm(D,0)
  st(D,R,16)
  ld(A,R,0)
  imm(C,IsExtensible)
  invoke(Lunary)
  mask(A,1)
  st(A,R,24)
  ld(A,R,0)
  imm(C,DefineMany)
  invoke(Lunary)
  untag A
  ld(F,A,16)
  ld(G,A,0)
  shlq(G,3)
  plus(G,F)
1:
  cmp F,G
  hs 5f
  ld(A,F,0)
  plus(F,8)
  keep(F,G)
  keep(A,A)
  ld(B,R,0)
  imm(C,Descriptor)
  invoke(Lbinary)
  ld(B,R,24)
  cmp B,0
  eq 2f
  imm(B,Tag)
  cmp A,B
  eq 4f
  mov C,A
  string_key Lconfig_key
  invoke(Llookup)
  mask(A,1)
  cmp A,0
  ne 4f
2:
  ld(E,SP,0)
  ld(B,SP,32)
  imm(A,1)
  invoke(Lset_intrinsic)
  mask(A,1)
  cmp A,0
  ne 3f
  ld(B,R,16)
  jnz(B,4f)
  ld(E,SP,0)
  st(E,R,16)
  jump 4f
3:
  ld(C,R,8)
  minus(C,1)
  st(C,R,8)
4:
  plus(SP,16)
  take(F,G)
  jump 1b
5:
  plus(SP,16)
  ld(B,R,16)
  cmp B,0
  ne Lthrow_proxy_missing
  ld(B,R,24)
  cmp B,0
  ne Lproxy_done
  ld(C,R,8)
  cmp C,0
  ne Lthrow_proxy_extra
  jump Lproxy_done

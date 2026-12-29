// Return the receiver in C, entry in D and owner in E.
// Lchain_value also starts at an array or a native function. Lfind_own
// converts the key first.
Lchain_value:
  entry
  mov R,C
  imm(F,ArrTag)
  cmp C,F
  hs 4f
  invoke(Lnative_object)
  invoke(Lfind_own)
  jump Lchain_check
4:
  invoke(Larray_backing)
  invoke(Lfind_own)
  mov C,R
  jump Lchain_proto
// In: B = key, C = tagged receiver
// Out: C = receiver, D = property or zero, E = its owner
// Clobbers: B, F, G, H, T
// Preserves: A, P, K, J, S, R
Lfind_property:
  entry
  invoke(Lfind_own)
  mov R,C
  jump Lchain_check
// The same without a look at the receiver.
// In: B = raw key, C = raw object without it
Lfind_inherited:
  entry
  mov R,C
  imm(D,0)
Lchain_check:
  mov E,C
  cmp D,0
  ne Lchain_done
  ld(C,C,PROTO)
Lchain_proto:
  imm(F,ObjTag)
  cmp C,F
  hs 3f
  imm(F,ArrTag)
  cmp C,F
  lo 5f
  imm(F,ErrorTag)
  cmp C,F
  hs Lchain_done
  keep(A,B)
  imm(F,Tag)
  cmp B,F
  hs 6f
  imm(F,StrTag)
  bits(B,F)
  invoke(Larray_own)
  cmp A,0
  eq 6f
  invoke(Linherited_slot)
  take(A,B)
  jump Lchain_done
6:
  invoke(Larray_backing)
  take(A,B)
  jump 3f
5:
  tagged F,1
  cmp C,F
  ls Lchain_done
  keep(A,B)
  mov A,C
  invoke(Lcallable)
  take(A,B)
  ne Lchain_done
  invoke(Lnative_object)
3:
  if_proxy C,F,G,Lproxy_inherited
  untag C
  ld(F,C,OBJ_KIND)
  cmp F,TypedMarker
  ne 7f
  imm(F,Tag)
  cmp B,F
  hs 7f
  keep(A,B)
  imm(F,StrTag)
  bits(B,F)
  invoke(Ltyped_read)
  cmp A,0
  ne 8f
  take(A,B)
  cmp D,0
  negv 7f
  // Out-of-bounds numeric keys stop the prototype walk.
  mov E,C
  imm(D,0)
  jump Lchain_done
8:
  imm(F,WRITABLE+ENUMERABLE+CONFIG)
  typed_immutable C,G
  eq 8f
  imm(F,ENUMERABLE)
8:
  invoke(Linherited_fields)
  take(A,B)
  jump Lchain_done
7:
  // Caches know a prototype with attributes only by its descriptors.
  if_attributes F,G,Lchain_expand
Lchain_ordinary:
  // The list and the layout do not have the indexes in slots.
  object_slots D,C,7f
  jump 8f
7:
#ifdef __aarch64__
  // A shared ordinary prototype can serve many receiver layouts. Cache
  // its own lookup separately and still follow the current parent link.
  ldp D,F,[C]
  lsr G,F,48
  cmp G,SHAPE_KIND+1
  ccmp F,0,4,NE
  ne 8f
  cbz D,Lchain_check
  cbnz F,8f
  sub D,C,S
  cmp D,SCRIPT_SIZE
  hs 8f
  ldr E,[S,HEAP_START]
  cmp B,E
  hs 8f
  add E,S,COMPACT_SIZE
  cmp B,E
  lo 8f
  bl Lscan_prototype
  b Lchain_check
8:
#else
  ld(F,C,OBJ_KIND)
  cmp F,0
  ne 8f
  ld(D,C,OBJ_HEAD)
  cmp D,0
  eq Lchain_check
  // The newest key needs no cache.
  cmp B,[D+8]
  eq 9f
  mov D,C
  minus(D,S)
  cmp D,SCRIPT_SIZE
  hs 8f
  ld(E,S,HEAP_START)
  cmp B,E
  hs 8f
  mov E,S
  plus(E,COMPACT_SIZE)
  cmp B,E
  lo 8f
  invoke(Lscan_prototype)
  jump Lchain_check
9:
  invoke(Lscan_found)
  jump Lchain_check
8:
#endif
  invoke(Lscan_own)
  jump Lchain_check
Lchain_expand:
  invoke(Lshape_expand)
  jump Lchain_ordinary
Lchain_done:
  mov C,R
  leave

// Note that a cache holds the address of a property until MEMBER_EPOCH changes.
// Every cache of a descriptor has to do this, or Lforget_property lets the
// property change without a new epoch.
// In: D = property
// Out: nothing
// Clobbers: flags
// Preserves: all registers
Lnote_property:
  keep(E,F)
  keep(G,H)
  property_note E,F,G,1f
  st(F,E,0)
1:
  take(G,H)
  take(E,F)
  ret

// End the epochs before a property is deleted or gets other attributes, if a
// cache can hold it. Places have an epoch of their own, see Lplace_changed.
// In: C = raw object, D = property
// Out: nothing
// Clobbers: E, F, G, H and flags
// Preserves: A, B, C, D, T, P, K, J, S, R
Lforget_property:
  entry
  invoke(Lplace_changed)
  invoke(Lforget_noted)
  leave
Lforget_noted:
  ld(E,C,NONEXT)
  mask(E,WATCHED_PROTO+PROTO_CELL)
  jnz(E,Lforget_any)
  // Only plain dictionaries are known to be noted by all caches.
  ld(E,C,OBJ_KIND)
  jnz(E,Lforget_any)
  property_note E,F,G,Lforget_any
  ld(E,E,0)
  cmp E,F
  eq Lforget_any
  // The engine keeps addresses of properties of its own objects.
  ld(E,S,REALM_ROOT)
1:
  mov F,C
  minus(F,E)
  cmp F,COMPACT_SIZE
  lo Lforget_any
  ld(E,E,REALM_NEXT)
  jnz(E,1b)
  ret
Lforget_any:
  forget_descriptors E,F,0,0
  ret
// The same for all properties of an object.
// In: C = raw object
// Clobbers: D, E, F, G, H and flags
// Preserves: A, B, C, T, P, K, J, S, R
Lforget_properties:
  entry
  invoke(Lplace_changed)
  invoke(Lforget_list)
  leave
Lforget_list:
  ld(D,C,OBJ_HEAD)
  jz(D,2f)
1:
  property_note E,F,G,Lforget_any
  ld(E,E,0)
  cmp E,F
  eq Lforget_any
  ld(D,D,PROP_NEXT)
  jnz(D,1b)
  ld(D,C,OBJ_HEAD)
  jump Lforget_noted
2:
  ret

// B = key, C = receiver. Llookup_receiver takes a separate receiver in A.
// Return the value in A. A missing property produces undefined.
// In: B = key, C = tagged receiver
// Out: A = value, undefined if missing; can call a getter. D = 0 if missing
// Clobbers: B, C, E, F, G, H, T
// Preserves: P, K, J, S, R
Llookup:
  mov A,C
Llookup_receiver:
  entry
  mov R,A
  if_proxy C,F,G,Lproxy_get_direct
  imm(F,ObjTag)
  cmp C,F
  lo Llookup_array
  mov F,C
  untag F
  ld(G,F,OBJ_KIND)
  cmp G,TypedMarker
  eq Ltyped_lookup
  cmp G,StringBox
  eq Lbox_lookup
  // A native function read from another realm needs its identity there.
  minus(F,S)
  cmp F,SCRIPT_SIZE
  hs Llookup_normal
  if_attributes G,F,Lattr_lookup
  shrq(G,48)
  compare_shape G
  ne Llookup_normal
  imm(G,StrTag)
  cmp B,G
  lo Llookup_normal
  imm(G,ArrTag)
  cmp B,G
  hs Llookup_normal
  invoke(Lflatten_b)
  keep(B,C)
  untag B
  untag C
  invoke(Lshape_slot)
  take(B,C)
  cmp D,0
  eq Llookup_normal
  ld(A,D,0)
  leave
Llookup_array:
  imm(F,ArrTag)
  cmp C,F
  lo Llookup_normal
  invoke(Lchain_value)
  jump Llookup_result
Llookup_normal:
  invoke(Lfind_property)
Llookup_result:
  imm(F,ObjTag)
  cmp E,F
  hs Lproxy_get_chain
  imm(A,Tag)
  cmp D,0
  eq Llookup_done
  ld(B,D,PROP_FLAGS)
  mask(B,ACCESSOR)
  ld(A,D,PROP_VALUE)
  tagged F,ArrayHole
  cmp A,F
  eq Lthrow_uninitialized_property
  mov F,E
  minus(F,S)
  cmp F,SCRIPT_SIZE
  lo 2f
  keep(D,B)
  mov B,E
  invoke(Lrealm_value)
  take(D,B)
2:
  cmp B,0
  eq Llookup_done
  imm(B,Tag)
  cmp A,B
  eq Llookup_done
  plus(B,NativeTypeThrow)
  cmp A,B
  ne Llookup_getter
  ld(B,D,PROP_KEY)
  addr(F,Lcaller_key)
  cmp B,F
  eq 3f
  addr(F,Larguments_name)
  cmp B,F
  ne Llookup_getter
3:
  imm(B,FnTag)
  cmp R,B
  lo Llookup_getter
  mov F,R
  untag F
  ld(F,F,8)
  ld(F,F,FLAGS)
  imm(G,STRICT_FN+IS_CLASS+METHOD+LEXICAL+BOUND+GENERATOR)
  mask(F,G)
  cmp F,0
  ne Llookup_getter
  // Legacy sloppy callers are available through the active arguments
  // object. Never expose a strict caller or a suspended invocation.
  tagged A,1
  ld(G,K,SELF)
  ld(F,K,ARGS)
  // A computed caller key can reach a frame without an arguments object.
  imm(H,ObjTag)
  cmp F,H
  hs 91f
  cmp G,R
  ne Llookup_done
  ld(H,S,INTERP_TOP)
  cmp H,K
  ne Llookup_done
  ld(H,D,PROP_KEY)
  addr(G,Lcaller_key)
  cmp H,G
  ne Llookup_done
  ld(H,K,FRAME_RETURN)
  jz(H,Llookup_done)
#ifdef __aarch64__
  ld(H,K,FRAME_CALLER)
#else
  // x64 saves INTERP_TOP and INTERP_PC above the frame and exception record.
  // Only follow a direct call, since native callbacks use this entry too.
  mov H,[K+128]
  test H,H
  jz Llookup_done
  mov F,[K+136]
  mov C,[H+FRAME_CONSTS]
  mov G,[C+CODE_HDR_CODE]
  add G,2
  cmp F,G
  jb Llookup_done
  mov C,[C+CODE_HDR_DESC]
  mov C,[C+FNDESC_CODE_END]
  sub C,2
  cmp F,C
  ja Llookup_done
  cmp word ptr [F-2],OP_Call
  je 92f
  cmp word ptr [F-2],OP_New
  jne Llookup_done
92:
  movsx G,word ptr [F]
  lea G,[H+G*8+FRAME_CALLEE]
  cmp G,[H+FRAME_SP]
  jb Llookup_done
  cmp G,H
  jae Llookup_done
  cmp R,[G]
  jne Llookup_done
#endif
  ld(F,H,FRAME_CALLEE)
  jump 50f
91:
  imm(C,128)
9:
  untag F
  ld(H,F,8)
  cmp H,Arguments
  ne Llookup_done
  cmp G,R
  eq 6f
  ld(G,F,32)
  ld(F,F,40)
  imm(H,ObjTag)
  cmp F,H
  lo Llookup_done
  minus(C,1)
  cmp C,0
  ne 9b
  jump Llookup_done
6:
  ld(G,D,PROP_KEY)
  addr(H,Larguments_name)
  cmp G,H
  ne 5f
  tag_object A,F
  leave
5:
  ld(F,F,32)
50:
  cmp F,B
  lo Llookup_done
  mov G,F
  untag G
  ld(G,G,8)
  ld(G,G,FLAGS)
  imm(H,STRICT_FN+IS_CLASS+METHOD+LEXICAL+BOUND+GENERATOR)
  mask(G,H)
  cmp G,0
  ne Llookup_done
  mov A,F
  leave
Llookup_getter:
  keep(A,R)
  mov B,SP
  imm(A,0)
  invoke(Ldispatch)
  plus(SP,16)
  imm(D,1)
Llookup_done:
  leave

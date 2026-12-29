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

// Cache only immutable names from bytecode and symbols. An index can move to
// the slots of an object.
.macro cache_member_key miss
#ifdef __aarch64__
  asr G,B,47
  cmn G,CELL_SIGN
  eq 976f
#endif
  ld(G,S,HEAP_START)
  cmp B,G
  hs 975f
  mov G,S
  plus(G,COMPACT_SIZE)
  cmp B,G
  hs 976f
975:
#ifdef __aarch64__
  // Eval code has its own names. A collection ends every cached key.
  ldr G,[S,SITE_KEY]
  cmp B,G
  ne \miss
#else
  jump \miss
#endif
976:
  imm(G,Tag)
  cmp B,G
  hs 977f
  byte(g,B,0)
  minus(G,48)
  cmp G,9
  ls \miss
977:
.endm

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

// End the epoch before a property is deleted or gets other attributes, if a
// cache can hold it.
// In: C = raw object, D = property
// Out: nothing
// Clobbers: E, F, G, H and flags
// Preserves: A, B, C, D, T, P, K, J, S, R
Lforget_property:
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
  imm(H,0)
1:
  mov F,C
  minus(F,E)
  cmp F,COMPACT_SIZE
  lo Lforget_any
  st(H,E,READ_OWNER)
  ld(E,E,REALM_NEXT)
  jnz(E,1b)
  ret
Lforget_any:
  forget_descriptors E,F
  ret
// The same for all properties of an object.
// In: C = raw object
// Clobbers: D, E, F, G, H and flags
// Preserves: A, B, C, T, P, K, J, S, R
Lforget_properties:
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
  jump Lforget_property
2:
  ret

#ifdef __aarch64__
// Remember where a lookup found a property.
// In: B = key that passed cache_member_key, C = raw object where the lookup
//     started, x16 = the same with its tag, D = property, E = raw holder
// Out: EQ if the cache holds it
// Clobbers: F, G, H, T, x9-x12, x17
// Preserves: A, B, C, D, E, P, K, J, S, R
Lcache_lookup:
  mov x10,0
  mov x11,0
  sub G,E,S
  cmp G,ARRAY_PROTO
  eq 7f
  cmp G,STRING_PROTO
  ne 9f
7:
  ldr G,[D,PROP_FLAGS]
  cmp G,WRITABLE+CONFIG
  ne 8f
  mov G,E
  mov H,0
  b 6f
9:
  mov F,ObjTag
  cmp x16,F
  lo 8f
  and G,x16,0xffffffffffff
  cmp C,G
  ne 8f
  sub G,C,S
  cmp G,SCRIPT_SIZE
  hs 8f
  sub G,E,S
  cmp G,SCRIPT_SIZE
  hs 8f
  // A read also accepts read-only data. Writers check WRITABLE on use.
  ldr G,[D,PROP_FLAGS]
  bic G,G,ACCESSOR+WRITABLE+ENUMERABLE+CONFIG
  cbnz G,8f
  ldr G,[D,PROP_VALUE]
  mov H,Tag
  add H,H,ArrayHole
  cmp G,H
  eq 8f
  ldp G,H,[C,OBJ_KIND]
  lsr T,G,48
  fold_attributes T
  compare_shape T
  eq 4f
  cmp T,SHAPE_KIND+1
  ne 5f
  ldr T,[C,OBJ_HEAD]
  cbnz T,5f
4:
  orr F,E,F
  cmp H,F
  eq 6f
  mov T,ObjTag
  eor T,T,H
  sub x9,T,S
  cmp x9,SCRIPT_SIZE
  hs 8f
  ldp x11,x9,[T]
  prototype_state x11,x9,8f
  and x11,x11,0xffffffffffff
  ldr x10,[T,PROTO]
  cmp x10,F
  eq 6f
  mov x12,x10
  mov x10,F
  mov F,StrTag
  orr F,F,B
  member_bucket T,x9,F,G,H
  cache_parents x10,x11,8f
  b 9f
5:
  cmp C,E
  eq 5f
  // On a plain receiver the list head guards against a new own key.
  cbz G,1f
  mov G,FnTag
  cmp x16,G
  lo 8f
1:
  orr x10,E,F
  ldr x11,[C,OBJ_HEAD]
  cmp H,x10
  eq 5f
  mov x12,H
  mov G,x16
  mov H,0
  mov F,StrTag
  orr F,F,B
  member_bucket T,x9,F,G,H
  cache_parents x10,x11,8f
  b 9f
5:
  mov G,x16
  mov H,0
6:
  mov F,StrTag
  orr F,F,B
  member_bucket T,x9,F,G,H
9:
  ldr x9,[S,MEMBER_EPOCH]
  stp F,G,[T]
  stp H,x9,[T,16]
  stp D,x10,[T,32]
  str x11,[T,48]
  keep(R,x30)
  bl Lnote_property
  take(R,x30)
  cmp S,S
  ret
8:
  cmp S,0
  ret
#endif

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
#ifdef __aarch64__
  // The cache key is the object where the lookup starts.
  str C,[sp,-16]!
  bl Lfind_property
  ldr x16,[sp],16
#else
  invoke(Lfind_property)
#endif
  // Deletion and collection invalidate the descriptor pointer.
  cmp D,0
  eq Llookup_result
  cache_member_key Llookup_result
#ifdef __aarch64__
  bl Lcache_lookup
  eq Llookup_result
#endif
  mov G,S
  plus(G,ARRAY_PROTO)
  cmp E,G
  ne 1f
  // Only built-in names can bypass the index and length checks.
  ld(F,D,PROP_KEY)
  addr(G,Larray_names)
  cmp F,G
  lo Llookup_result
  addr(G,Larray_names_end)
  cmp F,G
  hs Llookup_result
  imm(G,ArrTag)
  jump 2f
1:
  imm(G,ObjTag)
  xorq(G,R)
  cmp G,E
  ne 3f
  mov G,E
  minus(G,S)
  cmp G,SCRIPT_SIZE
  hs Llookup_result
  cmp G,STRINGS
  lo Llookup_result
  ld(G,E,8)
  cmp G,0
  ne Llookup_result
  mov G,R
2:
  imm(F,0)
  jump 4f
3:
  // Collection methods live on the direct prototype. Recheck both
  // the link and absence of own properties on every cache hit.
  cmp G,C
  ne Llookup_result
  minus(G,S)
  cmp G,SCRIPT_SIZE
  hs Llookup_result
  ld(G,C,OBJ_KIND)
  minus(G,SetCtor)
  cmp G,WeakMapCtor-SetCtor
  hi Llookup_result
  ld(G,C,OBJ_HEAD)
  cmp G,0
  ne Llookup_result
  mov G,E
  minus(G,S)
  cmp G,SCRIPT_SIZE
  hs Llookup_result
  ld(G,E,8)
  cmp G,0
  ne Llookup_result
  tag_object F,E
  ld(G,C,PROTO)
  cmp G,F
  ne Llookup_result
  mov G,R
4:
  st(F,S,READ_PROTO)
  st(G,S,READ_OWNER)
  imm(G,StrTag)
  bits(G,B)
  st(G,S,READ_KEY)
  st(D,S,READ_SLOT)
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

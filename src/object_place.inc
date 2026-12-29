// One cache tells where a named property is, for all sites. A receiver with a
// layout asks the rows of Lshape_find for its own fields, a dictionary the rows
// of Lscan_prototype. A name that the receiver does not have continues at its
// prototype with a row of (key, prototype), which all receivers share.
//
// A place is the address of a value plus PLACE_* bits, zero if no object has the
// name, or PLACE_NONE if only the full lookup can tell. A row is valid while
// PROPERTY_EPOCH and the first two words of all objects up to the holder stay:
// an added property changes them, a deleted or redefined one the epoch.
// Lplace_forget drops the rows whose cells died in a collection.
//
// A row also has the last layout that Lmethod_place found without the name. Sites
// that read methods need no other row for a receiver with this layout.

// Branch if a key can die or change before the next collection.
.macro place_key key,tmp,tmp2,miss
  imm(\tmp,Tag)
  cmp \key,\tmp
  lo 970f
  cell_test \key,\tmp,SymbolCell
  eq 971f
  mov \tmp,\key
  tagged \tmp2,IteratorSymbol
  minus(\tmp,\tmp2)
  cmp \tmp,WELL_KNOWN
  lo 971f
  jump \miss
970:
#ifdef __aarch64__
  permanent_name \key,\tmp
  lo 971f
#else
  mov \tmp,\key
  minus(\tmp,S)
  cmp \tmp,COMPACT_SIZE
  lo 972f
  cmp \key,[S+HEAP_START]
  lo 971f
972:
#endif
  engine_name \key,\tmp,\tmp2
  lo 971f
  // Eval code has its own names.
  ld(\tmp,S,SITE_KEY)
  cmp \key,\tmp
  ne \miss
971:
.endm

// The rule for all caches, rows and sites alike:
//   A cache may rely on a property of a descriptor list, or on a name that the
//   list lacks, only if the object is marked in PLACE_HOLDERS of the realm of the
//   cache. It may rely on a layout only through the kind word, which it compares.
//   Whoever deletes a property or changes its attributes must call
//   Ldescriptors_changed, before the object loses its watch bits. That ends the
//   epochs of all realms if the object is marked, and only then removes marks.
// Functions, watched objects and those in the script header count as marked.
// A build with CHECK=1 stops if a row or a site breaks this rule.

// Look up a name along the prototypes and keep its place in a row.
// In: B = raw name or symbol, see place_key, D = tagged object where the walk
//     starts, T = row
// Out: D = place
// Clobbers: A, C, E, F, G, H, T
// Preserves: B, P, K, J, S, R
Lplace_fill:
  entry
  keep(P,K)
  mov P,T
  ld(E,P,PLACE_KEY)
  jz(E,1f)
  cache_replace E,F
1:
  st(B,P,PLACE_KEY)
  st(D,P,PLACE_START)
  imm(R,0)
  mov C,D
1:
  tagged E,1
  imm(D,0)
  cmp C,E
  eq 3f
  mov K,C
  invoke(Lplace_own)
  mov C,K
  untag C
  cmp R,PLACE_LIMIT*PLACE_GUARD
  hs 5f
  mov E,C
  minus(E,S)
  cmp E,SCRIPT_SIZE
  hs 3f
  mov E,P
  plus(E,R)
  st(C,E,PLACE_GUARDS)
  ld(F,C,0)
  st(F,E,PLACE_GUARDS+8)
  ld(F,C,8)
  st(F,E,PLACE_GUARDS+16)
  ld(G,S,MEMBER_TABLE)
  holder_byte E,C,G,F
  imm(F,1)
  put(f,E,0)
  plus(R,PLACE_GUARD)
  jnz(D,3f)
  ld(C,C,PROTO)
  jump 1b
5:
  // The row has no room to guard this one. Watch its list instead.
  mov E,C
  minus(E,S)
  cmp E,SCRIPT_SIZE
  hs 6f
  ld(E,C,OBJ_KIND)
  jz(E,51f)
  shrq(E,48)
  compare_shape E
  ne 6f
  cmp D,PLACE_NONE
  eq 6f
  // The place is in the fields. Look again in the list.
  invoke(Lshape_expand)
  mov C,K
  jump 1b
51:
  ld(E,C,NONEXT)
  bits(E,WATCHED_PROTO)
  st(E,C,NONEXT)
  depend_on C
  jnz(D,3f)
  ld(C,C,PROTO)
  jump 1b
6:
  imm(D,PLACE_NONE)
3:
  mov E,D
  cmp D,1
  lo 4f
  minus(E,S)
  cmp E,SCRIPT_SIZE
  lo 4f
  imm(D,PLACE_NONE)
  mov E,D
4:
  st32(e,P,PLACE_AT)
  st32(r,P,PLACE_COUNT)
  imm(E,0)
  st32(e,P,PLACE_LAYOUT)
  ld(E,S,PROPERTY_EPOCH)
  st32(e,P,PLACE_EPOCH)
  take(P,K)
  leave

// Look for a name in one object.
// In: B = raw name or symbol, C = tagged object
// Out: D = place, zero if the object does not have the name, or PLACE_NONE
// Clobbers: A, C, E, F, G, H, T
// Preserves: B, P, K, J, S, R
Lplace_own:
  entry
  mov R,C
  shrq(R,48)
  untag C
  mov E,C
  minus(E,S)
  cmp E,SCRIPT_SIZE
  hs 8f
  ld(G,C,OBJ_KIND)
  native_address A,Lproxy_marker
  cmp G,A
  eq 8f
  imm(A,(FnTag>>48)&65535)
  cmp R,A
  eq 2f
  imm(A,(ObjTag>>48)&65535)
  cmp R,A
  ne 8f
  jz(G,3f)
  mov E,G
  shrq(E,48)
  cmp E,SHAPE_KIND+1
  eq 3f
  compare_shape E
  ne 1f
  // A list next to a layout has hidden names.
  ld(F,C,OBJ_HEAD)
  jnz(F,8f)
  imm(D,0)
  imm(E,Tag)
  cmp B,E
  hs 9f
  invoke(Lshape_slot)
  jz(D,9f)
  // The optimizers only inline a method with a descriptor, which tells them
  // about a new value.
  sealed_object E,C
  eq 11f
  ld(E,C,OBJ_KIND)
  untag E
  layout_level F,E,G
  cmp F,LEVEL_FREEZE
  ne 11f
  bits(D,PLACE_FIXED)
  jump 9f
11:
  ld(E,D,0)
  imm(F,FnTag)
  cmp E,F
  lo 9f
  invoke(Lshape_expand)
  jump 3f
1:
  // The instances of a class name their constructor.
  imm(A,(FnTag>>48)&65535)
  cmp E,A
  eq 3f
.irp kind,RegExpCtor,DateCtor,ViewMarker,BufferMarker
  imm(E,\kind)
  cmp G,E
  eq 3f
.endr
  mov E,G
  minus(E,SetCtor)
  cmp E,PromiseCtor-SetCtor
  ls 3f
  native_address E,Lcollection_next
  cmp G,E
  eq 3f
.irp kind,ArrayProto,StringProto,FnPrototype
  imm(E,\kind)
  cmp G,E
  eq 2f
.endr
  jump 8f
2:
  // Strings, arrays and closures have names outside their lists.
  invoke(Lplace_hidden)
  jnz(D,8f)
3:
  ld(D,C,OBJ_HEAD)
  jz(D,9f)
  invoke(Lscan_short)
  jz(D,9f)
  cmp D,PLACE_NONE
  eq 9f
  invoke(Lplace_of)
  jump 9f
8:
  imm(D,PLACE_NONE)
9:
  leave

// In: D = property
// Out: D = its place
// Clobbers: E, F
Lplace_of:
  ld(E,D,PROP_FLAGS)
  mov F,E
  mask(F,-1-ACCESSOR-WRITABLE-ENUMERABLE-CONFIG)
  jnz(F,2f)
  mask(E,ACCESSOR+WRITABLE)
  cmp E,WRITABLE
  ne 1f
  ld(E,D,PROP_VALUE)
  tagged F,ArrayHole
  cmp E,F
  eq 2f
  plus(D,PROP_VALUE+PLACE_PROPERTY)
  ret
1:
  mask(E,ACCESSOR)
  plus(D,PROP_VALUE+PLACE_PROPERTY+PLACE_FIXED)
  jz(E,3f)
  minus(D,PLACE_FIXED-PLACE_ACCESSOR)
3:
  ret
2:
  imm(D,PLACE_NONE)
  ret

// Names that a string, an array or a closure has outside its list.
// In: B = raw name or symbol
// Out: D = nonzero for an index, a length, name or prototype
// Clobbers: E, F, G, H
Lplace_hidden:
  imm(E,Tag)
  imm(D,0)
  cmp B,E
  hs 1f
  byte(d,B,0)
  minus(D,48)
  cmp D,10
  hs Lfirst_key
  imm(D,1)
1:
  ret

// A property of an object is deleted or the object gets another prototype. End
// the epoch of its realm if a row can depend on that.
// In: C = raw object
// Clobbers: E, F, G
// Preserves: all others
Lplace_changed:
  ld(E,S,REALM_ROOT)
1:
  mov F,C
  minus(F,E)
  cmp F,SCRIPT_SIZE
  lo 2f
  ld(E,E,REALM_NEXT)
  jnz(E,1b)
  ret
2:
  ld(G,E,MEMBER_TABLE)
  jz(G,3f)
  keep(E,E)
  holder_byte F,C,G,E
  take(E,G)
  byte(f,F,0)
  jz(F,3f)
  ld(F,E,PROPERTY_EPOCH)
  plus(F,1)
  st(F,E,PROPERTY_EPOCH)
3:
  ret

// Properties of an object are deleted or get other attributes. Only what a cache
// has found in a descriptor list needs a new epoch: a layout changes the kind
// word, which all guards compare. Lscan_fill and depend_on mark the objects with
// such lists in PLACE_HOLDERS. A new epoch starts without marks.
// In: C = raw object
// Clobbers: E, F, G
// Preserves: all others
Ldescriptors_changed:
  ld(E,S,INDEX_OWNER)
  cmp E,C
  ne 1f
  imm(E,0)
  st(E,S,INDEX_OWNER)
1:
  ld(E,C,OBJ_KIND)
  jnz(E,4f)
  mov E,C
  minus(E,S)
  cmp E,4096
  lo 4f
  cmp E,SCRIPT_SIZE
  hs 4f
  ld(E,C,NONEXT)
  mask(E,WATCHED_PROTO+PROTO_CELL)
  jnz(E,4f)
  ld(E,S,REALM_ROOT)
2:
  ld(G,E,MEMBER_TABLE)
  jz(G,3f)
  keep(E,E)
  holder_byte F,C,G,E
  take(E,G)
  byte(f,F,0)
  jnz(F,4f)
3:
  ld(E,E,REALM_NEXT)
  jnz(E,2b)
#ifdef LJS_CHECK_HEAP
  jump Lcheck_unmarked
#else
  ret
#endif
4:
  forget_descriptors F,E
  ld(E,S,REALM_ROOT)
5:
  ld(G,E,MEMBER_TABLE)
  jz(G,7f)
  minus(G,PLACE_HOLDERS)
  mov F,G
  plus(F,HOLDER_GROUPS)
#ifndef __aarch64__
  pxor xmm15,xmm15
#endif
6:
#ifdef __aarch64__
  stp xzr,xzr,[G],32
  stp xzr,xzr,[G,-16]
#else
  movdqu [G],xmm15
  movdqu [G+16],xmm15
  add G,32
#endif
  cmp G,F
  lo 6b
7:
  ld(E,E,REALM_NEXT)
  jnz(E,5b)
  ret

#ifdef LJS_CHECK_HEAP
// Stop if a row or a site of this epoch depends on an object without a mark.
// In: C = raw object
// Clobbers: E, F, G
Lcheck_unmarked:
  keep(A,B)
  keep(D,H)
  ld(E,S,REALM_ROOT)
1:
  ld(G,E,MEMBER_TABLE)
  jz(G,8f)
  // The rows of Lscan_prototype
  ld(H,E,CACHE_MASK)
  ld(D,E,MEMBER_EPOCH)
  mov F,G
  minus(F,OWN_CACHE_OFFSET)
2:
  ld(A,F,8)
  cmp A,C
  ne 3f
  ld(A,F,24)
  cmp A,D
  eq Lcheck_stop
3:
  plus(F,64)
  minus(H,1)
  cmp H,0
  gev 2b
  // The rows of Lplace_fill
  ld(H,E,CACHE_MASK)
  mov F,G
  minus(F,PLACE_OFFSET)
4:
  ld(A,F,PLACE_KEY)
  jz(A,6f)
  ld32(a,F,PLACE_EPOCH)
  ld32(b,E,PROPERTY_EPOCH)
  cmp A,B
  ne 6f
  ld32(d,F,PLACE_COUNT)
5:
  jz(D,6f)
  minus(D,PLACE_GUARD)
  mov A,F
  plus(A,D)
  ld(A,A,PLACE_GUARDS)
  cmp A,C
  ne 5b
  jump Lcheck_stop
6:
  plus(F,1<<PLACE_SHIFT)
  minus(H,1)
  cmp H,0
  gev 4b
8:
  ld(E,E,REALM_NEXT)
  jnz(E,1b)
  keep(C,T)
#ifdef __aarch64__
  stp x9,x10,[sp,-80]!
  stp x11,x12,[sp,16]
  stp x13,x14,[sp,32]
  stp x15,x16,[sp,48]
  stp x17,x30,[sp,64]
#endif
  mov B,C
  mov A,S
  system(js_check_sites)
#ifdef __aarch64__
  ldp x17,x30,[sp,64]
  ldp x15,x16,[sp,48]
  ldp x13,x14,[sp,32]
  ldp x11,x12,[sp,16]
  ldp x9,x10,[sp],80
#endif
  take(C,T)
  take(D,H)
  take(A,B)
  ret
Lcheck_stop:
#ifdef __aarch64__
  brk 1
#else
  int3
#endif
#endif

// Drop the rows with dead cells after a mark, and those of an old epoch.
// In: S = realm, C, D and E as for Lweak_block
// Clobbers: A, B, F, G, H, T, x9 to x12 on ARM64
// Preserves: C, D, E, P, K, J, S, R
Lplace_forget:
  entry
  keep(P,K)
  ld(P,S,MEMBER_TABLE)
  jz(P,5f)
  minus(P,PLACE_OFFSET)
  ld(K,S,CACHE_MASK)
1:
  ld(G,P,PLACE_KEY)
  jz(G,4f)
  ld32(a,P,PLACE_EPOCH)
  ld32(b,S,PROPERTY_EPOCH)
  cmp A,B
  ne 3f
  invoke(Lweak_block)
  cmp H,128
  lo 3f
  ld(G,P,PLACE_START)
  invoke(Lweak_block)
  cmp H,128
  lo 3f
  ld32(r,P,PLACE_COUNT)
2:
  jz(R,4f)
  minus(R,PLACE_GUARD)
  mov G,P
  plus(G,R)
  ld(G,G,PLACE_GUARDS)
  invoke(Lweak_block)
  cmp H,128
  hs 2b
3:
  imm(A,0)
  st(A,P,PLACE_KEY)
4:
  plus(P,1<<PLACE_SHIFT)
  minus(K,1)
  cmp K,0
  gev 1b
5:
  take(P,K)
  leave

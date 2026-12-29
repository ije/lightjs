// One cache tells where a named property is, for all sites. A receiver with a
// layout asks the rows of Lshape_find for its own fields, a dictionary the rows
// of Lscan_prototype. A name that the receiver does not have continues at its
// prototype with a row of (key, prototype), which all receivers share.
//
// A place is the address of a value plus PLACE_* bits, zero if no object has the
// name, or PLACE_NONE if only the full lookup can tell. An own field of a frozen
// receiver with a layout has no PLACE_FIXED, so a store checks NONEXT. A row is
// valid while PROPERTY_EPOCH and the first two words of all objects up to the
// holder stay: an added property changes them, a deleted or redefined one the
// epoch.
// Lplace_forget drops the rows whose cells died in a collection.
//
// A key that starts with a digit has PLACE_NONE. So has a chain with an object
// that has a layout with attributes, until Lchain_expand gives it descriptors. On
// x64, Lattr_place finds the own properties of a receiver with such a layout.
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

// Set DST to the byte of PLACE_HOLDERS for a raw object. TABLE = MEMBER_TABLE.
.macro holder_byte dst,object,table,tmp
  mov \dst,\object
  shrq(\dst,4)
  mov \tmp,\dst
  shrq(\tmp,12)
  xorq(\dst,\tmp)
  mask(\dst,HOLDER_GROUPS-1)
  plus(\dst,\table)
  minus(\dst,PLACE_HOLDERS)
.endm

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
  // An index can be in slots, which no guard notices.
  imm(D,PLACE_NONE)
  imm(E,Tag)
  cmp B,E
  hs 1f
  byte(f,B,0)
  minus(F,48)
  cmp F,9
  ls 3f
1:
  tagged E,1
  imm(D,0)
  cmp C,E
  eq 3f
  imm(D,PLACE_NONE)
  cmp R,PLACE_LIMIT*PLACE_GUARD
  hs 3f
  mov K,C
  invoke(Lplace_own)
  mov C,K
  untag C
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
  invoke(Lshape_slot)
  jz(D,9f)
  // The optimizers only inline a method with a descriptor, which tells them
  // about a new value.
  ld(E,D,0)
  imm(F,FnTag)
  cmp E,F
  hs 4f
  // Only the layout tells that the fields of a frozen object are read-only.
  sealed_object E,C
  eq 9f
  ld(F,C,OBJ_KIND)
  untag F
  fixed_level E,F
  cmp E,FIXED_FREEZE
  ne 9f
  plus(D,PLACE_FIXED)
  jump 9f
4:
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
  native_address E,Lgenerator_name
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

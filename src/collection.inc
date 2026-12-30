  js_text Lsize_key,"size"
  js_text Ladd_key,"add"
  js_text Lkeys_key,"keys"
  js_text Lmap_iter_tag,"Map Iterator"
  js_text Lset_iter_tag,"Set Iterator"
.p2align 2

// The owner field of a method is the raw collection type.
Lcollection_proto:
  entry
  keep(C,R)
  minus(R,NativeRef)
  cmp R,PromiseCtor
  eq 8f
  cmp R,MapCtor
  hi 1f
8:
  literal Tag+IteratorSymbol+2
  mov B,A
  literal Tag+CollectionSpecies
  invoke(Ladd_property)
  imm(E,ACCESSOR+CONFIG)
  st(E,D,24)
1:
  invoke(Lnew_object)
  tagged A,NativeRef
  plus(A,R)
  addr(B,Lconstructor_key)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
  literal Tag+ToStringTagSymbol
  mov B,A
  mov A,G
  key_value A
  invoke(Ladd_property)
  imm(E,CONFIG)
  st(E,D,24)
  addr(G,Lbuiltins)
2:
  ld(A,G,0)
  mov H,A
  mask(H,65535)
  cmp H,0
  eq 6f
  shrq(A,16)
  mask(A,65535)
  plus(G,5)
  cmp A,R
  ne 5f
  imm(A,Tag)
  plus(A,H)
  mov B,G
  cmp H,CollectionMethods+4
  eq 9f
  cmp H,CollectionMethods+20
  ne 3f
9:
  addr(B,Lsize_key)
  invoke(Ladd_property)
  imm(E,ACCESSOR+CONFIG)
  st(E,D,24)
  jump 5f
3:
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
  cmp H,CollectionMethods+6
  ne 4f
  addr(B,Lkeys_key)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
  jump 7f
4:
  cmp H,CollectionMethods+23
  ne 5f
7:
  mov H,A
  literal Tag+IteratorSymbol
  mov B,A
  mov A,H
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
5:
  invoke(Lskip_name)
  jump 2b
6:
  tag_object A,C
  take(C,R)
  leave

// Move to the next live entry. A deleted entry keeps its previous link, so
// an iterator stopped there can return to the live part of the list.
.macro collection_step item,key,hole
  imm(\hole,Tag)
  plus(\hole,ArrayHole)
991:
  ld(\key,\item,COLLECTION_KEY)
  cmp \key,\hole
  ne 992f
  ld(\item,\item,COLLECTION_PREV)
  jump 991b
992:
  ld(\item,\item,COLLECTION_NEXT)
.endm

.macro collection_allocate
  imm(B,COLLECTION_BYTES)
  invoke(Lallocate_object)
  imm(B,0)
  st(B,C,COLLECTION_SEEDED)
.endm

.macro collection_init
  imm(B,0)
  st(B,C,COLLECTION_SIZE)
  st(B,C,COLLECTION_HEAD)
  st(B,C,COLLECTION_TABLE)
  st(B,C,COLLECTION_MASK)
  mov B,C
  plus(B,COLLECTION_HEAD)
  st(B,C,COLLECTION_TAIL)
.endm

Lcollection_new:
  keep(A,C)
  string_key Lproto_key
  invoke(Llookup)
Lcollection_create:
  keep(A,R)
  // Weak containers get a link for the collector.
  ld(D,SP,24)
  imm(E,Tag)
  minus(D,E)
  minus(D,NativeRef)
  imm(B,72)
  cmp D,FinalCtor
  eq 1f
  cmp D,WeakSetCtor
  lo 2f
  cmp D,WeakRefCtor
  hi 2f
1:
  invoke(Lweak_object)
  jump 3f
2:
  collection_allocate
3:
  take(B,R)
  st(B,C,PROTO)
  take(F,D)
  imm(E,Tag)
  minus(D,E)
  minus(D,NativeRef)
  st(D,C,8)
  cmp D,ShadowCtor
  eq Lshadow_new
  cmp D,FinalCtor
  ne 1f
  cmp F,0
  eq Lthrow_no_callback
  ld(A,R,-16)
  invoke(Lcallable)
  ne Lthrow_cleanup
  st(A,C,32)
  imm(E,0)
  st(E,C,40)
  st(E,C,64)
  // The cleanup job record: next, state, registry and queued flag.
  record_cell E,32,KIND_TABLE
  st(E,C,48)
  imm(F,0)
  st(F,E,0)
  st(F,E,24)
  imm(F,JOB_FINAL)
  st(F,E,8)
  tag_object F,C
  st(F,E,16)
  tag_object E,C
  jump Lcollection_finish
1:
  cmp D,WeakRefCtor
  ne 1f
  cmp F,0
  eq Lthrow_weak_ref
  ld(E,R,-16)
  invoke(Lweak_key)
  ne Lthrow_weak_ref
  st(E,C,32)
  ld(E,S,REALM_ROOT)
  ld(E,E,WEAK_EPOCH)
  st(E,C,40)
  imm(E,Tag)
  st(E,C,WEAK_NUMBER)
  tag_object E,C
  jump Lcollection_finish
1:
  collection_init
  mov E,A
  cmp F,0
  eq Lcollection_finish
  ld(A,R,-16)
  mov B,A
  imm(F,Tag)
  minus(B,F)
  cmp B,1
  ls Lcollection_finish
  keep(E,A)
  mask(D,1)
  addr(B,Ladd_key)
  cmp D,0
  eq 1f
  addr(B,Lset_key)
1:
  imm(F,StrTag)
  bits(B,F)
  keep(D,E)
  mov C,E
  invoke(Llookup)
  invoke(Lcallable)
  ne Lthrow_value_callback
  ld(B,SP,8)
  keep(A,B)
  ld(A,SP,40)
  imm(F,0)
  keep(A,F)
  keep(F,F)
  mov B,SP
  invoke(Literation_open)
2:
  mov B,SP
  invoke(Literation_next)
  cmp B,0
  eq 5f
  keep(A,A)
  addr(A,Lcollection_close)
  protect
  ld(E,SP,96)
  ld(D,SP,104)
  keep(E,D)
  ld(A,SP,64)
  ld(B,SP,128)
  cmp B,0
  ne 3f
  keep(A,A)
  imm(A,1)
  jump 4f
3:
  invoke(Lis_object)
  lo Lthrow_pair
  mov B,A
  imm(A,0)
  imm(C,At)
  invoke(Lbinary)
  keep(A,A)
  ld(B,SP,80)
  imm(A,One)
  imm(C,At)
  invoke(Lbinary)
  keep(A,A)
  imm(A,2)
4:
  mov B,SP
  invoke(Ldispatch)
  mov SP,D
  plus(SP,16)
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,48)
  jump 2b
5:
  ld(E,SP,64)
  plus(SP,80)
Lcollection_finish:
  mov A,E
  mov D,R
  leave
Lcollection_close:
  plus(SP,16)
  jump Literation_throw

#include "collection_weak.inc"

Lcollection_method:
  imm(B,ObjTag)
  cmp A,B
  lo Lthrow_collection_receiver
  mov B,A
  untag B
  minus(C,CollectionMethods)
  mov H,C
  shrq(H,4)
  plus(H,SetCtor)
  ld(E,B,8)
  cmp E,H
  ne Lthrow_collection_kind
  mask(C,15)
  // Map.get and Map.set already have a checked receiver and raw arguments.
  cmp H,MapCtor
  ne 2f
  cmp C,8
  eq 3f
  cmp C,0
  ne 2f
3:
  cmp F,0
  eq 2f
  ld(E,D,-16)
  imm(G,Tag)
  cmp F,1
  eq Lcollection_key
  ld(G,D,-32)
  jump Lcollection_key
2:
  cmp H,SetCtor
  ne 1f
  cmp C,8
  hs Lset_operation
  cmp C,2
  hi 1f
  cmp F,0
  eq 1f
  ld(E,D,-16)
  mov G,E
  jump Lcollection_key
1:
  cmp C,4
  ne 1f
  ld(A,B,COLLECTION_SIZE)
  invoke(Llength_number_value)
  jump Ldispatch_done
1:
  cmp C,3
  eq Lcollection_clear
  cmp C,8
  eq 1f
  cmp C,10
  hs 1f
  cmp C,5
  hi Lcollection_iterator
  eq Lcollection_each
1:
  imm(E,Tag)
  mov G,E
  cmp F,0
  eq 2f
  ld(E,D,-16)
  cmp F,1
  eq 2f
  ld(G,D,-32)
2:
  cmp C,11
  ne 1f
  mov A,G
  invoke(Lcallable)
  ne Lthrow_value_callback
1:
  cmp H,WeakSetCtor
  lo 3f
  invoke(Lweak_key)
  eq 3f
  cmp C,0
  eq Lthrow_weak_value
  cmp C,10
  hs Lthrow_weak_value
  jump Lcollection_miss
3:
  mask(H,1)
  cmp H,0
  ne 1f
  mov G,E
1:
Lcollection_key:
  invoke(Lcollection_find)
  ld(A,B,8)
  cmp A,SetCtor
  ne 1f
  mov G,E
1:
  cmp H,0
  eq Lcollection_miss
Lcollection_hit:
  cmp C,0
  ne 1f
  ld(A,B,8)
  cmp A,SetCtor
  eq Lcollection_self
  st(G,H,COLLECTION_VALUE)
  jump Lcollection_self
1:
  cmp C,8
  lo 1f
  ld(A,H,COLLECTION_VALUE)
  jump Ldispatch_done
1:
  cmp C,2
  ne Lcollection_true
  ld(A,H,COLLECTION_CHAIN)
  st(A,F,0)
  literal Tag+ArrayHole
  st(A,H,COLLECTION_KEY)
  ld(D,B,8)
  cmp D,SetCtor
  eq 2f
  st(A,H,COLLECTION_VALUE)
2:
  ld(D,H,COLLECTION_PREV)
  ld(E,H,COLLECTION_NEXT)
  // An iterator may keep this entry. Drop its links to later entries.
  imm(A,0)
  st(A,H,COLLECTION_NEXT)
  st(A,H,COLLECTION_CHAIN)
  st(E,D,COLLECTION_NEXT)
  cmp E,0
  ne 1f
  st(D,B,COLLECTION_TAIL)
  jump 2f
1:
  st(D,E,COLLECTION_PREV)
2:
  ld(A,B,COLLECTION_SIZE)
  minus(A,1)
  st(A,B,COLLECTION_SIZE)
Lcollection_true:
  literal Tag+3
  jump Ldispatch_done

Lcollection_miss:
  cmp C,0
  eq Lcollection_insert
  cmp C,10
  lo 1f
  eq 2f
  keep(B,E)
  imm(A,Tag)
  keep(G,A)
  keep(E,E)
  mov B,SP
  imm(A,1)
  invoke(Ldispatch)
  plus(SP,32)
  mov G,A
  take(B,E)
2:
  invoke(Lcollection_put)
  jump Ldispatch_done
1:
  imm(A,Tag)
  cmp C,8
  eq Ldispatch_done
  plus(A,2)
  jump Ldispatch_done

// Hash a string. A weak row keeps the hash of text that cannot change.
// In:  E = tagged flat string, D = its raw text
// Out: D = hash_text
// Clobbers: A, F, H, T and flags
// Preserves: all others
Lcollection_hash:
  text_hash_row T,D,F
  ld(A,T,0)
  mov H,D
  cmp A,D
  ne 31f
  ld32(a,T,12)
  ld(F,S,REGEXP_EPOCH)
  cmp A,F
  ne 31f
  ld32(d,T,8)
4:
  ret
31:
  hash_text_fast
  // Only sealed pooled text and compiled names keep their contents.
  ld(A,S,APPEND_OPEN)
  cmp A,E
  eq 4b
  mov A,E
  untag A
  ld(F,S,POOL_FRESH)
  cmp A,F
  hs 4b
  ld(F,S,POOL_START)
  cmp A,F
  hs 32f
  place_key A,F,H,4b
32:
  mov H,A
  // Count a row that loses another text of this epoch.
  ld(A,T,0)
  jz(A,33f)
  ld32(a,T,12)
  ld(F,S,REGEXP_EPOCH)
  cmp A,F
  ne 33f
  cache_replace A,F,TEXT_HASH_MASK,TEXT_HASH_CONFLICTS,TEXT_HASH_MAX
33:
  st(H,T,0)
  ld(F,S,REGEXP_EPOCH)
  shlq(F,32)
  bits(F,D)
  st(F,T,8)
  ret

// The same without a row.
Lcollection_hash_short:
  mov H,D
  hash_text_fast
  ret

// Collections with as many buckets use no row for text shorter than this.
#define HASH_ROW_BUCKETS 4095
#define HASH_ROW_BYTES 64

// Find a flat string without a frame.
// In:  B = map or set, E = tagged string
// Out: EQ with H = entry or 0, NE if Lcollection_find has to look
// Clobbers: A, D, F, H, T, x9 and x11 on ARM64 and flags
// Preserves: B, C, E, G
Lcollection_quick:
  mov D,E
  untag D
  mov A,D
  shrq(A,47)
  cmp A,0
  ne 9f
#ifdef __aarch64__
  mov x11,x30
#endif
  // The rows of many keys would replace each other. Hashing short text costs less.
  ld(A,B,COLLECTION_MASK)
  cmp A,HASH_ROW_BUCKETS
  lo 1f
  ld32(a,D,STR_COUNTS)
  cmp A,HASH_ROW_BYTES
  hs 1f
  invoke(Lcollection_hash_short)
  jump 2f
1:
  invoke(Lcollection_hash)
2:
#ifdef __aarch64__
  mov x30,x11
#endif
  .irp bits,16,8,3
    mov F,D
    shrq(F,\bits)
    xorq(D,F)
  .endr
  ld(H,B,COLLECTION_MASK)
  jz(H,8f)
  mask(H,D)
  shlq(H,3)
  ld(F,B,COLLECTION_TABLE)
  plus(H,F)
  ld(H,H,0)
  jz(H,7f)
1:
  ld(A,H,COLLECTION_KEY)
  cmp A,E
  eq 9f
  ld(F,H,COLLECTION_HASH)
  cmp F,D
  eq 3f
2:
  ld(H,H,COLLECTION_CHAIN)
  jnz(H,1b)
7:
  // The key can have a seeded hash.
  ld(A,B,COLLECTION_SEEDED)
  cmp A,0
  ne 9f
8:
  imm(H,0)
  cmp A,A
9:
  ret
3:
  // Compare the text from its end. The last step can read a part of the counts.
  mov F,A
  shrq(F,48)
  imm(T,StrTag>>48&65535)
  cmp F,T
  ne 9b
  mov F,E
  untag F
  untag A
  ld(T,F,STR_COUNTS)
  ld(D,A,STR_COUNTS)
  cmp T,D
  ne 9b
  low32 T
  plus(F,T)
  plus(A,T)
4:
  ld(D,F,-8)
#ifdef __aarch64__
  ldr x9,[A,-8]
  cmp D,x9
#else
  cmp D,[A-8]
#endif
  ne 9b
  minus(F,8)
  minus(A,8)
  cmp T,8
  ls 5f
  minus(T,8)
  jump 4b
5:
  cmp A,A
  ret

// Find a key. Its hash and the chain slot help to insert or unlink it.
// In:  B = map or set, E = key
// Out: H = entry or 0, E = canonical key, D = hash, F = link to the entry
// Clobbers: A, T, d0, d1, x9 on ARM64 and flags
// Preserves: B, C, G
Lcollection_find:
  entry
  mov A,E
  invoke(Lflatten)
  mov E,A
  // Canonicalize both signs of zero and all NaN payloads before hashing.
  mov D,E
  shlq(D,1)
  cmp D,0
  eq 2f
  imm(A,0xffe0000000000000)
  cmp D,A
  ls 1f
  imm(A,Tag)
  cmp E,A
  hs 1f
  imm(E,NaNValue)
  jump 3f
2:
  imm(E,0)
3:
1:
  imm(H,Tag)
  cmp E,H
  hs 5f
  // Preserve the low bits of consecutive integers for power-of-two tables.
#ifdef __aarch64__
  fmov d0,E
  fcvtzs w3,d0
  scvtf d1,w3
  fcmp d0,d1
  ne 6f
  eor w3,w3,w3,lsr 13
#else
  movq xmm0,E
  cvttsd2si ecx,xmm0
  cvtsi2sd xmm1,ecx
  ucomisd xmm0,xmm1
  jp 6f
  jne 6f
  mov eax,ecx
  shr eax,13
  xor ecx,eax
#endif
  jump 2f
6:
  invoke(Lcollection_seeded)
  jump 2f
5:
  mov D,E
  imm(H,StrTag)
  cmp E,H
  lo 3f
  imm(H,ArrTag)
  cmp E,H
  hs 4f
  untag D
  invoke(Lcollection_hash)
  jump 4f
3:
  big_test E,F
  ne 4f
  // Mix the sign and all limbs.
  hash_seed x9
  mov H,E
  cell_ptr H
  ld(T,H,0)
  ld(F,H,8)
  plus(H,16)
  plus(T,H)
3:
  hash_mix F,x9,A
  cmp H,T
  eq 7f
  ld(F,H,0)
  plus(H,8)
  jump 3b
7:
  hash_end x9
  jump 2f
4:
  .irp bits,32,16,8,3
    mov F,D
    shrq(F,\bits)
    xorq(D,F)
  .endr
2:
Lcollection_probe:
  ld(H,B,COLLECTION_MASK)
  cmp H,0
  eq 9f
  mask(H,D)
  shlq(H,3)
  ld(F,B,COLLECTION_TABLE)
  plus(F,H)
1:
  ld(H,F,0)
  cmp H,0
  eq 9f
  ld(A,H,COLLECTION_KEY)
  cmp A,E
  eq 8f
  ld(A,H,COLLECTION_HASH)
  cmp A,D
  ne 2f
  keep(B,C)
  keep(D,E)
  keep(F,G)
  keep(H,H)
  ld(A,H,COLLECTION_KEY)
  mov B,E
  imm(C,StrictEq)
  invoke(Lbinary)
  tagged B,3
  cmp A,B
  take(H,T)
  take(F,G)
  take(D,E)
  take(B,C)
  eq 8f
2:
  mov F,H
  plus(F,COLLECTION_CHAIN)
  jump 1b
9:
  // A hit is right with any hash. After a miss, try the seeded hash if this
  // map has them. In a weak container the word is a link, and its keys have
  // no seeded hash.
  ld(A,B,COLLECTION_SEEDED)
  jz(A,7f)
  mov T,D
  invoke(Lcollection_seeded)
  cmp D,T
  ne Lcollection_probe
7:
  imm(H,0)
8:
  leave

// In:  E = canonical key. A string is flat
// Out: D = seeded hash of a number or a string. The same for other keys
// Clobbers: A, F, H, x9 on ARM64 and flags
// Preserves: B, C, E, G, T
Lcollection_seeded:
  imm(H,Tag)
  cmp E,H
  hs 1f
  hash_seed x9
  hash_mix E,x9,F
  hash_end x9
  ret
1:
  imm(H,StrTag)
  cmp E,H
  lo 2f
  imm(H,ArrTag)
  cmp E,H
  hs 2f
  mov H,E
  untag H
  hash_text x9
  hash_end x9
2:
  ret

// Recheck the key after user code, which may have changed the map.
Lcollection_put:
  entry
  ld(A,B,8)
  minus(A,SetCtor)
  shlq(A,4)
  tagged C,CollectionMethods
  plus(A,C)
  imm(C,ObjTag)
  bits(B,C)
  keep(A,B)
  keep(E,E)
  keep(G,G)
  mov B,SP
  imm(A,2)
  invoke(Ldispatch)
  take(A,B)
  plus(SP,32)
  leave

// Put all entries into an empty table by their saved hashes.
// In: B = map or set, D = table, E = mask
// Clobbers: A, F, G, H, flags
// Preserves: B, C, D, E, T, P, K, J, S, R
Lcollection_link:
  mov F,E
  plus(F,1)
  shlq(F,3)
  plus(F,D)
  mov G,D
  imm(A,0)
1:
#ifdef __aarch64__
  stp xzr,xzr,[G],16
  stp xzr,xzr,[G],16
#else
  st(A,G,0)
  plus(G,8)
#endif
  cmp G,F
  lo 1b
  mov H,B
  plus(H,COLLECTION_HEAD)
2:
  ld(H,H,COLLECTION_NEXT)
  jz(H,3f)
  ld(F,H,COLLECTION_HASH)
  mask(F,E)
  shlq(F,3)
  plus(F,D)
  ld(G,F,0)
  st(G,H,COLLECTION_CHAIN)
  st(H,F,0)
  jump 2b
3:
  ret

// Buckets and a doubly linked insertion list hold the live entries.
Lcollection_insert:
  ld(C,B,COLLECTION_SIZE)
  ld(F,B,COLLECTION_MASK)
  cmp C,F
  lo 5f
  keep(D,E)
  keep(G,R)
  plus(F,1)
  shlq(F,1)
  cmp F,4
  hs 1f
  imm(F,4)
1:
  // Store the mask with the table. A collection can run in record_cell.
  mov E,F
  minus(E,1)
  shlq(F,3)
  record_cell D,F,KIND_TABLE
  st(E,B,COLLECTION_MASK)
  st(D,B,COLLECTION_TABLE)
  invoke(Lcollection_link)
  take(G,R)
  take(D,E)
5:
  imm(H,COLLECTION_ENTRY)
  ld(A,B,8)
  cmp A,WeakSetCtor
  lo 6f
  record_cell H,COLLECTION_WEAK_ENTRY,KIND_RECORD
  jump 7f
6:
  cmp A,SetCtor
  ne 6f
  imm(H,COLLECTION_VALUE)
6:
  record_cell H,H,KIND_TABLE
7:
  st(E,H,COLLECTION_KEY)
  ld(A,B,8)
  cmp A,SetCtor
  eq 6f
  st(G,H,COLLECTION_VALUE)
6:
  st(D,H,COLLECTION_HASH)
  // A collection in record_cell can shrink a weak table. Read its mask again.
  ld(F,B,COLLECTION_MASK)
  mask(F,D)
  shlq(F,3)
  ld(A,B,COLLECTION_TABLE)
  plus(F,A)
  ld(A,F,0)
  st(A,H,COLLECTION_CHAIN)
  st(H,F,0)
  imm(A,0)
  st(A,H,COLLECTION_NEXT)
  ld(A,B,COLLECTION_TAIL)
  st(A,H,COLLECTION_PREV)
  st(H,A,COLLECTION_NEXT)
  st(H,B,COLLECTION_TAIL)
  ld(C,B,COLLECTION_SIZE)
  plus(C,1)
  st(C,B,COLLECTION_SIZE)
  // Only keys that were chosen to collide, or an unlucky step between
  // integers, make a long chain. Give all keys their seeded hash then.
  ld(A,H,COLLECTION_CHAIN)
  imm(C,COLLECTION_LONG)
1:
  jz(A,Lcollection_self)
  ld(A,A,COLLECTION_CHAIN)
  minus(C,1)
  cmp C,0
  ne 1b
  ld(A,B,OBJ_KIND)
  cmp A,WeakSetCtor
  hs Lcollection_self
  ld(A,B,COLLECTION_SEEDED)
  jnz(A,Lcollection_self)
  imm(A,1)
  st(A,B,COLLECTION_SEEDED)
  mov T,B
  plus(T,COLLECTION_HEAD)
2:
  ld(T,T,COLLECTION_NEXT)
  jz(T,3f)
  ld(E,T,COLLECTION_KEY)
  ld(D,T,COLLECTION_HASH)
  invoke(Lcollection_seeded)
  st(D,T,COLLECTION_HASH)
  jump 2b
3:
  ld(D,B,COLLECTION_TABLE)
  ld(E,B,COLLECTION_MASK)
  invoke(Lcollection_link)

// Fall through to Lcollection_self.
#include "collection_iterator.inc"
#include "collection_set.inc"

Lgroup_by:
  entry
  cmp F,2
  lo Lthrow_no_callback
  ld(A,D,-32)
  invoke(Lcallable)
  ne Lthrow_value_callback
  ld(B,D,-16)
  imm(E,0)
  keep(E,E)
  keep(E,E)
  keep(A,C)
  keep(B,E)
  keep(E,E)
  mov R,SP
  cmp C,MapGroupBy
  eq 1f
  invoke(Lnew_object)
  tagged E,1
  st(E,C,PROTO)
  jump 2f
1:
  literal Tag+NativeRef+MapCtor
  keep(A,A)
  mov B,SP
  imm(A,0)
  invoke(Lconstruct)
  plus(SP,16)
2:
  st(A,R,48)
  mov B,R
  invoke(Literation_open)
3:
  mov B,R
  invoke(Literation_next)
  cmp B,0
  eq 8f
  st(A,R,64)
  addr(A,Literation_throw)
  protect
  ld(A,R,56)
  mov B,A
  plus(B,1)
  st(B,R,56)
  invoke(Llength_number_value)
  ld(B,R,32)
  imm(C,Tag)
  keep(B,C)
  ld(B,R,64)
  keep(B,B)
  keep(A,A)
  mov B,SP
  imm(A,2)
  invoke(Ldispatch)
  plus(SP,48)
  ld(C,R,40)
  cmp C,MapGroupBy
  eq 5f
  mov B,A
  ld(C,R,48)
  invoke(Lfind_own)
  cmp D,0
  eq 4f
  ld(A,D,16)
  jump 7f
4:
  keep(B,C)
  imm(C,91)
  invoke(Lunary)
  take(B,C)
  invoke(Ladd_property)
  jump 7f
5:
  st(A,R,72)
  mov E,A
  ld(B,R,48)
  imm(A,24)
  invoke(Lset_intrinsic)
  imm(D,Tag)
  cmp A,D
  ne 7f
  imm(C,91)
  invoke(Lunary)
  ld(B,R,48)
  untag B
  ld(E,R,72)
  mov G,A
  invoke(Lcollection_put)
7:
  mov B,A
  ld(A,R,64)
  imm(C,91)
  invoke(Lbinary)
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  jump 3b
8:
  ld(A,R,48)
  plus(SP,80)
  leave

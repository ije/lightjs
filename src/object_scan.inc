// B = normalized key, C = raw object. D = own property or zero.
// Preserve A..C. A shape hit may materialize the descriptor list.
// In: B = normalized key, C = raw object
// Out: D = own property or zero
// Clobbers: E, F, G, H, T
// Preserves: A, B, C, P, K, J, S, R
Lscan_own:
  ld(D,C,OBJ_KIND)
  cmp D,Arguments
  ne 1f
  entry
  invoke(Larguments_expand)
  invoke(Lscan_named)
  leave
1:
  object_slots E,C,1f
  imm(E,Tag)
  cmp B,E
  hs 1f
  byte(e,B,0)
  minus(E,48)
  cmp E,9
  ls Lscan_slots
1:
  cmp D,0
  eq Lscan_plain
  mov E,D
  shrq(E,48)
  fold_attributes E
  compare_shape E
  ne 2f
  // A miss can walk the prototype without materializing descriptors.
  entry
  invoke(Lshape_find)
  jnz(D,12f)
  ld(D,C,OBJ_KIND)
  if_attributes D,E,11f
  imm(D,0)
  leave
11:
  invoke(Lattr_find)
  jz(D,Lreturn_value)
12:
  invoke(Lshape_expand)
  invoke(Lscan_ready)
  leave
2:
  cmp D,StringBox
  eq Lbox_scan
  cmp D,DeferredMarker
  ne 1f
  entry
  invoke(Lmodule_access)
  invoke(Lscan_ready)
  leave
1:
  minus(D,INLINE_BASE)
  cmp D,INLINE_BYTES
  hi Lscan_named
  imm(E,Tag)
  cmp B,E
  hs Lscan_ready
  entry
  invoke(Linline_find)
  cmp D,E
  ne 1f
  imm(D,0)
  leave
1:
  ld(D,C,OBJ_KIND)
  minus(D,INLINE_BASE)
  invoke(Linline_expand)
  invoke(Lscan_ready)
  leave
// Permanent objects live in the script header or belong to native functions.
.macro scan_permanent target
#ifdef __aarch64__
  sub D,C,S
  cmp D,4096
  lo \target
  ldr D,[C,OBJ_KIND]
  cmp D,JS_TAG
  hs \target
#else
  mov D,C
  minus(D,S)
  cmp D,4096
  lo \target
  cmp dword ptr [C+12],Tag>>32
  hs \target
#endif
.endm
// The caller of a hit wants a descriptor. The key starts with a digit.
Lscan_slots:
  entry
  invoke(Lslots_name)
  cmp D,0
  negv 2f
  invoke(Lslots_find)
  jz(D,Lreturn_value)
  invoke(Lslots_expand)
  invoke(Lscan_plain)
  leave
2:
  ld(D,C,OBJ_KIND)
  jz(D,3f)
  // The slots have no such key, so look at the layout without them.
  shrq(D,48)
  minus(D,SHAPE_KIND)
  cmp D,OUTLINE_KIND-SHAPE_KIND
  hi 3f
  cmp D,1
  eq 3f
  ld(D,C,OBJ_KIND)
  invoke(Lshape_find)
  jz(D,Lreturn_value)
  invoke(Lshape_expand)
3:
  invoke(Lscan_plain)
  leave
// Functions, collections and other exotic kinds share the property index.
Lscan_named:
  scan_permanent Lscan_permanent
  ld(D,C,OBJ_HEAD)
  cmp D,0
  eq Lscan_done
  ld(E,C,NONEXT)
  cmp E,8
  gev Lscan_indexed
  jump Lscan_count
// Search the list only. Callers may keep values in x9-x17 on ARM64.
Lscan_ready:
  scan_permanent Lscan_prototype
.macro scan_key next,found=Lscan_found
  ld(E,D,PROP_KEY)
  cmp E,B
  eq \found
  imm(F,Tag)
  cmp E,F
#ifdef __aarch64__
  ccmp B,F,2,LO
#else
  hs \next
  cmp B,F
#endif
  hs \next
  mov F,B
  compare_key E,F,wg,wh,\next
.endm

Lscan_linear:
  mov D,C
1:
  ld(D,D,PROP_NEXT)
Lscan_item:
  cmp D,0
  eq 3f
  scan_key 1b
Lscan_found:
  ld(E,D,PROP_FLAGS)
  mask(E,GLOBAL_ALIAS)
  cmp E,0
  eq 3f
  ld(E,D,PROP_ALIAS)
  ld(E,E,0)
  st(E,D,PROP_VALUE)
3:
  ret

// Search the properties added since the last lookup, then the index. This
// never allocates, so x9-x17 and the FP registers survive on ARM64.
Lscan_unsynced:
  property_index D,C,Lscan_linear
  entry
  keep(A,T)
  mov T,D
  mov D,C
1:
  ld(D,D,PROP_NEXT)
  cmp D,0
  eq 3f
  ld(E,T,IX_HEAD)
  cmp D,E
  eq 2f
  scan_key 1b,4f
  jump 4f
2:
  invoke(Lindex_slot)
  ld(D,F,0)
  cmp D,0
  eq 3f
4:
  invoke(Lscan_found)
3:
  take(A,T)
  leave

// Cache both hits and misses on a prototype while its descriptor list
// head and deletion epoch agree. F = cache entry on a miss.
.macro scan_cached list,miss
#ifdef __aarch64__
  // Reject new names without walking Object.prototype. A new head or
  // forget_members forces a rebuild. Collisions use the normal lookup.
  sub D,C,S
  cmp D,OBJECT_PROTO
  ccmp B,JS_TAG,2,EQ
  hs 975f
  ldr D,[C,OBJ_HEAD]
  cbz D,979f
  ldr E,[S,OBJECT_KEYS_HEAD]
  ldr F,[S,OBJECT_KEYS_MASK]
  cmp D,E
  eq 974f
  str D,[S,OBJECT_KEYS_HEAD]
  mov F,0
972:
  ldp D,E,[D,PROP_NEXT]
  cmp E,JS_TAG
  hs 973f
  first_letters we,E,wg
  mov G,1
  lsl G,G,E
  orr F,F,G
973:
  cbnz D,972b
  str F,[S,OBJECT_KEYS_MASK]
974:
  first_letters wd,B,wg
  lsr F,F,D
  tbnz F,0,975f
  mov D,0
979:
  ret
975:
  ldr E,[S,MEMBER_TABLE]
  cbz E,\list
  own_row F,B,C,G
  ldp G,H,[F]
  cmp G,B
  ccmp H,C,0,EQ
  ne \miss
  ldp G,H,[F,16]
  ldr D,[C,OBJ_HEAD]
  ldr E,[S,MEMBER_EPOCH]
  cmp G,D
  ccmp H,E,0,EQ
  ne \miss
  ldr D,[F,32]
  cbnz D,Lscan_found
  ret
#else
  ld(E,S,MEMBER_TABLE)
  cmp E,0
  eq \list
  mov F,C
  shrq(F,3)
  xorq(F,B)
  mov G,F
  shrq(G,12)
  xorq(F,G)
  and F,[S+CACHE_MASK]
  shlq(F,6)
  plus(F,E)
  minus(F,OWN_CACHE_OFFSET)
  cmp B,[F]
  ne \miss
  cmp C,[F+8]
  ne \miss
  ld(D,C,OBJ_HEAD)
  cmp D,[F+16]
  ne \miss
  ld(E,S,MEMBER_EPOCH)
  cmp E,[F+24]
  ne \miss
  ld(D,F,32)
  cmp D,0
  ne Lscan_found
  ret
#endif
.endm
// This can build an index. Other callers of the cache keep raw cells.
Lscan_permanent:
  scan_cached Lscan_counted,1f
1:
  entry
  mov R,F
  invoke(Lscan_counted)
  jump Lscan_remember
// The same for any object, without a walk along a list that needs an index.
// Out: D = property, zero, or -1 for such a list
Lscan_short:
  scan_cached 1f,1f
1:
  ld(D,C,NONEXT)
  cmp D,8
  gev Lscan_fill
  mov D,C
  imm(E,64)
1:
  ld(D,D,PROP_NEXT)
  jz(D,Lscan_fill)
  minus(E,1)
  jnz(E,1b)
  imm(D,-1)
  ret
Lscan_prototype:
  scan_cached Lscan_linear,1f
1:
Lscan_fill:
  entry
  mov R,F
  invoke(Lscan_unsynced)
Lscan_remember:
#ifdef __aarch64__
  // Only remember keys retained by the descriptor or compiled script,
  // and symbols.
  cbz D,2f
  // The caller can also keep the property in a cache of its own.
  bl Lnote_property
  ldr E,[D,PROP_KEY]
  cmp E,B
  eq 3f
2:
  cmp B,JS_TAG
  hs 3f
  sub E,B,S
  cmp E,COMPACT_SIZE
  lo Lreturn_value
  ldr E,[S,HEAP_START]
  cmp B,E
  hs Lreturn_value
3:
  cache_conflict R,B,E,F
  ldr E,[C,OBJ_HEAD]
  ldr F,[S,MEMBER_EPOCH]
  stp B,C,[R]
  stp E,F,[R,16]
  str D,[R,32]
  leave
#else
  // Only remember keys retained by the descriptor or compiled script.
  cmp D,0
  eq 2f
  // The caller can also keep the property in a cache of its own.
  call Lnote_property
  cmp B,[D+8]
  eq 3f
2:
  imm(E,Tag)
  cmp B,E
  hs 3f
  mov E,B
  minus(E,S)
  cmp E,COMPACT_SIZE
  lo Lreturn_value
  ld(E,S,HEAP_START)
  cmp B,E
  hs Lreturn_value
3:
  cache_conflict R,B,E,F
  ld(E,C,OBJ_HEAD)
  ld(F,S,MEMBER_EPOCH)
  st(B,R,0)
  st(C,R,8)
  st(E,R,16)
  st(F,R,24)
  st(D,R,32)
  leave
#endif

// An object with more than 31 descriptors owns a hash index, linked
// from the NONEXT word. The list stays in insertion order, newest first.
Lscan_plain:
  ld(D,C,OBJ_HEAD)
  cmp D,0
  eq Lscan_done
  ld(E,C,NONEXT)
  cmp E,8
  gev Lscan_indexed
  mov E,C
  minus(E,S)
  cmp E,4096
  hs Lscan_count
  // The global object starts with all builtins and grows with each script.
  cmp E,GLOBAL_THIS
  ne Lscan_permanent
  jump 21f
// Few permanent objects outgrow the member cache. Give them an index late.
Lscan_counted:
  ld(D,C,OBJ_HEAD)
  cmp D,0
  eq Lscan_done
  ld(E,C,NONEXT)
  cmp E,8
  gev Lscan_indexed
  imm(T,127)
  jump 1f
Lscan_count:
  // Search a short dictionary as we count it.
#ifdef __aarch64__
  mov T,DICTIONARY_LIST
#else
  imm(T,31)
#endif
1:
  scan_key 11f
  jump Lscan_found
11:
  mov E,D
  ld(D,D,PROP_NEXT)
  cmp D,0
  eq Lscan_end
  minus(T,1)
  cmp T,0
  ne 1b
  jump 21f
Lscan_end:
  addr(F,Lclosure_lazy)
  cmp E,F
  eq Lscan_lazy
Lscan_done:
  ret
// The first properties of a closure are created when a key matches one.
Lscan_lazy:
  imm(D,0)
  imm(F,Tag)
  cmp B,F
  hs Lscan_done
  entry
  invoke(Lfirst_key)
  jz(D,Lreturn_value)
  keep(A,B)
  mov B,D
  invoke(Lclosure_expand)
  invoke(Lscan_linear)
  take(A,B)
  leave

// Find the name of a first property of functions.
// In: B = raw key
// Out: D = its own address of the key, or 0
// Clobbers: E, F, G, H
// Preserves: A, B, C, T, P, K, J, S, R
Lfirst_key:
  // A symbol has no text to compare.
  imm(E,Tag)
  cmp B,E
  hs 2f
.irp key,Llength_name,Lname_key,Lproto_key
  addr(E,\key)
  mov F,B
  compare_key E,F,wg,wh,1f
  addr(D,\key)
  ret
1:
.endr
2:
  imm(D,0)
  ret
Lscan_indexed:
  ld(E,D,PROP_KEY)
  cmp E,B
  eq Lscan_found
  property_index T,C,Lscan_count
  entry
  keep(A,B)
  mov R,C
  jump Lindex_sync
21:
Lscan_index:
  entry
  keep(A,B)
  mov R,C
  property_index T,R,Lindex_build
  jump Lindex_sync
Lindex_build:
  ld(F,S,HEAP)
  ld(D,S,POOL_AT)
  cmp F,D
  lo 21f
  mov C,R
  // The index takes the place of the private record.
  invoke(Lprivate_spill)
  invoke(Lclosure_expand)
  invoke(Lindex_compact)
  shlq(D,4)
#ifdef __aarch64__
  mov E,256
#else
  imm(E,512)
#endif
1:
  cmp E,D
  hs 2f
  shlq(E,1)
  jump 1b
2:
  mov C,E
  plus(C,IX_SLOTS)
  ld(F,S,HEAP)
  invoke(Lallocate_cell)
  cmp C,F
  lo 3f
  // This is the linear heap. Scan the list instead if the key is a string
  // there that the caller has not committed yet.
  ld(D,SP,8)
  untag D
  cmp D,F
  lo 3f
21:
  st(F,S,HEAP)
  mov C,R
  take(A,B)
  invoke(Lscan_ready)
  jnz(D,Lreturn_value)
  invoke(Lscan_lazy)
  leave
3:
  imm(F,0)
  st(F,C,IX_HEAD)
  st(F,C,IX_BALANCE)
  mov F,E
  minus(F,1)
  st(F,C,IX_MASK)
  // Grow at 75% occupancy.
  shrq(F,5)
  mov G,F
  shlq(F,1)
  plus(F,G)
  st(F,C,IX_FREE)
  keep(C,C)
  mov A,C
  plus(A,IX_SLOTS)
  mov C,E
  imm(B,0)
  system(memset)
  take(T,C)
  object_slots E,R,1f
  st(T,E,SLOTS_ASIDE)
  jump Lindex_sync
1:
  ld(E,R,NONEXT)
  mask(E,1+WATCHED_PROTO+PROTO_CELL)
  bits(E,T)
  st(E,R,NONEXT)
Lindex_sync:
  ld(C,R,OBJ_HEAD)
  ld(D,T,IX_HEAD)
  cmp C,D
  eq 3f
2:
  ld(D,T,IX_FREE)
  cmp D,0
  eq Lindex_build
  minus(D,1)
  st(D,T,IX_FREE)
  ld(D,T,IX_BALANCE)
  plus(D,1)
  st(D,T,IX_BALANCE)
  ld(B,C,PROP_KEY)
  invoke(Lindex_slot)
  st(C,F,0)
  ld(C,C,PROP_NEXT)
  ld(D,T,IX_HEAD)
  cmp C,D
  eq 2f
  cmp C,0
  ne 2b
  // The list was replaced.
  jump Lindex_build
2:
  ld(C,R,0)
  st(C,T,IX_HEAD)
3:
  ld(B,SP,8)
  invoke(Lindex_slot)
  mov C,R
  take(A,B)
  ld(D,F,0)
  cmp D,0
  eq 4f
  invoke(Lscan_found)
4:
  leave

// Unlink the dead descriptors of object R and count the others in D.
Lindex_compact:
  mov E,R
  imm(D,0)
  dead_key A,F
1:
  ld(F,E,0)
  cmp F,0
  eq 3f
  ld(G,F,PROP_KEY)
  cmp G,A
  ne 2f
  ld(F,F,PROP_NEXT)
  st(F,E,0)
  jump 1b
2:
  mov E,F
  plus(D,1)
  jump 1b
3:
  ret

// Hash text at H into D with the seed of the script, in words through the
// terminator and with zeros after it. On ARM64, start returns a short key
// in A and a mask through the NUL in H. H is zero for other reads.
// Clobbers: A, F, H and on ARM64 key
.macro hash_text key,start
#ifdef __aarch64__
  hash_seed \key
985:
  and A,H,4095
  cmp A,4088
  hi 987f
  ldr A,[H]
  // The first set high bit marks the first NUL byte.
  mov F,0x0101010101010101
  sub F,A,F
  bic F,F,A
  ands F,F,0x8080808080808080
  b.NE 986f
  hash_mix A,\key,F
  add H,H,8
  b 985b
986:
.ifnb \start
  cmp H,\start
.endif
  sub H,F,1
  eor H,H,F
  and A,A,H
.ifnb \start
  csel H,H,xzr,EQ
.endif
  b 989f
987:
  // Read through a page boundary only when the string continues.
  mov A,0
  mov \key,8
988:
  ldrb wf,[H]
  cmp F,0
  cinc H,H,NE
  orr A,A,F
  ror A,A,8
  subs \key,\key,1
  ne 988b
  ldr \key,[S,HASH_SEED+8]
  cbz F,9881f
  hash_mix A,\key,F
  b 985b
9881:
.ifnb \start
  mov H,0
.endif
989:
  hash_mix A,\key,F
#else
  call Lhash_text
#endif
.endm

#ifdef __x86_64__
// In: H = text
// Out: D = its hash
// Clobbers: A, F, H, flags
// Preserves: B, C, E, G, T, P, K, J, S, R
Lhash_text:
  push C
  push E
  mov D,[S+HASH_SEED]
1:
  mov eax,r11d
  and eax,4095
  cmp eax,4088
  ja 3f
  mov A,[H]
  // The first set high bit marks the first NUL byte.
  mov F,0x0101010101010101
  mov C,A
  sub C,F
  mov E,A
  not E
  and C,E
  shl F,7
  and C,F
  jnz 2f
  hash_mix_free A
  add H,8
  jmp 1b
2:
  lea E,[C-1]
  xor C,E
  and A,C
  jmp 5f
3:
  // Read through a page boundary only when the string continues.
  xor eax,eax
  mov F,8
4:
  movzx edx,byte ptr [H]
  cmp edx,1
  sbb H,-1
  or A,C
  ror A,8
  dec F
  jnz 4b
  test edx,edx
  jz 5f
  hash_mix_free A
  jmp 1b
5:
  hash_mix_free A
  pop E
  pop C
  ret
#endif

// Hash text at H into D without the seed. Similar texts rarely share a
// bucket, but input can be chosen to collide. Clobbers A, F and H.
.macro hash_text_fast
  imm(D,0)
#ifdef __ARM_FEATURE_CRC32
  // Hash words through the terminator, padding the final word with zeros.
985:
  and A,H,4095
  cmp A,4088
  hi 987f
  ldr A,[H]
  // The first set high bit marks the first NUL byte.
  mov F,0x0101010101010101
  sub F,A,F
  bic F,F,A
  ands F,F,0x8080808080808080
  b.NE 986f
  crc32x wd,wd,A
  add H,H,8
  b 985b
986:
  sub H,F,1
  eor H,H,F
  and A,A,H
  crc32x wd,wd,A
  b 989f
987:
  // Read through a page boundary only when the string continues.
  mov F,8
9871:
  ldrb wa,[H],1
  cbz A,988f
  crc32b wd,wd,wa
  subs F,F,1
  ne 9871b
  b 985b
988:
  crc32b wd,wd,wzr
  subs F,F,1
  ne 988b
989:
#else
985:
  byte(a,H,0)
  cmp A,0
  eq 986f
  mov F,D
  shlq(D,5)
  plus(D,F)
  plus(D,A)
  plus(H,1)
  jump 985b
986:
  low32 D
#endif
.endm

// Find the slot for key B in index T with open addressing.
Lindex_slot:
  imm(E,Tag)
  mov D,B
  cmp B,E
  hs 1f
  mov H,B
  hash_text E,B
1:
  // This also ends the hash of a text. One round leaves patterns in it.
  calendar_const F,0x9e3779b1
#ifdef __aarch64__
  umull D,wd,wf
#else
  low32 D
  product D,F
#endif
  shrq(D,16)
  shlq(D,3)
1:
  ld(E,T,IX_MASK)
  mask(D,E)
  mov F,T
  plus(F,D)
  plus(F,IX_SLOTS)
  ld(G,F,0)
  jz(G,4f)
  ld(G,G,PROP_KEY)
  cmp G,B
  eq 4f
  imm(E,Tag)
  cmp G,E
  hs 3f
  cmp B,E
  hs 3f
#ifdef __aarch64__
  // A short key already has a masked, terminated word from hash_text.
  cbz H,5f
  and E,G,4095
  cmp E,4088
  hi 5f
  ldr E,[G]
  eor E,E,A
  tst E,H
  ne 3f
  ret
5:
#endif
  mov H,B
  compare_key G,H,wa,we,6f
4:
  ret
6:
#ifdef __aarch64__
  mov H,0
#endif
3:
  plus(D,8)
  jump 1b

#ifdef __aarch64__
// Read a symbol of the object itself or from the shared cache.
// In: A = key, B = receiver
// Out: A = value and EQ, or NE
// Clobbers: C, D, E, F, G, H, x9-x17
// Preserves: B, T, P, K, J, S, R. A on a miss.
Lsymbol_get:
  eor C,B,OBJECT_TAG
  sub D,C,S
  cmp D,SCRIPT_SIZE
  hs 2f
  ldr D,[C,OBJ_KIND]
  lsr E,D,48
  compare_shape E
  eq 4f
  first_symbol A,B
  ne 2f
  ldp E,F,[D,PROP_VALUE]
  mov G,ACCESSOR+GLOBAL_ALIAS+MODULE_ALIAS
  tst F,G
  add G,JS_TAG,ArrayHole
  ccmp E,G,4,EQ
  eq 3f
  mov A,E
  cmp A,A
  ret
2:
  b Lplace_load
3:
  cmp S,0
  ret
4:
  // A = key, B = object C with a layout of kind D. A BigInt is not a symbol.
  and E,A,7
  cmp E,SymbolCell
  ne 2b
  keep(R,x30)
  mov R,B
  mov B,A
  bl Lsymbol_slot
  mov B,R
  take(R,x30)
  cbz D,2b
  ldr A,[D]
  cmp A,A
  ret

// Read a text key from plain objects and layouts without any allocation.
// In: A = key, B = receiver
// Out: A = value and EQ, or NE and T = object that needs an index, or 0
// Clobbers: C, D, E, F, G, H, T, x9, x10, x11, x12
// Preserves: B, P, K, J, S, R, x13-x17, the FP registers. A on a miss.
Ltext_get:
  mov T,0
  and C,A,0xffffffffffff
  lsr D,A,47
  eor D,D,0x1fff0
  cmp D,4
  eq 1f
  cmp D,5
  ne 9f
  and C,A,0x7fffffffffff
  ldp D,C,[C,STR_COUNTS]
  tbnz D,63,8f
  cbz C,8f
1:
  stp x30,B,[sp,-32]!
  str A,[sp,16]
  mov x9,B
  mov B,C
  mov x10,ObjTag
  mov x11,SCRIPT_BYTES
2:
  eor C,x9,x10
  sub E,C,S
  cmp E,x11
  hs 7f
  ldp D,E,[C]
  ldr F,[C,NONEXT]
  tbz F,SLOTS_BIT,35f
  tbnz F,63,35f
  // The key can be an index in slots.
  cmp B,JS_TAG
  hs 35f
  ldrb wf,[B]
  sub F,F,48
  cmp F,9
  ls 7f
35:
  cbnz E,5f
  cbz D,4f
  mov x12,DICTIONARY_LIST+1
  property_index T,C,30f
  b 34f
30:
  mov T,0
3:
  scan_key 31f,6f
  b 6f
31:
  subs x12,x12,1
  eq 71f
  ldr D,[D,PROP_NEXT]
  cbnz D,3b
  b 4f
32:
  // New properties are not in the index yet.
  scan_key 33f,6f
  b 6f
33:
  subs x12,x12,1
  eq 71f
  ldr D,[D,PROP_NEXT]
  cbz D,71f
34:
  ldr E,[T,IX_HEAD]
  cmp D,E
  ne 32b
  bl Lindex_slot
  ldr D,[F]
  cbnz D,6f
4:
  ldr x9,[C,PROTO]
  add E,JS_TAG,1
  cmp x9,E
  ne 2b
  mov A,JS_TAG
  b 62f
5:
  // Only a layout, or an object without own properties.
  lsr E,E,48
  fold_attributes E
  sub E,E,SHAPE_KIND
  cmp E,OUTLINE_KIND-SHAPE_KIND
  hi 7f
  cmp E,1
  eq 51f
  bl Lshape_slot
  cbz D,52f
  ldr A,[D]
  b 62f
52:
  ldr E,[C,OBJ_KIND]
  tbnz E,ATTR_KIND_BIT,7f
  b 4b
51:
  cbz D,4b
  b 7f
6:
  ldp D,E,[D,PROP_VALUE]
  mov F,ACCESSOR+GLOBAL_ALIAS+MODULE_ALIAS
  tst E,F
  add F,JS_TAG,ArrayHole
  ccmp D,F,4,EQ
  eq 7f
  mov A,D
62:
  ldp x30,B,[sp],32
  cmp A,A
  ret
71:
  mov T,C
  b 72f
7:
  mov T,0
72:
  ldr A,[sp,16]
  ldp x30,B,[sp],32
8:
  cmp S,0
9:
  ret
#endif

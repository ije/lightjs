Lobject_methods:
  entry
  cmp F,0
  eq Lthrow_to_object
  mov R,C
  ld(A,D,-16)
  cmp R,ObjectFromEntries
  eq Lfrom_entries
  keep(D,F)
  invoke(Lto_object)
  take(D,F)
  cmp R,ObjectAssign
  ne 2f
1:
  minus(F,1)
  cmp F,0
  eq 3f
  minus(D,16)
  keep(D,F)
  mov B,A
  ld(A,D,-16)
  mov C,R
  imm(D,0)
  invoke(Lcopy_own)
  take(D,F)
  jump 1b
2:
  cmp R,ObjectDescriptors
  eq 6f
  // Read the fields in place unless index keys need sorting.
  imm(C,ObjTag)
  xorq(C,A)
  mov D,C
  minus(D,S)
  cmp D,SCRIPT_SIZE
  hs 6f
  invoke(Lfield_rows)
  cmp D,0
  eq 6f
  mov H,E
1:
  ld(T,H,0)
  if_hidden T,B,wb,6f
  byte(b,T,0)
  minus(B,48)
  cmp B,9
  ls 6f
  plus(H,G)
  cmp H,D
  lo 1b
  minus(D,E)
  keep(E,F)
  shrq(D,3)
  cmp G,8
  eq 1f
  shrq(D,1)
1:
  keep(D,G)
  mov A,D
  invoke(Larray_new)
  take(D,G)
  take(E,F)
  mov B,A
  untag B
  ld(B,B,ARR_ELEMENTS)
1:
  ld(H,F,0)
  cmp R,ObjectValues
  eq 5f
  record_cell C,ARR_HEADER+16
  st(H,C,ARR_HEADER+8)
  ld(H,E,0)
  imm(T,StrTag)
  bits(H,T)
  st(H,C,ARR_HEADER)
  imm(H,2)
  st(H,C,ARR_LENGTH)
  st(H,C,ARR_CAPACITY)
  imm(H,0)
  st(H,C,ARR_BACKING)
  mov H,C
  plus(H,ARR_HEADER)
  st(H,C,ARR_ELEMENTS)
  tag_array H,C
5:
  st(H,B,0)
  plus(B,8)
  plus(E,G)
  plus(F,G)
  minus(D,1)
  jnz(D,1b)
  leave
6:
  keep(A,R)
  cmp R,ObjectDescriptors
  ne 2f
  invoke(Lnew_object)
  jump 4f
2:
  imm(C,91)
  invoke(Lunary)
4:
  mov B,A
  take(A,C)
  imm(D,0)
  invoke(Lcopy_own)
3:
  leave

// In: A = value
// Out: A = object; undefined and null throw
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lto_object:
  imm(B,ArrTag)
  cmp A,B
  hs 1f
  entry
  invoke(Lcallable)
  eq 2f
  imm(C,Box)
  invoke(Lunary)
2:
  leave
1:
  ret

// The names of a layout never change, so they need no snapshot. Object.assign
// can call setters, which must see index keys first.
// In: A = tagged source, R = frame of Lcopy_own
// Out: B = first name or 0, D = end of the names
// Clobbers: C, E, F and flags
// Preserves: A, G, H, T, P, K, J, S, R
Lcopy_layout_keys:
  imm(B,0)
  ld(E,R,32)
  jz(E,9f)
  ld(C,R,24)
  jnz(C,9f)
  untag E
  ld(D,E,0)
#ifdef __aarch64__
  shape_keys E,D
#endif
  plus(E,8)
  plus(D,E)
#ifdef __aarch64__
  // Private names need a list without them.
  mov F,E
1:
  cmp F,D
  hs 11f
  ldr C,[F],8
  if_private_key C,C,wc,9f
  jump 1b
11:
#endif
  ld(C,R,16)
  cmp C,OwnSpread
  eq 2f
  cmp C,ObjectAssign
  ne 9f
  mov F,E
1:
  cmp F,D
  hs 2f
  ld(C,F,0)
  byte(c,C,0)
  minus(C,48)
  cmp C,10
  lo 9f
  plus(F,8)
  jump 1b
2:
  mov B,E
9:
  ret

#ifdef __aarch64__
// A field of a record adds a name like a named store.
// In: B = tagged name, R = frame of Lcopy_own. Clobbers: D
Lcopy_name:
  ldr D,[R,32]
  cbz D,1f
  and D,B,0xffffffffffff
  str D,[S,NAMED_STORE]
1:
  ret
#endif

// Snapshot keys, then check enumerability immediately before each Get.
// D is the exclusion set for a rest binding, or zero. While a shaped
// source keeps its layout, each own key reads its slot directly.
Lcopy_own:
  entry
  imm(E,0)
  keep(E,E)
  keep(C,D)
  keep(A,B)
  mov R,SP
  imm(B,Tag)
  minus(B,A)
  plus(B,1)
  cmp B,1
  ls 9f
  invoke(Lto_object)
  st(A,R,0)
  mov C,A
  shrq(C,48)
  imm(D,0xfffd)
  cmp C,D
  ne 1f
  mov C,A
  untag C
  ld(D,C,OBJ_KIND)
  mov E,D
  shrq(E,48)
  compare_shape E
  ne 1f
  object_slots F,C,11f
  jump 1f
11:
  st(D,R,32)
#ifdef __aarch64__
  bl Lmerge_fields
  eq 9f
#endif
  // Spreading into a fresh literal copies the layout and its values.
  cmp E,SHAPE_KIND
  ne 1f
  ld(E,R,16)
  cmp E,OwnSpread
  ne 1f
  ld(E,R,8)
  untag E
  ld(F,E,OBJ_HEAD)
  ld(G,E,OBJ_KIND)
#ifdef __aarch64__
  // An empty object can hold a layout hint for its first field.
  lsr H,G,48
  cmp H,SHAPE_KIND+1
  csel G,xzr,G,EQ
#endif
  bits(F,G)
  ld(G,E,NONEXT)
  bits(F,G)
  ld(G,R,24)
  bits(F,G)
  cmp F,0
  ne 1f
  ld(F,E,PROTO)
  root_proto G,H
  cmp F,G
  ne 1f
  plain_layout D,C,E
  mov E,D
  untag E
  ld(B,E,0)
  jz(B,9f)
#ifdef __aarch64__
  mov F,B
21:
  ldr H,[E,F]
  if_private_key H,G,wg,1f
  subs F,F,8
  ne 21b
#endif
  mov H,B
#ifdef __aarch64__
  // A transition layout promises its root's capacity.
  ldr F,[S,SHAPE_BASE]
  sub F,E,F
  cmp F,0x1000000-4096
  hs 2f
  ldr F,[E,-24]
  ldr B,[F,-16]
2:
#else
  cmp E,[S+SHAPE_BASE]
  jb 2f
  cmp E,[S+SHAPE_NEXT]
  jae 2f
  mov B,[E-24]
2:
#endif
  plus(B,OBJ_HEADER)
  keep(C,D)
  keep(H,H)
  invoke(Lallocate_object)
  take(H,F)
  take(E,D)
  st(D,C,OBJ_KIND)
2:
  minus(H,8)
  ld(F,E,OBJ_HEADER)
  st(F,C,OBJ_HEADER)
  plus(E,8)
  plus(C,8)
  cmp H,0
  ne 2b
  st(A,R,8)
  jump 9f
1:
  invoke(Lcopy_layout_keys)
  jnz(B,1f)
  imm(C,DefineMany)
  invoke(Lunary)
  untag A
  ld(B,A,ARR_ELEMENTS)
  ld(D,A,ARR_LENGTH)
  shlq(D,3)
  plus(D,B)
1:
  st(B,R,40)
1:
  cmp B,D
  eq 9f
  ld(A,B,0)
  // The names of a layout have no tag.
  mov C,A
  shrq(C,48)
  jnz(C,11f)
  if_symbol_key A,C,wc,12f
  imm(C,StrTag)
  bits(A,C)
  jump 11f
12:
  ld(A,A,-SYMBOL_TEXT)
11:
  plus(B,8)
  keep(B,D)
  keep(A,A)
  ld(C,R,24)
  cmp C,0
  eq 2f
  mov B,A
  invoke(Lfind_own)
  cmp D,0
  ne 8f
2:
  ld(C,R,16)
  ld(B,R,0)
  ld(A,SP,0)
  cmp C,ObjectDescriptors
  ne 3f
  imm(C,Descriptor)
  invoke(Lbinary)
  imm(B,Tag)
  cmp A,B
  eq 8f
  jump 6f
3:
  cmp C,ObjectValues
  eq 4f
  cmp C,ObjectEntries
  ne 5f
4:
  imm(D,StrTag)
  cmp A,D
  lo 8f
5:
  ld(E,R,32)
  cmp E,0
  eq 5f
  untag B
  ld(F,B,OBJ_KIND)
  cmp F,E
  ne 5f
  ld(D,SP,16)
  ld(H,R,40)
  minus(D,H)
  minus(D,8)
  untag E
  ld(H,E,0)
#ifdef __aarch64__
  shape_keys E,H
#endif
  cmp D,H
  hs 5f
  plus(E,D)
  ld(E,E,8)
  mov H,A
  untag H
  if_symbol_key E,G,wg,31f
  jump 32f
31:
  ld(E,E,-SYMBOL_TEXT)
  mov H,A
32:
  cmp E,H
  ne 5f
  plus(B,32)
#ifdef __aarch64__
  lsr F,F,48
  cmp F,OUTLINE_KIND
  ne 4f
  ldr B,[B]
4:
#endif
  plus(B,D)
  ld(A,B,0)
  jump 4f
5:
  ld(B,R,0)
  imm(C,ENUMERABLE)
  invoke(Lattr_read)
  cmp D,0
  negv 8f
  ne 4f
  ld(A,SP,0)
  ld(B,R,0)
  imm(C,Enumerable)
  invoke(Lbinary)
  tagged B,3
  cmp A,B
  ne 8f
  ld(A,SP,0)
  ld(B,R,0)
  imm(C,At)
  invoke(Lbinary)
4:
  ld(C,R,16)
  cmp C,ObjectAssign
  eq 7f
  cmp C,OwnSpread
  eq 6f
  cmp C,ObjectEntries
  ne 5f
  keep(A,A)
  mov B,SP
  imm(A,2)
  imm(C,ArrayOf)
  invoke(Lunary)
  plus(SP,16)
5:
  ld(B,R,8)
  imm(C,91)
  invoke(Lbinary)
  jump 8f
6:
  ld(B,SP,0)
  ld(C,R,8)
#ifdef __aarch64__
  bl Lcopy_name
#endif
  invoke(Lput_data)
#ifdef __aarch64__
  str xzr,[S,NAMED_STORE]
#endif
  jump 8f
7:
  ld(B,SP,0)
  ld(C,R,8)
#ifdef __aarch64__
  bl Lcopy_name
#endif
  invoke(Lset_index_value)
#ifdef __aarch64__
  str xzr,[S,NAMED_STORE]
#endif
  cmp D,-1
  eq Lthrow_assign
8:
  plus(SP,16)
  take(B,D)
  jump 1b
9:
  ld(A,R,8)
  plus(SP,48)
  leave

Lfrom_entries:
  imm(E,0)
  keep(E,E)
  keep(A,E)
  keep(E,E)
  mov R,SP
  invoke(Lnew_fields)
  st(A,R,32)
  mov B,R
  invoke(Literation_open)
1:
  mov B,R
  invoke(Literation_next)
  cmp B,0
  eq 2f
  st(A,R,40)
  addr(A,Literation_throw)
  protect
  ld(B,R,40)
  imm(A,ArrTag)
  cmp B,A
  hs 3f
  mov A,B
  invoke(Lcallable)
  ne Lthrow_pair
3:
  imm(A,0)
  imm(C,At)
  invoke(Lbinary)
  keep(A,A)
  imm(A,1)
  invoke(Llength_number_value)
  ld(B,R,40)
  imm(C,At)
  invoke(Lbinary)
  take(B,C)
  ld(C,R,32)
  invoke(Lput_data)
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  jump 1b
2:
  ld(A,R,32)
  plus(SP,48)
  leave

#include "array_properties.inc"

Lcreate_data_property:
  entry
  if_proxy C,D,E,4f
  imm(D,ErrorTag)
  cmp C,D
  hs 1f
  imm(D,ArrTag)
  cmp C,D
  hs 5f
  invoke(Lnative_object)
  jump 1f
5:
  // Sealed elements reject the configurable property that this defines.
  mov D,C
  untag D
  ld(D,D,ARR_CAPACITY)
  mask(D,SEALED_FLAG)
  cmp D,0
  ne 1f
  keep(A,B)
  invoke(Larray_own)
  mov D,A
  take(A,B)
  imm(E,ArrTag)
  bits(C,E)
  cmp D,0
  eq 1f
  invoke(Lset_index_value)
  cmp D,-1
  eq Lreturn_false
  jump Lreturn_true
1:
  imm(D,ObjTag)
  cmp C,D
  lo 1f
  maybe_index B,1f
  keep(B,C)
  untag C
  sealed_object D,C
  ne 2f
  invoke(Larray_index)
  cmp D,0
  negv 2f
  invoke(Lslots_put)
  jnz(D,2f)
  plus(SP,16)
  jump Lreturn_true
2:
  take(B,C)
1:
  imm(D,WRITABLE+ENUMERABLE+CONFIG)
  imm(E,HAS_VALUE+WRITABLE+ENUMERABLE+CONFIG)
  keep(D,E)
  imm(E,Tag)
  keep(A,E)
  mov A,SP
  imm(D,ErrorTag)
  cmp C,D
  hs 2f
  invoke(Lapply_array_descriptor)
  jump 3f
2:
  invoke(Lfind_own)
  invoke(Lapply_descriptor)
3:
  plus(SP,DESC_SIZE)
  leave
4:
  keep(B,C)
  mov E,A
  imm(F,WRITABLE+ENUMERABLE+CONFIG)
  imm(D,Tag)
  invoke(Ldata_descriptor)
  mov E,A
  drop_proto E,C,D
  take(B,A)
  imm(C,RefDefine)
  invoke(Lproxy_call)
  leave
Ldata_descriptor:
  entry
  jump Ldescribe_fields

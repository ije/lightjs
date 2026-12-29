.macro inline_size obj,size,miss
  ld(\size,\obj,OBJ_KIND)
  minus(\size,INLINE_BASE)
  cmp \size,INLINE_BYTES
  hi \miss
.endm

.macro shape_access key,op
  mov F,E
  shrq(F,48)
#ifdef __aarch64__
  cmp F,OUTLINE_KIND
  ne 984f
  ldr D,[D,OBJ_HEADER]
  b 985f
984:
#endif
  cmp F,SHAPE_KIND
  ne 981f
  plus(D,OBJ_HEADER)
985:
  imm(F,StrTag)
  xorq(F,\key)
  untag E
  ld(G,E,0)
#ifdef __aarch64__
  cmp G,MAX_SHAPE_FIELDS*8
  ls 982f
  shape_probe E,G,F,980f
  add D,D,x16
  sub D,D,8
  b 983f
982:
#endif
  plus(G,E)
982:
  plus(E,8)
  ld(H,E,0)
  cmp H,F
  eq 983f
  plus(D,8)
  cmp E,G
  lo 982b
980:
  // A key made at run time can differ from the layout's own pointer.
  imm(F,StrTag)
  xorq(F,\key)
  mov G,F
  shrq(G,47)
  cmp G,0
  ne 981f
  keep(A,B)
  keep(C,C)
.ifc \op,read
  mov C,B
.endif
  untag C
  mov B,F
  invoke(Lshape_slot)
  take(C,E)
  take(A,B)
  cmp D,0
.ifc \op,read
  ne 983f
#ifdef __aarch64__
  // The slow path caches inherited reads of compiled names.
  and F,\key,0xffffffffffff
  permanent_name F,G
  lo 981f
#endif
  mov C,B
  untag C
  ld(C,C,PROTO)
  imm(D,ObjTag)
  cmp C,D
  lo 981f
  mov D,A
  mov A,B
  mov B,D
  invoke(Llookup_receiver)
  leave
.else
  eq 981f
.endif
983:
.ifc \op,read
  ld(A,D,0)
.else
  st(A,D,0)
#ifdef __aarch64__
  bl Lfact_slot
#endif
.endif
  leave
981:
.endm

// D points to a local object with E bytes of inline data.
.macro inline_access key,op
  imm(F,StrTag)
  xorq(F,\key)
  mov G,F
  shrq(G,47)
  cmp G,0
  ne 981f
  // Most literal and dot keys share a pointer. Compare text on a miss.
  plus(D,OBJ_HEADER)
  plus(E,D)
  mov G,D
982:
  cmp D,E
  eq 983f
  ld(H,D,0)
  cmp H,F
  eq 984f
  plus(D,16)
  jump 982b
983:
  keep(B,C)
  mov D,G
  mov B,F
  invoke(Linline_pairs)
  take(B,C)
  cmp D,E
  eq 981f
984:
.ifc \op,read
  ld(A,D,8)
.else
  st(A,D,8)
.endif
  leave
981:
.endm

// The property read of Lbinary.
// In: A = key, B = receiver
// Out: A = value
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S
// Frame: branch here with an entry frame open. The exit restores R.
Lget_keyed:
#ifdef __aarch64__
  tbz A,63,7f
  ldr D,[S,HEAP_START]
  and C,A,0xffffffffffff
  cmp C,D
  hs Lget_text
  member_load 71f
  leave
71:
  // A name of compiled code. Ask the shared tables about layouts.
  mov C,StrTag
  eor C,C,A
  lsr D,C,47
  cbnz D,7f
  eor E,B,OBJECT_TAG
  sub D,E,S
  cmp D,SCRIPT_SIZE
  hs 7f
  ldr D,[E,NONEXT]
  tbz D,SLOTS_BIT,70f
  // The key can be an index in slots.
  ldrb wd,[C]
  sub D,D,48
  cmp D,9
  ls 7f
70:
  ldr D,[E,OBJ_KIND]
  lsr E,D,48
  compare_shape E
  ne 7f
  stp A,B,[sp,-16]!
  mov B,C
  bl Lshape_find
  ldr x2,[sp,8]
  cbz x3,72f
  and x2,x2,0xffffffffffff
  bl Linterp_field_offset
  eq 73f
  ldr x2,[x2,32]
73:
  ldr A,[x2,x3]
  add sp,sp,16
  leave
72:
  mov x0,x2
  ldr x1,[sp]
  and x1,x1,0xffffffffffff
  bl Linterp_inherited
  ne 74f
  add sp,sp,16
  leave
74:
  ldp A,B,[sp]
  bl 75f
  ldp x2,x1,[sp],16
  and x2,x2,0xffffffffffff
  bl Linterp_inherit_fill
  leave
75:
  entry
7:
#endif
  rope_test A,C
  ne Lindex_flat
  invoke(Lflatten)
Lindex_flat:
  ld(C,S,READ_OWNER)
  cmp B,C
  ne 1f
  cmp C,0
  eq 1f
  ld(C,S,READ_KEY)
  cmp A,C
  ne 1f
  ld(F,S,READ_PROTO)
  cmp F,0
  eq 2f
  mov C,B
  untag C
  ld(D,C,OBJ_HEAD)
  cmp D,0
  ne 1f
  ld(D,C,PROTO)
  cmp D,F
  ne 1f
2:
  ld(D,S,READ_SLOT)
  ld(E,D,PROP_FLAGS)
  cmp F,0
  ne 3f
  cmp E,WRITABLE+ENUMERABLE+CONFIG
  ne 1f
  jump 4f
3:
  cmp E,WRITABLE+CONFIG
  ne 1f
4:
  ld(A,D,PROP_VALUE)
  tagged E,ArrayHole
  cmp A,E
  eq Lthrow_uninitialized_property
  leave
1:
  addr(D,Llength_name)
  imm(E,StrTag)
  bits(D,E)
  cmp A,D
  ne 1f
  mov D,B
  minus(D,E)
  imm(E,0x2000000000000)
  cmp D,E
  hs 1f
  mov A,B
  jump Lget_length
1:
  imm(D,ArrTag)
  xorq(D,B)
  mov E,D
  minus(E,S)
  cmp E,SCRIPT_SIZE
  lo Lindex_array
  imm(D,ObjTag)
  xorq(D,B)
  mov E,D
  minus(E,S)
  cmp E,SCRIPT_SIZE
  hs Lindex_slow
  ld(E,D,OBJ_KIND)
  cmp E,Arguments
  eq Lindex_arguments
  object_slots F,D,1f
  maybe_index A,2f
  jump Lindex_slots
2:
  ld(E,D,OBJ_KIND)
1:
  cmp E,TypedMarker
  ne 2f
  imm(F,Tag)
  cmp A,F
  lo Ltyped_number
  jump 1f
2:
  imm(F,Tag)
  cmp A,F
  lo Lindex_listed
  shape_access A,read
  minus(E,INLINE_BASE)
  cmp E,INLINE_BYTES
  hi 1f
  inline_access A,read
1:
Lindex_slow:
  if_private A,C,Lprivate_read
  if_proxy B,C,D,Lproxy_index
  imm(C,Tag)
  mov D,B
  minus(D,C)
  cmp D,1
  ls Lthrow_read
  cmp D,HostLast+1
  hs 8f
  keep(A,B)
  mov A,B
  invoke(Lcallable)
  take(A,B)
  eq Lget_property
8:
  imm(C,FnTag)
  cmp B,C
  hs Lget_property
  imm(C,ObjTag)
  cmp B,C
  hs Lget_property
  imm(C,ArrTag)
  cmp B,C
  hs Lindex_array_slow
  imm(C,StrTag)
  cmp B,C
  hs Lstring_index
  keep(B,A)
  mov A,B
  invoke(Lprimitive_proto)
  mov C,A
  take(A,B)
  invoke(Llookup_receiver)
  leave
// Read an index of an object from its slots.
// A = key that can be an index, B = receiver, D = raw object with slots
Lindex_slots:
  keep(A,B)
  mov B,A
  mov C,D
  invoke(Larray_index)
  cmp D,0
  negv 2f
Lindex_slot_at:
  invoke(Lslots_find)
  jz(D,Lindex_absent)
  ld(A,D,0)
  plus(SP,16)
  leave
2:
  take(A,B)
  jump Lindex_slow
// The object C does not have the index. Its key and tag are on the stack.
Lindex_absent:
  invoke(Lslots_bare)
  ne 1f
  plus(SP,16)
  jump Lreturn_undefined
1:
  // A prototype can have it.
  ld(C,C,PROTO)
  take(B,A)
  invoke(Llookup_receiver)
  leave

// A number as the key of an object without slots. D = raw object, B = receiver
Lindex_listed:
  keep(A,B)
  mov B,A
  mov C,D
  invoke(Larray_index)
  cmp D,0
  negv 9f
  invoke(Lslots_plain)
  ne 9f
  mov R,D
  ld(E,C,OBJ_KIND)
  jz(E,2f)
  ld(F,S,SLOTS_BARE)
  cmp E,F
  eq Lindex_absent
  mov G,E
  shrq(G,48)
  cmp G,SHAPE_KIND+1
  eq 4f
  jz(G,1f)
  keep(E,E)
  mov E,C
  invoke(Lslots_free)
  take(E,F)
  ne 1f
  st(E,S,SLOTS_BARE)
  jump Lindex_absent
1:
  // The layout of a literal has indexes.
  invoke(Lslots_expand_layout)
  jump 3f
2:
  // Move the indexes of a list to slots before the first lookup makes a
  // property index for it. A short list needs neither.
  property_index E,C,21f
  jump 4f
21:
  mov E,C
#ifdef __aarch64__
  mov F,DICTIONARY_LIST
#else
  imm(F,31)
#endif
22:
  ld(E,E,PROP_NEXT)
  jz(E,4f)
  minus(F,1)
  jnz(F,22b)
3:
  imm(D,-1)
  invoke(Lslots_gather)
  mov D,R
  object_slots E,C,4f
  jump Lindex_slot_at
4:
  mov D,R
  invoke(Lslots_listed)
  jz(D,Lindex_absent)
  ld(E,D,PROP_FLAGS)
  mask(E,-(WRITABLE+ENUMERABLE+CONFIG)-1)
  jnz(E,9f)
  ld(A,D,PROP_VALUE)
  plus(SP,16)
  leave
9:
  take(A,B)
  jump Lindex_slow

#ifdef __aarch64__
// A name made at run time. No cache holds it. Index a long list once, then
// use the general path for anything that Ltext_get cannot read.
Lget_text:
  asr C,A,47
  cmn C,CELL_SIGN
  ne 1f
  bl Lsymbol_get
  ne 7b
  leave
1:
  bl Ltext_get
  eq 2f
  cbz T,7b
  invoke(Lflatten)
  mov R,B
  and B,A,0xffffffffffff
  mov C,T
  bl Lscan_index
  mov B,R
  mov R,At
  bl Ltext_get
  ne 7b
2:
  leave

// Read a mapped parameter through its slot, including after a parameter
// write. Only the descriptors that Larguments_expand makes use the static
// keys. Script names have their own text.
Lindex_arguments:
  ldp G,H,[D,ARG_FRAME]
  cbz G,4f
  cmp A,JS_TAG
  hs Largument_name
  fmov d0,A
#ifdef __ARM_FEATURE_JCVT
  fjcvtzs we,d0
  ccmp E,H,2,EQ
  hs 3f
#else
  fcvtzu we,d0
  cmp E,H
  hs 3f
  ucvtf d1,we
  fcmp d0,d1
  ne 3f
#endif
Largument_read:
  ldr F,[D,ARG_MAPPED]
  add D,D,ARG_VALUES
  add G,G,FIRST_SLOT
  cmp E,F
  csel D,G,D,LO
  ldr A,[D,E,lsl 3]
  leave
4:
  adr E,Llength_name
  mov F,StrTag
  orr F,F,E
  cmp A,F
  eq 1f
  fmov d0,A
  fcvtzu wf,d0
  cmp F,10
  hs 3f
  ucvtf d1,wf
  fcmp d0,d1
  ne 3f
  adr E,Largument_keys
  add E,E,F,lsl 1
1:
  ldr D,[D,PROP_NEXT]
  cbz D,3f
  ldr F,[D,PROP_KEY]
  cmp F,E
  ne 1b
  ldp E,F,[D,PROP_VALUE]
  tbnz F,0,3f
  tbz F,7,2f
  ldr E,[D,PROP_ALIAS]
  ldr E,[E]
2:
  mov A,E
  leave
3:
  b Lindex_slow
#else
Lindex_arguments:
  ld(G,D,ARG_FRAME)
  jz(G,Lindex_slow)
  ld(H,D,ARG_COUNT)
  mov E,Tag
  cmp A,E
  jae Largument_name
  movq xmm0,A
  cvttsd2si E,xmm0
  cmp E,H
  jae Lindex_slow
  cvtsi2sd xmm1,E
  ucomisd xmm0,xmm1
  jne Lindex_slow
  jp Lindex_slow
Largument_read:
  cmp E,[D+ARG_MAPPED]
  jae 6f
  mov A,[G+E*8+FIRST_SLOT]
  leave
6:
  mov A,[D+E*8+ARG_VALUES]
  leave
#endif
// The key is not a number. Most often it is the length.
Largument_name:
  imm(E,StrTag)
  cmp A,E
  lo Lindex_slow
  imm(E,ArrTag)
  cmp A,E
  hs Lindex_slow
  keep(B,D)
  mov B,A
  invoke(Larray_index)
  mov E,D
  take(B,D)
  cmp E,-1
  eq Lindex_slow
  ld(G,D,ARG_FRAME)
  ld(H,D,ARG_COUNT)
  cmp E,-2
  eq 1f
  cmp E,H
  lo Largument_read
  jump Lindex_slow
1:
  mov A,H
  invoke(Llength_number_value)
  leave
Lindex_array:
  imm(C,Tag)
  cmp A,C
  lo Larray_number
  ld(C,S,READ_OWNER)
  imm(E,ArrTag)
  cmp C,E
  ne 1f
  ld(C,S,READ_KEY)
  cmp A,C
  ne 1f
  ld(C,D,ARR_BACKING)
  cmp C,0
  ne 1f
  ld(D,S,READ_SLOT)
  ld(E,D,PROP_FLAGS)
  cmp E,WRITABLE+CONFIG
  ne 1f
  ld(A,D,PROP_VALUE)
  leave
1:
  if_private A,C,Lprivate_read
Lindex_array_slow:
  mov C,B
  mov B,A
  invoke(Larray_own)
  cmp A,0
  ne 3f
Lindex_missing:
  tag_array A,C
  ld(D,C,ARR_BACKING)
  cmp D,0
  eq 5f
  mov C,D
  invoke(Llookup_receiver)
  leave
5:
  mov D,C
  minus(D,S)
  cmp D,SCRIPT_SIZE
  lo 7f
  keep(A,B)
  invoke(Lrealm_array_proto)
  mov C,A
  take(A,B)
  invoke(Llookup_receiver)
  leave
7:
  imm(C,ArrayProto)
  jump Lbuiltin_get
3:
  mov A,E
  cmp D,0
  eq Llength_number
  leave
Lmessage_key: .asciz "message"
.p2align 2

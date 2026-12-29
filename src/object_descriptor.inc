.macro descriptor_field key
  mov C,R
  string_key \key
  invoke(Lput_property)
.endm
.macro descriptor_bool key,flag
  ld(E,SP,8)
  mask(E,\flag)
  tagged A,2
  cmp E,0
  eq 981f
  plus(A,1)
981:
  descriptor_field \key
.endm

#define DESCRIBED_FIELDS 4
#define WRITABLE_SHIFT 1
#define ENUMERABLE_SHIFT 2
#define CONFIG_SHIFT 3
// Out: \dst = the boolean of an attribute. In: F = PROP_FLAGS. Clobbers: flags
.macro described_flag dst,shift
  mov \dst,F
  shrq(\dst,\shift)
  mask(\dst,1)
  plus(\dst,2)
  imm(G,Tag)
  plus(\dst,G)
.endm
// Fill a field of the new descriptor C. Clobbers: x64 G
.macro described_field index,value,key
#ifdef __aarch64__
  str \value,[C,OBJ_HEADER+\index*8]
#else
  addr(G,\key)
  mov [C+OBJ_HEADER+\index*16],G
  mov [C+OBJ_HEADER+\index*16+8],\value
#endif
.endm
#ifdef __aarch64__
.macro described_cache dst
  add \dst,S,CACHE_PAGE
  add \dst,\dst,DESCRIBED_CACHE-CACHE_PAGE
.endm
.macro described_layout cell,first,second
  bl Lnew_fields
  keep(A,A)
.irp key,\first,\second,Lenumerable_key,Lconfig_key
  string_key \key
  mov A,Tag
  ldr C,[SP]
  bl Lput_data
.endr
  take(C,A)
  untag C
  ldr D,[C,OBJ_KIND]
  lsr E,D,48
  cmp E,SHAPE_KIND
  cset E,NE
  csel D,D,E,EQ
  str D,[R,\cell]
.endm
#endif

Lmake_descriptor:
  cmp D,0
  eq Lreturn_undefined
  ld(F,D,PROP_FLAGS)
  ld(E,D,PROP_VALUE)
  mov B,D
  minus(B,S)
  cmp B,SCRIPT_SIZE
  lo 1f
  keep(D,F)
  mov B,D
  mov A,E
  invoke(Lrealm_value)
  take(D,F)
  mov E,A
  mov B,F
  mask(B,ACCESSOR)
  cmp B,0
  eq 1f
  keep(E,F)
  mov B,D
  ld(A,D,PROP_SETTER)
  invoke(Lrealm_value)
  take(E,F)
  mov D,A
  jump Ldescribe_fields
1:
  ld(D,D,PROP_SETTER)

// Make the object that describes a property.
// In: E = value or getter, D = setter, F = PROP_FLAGS, open entry frame
Ldescribe_fields:
  keep(D,F)
  keep(E,F)
#ifdef __aarch64__
Ldescribe_cached:
  described_cache D
  ldp D,E,[D]
  tst F,ACCESSOR
  csel D,D,E,EQ
  cmp D,1
  lo Ldescribe_learn
  eq Ldescribe_listed
  mov R,D
  bl Lnew_fields
  str R,[C,OBJ_KIND]
#else
  mov B,OBJ_HEADER+DESCRIBED_FIELDS*16
  call Lallocate_object
  mov qword ptr [C+OBJ_KIND],INLINE_BASE+DESCRIBED_FIELDS*16
#endif
  take(E,F)
  take(D,G)
  mov G,F
  mask(G,ACCESSOR)
  jnz(G,1f)
  described_flag D,WRITABLE_SHIFT
  described_field 0,E,Ldata_key
  described_field 1,D,Lwritable_key
  jump 2f
1:
  described_field 0,E,Lget_key
  described_field 1,D,Lset_key
2:
  described_flag D,ENUMERABLE_SHIFT
  described_field 2,D,Lenumerable_key
  described_flag D,CONFIG_SHIFT
  described_field 3,D,Lconfig_key
  leave

#ifdef __aarch64__
// Without a layout descriptors have property lists.
Ldescribe_listed:
  bl Lnew_object
  mov R,A
  take(A,E)
  tbnz E,0,1f
  descriptor_field Ldata_key
  descriptor_bool Lwritable_key,WRITABLE
  b 2f
1:
  descriptor_field Lget_key
  ldr A,[SP]
  descriptor_field Lset_key
2:
  descriptor_bool Lenumerable_key,ENUMERABLE
  descriptor_bool Lconfig_key,CONFIG
  add SP,SP,16
  mov A,R
  leave

// Find the layouts of descriptors with a first object of each. They are in the
// tree of ordinary objects, which stays. The fields are undefined, so there are
// no facts about their values.
Ldescribe_learn:
  described_cache R
  described_layout DESCRIBED_KIND,Ldata_key,Lwritable_key
  described_layout DESCRIBED_PAIR,Lget_key,Lset_key
  ldr F,[SP,8]
  b Ldescribe_cached
#endif

// Pending descriptor from Lread_descriptor, before Lapply_descriptor
// merges it with the stored PROP_* fields. Presence is separate from
// the flag values so a missing attribute differs from explicit false.
#define DESC_VALUE    0  // value or getter
#define DESC_SETTER   8
#define DESC_FLAGS   16
#define DESC_PRESENT 24
#define DESC_SIZE    32

// Read them in specification order before changing the target object.
#define HAS_VALUE 16
#define HAS_GET 32
#define HAS_SET 64
.macro read_field key,flag
  string_key \key
  invoke(Ldescriptor_lookup)
  cmp D,0
  eq 983f
  ld(C,SP,DESC_PRESENT)
  bits(C,\flag)
  st(C,SP,DESC_PRESENT)
.if \flag == HAS_VALUE
  st(A,SP,DESC_VALUE)
.elseif \flag >= HAS_GET
  imm(C,Tag)
  cmp A,C
  eq 981f
  invoke(Lcallable)
.if \flag == HAS_GET
  ne Lthrow_getter_type
.else
  ne Lthrow_setter_type
.endif
981:
.if \flag == HAS_GET
  st(A,SP,DESC_VALUE)
.else
  st(A,SP,DESC_SETTER)
.endif
.else
  invoke(Lis_truthy)
  cmp A,0
  eq 983f
  ld(C,SP,DESC_FLAGS)
  bits(C,\flag)
  st(C,SP,DESC_FLAGS)
.endif
983:
.endm

// HasProperty, then Get. Only a proxy on the chain can observe both.
Ldescriptor_lookup:
  entry
  // An own field is read without giving up the layout of the object.
  mov C,R
  untag C
  tag_object D,C
  cmp D,R
  ne 4f
  mov F,C
  minus(F,S)
  cmp F,SCRIPT_SIZE
  hs 4f
  ld(D,C,OBJ_KIND)
  mov F,D
  shrq(F,48)
  compare_shape F
  ne 4f
  untag B
  invoke(Lshape_slot)
  jz(D,5f)
  ld(A,D,0)
  tagged F,ArrayHole
  cmp A,F
  eq 4f
  leave
5:
  invoke(Lfind_inherited)
  jump Ldescriptor_found
4:
  imm(F,StrTag)
  bits(B,F)
  mov C,R
  mov E,R
  if_proxy C,D,F,2f
  imm(D,ArrTag)
  cmp C,D
  lo 1f
  imm(D,ErrorTag)
  cmp C,D
  hs 1f
  invoke(Larray_backing)
1:
  invoke(Lfind_property)
Ldescriptor_found:
  imm(F,ObjTag)
  cmp E,F
  lo Llookup_result
2:
  keep(B,E)
  mov A,E
  imm(C,InOp)
  invoke(Lbinary)
  take(B,E)
  tagged D,2
  cmp A,D
  imm(D,0)
  eq 3f
  jump Lproxy_get_chain
3:
  leave

// A = descriptor object. Return value or getter in A, setter in B,
// flags in C and the presence mask in D. Clobbers E..H and T.
Lread_descriptor:
  entry
  imm(D,ArrTag)
  cmp A,D
  hs 1f
  invoke(Lcallable)
  ne Lthrow_descriptor
1:
  mov R,A
  imm(B,0)
  imm(A,Tag)
  keep(B,B)
  keep(A,A)
  read_field Lenumerable_key,ENUMERABLE
  read_field Lconfig_key,CONFIG
  read_field Ldata_key,HAS_VALUE
  read_field Lwritable_key,WRITABLE
  read_field Lget_key,HAS_GET
  read_field Lset_key,HAS_SET
  take(A,B)
  take(C,D)
  mov E,D
  mask(E,HAS_GET+HAS_SET)
  cmp E,0
  eq 1f
  imm(E,HAS_VALUE+WRITABLE)
  mask(E,D)
  cmp E,0
  ne Lthrow_descriptor_mix
  bits(C,ACCESSOR)
1:
  leave

// FromPropertyDescriptor emits only fields present in the record.
.macro partial_field key,flag
  ld(E,R,DESC_PRESENT)
  mask(E,\flag)
  cmp E,0
  eq 982f
.if \flag == HAS_SET
  ld(A,R,DESC_SETTER)
.elseif \flag >= HAS_VALUE
  ld(A,R,DESC_VALUE)
.else
  ld(E,R,DESC_FLAGS)
  mask(E,\flag)
  tagged A,2
  cmp E,0
  eq 981f
  plus(A,1)
981:
.endif
  addr(B,\key)
  invoke(Ladd_property)
982:
.endm

Lpartial_descriptor:
  entry
  mov R,A
  invoke(Lnew_object)
  partial_field Ldata_key,HAS_VALUE
  partial_field Lwritable_key,WRITABLE
  partial_field Lget_key,HAS_GET
  partial_field Lset_key,HAS_SET
  partial_field Lenumerable_key,ENUMERABLE
  partial_field Lconfig_key,CONFIG
  tag_object A,C
  leave

Ldefine_property:
  mov R,E
  mov C,E
Ldefine_object:
  if_proxy C,D,H,Lproxy_define
  imm(D,ArrTag)
  cmp C,D
  lo 1f
  imm(D,ErrorTag)
  cmp C,D
  hs 1f
  invoke(Larray_index)
  keep(B,C)
  invoke(Lread_descriptor)
  keep(C,D)
  keep(A,B)
  mov A,SP
  ld(B,SP,DESC_SIZE)
  ld(C,SP,DESC_SIZE+8)
  invoke(Lapply_array_descriptor)
  jump 2f
1:
  invoke(Lfind_own)
  keep(B,C)
  invoke(Lread_descriptor)
  keep(C,D)
  keep(A,B)
  mov A,SP
  ld(B,SP,DESC_SIZE)
  ld(C,SP,DESC_SIZE+8)
  invoke(Lapply_descriptor)
2:
  cmp R,RefDefine
  eq 1f
  tagged B,3
  cmp A,B
  ne Lthrow_define_failed
  mov A,R
1:
  plus(SP,DESC_SIZE+16)
  leave

// C is the untagged target, B is the normalized key, A points at the fields.
Lapply_descriptor:
  entry
  mov R,A
  invalidate_prototype C,B
  forget_exec C,D,E
  ld(D,C,OBJ_KIND)
  cmp D,TypedMarker
  ne 8f
  imm(D,Tag)
  cmp B,D
  hs 8f
  imm(D,StrTag)
  bits(B,D)
  invoke(Ltyped_index)
  untag B
  cmp D,0
  negv 8f
  ld(E,C,TYPED_COUNT)
  cmp D,E
  hs Lreturn_false
  ld(F,R,DESC_FLAGS)
  ld(G,R,DESC_PRESENT)
  mov H,G
  mask(H,HAS_GET+HAS_SET)
  cmp H,0
  ne Lreturn_false
  typed_immutable C,H
  eq 5f
  mov H,F
  xorq(H,ENUMERABLE)
  mask(H,G)
  mask(H,WRITABLE+ENUMERABLE+CONFIG)
  cmp H,0
  ne Lreturn_false
  mask(G,HAS_VALUE)
  cmp G,0
  eq Lreturn_true
  invoke(Ltyped_load)
  ld(A,R,DESC_VALUE)
  mov B,E
  imm(C,Is)
  invoke(Lbinary)
  leave
5:
  mov H,F
  xorq(H,G)
  mask(H,WRITABLE+ENUMERABLE+CONFIG)
  cmp H,0
  ne Lreturn_false
  mask(G,HAS_VALUE)
  cmp G,0
  eq Lreturn_true
  ld(A,R,DESC_VALUE)
  invoke(Ltyped_write)
  jump Lreturn_true
8:
#ifdef __aarch64__
  // Plain data extends or updates a layout.
  ldp F,G,[R,DESC_FLAGS]
  ldr H,[C,OBJ_KIND]
  ldr E,[C,NONEXT]
  lsr H,H,48
  fold_attributes H
  sub H,H,SHAPE_KIND
  cmp F,WRITABLE+ENUMERABLE+CONFIG
  mov T,HAS_VALUE+WRITABLE+ENUMERABLE+CONFIG
  ccmp G,T,0,EQ
  ccmp H,OUTLINE_KIND-SHAPE_KIND,2,EQ
  hi 8f
  tbnz E,0,8f
  ldr A,[R,DESC_VALUE]
  mov T,StrTag
  cmp B,JS_TAG
  orr T,B,T
  csel B,T,B,LO
  orr C,C,OBJECT_TAG
  bl Lput_data
  b Lreturn_true
8:
#endif
  invoke(Lscan_own)
  cmp D,0
  ne 1f
  sealed_object E,C
  ne Lreturn_false
  ld(A,R,DESC_VALUE)
  ld(E,R,DESC_FLAGS)
  ld(F,R,DESC_SETTER)
  invoke(Lattr_add)
  jnz(D,Lreturn_true)
  invoke(Ladd_property)
  // No cache can know the new property.
  ld(A,R,DESC_VALUE)
  ld(B,R,DESC_SETTER)
  ld(E,R,DESC_FLAGS)
  jump Ldescriptor_write
1:
  invoke(Lown_stack)
  ld(E,S,REALM_ROOT)
  imm(F,0)
  forget_clean E,F
  ld(E,D,PROP_FLAGS)
  ld(F,R,DESC_FLAGS)
  ld(G,R,DESC_PRESENT)
  mov H,E
  mask(H,MODULE_ALIAS)
  cmp H,0
  eq 8f
  mov H,F
  xorq(H,E)
  mask(H,G)
  mask(H,CONFIG+WRITABLE+ENUMERABLE)
  cmp H,0
  ne Lreturn_false
  mov H,G
  mask(H,HAS_GET+HAS_SET)
  cmp H,0
  ne Lreturn_false
  mask(G,HAS_VALUE)
  cmp G,0
  eq Lreturn_true
  ld(A,R,DESC_VALUE)
  ld(B,D,PROP_VALUE)
  imm(C,Is)
  invoke(Lbinary)
  leave
8:
  mov H,E
  mask(H,ARRAY_LENGTH_FLAG)
  jz(H,8f)
  mov H,G
  mask(H,HAS_VALUE)
  jnz(H,Ldefine_prototype_length)
8:
  mov H,E
  mask(H,CONFIG)
  cmp H,0
  ne 3f
  mov H,E
  xorq(H,F)
  mask(H,G)
  mask(H,CONFIG+ENUMERABLE)
  cmp H,0
  ne Lreturn_false
  mov H,E
  mask(H,ACCESSOR)
  cmp H,0
  eq 2f
  mov H,G
  mask(H,HAS_GET)
  cmp H,0
  eq 1f
  ld(A,R,DESC_VALUE)
  ld(B,D,PROP_VALUE)
  cmp A,B
  ne Lreturn_false
1:
  mov H,G
  mask(H,HAS_SET)
  cmp H,0
  eq 3f
  ld(A,R,DESC_SETTER)
  ld(B,D,PROP_SETTER)
  cmp A,B
  ne Lreturn_false
  jump 3f
2:
  mov H,E
  mask(H,WRITABLE)
  cmp H,0
  ne 3f
  mov H,F
  mask(H,WRITABLE)
  cmp H,0
  ne Lreturn_false
  mov H,G
  mask(H,HAS_VALUE)
  cmp H,0
  eq 3f
  keep(C,C)
  keep(D,E)
  ld(A,R,DESC_VALUE)
  ld(B,D,PROP_VALUE)
  imm(C,Is)
  invoke(Lbinary)
  take(D,E)
  take(C,B)
  tagged B,3
  cmp A,B
  ne Lreturn_false
  ld(F,R,DESC_FLAGS)
  ld(G,R,DESC_PRESENT)
3:
  imm(H,HAS_GET+HAS_SET+HAS_VALUE+WRITABLE)
  mask(H,G)
  cmp H,0
  eq 4f
  mov H,E
  xorq(H,F)
  mask(H,ACCESSOR)
  cmp H,0
  eq 4f
  mov H,E
  mask(H,CONFIG)
  cmp H,0
  eq Lreturn_false
  mask(E,CONFIG+ENUMERABLE)
  imm(H,Tag)
  st(H,D,PROP_VALUE)
  st(H,D,PROP_SETTER)
4:
  imm(H,-1)
  xorq(H,G)
  mask(E,H)
  mov H,G
  mask(H,HAS_VALUE+HAS_GET)
  cmp H,0
  ne 1f
  ld(A,D,PROP_VALUE)
  st(A,R,DESC_VALUE)
1:
  mask(G,HAS_SET)
  cmp G,0
  ne Ldescriptor_commit
  ld(A,D,PROP_SETTER)
  st(A,R,DESC_SETTER)
Ldescriptor_commit:
  ld(A,R,DESC_VALUE)
  ld(B,R,DESC_SETTER)
  ld(F,R,DESC_FLAGS)
  bits(E,F)
  // A cached initializer relies on the inherited data attributes.
  ld(T,D,PROP_FLAGS)
  cmp T,E
  eq 6f
  mov T,E
  invoke(Lforget_property)
  mov E,T
6:
  invalidate_iteration D,T
Ldescriptor_write:
  st(A,D,PROP_VALUE)
  st(B,D,PROP_SETTER)
  st(E,D,PROP_FLAGS)
  mov F,E
  mask(E,GLOBAL_ALIAS)
  cmp E,0
  eq Lreturn_true
  st(A,B,0)
  imm(E,ARGUMENT_ALIAS+WRITABLE)
  mask(E,F)
  cmp E,ARGUMENT_ALIAS
  ne Lreturn_true
  mask(F,-ARGUMENT_ALIAS-1)
  mask(F,-GLOBAL_ALIAS-1)
  st(F,D,PROP_FLAGS)
  imm(B,Tag)
  st(B,D,PROP_ALIAS)
  jump Lreturn_true

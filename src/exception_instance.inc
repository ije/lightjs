// Find the prototype property of a constructor whose @@hasInstance is the
// built-in one: neither it nor a function it inherits from has its own.
// In: A = any value
// Out: G = its writable or fixed prototype property, or zero
// Clobbers: C, D, E, F, H, T
// Preserves: A, B, P, K, J, S, R
Lordinary_constructor:
  entry
  keep(A,B)
  mov C,A
  imm(G,0)
1:
  imm(D,FnTag)
  cmp C,D
  hs 2f
  mov A,C
  invoke(Lcallable)
  ne 8f
  imm(D,StrTag)
  cmp C,D
  hs 8f
  mov R,G
  invoke(Lnative_object)
  mov G,R
  untag C
  jump 3f
2:
  xorq(C,D)
  mov D,C
  minus(D,S)
  cmp D,SCRIPT_SIZE
  hs 8f
  ld(D,C,8)
  mov E,D
  minus(E,S)
  cmp E,STRINGS
  lo 8f
  cmp E,SCRIPT_SIZE
  hs 8f
  ld(D,D,FLAGS)
  mask(D,BOUND)
  cmp D,0
  ne 8f
3:
  addr(E,Lproto_key)
  tagged F,IteratorSymbol+3
  ld(D,C,OBJ_HEAD)
  mov T,G
4:
  cmp D,0
  eq 6f
  ld(H,D,PROP_KEY)
  cmp H,F
  eq 8f
  cmp H,E
  ne 5f
  cmp T,0
  ne 5f
  mov G,D
5:
  ld(D,D,PROP_NEXT)
  jump 4b
6:
  cmp G,0
  eq 9f
  ld(C,C,PROTO)
  mov D,S
  plus(D,FUNCTION_PROTO)
  imm(E,ObjTag)
  bits(D,E)
  cmp C,D
  ne 1b
  jump 9f
8:
  imm(G,0)
9:
  take(A,B)
  leave

#ifdef __aarch64__
Linstance_cache:
  entry
  mov R,InstanceOf
  b 2f
#endif
Linstanceof:
#ifdef __aarch64__
  mov x9,0
2:
#endif
#ifdef __aarch64__
  keep(x9,x9)
  bl Lordinary_constructor
  take(x9,x10)
  cbz G,1f
  cbz x9,3f
  ldr E,[S,MEMBER_EPOCH]
  stp A,E,[x9]
  str G,[x9,16]
3:
#else
  invoke(Lordinary_constructor)
  cmp G,0
  eq 1f
#endif
  ld(G,G,16)
  imm(D,ObjTag)
  cmp G,D
  lo 1f
  imm(D,ArrTag)
  cmp B,D
  hs 2f
  tagged D,3
  cmp B,D
  ls Lreturn_false
  imm(D,StrTag)
  cmp B,D
  hs Lreturn_false
  jump 1f
2:
  mov A,B
  mov B,G
  invoke(Lhas_proto)
  cmp A,0
  ne Lreturn_true
  jump Lreturn_false
1:
  imm(C,ArrTag)
  cmp A,C
  hs 1f
  invoke(Lcallable)
  ne Lthrow_type_error
1:
  keep(B,A)
  mov B,A
  literal Tag+IteratorSymbol+3
  imm(C,At)
  invoke(Lbinary)
  tagged C,NativeHasInstance
  cmp A,C
  eq 2f
  mov C,A
  imm(D,Tag)
  minus(C,D)
  cmp C,1
  hi 3f
  ld(A,SP,8)
  invoke(Lcallable)
  ne Lthrow_type_error
2:
  take(A,B)
  invoke(Linstance)
  cmp A,0
  eq Lreturn_false
  jump Lreturn_true
3:
  invoke(Lcallable)
  ne Lthrow_type_error
  take(C,B)
  keep(A,B)
  keep(C,C)
  mov B,SP
  imm(A,1)
  invoke(Ldispatch)
  plus(SP,32)
  jump Lboolean

// OrdinaryHasInstance delegates bound targets to the full instanceof
// operator, including any custom @@hasInstance they define.
Linstance:
  entry
  keep(A,B)
  mov A,B
  invoke(Lcallable)
  ne 3f
  imm(C,FnTag)
  cmp B,C
  lo 1f
  mov C,B
  untag C
  ld(C,C,8)
  ld(D,C,FLAGS)
  mask(D,BOUND)
  cmp D,0
  eq 1f
  ld(A,C,64)
  take(B,D)
  imm(C,InstanceOf)
  invoke(Lbinary)
  invoke(Lis_truthy)
  leave
1:
  ld(A,SP,0)
  imm(C,ArrTag)
  cmp A,C
  hs 2f
  invoke(Lcallable)
  ne 3f
2:
  mov C,B
  string_key Lproto_key
  invoke(Llookup)
  imm(C,ArrTag)
  cmp A,C
  hs 4f
  invoke(Lcallable)
  ne Lthrow_type_error
4:
  mov B,A
  take(A,C)
  invoke(Lhas_proto)
  leave
3:
  plus(SP,16)
  imm(A,0)
  leave

3:
  imm(A,0)
  ret
4:
  imm(A,1)
  ret
Lhas_proto:
  imm(C,ArrTag)
  cmp A,C
  hs 2f
  entry
  invoke(Lcallable)
  ne 1f
  mov C,A
  invoke(Lnative_object)
  mov A,C
  invoke(Lhas_proto)
  leave
1:
  imm(A,0)
  leave
2:
  imm(C,ErrorTag)
  cmp A,C
  lo Lproxy_instance
  imm(C,ObjTag)
  cmp A,C
  lo 3b
1:
  if_proxy A,D,E,Lproxy_instance
  untag A
  ld(A,A,PROTO)
  cmp A,C
  lo Lhas_proto_parent
  cmp A,B
  ne 1b
  jump 4b
Lhas_proto_parent:
  cmp A,B
  eq 4b
  jump Lhas_proto

Lproxy_instance:
  entry
  check_stack
  keep(A,B)
  imm(C,GetProto)
  invoke(Lunary)
  take(C,B)
  cmp A,B
  ne 1f
  imm(A,1)
  leave
1:
  cmp A,C
  eq Lthrow_type_error
  invoke(Lhas_proto)
  leave

#ifdef __aarch64__
// Inherited data must stay writable. Additions change the list heads,
// deletion and GC change the epoch, and attributes can change in place.
// A and D describe the arguments. T is the initializer entry and
// returns zero on a miss. Preserve A, B and D for normal dispatch.
Linit_fresh:
  and x17,T,0xffffffffffff
  ldp x9,x10,[x17],24
  and T,x10,255
  cmp T,A
  ne Linit_miss
  eor x11,H,OBJECT_TAG
  sub x12,x11,S
  cmp x12,SCRIPT_SIZE
  hs Linit_miss
  ldp x12,x13,[x11,8]
  root_proto x14,x15
  cmp x12,0
  ccmp x13,x14,0,EQ
  ne Linit_miss
  ldr x12,[S,REALM_ROOT]
  cmp x12,S
  ne Linit_miss
  ldr x12,[S,MEMBER_EPOCH]
  ldr x13,[x11]
  ldr x14,[S,OBJECT_PROTO]
  ldp E,F,[x9]
  ldp G,T,[x9,16]
  cmp E,x12
  ccmp F,H,0,EQ
  ccmp G,x13,0,EQ
  ccmp T,x14,0,EQ
  eq 2f
  keep(x17,x30)
  keep(B,H)
  keep(C,D)
  str xzr,[x9,8]
  add x17,x9,32
  ldr x10,[x9,80]
  mov x15,0
1:
  add x15,x15,8
  add B,x9,x15
  ldr B,[B,80]
  mov C,x11
  bl Lscan_ready
  cbnz D,7f
  add C,S,OBJECT_PROTO
  bl Lscan_ready
  cbz D,8f
7:
  str D,[x17],8
8:
  cmp x15,x10
  ne 1b
  str xzr,[x17]
  take(C,D)
  take(B,H)
  take(x17,x30)
  stp x12,H,[x9]
  stp x13,x14,[x9,16]
2:
  add x10,x9,80
  ldr T,[x9,72]
  cmp T,0
  csel x10,x10,T,EQ
  mov T,SHAPE_TAG
  orr T,T,x10
  add x9,x9,32
1:
  ldr E,[x9],8
  cbz E,2f
  ldr E,[E,24]
  cmp E,WRITABLE+CONFIG+ENUMERABLE
  eq 1b
  b Linit_miss
2:
  br x17
Linit_miss:
  mov T,0
  ret

.macro init_layout shape,size
  ldp \shape,\size,[x9,72]
  cbz \shape,1f
  ldr \size,[\shape,-16]
  b 2f
1:
  add \shape,x9,80
2:
  add \size,\size,32
.endm

// Use the capacity learned for prototype x15, or that of constructor [R].
// Return the size in B and the initial kind in D.
.macro fresh_layout
  shape_hint E,x15,F
  ldp F,G,[E]
  cmp F,x15
  eq 980f
  ldr F,[R]
  eor F,F,FUNCTION_TAG
  ldr G,[F,8]
  ldr C,[G,FLAGS]
  tst C,DERIVED
  ne 979f
  ldr G,[G,FNDESC_CTOR_FIELDS]
  tst C,IS_CLASS
  eq 978f
  ldr F,[F,INSTANCE_LIST]
  cmp F,0
  csel G,G,xzr,EQ
978:
  mov x16,x30
  bl Lsize_layout
  mov x30,x16
  lo 980f
979:
  mov B,32+SHAPE_FIELDS*8
  mov D,EMPTY_KIND
  b 981f
980:
  mov D,EMPTY_KIND
  ldr B,[G,-16]
  add B,B,32
  orr D,D,G
981:
.endm

.macro instance_list dst
  ldr \dst,[R]
  eor \dst,\dst,FUNCTION_TAG
  ldr \dst,[\dst,INSTANCE_LIST]
.endm

// One plan per constructor, independent of the call site. Deletion,
// collection, descriptor changes and prototype relinking end its epoch.
.macro constructor_plan dst,fn,tmp
  ldr \dst,[S,MEMBER_TABLE]
  ubfx \tmp,\fn,3,11
  sub \dst,\dst,0x100000
  add \dst,\dst,\tmp,lsl 7
.endm

// Find the prototype property record of C in x10. It must hold H.
.macro proto_slot miss
  eor x10,C,FUNCTION_TAG
  ldr x10,[x10]
  adr x11,Lproto_key
971:
  cbz x10,\miss
  ldp x12,x13,[x10,8]
  cmp x12,x11
  eq 972f
  ldr x10,[x10]
  b 971b
972:
  eor x12,H,OBJECT_TAG
  sub x13,x12,S
  cmp x13,SCRIPT_SIZE
  ldr x13,[x10,16]
  ccmp x13,H,0,LO
  ne \miss
.endm

// A chain of default constructors without fields always builds the
// same object. Learn a plan that copies its instance A. B is the argument
// count. Preserve A and R.
Lplan_template:
  ldr C,[R]
  ldr x9,[S,REALM_NEXT]
  cmp A,OBJECT_TAG
  ccmp A,FUNCTION_TAG,2,HS
  ccmp x9,0,0,LO
  ne 9f
  mov x10,C
  adr x11,Lclass_default
1:
  eor x12,x10,FUNCTION_TAG
  sub x13,x12,S
  cmp x13,SCRIPT_SIZE
  hs 9f
  ldr x13,[x12,8]
  ldp x14,x15,[x13]
  ldr x13,[x13,FLAGS]
  cmp x14,x11
  ne Lplan_inherit_learn
  ldr x14,[x12,INSTANCE_LIST]
  cbnz x14,9f
  tst x13,DERIVED
  eq 4f
  ldr x10,[x12,PROTO]
  cmp x10,FUNCTION_TAG
  hs 1b
  b 9f
4:
  // Copies need the capacity of the instance's transition tree.
  eor D,A,OBJECT_TAG
  ldp E,F,[D]
  ldp H,G,[D,PROTO]
  orr E,E,G
  lsr G,F,48
  cmp G,SHAPE_KIND
  ccmp E,0,0,EQ
  ne 9f
  and F,F,0xffffffffffff
  ldr x14,[S,SHAPE_BASE]
  ldr x15,[S,SHAPE_NEXT]
  cmp F,x14
  ccmp F,x15,2,HS
  hs 9f
  ldur x14,[F,-24]
  ldur x14,[x14,-16]
  add x14,x14,32
  proto_slot 9f
  keep(A,x30)
  keep(x10,B)
  keep(x14,x14)
  mov B,x14
  bl Lreserve
  take(B,x14)
  take(x10,x16)
  take(A,x30)
  eor D,A,OBJECT_TAG
  ldr H,[D,PROTO]
  ldr F,[D,8]
  stp xzr,F,[C]
  stp xzr,xzr,[C,PROTO]
  and F,F,0xffffffffffff
  ldr F,[F]
  add E,C,32
  add D,D,32
5:
  cbz F,6f
  ldr G,[D],8
  str G,[E],8
  sub F,F,8
  b 5b
6:
  ldr E,[R]
  constructor_plan x9,E,x11
  ldr x11,[S,MEMBER_EPOCH]
  stp E,x11,[x9]
  stp x16,x10,[x9,16]
  adr x17,Lplan_copy
  stp H,x17,[x9,32]
  stp xzr,xzr,[x9,64]
  stp x17,B,[x9,96]
  str C,[x9,120]
Lplan_heads:
  and x12,H,0xffffffffffff
  ldr x12,[x12]
  ldr x13,[S,OBJECT_PROTO]
  stp x12,x13,[x9,48]
  // An optimized call site must not take this plan as an initializer.
  mov x12,255
  str x12,[x9,112]
9:
  ret

// A subclass with a default constructor and no fields can run the
// initializer of its parent if no prototype has one of its keys.
Lplan_inherit_learn:
  eor x14,C,FUNCTION_TAG
  ldr x15,[x14,INSTANCE_LIST]
  ldr x16,[x14,PROTO]
  cmp x10,C
  ccmp x15,0,0,NE
  ccmp x16,x10,0,EQ
  ne 9b
  tst x13,DERIVED
  ne 9b
  tst x13,IS_CLASS
  eq 1f
  ldr x15,[x12,INSTANCE_LIST]
  cbnz x15,9b
1:
  ldr x15,[x12,40]
  lsr x16,x15,48
  cmp x16,FIELD_INIT
  ne 9b
  and x15,x15,0xffffffffffff
  ldr x17,[x15,8]
  and x17,x17,255
  cmp x17,B
  ne 9b
  eor D,A,OBJECT_TAG
  ldr H,[D,PROTO]
  eor E,H,OBJECT_TAG
  sub F,E,S
  cmp F,SCRIPT_SIZE
  hs 9b
  ldp F,G,[E,8]
  eor x16,G,OBJECT_TAG
  sub x17,x16,S
  cmp F,0
  ccmp x17,SCRIPT_SIZE,2,EQ
  hs 9b
  ldp F,x17,[x16,8]
  root_proto x13,x14
  cmp F,0
  ccmp x17,x13,0,EQ
  ne 9b
  proto_slot 9b
  keep(A,x30)
  keep(B,C)
  keep(x10,x15)
  keep(H,x16)
  ldr x9,[x15]
  ldr x12,[x9,80]
  mov x11,0
2:
  cmp x11,x12
  hs 4f
  add x11,x11,8
  add B,x9,x11
  ldr B,[B,80]
  ldr C,[sp]
  eor C,C,OBJECT_TAG
  bl Lscan_ready
  cbnz D,3f
  ldr C,[sp,8]
  bl Lscan_ready
  cbnz D,3f
  add C,S,OBJECT_PROTO
  bl Lscan_ready
  cbz D,2b
3:
  mov x11,1
4:
  sub x11,x11,x12
  take(H,x16)
  take(x10,x15)
  take(B,C)
  take(A,x30)
  cbnz x11,9b
  // Use the layout of a fresh allocation, as the parent's own plan does.
  ldr x11,[x15]
  ldp x12,x13,[x11,72]
  add x11,x11,80
  cbz x12,5f
  mov x11,x12
  ldur x13,[x12,-16]
5:
  add x13,x13,32
  mov x12,SHAPE_TAG
  orr x12,x12,x11
  constructor_plan x9,C,x11
  ldr x11,[S,MEMBER_EPOCH]
  stp C,x11,[x9]
  stp B,x10,[x9,16]
  adr x17,Lplan_inherit
  stp H,x17,[x9,32]
  stp x12,x13,[x9,96]
  add x15,x15,24
  stp xzr,x15,[x9,64]
  ldr x15,[x16]
  stp x15,x16,[x9,80]
  b Lplan_heads

// The second prototype must still lack the initializer's keys.
Lplan_inherit:
  ldp x10,x11,[x9,72]
  ldr x12,[x9,88]
  ldr x12,[x12]
  cmp x12,x11
  ne 1f
  br x10
1:
  mov T,0
  ret

// Copy the plan's template into C. Preserve C and E to H.
Lplan_copy:
  ldr x10,[x9,120]
  ldr T,[x10,8]
  str T,[C,8]
  and x11,T,0xffffffffffff
  ldr x11,[x11]
  add x12,x10,32
  add x13,C,32
1:
  cbz x11,2f
  ldr x14,[x12],8
  str x14,[x13],8
  sub x11,x11,8
  b 1b
2:
  ret
#endif

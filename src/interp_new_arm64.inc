// Compile constructor x14 if this is its first call. Clobbers: x0-x8, x16
.macro new_compiled
  ldr x16,[x14,ENTRY_PC]
  addr(x8,Lcompile_lazy_entry)
  cmp x16,x8
  b.NE 991f
  str x30,[sp,-16]!
  bl Linterp_new_lazy
  ldr x30,[sp],16
991:
.endm

// new: the callee frame is laid out as for a call.
Linterp_new:
  ldrsh x9,[PC],2
  ldrh w10,[PC],IC_NEW-2
  interp_save
  add x11,K,x9,lsl 3
  mov x9,0
  bl Linterp_new_this
  b.NE Linterp_new_other
  ldr x16,[S,MEMBER_EPOCH]
  stp x15,x16,[PC,12-IC_NEW]
  ldur x15,[PC,4-IC_NEW]
  cmp x15,x14
  b.EQ Linterp_call
  sub x9,PC,IC_NEW-4
// Only retain a dynamic descriptor while its calling code keeps the
// same eval compilation alive. Other sites use the polymorphic path.
Linterp_record_target:
  // A fused class replaces the descriptor that this site knows.
  ldr x16,[x14,FNDESC_FUSED]
  cmp x15,x16
  ccmp x16,0,4,EQ
  csel x15,xzr,x15,NE
  cbnz x15,2f
  ldr x16,[S,POOL_START]
  cmp x14,x16
  b.LO 1f
  ldr x15,[K,FRAME_CONSTS]
  ldr x15,[x15,CODE_HDR_DESC]
  cmp x15,x16
  b.LO 2f
  ldur x15,[x15,-8]
  ldur x16,[x14,-8]
  cmp x15,x16
  b.NE 2f
1:
  str x14,[x9]
  b Linterp_call
2:
  mov x15,-1
  str x15,[x9]
  b Linterp_call
Linterp_new_other:
  bl Linterp_new_derived
  b.NE Linterp_new_generic
  ldur x15,[PC,4-IC_NEW]
  cmp x15,x14
  b.EQ Linterp_call
  sub x9,PC,IC_NEW-4
  b Linterp_record_target
// x11 = callee frame, x10 = argc: any constructor. The object comes back
// in the accumulator.
Linterp_new_generic:
  ldr x12,[x11,FRAME_CALLEE]
  add x13,JS_TAG,ArrayCtor
  cmp x12,x13
  ccmp x10,0,0,EQ
  b.NE 0f
  // A native Array has no function descriptor or prototype feedback.
  ldur x14,[PC,4-IC_NEW]
  cbnz x14,1f
  stur x13,[PC,12-IC_NEW]
1:
  bl Linterp_empty_array
  mov ACC,A
  interp_next
0:
  interp_save
  // The optimizer keeps a call of a built-in constructor that has run.
  ldur x14,[PC,4-IC_NEW]
  sub x13,x12,JS_TAG
  cmp x13,NATIVE_COUNT
  ccmp x14,0,0,LO
  b.NE 3f
  stur x12,[PC,12-IC_NEW]
3:
  stp x12,JS_TAG,[sp,-16]!
  mov x13,x10
1:
  cbz x13,2f
  ldr x0,[x11,-8]!
  stp x0,x0,[sp,-16]!
  sub x13,x13,1
  b 1b
2:
  mov A,x10
  mov B,sp
  bl Lconstruct
  ldr x9,[K,FRAME_SP]
  mov sp,x9
  mov ACC,A
  interp_next
// A derived constructor returned without calling super().
Linterp_new_unbound:
  interp_save
  b Lthrow_this_missing
// A constructor returned a value below ArrTag. Only built-in functions
// replace the new object.
Linterp_new_primitive:
  mov A,ACC
  bl Lis_object
  b.HS 1f
  ldursh x9,[PC,-2]
  add x9,K,x9,lsl 3
  ldr x10,[x9,FRAME_THIS]
  cmp x10,ARRAY_TAG
  b.LO 2f
  mov ACC,x10
1:
  interp_next
2:
  // Neither an object nor undefined from a derived constructor.
  cmp ACC,x10
  b.EQ Linterp_new_unbound
  interp_save
  b Lthrow_derived_result
// Group instances by allocation site. Sites sharing a run keep
// independent shape checks and field plans.
.macro interp_instance_slot dst,plan
  eor \dst,\plan,\plan,lsr 9
  and \dst,\dst,0x70
.endm
// A direct constructor needs no argument frame. Validate its field plan
// on a miss, returning a raw object or zero to resume at New.
Linterp_refresh_plan:
  stp x30,x1,[sp,-96]!
  add x11,sp,16
  str x0,[x11,FRAME_CALLEE]
  mov x9,x1
  bl Linterp_new_this
  b.NE 1f
  cmp x9,2
  b.NE 1f
  // Carve the next run from already opened pool space. A valid plan
  // may also have missed because the prototype changed.
  ldr x0,[sp,8]
  ldr x1,[x0,64]
  interp_instance_slot x0,x0
  mov x3,INSTANCE_RUNS
  add x0,x3,x0
  add x0,S,x0
  ldp x3,x4,[x0]
  add x3,x3,x1
  cmp x3,x4
  b.LS 2f
  ldr x3,[S,POOL_TOP]
  ldr x4,[S,POOL_END]
  // Take only complete cells. Leave a short tail for smaller requests.
  subs x4,x4,x3
  b.LS 2f
  mov x5,INSTANCE_BYTES
  cmp x5,x4
  csel x4,x5,x4,LO
  udiv x4,x4,x1
  cbz x4,2f
  madd x4,x4,x1,x3
  str x4,[S,POOL_TOP]
  stp x3,x4,[x0]
2:
  eor x0,x2,OBJECT_TAG
  ldr x30,[sp],96
  ret
1:
  mov x0,0
  ldr x30,[sp],96
  ret
// From machine code: x11 = callee frame, x10 = argc, x9 = constructor plan
// or zero. Return 0 to call the function, 1 if already run
// or 2 to fill the fields of the object in x2. A 3 requests a call
// whose result the forwarding wrapper ignores.
Linterp_jit_new:
  mov x23,x30
  cbz x9,1f
  ldr x12,[x11,FRAME_CALLEE]
  ldp x13,x14,[x9]
  ldr x16,[S,MEMBER_EPOCH]
  cmp x12,x13
  ccmp x14,x16,0,EQ
  b.NE 1f
  // Data assignments can replace the prototype without changing
  // the epoch. A shape transition can also move the initializer.
  ldp x13,x15,[x9,16]
  ldr x2,[x13,16]
  and x13,x15,0xffffffffffff
  ldr x4,[x13,8]
  ldr x6,[x9,IC_FIELDS_KIND]
  cmp x15,x2
  ccmp x4,x6,0,EQ
  b.NE 1f
  ldr x0,[x9,48]
  ldr x1,[x9,72]
  cmp x0,x1
  b.EQ 4f
  // A forwarding wrapper depends on the initializer, any own override
  // of apply and the current value on Function.prototype.
  ldp x0,x1,[x9,96]
  ldr x3,[x9,IC_FIELDS_APPLY]
  ldr x4,[x0]
  cmp x4,x1
  ldr x6,[x3,16]
  add x7,JS_TAG,NativeApply
  ccmp x6,x7,0,EQ
  b.NE 1f
4:
  ldp x17,B,[x9,56]
  cbnz x17,41f
  bl Linterp_new_forward
  b 2f
41:
  mov x9,2
  bl Linterp_new_alloc
  b 2f
1:
  ldr x12,[x11,FRAME_CALLEE]
  sub x13,x12,JS_TAG
  cmp x13,NATIVE_COUNT
  b.LO 5f
  bl Linterp_new_this
  b.NE 3f
2:
  mov x0,x9
  ret x23
3:
  bl Linterp_new_derived
  mov x9,0
  b.EQ 2b
  ldr x12,[x11,FRAME_CALLEE]
5:
  add x13,JS_TAG,ArrayCtor
  cmp x12,x13
  ccmp x10,0,0,EQ
  b.NE 1f
  bl Linterp_empty_array
  b 4f
1:
  str x23,[S,INTERP_PC]
  cmp x10,1
  b.NE 1f
  stp x10,x11,[sp,-16]!
  mov A,x12
  ldur B,[x11,-8]
  bl Ltyped_short
  ldp x10,x11,[sp],16
  cbnz A,4f
  ldr x12,[x11,FRAME_CALLEE]
1:
  stp x12,JS_TAG,[sp,-16]!
  mov x13,x10
2:
  cbz x13,3f
  ldr x0,[x11,-8]!
  stp x0,x0,[sp,-16]!
  sub x13,x13,1
  b 2b
3:
  mov A,x10
  mov B,sp
  bl Lconstruct
  ldr x9,[K,FRAME_SP]
  mov sp,x9
4:
  mov x9,x23
  mov ACC,A
  mov x0,1
  ret x9
// Reserve a small inline buffer for the first appends to new Array().
Linterp_empty_array:
  mov B,64
  reserve_cell 2f
1:
  mov D,4
  add E,C,32
  stp xzr,D,[C]
  stp E,xzr,[C,16]
  orr A,C,ARRAY_TAG
  ret
2:
  ldr D,[S,HEAP]
  add D,D,7
  and D,D,-8
  str D,[S,HEAP]
  entry
  bl Lreserve
  take(R,x30)
  b 1b
// x0 = constructor, x1 = value, x2 = the operands of an InstanceOf. The
// cache holds the constructor, MEMBER_EPOCH and its prototype property.
// Lproperty_init ends the epoch for a new @@hasInstance.
// Returns the boolean in x0.
Linterp_instance:
  ldp x10,x11,[x2,8]
  ldr x13,[x2,24]
  ldr x14,[S,MEMBER_EPOCH]
  cbz x13,9f
  cmp x0,x10
  ccmp x14,x11,0,EQ
  b.NE 9f
  ldr x12,[x13,16]
  cmp x12,OBJECT_TAG
  b.LO 9f
  eor x3,x1,ARRAY_TAG
  sub x4,x3,S
  cmp x4,x24
  b.HS 11f
  ldr x4,[x3,24]
  cbnz x4,9f
  // Array.prototype has no parent until its first use.
  add x4,S,ARRAY_PROTO
  ldr x3,[x4,PROTO]
  cbz x3,9f
  orr x1,x4,OBJECT_TAG
  cmp x1,x12
  b.EQ 3f
11:
  // Walk the plain objects of the chain.
  eor x3,x1,OBJECT_TAG
1:
  sub x4,x3,S
  cmp x4,x24
  b.HS 2f
  ldp x5,x4,[x3,8]
  adr x6,Lproxy_marker
  cmp x5,x6
  b.EQ 9f
  cmp x4,x12
  b.EQ 3f
  eor x3,x4,OBJECT_TAG
  b 1b
2:
  // The chain ended, or the next object is of another kind.
  eor x4,x3,OBJECT_TAG
  add x5,JS_TAG,3
  cmp x4,x5
  b.LS 21f
  mov x5,StrTag
  cmp x4,x5
  ccmp x4,ARRAY_TAG,2,HS
  b.HS 9f
21:
  add x0,JS_TAG,2
  ret
3:
  add x0,JS_TAG,3
  ret
9:
  str x30,[sp,-16]!
  add x9,x2,8
  bl Linstance_cache
  ldr x30,[sp],16
  ret
// Return the initializer's value slot on the direct prototype. A shape
// change or dictionary edit invalidates this address.
Linterp_init_slot:
  str x30,[sp,-16]!
  ldr x3,[x2,8]
  cbz x3,1f
  lsr x4,x3,48
  cmp x4,SHAPE_KIND
  b.NE 2f
  ldr x4,[x2]
  cbnz x4,2f
  bl Lshape_find
  cbz x3,3f
  ldr x4,[x2,8]
  and x4,x4,0xffffffffffff
  ldr x5,[x4]
  shape_keys x4,x5
  sub x3,x3,x4
  add x3,x3,24
  add x3,x2,x3
  b 3f
1:
  bl Lscan_linear
  cbz x3,3f
  bl Lnote_property
  ldr x5,[x3,24]
  bic x5,x5,WRITABLE+ENUMERABLE+CONFIG
  cbnz x5,2f
  add x3,x3,16
  b 3f
2:
  mov x3,0
3:
  ldr x30,[sp],16
  ret

// x11 = callee frame of a new. A plain bytecode function with an ordinary
// prototype gets its fresh this there: EQ with x13 = the closure and x14 =
// its descriptor. NE for any other constructor. Keeps x10 and x11.
Linterp_new_this:
  ldr x12,[x11,FRAME_CALLEE]
// x11 = 0 checks the plan in x9 without allocating the receiver.
Linterp_validate_this:
  eor x13,x12,FUNCTION_TAG
  cbnz x9,0f
  // Collections and descriptor changes advance MEMBER_EPOCH. A data
  // assignment can still replace prototype without changing the epoch.
  mov x17,CTOR_CACHE/32
  bfxil x17,x12,6,4
  add x17,S,x17,lsl 5
  ldp x14,x15,[x17]
  ldr x16,[S,MEMBER_EPOCH]
  cmp x12,x14
  ccmp x15,x16,0,EQ
  b.NE 0f
  ldp x0,x15,[x17,16]
  ldr x16,[x0,16]
  ldr x14,[x13,8]
  cmp x16,x15
  b.EQ Linterp_new_shape
0:
  sub x14,x13,S
  cmp x14,x24
  b.HS Linterp_new_miss
  ldr x14,[x13,8]
  cbz x11,1f
  new_compiled
1:
  ldr x15,[x14,ENTRY_PC]
  adr x16,Linterp_enter
  adr x0,Linterp_class_enter
  cmp x15,x16
  ccmp x15,x0,4,NE
  b.NE Linterp_new_miss
  ldr x15,[x14,FLAGS]
  mov x16,LEXICAL+METHOD+BOUND+DERIVED+NEED_TARGET+GENERATOR+RETURNS_CALL
  movk x16,(ASYNC_BODY+ASYNC_GEN)>>16,lsl 16
  tst x15,x16
  b.NE Linterp_new_miss
  cbnz x9,11f
  tst x15,IS_CLASS
  b.EQ 11f
  ldr x15,[x13,INSTANCE_LIST]
  cbz x15,11f
  str x30,[sp,-16]!
  bl Linterp_new_warm
  ldr x30,[sp],16
11:
  ldr x0,[x13]
  adr x1,Lproto_key
1:
  cbnz x0,12f
  // Create the prototype of a function that is used for the first time.
  stp x9,x30,[sp,-64]!
  stp x10,x11,[sp,16]
  stp x12,x13,[sp,32]
  stp x14,x17,[sp,48]
  mov C,x13
  bl Lclosure_expand
  ldp x10,x11,[sp,16]
  ldp x12,x13,[sp,32]
  ldp x14,x17,[sp,48]
  ldp x9,x30,[sp],64
  b 11b
12:
  ldp x2,x15,[x0,8]
  cmp x2,x1
  b.EQ 2f
  ldr x0,[x0]
  b 1b
2:
  ldr x2,[x0,24]
  tst x2,~WRITABLE
  b.NE Linterp_new_miss
  eor x2,x15,OBJECT_TAG
  sub x2,x2,S
  cmp x2,x24
  b.HS Linterp_new_miss
  cbnz x9,22f
  // Until its first attempt to fuse, count every construction.
  ldr x16,[x14,FNDESC_FUSED]
  sub x16,x16,1
  cmp x16,FUSE_COUNT
  b.LO Linterp_new_shape
  ldr x16,[S,MEMBER_EPOCH]
  stp x12,x16,[x17]
  stp x0,x15,[x17,16]
  b Linterp_new_shape
22:
  // Inherited inline fields of an extensible object are writable. Check
  // dictionaries for setters and other descriptors that would prevent an
  // ordinary field addition.
  ldr x1,[x9,48]
  cmp x14,x1
  b.NE Linterp_new_fallback
  and x2,x15,0xffffffffffff
  ldp x3,x4,[x2,8]
  cbz x3,21f
  lsr x3,x3,48
  cmp x3,SHAPE_KIND
  b.NE Linterp_new_fallback
  ldr x3,[x2]
  cbnz x3,Linterp_new_fallback
  ldr x3,[x2,NONEXT]
  tbnz x3,0,Linterp_new_fallback
21:
  // The chain has to end in Object.prototype after a few dictionaries.
  mov x1,PLAN_CHAIN
  add x3,S,OBJECT_PROTO
  cmp x2,x3
  b.EQ 24f
23:
  eor x4,x4,OBJECT_TAG
  cmp x4,x3
  b.EQ 24f
  sub x2,x4,S
  cmp x2,x24
  b.HS Linterp_new_fallback
  cmp x2,COMPACT_SIZE
  b.LO Linterp_new_fallback
  ldp x2,x16,[x4]
  cbz x2,Linterp_new_fallback
  cbnz x16,Linterp_new_fallback
  ldr x4,[x4,PROTO]
  subs x1,x1,1
  b.NE 23b
  b Linterp_new_fallback
24:
  ldr x17,[x9,56]
  str x30,[sp,-16]!
  cbz x17,602f
  and x17,x17,0xffffffffffff
  ldr x16,[x17]
6:
  ldr x1,[x17,x16]
  and x2,x15,0xffffffffffff
59:
  bl Lscan_linear
  cbnz x3,60f
  add x3,S,OBJECT_PROTO
  cmp x2,x3
  b.EQ 601f
  ldr x2,[x2,PROTO]
  eor x2,x2,OBJECT_TAG
  b 59b
60:
  ldr x4,[x3,24]
  bic x4,x4,ENUMERABLE+CONFIG
  cmp x4,WRITABLE
  b.NE 7f
  bl Lnote_property
601:
  subs x16,x16,8
  b.NE 6b
602:
  ldr x16,[x9,72]
  cmp x16,x14
  b.NE 603f
  // A direct initializer keeps the original constructor.
  str x12,[x9,104]
  b 61f
603:
  // Only an initializer on the direct prototype, with a native apply
  // inherited directly from Function.prototype, can forward here.
  ldr x1,[x9,80]
  and x2,x15,0xffffffffffff
  bl Linterp_init_slot
  cbz x3,7f
  ldr x4,[x3]
  eor x2,x4,FUNCTION_TAG
  sub x5,x2,S
  cmp x5,x24
  b.HS 7f
  ldp x5,x6,[x2,8]
  eor x6,x6,OBJECT_TAG
  add x7,S,FUNCTION_PROTO
  cmp x5,x16
  ccmp x6,x7,0,EQ
  b.NE 7f
  mov x17,x3
  mov x16,x4
  ldr x1,[x9,88]
  bl Lscan_linear
  cbnz x3,7f
  add x2,S,FUNCTION_PROTO
  bl Lscan_linear
  cbz x3,7f
  bl Lnote_property
  ldp x4,x5,[x3,16]
  add x6,JS_TAG,NativeApply
  bic x5,x5,WRITABLE+ENUMERABLE+CONFIG
  cmp x4,x6
  ccmp x5,0,0,EQ
  b.NE 7f
  and x2,x16,0xffffffffffff
  ldr x4,[x2,NONEXT]
  orr x4,x4,WATCHED_PROTO
  str x4,[x2,NONEXT]
  stp x17,x16,[x9,96]
  str x3,[x9,IC_FIELDS_APPLY]
61:
  ldr x30,[sp],16
  ldr x1,[S,MEMBER_EPOCH]
  stp x12,x1,[x9]
  stp x0,x15,[x9,16]
  and x2,x15,0xffffffffffff
  ldr x4,[x2,8]
  str x4,[x9,IC_FIELDS_KIND]
  // A new descriptor on any prototype can hide a writable field.
  add x3,S,OBJECT_PROTO
62:
  ldp x1,x4,[x2,PROTO]
  orr x4,x4,WATCHED_PROTO
  str x4,[x2,NONEXT]
  cmp x2,x3
  eor x2,x1,OBJECT_TAG
  b.NE 62b
  cbz x11,8f
  ldp x17,B,[x9,56]
  cbz x17,Linterp_new_forward
  mov x9,2
  b Linterp_new_alloc
8:
  cmp xzr,xzr
  ret
7:
  ldr x30,[sp],16
Linterp_new_fallback:
  cbz x11,Linterp_new_miss
  mov x9,0
  b Linterp_new_shape
Linterp_new_forward:
  // Size the receiver from the same constructor as the unoptimized path.
  ldr x14,[x9,48]
  ldr x12,[x9,104]
  str x12,[x11,FRAME_CALLEE]
  mov x9,B
Linterp_new_shape:
  // The layout that earlier objects of this prototype grew to.
  shape_hint E,x15,F
  ldp F,G,[E]
  mov B,32+SHAPE_FIELDS*8
  mov x17,EMPTY_KIND
  cmp F,x15
  b.EQ 3f
  ldr G,[x14,FNDESC_CTOR_FIELDS]
  mov x16,x30
  bl Lsize_layout
  mov x30,x16
  b.HS Linterp_new_alloc
3:
  ldr B,[G,-16]
  add B,B,32
  orr x17,x17,G
Linterp_new_alloc:
  reserve_cell 8f
3:
  stp xzr,x17,[C]
  stp x15,xzr,[C,PROTO]
  orr C,C,OBJECT_TAG
  str C,[x11,FRAME_THIS]
  cmp x0,x0
  ret
8:
  stp x10,x11,[sp,-64]!
  stp x13,x14,[sp,16]
  stp x15,x17,[sp,32]
  stp x9,x30,[sp,48]
  bl Lreserve
  ldp x9,x30,[sp,48]
  ldp x15,x17,[sp,32]
  ldp x13,x14,[sp,16]
  ldp x10,x11,[sp],64
  b 3b
Linterp_new_miss:
  cmp S,0
  ret

// Compile the constructor of a new before its first call. The generic path would
// give the objects after the first one another layout.
// In: x14 = descriptor
// Clobbers: x0-x8, x16
// Preserves: all others
Linterp_new_lazy:
  stp x9,x10,[sp,-64]!
  stp x11,x13,[sp,16]
  stp x14,x15,[sp,32]
  stp x17,x12,[sp,48]
  str x30,[sp,-16]!
  mov E,x14
  bl Lcompile_lazy
  ldr x30,[sp],16
  ldp x17,x12,[sp,48]
  ldp x14,x15,[sp,32]
  ldp x11,x13,[sp,16]
  ldp x9,x10,[sp],64
  ret

// Count a construction with a class and fuse it when it is warm.
// In: x13 = closure, x14 = descriptor
// Out: x14 = descriptor, EQ if the class is fused now
// Clobbers: A-H, T
// Preserves: x9-x13, x17
Linterp_new_warm:
  ldr x16,[x14,FNDESC_FUSED]
  cmp x16,FUSE_COUNT
  b.HS 9f
  stp x9,x30,[sp,-64]!
  stp x10,x11,[sp,16]
  stp x12,x13,[sp,32]
  str x17,[sp,48]
  mov A,x13
  bl Lfuse_warm
  cmp A,1
  ldp x10,x11,[sp,16]
  ldp x12,x13,[sp,32]
  ldr x17,[sp,48]
  ldp x9,x30,[sp],64
  ldr x14,[x13,8]
  ret
9:
  cmp sp,0
  ret

// A derived constructor allocates in super(). Pass new.target without its
// tag as this, unless the constructor needs a dispatch frame to keep it.
// In: x11 = callee frame of a new
// Out: EQ with x13 = closure and x14 = descriptor, or NE
// Clobbers: A-H, T, x9, x12 and x15-x17
// Preserves: x10 and x11
Linterp_new_derived:
  ldr x12,[x11,FRAME_CALLEE]
  eor x13,x12,FUNCTION_TAG
  sub x14,x13,S
  cmp x14,x24
  b.HS Linterp_new_miss
  ldr x14,[x13,8]
  sub x15,x14,S
  cmp x15,STRINGS
  b.LO Linterp_new_miss
  cmp x15,x24
  b.HS Linterp_new_miss
  new_compiled
  ldr x15,[x14,FLAGS]
  tst x15,IS_CLASS
  b.EQ 1f
  str x30,[sp,-16]!
  bl Linterp_new_warm
  ldr x30,[sp],16
  b.NE 1f
  mov x9,0
  b Linterp_new_this
1:
  mov x16,DERIVED+BOUND+ESCAPES+NEED_TARGET
  and x15,x15,x16
  cmp x15,DERIVED
  b.NE Linterp_new_miss
  ldr x15,[x13,CLASS_HOME]
  eor x15,x15,OBJECT_TAG
  sub x15,x15,S
  cmp x15,x24
  b.HS Linterp_new_miss
  str x13,[x11,FRAME_THIS]
  // The optimizer finds the class here, like the constructors of
  // Linterp_new_this. Without a tag, that never matches.
  mov x17,CTOR_CACHE/32
  bfxil x17,x12,6,4
  add x17,S,x17,lsl 5
  ldr x16,[S,MEMBER_EPOCH]
  stp x13,x16,[x17]
  ldr x16,[x13,CLASS_HOME]!
  sub x15,x13,16
  stp x15,x16,[x17,16]
  sub x13,x13,CLASS_HOME
  cmp x0,x0
  ret

// Prepare the frame of a parent constructor. A base class gets a new object
// with the prototype of new.target, a derived one gets new.target.
// In: x11 = callee frame, x12 = callee, K = frame with new.target as this
// Out: EQ with x13 = closure and x14 = descriptor, or NE
// Clobbers: A-H, T, x9, x12 and x15-x17
// Preserves: x10 and x11
Linterp_super_this:
  ldr x15,[K,FRAME_THIS]
  sub x16,x15,S
  cmp x16,x24
  b.HS Linterp_new_miss
  eor x13,x12,FUNCTION_TAG
  sub x14,x13,S
  cmp x14,x24
  b.HS Linterp_new_miss
  ldr x14,[x13,8]
  new_compiled
  ldr x9,[x14,ENTRY_PC]
  adr x16,Linterp_enter
  adr x17,Linterp_class_enter
  cmp x9,x16
  ccmp x9,x17,4,NE
  b.NE Linterp_new_miss
  ldr x9,[x14,FLAGS]
  tbz x9,8,1f
  mov x16,NEED_TARGET+ESCAPES
  tst x9,x16
  b.NE Linterp_new_miss
  str x15,[x11,FRAME_THIS]
  ret
1:
  // A fused constructor that reads new.target only works for its own class.
  mov x16,LEXICAL+METHOD+BOUND+NEED_TARGET+GENERATOR+RETURNS_CALL
  movk x16,(ASYNC_BODY+ASYNC_GEN+FUSED_TARGET)>>16,lsl 16
  tst x9,x16
  b.NE Linterp_new_miss
  ldr x15,[x15,CLASS_HOME]
  // The count of fields in the constructor does not cover the subclass.
  shape_hint E,x15,F
  ldp F,G,[E]
  mov B,32+SHAPE_FIELDS*8
  mov x17,EMPTY_KIND
  cmp F,x15
  b.NE Linterp_new_alloc
  ldr B,[G,-16]
  add B,B,32
  orr x17,x17,G
  b Linterp_new_alloc

// x11 = callee frame, x10 = argc
Linterp_super_new:
  ldr x12,[x11,FRAME_CALLEE]
  interp_save
  bl Linterp_super_this
  b.NE 1f
Linterp_super_ready:
  ldur x15,[PC,-8]
  // Machine code runs its own copy of the instruction.
  sub x16,PC,S
  cmp x16,x24
  ccmp x15,x14,4,LO
  b.EQ Linterp_call
  sub x9,PC,8
  b Linterp_record_target
1:
  ldr x12,[x11,FRAME_CALLEE]
  sub x11,x11,8
// Run any parent constructor.
// In: x12 = callee, x10 = argc, x11 = first argument
Linterp_super_stage:
  sub x13,sp,x10,lsl 4
  add x13,x13,STACK_BUDGET
  cmp x13,BP
  b.LO Lthrow_stack
  stp x12,JS_TAG,[sp,-16]!
  mov x13,x10
2:
  cbz x13,3f
  ldr x0,[x11],-8
  stp x0,x0,[sp,-16]!
  sub x13,x13,1
  b 2b
3:
  mov A,x10
  mov B,sp
  bl Lsuper_new
  ldr x9,[K,FRAME_SP]
  mov sp,x9
  mov ACC,A
  interp_next
// The incoming arguments go to a frame below this one. The frame that
// BindThis reads can overlap them.
Linterp_super_forward:
  interp_save
  ldr x10,[K,FRAME_ARGC]
  sub x11,sp,FRAME_BYTES
  sub x9,x11,x10,lsl 3
  and x9,x9,-16
  add x14,x9,STACK_BUDGET
  cmp x14,BP
  b.LO Linterp_overflow
  mov sp,x9
  str ACC,[x11,FRAME_CALLEE]
  sub x12,K,8
  mov x13,x11
  mov x14,x10
1:
  cbz x14,2f
  ldr x9,[x12],-8
  str x9,[x13,-8]!
  sub x14,x14,1
  b 1b
2:
  mov x12,ACC
  bl Linterp_super_this
  b.NE 3f
  ldursh x9,[PC,-IC_SUPER]
  add x9,K,x9,lsl 3
  ldr x15,[x11,FRAME_THIS]
  str x15,[x9,FRAME_THIS]
  b Linterp_super_ready
3:
  ldr x9,[K,FRAME_SP]
  mov sp,x9
  mov x12,ACC
  sub x11,K,8
  b Linterp_super_stage

// Choose the capacity for objects of a new prototype.
// In: G = number of fields that the constructor adds, or 0 if unknown,
//     E = shape_hint row, x15 = tagged prototype
// Out: LO and G = root for the row, HS if the default fits
// Clobbers: C, D, F, G
// Preserves: A, B, E, H, T, P, K, J, S, R, x9-x17
Lsize_layout:
  sub G,G,1
  cmp G,4
  b.HS 4f
  // Prototype defaults can become own data fields after construction.
  eor C,x15,OBJECT_TAG
  lsr D,C,48
  cbnz D,2f
  ldp C,D,[C]
  cbnz D,2f
1:
  cbz C,2f
  ldp D,F,[C,16]
  ldr C,[C]
  bic F,F,CONFIG
  cmp F,ENUMERABLE+WRITABLE
  b.NE 1b
  cmp D,FUNCTION_TAG
  b.HS 1b
  add G,G,1
  cmp G,4
  b.LO 1b
2:
  lsr G,G,1
3:
  add F,S,SHAPE_ROOTS
  add F,F,24
  add G,F,G,lsl 5
  stp x15,G,[E]
  cmp G,-1
  ret
4:
  // Five to eight fields fit the default. Round a larger count up.
  sub F,G,SHAPE_FIELDS
  cmp F,MAX_SHAPE_FIELDS-SHAPE_FIELDS
  b.HS 5f
  clz G,G
  eor G,G,63
  b 3b
5:
  ret

// Call a local bytecode closure with the elements of a short private dense
// array. The frame goes below everything on the stack.
// In: x0 = this, x12 = closure, x3 = raw array of at most ARRAY_CALL_MAX,
//     INTERP_PC
// Out: ACC = result
// Clobbers: every register not preserved. Preserves: P, K, J, S, x24-x29
Linterp_call_array:
  ldr x9,[K,FRAME_SP]
  ldr x10,[S,INTERP_PC]
  // The frame's own stack pointer comes first for js_stack_capture.
  stp x9,P,[sp,-48]!
  stp PC,x30,[sp,16]
  str x10,[sp,32]
  mov x9,sp
  str x9,[K,FRAME_SP]
  interp_throw_pc x10,x9,x15
  ldr x10,[x3,ARR_LENGTH]
  ldr x3,[x3,ARR_ELEMENTS]
  sub x11,sp,80
  sub x9,x11,x10,lsl 3
  and x9,x9,-16
  mov sp,x9
  stp x0,x12,[x11,FRAME_THIS]
  mov x9,x11
  mov x4,x10
1:
  cbz x4,2f
  ldr x5,[x3],8
  str x5,[x9,-8]!
  sub x4,x4,1
  b 1b
2:
  bl 3f
  ldp PC,x30,[sp,16]
  ldr x10,[sp,32]
  str x10,[S,INTERP_PC]
  ldp x9,P,[sp],48
  str x9,[K,FRAME_SP]
  ret
3:
  orr PC,x30,1
  eor x13,x12,FUNCTION_TAG
  ldr x14,[x13,8]
  b Linterp_call

// super(...) from code that shares its dispatch frame.
// In: x9 = register of the superclass below the one of the dispatch frame,
//     ACC = array of arguments, INTERP_PC
// Out: ACC = x0 = this
// Clobbers: every register not preserved. Preserves: P, K, J, S, x24-x29
Linterp_jit_super_call:
  stp PC,x30,[sp,-16]!
  mov PC,sp
  add x10,K,x9,lsl 3
  ldp x1,x2,[x10]
  eor x3,ACC,ARRAY_TAG
  ldr x0,[x3,ARR_LENGTH]
  ldr x3,[x3,ARR_ELEMENTS]
  sub x9,sp,x0,lsl 4
  add x9,x9,STACK_BUDGET
  cmp x9,BP
  b.LO Lthrow_stack
  stp x1,x2,[sp,-16]!
  mov x9,x0
  cbz x9,2f
1:
  ldr x10,[x3],8
  stp x10,x10,[sp,-16]!
  subs x9,x9,1
  b.NE 1b
2:
  mov x1,sp
  bl Lsuper_bind
  mov sp,PC
  mov ACC,x0
  ldp PC,x30,[sp],16
  ret

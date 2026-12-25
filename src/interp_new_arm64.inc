// Records of INSTANCE_LIST, see Lclass_fields.
#define FIELD_NEXT  0
#define FIELD_KEY   8
#define FIELD_VALUE 16
#define FIELD_KIND  24   // followed by the extra initializers
#define HAS_FIELDS_BIT 6
#define DERIVED_BIT 8
#define NO_DIRECT_DERIVED (ESCAPES+LEXICAL+METHOD+BOUND+TARGET_FLAGS+GENERATOR+RETURNS_CALL)

// new: the callee frame is laid out as for a call.
Linterp_new:
  ldrsh x9,[PC],2
  ldrh w10,[PC],IC_NEW-2
  interp_save
  add x11,K,x9,lsl 3
Linterp_new_again:
  mov x9,0
  bl Linterp_new_this
  b.NE Linterp_new_generic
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
  cbnz x15,3f
0:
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
  b.EQ 1f
  tbz x16,0,2f
  // Link a cell with this closed function to the blocks of the caller. A
  // caller in an imported module has none.
  ands x15,x15,-2
  b.EQ 2f
  stp x9,x10,[sp,-64]!
  stp x11,x12,[sp,16]
  stp x13,x14,[sp,32]
  str x15,[sp,48]
  mov C,32
  bl Lallocate_cell
  ldr x15,[sp,48]
  ldp x13,x14,[sp,32]
  ldp x11,x12,[sp,16]
  ldp x9,x10,[sp],64
  ldr x16,[x15,8]
  stp x15,x16,[C]
  stp x14,xzr,[C,16]
  str C,[x15,8]
  cbz x16,1f
  str C,[x16]
1:
  str x14,[x9]
  b Linterp_call
2:
  mov x15,-1
  str x15,[x9]
  b Linterp_call
3:
  // Before it was fused, a default constructor called that of its parent.
  sub x17,x16,S
  cmp x17,x24
  b.HS 2b
  ldr x17,[x11,FRAME_CALLEE]
4:
  eor x17,x17,FUNCTION_TAG
  ldr x16,[x17,8]
  cmp x16,x15
  b.EQ 0b
  ldr x16,[x16,FNDESC_FUSED]
  cmp x16,x15
  b.EQ 0b
  sub x12,x16,S
  cmp x12,x24
  b.HS 2b
  ldr x16,[x16,ENTRY_PC]
  adr x12,Lclass_default
  cmp x16,x12
  b.NE 2b
  ldr x17,[x17,PROTO]
  b 4b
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
  bl Linterp_new_fused
  b.EQ Linterp_new_again
  bl Linterp_new_derived
  b.NE 3f
  interp_next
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
// A constructor returned a value below ArrTag. Only built-in functions
// replace the new object.
Linterp_new_primitive:
  mov A,ACC
  bl Lis_object
  b.HS 1f
  ldursh x9,[PC,-2]
  add x9,K,x9,lsl 3
  ldr ACC,[x9,FRAME_THIS]
1:
  interp_next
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
Linterp_jit_new_again:
  bl Linterp_new_this
  b.NE 3f
2:
  mov x0,x9
  ret x23
3:
  ldr x12,[x11,FRAME_CALLEE]
  add x13,JS_TAG,ArrayCtor
  cmp x12,x13
  ccmp x10,0,0,EQ
  b.NE 1f
  bl Linterp_empty_array
  b 4f
1:
  bl Linterp_new_fused
  mov x9,0
  b.EQ Linterp_jit_new_again
  // x23 is the return address here and the result there.
  str x23,[sp,-16]!
  bl Linterp_new_derived
  ldr x23,[sp],16
  b.EQ 4f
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
  b.EQ Linterp_new_instance
0:
  sub x14,x13,S
  cmp x14,x24
  b.HS Linterp_new_miss
  ldr x14,[x13,8]
  ldr x15,[x14,ENTRY_PC]
  adr x16,Linterp_enter
  cmp x15,x16
  ldr x15,[x14,FLAGS]
  b.EQ 10f
  // A base class without private methods makes a plain object.
  adr x16,Linterp_class_enter
  ldr x0,[x14,ENTRY_PC]
  cmp x0,x16
  b.NE 13f
  ldr x0,[x13,INSTANCE_LIST]
  cbz x0,10f
  mov x15,x30
  bl Linterp_check_fields
  mov x30,x15
  b.NE Linterp_new_miss
  ldr x15,[x14,FLAGS]
  // A plan only covers the constructor.
  cbz x9,10f
  cbz x11,Linterp_new_miss
  mov x9,0
  b Linterp_validate_this
13:
  tbz x15,DERIVED_BIT,Linterp_new_miss
  cbz x9,14f
  cbz x11,Linterp_new_miss
  mov x9,0
  b Linterp_validate_this
14:
  mov x15,x30
  mov x7,x13
  bl Linterp_default_parent
  mov x30,x15
  b.NE Linterp_new_miss
  b 11f
10:
  mov x16,LEXICAL+METHOD+BOUND+DERIVED+NEED_TARGET+GENERATOR+RETURNS_CALL
  movk x16,(ASYNC_BODY+ASYNC_GEN)>>16,lsl 16
  tst x15,x16
  b.NE Linterp_new_miss
11:
  ldr x0,[x13]
  far_addr x1,Lproto_key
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
  ldr x16,[S,MEMBER_EPOCH]
  stp x12,x16,[x17]
  stp x0,x15,[x17,16]
  b Linterp_new_instance
22:
  // Inherited inline fields are writable. Check dictionaries for setters
  // and other descriptors that would prevent an ordinary field addition.
  ldr x1,[S,REALM_ROOT]
  cmp x1,S
  b.NE Linterp_new_fallback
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
  sub G,G,1
  cmp G,4
  b.HS 5f
  // Prototype defaults can become own data fields after construction.
  eor C,x15,OBJECT_TAG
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
21:
  add F,S,SHAPE_ROOTS
  add F,F,24
  add G,F,G,lsl 5
  stp x15,G,[E]
3:
  ldr B,[G,-16]
  add B,B,32
  orr x17,x17,G
4:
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
5:
  // Five to eight fields fit the default. Round a larger count up.
  sub F,G,SHAPE_FIELDS
  cmp F,MAX_SHAPE_FIELDS-SHAPE_FIELDS
  b.HS 4b
  clz G,G
  eor G,G,63
  b 21b
Linterp_new_miss:
  cmp S,0
  ret

// Accept field initializers that need nothing from the runtime: functions
// that define their fields themselves.
// In: x0 = first record, x14 = descriptor of the class
// Out: EQ and HAS_FIELDS in the flags, or NE
// Clobbers: x0-x3, x16 and flags. Preserves: all others
Linterp_check_fields:
  adr x16,Linterp_enter
1:
  ldp x1,x2,[x0,FIELD_KEY]
  cbnz x1,2f
  ldp x3,x1,[x0,FIELD_KIND]
  cbnz x1,2f
  and x3,x3,7
  cmp x3,3
  b.LO 3f
  eor x2,x2,FUNCTION_TAG
  sub x3,x2,S
  cmp x3,x24
  b.HS 2f
  ldr x2,[x2,8]
  ldr x2,[x2,ENTRY_PC]
  cmp x2,x16
  b.NE 3f
  ldr x0,[x0,FIELD_NEXT]
  cbnz x0,1b
  ldr x1,[x14,FLAGS]
  orr x1,x1,HAS_FIELDS
  str x1,[x14,FLAGS]
  cmp x0,x0
  ret
2:
  cmp sp,0
3:
  ret

// Find the constructor that a chain of default derived ones without fields
// forwards to. It must make a plain object and not read new.target.
// In: x7 = closure of a default derived constructor
// Out: EQ with x7 = closure and x8 = descriptor, or NE
// Clobbers: x0-x6, x16 and flags. Preserves: all others
Linterp_default_parent:
  adr x5,Lclass_default
  adr x6,Linterp_enter
  adr x3,Linterp_class_enter
1:
  ldr x0,[x7,INSTANCE_LIST]
  cbnz x0,8f
  ldr x7,[x7,PROTO]
  eor x7,x7,FUNCTION_TAG
  sub x0,x7,S
  cmp x0,x24
  b.HS 8f
  ldr x8,[x7,8]
  ldr x0,[x8,ENTRY_PC]
  ldr x4,[x8,FLAGS]
  cmp x0,x5
  b.NE 2f
  tbnz x4,DERIVED_BIT,1b
  b 9f
2:
  cmp x0,x6
  ccmp x0,x3,4,NE
  b.NE 9f
  mov x16,LEXICAL+METHOD+BOUND+DERIVED+NEED_TARGET+GENERATOR+RETURNS_CALL
  movk x16,(ASYNC_BODY+ASYNC_GEN+FUSED_TARGET)>>16,lsl 16
  tst x4,x16
  b.NE 9f
  tst x4,IS_CLASS
  b.EQ 7f
  ldr x0,[x7,INSTANCE_LIST]
  cbz x0,7f
  stp x30,x14,[sp,-16]!
  mov x14,x8
  bl Linterp_check_fields
  ldp x30,x14,[sp],16
  ret
7:
  cmp x0,x0
  ret
8:
  cmp sp,0
9:
  ret

// Make the instance, then run its initializers before the constructor. The
// parent replaces a default derived constructor in the callee frame.
// In: x0 = prototype property, x11 = callee frame, x12 = constructor,
//     x13 = closure, x14 = its descriptor, x15 = prototype
// Out: EQ with this in the callee frame, x13 = closure and x14 = descriptor
//      to call, or NE before any effect
// Clobbers: x0-x8, x12, x16, x17. Preserves: x9-x11, x15 and x18-x29
Linterp_new_instance:
  ldr x16,[x14,FLAGS]
  mov x8,DERIVED+HAS_FIELDS
  tst x16,x8
  b.EQ Linterp_new_shape
  // The attempt to fuse a base class is over: run its initializers.
  ldr x8,[x14,FNDESC_FUSED]
  cmn x8,1
  b.NE 2f
  tbnz x16,HAS_FIELDS_BIT,1f
2:
  stp x9,x10,[sp,-64]!
  stp x11,x12,[sp,16]
  stp x13,x15,[sp,32]
  stp x0,x30,[sp,48]
  mov A,x13
  bl Lfuse_warm
  mov x16,A
  ldp x9,x10,[sp]
  ldp x11,x12,[sp,16]
  ldp x13,x15,[sp,32]
  ldp x0,x30,[sp,48]
  add sp,sp,64
  ldr x14,[x13,8]
  cbnz x16,Linterp_new_shape
  ldr x16,[x14,FLAGS]
  tbnz x16,HAS_FIELDS_BIT,1f
  stp x30,x0,[sp,-16]!
  mov x7,x13
  bl Linterp_default_parent
  ldp x30,x0,[sp],16
  b.NE Linterp_new_miss
  mov x13,x7
  mov x14,x8
  orr x12,x13,FUNCTION_TAG
  str x12,[x11,FRAME_CALLEE]
  ldr x16,[x14,FLAGS]
  tbz x16,HAS_FIELDS_BIT,Linterp_new_shape
1:
  str x30,[sp,-64]!
  bl Linterp_new_shape
  stp x9,x10,[sp,8]
  stp x11,x13,[sp,24]
  stp x14,x15,[sp,40]
  ldr x0,[x11,FRAME_THIS]
  ldr x1,[x13,INSTANCE_LIST]
  bl Linterp_run_fields
  ldp x9,x10,[sp,8]
  ldp x11,x13,[sp,24]
  ldp x14,x15,[sp,40]
  ldr x30,[sp],64
  cmp x0,x0
  ret

// In: x0 = instance, x1 = records that Linterp_check_fields accepted
// Clobbers: every register not preserved
// Preserves: P, K, J, S, R, x24-x29
Linterp_run_fields:
  stp x30,x0,[sp,-32]!
1:
  str x1,[sp,16]
  ldr x0,[sp,8]
  ldr x11,[x1,FIELD_VALUE]
  eor x13,x11,FUNCTION_TAG
  ldr x14,[x13,8]
  bl Linterp_enter_getter
  ldr x1,[sp,16]
  ldr x1,[x1,FIELD_NEXT]
  cbnz x1,1b
  ldr x30,[sp],32
  ret

// super(...) for both tiers.
// In: x9 = register of the superclass below the one of the dispatch frame,
//     ACC = array of arguments, INTERP_PC
// Out: ACC = x0 = this
// Clobbers: every register not preserved. Preserves: P, K, J, S, x24-x29
Linterp_jit_super_call:
  stp PC,x30,[sp,-16]!
  add x10,K,x9,lsl 3
  ldp x1,x2,[x10]
  bl Linterp_super_direct
  b.EQ 3f
  mov PC,sp
  eor x3,ACC,ARRAY_TAG
  ldr x0,[x3,ARR_LENGTH]
  ldr x3,[x3,ARR_ELEMENTS]
  sub x9,sp,x0,lsl 4
  add x9,x9,STACK_BUDGET
  cmp x9,BP
  b.LO Lthrow_limit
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
3:
  mov x0,ACC
  ldp PC,x30,[sp],16
  ret

// Call an ordinary parent constructor of this realm from super(). Lsuper_bind
// does the same for any parent. Lderived_body left the receiver below the
// locals of the dispatch frame.
// In: x1 = parent, x2 = dispatch frame, ACC = array of arguments, INTERP_PC
// Out: EQ with ACC = this, or NE before any effect
// Clobbers: every register not preserved. Preserves: P, K, J, S, x24-x29.
//   x1, x2 and ACC on NE
#define SUPER_FRAME      64
#define SUPER_DISPATCH   32
#define SUPER_THIS       40
#define SUPER_PARENT     48
Linterp_super_direct:
  eor x13,x1,FUNCTION_TAG
  sub x14,x13,S
  cmp x14,x24
  b.HS 8f
  // Skip default constructors without fields.
  adr x5,Lclass_default
0:
  ldr x14,[x13,8]
  ldr x9,[x14,ENTRY_PC]
  ldr x15,[x14,FLAGS]
  cmp x9,x5
  b.NE 11f
  tbz x15,DERIVED_BIT,8f
  ldr x9,[x13,INSTANCE_LIST]
  cbnz x9,8f
  ldr x13,[x13,PROTO]
  eor x13,x13,FUNCTION_TAG
  sub x14,x13,S
  cmp x14,x24
  b.LO 0b
  b 8f
11:
  adr x16,Linterp_enter
  adr x17,Linterp_class_enter
  cmp x9,x16
  ccmp x9,x17,4,NE
  b.NE 9f
  tbnz x15,DERIVED_BIT,Linterp_super_derived
  mov x16,LEXICAL+METHOD+BOUND+DERIVED+NEED_TARGET+GENERATOR+RETURNS_CALL
  movk x16,(ASYNC_BODY+ASYNC_GEN+FUSED_TARGET)>>16,lsl 16
  tst x15,x16
  b.NE 9f
  // A second call must fail after the parent has run.
  ldr x9,[x2,RECEIVER]
  cmp x9,JS_TAG
  b.NE 9f
  eor x3,ACC,ARRAY_TAG
  ldr x10,[x3,ARR_LENGTH]
  cmp x10,ARRAY_CALL_MAX
  b.HI 9f
  mov x4,0
  tst x15,IS_CLASS
  b.EQ 1f
  ldr x4,[x13,INSTANCE_LIST]
  cbz x4,1f
  stp x30,x1,[sp,-32]!
  stp x2,x4,[sp,16]
  mov x0,x4
  bl Linterp_check_fields
  ldp x2,x4,[sp,16]
  ldp x30,x1,[sp],32
  b.NE 9f
1:
  ldr x9,[x2,SELF]
  eor x9,x9,FUNCTION_TAG
  ldr x9,[x9,8]
  ldr x9,[x9,FRAME_SIZE]
  add x9,x2,x9
  ldur x5,[x9,-8]
  stp x30,P,[sp,-SUPER_FRAME]!
  stp x2,x5,[sp,SUPER_DISPATCH]
  orr x1,x13,FUNCTION_TAG
  stp x1,ACC,[sp,SUPER_PARENT]
  cbz x4,2f
  mov x0,x5
  mov x1,x4
  bl Linterp_run_fields
2:
  ldp x0,x12,[sp,SUPER_THIS]
  ldr x3,[sp,SUPER_PARENT+8]
  eor x3,x3,ARRAY_TAG
  bl Linterp_call_array
  mov x0,ACC
  cmp x0,ARRAY_TAG
  b.HS 5f
  bl Lis_object
  b.HS 5f
  ldr x0,[sp,SUPER_THIS]
5:
Linterp_super_bind:
  ldr x2,[sp,SUPER_DISPATCH]
  ldr x9,[x2,RECEIVER]
  cmp x9,JS_TAG
  b.NE Lthrow_reference_error
  // Bind before running fields: an initializer can call an escaped arrow.
  str x0,[x2,RECEIVER]
  str x0,[K,FRAME_THIS]
  mov ACC,x0
  ldr x13,[x2,SELF]
  eor x13,x13,FUNCTION_TAG
  fused_fields x1,x13,x3
  cbz x1,6f
  ldr x14,[x13,8]
  str x1,[sp,SUPER_PARENT]
  mov x0,x1
  bl Linterp_check_fields
  ldr x1,[sp,SUPER_PARENT]
  mov x0,ACC
  b.NE 51f
  bl Linterp_run_fields
  b 6f
51:
  bl Lclass_fields
6:
  ldp x30,P,[sp],SUPER_FRAME
  cmp x0,x0
  ret
8:
  cmp sp,0
9:
  ret

// The parent is a derived class itself. It binds this and runs its fields.
Linterp_super_derived:
  imm32 x16,NO_DIRECT_DERIVED
  tst x15,x16
  b.NE 9b
  ldr x9,[x2,RECEIVER]
  cmp x9,JS_TAG
  b.NE 9b
  eor x3,ACC,ARRAY_TAG
  ldr x10,[x3,ARR_LENGTH]
  ldr x3,[x3,ARR_ELEMENTS]
  cmp x10,ARRAY_CALL_MAX
  b.HI 9b
  ldr x9,[x2,SELF]
  eor x9,x9,FUNCTION_TAG
  ldr x9,[x9,8]
  ldr x9,[x9,FRAME_SIZE]
  add x9,x2,x9
  ldp x5,x0,[x9,-16]
  stp x30,P,[sp,-SUPER_FRAME]!
  stp x2,x0,[sp,SUPER_DISPATCH]
  mov x4,8
  bl Linterp_enter_derived
  b Linterp_super_bind

// Call a local bytecode closure with the elements of a short private dense
// array. The frame goes below everything on the stack.
// In: x0 = this, x12 = closure, x3 = raw array of at most ARRAY_CALL_MAX,
//     INTERP_PC
// Out: ACC = result
// Clobbers: every register not preserved. Preserves: P, K, J, S, x24-x29
Linterp_call_array:
  ldr x9,[K,FRAME_SP]
  ldr x10,[S,INTERP_PC]
  stp x30,P,[sp,-48]!
  stp PC,x9,[sp,16]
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
  ldp PC,x9,[sp,16]
  ldr x10,[sp,32]
  str x9,[K,FRAME_SP]
  str x10,[S,INTERP_PC]
  ldp x30,P,[sp],48
  ret
3:
  orr PC,x30,1
  eor x13,x12,FUNCTION_TAG
  ldr x14,[x13,8]
  b Linterp_call

// In: x12 = constructor
// Out: EQ if it is a derived class that has just been fused, else NE
// Clobbers: every register not preserved
// Preserves: x10-x12, P, K, J, S, x23-x29
Linterp_new_fused:
  stp x10,x11,[sp,-32]!
  stp x12,x30,[sp,16]
  eor A,x12,FUNCTION_TAG
  sub x9,A,S
  cmp x9,x24
  mov x9,A
  mov A,0
  b.HS 1f
  mov A,x9
  bl Lfuse_warm
1:
  cmp A,1
  ldp x12,x30,[sp,16]
  ldp x10,x11,[sp],32
  ret

#define DERIVED_PAIR  48
#define DERIVED_FRAME 64
// Construct with a derived class of this realm.
// In: x12 = constructor, x10 = argument count, x11 = callee frame, INTERP_PC
// Out: EQ with x0 = ACC = object, or NE before any effect
// Clobbers: every register not preserved. Preserves: P, K, J, S, x24-x29.
//   x10-x12 on NE
Linterp_new_derived:
  eor x13,x12,FUNCTION_TAG
  sub x14,x13,S
  cmp x14,x24
  b.HS 8f
  mov x7,x13
  adr x5,Lclass_default
  adr x6,Linterp_class_enter
1:
  // Skip default constructors without fields.
  ldr x14,[x7,8]
  ldr x0,[x14,ENTRY_PC]
  ldr x4,[x14,FLAGS]
  tbz x4,DERIVED_BIT,8f
  cmp x0,x5
  b.NE 2f
  ldr x0,[x7,INSTANCE_LIST]
  cbnz x0,8f
  ldr x7,[x7,PROTO]
  eor x7,x7,FUNCTION_TAG
  sub x0,x7,S
  cmp x0,x24
  b.LO 1b
  b 8f
2:
  cmp x0,x6
  b.NE 9f
  imm32 x16,NO_DIRECT_DERIVED
  tst x4,x16
  b.NE 9f
  far_addr x1,Lproto_key
  ldr x0,[x13]
3:
  cbz x0,8f
  ldp x2,x15,[x0,8]
  cmp x2,x1
  b.EQ 4f
  ldr x0,[x0]
  b 3b
4:
  ldr x2,[x0,24]
  tst x2,~WRITABLE
  b.NE 9f
  eor x2,x15,OBJECT_TAG
  sub x2,x2,S
  cmp x2,x24
  b.HS 8f
  // Allocate the instance and learn its size like Lconstruct, whose record
  // of the constructor and the receiver starts at DERIVED_PAIR.
  stp x30,x10,[sp,-DERIVED_FRAME]!
  stp x11,x7,[sp,16]
  str x14,[sp,32]
  str x12,[sp,DERIVED_PAIR]
  add R,sp,DERIVED_PAIR
  bl Lfresh_instance
  ldp x30,x10,[sp]
  ldp x11,x13,[sp,16]
  ldr x14,[sp,32]
  ldp x5,x0,[sp,DERIVED_PAIR]
  sub x3,x11,8
  mov x4,-8
  bl Linterp_enter_derived
  add R,sp,DERIVED_PAIR
  bl Llearn_layout
  mov ACC,x0
  ldr x30,[sp],DERIVED_FRAME
  cmp x0,x0
  ret
8:
  cmp sp,0
9:
  ret

// Run a derived constructor. One frame serves as the dispatch frame that
// super reads and as the caller of the bytecode. It has no code, which tells
// Linterp_caught and js_walk to skip it.
// In: x0 = instance for the base class, x5 = new.target, x13 = closure,
//     x14 = descriptor, x10 = argument count, x3 = first argument,
//     x4 = distance to the next one, INTERP_PC
// Out: EQ with x0 = ACC = object
// Clobbers: every register not preserved. Preserves: P, K, J, S, x24-x29
Linterp_enter_derived:
  ldr x9,[x14,FRAME_SIZE]
  stp x30,P,[sp,-32]!
  str PC,[sp,16]
  sub x6,sp,x9
  ldr x1,[x13,32]
  orr x12,x13,FUNCTION_TAG
  ldr x7,[S,INTERP_PC]
  stp x1,JS_TAG,[x6,PARENT]
  stp x12,JS_TAG,[x6,SELF]
  stp x7,K,[x6,FRAME_RETURN]
  stp xzr,x6,[x6,FRAME_ARGC]
  stp xzr,xzr,[x6,FRAME_CONSTS]
  add x7,x6,x9
  stp x5,x0,[x7,-16]
  mov K,x6
  sub x11,x6,FRAME_BYTES
  sub x9,x11,x10,lsl 3
  and x9,x9,-16
  mov sp,x9
  stp JS_TAG,x12,[x11,FRAME_THIS]
  mov x9,x11
  mov x7,x10
1:
  cbz x7,2f
  ldr x5,[x3]
  add x3,x3,x4
  str x5,[x9,-8]!
  sub x7,x7,1
  b 1b
2:
  bl 7f
  // K is the dispatch frame again. A constructor without a result gives this.
  mov x0,ACC
  mov x3,0
  cmp x0,ARRAY_TAG
  b.HS 4f
  cmp x0,JS_TAG
  b.EQ 3f
  bl Lcallable
  b.EQ 4f
  mov x3,1
  b 4f
3:
  ldr x0,[K,RECEIVER]
  cmp x0,JS_TAG
  cset x3,EQ
  lsl x3,x3,1
4:
  mov ACC,x0
  ldr x1,[K,SELF]
  eor x1,x1,FUNCTION_TAG
  ldr x1,[x1,8]
  ldr x1,[x1,FRAME_SIZE]
  add x1,K,x1
  ldp x7,K,[K,FRAME_RETURN]
  str x7,[S,INTERP_PC]
  str K,[S,INTERP_TOP]
  mov sp,x1
  ldr PC,[sp,16]
  ldp x30,P,[sp],32
  cbnz x3,5f
  cmp x0,x0
  ret
5:
  tbnz x3,1,6f
  b Lthrow_type_error
6:
  b Lthrow_reference_error
7:
  orr PC,x30,1
  b Linterp_call

// The length of a string or of an arguments object without descriptors.
// Machine code makes no guess of an array here.
Linterp_length_other:
  eor x1,x0,OBJECT_TAG
  sub x2,x1,S
  cmp x2,x24
  b.HS 1f
  ldr x2,[x1,OBJ_KIND]
  cmp x2,Arguments
  b.NE Linterp_get_miss
  ldp x2,x1,[x1,ARG_FRAME]
  cbz x2,Linterp_get_miss
  ucvtf d0,x1
  fmov ACC,d0
  bl Linterp_arguments_learned
  add PC,PC,IC_GET
  interp_next
1:
  lsr x9,x0,48
  mov w10,0xfffa
  cmp w9,w10
  b.NE Linterp_get_miss
  mov x1,StrTag
  eor x1,x0,x1
  bl Lstring_length
  mov ACC,x0
  sub x15,PC,2
  bl Linterp_nospec_mark
  add PC,PC,IC_GET
  interp_next
Linterp_get_kind:
  ldrsh x9,[PC]
  ldr x0,[K,x9,lsl 3]
  eor x1,x0,OBJECT_TAG
  sub x2,x1,S
  cmp x2,x24
  b.HS Linterp_get_miss
  ldp x12,x15,[x1]
  ldr x13,[x1,PROTO]
  ldp x14,x16,[PC,8]
  ldr x17,[PC,24]
  cbz x14,1f
  sub x12,x12,x1
1:
  cmp x13,x16
  ccmp x12,x14,0,EQ
  ccmp x15,x17,0,EQ
  b.NE Linterp_get_miss
  b Linterp_get_guards
// Read the property and learn where it was.
Linterp_get_typed_info:
  cmp x16,362
  b.EQ 1f
  b.HI 2f
  ldp x10,x9,[x1,TYPED_KIND]
  far_addr x11,Ltyped_sizes
  sub x10,x10,Float16View
  ldrb w11,[x11,x10]
  mul x9,x9,x11
  b Linterp_get_typed_number
1:
  ldrb w10,[x1,TYPED_BAD]
  ldr x9,[x1,TYPED_OFFSET]
  cmp w10,0
  csel x9,x9,xzr,EQ
  b Linterp_get_typed_number
2:
  ldr ACC,[x1,TYPED_BUFFER]
  b Linterp_get_typed_done
// Save the operand PC in INTERP_PC. The first signed operand indexes the
// receiver slot from K. Only a normal return moves x0 to ACC and skips IC_GET.
// A throw reaches Linterp_caught with the saved PC.
Linterp_get_miss:
  ldurh w9,[PC,-2]
  cmp w9,OP_GetNamedSame
  b.NE 2f
  ldr x9,[PC,IC_GET_SUPER]
  cbnz x9,Linterp_get_super
2:
  interp_save
  ldrsh x9,[PC]
  ldr x0,[K,x9,lsl 3]
  bl Linterp_get_shared
  b.EQ 1f
  bl Linterp_get_accessor
  b.EQ 1f
  bl Linterp_get_teach
  bl Linterp_code_stale
1:
  mov ACC,x0
  add PC,PC,IC_GET
  interp_next
Linterp_get_super:
  interp_save
  mov x1,PC
  ldrsh x9,[PC]
  ldr x0,[K,x9,lsl 3]
  bl Linterp_super_named
  bl Linterp_code_stale
  mov ACC,x0
  add PC,PC,IC_GET
  interp_next
// Read super.name. If the prototype itself has the property as plain data, the
// instruction becomes a GetNamedSame, which every tier has code for.
// In: x0 = prototype of the home object, x1 = operands, K = frame
// Out: x0 = value, w15 = bit 31 if the instruction has changed
// Clobbers: every register not preserved. Preserves: P, K, J, S, x24-x29
Linterp_super_named:
  stp x30,x1,[sp,-32]!
  str x0,[sp,16]
  mov C,x0
  ldrh w9,[x1,2]
  ldr x10,[K,FRAME_CONSTS]
  ldr A,[x10,x9,lsl 3]
  bl Linterp_super_value
  ldr x4,[sp,8]
  mov w12,OP_GetSuper
  // An object or a function of this realm. A shape has no fixed slot.
  ldr x5,[sp,16]
  eor C,x5,FUNCTION_TAG
  sub x6,C,S
  cmp x6,x24
  b.LO 1f
  eor C,x5,OBJECT_TAG
  sub x6,C,S
  cmp x6,x24
  b.HS 3f
  ldr x6,[C,OBJ_KIND]
  cbnz x6,3f
1:
  ldr x6,[C]
  cbz x6,3f
  str x0,[sp,24]
  ldrh w9,[x4,2]
  ldr x10,[K,FRAME_CONSTS]
  ldr B,[x10,x9,lsl 3]
  and B,B,0xffffffffffff
  bl Lscan_linear
  ldr x0,[sp,24]
  ldr x4,[sp,8]
  ldr x5,[sp,16]
  mov w12,OP_GetSuper
  cbz D,3f
  ldp x6,x7,[D,PROP_VALUE]
  tst x7,-1-WRITABLE-ENUMERABLE-CONFIG
  b.NE 3f
  add x7,JS_TAG,ArrayHole
  cmp x6,x7
  b.EQ 3f
  ldr x6,[S,MEMBER_EPOCH]
  str w6,[x4,4]
  ldr x6,[C,OBJ_KIND]
  stp x6,x5,[x4,8]
  add x6,D,PROP_VALUE
  str x6,[x4,24]
  mov x6,1
  str x6,[x4,IC_GET_SUPER]
  mov w12,OP_GetNamedSame
3:
  ldurh w9,[x4,-2]
  sturh w12,[x4,-2]
  cmp w9,w12
  cset w15,NE
  lsl w15,w15,31
  ldp x30,x1,[sp],32
  ret
// A data property of a prototype: see the record that Linterp_get_learn fills.
Linterp_get_chain:
  ldrsh x9,[PC]
  ldp x11,x12,[PC,8]
  ldr x0,[K,x9,lsl 3]
  eor x1,x0,OBJECT_TAG
  sub x2,x1,S
  cmp x2,x24
  b.HS Linterp_get_miss
  ldp x13,x14,[x1,8]
  ldr x15,[x1]
  cmp x13,x11
  ccmp x14,x12,0,EQ
  ccmp x15,0,0,EQ
  b.NE Linterp_get_miss
Linterp_get_guards:
  ldr w13,[PC,4]
  ldr x14,[S,MEMBER_EPOCH]
  ldr x15,[PC,32]
Linterp_chain_epoch:
  cmp w13,w14
  b.NE Linterp_get_miss
  ldp x16,x17,[x15],16
  cbz x17,2f
  ldr w9,[x15,IC_CHAIN_TRACKED-16]
  cbnz w9,2f
1:
  ldr x9,[x15],24
  ldp x10,x11,[x15,-16]
  ldp x12,x13,[x9]
  cmp x10,x12
  ccmp x11,x13,0,EQ
  b.NE Linterp_get_miss
  subs x17,x17,1
  b.NE 1b
2:
  ldr ACC,[x16]
  add PC,PC,IC_GET
  interp_next
// An array without own properties: the guards start at Array.prototype.
Linterp_get_array:
  ldrsh x9,[PC]
  ldr x0,[K,x9,lsl 3]
  eor x1,x0,ARRAY_TAG
  sub x2,x1,S
  cmp x2,x24
  b.HS Linterp_get_miss
  ldr x9,[x1,24]
  cbnz x9,Linterp_get_miss
  b Linterp_get_guards
// One dictionary or function: the guards start at the receiver.
Linterp_get_one:
  ldrsh x9,[PC]
  ldr x11,[PC,16]
  ldr x0,[K,x9,lsl 3]
  cmp x0,x11
  b.NE Linterp_get_miss
  b Linterp_get_guards
// A function with only the first properties it was made with. A new
// property becomes the head of the list, without the mark. The guards
// start at the prototype.
Linterp_get_fn:
  ldrsh x9,[PC]
  ldr x11,[PC,16]
  ldr x0,[K,x9,lsl 3]
  eor x1,x0,FUNCTION_TAG
  sub x2,x1,S
  cmp x2,x24
  b.HS Linterp_get_miss
  ldr x12,[x1]
  ldr x13,[x1,PROTO]
  cbz x12,Linterp_get_miss
  ldr x12,[x12,PROP_SETTER]
  cmp x13,x11
  ccmp x12,FIRST_OWN,0,EQ
  b.NE Linterp_get_miss
  b Linterp_get_guards
// x0 = receiver, x1 = address of the key. Many layouts can share an inherited
// method. Try its guarded slot before looking for an own field.
Linterp_get_mega:
  mov x9,x0
  ldr x0,[x1]
  mov x1,x9
  entry
  member_slot 4f
  ldp x9,x10,[D,PROP_VALUE]
  bic x11,x10,WRITABLE+ENUMERABLE+CONFIG
  cbnz x11,5f
  mov x0,x9
  leave
5:
  mov x11,D
  mov R,A
  mov x0,B
  bl Linterp_call_getter
  b.EQ Lreturn_value
  mov B,x0
  mov A,R
4:
  eor x2,x1,OBJECT_TAG
  sub x9,x2,S
  cmp x9,x24
  b.HS 3f
  ldr x3,[x2,8]
  lsr x9,x3,48
  compare_shape x9
  b.NE 3f
  mov R,x1
  mov x1,x0
  untag_key x1
  bl Lshape_find
  mov x1,R
  cbz x3,3f
  bl Linterp_field_offset
  b.EQ 1f
  ldr x2,[x2,32]
1:
  ldr x0,[x2,x3]
  leave
3:
  // x0 = tagged key, x1 = receiver
  mov R,x0
  mov x0,x1
  and x1,R,0xffffffffffff
  bl Linterp_inherited
  b.EQ Lreturn_value
  // Named keys are flat. Lbinary resumes after the member probe.
  str x1,[S,SITE_KEY]
  stp x0,x1,[sp,-16]!
  mov x1,x0
  mov x0,R
  mov x2,At
  bl Lbinary
  ldp x1,x2,[sp],16
  bl Linterp_inherit_fill
  leave
// Turn the key address from Lshape_find into a byte offset for object x2.
// x9 = kind, x3 = offset, EQ for inline storage.
Linterp_field_offset:
  ldr x9,[x2,8]
Linterp_shape_offset:
  and x10,x9,0xffffffffffff
  ldr x11,[x10]
  shape_keys x10,x11
  sub x3,x3,x10
  add x3,x3,24
  lsr x10,x9,48
  cmp x10,SHAPE_KIND
  b.EQ 1f
  sub x3,x3,32
1:
  ret
// The baseline reads dictionary epochs and slot addresses dynamically.
// A refreshed epoch alone changes none of the code it emits.
.macro interp_get_feedback
  ldurh w9,[PC,-2]
  cmp w9,OP_GetTypedField
  mov w10,OP_GetNamedOutline
  ccmp w9,w10,4,NE
  b.NE 980f
  ldr x10,[PC,8]
  b 984f
980:
  cmp w9,OP_GetNamedProto
  b.NE 981f
  ldr x10,[PC,24]
  b 984f
981:
  ldp x10,x11,[PC,32]
  cbz x10,982f
  ldr w10,[x10,IC_CHAIN_VERSION]
982:
  cbz x11,984f
  ldr x11,[x11]
  orr x10,x10,x11,lsl 32
984:
.endm
// From machine code: x0 = receiver, x1 = the operands of the instruction.
Linterp_jit_get:
  ldurh w9,[x1,-2]
  // The compiled owner can be older than the interpreter's current slot.
  cmp w9,OP_GetNamedSame
  b.NE 2f
  ldp x10,x11,[x1,16]
  ldr w12,[x1,4]
  ldr w13,[S,MEMBER_EPOCH]
  cmp x0,x10
  ccmp w12,w13,0,EQ
  b.NE 1f
  ldr x0,[x11]
  ret
1:
  ldr x10,[x1,IC_GET_SUPER]
  cbz x10,0f
21:
  stp PC,x30,[sp,-16]!
  bl Linterp_super_named
  bl Linterp_exit_any
  ldp PC,x30,[sp],16
  ret
2:
  cmp w9,OP_GetSuper
  b.EQ 21b
  // The length of a string or of an array needs no lookup.
  cmp w9,OP_GetArrayLength
  b.NE 0f
  lsr x9,x0,48
  mov w10,0xfffa
  cmp w9,w10
  b.NE 1f
  mov x1,StrTag
  eor x1,x0,x1
  b Lstring_length
1:
  eor x9,x0,ARRAY_TAG
  sub x10,x9,S
  cmp x10,x24
  b.HS 3f
  array_length x9,x9,x10
  ucvtf d0,x9
  fmov x0,d0
  ret
3:
  eor x9,x0,OBJECT_TAG
  sub x10,x9,S
  cmp x10,x24
  b.HS 0f
  ldr x10,[x9,OBJ_KIND]
  cmp x10,Arguments
  b.NE 0f
  ldp x10,x9,[x9,ARG_FRAME]
  cbz x10,0f
  ucvtf d0,x9
  fmov x0,d0
  ret
0:
  stp PC,x30,[sp,-16]!
  mov PC,x1
  bl Linterp_get_shared
  b.EQ 1f
  bl Linterp_get_accessor
  b.EQ 1f
  bl Linterp_get_teach
  bl Linterp_exit_any
1:
  ldp PC,x30,[sp],16
  ret
// Linterp_get_learn that sets bit 31 in w15 when the feedback changed.
Linterp_get_teach:
  stp x30,x0,[sp,-32]!
  interp_get_feedback
  stp x9,x10,[sp,16]
  bl Linterp_get_learn
  // Objects with a layout use the shared entries once a site has too many.
  ldr x1,[sp,8]
  lsr x9,x1,48
  mov w10,ObjTag>>48
  cmp w9,w10
  b.EQ 1f
  ldrh w9,[PC,2]
  ldr x10,[K,FRAME_CONSTS]
  ldr x2,[x10,x9,lsl 3]
  and x2,x2,0xffffffffffff
  bl Linterp_inherit_fill
1:
  interp_get_feedback
  ldp x11,x12,[sp,16]
  cmp w9,w11
  ccmp x10,x12,0,EQ
  cset w15,NE
  lsl w15,w15,31
  ldr x30,[sp],32
  ret

#include "interp_invalidate_arm64.inc"
#include "interp_get_learn_arm64.inc"
#include "interp_get_shared_arm64.inc"

// Up to four kinds of receiver: each case is laid out like the operands
// of GetNamedOwn, GetNamedProto or GetNamedChain, with that opcode first.
Linterp_get_poly:
  ldrsh x9,[PC]
  ldr x10,[PC,40]
  ldr x0,[K,x9,lsl 3]
  eor x1,x0,OBJECT_TAG
  sub x2,x1,S
  cmp x2,x24
  b.HS Linterp_get_miss
  ldr x3,[x1,8]
  ldr x11,[x10],8
1:
  cbz x11,Linterp_get_miss
  ldr x12,[x10,8]
  cmp x12,x3
  b.EQ 2f
11:
  add x10,x10,40
  sub x11,x11,1
  b 1b
2:
  ldrh w12,[x10]
  ldr w13,[x10,4]
  cmp w12,OP_GetNamedOwn
  b.NE 31f
  ldr ACC,[x1,x13]
  add PC,PC,IC_GET
  interp_next
31:
  cmp w12,OP_GetNamedOutline
  b.NE 3f
  ldr x14,[x1,32]
  ldr ACC,[x14,x13]
  add PC,PC,IC_GET
  interp_next
3:
  ldr x14,[x1]
  ldr x15,[x1,PROTO]
  ldr x16,[x10,16]
  cmp x15,x16
  b.NE 11b
  cbnz x14,Linterp_get_miss
  cmp w12,OP_GetNamedProto
  b.NE 4f
  eor x16,x16,OBJECT_TAG
  ldr x14,[x10,24]
  ldr x15,[x16,8]
  cmp x14,x15
  b.NE Linterp_get_miss
  ldr ACC,[x16,x13]
  add PC,PC,IC_GET
  interp_next
4:
  ldr x14,[S,MEMBER_EPOCH]
  ldr x15,[x10,32]
  // The outer instruction holds the key. Use its copy in each method
  // record as a counter for branch ordering in the optimizing compiler.
  ldrh w12,[x10,2]
  add w12,w12,1
  sub w12,w12,w12,lsr 16
  strh w12,[x10,2]
  b Linterp_chain_epoch

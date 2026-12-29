// In-bounds read from a rope. Lstring_data sets EQ for one-byte data.
Linterp_rope_char:
  stp x17,x30,[sp,-16]!
  // Read through a view without flattening or spilling the whole frame.
  and x30,x16,0x7fffffffffff
  ldr x30,[x30]
  cmp x30,0
  b.LE 3f
  and x16,x16,0x7fffffffffff
  ldr x17,[x16,8]
  tbnz x17,63,4f
  ldr x17,[x16,16]
  eor x17,x17,x17,lsr 32
  tst x17,0xffffffff
  b.NE 5f
  ldr w17,[x16,8]
  add x16,x30,x17
  ldp x17,x30,[sp],16
  ldrb w16,[x16,x17]
  b 2f
4:
  view_units x30,x17
  mov x16,x30
  ldp x17,x30,[sp],16
  b 1f
5:
  orr x16,x16,0x800000000000
3:
  mov x17,3
  bl Lopt_stub_spill
  ldp x17,x30,[sp],16
  b.NE 1f
  ldrb w16,[x16,x17]
  b 2f
1:
  ldrh w16,[x16,x17,lsl 1]
2:
  cmn xzr,xzr
  ret

// x16 = raw array, allocation size or string header.
// Spill the live registers of both JIT tiers, including the tag registers.

#include "opt_stubs_arm64.inc"

// Array literal: r = first element.
Linterp_array:
  ldrsh x9,[PC],2
  ldrh w10,[PC],2
Linterp_array_stage:
  interp_save
  mov C,91
  cbz x10,3f
  add x11,K,x9,lsl 3
  mov x13,x10
1:
  ldr x0,[x11],-8
  stp x0,x0,[sp,-16]!
  subs x13,x13,1
  b.NE 1b
  mov C,ArrayOf
3:
  mov A,x10
  mov B,sp
  bl Lunary
  ldr x9,[K,FRAME_SP]
  mov sp,x9
  mov ACC,A
  interp_next

#include "interp_set_add_arm64.inc"

// The bits that tell a BigInt from other values
#define BIGINT_MASK 0xffff800000000007

// Set EQ if REG is a BigInt. Clobbers: TMP
.macro quick_test reg,tmp
  eor \tmp,\reg,JS_TAG
  eor \tmp,\tmp,CellBase
  tst \tmp,BIGINT_MASK
.endm

Linterp_get_keyed:
  interp_save
  ldrsh x9,[PC],2
  ldr x1,[K,x9,lsl 3]
  // A typed array takes the form of its element kind.
  mov w12,OP_GetKeyed
  mov w13,OP_GetTyped
  bl Linterp_typed_form
  // Not a plain element read: machine code gets the generic cold path.
  ldurh w14,[PC,-4]
  cmp w14,OP_GetKeyed
  b.NE 1f
  sub x15,PC,4
  bl Linterp_nospec_mark
  // The fast read uses the register of the accumulator.
  mov x0,ACC
  fmov d0,x0
  fcvtzu x17,d0
  ucvtf d1,x17
  fcmp d0,d1
  b.NE 2f
  mov x16,x1
  bl Linterp_element_at
  b.HS 2f
  mov ACC,x16
  interp_next
1:
  mov x0,ACC
2:
  mov x2,At
  bl Lbinary
  mov ACC,x0
  interp_next
// Array elements for optimized code. A miss has no effect.
.macro dense_index receiver,key,miss,other
  fmov d31,\key
  fcvtzs w17,d31
  scvtf d30,w17
  fcmp d30,d31
  b.NE \miss
  mov x16,ArrTag
  eor x16,\receiver,x16
  sub x15,x16,S
  mov x23,SCRIPT_BYTES
  cmp x15,x23
  b.HS \other
  ldp x15,x23,[x16]
  cmp x17,x15
.endm
// In: x13 = left and x14 = right operand
// Out: x23 = result and EQ, or NE unless both are numbers, booleans, null
// or undefined, or both short BigInts
// Clobbers: x15-x17, d30, d31
.macro quick_number name,op,token,cc
Lquick_\name:
  cmp x13,x25
  ccmp x14,x25,2,LO
  fmov d30,x13
  fmov d31,x14
  b.LO 1f
  quick_test x13,x16
  mov x23,\token
  b.EQ Lquick_bigint
  mov x15,x30
  bl Lquick_primitives
  mov x30,x15
  b.HI Linterp_dense_miss
1:
.ifb \cc
  \op d30,d30,d31
  fmov x23,d30
.else
  \op d30,d31
  add x23,x25,2
  cinc x23,x23,\cc
.endif
  cmp x0,x0
  ret
.endm
// The numbers of x13 and x14 in d30 and d31, or HI
Lquick_primitives:
  adr x17,Lquick_values
  subs x16,x13,x25
  b.LO 1f
  cmp x16,3
  b.HI 2f
  ldr d30,[x17,x16,lsl 3]
1:
  subs x16,x14,x25
  b.LO 2f
  cmp x16,3
  b.HI 2f
  ldr d31,[x17,x16,lsl 3]
2:
  ret
.balign 8
Lquick_values:  // undefined, null, false, true
  .quad NaNValue,0,0,0x3ff0000000000000
quick_number AddAny,fadd,43
quick_number SubAny,fsub,45
quick_number MulAny,fmul,42
quick_number DivAny,fdiv,47
quick_number TestLtAny,fcmp,60,MI
quick_number TestGtAny,fcmp,62,GT
quick_number TestLeAny,fcmp,LessEq,LS
quick_number TestGeAny,fcmp,MoreEq,GE
#include "bigint_quick_arm64.inc"

// The same for the conversion of x14 to a number or a string.
Lquick_to_number:
  mov x23,x14
  cmp x14,x25
  b.LO 1f
  adr x17,Lquick_values
  sub x16,x14,x25
  cmp x16,3
  b.HI Linterp_dense_miss
  ldr x23,[x17,x16,lsl 3]
1:
  cmp x0,x0
  ret
Lquick_to_string:
  mov x23,x14
  mov x16,StrTag>>48&65535
  cmp x16,x14,lsr 48
  ret
Lquick_text:
  str x30,[sp,-16]!
  bl Lquick_to_string
  ldr x30,[sp],16
  b.EQ 1f
  add x16,x25,3
  cmp x14,x16
  b.HI 1f
  cmp x0,x0
1:
  ret
// In: x13 = receiver, x14 = key
// Out: x23 = element and EQ, or NE
// Clobbers: x15-x17, d30, d31. x23 on a miss.
Linterp_dense_get:
  dense_index x13,x14,Linterp_text_get,1f
  b.HS Linterp_dense_miss
  ldr x16,[x16,16]
  ldr x23,[x16,x17,lsl 3]
  sub x16,x23,x25
  cmp x16,ArrayHole
  b.EQ Linterp_dense_miss
  array_value x23
Linterp_dense_hit:
  cmp x0,x0
  ret
1:
  local_object x13,Linterp_dense_miss
  mov x15,x30
  bl Linterp_view_at
  mov x23,x16
  mov x30,x15
  b.LO Linterp_dense_hit
Linterp_dense_miss:
  cmp x25,0
  ret
Linterp_text_get:
  tbz x14,63,Linterp_dense_miss
  // An own field of a layout is often in the cache of Lshape_find.
  mov x15,StrTag
  eor x15,x14,x15
  lsr x16,x15,47
  cbnz x16,3f
  local_object x13,3f
  ldr x17,[x16,OBJ_KIND]
  cbz x17,3f
  ldr x23,[x16,NONEXT]
  tbz x23,SLOTS_BIT,31f
  ldrb w23,[x15]
  sub w23,w23,48
  cmp w23,9
  b.LS 3f
31:
  lsr x23,x17,48
  fold_attributes x23
  compare_shape x23
  b.NE 3f
4:
  eor x23,x15,x17,lsr 3
  eor x23,x23,x23,lsr 12
  and x23,x23,4095
  stp x0,x1,[sp,-16]!
  ldr x0,[S,MEMBER_TABLE]
  add x23,x0,x23,lsl 5
  sub x23,x23,SHAPE_CACHE_OFFSET
  ldp x0,x1,[x23]
  eor x1,x1,x17
  tst x1,0xffffffffffff
  ccmp x0,x15,0,EQ
  ldp x0,x1,[x23,16]
  ldr x23,[S,MEMBER_EPOCH]
  ccmp x1,x23,0,EQ
  mov x23,x0
  ldp x0,x1,[sp],16
  b.NE 5f
  cbz x23,8f
  tst x17,1<<OUTLINE_KIND_BIT
  and x15,x17,0xffffffffffff
  b.EQ 6f
  ldr x16,[x16,32]
  sub x16,x16,32
6:
  ldr x17,[x15]
  cmp x17,MAX_SHAPE_FIELDS*8
  b.LS 7f
  ldr x15,[x15,8]
7:
  sub x23,x23,x15
  add x16,x16,24
  ldr x23,[x16,x23]
  b Linterp_dense_hit
5:
  // The cache has only names of compiled code.
  sub x23,x15,S
  cmp x23,COMPACT_SIZE
  b.LO 3f
  ldr x23,[S,HEAP_START]
  cmp x15,x23
  b.HS 3f
  stp x0,x1,[sp,-128]!
  stp x2,x3,[sp,16]
  stp x4,x5,[sp,32]
  stp x6,x7,[sp,48]
  stp x8,x30,[sp,64]
  stp x12,x13,[sp,80]
  stp x14,x15,[sp,96]
  str x16,[sp,112]
  mov B,x15
  mov D,x17
  bl Lshape_find
  ldr x16,[sp,112]
  ldp x14,x15,[sp,96]
  ldp x12,x13,[sp,80]
  ldp x8,x30,[sp,64]
  ldp x6,x7,[sp,48]
  ldp x4,x5,[sp,32]
  ldp x2,x3,[sp,16]
  ldp x0,x1,[sp],128
  ldr x17,[x16,OBJ_KIND]
  b 4b
8:
  // The name is absent or inherited, or has attributes.
  tbnz x17,ATTR_KIND_BIT,3f
  stp x0,x1,[sp,-128]!
  stp x2,x3,[sp,16]
  stp x4,x5,[sp,32]
  stp x6,x7,[sp,48]
  stp x8,x9,[sp,64]
  stp x10,x11,[sp,80]
  stp x12,x30,[sp,96]
  stp x13,x14,[sp,112]
  mov x0,x13
  mov x1,x15
  bl Linterp_inherited
  b.EQ 9f
  ldp B,A,[sp,112]
  bl Ltext_get
  b.NE 9f
  ldp x1,x2,[sp,112]
  and x2,x2,0xffffffffffff
  bl Linterp_inherit_fill
  cmp x0,x0
9:
  mov x23,x0
  ldp x2,x3,[sp,16]
  ldp x4,x5,[sp,32]
  ldp x6,x7,[sp,48]
  ldp x8,x9,[sp,64]
  ldp x10,x11,[sp,80]
  ldp x12,x30,[sp,96]
  ldp x13,x14,[sp,112]
  ldp x0,x1,[sp],128
  ret
3:
  stp x0,x1,[sp,-112]!
  stp x2,x3,[sp,16]
  stp x4,x5,[sp,32]
  stp x6,x7,[sp,48]
  stp x8,x9,[sp,64]
  stp x10,x11,[sp,80]
  stp x12,x30,[sp,96]
  mov A,x14
  mov B,x13
  asr x15,x14,47
  cmn x15,CELL_SIGN
  b.EQ 1f
  bl Ltext_get
2:
  mov x23,A
  ldp x2,x3,[sp,16]
  ldp x4,x5,[sp,32]
  ldp x6,x7,[sp,48]
  ldp x8,x9,[sp,64]
  ldp x10,x11,[sp,80]
  ldp x12,x30,[sp,96]
  ldp x0,x1,[sp],112
  ret
1:
  stp x13,x14,[sp,-16]!
  bl Lsymbol_get
  ldp x13,x14,[sp],16
  b 2b
// Store to a property of the function that Linterp_set_static recorded.
// In: x12 = address of the record, x13 = receiver, x14 = value
// Out: EQ if the value is stored, or NE
// Clobbers: x12, x15-x17, x23
Linterp_static_set:
  ldp x15,x16,[x12]
  ldr x12,[x12,16]
  ldr x17,[S,MEMBER_EPOCH]
  cmp x15,x13
  ccmp x12,x17,0,EQ
  b.NE 1f
  // The tag of a function has all its bits set.
  asr x15,x15,48
  cmn x15,1
  b.NE 1f
  ldp x23,x17,[x16,PROP_VALUE]
  bic x17,x17,ENUMERABLE+CONFIG
  mov x15,ObjTag
  cmp x23,x15
  ccmp x17,WRITABLE,0,LO
  b.NE 1f
  str x14,[x16,PROP_VALUE]
#ifdef YOUNG_BYTES
  str xzr,[S,YOUNG_CLEAN]
#endif
1:
  ret
// Store a number to an integer element of a typed array.
// In: x16 = address of an object, x17 = index, d31 = value
// Out: EQ, or NE without an effect
// Clobbers: x16, x23, d31
Linterp_view_store:
  ldr x23,[x16,OBJ_KIND]
  cmp x23,TypedMarker
  b.NE Linterp_dense_miss
  ldr x23,[x16,TYPED_COUNT]
  cmp x17,x23
  b.HS Linterp_dense_miss
  typed_immutable x16,x23
  b.NE Linterp_dense_miss
  fmov x23,d31
  cmp x23,JS_TAG
  b.HS Linterp_dense_miss
  // The low bits are right unless the conversion saturates.
  fcvtzs x23,d31
  cmn x23,1
  ccmp x23,1,1,VC
  b.VS Linterp_dense_miss
  fmov d31,x23
  ldr x23,[x16,TYPED_KIND]
  ldr x16,[x16,TYPED_DATA]
  sub x23,x23,TypedMarker
  cmp x23,2 // Uint8ClampedArray
  b.LO 1f
  b.EQ Linterp_dense_miss
  cmp x23,4
  b.LS 2f
  cmp x23,6
  b.HI Linterp_dense_miss
  str s31,[x16,x17,lsl 2]
  b Linterp_dense_hit
1:
  str b31,[x16,x17]
  b Linterp_dense_hit
2:
  str h31,[x16,x17,lsl 1]
  b Linterp_dense_hit
// In: x12 = key, x13 = receiver, x14 = value
// Out: EQ if the element is stored, or NE
// Clobbers: x15-x17, x23, d30, d31
Linterp_dense_set:
  dense_index x13,x12,Linterp_dense_miss,Linterp_slot_set
  b.HS 3f
  // Frozen and shared elements require the ordinary setter.
  orr x15,x23,x23,lsr 3
  tst x15,FROZEN_FLAG
  b.NE Linterp_dense_miss
  ldr x16,[x16,16]
  ldr x15,[x16,x17,lsl 3]
  sub x15,x15,x25
  cmp x15,ArrayHole
  b.EQ Linterp_dense_miss
  tst x23,DOUBLE_ELEMENTS
  ccmp x14,x25,0,NE
  b.HS Linterp_dense_miss
  tbz x23,30,1f
  // Integers share the word with a private tag.
  fmov d31,x14
  fcvtzs w15,d31
  scvtf d30,w15
  fmov x23,d30
  cmp x23,x14
  b.NE Linterp_dense_miss
  add x16,x16,x17,lsl 3
  str w15,[x16]
  b 2f
1:
  str x14,[x16,x17,lsl 3]
2:
#ifdef YOUNG_BYTES
  str xzr,[S,YOUNG_CLEAN]
#endif
  b Linterp_dense_hit
3:
  // Append into spare capacity.
  b.NE Linterp_dense_miss
  ldr x15,[x16,24]
  cbnz x15,Linterp_dense_miss
  cmp x17,x23
  b.HS Linterp_dense_miss
  tst x23,-SEALED_FLAG
  b.NE Linterp_dense_miss
  ldr x15,[S,INDEXED_PROTO]
  cbnz x15,Linterp_dense_miss
  ldr x23,[x16,16]
  str x14,[x23,x17,lsl 3]
  add x15,x17,1
  str x15,[x16]
  b 2b
// The same with a tagged receiver in x16, the index in x17 and the value in x23.
// Out: EQ, or NE without an effect
// Clobbers: x16, x17, x23, x30, d31
Linterp_slot_store:
  fmov d31,x23
  local_object x16,Linterp_dense_miss
  ldr x23,[x16,NONEXT]
  tbz x23,SLOTS_BIT,Linterp_view_store
  stp x13,x14,[sp,-32]!
  stp x15,x30,[sp,16]
  mov x13,ObjTag
  orr x13,x13,x16
  fmov x14,d31
  bl Linterp_slot_set
  ldp x15,x30,[sp,16]
  ldp x13,x14,[sp],32
  ret
// The same for an object with slots.
Linterp_slot_set:
  fmov d31,x14
  local_object x13,Linterp_dense_miss
  ldr x23,[x16,NONEXT]
  tbz x23,SLOTS_BIT,Linterp_view_store
  tbnz w17,31,Linterp_dense_miss
  object_slots x23,x16,Linterp_dense_miss
  ldr x15,[x23,SLOTS_BASE]
  sub x17,x17,x15
  ldr x15,[x23,ARR_LENGTH]
  cmp x17,x15
  b.HS 3f
  ldr x15,[x23,ARR_ELEMENTS]
  ldr x15,[x15,x17,lsl 3]
  sub x15,x15,JS_TAG
  cmp x15,ArrayHole
  b.EQ 4f
1:
  ldr x16,[x23,ARR_ELEMENTS]
  str x14,[x16,x17,lsl 3]
  b 2b
3:
  ldr x15,[x23,ARR_CAPACITY]
  cmp x17,x15
  b.HS Linterp_dense_miss
4:
  // A new index. No prototype may have one. The first selects the base.
  ldr x15,[x16,NONEXT]
  tbnz x15,0,Linterp_dense_miss
  fmov d31,x17
  bare_proto x16,x15,x17,Linterp_dense_miss
  fmov x17,d31
  ldr x15,[x23,SLOTS_USED]
  cbz x15,Linterp_dense_miss
  add x15,x15,1
  str x15,[x23,SLOTS_USED]
  ldr x15,[x23,ARR_LENGTH]
  cmp x17,x15
  b.LO 1b
  // Append into spare capacity, and mark the slots between as holes.
  add x16,JS_TAG,ArrayHole
  fmov d31,x16
  ldr x16,[x23,ARR_ELEMENTS]
  b 6f
5:
  str d31,[x16,x15,lsl 3]
  add x15,x15,1
6:
  cmp x15,x17
  b.NE 5b
  add x15,x17,1
  str x15,[x23,ARR_LENGTH]
  b 1b
Linterp_set_number:
  cmp ACC,JS_TAG
  b.HS Linterp_set_keyed
  tst x11,1<<30
  b.EQ Linterp_set_value
  fmov d0,ACC
  fcvtzs w13,d0
  scvtf d0,w13
  fmov x14,d0
  cmp x14,ACC
  b.NE Linterp_set_keyed
  add x12,x12,x9,lsl 3
  str w13,[x12]
  add PC,PC,4
  interp_next
// A hole takes a plain store when the array is extensible and no
// prototype has an index. x1 = array, x9 = index, x11 = flags, x12 = slots.
Linterp_set_hole:
  ldr x13,[x1,24]
  and x14,x11,-SEALED_FLAG
  orr x13,x13,x14
  ldr x14,[S,INDEXED_PROTO]
  orr x13,x13,x14
  cbz x13,Linterp_set_value
Linterp_set_keyed:
  interp_save
  ldrsh x9,[PC]
  ldr x1,[K,x9,lsl 3]
  add PC,PC,4
  mov w12,OP_SetKeyed
  mov w13,OP_SetTyped
  bl Linterp_typed_form
  ldurh w14,[PC,-6]
  cmp w14,OP_SetKeyed
  b.NE 0f
  sub x15,PC,6
  bl Linterp_nospec_mark
0:
  ldrsh x9,[PC,-2]
  // The fast write uses the register of the accumulator.
  mov x14,ACC
  mov x13,x1
  ldr x12,[K,x9,lsl 3]
  bl Linterp_dense_set
  mov ACC,x14
  b.EQ 1f
  mov x2,x13
  mov x1,x12
  mov x0,ACC
  bl Lset_index_value
  cmn x3,1
  b.NE 1f
  ldr x9,[K,FRAME_CONSTS]
  ldr x9,[x9,CODE_HDR_DESC]
  ldr x9,[x9,FNDESC_STRICT]
  cbnz x9,Linterp_keyed_failed
1:
  interp_next
// Memory for feedback of a function. The machine code of the function holds
// addresses of it, so it lives as long as the descriptor. Compiled functions
// of the script take it from the shape area, others from the host.
// In: [sp] = size, a multiple of 8, [sp,8] = descriptor
// Out: [sp] = zeroed memory, or 0
// Clobbers: d0-d7, v16-v31, flags
// Preserves: all general registers but x30
Lfunction_record:
  stp x0,x1,[sp,-160]!
  stp x2,x3,[sp,16]
  stp x4,x5,[sp,32]
  stp x6,x7,[sp,48]
  stp x8,x9,[sp,64]
  stp x10,x11,[sp,80]
  stp x12,x13,[sp,96]
  stp x14,x15,[sp,112]
  stp x16,x17,[sp,128]
  str x30,[sp,144]
  ldp x1,x2,[sp,160]
  ldr x3,[S,POOL_START]
  cmp x2,x3
  b.LO 1f
  mov x0,S
  system(js_function_record)
  b 2f
1:
  ldr x0,[S,SHAPE_NEXT]
  add x3,x0,x1
  ldr x4,[S,SHAPE_BASE]
  sub x4,x3,x4
  mov x5,0x1000000-4096
  cmp x4,x5
  csel x0,xzr,x0,HS
  b.HS 2f
  str x3,[S,SHAPE_NEXT]
2:
  str x0,[sp,160]
  ldr x30,[sp,144]
  ldp x2,x3,[sp,16]
  ldp x4,x5,[sp,32]
  ldp x6,x7,[sp,48]
  ldp x8,x9,[sp,64]
  ldp x10,x11,[sp,80]
  ldp x12,x13,[sp,96]
  ldp x14,x15,[sp,112]
  ldp x16,x17,[sp,128]
  ldp x0,x1,[sp],160
  ret

// An operator without another form for BigInts saw one. New machine code
// calls the runtime there and does not guess a number.
// In: x15 = instruction, or its copy in machine code
// Clobbers: x9-x15. Preserves: x0-x8, x16, x17
Linterp_saw_bigint:
  ldr x9,[K,FRAME_CONSTS]
  ldr x9,[x9,CODE_HDR_DESC]
  ldr x10,[x9,FNDESC_CODE]
  ldr x11,[x9,FNDESC_CODE_END]
  cmp x15,x10
  ccmp x15,x11,2,HS
  b.HS 1f
  str x30,[sp,-16]!
  orr x15,x15,1
  bl Linterp_nospec_function
  mov w15,w14
  cbz w14,2f
  // An earlier guess of a number says nothing about BigInts.
  sub x12,x12,1
  ldrb w9,[x10,x12]
  bic w9,w9,w13
  strb w9,[x10,x12]
2:
  bl Linterp_code_stale
  ldr x30,[sp],16
1:
  ret

// x15 = an instruction of the function in the frame: machine code makes
// no guess there. Uses x9-x14, returns bit 31 of w14 on a new mark.
Linterp_nospec_mark:
  ldr x9,[K,FRAME_CONSTS]
  ldr x9,[x9,CODE_HDR_DESC]
// The same for an instruction of the function with descriptor x9.
Linterp_nospec_function:
  ldr x10,[x9,FNDESC_NOSPEC]
  cbnz x10,1f
  ldr x11,[x9,FNDESC_CODE]
  ldr x12,[x9,FNDESC_CODE_END]
  sub x12,x12,x11
  lsr x12,x12,4
  add x12,x12,16
  and x12,x12,-8
  lsl x12,x12,1
  interp_pool x10,x12,x13,x14,2f
  str x10,[x9,FNDESC_NOSPEC]
1:
  ldr x11,[x9,FNDESC_CODE]
  sub x11,x15,x11
  and x13,x11,1
  lsr x12,x11,4
  orr x12,x13,x12,lsl 1
  ubfx x11,x11,1,3
  mov w13,1
  lsl w13,w13,w11
  ldrb w14,[x10,x12]
  tst w14,w13
  b.NE 2f
  orr w14,w14,w13
  strb w14,[x10,x12]
  mov w14,0x80000000
  ret
2:
  mov w14,0
  ret

#include "interp_typed_arm64.inc"

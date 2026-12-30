// x16 = raw array, allocation size or tagged rope.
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
  cmp w14,OP_GetText
  b.EQ 3f
  cmp w14,OP_GetKeyed
  b.NE 1f
  sub x15,PC,4
  bl Linterp_nospec_mark
3:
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
  bl Lkeyed_get
  mov ACC,x0
  interp_next

// Read a keyed property. An own field that a site has seen needs no frame.
// In: A = key, B = receiver
// Out: A = value
// Clobbers: B, C, D, E, F, G, H, T, x9-x17, the FP registers. Preserves: P, K, J, S, R
Lkeyed_get:
  mov x2,At
  mov x9,StrTag
  eor x9,x0,x9
  lsr x10,x9,47
  cbnz x10,Lbinary
  eor x10,x1,OBJECT_TAG
  sub x11,x10,S
  cmp x11,SCRIPT_SIZE
  b.HS Lbinary
  ldr x12,[S,MEMBER_TABLE]
  cbz x12,Lbinary
  ldr x12,[x10,OBJ_KIND]
0:
  field_row x11,x9,x12,x13
  ldp x13,x14,[x11,FIELD_KEY]
  cmp x13,x9
  ccmp x14,x12,0,EQ
  b.NE 2f
  ldr x11,[x11,FIELD_AT]
  cbz x11,Lbinary
  tbnz x11,0,1f
  ldr x10,[x10,OBJ_HEADER]
1:
  and x11,x11,-8
  ldr x0,[x10,x11]
  ret
2:
  // Look again with the compiled name of a key made at run time.
  lsr x13,x12,48
  sub x13,x13,SHAPE_KIND
  cmp x13,OUTLINE_KIND-SHAPE_KIND
  b.HI Lbinary
  permanent_name x9,x13
  b.LO Lbinary
  str x30,[sp,-16]!
  bl Lrow_name
  ldr x30,[sp],16
  b.NE Lbinary
  mov x0,StrTag
  orr x0,x0,x9
  b 0b
// The rows of Lchain_place in machine code.
// In: x16 = raw receiver, x30 = its row of Lshape_find
// Out: EQ with x16 + x23 = address of the value plus PLACE_* bits, or NE
// Clobbers: x17, x21, x30
.macro chain_row
  ldr x23,[x30,FIELD_KEY]
  ldr x21,[x16,PROTO]
  eor x17,x23,x21,lsr 3
  eor x17,x17,x17,lsr 12
  ldr x30,[x22,CACHE_MASK]
  and x17,x17,x30
  ldr x30,[x22,MEMBER_TABLE]
  add x30,x30,x17,lsl PLACE_SHIFT
  sub x30,x30,PLACE_OFFSET
  ldp x16,x17,[x30,PLACE_KEY]
  cmp x16,x23
  ccmp x17,x21,0,EQ
  ldr w16,[x30,PLACE_EPOCH]
  ldr w17,[x22,PROPERTY_EPOCH]
  ccmp w16,w17,0,EQ
  b.NE 3f
  // A row starts at a multiple of its size, so x30 also counts the guards.
  ldr w23,[x30,PLACE_COUNT]
  add x30,x30,x23
1:
  tst x30,(1<<PLACE_SHIFT)-1
  b.EQ 2f
  ldr x16,[x30,PLACE_GUARDS-PLACE_GUARD]
  ldp x21,x23,[x30,PLACE_GUARDS-PLACE_GUARD+8]
  ldp x16,x17,[x16]
  cmp x16,x21
  ccmp x17,x23,0,EQ
  b.NE 3f
  sub x30,x30,PLACE_GUARD
  b 1b
2:
  // A getter and a place that only the full lookup can tell have bit 0.
  ldrsw x23,[x30,PLACE_AT]
  mov x16,RT_UNDEFINED
  cmp x23,0
  csel x23,x16,x23,EQ
  mov x16,x22
  tst x23,PLACE_ACCESSOR
3:
.endm
// Where machine code finds the property of a key made at run time: the rows of
// Lshape_find, then those of Lchain_place.
// In: x16 = receiver, x17 = key
// Out: EQ with x16 + x23 = address of the value plus low bits, CS if the property
//      exists. Without it the value is undefined. NE if only the runtime can tell.
// Clobbers: x16, x17, x23, x30
// Preserves: all others
Linterp_key_place:
  stp x30,x21,[sp,-16]!
  mov x30,StrTag
  eor x17,x17,x30
  lsr x30,x17,47
  cbnz x30,9f
  eor x16,x16,x27
  sub x30,x16,x22
  cmp x30,x24
  b.HS 9f
  ldr x23,[x16,OBJ_KIND]
  // A dictionary
  cbz x23,9f
4:
  field_row x21,x17,x23,x30
  ldr x30,[x21,FIELD_KEY]
  cmp x30,x17
  ldr x30,[x21,FIELD_LAYOUT]
  ccmp x30,x23,0,EQ
  b.NE 6f
  ldr x23,[x21,FIELD_AT]
  cbz x23,5f
  ldp x30,x21,[sp],16
  tbnz x23,0,41f
  ldr x16,[x16,OBJ_HEADER]
41:
  // EQ and CS
  cmp x16,x16
  ret
5:
  // An index can be an element of a prototype.
  ldrb w30,[x17]
  sub w30,w30,'0'
  cmp w30,10
  b.LO 9f
  mov x30,x21
  chain_row
  b.NE 7f
  // CC if the lookup found nothing
  mov x17,RT_UNDEFINED
  cmp x17,x23
  ccmp x16,x16,4,NE
7:
  ldp x30,x21,[sp],16
  ret
6:
  // Look again with the compiled name of a key made at run time.
  lsr x30,x23,48
  sub x30,x30,SHAPE_KIND
  cmp x30,OUTLINE_KIND-SHAPE_KIND
  b.HI 9f
  permanent_name x17,x30
  b.LO 9f
  stp x9,x11,[sp,-32]!
  stp x13,x14,[sp,16]
  mov x9,x17
  bl Lrow_name
  mov x17,x9
  ldp x13,x14,[sp,16]
  ldp x9,x11,[sp],32
  b.EQ 4b
9:
  cmp sp,0
  b 7b
// The in operator behind Linterp_key_place. It fills the rows of Lchain_place.
// In: A = object, B = key
// Out: A = boolean
// Clobbers: B, C, D, E, F, G, H, T, x9-x17, the FP registers. Preserves: P, K, J, S, R
Lkey_in:
  mov C,InOp
  mov x9,StrTag
  eor x9,B,x9
  lsr x10,x9,47
  cbnz x10,Lbinary
  eor x11,A,OBJECT_TAG
  sub x12,x11,S
  cmp x12,SCRIPT_SIZE
  b.HS Lbinary
  ldr x12,[x11,OBJ_KIND]
  cbz x12,Lbinary
  // An index can be an element.
  ldrb w10,[x9]
  sub w10,w10,'0'
  cmp w10,10
  b.LO Lbinary
  stp x30,B,[sp,-16]!
  permanent_name x9,x13
  b.LO 1f
  bl Lrow_name
  b.NE 2f
1:
  mov B,x9
  bl Lproperty_place
2:
  ldp x30,B,[sp],16
  b.NE Lbinary
  cmp x16,0
  cset A,NE
  add A,A,2
  add A,A,JS_TAG
  ret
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
// or undefined
// Clobbers: x15-x17, d30, d31
.macro quick_number name,op,cc
Lquick_\name:
  cmp x13,x25
  ccmp x14,x25,2,LO
  fmov d30,x13
  fmov d31,x14
  b.LO 1f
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
quick_number AddAny,fadd
quick_number SubAny,fsub
quick_number MulAny,fmul
quick_number DivAny,fdiv
quick_number TestLtAny,fcmp,MI
quick_number TestGtAny,fcmp,GT
quick_number TestLeAny,fcmp,LS
quick_number TestGeAny,fcmp,GE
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
// Lcase_index for machine code. A string without text of its own is a miss.
// In: x23 = value, x17 = table
// Out: x23 = slot as a number and EQ, or NE
// Clobbers: x16, x17, d30
// Preserves: other registers
Linterp_case_quick:
  stp x12,x13,[sp,-48]!
  stp x14,x15,[sp,16]
  stp x0,x1,[sp,32]
  mov x12,StrTag
  eor x12,x23,x12
  lsr x13,x12,47
  cbnz x13,7f
  ldur x13,[x12,STR_COUNTS]
  ldr w16,[x17,CASE_LONGEST]
  mov w23,w13
  cmp w23,w16
  b.HI 6f
  case_hash x12,23,1,14,16,15
  ldr w15,[x17],CASE_SLOTS
1:
  and x23,x23,x15
  ldr x14,[x17,x23,lsl 3]
  cbz x14,6f
  and x14,x14,0xffffffffffff
  cmp x14,x12
  b.EQ 8f
  ldur x16,[x14,STR_COUNTS]
  eor x16,x16,x13
  lsl x16,x16,1
  cbnz x16,2f
  // The same counts: compare the bytes from the end.
  mov w16,w13
3:
  cbz w16,8f
  sub w16,w16,1
  ldrb w0,[x12,x16]
  ldrb w1,[x14,x16]
  cmp w0,w1
  b.EQ 3b
2:
  add x23,x23,1
  b 1b
7:
  // A value of another type is in no table.
  lsr x13,x12,48
  cbnz x13,6f
  cmp x12,0
  b 9f
6:
  mov w23,-1
8:
  scvtf d30,w23
  fmov x23,d30
  cmp x0,x0
9:
  ldp x0,x1,[sp,32]
  ldp x14,x15,[sp,16]
  ldp x12,x13,[sp],48
  ret
#define SYMBOL_SCAN 4  // properties to compare before the runtime looks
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
  mov x15,x30
  local_object x13,2f
  bl Linterp_view_at
  b 3f
2:
  mov x16,x13
  bl Linterp_text_at
3:
  mov x23,x16
  mov x30,x15
  b.LO Linterp_dense_hit
Linterp_dense_miss:
  cmp x25,0
  ret
// A symbol among the first own properties of an object without a layout.
Linterp_symbol_get:
  tbnz x14,49,Linterp_dense_other
  local_object x13,Linterp_dense_other
  ldp x15,x17,[x16]
  cbnz x17,Linterp_dense_other
  mov w23,SYMBOL_SCAN
1:
  cbz x15,Linterp_dense_other
  ldp x16,x17,[x15]
  cmp x17,x14
  b.EQ 2f
  mov x15,x16
  subs w23,w23,1
  b.NE 1b
  b Linterp_dense_other
2:
  ldp x23,x17,[x15,PROP_VALUE]
  bic x17,x17,WRITABLE+ENUMERABLE+CONFIG
  cbnz x17,Linterp_dense_other
  b Linterp_dense_hit
Linterp_text_get:
  tbz x14,63,Linterp_dense_miss
  // An own field of a layout is often in the cache of Lshape_find.
  mov x15,StrTag
  eor x15,x14,x15
  lsr x16,x15,47
  cbnz x16,Linterp_symbol_get
  local_object x13,3f
  ldr x17,[x16,OBJ_KIND]
  cbz x17,3f
  lsr x23,x17,48
  compare_shape x23
  b.NE 3f
4:
  eor x23,x15,x17,lsr 3
  eor x23,x23,x23,lsr 12
  stp x0,x1,[sp,-16]!
  ldr x0,[S,CACHE_MASK]
  and x23,x23,x0
  ldr x0,[S,MEMBER_TABLE]
  add x23,x0,x23,lsl 5
  sub x23,x23,SHAPE_CACHE_OFFSET
  ldp x0,x1,[x23]
  cmp x0,x15
  ccmp x1,x17,0,EQ
  ldp x0,x1,[sp],16
  b.NE 5f
  ldr x23,[x23,FIELD_AT]
7:
  cbz x23,8f
  tbnz x23,0,6f
  ldr x16,[x16,OBJ_HEADER]
6:
  and x23,x23,-8
  ldr x23,[x16,x23]
  b Linterp_dense_hit
5:
  permanent_name x15,x23
  b.LO 51f
  stp x9,x11,[sp,-32]!
  stp x14,x30,[sp,16]
  mov x9,x15
  str x13,[sp,-16]!
  bl Lrow_name
  ldr x13,[sp],16
  mov x15,x9
  ldp x14,x30,[sp,16]
  ldp x9,x11,[sp],32
  b.EQ 4b
  b 3f
51:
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
  mov x23,x4
  ldr x16,[sp,112]
  ldp x14,x15,[sp,96]
  ldp x12,x13,[sp,80]
  ldp x8,x30,[sp,64]
  ldp x6,x7,[sp,48]
  ldp x4,x5,[sp,32]
  ldp x2,x3,[sp,16]
  ldp x0,x1,[sp],128
  b 7b
8:
  // The name is absent or inherited.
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
  bl Lproperty_place
  b.NE 81f
  mov x0,JS_TAG
  cbz x16,9f
  tbnz x16,0,81f
  and x16,x16,-8
  ldr x0,[x16]
  b 9f
81:
  ldp B,A,[sp,112]
  bl Ltext_get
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
Linterp_dense_other:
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
1:
  ret
// In: x12 = key, x13 = receiver, x14 = value
// Out: EQ if the element is stored, or NE
// Clobbers: x15-x17, x23, d30, d31
Linterp_dense_set:
  dense_index x13,x12,Linterp_dense_miss,Linterp_dense_miss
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
  mov x2,x1
  ldr x1,[K,x9,lsl 3]
  mov x0,ACC
  bl Lset_index_value
  cmn x3,1
  b.NE 1f
  ldr x9,[K,FRAME_CONSTS]
  ldr x9,[x9,CODE_HDR_DESC]
  ldr x9,[x9,FLAGS]
  tst x9,STRICT_FN
  b.NE Linterp_keyed_failed
1:
  interp_next
// Memory for feedback. It lives as long as the cell that holds its address: the
// bytecode of the instruction, or the descriptor of the function. Machine code
// with this address keeps that cell. The host has the memory for a cell of the
// pool. All other memory is in the shape area and stays, like that of the
// script and of the realm, which passes 0.
// In: [sp] = size, a multiple of 8, [sp,8] = an address in the cell or 0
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
  ldr x4,[S,POOL_FRESH]
  sub x4,x4,x3
  sub x3,x2,x3
  cmp x3,x4
  b.HS 1f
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

// x15 = an instruction of the function in the frame: machine code makes
// no guess there. Uses x9-x14, returns bit 31 of w14 on a new mark.
Linterp_nospec_mark:
  ldr x9,[K,FRAME_CONSTS]
  ldr x9,[x9,CODE_HDR_DESC]
// The same for an instruction of the function with descriptor x9.
Linterp_nospec_function:
  ldr x10,[x9,FNDESC_CONSTS]
  ldr x10,[x10,CODE_HDR_NOSPEC]
  cbnz x10,1f
  ldr x11,[x9,FNDESC_CODE]
  ldr x12,[x9,FNDESC_CODE_END]
  sub x12,x12,x11
  lsr x12,x12,4
  add x12,x12,16
  and x12,x12,-8
  lsl x12,x12,1
  function_record x10,x12,x13,x9,2f
  ldr x11,[x9,FNDESC_CONSTS]
  str x10,[x11,CODE_HDR_NOSPEC]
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

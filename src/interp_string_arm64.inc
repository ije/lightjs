// String characters, replacement and regular expression calls from machine code.

// x16 = address of the object \receiver, or go to \miss.
.macro local_object receiver,miss
  mov x23,ObjTag
  eor x16,\receiver,x23
  sub x23,x16,S
  lsr x23,x23,24
  cmp x23,SCRIPT_BYTES>>24
  b.HS \miss
.endm
// Read a field of a layout that a row of Lshape_find has, without a call of the
// runtime. An accessor or a missing field is a miss.
// In: x16 = receiver, x17 = key, any values
// Out: x16 = value and EQ, or NE
// Clobbers: x17, x23, x30
// Preserves: all other registers
Lread_name:
  local_object x16,9f
  mov x23,StrTag
  eor x17,x17,x23
  lsr x23,x17,47
  cbnz x23,9f
  ldr x23,[S,MEMBER_TABLE]
  cbz x23,9f
  stp x0,x1,[sp,-16]!
  ldr x23,[x16,OBJ_KIND]
  field_row x0,x17,x23,x1
  ldr x1,[x0,FIELD_KEY]
  eor x17,x1,x17
  ldr x1,[x0,FIELD_LAYOUT]
  eor x1,x1,x23
  orr x17,x17,x1
  ldr x23,[x0,FIELD_AT]
  ldp x0,x1,[sp],16
  cbnz x17,9f
  cbz x23,9f
  tbnz x23,0,1f
  ldr x16,[x16,OBJ_HEADER]
1:
  and x23,x23,-8
  ldr x16,[x16,x23]
  cmp x23,x23
  ret
9:
  cmp sp,0
  ret
// Read an element of a typed array or an index in the slots of an object without
// a call of the runtime.
// In: x16 = address of an object, x17 = index
// Out: x16 = value and LO, or HS
// Clobbers: x17, x23, d31
Linterp_view_at:
  ldr x23,[x16,8]
  cmp x23,TypedMarker
  b.NE 91f
  ldr x23,[x16,TYPED_COUNT]
  cmp x17,x23
  b.HS 9f
  ldr x23,[x16,TYPED_KIND]
  ldr x16,[x16,TYPED_DATA]
  sub x23,x23,TypedMarker
  cmp x23,7
  b.EQ 5f
  b.HI 6f
  cmp x23,5
  b.EQ 3f
  b.HI 4f
  cmp x23,3
  b.EQ 1f
  b.HI 2f
  cbz x23,7f
  ldrb w16,[x16,x17]
  b 8f
1:
  ldrsh w16,[x16,x17,lsl 1]
  b 8f
2:
  ldrh w16,[x16,x17,lsl 1]
  b 8f
3:
  ldr w16,[x16,x17,lsl 2]
  b 8f
4:
  ldr w16,[x16,x17,lsl 2]
  ucvtf d31,w16
  b 81f
5:
  ldr s31,[x16,x17,lsl 2]
  fcvt d31,s31
  b 61f
6:
  cmp x23,8
  b.NE 9f
  ldr d31,[x16,x17,lsl 3]
61:
  // A NaN from memory can look like a tagged value.
  fcmp d31,d31
  b.VC 81f
  mov x16,NaNValue
  b 82f
7:
  ldrsb w16,[x16,x17]
8:
  scvtf d31,w16
81:
  fmov x16,d31
82:
  cmn xzr,xzr
  ret
91:
  tbnz w17,31,9f
  object_slots x23,x16,9f
  fmov d31,x16
  ldr x16,[x23,SLOTS_BASE]
  sub x17,x17,x16
  ldr x16,[x23,ARR_LENGTH]
  cmp x17,x16
  b.HS 92f
  ldr x16,[x23,ARR_ELEMENTS]
  ldr x16,[x16,x17,lsl 3]
  add x23,JS_TAG,ArrayHole
  cmp x16,x23
  b.NE 82b
92:
  // The slots have all indexes of the object. Few prototypes have any.
  fmov x16,d31
  bare_proto x16,x17,x23,9f
  mov x16,JS_TAG
  b 82b
9:
  cmp xzr,xzr
  ret
// Read an element of an arguments object without descriptors.
// In: x16 = address of an object with the Arguments kind, x17 = index
// Out: x16 = value and LO, or HS
// Clobbers: x17, x23
Linterp_argument_value:
  ldr x23,[x16,ARG_FRAME]
  cbz x23,9b
  ldr x23,[x16,ARG_COUNT]
  cmp x17,x23
  b.HS 9b
  ldr x23,[x16,ARG_MAPPED]
  cmp x17,x23
  add x23,x16,ARG_VALUES
  b.HS 1f
  // A mapped parameter lives in its context slot.
  ldr x23,[x16,ARG_FRAME]
  add x23,x23,FIRST_SLOT
1:
  ldr x16,[x23,x17,lsl 3]
  b 82b
// The same for a tagged string, typed array or arguments object in x16.
// Clobbers: x17, x23, x30, d31
Linterp_element_at:
  local_object x16,1f
  ldr x23,[x16,8]
  cmp x23,Arguments
  b.EQ Linterp_argument_value
  b Linterp_view_at
1:
  mov x23,ObjTag
  eor x16,x16,x23
// A numeric property read can return an existing one-character string.
Linterp_text_at:
  stp x21,x30,[sp,-16]!
  interp_char_code x16,x17,w16,x21,x23,w23,x30,2f
  b 3f
2:
  bl Linterp_char_view
3:
  ldp x21,x30,[sp],16
  b.HS 1f
  cmp w16,256
  b.HS 1f
  adr x17,Lbyte_strings
  add x16,x17,x16,lsl CHAR_SHIFT
  movk x16,StrTag>>48&65535,lsl 48
1:
  ret

// Read the unit behind a high surrogate. A pair gives one code point.
// In:  x16 = tagged string, x17 = index of the surrogate w15
// Out: w16 = code point and LO, or HS if the text ends there
// Clobbers: x12-x15, x17, x30
// Preserves: all other registers
Linterp_pair_code:
  stp x15,x30,[sp,-16]!
  add x17,x17,1
  interp_char_code x16,x17,w16,x12,x13,w13,x14,1f
  b 2f
1:
  bl Linterp_char_view
2:
  ldp x15,x30,[sp],16
  b.HS 9f
  lsr w12,w16,10
  cmp w12,0xdc00>>10
  b.NE 3f
  lsl w15,w15,10
  add w16,w16,w15
  mov w15,((0xd800<<10)+0xdc00-0x10000)>>16<<16
  movk w15,((0xd800<<10)+0xdc00-0x10000)&0xffff
  sub w15,w16,w15
3:
  mov w16,w15
  cmn xzr,xzr
9:
  ret

// The same for baseline code, which has the surrogate at the stack pointer + 8.
// Preserves: all registers but x16, x17 and x30
Linterp_pair_stub:
  stp x12,x13,[sp,-48]!
  stp x14,x15,[sp,16]
  str x30,[sp,32]
  ldr x15,[sp,56]
  bl Linterp_pair_code
  ldr x30,[sp,32]
  ldp x14,x15,[sp,16]
  ldp x12,x13,[sp],48
  ret

// Read a unit of a rope, or of text that is not decoded. This can allocate.
// In: x16 = tagged string, x17 = index
// Out: w16 = unit and LO, or HS and x16 unchanged if there is none
// Clobbers: x17
// Preserves: all other registers
Linterp_char_view:
  stp x16,x17,[sp,-32]!
  str x30,[sp,16]
  mov x17,3
  bl Lopt_stub_spill
  ldr x17,[sp]
  cmp x16,0x10000
  csel x16,x16,x17,LO
  ldr x30,[sp,16]
  add sp,sp,32
  ret

Linterp_string_char:
  // Lstring_code returns the UTF-16 unit in x10 and its number in A.
  ldr A,[x11,FRAME_THIS]
  ldur E,[x11,-8]
  cmp C,StringMethods+STRING_METHOD_at
  ccmp E,0,0,EQ
  b.LT Linterp_string_at_end
  mov B,x11
  bl Lstring_code
  mov x11,B
  cbnz x15,1f
  cmp C,StringMethods+STRING_METHOD_charCodeAt
  b.EQ Linterp_native_result
  cmp C,StringMethods+STRING_METHOD_codePointAt
  b.NE 2f
  // The first unit of a pair needs the next one too.
  lsr x15,x10,10
  cmp x15,0xd800>>10
  b.NE Linterp_native_result
  ldr x16,[x11,FRAME_THIS]
  ldur d0,[x11,-8]
  fcvtzs x17,d0
  add x17,x17,1
  mov w15,w10
  interp_char_code x16,x17,w10,x12,x13,w13,x14,1f
  b.HS Linterp_native_result
  lsr w12,w10,10
  cmp w12,0xdc00>>10
  b.NE Linterp_native_result
  and w10,w10,1023
  add w10,w10,0x10000
  and w15,w15,1023
  add w10,w10,w15,lsl 10
  ucvtf d0,w10
  fmov A,d0
  b Linterp_native_result
Linterp_from_char:
  fmov d0,A
#ifdef __ARM_FEATURE_JCVT
  fjcvtzs w10,d0
  uxth w10,w10
#else
  fcvtzs x10,d0
  scvtf d1,x10
  fcmp d0,d1
  b.NE 1f
#endif
2:
  cmp x10,256
  b.HS 1f
  adr A,Lbyte_strings
  add A,A,x10,lsl CHAR_SHIFT
  mov B,StrTag
  orr A,A,B
  b Linterp_native_result
1:
  mov x10,1
  b Linterp_call_slow
// text.at(index) with an index from the end of a short ASCII text
// In: A = receiver, E = negative number or a tagged value, x10 = 1, x11 = frame
Linterp_string_at_end:
  cmp E,JS_TAG
  b.HS Linterp_call_slow
  mov x16,StrTag
  eor T,A,x16
  lsr x16,T,48
  cbnz x16,Linterp_call_slow
  fmov d2,E
  ascii_text T,F,D,Linterp_call_slow
  fcvtzs x12,d2
  adds x12,x12,F
  b.MI Linterp_call_slow
  cmp x12,F
  b.HS Linterp_call_slow
  ldrb w10,[D,x12]
  b 2b
// Native string consumers can use the cached bytes of a string node, but not
// a part of another string. Clobbers: x13, x14
.macro interp_string_bytes value,slow
  mov x13,StrTag
  eor x13,\value,x13
  tst x13,0xffff000000000000
  b.NE \slow
  tbz x13,47,991f
  and x13,x13,0x7fffffffffff
  ldp x14,x13,[x13,STR_COUNTS]
  tbnz x14,63,\slow
  cbz x13,\slow
  mov \value,StrTag
  orr \value,\value,x13
991:
.endm
Linterp_string_replace:
  ldr A,[x11,FRAME_THIS]
  ldur E,[x11,-8]
  ldur H,[x11,-16]
  interp_save
  bl Linterp_replace_entry
  b Linterp_native_result
Linterp_replace_entry:
  eor x13,E,OBJECT_TAG
  sub x14,x13,S
  cmp x14,x24
  b.HS 1f
  ldr x13,[x13,8]
  cmp x13,RegExpCtor
  b.NE 1f
  interp_string_bytes A,1f
  interp_string_bytes H,1f
  mov F,2
  b Lregexp_native_replace
1:
  entry
  add T,JS_TAG,StringMethods+26
  keep(T,A)
  keep(E,E)
  keep(H,H)
  mov A,2
  b Linterp_rx_slow
Linterp_regexp_exec:
  cmp x10,1
  b.NE Linterp_call_slow
  ldur A,[x11,-8]
  ldr B,[x11,FRAME_THIS]
  interp_save
  bl Linterp_exec_entry
  b Linterp_native_result
Linterp_exec_entry:
  interp_string_bytes A,2f
  eor x13,B,OBJECT_TAG
  sub x14,x13,S
  cmp x14,x24
  b.HS 2f
  ldr x14,[x13,8]
  cmp x14,RegExpCtor
  b.NE 2f
  // A non-global, non-sticky anchored prefix can reject in the caller.
  // A nonnumeric lastIndex must still be coerced in Lregexp_run.
  ldp x14,x15,[x13,32]
  ldr x16,[x14,40]
  cmn x16,1
  b.NE 1f
  ldr x16,[x14,8]
  tbnz x16,1,1f
  tbnz x16,7,1f
  ldr x16,[x15,16]
  cmp x16,JS_TAG
  b.HS 1f
  ldr x16,[x14,96]
  cbz x16,1f
  and x15,A,0xffffffffffff
  ldrb w15,[x15]
  cmp x15,x16
  b.EQ 1f
  add A,JS_TAG,1
  ret
1:
  mov C,RegExpExec
  b Lregexp_run
2:
  entry
  add T,JS_TAG,NativeRef+RegExpExec
  keep(T,B)
  keep(A,A)
  mov A,1
// Fall through to Linterp_rx_slow.

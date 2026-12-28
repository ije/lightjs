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
// Read an element of a typed array without a call of the runtime.
// In: x16 = address of an object, x17 = index
// Out: x16 = value and LO, or HS
// Clobbers: x17, x23, d31
Linterp_view_at:
  ldr x23,[x16,8]
  cmp x23,TypedMarker
  b.NE 9f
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
  interp_view_code x16,x17,w16,x23,x16,4f,1f
5:
  cmp w16,256
  b.HS 1f
  adr x17,Lbyte_strings
  add x16,x17,x16,lsl 2
  movk x16,StrTag>>48&65535,lsl 48
1:
  ret
4:
  stp x21,x30,[sp,-16]!
  interp_char_code x16,x17,w16,x21,x23,x30,w23,2f,1
  b 3f
2:
  bl Linterp_char_view
3:
  ldp x21,x30,[sp],16
  b.LO 5b
  ret

// The last length query lets us decode raw text into the view buffer.
// Ropes need a permanent copy and must spill live roots first.
Linterp_char_view:
  tbnz x16,47,Linterp_rope_char
  stp x0,x1,[sp,-112]!
  stp x2,x3,[sp,16]
  stp x4,x5,[sp,32]
  stp x6,x7,[sp,48]
  stp x17,x30,[sp,64]
  stp q0,q1,[sp,80]
  mov A,StrTag
  orr A,A,x16
  bl Lstring_view
  cbnz A,2f
  // Without a length query, decode only through the requested unit.
  // A full buffer guarantees that unit was written, even for a pair.
  cmp x17,32
  b.HS 1f
  sub sp,sp,80
  mov B,x16
  mov D,sp
  mov H,D
  add C,D,x17,lsl 1
  add C,C,4
  bl Lstring_decode_bytes
  cmp A,0
  ccmp x17,B,0,NE
  b.HS 3f
  ldrh w16,[sp,x17,lsl 1]
3:
  add sp,sp,80
  b 1f
2:
  cmp x17,B
  b.HS 1f
  ldrh w16,[A,x17,lsl 1]
1:
  ldp x17,x30,[sp,64]
  ldp q0,q1,[sp,80]
  ldp x6,x7,[sp,48]
  ldp x4,x5,[sp,32]
  ldp x2,x3,[sp,16]
  ldp x0,x1,[sp],112
  ret

// Long raw text and non-ASCII bytes need the full UTF-16 count.
// Keep the live JIT registers that Lstring_length uses.
Linterp_text_size:
  stp x0,x1,[sp,-96]!
  stp x2,x3,[sp,16]
  stp x4,x30,[sp,32]
  stp q0,q1,[sp,48]
  str q2,[sp,80]
  mov B,x16
  mov A,StrTag
  orr A,A,B
  bl Lstring_length
  fcvtzu x17,d0
  ldr q2,[sp,80]
  ldp q0,q1,[sp,48]
  ldp x4,x30,[sp,32]
  ldp x2,x3,[sp,16]
  ldp x0,x1,[sp],96
  ret

Linterp_string_char:
  // Lstring_code returns the UTF-16 unit in x10 and its number in A.
  ldr A,[x11,FRAME_THIS]
  ldur E,[x11,-8]
  mov B,x11
  bl Lstring_code
  mov x11,B
  cbnz x15,1f
  cmp C,StringMethods+1
  b.EQ Linterp_native_result
  b 2f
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
  add A,A,x10,lsl 2
  mov B,StrTag
  orr A,A,B
  b Linterp_native_result
1:
  mov x10,1
  b Linterp_call_slow
// Native string consumers can use the cached bytes of a string node.
.macro interp_string_bytes value,slow
  mov x13,StrTag
  eor x13,\value,x13
  tst x13,0xffff000000000000
  b.NE \slow
  tbz x13,47,991f
  and x13,x13,0x7fffffffffff
  ldr x13,[x13,STR_DATA]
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

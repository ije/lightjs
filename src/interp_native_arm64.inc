// Resolve the target of call or apply before changing its frame.
Linterp_forward_native:
  ldr x12,[x11,FRAME_THIS]
  eor x13,x12,FUNCTION_TAG
  sub x14,x13,S
  cmp x14,x24
  b.HS Linterp_call_slow
  ldr x14,[x13,8]
  ldr x15,[x14,ENTRY_PC]
  adr x16,Linterp_enter
  cmp x15,x16
  b.NE Linterp_call_slow
  cmp C,NativeCall
  b.EQ Linterp_native_call
  // apply accepts a dense array or intact arguments.
  ldur x0,[x11,-16]
  eor x1,x0,OBJECT_TAG
  sub x2,x1,S
  cmp x2,x24
  b.HS 5f
  ldr x2,[x1,8]
  cmp x2,Arguments
  b.NE Linterp_call_slow
  ldp x3,x4,[x1,ARG_FRAME]
  cbz x3,Linterp_call_slow
  ldr x7,[x1,ARG_MAPPED]
  add x3,x3,FIRST_SLOT
  add x1,x1,ARG_VALUES
1:
  cmp x4,255
  b.HI Linterp_call_slow
  sub x5,x11,x4,lsl 3
  sub x5,x5,16
  and x5,x5,-16
  add x6,x5,STACK_BUDGET
  cmp x6,BP
  b.LO Linterp_call_slow
  mov x6,sp
  cmp x5,x6
  csel x5,x5,x6,LO
  mov sp,x5
  ldur x6,[x11,-8]
  str x12,[x11,FRAME_CALLEE]
  str x6,[x11,FRAME_THIS]
  mov x2,0
  mov x5,x11
  mov x10,x4
2:
  cmp x2,x4
  b.HS Linterp_call
  cmp x2,x7
  csel x6,x3,x1,LO
  ldr x6,[x6,x2,lsl 3]
  sub x9,x6,JS_TAG
  cmp x9,248
  csel x6,JS_TAG,x6,EQ
  str x6,[x5,-8]!
  add x2,x2,1
  b 2b
5:
  eor x1,x0,ARRAY_TAG
  sub x2,x1,S
  cmp x2,x24
  b.HS Linterp_call_slow
  ldr x2,[x1,24]
  cbnz x2,Linterp_call_slow
  ldr x2,[S,INDEXED_PROTO]
  cbnz x2,Linterp_call_slow
  ldr x2,[x1,8]
  tbnz x2,30,Linterp_call_slow
  ldr x4,[x1]
  ldr x1,[x1,16]
  mov x7,0
  mov x3,x1
  b 1b
// f.call(thisArg, ...args) reuses the outgoing frame. Shift arguments
// toward its header, preserving the stack alignment and return PC.
Linterp_native_call:
  str x12,[x11,FRAME_CALLEE]
  mov x0,JS_TAG
  cbz x10,2f
  ldur x0,[x11,-8]
  subs x10,x10,1
  b.EQ 2f
  mov x1,x11
  mov x2,x10
1:
  ldur x3,[x1,-16]
  str x3,[x1,-8]!
  subs x2,x2,1
  b.NE 1b
2:
  str x0,[x11,FRAME_THIS]
  b Linterp_call
// The call target word holds a descriptor, a tagged native, or -1.
Linterp_record_native:
  sub x13,x12,JS_TAG
  cmp x13,4096
  b.HS Linterp_call_generic
  ldur x15,[PC,-8]
  cmp x15,x12
  b.EQ Linterp_call_generic
  cmp x15,0
  csinv x15,x12,xzr,EQ
  stur x15,[PC,-8]
// Any other callee: x11 = callee frame, x10 = argc.
Linterp_call_generic:
  ldr x12,[x11,FRAME_CALLEE]
  // Check the resolved function, including when called through an alias.
  sub C,x12,JS_TAG
  cmp C,NATIVE_COUNT
  b.HS Linterp_call_slow
  far_addr x13,Lnative_direct
  ldrsw x14,[x13,C,lsl 2]
  add x13,x13,x14
  br x13

// Direct entries, see native_direct.
.macro interp_number reg
  ldur \reg,[x11,-8]
  cmp \reg,JS_TAG
  b.HS Linterp_call_slow
.endm
// Call the copy that Lhosted_function has made of a callback method in the
// frame of the call. It needs a dense array and only a callback, or also the
// first value of reduce.
// In: C = id, x10 = argc, x11 = callee frame
Linterp_hosted:
  sub x15,C,ARRAY_METHOD_map
  cmp C,ARRAY_METHOD_reduceRight
  cset x9,HI
  sub x15,x15,x9
  cmp C,ARRAY_METHOD_reduce
  cset x9,EQ
  add x9,x9,1
  cmp x10,x9
  b.NE Linterp_call_slow
  ldr w9,[S,DEBUG_ARMED]
  cbnz w9,Linterp_call_slow
  ldr x9,[x11,FRAME_THIS]
  eor x9,x9,ARRAY_TAG
  sub x12,x9,S
  cmp x12,x24
  b.HS Linterp_call_slow
  ldr x12,[x9,ARR_BACKING]
  ldr x13,[S,INDEXED_PROTO]
  orr x12,x12,x13
  cbnz x12,Linterp_call_slow
  ldur x12,[x11,-8]
  eor x12,x12,FUNCTION_TAG
  sub x13,x12,S
  cmp x13,x24
  b.HS Linterp_call_slow
  // See Lhosted_function for the rows.
  ldr x17,[x12,8]
  add x17,x17,x15
  ldr x16,[S,HOSTED_METHODS]
  cbz x16,Linterp_call_slow
  add x13,x17,x17,lsr 8
  and x13,x13,HOSTED_ROWS-1
  add x16,x16,x13,lsl HOSTED_ROW_SHIFT
  ldp x13,x12,[x16]
  cmp x13,x17
  ccmp x12,FUNCTION_TAG,0,EQ
  b.LO Linterp_call_slow
  eor x13,x12,FUNCTION_TAG
  ldr x14,[x13,8]
  ldr x17,[x14,ENTRY_PC]
  adr x15,Linterp_enter
  cmp x17,x15
  b.NE Linterp_call_slow
  str S,[x16,HOSTED_ROW_USED]
  // The other arguments can lie below the frame of the caller.
  sub x15,x11,32
  mov x16,sp
  cmp x15,x16
  csel x15,x15,x16,LO
  mov sp,x15
  cmp C,ARRAY_METHOD_filter
  b.LS 2f
  cmp C,ARRAY_METHOD_reduce
  b.NE 1f
  stur xzr,[x11,-24]
  mov x10,3
1:
  str x12,[x11,FRAME_CALLEE]
  b Linterp_call
2:
  // The result of map has holes, and that of filter is empty with some room.
  ldr A,[x9,ARR_LENGTH]
  mov x15,HOSTED_ROOM
  ccmp A,x15,0,EQ
  csel A,x15,A,HI
  interp_save
  stp x11,x12,[sp,-16]!
  str A,[sp,-16]!
  bl Larray_default_species
  ldr A,[sp],16
  cbz D,3f
  bl Larray_new
  ldp x11,x12,[sp],16
  stur A,[x11,-16]
  ldr C,[x11,FRAME_CALLEE]
  sub C,C,JS_TAG
  cmp C,ARRAY_METHOD_filter
  b.NE 4f
  eor A,A,ARRAY_TAG
  str xzr,[A,ARR_LENGTH]
4:
  mov x10,2
  eor x13,x12,FUNCTION_TAG
  ldr x14,[x13,8]
  b 1b
3:
  ldp x11,x12,[sp],16
  mov x10,1
  ldr C,[x11,FRAME_CALLEE]
  sub C,C,JS_TAG
  b Linterp_call_slow
Linterp_apply:
  cmp x10,2
  b.EQ Linterp_forward_native
  b Linterp_call_slow
Linterp_array_none:
  cbz x10,Linterp_array_method
  b Linterp_call_slow
Linterp_array_one:
  cmp x10,1
  b.EQ Linterp_array_method
  b Linterp_call_slow
Linterp_math:
  cmp x10,1
  b.NE Linterp_call_slow
  interp_number A
  sub C,C,NativeRef
  bl Lmath_number
  b Linterp_native_result
// In: x10 = argc, x11 = callee frame
Linterp_keys:
  cmp x10,1
  b.NE Linterp_call_slow
  ldur A,[x11,-8]
  interp_save
  stp x10,x11,[sp,-16]!
  bl Lkey_list
  ldp x10,x11,[sp],16
  b.EQ Linterp_native_result
  b Linterp_call_slow
Linterp_from_char_code:
  cmp x10,1
#ifdef __ARM_FEATURE_JCVT
  b.NE Linterp_from_chars
#else
  b.NE Linterp_call_slow
#endif
  interp_number A
  b Linterp_from_char
Linterp_own:
  cmp x10,1
  b.NE Linterp_call_slow
  ldur A,[x11,-8]
// In: A = key, x11 = callee frame
Linterp_has_own:
  mov B,A
  ldr A,[x11,FRAME_THIS]
// In: A = object, B = key, x10 = argc, x11 = callee frame
Linterp_has_key:
  stp x10,x11,[sp,-16]!
  own_key A,B,1f
  add sp,sp,16
  cmp D,0
  cset A,NE
  add A,A,2
  add A,A,JS_TAG
  b Linterp_native_result
1:
  ldp x10,x11,[sp],16
  b Linterp_call_slow
// A string converts to itself.
Linterp_string_value:
  cmp x10,1
  b.NE Linterp_call_slow
  ldur A,[x11,-8]
  mov x16,StrTag>>48&65535
  cmp x16,A,lsr 48
  b.EQ Linterp_native_result
  cmp A,JS_TAG
  b.HS Linterp_call_slow
  interp_save
  bl Lpool_text
  b Linterp_native_result
// Tests of the number A. The difference is NaN for an infinity.
Linterp_is_nan:
  cmp x10,1
  b.NE Linterp_call_slow
  interp_number A
  fmov d0,A
  fcmp d0,d0
  cset A,VS
  b 1f
Linterp_is_finite:
  cmp x10,1
  b.NE Linterp_call_slow
  interp_number A
  fmov d0,A
  fsub d1,d0,d0
  b 2f
Linterp_is_integer:
  cmp x10,1
  b.NE Linterp_call_slow
  interp_number A
  fmov d0,A
  frintz d1,d0
  fsub d1,d0,d1
2:
  fcmp d1,0.0
  cset A,EQ
1:
  add A,A,2
  add A,A,JS_TAG
  b Linterp_native_result
// Search in a string for another one.
// In: x13 = string method, x16 = position if there is one, x10 = argc,
//   x11 = callee frame
Linterp_string_search:
  sub x14,x13,8 // indexOf to includes
  cmp x14,4
  b.HI Linterp_call_slow
  ldr A,[x11,FRAME_THIS]
  ldur B,[x11,-8]
  lsr x14,A,48
  cmp x14,B,lsr 48
  mov x15,StrTag>>48&65535
  ccmp x14,x15,0,EQ
  b.NE Linterp_call_slow
  // Without a position, indexOf and includes start at 0.
  tst x13,3
  ccmp x10,1,0,EQ
  csel x16,xzr,x16,EQ
  interp_save
  bl 1f
  b Linterp_native_result
1:
  entry
  mov R,x13
  keep(A,x10)
  keep(B,x16)
  b Lstring_search
// Lower case, trimmed or tested text often needs no new string.
// In: C = native, x10 = argc, x11 = callee frame
Linterp_string_method:
  sub x13,C,StringMethods
  cmp x10,1
  b.HI 3f
  b.LO 1f
  cmp x13,STRING_METHOD_at
  b.LS Linterp_string_char
  mov x16,0x7fffffff
  sub x14,x13,10 // startsWith, endsWith
  cmp x14,1
  b.HI Linterp_string_search
// Compare a part of flat text with a short ASCII text.
// In: x10 = argc, x11 = callee frame, x13 = 10 or 11, x16 = position if there is one
Linterp_string_part:
  mov x12,x16
  ldur T,[x11,-8]
  ldr A,[x11,FRAME_THIS]
  mov x16,StrTag
  eor T,T,x16
  lsr x16,T,47
  cbnz x16,Linterp_call_slow
  mov x16,StrTag>>48&65535
  cmp x16,A,lsr 48
  b.NE Linterp_call_slow
  ascii_text T,F,E,Linterp_call_slow
  sub x16,F,1
  cmp x16,15
  b.HS Linterp_call_slow
  and B,A,0x7fffffffffff
  ldur x15,[B,STR_COUNTS]
  mov wh,w15
  tbz A,47,2f
  ldr B,[B,STR_DATA]
  cbz B,Linterp_call_slow
2:
  // H is the offset of the last place where it fits.
  add A,JS_TAG,2
  subs H,H,F
  b.LO Linterp_native_result
  cmp x13,11
  csel H,H,xzr,EQ
  cmp x10,1
  b.EQ 5f
  // A position is an offset only in ASCII text.
  text_units x16,x15
  cmp x16,w15,uxtw
  b.NE Linterp_call_slow
  mov H,x12
  add x16,x12,F
  cmp x16,w15,uxtw
  b.HI Linterp_native_result
5:
  add B,B,H
  and x16,B,4095
  cmp x16,4080
  b.HI Linterp_call_slow
  ldr q0,[B]
  ldr q1,[E]
  cmeq v0.16b,v0.16b,v1.16b
  shrn v0.8b,v0.8h,4
  fmov E,d0
  mvn E,E
  rbit E,E
  clz E,E
  cmp F,E,lsr 2
  cset A,LS
  add A,A,2
  add A,A,JS_TAG
  b Linterp_native_result
3:
  cmp x10,2
  b.NE Linterp_call_slow
  cmp x13,26 // replace
  b.EQ Linterp_string_replace
  sub x16,x13,4 // slice, substring
  cmp x16,1
  b.LS 2f
  ldur d0,[x11,-16]
  fcvtzu w16,d0
  ucvtf d1,w16
  fcmp d0,d1
  ccmp x13,10,0,EQ
  b.EQ Linterp_string_part
  fcmp d0,d1
  b.EQ Linterp_string_search
  b Linterp_call_slow
2:
  ldr T,[x11,FRAME_THIS]
  mov x16,StrTag>>48&65535
  cmp x16,T,lsr 48
  b.NE Linterp_call_slow
  and E,T,0x7fffffffffff
  ldur F,[E,STR_COUNTS]
  tbz T,47,3f
  ldr E,[E,STR_DATA]
  cbz E,Linterp_call_slow
3:
  ldp d1,d0,[x11,-16]
  fcvtzu wa,d0
  fcvtzu wh,d1
  ucvtf d2,wa
  ucvtf d3,wh
  fcmp d0,d2
  fccmp d1,d3,0,EQ
  b.NE Linterp_call_slow
  text_units G,F
  cmp A,H
  ccmp H,G,2,LS
  b.HI Linterp_call_slow
  cmp G,wf,uxtw
  b.NE 4f
  sub H,H,A
  add A,A,E
  orr B,H,H,lsl 32
  interp_save
  bl Ltext_view
  b Linterp_native_result
4:
  mov D,A
  mov C,H
  mov A,T
  interp_save
  bl Ltext_slice
  b Linterp_native_result
1:
  ldr T,[x11,FRAME_THIS]
  mov x16,StrTag>>48&65535
  cmp x16,T,lsr 48
  b.NE Linterp_call_slow
  cmp x13,28 // toLowerCase
  ccmp x13,13,4,NE // trim
  b.NE Linterp_call_slow
  mov A,T
  and T,T,0xffffffffffff
  ascii_text T,F,E,Linterp_call_slow
  cbz F,Linterp_native_result
  cmp x13,13
  b.NE 2f
  // Every byte above the space is text here.
  ldrb wg,[E]
  add E,E,F
  ldurb wh,[E,-1]
  cmp wg,33
  b.LO Linterp_call_slow
  cmp wh,33
  b.LO Linterp_call_slow
  b Linterp_native_result
2:
  // Look for upper case letters, 16 bytes at a time.
  movi v2.16b,65
  movi v3.16b,25
4:
  ldr q0,[E],16
  sub v0.16b,v0.16b,v2.16b
  cmhs v0.16b,v3.16b,v0.16b
  shrn v0.8b,v0.8h,4
  fmov G,d0
  cmp F,16
  b.LO 5f
  cbnz G,Linterp_call_slow
  subs F,F,16
  b.NE 4b
  b Linterp_native_result
5:
  // Ignore the bytes after the end.
  mov H,-1
  lsl F,F,2
  lsl H,H,F
  bics xzr,G,H
  b.NE Linterp_call_slow
  b Linterp_native_result
// it.next() without a native call around the generator
// In: x10 = argc, x11 = callee frame, C = NativeNext
Linterp_generator_next:
  ldr A,[x11,FRAME_THIS]
  eor x13,A,OBJECT_TAG
  sub x14,x13,S
  cmp x14,x24
  b.HS Linterp_call_slow
  ldr x13,[x13,OBJ_KIND]
  adr x14,Lgenerator_name
  cmp x13,x14
  b.NE Linterp_call_slow
  interp_save
  // The first argument is at D-16.
  add D,x11,8
  mov F,x10
  bl Lgenerator_direct
  cbz B,Linterp_native_result
  bl Lgenerator_object
  b Linterp_native_result
// For a function and an object, Reflect.apply(f, receiver, list) does the
// same as f.apply(receiver, list).
Linterp_reflect_apply:
  cmp x10,3
  b.NE Linterp_call_slow
  ldp x1,x0,[x11,-16]
  ldur x2,[x11,-24]
  eor x3,x0,FUNCTION_TAG
  sub x3,x3,S
  cmp x3,x24
  b.HS Linterp_call_slow
  cmp x2,ARRAY_TAG
  b.LO Linterp_call_slow
  stp x2,x1,[x11,-16]
  add x12,JS_TAG,NativeApply
  stp x0,x12,[x11,FRAME_THIS]
  mov x10,2
  mov C,NativeApply
  b Linterp_forward_native
// Math.pow, min, max and imul of two numbers
Linterp_math_pair:
  cmp x10,2
  b.NE Linterp_call_slow
  ldp A,B,[x11,-16]
  cmp A,JS_TAG
  ccmp B,JS_TAG,2,LO
  b.HS Linterp_call_slow
  sub C,C,NativeRef+Pow
  cbz C,1f
  cmp C,Imul-Pow
  b.EQ 5f
  fmov d0,A
  fmov d1,B
  fcmp d0,d1
  b.VS Linterp_call_slow
  cmp C,Min-Pow
  b.NE 2f
  fmin d0,d0,d1
  b 3f
2:
  fmax d0,d0,d1
3:
  fmov A,d0
  b Linterp_native_result
1:
  adr x30,Linterp_native_result
  entry
  b Lbinary_power
Linterp_object_has_own:
  cmp x10,2
  b.NE Linterp_call_slow
  ldp B,A,[x11,-16]
  b Linterp_has_key
5:
  bl Lto_int32
  mov w9,w0
  ldur A,[x11,-8]
  bl Lto_int32
  mul w9,w9,w0
  scvtf d0,w9
  fmov A,d0
  b Linterp_native_result
#ifdef __ARM_FEATURE_JCVT
Linterp_from_chars:
  // Up to 15 Latin-1 units fit in one pool cell, including the NUL.
  sub E,x10,2
  cmp E,13
  b.HI Linterp_call_slow
  movi v1.2d,0
  stp q1,q1,[sp,-32]!
  mov D,sp
  mov H,x11
  mov G,x10
  adr F,Lbyte_strings
1:
  ldr E,[H,-8]!
  cmp E,JS_TAG
  b.HS 2f
  fmov d0,E
  fjcvtzs we,d0
  tst E,0xff00
  b.NE 2f
  and E,E,255
  add x16,F,E,lsl CHAR_SHIFT
  ldr we,[x16]
  str we,[D],1
  cmp E,256
  cinc D,D,HS
  subs G,G,1
  b.NE 1b
  mov H,sp
  sub E,D,H
  orr E,E,x10,lsl 32
  mov B,40
  reserve_cell 2f,,TEXT_TOP,TEXT_END
  ldp q0,q1,[sp],32
  str E,[C],STR_HEAD
  stp q0,q1,[C]
  mov A,StrTag
  orr A,A,C
  b Linterp_native_result
2:
  add sp,sp,32
  b Linterp_call_slow
#endif
Linterp_parse_int:
  cmp x10,1
  b.HI Linterp_parse_radix
  b.LO Linterp_call_slow
  ldur A,[x11,-8]
  mov B,A
  mov A,JS_TAG
  b 1f
Linterp_parse_radix:
  cmp x10,2
  b.NE Linterp_call_slow
  ldp A,B,[x11,-16]
  cmp A,JS_TAG
  b.HI Linterp_call_slow
1:
  cmp B,JS_TAG
  b.LO 2f
  // Flat text and a numeric or omitted radix need no user conversions.
  mov C,StrTag
  eor D,B,C
  tst D,0xffff800000000000
  b.NE Linterp_call_slow
  adr x30,Linterp_native_result
  entry
  mov R,D
  b Lparse_radix_number
2:
  interp_save
  adr x30,Linterp_native_result
  entry
  mov R,ParseInt
  b Lparse_int
// Dense indexOf with a number or an object as the needle. Every tagged
// element compares unordered with a number. Holes never match either.
.macro interp_indexof needle,base,count,index,tmp
  mov \index,0
  cmp \needle,JS_TAG
  b.HS 995f
  fmov d30,\needle
994:
  cmp \index,\count
  b.HS 997f
  ldr d31,[\base,\index,lsl 3]
  fcmp d30,d31
  b.EQ 998f
  add \index,\index,1
  b 994b
995:
  cmp \index,\count
  b.HS 997f
  ldr \tmp,[\base,\index,lsl 3]
  cmp \needle,\tmp
  b.EQ 998f
  add \index,\index,1
  b 995b
997:
  mov \index,-1
998:
  scvtf d31,\index
.endm
// In: x10 = argc, x11 = callee frame
Linterp_array_at:
  cmp x10,1
  b.NE Linterp_call_slow
  ldr B,[x11,FRAME_THIS]
  eor B,B,ARRAY_TAG
  sub x9,B,S
  cmp x9,x24
  b.HS Linterp_call_slow
  ldur x12,[x11,-8]
  cmp x12,JS_TAG
  b.HS Linterp_call_slow
  ldr x12,[B,ARR_BACKING]
  cbnz x12,Linterp_call_slow
  ldur d0,[x11,-8]
  fcvtzs x13,d0
  ldr x14,[B,ARR_LENGTH]
  cmp x13,0
  add x15,x13,x14
  csel x13,x15,x13,LT
  mov A,JS_TAG
  cmp x13,x14
  b.HS Linterp_native_result
  ldr x15,[B,ARR_ELEMENTS]
  ldr A,[x15,x13,lsl 3]
  add x12,JS_TAG,ArrayHole
  cmp A,x12
  b.EQ Linterp_call_slow
  array_value A
  b Linterp_native_result
Linterp_array_method:
  ldr A,[x11,FRAME_THIS]
  eor B,A,ARRAY_TAG
  sub x9,B,S
  cmp x9,x24
  b.HS Linterp_call_slow
  cmp C,ArrayMethods+11
  b.NE 1f
  ldr x12,[B,8]
  tbnz x12,30,1f
  ldr x12,[B,24]
  ldr x13,[S,INDEXED_PROTO]
  orr x12,x12,x13
  cbnz x12,1f
  ldur x12,[x11,-8]
  cmp x12,JS_TAG
  ccmp x12,ARRAY_TAG,2,HS
  b.LO 1f
  ldr x13,[B,16]
  ldr x14,[B]
  // Zeros and NaN need a comparison of numbers. Other words have to be equal.
  fmov d30,x12
  fcmp d30,0.0
  b.EQ 2f
  cmp x12,JS_TAG
  b.HS 3f
  fcmp d30,d30
  b.VS 2f
3:
  mov B,x13
  mov C,x14
  mov D,x12
  bl Lfind_word
  cmp A,C
  csinv x15,A,xzr,NE
  scvtf d31,x15
  b 4f
2:
  interp_indexof x12,x13,x14,x15,x16
4:
  fmov A,d31
  b Linterp_native_result
1:
  // At most one argument, at D-16.
  add D,x11,8
  mov F,x10
  interp_save
  bl Larray_methods
  b Linterp_native_result

// A discarded splice on a plain array needs no array of removed items.
// Keep the callee frame intact until all observable checks have passed.
Linterp_splice:
  ldp x12,x13,[x11,FRAME_THIS]
  add x14,JS_TAG,ArrayMethods+25
  cmp x13,x14
  b.NE Linterp_jit_call
  eor x12,x12,ARRAY_TAG
  sub x9,x12,S
  cmp x9,x24
  b.HS Linterp_jit_call
  ldr x9,[x12,24]
  ldr x13,[S,INDEXED_PROTO]
  orr x9,x9,x13
  cbnz x9,Linterp_jit_call
  ldp x13,x14,[x12]
  tst x14,-SEALED_FLAG
  b.NE Linterp_jit_call
  ldp d1,d0,[x11,-16]
#ifdef __ARM_FEATURE_JCVT
  // Dense array bounds also reject negative indices after zero extension.
  fjcvtzs w15,d0
  b.NE Linterp_jit_call
  fjcvtzs w16,d1
#else
  fcvtzu x15,d0
  fcvtzu x16,d1
  ucvtf d2,x15
  ucvtf d3,x16
  fcmp d0,d2
  fccmp d1,d3,0,EQ
#endif
  b.NE Linterp_jit_call
  subs x17,x13,x15
  b.LO Linterp_jit_call
  subs x17,x17,x16
  b.LO Linterp_jit_call
  sub x9,x10,2
  subs x9,x9,x16
  b.LO Linterp_jit_call
  add x13,x13,x9
  mov A,DENSE_MAX
  cmp x13,A
  b.HS Linterp_jit_call
  stp x9,x30,[sp,-16]!
  bl Larray_default_species
  ldp x9,x30,[sp],16
  cbz D,Linterp_jit_call
  cmp x13,x14
  b.LS 4f
  // Grow with the old length still visible. The helper keeps x9-x15.
  stp x17,x30,[sp,-16]!
  mov x14,x16
  mov x16,x12
  sub x13,x13,1
  bl Lopt_stub_grow
  add x13,x13,1
  mov x16,x14
  ldp x17,x30,[sp],16
4:
  str x13,[x12]
  ldr x12,[x12,16]
  add x15,x12,x15,lsl 3
  sub x10,x10,2
  cbz x9,1f
  cbz x17,1f
  // Save the first block before moving backwards. The last copy can
  // overlap the saved slots when the tail is shorter than two blocks.
  add x1,x15,x16,lsl 3
  add x0,x1,x9,lsl 3
  cmp x17,4
  b.LO 6f
  ldp q4,q5,[x1]
  add x2,x1,x17,lsl 3
  add x3,x0,x17,lsl 3
  cmp x17,8
  b.LO 8f
  ldp q6,q7,[x1,32]
  b.EQ 9f
  sub x17,x17,8
5:
  ldp q0,q1,[x2,-64]!
  ldp q2,q3,[x2,32]
  stp q0,q1,[x3,-64]!
  stp q2,q3,[x3,32]
  subs x17,x17,8
  b.HI 5b
9:
  stp q6,q7,[x0,32]
  b 7f
8:
  ldp q0,q1,[x2,-32]
  stp q0,q1,[x3,-32]
7:
  stp q4,q5,[x0]
  b 1f
6:
  sub x17,x17,1
  ldr x2,[x1,x17,lsl 3]
  str x2,[x0,x17,lsl 3]
  cbnz x17,6b
1:
  sub x11,x11,16
  cbz x10,3f
2:
  ldr x0,[x11,-8]!
  str x0,[x15],8
  subs x10,x10,1
  b.NE 2b
3:
  mov ACC,JS_TAG
  ret

// Append the character of Lbyte_strings at PTR, and with TWO the one at AUX, to the
// open string. Their counts are added to those of the string. WORD and AUXW are the
// lower halves of TMP and AUX. The counts are stored before the text: the other order
// made the CPU wait for the text before it read the counts again.
// Clobbers: PTR, TOP, TMP, AUX, v30, v31
.macro interp_append_byte prefix,ptr,top,tmp,word,aux,auxw,miss,two
  and \top,\prefix,0xffffffffffff
  ldur \tmp,[\top,STR_COUNTS]
  // A high surrogate at the end loses its mark.
  tbnz \tmp,61,\miss
  ldur q30,[\ptr,STR_COUNTS]
.ifnb \two
  ldur q31,[\aux,STR_COUNTS]
.endif
  add \ptr,\top,\word,uxtw
  ldr \aux,[S,APPEND_END]
  sub \aux,\aux,\ptr
.ifb \two
  cmp \aux,8
.else
  cmp \aux,10
.endif
  b.LT \miss
.ifnb \two
  fmov \aux,d31
  add \tmp,\tmp,\aux
.endif
  fmov \aux,d30
  add \tmp,\tmp,\aux
  stur \tmp,[\top,STR_COUNTS]
  st1 {v30.d}[1],[\ptr]
.ifnb \two
  add \ptr,\ptr,\auxw,uxtw
  st1 {v31.d}[1],[\ptr]
.endif
.endm

// Read a unit of ASCII or decoded text. LO on success, HS if the receiver is no string or
// the index is out of range. Other strings go to MISS with SRC unchanged.
// With RELATIVE a negative INDEX counts from the end. LOW is the lower half of COUNT.
.macro interp_char_code src,index,word,tmp,count,low,base,miss,relative
  mov \tmp,StrTag>>48&65535
  cmp \tmp,\src,lsr 48
  b.NE 998f
  and \base,\src,0x7fffffffffff
  ldur \count,[\base,STR_COUNTS]
  text_units \tmp,\count
.ifnb \relative
  tbz \index,63,995f
  add \index,\index,\tmp
995:
.endif
  tbz \src,47,997f
  ldr \base,[\base,STR_DATA]
  cbz \base,\miss
997:
  cmp \tmp,\low,uxtw
  b.NE 996f
  cmp \index,\tmp
  b.HS 999f
994:
  ldrb \word,[\base,\index]
  b 999f
998:
  cmp xzr,xzr
  b 999f
996:
  // The decoded text can be longer than a string that shares its start.
  cmp \index,\tmp
  b.HS 999f
  text_entry \tmp,\base
  ldr \count,[\tmp],TEXT_UNITS_DATA
  cmp \count,\base
  b.NE \miss
  ldp \base,\count,[\tmp]
  cmp \index,\count
  b.HS \miss
  tbnz \base,0,994b
  ldrh \word,[\base,\index,lsl 1]
999:
.endm

#include "interp_string_arm64.inc"

Linterp_rx_slow:
  mov B,sp
  add D,sp,A,lsl 4
  bl Ldispatch
  mov sp,D
  add sp,sp,16
  leave
Linterp_call_slow:
  interp_save
  ldp x13,x12,[x11,FRAME_THIS]
  stp x12,x13,[sp,-16]!
  mov x13,x10
  mov x14,x11
1:
  cbz x13,2f
  ldr x0,[x14,-8]!
  stp x0,x0,[sp,-16]!
  sub x13,x13,1
  b 1b
2:
  mov A,x10
  mov B,sp
  add D,sp,A,lsl 4
  bl Ldispatch
Linterp_native_result:
  ldr x9,[K,FRAME_SP]
  mov sp,x9
  mov ACC,A
  tbnz PC,0,Linterp_return_jit
  interp_next
// An odd return pc is a return address in machine code.
Linterp_return_jit:
  sub x30,PC,1
  ret
Linterp_jit_apply:
  orr PC,x30,1
  b Linterp_apply_values
Linterp_jit_forward:
  orr PC,x30,1
  b Linterp_op_Forward

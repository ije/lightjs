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
  sub x13,C,StringMethods
  cmp x13,64
  b.LO Linterp_string_method
  cmp C,NativeCall
  b.EQ Linterp_forward_native
  cmp C,NativeApply
  ccmp x10,2,0,EQ
  b.EQ Linterp_forward_native
  cmp C,ArrayMethods+2 // pop
  ccmp x10,0,0,EQ
  b.EQ Linterp_array_method
  cmp x10,1
  b.NE Linterp_binary_math
  cmp C,ArrayMethods // push
  b.EQ Linterp_array_method
  cmp C,ArrayMethods+11 // indexOf
  b.EQ Linterp_array_method
  cmp C,ARRAY_METHOD_at
  b.EQ Linterp_array_at
  sub x13,C,CollectionMethods
  cmp x13,CollectionNext-CollectionMethods
  b.LO Linterp_collection
  ldur A,[x11,-8]
  cmp C,NativeRef+Keys
  b.EQ Linterp_keys
  cmp C,NativeOwn
  b.EQ Linterp_has_own
  cmp C,NativeNext
  b.EQ Linterp_generator_next
  cmp C,NativeRef+RegExpExec
  b.EQ Linterp_regexp_exec
  cmp C,NativeRef+ParseInt
  b.EQ Linterp_parse_int
  sub C,C,NativeRef
  cmp C,ToString
  b.EQ Linterp_string_value
  cmp A,JS_TAG
  b.HS Linterp_call_slow
  cmp C,IsInteger
  b.EQ Linterp_is_integer
  cmp C,IsNaN
  mov x13,GlobalNaN
  ccmp C,x13,4,NE
  b.EQ Linterp_is_nan
  cmp C,IsFinite
  mov x13,GlobalFinite
  ccmp C,x13,4,NE
  b.EQ Linterp_is_finite
  cmp C,FromChar
  b.EQ Linterp_from_char
  sub x13,C,Abs
  cmp x13,Exp-Abs
  b.LS 1f
  sub x13,C,MathBase+7
  cmp x13,Clz32-MathBase-7
  b.HI Linterp_call_slow
1:
  bl Lmath_number
  b Linterp_native_result
// In: A = object, x10 = argc, x11 = callee frame
Linterp_keys:
  interp_save
  stp x10,x11,[sp,-16]!
  bl Lkey_list
  ldp x10,x11,[sp],16
  b.EQ Linterp_native_result
  b Linterp_call_slow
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
  fmov d0,A
  fcmp d0,d0
  cset A,VS
  b 1f
Linterp_is_finite:
  fmov d0,A
  fsub d1,d0,d0
  b 2f
Linterp_is_integer:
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
// Lower case, trimmed or tested text often needs no new string.
// In: C = native, x13 = string method, x10 = argc, x11 = callee frame
Linterp_string_method:
  cmp x10,1
  b.HI 3f
  b.LO 1f
  cmp x13,3 // charAt, charCodeAt, codePointAt, at
  b.LS Linterp_string_char
  cmp x13,10 // startsWith
  ccmp x13,11,4,NE // endsWith
  b.NE Linterp_call_slow
  // Compare one end of flat text with a short ASCII text.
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
  cmp F,16
  b.HS Linterp_call_slow
  cmp x13,11
  b.EQ Linterp_string_end
  and B,A,0xffffffffffff
  tbz A,47,2f
  and B,A,0x7fffffffffff
  ldr B,[B,24]
  cbz B,Linterp_call_slow
2:
// In: B = bytes of the text, E = ASCII bytes to compare, F = their count
Linterp_string_compare:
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
21:
  add A,A,2
  add A,A,JS_TAG
  b Linterp_native_result
// In: A = tagged text, E and F as above. The bytes of ASCII text are never a
// part of another character.
Linterp_string_end:
  and x12,A,0xffffffffffff
  tbz A,47,22f
  and x12,A,0x7fffffffffff
  ldp x14,x15,[x12,16]
  // A joined surrogate pair changes the length of a rope.
  tbnz x14,63,Linterp_call_slow
  cbz x15,Linterp_call_slow
  mov w14,w14
  b 23f
22:
  ascii_text x12,x14,x15,Linterp_call_slow
23:
  subs x14,x14,F
  add B,x15,x14
  b.HS Linterp_string_compare
  mov A,0
  b 21b
3:
  cmp x10,2
  b.NE Linterp_call_slow
  cmp x13,26 // replace
  b.EQ Linterp_string_replace
  sub x16,x13,4 // slice, substring
  cmp x16,1
  b.HI Linterp_call_slow
  // Copy less than 32 characters of flat ASCII text to a new cell.
  ldr T,[x11,FRAME_THIS]
  rope_test T,x16
  b.NE Linterp_call_slow
  and T,T,0x7fffffffffff
  ldp F,E,[T,16]
  cbz E,Linterp_call_slow
  ldp d1,d0,[x11,-16]
  fcvtzu wa,d0
  fcvtzu wh,d1
  ucvtf d2,wa
  ucvtf d3,wh
  fcmp d0,d2
  fccmp d1,d3,0,EQ
  b.NE Linterp_call_slow
  // One byte per character
  lsl G,F,3
  lsr G,G,35
  cmp G,wf,uxtw
  ccmp A,H,2,EQ
  ccmp H,G,2,LS
  b.HI Linterp_call_slow
  sub H,H,A
  add E,E,A
  and x16,E,4095
  cmp x16,4096-32
  ccmp H,31,2,LS
  b.HI Linterp_call_slow
  mov B,32
  reserve_cell Linterp_call_slow
  ldp q0,q1,[E]
  stp q0,q1,[C]
  strb wzr,[C,H]
  mov x16,StrTag
  orr A,C,x16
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
// Natives with any number of arguments but one or two
Linterp_other_native:
  cmp C,NativeNext
  b.EQ Linterp_generator_next
  cmp C,NativeRef+RefApply
  ccmp x10,3,0,EQ
  b.NE Linterp_call_slow
// For a function and an object, Reflect.apply(f, receiver, list) does the
// same as f.apply(receiver, list).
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
// has, and the get of a map, search the entries without a native call.
Linterp_collection:
  and C,x13,15
  lsr x13,x13,4
  cmp C,1
  b.EQ 1f
  cmp C,8
  b.NE Linterp_call_slow
  tbz x13,0,Linterp_call_slow
1:
  ldr B,[x11,FRAME_THIS]
  eor B,B,OBJECT_TAG
  sub x9,B,S
  cmp x9,x24
  b.HS Linterp_call_slow
  ldr x9,[B,OBJ_KIND]
  sub x9,x9,SetCtor
  cmp x9,x13
  b.NE Linterp_call_slow
  interp_save
  ldur E,[x11,-8]
  bl 2f
  b Linterp_native_result
2:
  entry
  keep(K,D)
  mov R,SP
  b Lcollection_key
Linterp_binary_math:
#ifdef __ARM_FEATURE_JCVT
  cmp C,NativeRef+FromChar
  b.EQ Linterp_from_chars
#endif
  cmp x10,2
  b.NE Linterp_other_native
  cmp C,NativeRef+ParseInt
  b.EQ Linterp_parse_radix
  cmp C,NativeRef+HasOwn
  b.EQ Linterp_object_has_own
  sub C,C,NativeRef+Pow
  cmp C,Max-Pow
  b.LS 4f
  cmp C,Imul-Pow
  b.NE Linterp_call_slow
4:
  ldp A,B,[x11,-16]
  cmp A,JS_TAG
  ccmp B,JS_TAG,2,LO
  b.HS Linterp_call_slow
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
  ldr we,[F,E,lsl 2]
  str we,[D],1
  cmp E,256
  cinc D,D,HS
  subs G,G,1
  b.NE 1b
  mov B,32
  reserve_cell 2f
  ldp q0,q1,[sp],32
  stp q0,q1,[C]
  mov A,StrTag
  orr A,A,C
  b Linterp_native_result
2:
  add sp,sp,32
  b Linterp_call_slow
#endif
Linterp_parse_int:
  mov B,A
  mov A,JS_TAG
  b 1f
Linterp_parse_radix:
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
// In: x10 = 1, x11 = callee frame
Linterp_array_at:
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
  interp_indexof x12,x13,x14,x15,x16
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
#ifdef YOUNG_BYTES
  str xzr,[S,YOUNG_CLEAN]
#endif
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

// The immutable Latin-1 cells have room for the encoded character
// and its terminator. Check the open buffer before writing either.
.macro interp_append_byte prefix,ptr,top,tmp,word,miss,second
  ldr \top,[S,APPEND_TOP]
  ldr \tmp,[S,APPEND_END]
.ifb \second
  sub \tmp,\tmp,3
.else
  sub \tmp,\tmp,5
.endif
  cmp \top,\tmp
  // A negative limit marks an external buffer or a cached view.
  b.GT \miss
  ldr \word,[\ptr]
  stur \word,[\top,-1]
  tst \word,128
  add \top,\top,1
  cinc \top,\top,NE
.ifnb \second
  ldr \word,[\second]
  stur \word,[\top,-1]
  tst \word,128
  add \top,\top,1
  cinc \top,\top,NE
.endif
  str \top,[S,APPEND_TOP]
  ldr \tmp,[S,LENGTH_SOURCE]
  cmp \tmp,\prefix
  b.NE 9910f
  ldr \tmp,[S,LENGTH_UNITS]
.ifb \second
  add \tmp,\tmp,1
.else
  add \tmp,\tmp,2
.endif
  str \tmp,[S,LENGTH_UNITS]
9910:
.endm

// The active view already establishes the string tag. Zero is an empty cache.
.macro interp_view_code src,index,word,count,base,miss,oob
  ldr \count,[S,VIEW_SOURCE]
  cbz \src,\miss
  cmp \count,\src
  b.NE \miss
  ldr \count,[S,VIEW_UNITS]
  ldr \base,[S,LENGTH_DATA]
  cmp \index,\count
  b.HS \oob
  ldrh \word,[\base,\index,lsl 1]
.endm

// A flat string or the cached flat copy of a rope. Return the UTF-16
// unit and LO on success. HS includes a cache miss or invalid index.
.macro interp_char_code src,index,word,tmp,count,base,lead,miss=997f,checked
.ifb \checked
  interp_view_code \src,\index,\word,\count,\base,9900f,998f
  b 998f
9900:
.endif
  lsr \tmp,\src,48
  mov \count,0xfffa
  cmp \tmp,\count
  b.NE 997f
  tbz \src,47,994f
  and \src,\src,0x7fffffffffff
  ldr \tmp,[\src]
  cbnz \tmp,993f
  ldr \tmp,[\src,16]
  ubfx \count,\tmp,32,29
  ldr \base,[\src,8]
  cbnz \base,995f
  and \tmp,\tmp,0xffffffff
  cmp \count,\tmp
  b.NE 9915f
  cmp \index,\count
  b.HS 998f
  ldr \base,[\src,24]
  ldrb \word,[\base,\index]
  b 998f
993:
  // A rope or view can keep both its flat bytes and its UTF-16 units.
  // A rope joining split surrogates must use its normalized flat copy.
  ldr \tmp,[\src,16]
  tbnz \tmp,63,9916f
  ubfx \count,\tmp,32,29
9915:
  cmp \index,\count
  b.HS 998f
  orr \src,\src,0x800000000000
  b \miss
9916:
  ldr \src,[\src,24]
  cbz \src,997f
  mov \tmp,StrTag
  orr \src,\src,\tmp
994:
  ldr \tmp,[S,UNITS_SOURCE]
  ldr \count,[S,UNITS_COUNT]
  ldr \base,[S,UNITS_DATA]
  cmp \tmp,\src
  b.EQ 995f
  and \src,\src,0xffffffffffff
  ldr \tmp,[S,ASCII_BASE]
  ldr \count,[S,ASCII_COUNT]
  cmp \tmp,\src
  b.EQ 992f
  // Short raw strings can be indexed up to the first non-ASCII byte.
  and \tmp,\src,4095
  cmp \tmp,4064
  mov \count,0
  b.HI 9911f
  ldr q31,[\src]
  cmle v31.16b,v31.16b,0
  shrn v31.8b,v31.8h,4
  fmov \tmp,d31
  cmp \index,16
  b.LO 9910f
  cbnz \tmp,9910f
  ldr q31,[\src,16]
  cmle v31.16b,v31.16b,0
  shrn v31.8b,v31.8h,4
  fmov \tmp,d31
  mov \count,16
9910:
  rbit \tmp,\tmp
  clz \tmp,\tmp
  add \count,\count,\tmp,lsr 2
992:
  cmp \index,\count
  b.HS 9911f
  ldrb \word,[\src,\index]
  b 998f
  // Continue a short raw prefix through one- and two-byte sequences.
  // A two-byte NUL represents a real UTF-16 unit.
9911:
  cmp \index,32
  b.HS \miss
  add \base,\src,\count
  sub \tmp,\index,\count
9912:
  ldrb \lead,[\base],1
  cbz \count,997f
  cmp \count,224
  b.HS \miss
  cmp \count,128
  cbz \tmp,9913f
  cinc \base,\base,HS
  sub \tmp,\tmp,1
  b 9912b
9913:
  b.HS 9914f
  mov \word,\lead
  b 998f
9914:
  and \count,\count,31
  ldrb \word,[\base]
  and \word,\word,63
  orr \word,\word,\lead,lsl 6
  cmn xzr,xzr
  b 998f
995:
  cmp \index,\count
  b.HS 998f
  ldrh \word,[\base,\index,lsl 1]
  b 998f
997:
  cmp xzr,xzr
998:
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

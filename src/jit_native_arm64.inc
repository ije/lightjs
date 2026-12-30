// Both tiers require exactly the arguments consumed by the operation.
// Branch to match if machine code runs the call of the built-in function id with count arguments in place.
// Clobbers: x0-x3 and flags
.macro jit_native id,count,match,miss
  mov w0,\id
  mov w1,\count
  mov x3,x30
  bl Ljit_native_place
  mov x30,x3
  b.EQ \match
  b \miss
.endm
// In: w0 = id of a built-in function, w1 = count of arguments
// Out: EQ if a row of native_place_list has this call. Clobbers: x2 and flags
Ljit_native_place:
  .macro jit_place_row first,last,count,x64
    .if \count != NO_PLACE
      sub w2,w0,\first
      cmp w2,(\last)-(\first)
      ccmp w1,\count,0,LS
      b.EQ 9f
    .endif
  .endm
  native_place_list jit_place_row
  .purgem jit_place_row
9:
  ret

// w0 = native id, w1 = destination, w2/w3 = arguments.
Ljit_intrinsic:
  cmp w0,NativeRef+Round
  b.EQ 3f
  cmp w0,NativeRef+Fround
  b.EQ 4f
  sub w0,w0,NativeRef+Abs
  cmp w0,Trunc-Abs
  b.LS 1f
  sub w0,w0,Min-Trunc-1
  b 2f
1:
  mov w3,0
2:
  adr x4,Ljit_intrinsics
  ldr w0,[x4,x0,lsl 2]
  b Ljit_put
3:
  // Choose ceil at the halfway point, preserving negative zero.
  jit_ins frintm d30,d0
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  jit_ins fsub d31,d0,d30
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  jit_ins frintp d0,d0
  orr w0,w0,w2,lsl 5
  orr w0,w0,w1
  str w0,[J],4
  jit_emit fmov x16,d31
  jit_emit mov x17,0x3fe0000000000000
  jit_emit cmp x16,x17
  mov w2,w1
  mov w3,30
  jit_ins fcsel d0,d0,d0,GE
  b Ljit_put
4:
  jit_ins fcvt s31,d0
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  jit_ins fcvt d0,s31
  orr w0,w0,w1
  str w0,[J],4
  ret
// Flags EQ if native id \id calls a function of the C library.
.macro jit_is_libm id,tmp
  sub \tmp,\id,NativeRef+Sin
  cmp \tmp,Exp-Sin
  ccmp \tmp,Pow-Sin,4,HI
.endm
// The caller has guarded the function and the numeric arguments.
// In: w0 = native id, w2, w3 = registers of the arguments.
Ljit_libm:
  str x30,[sp,-16]!
  sub w4,w0,NativeRef+Sin
  cmp w4,Pow-Sin
  b.NE 1f
  mov w4,Exp-Sin+1
  jit_ins fmov d31,d0
  orr w0,w0,w3,lsl 5
  str w0,[J],4
1:
  jit_ins fmov d0,d0
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  cmp w4,Exp-Sin
  b.LS 2f
  jit_emit fmov d1,d31
2:
  adr x2,Ljit_math_ops
  add x2,x2,x4,lsl 2
  mov w1,16
  bl Ljit_imm
  jit_emit blr x16
  ldr x30,[sp],16
  ret
Ljit_math_ops:
  b ext(sin)
  b ext(cos)
  b ext(log)
  b ext(exp)
// d0 ** d1. In C, 1 has a result for every exponent.
  fabs d2,d1
  fmov x16,d2
  mov x17,0x7ff0000000000000
  cmp x16,x17
  b.HI 2f
  b.LO 1f
  fabs d2,d0
  fmov d3,1.0
  fcmp d2,d3
  b.EQ 2f
1:
  str x30,[sp,-16]!
  bl Lmath_power
  ldr x30,[sp],16
  fcmp d0,d0
  b.VC 3f
2:
  mov x16,NaNValue
  fmov d0,x16
3:
  ret
Ljit_intrinsics:
  fabs d0,d0
  fsqrt d0,d0
  frintm d0,d0
  frintp d0,d0
  frintz d0,d0
  fmin d0,d0,d0
  fmax d0,d0,d0

// Every int32 prints as plain decimal digits. Numeric equality permits
// -0 here because its string form is "0".
Ljit_parse_int:
  jit_ins fcvtzs w16,d0
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  jit_emit scvtf d31,w16
  jit_ins fcmp d0,d31
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  ret

// The lookup can precede argument evaluation. Check its actual result,
// then test the arguments and receiver as they are now.
Ljit_call_native:
  ldrsh x9,[BCP]
  neg x9,x9
  cbz x10,8f
  sub x10,x10,JS_TAG
  ldrh w12,[BCP,2]
  cmp w10,NativeRef+ParseInt
  ccmp w12,2,0,EQ
  b.NE 1f
  str x30,[sp,-16]!
  add x0,x9,1
  bl Ljit_xsrc
  ldr x30,[sp],16
  tbz x0,62,Ljit_call_plain
  cmp w0,10
  b.EQ 9f
  b Ljit_call_plain
1:
  cmp w10,NativeRef+RegExpExec
  ccmp w12,1,0,EQ
  b.EQ 9f
  cmp w10,StringMethods+26
  ccmp w12,2,0,EQ
  b.EQ 9f
  cmp w10,ArrayMethods
  b.EQ 81f
  sub w11,w10,NativeRef+ViewMethods+6
  cmp w11,20
  b.LO Ljit_view_call
  cmp w10,NativeOwn
  ccmp w12,1,0,EQ
  b.EQ 9f
  jit_native w10,w12,9f,2f
2:
  mov w0,w10
  mov w1,w12
  mov x3,x30
  bl Lquick_entry
  mov x30,x3
  cbnz x2,9f
  b Ljit_call_plain
8:
  sub x0,x9,3
  mov x1,SLOT_SIZE
  madd x1,x0,x1,STA
  ldr w2,[x1,STATE_SLOTS+SLOT_VALUE]
  cbz w2,82f
  ldr x1,[CTX,JIT_VALUES]
  add x1,x1,x2,lsl 4
  ldr w2,[x1,JIT_VAL_FLAGS]
  tbz w2,5,82f
  ldr x10,[x1,JIT_VAL_BITS]
  ldrh w12,[BCP,2]
  cmp x10,ArrayMethods
  b.EQ 81f
  cmp x10,ArrayMethods+2
  cset w11,NE
  cmp w11,w12
  b.NE 82f
81:
  // Reserve a byte per pinned push argument in the call scratch space.
  cmp w12,8
  b.LS 9f
82:
  b Ljit_call_plain
9:
Ljit_call_direct:
  str x30,[sp,-48]!
  bl Ljit_nospec
  cbz w0,1f
  ldr x30,[sp],48
  b 82b
1:
  stp x9,x10,[sp,8]
  sub x0,x9,3
  bl Ljit_const
  add x1,x10,JS_TAG
  cmp x0,x1
  b.EQ 90f
  sub x0,x9,3
  bl Ljit_greg
  mov w2,w0
  ldr w9,[sp,16]
  jit_ins add x16,x25,0
  orr w0,w0,w9,lsl 10
  str w0,[J],4
  jit_ins cmp x0,x16
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  mov w0,1
  bl Ljit_guard
90:
  ldr w9,[sp,16]
  cmp w9,ArrayCtor
  b.NE 91f
  bl Ljit_empty_array
  jit_emit orr x16,x16,x26
  mov w0,0
  ldr x30,[sp],48
  b Ljit_result16
91:
  sub w10,w9,NativeRef+ViewMethods+6
  cmp w10,20
  b.LO Ljit_view
  cmp w9,NativeOwn
  b.EQ Ljit_own
  cmp w9,NativeRef+RegExpExec
  b.EQ Ljit_regexp
  cmp w9,StringMethods+26
  b.EQ Ljit_regexp
  cmp w9,NativeRef+FromChar
  b.EQ Ljit_from_char
  mov w0,w9
  ldrh w1,[BCP,2]
  bl Lquick_entry
  cbnz x2,Ljit_quick
  cmp w9,StringMethods
  b.LO Ljit_call_array
  cmp w9,NativeRef
  b.LO Ljit_char_code
  cmp w9,NativeRef+Clz32
  b.HS Ljit_call_int
  ldr x0,[sp,8]
  bl Ljit_freg
  str x0,[sp,24]
  ldrh w9,[BCP,2]
  cmp w9,1
  b.EQ 7f
  ldr x0,[sp,8]
  add x0,x0,1
  bl Ljit_freg
  str x0,[sp,32]
7:
  ldr w0,[sp,16]
  jit_is_libm w0,w4
  b.NE 71f
  bl Ljit_save
  ldr w0,[sp,16]
  ldp x2,x3,[sp,24]
  bl Ljit_libm
  jit_emit fmov x0,d0
  bl Ljit_restore
  bl Ljit_allocf
  mov w24,w0
  jit_ins fmov d0,x16
  orr w0,w0,w24
  str w0,[J],4
  b 72f
71:
  bl Ljit_allocf
  mov w24,w0
  mov w1,w0
  ldr w0,[sp,16]
  ldp x2,x3,[sp,24]
  bl Ljit_intrinsic
72:
  bl Ljit_def_f
  ldr x30,[sp],48
  ret
// The guarded native takes the receiver and arguments in registers.
// object.hasOwnProperty(key). At its position a for-in loop knows the answer. The
// rows of Lshape_find have it for the other layouts.
Ljit_own:
  ldr x9,[CTX,JIT_TRY]
  cbz x9,1f
  mov w0,1
  bl Ljit_sync
1:
  ldr x1,[sp,8]
  sub x0,x1,2
  bl Ljit_forin_site
  str x0,[sp,16]
  ldr x0,[sp,8]
  bl Ljit_greg
  str x0,[sp,24]
  ldr x0,[sp,8]
  sub x0,x0,2
  bl Ljit_greg
  str x0,[sp,32]
  bl Ljit_next_stub
  ldr x0,[sp,16]
  cbz x0,2f
  ldr x0,[sp,32]
  ldr x1,[sp,24]
  bl Ljit_forin_key
  jit_ins b.NE .
  bl Ljit_bcold
  jit_emit add x16,x25,3
  b 3f
2:
  ldr x2,[sp,32]
  mov w1,0
  mov w3,0
  jit_rrr eor x16,x0,x27
  jit_emit sub x17,x16,x22
  jit_emit cmp x17,x24
  jit_ins b.HS .
  bl Ljit_bcold
  jit_emit mov x23,StrTag
  ldr x2,[sp,24]
  mov w1,0
  mov w3,0
  jit_rrr eor x23,x0,x23
  jit_emit ldr x17,[x16,OBJ_KIND]
  bl Ljit_field_row
  bl Ljit_base
  jit_ins b.NE .
  bl Ljit_bcold
  jit_emit cmp x23,0
  jit_emit cset x16,NE
  jit_emit add x16,x16,2
  jit_emit add x16,x16,x25
3:
  bl Ljit_here
  str x0,[sp,24]
  bl Ljit_cold_begin
  bl Ljit_own_call
  bl Ljit_here
  ldr x1,[sp,24]
  bl Ljit_fix
  jit_emit b .
  bl Ljit_cold_end
  mov w0,JIT_VAL_FLAG_BOOL
  ldr x30,[sp],48
  b Ljit_result16
// The same with the receiver, the key and the function in the frame x11 of an ordinary call.
// The code gets the result as from Ljit_call_entry, which has all other cases.
Ljit_own_frame:
  str x30,[sp,-16]!
  bl Ljit_next_stub
  jit_emit ldp x16,x12,[x11,FRAME_THIS]
  jit_emit add x17,x25,NativeOwn
  jit_emit cmp x12,x17
  jit_ins b.NE .
  bl Ljit_bcold
  jit_emit eor x16,x16,x27
  jit_emit sub x17,x16,x22
  jit_emit cmp x17,x24
  jit_ins b.HS .
  bl Ljit_bcold
  jit_emit ldur x23,[x11,-8]
  jit_emit mov x17,StrTag
  jit_emit eor x23,x23,x17
  jit_emit ldr x17,[x16,OBJ_KIND]
  bl Ljit_field_row
  jit_ins b.NE .
  bl Ljit_bcold
  jit_emit cmp x23,0
  jit_emit cset x23,NE
  jit_emit add x23,x23,2
  jit_emit add x23,x23,x25
  bl Ljit_here
  bl Ljit_cold_call
  ldr x30,[sp],16
  ret
// Emit the call of Linterp_own_entry. Runtime out: x16 = result
Ljit_own_call:
  str x30,[sp,-16]!
  bl Ljit_save
  ldr x0,[sp,24]
  sub x0,x0,2
  mov w1,1
  bl Ljit_argslot
  ldr x0,[sp,24]
  mov w1,0
  bl Ljit_argslot
  mov w1,16
  adr x2,Linterp_own_entry
  bl Ljit_imm
  jit_emit blr x16
  bl Ljit_restore
  ldr x30,[sp],16
  ret
// In: x0 = slot. Out: x0 = its value if this is a constant, or else 0. Clobbers: x1-x3
Ljit_const:
  mov x1,SLOT_SIZE
  madd x1,x0,x1,STA
  mov x0,0
  ldr w2,[x1,STATE_SLOTS+SLOT_VALUE]
  cbz w2,1f
  ldr x1,[CTX,JIT_VALUES]
  add x1,x1,x2,lsl 4
  ldr w2,[x1,JIT_VAL_FLAGS]
  tbz w2,0,1f
  ldr x0,[x1,JIT_VAL_BITS]
1:
  ret
// Call the quick entry x2 with the receiver and the arguments from their registers.
Ljit_quick:
  str x2,[sp,40]
  ldr x9,[CTX,JIT_TRY]
  cbz x9,1f
  mov w0,1
  bl Ljit_sync
1:
  ldr x0,[sp,8]
  sub x0,x0,2
  bl Ljit_greg
  str x0,[sp,24]
  ldr x0,[sp,8]
  ldrh w1,[BCP,2]
  cbz w1,3f
  bl Ljit_greg
  mov w3,w0
  mov w1,17
  mov w2,0
  jit_rrr mov x0,x0
  ldrh w1,[BCP,2]
  cmp w1,2
  b.LO 3f
  ldr x0,[sp,8]
  add x0,x0,1
  bl Ljit_greg
  mov w3,w0
  mov w1,23
  mov w2,0
  jit_rrr mov x0,x0
3:
  ldr w2,[sp,24]
  jit_ins eor x16,x0,x27
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  // The method read has checked the class of this receiver if both values are the same.
  ldr w0,[sp,16]
  bl Lquick_class
  mov x4,x2
  ldr x0,[sp,8]
  mov x1,SLOT_SIZE
  madd x1,x0,x1,STA
  sub x1,x1,3*SLOT_SIZE
  ldr w0,[x1,STATE_SLOTS+SLOT_VALUE]
  ldr w1,[x1,STATE_SLOTS+SLOT_SIZE+SLOT_VALUE]
  ldr x2,[CTX,JIT_VALUES]
  add x2,x2,x0,lsl 4
  ldp w0,w3,[x2,JIT_VAL_FLAGS]
  and w0,w0,JIT_VAL_FLAG_CONST
  cmp w3,w1
  ccmp w0,0,4,EQ
  ccmp x4,0,4,NE
  ldr x2,[sp,40]
  add x0,x2,QUICK_CHECKED
  csel x2,x0,x2,NE
  mov w1,30
  bl Ljit_imm
  jit_emit blr x30
  bl Ljit_base
  bl Ljit_next_stub
  jit_ins b.NE .
  bl Ljit_bcold
  bl Ljit_here
  str x0,[sp,24]
  bl Ljit_cold_begin
  bl Ljit_save
  ldr x0,[sp,8]
  sub x0,x0,2
  mov w1,0
  bl Ljit_argslot
  ldrh w1,[BCP,2]
  cbz w1,4f
  ldr x0,[sp,8]
  mov w1,1
  bl Ljit_argslot
  ldrh w1,[BCP,2]
  cmp w1,2
  b.LO 4f
  ldr x0,[sp,8]
  add x0,x0,1
  mov w1,2
  bl Ljit_argslot
4:
  mov w1,3
  ldr x2,[sp,16]
  bl Ljit_imm
  mov w1,4
  ldrh w2,[BCP,2]
  bl Ljit_imm
  mov w1,16
  adr x2,Lquick_general
  bl Ljit_imm
  jit_emit blr x16
  bl Ljit_restore
  bl Ljit_here
  ldr x1,[sp,24]
  bl Ljit_fix
  jit_emit b .
  bl Ljit_cold_end
  ldr w0,[sp,16]
  bl Lquick_flags
  ldr x30,[sp],48
  // Only an array that is not dense can run a script here. What the code knows stays true
  // after all other functions.
  cmp w1,ARRAY_METHOD_includes
  b.EQ Ljit_result16
  b Ljit_result_kept
// In:  w0 = id of a function with a quick entry
// Out: w0 = flags of its result, w1 = id
// Clobbers: w2 and flags
Lquick_flags:
  mov w1,w0
  sub w2,w1,CollectionMethods
  cmp w2,64
  b.HS 1f
  // has and delete
  and w2,w2,15
  sub w2,w2,1
  cmp w2,1
  mov w0,JIT_VAL_FLAG_BOOL
  csel w0,w0,wzr,LS
  ret
1:
  cmp w1,NativeDeref
  mov w0,JIT_VAL_FLAG_BOOL
  csel w0,w0,wzr,NE
  ret
// The same from the frame x11 of an ordinary call, for optimized code. Ljit_call_entry has all
// other cases, and the result comes in the same place.
// In: w0 = id, w1 = count of arguments, x2 = entry
Ljit_quick_frame:
  stp x30,x2,[sp,-32]!
  stp x0,x1,[sp,16]
  bl Ljit_next_stub
  jit_emit ldp x16,x12,[x11,FRAME_THIS]
  ldr w1,[sp,16]
  jit_ins add x17,x25,0
  orr w0,w0,w1,lsl 10
  str w0,[J],4
  jit_emit cmp x12,x17
  jit_ins b.NE .
  bl Ljit_bcold
  jit_emit eor x16,x16,x27
  ldr w1,[sp,24]
  cbz w1,1f
  jit_emit ldur x17,[x11,-8]
  ldr w1,[sp,24]
  cmp w1,2
  b.LO 1f
  jit_emit ldur x23,[x11,-16]
1:
  ldr x2,[sp,8]
  mov w1,30
  bl Ljit_imm
  jit_emit blr x30
  jit_ins b.NE .
  bl Ljit_bcold
  jit_emit mov x23,x16
  bl Ljit_here
  bl Ljit_cold_call
  ldr x30,[sp],32
  ret
Ljit_regexp:
  ldr x9,[CTX,JIT_TRY]
  cbz x9,1f
  mov w0,1
  bl Ljit_sync
1:
  bl Ljit_save
  ldr x0,[sp,8]
  sub x0,x0,2
  ldr w9,[sp,16]
  cmp w9,NativeRef+RegExpExec
  b.NE 1f
  mov w1,1
  bl Ljit_argslot
  ldr x0,[sp,8]
  mov w1,0
  bl Ljit_argslot
  adr x2,Linterp_exec_entry
  b 2f
1:
  mov w1,0
  bl Ljit_argslot
  ldr x0,[sp,8]
  mov w1,4
  bl Ljit_argslot
  ldr x0,[sp,8]
  add x0,x0,1
  mov w1,7
  bl Ljit_argslot
  adr x2,Linterp_replace_entry
2:
  mov w1,16
  bl Ljit_imm
  jit_emit blr x16
  bl Ljit_restore
  mov w0,0
  bl Ljit_result16
  ldr x30,[sp],48
  ret
Ljit_decimal:
  // Flat text with a constant decimal radix. Keep the exact integer
  // prefix in x17 and preserve the sign separately for negative zero.
  ldr x0,[sp,8]
  bl Ljit_greg
  mov w2,w0
  mov w1,0
  mov w3,0
  jit_emit mov x16,StrTag
  jit_rrr eor x16,x0,x16
  output_begin
    tst x16,0xffff800000000000
    b.NE 9f
2:
    ldrb w23,[x16],1
    cmp w23,32
    b.EQ 2b
    sub w17,w23,9
    cmp w17,4
    b.LS 2b
    tst w23,128
    b.NE 9f
    sub w17,w23,43
    cmp w17,2
    cset x21,EQ
    ccmp w17,0,4,NE
    b.NE 3f
    ldrb w23,[x16],1
3:
    sub w17,w23,48
    cmp w17,9
    b.HI 6f
4:
    ldrb w23,[x16],1
    sub w23,w23,48
    cmp w23,9
    b.HI 5f
    add x17,x17,x17,lsl 2
    add x17,x23,x17,lsl 1
    tst x17,0xffe0000000000000
    b.EQ 4b
    b 9f
5:
    ucvtf d31,x17
    fmov x16,d31
    orr x16,x16,x21,lsl 63
    b 7f
6:
    mov x16,NaNValue
7:
    cmp xzr,xzr
9:
  output_end
  bl Ljit_base
  mov w0,1
  bl Ljit_guard
  mov w0,JIT_VAL_FLAG_NUM
  ldr x30,[sp],48
  b Ljit_result16
Ljit_call_int:
  cmp w9,NativeRef+ParseInt
  b.NE 4f
  ldrh w9,[BCP,2]
  cmp w9,2
  b.EQ Ljit_decimal
  bl Ljit_allocg
  mov w24,w0
  ldr x0,[sp,8]
  bl Ljit_freg
  mov w2,w0
  bl Ljit_parse_int
  mov w0,1
  bl Ljit_guard
  mov w1,w24
  mov w2,0
  mov w3,16
  jit_rrr mov w0,w0
  b 3f
4:
  ldr x0,[sp,8]
  bl Ljit_isrc
  str x0,[sp,24]
  bl Ljit_allocg
  mov w24,w0
  ldr w9,[sp,16]
  cmp w9,NativeRef+Imul
  b.NE 1f
  ldr x0,[sp,8]
  add x0,x0,1
  bl Ljit_isrc
  mov w1,17
  bl Ljit_iemit
  str x0,[sp,32]
1:
  ldr x0,[sp,24]
  mov w1,16
  bl Ljit_iemit
  mov w2,w0
  mov w1,w24
  ldr w9,[sp,16]
  cmp w9,NativeRef+Imul
  b.NE 2f
  ldr w3,[sp,32]
  jit_rrr mul w0,w0,w0
  b 3f
2:
  mov w3,0
  jit_rrr clz w0,w0
3:
  bl Ljit_def_i
  ldr x30,[sp],48
  ret
.macro jit_chars tmp,count,low,base,relative
  output_begin
    interp_char_code x16,x17,w16,\tmp,\count,\low,\base,9918f,\relative
    b .
9918:
  output_end
  bl Ljit_char_view
.endm
// EQ if the unit in w16 can be the first of a pair.
.macro jit_high_surrogate
  jit_emit lsr w17,w16,10
  jit_emit cmp w17,0xd800>>10
.endm
Ljit_char_view:
  sub x0,J,4
  stp x30,x0,[sp,-16]!
  jit_emit str x30,[sp,-16]!
  mov w1,30
  adr x2,Linterp_char_view
  bl Ljit_imm
  jit_emit blr x30
  jit_emit ldr x30,[sp],16
  ldp x30,x0,[sp],16
  b Ljit_patch
Ljit_char_code:
  ldr x0,[sp,8]
  sub x0,x0,2
  bl Ljit_greg
  str x0,[sp,24]
  bl Ljit_allocg
  mov w24,w0
  ldr x0,[sp,8]
  bl Ljit_xsrc
  cmn x0,1
  b.EQ 1f
  mov w1,17
  bl Ljit_iemit
  mov w3,w0
  mov w2,0
  mov w1,17
  jit_rrr mov w0,w0
  b 2f
1:
  ldr x0,[sp,8]
  bl Ljit_freg
  mov w2,w0
  jit_ins fcvtzs x17,d0
  orr w0,w0,w2,lsl 5
  str w0,[J],4
2:
  ldr w3,[sp,24]
  mov w1,16
  mov w2,0
  jit_rrr mov x0,x0
  ldr w9,[sp,16]
  cmp w9,StringMethods+STRING_METHOD_at
  b.NE 21f
  jit_emit sxtw x17,w17
  jit_chars x21,x23,w23,x30,1
  b 22f
21:
  jit_chars x21,x23,w23,x30
22:
  bl Ljit_base
  mov w0,2
  bl Ljit_guard
  ldr w9,[sp,16]
  cmp w9,StringMethods
  mov w0,StringMethods+STRING_METHOD_at
  ccmp w9,w0,4,NE
  b.EQ 3f
  cmp w9,StringMethods+STRING_METHOD_codePointAt
  b.NE 23f
  jit_high_surrogate
  mov w0,0
  bl Ljit_guard
23:
  mov w1,w24
  mov w2,0
  mov w3,16
  jit_rrr mov w0,w0
  bl Ljit_def_i
  ldr x30,[sp],48
  ret
Ljit_from_char:
  bl Ljit_allocg
  mov w24,w0
  ldr x0,[sp,8]
  bl Ljit_isrc
  mov w1,16
  bl Ljit_iemit
  mov w1,16
  mov w2,w0
  mov w3,0
  jit_rrr uxth w0,w0
3:
  jit_emit cmp w16,256
  mov w0,2
  bl Ljit_guard
  bl Ljit_byte_string
  mov w0,JIT_VAL_FLAG_BYTE
  bl Ljit_def_g
  ldr x30,[sp],48
  ret
// Load the string of the unit in w16, below 256, into register w24.
Ljit_byte_string:
  str x30,[sp,-16]!
  mov w1,17
  adr x2,Lbyte_strings
  mov x0,StrTag
  orr x2,x2,x0
  bl Ljit_imm
  jit_ins add x0,x17,x16,lsl CHAR_SHIFT
  orr w0,w0,w24
  str w0,[J],4
  ldr x30,[sp],16
  ret
Ljit_call_array:
  ldr x0,[sp,8]
  sub x0,x0,2
  bl Ljit_greg
  str x0,[sp,24]
  mov x1,x0
  ldr x0,[sp,8]
  sub x0,x0,2
  bl Ljit_array_check
  mov x24,0
11:
  ldrh w10,[BCP,2]
  cmp x24,x10
  b.HS 1f
  ldr x0,[sp,8]
  add x0,x0,x24
  bl Ljit_greg
  add x10,sp,32
  strb w0,[x10,x24]
  add x24,x24,1
  b 11b
1:
  bl Ljit_allocg
  mov w24,w0
  bl Ljit_next_stub
  ldr x2,[sp,24]
  jit_ins eor x16,x0,x26
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  jit_emit ldp x30,x17,[x16]
  jit_emit ldr x23,[x16,24]
  jit_ins cbnz x23,.
  bl Ljit_bcold
  ldr w9,[sp,16]
  cmp w9,ARRAY_METHOD_at
  b.EQ 6f
  jit_emit tst x17,-SEALED_FLAG
  jit_ins b.NE .
  bl Ljit_bcold
  ldr w9,[sp,16]
  cmp w9,ArrayMethods+2
  b.EQ 2f
  b.HI 5f
  // Check the whole push before writing any elements.
  ldrh w9,[BCP,2]
  jit_ins add x23,x30,0
  orr w0,w0,w9,lsl 10
  str w0,[J],4
  jit_emit cmp x23,x17
  jit_ins b.HI .
  bl Ljit_bcold
  jit_emit cmp x23,DENSE_LIMIT
  jit_ins b.HI .
  bl Ljit_bcold
  jit_emit ldr x17,[x22,INDEXED_PROTO]
  jit_ins cbnz x17,.
  bl Ljit_bcold
  cbz w9,13f
  jit_emit ldr x17,[x16,16]
  ldrb w1,[sp,32]
  jit_ins str x0,[x17,x30,lsl 3]
  orr w0,w0,w1
  bl Ljit_heap_store
  cmp w9,1
  b.EQ 13f
  jit_emit add x17,x17,x30,lsl 3
  add x10,sp,32
  mov x11,1
12:
  ldrb w1,[x10,x11]
  jit_ins str x0,[x17]
  orr w0,w0,w1
  orr w0,w0,w11,lsl 10
  str w0,[J],4
  add x11,x11,1
  cmp x11,x9
  b.LO 12b
13:
  jit_emit str x23,[x16]
  jit_emit ucvtf d31,x23
  jit_ins fmov x0,d31
  b 3f
2:
  jit_ins cbz x30,.
  bl Ljit_bcold
  jit_emit sub x30,x30,1
  jit_emit ldr x17,[x16,16]
  jit_emit ldr x23,[x17,x30,lsl 3]
  jit_ins add x0,x25,ArrayHole
  orr w0,w0,w24
  str w0,[J],4
  jit_ins cmp x23,x0
  orr w0,w0,w24,lsl 16
  str w0,[J],4
  jit_ins b.EQ .
  bl Ljit_bcold
  jit_ins str x0,[x17,x30,lsl 3]
  orr w0,w0,w24
  bl Ljit_heap_store
  jit_emit str x30,[x16]
  jit_ins mov x0,x23
  b 3f
6:
  // at: a whole index, from the end if it is negative. The helper has the other cases.
  ldrb w1,[sp,32]
  jit_ins fmov d31,x0
  orr w0,w0,w1,lsl 5
  str w0,[J],4
  jit_emit fcvtzs x17,d31
  jit_emit scvtf d30,x17
  jit_emit fcmp d30,d31
  jit_ins b.NE .
  bl Ljit_bcold
  jit_emit cmp x17,0
  jit_emit add x23,x17,x30
  jit_emit csel x17,x23,x17,LT
  jit_emit cmp x17,x30
  jit_ins b.HS .
  bl Ljit_bcold
  jit_emit ldr x23,[x16,16]
  jit_emit ldr x23,[x23,x17,lsl 3]
  jit_emit sub x17,x23,x25
  jit_emit cmp x17,ArrayHole
  jit_ins b.EQ .
  bl Ljit_bcold
  jit_emit lsr x17,x17,32
  jit_emit cmp x17,(IntTag-Tag)>>32
  jit_emit b.NE .+12
  jit_emit scvtf d31,w23
  jit_emit fmov x23,d31
  jit_ins mov x0,x23
  b 3f
5:
  jit_emit ldr x17,[x22,INDEXED_PROTO]
  jit_ins cbnz x17,.
  bl Ljit_bcold
  ldrb w1,[sp,32]
  jit_ins mov x17,x0
  orr w0,w0,w1,lsl 16
  str w0,[J],4
  jit_emit cmp x17,x25
  jit_emit ccmp x17,x26,2,HS
  jit_ins b.LO .
  bl Ljit_bcold
  jit_emit ldr x16,[x16,16]
  output_begin
    interp_indexof x17,x16,x30,x23,x21
  output_end
  bl Ljit_base
  jit_ins fmov x0,d31
3:
  orr w0,w0,w24
  str w0,[J],4
  // Growth, holes and accessors use the ordinary array implementation.
  bl Ljit_here
  str x0,[sp,40]
  bl Ljit_cold_begin
  bl Ljit_save
  // Copy the pinned arguments directly into the helper stack slots.
  ldrh w9,[BCP,2]
  add x10,sp,32
  mov x11,0
31:
  cmp x11,x9
  b.HS 4f
  ldrb w1,[x10,x11]
  jit_ins stp x0,x0,[sp,-16]!
  orr w0,w0,w1
  orr w0,w0,w1,lsl 10
  str w0,[J],4
  add x11,x11,1
  b 31b
4:
  ldr w3,[sp,24]
  jit_ins mov x0,x0
  orr w0,w0,w3,lsl 16
  str w0,[J],4
  jit_ins add x3,sp,0
  orr w0,w0,w9,lsl 14
  str w0,[J],4
  mov w1,2
  ldr x2,[sp,16]
  bl Ljit_imm
  mov w1,5
  ldrh w2,[BCP,2]
  bl Ljit_imm
  jit_emit ldr x16,[x22,RT_ARRAY]
  jit_emit blr x16
  ldrh w1,[BCP,2]
  jit_ins add sp,sp,0
  orr w0,w0,w1,lsl 14
  str w0,[J],4
  bl Ljit_restore
  mov w1,w24
  mov w2,0
  mov w3,16
  jit_rrr mov x0,x0
  bl Ljit_here
  ldr x1,[sp,40]
  bl Ljit_fix
  mov w0,0x14000000
  str w0,[J],4
  bl Ljit_cold_end
  jit_epoch
  mov w0,0
  bl Ljit_def_g
  ldr x30,[sp],48
  ret

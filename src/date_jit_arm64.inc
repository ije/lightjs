// Baseline code for the getters of dates, getTime, valueOf and setTime. A site
// that reached one before checks the method and the receiver, then reads the
// cache of DATE_ZONE. Anything else leaves to the interpreter before a side effect.

#define DATE_LAST 8640000000000000

// Accept sites with the right number of arguments.
// In: w10 = native id, w12 = argument count, x9 = first argument slot
Ljit_date_call:
  cmp w10,NativeRef+DateSetTime
  b.EQ 1f
  cbz w12,Ljit_call_direct
  b Ljit_call_plain
1:
  cmp w12,1
  b.NE Ljit_call_plain
  stp x30,x9,[sp,-32]!
  stp x10,x12,[sp,16]
  mov x0,x9
  bl Ljit_numable
  ldp x10,x12,[sp,16]
  ldp x30,x9,[sp],32
  cbnz w0,Ljit_call_direct
  b Ljit_call_plain

// Check a receiver and read its time value.
// In: w2 = register of the receiver, w4 = native id
// Out: code that leaves EQ, or NE for anything but a valid receiver. Then x17 is
//   the entry of the cache for a cached getter. For the others x16 is the raw
//   receiver and x17 its time value. The code clobbers x30.
// Clobbers: x0-x4, x9, x10
Ljit_date_read:
  str x30,[sp,-16]!
  jit_emit mov x17,ObjTag
  jit_ins eor x16,x0,x17
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  sub w10,w4,NativeRef+DateGet
  cmp w10,DateOffset-DateGet
  b.HI 3f
  output_begin
    tst x16,0xffff000000000000
    b.NE 9f
    ldr x17,[x16,8]
    cmp x17,DateCtor
    b.NE 9f
    ldr x16,[x16,32]
    ldr x17,[x22,DATE_ZONE]
    cmp x17,1
    b.LT 9f
Ldate_entry_load:
    ldr x30,[x17,DATE_LOCAL]!
    cmp x30,x16
    b.EQ 9f
    ldr x30,[x22,DATE_ZONE]
    ldr x30,[x30,DATE_REFRESH]
    blr x30
9:
Ldate_entry_end:
  output_end
  b.EQ 1f
  tbz w10,0,2f
  mov w9,DATE_UTC
1:
  mov w0,DATE_OFFSET
  csel w9,w0,w9,EQ
  sub x1,J,Ldate_entry_end-Ldate_entry_load
  ldr w0,[x1]
  orr w0,w0,w9,lsl 12
  str w0,[x1]
2:
  ldr x30,[sp],16
  ret
3:
  output_begin
    tst x16,0xffff000000000000
    b.NE 9f
    ldr x17,[x16,8]
    cmp x17,DateCtor
    b.NE 9f
    ldr x17,[x16,32]
9:
  output_end
  ldr x30,[sp],16
  ret

// The method has been checked. [sp,8] = first argument slot, [sp,16] = id.
Ljit_date:
  ldr w4,[sp,16]
  cmp w4,NativeRef+DateSetTime
  b.NE 1f
  ldr x0,[sp,8]
  bl Ljit_freg
  str x0,[sp,24]
1:
  ldr x0,[sp,8]
  sub x0,x0,2
  bl Ljit_greg
  mov w2,w0
  ldr w4,[sp,16]
  bl Ljit_date_read
  mov w0,1
  bl Ljit_guard
  ldr w4,[sp,16]
  cmp w4,NativeRef+DateSetTime
  b.EQ Ljit_date_set
  sub w9,w4,NativeRef+DateGet
  cmp w9,DateOffset-DateGet
  b.HS 1f
  bl Ljit_allocg
  mov w24,w0
  ldr w9,[sp,16]
  sub w9,w9,NativeRef+DateGet
  bl Ljit_date_field
  bl Ljit_def_i
  ldr x30,[sp],48
  ret
1:
  bl Ljit_date_number
  mov w0,JIT_VAL_FLAG_NUM
  bl Ljit_result16
  ldr x30,[sp],48
  ret

// In: w9 = 2 * field, plus 1 for UTC, w24 = register
// Out: code that loads the field of entry x17
Ljit_date_field:
  lsr w9,w9,1
  jit_ins ldr w0,[x17,DATE_FIELDS]
  orr w0,w0,w24
  // The offset of a word counts words, and a field has two.
  add w0,w0,w9,lsl 11
  str w0,[J],4
  ret

// In: w4 = id of getTimezoneOffset, getTime or valueOf
// Out: code that moves the result to x16
Ljit_date_number:
  cmp w4,NativeRef+DateOffset
  jit_ins ldr x16,[x17,DATE_FIELDS]
  ldr w1,1f
  csel w0,w0,w1,EQ
  str w0,[J],4
  ret
1:
  mov x16,x17

// Only a valid time is stored here.
Ljit_date_set:
  ldr w2,[sp,24]
  jit_ins frintz d31,d0
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  output_begin
    movi d30,0
    // The sum has no negative zero.
    fadd d31,d31,d30
    fcvtzs x17,d31
    cmp x17,0
    cneg x17,x17,MI
    mov x23,DATE_LAST&0xffff0000
    movk x23,(DATE_LAST>>32)&65535,lsl 32
    movk x23,DATE_LAST>>48,lsl 48
    cmp x17,x23
    // NaN became 0.
    fccmp d31,d31,1,LS
  output_end
  mov w0,1
  bl Ljit_guard
  jit_emit str d31,[x16,32]
  jit_emit fmov x16,d31
  mov w0,JIT_VAL_FLAG_NUM
  bl Ljit_result16
  ldr x30,[sp],48
  ret

// Fill an entry of the cache for machine code.
// In: x16 = time value, x17 = entry
// Out: EQ, or NE for an invalid date
// Clobbers: x30
Ldate_refresh:
  stp x0,x1,[sp,-176]!
  stp x2,x3,[sp,16]
  stp x4,x5,[sp,32]
  stp x6,x7,[sp,48]
  stp x8,x9,[sp,64]
  stp x10,x11,[sp,80]
  stp x12,x13,[sp,96]
  stp x14,x15,[sp,112]
  stp d0,d1,[sp,128]
  stp x16,x17,[sp,144]
  str x30,[sp,160]
  fmov d0,x16
  fcmp d0,d0
  b.VS 9f
  fcvtzs A,d0
  ldr C,[S,DATE_ZONE]
  sub x10,x17,C
  cmp x10,DATE_UTC
  b.EQ 3f
  mov x9,A
  ldp D,E,[C,DATE_SPAN_START]
  cmp A,D
  ccmp A,E,0,GE
  b.GE 5f
  ldr A,[C,DATE_SPAN_SHIFT]
2:
  cbnz x10,6f
  add A,A,x9
3:
  ldr x17,[sp,152]
  add B,x17,DATE_FIELDS
  bl Ldate_split_near
4:
  ldp x16,x17,[sp,144]
  str x16,[x17]
  cmp x16,x16
9:
  ldp x16,x17,[sp,144]
  ldr x30,[sp,160]
  ldp d0,d1,[sp,128]
  ldp x14,x15,[sp,112]
  ldp x12,x13,[sp,96]
  ldp x10,x11,[sp,80]
  ldp x8,x9,[sp,64]
  ldp x6,x7,[sp,48]
  ldp x4,x5,[sp,32]
  ldp x2,x3,[sp,16]
  ldp x0,x1,[sp],176
  ret
5:
  bl Ldate_far_offset
  b 2b
6:
  bl Ldate_offset_minutes
  ldr x17,[sp,152]
  str A,[x17,DATE_FIELDS]
  b 4b

// Another span of time, or the host, which can use all registers of C.
// In: A = instant, C = cache of dates
// Out: A = offset in milliseconds
// Preserves: x9, x10, v2..v31
Ldate_far_offset:
  stp x9,x10,[sp,-272]!
  str x30,[sp,16]
  stp d2,d3,[sp,32]
  stp d4,d5,[sp,48]
  stp d6,d7,[sp,64]
  stp d8,d9,[sp,80]
  stp d10,d11,[sp,96]
  stp d12,d13,[sp,112]
  stp d14,d15,[sp,128]
  stp d16,d17,[sp,144]
  stp d18,d19,[sp,160]
  stp d20,d21,[sp,176]
  stp d22,d23,[sp,192]
  stp d24,d25,[sp,208]
  stp d26,d27,[sp,224]
  stp d28,d29,[sp,240]
  stp d30,d31,[sp,256]
  bl Ldate_instant_offset
  ldp d2,d3,[sp,32]
  ldp d4,d5,[sp,48]
  ldp d6,d7,[sp,64]
  ldp d8,d9,[sp,80]
  ldp d10,d11,[sp,96]
  ldp d12,d13,[sp,112]
  ldp d14,d15,[sp,128]
  ldp d16,d17,[sp,144]
  ldp d18,d19,[sp,160]
  ldp d20,d21,[sp,176]
  ldp d22,d23,[sp,192]
  ldp d24,d25,[sp,208]
  ldp d26,d27,[sp,224]
  ldp d28,d29,[sp,240]
  ldp d30,d31,[sp,256]
  ldr x30,[sp,16]
  ldp x9,x10,[sp],272
  ret

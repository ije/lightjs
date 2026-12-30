// Baseline DataView methods. A site that reached one before checks the
// method, the receiver and the range, then accesses the bytes directly.
// Anything else leaves to the interpreter before a side effect.
#define VIEW_KIND 0       // 0 = Int8 ... 8 = Float64, as TypedMarker + kind
#define VIEW_SETTER 4
#define VIEW_RECEIVER 8
#define VIEW_VALUE 16
#define VIEW_LITTLE 24    // 0 native order, 1 reversed, 2 + register for either
#define VIEW_INDEX 32     // as Ljit_xsrc returns it, or -1 - float register

// Accept sites with numeric operands and a boolean or missing byte order.
// In: w11 = method - getInt8, w12 = argument count, x9 = first argument slot
// Out: the kind in w13 and 1 in w14 for a setter
Ljit_view_call:
  str x30,[sp,-48]!
  stp x9,x10,[sp,16]
  str x12,[sp,32]
  bl Ljit_view_kind
  stp w13,w14,[sp,8]
  // BigInt and Float16 elements need more than a load.
  cmp w13,2
  ccmp w13,8,2,NE
  b.HI 9f
  sub w0,w12,w14
  sub w0,w0,1
  cmp w0,1
  b.HI 9f
  mov x0,x9
  bl Ljit_numable
  cbz w0,9f
  ldr w14,[sp,12]
  cbz w14,1f
  ldr x0,[sp,16]
  add x0,x0,1
  bl Ljit_numable
  cbz w0,9f
1:
  ldr x9,[sp,16]
  ldr x12,[sp,32]
  ldr w14,[sp,12]
  bl Ljit_view_little
  mov w1,w0
  ldp x9,x10,[sp,16]
  ldr x12,[sp,32]
  ldr x30,[sp],48
  tbnz w1,31,Ljit_call_plain
  b Ljit_call_direct
9:
  ldr x30,[sp],48
  b Ljit_call_plain

// In: w11 = method - getInt8. Out: w13 = kind, w14 = 1 for a setter
Ljit_view_kind:
  subs w13,w11,11
  cset w14,HS
  csel w13,w13,w11,HS
  // The BigInt setters lie between the two groups.
  cmp w11,9
  csinv w13,w13,wzr,LO
  cbz w14,1f
  sub w13,w11,11
1:
  ret

// The byte order that the site asks for.
// In: x9 = first argument slot, w12 = argument count, w14 = setter
// Out: w0 = 0 little, 1 big, 2 not constant, -1 unsupported. x1 = its slot
// Clobbers: x2, x3
Ljit_view_little:
  add x1,x9,1
  add x1,x1,x14
  sub w0,w12,w14
  cmp w0,2
  mov w0,1
  b.NE 1f
  mov x2,SLOT_SIZE
  madd x2,x1,x2,STA
  ldr w2,[x2,STATE_SLOTS+SLOT_VALUE]
  mov w0,2
  cbz w2,1f
  ldr x3,[CTX,JIT_VALUES]
  add x3,x3,x2,lsl 4
  ldr w2,[x3,JIT_VAL_FLAGS]
  tbz w2,0,1f
  ldr x3,[x3,JIT_VAL_BITS]
  sub x3,x3,JS_TAG
  cmp x3,3
  cset w0,NE
  csinv w0,w0,wzr,LS
1:
  ret

// The method has been checked. [sp,8] = first argument slot, [sp,16] = id.
Ljit_view:
  sub sp,sp,48
  mov w11,w10
  bl Ljit_view_kind
  stp w13,w14,[sp,VIEW_KIND]
  ldr x0,[sp,56]
  sub x0,x0,2
  bl Ljit_greg
  str x0,[sp,VIEW_RECEIVER]
  ldp w13,w14,[sp,VIEW_KIND]
  cbz w14,2f
  ldr x0,[sp,56]
  add x0,x0,1
  cmp w13,7
  b.HS 1f
  bl Ljit_isrc
  str x0,[sp,VIEW_VALUE]
  b 2f
1:
  bl Ljit_freg
  str x0,[sp,VIEW_VALUE]
2:
  ldr x9,[sp,56]
  ldrh w12,[BCP,2]
  ldp w13,w14,[sp,VIEW_KIND]
  mov w0,0
  cmp w13,3
  b.LO 3f
  bl Ljit_view_little
  cmp w0,2
  b.NE 3f
  mov x0,x1
  bl Ljit_greg
  add w0,w0,2
3:
  str x0,[sp,VIEW_LITTLE]
  ldr x0,[sp,56]
  bl Ljit_xsrc
  tbz x0,63,4f
  ldr x0,[sp,56]
  bl Ljit_freg
  mvn x0,x0
4:
  str x0,[sp,VIEW_INDEX]
  ldp w13,w14,[sp,VIEW_KIND]
  cbnz w14,6f
  cmp w13,7
  b.HS 5f
  bl Ljit_allocg
  mov w24,w0
  b 6f
5:
  bl Ljit_allocf
  mov w24,w0
6:
  bl Ljit_next_stub
  bl Ljit_view_check
  bl Ljit_cold_begin
  bl Ljit_exit_body
  bl Ljit_cold_end
  ldp w13,w14,[sp,VIEW_KIND]
  cbnz w14,Ljit_view_store
  adr x10,Ljit_view_loads
  ldr w0,[x10,x13,lsl 2]
  str w0,[J],4
  mov w0,16
  bl Ljit_view_order
  mov w2,w0
  mov w1,w24
  mov w3,0
  ldr w13,[sp,VIEW_KIND]
  cmp w13,7
  b.HS 2f
  cmp w13,3
  b.NE 1f
  jit_rrr sxth w0,w0
  bl Ljit_def_i
  b 9f
1:
  mov w3,w2
  mov w2,0
  jit_rrr mov w0,w0
  ldr w13,[sp,VIEW_KIND]
  cmp w13,6
  b.EQ 11f
  bl Ljit_def_i
  b 9f
11:
  bl Ljit_def_u
  b 9f
2:
  b.HI 3f
  mov w1,31
  jit_rrr fmov s0,w0
  mov w1,w24
  mov w2,31
  mov w3,0
  jit_rrr fcvt d0,s0
  b 4f
3:
  jit_rrr fmov d0,x0
4:
  // A NaN from memory can look like a tagged value.
  jit_ins fcmp d0,d0
  orr w0,w0,w24,lsl 5
  orr w0,w0,w24,lsl 16
  str w0,[J],4
  jit_emit b.VC .+12
  jit_emit mov x16,NaNValue
  jit_ins fmov d0,x16
  orr w0,w0,w24
  str w0,[J],4
  bl Ljit_def_f
9:
  add sp,sp,48
  ldr x30,[sp],48
  ret

Ljit_view_store:
  ldr x0,[sp,VIEW_VALUE]
  cmp w13,7
  b.HS 1f
  mov w1,23
  bl Ljit_iemit
  b 3f
1:
  mov w2,w0
  mov w3,0
  b.HI 2f
  mov w1,31
  jit_rrr fcvt s0,d0
  jit_emit fmov w23,s31
  mov w0,23
  b 3f
2:
  mov w1,23
  jit_rrr fmov x0,d0
  mov w0,23
3:
  bl Ljit_view_order
  ldr w13,[sp,VIEW_KIND]
  adr x10,Ljit_view_stores
  ldr w1,[x10,x13,lsl 2]
  orr w0,w0,w1
  bl Ljit_heap_store
  mov x1,JS_TAG
  mov w0,JIT_VAL_FLAG_CONST
  bl Ljit_const_acc
  b 9b

// Emit every check. Leaves the first byte in x16 and the offset in x17.
Ljit_view_check:
  str x30,[sp,-16]!
  ldr w2,[sp,16+VIEW_RECEIVER]
  mov w1,0
  mov w3,0
  jit_rrr eor x16,x0,x27
  jit_emit sub x17,x16,x22
  jit_emit cmp x17,x24
  jit_ins b.HS .
  bl Ljit_bcold
  jit_emit ldr x17,[x16,8]
  jit_emit cmp x17,ViewMarker
  jit_ins b.NE .
  bl Ljit_bcold
  ldr w14,[sp,16+VIEW_SETTER]
  cbz w14,1f
  jit_emit ldr x17,[x16,TYPED_FLAGS]
  jit_emit tst x17,TB_IMMUTABLE
  jit_ins b.NE .
  bl Ljit_bcold
1:
  ldr w3,[sp,16+VIEW_LITTLE]
  subs w3,w3,2
  b.LO 2f
  // undefined, null, false and true are the four lowest tagged values.
  jit_ins sub x17,x0,x25
  orr w0,w0,w3,lsl 5
  str w0,[J],4
  jit_emit cmp x17,3
  jit_ins b.HI .
  bl Ljit_bcold
2:
  ldr x0,[sp,16+VIEW_INDEX]
  tbz x0,63,3f
  mvn w2,w0
  mov w1,0
  mov w3,0
  jit_rrr fcvtzs x17,d0
  b 5f
3:
  mov w1,17
  bl Ljit_iemit
  mov w2,w0
  mov w1,0
  mov w3,0
  ldr x0,[sp,16+VIEW_INDEX]
  tbnz x0,61,4f
  jit_rrr sxtw x17,w0
  b 5f
4:
  mov w3,w2
  mov w2,0
  jit_rrr mov w17,w0
5:
  ldr w13,[sp,16+VIEW_KIND]
  adr x10,Ljit_view_sizes
  ldrb w13,[x10,x13]
  jit_emit ldr x30,[x16,TYPED_COUNT]
  jit_ins subs x30,x30,0
  orr w0,w0,w13,lsl 10
  str w0,[J],4
  jit_ins b.LO .
  bl Ljit_bcold
  jit_emit cmp x17,x30
  jit_ins b.HI .
  bl Ljit_bcold
  jit_emit ldr x16,[x16,TYPED_DATA]
  ldr x30,[sp],16
  ret

// Emit the change of byte order for the register w0.
// Out: w0 = register that holds the result
// Clobbers: x1-x3, x10, x13
Ljit_view_order:
  ldr w1,[sp,VIEW_LITTLE]
  cbz w1,9f
  mov w2,w0
  subs w3,w1,2
  b.LO 1f
  jit_ins sub x30,x0,x25
  orr w0,w0,w3,lsl 5
  str w0,[J],4
  jit_emit cmp x30,3
1:
  ldr w13,[sp,VIEW_KIND]
  adr x10,Ljit_view_reverse
  ldr w0,[x10,x13,lsl 2]
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  cmp w1,2
  b.LO 1f
  jit_ins csel x30,x0,x30,EQ
  orr w0,w0,w2,lsl 5
  str w0,[J],4
1:
  mov w0,30
9:
  ret
Ljit_view_sizes:
  .byte 1,1,2,2,2,4,4,4,8
  .balign 4
Ljit_view_loads:
  ldrsb w16,[x16,x17]
  ldrb w16,[x16,x17]
  ldrh w16,[x16,x17]
  ldrh w16,[x16,x17]
  ldrh w16,[x16,x17]
  ldr w16,[x16,x17]
  ldr w16,[x16,x17]
  ldr w16,[x16,x17]
  ldr x16,[x16,x17]
Ljit_view_stores:
  strb w0,[x16,x17]
  strb w0,[x16,x17]
  strh w0,[x16,x17]
  strh w0,[x16,x17]
  strh w0,[x16,x17]
  str w0,[x16,x17]
  str w0,[x16,x17]
  str w0,[x16,x17]
  str x0,[x16,x17]
Ljit_view_reverse:
  rev x30,x0
  rev x30,x0
  rev16 w30,w0
  rev16 w30,w0
  rev16 w30,w0
  rev w30,w0
  rev w30,w0
  rev w30,w0
  rev x30,x0

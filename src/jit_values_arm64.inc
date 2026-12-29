// Encoders. They use x0-x7 only.
Ljit_put:
  orr w0,w0,w1
  orr w0,w0,w2,lsl 5
  orr w0,w0,w3,lsl 16
  str w0,[J],4
  ret
// Both JIT tiers send their heap writes here. Frame and spill stores
// use the ordinary memory emitters.
Ljit_heap_field:
  jit_ins str x0,[x0]
Ljit_heap_offset:
  lsr x3,x3,3
  orr w0,w0,w1
  orr w0,w0,w2,lsl 5
  orr w0,w0,w3,lsl 10
Ljit_heap_store:
  str w0,[J],4
  ret
Ljit_heap_init:
Ljit_putm:
  lsr x3,x3,3
  orr w0,w0,w1
  orr w0,w0,w2,lsl 5
  orr w0,w0,w3,lsl 10
  str w0,[J],4
  ret
// w1 = register, x2 = value. A value that needs three instructions or
// more is loaded from the constants instead.
Ljit_imm:
  mov w3,0
  tst x2,0xffff
  cinc w3,w3,NE
  tst x2,0xffff0000
  cinc w3,w3,NE
  tst x2,0xffff00000000
  cinc w3,w3,NE
  tst x2,0xffff000000000000
  cinc w3,w3,NE
  cmp w3,3
  b.LO 0f
Ljit_lit64:
  // Chain equal hash codes without changing literal order.
  eor x0,x2,x2,lsr 16
  eor x0,x0,x2,lsr 32
  and x0,x0,0x1ff8
  add x0,x0,JIT_LIT_HASH
  ldr x3,[CTX,x0]
  ldr x4,[CTX,JIT_LIT]
5:
  cbz x3,6f
  ldr x5,[x3]
  cmp x5,x2
  b.EQ 7f
  add x3,x3,LIT_LINKS
  ldr x3,[x3]
  b 5b
6:
  ldr x3,[CTX,JIT_LITPOS]
  sub x5,x3,x4
  cmp x5,LIT_LINKS
  b.HS Ljit_fail
  add x5,x3,LIT_LINKS
  ldr x4,[CTX,x0]
  str x4,[x5]
  str x3,[CTX,x0]
  str x2,[x3]
  add x5,x3,8
  str x5,[CTX,JIT_LITPOS]
  ldr x4,[CTX,JIT_LIT]
7:
Ljit_literal:
  sub x3,x3,x4
  mov x0,LIT_BIAS
  add x3,x3,x0
  ldr x0,[CTX,JIT_MODE]
  cbnz x0,8f
  ldr x0,[CTX,JIT_OUT]
  sub x0,J,x0
  b 9f
8:
  ldr x0,[CTX,JIT_COLD]
  sub x0,J,x0
  mov x4,COLD_BIAS
  add x0,x0,x4
9:
  ldr x4,[CTX,JIT_FIXPOS]
  stp x0,x3,[x4],16
  str x4,[CTX,JIT_FIXPOS]
  mov w0,0x58000000
  orr w0,w0,w1
  str w0,[J],4
  ret
0:
  mov w3,0
  mov w4,0
1:
  and x5,x2,0xffff
  cbz x5,2f
  mov w0,0xd2800000
  cbz w4,3f
  mov w0,0xf2800000
3:
  orr w0,w0,w3,lsl 21
  orr w0,w0,w5,lsl 5
  orr w0,w0,w1
  str w0,[J],4
  mov w4,1
2:
  lsr x2,x2,16
  add w3,w3,1
  cmp w3,4
  b.LO 1b
  cbnz w4,4f
  mov w0,0xd2800000
  orr w0,w0,w1
  str w0,[J],4
4:
  ret
// sub x21,x20,frame
Ljit_base:
  jit_ins sub x21,x20,0
  ldr x1,[CTX,JIT_FRAME]
  orr w0,w0,w1,lsl 10
  str w0,[J],4
  ret
// w0 = slot. Returns the offset of its home from x21 in x3.
Ljit_homeoff:
  ldr x3,[CTX,JIT_NREGS]
  ldr x4,[CTX,JIT_FRAME]
  cmp x0,x3
  b.HS 1f
  sub x3,x4,x0,lsl 3
  sub x3,x3,8
  ret
1:
  sub x5,x0,x3
  add x3,x4,x5,lsl 3
  ret
// Load a value into general register w1. w4 = kind of place: 0 general
// register, 1 float, 2 constant, 3 home, 4 int32, 5 uint32. w5 = its number.
.macro jit_box_int op:vararg
  jit_ins \op
  // Place 5 selects UCVTF instead of SCVTF.
  bfi w0,w4,16,1
.endm
Ljit_load_g:
  str x30,[sp,-16]!
  cmp w4,1
  b.EQ 1f
  b.HI 2f
  cmp w1,w5
  b.EQ 9f
  mov w2,0
  mov w3,w5
  jit_rrr mov x0,x0
  b 9f
1:
  mov w2,w5
  mov w3,0
  jit_rrr fmov x0,d0
  b 9f
2:
  cmp w4,2
  b.NE 3f
  ldr x2,[CTX,JIT_VALUES]
  add x2,x2,w5,uxtw 4
  ldr w3,[x2,JIT_VAL_FLAGS]
  ldr x2,[x2,JIT_VAL_BITS]
  tbnz w3,11,8f
  bl Ljit_imm
  b 9f
8:
  // A join or interpreter exit needs the actual function. Preserve
  // the temporaries used by parallel moves and the OSR entry address.
  str w1,[sp,8]
  bl Ljit_here
  and x0,x0,COLD_BIAS-1
  cmp x0,0x70000
  b.HS Ljit_fail
  jit_emit stp x16,x17,[sp,-48]!
  jit_emit stp d30,d31,[sp,16]
  jit_emit str x30,[sp,32]
  mov w1,16
  bl Ljit_imm
  mov w1,17
  adr x2,Lopt_stub_closure
  bl Ljit_imm
  jit_emit blr x17
  jit_emit ldr x30,[sp,32]
  jit_emit str x16,[sp,32]
  jit_emit ldp d30,d31,[sp,16]
  jit_emit ldp x16,x17,[sp],32
  jit_ins ldr x0,[sp],16
  ldr w1,[sp,8]
  orr w0,w0,w1
  str w0,[J],4
  b 9f
3:
  mov w6,w1
  cmp w4,4
  b.LO 31f
  jit_box_int scvtf d30,w0
  orr w0,w0,w5,lsl 5
  str w0,[J],4
  jit_ins fmov x0,d30
  orr w0,w0,w6
  str w0,[J],4
  b 9f
31:
  mov w0,w5
  bl Ljit_homeoff
  mov w1,w6
  mov w2,21
  jit_mem ldr x0,[x0]
9:
  ldr x30,[sp],16
  ret
// w1 = destination, x2 = bits. FMOV encodes a sign, three exponent
// bits and four fraction bits. The remaining fraction must be zero.
Ljit_double_const:
  cbnz x2,1f
  jit_ins fmov d0,xzr
  b 2f
1:
  tst x2,0xffffffffffff
  b.NE 3f
  ubfx x3,x2,54,9
  sub w3,w3,255
  cmp w3,1
  b.HI 3f
  lsr x3,x2,56
  bfxil x3,x2,48,7
  jit_ins fmov d0,2.0
  orr w0,w0,w3,lsl 13
2:
  orr w0,w0,w1
  str w0,[J],4
  ret
3:
  stp x30,x1,[sp,-16]!
  mov w1,17
  bl Ljit_imm
  ldp x30,x1,[sp],16
  mov w2,17
  mov w3,0
  jit_ins fmov d0,x0
  b Ljit_put

// The same into float register w1.
Ljit_load_f:
  str x30,[sp,-16]!
  cmp w4,1
  b.EQ 1f
  b.HI 2f
  mov w2,w5
  mov w3,0
  jit_rrr fmov d0,x0
  b 9f
1:
  cmp w1,w5
  b.EQ 9f
  mov w2,w5
  mov w3,0
  jit_rrr fmov d0,d0
  b 9f
2:
  cmp w4,2
  b.NE 3f
  ldr x2,[CTX,JIT_VALUES]
  add x2,x2,w5,uxtw 4
  ldr w3,[x2,JIT_VAL_FLAGS]
  tbnz w3,11,Ljit_fail
  ldr x2,[x2,JIT_VAL_BITS]
  ldr x30,[sp],16
  b Ljit_double_const
3:
  mov w6,w1
  cmp w4,4
  b.LO 31f
  jit_box_int scvtf d0,w0
  orr w0,w0,w6
  orr w0,w0,w5,lsl 5
  str w0,[J],4
  b 9f
31:
  mov w0,w5
  bl Ljit_homeoff
  mov w1,w6
  mov w2,21
  jit_mem ldr d0,[x0]
9:
  ldr x30,[sp],16
  ret
// w0 = value, w2 = preferred register class. Returns the place in w4, w5;
// w4 is -1 if the value is nowhere.
Ljit_locate:
  // Try the preferred bank first. Pack 16 comparisons into nibbles
  // and keep the highest register with the requested value.
  dup v16.4s,w0
  mov w4,w2
1:
  lsl w6,w4,4
2:
  add x3,STA,x4,lsl 7
  add x3,x3,x6,lsl 2
  ldp q17,q18,[x3]
  ldp q19,q20,[x3,32]
  cmeq v17.4s,v17.4s,v16.4s
  cmeq v18.4s,v18.4s,v16.4s
  cmeq v19.4s,v19.4s,v16.4s
  cmeq v20.4s,v20.4s,v16.4s
  uzp1 v17.8h,v17.8h,v18.8h
  uzp1 v19.8h,v19.8h,v20.8h
  uzp1 v17.16b,v17.16b,v19.16b
  shrn v17.8b,v17.8h,4
  fmov x5,d17
  cbnz x5,7f
  subs w6,w6,16
  b.HS 2b
  eor w4,w4,1
  cmp w4,w2
  b.NE 1b
  ldr x5,[CTX,JIT_VALUES]
  add x5,x5,w0,uxtw 4
  ldr w3,[x5,JIT_VAL_FLAGS]
  tbnz w3,0,4f
  tbz w3,11,5f
  cbnz w2,Ljit_fail
4:
  mov w4,2
  mov w5,w0
  ret
5:
  add x5,STA,STATE_SLOTS
  mov x3,0
  ldr x6,[CTX,JIT_NSLOTS]
6:
  ldr w4,[x5,SLOT_HOME]
  cmp w4,w0
  b.EQ 9f
  add x5,x5,SLOT_SIZE
  add x3,x3,1
  cmp x3,x6
  b.LO 6b
  // The only copy is an integer in a general register.
  orr w3,w0,INT_EXACT
  mov x5,0
61:
  ldr w4,[STA,x5,lsl 2]
  cmp w4,w3
  b.EQ 62f
  add x5,x5,1
  cmp x5,16
  b.LO 61b
  mov w4,-1
  ret
62:
  ldr x4,[CTX,JIT_VALUES]
  add x4,x4,x0,lsl 4
  ldr w4,[x4,JIT_VAL_FLAGS]
  ubfx w4,w4,10,1
  add w4,w4,4
  ret
7:
  clz x5,x5
  add w6,w6,15
  sub w5,w6,w5,lsr 2
  ret
9:
  mov w4,3
  mov w5,w3
  ret
// w0 = flags, x1 = bits. Returns the new value in w0.
Ljit_newval:
  ldp x3,x2,[CTX,JIT_VALUES]
  cmp x2,0xf0000
  b.HS Ljit_fail
  add x4,x3,x2,lsl 4
  str x1,[x4,JIT_VAL_BITS]
  str w0,[x4,JIT_VAL_FLAGS]
  str wzr,[x4,JIT_VAL_MERGE]
  add x5,x2,1
  str x5,[CTX,JIT_NVAL]
  mov w0,w2
  ret
// w0 = value, w1 = slot flags.
Ljit_setacc:
  ldr x2,[CTX,JIT_NREGS]
  mov x3,SLOT_SIZE
  madd x2,x2,x3,STA
  str w0,[x2,STATE_SLOTS+SLOT_VALUE]
  str w1,[x2,STATE_SLOTS+SLOT_FLAGS]
  str wzr,[x2,STATE_SLOTS+SLOT_KEPOCH]
  ret
// w0 = source slot, w1 = destination slot.
Ljit_copy_slot:
  mov x2,SLOT_SIZE
  madd x0,x0,x2,STA
  madd x1,x1,x2,STA
  ldr w3,[x0,STATE_SLOTS+SLOT_VALUE]
  cbz w3,Ljit_fail
  str w3,[x1,STATE_SLOTS+SLOT_VALUE]
  ldr x3,[x0,STATE_SLOTS+SLOT_FLAGS]
  str x3,[x1,STATE_SLOTS+SLOT_FLAGS]
  ldr x3,[x0,STATE_SLOTS+SLOT_KIND]
  str x3,[x1,STATE_SLOTS+SLOT_KIND]
  ldr x3,[x0,STATE_SLOTS+SLOT_PROTO]
  str x3,[x1,STATE_SLOTS+SLOT_PROTO]
  ret
// Returns 1 in w0 if the named access at JIT_DPOS needs a cold path. The
// baseline always has one, so that no miss ends its code. Uses x1-x3.
Ljit_checked:
  ldr x1,[CTX,JIT_OPT]
  cbnz x1,Ljit_nospec
  mov w0,1
  ret
// Returns 1 in w0 if machine code left the function at JIT_DPOS before:
// what it assumed there does not hold. Uses x1-x3.
Ljit_nospec:
  mov w3,0
  ldr x1,[CTX,JIT_OPT]
  cbnz x1,1f
  ldr x1,[CTX,JIT_DESC]
  ldr w1,[x1,FNDESC_DEOPTS]
  tbz w1,30,1f
  mov w0,1
  ret
// The same for a cold arm that left here too often.
Lopt_cold_spent:
  mov w3,1
1:
  ldr x1,[CTX,JIT_DESC]
  ldr x2,[CTX,JIT_DPOS]
// In: x1 = descriptor, x2 = bytecode offset, w3 = 1 for cold arms
Ljit_marked_at:
  ldr x1,[x1,FNDESC_CONSTS]
  ldr x1,[x1,CODE_HDR_NOSPEC]
  mov w0,0
  cbz x1,9f
  lsr x2,x2,1
  add x3,x3,x1
  lsr x1,x2,3
  add x3,x3,x1,lsl 1
  ldrb w3,[x3]
  and x2,x2,7
  lsr w3,w3,w2
  and w0,w3,1
9:
  ret
// x0 = slot. Returns 1 in w0 if it is live at JIT_DPOS. Uses x1-x3.
Ljit_live:
  ldr x1,[CTX,JIT_NREGS]
  cmp x0,x1
  b.HS 1f
  ldr x2,[CTX,JIT_DPOS]
Ljit_live_at:
  ldr x1,[CTX,JIT_LWORDS]
  ldr x3,[CTX,JIT_LIVESETS]
  lsr x2,x2,1
  mul x2,x2,x1
  add x3,x3,x2,lsl 3
Ljit_live_bit:
  lsr x1,x0,6
  ldr x1,[x3,x1,lsl 3]
  lsr x1,x1,x0
  and w0,w1,1
  ret
1:
  mov w0,1
  ret
// w0 = slot. Returns 1 if known numeric, the value number in w2
// and its flags in w3.
Ljit_isnum:
  mov x1,SLOT_SIZE
  madd x1,x0,x1,STA
  ldr w2,[x1,STATE_SLOTS+SLOT_VALUE]
  ldr w0,[x1,STATE_SLOTS+SLOT_FLAGS]
  ldr x3,[CTX,JIT_VALUES]
  add x3,x3,x2,lsl 4
  ldr w3,[x3,JIT_VAL_FLAGS]
  orr w0,w0,w3,lsr 1
  and w0,w0,1
  ret
// w0 = slot. Returns 0 for a constant that is not a number.
Ljit_numable:
  mov x1,SLOT_SIZE
  madd x1,x0,x1,STA
  ldr w2,[x1,STATE_SLOTS+SLOT_VALUE]
  cbz w2,Ljit_fail
  ldr x3,[CTX,JIT_VALUES]
  add x3,x3,x2,lsl 4
  ldr w3,[x3,JIT_VAL_FLAGS]
  and w3,w3,3
  cmp w3,1
  cset w0,NE
  ret
// w0 = slot. Returns the general register with the int32 of its value,
// pinned, or -1.
Ljit_intreg:
  mov x1,SLOT_SIZE
  madd x1,x0,x1,STA
  ldr w0,[x1,STATE_SLOTS+SLOT_VALUE]
  cbz w0,Ljit_fail
  orr w0,w0,INT_EXACT
  mov x2,0
1:
  ldr w3,[STA,x2,lsl 2]
  cmp w3,w0
  b.EQ 2f
  add x2,x2,1
  cmp x2,16
  b.LO 1b
  mov w0,-1
  ret
2:
  ldr x1,[CTX,JIT_PIN]
  mov x4,1
  lsl x4,x4,x2
  orr x1,x1,x4
  str x1,[CTX,JIT_PIN]
  and w0,w0,0x7fffffff
  ldr x3,[CTX,JIT_VALUES]
  add x3,x3,x0,lsl 4
  ldr w3,[x3,JIT_VAL_FLAGS]
  mov w0,w2
  ret
// Bit 62 marks an immediate, bit 61 an unsigned register, -1 a miss.
Ljit_xsrc:
  mov x1,SLOT_SIZE
  madd x1,x0,x1,STA
  ldr w2,[x1,STATE_SLOTS+SLOT_VALUE]
  cbz w2,Ljit_fail
  ldr x3,[CTX,JIT_VALUES]
  add x3,x3,x2,lsl 4
  ldr w4,[x3,JIT_VAL_FLAGS]
  and w4,w4,JIT_VAL_FLAG_CONST|JIT_VAL_FLAG_NUM
  cmp w4,JIT_VAL_FLAG_CONST|JIT_VAL_FLAG_NUM
  b.NE Ljit_xsrc_reg
  ldr x4,[x3,JIT_VAL_BITS]
  fmov d0,x4
  fcvtzs w0,d0
  scvtf d1,w0
  fmov x5,d1
  cmp x4,x5
  b.NE 1f
  orr x0,x0,0x4000000000000000
  ret
1:
  mov x0,-1
  ret
Ljit_xsrc_reg:
  str x30,[sp,-16]!
  bl Ljit_intreg
  ldr x30,[sp],16
  tbnz w0,31,1b
  ubfx w3,w3,10,1
  orr x0,x0,x3,lsl 61
  ret
// w0 = slot of a number. Says where its int32 comes from: bit 62 and the
// value for a constant, the general register that holds it, or 64 + the
// float register of the number.
Ljit_isrc:
  stp x30,x0,[sp,-16]!
  mov x1,SLOT_SIZE
  madd x1,x0,x1,STA
  ldr w2,[x1,STATE_SLOTS+SLOT_VALUE]
  cbz w2,Ljit_fail
  ldr x3,[CTX,JIT_VALUES]
  add x3,x3,x2,lsl 4
  ldr w4,[x3,JIT_VAL_FLAGS]
  and w4,w4,JIT_VAL_FLAG_CONST|JIT_VAL_FLAG_NUM
  cmp w4,JIT_VAL_FLAG_CONST|JIT_VAL_FLAG_NUM
  b.NE 1f
  ldr x4,[x3,JIT_VAL_BITS]
#ifdef __ARM_FEATURE_JCVT
  fmov d0,x4
  fjcvtzs w0,d0
#else
  mov x0,x4
  bl Lto_int32
  mov w0,w0
#endif
  orr x0,x0,0x4000000000000000
  b 9f
1:
  bl Ljit_intreg
  tbz w0,31,9f
  ldr x0,[sp,8]
  bl Ljit_freg
  add w0,w0,64
9:
  ldr x30,[sp],16
  ret
// Go to LABEL if the CPU has no fjcvtzs. A build can require it.
.macro jit_no_jcvt tmp,label
#ifndef __ARM_FEATURE_JCVT
  ldr \tmp,[S,CPU_JCVT]
  cbz \tmp,\label
#endif
.endm
.macro jit_jcvt dest
  jit_ins fjcvtzs w0,d0
  orr w0,w0,\dest
  orr w0,w0,w2,lsl 5
  str w0,[J],4
.endm
// Convert d[w2] modulo 2^32 and clear the high half, as fjcvtzs does. On
// older ARM64 a value of 2^63 or more saturates: the fraction of
// value / 2^32 then holds its low bits. d[w2] can be d30 or d31 itself, so
// it takes the quotient while the other one takes the fraction.
.macro jit_to_int dest
  jit_no_jcvt w0,968f
  jit_jcvt \dest
#ifndef __ARM_FEATURE_JCVT
  b 969f
968:
  jit_ins fcvtzs x0,d0
  orr w0,w0,\dest
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  jit_ins cmp x0,1
  orr w0,w0,\dest,lsl 5
  str w0,[J],4
  jit_ins ccmn x0,1,1,VC
  orr w0,w0,\dest,lsl 5
  str w0,[J],4
  jit_emit b.VC .+48
  stp x16,x17,[sp,-16]!
  // w16 = fraction register, w17 = quotient register
  mov w16,31
  mov w17,30
  cmp w2,31
  csel w16,w17,w16,EQ
  eor w17,w16,1
  jit_ins fmov x0,d0
  orr w0,w0,\dest
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  // 0.25 squared four times is 2^-32.
  jit_ins fmov d0,0.25
  orr w0,w0,w16
  str w0,[J],4
  jit_ins fmul d0,d0,d0
  orr w0,w0,w16
  orr w0,w0,w16,lsl 5
  orr w0,w0,w16,lsl 16
  stp w0,w0,[J],8
  stp w0,w0,[J],8
  jit_ins fmul d0,d0,d0
  orr w0,w0,w16
  orr w0,w0,w2,lsl 5
  orr w0,w0,w16,lsl 16
  str w0,[J],4
  jit_ins frintz d0,d0
  orr w0,w0,w17
  orr w0,w0,w16,lsl 5
  str w0,[J],4
  jit_ins fsub d0,d0,d0
  orr w0,w0,w16
  orr w0,w0,w16,lsl 5
  orr w0,w0,w17,lsl 16
  str w0,[J],4
  jit_ins fmov d0,x0
  orr w0,w0,w17
  orr w0,w0,\dest,lsl 5
  str w0,[J],4
  jit_ins fcvtzs x0,d0,32
  orr w0,w0,\dest
  orr w0,w0,w16,lsl 5
  str w0,[J],4
  ldp x16,x17,[sp],16
  jit_ins mov w0,w0
  orr w0,w0,\dest
  orr w0,w0,\dest,lsl 16
  str w0,[J],4
969:
#endif
.endm
// EQ for exact int32. A caller handling -0 can skip the sign check.
.macro jit_exact_int dest,check_sign=1
  jit_no_jcvt w0,968f
  jit_jcvt \dest
#ifndef __ARM_FEATURE_JCVT
  b 969f
968:
  jit_ins fcvtzs w0,d0
  orr w0,w0,\dest
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  jit_ins scvtf d31,w0
  orr w0,w0,\dest,lsl 5
  str w0,[J],4
  .if \check_sign
  jit_ins fmov x16,d0
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  jit_emit fmov x17,d31
  jit_emit cmp x16,x17
  .else
  jit_ins fcmp d0,d31
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  .endif
969:
#endif
.endm
// x0 = what Ljit_isrc returned, w1 = scratch register: emit what brings
// the int32 into a register and return it.
Ljit_iemit:
  tbnz x0,62,1f
  cmp w0,128
  b.HS 3f
  cmp w0,64
  b.HS 2f
  ret
3:
  sub w2,w0,128
  jit_ins and w0,w0,1
  orr w0,w0,w1
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  mov w0,w1
  ret
1:
  stp x30,x1,[sp,-16]!
  mov w2,w0
  bl Ljit_imm
  ldr x0,[sp,8]
  ldr x30,[sp],16
  ret
2:
  sub w2,w0,64
Ljit_double_to_int:
  jit_to_int w1
  mov w0,w1
  ret

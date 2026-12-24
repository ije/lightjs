// w0 = value: every slot that holds it knows a number.
Ljit_marknum:
  add x1,STA,STATE_SLOTS
  ldr x2,[CTX,JIT_NSLOTS]
1:
  ldr w3,[x1,SLOT_VALUE]
  cmp w3,w0
  b.NE 2f
  ldr w3,[x1,SLOT_FLAGS]
  orr w3,w3,SLOT_FLAG_NUM
  str w3,[x1,SLOT_FLAGS]
2:
  add x1,x1,SLOT_SIZE
  subs x2,x2,1
  b.NE 1b
  ret
// w0 = value. Returns 1 if a live slot holds it. Uses x8-x11.
Ljit_held:
  str x30,[sp,-16]!
  mov w8,w0
  mov x9,0
  ldr x10,[CTX,JIT_NSLOTS]
  add x11,STA,STATE_SLOTS
1:
  ldr w0,[x11,SLOT_VALUE]
  cmp w0,w8
  b.NE 2f
  mov x0,x9
  bl Ljit_live
  cbnz w0,3f
2:
  add x11,x11,SLOT_SIZE
  add x9,x9,1
  cmp x9,x10
  b.LO 1b
  mov w0,0
3:
  ldr x30,[sp],16
  ret
// Free the machine registers of values that no live slot holds.
Ljit_gc:
  mov x13,-1
// At a loop header, x13 selects slots worth keeping in registers.
Ljit_gc_slots:
  str x30,[sp,-16]!
  // Mark live values once for both register banks and raw array data.
  ldr x8,[CTX,JIT_VALUES]
  add x8,x8,JIT_VAL_HELD
  ldr x9,[CTX,JIT_NSLOTS]
  add x10,STA,STATE_SLOTS
  mov w7,1
  bl Ljit_mark_live
  mov x12,0
1:
  ldr w0,[STA,x12,lsl 2]
  cbz w0,2f
  and w11,w0,0x7fffffff
  add x0,x8,x11,lsl 4
  ldrb w0,[x0]
  cbnz w0,2f
  // The raw data of an array that a live slot holds stay.
  cmp x12,16
  b.HS 3f
  ldr w3,[STA,STATE_EPOCH]
  ldr w4,[STA,STATE_FEPOCH]
  cmp w3,w4
  b.NE 3f
  add x5,STA,STATE_FIELDS
  mov w6,8
4:
  ldp w3,w4,[x5]
  ldr w7,[x5,8]
  cmp w7,w11
  b.NE 5f
  bic w4,w4,24
  mov w7,KEY_VIEW
  cmp w4,w7
  b.NE 5f
  add x0,x8,x3,lsl 4
  // A binding can reuse the view after its temporary dies in this block.
  ldur w0,[x0,JIT_VAL_FLAGS-JIT_VAL_HELD]
  tst w0,0xff000000
  b.NE 2f
  tbnz w0,12,2f
  b 3f
5:
  add x5,x5,16
  subs w6,w6,1
  b.NE 4b
3:
  str wzr,[STA,x12,lsl 2]
2:
  add x12,x12,1
  cmp x12,64
  b.LO 1b
  mov w7,0
  ldr x30,[sp],16
// Write w7 to the marks of the values in live slots.
// In: x8 = marks, x9 = number of slots, x10 = slots, x13 = chosen registers
// Clobbers: x0-x3, x11, x12, flags
Ljit_mark_live:
  ldr x12,[CTX,JIT_NREGS]
  mov x11,x12
1:
  // Slots above the registers are always live.
  cmp x11,x9
  b.HS 2f
  add x0,x10,x11,lsl 5
  ldr w0,[x0,SLOT_VALUE]
  add x0,x8,x0,lsl 4
  strb w7,[x0]
  add x11,x11,1
  b 1b
2:
  ldr x1,[CTX,JIT_LWORDS]
  ldr x2,[CTX,JIT_DPOS]
  ldr x3,[CTX,JIT_LIVESETS]
  lsr x2,x2,1
  mul x2,x2,x1
  add x3,x3,x2,lsl 3
  mov x11,0
3:
  subs x0,x12,x11
  b.LS 6f
  ldr x2,[x3],8
  and x2,x2,x13
  cmp x0,64
  b.HS 4f
  mov x1,-1
  lsl x1,x1,x0
  bic x2,x2,x1
4:
  cbz x2,5f
  rbit x0,x2
  clz x0,x0
  sub x1,x2,1
  and x2,x2,x1
  add x0,x0,x11
  add x0,x10,x0,lsl 5
  ldr w0,[x0,SLOT_VALUE]
  add x0,x8,x0,lsl 4
  strb w7,[x0]
  b 4b
5:
  add x11,x11,64
  b 3b
6:
  ret
// Search map below limit, skipping pinned registers. Spill with op if
// needed. Returns a pinned register in w0, advancing J on a spill.
// Preserves CTX, STA, BCP and x30. Scratch x0-x15, SIMD temporaries and flags.
.macro jit_alloc map,pin,limit,pref,op:vararg
  str x30,[sp,-16]!
  mov w14,0
1:
  ldr x1,[CTX,\pin]
  mov x2,0
2:
  add x5,STA,\map
  ldr w3,[x5,x2,lsl 2]
  cbnz w3,3f
  lsr x4,x1,x2
  tbnz x4,0,3f
  mov w15,w2
  b 8f
3:
  add x2,x2,1
  cmp x2,\limit
  b.LO 2b
  cbnz w14,4f
  mov w14,1
  bl Ljit_gc
  b 1b
4:
  // Prefer older values so a fresh result survives until its use.
  ldr w14,[CTX,\pin]
  mvn w14,w14
  and w14,w14,(1<<\limit)-1
5:
  cbz w14,Ljit_fail
  add x5,STA,\map
  mov w2,w14
  mov w6,-1
51:
  rbit w3,w2
  clz w3,w3
  ldr w4,[x5,x3,lsl 2]
  and w4,w4,0x7fffffff
  cmp w4,w6
  csel w6,w4,w6,LO
  csel w15,w3,w15,LO
  sub w3,w2,1
  ands w2,w2,w3
  b.NE 51b
  ldr w12,[x5,x15,lsl 2]
  str wzr,[x5,x15,lsl 2]
  and w13,w12,0x7fffffff
  mov w0,w13
  mov w2,\pref
  bl Ljit_locate
  tbz w4,31,8f
  mov x9,0
  add x11,STA,STATE_SLOTS
6:
  ldp w1,w0,[x11,SLOT_VALUE]
  cmp w1,w13
  b.NE 60f
  cbz w0,61f
  // A pending move can still need the old value of this home.
  stp x9,x11,[sp,-16]!
  bl Ljit_held
  ldp x9,x11,[sp],16
  cbz w0,61f
60:
  add x11,x11,SLOT_SIZE
  add x9,x9,1
  ldr x10,[CTX,JIT_NREGS]
  cmp x9,x10
  b.LO 6b
  // The raw data of an array are loaded again when needed.
  add x5,STA,STATE_FIELDS
  mov w6,8
62:
  ldp w3,w4,[x5,4]
  cmp w4,w13
  b.NE 63f
  bic w3,w3,24
  mov w0,KEY_VIEW
  cmp w3,w0
  b.NE 63f
  stp xzr,xzr,[x5]
  b 8f
63:
  add x5,x5,16
  subs w6,w6,1
  b.NE 62b
  add x5,STA,\map
  str w12,[x5,x15,lsl 2]
  b 7f
61:
  mov w0,w9
  bl Ljit_homeoff
  mov w2,21
  .if \pref
    tbz w12,31,64f
    // An integer goes to its home as a double.
    ldr x4,[CTX,JIT_VALUES]
    add x4,x4,x13,lsl 4
    ldr w4,[x4,JIT_VAL_FLAGS]
    lsr w4,w4,10
    jit_box_int scvtf d30,w0
    orr w0,w0,w15,lsl 5
    str w0,[J],4
    mov w1,30
    jit_mem str d0,[x0]
    str w13,[x11,SLOT_HOME]
    b 8f
64:
  .endif
  mov w1,w15
  jit_mem \op
  str w13,[x11,SLOT_HOME]
  b 8f
7:
  mov w0,1
  lsl w0,w0,w15
  bic w14,w14,w0
  b 5b
8:
  ldr x1,[CTX,\pin]
  mov x4,1
  lsl x4,x4,x15
  orr x1,x1,x4
  str x1,[CTX,\pin]
  mov w0,w15
  ldr x30,[sp],16
  ret
.endm
Ljit_allocg:
  jit_alloc 0,JIT_PIN,16,1,str x0,[x0]
Ljit_allocf:
  jit_alloc STATE_FMAP,JIT_FPIN,30,0,str d0,[x0]
// w0 = slot. Returns a pinned general register with its tagged value.
Ljit_greg:
  str x30,[sp,-32]!
  mov x1,SLOT_SIZE
  madd x1,x0,x1,STA
  ldr w0,[x1,STATE_SLOTS+SLOT_VALUE]
  cbz w0,Ljit_fail
  str x0,[sp,16]
  mov x2,0
1:
  ldr w3,[STA,x2,lsl 2]
  cmp w3,w0
  b.EQ 5f
  add x2,x2,1
  cmp x2,16
  b.LO 1b
  bl Ljit_allocg
  str x0,[sp,24]
  ldr x0,[sp,16]
  mov w2,0
  bl Ljit_locate
  tbnz w4,31,Ljit_fail
  ldr x1,[sp,24]
  bl Ljit_load_g
  ldp x0,x1,[sp,16]
  str w0,[STA,x1,lsl 2]
  mov w0,w1
  ldr x30,[sp],32
  ret
5:
  ldr x1,[CTX,JIT_PIN]
  mov x4,1
  lsl x4,x4,x2
  orr x1,x1,x4
  str x1,[CTX,JIT_PIN]
  mov w0,w2
  ldr x30,[sp],32
  ret
// w0 = slot. Returns a pinned float register with its number. Leaves to
// the interpreter if the value is not a number.
Ljit_freg:
  str x30,[sp,-48]!
  str x0,[sp,8]
  mov x1,SLOT_SIZE
  madd x1,x0,x1,STA
  ldr w0,[x1,STATE_SLOTS+SLOT_VALUE]
  cbz w0,Ljit_fail
  str x0,[sp,16]
  add x5,STA,STATE_FMAP
  mov x2,0
1:
  ldr w3,[x5,x2,lsl 2]
  cmp w3,w0
  b.EQ 5f
  add x2,x2,1
  cmp x2,30
  b.LO 1b
  ldr x0,[sp,8]
  bl Ljit_isnum
  str w0,[sp,32]
  bl Ljit_allocf
  str x0,[sp,24]
  ldr x0,[sp,16]
  mov w2,0
  bl Ljit_locate
  tbnz w4,31,Ljit_fail
  // Reuse a tagged register for the guard when available.
  cmp w4,0
  csinv w0,w5,wzr,EQ
  str w0,[sp,36]
  ldr x1,[sp,24]
  bl Ljit_load_f
  ldp w0,w2,[sp,32]
  cbnz w0,2f
  str xzr,[sp,32]
  mov w1,0
  tbnz w2,31,11f
  mov w3,0
  jit_rrr cmp x0,x25
  b 12f
11:
  // A frame load goes directly to the float register. Only an unordered
  // result needs a tag check to distinguish a genuine NaN.
  ldr w2,[sp,24]
  mov w3,w2
  jit_rrr fcmp d0,d0
  str J,[sp,32]
  jit_emit b.VC .
  mov w3,0
  jit_rrr fmov x16,d0
  jit_emit cmp x16,x25
12:
  mov w0,2
  bl Ljit_guard
  ldr x0,[sp,32]
  cbz x0,13f
  bl Ljit_patch
13:
  ldr x0,[sp,16]
  bl Ljit_marknum
2:
  ldp x0,x1,[sp,16]
  add x5,STA,STATE_FMAP
  str w0,[x5,x1,lsl 2]
  mov w0,w1
  ldr x30,[sp],48
  ret
5:
  ldr x1,[CTX,JIT_FPIN]
  mov x4,1
  lsl x4,x4,x2
  orr x1,x1,x4
  str x1,[CTX,JIT_FPIN]
  mov w0,w2
  ldr x30,[sp],48
  ret
// w24 = register, w0 = value flags: a new value there is the accumulator.
Ljit_def_g:
  str x30,[sp,-16]!
  mov x1,0
  bl Ljit_newval
  str w0,[STA,x24,lsl 2]
  mov w1,0
  bl Ljit_setacc
  ldr x30,[sp],16
  ret
// w24 = general register with an int32: a new number that lives only
// there. Its float or boxed form is made when something asks for it.
Ljit_def_u:
  mov w0,JIT_VAL_FLAG_NUM|JIT_VAL_FLAG_UINT
  b 1f
Ljit_def_i:
  mov w0,JIT_VAL_FLAG_NUM|JIT_VAL_FLAG_INT
1:
  str x30,[sp,-16]!
  mov x1,0
  bl Ljit_newval
  orr w1,w0,INT_EXACT
  str w1,[STA,x24,lsl 2]
  mov w1,0
  bl Ljit_setacc
  ldr x30,[sp],16
  ret
Ljit_def_f:
  str x30,[sp,-16]!
  mov w0,JIT_VAL_FLAG_NUM
  mov x1,0
  bl Ljit_newval
  add x1,STA,STATE_FMAP
  str w0,[x1,x24,lsl 2]
  mov w1,0
  bl Ljit_setacc
  ldr x30,[sp],16
  ret

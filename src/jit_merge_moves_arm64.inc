// w0 = a value of the common state. Returns the value that the current
// path has in its place.
Ljit_resolve:
  ldr x1,[CTX,JIT_VALUES]
  add x1,x1,w0,uxtw 4
  ldr w2,[x1,JIT_VAL_FLAGS]
  tbz w2,3,9f
  ldr w2,[x1,JIT_VAL_MERGE]
  ldr x3,[CTX,JIT_MERGE]
  cmp w2,w3
  b.NE 9f
  ldr x1,[x1,JIT_VAL_BITS]
  mov x2,SLOT_SIZE
  madd x1,x1,x2,STA
  ldr w0,[x1,STATE_SLOTS+SLOT_VALUE]
9:
  ret
// x0 = common state, x1 = its merge record: emit the code that brings
// the current state to it.
Ljit_conform:
  str x30,[sp,-16]!
  str x0,[CTX,JIT_CANON]
  str x1,[CTX,JIT_MERGE]
  ldr x9,[x1,JIT_MARK_POS]
  str x9,[CTX,JIT_DPOS]
  // A continuation has no register moves. Store directly from registers.
  ldr x9,[x1,JIT_MARK_FLAGS]
  tst x9,JIT_MARK_ENTRY_MASK
  b.EQ 79f
  tbz x9,6,78f
  bl Ljit_copy_acc
78:
  mov w0,0
  ldr x30,[sp],16
  b Ljit_sync
79:
  // Check loop back edges before changing homes or moving registers.
  mov x28,0
80:
  ldr x9,[CTX,JIT_CANON]
  ldr w0,[x9,x28,lsl 2]
  tbz w0,31,81f
  and w0,w0,0x7fffffff
  bl Ljit_resolve
  cbz w0,81f
  ldr x1,[CTX,JIT_VALUES]
  add x1,x1,x0,lsl 4
  ldr w1,[x1,JIT_VAL_FLAGS]
  tbnz w1,9,81f
  mov w2,1
  bl Ljit_locate
  tbnz w4,31,Ljit_fail
  cmp w4,5
  b.NE 82f
  // A uint32 fits the signed loop register if its top bit is clear.
  jit_ins tst w0,0x80000000
  orr w0,w0,w5,lsl 5
  str w0,[J],4
  b 83f
82:
  mov w1,30
  bl Ljit_load_f
  mov w2,30
  mov w4,16
  jit_exact_int w4
83:
  mov w0,1
  bl Ljit_guard
81:
  add x28,x28,1
  cmp x28,16
  b.LO 80b
  // A float register needs a number.
  mov x28,0
1:
  ldr x9,[CTX,JIT_CANON]
  add x9,x9,STATE_FMAP
  ldr w0,[x9,x28,lsl 2]
  cbz w0,4f
  bl Ljit_resolve
  cbz w0,4f
  add x9,STA,STATE_FMAP
  ldr w1,[x9,x28,lsl 2]
  cmp w1,w0
  b.EQ 4f
  mov w8,w0
  ldr x1,[CTX,JIT_VALUES]
  add x1,x1,x8,lsl 4
  ldr w2,[x1,JIT_VAL_FLAGS]
  tbnz w2,1,4f
  add x1,STA,STATE_SLOTS
  ldr x2,[CTX,JIT_NSLOTS]
11:
  ldr w3,[x1,SLOT_VALUE]
  cmp w3,w8
  b.NE 12f
  ldr w3,[x1,SLOT_FLAGS]
  tbnz w3,0,4f
12:
  add x1,x1,SLOT_SIZE
  subs x2,x2,1
  b.NE 11b
  mov w0,w8
  mov w2,1
  bl Ljit_locate
  cmp w4,1
  b.EQ 4f
  cbnz w4,2f
  mov w1,0
  mov w2,w5
  mov w3,0
  jit_rrr cmp x0,x25
  b 3f
2:
  cmp w4,3
  b.NE 25f
  mov w0,w5
  bl Ljit_homeoff
  mov w1,16
  mov w2,21
  jit_mem ldr x0,[x0]
  jit_emit cmp x16,x25
  b 3f
25:
  jit_emit cmp x25,x25
3:
  mov w0,2
  bl Ljit_guard
4:
  add x28,x28,1
  cmp x28,30
  b.LO 1b
  // Track source homes modulo 64. A collision only delays a store.
  mov x26,0
  ldr x27,[CTX,JIT_SYNC]
  str xzr,[CTX,JIT_NPLAN]
  mov x28,0
5:
  ldr x9,[CTX,JIT_NREGS]
  cmp x28,x9
  b.HS 8f
  mov x0,x28
  bl Ljit_live
  cbz w0,7f
  ldr x9,[CTX,JIT_CANON]
  mov x10,SLOT_SIZE
  madd x9,x28,x10,x9
  ldr w0,[x9,STATE_SLOTS+SLOT_HOME]
  cbz w0,7f
  bl Ljit_resolve
  cbz w0,7f
  mov x10,SLOT_SIZE
  madd x9,x28,x10,STA
  ldr w1,[x9,STATE_SLOTS+SLOT_HOME]
  cmp w1,w0
  b.EQ 7f
  mov w2,0
  bl Ljit_locate
  tbnz w4,31,Ljit_fail
  stp w28,w4,[x27],8
  str w5,[x27],8
  cmp w4,3
  b.NE 7f
  mov x8,1
  lsl x8,x8,x5
  orr x26,x26,x8
7:
  add x28,x28,1
  b 5b
8:
  // Register moves, all at once.
  str xzr,[CTX,JIT_NMOVES]
  mov x28,0
9:
  ldr x9,[CTX,JIT_CANON]
  ldr w0,[x9,x28,lsl 2]
  cbz w0,11f
  tbnz w0,31,90f
  ldr x2,[CTX,JIT_VALUES]
  add x2,x2,x0,lsl 4
  ldr w2,[x2,JIT_VAL_FLAGS]
  tbnz w2,4,11f
  bl Ljit_resolve
  cbz w0,11f
  ldr w1,[STA,x28,lsl 2]
  cmp w1,w0
  b.EQ 11f
  lsr w2,w28,5
  b 93f
90:
  and w0,w0,0x7fffffff
  bl Ljit_resolve
  cbz w0,11f
  orr w1,w0,INT_EXACT
  mov w5,0
91:
  ldr w2,[STA,x5,lsl 2]
  cmp w2,w1
  b.EQ 92f
  add w5,w5,1
  cmp w5,16
  b.LO 91b
  mov w2,1
93:
  bl Ljit_locate
  tbnz w4,31,Ljit_fail
  b 94f
92:
  cmp x5,x28
  b.EQ 11f
  mov w4,4
94:
  cmp w4,3
  b.NE 95f
  mov x8,1
  lsl x8,x8,x5
  orr x26,x26,x8
95:
  ldr x9,[CTX,JIT_NMOVES]
  add x10,CTX,JIT_MOVES
  add x10,x10,x9,lsl 4
  lsr w1,w28,5
  and w2,w28,31
  stp w1,w2,[x10]
  stp w4,w5,[x10,8]
  add x9,x9,1
  str x9,[CTX,JIT_NMOVES]
11:
  add x28,x28,1
  cmp x28,64
  b.LO 9b
  ldr x28,[CTX,JIT_SYNC]
  cmp x28,x27
  b.EQ 15f
  cbz x26,14f
  // A register or another home still needs the old value. Save the
  // new one until the parallel move has consumed all its sources.
12:
  ldp w0,w4,[x28]
  lsr x1,x26,x0
  tbz x1,0,13f
  ldr x9,[CTX,JIT_NPLAN]
  add x10,CTX,JIT_PLAN
  str w0,[x10,x9,lsl 2]
  add x9,x9,1
  str x9,[CTX,JIT_NPLAN]
  ldr w5,[x28,8]
  mov w1,16
  bl Ljit_load_g
  jit_emit str x16,[sp,-16]!
  mov w0,-1
  str w0,[x28,4]
13:
  add x28,x28,16
  cmp x28,x27
  b.LO 12b
14:
  mov w0,0
  bl Ljit_commit
15:
  bl Ljit_moves
  bl Ljit_pops
  // The kinds of objects that the common state knows.
  mov x28,0
17:
  ldr x9,[CTX,JIT_NSLOTS]
  cmp x28,x9
  b.HS 19f
  ldr x9,[CTX,JIT_CANON]
  ldr w10,[x9,STATE_EPOCH]
  mov x11,SLOT_SIZE
  madd x12,x28,x11,x9
  add x12,x12,STATE_SLOTS
  ldr w13,[x12,SLOT_KEPOCH]
  cmp w13,w10
  b.NE 18f
  ldr w0,[x12,SLOT_VALUE]
  cbz w0,18f
  ldr x2,[x12,SLOT_KIND]
  madd x13,x28,x11,STA
  add x13,x13,STATE_SLOTS
  ldr w14,[x13,SLOT_KEPOCH]
  ldr w15,[STA,STATE_EPOCH]
  ldr x6,[x13,SLOT_KIND]
  cmp w14,w15
  ccmp x6,x2,0,EQ
  b.EQ 18f
  // This path does not: check it, and once for all copies of the value.
  ldr w14,[x13,SLOT_VALUE]
  add x13,STA,STATE_SLOTS
  ldr x5,[CTX,JIT_NSLOTS]
171:
  ldr w3,[x13,SLOT_VALUE]
  cmp w3,w14
  b.NE 172f
  str w15,[x13,SLOT_KEPOCH]
  str x2,[x13,SLOT_KIND]
  ldr w3,[x13,SLOT_FLAGS]
  and w3,w3,~SLOT_FLAG_PLAIN
  and w3,w3,~SLOT_FLAG_CHAIN
  str w3,[x13,SLOT_FLAGS]
172:
  add x13,x13,SLOT_SIZE
  subs x5,x5,1
  b.NE 171b
  stp STA,x2,[sp,-16]!
  mov STA,x9
  mov w2,0
  bl Ljit_locate
  tbnz w4,31,Ljit_fail
  mov w1,16
  bl Ljit_load_g
  jit_emit eor x16,x16,x27
  jit_emit ldr x17,[x16,8]
  mov w1,30
  ldr x2,[sp,8]
  bl Ljit_imm
  jit_emit cmp x17,x30
  mov w0,1
  bl Ljit_guard
  ldr STA,[sp],16
18:
  add x28,x28,1
  b 17b
19:
  // The raw array data that the common state has in registers.
  ldr x9,[CTX,JIT_CANON]
  ldr w10,[x9,STATE_EPOCH]
  ldr w11,[x9,STATE_FEPOCH]
  cmp w10,w11
  b.NE 195f
  mov x28,0
191:
  ldr x9,[CTX,JIT_CANON]
  add x10,x9,STATE_FIELDS
  add x10,x10,x28,lsl 4
  ldp w0,w1,[x10]
  ldr w11,[x10,8]
  cbz w0,194f
  mov w16,KEY_LEN
  cmp w1,w16
  mov w16,KEY_ELEMS
  ccmp w1,w16,4,NE
  b.NE 194f
  mov x12,0
192:
  ldr w13,[x9,x12,lsl 2]
  cmp w13,w11
  b.EQ 193f
  add x12,x12,1
  cmp x12,16
  b.LO 192b
  b 194f
193:
  stp x0,x1,[sp,-32]!
  str x12,[sp,16]
  bl Ljit_raw_find
  ldr x12,[sp,16]
  cmp w0,w12
  b.EQ 1935f
  ldr x0,[sp]
  str STA,[sp,24]
  ldr STA,[CTX,JIT_CANON]
  mov w2,0
  bl Ljit_locate
  tbnz w4,31,1934f
  mov w1,16
  bl Ljit_load_g
  jit_emit eor x16,x16,x26
  ldp x3,x1,[sp,8]
  and x3,x3,8
  lsl x3,x3,1
  mov w2,16
  jit_mem ldr x0,[x0]
1934:
  ldr STA,[sp,24]
1935:
  add sp,sp,32
194:
  add x28,x28,1
  cmp x28,8
  b.LO 191b
195:
  ldr x9,[CTX,JIT_POS]
  str x9,[CTX,JIT_DPOS]
  ldr x30,[sp],16
  ret
// Emit the planned moves. A move waits while another move still reads
// its destination. A cycle is broken through x16 or d31.
Ljit_moves:
  str x30,[sp,-16]!
1:
  mov x9,0
  mov w10,0
  mov w11,0
  ldr x12,[CTX,JIT_NMOVES]
2:
  cmp x9,x12
  b.HS 6f
  add x13,CTX,JIT_MOVES
  add x13,x13,x9,lsl 4
  ldr w4,[x13,8]
  cmn w4,1
  b.EQ 5f
  ldp w14,w15,[x13]
  mov x0,0
3:
  cmp x0,x12
  b.HS 4f
  cmp x0,x9
  b.EQ 35f
  add x1,CTX,JIT_MOVES
  add x1,x1,x0,lsl 4
  ldp w2,w3,[x1,8]
  cmp w2,4
  csel w2,wzr,w2,GE
  cmp w2,w14
  ccmp w3,w15,0,EQ
  b.EQ 45f
35:
  add x0,x0,1
  b 3b
45:
  add w11,w11,1
  b 5f
4:
  ldr w5,[x13,12]
  mov w1,w15
  cbnz w14,41f
  ldr x2,[CTX,JIT_CANON]
  ldr w2,[x2,x15,lsl 2]
  tbz w2,31,40f
  cmp w4,4
  b.HS 401f
  cmp w4,2
  b.NE 402f
  ldr x2,[CTX,JIT_VALUES]
  add x2,x2,x5,lsl 4
  ldr d0,[x2,JIT_VAL_BITS]
  fcvtzs w2,d0
  bl Ljit_imm
  b 42f
402:
  mov w1,30
  bl Ljit_load_f
  jit_ins fcvtzs w0,d30
  orr w0,w0,w15
  str w0,[J],4
  b 42f
401:
  mov w4,0
40:
  bl Ljit_load_g
  b 42f
41:
  bl Ljit_load_f
42:
  mov w0,-1
  str w0,[x13,8]
  mov w10,1
5:
  add x9,x9,1
  b 2b
6:
  cbz w11,9f
  cbnz w10,1b
  mov x9,0
61:
  add x13,CTX,JIT_MOVES
  add x13,x13,x9,lsl 4
  ldr w4,[x13,8]
  add x9,x9,1
  cmn w4,1
  b.EQ 61b
  ldp w14,w15,[x13]
  cbnz w14,7f
  mov w1,16
  mov w2,0
  mov w3,w15
  jit_rrr mov x0,x0
  mov w8,16
  b 8f
7:
  mov w1,31
  mov w2,w15
  mov w3,0
  jit_rrr fmov d0,d0
  mov w8,31
8:
  mov x0,0
81:
  cmp x0,x12
  b.HS 1b
  add x1,CTX,JIT_MOVES
  add x1,x1,x0,lsl 4
  add x0,x0,1
  ldp w2,w3,[x1,8]
  cmp w2,4
  csel w2,wzr,w2,GE
  cmp w2,w14
  ccmp w3,w15,0,EQ
  b.NE 81b
  str w8,[x1,12]
  b 81b
9:
  ldr x30,[sp],16
  ret

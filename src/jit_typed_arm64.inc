// One element of a typed array of the kind that the opcode names. The
// receiver is in w0 and the key in w1 as Ljit_key_number returns it. Leaves
// to the interpreter on any other receiver or key. Return the checked
// index and the data register. x30 is scratch for an uncached view.
Ljit_typed:
  stp x30,x1,[sp,-32]!
  mov w2,w0
  bl Ljit_next_stub
  ldr w5,[STA,x2,lsl 2]
  ldr w6,[STA,STATE_EPOCH]
  orr x6,x5,x6,lsl 32
  and x5,x5,31
  add x7,CTX,JIT_VIEWS
  add x7,x7,x5,lsl 4
  ldurh w9,[BCP,-2]
  sub w9,w9,OP_GetTyped
  cmp w9,9
  cset w10,HS
  b.LO 1f
  sub w9,w9,9
1:
  str w6,[sp,20]
  stp w9,w10,[sp,24]
  ldp x4,x5,[x7]
  cmp x6,x4
  ccmp w5,w9,0,EQ
  b.NE 2f
  cbz w10,3f
  tbz x5,32,4f
3:
  // Reuse raw pointers only while the view guard is current.
  mov x1,x2
  mov w0,w6
  bl Ljit_view_data
  stp w0,w1,[sp,16]
  b Ljit_index_checked
2:
  mov w1,0
  mov w3,0
  jit_rrr eor x16,x0,x27
  str x6,[x7]
  stp w9,w10,[x7,8]
  ldr x11,[CTX,JIT_VALUES]
  mov w12,w6
  add x11,x11,x12,lsl 4
  ldr w12,[x11,JIT_VAL_FLAGS]
  tst w12,JIT_VAL_FLAG_BINDING
  b.EQ 21f
  ldr x11,[x11,JIT_VAL_BITS]
  lsr x12,x11,33
  lsr x13,x6,32
  cmp x12,x13
  b.NE 21f
  // Assign one bit to each checked context slot and element kind.
  // Different slots hashing to the same bit use the full guard.
  tbnz x11,32,21f
  eor w12,w11,w11,lsr 16
  and w12,w12,31
  add x13,CTX,x12,lsl 3
  add w14,w9,1
  bfi x11,x14,32,32
  ldr x14,[x13,JIT_VIEW_KEYS]
  cbz x14,22f
  cmp x14,x11
  b.NE 21f
22:
  str x11,[x13,JIT_VIEW_KEYS]
  mov w11,1
  lsl w11,w11,w12
  ldr x13,[STA,STATE_VIEWS]
  orr x14,x13,x11
  cbz w10,23f
  orr x14,x14,x11,lsl 32
23:
  str x14,[STA,STATE_VIEWS]
  tst x13,x11
  b.EQ 21f
  // Only a previous store proves the view is writable.
  tst x13,x11,lsl 32
  csel w10,wzr,w10,NE
  b 40f
21:
  jit_emit sub x17,x16,x22
  jit_emit cmp x17,x24
  jit_ins b.HS .
  bl Ljit_bcold
  jit_emit ldr x17,[x16,8]
  jit_emit cmp x17,TypedMarker
  jit_ins b.NE .
  bl Ljit_bcold
  // Keep the first length and data loads if both high registers are
  // spare. A later access can reuse them without spilling a live value.
  ldr x0,[CTX,JIT_PIN]
  tst x0,3<<14
  b.NE 51f
  ldr x0,[STA,14*4]
  cbnz x0,51f
  ldr w0,[sp,20]
  mov w1,KEY_VIEW
  mov w2,14
  bl Ljit_raw_put
  ldr w0,[sp,20]
  mov w1,KEY_VIEW
  add w1,w1,8
  mov w2,15
  bl Ljit_raw_put
  jit_emit ldp x17,x14,[x16,TYPED_KIND]
  jit_emit ldr x15,[x16,TYPED_DATA]
  mov w1,14
  mov w2,15
  stp w1,w2,[sp,16]
  b 52f
51:
  jit_emit ldp x17,x30,[x16,TYPED_KIND]
  mov w1,30
  stp w1,w1,[sp,16]
52:
  ldr w9,[sp,24]
  jit_ins cmp x17,TypedMarker
  add w0,w0,w9,lsl 10
  str w0,[J],4
  jit_ins b.NE .
  bl Ljit_bcold
  ldr w10,[sp,28]
  cbz w10,5f
  b 41f
4:
  str w10,[x7,12]
  mov w1,0
  mov w3,0
  jit_rrr eor x16,x0,x27
40:
  jit_emit ldr x30,[x16,TYPED_COUNT]
  mov w1,30
  stp w1,w1,[sp,16]
  cbz w10,5f
41:
  jit_emit ldr x17,[x16,TYPED_FLAGS]
  jit_emit tst x17,TB_IMMUTABLE
  jit_ins b.NE .
  bl Ljit_bcold
5:
  b Ljit_index_checked
Ljit_typed_loads:
  ldrsb x16,[x0,x0]
  ldrb w16,[x0,x0]
  ldrb w16,[x0,x0]
  ldrsh x16,[x0,x0,lsl 1]
  ldrh w16,[x0,x0,lsl 1]
  ldrsw x16,[x0,x0,lsl 2]
  ldr w16,[x0,x0,lsl 2]
  ldr s31,[x0,x0,lsl 2]
  ldr d0,[x0,x0,lsl 3]
Ljit_typed_stores:
  strb w16,[x0,x0]
  strb w16,[x0,x0]
  str b31,[x0,x0]
  strh w16,[x0,x0,lsl 1]
  strh w16,[x0,x0,lsl 1]
  str w16,[x0,x0,lsl 2]
  str w16,[x0,x0,lsl 2]
  str s31,[x0,x0,lsl 2]
  str d0,[x0,x0,lsl 3]
Ljit_op_GetTyped:
  str x30,[sp,-48]!
  bl Ljit_nospec
  cbz w0,1f
  ldr x30,[sp],48
  b Ljit_op_GetKeyed
1:
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_greg
  str x0,[sp,8]
  bl Ljit_key_number
  str x0,[sp,16]
  // Integer loads keep their low word for downstream bit operations.
  mov x0,16
  str x0,[sp,24]
  ldurh w9,[BCP,-2]
  cmp w9,OP_GetTyped+6
  b.HI 2f
  bl Ljit_allocg
  str x0,[sp,24]
  b 20f
2:
  bl Ljit_allocf
  mov w24,w0
20:
  ldp x0,x1,[sp,8]
  bl Ljit_typed
  mov w12,w0
  ldurh w9,[BCP,-2]
  sub w9,w9,OP_GetTyped
  adr x10,Ljit_typed_loads
  ldr w0,[x10,x9,lsl 2]
  orr w0,w0,w1,lsl 5
  orr w0,w0,w12,lsl 16
  ldr x4,[sp,24]
  cmp w9,7
  b.HS 3f
  bic w0,w0,0x1f
  orr w0,w0,w4
  str w0,[J],4
  mov w24,w4
  cmp w9,6
  b.LO 21f
  bl Ljit_def_u
  b 6f
21:
  bl Ljit_def_i
  b 6f
3:
  b.EQ 31f
  orr w0,w0,w24
31:
  str w0,[J],4
  cmp w9,7
  b.NE 4f
  jit_ins fcvt d0,s31
  orr w0,w0,w24
  str w0,[J],4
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
5:
  bl Ljit_def_f
6:
  ldr x30,[sp],48
  ret
Ljit_op_SetTyped:
  str x30,[sp,-32]!
  bl Ljit_nospec
  cbnz w0,1f
  ldurh w9,[BCP,-2]
  b 2f
1:
  ldr x30,[sp],32
  b Ljit_op_SetKeyed
2:
  cmp w9,OP_SetTyped+2
  b.EQ 21f
  cmp w9,OP_SetTyped+7
  b.HS 21f
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_numable
  cbz w0,1b
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_isrc
  str x0,[sp,16]
  b 22f
21:
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_freg
  mov w24,w0
22:
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_greg
  str x0,[sp,8]
  ldrsh x0,[BCP,2]
  jit_idx x0
  bl Ljit_key_slot
  mov x1,x0
  ldr x0,[sp,8]
  bl Ljit_typed
  stp w0,w1,[sp,24]
  ldurh w9,[BCP,-2]
  cmp w9,OP_SetTyped+2
  b.NE 23f
  jit_ins fcvtnu d31,d0
  orr w0,w0,w24,lsl 5
  str w0,[J],4
  jit_emit uqxtn s31,d31
  jit_emit uqxtn h31,s31
  jit_emit uqxtn b31,h31
  ldr w11,Ljit_typed_stores+8
  b 5f
23:
  cmp w9,OP_SetTyped+7
  b.HS 3f
  ldr x0,[sp,16]
  mov w1,16
  bl Ljit_iemit
  ldurh w9,[BCP,-2]
  sub w9,w9,OP_SetTyped
  adr x10,Ljit_typed_stores
  ldr w11,[x10,x9,lsl 2]
  bic w11,w11,0x1f
  orr w11,w11,w0
  b 5f
3:
  sub w9,w9,OP_SetTyped
  adr x10,Ljit_typed_stores
  ldr w11,[x10,x9,lsl 2]
  cmp w9,7
  b.NE 4f
  jit_ins fcvt s31,d0
  orr w0,w0,w24,lsl 5
  str w0,[J],4
  b 5f
4:
  orr w11,w11,w24
5:
  ldp w0,w1,[sp,24]
  orr w11,w11,w1,lsl 5
  orr w0,w11,w0,lsl 16
  bl Ljit_heap_store
  ldr x30,[sp],32
  ret

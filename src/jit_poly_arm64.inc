// x8 = required cases or zero, x9 = candidate list, x10 = count.
// For a data property, w12 is its offset from the selected storage base.
// Bits of w11 mark inline, outline, non-numeric and differing slots.
Ljit_common_slot:
  mov w11,0
  mov w12,-1
  cbz x10,7f
1:
  cbz x8,2f
  ldr x2,[x8,8]
  ldr x3,[x9,8]
  cmp x2,x3
  b.NE 8f
  add x8,x8,40
2:
  ldrh w2,[x9]
  ldr w3,[x9,4]
  cmp w2,OP_GetNamedOutline
  b.NE 3f
  orr w11,w11,2
  add w3,w3,32
  b 4f
3:
  cmp w2,OP_GetNamedOwn
  b.NE 8f
  orr w11,w11,1
4:
  ldr x2,[x9,16]
  cbnz x2,5f
  orr w11,w11,4
5:
  cmn w12,1
  csel w12,w3,w12,EQ
  cmp w12,w3
  b.EQ 6f
  orr w11,w11,8
6:
  add x9,x9,40
  subs x10,x10,1
  b.NE 1b
  tbz w11,1,7f
  sub w12,w12,32
7:
  ret
8:
  mov w11,0
  ret
// x16 holds the verified object, x17 the shape for a mixed set.
Ljit_field_base:
  tbz w11,1,2f
  tbz w11,0,1f
  jit_emit add x16,x16,32
  jit_emit tbz x17,49,.+8
  jit_emit ldr x16,[x16]
  ret
1:
  jit_emit ldr x16,[x16,32]
2:
  ret
// Up to four cases, each for a kind of receiver and its prototype.
Ljit_op_GetNamedPoly:
  str x30,[sp,-16]!
  ldrh w1,[BCP,2]
  lsl w1,w1,3
  orr w1,w1,1
  bl Ljit_field_get
  cbnz w0,2f
  // A preceding direct field load checked this receiver on every path.
  // If those shapes use one common offset here, no more dispatch is needed.
  ldr x8,[CTX,JIT_POLY]
  lsr x9,x8,32
  ldr w10,[STA,STATE_EPOCH]
  cmp w9,w10
  b.NE 1f
  ldrsh x0,[BCP]
  jit_idx x0
  mov x9,SLOT_SIZE
  madd x9,x0,x9,STA
  ldr w9,[x9,STATE_SLOTS+SLOT_VALUE]
  cmp w8,w9
  b.NE 1f
  ldr x8,[CTX,JIT_POLY+8]
  ldr x9,[BCP,40]
  ldr x10,[x8],8
  ldr x11,[x9],8
  cbz x10,1f
  cmp x10,x11
  b.HI 1f
  bl Ljit_common_slot
  cbz w11,1f
  tbnz w11,3,1f
  stp w11,w12,[sp,8]
  bl Ljit_greg
  mov x2,x0
  mov w1,0
  mov w3,0
  jit_rrr eor x16,x0,x27
  bl Ljit_checked
  ldp w11,w3,[sp,8]
  orr w11,w11,w0,lsl 2
  and w4,w11,3
  cmp w4,3
  b.NE 11f
  jit_emit ldr x17,[x16,8]
11:
  bl Ljit_field_base
  lsr w4,w11,2
  eor w4,w4,1
  bl Ljit_read_field
  b 13f
1:
  bl Ljit_get_begin
  bl Ljit_poly_load
  cbz w0,3f
  bl Ljit_checked
  cbnz w0,3f
  // Only direct loads can be reused. Leave before an unknown getter
  // can run. After a miss, compile the site with its normal slow path.
  bl Ljit_cold_begin
  bl Ljit_exit_body
  bl Ljit_cold_end
  ldrsh x0,[BCP]
  jit_idx x0
  mov x9,SLOT_SIZE
  madd x9,x0,x9,STA
  ldr w9,[x9,STATE_SLOTS+SLOT_VALUE]
  ldr w10,[STA,STATE_EPOCH]
  orr x9,x9,x10,lsl 32
  ldr x10,[BCP,40]
  stp x9,x10,[CTX,JIT_POLY]
12:
  mov w0,0
  bl Ljit_def_g
13:
  ldrh w1,[BCP,2]
  lsl w1,w1,3
  orr w1,w1,1
  mov w2,0
  bl Ljit_field_put
2:
  ldr x30,[sp],16
  ret
3:
  ldr x30,[sp],16
  b Ljit_get_end
// x8,x9 are two inline shapes and w10,w11 their field offsets.
// Select the address without branching on which shape matched.
// With further cases (x12 != 0), keep the original base in x16
// and return the branch to those cases in x12.
Ljit_pair:
  str x30,[sp,-16]!
  mov w1,30
  mov x2,x8
  bl Ljit_imm
  jit_emit cmp x17,x30
  mov w1,30
  mov x2,x9
  bl Ljit_imm
  cmp w10,w11
  b.EQ 2f
  b.HI 1f
  jit_ins add x23,x16,0
  sub w1,w11,w10
  b 3f
1:
  jit_ins sub x23,x16,0
  sub w1,w10,w11
3:
  orr w0,w0,w1,lsl 10
  str w0,[J],4
  jit_emit csel x23,x16,x23,EQ
2:
  jit_emit ccmp x17,x30,4,NE
  cbz x12,3f
  mov x12,J
  jit_emit b.NE .
  b 4f
3:
  jit_ins b.NE .
  bl Ljit_bcold
4:
  mov w3,w10
  mov w1,w24
  mov w2,16
  cmp w10,w11
  mov w0,23
  csel w2,w2,w0,EQ
  ldr x30,[sp],16
  ret
// Compare x17 with all shapes in x10 and branch only on a miss.
Ljit_match_shapes:
  str x30,[sp,-16]!
  ldr x11,[x10],8
  cmp x11,2
  b.LO Ljit_fail
  mov w1,w12
  ldr x2,[x10,8]
  bl Ljit_imm
  jit_ins cmp x17,x0
  orr w0,w0,w12,lsl 16
  str w0,[J],4
2:
  add x10,x10,40
  mov w1,w12
  ldr x2,[x10,8]
  bl Ljit_imm
  jit_ins ccmp x17,x0,4,NE
  orr w0,w0,w12,lsl 16
  str w0,[J],4
  sub x11,x11,1
  cmp x11,1
  b.HI 2b
  jit_ins b.NE .
  bl Ljit_bcold
  ldr x30,[sp],16
  ret
// Returns 1 if all cases read own fields.
Ljit_poly_load:
  str x30,[sp,-96]!
  ldr x12,[BCP,40]
  ldr x8,[x12]
  cmp x8,2
  b.LO 90f
  ldrh w0,[x12,8]
  cmp w0,OP_GetNamedChain
  b.NE 15f
  // A chain case proves its shape lacks this key. When all share a
  // prototype, one current record covers every matching receiver.
  ldr x9,[x12,24]
  ldr w10,[S,MEMBER_EPOCH]
  mov x11,0
14:
  ldrh w0,[x12,8]
  ldr x1,[x12,24]
  cmp w0,OP_GetNamedChain
  ccmp x1,x9,0,EQ
  b.NE 90f
  ldr w0,[x12,12]
  add x1,x12,8
  cmp w0,w10
  csel x11,x1,x11,EQ
  add x12,x12,40
  subs x8,x8,1
  b.NE 14b
  cbz x11,90f
  ldr x10,[BCP,40]
  str BCP,[sp,40]
  mov BCP,x11
  mov w12,30
  bl Ljit_match_shapes
  bl Ljit_get_chain
  ldr BCP,[sp,40]
  mov w0,0
  ldr x30,[sp],96
  ret
15:
  cmp x8,2
  b.EQ 90f
  add x9,x12,8
  mov x10,x8
  mov x8,0
  bl Ljit_common_slot
  cbz w11,90f
  tbnz w11,3,90f
  stp w11,w12,[sp,16]
  ldr x10,[BCP,40]
  mov w12,30
  bl Ljit_match_shapes
  ldp w11,w3,[sp,16]
  bl Ljit_field_base
  mov w1,w24
  mov w2,16
  jit_mem ldr x0,[x0]
  mov w0,1
  ldr x30,[sp],96
  ret
90:
  mov w0,1
  str w0,[sp,8]
  stp xzr,xzr,[sp,64]
  stp xzr,xzr,[sp,80]
  ldr x9,[BCP,40]
  ldr x10,[x9],8
  stp x9,x10,[sp,16]
  str BCP,[sp,40]
  mov x11,0
3:
  ldp x9,x10,[sp,16]
  cmp x11,x10
  b.HS 6f
  mov x12,40
  madd BCP,x11,x12,x9
  str xzr,[sp,56]
  sub x12,x10,x11
  subs x12,x12,2
  b.LO 31f
  ldrh w2,[BCP]
  ldrh w3,[BCP,40]
  cmp w2,OP_GetNamedOwn
  ccmp w3,w2,0,EQ
  b.NE 31f
  add x11,x11,1
  str x11,[sp,32]
  ldr x8,[BCP,8]
  ldr x9,[BCP,48]
  ldr w10,[BCP,4]
  ldr w11,[BCP,44]
  bl Ljit_pair
  jit_mem ldr x0,[x0]
  cbz x12,61f
  str x12,[sp,48]
  b 5f
31:
  mov w1,30
  ldr x2,[BCP,8]
  bl Ljit_imm
  jit_emit cmp x17,x30
  ldrh w12,[BCP]
  cmp w12,OP_GetNamedOwn
  mov w14,OP_GetNamedOutline
  ccmp w12,w14,4,NE
  b.NE 2f
  // Adjacent shapes with a common offset need only one load.
1:
  add x13,x11,1
  cmp x13,x10
  b.HS 2f
  ldrh w14,[BCP,40]
  ldr w15,[BCP,44]
  ldr w16,[BCP,4]
  cmp w14,w12
  ccmp w15,w16,0,EQ
  b.NE 2f
  mov x11,x13
  add BCP,BCP,40
  mov w1,30
  ldr x2,[BCP,8]
  bl Ljit_imm
  jit_emit ccmp x17,x30,4,NE
  b 1b
2:
  str x11,[sp,32]
  str J,[sp,48]
  jit_emit b.NE .
  cmp w12,OP_GetNamedOwn
  b.NE 4f
  ldr w3,[BCP,4]
  mov w1,w24
  mov w2,16
  jit_mem ldr x0,[x0]
  b 5f
4:
  cmp w12,OP_GetNamedOutline
  b.NE 40f
  jit_emit ldr x16,[x16,32]
  ldr w3,[BCP,4]
  mov w1,w24
  mov w2,16
  jit_mem ldr x0,[x0]
  b 5f
40:
  // Keep the kind in x17 for the next case if the prototype differs.
  str wzr,[sp,8]
  mov w1,w24
  mov w2,16
  mov w3,16
  jit_mem ldr x0,[x0]
  mov w1,30
  ldr x2,[BCP,16]
  bl Ljit_imm
  mov w1,0
  mov w2,w24
  mov w3,30
  jit_rrr cmp x0,x0
  str J,[sp,56]
  mov w0,0x54000000
  add w0,w0,1
  str w0,[J],4
  ldrh w9,[BCP]
  cmp w9,OP_GetNamedProto
  b.NE 41f
  bl Ljit_matched_proto
  b 5f
41:
  bl Ljit_matched_chain
5:
  ldr x11,[sp,32]
  add x12,sp,64
  str J,[x12,x11,lsl 3]
  mov w0,0x14000000
  str w0,[J],4
  ldr x0,[sp,48]
  bl Ljit_patch
  ldr x0,[sp,56]
  cbz x0,51f
  bl Ljit_patch
51:
  ldr x11,[sp,32]
  add x11,x11,1
  b 3b
6:
  mov w0,0x14000000
  bl Ljit_bcold
61:
  ldr BCP,[sp,40]
  mov x11,0
7:
  ldr x10,[sp,24]
  cmp x11,x10
  b.HS 8f
  str x11,[sp,32]
  add x12,sp,64
  ldr x0,[x12,x11,lsl 3]
  cbz x0,71f
  bl Ljit_patch
71:
  ldr x11,[sp,32]
  add x11,x11,1
  b 7b
8:
  ldr w0,[sp,8]
  ldr x30,[sp],96
  ret

// Private fields in baseline code.

// Check the private record of the receiver against the offset at the site.
// w1 = emitted register with the name, w2 = receiver, w3 = offset with the
// kind of the receiver. x16 in the code gets the record. A miss takes the
// current cold path.
Ljit_private_entry:
  stp x30,x1,[sp,-32]!
  and x4,x3,PRIVATE_KIND
  bic x3,x3,PRIVATE_KIND
  stp x3,x4,[sp,16]
  mov w1,0
  mov w3,0
  jit_rrr eor x16,x0,x27
  ldr x4,[sp,24]
  cbz x4,1f
  cmp x4,PRIVATE_ARRAY
  b.EQ 2f
  jit_emit eor x16,x16,PRIVATE_FUNCTION<<48
  b 1f
2:
  jit_emit eor x16,x16,PRIVATE_ARRAY<<48
  bl Ljit_private_range
  jit_emit ldr x16,[x16,ARR_BACKING]
  jit_emit eor x16,x16,x27
1:
  bl Ljit_private_range
  jit_emit ldr x16,[x16,NONEXT]
  jit_emit cmp x16,0
  jit_ins b.GE .
  bl Ljit_bcold
  jit_emit and x16,x16,0xfffffffffff8
  ldr x3,[sp,16]
  cmp x3,PRIVATE_FIRST
  b.EQ 1f
  jit_emit ldr x17,[x16,PRIVATE_USED]
  jit_ins cmp x17,0
  ldr x3,[sp,16]
  orr w0,w0,w3,lsl 10
  str w0,[J],4
  jit_ins b.LS .
  bl Ljit_bcold
1:
  ldr x3,[sp,16]
  jit_ins ldr x17,[x16]
  orr w0,w0,w3,lsl 7
  str w0,[J],4
  ldr x3,[sp,8]
  jit_ins cmp x17,x0
  orr w0,w0,w3,lsl 16
  str w0,[J],4
  jit_ins b.NE .
  bl Ljit_bcold
  ldp x30,x1,[sp],32
  ret
// Emit a miss unless x16 in the code is an address in this realm.
Ljit_private_range:
  str x30,[sp,-16]!
  jit_emit sub x17,x16,x22
  jit_emit cmp x17,x24
  jit_ins b.HS .
  bl Ljit_bcold
  ldr x30,[sp],16
  ret

Ljit_op_GetPrivate:
  str x30,[sp,-48]!
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_greg
  str x0,[sp,8]
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  str x0,[sp,16]
  bl Ljit_allocg
  mov w24,w0
  bl Ljit_next_stub
  ldrh w3,[BCP,2]
  ldr x1,[sp,16]
  ldr x2,[sp,8]
  cbz w3,3f
  tbnz w3,0,1f
  bl Ljit_private_entry
  ldrh w3,[BCP,2]
  bic w3,w3,PRIVATE_KIND
  add w3,w3,PRIVATE_VALUE
  mov w1,w24
  mov w2,16
  jit_mem ldr x0,[x0]
  b 4f
1:
  // A method: the record holds the table of its class under the brand.
  mov w2,w1
  mov w1,23
  mov w3,0
  jit_rrr and x0,x0,0x7ffffffffff8
  jit_emit ldr x30,[x23,SYMBOL_BRAND]
  mov w1,30
  ldr x2,[sp,8]
  ldrh w3,[BCP,2]
  sub w3,w3,PRIVATE_METHOD
  bl Ljit_private_entry
  jit_emit ldr x17,[x23,SYMBOL_METHOD]
  ldrh w3,[BCP,2]
  bic w3,w3,PRIVATE_KIND+PRIVATE_METHOD
  add w3,w3,PRIVATE_VALUE
  mov w1,16
  mov w2,16
  jit_mem ldr x0,[x0]
  jit_emit add x16,x16,x17
  jit_emit ldp x17,x16,[x16]
  jit_ins cbnz x16,.
  bl Ljit_bcold
  mov w1,w24
  mov w2,0
  mov w3,17
  jit_rrr mov x0,x0
  b 4f
3:
  // This site has not run yet.
  jit_ins b .
  bl Ljit_bcold
4:
  bl Ljit_here
  str x0,[sp,24]
  bl Ljit_cold_begin
  bl Ljit_save
  bl Ljit_private_receiver
  ldr x0,[CTX,JIT_NREGS]
  mov w1,1
  bl Ljit_argslot
  far_addr x2,Linterp_jit_private_get
  bl Ljit_private_call
  mov w1,w24
  mov w2,0
  mov w3,16
  jit_rrr mov x0,x0
  ldr x0,[sp,24]
  bl Ljit_private_end
  mov w0,0
  bl Ljit_def_g
  ldr x30,[sp],48
  ret

Ljit_op_SetPrivate:
  str x30,[sp,-32]!
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_greg
  str x0,[sp,8]
  ldrsh x0,[BCP,2]
  jit_idx x0
  bl Ljit_greg
  str x0,[sp,16]
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  mov w24,w0
  bl Ljit_next_stub
  ldrh w3,[BCP,4]
  sub w0,w3,1
  tbz w0,0,1f
  ldr x1,[sp,16]
  ldr x2,[sp,8]
  bl Ljit_private_entry
  ldrh w3,[BCP,4]
  bic w3,w3,PRIVATE_KIND
  add w3,w3,PRIVATE_VALUE
  mov w1,w24
  mov w2,16
  bl Ljit_heap_field
  b 2f
1:
  // Only the runtime reports a store to a method.
  jit_ins b .
  bl Ljit_bcold
2:
  bl Ljit_here
  str x0,[sp,24]
  bl Ljit_cold_begin
  bl Ljit_save
  bl Ljit_private_receiver
  ldrsh x0,[BCP,2]
  jit_idx x0
  mov w1,1
  bl Ljit_argslot
  ldr x0,[CTX,JIT_NREGS]
  mov w1,0
  bl Ljit_argslot
  far_addr x2,Linterp_jit_private_set
  bl Ljit_private_call
  ldr x0,[sp,24]
  bl Ljit_private_end
  ldr x30,[sp],32
  ret

// The name in the first operand, then the object in the accumulator.
Ljit_op_HasPrivate:
  str x30,[sp,-48]!
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_greg
  str x0,[sp,24]
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  mov w3,w0
  mov w1,16
  mov w2,0
  jit_rrr mov x0,x0
  ldr x3,[sp,24]
  mov w1,17
  mov w2,0
  jit_rrr mov x0,x0
  bl Ljit_next_stub
  far_addr x2,Linterp_jit_private_test
  mov w1,30
  bl Ljit_imm
  jit_emit blr x30
  jit_ins b.HI .
  bl Ljit_bcold
  bl Ljit_here
  str x0,[sp,24]
  bl Ljit_cold_begin
  bl Ljit_save
  ldrsh x0,[BCP]
  jit_idx x0
  mov w1,1
  bl Ljit_argslot
  ldr x0,[CTX,JIT_NREGS]
  mov w1,2
  bl Ljit_argslot
  far_addr x2,Linterp_jit_private_has
  bl Ljit_private_call
  jit_emit add x17,x25,3
  jit_emit cmp x16,x17
  ldr x0,[sp,24]
  bl Ljit_private_end
  str xzr,[sp,8]
  add x9,BCP,2
  b Ljit_branch_result

Ljit_private_receiver:
  ldrsh x0,[BCP]
  jit_idx x0
  mov w1,2
  b Ljit_argslot
// Call routine x2 with the operands. x16 in the code gets the result.
Ljit_private_call:
  stp x30,x2,[sp,-16]!
  mov w1,3
  mov x2,BCP
  bl Ljit_imm
  ldr x2,[sp,8]
  mov w1,16
  bl Ljit_imm
  jit_emit blr x16
  bl Ljit_restore
  ldr x30,[sp],16
  ret
// Leave the cold path for position x0 of the main path. The runtime can have
// called an accessor.
Ljit_private_end:
  stp x30,x0,[sp,-16]!
  bl Ljit_here
  ldr x1,[sp,8]
  bl Ljit_fix
  mov w0,0x14000000
  str w0,[J],4
  bl Ljit_cold_end
  jit_epoch
  ldr x30,[sp],16
  ret

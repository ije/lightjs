// A store to an element that exists in an array that is not frozen.
// Anything else leaves; the next code has the generic store as cold path.
Ljit_op_SetKeyed:
  str x30,[sp,-64]!
  bl Ljit_nospec
  cbz w0,1f
  ldr x30,[sp],64
  b Ljit_setkeyed_cold
1:
  ldrsh x0,[BCP]
  jit_idx x0
  str x0,[sp,8]
  bl Ljit_greg
  str x0,[sp,16]
  ldrsh x0,[BCP,2]
  jit_idx x0
  bl Ljit_key_slot
  str x0,[sp,24]
  ldp x0,x1,[sp,8]
  bl Ljit_array_check
  ldp x0,x1,[sp,8]
  bl Ljit_array_data
  stp x0,x1,[sp,32]
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_isnum
  cbz w0,2f
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_freg
  add w24,w0,32
  b 3f
2:
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  mov w24,w0
3:
  ldr x1,[sp,32]
  ldr x0,[sp,24]
  bl Ljit_index_reg
  str x0,[sp,24]
  ldr x2,[sp,16]
  mov w1,0
  mov w3,0
  jit_rrr eor x16,x0,x26
  jit_emit ldr x16,[x16,8]
  // Both frozen and shared elements require the ordinary setter.
  jit_emit orr x23,x16,x16,lsr 3
  jit_emit tst x23,FROZEN_FLAG
  mov w0,1
  bl Ljit_guard
  ldr x2,[sp,40]
  ldr x3,[sp,24]
  mov w1,30
  jit_rrr add x0,x0,x0,lsl 3
  jit_emit ldr x17,[x30]
  jit_emit add x23,x25,ArrayHole
  jit_emit cmp x17,x23
  // Fill a hole when the array is extensible and no prototype has an index.
  str J,[sp,48]
  jit_emit b.NE .
  ldr x2,[sp,16]
  mov w1,17
  mov w3,0
  jit_rrr eor x0,x0,x26
  jit_emit ldr x17,[x17,24]
  jit_emit and x23,x16,-SEALED_FLAG
  jit_emit orr x17,x17,x23
  jit_emit ldr x23,[x22,INDEXED_PROTO]
  jit_emit orr x17,x17,x23
  jit_emit cmp x17,0
  mov w0,1
  bl Ljit_guard
  ldr x0,[sp,48]
  bl Ljit_patch
  str xzr,[sp,40]
  bl Ljit_store_element
  ldr x30,[sp],64
  ret

// x30 is the dense slot, x16 the flags. On a miss, a previously
// widened site can take its slow path without leaving native code.
Ljit_element_guard:
  ldr x1,[sp,40]
  cbz x1,Ljit_guard
  mov w1,0x54000000
  orr w0,w0,w1
  b Ljit_bcold
Ljit_store_element:
  str x30,[sp,56]
  tbnz w24,5,4f
  jit_emit tst x16,DOUBLE_ELEMENTS
  jit_ins ccmp x0,x25,0,NE
  orr w0,w0,w24,lsl 5
  str w0,[J],4
  mov w0,2
  bl Ljit_element_guard
4:
  str J,[sp,48]
  jit_emit tbz x16,30,.
  and w2,w24,31
  tbnz w24,5,5f
  jit_ins fmov d31,x0
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  mov w2,31
5:
  jit_no_jcvt w0,51f
  jit_ins fjcvtzs w17,d0
  orr w0,w0,w2,lsl 5
  str w0,[J],4
#ifndef __ARM_FEATURE_JCVT
  b 52f
51:
  jit_ins fcvtzs w17,d0
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  jit_ins fmov x16,d0
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  jit_emit scvtf d31,w17
  jit_emit fmov x23,d31
  jit_emit cmp x16,x23
52:
#endif
  mov w0,1
  bl Ljit_element_guard
  jit_ins str w17,[x30]
  bl Ljit_heap_store
  jit_emit b .+8
  ldr x1,[sp,48]
  sub x2,J,x1
  ldr w0,[x1]
  orr w0,w0,w2,lsl 3
  str w0,[x1]
  ldr x0,[sp,40]
  cbz x0,7f
  bl Ljit_patch
7:
  jit_ins str x0,[x30]
  tbz w24,5,6f
  jit_ins str d0,[x30]
6:
  and w1,w24,31
  orr w0,w0,w1
  bl Ljit_heap_store
  ldr x30,[sp,56]
  ret
Ljit_setkeyed_cold:
  str x30,[sp,-64]!
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  mov w24,w0
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_greg
  str x0,[sp,8]
  ldrsh x0,[BCP,2]
  jit_idx x0
  bl Ljit_key_slot
  mov x1,x0
  ldr x0,[sp,8]
  bl Ljit_element
  str J,[sp,16]
  jit_emit b.HS .
  jit_emit ldr x30,[x16]
  jit_emit cmp x17,x30
  // A store at length can append into spare capacity. A gap, a custom
  // prototype or a resize still needs the normal assignment algorithm.
  str J,[sp,32]
  jit_emit b.LO .
  jit_emit ldr x23,[x16,24]
  jit_emit ccmp x23,0,0,EQ
  jit_emit ldr x23,[x16,8]
  jit_emit ccmp x17,x23,2,EQ
  jit_ins b.HS .
  bl Ljit_bcold
  jit_emit tst x23,-SEALED_FLAG
  jit_emit ldr x23,[x22,INDEXED_PROTO]
  jit_emit ccmp x23,0,0,EQ
  jit_ins b.NE .
  bl Ljit_bcold
  jit_emit add x23,x17,1
  jit_emit str x23,[x16]
  jit_emit ldr x30,[x16,16]
  jit_emit add x30,x30,x17,lsl 3
  str J,[sp,40]
  jit_emit b .
  ldr x0,[sp,32]
  bl Ljit_patch
  jit_emit ldr x30,[x16,16]
  jit_emit ldr x16,[x16,8]
  jit_emit orr x23,x16,x16,lsr 3
  jit_emit tst x23,FROZEN_FLAG
  jit_ins b.NE .
  bl Ljit_bcold
  jit_emit add x30,x30,x17,lsl 3
  jit_emit ldr x17,[x30]
  jit_emit add x23,x25,ArrayHole
  jit_emit cmp x17,x23
  jit_ins b.EQ .
  bl Ljit_bcold
  bl Ljit_store_element
  str J,[sp,40]
  jit_emit b .
  ldr x0,[sp,16]
  bl Ljit_patch
  // Another object can have slots.
  mov w1,23
  mov w2,0
  mov w3,w24
  jit_rrr mov x0,x0
  jit_emit eor x16,x16,x26
  mov w1,30
  far_addr x2,Linterp_slot_store
  bl Ljit_imm
  jit_emit blr x30
  jit_ins b.NE .
  bl Ljit_bcold
  ldr x0,[sp,40]
  bl Ljit_patch
  bl Ljit_here
  str x0,[sp,24]
  bl Ljit_cold_begin
  bl Ljit_save
  ldr x0,[CTX,JIT_NREGS]
  mov w1,0
  bl Ljit_argslot
  ldrsh x0,[BCP,2]
  jit_idx x0
  mov w1,1
  bl Ljit_argslot
  ldrsh x0,[BCP]
  jit_idx x0
  mov w1,2
  bl Ljit_argslot
  jit_emit ldr x16,[x22,SET_INDEX]
  jit_emit blr x16
  // The key may have run user code. Never repeat a failed write.
  ldr x9,[CTX,JIT_DESC]
  ldr x9,[x9,FLAGS]
  tst x9,STRICT_FN
  b.EQ 1f
  jit_emit cmn x3,1
  jit_emit b.NE .+16
  jit_emit mov x2,Const
  jit_emit ldr x16,[x22,UNARY]
  jit_emit blr x16
1:
  bl Ljit_restore
  bl Ljit_here
  ldr x1,[sp,24]
  bl Ljit_fix
  mov w0,0x14000000
  str w0,[J],4
  bl Ljit_cold_end
  jit_epoch
  ldr x30,[sp],64
  ret

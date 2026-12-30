// Retire cached code when a prototype changes.

// Replace table = JIT_PROTO_TABLE with the first vm_cell that can hold object.
.macro proto_bucket table,object,t1,t2
  lsr \t1,\object,4
  mov \t2,PROTO_HASH&0xffff
  movk \t2,PROTO_HASH>>16,lsl 16
  mul \t1,\t1,\t2
  ubfx \t1,\t1,0,32
  ldr \t2,[\table],8
  ubfx \t2,\t2,0,32
  lsr \t1,\t1,\t2
  ldr \table,[\table,\t1,lsl 3]
.endm

// Out: dst = vm_cell of the raw prototype object for the code of realm, or 0
.macro proto_cell dst,object,t1,t2,realm=S
  add \dst,\realm,CACHE_PAGE
  ldr \dst,[\dst,JIT_PROTO_TABLE-CACHE_PAGE]
  cbz \dst,978f
  proto_bucket \dst,\object,\t1,\t2
977:
  cbz \dst,978f
  ldr \t1,[\dst,8]
  cmp \t1,\object
  b.EQ 978f
  ldr \dst,[\dst,24]
  b 977b
978:
.endm

// Detach dependent code of all realms before a structural change or a new method.
// Active frames see the cleared word even if another tier already replaced their entry.
// In: x0 = raw object, x17 = the only key that changes, or 0
// Clobbers: x0, x16, x17 and flags
Linterp_invalidate:
  stp x9,x10,[sp,-96]!
  stp x11,x12,[sp,16]
  stp x13,x14,[sp,32]
  stp x15,x30,[sp,48]
  stp x1,x2,[sp,64]
  stp x3,x4,[sp,80]
  mov x1,-1
  cbz x17,1f
  key_bit 1,x17,16
1:
  // A realm can change a prototype of another one.
  sub x11,x0,S
  cmp x11,x24
  b.LO 2f
  forget_descriptors x10,x11
2:
  // x2 = realm, x3 = object, x4 = nonzero if it still has users
  ldr x2,[S,REALM_ROOT]
  mov x3,x0
  mov x4,0
1:
  proto_cell x14,x3,x10,x11,x2
  cbz x14,5f
  add x13,x14,16
  mov x0,0
  // x13 = link to the next user, x0 = 1 after a match
3:
  ldr x9,[x13]
  cbz x9,4f
  ldp x10,x16,[x9]
  ldr x11,[x9,PROTO_USER_KEYS]
  tst x11,x1
  b.NE 31f
  mov x13,x9
  b 3b
31:
  str x10,[x13]
  mov x0,1
  str wzr,[x16,JIT_BLOCK_VALID]
  // The next baseline of a function relies on no prototype.
  ldr x10,[x16,JIT_BLOCK_FALLBACK]
  cbnz x10,32f
  ldr x10,[x16,JIT_BLOCK_SLOT]
  ldr x11,[x16,JIT_BLOCK_COUNTER]
  cbz x10,32f
  add x11,x11,FNDESC_JIT-FNDESC_COUNTER
  cmp x10,x11
  b.NE 32f
  ldr w11,[x10,FNDESC_DEOPTS-FNDESC_JIT]
  orr w11,w11,FN_CHECKED
  str w11,[x10,FNDESC_DEOPTS-FNDESC_JIT]
32:
  mov w17,OPT_CALL_THRESHOLD
  bl Linterp_retire_block
  b 3b
4:
  ldr w10,[x14,PROTO_CELL_CHANGES]
  add w10,w10,w0
  str w10,[x14,PROTO_CELL_CHANGES]
  ldr x10,[x14,16]
  orr x4,x4,x10
5:
  ldr x2,[x2,REALM_NEXT]
  cbnz x2,1b
  cbnz x4,6f
  ldr x10,[x3,NONEXT]
  bic x10,x10,PROTO_CELL
  str x10,[x3,NONEXT]
6:
  ldp x3,x4,[sp,80]
  ldp x1,x2,[sp,64]
  ldp x15,x30,[sp,48]
  ldp x13,x14,[sp,32]
  ldp x11,x12,[sp,16]
  ldp x9,x10,[sp],96
  ret
// x16 = valid word, w17 = counter for a restored baseline, or to wait twice
// as long after each rebuild, 0 for a guard before the loop and 1 for one that
// names the instruction to blame. A callee may have already replaced this entry or
// invalidated its fallback. Return the entry word in x15 for a range exit.
Linterp_retire:
#ifdef LJS_VM_OPT_DEBUG
  stp x16,x17,[sp,-32]!
  str x30,[sp,16]
  ldr x1,[K,FRAME_CONSTS]
  ldr x1,[x1,CODE_HDR_DESC]
  ldr x2,[x1,FN_START]
  ldrh w3,[PC]
  ldr x1,[x1,FNDESC_CODE]
  sub x1,PC,x1
  mov x0,x13
  system(js_vm_opt_exit)
  ldr x30,[sp,16]
  ldp x16,x17,[sp],32
#endif
  sub x16,x16,JIT_BLOCK_VALID
  cmp w17,1
  b.HI Linterp_retire_block
  // The interpreter learns from the failed guard, so new code can succeed.
  ldr x11,[K,FRAME_CONSTS]
  ldr x11,[x11,CODE_HDR_DESC]
  ldr w12,[x11,FNDESC_RECOMPILES]
  cmp w12,OPT_TRIES
  b.HS 2f
  cmp w12,LOOP_HOISTS
  ccmp w17,0,0,HS
  b.NE 1f
  // The same guard keeps failing. The next graph has it inside the loop.
  str x30,[sp,-16]!
  mov x15,PC
  bl Linterp_nospec_mark
  ldr x30,[sp],16
  ldr x11,[K,FRAME_CONSTS]
  ldr x11,[x11,CODE_HDR_DESC]
  ldr w12,[x11,FNDESC_RECOMPILES]
1:
  add w17,w12,1
  str w17,[x11,FNDESC_RECOMPILES]
  mov w17,OPT_BACKOFF
  cmp w12,w17
  csel w12,w12,w17,LO
  mov w17,OPT_LOOP_THRESHOLD
  lsl w17,w17,w12
  b Linterp_retire_block
2:
  mov w17,0x7fffffff
Linterp_retire_block:
  ldp x11,x15,[x16,JIT_BLOCK_START]
  cbz x15,3f
  ldr x12,[x15]
  cmp x12,x11
  b.NE 3f
  ldr x11,[x16,JIT_BLOCK_COUNTER]
  ldr x16,[x16,8]
  cbz x16,1f
  ldr w12,[x16,JIT_BLOCK_VALID]
  cbz w12,1f
  ldr w12,[x16,JIT_BLOCK_RESUME]
  ldr x16,[x16,JIT_BLOCK_START]
  b 2f
1:
  mov x12,0
  mov x16,0
  mov w17,1
2:
  str x16,[x15]
  str w17,[x11]
  add x16,x11,FNDESC_JIT-FNDESC_COUNTER
  cmp x16,x15
  b.NE 3f
  str w12,[x16,FNDESC_RESUME-FNDESC_JIT]
  // With no try left, the next call gives up and removes the counter. Code that is
  // final for another reason keeps it, since a new baseline may try again.
  ldr w12,[x11,FNDESC_RECOMPILES-FNDESC_COUNTER]
  cmp w12,OPT_TRIES
  b.LO 3f
  mov w17,1
  str w17,[x11]
3:
  ret

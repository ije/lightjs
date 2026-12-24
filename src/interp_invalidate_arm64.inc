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

// Detach dependent code before a structural change. Active frames see
// the cleared word even if another tier already replaced their entry.
Linterp_invalidate:
  stp x9,x10,[sp,-48]!
  stp x11,x12,[sp,16]
  stp x15,x30,[sp,32]
  ldr x9,[S,REALM_ROOT]
  add x9,x9,CACHE_PAGE
  ldr x9,[x9,JIT_PROTO_TABLE-CACHE_PAGE]
  cbz x9,5f
  proto_bucket x9,x0,x10,x11
1:
  cbz x9,5f
  ldr x10,[x9,8]
  cmp x10,x0
  b.EQ 2f
  ldr x9,[x9,24]
  b 1b
2:
  ldr x10,[x0,NONEXT]
  bic x10,x10,PROTO_CELL
  str x10,[x0,NONEXT]
  // A foreign realm can change a prototype in the root realm.
  ldr x11,[S,REALM_ROOT]
  cmp x11,S
  b.EQ 21f
  forget_members x11,x10
21:
  ldr x9,[x9,16]
3:
  cbz x9,5f
  ldp x9,x16,[x9]
  str wzr,[x16,JIT_BLOCK_VALID]
  mov w17,OPT_CALL_THRESHOLD
  bl Linterp_retire_block
  b 3b
5:
  ldp x15,x30,[sp,32]
  ldp x11,x12,[sp,16]
  ldp x9,x10,[sp],48
  ret
// x16 = valid word, w17 = counter for a restored baseline. A callee
// may have already replaced this entry or invalidated its fallback.
// Return the entry word in x15 for a range exit.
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
  add x11,x11,FNDESC_JIT-FNDESC_COUNTER
  cmp x11,x15
  b.NE 3f
  str w12,[x11,FNDESC_RESUME-FNDESC_JIT]
3:
  ret

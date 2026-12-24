// Functions of Math that a global object names, such as Math.sqrt(x). One
// check at the start of the lookup covers both properties. After it the
// object and the function are constants.
#define LK_GLOBAL 0       // property record of the global
#define LK_OBJECT 8       // its value, tagged
#define LK_METHOD 16      // property record of the function
#define LK_ID     24
#define LK_SIZE   32

.macro num_named_ops mask
  .set Lnum_named,0
  .irp op,OP_GetNamed,OP_GetNamedOwn,OP_GetNamedProto,OP_GetNamedChain,OP_GetNamedPoly,OP_GetNamedMega,OP_GetNamedOutline,OP_GetNamedSame,OP_GetNamedArray,OP_GetNamedOne,OP_GetNamedFn
  .set Lnum_named,Lnum_named|1<<(\op-OP_GetNamed)
  .endr
  ldr \mask,=Lnum_named
.endm

// Look at LdaLate, Star, GetNamed as they would run now.
// In: x9 = descriptor of the function, x10 = address of the LdaLate
// Out: w0 = native id, or 0 for anything else
//      x11 = global record, x12 = object, x13 = method record
// Clobbers: x1-x8
Lnum_lookup:
  str x30,[sp,-16]!
  ldr x11,[x9,FNDESC_CONSTS]
  ldrh w1,[x10,2]
  ldr x1,[x11,x1,lsl 3]
  // The same conditions as in Ljit_op_LdaLate.
  ldr x2,[x1]
  cbnz x2,8f
  ldr x2,[x1,32]
  tst x2,-1-STRICT_FN
  b.NE 8f
  ldr x2,[S,SCRIPT_BINDINGS]
  cbnz x2,8f
  ldr x2,[S,REALM_ROOT]
  cmp x2,S
  b.NE 8f
  ldrh w2,[x10,4]
  cmp w2,OP_Star
  b.NE 8f
  ldrh w2,[x10,8]
  sub w2,w2,OP_GetNamed
  cmp w2,OP_GetNamedFn-OP_GetNamed
  b.HI 8f
  num_named_ops x3
  lsr x3,x3,x2
  tbz w3,0,8f
  ldrh w2,[x10,6]
  ldrh w3,[x10,10]
  cmp w2,w3
  b.NE 8f
  ldr x1,[x1,16]
  and x1,x1,0xffffffffffff
  add x2,S,GLOBAL_THIS
  bl Lscan_unsynced
  cbz x3,8f
  mov x13,x3
  ldp x12,x2,[x3,PROP_VALUE]
  tst x2,-1-WRITABLE-ENUMERABLE-CONFIG
  b.NE 8f
  lsr x2,x12,48
  mov x3,ObjTag
  cmp x2,x3,lsr 48
  b.NE 8f
  ldrh w1,[x10,12]
  ldr x1,[x11,x1,lsl 3]
  and x1,x1,0xffffffffffff
  and x2,x12,0xffffffffffff
  mov x11,x13
  bl Lscan_unsynced
  cbz x3,8f
  mov x13,x3
  ldp x0,x2,[x13,PROP_VALUE]
  tst x2,-1-WRITABLE-ENUMERABLE-CONFIG
  b.NE 8f
  sub x0,x0,JS_TAG
  lsr x2,x0,12
  cbnz x2,8f
  num_is_math w0,w2
  b.LS 9f
8:
  mov w0,0
9:
  ldr x30,[sp],16
  ret

Lnum_op_LdaLate:
  stp x30,xzr,[sp,-64]!
  str x28,[CTX,JIT_DPOS]
  bl Ljit_nospec
  cbnz w0,Lnum_reject
  // No jump may lead into the lookup.
  ldr x9,[x24,NUM_INDEX]
  add x9,x9,x28,lsl 1
  ldr w0,[x9,8]
  ldr w1,[x9,16]
  orr w0,w0,w1
  cbnz w0,Lnum_reject
  ldr x9,[CTX,JIT_DESC]
  mov x10,BCP
  bl Lnum_lookup
  cbz w0,Lnum_reject
  stp x11,x12,[sp,16]
  stp x13,x0,[sp,32]
  and x10,x12,0xffffffffffff
  mov x11,0
  bl Ljit_depend
  cbz x0,Lnum_reject
  add x10,S,GLOBAL_THIS
  mov x11,0
  bl Ljit_depend
  cbz x0,Lnum_reject
  ldr x2,[sp,32]
  mov w1,0
  mov w0,NOP_LOOKUP
  bl Lnum_same
  cbnz w3,1f
  bl Lnum_new
  str x9,[sp,8]
  mov x0,LK_SIZE
  bl Ljit_alloc
  ldr x9,[sp,8]
  ldp x1,x2,[sp,16]
  stp x1,x2,[x0]
  ldp x1,x2,[sp,32]
  stp x1,x2,[x0,LK_METHOD]
  str x1,[x9,ND_IMM]
  sub x0,x0,x24
  str w0,[x9,ND_HINT]
1:
  ldr x0,[sp,24]
  bl Lnum_const
  mov w1,w0
  ldrsh x0,[BCP,6]
  bl Lnum_store
  ldr x0,[sp,40]
  add x0,x0,JS_TAG
  bl Lnum_const
  mov w1,w0
  add BCP,BCP,8
  ldr x30,[sp],64
  b Lnum_acc

// A Call of the function in w0. x12 = slot of the callee.
Lnum_math:
  stp x30,x0,[sp,-16]!
  ldrh w3,[BCP,4]
  cmp w0,NativeRef+Pow
  mov w4,1
  cinc w4,w4,HS
  cmp w3,w4
  b.NE Lnum_reject
  add x3,x12,x3
  add x3,x3,2
  ldr x7,[CTX,JIT_NREGS]
  cmp x3,x7
  b.HS Lnum_reject
  add x3,STA,x12,lsl 2
  ldp w1,w2,[x3,12]
  cmp w4,1
  csel w2,wzr,w2,EQ
  cbz w1,Lnum_reject
  jit_is_libm w0,w5
  b.NE 1f
  // Registers need room in the frame.
  ldr x0,[x24,NUM_AREA]
  mov x5,96
  cmp x0,x5
  csel x0,x0,x5,HI
  str x0,[x24,NUM_AREA]
1:
  mov w0,NOP_MATH
  bl Lnum_binary
  mov w1,NT_DOUBLE
  strb w1,[x9,ND_TYPE]
  mov w1,w0
  ldp x30,x0,[sp],16
  str x0,[x9,ND_IMM]
  b Lnum_acc

Lnum_emit_lookup:
  str x30,[sp,-16]!
  ldr w8,[x27,ND_HINT]
  add x8,x24,x8
  bl Ljit_word
  jit_emit ldr w16,[x16]
  mov w0,0x34000000
  add w0,w0,16
  bl Lnum_leave_on
  output_begin
    jit_scope
  output_end
  mov w0,1
  bl Lnum_guard
  mov w1,16
  ldr x2,[x8,LK_GLOBAL]
  bl Ljit_imm
  jit_emit ldp x16,x17,[x16,PROP_VALUE]
  jit_emit tst x17,-1-WRITABLE-ENUMERABLE-CONFIG
  mov w0,1
  bl Lnum_guard
  mov w1,17
  ldr x2,[x8,LK_OBJECT]
  bl Ljit_imm
  jit_emit cmp x16,x17
  mov w0,1
  bl Lnum_guard
  mov w1,16
  ldr x2,[x8,LK_METHOD]
  bl Ljit_imm
  jit_emit ldr x16,[x16,PROP_VALUE]
  ldr w1,[x8,LK_ID]
  jit_ins add x17,x25,0
  orr w0,w0,w1,lsl 10
  str w0,[J],4
  jit_emit cmp x16,x17
  mov w0,1
  bl Lnum_guard
  ldr x30,[sp],16
  ret

Lnum_emit_math:
  str x30,[sp,-16]!
  ldr w0,[x27,ND_A]
  mov w1,29
  bl Lnum_fp
  mov w12,w0
  ldr w0,[x27,ND_B]
  cbz w0,1f
  mov w1,30
  bl Lnum_fp
  mov w13,w0
1:
  mov w1,29
  bl Lnum_dest
  mov w9,w0
  ldr w0,[x27,ND_IMM]
  jit_is_libm w0,w1
  b.EQ 2f
  mov w1,w9
  mov w2,w12
  mov w3,w13
  bl Ljit_intrinsic
  b Lnum_finish_int
2:
  str w9,[sp,8]
  mov w10,0
  bl Lnum_save
  ldr w0,[x27,ND_IMM]
  mov w2,w12
  mov w3,w13
  bl Ljit_libm
  ldr w1,[sp,8]
  mov w2,0
  bl Lnum_copy_fp
  ldr w1,[sp,8]
  bl Lnum_done
  mov w10,1
  ldr x30,[sp],16
  b Lnum_save

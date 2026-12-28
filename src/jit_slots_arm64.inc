Ljit_op_LdaUndefined:
  mov x1,JS_TAG
  mov w0,JIT_VAL_FLAG_CONST
  b Ljit_const_acc
Ljit_op_LdaNull:
  add x1,JS_TAG,1
  mov w0,JIT_VAL_FLAG_CONST
  b Ljit_const_acc
Ljit_op_LdaTrue:
  add x1,JS_TAG,3
  mov w0,JIT_VAL_FLAG_CONST|JIT_VAL_FLAG_BOOL
  b Ljit_const_acc
Ljit_op_LdaFalse:
  add x1,JS_TAG,2
  mov w0,JIT_VAL_FLAG_CONST|JIT_VAL_FLAG_BOOL
  b Ljit_const_acc
Ljit_op_LdaSmi:
  ldrsh x1,[BCP]
  scvtf d0,x1
  fmov x1,d0
  mov w0,JIT_VAL_FLAG_CONST|JIT_VAL_FLAG_NUM|JIT_VAL_FLAG_INT
  b Ljit_const_acc
Ljit_op_LdaConst:
  // Dispatch consecutive strict string cases as a prefix tree. No jump
  // target may enter a comparison in the middle of a fused sequence.
  ldr x9,[CTX,JIT_END]
  sub x9,x9,BCP
  cmp x9,40
  b.LO Ljit_load_constant
  ldrh w0,[BCP,2]
  cmp w0,OP_TestSeqAny
  ccmp w0,OP_TestSeq,4,NE
  b.NE Ljit_load_constant
  // LdaConst, TestSeq and JmpIfTrue occupy fourteen bytes.
  ldrh w8,[BCP,4]
  ldr x10,[CTX,JIT_TARGETS]
  ldr x1,[CTX,JIT_POS]
  add x10,x10,x1,lsl 2
  mov x11,BCP
  mov x12,0
  ldr x13,[CTX,JIT_DESC]
  ldr x13,[x13,FNDESC_CONSTS]
1:
  ldrh w0,[x11,2]
  cmp w0,OP_TestSeqAny
  ccmp w0,OP_TestSeq,4,NE
  b.NE 2f
  ldrh w0,[x11,4]
  cmp w0,w8
  b.NE 2f
  ldrh w0,[x11,6]
  cmp w0,OP_JmpIfTrue
  b.NE 2f
  ldrsw x0,[x11,8]
  add x0,x0,6
  cmp x9,x0,lsl 1
  b.LS 2f
  ldr x0,[x10,16]
  ldr x1,[x10,32]
  orr x0,x0,x1
  cbnz x0,2f
  ldrh w0,[x11]
  ldr x0,[x13,x0,lsl 3]
  mov x1,StrTag
  eor x0,x0,x1
  tst x0,0xffff800000000000
  b.NE 2f
  mov x1,0
11:
  ldrb w2,[x0,x1]
  cbz w2,12f
  add x1,x1,1
  cmp x1,32
  b.LO 11b
  b 2f
12:
  add x12,x12,1
  add x11,x11,14
  add x10,x10,56
  cmp x12,32
  b.HS 2f
  sub x9,x9,14
  cmp x9,12
  b.LT 2f
  ldurh w0,[x11,-2]
  cmp w0,OP_LdaConst
  b.NE 2f
  ldr x0,[x10]
  cbz x0,1b
2:
  cmp x12,3
  b.LO Ljit_load_constant
  // At most 32 cases of 31 byte tests and a terminator each. Keep
  // the tests and the call below the normal per-instruction limit.
  ldr x0,[CTX,JIT_OUT]
  sub x0,J,x0
  cmp x0,0x6c000
  b.HS Ljit_load_constant
  stp x30,x11,[sp,-320]!
  stp x13,BCP,[sp,16]
  add x12,x12,x12,lsl 1
  sub x12,x12,1
  str x12,[CTX,JIT_SKIP]
  ldrsh x0,[BCP,4]
  jit_idx x0
  str x0,[sp,32]
  bl Ljit_greg
  mov w2,w0
  mov w1,0
  mov w3,0
  jit_emit mov x16,StrTag
  jit_rrr eor x16,x0,x16
  jit_emit tst x16,0xffff000000000000
  str J,[sp,40]
  jit_emit b.NE .
  // Flatten once for all cases. Other values cannot match a string.
  jit_emit tst x16,0x800000000000
  str J,[sp,48]
  jit_emit b.EQ .
  // A literal of at most 31 bytes has at most 31 UTF-16 units.
  jit_emit and x16,x16,0x7fffffffffff
  jit_emit ldr x17,[x16,STR_COUNTS]
  jit_emit ubfx x17,x17,32,29
  jit_emit cmp x17,31
  str J,[sp,64]
  jit_emit b.HI .
  bl Ljit_save
  ldr x0,[sp,32]
  mov w1,0
  bl Ljit_argslot
  mov w1,16
  adr x2,Lflatten
  bl Ljit_imm
  jit_emit blr x16
  bl Ljit_restore
  jit_emit and x16,x16,0xffffffffffff
  ldr x0,[sp,48]
  bl Ljit_patch
  add x1,JS_TAG,3
  mov w0,JIT_VAL_FLAG_CONST|JIT_VAL_FLAG_BOOL
  bl Ljit_const_acc
  stp xzr,xzr,[sp,48]
3:
  ldp x9,x10,[sp,16]
  ldr x12,[sp,8]
  mov x8,0
  ldp x13,x14,[sp,48]
  cmp x10,x12
  b.EQ 5f
  ldrh w11,[x10]
  ldr x11,[x9,x11,lsl 3]
  untag x11
4:
  cmp x8,x14
  b.HS 5f
  ldrb w0,[x11,x8]
  ldrb w1,[x13,x8]
  cmp w0,w1
  b.NE 5f
  add x8,x8,1
  b 4b
5:
  // Close edges for prefixes no longer shared with the next case.
  add x15,sp,72
  cmp x14,x8
  b.LS 6f
51:
  sub x14,x14,1
  ldr x0,[x15,x14,lsl 3]
  bl Ljit_patch
  cmp x14,x8
  b.HI 51b
6:
  cmp x10,x12
  b.EQ 8f
61:
  jit_ins ldrb w17,[x16]
  orr w0,w0,w8,lsl 10
  str w0,[J],4
  ldrb w1,[x11,x8]
  cbz w1,7f
  jit_ins cmp w17,0
  orr w0,w0,w1,lsl 10
  str w0,[J],4
  str J,[x15,x8,lsl 3]
  jit_emit b.NE .
  add x8,x8,1
  b 61b
7:
  stp x11,x8,[sp,48]
  bl Ljit_here
  mov x9,x0
  jit_emit cbz w17,.
  add x0,x10,8
  add x10,x10,14
  str x10,[sp,24]
  bl Ljit_jump_target
  mov x1,x0
  mov x0,x9
  bl Ljit_arrive
  b 3b
8:
  ldr x0,[sp,64]
  bl Ljit_patch
  ldr x0,[sp,40]
  bl Ljit_patch
  add x1,JS_TAG,2
  mov w0,JIT_VAL_FLAG_CONST|JIT_VAL_FLAG_BOOL
  ldp x30,x11,[sp],320
  b Ljit_const_acc
Ljit_load_constant:
  ldrh w1,[BCP]
  ldr x2,[CTX,JIT_DESC]
  ldr x2,[x2,FNDESC_CONSTS]
  ldr x1,[x2,x1,lsl 3]
  mov w0,JIT_VAL_FLAG_CONST
  cmp x1,JS_TAG
  b.HS Ljit_const_acc
  mov w0,JIT_VAL_FLAG_CONST|JIT_VAL_FLAG_NUM
Ljit_const_acc:
  str x30,[sp,-16]!
  bl Ljit_newval
  mov w1,0
  bl Ljit_setacc
  ldr x30,[sp],16
  ret
Ljit_op_SuperBase:
  ldr x1,[CTX,JIT_DESC]
  ldr x1,[x1,FLAGS]
  tst x1,LEXICAL
  b.NE Ljit_op_interp
  str x30,[sp,-16]!
  bl Ljit_allocg
  mov w24,w0
  jit_emit ldr x16,[x20,FRAME_CALLEE]
  jit_emit eor x16,x16,x28
  jit_emit ldr x16,[x16,HOME_OBJECT]
  jit_emit and x16,x16,0xffffffffffff
  mov w1,w24
  mov w2,16
  mov x3,PROTO
  jit_mem ldr x0,[x0]
  mov w0,0
  bl Ljit_def_g
  ldr x30,[sp],16
  ret
Ljit_op_NewTarget:
  ldr x1,[CTX,JIT_DESC]
  ldr x1,[x1,FLAGS]
  tst x1,FUSED_TARGET
  b.EQ Ljit_op_interp
  mov x0,FRAME_CALLEE/8
  jit_idx x0
  b 9f
Ljit_op_Ldar:
  ldrsh x0,[BCP]
  cmp x0,FRAME_ARGS/8
  ccmp x0,FRAME_CALLER/8,4,NE
  b.EQ 1f
  jit_idx x0
  ldr x1,[CTX,JIT_LAZY]
  cbz x1,9f
  mov x1,SLOT_SIZE
  madd x1,x0,x1,STA
  ldr w1,[x1,STATE_SLOTS+SLOT_VALUE]
  ldr x2,[CTX,JIT_VALUES]
  add x2,x2,x1,lsl 4
  ldr w3,[x2,JIT_VAL_FLAGS]
  tbz w3,11,9f
  stp x30,x0,[sp,-16]!
  ldr x10,[x2,JIT_VAL_BITS]
  ldr x11,[x10,FLAGS]
  bl Ljit_make_closure
  ldp x30,x1,[sp],16
  ldr x0,[CTX,JIT_NREGS]
  b Ljit_copy_slot
9:
  ldr x1,[CTX,JIT_NREGS]
  b Ljit_copy_slot
1:
  // The arguments object and the frame that called a derived constructor
  // live in the frame header.
  stp x30,x0,[sp,-16]!
  bl Ljit_allocg
  mov w24,w0
  ldr x1,[sp,8]
  jit_ins ldr x0,[x20]
  orr w0,w0,w24
  orr w0,w0,w1,lsl 10
  str w0,[J],4
  mov w0,0
  bl Ljit_def_g
  ldr x30,[sp],16
  ret
Ljit_op_Star:
  ldrsh x1,[BCP]
  tbnz x1,63,1f
  // Forward uses this header word as its only temporary. Keep it current
  // for both the call and an exit during a property lookup.
  str x30,[sp,-16]!
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  mov w1,w0
  mov w2,20
  ldrsh x3,[BCP]
  lsl x3,x3,3
  jit_mem str x0,[x0]
  ldr x0,[CTX,JIT_NREGS]
  ldrsh x1,[BCP]
  add x1,x0,x1
  bl Ljit_copy_slot
  ldr w0,[x1,STATE_SLOTS+SLOT_VALUE]
  str w0,[x1,STATE_SLOTS+SLOT_HOME]
  ldr x30,[sp],16
  ret
1:
  jit_idx x1
  ldr x0,[CTX,JIT_NREGS]
  b Ljit_copy_slot
Ljit_op_Mov:
  ldrsh x0,[BCP]
  jit_idx x0
  ldrsh x1,[BCP,2]
  jit_idx x1
  b Ljit_copy_slot
// Only plain global reads may skip the scope walk. Check the same own
// data-property cache as Llate_object, with the name in x16.
.macro jit_late bucket,tmp,epoch
  ldr \tmp,[x22,EVAL_BINDINGS]
  ldr \epoch,[x22,SCRIPT_BINDINGS]
  orr \tmp,\tmp,\epoch
  cmp \tmp,0
  b.NE 998f
  ldr x17,[x22,ROOT_ENV+RECEIVER]
  and x16,x16,0xffffffffffff
  and x17,x17,0xffffffffffff
  own_row \bucket,x16,x17,\tmp
  ldp \tmp,\epoch,[\bucket]
  cmp \tmp,x16
  ccmp \epoch,x17,0,EQ
  b.NE 998f
  ldr \epoch,[x17,OBJ_HEAD]
  ldp \tmp,x16,[\bucket,16]
  cmp \tmp,\epoch
  ldr \epoch,[x22,MEMBER_EPOCH]
  ccmp x16,\epoch,0,EQ
  ldr x16,[\bucket,32]
  b.NE 998f
  // No property leaves NE.
  cmp x16,1
  b.LO 998f
  ldp x16,x17,[x16,16]
  tst x17,-1-WRITABLE-ENUMERABLE-CONFIG
998:
.endm
// The global undefined property is permanent. Dynamic bindings can
// still shadow it, so check those when the generated code runs.
Ljit_undefined:
  mov x0,StrTag
  eor x0,x0,x4
  tst x0,0xffff800000000000
  b.NE 1f
  stp x30,x4,[sp,-16]!
  adr x1,Lundefined
  system(strcmp)
  ldp x30,x4,[sp],16
  cmp w0,0
1:
  ret

.macro jit_scope
  ldr x16,[x22,EVAL_BINDINGS]
  ldr x17,[x22,SCRIPT_BINDINGS]
  orr x16,x16,x17
  cmp x16,0
.endm

Ljit_op_LdaLate:
  ldr x9,[CTX,JIT_DESC]
  ldr x9,[x9,FNDESC_CONSTS]
  ldrh w10,[BCP]
  ldr x9,[x9,x10,lsl 3]
  ldr x10,[x9]
  cbnz x10,Ljit_op_interp
  ldr x10,[x9,32]
  tst x10,-1-STRICT_FN
  b.NE Ljit_op_interp
  ldr x10,[S,SCRIPT_BINDINGS]
  cbnz x10,Ljit_op_interp
  stp x30,x9,[sp,-16]!
  bl Ljit_nospec
  cbnz w0,Ljit_step_interp
  ldr x4,[sp,8]
  ldr x4,[x4,16]
  bl Ljit_undefined
  b.NE 1f
  output_begin
    jit_scope
  output_end
  mov w0,1
  bl Ljit_guard
  ldr x30,[sp],16
  b Ljit_op_LdaUndefined
1:
  bl Ljit_allocg
  mov w24,w0
  // A watched global dictionary lets us load the current value directly.
  // Eval can alias its slot to a declaration without replacing the key.
  ldr x1,[sp,8]
  ldr x1,[x1,16]
  add x10,S,GLOBAL_THIS
  and x1,x1,0xffffffffffff
  mov x2,x10
  bl Lscan_prototype
  cbz x3,2f
  mov x4,x3
  ldr x0,[x4,24]
  tst x0,-1-WRITABLE-ENUMERABLE-CONFIG
  b.NE 2f
  mov x11,0
  ldr x0,[x4,PROP_KEY]
  bl Ljit_depend_key
  cbz x0,2f
  str x4,[sp,8]
  bl Ljit_next_stub
  bl Ljit_watch_guard
  output_begin
    jit_scope
  output_end
  jit_ins b.NE .
  bl Ljit_bcold
  ldr x2,[sp,8]
  mov w1,16
  bl Ljit_imm
  jit_emit ldp x16,x17,[x16,16]
  jit_emit tst x17,-1-WRITABLE-ENUMERABLE-CONFIG
  jit_ins b.NE .
  bl Ljit_bcold
  ldr w0,[STA,STATE_EPOCH]
  str w0,[CTX,JIT_WATCH]
  bl Ljit_cold_begin
  bl Ljit_exit_body
  bl Ljit_cold_end
  b 3f
2:
  ldr x2,[sp,8]
  ldr x2,[x2,16]
  mov w1,16
  bl Ljit_imm
  output_begin
    jit_late x21,x23,x30
  output_end
  bl Ljit_base
  mov w0,1
  bl Ljit_guard
3:
  mov w1,w24
  mov w2,0
  mov w3,16
  jit_rrr mov x0,x0
  mov w0,0
  bl Ljit_def_g
  ldr x30,[sp],16
  ret
Ljit_binding_slot:
  ldr w1,[STA,STATE_EPOCH]
  orr x1,x0,x1,lsl 33
  eor w2,w0,w0,lsr 16
  and x2,x2,31
  add x3,CTX,JIT_BINDINGS
  add x3,x3,x2,lsl 4
  ret
// In: x3 = offset of a global slot, w2 = register for the base of a distant one
// Out: w2 = base register, x3 = offset from it. Clobbers x0 and x4.
Ljit_global_base:
  mov x0,4095*8
  cmp x3,x0
  b.LS 1f
  jit_ins add x0,x19,0,lsl 12
  orr w0,w0,w2
  lsr x4,x3,12
  orr w0,w0,w4,lsl 10
  str w0,[J],4
  and x3,x3,0xfff
  ret
1:
  mov w2,19
  ret
Ljit_op_LdaGlobal:
  ldr w0,[BCP]
  orr x0,x0,0x100000000
  b Ljit_binding
// Closures and contexts do not move, so the code has the address.
// In: BCP = operands. Out: x16 = context in the code, x3 = offset of the slot
// Clobbers: x0-x4
Ljit_outer_context:
  ldr x2,[CTX,JIT_DESC]
  ldr x2,[x2,FNDESC_CONSTS]
  ldrh w0,[BCP]
  ldr x2,[x2,x0,lsl 3]
  and x2,x2,0xffffffffffff
  ldr x2,[x2,32]
  ldrh w0,[BCP,2]
1:
  cbz w0,2f
  ldr x2,[x2]
  sub w0,w0,1
  b 1b
2:
  str x30,[sp,-16]!
  mov w1,16
  bl Ljit_imm
  ldrh w3,[BCP,4]
  add x3,x3,1
  lsl x3,x3,3
  mov w2,16
  ldr x30,[sp],16
  ret
Ljit_op_LdaOuter:
  ldrh w0,[BCP,4]
  cmp w0,4094
  b.HI Ljit_op_interp
  str x30,[sp,-16]!
  bl Ljit_allocg
  mov w24,w0
  bl Ljit_outer_context
  mov w1,w24
  jit_mem ldr x0,[x0]
  mov w0,0
  bl Ljit_def_g
  ldr x30,[sp],16
  ret
Ljit_op_StaOuter:
  ldrh w0,[BCP,4]
  cmp w0,4094
  b.HI Ljit_op_interp
  str x30,[sp,-16]!
  // The frame can reach the same context.
  jit_epoch
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  mov w24,w0
  bl Ljit_outer_context
  mov w1,w24
  bl Ljit_heap_field
  ldr x30,[sp],16
  ret
Ljit_op_LdaContext:
  // A load or store reaches 4095 words. The first one is the parent.
  ldrh w0,[BCP,2]
  cmp w0,4094
  b.HI Ljit_op_interp
  ldr w0,[BCP]
// Calls and control-flow joins change the epoch. A repeated read in
// the same block keeps its value number even if its register was reused.
Ljit_binding:
  str x30,[sp,-16]!
  bl Ljit_binding_slot
  ldr x4,[x3]
  cmp x1,x4
  b.NE 2f
  ldr w24,[x3,8]
  mov x2,0
1:
  ldr w3,[STA,x2,lsl 2]
  cmp w3,w24
  b.EQ 4f
  add x2,x2,1
  cmp x2,16
  b.LO 1b
  b 3f
2:
  str x1,[x3]
  str x3,[sp,8]
  // A later typed access can identify this binding until the next effect.
  mov w0,JIT_VAL_FLAG_BINDING
  bl Ljit_newval
  mov w24,w0
  ldr x3,[sp,8]
  str w24,[x3,8]
3:
  bl Ljit_allocg
  str w24,[STA,x0,lsl 2]
  mov w1,w0
  ldurh w2,[BCP,-2]
  cmp w2,OP_LdaContext
  b.EQ 5f
  ldr w3,[BCP]
  lsl x3,x3,3
  mov w2,16
  bl Ljit_global_base
  jit_mem ldr x0,[x0]
4:
  mov w0,w24
  mov w1,0
  bl Ljit_setacc
  ldr x30,[sp],16
  ret
5:
  // Reuse an enclosing context until a join, call or register eviction.
  mov w8,w1
  ldrh w9,[BCP]
  ldr w10,[STA,STATE_EPOCH]
  orr x10,x9,x10,lsl 32
  and x11,x9,15
  add x11,CTX,x11,lsl 4
  ldr x12,[x11,JIT_SCOPE]
  cmp x12,x10
  b.NE 51f
  ldr w12,[x11,JIT_SCOPE+8]
  ldr w2,[x11,JIT_SCOPE+12]
  ldr w3,[STA,x2,lsl 2]
  cmp w3,w12
  b.EQ 8f
51:
  cbz w9,7f
  jit_emit ldr x16,[x20]
6:
  subs w9,w9,1
  b.EQ 7f
  jit_emit ldr x16,[x16]
  b 6b
7:
  // Use a spare register only. Do not spill to cache a chain walk.
  mov x12,16
  ldr x13,[CTX,JIT_PIN]
71:
  sub x12,x12,1
  ldr w3,[STA,x12,lsl 2]
  lsr x4,x13,x12
  and w4,w4,1
  orr w3,w3,w4
  cbz w3,72f
  cmp x12,12
  b.HI 71b
  mov w12,16
  b 73f
72:
  mov w0,JIT_VAL_FLAG_RAW
  mov x1,0
  bl Ljit_newval
  str w0,[STA,x12,lsl 2]
  str x10,[x11,JIT_SCOPE]
  str w0,[x11,JIT_SCOPE+8]
  str w12,[x11,JIT_SCOPE+12]
73:
  jit_ins ldr x0,[x16]
  cbnz w10,74f
  jit_ins ldr x0,[x20]
74:
  orr w0,w0,w12
  str w0,[J],4
  mov w2,w12
8:
  mov w1,w8
  ldrh w3,[BCP,2]
  lsl x3,x3,3
  add x3,x3,8
  jit_mem ldr x0,[x0]
  b 4b
Ljit_op_StaGlobal:
  str x30,[sp,-16]!
  jit_epoch
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  mov w1,w0
  ldr w3,[BCP]
  lsl x3,x3,3
  mov w2,16
  bl Ljit_global_base
  bl Ljit_heap_field
  ldr w0,[BCP]
  orr x0,x0,0x100000000
Ljit_store_binding:
  // The store starts a new epoch. Remember its value for the next load.
  ldr w4,[STA,x1,lsl 2]
  bl Ljit_binding_slot
  str x1,[x3]
  str w4,[x3,8]
  ldr x30,[sp],16
  ret

// Emit code that loads the cell of a loop binding into x16 and leaves for the
// interpreter if the binding has no value yet.
// In: BCP = operands: depth and slot
// Clobbers: x0-x17
// Preserves: x18-x30
Ljit_cell:
  str x30,[sp,-16]!
  jit_emit ldr x16,[x20]
  ldrh w9,[BCP]
1:
  cbz w9,2f
  jit_emit ldr x16,[x16]
  sub w9,w9,1
  b 1b
2:
  jit_ins ldr x16,[x16]
  ldrh w9,[BCP,2]
  add w9,w9,1
  orr w0,w0,w9,lsl 10
  str w0,[J],4
  jit_emit cmp x16,x25
  mov w0,0
  bl Ljit_guard
  ldr x30,[sp],16
  ret
Ljit_op_LdaCell:
  ldrh w0,[BCP,2]
  cmp w0,4094
  b.HI Ljit_op_interp
  str x30,[sp,-16]!
  mov w0,0
  bl Ljit_newval
  mov w24,w0
  bl Ljit_allocg
  str w24,[STA,x0,lsl 2]
  str x0,[sp,8]
  bl Ljit_cell
  ldr x1,[sp,8]
  jit_ins ldr x0,[x16]
  orr w0,w0,w1
  str w0,[J],4
  mov w0,w24
  mov w1,0
  bl Ljit_setacc
  ldr x30,[sp],16
  ret
Ljit_op_StaCell:
  ldrh w0,[BCP,2]
  cmp w0,4094
  b.HI Ljit_op_interp
  str x30,[sp,-16]!
  jit_epoch
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  str x0,[sp,8]
  bl Ljit_cell
  ldr x1,[sp,8]
  mov w2,16
  mov x3,0
  bl Ljit_heap_field
  ldr x30,[sp],16
  ret

Ljit_op_StaContext:
  ldrh w0,[BCP,2]
  cmp w0,4094
  b.HI Ljit_op_interp
  str x30,[sp,-16]!
  jit_epoch
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  mov w24,w0
  jit_emit ldr x16,[x20]
  ldrh w9,[BCP]
1:
  cbz w9,2f
  jit_emit ldr x16,[x16]
  sub w9,w9,1
  b 1b
2:
  ldrh w3,[BCP,2]
  lsl x3,x3,3
  add x3,x3,8
  mov w1,w24
  mov w2,16
  bl Ljit_heap_field
  ldr w0,[BCP]
  b Ljit_store_binding

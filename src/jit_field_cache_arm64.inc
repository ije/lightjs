// The key constant of a named access in x2.
Ljit_key:
  ldrh w1,[BCP,2]
  ldr x2,[CTX,JIT_DESC]
  ldr x2,[x2,FNDESC_CONSTS]
  ldr x2,[x2,x1,lsl 3]
  ret
Ljit_op_SetNamed:
  ldr x9,[BCP,8]
  tbz x9,63,1f
  // A dictionary write caches the exact receiver. Read the record
  // dynamically since a collection or a new owner can refresh it.
  mov x10,FnTag
  cmp x9,x10
  b.HS Ljit_set_static
  str x30,[sp,-16]!
  bl Ljit_set_receiver
  mov w1,30
  add x2,BCP,8
  bl Ljit_imm
  jit_emit cmp x17,0
  jit_emit ldr x17,[x30]
  jit_emit eor x17,x17,x27
  jit_emit ccmp x16,x17,0,EQ
  jit_emit ldr x17,[x22,MEMBER_EPOCH]
  jit_emit ldp x16,x30,[x30,8]
  jit_emit ccmp x17,x30,0,EQ
  mov w0,0x54000000
  add w0,w0,1
  bl Ljit_bcold
  jit_emit ldp x23,x17,[x16,16]
  jit_emit bic x17,x17,ENUMERABLE+CONFIG
  jit_emit cmp x23,x28
  jit_emit ccmp x17,WRITABLE,0,LO
  b 2f
// The record has the exact function, so it also proves the type.
Ljit_set_static:
  str x30,[sp,-16]!
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  mov w24,w0
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_greg
  str x0,[sp,8]
  bl Ljit_next_stub
  mov w1,30
  add x2,BCP,8
  bl Ljit_imm
  jit_emit ldr x17,[x30]
  ldr x3,[sp,8]
  jit_ins cmp x17,x0
  orr w0,w0,w3,lsl 16
  str w0,[J],4
  jit_emit ccmp x17,x28,0,EQ
  mov w0,0x54000000
  add w0,w0,3
  bl Ljit_bcold
  jit_emit ldr x17,[x22,MEMBER_EPOCH]
  jit_emit ldp x16,x30,[x30,8]
  jit_emit cmp x17,x30
  jit_ins b.NE .
  bl Ljit_bcold
  jit_emit ldp x23,x17,[x16,16]
  jit_emit bic x17,x17,ENUMERABLE+CONFIG
  jit_emit cmp x23,x27
  jit_emit ccmp x17,WRITABLE,0,LO
  b 2f
1:
  cmp x9,RegExpCtor
  b.NE Ljit_set_generic
  str x30,[sp,-16]!
  bl Ljit_set_receiver
  jit_emit cmp x17,RegExpCtor
  mov w0,0x54000000
  add w0,w0,1
  bl Ljit_bcold
  jit_emit ldr x16,[x16,40]
  jit_emit ldr x17,[x16,24]
  jit_emit cmp x17,WRITABLE
2:
  mov w0,0x54000000
  add w0,w0,1
  bl Ljit_bcold
  mov w1,w24
  mov w2,16
  mov w3,16
  bl Ljit_heap_field
  ldr x30,[sp],16
  b Ljit_set_cold
Ljit_set_generic:
  str x30,[sp,-16]!
  bl Ljit_save
  ldr x0,[CTX,JIT_NREGS]
  mov w1,0
  bl Ljit_argslot
  ldrsh x0,[BCP]
  jit_idx x0
  mov w1,2
  bl Ljit_argslot
  mov x2,BCP
  mov w1,1
  bl Ljit_imm
  jit_emit ldr x16,[x22,RT_SET]
  jit_emit blr x16
  bl Ljit_restore
  jit_epoch
  ldr x30,[sp],16
  ret
// w0 = register with the object, w1 = its slot, x2 = kind: leave unless
// it is a local object of that kind. x16 = the object without its tag.
Ljit_shape_check:
  str x30,[sp,-32]!
  stp x1,x2,[sp,16]
  mov w2,w0
  mov w1,0
  mov w3,0
  jit_rrr eor x16,x0,x27
  ldp x1,x2,[sp,16]
  mov x3,SLOT_SIZE
  madd x1,x1,x3,STA
  add x1,x1,STATE_SLOTS
  ldr w3,[x1,SLOT_KEPOCH]
  ldr w4,[STA,STATE_EPOCH]
  ldr x5,[x1,SLOT_KIND]
  cmp w3,w4
  ccmp x5,x2,0,EQ
  b.EQ 9f
  // A wrong tag and a wrong kind resume at the same instruction.
  bl Ljit_next_stub
  jit_emit sub x17,x16,x22
  jit_emit cmp x17,x24
  jit_ins b.HS .
  bl Ljit_bcold
  jit_emit ldr x17,[x16,8]
  mov w1,30
  ldr x2,[sp,24]
  bl Ljit_imm
  jit_emit cmp x17,x30
  mov w0,1
  bl Ljit_guard
  ldp x1,x2,[sp,16]
  mov x3,SLOT_SIZE
  madd x1,x1,x3,STA
  ldr w0,[x1,STATE_SLOTS+SLOT_VALUE]
  ldr w4,[STA,STATE_EPOCH]
  add x1,STA,STATE_SLOTS
  ldr x5,[CTX,JIT_NSLOTS]
1:
  ldr w3,[x1,SLOT_VALUE]
  cmp w3,w0
  b.NE 2f
  str w4,[x1,SLOT_KEPOCH]
  str x2,[x1,SLOT_KIND]
  ldr w3,[x1,SLOT_FLAGS]
  and w3,w3,~SLOT_FLAG_PLAIN
  and w3,w3,~SLOT_FLAG_CHAIN
  str w3,[x1,SLOT_FLAGS]
2:
  add x1,x1,SLOT_SIZE
  subs x5,x5,1
  b.NE 1b
9:
  ldr x30,[sp],32
  ret
// w1 = key of a field of the object operand. If the object has the kind
// of the site and the value of the field is known and still somewhere, it
// becomes the accumulator and w0 is 1.
Ljit_field_get:
  str x30,[sp,-16]!
  ldrsh x0,[BCP]
  jit_idx x0
  mov x2,SLOT_SIZE
  madd x2,x0,x2,STA
  ldr w3,[STA,STATE_EPOCH]
  tbnz w1,0,9f
  ldr w4,[x2,STATE_SLOTS+SLOT_KEPOCH]
  ldr x5,[x2,STATE_SLOTS+SLOT_KIND]
  ldr x6,[BCP,8]
  cmp w3,w4
  ccmp x5,x6,0,EQ
  b.NE 8f
9:
  ldr w2,[x2,STATE_SLOTS+SLOT_VALUE]
  ldr w4,[STA,STATE_FEPOCH]
  cmp w3,w4
  b.NE 8f
  add x5,STA,STATE_FIELDS
  mov w6,8
1:
  ldp w3,w4,[x5]
  cmp w3,w2
  ccmp w4,w1,0,EQ
  b.EQ 2f
  add x5,x5,16
  subs w6,w6,1
  b.NE 1b
  b 8f
2:
  str x5,[sp,8]
  ldr w0,[x5,8]
  mov w2,0
  bl Ljit_locate
  ldr x5,[sp,8]
  tbz w4,31,3f
  str xzr,[x5]
  b 8f
3:
  ldp w0,w1,[x5,8]
  bl Ljit_setacc
  mov w0,1
  ldr x30,[sp],16
  ret
8:
  mov w0,0
  ldr x30,[sp],16
  ret
// w1 = key of a field of the object operand: it holds the accumulator's
// value now. After a store (w2 = 1) the same key of any other object is
// not known: that can be the same object.
Ljit_field_put:
  ldrsh x0,[BCP]
  jit_idx x0
  mov x3,SLOT_SIZE
  madd x0,x0,x3,STA
  ldr w0,[x0,STATE_SLOTS+SLOT_VALUE]
  ldr w3,[STA,STATE_EPOCH]
  ldr w4,[STA,STATE_FEPOCH]
  add x5,STA,STATE_FIELDS
  cmp w3,w4
  b.EQ 1f
  str w3,[STA,STATE_FEPOCH]
  stp xzr,xzr,[x5]
  stp xzr,xzr,[x5,16]
  stp xzr,xzr,[x5,32]
  stp xzr,xzr,[x5,48]
  stp xzr,xzr,[x5,64]
  stp xzr,xzr,[x5,80]
  stp xzr,xzr,[x5,96]
  stp xzr,xzr,[x5,112]
1:
  mov x7,0
  mov w6,8
2:
  ldp w3,w4,[x5]
  cbz w3,3f
  // A single property name can have different offsets on each shape.
  cbz w2,20f
  tbnz w4,0,25f
20:
  cmp w4,w1
  b.NE 4f
  cbnz w2,25f
  cmp w3,w0
  b.NE 4f
25:
  str xzr,[x5]
3:
  cmp x7,0
  csel x7,x5,x7,EQ
4:
  add x5,x5,16
  subs w6,w6,1
  b.NE 2b
  cbnz x7,5f
  ubfx w7,w1,3,3
  add x5,STA,STATE_FIELDS
  add x7,x5,x7,lsl 4
5:
  ldr x3,[CTX,JIT_NREGS]
  mov x4,SLOT_SIZE
  madd x3,x3,x4,STA
  ldr w4,[x3,STATE_SLOTS+SLOT_VALUE]
  ldr w5,[x3,STATE_SLOTS+SLOT_FLAGS]
  and w5,w5,SLOT_FLAG_NUM|SLOT_FLAG_BOOL
  stp w0,w1,[x7]
  stp w4,w5,[x7,8]
  ret
// The object operand in a register and checked against the site's kind.
Ljit_receiver:
  str x30,[sp,-16]!
  ldrsh x0,[BCP]
  jit_idx x0
  str x0,[sp,8]
  bl Ljit_greg
  ldr x1,[sp,8]
  ldr x2,[BCP,8]
  bl Ljit_shape_check
  ldr x30,[sp],16
  ret
// Reuse a vector only while its owner has the checked shape and the
// register still holds this load. Calls and shape changes end the epoch.
Ljit_outline:
  ldrsh x0,[BCP]
  jit_idx x0
  mov x1,SLOT_SIZE
  madd x1,x0,x1,STA
  ldr w2,[x1,STATE_SLOTS+SLOT_VALUE]
  ldr w3,[STA,STATE_EPOCH]
  orr x2,x2,x3,lsl 32
  ldr x3,[BCP,8]
  ldp x4,x5,[CTX,JIT_OUTLINE]
  cmp x2,x4
  ccmp x3,x5,0,EQ
  b.NE 1f
  ldr w4,[CTX,JIT_OUTLINE+16]
  ldr w5,[CTX,JIT_OUTLINE+20]
  ldr w6,[STA,x5,lsl 2]
  cmp w6,w4
  b.EQ 2f
1:
  stp x2,x3,[CTX,JIT_OUTLINE]
  str x30,[sp,-16]!
  bl Ljit_receiver
  bl Ljit_allocg
  str x0,[sp,8]
  mov w0,JIT_VAL_FLAG_RAW
  mov x1,0
  bl Ljit_newval
  ldp x30,x5,[sp],16
  str w0,[STA,x5,lsl 2]
  str w0,[CTX,JIT_OUTLINE+16]
  str w5,[CTX,JIT_OUTLINE+20]
  jit_ins ldr x0,[x16,32]
  orr w0,w0,w5
  str w0,[J],4
2:
  jit_ins mov x16,x0
  orr w0,w0,w5,lsl 16
  str w0,[J],4
  ret
// A site that left the function before checks the kind with the generic
// load as its cold path.
Ljit_get_checked:
  bl Ljit_get_begin
  ldr x2,[BCP,8]
  bl Ljit_chain_cmp
  ldurh w9,[BCP,-2]
  cmp w9,OP_GetNamedProto
  b.NE 1f
  bl Ljit_get_proto
  b 3f
1:
  cmp w9,OP_GetNamedOutline
  b.NE 2f
  jit_emit ldr x16,[x16,32]
2:
  ldr w3,[BCP,4]
  mov w1,w24
  mov w2,16
  jit_mem ldr x0,[x0]
3:
  bl Ljit_get_end
  ldr x30,[sp],16
  ret
Ljit_op_GetNamedOwn:
Ljit_op_GetNamedOutline:
  str x30,[sp,-16]!
  bl Ljit_checked
  cbnz w0,Ljit_get_checked
  ldr w1,[BCP,4]
  ldurh w2,[BCP,-2]
  cmp w2,OP_GetNamedOutline
  b.NE 1f
  orr w1,w1,0x80000000
1:
  str x1,[sp,8]
  bl Ljit_field_get
  cbnz w0,4f
  ldr w1,[sp,8]
  tbz w1,31,2f
  bl Ljit_outline
  b 3f
2:
  bl Ljit_receiver
3:
  ldr w3,[BCP,4]
  ldr x4,[BCP,16]
  bl Ljit_read_field
  ldr w1,[sp,8]
  mov w2,0
  bl Ljit_field_put
4:
  ldr x30,[sp],16
  ret
Ljit_read_field:
  // A tagged value compares unordered. A numeric NaN can leave here too.
  stp x30,x3,[sp,-16]!
  cbz x4,1f
  bl Ljit_allocf
  mov w24,w0
  ldr w3,[sp,8]
  mov w1,w24
  mov w2,16
  jit_mem ldr d0,[x0]
  jit_ins fcmp d0,d0
  orr w0,w0,w24,lsl 5
  orr w0,w0,w24,lsl 16
  str w0,[J],4
  mov w0,6
  bl Ljit_guard
  ldr x30,[sp],16
  b Ljit_def_f
1:
  bl Ljit_allocg
  mov w24,w0
  ldr w3,[sp,8]
  mov w1,w24
  mov w2,16
  jit_mem ldr x0,[x0]
  mov w0,0
  ldr x30,[sp],16
  b Ljit_def_g
Ljit_op_GetNamedProto:
  str x30,[sp,-16]!
  bl Ljit_checked
  cbnz w0,Ljit_get_checked
  bl Ljit_receiver
  jit_emit ldr x17,[x16,16]
  mov w1,30
  ldr x2,[BCP,16]
  bl Ljit_imm
  jit_emit cmp x17,x30
  mov w0,1
  bl Ljit_guard
  jit_emit ldr x17,[x16]
  jit_emit cmp x17,0
  mov w0,1
  bl Ljit_guard
  mov w1,16
  ldr x2,[BCP,16]
  and x2,x2,0xffffffffffff
  bl Ljit_imm
  jit_emit ldr x17,[x16,8]
  mov w1,30
  ldr x2,[BCP,24]
  bl Ljit_imm
  jit_emit cmp x17,x30
  mov w0,1
  bl Ljit_guard
  bl Ljit_allocg
  mov w24,w0
  ldr w3,[BCP,4]
  mov w1,w24
  mov w2,16
  jit_mem ldr x0,[x0]
  mov w0,0
  bl Ljit_def_g
  ldr x30,[sp],16
  ret
Ljit_op_SetNamedOwn:
  str x30,[sp,-16]!
  bl Ljit_checked
  ldr x30,[sp],16
  cbnz w0,Ljit_set_checked
  str x30,[sp,-16]!
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  mov w24,w0
  bl Ljit_receiver
  ldr w3,[BCP,4]
  mov w1,w24
  mov w2,16
  bl Ljit_heap_field
  bl Ljit_fact_site
  ldr w1,[BCP,4]
  mov w2,1
  bl Ljit_field_put
  ldr x30,[sp],16
  ret

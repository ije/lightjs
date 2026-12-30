// Allocate x9 bytes for a cell of kind x17. Both tiers use x16 for the raw result. The
// refill helper keeps all live values visible to the GC. A caller of Ljit_bump that has a
// cold stub open takes Ljit_bump_open, and brings values and pc up to date itself.
Ljit_bump_open:
  mov w5,1
  b 3f
Ljit_bump:
  ldr x5,[CTX,JIT_TRY]
  cmp x5,0
  ldr x5,[CTX,JIT_OPT]
  ccmp x5,0,0,NE
  cset w5,NE
3:
  cmp x9,1008
  b.HI Ljit_fail
  mov w4,w17
  cmp x9,SMALL_MAX
  b.HI 1f
  // The bin is at four times the size from the start of its kind.
  add w4,w4,w9,lsl 10
  lsr w3,w4,11
  orr w4,w4,1<<KIND_BIN
  jit_ins ldr x16,[x22]
  orr w0,w0,w3,lsl 10
  str w0,[J],4
  jit_ins ldr x17,[x22,BIN_END]
  add w0,w0,w3,lsl 10
  str w0,[J],4
  jit_ins add x30,x16,0
  orr w0,w0,w9,lsl 10
  str w0,[J],4
  jit_emit cmp x30,x17
  cbz w5,Ljit_bump_cold
  jit_emit b.HI .+12
  jit_ins str x30,[x22]
  orr w0,w0,w3,lsl 10
  str w0,[J],4
  jit_emit b .+24
  b Ljit_bump_call
1:
  cbnz w5,Ljit_bump_call
  str x30,[sp,-16]!
  bl Ljit_cold_state
  ldr x30,[sp],16
// In: x9 = bytes, w4 = kind for Lopt_stub_alloc
Ljit_bump_call:
  jit_ins movz x16,0
  orr w0,w0,w9,lsl 5
  str w0,[J],4
  jit_ins movz w17,0
  bfi w0,w4,5,16
  str w0,[J],4
  lsr w4,w4,16
  jit_ins movk w17,0,lsl 16
  bfi w0,w4,5,16
  str w0,[J],4
  jit_emit ldr x30,[x22,RT_ALLOC]
  jit_emit blr x30
  ret
// Baseline code of a function with handlers. Only the call for the next free run can throw,
// so the cold path has the stores for a handler.
// In: x9 = bytes, w3 = offset of the bin / 8, w4 = kind, flags in the code = HI for a call
Ljit_bump_cold:
  stp x30,x9,[sp,-48]!
  stp x3,x4,[sp,16]
  bl Ljit_next_stub
  jit_ins b.HI .
  bl Ljit_bcold
  ldr x3,[sp,16]
  jit_ins str x30,[x22]
  orr w0,w0,w3,lsl 10
  str w0,[J],4
  bl Ljit_here
  str x0,[sp,32]
  bl Ljit_cold_begin
  bl Ljit_cold_state
  ldr x9,[sp,8]
  ldr x4,[sp,24]
  bl Ljit_bump_call
  bl Ljit_here
  ldr x1,[sp,32]
  bl Ljit_fix
  jit_emit b .
  bl Ljit_cold_end
  ldp x30,x9,[sp],48
  ret
// Store the pc, and in a protected range the values that a handler can read. The state of the
// compiler stays. A pc of an earlier call could be in a range that ended.
// Clobbers: x0-x9, x12, x26, x27 and flags
// Preserves: x4, x9, x10, x11, x24
Ljit_cold_state:
  stp x30,x4,[sp,-48]!
  stp x9,x10,[sp,16]
  stp x11,x24,[sp,32]
  ldr x9,[CTX,JIT_TRY]
  ldr x10,[CTX,JIT_POS]
  add x10,x9,x10,lsl 1
  ldr w10,[x10]
  cbz w10,1f
  mov w0,0
  bl Ljit_sync
1:
  bl Ljit_try_pc
  ldp x11,x24,[sp,32]
  ldp x9,x10,[sp,16]
  ldp x30,x4,[sp],48
  ret

// A new closure lists one shared entry instead of its first properties.
Ljit_op_LocalClosure:
  ldr x10,[BCP]
  ldr x11,[x10,FLAGS]
  b Ljit_make_closure
Ljit_op_Closure:
  ldr x10,[BCP]
  ldr x11,[x10,FLAGS]
  tst x11,IS_CLASS
  b.NE Ljit_op_interp
  tst x11,GENERATOR
  b.NE Ljit_op_interp
  tst x11,ASYNC_BODY+ASYNC_GEN
  b.NE Ljit_op_interp
  // Sink a closure into the paths that read it. Only a private local
  // initialized by the prologue qualifies, never a parameter or temporary.
  ldr x0,[CTX,JIT_LOOPS]
  cbz x0,Ljit_make_closure
  ldr x0,[CTX,JIT_CAPTURE]
  cbnz x0,Ljit_make_closure
  // A handler reads locals from their homes.
  ldr x0,[CTX,JIT_TRY]
  cbnz x0,Ljit_make_closure
  ldr x0,[CTX,JIT_END]
  add x1,BCP,12
  cmp x1,x0
  b.HS Ljit_make_closure
  ldrh w0,[BCP,8]
  cmp w0,OP_Star
  b.NE Ljit_make_closure
  ldrsh x8,[BCP,10]
  mvn x8,x8
  ldr x0,[CTX,JIT_NREGS]
  cmp x8,x0
  b.HS Ljit_make_closure
  ldr x1,[CTX,JIT_CODE]
  ldrh w2,[x1]
  cmp w2,OP_Undefs
  b.NE Ljit_make_closure
  ldrsh x2,[x1,2]
  mvn x2,x2
  sub x2,x8,x2
  ldrh w3,[x1,4]
  cmp x2,x3
  b.HS Ljit_make_closure
  ldr x1,[CTX,JIT_ESCAPE]
  ldrb w1,[x1,x8]
  cbnz w1,Ljit_make_closure
  ldr x2,[CTX,JIT_POS]
  add x2,x2,10
  ldr x3,[CTX,JIT_TARGETS]
  add x3,x3,x2,lsl 2
  ldr x3,[x3]
  cbnz x3,Ljit_make_closure
  // The store is consumed here. No later instruction needs the accumulator.
  add x2,x2,4
  str x30,[sp,-16]!
  bl Ljit_live_at
  cbnz w0,9f
  str x10,[CTX,JIT_LAZY]
  mov w0,JIT_VAL_FLAG_CLOSURE
  mov x1,x10
  bl Ljit_newval
  mov x2,SLOT_SIZE
  madd x2,x8,x2,STA
  str w0,[x2,STATE_SLOTS+SLOT_VALUE]
  str xzr,[x2,STATE_SLOTS+SLOT_FLAGS]
  mov x0,1
  str x0,[CTX,JIT_SKIP]
  ldr x30,[sp],16
  ret
Ljit_make_closure:
  str x30,[sp,-16]!
9:
  mov w24,-1
// w24 = register of the context, or -1 for the one of the frame
Ljit_closure_in:
  mov x9,40
  tst x11,METHOD
  b.EQ 1f
  add x9,x9,8
1:
  imm32 x17,KIND_CLOSURE
  bl Ljit_bump
  jit_emit mov x23,x16
  mov w1,16
  mov x2,x10
  bl Ljit_imm
  mov w1,17
  adr x2,Lclosure_lazy
  bl Ljit_imm
  jit_emit stp x17,x16,[x23]
  jit_emit add x17,x22,FUNCTION_PROTO
  jit_emit orr x17,x17,x27
  jit_ins stp x17,xzr,[x23,PROTO]
  bl Ljit_heap_store
  tbnz w24,31,4f
  mov w1,17
  mov w2,0
  mov w3,w24
  jit_rrr mov x0,x0
  b 5f
4:
  jit_emit ldr x17,[x20,FRAME_CONTEXT]
5:
  ldr w9,[x10,FNDESC_SKIP]
  cbz x9,2f
1:
  jit_emit ldr x17,[x17]
  sub x9,x9,1
  cbnz x9,1b
2:
  jit_ins str x17,[x23,32]
  bl Ljit_heap_store
  tst x11,METHOD
  b.EQ 3f
  jit_emit str xzr,[x23,HOME_OBJECT]
3:
  jit_emit orr x16,x23,x28
  mov w0,0
  ldr x30,[sp],16
  b Ljit_result16

// A closure in a context that a register has.
Ljit_op_ClosureIn:
  ldur x10,[BCP,2]
  ldr x11,[x10,FLAGS]
  mov w0,IS_CLASS+GENERATOR
  tst x11,x0
  b.NE Ljit_op_interp
  tst x11,ASYNC_BODY+ASYNC_GEN
  b.NE Ljit_op_interp
  str x30,[sp,-16]!
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_greg
  mov w24,w0
  ldur x10,[BCP,2]
  ldr x11,[x10,FLAGS]
  b Ljit_closure_in
Ljit_op_NewContext:
  ldrh w10,[BCP,2]
  cmp x10,32
  b.HI Ljit_op_interp
  str x30,[sp,-16]!
  cbz x10,3f
  bl Ljit_bump_context
  mov w1,17
  bl Ljit_operand_const
  jit_ins str x17,[x16]
  bl Ljit_heap_store
  mov x12,1
1:
  jit_ins str x25,[x16]
  orr w0,w0,w12,lsl 10
  bl Ljit_heap_store
  add x12,x12,1
  cmp x12,x10
  b.LS 1b
2:
  mov w0,0
  ldr x30,[sp],16
  b Ljit_result16
3:
  mov w1,16
  bl Ljit_operand_const
  b 2b
// Allocate a context.
// In: x10 = slots
// Clobbers: as Ljit_bump
// Preserves: x10
Ljit_bump_context:
  add x9,x10,1
  lsl x9,x9,3
  mov x11,32
  cmp x9,x11
  csel x9,x9,x11,HS
  imm32 x17,KIND_CONTEXT
  b Ljit_bump
// The next round of a loop has a fresh cell, in a copy of the context if closures keep that.
Ljit_op_ResetIteration:
  ldrh w10,[BCP,2]
  ldrh w11,[BCP]
  and w11,w11,32767
  mov w12,4094
  cmp w10,32
  ccmp w11,w12,2,LS
  b.HI Ljit_op_interp
  str x30,[sp,-16]!
  cbz w10,1f
  bl Ljit_bump_context
  bl Ljit_copy_context
  // A with object is stored directly in the fresh context.
  ldrh w10,[BCP,2]
  ldrh w11,[BCP]
  and w11,w11,32767
  cmp w10,w11
  b.EQ 4f
1:
  mov x10,3
  bl Ljit_bump_context
  jit_emit ldr x17,[x20,FRAME_CONTEXT]
  ldrh w11,[BCP]
  tbz w11,15,2f
  and w11,w11,32767
  jit_ins ldr x30,[x17,8]
  add w0,w0,w11,lsl 10
  str w0,[J],4
  jit_emit cmp x30,x25
  mov w0,0
  bl Ljit_guard
  jit_emit ldr x30,[x30]
  b 3f
2:
  jit_emit add x30,x25,ArrayHole
3:
  jit_emit str x30,[x16]
  ldrh w11,[BCP]
  and w11,w11,32767
  jit_ins str x16,[x17,8]
  add w0,w0,w11,lsl 10
  str w0,[J],4
4:
  jit_epoch
  ldr x30,[sp],16
  ret
// Copy the current context to the cell in x16 and make this the current one.
// In: x10 = slots
// Clobbers: x0, x9, x10 and flags
Ljit_copy_context:
  jit_emit ldr x17,[x20,FRAME_CONTEXT]
  mov x9,0
  add x10,x10,1
1:
  jit_ins ldp x23,x30,[x17]
  orr w0,w0,w9,lsl 15
  str w0,[J],4
  jit_ins stp x23,x30,[x16]
  orr w0,w0,w9,lsl 15
  str w0,[J],4
  add x9,x9,2
  sub x0,x10,x9
  cmp x0,1
  b.GT 1b
  b.LT 2f
  jit_ins ldr x30,[x17]
  orr w0,w0,w9,lsl 10
  str w0,[J],4
  jit_ins str x30,[x16]
  orr w0,w0,w9,lsl 10
  str w0,[J],4
2:
  jit_emit str x16,[x20,FRAME_CONTEXT]
  ret
// The object that Lregexp_new makes. Its last words are the property lastIndex.
Ljit_op_RegExp:
  ldr x0,[S,REGEXP_PROTO+8]
  cbz x0,Ljit_op_interp
  str x30,[sp,-16]!
  mov x9,REGEXP_LAST+PROP_SIZE
  imm32 x17,KIND_OBJECT
  bl Ljit_bump
  mov w1,17
  bl Ljit_operand_const
  adr x2,Lregexp_last_key
  mov w1,23
  bl Ljit_imm
  jit_emit add x30,x16,REGEXP_LAST
  jit_emit stp x17,x30,[x16,OBJ_HEADER]
  jit_emit mov x17,RegExpCtor
  jit_emit stp x30,x17,[x16]
  jit_emit add x17,x22,REGEXP_PROTO
  jit_emit orr x17,x17,x27
  jit_emit stp x17,xzr,[x16,PROTO]
  jit_emit stp xzr,x23,[x16,REGEXP_LAST+PROP_NEXT]
  jit_emit mov x17,WRITABLE
  jit_emit stp xzr,x17,[x16,REGEXP_LAST+PROP_VALUE]
  jit_emit str x25,[x16,REGEXP_LAST+PROP_SETTER]
  jit_emit orr x16,x16,x27
  mov w0,0
  ldr x30,[sp],16
  b Ljit_result16
// Load the constant of the first operand into register w1.
Ljit_operand_const:
  ldr x2,[CTX,JIT_DESC]
  ldr x2,[x2,FNDESC_CONSTS]
  ldrh w0,[BCP]
  ldr x2,[x2,x0,lsl 3]
  b Ljit_imm
Ljit_op_LdaIn:
  str x30,[sp,-16]!
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_greg
  str x0,[sp,8]
  bl Ljit_allocg
  mov w24,w0
  ldr x2,[sp,8]
  mov w1,w24
  ldrh w3,[BCP,2]
  add w3,w3,1
  lsl w3,w3,3
  jit_mem ldr x0,[x0]
  mov w0,0
  bl Ljit_def_g
  ldr x30,[sp],16
  ret
Ljit_op_StaIn:
  str x30,[sp,-16]!
  // Inlined code can reach the same context.
  jit_epoch
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  mov w24,w0
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_greg
  mov w2,w0
  mov w1,w24
  ldrh w3,[BCP,2]
  add w3,w3,1
  lsl w3,w3,3
  bl Ljit_heap_field
  ldr x30,[sp],16
  ret
Ljit_op_PushContext:
  ldrh w10,[BCP]
  cmp x10,32
  b.HI Ljit_op_interp
  str x30,[sp,-16]!
  bl Ljit_bump_context
  jit_emit ldr x17,[x20,FRAME_CONTEXT]
  jit_ins str x17,[x16]
  bl Ljit_heap_store
  jit_emit str x16,[x20,FRAME_CONTEXT]
  jit_epoch
  // Initialize captured parameters directly from the incoming frame.
  mov x11,0
  ldr x0,[CTX,JIT_ENTRY]
  cbnz x0,6f
  ldr x12,[CTX,JIT_CODE]
  ldrh w0,[x12]
  cmp w0,OP_Undefs
  add x0,x12,6
  csel x0,x0,x12,EQ
  add x0,x0,2
  cmp x0,BCP
  b.NE 6f
  add x13,BCP,2
  ldr x14,[CTX,JIT_END]
  ldr x15,[CTX,JIT_DESC]
  ldr x15,[x15,FNDESC_NPARAMS]
4:
  add x0,x13,10
  cmp x0,x14
  b.HI 6f
  ldrh w0,[x13]
  cmp w0,OP_Ldar
  b.NE 6f
  ldr w0,[x13,4]
  cmp w0,OP_StaContext
  b.NE 6f
  ldrsh x9,[x13,2]
  mvn x9,x9
  cmp x9,x15
  b.HS 6f
  ldrh w17,[x13,8]
  cmp x17,x10
  b.HS 6f
  ldr x0,[CTX,JIT_TARGETS]
  sub x1,x13,x12
  add x0,x0,x1,lsl 2
  ldr x1,[x0]
  ldr x2,[x0,16]
  orr x1,x1,x2
  cbnz x1,6f
  mov x0,1
  lsl x0,x0,x17
  orr x11,x11,x0
  mov w0,w9
  bl Ljit_homeoff
  // Registers are free at entry. Keep the first parameters for later reads.
  mov w1,17
  cmp x9,16
  csel w1,w9,w1,LO
  mov w2,21
  jit_mem ldr x0,[x0]
  add w3,w17,1
  lsl w3,w3,3
  mov w2,16
  bl Ljit_heap_field
  mov x0,x9
  ldr x1,[CTX,JIT_NREGS]
  bl Ljit_copy_slot
  cmp x9,16
  b.HS 9f
  ldr w7,[x1,STATE_SLOTS+SLOT_VALUE]
  str w7,[STA,x9,lsl 2]
  lsl w0,w17,16
  bl Ljit_binding_slot
  str x1,[x3]
  str w7,[x3,8]
9:
  ldr x0,[CTX,JIT_SKIP]
  add x0,x0,2
  str x0,[CTX,JIT_SKIP]
  add x13,x13,10
  b 4b
6:
  mov x12,1
7:
  cmp x12,x10
  b.HI 3f
  tbnz x11,0,8f
  jit_ins str x25,[x16]
  orr w0,w0,w12,lsl 10
  bl Ljit_heap_store
8:
  add x12,x12,1
  lsr x11,x11,1
  b 7b
3:
  ldr x30,[sp],16
  ret

Ljit_op_Object:
  mov x9,32+SHAPE_FIELDS*8
  mov x10,EMPTY_KIND
  b Ljit_object
Ljit_op_NewObject:
  ldrh w0,[BCP]
  ldr x1,[CTX,JIT_DESC]
  ldr x1,[x1,FNDESC_CONSTS]
  ldr x10,[x1,x0,lsl 3]
  str x30,[sp,-16]!
  bl Ljit_literal_shape
  ldr x30,[sp],16
  b Ljit_object
Ljit_literal_shape:
  and x1,x10,0xffffffffffff
  ldp x2,x9,[x1,-8]
  cbz x2,1f
  // Literal sites can learn a larger capacity. Earlier shapes keep
  // their layout and can still transition to out-of-line fields.
  and x10,x10,0xffff000000000000
  orr x10,x10,x2
  ldur x9,[x2,-16]
1:
  add x9,x9,32
  ret
Ljit_object:
  str x30,[sp,-16]!
  imm32 x17,KIND_OBJECT
  bl Ljit_bump
  mov w1,17
  mov x2,x10
  bl Ljit_imm
  jit_emit stp xzr,x17,[x16]
  jit_emit add x17,x22,OBJECT_PROTO
  jit_emit orr x17,x17,x27
  jit_ins stp x17,xzr,[x16,PROTO]
  bl Ljit_heap_store
  jit_emit orr x16,x16,x27
  mov w0,0
  ldr x30,[sp],16
  b Ljit_result16

Ljit_op_Array:
  ldrh w10,[BCP,2]
  cmp w10,32
  b.HI Ljit_op_interp
  mov x11,0
  b Ljit_literal_array
Ljit_op_CloneArray:
  ldrh w0,[BCP]
  ldr x1,[CTX,JIT_DESC]
  ldr x1,[x1,FNDESC_CONSTS]
  ldr x11,[x1,x0,lsl 3]
  ldp x0,x10,[x11]
  adr x1,Lclone_array
  cmp x0,x1
  b.NE Ljit_clone_slow
  cmp w10,32
  b.HI Ljit_clone_slow
Ljit_literal_array:
  str x30,[sp,-16]!
  // A flat literal can share its immutable slots until a write.
  cbz x11,5f
  cmp x10,8
  b.LO 5f
  mov x9,32
  imm32 x17,KIND_OBJECT
  bl Ljit_bump
  mov w1,17
  mov x2,x10
  bl Ljit_imm
  jit_emit orr x30,x17,SHARED_ELEMENTS
  jit_emit stp x17,x30,[x16]
  mov w1,17
  add x2,x11,16
  bl Ljit_imm
  jit_emit stp x17,xzr,[x16,16]
  jit_emit mov x23,x16
  b 4f
5:
  array_bytes x9,x10
  imm32 x17,KIND_OBJECT
  bl Ljit_bump
  jit_emit mov x23,x16
  mov w1,17
  mov x2,x10
  bl Ljit_imm
  jit_emit stp x17,x17,[x23]
  cbz x10,51f
  jit_emit add x16,x23,ARR_HEADER
  b 52f
51:
  // See inline_elements.
  jit_emit add x16,x23,ARR_HEADER-8
52:
  jit_emit stp x16,xzr,[x23,16]
  cbz x10,4f
  cbz x11,2f
  mov w1,17
  add x2,x11,16
  bl Ljit_imm
  mov x9,0
1:
  add x0,x9,1
  cmp x0,x10
  b.HS 11f
  jit_ins ldp x16,x30,[x17]
  orr w0,w0,w9,lsl 15
  str w0,[J],4
  jit_ins stp x16,x30,[x23,32]
  add w0,w0,w9,lsl 15
  bl Ljit_heap_store
  add x9,x9,2
  b 1b
11:
  b.HI 4f
  jit_ins ldr x16,[x17]
  orr w0,w0,w9,lsl 10
  str w0,[J],4
  jit_ins str x16,[x23,32]
  add w0,w0,w9,lsl 10
  bl Ljit_heap_store
  b 4f
2:
  mov x24,0
3:
  ldrsh x0,[BCP]
  mvn x0,x0
  add x0,x0,x24
  mov x1,SLOT_SIZE
  madd x1,x0,x1,STA
  ldr w0,[x1,STATE_SLOTS+SLOT_VALUE]
  cbz w0,Ljit_fail
  mov w2,0
  bl Ljit_locate
  cmp w4,0
  b.LT Ljit_fail
  mov w1,16
  bl Ljit_load_g
  jit_ins str x16,[x23,32]
  add w0,w0,w24,lsl 10
  bl Ljit_heap_store
  add x24,x24,1
  ldrh w9,[BCP,2]
  cmp x24,x9
  b.LO 3b
4:
  jit_emit orr x16,x23,x26
  mov w0,0
  ldr x30,[sp],16
  b Ljit_result16

Ljit_clone_slow:
  str x30,[sp,-16]!
  bl Ljit_allocg
  mov w24,w0
  bl Ljit_save
  ldrh w2,[BCP]
  ldr x3,[CTX,JIT_DESC]
  ldr x3,[x3,FNDESC_CONSTS]
  ldr x2,[x3,x2,lsl 3]
  mov w1,0
  bl Ljit_imm
  jit_emit ldr x16,[x0]
  jit_emit blr x16
  bl Ljit_restore
  mov w1,w24
  mov w2,0
  mov w3,16
  jit_rrr mov x0,x0
  jit_epoch
  mov w0,0
  bl Ljit_def_g
  ldr x30,[sp],16
  ret
Ljit_op_InitField:
  str x30,[sp,-16]!
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  mov w24,w0
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_greg
  mov w2,w0
  mov w1,0
  mov w3,0
  jit_rrr eor x16,x0,x27
  ldrh w3,[BCP,2]
  mov w1,w24
  mov w2,16
  bl Ljit_heap_field
  ldr x30,[sp],16
  ret
Ljit_op_SetNamedOutline:
  str x30,[sp,-16]!
  bl Ljit_nospec
  ldr x30,[sp],16
  cbnz w0,Ljit_set_checked
  str x30,[sp,-16]!
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  mov w24,w0
  bl Ljit_outline
  ldr w3,[BCP,4]
  mov w1,w24
  mov w2,16
  bl Ljit_heap_field
  bl Ljit_fact_site
  ldr w1,[BCP,4]
  orr w1,w1,0x80000000
  mov w2,1
  bl Ljit_field_put
  ldr x30,[sp],16
  ret

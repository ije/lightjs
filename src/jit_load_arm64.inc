// Named properties through the generic helpers.
Ljit_op_GetNamed:
  str x30,[sp,-32]!
  bl Ljit_size_site
  cbz x0,1f
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_greg
  str x0,[sp,16]
  bl Ljit_allocg
  mov w24,w0
  bl Ljit_next_stub
  ldr x2,[sp,16]
  mov w1,0
  mov w3,0
  jit_rrr eor x16,x0,x27
  bl Ljit_size_read
  bl Ljit_watch_guard
  jit_emit ucvtf d31,x23
  jit_ins fmov x0,d31
  orr w0,w0,w24
  str w0,[J],4
  bl Ljit_get_end
  ldr x30,[sp],32
  ret
1:
  ldr x30,[sp],32
  str x30,[sp,-16]!
  bl Ljit_save
  ldrsh x0,[BCP]
  jit_idx x0
  mov w1,0
  bl Ljit_argslot
  mov w1,1
  mov x2,BCP
  bl Ljit_imm
  jit_emit ldr x16,[x22,RT_GET]
  jit_emit blr x16
  bl Ljit_restore
  mov w0,0
  bl Ljit_result16
  ldr x30,[sp],16
  ret
// Find out if a GetNamed has learned the getter for the size of a map or a set: the accessor in
// its case holds the built-in function. The code watches the prototypes up to the accessor.
// In:  BCP = operands
// Out: x0 = 0 if not
// Clobbers: x1-x17 and flags
Ljit_size_site:
  str x30,[sp,-16]!
  ldr x0,[CTX,JIT_OPT]
  cbnz x0,1f
  bl Ljit_nospec
  cbnz w0,9f
1:
  ldp x9,x10,[BCP,24]
  cbz x9,9f
  cbz x10,9f
  ldp x1,x2,[x9,PROP_VALUE]
  tbz x2,0,9f
  // The class of the receivers, and the getter that serves it
  ldr x3,[BCP,8]
  sub x3,x3,SetCtor
  cmp x3,MapCtor-SetCtor
  b.HI 9f
  add x2,JS_TAG,CollectionMethods+4
  add x2,x2,x3,lsl 4
  cmp x1,x2
  b.NE 9f
  bl Ljit_watch_chain
  ldr x30,[sp],16
  ret
9:
  mov x0,0
  ldr x30,[sp],16
  ret
// Guard the receiver x16 = value ^ OBJECT_TAG of a size and read it to x23 as an integer.
// In: BCP = operands of Ljit_size_site
// Runtime clobbers: x17 and flags
Ljit_size_read:
  str x30,[sp,-16]!
  jit_emit sub x17,x16,x22
  jit_emit cmp x17,x24
  jit_ins b.HS .
  bl Ljit_bcold
  // The class, no own properties and the prototype
  jit_emit ldp x17,x23,[x16]
  ldr w1,[BCP,8]
  jit_ins cmp x23,0
  orr w0,w0,w1,lsl 10
  str w0,[J],4
  jit_emit ccmp x17,0,0,EQ
  jit_ins b.NE .
  bl Ljit_bcold
  jit_emit ldr x17,[x16,PROTO]
  ldr x2,[BCP,16]
  mov w1,23
  bl Ljit_imm
  jit_emit cmp x17,x23
  jit_ins b.NE .
  bl Ljit_bcold
  jit_emit ldr x23,[x16,COLLECTION_SIZE]
  ldr x30,[sp],16
  ret
Ljit_op_GetNamedMega:
  str x30,[sp,-16]!
  bl Ljit_forin_own
  cbnz w0,9f
  bl Ljit_mega_begin
  bl Ljit_get_begin
  bl Ljit_mega_slot
  jit_ins ldr x0,[x16,x23]
  orr w0,w0,w24
  str w0,[J],4
9:
  bl Ljit_get_end
  ldr x30,[sp],16
  ret
// The hasOwnProperty method of the object of a for-in loop. A layout that lends its
// keys has no such key, so only Object.prototype matters, which this code watches.
// Out: w0 = 1 if the hot path of the load is complete, or 0 without any output
Ljit_forin_own:
  str x30,[sp,-16]!
  bl Ljit_key
  untag x2
  if_own_key x2,x3,w4,w5,1f
  b 9f
1:
  ldrsh x0,[BCP]
  jit_idx x0
  mov x1,-1
  bl Ljit_forin_site
  cbz w0,9f
  adr x1,Lown_key
  add x2,S,OBJECT_PROTO
  bl Lscan_linear
  cbz x3,9f
  ldr x5,[x3,PROP_FLAGS]
  tbnz w5,0,9f
  adr x0,Lown_key
  add x10,S,OBJECT_PROTO
  mov x11,0
  bl Ljit_depend_key
  cbz x0,9f
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_greg
  str x0,[sp,8]
  bl Ljit_allocg
  mov w24,w0
  bl Ljit_next_stub
  ldr x0,[sp,8]
  mov x1,-1
  bl Ljit_forin_key
  jit_ins b.NE .
  bl Ljit_bcold
  jit_emit ldr x17,[x16,PROTO]
  jit_emit add x23,x22,OBJECT_PROTO
  jit_emit eor x23,x23,x27
  jit_emit cmp x17,x23
  jit_ins b.NE .
  bl Ljit_bcold
  bl Ljit_watch_guard
  // A plain write of the property does not end the watch.
  adr x1,Lown_key
  add x2,S,OBJECT_PROTO
  bl Lscan_linear
  add x2,x3,PROP_VALUE
  mov w1,16
  bl Ljit_imm
  jit_ins ldr x0,[x16]
  orr w0,w0,w24
  str w0,[J],4
  mov w0,1
  ldr x30,[sp],16
  ret
9:
  mov w0,0
  ldr x30,[sp],16
  ret
// Begin the cold path of a load with the rows of Lchain_place: a receiver whose
// layout lacks the name gets it from its prototypes, or undefined. The slow path
// must follow directly in the cold buffer. Emit this before the first guard.
// Runtime in: x16 = raw receiver, x30 = its row of Lshape_find
// Runtime out: x16 + x23 = address of the value plus PLACE_* bits, on the way back
Ljit_mega_begin:
  str x30,[sp,-16]!
  bl Ljit_cold_begin
  bl Ljit_here
  str w0,[CTX,JIT_PROBE]
  bl Ljit_root_value
  str x0,[sp,8]
  output_begin
    ldr x23,[x30,FIELD_KEY]
    ldr x21,[x16,PROTO]
    eor x17,x23,x21,lsr 3
    eor x17,x17,x17,lsr 12
    ldr x30,[x22,CACHE_MASK]
    and x17,x17,x30
    ldr x30,[x22,MEMBER_TABLE]
    add x30,x30,x17,lsl PLACE_SHIFT
    sub x30,x30,PLACE_OFFSET
    ldp x16,x17,[x30,PLACE_KEY]
    cmp x16,x23
    ccmp x17,x21,0,EQ
    ldr w16,[x30,PLACE_EPOCH]
    ldr w17,[x22,PROPERTY_EPOCH]
    ccmp w16,w17,0,EQ
    b.NE 3f
    // A row starts at a multiple of its size, so x30 also counts the guards.
    ldr w23,[x30,PLACE_COUNT]
    add x30,x30,x23
  1:
    tst x30,(1<<PLACE_SHIFT)-1
    b.EQ 2f
    ldr x16,[x30,PLACE_GUARDS-PLACE_GUARD]
    ldp x21,x23,[x30,PLACE_GUARDS-PLACE_GUARD+8]
    ldp x16,x17,[x16]
    cmp x16,x21
    ccmp x17,x23,0,EQ
    b.NE 3f
    sub x30,x30,PLACE_GUARD
    b 1b
  2:
    // A getter and a place that only the full lookup can tell have bit 0.
    ldrsw x23,[x30,PLACE_AT]
    mov x16,RT_UNDEFINED
    cmp x23,0
    csel x23,x16,x23,EQ
    mov x16,x22
    tst x23,PLACE_ACCESSOR
  3:
  output_end
  ldr x0,[sp,8]
  cbz x0,1f
  bl Ljit_patch
1:
  bl Ljit_base
  bl Ljit_here
  str w0,[CTX,JIT_PROBE+4]
  mov w0,0x54000000
  str w0,[J],4
  bl Ljit_cold_end
  ldr x30,[sp],16
  ret
// Names like hasOwnProperty come from Object.prototype. If it is the next object,
// read its property, which this code watches.
// Out: x0 = address of the branch behind the lookup, or 0 without any output
// Runtime in and out: see Ljit_mega_begin, EQ
Ljit_root_value:
  stp x30,xzr,[sp,-32]!
  ldr x0,[CTX,JIT_OPT]
  cbnz x0,9f
  bl Ljit_key
  untag x2
  str x2,[sp,16]
  mov x1,x2
  add x2,S,OBJECT_PROTO
  bl Lscan_linear
  cbz x3,9f
  ldr x5,[x3,PROP_FLAGS]
  tbnz w5,0,9f
  ldr x0,[sp,16]
  add x10,S,OBJECT_PROTO
  mov x11,0
  bl Ljit_depend_key
  cbz x0,9f
  jit_emit ldr x17,[x16,PROTO]
  jit_emit add x21,x22,OBJECT_PROTO
  jit_emit eor x21,x21,x27
  jit_emit cmp x17,x21
  str J,[sp,24]
  jit_emit b.NE .
  jit_emit mov x17,x16
  bl Ljit_word
  jit_emit ldr w23,[x16]
  jit_emit mov x16,x17
  str J,[sp,8]
  jit_emit cbz w23,.
  // A plain write of the property does not end the watch.
  ldr x1,[sp,16]
  add x2,S,OBJECT_PROTO
  bl Lscan_linear
  add x2,x3,PROP_VALUE
  mov w1,16
  bl Ljit_imm
  jit_emit mov x23,0
  str J,[sp,16]
  jit_emit b .
  ldr x0,[sp,24]
  bl Ljit_patch
  ldr x0,[sp,8]
  bl Ljit_patch
  ldr x0,[sp,16]
  ldr x30,[sp],32
  ret
9:
  mov x0,0
  ldr x30,[sp],32
  ret
// Resolve a load through the rows of Lshape_find. Restore
// the frame base in x21 before taking the slow path.
Ljit_mega_slot:
  mov x8,x30
  bl Ljit_key
  mov x30,x8
// The same for the tagged key in x2.
Ljit_mega_probe:
  str x30,[sp,-16]!
  bl Ljit_mega_row
  bl Ljit_base
  mov w0,0x54000000
  add w0,w0,1
  bl Ljit_bcold
  bl Ljit_here
  ldr w1,[CTX,JIT_PROBE]
  bl Ljit_fix
  jit_emit cbz x23,.
  bl Ljit_mega_vector
  bl Ljit_here
  mov x1,x0
  ldr w0,[CTX,JIT_PROBE+4]
  bl Ljit_fix
  jit_emit and x23,x23,-8
  ldr x30,[sp],16
  ret
// The same for a store, which a frozen object refuses.
Ljit_mega_store:
  str x30,[sp,-16]!
  bl Ljit_key
  bl Ljit_mega_row
  jit_emit ccmp x23,0,4,EQ
  bl Ljit_base
  mov w0,0x54000000
  bl Ljit_bcold
  bl Ljit_mega_vector
  jit_emit tst x23,FIELD_FIXED
  mov w0,0x54000000
  add w0,w0,1
  bl Ljit_bcold
  jit_emit and x23,x23,-8
  ldr x30,[sp],16
  ret
// Runtime out: x23 = FIELD_AT and EQ if the layout x17 of x16 has a row for the key
Ljit_mega_row:
  str x30,[sp,-16]!
  and x2,x2,0xffffffffffff
  mov w1,23
  bl Ljit_imm
  ldr x30,[sp],16
// The same for the raw key in x23.
Ljit_field_row:
  str x30,[sp,-16]!
  jit_emit eor x30,x23,x17,lsr 3
  jit_emit eor x30,x30,x30,lsr 12
  jit_emit ldr x21,[x22,CACHE_MASK]
  jit_emit and x30,x30,x21
  jit_emit ldr x21,[x22,MEMBER_TABLE]
  jit_emit add x30,x21,x30,lsl 5
  jit_emit sub x30,x30,SHAPE_CACHE_OFFSET
  jit_emit ldr x21,[x30]
  jit_emit cmp x23,x21
  jit_emit ldr x21,[x30,8]
  jit_emit ccmp x17,x21,0,EQ
  jit_emit ldr x23,[x30,FIELD_AT]
  ldr x30,[sp],16
  ret
Ljit_mega_vector:
  jit_emit tbnz x23,0,.+8
  jit_emit ldr x16,[x16,OBJ_HEADER]
  ret
Ljit_op_GetArrayLength:
  str x30,[sp,-16]!
  bl Ljit_nospec
  cbnz w0,Ljit_string_length
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_greg
  mov w2,w0
  mov w1,0
  mov w3,0
  jit_rrr eor x16,x0,x26
  jit_emit sub x17,x16,x22
  jit_emit cmp x17,x24
  mov w0,2
  bl Ljit_guard
  output_begin
    array_length x17,x16,x30
  output_end
  bl Ljit_allocf
  mov w24,w0
  jit_ins ucvtf d0,x17
  orr w0,w0,w24
  str w0,[J],4
  bl Ljit_def_f
  ldr x30,[sp],16
  ret
// A failed array guard may indicate a string length read.
Ljit_string_length:
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_greg
  str x0,[sp,8]
  bl Ljit_allocg
  mov w24,w0
  bl Ljit_next_stub
  ldr x3,[sp,8]
  ldr x1,[BCP,IC_LENGTH_KIND]
  cmp x1,Arguments
  b.EQ 1f
  mov w1,16
  mov w2,0
  jit_rrr mov x0,x0
  bl Ljit_text_size
  b 2f
1:
  mov w1,16
  mov w2,0
  jit_rrr mov x0,x0
  bl Ljit_arguments_size
2:
  jit_emit ucvtf d31,x17
  jit_ins fmov x0,d31
  orr w0,w0,w24
  str w0,[J],4
  bl Ljit_get_end
  ldr x30,[sp],16
  ret
// Emit the length of an arguments object without descriptors.
// The emitted code takes a tagged x16 and gets the count in x17.
Ljit_arguments_size:
  str x30,[sp,-16]!
  jit_emit eor x16,x16,x27
  jit_emit sub x17,x16,x22
  jit_emit cmp x17,x24
  jit_ins b.HS .
  bl Ljit_bcold
  jit_emit ldr x17,[x16,OBJ_KIND]
  jit_emit cmp x17,Arguments
  jit_ins b.NE .
  bl Ljit_bcold
  jit_emit ldp x30,x17,[x16,ARG_FRAME]
  jit_emit cmp x30,0
  jit_ins b.EQ .
  bl Ljit_bcold
  ldr x30,[sp],16
  ret
// Both tiers take a tagged x16 and get the unit count in x17.
Ljit_text_size:
  str x30,[sp,-16]!
  jit_emit mov x17,StrTag
  jit_emit eor x16,x16,x17
  jit_emit tst x16,0xffff000000000000
  jit_ins b.NE .
  bl Ljit_bcold
  ldr x30,[sp],16
Ljit_raw_text_size:
  jit_emit and x16,x16,0x7fffffffffff
  jit_emit ldr w17,[x16,STR_COUNTS+4]
  jit_emit and x17,x17,0x1fffffff
  ret
// Check the live cache as the interpreter can renew the prototype, epoch
// and getter after a mutation.
Ljit_typed_field:
  str x30,[sp,-16]!
  jit_emit ldr x30,[x16]
  jit_emit cmp x17,TypedMarker
  jit_emit ccmp x30,0,0,EQ
  jit_ins b.NE .
  bl Ljit_bcold
  mov w1,17
  mov x2,BCP
  bl Ljit_imm
  jit_emit ldurh w30,[x17,-2]
  jit_emit cmp w30,OP_GetTypedField
  jit_ins b.NE .
  bl Ljit_bcold
  jit_emit ldr w30,[x17,8]
  ldr w2,[BCP,8]
  jit_ins cmp w30,0
  orr w0,w0,w2,lsl 10
  str w0,[J],4
  jit_ins b.NE .
  bl Ljit_bcold
  jit_emit ldr x30,[x17,16]
  jit_emit ldr x17,[x16,PROTO]
  jit_emit cmp x17,x30
  jit_ins b.NE .
  bl Ljit_bcold
  mov w1,17
  mov x2,BCP
  bl Ljit_imm
  jit_emit ldr w30,[x17,4]
  jit_emit ldr w17,[x22,MEMBER_EPOCH]
  jit_emit cmp w17,w30
  ldr x30,[sp],16
  ret
Ljit_op_GetTypedField:
  str x30,[sp,-16]!
  bl Ljit_get_begin
  bl Ljit_typed_field
  jit_ins b.NE .
  bl Ljit_bcold
  ldr w2,[BCP,8]
  cmp w2,363
  b.EQ 3f
  b.LO 1f
  jit_emit ldr x17,[x16,TYPED_COUNT]
  b 2f
1:
  cmp w2,362
  b.EQ 11f
  adr x2,Ltyped_sizes
  sub x2,x2,Float16View
  mov w1,30
  bl Ljit_imm
  jit_emit ldr x17,[x16,TYPED_KIND]
  jit_emit ldrb w17,[x30,x17]
  jit_emit ldr x30,[x16,TYPED_COUNT]
  jit_emit mul x17,x17,x30
  b 2f
11:
  jit_emit ldrb w30,[x16,TYPED_BAD]
  jit_emit ldr x17,[x16,TYPED_OFFSET]
  jit_emit cmp w30,0
  jit_emit csel x17,x17,xzr,EQ
2:
  jit_emit ucvtf d31,x17
  jit_ins fmov x0,d31
  orr w0,w0,w24
  str w0,[J],4
  b 4f
3:
  jit_ins ldr x0,[x16,TYPED_BUFFER]
  orr w0,w0,w24
  str w0,[J],4
4:
  bl Ljit_get_end
  ldr x30,[sp],16
  ret
// A data property of a prototype. Any failed check takes the cold path,
// which reads the property and teaches the cache again.
Ljit_op_GetNamedChain:
  str x30,[sp,-32]!
  bl Ljit_nospec
  cbnz w0,7f
  // The receiver is checked once: later loads from it start at the record.
  ldrsh x0,[BCP]
  jit_idx x0
  str x0,[sp,8]
  bl Ljit_greg
  ldr x1,[sp,8]
  ldr x2,[BCP,8]
  bl Ljit_shape_check
  ldr x1,[sp,8]
  mov x3,SLOT_SIZE
  madd x1,x1,x3,STA
  add x1,x1,STATE_SLOTS
  ldr w3,[x1,SLOT_FLAGS]
  ldr x5,[x1,SLOT_PROTO]
  ldr x6,[BCP,16]
  tbz w3,4,1f
  cmp x5,x6
  b.EQ 4f
1:
  jit_emit ldr x17,[x16,16]
  ldr x2,[BCP,16]
  bl Ljit_cmp_imm
  jit_emit ldr x17,[x16]
  jit_emit cmp x17,0
  bl Ljit_guard_ne
  ldr x1,[sp,8]
  mov x3,SLOT_SIZE
  madd x1,x1,x3,STA
  ldr w0,[x1,STATE_SLOTS+SLOT_VALUE]
  ldr x6,[BCP,16]
  add x1,STA,STATE_SLOTS
  ldr x5,[CTX,JIT_NSLOTS]
2:
  ldr w3,[x1,SLOT_VALUE]
  cmp w3,w0
  b.NE 3f
  str x6,[x1,SLOT_PROTO]
  ldr w3,[x1,SLOT_FLAGS]
  orr w3,w3,SLOT_FLAG_PLAIN
  str w3,[x1,SLOT_FLAGS]
3:
  add x1,x1,SLOT_SIZE
  subs x5,x5,1
  b.NE 2b
4:
  bl Ljit_allocg
  mov w24,w0
  bl Ljit_next_stub
  bl Ljit_get_guards
  cbz w0,5f
  ldr w0,[STA,STATE_EPOCH]
  ldr w1,[CTX,JIT_WATCH]
  cmp w0,w1
  b.EQ 6f
  str w0,[CTX,JIT_WATCH]
  // A failed validity check means that the code is already retired.
  // Resume at the load. The hot path keeps the proven receiver and fields.
  bl Ljit_cold_begin
  mov w0,1
  str x0,[CTX,JIT_LEAVE]
  bl Ljit_exit_body
  bl Ljit_cold_end
6:
  mov w0,JIT_VAL_FLAG_METHOD
  bl Ljit_def_g
  ldr x9,[BCP,32]
  ldr x9,[x9]
  ldr x9,[x9]
  ldr x10,[CTX,JIT_VALUES]
  add x10,x10,x0,lsl 4
  str x9,[x10,JIT_VAL_BITS]
  ldr x30,[sp],32
  ret
5:
  bl Ljit_get_end
  ldr x30,[sp],32
  ret
7:
  ldr x30,[sp],32
  str x30,[sp,-16]!
  bl Ljit_get_begin
  ldr x2,[BCP,8]
  bl Ljit_chain_cmp
  bl Ljit_get_chain
  bl Ljit_get_end
  ldr x30,[sp],16
  ret
// An own property of one dictionary or function.
// w2 is the receiver. The slot address in x17 is valid only after
// checking the current opcode, epoch and owner together.
.macro jit_same owner,epoch
  jit_emit ldurh w17,[x16,-2]
  jit_emit ldr \epoch,[x16,4]
  jit_emit cmp w17,OP_GetNamedSame
  jit_emit ldr w17,[x22,MEMBER_EPOCH]
  jit_emit ccmp \epoch,w17,0,EQ
  jit_emit ldp \owner,x17,[x16,16]
  mov w1,0
  mov w3,0
  jit_rrr ccmp x0,\owner,0,EQ
  jit_ins b.NE .
  bl Ljit_bcold
.endm
// A dictionary or closure keeps its own slot until code invalidation.
// Compare the receiver and load the current value from that descriptor.
// w8 = receiver register, x9 = operands.
Ljit_watch_same:
  ldurh w0,[x9,-2]
  cmp w0,OP_GetNamedSame
  b.NE 9f
  ldr w0,[x9,4]
  ldr w1,[S,MEMBER_EPOCH]
  cmp w0,w1
  b.NE 9f
  ldp x2,x1,[x9,8]
  mov x10,ObjTag
  cbz x2,2f
  // A native function stores its properties in a separate dictionary.
  cmp x1,x2
  b.NE 1f
  ldr x10,[S,NATIVE_CACHE]
10:
  cbz x10,9f
  ldr x0,[x10,8]
  cmp x0,x1
  b.EQ 3f
  ldr x10,[x10,32]
  b 10b
1:
  // Math's header is a native ID, but its receiver is an object.
  add x0,JS_TAG,MathObject
  cmp x0,x2
  b.EQ 2f
  mov x10,FnTag
2:
  eor x10,x1,x10
3:
  sub x0,x10,S
  cmp x0,COMPACT_SIZE
  b.LO 9f
  mov x1,SCRIPT_BYTES
  cmp x0,x1
  b.HS 9f
  ldp x0,x11,[x10]
  cbz x0,9f
  cmp x11,x2
  b.NE 9f
  mov x11,0
  stp x30,x9,[sp,-16]!
  ldr x0,[x9,24]
  ldur x0,[x0,PROP_KEY-PROP_VALUE]
  bl Ljit_depend_key
  cbz x0,8f
  bl Ljit_watch_guard
  ldr x9,[sp,8]
  mov w1,16
  ldr x2,[x9,16]
  bl Ljit_imm
  mov w1,0
  mov w2,w8
  mov w3,0
  jit_rrr cmp x0,x16
  jit_ins b.NE .
  bl Ljit_bcold
  mov w1,17
  ldr x2,[x9,24]
  bl Ljit_imm
  mov w0,1
8:
  ldp x30,x9,[sp],16
  ret
9:
  mov w0,0
  ret
Ljit_op_GetNamedSame:
  str x30,[sp,-16]!
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_greg
  str x0,[sp,8]
  bl Ljit_allocg
  mov w24,w0
  bl Ljit_next_stub
  ldr w8,[sp,8]
  ldrh w0,[BCP,IC_GET]
  cmp w0,OP_Star
  b.NE 5f
  ldrh w0,[BCP,IC_GET+4]
  cmp w0,OP_GetNamedFn
  b.EQ 3f
  cmp w0,OP_GetNamedSame
  b.NE 5f
3:
  mov x9,BCP
  bl Ljit_watch_same
  cbz x0,2f
  bl Ljit_nospec
  cbnz w0,1f
  // An owner miss exits here. The remaining straight-line code can
  // reuse the validity word until the next effect or control-flow join.
  ldr w0,[STA,STATE_EPOCH]
  str w0,[CTX,JIT_WATCH]
  bl Ljit_cold_begin
  bl Ljit_exit_body
  bl Ljit_cold_end
  mov w1,w24
  mov w2,0
  mov w3,0
  jit_rrr ldr x0,[x17]
  mov w0,JIT_VAL_FLAG_METHOD
  bl Ljit_def_g
  ldr x9,[BCP,24]
  ldr x9,[x9]
  ldr x10,[CTX,JIT_VALUES]
  add x10,x10,x0,lsl 4
  str x9,[x10,JIT_VAL_BITS]
  ldr x30,[sp],16
  ret
5:
  // Share a watch across a property chain. A standalone dictionary
  // read follows the current owner without pinning the first receiver.
  ldr x0,[BCP,8]
  cbnz x0,6f
  ldr w0,[STA,STATE_EPOCH]
  ldr w1,[CTX,JIT_WATCH]
  cmp w0,w1
  b.NE 2f
6:
  mov x9,BCP
  bl Ljit_watch_same
  cbnz x0,1f
2:
  // The interpreter may renew the owner and address.
  mov w1,16
  mov x2,BCP
  bl Ljit_imm
  ldr x2,[sp,8]
  jit_same x30,w30
1:
  mov w1,w24
  mov w2,0
  mov w3,0
  jit_rrr ldr x0,[x17]
  bl Ljit_get_end
  ldr w9,[BCP,4]
  ldr w10,[S,MEMBER_EPOCH]
  cmp w9,w10
  b.NE 4f
  ldr x9,[BCP,24]
  ldr x9,[x9]
  sub x9,x9,JS_TAG
  cmp x9,NativeRef+FromChar
  b.EQ Ljit_predict_native
4:
  ldr x30,[sp],16
  ret
// A property that an array without own properties inherits.
Ljit_op_GetNamedArray:
  str x30,[sp,-16]!
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_greg
  str x0,[sp,8]
  bl Ljit_allocg
  mov w24,w0
  bl Ljit_next_stub
  ldr x2,[sp,8]
  mov w1,0
  mov w3,0
  jit_rrr eor x16,x0,x26
  jit_emit sub x17,x16,x22
  jit_emit cmp x17,x24
  mov w0,0x54000000
  add w0,w0,2
  bl Ljit_bcold
  jit_emit ldr x17,[x16,24]
  mov x2,0
  bl Ljit_chain_cmp
  bl Ljit_get_guards
  bl Ljit_get_end
  ldr w9,[BCP,4]
  ldr w10,[S,MEMBER_EPOCH]
  cmp w9,w10
  b.NE 1f
  ldr x9,[BCP,32]
  ldr x9,[x9]
  ldr x9,[x9]
  sub x9,x9,JS_TAG
  sub x10,x9,ArrayMethods+2
  sub x11,x9,ArrayMethods+11
  cmp x9,ArrayMethods
  ccmp x10,0,4,NE
  ccmp x11,0,4,NE
  b.NE 1f
Ljit_predict_native:
  ldr x10,[CTX,JIT_VALUES]
  add x10,x10,x0,lsl 4
  str x9,[x10,JIT_VAL_BITS]
  mov w9,JIT_VAL_FLAG_NATIVE
  str w9,[x10,JIT_VAL_FLAGS]
1:
  ldr x30,[sp],16
  ret
// A property that a string inherits.
Ljit_op_GetNamedStr:
  str x30,[sp,-32]!
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_greg
  str x0,[sp,8]
  bl Ljit_allocg
  mov w24,w0
  bl Ljit_next_stub
  str xzr,[sp,16]
  ldr x0,[BCP,8]
  cmp x0,JS_TAG
  b.NE 1f
  // A number lacks this key while neither dictionary changes.
  ldr x10,[S,NUMBER_PROTO]
  cbz x10,1f
  and x10,x10,0xffffffffffff
  ldr x2,[x10,PROTO]
  root_proto x3,x4
  cmp x2,x3
  b.NE 1f
  ldr x1,[CTX,JIT_DESC]
  ldr x1,[x1,FNDESC_CONSTS]
  ldrh w2,[BCP,2]
  ldr x1,[x1,x2,lsl 3]
  and x1,x1,0xffffffffffff
  mov x2,x10
  bl Lscan_linear
  cbnz x3,1f
  add x2,S,OBJECT_PROTO
  bl Lscan_linear
  cbnz x3,1f
  ldr x0,[CTX,JIT_NDEPS]
  cmp x0,JIT_MAX_DEPS-2
  b.HI 1f
  mov x11,0
  bl Ljit_depend
  add x10,S,OBJECT_PROTO
  bl Ljit_depend
  bl Ljit_watch_guard
  ldr w2,[sp,8]
  mov w1,0
  mov w3,0
  jit_rrr cmp x0,x25
  jit_emit b.HS .+12
  mov w1,w24
  mov w2,0
  jit_rrr mov x0,x25
  str J,[sp,16]
  jit_emit b .
1:
  ldr x2,[sp,8]
  jit_ins lsr x17,x0,48
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  jit_emit mov w30,0xfffa
  jit_emit cmp w17,w30
  mov w0,0x54000000
  add w0,w0,1
  bl Ljit_bcold
  bl Ljit_get_guards
  ldr x0,[sp,16]
  cbz x0,2f
  bl Ljit_patch
2:
  bl Ljit_get_end
  ldr x30,[sp],32
  ret
// The same for objects of one built-in kind.
Ljit_op_GetNamedKind:
  str x30,[sp,-32]!
  bl Ljit_quick_method
  str x0,[sp,16]
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_greg
  str x0,[sp,8]
  bl Ljit_allocg
  mov w24,w0
  bl Ljit_next_stub
  ldr x2,[sp,8]
  mov w1,0
  mov w3,0
  jit_rrr eor x16,x0,x27
  jit_emit sub x17,x16,x22
  jit_emit cmp x17,x24
  mov w0,0x54000000
  add w0,w0,2
  bl Ljit_bcold
  bl Ljit_get_kind
  ldr x1,[sp,16]
  cbnz x1,1f
  bl Ljit_get_guards
  bl Ljit_get_end
  ldr x30,[sp],32
  ret
1:
  // A receiver of another class leaves.
  bl Ljit_cold_begin
  bl Ljit_exit_body
  bl Ljit_cold_end
  ldr w0,[STA,STATE_EPOCH]
  ldr w1,[CTX,JIT_WATCH]
  cmp w0,w1
  b.EQ 2f
  str w0,[CTX,JIT_WATCH]
  // The code is valid only while this is the method. The next code can guess again.
  bl Ljit_next_stub
  bl Ljit_valid
  bl Ljit_cold_begin
  mov w0,1
  str x0,[CTX,JIT_LEAVE]
  bl Ljit_exit_body
  bl Ljit_cold_end
2:
  mov w0,JIT_VAL_FLAG_CONST
  ldr x1,[sp,16]
  bl Ljit_newval
  mov w1,0
  bl Ljit_setacc
  // The call finds the receiver whose class is known in the value of the method.
  ldrsh x1,[BCP]
  jit_idx x1
  mov x2,SLOT_SIZE
  madd x1,x1,x2,STA
  ldr w1,[x1,STATE_SLOTS+SLOT_VALUE]
  ldr x2,[CTX,JIT_VALUES]
  add x2,x2,x0,lsl 4
  str w1,[x2,JIT_VAL_MERGE]
  ldr x30,[sp],32
  ret
// Find out if GetNamedKind reads a method with a quick entry from a dictionary, and pin the
// method there.
// In:  BCP = operands
// Out: x0 = tagged function, or 0
// Clobbers: x1-x17 and flags
Ljit_quick_method:
  str x30,[sp,-32]!
  bl Ljit_nospec
  cbnz w0,9f
  ldr x9,[BCP,32]
  ldr x9,[x9]
  ldr x0,[x9]
  sub x0,x0,JS_TAG
  bl Lquick_class
  ldr x3,[BCP,24]
  cmp x2,x3
  b.NE 9f
  stp x9,x0,[sp,8]
  bl Ljit_watch_chain
  cbz x0,9f
  ldp x9,x0,[sp,8]
  ldr x1,[x9,PROP_FLAGS-PROP_VALUE]
  mov x2,-(WRITABLE+ENUMERABLE+CONFIG+NATIVE_PINNED)-1
  tst x1,x2
  b.NE 9f
  orr x1,x1,NATIVE_PINNED
  str x1,[x9,PROP_FLAGS-PROP_VALUE]
  add x0,x0,JS_TAG
  ldr x30,[sp],32
  ret
9:
  mov x0,0
  ldr x30,[sp],32
  ret
// Guard the class, the prototype and the lack of own properties of the object
// at run-time x16. The receiver of a getter can have own symbols.
// In: BCP = operands of GetNamedKind, or of GetNamed with a getter
Ljit_get_kind:
  str x30,[sp,-16]!
  ldurh w0,[BCP,-2]
  cmp w0,OP_GetNamed
  b.NE 2f
  jit_emit ldp x17,x30,[x16]
  jit_ins cbnz x30,.
  bl Ljit_bcold
  // Each own key is a symbol.
  jit_emit cbz x17,.+20
  jit_emit ldr x30,[x17,PROP_KEY]
  jit_emit ldr x17,[x17,PROP_NEXT]
  jit_emit tbnz x30,63,.-12
  jit_ins b .
  bl Ljit_bcold
  jit_emit ldr x17,[x16,16]
  ldr x2,[BCP,16]
  bl Ljit_chain_cmp
  ldr x30,[sp],16
  ret
2:
  ldr x2,[BCP,24]
  cmp x2,4095
  b.HI 3f
  jit_emit ldp x17,x30,[x16]
  jit_ins cmp x30,0
  orr w0,w0,w2,lsl 10
  str w0,[J],4
  mov w0,0x54000000
  add w0,w0,1
  bl Ljit_bcold
  b 4f
3:
  jit_emit ldr x17,[x16,8]
  bl Ljit_chain_cmp
  jit_emit ldr x17,[x16]
4:
  ldr x2,[BCP,8]
  cbz x2,1f
  jit_emit sub x17,x17,x16
1:
  bl Ljit_chain_cmp
  jit_emit ldr x17,[x16,16]
  ldr x2,[BCP,16]
  bl Ljit_chain_cmp
  ldr x30,[sp],16
  ret
// A property that functions with only their first own properties inherit.
Ljit_op_GetNamedFn:
  str x30,[sp,-16]!
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_greg
  str x0,[sp,8]
  bl Ljit_allocg
  mov w24,w0
  bl Ljit_next_stub
  ldr x2,[sp,8]
  bl Ljit_get_fn
  bl Ljit_get_guards
  bl Ljit_get_end
  ldr x30,[sp],16
  ret
Ljit_get_fn:
  str x30,[sp,-16]!
  mov w1,0
  mov w3,0
  jit_rrr eor x16,x0,x28
  jit_emit sub x17,x16,x22
  jit_emit cmp x17,x24
  mov w0,0x54000000
  add w0,w0,2
  bl Ljit_bcold
  jit_emit ldr x17,[x16]
  jit_ins cbz x17,.
  bl Ljit_bcold
  jit_emit ldr x17,[x17,PROP_SETTER]
  mov x2,FIRST_OWN
  bl Ljit_chain_cmp
  jit_emit ldr x17,[x16,16]
  ldr x2,[BCP,16]
  bl Ljit_chain_cmp
  ldr x30,[sp],16
  ret
// A property that one dictionary or function inherits.
Ljit_op_GetNamedOne:
  str x30,[sp,-16]!
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_greg
  str x0,[sp,8]
  bl Ljit_allocg
  mov w24,w0
  bl Ljit_next_stub
  mov w1,30
  ldr x2,[BCP,16]
  bl Ljit_imm
  ldr x2,[sp,8]
  mov w1,0
  mov w3,0
  jit_rrr cmp x0,x30
  mov w0,0x54000000
  add w0,w0,1
  bl Ljit_bcold
  bl Ljit_get_guards
  bl Ljit_get_end
  ldr x30,[sp],16
  ret

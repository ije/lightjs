// w0 = receiver slot, w1 = its register. Return 1 if this check
// decoded an array in x16, 0 if the receiver was already checked.
Ljit_array_check:
  str x30,[sp,-32]!
  stp x0,x1,[sp,16]
  mov x2,SLOT_SIZE
  madd x2,x0,x2,STA
  ldr w3,[x2,STATE_SLOTS+SLOT_FLAGS]
  mov w0,0
  tbnz w3,3,9f
  ldr x2,[sp,24]
  mov w1,0
  mov w3,0
  jit_rrr eor x16,x0,x26
  jit_emit sub x17,x16,x22
  jit_emit cmp x17,x24
  mov w0,2
  bl Ljit_guard
  ldr x0,[sp,16]
  mov x2,SLOT_SIZE
  madd x2,x0,x2,STA
  ldr w0,[x2,STATE_SLOTS+SLOT_VALUE]
  add x1,STA,STATE_SLOTS
  ldr x5,[CTX,JIT_NSLOTS]
1:
  ldr w3,[x1,SLOT_VALUE]
  cmp w3,w0
  b.NE 2f
  ldr w3,[x1,SLOT_FLAGS]
  orr w3,w3,SLOT_FLAG_ARRAY
  str w3,[x1,SLOT_FLAGS]
2:
  add x1,x1,SLOT_SIZE
  subs x5,x5,1
  b.NE 1b
  mov w0,1
9:
  ldr x30,[sp],32
  ret
// w0 = value, w1 = key. Returns the pinned general register that holds
// that raw datum of the value, or -1.
Ljit_raw_find:
  ldr w3,[STA,STATE_EPOCH]
  ldr w4,[STA,STATE_FEPOCH]
  cmp w3,w4
  b.NE 8f
  add x5,STA,STATE_FIELDS
  mov w6,8
1:
  ldp w3,w4,[x5]
  cmp w3,w0
  ccmp w4,w1,0,EQ
  b.EQ 2f
  add x5,x5,16
  subs w6,w6,1
  b.NE 1b
  b 8f
2:
  ldr w3,[x5,8]
  mov x2,0
3:
  ldr w4,[STA,x2,lsl 2]
  cmp w4,w3
  b.EQ 4f
  add x2,x2,1
  cmp x2,16
  b.LO 3b
  str xzr,[x5]
  b 8f
4:
  ldr x1,[CTX,JIT_PIN]
  mov x4,1
  lsl x4,x4,x2
  orr x1,x1,x4
  str x1,[CTX,JIT_PIN]
  mov w0,w2
  ret
8:
  mov w0,-1
  ret
// w0 = value, w1 = key, w2 = general register that holds that raw datum.
Ljit_raw_put:
  stp x30,x0,[sp,-32]!
  stp x1,x2,[sp,16]
  mov w0,JIT_VAL_FLAG_RAW
  mov x1,0
  bl Ljit_newval
  ldp x1,x2,[sp,16]
  str w0,[STA,x2,lsl 2]
  mov w2,w0
  ldr x0,[sp,8]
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
  mov w6,8
  mov x7,x5
2:
  ldr w3,[x7]
  cbz w3,3f
  add x7,x7,16
  subs w6,w6,1
  b.NE 2b
  ubfx w7,w1,3,1
  add x7,x7,6
  add x7,x5,x7,lsl 4
3:
  stp w0,w1,[x7]
  stp w2,wzr,[x7,8]
  ldr x30,[sp],32
  ret
// w0 = slot of an array, w1 = its register. Returns general registers
// that hold its length (w0) and its elements (w1) in the code.
Ljit_array_data:
  mov x2,SLOT_SIZE
  madd x2,x0,x2,STA
  ldr w0,[x2,STATE_SLOTS+SLOT_VALUE]
  mov w2,26
  mov w3,KEY_LEN
  b 11f
// A guarded typed view supplies its value number directly.
Ljit_view_data:
  mov w2,27
  mov w3,KEY_VIEW
11:
  str x30,[sp,-64]!
  stp x2,x1,[sp,16]
  str x0,[sp,32]
  str w3,[sp,56]
  mov w1,w3
  bl Ljit_raw_find
  str x0,[sp,40]
  ldr x0,[sp,32]
  ldr w1,[sp,56]
  add w1,w1,8
  bl Ljit_raw_find
  str x0,[sp,48]
  ldr x1,[sp,40]
  tbnz w1,31,1f
  tbz w0,31,9f
1:
  bl Ljit_allocg
  str x0,[sp,40]
  bl Ljit_allocg
  str x0,[sp,48]
  ldp x3,x2,[sp,16]
  mov w1,0
  jit_rrr eor x16,x0,x0
  cmp w3,26
  mov w3,0
  mov w4,16
  b.EQ 2f
  mov w3,TYPED_COUNT
  mov w4,TYPED_DATA
2:
  ldr x1,[sp,40]
  mov w2,16
  jit_mem ldr x0,[x0]
  ldr x1,[sp,48]
  mov w3,w4
  jit_mem ldr x0,[x0]
  ldr x0,[sp,32]
  ldr w1,[sp,56]
  ldr x2,[sp,40]
  bl Ljit_raw_put
  ldr x0,[sp,32]
  ldr w1,[sp,56]
  add w1,w1,8
  ldr x2,[sp,48]
  bl Ljit_raw_put
9:
  ldp x0,x1,[sp,40]
  ldr x30,[sp],64
  ret
// w0 = key as Ljit_key_number returns it, w1 = register with the length.
// Returns the general register that holds the index in the code: an
// integer below the length, or the code leaves.
Ljit_index_reg:
  str x30,[sp,-32]!
  str x0,[sp,8]
  stp w1,wzr,[sp,16]
  bl Ljit_next_stub
// All guards for a single access see the same frame.
Ljit_index_checked:
  ldr w1,[sp,8]
  sub w0,w1,128
  cmp w0,16
  b.LO 1f
  tbnz w1,31,3f
  // Non-numbers, inexact indices and failed bounds share one exit.
  bl Ljit_index_value
  mov w0,17
  str x0,[sp,8]
  ldr w3,[sp,16]
  mov w1,0
  mov w2,0
  jit_rrr ccmp x17,x0,2,EQ
  b 5f
3:
  and w2,w1,0x7fffffff
  mov w1,17
  bl Ljit_imm
  mov w0,17
1:
  str x0,[sp,8]
  ldp x2,x3,[sp,8]
  mov w1,0
  jit_rrr cmp x0,x0
5:
  jit_ins b.HS .
  bl Ljit_bcold
  bl Ljit_cold_begin
  bl Ljit_exit_body
  bl Ljit_cold_end
  ldr w1,[sp,20]
  cmp w1,30
  b.NE 2f
  jit_emit ldr x30,[x16,TYPED_DATA]
2:
  ldr x0,[sp,8]
  ldr x30,[sp],32
  ret
.macro jit_array_value
  jit_ins sub x16,x0,x25
  orr w0,w0,w24,lsl 5
  str w0,[J],4
  jit_emit cmp x16,ArrayHole
  jit_ins b.EQ .
  bl Ljit_bcold
  jit_emit lsr x16,x16,32
  jit_emit cmp x16,(IntTag-Tag)>>32
  jit_emit b.NE .+12
  jit_ins scvtf d31,w0
  orr w0,w0,w24,lsl 5
  str w0,[J],4
  jit_ins fmov x0,d31
  orr w0,w0,w24
  str w0,[J],4
.endm
// An element of an array. Any other receiver, key or a hole leaves; the
// next code for this place then has the generic helper as its cold path.
// A value that arithmetic uses next is loaded as a float: a tagged value
// is a NaN there.
Ljit_op_GetKeyed:
  str x30,[sp,-64]!
  bl Ljit_nospec
  cbz w0,1f
  ldr x30,[sp],64
  b Ljit_getkeyed_cold
1:
  ldrsh x0,[BCP]
  jit_idx x0
  str x0,[sp,8]
  bl Ljit_greg
  str x0,[sp,16]
  bl Ljit_key_number
  str x0,[sp,24]
  ldurh w9,[BCP,-2]
  adr x10,Lop_length
  ldrb w10,[x10,x9]
  ldrh w9,[BCP,x10]
  sub w9,w9,OP_Add
  cmp w9,OP_TestGe-OP_Add
  b.HI 5f
  bl Ljit_allocf
  add w24,w0,32
  b 51f
5:
  bl Ljit_allocg
  mov w24,w0
51:
  ldp x0,x1,[sp,8]
  bl Ljit_array_check
  // The first read already decoded the receiver in x16. Reserve
  // registers for its length and storage only if it is read again.
  cbz w0,52f
  jit_emit ldr x30,[x16]
  jit_emit ldr x16,[x16,16]
  mov x0,30
  mov x1,16
  b 53f
52:
  ldp x0,x1,[sp,8]
  bl Ljit_array_data
53:
  stp x0,x1,[sp,32]
  ldr x0,[sp,24]
  ldr x1,[sp,32]
  bl Ljit_index_reg
  mov w3,w0
  and w1,w24,31
  ldr x2,[sp,40]
  tbz w24,5,6f
  mov w24,w1
  jit_rrr ldr d0,[x0,x0,lsl 3]
  jit_ins fcmp d0,d0
  orr w0,w0,w24,lsl 5
  orr w0,w0,w24,lsl 16
  str w0,[J],4
  // A packed integer carries a private tag that also looks like NaN.
  jit_emit b.VC .+28
  jit_ins fmov x16,d0
  orr w0,w0,w24,lsl 5
  str w0,[J],4
  jit_emit sub x17,x16,x25
  jit_emit lsr x17,x17,32
  jit_emit cmp x17,(IntTag-Tag)>>32
  jit_ins b.NE .
  bl Ljit_bcold
  jit_ins scvtf d0,w16
  orr w0,w0,w24
  str w0,[J],4
  bl Ljit_def_f
  b 9f
6:
  jit_rrr ldr x0,[x0,x0,lsl 3]
  jit_array_value
  mov w0,0
  bl Ljit_def_g
9:
  ldr x30,[sp],64
  ret
// Array elements with the generic helper as the cold path.
Ljit_getkeyed_cold:
  str x30,[sp,-48]!
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_greg
  str x0,[sp,8]
  ldrsh x0,[BCP]
  jit_idx x0
  ldr x1,[CTX,JIT_NREGS]
  bl Ljit_forin_site
  cbnz w0,Ljit_getkeyed_position
  bl Ljit_key_number
  str x0,[sp,16]
  bl Ljit_allocg
  mov w24,w0
  ldr x0,[sp,8]
  ldr x1,[sp,16]
  bl Ljit_element
  str J,[sp,32]
  jit_emit b.HS .
  jit_emit ldr x30,[x16]
  jit_emit cmp x17,x30
  jit_ins b.HS .
  bl Ljit_bcold
  jit_emit ldr x30,[x16,16]
  mov w1,w24
  mov w2,0
  mov w3,0
  jit_rrr ldr x0,[x30,x17,lsl 3]
  jit_array_value
  str J,[sp,40]
  jit_emit b .
  ldr x0,[sp,32]
  bl Ljit_patch
  jit_emit eor x16,x16,x26
  mov w1,30
  adr x2,Linterp_element_at
  bl Ljit_imm
  jit_emit blr x30
  jit_ins b.HS .
  bl Ljit_bcold
  mov w1,w24
  mov w2,0
  mov w3,16
  jit_rrr mov x0,x0
  ldr x0,[sp,40]
  bl Ljit_patch
// All misses went to Ljit_bcold and the result is in x24. [sp,8] = register of the
// receiver, [sp,16] = 64 + register of the key, or another number from Ljit_key_number.
Ljit_keyed_runtime:
  bl Ljit_here
  str x0,[sp,24]
  bl Ljit_cold_begin
  ldr w1,[sp,16]
  sub w1,w1,64
  cmp w1,16
  b.HS 1f
  mov w3,w1
  mov w2,0
  mov w1,17
  jit_rrr mov x0,x0
  ldr w3,[sp,8]
  mov w2,0
  mov w1,16
  jit_rrr mov x0,x0
  jit_emit ldr x30,[x22,RT_KEY]
  jit_emit blr x30
  str J,[sp,32]
  jit_emit b.NE .
  jit_emit and x23,x23,-8
  jit_ins ldr x0,[x16,x23]
  orr w0,w0,w24
  str w0,[J],4
  bl Ljit_here
  ldr x1,[sp,24]
  bl Ljit_fix
  jit_emit b .
  ldr x0,[sp,32]
  bl Ljit_patch
1:
  bl Ljit_save
  ldrsh x0,[BCP]
  jit_idx x0
  mov w1,1
  bl Ljit_argslot
  ldr x0,[CTX,JIT_NREGS]
  mov w1,0
  bl Ljit_argslot
  mov w1,16
  adr x2,Lkeyed_get
  bl Ljit_imm
  jit_emit blr x16
  bl Ljit_restore
  mov w1,w24
  mov w2,0
  mov w3,16
  jit_rrr mov x0,x0
  bl Ljit_here
  ldr x1,[sp,24]
  bl Ljit_fix
  mov w0,0x14000000
  str w0,[J],4
  bl Ljit_cold_end
  jit_epoch
  mov w0,0
  bl Ljit_def_g
  ldr x30,[sp],48
  ret
// The field at the position of a for-in loop
Ljit_getkeyed_position:
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  str x0,[sp,16]
  bl Ljit_allocg
  mov w24,w0
  bl Ljit_next_stub
  ldp x0,x1,[sp,8]
  bl Ljit_forin_key
  jit_ins b.NE .
  bl Ljit_bcold
  jit_emit ldr x23,[x30]
  jit_emit add x16,x16,OBJ_HEADER
  jit_emit tbz x17,49,.+8
  jit_emit ldr x16,[x16]
  jit_emit and x17,x17,0xffffffffffff
  jit_emit sub x23,x23,x17
  jit_emit sub x23,x23,16
  // The keys of larger layouts are elsewhere.
  jit_emit cmp x23,MAX_SHAPE_FIELDS*8
  jit_ins b.HS .
  bl Ljit_bcold
  jit_ins ldr x0,[x16,x23]
  orr w0,w0,w24
  str w0,[J],4
  ldr x0,[sp,16]
  add x0,x0,64
  str x0,[sp,16]
  b Ljit_keyed_runtime
// A unit of a string. Another key, receiver or character calls the runtime.
Ljit_op_GetText:
  str x30,[sp,-48]!
  bl Ljit_nospec
  cbz w0,1f
  ldr x30,[sp],48
  b Ljit_op_GetKeyed
1:
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_greg
  str x0,[sp,8]
  bl Ljit_key_number
  str x0,[sp,16]
  bl Ljit_allocg
  mov w24,w0
  bl Ljit_next_stub
  ldr w1,[sp,16]
  bl Ljit_element_index
  ldr w3,[sp,8]
  mov w1,16
  mov w2,0
  jit_rrr mov x0,x0
  jit_chars x21,x23,w23,x30
  bl Ljit_base
  jit_ins b.HS .
  bl Ljit_bcold
  jit_emit cmp w16,256
  jit_ins b.HS .
  bl Ljit_bcold
  bl Ljit_byte_string
  b Ljit_keyed_runtime
// The key in the accumulator, or in slot w0 for Ljit_key_slot. Returns a
// float register, 64 + a tagged register, 128 + an integer register,
// or a nonnegative int32 constant with bit 31 set.
Ljit_key_number:
  ldr x0,[CTX,JIT_NREGS]
Ljit_key_slot:
  stp x30,x0,[sp,-16]!
  bl Ljit_xsrc
  tbnz w0,31,0f
  tbz x0,62,2f
  orr w0,w0,0x80000000
  ldr x30,[sp],16
  ret
2:
  add w0,w0,128
  ldr x30,[sp],16
  ret
0:
  ldr x0,[sp,8]
  bl Ljit_isnum
  cbz w0,1f
  ldr x0,[sp,8]
  bl Ljit_freg
  ldr x30,[sp],16
  ret
1:
  ldr x0,[sp,8]
  bl Ljit_greg
  add w0,w0,64
  ldr x30,[sp],16
  ret
// A tagged non-number is a NaN. The unsigned bound rejects negatives.
Ljit_index_value:
  mov w2,w1
  cmp w1,64
  b.LO 1f
  jit_ins fmov d30,x0
  sub w2,w1,64
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  mov w2,30
1:
  mov w4,17
  jit_exact_int w4,0
  ret

// Leave an exact nonnegative key in w17. A miss goes to Ljit_bcold.
// 128 + a general register is an int32: any negative one fails the bound.
// In: w1 = key from Ljit_key_number
Ljit_element_index:
  str x30,[sp,-16]!
  sub w2,w1,128
  cmp w2,16
  b.HS 1f
  jit_ins mov w17,w0
  orr w0,w0,w2,lsl 16
  str w0,[J],4
  b 3f
1:
  tbz w1,31,2f
  and w2,w1,0x7fffffff
  mov w1,17
  bl Ljit_imm
  b 3f
2:
  bl Ljit_index_value
  jit_ins b.NE .
  bl Ljit_bcold
3:
  ldr x30,[sp],16
  ret
// The same with an array. LO at run time means that x16 is a local array.
// In: w0 = receiver, w1 = key
Ljit_element:
  stp x30,x1,[sp,-32]!
  str x0,[sp,24]
  bl Ljit_next_stub
  ldr w1,[sp,8]
  bl Ljit_element_index
  ldr x2,[sp,24]
  mov w1,0
  mov w3,0
  jit_rrr eor x16,x0,x26
  jit_emit sub x30,x16,x22
  jit_emit cmp x30,x24
  ldr x30,[sp],32
  ret

// Compare flat strings in place. Other operands leave the code.

// Decode a one-character ASCII string literal.
// In:  w0 = node
// Out: w1 = its code, or 0 for any other value
// Clobbers: x2, x3 and flags
Lopt_literal_char:
  opt_node x2,x0
  ldrb w3,[x2,NODE_OP]
  mov w1,0
  cmp w3,SSAOP_CONST
  b.NE 1f
  ldr x2,[x2,NODE_IMM]
  mov x3,StrTag
  eor x2,x2,x3
  lsr x3,x2,47
  cbnz x3,1f
  ldrb w3,[x2]
  cbz w3,1f
  tbnz w3,7,1f
  ldrb w2,[x2,1]
  cmp w2,0
  csel w1,w3,wzr,EQ
1:
  ret

// Strict equality with a one-character literal. A string node has more.
// In: w9 = other operand, w10 = character
Lopt_emit_same_char:
  str w10,[sp,-16]!
  mov w0,w9
  mov w1,12
  bl Lopt_box
  mov w2,w0
  mov w1,16
  mov w3,17
  opt_emit mov x17,StrTag
  opt_rrr eor x0,x0,x0
  opt_emit tst x16,0xffff800000000000
  opt_emit b.NE .+12
  opt_emit ldrh w17,[x16]
  ldr w10,[sp],16
  opt_ins cmp w17,0
  orr w0,w0,w10,lsl 10
  str w0,[J],4
  ldr w1,[STA,NODE_IMM]
  and w1,w1,1
  b Lopt_compare_boolean

// Conditions of < > <= >= after an unsigned comparison, then those with the
// operands exchanged.
Lopt_order_conditions:
  .byte 3,8,9,2, 8,3,2,9

// Order two strings by their UTF-16 units. In WTF-8 the bytes have the same
// order except for an encoded NUL and two characters from U+D800 up.
Lopt_emit_order:
  ldr w0,[STA,NODE_SNAP]
  mov w1,EXIT_COUNTED+1
  bl Lopt_exit
  ldp w9,w0,[STA,NODE_A]
  mov w11,0
  bl Lopt_literal_char
  cbnz w1,1f
  mov w0,w9
  ldr w9,[STA,NODE_B]
  mov w11,4
  bl Lopt_literal_char
  cbz w1,3f
1:
  // One character needs the first two bytes of the other string.
  ldr w2,[STA,NODE_IMM]
  ubfx w2,w2,ORDER_OP_SHIFT,2
  add w2,w2,w11
  stp w1,w2,[sp,-16]!
  mov w0,w9
  mov w1,12
  bl Lopt_box
  mov w2,w0
  mov w1,16
  mov w3,17
  opt_emit mov x17,StrTag
  opt_rrr eor x0,x0,x0
  opt_emit tst x16,0xffff000000000000
  opt_guard NE
  // Only a rope without text leaves.
  opt_emit tbz x16,47,.+20
  opt_emit and x16,x16,0x7fffffffffff
  opt_emit ldr x16,[x16,STR_DATA]
  opt_emit cmp x16,0
  opt_guard EQ
  opt_emit ldrh w17,[x16]
  opt_emit rev16 w17,w17
  opt_emit lsr w15,w17,8
  opt_emit cmp w15,192
  opt_guard EQ
  ldr w1,[sp]
  opt_ins movz w15,0
  orr w0,w0,w1,lsl 13
  str w0,[J],4
  opt_emit cmp w17,w15
  ldr w2,[sp,4]
  add sp,sp,16
Lopt_emit_order_result:
  adr x1,Lopt_order_conditions
  ldrb w1,[x1,x2]
  b Lopt_compare_boolean
3:
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_box
  mov w10,w0
  ldr w0,[STA,NODE_B]
  mov w1,13
  bl Lopt_box
  mov w11,w0
  opt_emit mov x17,StrTag
  mov w1,16
  mov w2,w10
  mov w3,17
  opt_rrr eor x0,x0,x0
  mov w1,17
  mov w2,w11
  opt_rrr eor x0,x0,x0
  opt_emit orr x14,x16,x17
  opt_emit tst x14,0xffff800000000000
  opt_guard NE
  output_begin
1:
    ldrb w14,[x16]
    ldrb w15,[x17]
    cmp w14,w15
    b.NE 3f
    cbz w14,5f
    // Skip equal words within a page.
2:
    orr x14,x16,x17
    and x14,x14,4095
    cmp x14,4088
    b.HI 21f
    ldr x12,[x16]
    ldr x13,[x17]
    mov x14,0x0101010101010101
    sub x14,x12,x14
    bic x14,x14,x12
    tst x14,0x8080808080808080
    ccmp x12,x13,0,EQ
    b.NE 21f
    add x16,x16,8
    add x17,x17,8
    b 2b
21:
    // At most eight bytes up to a difference, or one at a page's end.
    ldrb w14,[x16],1
    ldrb w15,[x17],1
    cmp w14,w15
    b.NE 3f
    cbz w14,5f
    orr x12,x16,x17
    tst x12,7
    b.NE 21b
    b 2b
3:
    orr w12,w14,w15
    cmp w12,192
    b.LO 4f
    cmp w14,192
    b.EQ 6f
    cmp w15,192
    b.EQ 6f
    cmp w14,w15
    csel w12,w14,w15,LO
    cmp w12,237
    b.HS 6f
4:
    cmp w14,w15
5:
    b .+8
6:
  output_end
  opt_ins b .
  bl Ljit_bcold
  ldr w2,[STA,NODE_IMM]
  ubfx w2,w2,ORDER_OP_SHIFT,2
  b Lopt_emit_order_result

// Emit a read or an overwrite of an index in the slots of an object. Other
// receivers, holes and new indexes fall through to the code that follows.
// In:  w0 = opcode of an access, STA = node
// Out: x0 = branch to patch to the end of the access, 0 if nothing was emitted
// Clobbers: x1-x7, d0 and flags
#define SLOT_MISSES 4
#define SLOT_FRAME  64
.macro slot_miss number,op:vararg
  str J,[sp,16+\number*8]
  opt_emit \op
.endm
Lopt_slot_access:
  mov w1,NODE_A
  mov w2,NODE_C
  cmp w0,OP_GetKeyed
  csel w1,w2,w1,EQ
  mov w2,OP_SetKeyed
  ccmp w0,w2,4,NE
  mov x2,0
  b.NE 9f
  ldr w1,[STA,x1]
  cbz w1,9f
  opt_node x3,x1
  ldrb w3,[x3,NODE_REP]
  cmp w3,REP_INT
  b.NE 9f
  stp x30,x0,[sp,-SLOT_FRAME]!
  str x1,[sp,48]
  cmp w0,OP_SetKeyed
  b.NE 1f
  ldr w0,[STA,NODE_C]
  mov w1,14
  bl Lopt_box
  str x0,[sp,56]
1:
  ldr w0,[STA,NODE_B]
  mov w1,13
  bl Lopt_box
  mov w2,w0
  mov w1,16
  bl Lopt_decode_object
  opt_emit sub x17,x16,x22
  opt_emit lsr x17,x17,24
  opt_emit cmp x17,SCRIPT_BYTES>>24
  slot_miss 0,b.HS .
  opt_emit ldr x16,[x16,NONEXT]
  slot_miss 1,tbz x16,SLOTS_BIT,.
  opt_emit and x16,x16,0xfffffffffff8
  ldr x0,[sp,48]
  mov w1,17
  bl Lopt_src
  cmp w1,REP_INT
  b.NE Lopt_fail
  mov w2,w0
  mov w1,17
  mov w3,0
  opt_rrr sxtw x0,w0
  opt_emit ldr x15,[x16,SLOTS_BASE]
  opt_emit sub x17,x17,x15
  opt_emit ldr x15,[x16,ARR_LENGTH]
  opt_emit cmp x17,x15
  slot_miss 2,b.HS .
  opt_emit ldr x15,[x16,ARR_ELEMENTS]
  ldr x0,[sp,8]
  cmp w0,OP_SetKeyed
  b.EQ 2f
  opt_emit ldr x23,[x15,x17,lsl 3]
  opt_emit sub x16,x23,x25
  opt_emit cmp x16,ArrayHole
  slot_miss 3,b.EQ .
  b 3f
2:
  opt_emit ldr x16,[x15,x17,lsl 3]
  opt_emit sub x16,x16,x25
  opt_emit cmp x16,ArrayHole
  slot_miss 3,b.EQ .
  ldr x1,[sp,56]
  opt_ins str x0,[x15,x17,lsl 3]
  orr w0,w0,w1
  bl Ljit_heap_store
3:
  str J,[sp,56]
  opt_emit b .
  mov x5,SLOT_MISSES-1
4:
  add x0,sp,16
  ldr x0,[x0,x5,lsl 3]
  bl Ljit_patch
  subs x5,x5,1
  b.PL 4b
  ldr x2,[sp,56]
  ldr x30,[sp],SLOT_FRAME
9:
  mov x0,x2
  ret

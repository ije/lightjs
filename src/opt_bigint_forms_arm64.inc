// Find the BigInts that fit in a register. The table at OPT_BIGINTS has a
// record for each node.
#define BIG_CLASS   0  // which values it can have
#define BIG_USES    1  // BIG_EXACT and BIG_BOX
#define BIG_FORM    2
#define BIG_PROVEN  3  // set if it is a BigInt whenever the code goes on
// A class is a number of bits, at most 64, and BIG_SIGNED for two's complement.
#define BIG_SIGNED  0x80
#define BIG_ANY     0xff
#define BIG_INT64   (BIG_SIGNED|64)
// Without a use, only the low 64 bits of a value matter.
#define BIG_EXACT   1  // a use needs the whole value
#define BIG_BOX     2  // a use needs a tagged value
// Forms of a node
#define BIG_ROUTINE 0  // the operands and the result are tagged
#define BIG_WORD    1  // it computes with words
#define BIG_CELL    2  // the same, and it makes a cell of the result

// Set EQ if the node REG is an operator on BigInts, and IMM to its immediate.
// Clobbers: OP
.macro big_operator reg,op,imm
  ldrb \op,[\reg,NODE_OP]
  ldr \imm,[\reg,NODE_IMM]
  cmp \op,SSAOP_LOOKUP
  b.NE 981f
  mvn \op,\imm
  tst \op,LOOKUP_BIGINT
981:
.endm

// TOKEN of an operator, or 0 for a conversion
.macro big_token token,imm
  and \token,\imm,LOOKUP_TOKEN
  tst \imm,LOOKUP_OPERATOR
  csel \token,\token,wzr,NE
.endm

// Set EQ if the operator with the immediate IMM needs all bits of its operands.
.macro big_exact_operands imm,token,tmp
  big_token \token,\imm
  sub \tmp,\token,Equal
  cmp \tmp,MoreEq-Equal
  mov \tmp,37
  ccmp \token,\tmp,4,HI
  .irp exact,47,60,62,RightShift,ToNumber
    mov \tmp,\exact
    ccmp \token,\tmp,4,NE
  .endr
.endm

Lopt_bigint_forms:
  ldr x0,[CTX,OPT_BIGINTS]
  cbz x0,Lword_end
  lsl x0,x28,2
  add x0,x0,4
  bl Ljit_alloc
  mov x19,x0
  str x19,[CTX,OPT_BIGINTS]
  bl Lword_checked_stores
  bl Lword_choose_forms
  bl Lword_join_products
  cbz w23,2f
1:
  bl Lword_choose_forms
  bl Lword_split_products
  cbnz w23,1b

2:
  // An operator or a store that cannot fail has no exit.
  mov x8,1
2:
  opt_node x9,x8
  bl Lword_safe_store
  b.EQ 21f
  big_operator x9,w0,w10
  b.NE 3f
  bl Lword_can_exit
  b.NE 3f
21:
  str wzr,[x9,NODE_SNAP]
3:
  bl Lword_drop_product
  add x8,x8,1
  cmp x8,x28
  b.LS 2b
  b Lword_end

// Fill the table at x19.
// Clobbers: x0-x17, w23, w24 and flags
Lword_choose_forms:
  str x30,[sp,-16]!
  mov x8,1
1:
  opt_node x9,x8
  bl Lword_start
  str w0,[x19,x8,lsl 2]
  add x8,x8,1
  cmp x8,x28
  b.LS 1b
2:
  bl Lword_check_inputs
  bl Lword_classes
  bl Lword_uses
  bl Lword_choose
  cbnz w23,2b
  ldr x30,[sp],16
  ret

// In: x11 = node
// Out: EQ if it cannot run code of the script, write or join other paths
// Clobbers: x0, x1
Lword_is_pure:
  ldrb w0,[x11,NODE_OP]
  .irp op,0,SSAOP_CONST,SSAOP_BUILTIN,OP_TDZ,OP_LdaLate,OP_LdaGlobal,OP_LdaContext,OP_GetNamedOwn
    cmp w0,\op
    b.EQ 1f
  .endr
  sub w1,w0,OP_Add
  cmp w1,OP_Shr-OP_Add
  b.HI 2f
  cmp x0,x0
1:
  ret
2:
  cmp w0,SSAOP_AT
  b.EQ 3f
  big_operator x11,w0,w1
  ret
3:
  ldr w0,[x11,NODE_C]
  cmp w0,0
  ret

// a * b % m needs the whole product, which does not fit in a register. Join
// the two nodes if nothing else uses it. The node of the product stays without
// NODE_OP until it is clear that the operands are words.
// Out: w23 = 1 after a change
// Clobbers: x0-x8, x10-x13 and flags
Lword_join_products:
  str x30,[sp,-16]!
  mov w23,0
  mov x8,1
1:
  opt_node x9,x8
  big_operator x9,w0,w10
  b.NE 3f
  mov w0,LOOKUP_BIGINT|LOOKUP_OPERATOR
  add w0,w0,37
  cmp w10,w0
  b.NE 3f
  add x0,x19,x8,lsl 2
  ldrb w0,[x0,BIG_FORM]
  cbnz w0,3f
  bl Lword_is_product
  b.NE 3f
  ldr w12,[x9,NODE_A]
  opt_node x13,x12
  // An exit starts again with the product.
  ldr w1,[x13,NODE_SNAP]
  mov x11,x13
2:
  add x11,x11,NODE_SIZE
  ldr w0,[x11,NODE_SNAP]
  cmp w0,0
  csel w0,w1,wzr,NE
  str w0,[x11,NODE_SNAP]
  cmp x11,x9
  b.LO 2b
  strb wzr,[x13,NODE_OP]
  ldp w0,w1,[x13,NODE_A]
  ldr w2,[x9,NODE_B]
  stp w0,w1,[x9,NODE_A]
  str w2,[x9,NODE_C]
  orr w10,w10,LOOKUP_PRODUCT
  // The base has the node of the product.
  stp w10,w12,[x9,NODE_IMM]
  mov w23,1
3:
  add x8,x8,1
  cmp x8,x28
  b.LS 1b
  ldr x30,[sp],16
  ret

// In: x9 = operator %, x8 = its id
// Out: EQ if its left operand is a product that nothing else needs, with pure
//      nodes in between
// Clobbers: x0-x5, x11-x13
Lword_is_product:
  str x30,[sp,-16]!
  ldr w12,[x9,NODE_A]
  opt_node x13,x12
  big_operator x13,w0,w1
  b.NE 9f
  mov w0,LOOKUP_BIGINT|LOOKUP_OPERATOR
  add w0,w0,42
  cmp w1,w0
  b.NE 9f
  ldr w0,[x13,NODE_SNAP]
  cbz w0,8f
  // The runtime throws for a divisor that is always 0.
  ldr w1,[x9,NODE_B]
  opt_node x1,x1
  ldrb w0,[x1,NODE_OP]
  cmp w0,SSAOP_CONST
  b.NE 11f
  ldr x3,[x1,NODE_IMM]
  bl Lword_value
  b.NE 9f
  cbz x4,8f
11:
  mov x11,x9
1:
  sub x11,x11,NODE_SIZE
  cmp x11,x13
  b.LS 2f
  bl Lword_is_pure
  b.NE 9f
  b 1b
2:
  // Look for another use.
  mov x5,1
3:
  opt_node x11,x5
  ldp w0,w1,[x11,NODE_A]
  ldr w2,[x11,NODE_C]
  cmp x11,x9
  csel w0,w0,wzr,NE
  cmp w0,w12
  ccmp w1,w12,4,NE
  ccmp w2,w12,4,NE
  b.EQ 8f
  ssa_interval x0,x27,x5
  ldr w0,[x0,INTERVAL_MOVE]
  cmp w0,w12
  b.EQ 8f
  // The exits in between change.
  cmp x5,x12
  ccmp x5,x8,2,HI
  b.LS 5f
  ldr w0,[x11,NODE_SNAP]
  cbz w0,5f
  add x0,CTX,x0
  ldr w1,[x0,SNAP_COUNT]
4:
  cbz w1,5f
  ldp w2,w3,[x0,SNAP_ENTRIES]
  add x0,x0,8
  sub w1,w1,1
  tbnz w2,16,4b
  tbnz w2,17,41f
  cmp w3,w12
  b.EQ 8f
  b 4b
41:
  // The fields of a virtual object
  add x3,CTX,x3
  ldr x4,[x3,8]
  add x3,x3,32
42:
  cbz x4,4b
  sub x4,x4,1
  ldr w2,[x3],4
  cmp w2,w12
  b.NE 42b
  b 8f
5:
  add x5,x5,1
  cmp x5,x28
  b.LS 3b
  cmp x0,x0
  b 9f
8:
  cmp sp,0
9:
  ldr x30,[sp],16
  ret

// Undo this where the operands or the result are no words, and drop the
// products of the others.
// Out: w23 = 1 after a change, which can take words from other operators
// Clobbers: x0-x3, x8-x10, x12, x13 and flags
Lword_split_products:
  mov w23,0
  mov x8,1
1:
  opt_node x9,x8
  big_operator x9,w0,w10
  b.NE 3f
  tbz w10,LOOKUP_PRODUCT_BIT,3f
  ldr w12,[x9,NODE_BASE]
  cbz w12,3f
  add x0,x19,x8,lsl 2
  ldrb w0,[x0,BIG_FORM]
  cbnz w0,3f
  opt_node x13,x12
  mov w0,SSAOP_LOOKUP
  strb w0,[x13,NODE_OP]
  ldr w0,[x9,NODE_C]
  stp w12,w0,[x9,NODE_A]
  str wzr,[x9,NODE_C]
  bic w10,w10,LOOKUP_PRODUCT
  str x10,[x9,NODE_IMM]
  mov w23,1
3:
  add x8,x8,1
  cmp x8,x28
  b.LS 1b
  ret

// Mark a store into an array of words with NODE_CHECKED if an earlier access to
// the same element has checked all but the value. That access also has to look
// for an immutable buffer, which NODE_WRITTEN tells it.
// Clobbers: x0-x8, x11 and flags
Lword_checked_stores:
  str x30,[sp,-16]!
  mov x8,1
1:
  opt_node x9,x8
  bl Lword_is_store
  b.NE 5f
  mov x11,x9
2:
  sub x11,x11,NODE_SIZE
  cmp x11,x26
  b.LS 5f
  ldrb w0,[x11,NODE_OP]
  cmp w0,SSAOP_AT
  b.EQ 4f
  // Nothing in between can detach or resize the buffer, or join other paths.
  bl Lword_is_pure
  b.EQ 2b
  b 5f
4:
  ldp w0,w1,[x11,NODE_A]
  ldp w2,w3,[x9,NODE_A]
  cmp w0,w2
  ccmp w1,w3,0,EQ
  ldr x0,[x11,NODE_IMM]
  ldr x1,[x9,NODE_IMM]
  ccmp x0,x1,0,EQ
  b.NE 2b
  ldrb w0,[x11,NODE_FLAGS]
  orr w0,w0,NODE_WRITTEN
  strb w0,[x11,NODE_FLAGS]
  opt_mark x8,NODE_CHECKED
5:
  add x8,x8,1
  cmp x8,x28
  b.LS 1b
  ldr x30,[sp],16
  ret

// Drop the node of a product that is part of the node x9 now.
// Clobbers: x0-x7
Lword_drop_product:
  big_operator x9,w0,w1
  b.NE 1f
  tbz w1,LOOKUP_PRODUCT_BIT,1f
  ldr w0,[x9,NODE_BASE]
  str wzr,[x9,NODE_BASE]
  opt_node x1,x0
  ssa_drop x1
1:
  ret

// In: x9 = node
// Out: EQ for a store into an array of words
// Clobbers: x0, x1
Lword_is_store:
  ldrb w0,[x9,NODE_OP]
  cmp w0,SSAOP_AT
  b.NE 1f
  ldr w0,[x9,NODE_IMM]
  opt_word_kind w0,w0
  b.HI 1f
  ldr w0,[x9,NODE_C]
  cmp w0,0
  cset w0,EQ
  cmp w0,0
1:
  ret

// In: x9 = node
// Out: EQ if it is such a store with NODE_CHECKED and the value is a BigInt
// Clobbers: x0, x1
Lword_safe_store:
  str x30,[sp,-16]!
  bl Lword_is_store
  ldr x30,[sp],16
  b.NE 1f
  ldr w0,[x9,NODE_C]
  add x0,x19,x0,lsl 2
  ldrb w0,[x0,BIG_PROVEN]
  ldrb w1,[x9,NODE_FLAGS]
  and w0,w0,w1,lsr 6
  cmp w0,1
1:
  ret

// In: x9 = node
// Out: w0 = its first record
// Clobbers: x1-x6, x10, x11 and flags
Lword_start:
  mov x11,x30
  ldrb w1,[x9,NODE_OP]
  ldrb w2,[x9,NODE_FLAGS]
  ldr x3,[x9,NODE_IMM]
  mov w0,BIG_ANY
  cmp w1,SSAOP_CONST
  b.EQ 1f
  cmp w1,SSAOP_LOOKUP
  b.EQ 3f
  tbnz w2,2,9f
  cmp w1,SSAOP_AT
  b.EQ 12f
  cmp w1,OP_LdaContext
  ccmp w1,OP_LdaGlobal,4,NE
  b.EQ 7f
  ldr w4,[x9,NODE_A]
  cbnz w4,9f
  cmp w1,SSAOP_SELECT
  csel w0,wzr,w0,EQ
  b.EQ 8f
  cmp w1,SSAOP_SLOT
  b.NE 9f
  tbz w2,0,9f
  // The current value of a variable tells which values to expect. A function
  // checks its arguments until a check has failed, which blames its start.
  ldr x1,[CTX,OPT_LOOP]
  cbnz x1,13f
  ldr x1,[CTX,JIT_DESC]
  mov x2,0
  mov w3,0
  bl Ljit_marked_at
  mov w1,w0
  mov w0,BIG_ANY
  cbnz w1,9f
  ldrb w2,[x9,NODE_FLAGS]
  ldr x3,[x9,NODE_IMM]
13:
  and w10,w2,NODE_PHI
  ldr x1,[CTX,JIT_NREGS]
  cmp x3,x1
  b.HS 9f
  ldr x2,[CTX,JIT_SP]
  ldr x2,[x2,8]
  mvn x3,x3
  ldr x3,[x2,x3,lsl 3]
5:
  bl Lword_value
  b.NE 9f
  cmp w0,BIG_ANY
  b.EQ 9f
  // A small one can become any word with the sign of the results if the
  // loop changes it.
  cmp w10,0
  mov w1,63
  csel w1,w1,wzr,EQ
  tbz w0,7,11f
  mov w1,BIG_INT64
11:
  cmp w0,64
  csel w0,w0,w1,EQ
  b 8f
1:
  bl Lword_value
  b.NE 9f
  orr w0,w0,1<<(BIG_PROVEN*8)
9:
  ret x11
12:
  // A signed or an unsigned word
  opt_word_kind w3,w1
  b.HI 9b
  ldr w2,[x9,NODE_C]
  cbnz w2,9b
  mov w0,64
  cmp w1,0
  mov w1,BIG_INT64
  csel w0,w1,w0,EQ
  b 8f
7:
  // A binding leaves for another value, but not twice.
  ldr x1,[CTX,OPT_BLAME]
  ldr w2,[x1,x8,lsl 2]
  ldr x1,[CTX,JIT_DESC]
  mov w3,0
  bl Ljit_marked_at
  mov w1,w0
  mov w0,BIG_ANY
  cbnz w1,9b
  stp x8,x9,[sp,-32]!
  str x11,[sp,16]
  mov w0,w8
  bl Lopt_value_now
  mov x3,x0
  ldr x11,[sp,16]
  ldp x8,x9,[sp],32
  mov w10,0
  mov w0,BIG_ANY
  b 5b
3:
  tbz w3,16,9b
  mov w10,w3
  // The result of any but Number() is no number. A use as one always leaves.
  and w1,w2,NODE_NUM
  mov w0,LOOKUP_BIGINT|LOOKUP_OPERATOR
  add w0,w0,ToNumber
  cmp w10,w0
  csel w6,w1,wzr,NE
  bl Lword_has_words
  ccmp w6,0,0,EQ
  cset w0,EQ
  lsl w0,w0,BIG_FORM*8
  orr w0,w0,BIG_ANY
  tbz w10,17,81f
  and w1,w10,LOOKUP_TOKEN
  bigint_test w1,w2
  b.EQ 9b
81:
  bic w0,w0,BIG_ANY
  orr w0,w0,1<<(BIG_PROVEN*8)
  ret x11
8:
  orr w0,w0,BIG_WORD<<(BIG_FORM*8)
  orr w0,w0,1<<(BIG_PROVEN*8)
  ret x11

// In: x3 = tagged value
// Out: EQ for a BigInt with w0 = class, or NE
// Clobbers: x1-x5
Lword_value:
  quick_test x3,x2
  b.NE 2f
  and x3,x3,0x7fffffffffff
  ldp x1,x2,[x3]
  ldp x4,x5,[x3,16]
  mov w0,BIG_ANY
  cmp x1,16
  b.HI 1f
  orr x4,x4,x5,lsl 32
  sxtw x2,w2
  eor x5,x4,x2
  clz x5,x5
  mov w0,64
  subs w0,w0,w5
  cinc w0,w0,EQ
  cbz x2,1f
  // The sign takes a bit of its own.
  add w0,w0,1
  cmp w0,64
  orr w0,w0,BIG_SIGNED
  mov w1,BIG_ANY
  csel w0,w0,w1,LS
1:
  cmp x0,x0
2:
  ret

// In: w10 = immediate of the operator x9
// Out: EQ if there is code for words, as far as the constants tell
// Clobbers: x1-x5
Lword_has_words:
  tbnz w10,LOOKUP_PRODUCT_BIT,4f
  big_token w1,w10
  mov w2,LeftShift
  cmp w1,w2
  mov w2,RightShift
  ccmp w1,w2,4,NE
  b.EQ 1f
  cmp w1,37
  mov w2,47
  ccmp w1,w2,4,NE
  b.EQ 2f
  cmp x0,x0
  ret
1:
  ldr w1,[x9,NODE_B]
  opt_node x2,x1
  ldrb w2,[x2,NODE_OP]
  cmp w2,SSAOP_CONST
  b.EQ Lword_shift_count
  cmp x0,x0
  ret
2:
  // Zero has a guard unless the divisor is a constant above 0.
  ldr w1,[x9,NODE_B]
  opt_node x1,x1
  ldrb w2,[x1,NODE_OP]
  cmp w2,SSAOP_CONST
  b.NE 4f
  ldr x3,[x1,NODE_IMM]
  stp x0,x30,[sp,-16]!
  bl Lword_value
  mov w1,w0
  ldp x0,x30,[sp],16
  b.NE 3f
  tst w1,BIG_SIGNED
  b.NE 3f
  // Lword_value gives zero one bit.
  cmp x4,0
  cset w1,EQ
  cmp w1,0
3:
  ret
4:
  cmp x0,x0
  ret

// In: w1 = node
// Out: EQ if it is a constant that can shift, with x4 = its value
// Clobbers: x1-x3
#define BIG_MAX_SHIFT 1024
Lword_shift_count:
  opt_node x1,x1
  ldrb w2,[x1,NODE_OP]
  cmp w2,SSAOP_CONST
  b.NE 1f
  ldr x3,[x1,NODE_IMM]
  quick_test x3,x2
  b.NE 1f
  and x3,x3,0x7fffffffffff
  ldp x1,x2,[x3]
  cmp x1,8
  ccmp w2,0,0,LS
  b.NE 1f
  ldr x4,[x3,16]
  cmp x4,BIG_MAX_SHIFT
  cset w1,HI
  cmp w1,0
1:
  ret

// A loop variable or a merge is a BigInt if all its inputs are.
// Clobbers: x0-x3, x8, x9, w23 and flags
Lword_check_inputs:
  mov w23,0
  mov x8,1
1:
  opt_node x9,x8
  ldrb w0,[x9,NODE_OP]
  mov x2,x8
  cmp w0,SSAOP_SLOT
  b.NE 2f
  ldrb w0,[x9,NODE_FLAGS]
  tbz w0,1,4f
  ssa_interval x3,x27,x8
  ldr w3,[x3,INTERVAL_MOVE]
  b 3f
2:
  cmp w0,SSAOP_EDGE
  b.NE 4f
  ldp w2,w3,[x9,NODE_A]
3:
  cbz w2,4f
  add x0,x19,x2,lsl 2
  ldrb w1,[x0,BIG_PROVEN]
  cbz w1,4f
  add x1,x19,x3,lsl 2
  ldrb w1,[x1,BIG_PROVEN]
  cbnz w1,4f
  mov w1,BIG_ANY
  str w1,[x0]
  mov w23,1
4:
  add x8,x8,1
  cmp x8,x28
  b.LS 1b
  cbnz w23,Lword_check_inputs
  ret

// Widen the classes until they hold the results of all operators.
// Clobbers: x0-x17, w23, w24 and flags
Lword_classes:
  str x30,[sp,-16]!
Lword_widen:
  mov w23,0
  mov x8,1
1:
  opt_node x9,x8
  mov x12,x8
  big_operator x9,w0,w10
  b.EQ 3f
  ldrb w0,[x9,NODE_OP]
  cmp w0,SSAOP_EDGE
  b.EQ 2f
  cmp w0,SSAOP_SLOT
  b.NE 5f
  ldrb w0,[x9,NODE_FLAGS]
  tbz w0,1,5f
  ssa_interval x1,x27,x8
  ldr w1,[x1,INTERVAL_MOVE]
  b 21f
2:
  ldp w12,w1,[x9,NODE_A]
21:
  // These can become any value of the sign, so do not widen bit by bit.
  cbz w12,5f
  cbz w1,5f
  ldr w1,[x19,x1,lsl 2]
  uxtb w1,w1
  cbz w1,5f
  cmp w1,BIG_ANY
  b.EQ 4f
  and w1,w1,BIG_SIGNED
  orr w1,w1,64
  b 4f
3:
  add x0,x19,x8,lsl 2
  ldrb w0,[x0,BIG_PROVEN]
  cbz w0,5f
  bl Lword_operator_class
4:
  add x3,x19,x12,lsl 2
  ldrb w2,[x3,BIG_PROVEN]
  cbz w2,5f
  ldrb w2,[x3,BIG_CLASS]
  bl Lword_union
  cmp w1,w2
  b.EQ 5f
  strb w1,[x3,BIG_CLASS]
  mov w23,1
5:
  add x8,x8,1
  cmp x8,x28
  b.LS 1b
  cbnz w23,Lword_widen
  // A loop variable that depends only on itself is an unsigned word.
  mov x8,1
6:
  opt_node x9,x8
  ldrb w1,[x9,NODE_OP]
  ldr w0,[x19,x8,lsl 2]
  cmp w1,SSAOP_LOOKUP
  b.EQ 7f
  tst w0,0xff
  b.NE 7f
  orr w0,w0,64
  str w0,[x19,x8,lsl 2]
  mov w23,1
7:
  add x8,x8,1
  cmp x8,x28
  b.LS 6b
  cbnz w23,Lword_widen
  ldr x30,[sp],16
  ret

// In: w1, w2 = classes, 0 if not known yet
// Out: w1 = class of the values of both
// Clobbers: w0 and flags
Lword_union:
  cbz w2,2f
  cbz w1,3f
  mov w0,BIG_ANY
  cmp w1,w0
  ccmp w2,w0,4,NE
  csel w1,w1,w0,NE
  b.EQ 2f
  eor w0,w1,w2
  tbz w0,7,1f
  // An unsigned value has one more bit in the signed form.
  tst w1,BIG_SIGNED
  csel w0,w1,w2,NE
  csel w1,w2,w1,NE
  add w1,w1,BIG_SIGNED+1
  cmp w1,w0
  csel w1,w1,w0,HI
  cmp w1,BIG_INT64
  mov w0,BIG_ANY
  csel w1,w1,w0,LS
2:
  ret
1:
  cmp w1,w2
  csel w1,w1,w2,HI
  ret
3:
  mov w1,w2
  ret

// In: x9 = operator, w10 = its immediate
// Out: w1 = class of the result, 0 if not known yet
// Clobbers: x0, x2-x7 and flags
Lword_operator_class:
  ldp w5,w6,[x9,NODE_A]
  tbnz w10,LOOKUP_PRODUCT_BIT,Lword_product_modulo_class
  and w4,w10,LOOKUP_TOKEN
  tbnz w10,17,2f
  cbz w4,1f
  // asIntN and asUintN keep a value that fits.
  tst w10,QUICK_SIGNED
  mov w1,BIG_SIGNED
  csel w1,w1,wzr,NE
  orr w1,w1,w4
  ldr w2,[x19,x6,lsl 2]
  uxtb w2,w2
  cbz w2,12f
  and w3,w2,0x7f
  tbz w1,7,10f
  // An unsigned value needs one more bit for the sign.
  eor w0,w2,BIG_SIGNED
  add w3,w3,w0,lsr 7
  b 11f
10:
  // Only asIntN keeps a sign.
  tbnz w2,7,12f
11:
  cmp w3,w4
  csel w1,w2,w1,LS
12:
  ret
1:
  // BigInt() of a number has at most 64 bits, see Lword_from_double.
  opt_node x1,x6
  ldrb w1,[x1,NODE_OP]
  mov w2,BIG_SIGNED|32
  cmp w1,OP_Shr
  mov w3,32
  csel w2,w3,w2,EQ
  sub w1,w1,OP_BitOr
  cmp w1,OP_Shr-OP_BitOr
  mov w1,BIG_INT64
  csel w1,w2,w1,LS
  ret
2:
  ldr w2,[x19,x5,lsl 2]
  uxtb w2,w2
  ldr w3,[x19,x6,lsl 2]
  uxtb w3,w3
  cbz w3,Lword_unknown
  cbz w5,Lword_unary_class
  cbz w2,Lword_unknown
  mov w0,LeftShift
  cmp w4,w0
  b.EQ Lword_shift_class
  mov w0,RightShift
  cmp w4,w0
  b.EQ Lword_shift_class
  cmp w4,38
  b.EQ Lword_and_class
  mov w0,BIG_ANY
  cmp w2,w0
  ccmp w3,w0,4,NE
  b.EQ Lword_any
  cmp w4,37
  b.EQ Lword_modulo_class
  cmp w4,47
  b.EQ Lword_quotient_class
  cmp w4,42
  b.EQ Lword_product_class
  mov w1,w3
  cmp w4,45
  b.EQ 3f
  str x30,[sp,-16]!
  bl Lword_union
  ldr x30,[sp],16
  cmp w4,43
  b.EQ Lword_wider
  ret
3:
  // The operands can be constants, as in x >> 64n - 7n after inlining.
  opt_node x5,x5
  opt_node x6,x6
  ldrb w0,[x5,NODE_OP]
  ldrb w1,[x6,NODE_OP]
  cmp w0,SSAOP_CONST
  ccmp w1,w0,0,EQ
  b.NE 31f
  orr w0,w2,w3
  tbnz w0,7,31f
  ldr x0,[x5,NODE_IMM]
  ldr x1,[x6,NODE_IMM]
  and x0,x0,0x7fffffffffff
  and x1,x1,0x7fffffffffff
  ldp x5,x0,[x0,16]
  ldp x6,x1,[x1,16]
  orr x5,x5,x0,lsl 32
  orr x6,x6,x1,lsl 32
  cmp x5,x6
  b.HS Lword_left_class
31:
  orr w0,w2,w3
  tbnz w0,7,4f
  cmp w2,w3
  csel w1,w2,w3,HI
  orr w1,w1,BIG_SIGNED
  b Lword_wider
4:
  str x30,[sp,-16]!
  bl Lword_union
  ldr x30,[sp],16
  b Lword_wider

// In: w1 = class
// Out: w1 = class with one more bit
Lword_wider:
  and w0,w1,0x7f
  cmp w0,64
  mov w0,BIG_ANY
  csinc w1,w0,w1,HS
  ret
Lword_unknown:
  mov w1,0
  ret
Lword_any:
  mov w1,BIG_ANY
  ret
Lword_left_class:
  mov w1,w2
  ret

Lword_unary_class:
  mov w1,w3
  cmp w3,BIG_ANY
  b.EQ 2f
  mov w0,ToNumeric
  cmp w4,w0
  b.EQ 2f
  mov w0,Inc
  cmp w4,w0
  b.EQ Lword_wider
  mov w0,126
  cmp w4,w0
  b.NE 1f
  tbnz w3,7,2f
1:
  orr w1,w1,BIG_SIGNED
  b Lword_wider
2:
  ret

// A divisor below zero turns the sign.
Lword_quotient_class:
  tbz w3,7,Lword_left_class
  orr w1,w2,BIG_SIGNED
  b Lword_wider

// A mask without a sign limits the result.
Lword_and_class:
  tbnz w2,7,1f
  tbnz w3,7,Lword_left_class
  cmp w2,w3
  csel w1,w2,w3,LS
  ret
1:
  mov w1,w3
  tbz w3,7,2f
  cmp w2,w3
  csel w1,w2,w3,HI
2:
  ret

Lword_product_class:
  orr w0,w2,w3
  tbz w0,7,2f
  // An unsigned factor has one more bit in the signed form.
  eor w1,w2,BIG_SIGNED
  add w2,w2,w1,lsr 7
  eor w1,w3,BIG_SIGNED
  add w3,w3,w1,lsr 7
2:
  and w2,w2,0x7f
  and w3,w3,0x7f
  add w1,w2,w3
  cmp w1,64
  b.HI Lword_any
  and w0,w0,BIG_SIGNED
  orr w1,w1,w0
  ret

// A remainder has the sign of the product and is below the divisor.
Lword_product_modulo_class:
  ldr w4,[x9,NODE_C]
  ldr w2,[x19,x5,lsl 2]
  uxtb w2,w2
  ldr w3,[x19,x6,lsl 2]
  uxtb w3,w3
  ldr w1,[x19,x4,lsl 2]
  uxtb w1,w1
  cmp w2,0
  ccmp w3,0,4,NE
  ccmp w1,0,4,NE
  b.EQ Lword_unknown
  mov w0,BIG_ANY
  cmp w2,w0
  ccmp w3,w0,4,NE
  ccmp w1,w0,4,NE
  b.EQ Lword_any
  orr w2,w2,w3
  and w2,w2,BIG_SIGNED
  // The size of a signed divisor has one bit less.
  and w3,w1,0x7f
  sub w3,w3,w1,lsr 7
  cmp w3,1
  csinc w3,w3,wzr,HS
  orr w1,w2,w3
  tbnz w2,7,Lword_wider
  ret

Lword_modulo_class:
  tbnz w2,7,Lword_left_class
  cmp w2,w3
  csel w1,w2,w3,LS
  ret

Lword_shift_class:
  cmp w2,BIG_ANY
  b.EQ Lword_any
  mov w7,w2
  mov w5,w4
  mov w1,w6
  mov x6,x30
  bl Lword_shift_count
  mov x30,x6
  b.NE 3f
  and w2,w7,0x7f
  mov w0,LeftShift
  cmp w5,w0
  b.EQ 1f
  subs w2,w2,w4
  csinc w2,w2,wzr,GT
  b 2f
1:
  add w2,w2,w4
  cmp w2,64
  b.HI Lword_any
2:
  and w1,w7,BIG_SIGNED
  orr w1,w1,w2
  ret
3:
  // Any number of bits
  mov w0,LeftShift
  cmp w5,w0
  mov w0,BIG_ANY
  csel w1,w0,w7,EQ
  ret

// In: x9 = shift, w10 = its immediate
// Out: EQ if the number of bits may be out of range, which needs a guard
// Clobbers: x1, x2
Lword_shift_guard:
  ldr w1,[x9,NODE_B]
  opt_node x2,x1
  ldrb w2,[x2,NODE_OP]
  cmp w2,SSAOP_CONST
  cset w2,NE
  cbz w2,1f
  ldr w1,[x19,x1,lsl 2]
  uxtb w1,w1
  // To the right, only a negative number is out of range.
  mov w2,64
  tbnz w10,0,2f
  mov w2,10
2:
  cmp w1,w2
  cset w2,HI
1:
  cmp w2,1
  ret

// Find how the operators use their operands.
// Clobbers: x0-x14 and flags
Lword_uses:
  mov x14,x30
  mov x8,1
1:
  add x0,x19,x8,lsl 2
  strb wzr,[x0,BIG_USES]
  add x8,x8,1
  cmp x8,x28
  b.LS 1b
  mov x8,1
Lword_use_node:
  opt_node x9,x8
  ldrb w7,[x9,NODE_OP]
  cbz w7,Lword_use_next
  add x12,x19,x8,lsl 2
  ldp w5,w6,[x9,NODE_A]
  big_operator x9,w0,w10
  b.EQ 3f
  cmp w7,SSAOP_EDGE
  b.EQ 2f
  cmp w7,SSAOP_SLOT
  b.EQ 1f
  cmp w7,OP_TDZ
  b.EQ 8f
  cmp w7,SSAOP_AT
  b.EQ 9f
  cmp w7,SSAOP_COND
  mov w0,OP_Return
  ccmp w7,w0,4,NE
  mov w2,BIG_EXACT
  mov w0,BIG_BOX
  csel w2,w2,w0,EQ
  bl Lword_mark
  mov w5,w6
  ldr w6,[x9,NODE_C]
  bl Lword_mark_boxes
  b Lword_use_exit
8:
  // The check of a word excludes a binding without a value.
  ldr x0,[x9,NODE_IMM]
  cbnz x0,81f
  add x0,x19,x5,lsl 2
  ldrb w0,[x0,BIG_FORM]
  cbnz w0,Lword_use_next
81:
  mov w6,0
  bl Lword_mark_boxes
  b Lword_use_exit
9:
  // A store into an array of words takes the low 64 bits.
  ldr w0,[x9,NODE_IMM]
  opt_word_kind w0,w0
  ldr w13,[x9,NODE_C]
  csel w13,wzr,w13,LS
  bl Lword_mark_boxes
  mov w5,w13
  mov w6,0
  bl Lword_mark_boxes
  bl Lword_safe_store
  b.EQ Lword_use_next
  b Lword_use_exit
1:
  ldrb w0,[x9,NODE_FLAGS]
  tbz w0,1,Lword_use_next
  ssa_interval x0,x27,x8
  ldr w5,[x0,INTERVAL_MOVE]
  b 21f
2:
  cbz w5,Lword_use_next
  add x12,x19,x5,lsl 2
  mov w5,w6
21:
  // A register of this form takes a word or a tagged value.
  ldrb w0,[x12,BIG_FORM]
  cmp w0,0
  mov w2,BIG_EXACT
  cinc w2,w2,EQ
  bl Lword_mark
  b Lword_use_exit
3:
  ldrb w0,[x12,BIG_FORM]
  cbnz w0,4f
  bl Lword_mark_boxes
  b 5f
4:
  mov w2,BIG_EXACT
  tbz w10,LOOKUP_PRODUCT_BIT,43f
  bl Lword_mark
  ldr w5,[x9,NODE_C]
  bl Lword_mark
  b 42f
43:
  big_exact_operands w10,w0,w1
  b.EQ 41f
  mov w1,LeftShift
  cmp w0,w1
  csel w6,w6,wzr,EQ
  b 42f
41:
  bl Lword_mark
42:
  mov w5,w6
  bl Lword_mark
5:
  bl Lword_can_exit
  b.EQ Lword_use_next
Lword_use_exit:
  ldr w5,[x9,NODE_SNAP]
  cbz w5,Lword_use_next
  add x4,CTX,x5
  mov w2,BIG_EXACT
  ldp w1,w3,[x4,SNAP_PC]
  // A handler must find the values even if a cell for one is out of memory.
  ldr x0,[CTX,JIT_TRY]
  cbz x0,6f
  add x0,x0,x1,lsl 1
  ldr w0,[x0]
  cbz w0,6f
  mov w2,BIG_BOX
6:
  cbz w3,Lword_use_next
  sub w3,w3,1
  ldp w0,w5,[x4,SNAP_ENTRIES]
  add x4,x4,8
  tst w0,0xffff0000
  b.NE 6b
  bl Lword_mark
  b 6b
Lword_use_next:
  add x8,x8,1
  cmp x8,x28
  b.LS Lword_use_node
  ret x14

// In: w5, w6 = nodes or 0
// Clobbers: x0-x2, w5
Lword_mark_boxes:
  mov w2,BIG_BOX
  add x0,x19,x6,lsl 2
  ldrb w1,[x0,BIG_USES]
  orr w1,w1,w2
  strb w1,[x0,BIG_USES]
// In: w5 = node or 0, w2 = use
// Clobbers: x0, x1
Lword_mark:
  add x0,x19,x5,lsl 2
  ldrb w1,[x0,BIG_USES]
  orr w1,w1,w2
  strb w1,[x0,BIG_USES]
  ret

// In: x8 = operator, x9 = its node, w10 = its immediate
// Out: EQ if it never leaves
// Clobbers: x0-x2
Lword_can_exit:
  add x0,x19,x8,lsl 2
  ldrb w0,[x0,BIG_FORM]
  cbz w0,2f
  ldp w1,w2,[x9,NODE_A]
  cmp w10,LOOKUP_BIGINT
  b.EQ 1f
  add x2,x19,x2,lsl 2
  ldrb w2,[x2,BIG_PROVEN]
  cbz w2,2f
  cbz w1,3f
  add x1,x19,x1,lsl 2
  ldrb w1,[x1,BIG_PROVEN]
  cbz w1,2f
  tbnz w10,LOOKUP_PRODUCT_BIT,4f
  big_token w0,w10
  cmp w0,37
  mov w2,47
  ccmp w0,w2,4,NE
  ldr w1,[x9,NODE_B]
  b.EQ 5f
  mov w2,LeftShift
  cmp w0,w2
  mov w2,RightShift
  ccmp w0,w2,4,NE
  b.NE 3f
  mov x0,x30
  bl Lword_shift_guard
  mov x30,x0
  cset w0,EQ
  cmp w0,0
  ret
1:
  opt_node x2,x2
  ldrb w2,[x2,NODE_OP]
  sub w2,w2,OP_BitOr
  cmp w2,OP_Shr-OP_BitOr
  cset w2,HI
  cmp w2,0
  ret
2:
  cmp sp,0
  ret
3:
  cmp x0,x0
  ret
4:
  ldr w1,[x9,NODE_C]
5:
  // A constant divisor of words is not 0.
  opt_node x1,x1
  ldrb w1,[x1,NODE_OP]
  cmp w1,SSAOP_CONST
  ret

// Give up the words whose class or uses do not allow them.
// Out: w23 = 1 after a change
// Clobbers: x0-x7, x10-x14 and flags
Lword_choose:
  mov x14,x30
  mov w23,0
  mov x8,1
Lword_choose_node:
  opt_node x9,x8
  add x12,x19,x8,lsl 2
  ldrb w11,[x12,BIG_FORM]
  cbz w11,Lword_choose_next
  ldrb w13,[x12,BIG_CLASS]
  ldrb w7,[x12,BIG_USES]
  big_operator x9,w0,w10
  b.EQ 2f
  tbnz w7,1,1f
  cmp w13,BIG_ANY
  b.NE Lword_choose_next
1:
  ldrb w0,[x9,NODE_OP]
  cmp w0,SSAOP_AT
  b.EQ 11f
  mov w23,1
  strb wzr,[x12,BIG_FORM]
  cmp w0,SSAOP_SELECT
  b.EQ Lword_choose_next
  // Nothing checks a tagged variable.
  mov w0,BIG_ANY
  str w0,[x12]
  b Lword_choose_next
11:
  // An element is always a word, so the load can make the cell.
  cmp w11,BIG_CELL
  b.NE 4f
  b Lword_choose_next
2:
  bl Lword_operands_fit
  b.NE Lword_choose_routine
  ldrb w0,[x12,BIG_PROVEN]
  cbz w0,Lword_choose_next
  cmp w13,BIG_ANY
  b.NE 3f
  cbz w7,Lword_choose_next
Lword_choose_routine:
  strb wzr,[x12,BIG_FORM]
  mov w23,1
  b Lword_choose_next
3:
  tbz w7,1,Lword_choose_next
  cmp w11,BIG_CELL
  b.EQ Lword_choose_next
  // The routine for asIntN and asUintN returns a cell that has the value.
  tst w10,LOOKUP_OPERATOR
  b.NE 4f
  tst w10,LOOKUP_TOKEN
  b.EQ 4f
  ldr w0,[x9,NODE_B]
  add x0,x19,x0,lsl 2
  ldrb w0,[x0,BIG_FORM]
  cmp w0,BIG_WORD
  b.NE Lword_choose_routine
4:
  mov w0,BIG_CELL
  strb w0,[x12,BIG_FORM]
  mov w23,1
Lword_choose_next:
  add x8,x8,1
  cmp x8,x28
  b.LS Lword_choose_node
  ret x14

// In: x9 = operator, w10 = its immediate
// Out: EQ if the operands are words whenever it needs all their bits
// Clobbers: x0-x6
Lword_operands_fit:
  ldp w5,w6,[x9,NODE_A]
  add x5,x19,x5,lsl 2
  add x6,x19,x6,lsl 2
  tbnz w10,LOOKUP_PRODUCT_BIT,8f
  cmp w10,LOOKUP_BIGINT
  b.EQ 4f
  big_exact_operands w10,w0,w1
  ldrb w1,[x6,BIG_CLASS]
  b.EQ 6f
  mov w2,LeftShift
  cmp w0,w2
  b.NE 3f
  b 7f
6:
  cmp w1,BIG_ANY
  b.EQ 5f
  ldr w2,[x9,NODE_A]
  cbz w2,3f
  ldrb w2,[x5,BIG_CLASS]
  cmp w2,BIG_ANY
  b.EQ 5f
  and w0,w10,LOOKUP_TOKEN
  mov w3,RightShift
  cmp w0,w3
  b.EQ 3f
  // Two signs need a signed form of both.
  eor w0,w1,w2
  tbz w0,7,3f
  cmp w1,64
  mov w0,64
  ccmp w2,w0,4,NE
  cset w0,EQ
  cmp w0,0
  ret
4:
  // BigInt() of a BigInt is rare.
  ldrb w0,[x6,BIG_PROVEN]
  cmp w0,0
  ret
3:
  cmp x0,x0
  ret
5:
  cmp sp,0
  ret
8:
  // The result is only of any size if an operand is.
  ldrb w1,[x5,BIG_CLASS]
  ldrb w2,[x6,BIG_CLASS]
  ldr w0,[x9,NODE_C]
  ldr w3,[x19,x0,lsl 2]
  uxtb w3,w3
  mov w0,BIG_ANY
  cmp w1,w0
  ccmp w2,w0,4,NE
  ccmp w3,w0,4,NE
  cset w0,EQ
  cmp w0,0
  ret
7:
  // Every constant that got here is small.
  mov w0,BIG_ANY
  cmp w1,w0
  b.NE 3b
  b 5b

Lword_end:

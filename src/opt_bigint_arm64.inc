// The immediate of a SSAOP_LOOKUP for BigInt(), or with bits and QUICK_SIGNED
// for BigInt.asIntN and BigInt.asUintN. With LOOKUP_OPERATOR it has the token
// of an operator on BigInts, whose left operand is NODE_A.
#define LOOKUP_BIGINT   0x10000
#define LOOKUP_OPERATOR 0x20000
#define LOOKUP_TOKEN    0xff
// The operator % of the product of NODE_A and NODE_B and the divisor NODE_C
#define LOOKUP_PRODUCT_BIT 18
#define LOOKUP_PRODUCT  (1<<LOOKUP_PRODUCT_BIT)

// An operator on BigInts is a pure node that leaves when an operand is no
// BigInt or too long. After such an exit, the runtime does the operator.

// In: w28 = opcode at BCP, x24 = accumulator node or 0
// Out: EQ if the operator should take BigInts
// Clobbers: x0-x17
Lopt_takes_bigint:
  str x30,[sp,-16]!
  cbz x24,8f
  opt_unary_operator w28,w0
  b.EQ 1f
  cmp w28,OP_Unary
  b.NE 2f
  ldrh w0,[BCP,2]
  cmp w0,126
  b.NE 9f
1:
  bl Lopt_spent
  cbnz w0,7f
  opt_node x1,x24
  bl Lopt_is_bigint
  b 9f
2:
  sub w0,w28,OP_AddAny
  cmp w0,OP_TestSneAny-OP_AddAny
  sub w0,w28,OP_BitOrAny
  ccmp w0,OP_SarAny-OP_BitOrAny,0,HI
  b.LS 21f
  cmp w28,OP_Mod
  b.NE 6f
21:
  // The graph has a better test for undefined, null and booleans.
  opt_node x1,x24
  sub w0,w28,OP_TestEqAny
  cmp w0,OP_TestSneAny-OP_TestEqAny
  b.HI 3f
  ldrb w0,[x1,NODE_OP]
  cmp w0,SSAOP_CONST
  b.NE 3f
  ldr x0,[x1,NODE_IMM]
  sub x0,x0,JS_TAG
  cmp x0,3
  b.LS 8f
3:
  bl Lopt_spent
  cbnz w0,7f
  opt_node x1,x24
  bl Lopt_is_bigint
  b.NE 9f
  bl Lopt_operand
  opt_node x1,x0
  bl Lopt_is_bigint
  b 9f
6:
  // An operator that has not run. One BigInt tells that the other is one too,
  // but for a literal.
  sub w0,w28,OP_Add
  cmp w0,OP_TestSne-OP_Add
  b.HI 9f
  bl Lopt_marked
  cbnz w0,8f
  opt_node x1,x24
  bl Lopt_is_bigint
  cset w12,EQ
  opt_node x1,x24
  ldrb w10,[x1,NODE_OP]
  bl Lopt_operand
  opt_node x1,x0
  bl Lopt_is_bigint
  cset w1,EQ
  bl Lopt_operand
  opt_node x2,x0
  ldrb w2,[x2,NODE_OP]
  tst w1,w12
  b.NE 7f
  cmp w2,SSAOP_CONST
  mov w2,SSAOP_CONST
  ccmp w10,w2,4,NE
  b.EQ 8f
  orr w1,w1,w12
  cmp w1,1
  b 9f
7:
  cmp x0,x0
  b 9f
8:
  cmp sp,0
9:
  ldr x30,[sp],16
  ret

// Add the node of an operator that takes BigInts.
// In: w28 = opcode at BCP, x24 = accumulator node
Lopt_bigint_operator:
  bl Lopt_marked
  cbnz w0,Lopt_invoke
  ldr x0,[CTX,OPT_DEPTH]
  cbnz x0,1f
  ldr x0,[CTX,JIT_CODE]
  sub x0,BCP,x0
  stp x0,x0,[CTX,JIT_POS]
1:
  bl Lopt_checkpoint
  mov x1,0
  mov x4,126
  cmp w28,OP_Unary
  b.EQ 2f
  adr x4,Ljit_optoken
  ldrb w4,[x4,w28,uxtw]
  opt_unary_operator w28,w0
  b.EQ 2f
  bl Lopt_operand
  mov x1,x0
2:
  mov x2,x24
  orr x4,x4,LOOKUP_BIGINT|LOOKUP_OPERATOR
Lopt_bigint_node:
  mov w3,1
  str x3,[CTX,OPT_BIGINTS]
  mov w3,0
  mov w0,SSAOP_LOOKUP
  bl Lopt_node
  b Lopt_result

// Test for an element of a BigInt64Array or BigUint64Array. The bytecode has no
// form for them, so look at the receiver now.
// In:  w28 = opcode at BCP, x24 = accumulator node or 0
// Out: EQ and x4 = AT_WORD or AT_WORD+1, or NE
// Clobbers: x0-x9, x11, x13-x17
Lopt_takes_word:
  str x30,[sp,-16]!
  cmp w28,OP_GetKeyed
  b.EQ 1f
  ssa_keyed_store w28,1f
  b 9f
1:
  cmp x24,0
  b.EQ 8f
  bl Lopt_spent
  cmp w0,0
  b.NE 9f
  bl Lopt_operand
  cbz x0,8f
  bl Lopt_view_now
  sub x0,x0,BigIntView
  add x4,x0,AT_WORD
  cmp x0,0
  ccmp x0,BigUintView-BigIntView,4,NE
  b 9f
8:
  cmp sp,0
9:
  ldr x30,[sp],16
  ret

// Add the node of such an access. After too many exits, the runtime does it.
// In: w28 = opcode at BCP, x24 = accumulator node, x4 = kind
Lopt_word_element:
  str x4,[sp,-16]!
  bl Lopt_element_key
  bl Lopt_own_checkpoint
  mov w0,1
  str x0,[CTX,OPT_BIGINTS]
  bl Lopt_operand
  mov x1,x0
  ldr x4,[sp],16
  mov x2,x24
  mov w3,0
  cmp w28,OP_GetKeyed
  b.EQ 1f
  ldrsh x0,[BCP,4]
  bl Lopt_slot
  mov x2,x0
  mov x3,x24
1:
  opt_mark x2,NODE_NUM|NODE_INDEX
  mov w0,SSAOP_AT
  bl Lopt_node
  cmp w28,OP_GetKeyed
  b.EQ Lopt_result
  str xzr,[CTX,OPT_RESTART]
  b Lopt_next

// Set EQ if the operator TOKEN of a node has no BigInt as its result.
.macro bigint_test token,tmp
  sub \tmp,\token,Equal
  cmp \tmp,MoreEq-Equal
  mov \tmp,60
  ccmp \token,\tmp,4,HI
  mov \tmp,62
  ccmp \token,\tmp,4,NE
  mov \tmp,ToNumber
  ccmp \token,\tmp,4,NE
.endm

// Guess from a constant, the current value of a variable or the operands of
// an operator.
// In: x1 = node
// Out: EQ for a BigInt
// Clobbers: x0-x9, x11, x13-x17
Lopt_is_bigint:
  ldrb w2,[x1,NODE_OP]
  ldr x3,[x1,NODE_IMM]
  cmp w2,SSAOP_CONST
  b.EQ 2f
  cmp w2,SSAOP_SLOT
  b.EQ 1f
  cmp w2,SSAOP_LOOKUP
  b.EQ 4f
  cmp w2,SSAOP_UNBOX
  b.EQ 5f
  cmp w2,SSAOP_SELECT
  b.EQ 6f
  cmp w2,SSAOP_AT
  b.EQ 11f
  cmp w2,OP_Call
  b.NE 9f
  // An operator that the runtime does. An addition can join strings.
  ldrh w2,[x3]
  opt_unary_operator w2,w0
  b.EQ 3f
  cmp w2,OP_Mod
  b.EQ 3f
  sub w0,w2,OP_AddAny
  cmp w0,OP_DivAny-OP_AddAny
  sub w0,w2,OP_BitOrAny
  ccmp w0,OP_SarAny-OP_BitOrAny,0,HI
  b.HI 8f
3:
  ldr w1,[x1,NODE_C]
  opt_node x1,x1
  b Lopt_is_bigint
1:
  ldr x2,[CTX,JIT_NREGS]
  cmp x3,x2
  b.HS 8f
  ldr x2,[CTX,JIT_SP]
  ldr x2,[x2,8]
  mvn x3,x3
  ldr x3,[x2,x3,lsl 3]
2:
  quick_test x3,x2
  ret
9:
  .irp op,OP_LdaContext,OP_LdaGlobal,OP_GetNamedOwn
    cmp w2,\op
    b.EQ 10f
  .endr
8:
  cmp sp,0
  ret
10:
  str x30,[sp,-16]!
  sub x0,x1,x26
  lsr x0,x0,NODE_SHIFT
  bl Lopt_value_now
  ldr x30,[sp],16
  quick_test x0,x2
  ret
4:
  // A comparison and Number() have other results.
  tbz w3,16,8b
  tbz w3,17,7f
  and w2,w3,LOOKUP_TOKEN
  bigint_test w2,w3
  b.EQ 8b
7:
  cmp x0,x0
  ret
11:
  opt_word_kind w3,w2
  cset w2,HI
  cmp w2,0
  ret
5:
  ldr w1,[x1,NODE_A]
  opt_node x1,x1
  b Lopt_is_bigint
6:
  // The first value of a loop variable comes right behind it.
  ldrb w2,[x1,NODE_FLAGS]
  tbz w2,6,8b
  ldrb w2,[x1,NODE_SIZE+NODE_OP]
  cmp w2,SSAOP_EDGE
  b.NE 8b
  ldr w1,[x1,NODE_SIZE+NODE_B]
  opt_node x1,x1
  b Lopt_is_bigint

// Number() of a BigInt
Lopt_bigint_number:
  ldrsh x9,[BCP,2]
  neg x9,x9
  ldr w0,[STA,x9,lsl 2]
  cbz w0,Lopt_fail
  opt_node x1,x0
  bl Lopt_is_bigint
  b.NE Lopt_invoke
  bl Lopt_marked
  cbnz w0,Lopt_invoke
  mov x4,NativeRef+ToNumber
  mov x0,LOOKUP_OPERATOR
  add x0,x0,ToNumber
  stp x4,x0,[sp,-16]!
  b Lopt_bigint_builtin

// BigInt(), or BigInt.asIntN and BigInt.asUintN with a constant width, are
// lookups without a receiver. Another argument leaves before the call.
// In: w4 = native id
Lopt_bigint_call:
  stp x4,xzr,[sp,-16]!
  cmp w4,NativeRef+Big
  b.EQ 1f
  ldrsh x9,[BCP,2]
  neg x9,x9
  ldr w0,[STA,x9,lsl 2]
  cbz w0,2f
  opt_node x1,x0
  ldrb w0,[x1,NODE_OP]
  cmp w0,SSAOP_CONST
  b.NE 2f
  ldr x0,[x1,NODE_IMM]
  bl Lbigint_width
  cbz w0,2f
  ldr x4,[sp]
  cmp w4,BigIntN
  orr w1,w0,QUICK_SIGNED
  csel w0,w1,w0,EQ
  str x0,[sp,8]
1:
Lopt_bigint_builtin:
  bl Lopt_checkpoint
  ldrsh x9,[BCP,2]
  neg x9,x9
  add x9,STA,x9,lsl 2
  ldr x4,[sp]
  ldur w1,[x9,-12]
  cbz w1,Lopt_fail
  mov w0,SSAOP_BUILTIN
  bl Lopt_unary
  ldp x4,x0,[sp],16
  ldr w1,[x9]
  ldr w2,[x9,4]
  sub w3,w4,BigIntN
  cmp w3,BigUintN-BigIntN
  csel w2,w2,w1,LS
  cbz w2,Lopt_fail
  opt_node x1,x2
  cmp w4,NativeRef+Big
  b.NE 3f
  stp x0,x2,[sp,-16]!
  bl Lopt_guess_number
  ldp x0,x2,[sp],16
  b.HS 3f
  opt_mark x2,NODE_NUM
3:
  orr x4,x0,LOOKUP_BIGINT
  mov w1,0
  b Lopt_bigint_node
2:
  add sp,sp,16
  b Lopt_invoke

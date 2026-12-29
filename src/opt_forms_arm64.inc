// Visit nodes in id order. Choose NODE_REP from the uses marked in Lopt_passes.
Lopt_select_forms:
  // A numeric loop variable needs a number from another one on the back edge.
1:
  mov x8,x28
  mov w9,0
2:
  opt_node x13,x8
  ldrb w0,[x13,NODE_FLAGS]
  mvn w0,w0
  tst w0,NODE_PHI|NODE_NUM
  b.NE 3f
  ssa_interval x0,x27,x8
  ldr w0,[x0,INTERVAL_MOVE]
  opt_node x1,x0
  ldrb w2,[x1,NODE_FLAGS]
  and w3,w2,NODE_PHI|NODE_NUM
  cmp w3,NODE_PHI
  b.NE 3f
  orr w2,w2,NODE_NUM
  strb w2,[x1,NODE_FLAGS]
  mov w9,1
3:
  subs x8,x8,1
  b.NE 2b
  cbnz w9,1b
#include "opt_bigint_forms_arm64.inc"
  mov x8,1
  mov x9,0
  mov x10,0
  mov x11,0
  mov x12,0
Lopt_forms:
  opt_node x13,x8
  ldrb w14,[x13,NODE_OP]
  ldrb w15,[x13,NODE_FLAGS]
  ldr x1,[CTX,OPT_BIGINTS]
  cbz x1,85f
  ldr w1,[x1,x8,lsl 2]
  mov w16,REP_BIG
  lsr w1,w1,BIG_FORM*8
  cmp w1,BIG_WORD|(1<<8)
  b.EQ Lopt_set_rep
85:
  mov w16,REP_NONE
  cmp w14,OP_TDZ
  b.NE 87f
  // Numeric guards already exclude the uninitialized value.
  ldr w1,[x13,NODE_A]
  opt_node x1,x1
  ldrb w0,[x1,NODE_REP]
  cbz w0,86f
  ssa_drop x13
  b Lopt_form_next
86:
  // A test of an optional chain may not run in every iteration.
  ldr x0,[x13,NODE_IMM]
  cbnz x0,Lopt_set_rep
  ldrb w0,[x1,NODE_FLAGS]
  and w0,w0,NODE_PRE|NODE_PHI
  cmp w0,NODE_PRE
  b.NE Lopt_set_rep
  mov w15,NODE_PRE
  strb w15,[x13,NODE_FLAGS]
  b Lopt_set_rep
87:
  cmp w14,SSAOP_FRESH_PROTO
  b.NE 89f
  // Inlining has consumed the receiver identity. The guard reads the
  // plan directly, so it does not keep the allocation alive.
  str wzr,[x13,NODE_A]
  b Lopt_set_rep
89:
  cmp w14,SSAOP_CTOR
  b.NE 90f
  ldr w0,[x13,NODE_SNAP]
  cbnz w0,Lopt_set_rep
  // A field assignment can replace a forwarded method on a shaped
  // prototype after the constructor check in the preheader.
  ldr x0,[x13,NODE_IMM]
  ldr x0,[x0,IC_FIELDS_KIND]
  cbz x0,901f
  ldr x0,[CTX,OPT_MEMORY]
  ldr x1,[CTX,OPT_STORES]
  cmp x0,2
  ccmp x1,0,0,NE
  b.NE Lopt_fail
901:
  ldr w0,[x13,NODE_A]
  opt_node x0,x0
  ldrb w1,[x0,NODE_FLAGS]
  and w1,w1,NODE_PRE|NODE_PHI|NODE_NUM
  cmp w1,NODE_PRE
  b.NE Lopt_fail
  b Lopt_set_rep
90:
  cmp w14,OP_New
  b.NE 91f
  tst w15,4
  b.NE Lopt_fail
  mov w16,REP_TAG
  b Lopt_set_rep
91:
  cmp w14,OP_Binary
  mov w0,OP_AddAny
  ccmp w14,w0,4,NE
  mov w0,OP_BindNext
  ccmp w14,w0,4,NE
  b.EQ Lopt_tagged_form
  cmp w14,SSAOP_LOOKUP
  b.NE 94f
  ldr w0,[x13,NODE_IMM]
  tbz w0,16,Lopt_tagged_form
  tbz w0,17,Lopt_load_form
  and w0,w0,LOOKUP_TOKEN
  cmp w0,ToNumber
  b.EQ 95f
  b Lopt_load_form
94:
  cmp w14,SSAOP_INTRINSIC
  b.NE 93f
  ldr w0,[x13,NODE_IMM]
  cmp w0,NativeRef+FromChar
  b.EQ Lopt_tagged_form
  cmp w0,StringMethods
  mov w1,StringMethods+STRING_METHOD_at
  ccmp w0,w1,4,NE
  b.EQ Lopt_tagged_form
  cmp w0,ArrayCtor
  b.EQ Lopt_tagged_form
  cmp w0,ArrayMethods+2
  b.NE 96f
  tbz w15,2,Lopt_tagged_form
  b 95f
96:
  mov w16,REP_INT
  cmp w0,NativeRef+Clz32
  b.HS Lopt_set_rep
  cmp w0,ArrayMethods
  b.EQ Lopt_set_rep
  cmp w0,StringMethods+STRING_METHOD_charCodeAt
  mov w1,StringMethods+STRING_METHOD_codePointAt
  ccmp w0,w1,4,NE
  b.EQ Lopt_set_rep
  b 95f
93:
  cmp w14,SSAOP_FSELECT
  mov w0,SSAOP_DEFAULT
  ccmp w14,w0,4,NE
  b.NE 92f
95:
  mov w16,REP_FP
  b Lopt_set_rep
92:
  cmp w14,OP_GetArrayLength
  mov w0,OP_GetTypedField
  ccmp w14,w0,4,NE
  mov w0,SSAOP_INT_BOOL
  ccmp w14,w0,4,NE
  mov w0,OP_ToNumeric
  ccmp w14,w0,4,NE
  mov w0,SSAOP_SIZE
  ccmp w14,w0,4,NE
  mov w0,OP_IterNext
  ccmp w14,w0,4,NE
  b.NE 90f
  mov w16,REP_INT
  b Lopt_set_rep
90:
  cmp w14,SSAOP_AT
  b.NE 99f
  ldr w0,[x13,NODE_C]
  cbnz w0,Lopt_set_rep
  ldr w1,[x13,NODE_IMM]
  cmp w1,OPT_MIXED
  b.LO Lopt_element_form
  b Lopt_load_form
99:
  cmp w14,SSAOP_CHAIN
  b.EQ Lopt_load_form
  cmp w14,SSAOP_PICK
  b.EQ Lopt_load_form
  cmp w14,OP_InstanceOf
  mov w0,OP_IsNumber
  ccmp w14,w0,4,NE
  mov w0,OP_IsType
  ccmp w14,w0,4,NE
  mov w0,SSAOP_BOOL
  ccmp w14,w0,4,NE
  mov w0,SSAOP_EQUAL
  ccmp w14,w0,4,NE
  b.NE 91f
  tst w15,4
  b.NE Lopt_fail
  mov w16,REP_TAG
  b Lopt_set_rep
91:
  cmp w14,SSAOP_UNBOX
  b.EQ Lopt_load_form
  cmp w14,OP_Call
  mov w0,OP_SuperBase
  ccmp w14,w0,4,NE
  b.NE 23f
  mov w16,REP_TAG
  b Lopt_set_rep
23:
  cmp w14,SSAOP_SHAPES
  mov w0,SSAOP_CASE
  ccmp w14,w0,4,NE
  mov w0,SSAOP_SCOPE
  ccmp w14,w0,4,NE
  mov w0,OP_PushContext
  ccmp w14,w0,4,NE
  mov w0,SSAOP_DYNOBJ
  ccmp w14,w0,4,NE
  b.NE 20f
  mov w16,REP_RAW
  b Lopt_set_rep
20:
  cmp w14,OP_Not
  b.NE 201f
  ldr w0,[x13,NODE_IMM]
  cbz w0,Lopt_set_rep
  b Lopt_tagged_form
201:
  cmp w14,SSAOP_ROOT
  b.EQ Lopt_tagged_form
  cmp w14,SSAOP_DISPATCH
  b.EQ Lopt_tagged_form
  cmp w14,SSAOP_CACHED
  b.NE 21f
  mov w16,REP_TAG
  b Lopt_set_rep
21:
  cmp w14,SSAOP_SELECT
  b.NE 22f
  mov w16,REP_TAG
  tbz w15,2,Lopt_set_rep
  mov w16,REP_FP
  ldr w0,[x13,NODE_A]
  cbnz w0,Lopt_set_rep
  mov w16,REP_INT
  b Lopt_set_rep
22:
  cmp w14,SSAOP_OBJECT
  b.LO 1f
  cmp w14,SSAOP_DATA
  b.HI Lopt_set_rep
  // No raw address derived from a changing receiver may be hoisted.
  ldr w0,[x13,NODE_A]
  opt_node x0,x0
  ldrb w1,[x0,NODE_FLAGS]
  tst w1,2
  b.NE Lopt_fail
  mov w16,REP_RAW
  cmp w14,SSAOP_LENGTH
  b.NE Lopt_set_rep
  mov w16,REP_INT
  b Lopt_set_rep
1:
  cmp w14,SSAOP_CONST
  b.NE 2f
  ldr x0,[x13,NODE_IMM]
  cmp x0,JS_TAG
  b.HS 11f
  ssa_int32
  mov w16,REP_INT
  cinc w16,w16,NE
  b Lopt_set_rep
11:
  tst w15,4
  b.NE Lopt_fail
  mov w16,REP_TAG
  b Lopt_set_rep
2:
  cmp w14,OP_GetKeyed
  b.NE 3f
  ldr x1,[x13,NODE_IMM]
Lopt_element_form:
  cbz x1,Lopt_load_form
  opt_word_kind w1,w0
  b.LS Lopt_load_form
  mov w16,REP_INT
  cmp x1,7
  cinc w16,w16,HI
  b.NE Lopt_set_rep
  mov w16,REP_WIDE
  b Lopt_set_rep
3:
  .irp op,OP_LocalClosure,OP_NewContext,OP_ClosureIn,OP_SuperBase,OP_CloneArray
    cmp w14,\op
    b.EQ Lopt_tagged_form
  .endr
  cmp w14,OP_LdaIn
  b.EQ Lopt_load_form
  cmp w14,OP_GetNamedProto
  mov w0,OP_GetNamedChain
  ccmp w14,w0,4,NE
  mov w0,OP_GetNamedStr
  ccmp w14,w0,4,NE
  mov w0,OP_GetNamedArray
  ccmp w14,w0,4,NE
  mov w0,OP_GetNamedKind
  ccmp w14,w0,4,NE
  mov w0,OP_GetNamedOne
  ccmp w14,w0,4,NE
  mov w0,OP_GetNamedFn
  ccmp w14,w0,4,NE
  b.NE 31f
Lopt_tagged_form:
  tst w15,4
  b.NE Lopt_fail
  mov w16,REP_TAG
  b Lopt_set_rep
31:
  cmp w14,SSAOP_SLOT
  b.EQ Lopt_load_form
  cmp w14,OP_GetNamedSame
  b.EQ Lopt_load_form
  cmp w14,OP_LdaLate
  b.EQ Lopt_load_form
  cmp w14,OP_GetPrivate
  b.EQ Lopt_load_form
  cmp w14,OP_GetNamedOwn
  b.EQ Lopt_load_form
  cmp w14,OP_LdaGlobal
  b.EQ Lopt_load_form
  cmp w14,OP_LdaContext
  b.NE 5f
Lopt_load_form:
  mov w16,REP_TAG
  tbz w15,2,Lopt_set_rep
  mov w16,REP_INT
  tbnz w15,3,Lopt_set_rep
  tbnz w15,4,Lopt_set_rep
  tbnz w15,7,Lopt_set_rep
  mov w16,REP_FP
  b Lopt_set_rep
5:
  sub w0,w14,OP_BitOr
  cmp w0,OP_Shr-OP_BitOr
  b.HI 6f
  mov w16,REP_INT
  cmp w14,OP_Shr
  b.NE Lopt_set_rep
  // An unsigned word is an exact integer in a 64-bit register.
  mov w16,REP_WIDE
  b Lopt_set_rep
6:
  cmp w14,OP_Mod
  b.EQ 7f
  sub w0,w14,OP_Add
  cmp w0,OP_Div-OP_Add
  b.LS 7f
  sub w0,w14,OP_Inc
  cmp w0,OP_Neg-OP_Inc
  b.HI Lopt_set_rep
7:
  mov w16,REP_INT
  ldrb w0,[x13,NODE_REP]
  cmp w0,REP_FP
  cinc w16,w16,EQ
Lopt_set_rep:
  strb w16,[x13,NODE_REP]
  // A division of two invariants is pure once both number guards pass.
  cmp w14,OP_Div
  b.NE 80f
  ldp w0,w1,[x13,NODE_A]
  opt_node x0,x0
  opt_node x1,x1
  ldrb w0,[x0,NODE_FLAGS]
  ldrb w1,[x1,NODE_FLAGS]
  and w0,w0,NODE_PRE|NODE_PHI
  and w1,w1,NODE_PRE|NODE_PHI
  cmp w0,NODE_PRE
  ccmp w1,NODE_PRE,0,EQ
  b.NE 9f
  orr w15,w15,NODE_PRE
  strb w15,[x13,NODE_FLAGS]
80:
  // Schedule invariant loads and checks before the label.
  tbz w15,0,9f
  str wzr,[x13,NODE_SNAP]
  cbnz x9,81f
  mov x9,x8
  b 82f
81:
  opt_node x0,x10
  str w8,[x0,NODE_NEXT]
82:
  mov x10,x8
  b Lopt_form_next
9:
  cbnz x11,91f
  mov x11,x8
  b 92f
91:
  opt_node x0,x12
  str w8,[x0,NODE_NEXT]
92:
  mov x12,x8
Lopt_form_next:
  add x8,x8,1
  cmp x8,x28
  b.LS Lopt_forms
  cbz x10,1f
  opt_node x0,x10
  str w11,[x0,NODE_NEXT]
  b 2f
1:
  mov x9,x11
2:
  str x9,[CTX,OPT_HEAD]

  // Sums that only bitwise operators and other such sums use need no more
  // than the low words of their inputs. Past 20 levels of doubling a word, a
  // JS double could round off a low bit. INTERVAL_POS counts the levels.
  mov x8,x28
1:
  opt_node x9,x8
  ldrb w0,[x9,NODE_OP]
  sub w0,w0,OP_Add
  cmp w0,1
  b.HI 5f
  ldp w11,w12,[x9,NODE_A]
  ldrb w0,[x9,NODE_REP]
  cmp w0,REP_INT
  b.NE 4f
  ldrb w0,[x9,NODE_FLAGS]
  ssa_low_only w0,4f
  ssa_interval x0,x27,x8
  ldr w10,[x0,INTERVAL_POS]
  cmp w10,OPT_SUM_LEVELS
  b.HS 4f
  add w10,w10,1
2:
  opt_mark x11,NODE_LOW
  ssa_interval x0,x27,x11
  ldr w1,[x0,INTERVAL_POS]
  cmp w1,w10
  b.HS 3f
  str w10,[x0,INTERVAL_POS]
3:
  cbz w12,5f
  mov w11,w12
  mov w12,0
  b 2b
4:
  ssa_mark_pair x26,x11,x12,NODE_FULL
5:
  subs x8,x8,1
  b.NE 1b

// Repeat until each number has a form that holds all its values.
Lopt_widen:
  mov x8,1
  mov w9,0
1:
  opt_node x10,x8
  ldrb w11,[x10,NODE_OP]
  ldrb w12,[x10,NODE_FLAGS]
  ldrb w13,[x10,NODE_REP]
  cmp w11,SSAOP_EDGE
  b.NE 11f
  // A numeric join stays integer only when every incoming value is.
  ldp w0,w1,[x10,NODE_A]
  cbz w0,8f
  opt_node x10,x0
  ldrb w13,[x10,NODE_REP]
  cmp w13,REP_INT
  b.NE 8f
  opt_node x1,x1
  ldrb w2,[x1,NODE_REP]
  cmp w2,REP_INT
  b.EQ 8f
  b 7f
11:
  tbz w12,1,3f
  ssa_interval x0,x27,x8
  ldr w0,[x0,INTERVAL_MOVE]
  opt_node x1,x0
  ldrb w2,[x1,NODE_REP]
  // The preheader must use the same form as the back edge.
  cbz w13,8f
  cmp w13,REP_BIG
  b.EQ 8f
  cbz w2,Lopt_fail
  cmp w2,REP_INT
  b.EQ 8f
  cmp w2,REP_WIDE
  b.NE 7f
  cmp w11,SSAOP_SLOT
  b.NE 13f
  ldr w0,[x10,NODE_A]
  cbz w0,12f
  // The first value of this loop variable is a constant.
  opt_node x0,x0
  ldr d0,[x0,NODE_IMM]
  fcvtzs x2,d0
  scvtf d1,x2
  fmov x3,d0
  fmov x4,d1
  mov x5,JS_WORD_BIAS
  add x2,x2,x5
  lsr x2,x2,33
  cmp x3,x4
  ccmp x2,0,0,EQ
  b.NE 13f
12:
  cmp w13,REP_WIDE
  b.EQ 8f
  mov w13,REP_WIDE
  strb w13,[x10,NODE_REP]
  mov w9,1
  b 8f
13:
  // Compute the value as a double where the loop variables get it from.
  ldrb w0,[x1,NODE_OP]
  cmp w0,SSAOP_SLOT
  b.NE 14f
  sub x1,x1,x26
  add x1,x27,x1,lsr NODE_SHIFT-INTERVAL_SHIFT
  ldr w1,[x1,INTERVAL_MOVE]
  opt_node x1,x1
  b 13b
14:
  mov w0,REP_FP
  strb w0,[x1,NODE_REP]
  mov w9,1
  b 7f
3:
  sub w0,w11,OP_Add
  cmp w0,OP_Div-OP_Add
  b.LS 4f
  sub w0,w11,OP_Inc
  cmp w0,OP_Neg-OP_Inc
  b.HI 8f
4:
  cmp w11,OP_Div
  b.EQ 7f
  cmp w11,OP_Neg
  b.EQ 7f
  ldp w0,w1,[x10,NODE_A]
  opt_node x0,x0
  ldrb w0,[x0,NODE_REP]
  mov w2,REP_INT
  cbz w1,41f
  opt_node x1,x1
  ldrb w2,[x1,NODE_REP]
41:
  cmp w0,REP_INT
  ccmp w2,REP_INT,0,EQ
  b.EQ 8f
  // The low word of an unsigned input is enough for a low word.
  cmp w0,REP_WIDE
  ccmp w0,REP_INT,4,NE
  b.NE 7f
  cmp w2,REP_WIDE
  ccmp w2,REP_INT,4,NE
  b.NE 7f
  sub w0,w11,OP_Add
  cmp w0,1
  b.HI 7f
  ssa_low_only w12,7f
  ssa_interval x0,x27,x8
  ldr w0,[x0,INTERVAL_POS]
  cmp w0,OPT_SUM_LEVELS
  b.LO 8f
7:
  cmp w13,REP_FP
  b.EQ 8f
  mov w13,REP_FP
  strb w13,[x10,NODE_REP]
  mov w9,1
  sub w0,w11,OP_Add
  cmp w0,1
  b.HI 8f
  ldp w1,w2,[x10,NODE_A]
  ssa_mark_pair x26,x1,x2,NODE_FULL
8:
  add x8,x8,1
  cmp x8,x28
  b.LS 1b
  cbnz w9,Lopt_widen

  // Floating point arithmetic never exits. A loop-invariant unit scale
  // can be guarded once, shortening the dependency chain of a recurrence.
  mov x8,x28
1:
  opt_node x9,x8
  ldrb w0,[x9,NODE_REP]
  cmp w0,REP_FP
  b.NE 5f
  ldrb w10,[x9,NODE_OP]
  sub w0,w10,OP_Add
  cmp w0,OP_Div-OP_Add
  b.HI 5f
  str wzr,[x9,NODE_SNAP]
  cmp w10,OP_Mul
  b.LO 5f
  ldr x0,[CTX,OPT_LOOP]
  cbz x0,5f
  ldp w11,w12,[x9,NODE_A]
2:
  opt_node x1,x12
  ldrb w2,[x1,NODE_OP]
  ldr x3,[x1,NODE_IMM]
  cmp w2,SSAOP_CONST
  b.EQ 3f
  cmp w2,SSAOP_SLOT
  b.NE 4f
  ldrb w0,[x1,NODE_FLAGS]
  tbnz w0,1,4f
  ldr x0,[CTX,JIT_NREGS]
  cmp x3,x0
  b.HS 4f
  ldr x0,[CTX,JIT_SP]
  ldr x0,[x0,8]
  mvn x3,x3
  ldr x3,[x0,x3,lsl 3]
3:
  mov x0,0x3ff0000000000000
  cmp x3,x0
  b.NE 4f
  opt_mark x12,NODE_CHECKED
  str w11,[x9,NODE_BASE]
  b 5f
4:
  cmp w10,OP_Mul
  b.NE 5f
  mov w10,OP_Div
  ldp w12,w11,[x9,NODE_A]
  b 2b
5:
  subs x8,x8,1
  b.NE 1b

  // Drop the overflow checks of sums with low-word uses.
  mov x8,x28
1:
  opt_node x9,x8
  ldrb w0,[x9,NODE_OP]
  cmp w0,OP_GetKeyed
  mov w1,SSAOP_AT
  ccmp w0,w1,4,NE
  b.NE 11f
  // A Uint32 load used only for bits needs no round trip through FP.
  ldr w0,[x9,NODE_IMM]
  cmp w0,7
  b.NE 5f
  ldrb w0,[x9,NODE_REP]
  cmp w0,REP_FP
  b.NE 5f
  ldrb w0,[x9,NODE_FLAGS]
  ssa_low_only w0,5f
  mov w0,REP_INT
  strb w0,[x9,NODE_REP]
  b 5f
11:
  cmp w0,OP_Mul
  b.NE 12f
  ldrb w0,[x9,NODE_REP]
  cmp w0,REP_INT
  b.NE 5f
  ldrb w0,[x9,NODE_FLAGS]
  ldr w1,[x9,NODE_SNAP]
  cbz w1,13f
  and w1,w0,NODE_FULL|NODE_LOW
  cmp w1,NODE_LOW
  b.NE 13f
  ssa_interval x1,x27,x8
  ldr w1,[x1,INTERVAL_POS]
  cmp w1,1
  b.HI 13f
  // Bit 2 selects a signed 52-bit product. One following sum or
  // difference is still exact as a double. Snapshots require NODE_FULL.
  bic w0,w0,NODE_SMALL
  strb w0,[x9,NODE_FLAGS]
  mov w1,4
  str w1,[x9,NODE_IMM]
  b 5f
13:
  tbz w0,7,5f
  ldp w11,w12,[x9,NODE_A]
  ssa_mark_pair x26,x11,x12,NODE_SMALL
  b 5f
12:
  sub w0,w0,OP_Add
  cmp w0,1
  b.HI 5f
  ldp w11,w12,[x9,NODE_A]
  ldrb w0,[x9,NODE_REP]
  cmp w0,REP_INT
  b.NE 4f
  ldrb w0,[x9,NODE_FLAGS]
  ssa_low_only w0,4f
  ssa_interval x0,x27,x8
  ldr w10,[x0,INTERVAL_POS]
  cmp w10,OPT_SUM_LEVELS
  b.HS 4f
  add w10,w10,1
  opt_mark x8,NODE_CHECKED
  str wzr,[x9,NODE_SNAP]
2:
  opt_mark x11,NODE_LOW
  ssa_interval x0,x27,x11
  ldr w1,[x0,INTERVAL_POS]
  cmp w1,w10
  b.HS 3f
  str w10,[x0,INTERVAL_POS]
3:
  cbz w12,5f
  mov w11,w12
  mov w12,0
  b 2b
4:
  ssa_mark_pair x26,x11,x12,NODE_FULL
5:
  subs x8,x8,1
  b.NE 1b

  // Track signed bounds through shifts, masks and checked products. An
  // addition needs no guard when both endpoints fit in a signed word.
  ldr x13,[CTX,OPT_CALL_MAP]
  str wzr,[x13]
  mov x14,0
  mov x8,1
1:
  opt_node x9,x8
  mov w10,0x80000000
  mov w11,0x7fffffff
  mov w12,w8
  ldrb w0,[x9,NODE_REP]
  cmp w0,REP_INT
  b.NE 8f
  ldrb w0,[x9,NODE_OP]
  ldp w1,w2,[x9,NODE_A]
  cmp w0,SSAOP_CONST
  b.NE 11f
  ldr d0,[x9,NODE_IMM]
  fcvtzs w10,d0
  mov w11,w10
  b 8f
11:
  cmp w0,OP_Add
  b.EQ 4f
  cmp w0,OP_Mul
  b.EQ 3f
  // After choosing integer forms, x | 0 on an int32 is a copy.
  cmp w0,OP_BitOr
  b.NE 6f
  opt_node x3,x1
  ldrb w3,[x3,NODE_REP]
  cmp w3,REP_INT
  b.NE 8f
  opt_node x2,x2
  ldrb w3,[x2,NODE_OP]
  cmp w3,SSAOP_CONST
  b.NE 8f
  ldr x2,[x2,NODE_IMM]
  cbnz x2,8f
  ldr w12,[x13,x1,lsl 2]
  mov w14,1
  b 8f
6:
  cmp w0,OP_Sar
  ccmp w0,OP_BitAnd,4,NE
  b.NE 8f
  opt_node x2,x2
  ldrb w3,[x2,NODE_OP]
  cmp w3,SSAOP_CONST
  b.NE 8f
  ldrb w3,[x2,NODE_REP]
  cmp w3,REP_INT
  b.NE 8f
  ldr d0,[x2,NODE_IMM]
  fcvtzs w2,d0
  cmp w0,OP_Sar
  b.EQ 2f
  tbnz w2,31,8f
  mov w10,0
  mov w11,w2
  b 8f
2:
  asr w10,w10,w2
  asr w11,w11,w2
  b 8f
3:
  ldrb w0,[x9,NODE_FLAGS]
  tbz w0,7,31f
  mov w10,0
  mov w11,32767
  mul w11,w11,w11
  b 8f
31:
  // A bounded factor makes the low-word product and one following
  // sum exact. Both operands are signed words before multiplication.
  ldr w0,[x9,NODE_IMM]
  tbz w0,2,8f
32:
  ssa_interval x3,x27,x1
  ldr w4,[x3,INTERVAL_END]
  ldr w5,[x3,INTERVAL_POS]
  cmn w4,1<<20
  b.LT 33f
  cmp w5,1<<20
  b.LE 34f
33:
  cbz w2,8f
  mov w1,w2
  mov w2,0
  b 32b
34:
  opt_mark x8,NODE_CHECKED
  str wzr,[x9,NODE_SNAP]
  b 8f
4:
  ssa_interval x1,x27,x1
  ssa_interval x2,x27,x2
  ldr w3,[x1,INTERVAL_END]
  ldr w4,[x2,INTERVAL_END]
  adds w3,w3,w4
  b.VS 8f
  ldr w4,[x1,INTERVAL_POS]
  ldr w5,[x2,INTERVAL_POS]
  adds w4,w4,w5
  b.VS 8f
  mov w10,w3
  mov w11,w4
  opt_mark x8,NODE_CHECKED
  str wzr,[x9,NODE_SNAP]
8:
  str w12,[x13,x8,lsl 2]
  ssa_interval x1,x27,x8
  str w10,[x1,INTERVAL_END]
  str w11,[x1,INTERVAL_POS]
  add x8,x8,1
  cmp x8,x28
  b.LS 1b

  // Forward copies to consumers, loop inputs and exit maps.
  cbz w14,Lopt_loops
  mov x8,x28
1:
  opt_node x9,x8
  // Moves on an inner back edge run in order. Keep the copy there.
  ldrb w0,[x9,NODE_OP]
  ldrb w1,[x9,NODE_FLAGS]
  and w1,w1,NODE_CHECKED
  cmp w0,SSAOP_EDGE
  ccmp w1,0,4,EQ
  b.NE 11f
  .irp offset,NODE_A,NODE_B,NODE_C
    ldr w0,[x9,\offset]
    ldr w0,[x13,x0,lsl 2]
    str w0,[x9,\offset]
  .endr
11:
  ssa_interval x1,x27,x8
  ldr w0,[x1,INTERVAL_MOVE]
  ldr w0,[x13,x0,lsl 2]
  str w0,[x1,INTERVAL_MOVE]
  ldr w0,[x9,NODE_SNAP]
  cbz w0,3f
  add x0,CTX,x0
  ldr w1,[x0,SNAP_COUNT]
2:
  cbz w1,3f
  add x0,x0,8
  sub w1,w1,1
  ldp w2,w3,[x0]
  tst w2,0xffff0000
  b.NE 2b
  ldr w3,[x13,x3,lsl 2]
  str w3,[x0,4]
  b 2b
3:
  subs x8,x8,1
  b.NE 1b

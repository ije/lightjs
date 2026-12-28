// Select forms. A number used as an index or a step must be an exact
// signed integer. Speculate on numeric inputs and widen loop phis until
// no incoming value requires a wider form.
// The builder supplies x26 (nodes) and x27 (intervals). Keep both and
// the node count in x28 through allocation. The passes reuse STA, BCP
// and x24. Scratch x0-x17, x30, d0 and flags.
  // A watched slot can be reused only in a straight-line numeric loop
  // with no other property access, allocation or call into user code.
  ldr x8,[CTX,OPT_DICTIONARY]
  tbz x8,63,9f
  neg x8,x8
  mov x9,x28
1:
  opt_node x1,x9
  ldrb w0,[x1,NODE_OP]
  cmp w0,SSAOP_INTRINSIC
  b.NE 3f
  ldr x1,[x1,NODE_IMM]
  cmp x1,StringMethods+STRING_METHOD_charCodeAt
  mov w0,StringMethods+STRING_METHOD_codePointAt
  ccmp x1,x0,4,NE
  b.NE Lopt_fail
  b 2f
3:
  cmp x9,x8
  b.EQ 2f
  sub w1,w0,OP_Add
  cmp w1,OP_TestSne-OP_Add
  b.LS 2f
  .irp op,OP_Inc,OP_Dec,OP_Neg,SSAOP_SLOT,SSAOP_CONST,SSAOP_LABEL,SSAOP_JUMP,SSAOP_BUILTIN,OP_GetArrayLength,OP_GetNamedStr,OP_SetNamed
    cmp w0,\op
    b.EQ 2f
  .endr
  cbnz w0,Lopt_fail
2:
  subs x9,x9,1
  b.NE 1b
9:
  // A store through a computed receiver may only touch a shape disjoint
  // from all invariant objects and inherited data used after the store.
  ldr x0,[CTX,OPT_STORES]
  cbz x0,6f
  ldr x0,[CTX,OPT_LOOP]
  ldr x1,[CTX,OPT_BEGIN]
  orr x0,x0,x1
  cbz x0,6f
  mov x8,x28
1:
  opt_node x9,x8
  ldrb w0,[x9,NODE_OP]
  cmp w0,OP_SetNamedPoly
  b.NE 11f
  ldr x13,[x9,NODE_IMM]
  // A site can have only transitions, handled by OPT_ADDING below.
  ldurh w0,[x13,-2]
  cmp w0,OP_SetNamedAdd
  b.EQ 5f
  ldr w14,[x13,4]
  cbz x14,5f
  add x13,x13,IC_SET_KINDS
  b 12f
11:
  cmp w0,OP_SetNamedOwn
  b.NE 5f
  ldr w0,[x9,NODE_A]
  opt_node x0,x0
  ldrb w1,[x0,NODE_OP]
  cmp w1,SSAOP_DYNOBJ
  mov w2,SSAOP_CASE
  ccmp w1,w2,4,NE
  b.NE 5f
  add x13,x0,NODE_IMM
  mov x14,1
12:
  ldr x10,[x13],8
  mov x11,x28
2:
  opt_node x12,x11
  ldrb w0,[x12,NODE_OP]
  ldr x1,[x12,NODE_IMM]
  cmp w0,SSAOP_OBJECT
  b.EQ 3f
  cmp w0,OP_GetNamedProto
  b.NE 21f
  ldr x1,[x1,24]
  b 3f
21:
  cmp w0,SSAOP_CACHED
  mov w2,OP_GetNamedChain
  ccmp w0,w2,4,NE
  b.NE 4f
  ldr w2,[x1,4]
  ldr w3,[S,MEMBER_EPOCH]
  cmp w2,w3
  b.NE Lopt_fail
  ldr x1,[x1,32]
  ldr x1,[x1,IC_CHAIN_OWNER]
  cbz x1,Lopt_fail
  ldr x1,[x1,8]
3:
  cmp x1,x10
  b.EQ Lopt_mutate
4:
  subs x11,x11,1
  b.NE 2b
  subs x14,x14,1
  b.NE 12b
5:
  subs x8,x8,1
  b.NE 1b
6:
  // A call or shape transition ends assumptions about existing fields.
  ldr x0,[CTX,OPT_AREA]
  ldr x1,[CTX,OPT_ADDING]
  orr x0,x0,x1
  cbz x0,3f
  ldr x0,[CTX,OPT_REUSED]
  cbnz x0,Lopt_mutate
  mov x8,x28
1:
  opt_node x9,x8
  ldrb w0,[x9,NODE_OP]
  cmp w0,OP_GetNamedSame
  b.EQ 12f
  cmp w0,OP_GetNamedStr
  b.EQ Lopt_fail
  sub w1,w0,OP_GetNamedArray
  cmp w1,OP_GetNamedFn-OP_GetNamedArray
  b.LS 12f
  cmp w0,OP_GetNamedKind
  b.EQ 12f
  cmp w0,OP_LdaLate
  b.EQ 12f
  cmp w0,SSAOP_OBJECT
  b.EQ Lopt_mutate
  cmp w0,SSAOP_ARRAY
  b.EQ Lopt_mutate
  cmp w0,SSAOP_TARGET
  mov w1,SSAOP_BUILTIN
  ccmp w0,w1,4,NE
  b.NE 11f
12:
  ldrb w1,[x9,NODE_FLAGS]
  tst w1,1
  b.NE Lopt_mutate
11:
  cmp w0,SSAOP_CTOR
  b.NE 10f
  ldr w0,[x9,NODE_SNAP]
  cbz w0,Lopt_fail
  b 2f
10:
  cmp w0,OP_StaGlobal
  b.NE 13f
  ldr x1,[CTX,OPT_RETRY]
  cbz x1,Lopt_mutate
  b 2f
13:
  cmp w0,OP_StaContext
  b.NE 14f
  // The builder kept all context reads in place in a mutable region.
  ldr x1,[CTX,OPT_MUTABLE]
  cbz x1,Lopt_fail
  b 2f
14:
  cmp w0,OP_LdaGlobal
  mov w1,OP_LdaContext
  ccmp w0,w1,4,NE
  b.NE 2f
  ldrb w0,[x9,NODE_FLAGS]
  tbz w0,0,2f
  tst w0,4
  b.NE Lopt_fail
  and w0,w0,255-NODE_PRE
  strb w0,[x9,NODE_FLAGS]
2:
  subs x8,x8,1
  b.NE 1b
3:
  add x8,x28,1
  str x8,[CTX,OPT_FORK]
  mov x8,x28
Lopt_pass_node:
  opt_node x9,x8
  ldrb w10,[x9,NODE_OP]
  ldp w11,w12,[x9,NODE_A]
  cmp w10,SSAOP_EDGE
  b.NE 10f
  opt_node x0,x11
  ldrb w0,[x0,NODE_FLAGS]
  tbz w0,2,10f
  opt_mark x12,NODE_NUM
  // Propagate integer uses through loop-carried indices and bitwise inputs.
  tbz w0,6,10f
  tst w0,NODE_INDEX|NODE_LOW
  b.EQ 10f
  opt_mark x12,NODE_INDEX
10:
  // The walk ends at the first node that can start an arm or inner loop.
  sub w0,w10,SSAOP_SLOT
  cmp w0,64
  b.HS 101f
  mov x1,OPT_FORKS&0xffff
  movk x1,(OPT_FORKS>>16)&0xffff,lsl 16
  movk x1,OPT_FORKS>>32,lsl 32
  lsr x1,x1,x0
  tbz x1,0,101f
  str x8,[CTX,OPT_FORK]
101:
  // An index comes from an integer one below or above it.
  sub w0,w10,OP_Inc
  cmp w0,OP_Dec-OP_Inc
  b.HI 102f
  ldrb w0,[x9,NODE_FLAGS]
  tbz w0,3,102f
  opt_mark x11,NODE_INDEX
102:
  ssa_uses x9,5f
  ldrb w13,[x9,NODE_FLAGS]
  cmp w10,OP_Mul
  b.NE 21f
  // An invariant factor can be checked once. Unsigned 15-bit factors
  // need neither an overflow check nor a negative-zero check.
  mov x14,x11
  mov x15,x12
  mov w16,0
201:
  opt_node x0,x14
  ldrb w1,[x0,NODE_OP]
  cmp w1,SSAOP_SLOT
  b.NE 202f
  ldrb w1,[x0,NODE_FLAGS]
  tbnz w1,1,21f
  b 204f
202:
  cmp w1,OP_Sar
  b.EQ 204f
  // Guard computed row or column indices at the product.
  tbz w13,3,206f
  cmp w1,OP_LdaContext
  b.EQ 204f
  cmp w1,OP_BitOr
  ccmp w1,OP_Add,4,NE
  b.NE 206f
  cmp x15,0
  mov w1,1
  cinc w1,w1,EQ
  orr w16,w16,w1
  b 204f
206:
  cmp w1,SSAOP_CONST
  b.EQ 203f
  cmp w1,OP_BitAnd
  b.NE 21f
  ldr w0,[x0,NODE_B]
  opt_node x0,x0
  ldrb w1,[x0,NODE_OP]
  cmp w1,SSAOP_CONST
  b.NE 21f
203:
  ldr x1,[x0,NODE_IMM]
  mov x2,0x40e0000000000000
  cmp x1,x2
  b.HS 21f
204:
  cbz x15,205f
  mov x14,x15
  mov x15,0
  b 201b
205:
  str w16,[x9,NODE_IMM]
  // Select integer factors now, before the low-word use pass decides
  // which products need the narrow factor guards.
  ssa_mark_pair x26,x11,x12,NODE_INDEX
  opt_mark x8,NODE_SMALL
21:
  tbz w13,1,3f
  ssa_interval x14,x27,x8
  ldr w14,[x14,INTERVAL_MOVE]
  opt_mark x14,NODE_FULL
  // A conditional reduction feeds the numeric loop phi through a join.
  tbz w13,2,22f
  opt_node x15,x14
  ldrb w15,[x15,NODE_OP]
  cmp w15,SSAOP_SELECT
  b.NE 22f
  opt_mark x14,NODE_NUM
22:
  opt_node x15,x14
  ldrb w15,[x15,NODE_OP]
  sub w15,w15,OP_BitOr
  cmp w15,OP_Sar-OP_BitOr
  b.HI 3f
  opt_mark x8,NODE_INDEX
3:
  ldr w11,[x9,NODE_C]
  cbz x11,5f
  opt_mark x11,NODE_FULL
5:
  // A snapshot may expose the entire number, even for a bitwise use.
  ldr w11,[x9,NODE_SNAP]
  cbz w11,7f
  add x11,CTX,x11
  ldr w12,[x11,SNAP_COUNT]
6:
  cbz w12,7f
  ldrh w13,[x11,SNAP_ENTRIES+2]
  cbnz w13,61f
  ldr w13,[x11,SNAP_ENTRIES+4]
  opt_mark x13,NODE_FULL
61:
  add x11,x11,8
  sub w12,w12,1
  b 6b
7:
  subs x8,x8,1
  b.NE Lopt_pass_node

  // In loops with conditional effects, validate small integer globals
  // at entry and after each call. Only a global store can otherwise
  // change the binding inside the region.
  ldr x0,[CTX,OPT_LOOP]
  cbz x0,71f
  ldr x0,[CTX,OPT_MUTABLE]
  cbz x0,71f
  mov x8,x28
  mov w9,0
1:
  opt_node x0,x8
  ldrb w0,[x0,NODE_OP]
  cmp w0,OP_StaGlobal
  b.EQ 71f
  cmp w0,OP_Call
  cinc w9,w9,EQ
  cmp w9,2
  b.HI 71f
  subs x8,x8,1
  b.NE 1b
  ldr x10,[CTX,JIT_SP]
  ldr x10,[x10]
  add x11,CTX,0x3000
  add x11,x11,OPT_GLOBALS-0x3000
  mov x12,0
2:
  add x8,x8,1
  cmp x8,x28
  b.HI 7f
  opt_node x9,x8
  ldrb w0,[x9,NODE_OP]
  cmp w0,OP_LdaGlobal
  b.NE 2b
  ldrb w13,[x9,NODE_FLAGS]
  and w0,w13,NODE_PRE|NODE_PHI|NODE_NUM
  cmp w0,NODE_NUM
  b.NE 2b
  ldr x3,[x9,NODE_IMM]
  ldr x0,[x10,x3,lsl 3]
  ssa_int32
  b.NE 2b
  cmp w1,4096
  b.HS 2b
  mov x4,0
3:
  cmp x4,x12
  b.EQ 4f
  add x5,x11,x4,lsl 4
  ldr x5,[x5]
  cmp x5,x3
  b.EQ 5f
  add x4,x4,1
  b 3b
4:
  cmp x12,24
  b.HS 2b
  add x5,x11,x12,lsl 4
  stp x3,x0,[x5]
  add x12,x12,1
5:
  str x0,[x9,NODE_IMM]
  mov w1,SSAOP_CONST
  strb w1,[x9,NODE_OP]
  orr w13,w13,NODE_PRE
  strb w13,[x9,NODE_FLAGS]
  b 2b
7:
  str x12,[CTX,OPT_NGLOBALS]
71:
  // Method replacement retires code just like a change in layout.
  mov x24,0
Lopt_pass_next:
  add x24,x24,1
  cmp x24,x28
  b.HI Lopt_select_forms
  opt_node STA,x24
  ldrb w0,[STA,NODE_OP]
  cmp w0,SSAOP_BUILTIN
  b.NE 18f
  // Guard an inherited builtin through the prototype's validity
  // cell. The lookup still checks for own properties at its original PC.
  ldr w0,[STA,NODE_A]
  opt_node x1,x0
  ldrb w2,[x1,NODE_OP]
  sub w2,w2,OP_GetNamedArray
  cmp w2,OP_GetNamedFn-OP_GetNamedArray
  b.HI Lopt_pass_next
  ldr BCP,[x1,NODE_IMM]
  ldr x2,[BCP,32]
  ldr x3,[x2,IC_CHAIN_OWNER]
  sub x3,x3,S
  cmp x3,ARRAY_PROTO
  mov x4,FUNCTION_PROTO
  ccmp x3,x4,4,NE
  b.NE Lopt_pass_next
  bl Ljit_watch_chain
  cbz x0,Lopt_pass_next
  ldr x2,[BCP,32]
  ldr x2,[x2]
  ldr x2,[x2]
  sub x2,x2,JS_TAG
  ldr x1,[STA,NODE_IMM]
  cmp x1,x2
  b.NE Lopt_pass_next
  ldr w1,[STA,NODE_A]
  opt_mark x1,NODE_CHECKED
  ssa_drop STA
  b Lopt_pass_next
18:
  // A watched method can be constant even when the call stays out of line.
  cmp w0,SSAOP_TARGET
  mov w1,OP_Call
  ccmp w0,w1,4,NE
  b.NE Lopt_pass_next
  cmp w0,w1
  b.NE 180f
  ldr x0,[STA,NODE_IMM]
  ldrh w0,[x0]
  cmp w0,OP_SetKeyed
  b.EQ Lopt_pass_next
180:
  ldr w0,[STA,NODE_A]
  cbz w0,Lopt_pass_next
  opt_node x1,x0
  ldrb w2,[x1,NODE_OP]
  ldrb w3,[x1,NODE_FLAGS]
  tbnz w3,2,Lopt_pass_next
  // A case already checked the receiver. For a new receiver, fuse
  // the prototype check with the preceding shape guard.
  cmp w2,SSAOP_CACHED
  b.EQ 20f
  cmp w2,OP_GetNamedChain
  b.NE 19f
  // Hoisted lookups on the same receiver share its prototype check.
  ldr w2,[x1,NODE_A]
  opt_node x4,x2
  ldrb w3,[x4,NODE_OP]
  cmp w3,SSAOP_OBJECT
  b.NE Lopt_pass_next
  ldrb w3,[x4,NODE_FLAGS]
  tbz w3,6,20f
  add x3,CTX,OPT_KEYS
  ldr x3,[x3,x2,lsl 3]
  ldr x4,[x1,NODE_IMM]
  ldr x4,[x4,16]
  cmp x3,x4
  b.NE Lopt_pass_next
  b 20f
19:
  cmp w2,SSAOP_CHAIN
  b.NE Lopt_pass_next
  tbnz w3,6,20f
  ldr w2,[x1,NODE_A]
  add w3,w2,1
  cmp w3,w0
  b.NE Lopt_pass_next
  opt_node x2,x2
  ldrb w3,[x2,NODE_OP]
  cmp w3,SSAOP_DYNOBJ
  b.NE Lopt_pass_next
  ldr w2,[x2,NODE_SNAP]
  ldr w3,[x1,NODE_SNAP]
  cmp w2,w3
  b.NE Lopt_pass_next
20:
  ldr BCP,[x1,NODE_IMM]
  ldr x2,[BCP,32]
  ldr x2,[x2,IC_CHAIN_OWNER]
  sub x2,x2,S
  cmp x2,COMPACT_SIZE
  b.LO Lopt_pass_next
  bl Ljit_watch_chain
  cbz x0,Lopt_pass_next
  ldr w0,[STA,NODE_A]
  ldr x1,[STA,NODE_IMM]
  ldrb w2,[STA,NODE_OP]
  cmp w2,OP_Call
  b.NE 21f
  ldur x1,[x1,6]
  cbz x1,Lopt_pass_next
  tbnz x1,63,Lopt_pass_next
21:
  bl Lopt_method_target
  cbz x0,Lopt_pass_next
  ldr w1,[STA,NODE_A]
  opt_node x1,x1
  ldr w2,[x1,NODE_A]
  cbz w2,7f
  ldrb w3,[x1,NODE_FLAGS]
  tbnz w3,6,7f
  ldr x3,[BCP,16]
  add x4,CTX,OPT_KEYS
  str x3,[x4,x2,lsl 3]
  opt_mark x2,NODE_CHECKED
7:
  mov w2,SSAOP_CONST
  strb w2,[x1,NODE_OP]
  mov w2,NODE_PRE
  strb w2,[x1,NODE_FLAGS]
  str wzr,[x1,NODE_A]
  str wzr,[x1,NODE_SNAP]
  str x0,[x1,NODE_IMM]
  ldrb w0,[STA,NODE_OP]
  cmp w0,OP_Call
  b.EQ Lopt_pass_next
  ssa_drop STA
  // Keep the empty guard out of the loop header.
  strb w2,[STA,NODE_FLAGS]
  b Lopt_pass_next

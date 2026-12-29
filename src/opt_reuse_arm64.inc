// Reuse named fields, globals and shape guards on every path that they
// dominate. Follow the nodes in id order with a list of facts. A fork records
// its length, and an arm or a join cuts the list back to the facts of all its
// predecessors. A write drops the values it can change for good.
// A loop keeps what is known about the values themselves. Short-circuit
// forms start again with an empty list.
// In:  x26 = nodes, x27 = intervals, x28 = count
// Out: OPT_CELLS = byte map of guards whose receiver is a known object
// Clobbers: x0-x17, x19, x23, x24 and flags
// Preserves: x26-x28
#define FACT_KIND   0     // zero after a write
#define FACT_BASE   4     // receiver id
#define FACT_NAME    8     // property key, binding slot or shape
#define FACT_VALUE  16
#define FACT_SHIFT  5
#define FACT_LIMIT  256
#define FACT_CELL   1
#define FACT_LOAD   2
#define FACT_GLOBAL 3
#define FACT_SHAPE  4
#define FACT_ARRAY  5     // an array with the usual prototype
#define FACT_LIST   6     // an array of this script, or a typed array with elements of kind FACT_NAME
#define REUSE_ALIAS 0     // four words per node
#define REUSE_FACTS 4     // list length at a select
#define REUSE_USES  8
#define REUSE_FREED 12    // guard that lost a use
#define REUSE_SHIFT 4

// Append a fact with w1 = receiver, x2 = key, w3 = value. A full list only
// loses facts. Clobbers x0 and flags.
.macro reuse_add kind
  cmp w24,FACT_LIMIT
  b.HS 981f
  add x0,x11,x24,lsl FACT_SHIFT
  add w24,w24,1
  mov w4,\kind
  stp w4,w1,[x0]
  stp x2,x3,[x0,FACT_NAME]
981:
.endm

// Find x0 = the fact with w1 = receiver and x2 = key, or branch to miss.
// Clobbers x4, x5 and flags.
.macro reuse_find kind,miss
  add x0,x11,x24,lsl FACT_SHIFT
  mov w4,\kind
981:
  cmp x0,x11
  b.LS \miss
  sub x0,x0,1<<FACT_SHIFT
  ldp w5,w6,[x0]
  cmp w5,w4
  ccmp w6,w1,0,EQ
  ldr x5,[x0,FACT_NAME]
  ccmp x5,x2,0,EQ
  b.NE 981b
.endm

Lopt_reuse:
  str xzr,[CTX,OPT_CELLS]
  ldr x0,[CTX,OPT_MUTABLE]
  cbz x0,Lreuse_done
  add x8,x28,1
  mov x9,(1<<REUSE_SHIFT)+8+1
  mul x0,x8,x9
  bl Ljit_alloc
  mov STA,x0
  // The cut list and the byte map follow the node table.
  add x12,STA,x8,lsl REUSE_SHIFT
  add x15,x12,x8,lsl 3
  str x15,[CTX,OPT_CELLS]
  add x1,x15,x8
1:
  str xzr,[x0],8
  cmp x0,x1
  b.LO 1b
  mov x0,FACT_LIMIT<<FACT_SHIFT
  bl Ljit_alloc
  mov x11,x0
  add x14,CTX,OPT_KEYS
  mov x24,0
  mov x13,0
  mov BCP,1
Lreuse_node:
  opt_node x9,BCP
  .irp input,NODE_A,NODE_B,NODE_C
    ldr w0,[x9,\input]
    cbz w0,972f
    add x1,STA,x0,lsl REUSE_SHIFT
    ldr w2,[x1,REUSE_ALIAS]
    cbz w2,971f
    str w2,[x9,\input]
    add x1,STA,x2,lsl REUSE_SHIFT
971:
    ldr w2,[x1,REUSE_USES]
    add w2,w2,1
    str w2,[x1,REUSE_USES]
972:
  .endr
  ldrb w10,[x9,NODE_OP]
  ldrb w0,[x9,NODE_FLAGS]
  ldr w1,[x9,NODE_A]
  ldr x2,[x14,BCP,lsl 3]
  tbnz w0,0,Lreuse_next
  cmp w10,OP_GetNamedOwn
  b.EQ Lreuse_field
  cmp w10,OP_GetNamedSame
  b.EQ Lreuse_load
  cmp w10,OP_LdaGlobal
  b.EQ Lreuse_global
  cmp w10,OP_GetNamedArray
  b.EQ Lreuse_array
  cmp w10,OP_SetNamedOwn
  b.EQ Lreuse_store
  cmp w10,OP_SetNamedPoly
  b.EQ Lreuse_store
  cmp w10,OP_New
  b.EQ Lreuse_new
  .irp op,OP_IterOpen,OP_GetArrayLength,OP_GetTypedField,SSAOP_AT
    cmp w10,\op
    b.EQ Lreuse_list
  .endr
  cmp w10,SSAOP_SLOT
  b.LO Lreuse_plain
  cmp w10,SSAOP_SELECT
  b.EQ Lreuse_fork
  cmp w10,SSAOP_CASE
  b.EQ Lreuse_case
  cmp w10,SSAOP_DYNOBJ
  b.EQ Lreuse_shape
  cmp w10,SSAOP_SHAPES
  b.EQ Lreuse_shapes
  cmp w10,SSAOP_PICK
  b.EQ Lreuse_pick
  cmp w10,SSAOP_DISPATCH
  b.EQ Lreuse_cell
  cmp w10,SSAOP_JOIN
  b.EQ Lreuse_join
  cmp w10,SSAOP_BOOL
  b.EQ Lreuse_bool
  cmp w10,SSAOP_INTRINSIC
  b.EQ Lreuse_intrinsic
  cmp w10,SSAOP_ELSE
  b.NE 1f
  ldr x0,[x9,NODE_IMM]
  b Lreuse_arm
1:
  cmp w10,SSAOP_INNER
  b.EQ Lreuse_loop
  ldr x0,[x9,NODE_IMM]
  cmp w10,SSAOP_REPEAT
  b.EQ Lreuse_arm
  .irp op,SSAOP_LABEL,SSAOP_COND,SSAOP_SKIP,SSAOP_MEETUP,SSAOP_FILTER
    cmp w10,\op
    b.EQ Lreuse_reset
  .endr
  b Lreuse_next

// Bytecodes that cannot run user code or write a named field.
Lreuse_plain:
  cbz w10,Lreuse_next
  sub w0,w10,OP_Add
  cmp w0,OP_Neg-OP_Add
  b.LS Lreuse_next
  sub w0,w10,OP_TestEqAny
  cmp w0,OP_TestSneAny-OP_TestEqAny
  b.LS Lreuse_next
  .irp op,OP_AddAny,OP_Debug,OP_IterOpen,OP_JmpArrays,OP_ToNumeric,SSAOP_LOOKUP,OP_BitAndAny,OP_Return,OP_Not,OP_GetKeyed,OP_SetKeyed,OP_GetArrayLength,OP_LdaContext,OP_GetNamedArray,OP_GetNamedOne,OP_GetNamedFn,OP_GetNamedStr,OP_GetNamedKind,OP_GetNamedChain,OP_GetNamedProto,OP_IsNumber,OP_IsType,OP_GetPrivate,OP_IterNext,OP_BindNext,OP_GetTypedField
    cmp w10,\op
    b.EQ Lreuse_next
  .endr
Lreuse_effect:
  // Keep only what is known about the values themselves.
  mov x0,x11
  add x1,x11,x24,lsl FACT_SHIFT
1:
  cmp x0,x1
  b.HS Lreuse_next
  ldr w2,[x0]
  cmp w2,FACT_CELL
  ccmp w2,FACT_LIST,4,NE
  csel w2,w2,wzr,EQ
  str w2,[x0],1<<FACT_SHIFT
  b 1b
// Every value that changes in a loop has its own node at the header.
Lreuse_loop:
  add x0,STA,BCP,lsl REUSE_SHIFT
  str w24,[x0,REUSE_FACTS]
  b Lreuse_effect
Lreuse_reset:
  mov x3,0
  b Lreuse_cut
Lreuse_fork:
  add x0,STA,BCP,lsl REUSE_SHIFT
  str w24,[x0,REUSE_FACTS]
  b Lreuse_next
Lreuse_bool:
  ldr w0,[x9,NODE_BASE]
  cbz w0,Lreuse_next
  b Lreuse_reset
Lreuse_join:
  ldr x0,[x9,NODE_IMM]
  cmp x0,0
  cneg x0,x0,LT
  b.NE Lreuse_arm
Lreuse_result:
  // The last arm of a dispatch names its result.
  ldurb w0,[x9,NODE_OP-NODE_SIZE]
  cmp w0,SSAOP_EDGE
  b.NE Lreuse_reset
  ldur w0,[x9,NODE_A-NODE_SIZE]
Lreuse_arm:
  // x0 = select of the fork or loop header. Cuts after it can belong to
  // an inner exit.
  cmp x0,BCP
  b.HS Lreuse_reset
  opt_node x1,x0
  ldrb w1,[x1,NODE_OP]
  cmp w1,SSAOP_SELECT
  mov w2,SSAOP_INNER
  ccmp w1,w2,4,NE
  b.NE Lreuse_reset
  add x1,STA,x0,lsl REUSE_SHIFT
  ldr w3,[x1,REUSE_FACTS]
  mov x4,x13
1:
  cbz x4,Lreuse_cut
  sub x4,x4,1
  add x5,x12,x4,lsl 3
  ldp w1,w2,[x5]
  cmp w1,w0
  b.LS Lreuse_cut
  cmp w2,w3
  csel w3,w2,w3,LO
  b 1b
Lreuse_cut:
  cmp w3,w24
  csel w24,w3,w24,LO
  add x5,x12,x13,lsl 3
  stp w23,w24,[x5]
  add x13,x13,1
  cmp w10,SSAOP_CASE
  b.NE Lreuse_next
  ldr w1,[x9,NODE_A]
  b Lreuse_cell
Lreuse_case:
  ldurb w0,[x9,NODE_OP-NODE_SIZE]
  cmp w0,SSAOP_EDGE
  b.EQ Lreuse_result
Lreuse_cell:
  bl Lreuse_receiver
  b Lreuse_next
Lreuse_intrinsic:
  ldr x0,[x9,NODE_IMM]
  cmp x0,ArrayCtor
  b.NE Lreuse_next
  mov w1,w23
  b 1f
// Only a call can change the prototype of an array.
Lreuse_array:
  mov x2,0
  reuse_find FACT_ARRAY,1f
  mov w0,1
  strb w0,[x15,BCP]
  b Lreuse_next
1:
  mov x2,0
  mov x3,0
  reuse_add FACT_ARRAY
  b Lreuse_next
// Mark a read of a list whose receiver passed the same check before.
Lreuse_list:
  ldr x2,[x9,NODE_IMM]
  cbz x2,2f
  cmp x2,SSA_TYPED_KINDS
  b.HI Lreuse_next
  cmp w10,OP_GetTypedField
  mov w0,SSAOP_AT
  ccmp w10,w0,4,NE
  b.NE Lreuse_next
2:
  reuse_find FACT_LIST,1f
  mov w0,1
  strb w0,[x15,BCP]
  b Lreuse_next
1:
  mov x3,0
  reuse_add FACT_LIST
  b Lreuse_next
Lreuse_new:
  mov w1,w23
  bl Lreuse_receiver
  strb wzr,[x15,BCP]
  b Lreuse_next

Lreuse_shape:
  bl Lreuse_receiver
  // A lookup fuses its prototype check with the guard in front of it.
  ldrb w0,[x9,NODE_FLAGS]
  tbnz w0,6,Lreuse_next
  ldrb w0,[x9,NODE_SIZE+NODE_OP]
  ldr w3,[x9,NODE_SIZE+NODE_A]
  cmp w0,SSAOP_CHAIN
  ccmp w3,w23,0,EQ
  b.EQ Lreuse_next
  ldr x2,[x9,NODE_IMM]
  reuse_find FACT_SHAPE,1f
  ldr w3,[x0,FACT_VALUE]
  b Lreuse_replace
1:
  mov x3,BCP
  reuse_add FACT_SHAPE
  b Lreuse_next
// Equal lists of shapes select the same storage.
Lreuse_shapes:
  bl Lreuse_receiver
  ldr x2,[x9,NODE_IMM]
  add x0,x11,x24,lsl FACT_SHIFT
1:
  cmp x0,x11
  b.LS 3f
  sub x0,x0,1<<FACT_SHIFT
  ldp w4,w5,[x0]
  cmp w4,FACT_SHAPE
  ccmp w5,w1,0,EQ
  b.NE 1b
  ldr x3,[x0,FACT_VALUE]
  opt_node x4,x3
  ldrb w4,[x4,NODE_OP]
  cmp w4,SSAOP_SHAPES
  b.NE 1b
  ldr x4,[x0,FACT_NAME]
  mov x5,x2
  ldr x6,[x4]
  ldr x7,[x5]
  cmp x6,x7
  b.NE 1b
2:
  ldr x7,[x4,16]
  ldr x8,[x5,16]
  cmp x7,x8
  b.NE 1b
  add x4,x4,40
  add x5,x5,40
  subs x6,x6,1
  b.NE 2b
  b Lreuse_replace
3:
  mov x3,BCP
  reuse_add FACT_SHAPE
  b Lreuse_next

Lreuse_global:
  ldr x2,[x9,NODE_IMM]
  mov w1,0
  reuse_find FACT_GLOBAL,1f
  ldr w3,[x0,FACT_VALUE]
  b Lreuse_value
1:
  mov x3,BCP
  reuse_add FACT_GLOBAL
  b Lreuse_next
Lreuse_pick:
  bl Lreuse_receiver
  ldr x2,[x14,BCP,lsl 3]
  b Lreuse_load
Lreuse_field:
  opt_node x3,x1
  ldrb w0,[x3,NODE_OP]
  cmp w0,SSAOP_DYNOBJ
  mov w4,SSAOP_SHAPES
  ccmp w0,w4,4,NE
  mov w4,SSAOP_CASE
  ccmp w0,w4,4,NE
  b.NE Lreuse_next
  ldr w1,[x3,NODE_A]
Lreuse_load:
  cbz x2,Lreuse_next
  reuse_find FACT_LOAD,1f
  ldr w3,[x0,FACT_VALUE]
  b Lreuse_value
1:
  mov x3,BCP
  reuse_add FACT_LOAD
  b Lreuse_next
// w3 = earlier value. It must pass the numeric checks of this use.
Lreuse_value:
  ldrb w0,[x9,NODE_FLAGS]
  and w0,w0,NODE_NUM|NODE_INDEX
  opt_node x4,x3
  ldrb w5,[x4,NODE_FLAGS]
  bics wzr,w0,w5
  b.EQ Lreuse_replace
  ldrb w5,[x4,NODE_OP]
  cmp w5,SSAOP_CONST
  b.NE Lreuse_next
  ldr x5,[x4,NODE_IMM]
  mov x6,JS_TAG
  cmp x5,x6
  b.HS Lreuse_next
  ldrb w5,[x4,NODE_FLAGS]
  orr w5,w5,w0
  strb w5,[x4,NODE_FLAGS]
Lreuse_replace:
  add x0,STA,BCP,lsl REUSE_SHIFT
  str w3,[x0,REUSE_ALIAS]
  ldr w1,[x9,NODE_A]
  cbz w1,1f
  add x0,STA,x1,lsl REUSE_SHIFT
  ldr w2,[x0,REUSE_USES]
  sub w2,w2,1
  mov w4,1
  stp w2,w4,[x0,REUSE_USES]
1:
  strb wzr,[x15,BCP]
  ssa_drop x9
  b Lreuse_next

// An object keeps its other fields, and an existing field its shape.
Lreuse_store:
  mov x8,0
  mov w16,w1
  opt_node x3,x1
  cmp w10,OP_SetNamedOwn
  b.NE 1f
  ldr w16,[x3,NODE_A]
  b 3f
1:
  ldrb w0,[x9,NODE_FLAGS]
  tbnz w0,6,2f
  bl Lreuse_receiver
  ldr x2,[x14,BCP,lsl 3]
2:
  ldr x3,[x9,NODE_IMM]
  ldurh w0,[x3,-2]
  cmp w0,OP_SetNamedAdd
  b.EQ 21f
  ldr x8,[x3,IC_SET_ADD]
  b 3f
21:
  mov x8,x3
3:
  // x8 = transitions, which end the facts about shapes.
  mov x0,x11
  add x3,x11,x24,lsl FACT_SHIFT
4:
  cmp x0,x3
  b.HS 7f
  ldr w4,[x0]
  cmp w4,FACT_LOAD
  b.NE 5f
  cbz x2,6f
  ldr x5,[x0,FACT_NAME]
  cmp x5,x2
  b.EQ 6f
5:
  cmp w4,FACT_SHAPE
  ccmp x8,0,4,EQ
  b.EQ 61f
6:
  str wzr,[x0]
61:
  add x0,x0,1<<FACT_SHIFT
  b 4b
7:
  cbz x2,Lreuse_next
  mov w1,w16
  ldr w3,[x9,NODE_B]
  reuse_add FACT_LOAD
  b Lreuse_next

// Mark a guard whose receiver passed an object check before. Otherwise
// this guard gives the check. In: w1 = receiver. Clobbers x0, x2-x6.
Lreuse_receiver:
  mov x2,0
  reuse_find FACT_CELL,1f
  mov w0,1
  strb w0,[x15,BCP]
  ret
1:
  mov x3,0
  reuse_add FACT_CELL
  ret

Lreuse_next:
  add x23,x23,1
  cmp x23,x28
  b.LS Lreuse_node

  // Exits and loop edges can name a replaced value too.
  mov x8,x28
  mov w7,0
1:
  opt_node x9,x8
  ssa_interval x0,x27,x8
  ldr w1,[x0,INTERVAL_MOVE]
  add x2,STA,x1,lsl REUSE_SHIFT
  ldr w2,[x2,REUSE_ALIAS]
  cbz w2,2f
  str w2,[x0,INTERVAL_MOVE]
2:
  add x0,STA,x8,lsl REUSE_SHIFT
  ldp w1,w2,[x0,REUSE_USES]
  cbz w2,3f
  cbnz w1,3f
  ldrb w1,[x9,NODE_OP]
  cmp w1,SSAOP_DYNOBJ
  mov w2,SSAOP_SHAPES
  ccmp w1,w2,4,NE
  b.NE 3f
  mov x3,x9
  ssa_drop x3
3:
  ldr w0,[x9,NODE_SNAP]
  cbz w0,6f
  cmp w0,w7
  b.EQ 6f
  mov w7,w0
  add x0,CTX,x0
  ldr w1,[x0,SNAP_COUNT]
  add x0,x0,SNAP_ENTRIES
4:
  cbz w1,6f
  ldrh w2,[x0,2]
  cbnz w2,5f
  ldr w2,[x0,4]
  add x2,STA,x2,lsl REUSE_SHIFT
  ldr w2,[x2,REUSE_ALIAS]
  cbz w2,5f
  str w2,[x0,4]
5:
  add x0,x0,8
  sub w1,w1,1
  b 4b
6:
  subs x8,x8,1
  b.NE 1b
Lreuse_done:

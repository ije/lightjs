// Accessors of a site that has seen several layouts, see interp_ways_arm64.
// Each case gets an arm like the methods of a polymorphic call, with the
// receiver as the only argument, or the value of an assignment behind it. The
// record in OPT_MCALL then has all fields up to ARM_BYTES.

// List the cases of a record that still have their accessor, the first last.
// In:  x9 = record
// Out: x2 = count, x4 = OPT_CASES
// Clobbers: x0, x1, x3, x5, x6 and flags
Lopt_live_ways:
  add x4,CTX,0x3000
  add x4,x4,OPT_CASES-0x3000
  ldr w3,[x9]
  add x5,x9,WAYS_CASES
  mov x0,WAY_BYTES
  madd x5,x3,x0,x5
  ldr w6,[S,MEMBER_EPOCH]
  mov x2,0
1:
  sub x5,x5,WAY_BYTES
  ldp w0,w1,[x5]
  uxth w0,w0
  cmp w0,OP_GetNamedOwn
  ccmp w1,w6,4,NE
  b.NE 2f
  str x5,[x4,x2,lsl 3]
  add x2,x2,1
2:
  subs w3,w3,1
  b.NE 1b
  ret

// The same for a site, to tell if it has any.
// In:  x0 = record
// Out: x0 = 0 if there is no such case, else the record
// Clobbers: x1, x2 and flags
Lopt_any_way:
  stp x9,x30,[sp,-48]!
  stp x3,x4,[sp,16]
  stp x5,x6,[sp,32]
  mov x9,x0
  bl Lopt_live_ways
  cmp x2,0
  csel x0,x9,xzr,NE
  ldp x5,x6,[sp,32]
  ldp x3,x4,[sp,16]
  ldp x9,x30,[sp],48
  ret

// In: BCP = GetNamed or SetNamed, w24 = value to store, x9 = record of the site
Lopt_ways:
  mov x0,BCP
  bl Lopt_excluded
  b.EQ Lopt_invoke
  .irp state,OPT_MCALL,OPT_RECORD,JIT_TRY
    ldr x0,[CTX,\state]
    cbnz x0,Lopt_invoke
  .endr
  ldr x0,[CTX,OPT_DEPTH]
  cmp x0,4
  b.HS Lopt_invoke
  ldr x0,[CTX,OPT_MUTABLE]
  cbz x0,Lopt_mutate
  bl Lopt_live_ways
  cbz x2,Lopt_invoke
  // Repeated exits without a new case leave the call to the runtime.
  ldr w0,[x9,IC_POLY_TRIED]
  add w1,w2,TRIED_LIMIT
  cmp w0,w1
  b.EQ Lopt_invoke
  add x9,x9,IC_POLY_TRIED
  bl Lopt_consume_site
  stp x2,x4,[sp,-16]!
  bl Lopt_checkpoint
  mov x0,ARM_BYTES
  bl Ljit_alloc
  mov x9,x0
  ldp x2,x4,[sp],16
  ldr x0,[CTX,OPT_DEPTH]
  stp BCP,x0,[x9,ARM_SITE]
  sub x2,x2,1
  add x0,x4,x2,lsl 3
  stp x0,x4,[x9,ARM_CASE]
  ldr x0,[CTX,OPT_RESTART]
  str x0,[x9,ARM_SNAPSHOT]
  str w24,[x9,ARM_VALUE]
  bl Lopt_operand
  str x0,[x9,ARM_RECEIVER]
  str w0,[x9,ARM_CALLEE+4]
  str x9,[CTX,OPT_MCALL]
  cbz x2,Lopt_way_arm
  mov w0,SSAOP_SELECT
  mov x4,0
  bl Lopt_input
  str x0,[x9,ARM_SELECT]

// In: x9 = record of the arms
Lopt_way_arm:
  ldr x0,[x9,ARM_SNAPSHOT]
  str x0,[CTX,OPT_RESTART]
  str x0,[CTX,OPT_SNAPSHOT]
  ldr w24,[x9,ARM_VALUE]
  ldr x1,[x9,ARM_RECEIVER]
  ldr x4,[x9,ARM_CASE]
  ldr x4,[x4]
  bl Lopt_case_node
  str x0,[x9,ARM_GUARD]
  str x4,[x9,ARM_WAY]
  ldp x1,x2,[x9,ARM_CASE]
  cmp x1,x2
  b.NE 1f
  opt_mark x0,NODE_CHECKED
1:
  bl Lopt_way_target
  cbz x11,Lopt_invoke
  ldr x0,[x11,FNDESC_CONSTS]
  ldr x0,[x0,CODE_HDR_HANDLERS]
  cbnz x0,Lopt_invoke
  ldrh w0,[BCP]
  cmp w0,OP_SetNamed
  b.NE 2f
  opt_plain_setter x11,Lopt_invoke
2:
  mov x4,x11
  ldr x14,[CTX,OPT_MUTABLE]
  b Lopt_inline_body

// The only case needs no join.
// In: x9 = record of the arms, w24 = result
Lopt_only_way:
  str xzr,[CTX,OPT_MCALL]
// The value of an assignment does not depend on its setter.
Lopt_way_result:
  ldrh w0,[BCP]
  cmp w0,OP_SetNamed
  b.NE Lopt_next
  ldr w24,[x9,ARM_VALUE]
  b Lopt_next

// Find the code of the accessor of an arm. That of a setter is in a descriptor,
// so its lookup takes a chain record of the arena.
// In:  BCP = instruction, x4 = case, x9 = record of the arms
// Out: x11 = descriptor or 0
// Clobbers: x0-x8, x10, x12-x17 and flags
Lopt_way_target:
  ldrh w0,[x4,WAY_OP]
  cmp w0,OP_GetNamedChain
  b.EQ 1f
  ldr x0,[x4,WAY_CELL]
  add x11,S,x0
  cmp x0,0
  csel x11,x11,xzr,NE
  ret
1:
  stp x30,x9,[sp,-16]!
  ldrh w0,[BCP]
  cmp w0,OP_SetNamed
  b.NE 2f
  str BCP,[sp,-16]!
  sub BCP,x4,2
  bl Lopt_setter_chain
  ldr BCP,[sp],16
  mov x11,0
  cbz x0,3f
  mov w1,OP_GetNamedChain
  add x4,x0,2
  strh w1,[x4,WAY_OP]
  ldr x9,[sp,8]
  str x4,[x9,ARM_WAY]
2:
  bl Lopt_chain_target
3:
  ldp x30,x9,[sp],16
  ret

// The body can run in place.
// In: BCP = instruction, x4 = descriptor, x9 = record of the arms, x16 = loop
//     in the body
Lopt_way_body:
  cbnz x16,Lopt_invoke
  mov x11,x4
  ldr x4,[x9,ARM_WAY]
  ldrh w0,[x4,WAY_OP]
  cmp w0,OP_GetNamedChain
  b.NE 1f
  mov w0,SSAOP_CACHED
  bl Lopt_input
  b 2f
1:
  ldr x1,[x9,ARM_GUARD]
  ldr w4,[x4,WAY_OFFSET]
  mov w0,OP_GetNamedOwn
  bl Lopt_unary
  bl Lopt_name
  bl Lopt_accessor_name
2:
  str w0,[x9,ARM_CALLEE]
  mov x1,x0
  mov x4,x11
  mov w0,SSAOP_TARGET
  bl Lopt_unary
  // Lopt_inline finds the two ids below the arguments at this index.
  add x10,x9,ARM_VALUE
  sub x10,x10,STA
  asr x10,x10,2
  ldr w24,[x9,ARM_VALUE]
  ldrh w28,[BCP]
  b Lopt_inline

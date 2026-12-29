// Properties with a bytecode getter or setter. The lookup has the form of a
// GetNamedChain or GetNamedOne that finds the function. Its body then runs in
// place like that of a method. The frame of the body lies below the registers
// of the function with the access. A setter only runs in place if nothing uses
// the value of the assignment, as an exit in its body returns another value.
#define ACCESS_DESC   0
#define ACCESS_LOOP   8     // loop in the body and the count of its jumps
#define ACCESS_JUMPS  16
#define ACCESS_CALLEE 24    // ids of the function and the receiver
#define ACCESS_VALUE  36    // id of the value to store, the first argument
#define ACCESS_SITE   40    // address of the instruction
#define ACCESS_SIZE   48
// With these bits, the name of a property is that of its getter or setter.
#define ACCESS_GETTER_NAME (1<<48)
#define ACCESS_SETTER_NAME (1<<50)

// Find the code of a getter or setter that the objects of a site own.
// In:  x0 = GetNamed or SetNamed
// Out: x0 = descriptor or 0
// Clobbers: x1, x2 and flags
Lopt_own_accessor:
  ldur x1,[x0,10]
  ldur x2,[x0,26]
  lsr x1,x1,48
  bic x1,x1,OUTLINE_KIND-SHAPE_KIND
  cmp x1,ATTR_KIND
  ccmp x2,0,0,EQ
  ldur w1,[x0,6]
  ccmp w1,0,4,EQ
  add x0,S,x1
  csel x0,x0,xzr,NE
  ret

// In:  BCP = GetNamed
// Out: x0 = accessor cell, the descriptor of an own getter, or 0 if the site
//      has not cached one
// Clobbers: x1, x2 and flags
Lopt_accessor:
  mov x0,BCP
// The same for the GetNamed at x0.
Lopt_accessor_at:
  ldur x1,[x0,2+WAYS_GET]
  cbz x1,3f
  mov x0,x1
  b Lopt_any_way
3:
  stp x0,x30,[sp,-16]!
  bl Lopt_own_accessor
  cmp x0,0
  ldp x1,x30,[sp],16
  b.NE 2f
  mov x0,x1
  ldur w1,[x0,6]
  ldr w2,[S,MEMBER_EPOCH]
  cmp w1,w2
  b.NE 1f
  ldur x1,[x0,10]
  sub x2,x1,SetCtor
  cmp x2,MapCtor-SetCtor
  b.LS Lopt_size_site
  ldur x0,[x0,26]
  // Receivers with only symbols have no layout. Their read is a call.
  cbz x1,2f
  sub x2,x1,ACCESSOR_ONE
  cmp x2,ACCESSOR_HOME-ACCESSOR_ONE
  b.LS 2f
  lsr x1,x1,48
  sub x1,x1,SHAPE_KIND
  cmp x1,OUTLINE_KIND-SHAPE_KIND
  b.LS 2f
1:
  mov x0,0
2:
  ret

// In:  BCP = SetNamed
// Out: x0 = accessor cell of a cached setter, the descriptor of an own one, or
//      0 if there is none that can run in place
// Clobbers: x1-x3, x5, x6 and flags
Lopt_setter:
  mov x0,BCP
  ldr x1,[CTX,OPT_DESC]
// The same for the SetNamed at x0 in the function with descriptor x1.
Lopt_setter_at:
  stp x0,x1,[sp,-32]!
  str x30,[sp,16]
  ldur x5,[x0,2+WAYS_SET]
  cbz x5,3f
  mov x0,x5
  bl Lopt_any_way
  mov x5,x0
  ldr x30,[sp,16]
  ldp x0,x1,[sp],32
  cbz x5,9f
  b 2f
3:
  bl Lopt_own_accessor
  mov x5,x0
  ldr x30,[sp,16]
  ldp x0,x1,[sp],32
  cbnz x5,2f
  ldur w2,[x0,6]
  ldr w3,[S,MEMBER_EPOCH]
  cmp w2,w3
  b.NE 9f
  ldur x2,[x0,10]
  lsr x2,x2,48
  sub x2,x2,SHAPE_KIND
  cmp x2,OUTLINE_KIND-SHAPE_KIND
  b.HI 9f
  ldur x5,[x0,26]
  cbz x5,9f
  ldr x2,[x5,PROP_FLAGS]
  tbz x2,0,9f
2:
  mov x3,x0
  mov x0,x1
  ldr x6,[CTX,JIT_DESC]
  ldp x1,x2,[CTX,JIT_LWORDS]
  cmp x0,x6
  b.EQ 1f
  str x30,[sp,-16]!
  bl Lopt_live_sets
  ldr x30,[sp],16
1:
  // Look for the accumulator behind the instruction.
  ldr x6,[x0,FNDESC_CODE]
  sub x3,x3,x6
  add x3,x3,IC_SET+2
  lsr x3,x3,1
  mul x3,x3,x1
  add x2,x2,x3,lsl 3
  ldr x6,[x0,FNDESC_FRAME]
  lsr x6,x6,3
  lsr x3,x6,6
  ldr x3,[x2,x3,lsl 3]
  lsr x3,x3,x6
  tst x3,1
  csel x0,x5,xzr,EQ
  ret
9:
  mov x0,0
  ret

// Test if a setter has one ordinary parameter. Clobbers: x0, x1 and flags
.macro opt_plain_setter desc,miss
  ldr x0,[\desc,FNDESC_NPARAMS]
  cmp x0,1
  b.NE \miss
  ldr x0,[\desc,FNDESC_CODE]
  ldrh w0,[x0]
  cmp w0,OP_SaveArgs
  mov w1,OP_RestArgs
  ccmp w0,w1,4,NE
  b.EQ \miss
.endm

// In: BCP = SetNamed, w24 = id of the value, x0 = result of Lopt_setter
Lopt_set_accessor:
  cbz x24,Lopt_fail
  ldur x9,[BCP,2+WAYS_SET]
  cbnz x9,Lopt_ways
  ldur x1,[BCP,26]
  mov x11,x0
  cbz x1,1f
  ldr x0,[x0,PROP_SETTER]
  bl Lopt_function_target
  cbz x11,Lopt_invoke
1:
  opt_plain_setter x11,Lopt_invoke
  b Lopt_inline_accessor

// In: BCP = GetNamed, x0 = result of Lopt_accessor
Lopt_get_accessor:
  ldur x9,[BCP,2+WAYS_GET]
  cbnz x9,Lopt_ways
  ldur x1,[BCP,26]
  mov x11,x0
  cbz x1,Lopt_inline_accessor
  ldur x1,[BCP,10]
  cbz x1,Lopt_invoke
  sub x1,x1,SetCtor
  cmp x1,MapCtor-SetCtor
  b.LS Lopt_size
  ldr x0,[x0,16]
  bl Lopt_function_target
  cbz x11,Lopt_invoke
Lopt_inline_accessor:
  mov x0,BCP
  bl Lopt_excluded
  b.EQ Lopt_invoke
  ldr x9,[CTX,OPT_DEPTH]
  cmp x9,4
  b.HS Lopt_invoke
  cbnz x9,1f
  bl Ljit_nospec
  cbnz w0,Lopt_invoke
1:
  bl Lopt_checkpoint
  ldr x14,[CTX,OPT_MUTABLE]
  mov x4,x11
  b Lopt_inline_body

// Repeat the lookup of a cached setter in the form of a GetNamedChain. The code
// watches all objects up to the owner, so the record needs no guards.
// In:  BCP = SetNamed
// Out: x0 = GetNamedChain in the arena or 0
// Clobbers: x1-x3, x5-x15 and flags
Lopt_setter_chain:
  str x30,[sp,-16]!
  mov x0,8+IC_GET+IC_CHAIN_SLOTS-IC_CHAIN_VERSION+24*IC_CHAIN_GUARDS
  bl Ljit_alloc
  add x8,x0,8
  mov w0,OP_GetNamedChain
  sturh w0,[x8,-2]
  ldur x0,[BCP,2]
  ldur x1,[BCP,10]
  stp x0,x1,[x8]
  ldur x2,[BCP,18]
  add x9,x8,IC_GET-IC_CHAIN_VERSION
  str x2,[x8,16]
  str x9,[x8,32]
  ldr x1,[CTX,OPT_DESC]
  ldr x1,[x1,FNDESC_CONSTS]
  ldrh w0,[BCP,4]
  ldr x1,[x1,x0,lsl 3]
  and x1,x1,0xffffffffffff
  mov x10,0
1:
  and x2,x2,0xffffffffffff
  sub x0,x2,S
  cmp x0,COMPACT_SIZE
  b.LO 8f
  mov x3,SCRIPT_BYTES
  cmp x0,x3
  b.HS 8f
  ldp x0,x3,[x2]
  cbz x0,8f
  cbnz x3,8f
  bl Lscan_linear
  cbnz x3,2f
  cmp x10,IC_CHAIN_GUARDS
  b.HS 8f
  mov x3,24
  madd x3,x10,x3,x9
  str x2,[x3,IC_CHAIN_SLOTS]
  add x10,x10,1
  ldr x2,[x2,PROTO]
  b 1b
2:
  ldur x0,[BCP,26]
  cmp x0,x3
  b.NE 8f
  add x3,x3,PROP_SETTER
  stp x3,x10,[x9]
  mov w0,CHAIN_SETTER
  stur w0,[x9,IC_CHAIN_TRACKED]
  stur x2,[x9,IC_CHAIN_OWNER]
  stp x8,BCP,[sp,-16]!
  mov BCP,x8
  bl Ljit_watch_chain
  ldp x8,BCP,[sp],16
  sub x1,x8,2
  cmp x0,0
  csel x0,x1,xzr,NE
  b 9f
8:
  mov x0,0
9:
  ldr x30,[sp],16
  ret

// Find out if the current lookup is that of a setter. Only dictionaries lead to
// one, and field writes in place only change objects with a layout.
// Out: EQ if it is
// Clobbers: x0
Lopt_finds_setter:
  ldr x0,[CTX,OPT_ACCESS]
  cmp x0,1
  b.LO 1f
  ldr x0,[x0,ACCESS_SITE]
  ldrh w0,[x0]
  cmp w0,OP_SetNamed
1:
  ret

// The function of an accessor that the object owns is a field.
// In:  BCP = GetNamed or SetNamed
// Out: x10 = GetNamedOwn in the arena
// Clobbers: x0-x3
// Preserves: all others
Lopt_own_lookup:
  stp x30,x4,[sp,-16]!
  mov x0,8+IC_GET
  bl Ljit_alloc
  add x10,x0,6
  mov w0,OP_GetNamedOwn
  strh w0,[x10]
  ldr w0,[BCP,2]
  str w0,[x10,2]
  ldur x0,[BCP,18]
  stur w0,[x10,6]
  ldur x0,[BCP,10]
  stur x0,[x10,10]
  ldp x30,x4,[sp],16
  ret

// The fields of a getter and a setter have different names.
// In: x0 = id of the load of the function, BCP = GetNamed or SetNamed
// Clobbers: x1-x3 and flags
Lopt_accessor_name:
  ldrh w1,[BCP]
  cmp w1,OP_SetNamed
  mov x1,ACCESS_GETTER_NAME
  mov x2,ACCESS_SETTER_NAME
  csel x1,x2,x1,EQ
  add x2,CTX,OPT_KEYS
  ldr x3,[x2,x0,lsl 3]
  orr x3,x3,x1
  str x3,[x2,x0,lsl 3]
  ret

// The body can run in place: look up the function first. Lopt_next goes on at
// Lopt_accessor_found.
// In: x4 = descriptor, x14 = OPT_MUTABLE, x16 and w17 = loop in the body
Lopt_find_accessor:
  ldr x9,[CTX,OPT_MCALL]
  cbz x9,1f
  ldp x0,x1,[x9,ARM_SITE]
  ldr x2,[CTX,OPT_DEPTH]
  cmp x0,BCP
  ccmp x1,x2,0,EQ
  b.EQ Lopt_way_body
1:
  mov x10,BCP
  ldur x0,[BCP,26]
  cbz x0,3f
  ldrh w0,[BCP]
  cmp w0,OP_SetNamed
  b.NE 2f
  stp x4,x16,[sp,-32]!
  stp x17,x14,[sp,16]
  bl Lopt_setter_chain
  ldp x17,x14,[sp,16]
  ldp x4,x16,[sp],32
  cbz x0,Lopt_invoke
  mov x10,x0
  b 2f
3:
  bl Lopt_own_lookup
2:
  mov x0,ACCESS_SIZE
  bl Ljit_alloc
  stp x4,x16,[x0,ACCESS_DESC]
  str x17,[x0,ACCESS_JUMPS]
  str w24,[x0,ACCESS_VALUE]
  str BCP,[x0,ACCESS_SITE]
  str x0,[CTX,OPT_ACCESS]
  cbnz x14,1f
  bl Lopt_operand
  opt_node x5,x0
  ldrb w0,[x5,NODE_FLAGS]
  and w0,w0,NODE_PRE|NODE_PHI
  cmp w0,NODE_PRE
  b.NE Lopt_mutate
1:
  mov BCP,x10
  ldrh w28,[BCP]
  cmp w28,OP_GetNamedOwn
  b.EQ Lopt_field
  mov w28,OP_GetNamedOne
  ldur x0,[BCP,10]
  cmp x0,ACCESSOR_HOME
  b.LS Lopt_same
  mov w28,OP_GetNamedChain
  b Lopt_method
// In: x9 = OPT_ACCESS, x24 = id of the function
Lopt_accessor_found:
  str xzr,[CTX,OPT_ACCESS]
  ldrh w10,[BCP]
  ldr BCP,[x9,ACCESS_SITE]
  cmp w10,OP_GetNamedOwn
  b.NE 2f
  mov x0,x24
  bl Lopt_accessor_name
2:
  ldp x4,x16,[x9,ACCESS_DESC]
  ldr x17,[x9,ACCESS_JUMPS]
  bl Lopt_operand
  opt_super_site w1,x2
  b.NE 1f
  ldr x0,[CTX,OPT_NREGS]
  add x0,x0,FRAME_THIS/8
  ldr w0,[STA,x0,lsl 2]
1:
  stp w24,w0,[x9,ACCESS_CALLEE]
  // Lopt_inline finds the two ids below the arguments at this index.
  add x10,x9,ACCESS_CALLEE+12
  sub x10,x10,STA
  asr x10,x10,2
  ldrh w28,[BCP]
  mov x1,x24
  ldr w24,[x9,ACCESS_VALUE]
  opt_node x5,x1
  mov w0,SSAOP_TARGET
  ldr x14,[CTX,OPT_MUTABLE]
  cbnz x14,Lopt_inline_target
  b Lopt_inline_hoisted

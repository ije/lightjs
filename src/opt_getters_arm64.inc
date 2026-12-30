// Reads of a property with a bytecode getter. The lookup has the form of a
// GetNamedChain or GetNamedOne that finds the getter. Its body then runs in
// place like that of a method without arguments. The frame of the body lies
// below the registers of the function that reads.
#define ACCESS_DESC   0
#define ACCESS_LOOP   8     // loop in the body and the count of its jumps
#define ACCESS_JUMPS  16
#define ACCESS_CALLEE 24    // ids of the getter and the receiver
#define ACCESS_SIZE   32

// In:  BCP = GetNamed
// Out: x0 = accessor cell or 0 if the site has not cached one
// Clobbers: x1, x2 and flags
Lopt_accessor:
  mov x0,BCP
// The same for the GetNamed at x0.
Lopt_accessor_at:
  ldur w1,[x0,6]
  ldr w2,[S,MEMBER_EPOCH]
  cmp w1,w2
  b.NE 1f
  ldur x1,[x0,10]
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

// In: BCP = GetNamed, x0 = accessor cell
Lopt_get_accessor:
  ldur x1,[BCP,10]
  cbz x1,Lopt_invoke
  ldr x0,[x0,16]
  bl Lopt_function_target
  cbz x11,Lopt_invoke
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

// The body can run in place: look up the getter first. Lopt_next goes on at
// Lopt_getter_found.
// In: x4 = descriptor, x14 = OPT_MUTABLE, x16 and w17 = loop in the body
Lopt_find_getter:
  mov x0,ACCESS_SIZE
  bl Ljit_alloc
  stp x4,x16,[x0,ACCESS_DESC]
  str x17,[x0,ACCESS_JUMPS]
  str x0,[CTX,OPT_ACCESS]
  cbnz x14,1f
  bl Lopt_operand
  opt_node x5,x0
  ldrb w0,[x5,NODE_FLAGS]
  and w0,w0,NODE_PRE|NODE_PHI
  cmp w0,NODE_PRE
  b.NE Lopt_mutate
1:
  mov w28,OP_GetNamedOne
  ldur x0,[BCP,10]
  cmp x0,ACCESSOR_HOME
  b.LS Lopt_same
  mov w28,OP_GetNamedChain
  b Lopt_method
// In: x9 = OPT_ACCESS, x24 = id of the getter
Lopt_getter_found:
  str xzr,[CTX,OPT_ACCESS]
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
  opt_node x5,x1
  mov w0,SSAOP_TARGET
  ldr x14,[CTX,OPT_MUTABLE]
  cbnz x14,Lopt_inline_target
  b Lopt_inline_hoisted

// A store that the site has resolved to a setter of the direct prototype, as Linterp_cached_setter
// tests it. The body runs in place like that of a method with one argument, in a frame below the
// registers too. An exit in the body returns without the value, so nothing may read the
// accumulator after the store.
// In: BCP = SetNamed, x24 = value
Lopt_set_accessor:
  cbz x24,Lopt_fail
  ldur w0,[BCP,6]
  ldr x1,[S,MEMBER_EPOCH]
  cmp x0,x1
  b.NE Lopt_dict_store
  ldur x0,[BCP,10]
  lsr x0,x0,48
  cmp x0,SHAPE_KIND
  b.EQ 2f
  cmp x0,OUTLINE_KIND
  b.NE Lopt_dict_store
2:
  ldur x0,[BCP,26]
  sub x1,x0,S
  mov x2,SCRIPT_BYTES
  cmp x1,x2
  b.HS Lopt_dict_store
  ldr x1,[x0,PROP_FLAGS]
  tbz x1,0,Lopt_dict_store
  ldr x0,[x0,PROP_SETTER]
  bl Lopt_function_target
  cbz x11,Lopt_dict_store
  // Strict code takes the receiver as it is.
  ldr x0,[x11,FNDESC_NPARAMS]
  ldr x1,[x11,FLAGS]
  cmp x0,1
  b.NE Lopt_dict_store
  tbz x1,14,Lopt_dict_store
  ldr x0,[CTX,OPT_DESC]
  ldr x5,[CTX,OPT_NREGS]
  add x7,BCP,IC_SET+2
  bl Lopt_frame_live
  lsr x1,x5,6
  ldr x1,[x12,x1,lsl 3]
  lsr x1,x1,x5
  tbnz x1,0,Lopt_dict_store
  mov x0,BCP
  bl Lopt_excluded
  b.EQ Lopt_dict_store
  ldr x9,[CTX,OPT_DEPTH]
  cmp x9,4
  b.HS Lopt_dict_store
  cbnz x9,1f
  bl Ljit_nospec
  cbnz w0,Lopt_dict_store
1:
  bl Lopt_checkpoint
  ldr x14,[CTX,OPT_MUTABLE]
  cbz x14,Lopt_mutate
  mov x4,x11
  b Lopt_inline_body

// The body can run in place: guard the site and enter the body with the value.
// In: x4 = descriptor, x16 = loop in the body
Lopt_find_setter:
  cbnz x16,Lopt_invoke
  mov x9,x4
  bl Lopt_operand
  mov x10,x0
  mov x1,x0
  mov w0,SSAOP_SETTER
  add x4,BCP,2
  bl Lopt_unary
  mov x0,16
  bl Ljit_alloc
  mov x8,x0
  ldur x4,[BCP,26]
  ldr x4,[x4,PROP_SETTER]
  bl Lopt_new_constant
  // Lopt_inline finds the setter and the receiver below the value at this index.
  stp w0,w10,[x8]
  str w24,[x8,12]
  add x10,x8,12
  sub x10,x10,STA
  asr x10,x10,2
  mov x4,x9
  b Lopt_inline

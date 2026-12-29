// Guesses from the values that exist while the code is built, and the operator
// in with a constant name. The guards make the guesses safe.

// Read the current value of a node.
// In:  w0 = id
// Out: x0 = value or 0 if it is not known
// Clobbers: x1-x9, x11, x13-x17 and flags
Lopt_value_now:
  opt_node x5,x0
  ldrb w1,[x5,NODE_OP]
  .irp op,SSAOP_DYNOBJ,SSAOP_OBJECT,SSAOP_CASE,SSAOP_SHAPES,SSAOP_THIS,SSAOP_ARRAY,SSAOP_DATA
    cmp w1,\op
    b.EQ 1f
  .endr
  ldr x2,[x5,NODE_IMM]
  ldr x3,[CTX,JIT_SP]
  cmp w1,SSAOP_CONST
  b.EQ 2f
  cmp w1,SSAOP_SLOT
  b.EQ 3f
  cmp w1,OP_LdaGlobal
  b.EQ 4f
  cmp w1,OP_LdaContext
  b.EQ Lopt_bound_now
  cmp w1,OP_GetNamedOwn
  b.EQ Lopt_field_now
  cmp w1,SSAOP_AT
  mov w2,OP_GetKeyed
  ccmp w1,w2,4,NE
  b.EQ Lopt_element_now
9:
  mov x0,0
  ret
1:
  // A guard keeps its input.
  ldr w0,[x5,NODE_A]
  cbz w0,9b
  b Lopt_value_now
2:
  mov x0,x2
  ret
3:
  ldr x3,[x3,8]
  ldr x4,[CTX,JIT_NREGS]
  subs x4,x2,x4
  b.EQ 9b
  mvn x2,x2
  csel x2,x4,x2,HI
  ldr x0,[x3,x2,lsl 3]
  ret
4:
  ldr x3,[x3]
  ldr x0,[x3,x2,lsl 3]
  ret

// The field of an object that has the guarded layout now.
Lopt_field_now:
  stp x30,x5,[sp,-32]!
  ldr w0,[x5,NODE_A]
  opt_node x5,x0
  ldr x1,[x5,NODE_IMM]
  str x1,[sp,16]
  bl Lopt_value_now
  bl Lopt_object_now
  ldr x1,[sp,16]
  cbz x0,1f
  cmp x1,x2
  b.NE 8f
  lsr x1,x1,48
  cmp x1,OUTLINE_KIND
  b.NE 2f
  ldr x0,[x0,32]
2:
  ldr x1,[sp,8]
  ldr w1,[x1,NODE_IMM]
  ldr x0,[x0,x1]
  b 1f
8:
  mov x0,0
1:
  ldp x30,x5,[sp],32
  ret

// Elements mostly have the same layout. Take the first one.
Lopt_element_now:
  str x30,[sp,-16]!
  ldr w0,[x5,NODE_A]
  bl Lopt_value_now
  mov x1,ArrTag
  eor x0,x0,x1
  sub x1,x0,S
  mov x2,SCRIPT_BYTES
  cmp x1,x2
  b.HS 8f
  ldr x1,[x0]
  cbz x1,8f
  ldr x0,[x0,16]
  ldr x0,[x0]
  b 1f
8:
  mov x0,0
1:
  ldr x30,[sp],16
  ret

// In:  w0 = id
// Out: w0 = kind of the elements of the typed array it is now, as in the
//      opcodes from GetTyped on, or 0
// Clobbers: x1-x9, x11, x13-x17 and flags
Lopt_typed_now:
  str x30,[sp,-16]!
  bl Lopt_view_now
  ldr x30,[sp],16
  sub x0,x0,TypedMarker-1
  sub x1,x0,1
  cmp x1,SSA_TYPED_KINDS
  csel x0,x0,xzr,LO
  ret

// In:  w0 = id
// Out: x0 = TYPED_KIND of the typed array it is now, or 0
// Clobbers: x1-x9, x11, x13-x17 and flags
Lopt_view_now:
  str x30,[sp,-16]!
  bl Lopt_value_now
  ldr x30,[sp],16
  mov x1,ObjTag
  eor x0,x0,x1
  sub x1,x0,S
  mov x2,SCRIPT_BYTES
  cmp x1,x2
  b.HS 1f
  ldr x1,[x0,OBJ_KIND]
  cmp x1,TypedMarker
  b.NE 1f
  ldr x0,[x0,TYPED_KIND]
  ret
1:
  mov x0,0
  ret

// In:  x0 = value
// Out: x0 = raw object with a layout or 0, x2 = its kind
// Clobbers: x1 and flags
Lopt_object_now:
  mov x1,ObjTag
  eor x0,x0,x1
  sub x1,x0,S
  mov x2,SCRIPT_BYTES
  cmp x1,x2
  b.HS 1f
  ldr x2,[x0,OBJ_KIND]
  lsr x1,x2,48
  compare_shape x1
  b.NE 1f
  ret
1:
  mov x0,0
  ret

// `"name" in object` is a constant for every object with a layout that has the
// field. Without it the prototype has to be the same too, and the code watches
// the objects from there up to the first one with the name.
// In: x1 = tagged name, x24 = object, BCP
Lopt_has_name:
  tbnz x1,47,Lopt_invoke
  and x10,x1,0xffffffffffff
  // The names of elements are in no layout.
  ldrb w0,[x10]
  sub w0,w0,'0'
  cmp w0,9
  b.LS Lopt_invoke
  mov w0,w24
  bl Lopt_value_now
  bl Lopt_object_now
  cbz x0,Lopt_invoke
  ldr x12,[x0,PROTO]
  and x0,x2,0xffffffffffff
  ldr x0,[x0]
  cbz x0,Lopt_invoke
  mov x1,x10
  mov x3,x2
  stp x2,x12,[sp,-32]!
  str x10,[sp,16]
  bl Lshape_find
  cbz x3,1f
  bl Lopt_checkpoint
  ldp x4,x12,[sp],32
  mov x1,x24
  mov w0,SSAOP_DYNOBJ
  bl Lopt_unary
  mov w4,3
  b 9f
1:
  ldr x12,[sp,8]
  ldr x0,[sp,16]
  bl Lopt_inherits_name
  cbz w0,8f
  str x0,[sp,16]
  bl Lopt_checkpoint
  ldr x4,[sp]
  mov x1,x24
  mov w0,SSAOP_DYNOBJ
  bl Lopt_unary
  opt_mark x0,NODE_CHECKED
  add x1,CTX,OPT_KEYS
  ldr x2,[sp,8]
  str x2,[x1,x0,lsl 3]
  // Test that the prototypes are still the same.
  mov w0,OP_GetNamed
  add x4,BCP,2
  bl Lopt_input
  ldr x4,[sp,16]
  add sp,sp,32
9:
  add x4,JS_TAG,x4
  bl Lopt_new_constant
  b Lopt_result
8:
  add sp,sp,32
  b Lopt_invoke

// Look for a name in plain dictionaries and watch them.
// In:  x0 = raw name, x12 = tagged prototype
// Out: w0 = 2 if they do not have it, 3 if one has it, or 0 if the answer can
//      change unnoticed
// Clobbers: x1-x17 and flags
Lopt_inherits_name:
  stp x30,x0,[sp,-32]!
1:
  add x0,JS_TAG,1
  cmp x12,x0
  mov w0,2
  b.EQ 9f
  mov x0,ObjTag
  eor x10,x12,x0
  sub x0,x10,S
  cmp x0,OBJECT_PROTO
  b.EQ 2f
  cmp x0,COMPACT_SIZE
  b.LO 8f
  mov x1,SCRIPT_BYTES
  cmp x0,x1
  b.HS 8f
2:
  ldp x0,x1,[x10]
  cbz x0,8f
  cbnz x1,8f
  str x10,[sp,16]
  ldr x0,[sp,8]
  mov x11,0
  bl Ljit_depend_key
  cbz x0,8f
  ldr x1,[sp,8]
  ldr x2,[sp,16]
  bl Lscan_linear
  mov w0,3
  cbnz x3,9f
  ldr x10,[sp,16]
  ldr x12,[x10,PROTO]
  sub x0,x10,S
  cmp x0,OBJECT_PROTO
  b.NE 1b
  mov w0,2
  b 9f
8:
  mov w0,0
9:
  ldp x30,x1,[sp],32
  ret

// An object of this region has no property of that name, nor have its
// prototypes. The code watches them.
// In:  BCP = GetNamedChain
// Out: x0 = id of undefined, or 0
// Clobbers: x1-x17 and flags
Lopt_fresh_absent:
  stp x30,x24,[sp,-32]!
  bl Lopt_operand
  mov w24,w0
  opt_node x5,x0
  ldrb w1,[x5,NODE_OP]
  cmp w1,OP_New
  b.NE 9f
  ldr x5,[x5,NODE_IMM]
  ldr x3,[x5]
  cbnz x3,9f
  ldr x12,[x5,24]
  ldr x9,[x5,56]
  // A plan without a prototype makes ordinary objects.
  add x1,S,OBJECT_PROTO
  mov x2,ObjTag
  orr x1,x1,x2
  cmp x12,0
  csel x12,x12,x1,NE
  lsr x1,x9,48
  compare_shape x1
  b.NE 9f
  str x12,[sp,16]
  mov x3,x9
  bl Lopt_key
  str x1,[sp,24]
  bl Lshape_find
  cbnz x3,9f
  // Only guards and initializers may have seen the object since then.
  ldr x2,[CTX,OPT_COUNT]
1:
  opt_node x5,x2
  ldrb w1,[x5,NODE_OP]
  ldp w6,w7,[x5,NODE_A]
  ldr w8,[x5,NODE_C]
  cmp w1,SSAOP_INIT
  b.NE 2f
  cmp w7,w24
  b.EQ 9f
  b 3f
2:
  cmp w1,SSAOP_DYNOBJ
  b.EQ 3f
  cmp w6,w24
  ccmp w7,w24,4,NE
  ccmp w8,w24,4,NE
  b.EQ 9f
  opt_scan_end w1,w8,9f
  cmp w1,OP_SetNamedPoly
  mov w8,OP_SetNamedOwn
  ccmp w1,w8,4,NE
  b.EQ 9f
3:
  sub x2,x2,1
  cmp x2,x24
  b.HI 1b
  ldp x12,x0,[sp,16]
  bl Lopt_inherits_name
  cmp w0,2
  b.NE 9f
  ldr x24,[sp,8]
  bl Lopt_checkpoint
  mov w0,OP_GetNamed
  add x4,BCP,2
  bl Lopt_input
  mov x4,JS_TAG
  bl Lopt_new_constant
  b 10f
9:
  mov x0,0
10:
  ldp x30,x24,[sp],32
  ret

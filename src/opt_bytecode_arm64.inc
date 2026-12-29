// BCP points at the opcode. Handlers branch to Lopt_result with x0 = id
// or Lopt_next to keep w24. Scratch x0-x17, w28, x30 and flags.
  .irp op,OP_GetNamedSame,OP_GetNamedChain,OP_GetNamedOne,OP_GetNamedFn
    cmp w28,\op
    b.EQ 1f
  .endr
  b 2f
1:
  bl Lopt_renew
2:
  cmp w28,OP_Jmp
  b.EQ Lopt_jump
  cmp w28,OP_Call
  b.EQ Lopt_call
  cmp w28,OP_New
  b.EQ Lopt_new
  cmp w28,OP_NewObject
  b.EQ Lopt_new_literal
  cmp w28,OP_InitField
  b.EQ Lopt_init_literal
  cmp w28,OP_CopyFields
  b.EQ Lopt_copy_fields
  cmp w28,OP_GetText
  b.EQ Lopt_text_index
  cmp w28,OP_PushContext
  b.EQ Lopt_scope
  cmp w28,OP_LocalClosure
  b.EQ Lopt_closure
  cmp w28,OP_NewContext
  b.EQ Lopt_new_context
  cmp w28,OP_LdaIn
  b.EQ Lopt_load_in
  cmp w28,OP_StaIn
  b.EQ Lopt_store_in
  cmp w28,OP_ClosureIn
  b.EQ Lopt_closure_in
  cmp w28,OP_CloneArray
  b.EQ Lopt_clone_array
  cmp w28,OP_GetNamedChain
  b.EQ Lopt_method
  cmp w28,OP_GetNamedPoly
  b.EQ Lopt_poly
  cmp w28,OP_GetNamedMega
  b.EQ Lopt_invoke
  cmp w28,OP_GetNamedSame
  b.EQ Lopt_same
  cmp w28,OP_GetNamedStr
  b.EQ Lopt_same
  sub w0,w28,OP_GetNamedArray
  cmp w0,OP_GetNamedFn-OP_GetNamedArray
  b.LS Lopt_same
  cmp w28,OP_GetNamedKind
  b.EQ Lopt_same
  cmp w28,OP_GetNamedProto
  b.EQ Lopt_method
  cmp w28,OP_GetNamedOwn
  b.EQ Lopt_field
  cmp w28,OP_SetNamedOwn
  b.EQ Lopt_field
  cmp w28,OP_SetNamed
  b.EQ Lopt_dict_store
  cmp w28,OP_SetNamedAdd
  b.EQ Lopt_last_add
  cmp w28,OP_SetNamedPoly
  b.EQ Lopt_poly_store
  cmp w28,OP_LdaLate
  b.EQ Lopt_late
  cmp w28,OP_IterOpen
  b.EQ Lopt_iter_open
  cmp w28,OP_IterNext
  b.EQ Lopt_iter_next
  cmp w28,OP_RestArgs
  b.EQ Lopt_rest
  cmp w28,OP_IterClose
  b.EQ Lopt_iter_close
  cmp w28,OP_BindNext
  mov w0,OP_BindSkip
  ccmp w28,w0,4,NE
  b.EQ Lopt_bind_next
  sub w9,w28,OP_LdaGlobal
  cmp w9,1
  b.LS Lopt_global
  sub w9,w28,OP_LdaContext
  cmp w9,1
  b.LS Lopt_context
  cmp w28,OP_GetTypedField
  b.EQ Lopt_array
  sub w9,w28,OP_GetPrivate
  cmp w9,OP_SetPrivate-OP_GetPrivate
  b.LS Lopt_private
  cmp w28,OP_SuperBase
  b.EQ Lopt_super_base
  cmp w28,OP_CheckThis
  b.EQ Lopt_check_this
  cmp w28,OP_SuperNew
  mov w0,OP_SuperForward
  ccmp w28,w0,4,NE
  b.EQ Lopt_super_new
  cmp w28,OP_ClassFields
  b.EQ Lopt_class_fields
  cmp w28,OP_SuperSetter
  b.EQ Lopt_super_setter
  cmp w28,OP_GetNamed
  b.NE Lopt_fail
Lopt_predict:
  // A direct prototype getter returning this.field uses the same shape
  // guard as an own read. Watch its dictionary for replacement.
  cmp w28,OP_GetNamed
  b.NE 91f
  ldr x0,[CTX,OPT_DEPTH]
  cbnz x0,91f
  // The receiver of a getter of super is not the object read here.
  opt_super_site w0,x1
  b.EQ 91f
  ldur x4,[BCP,10]
  lsr x0,x4,48
  cmp x0,SHAPE_KIND
  b.NE 91f
  ldur w0,[BCP,6]
  ldr x1,[S,MEMBER_EPOCH]
  cmp x0,x1
  b.NE 91f
  ldur x0,[BCP,26]
  cbz x0,91f
  ldp x0,x1,[x0,16]
  tbz x1,0,91f
  bl Lopt_function_target
  cbz x11,91f
  ldr x0,[x11,FLAGS]
  bic x0,x0,STRICT_FN
  bic x0,x0,METHOD
  cbnz x0,91f
  ldr x8,[x11,FNDESC_CODE]
  ldr x0,[x11,FNDESC_CODE_END]
  sub x0,x0,x8
  cmp x0,IC_GET+12
  b.LO 91f
  ldr x0,[x8]
  mov x1,OP_Ldar
  movk x1,FRAME_THIS/8,lsl 16
  movk x1,OP_Star,lsl 32
  movk x1,65535,lsl 48
  cmp x0,x1
  b.NE 91f
  ldr w0,[x8,8]
  mov w1,OP_GetNamedOwn
  movk w1,65535,lsl 16
  cmp w0,w1
  ldrh w0,[x8,IC_GET+10]
  mov w1,OP_Return
  ccmp w0,w1,0,EQ
  b.NE 91f
  ldur x0,[x8,18]
  cmp x0,x4
  b.NE 91f
  ldur x10,[BCP,18]
  mov x1,ObjTag
  eor x10,x10,x1
  mov x11,0
  ldur x9,[BCP,34]
  cbz x9,2f
  ldr x11,[x9,8]
  cbz x11,2f
  // An unchanged head still has no such key.
  ldr x10,[x9,IC_CHAIN_OWNER]
  add x12,x9,16
  mov x13,x11
1:
  ldr x0,[x12],24
  ldp x1,x2,[x12,-16]
  sub x3,x0,S
  cmp x3,COMPACT_SIZE
  b.LO 91f
  ldp x3,x0,[x0]
  cbz x3,91f
  cmp x3,x1
  ccmp x0,0,0,EQ
  b.NE 91f
  subs x13,x13,1
  b.NE 1b
2:
  sub x0,x10,S
  cmp x0,COMPACT_SIZE
  b.LO 91f
  mov x1,SCRIPT_BYTES
  cmp x0,x1
  b.HS 91f
  ldp x0,x1,[x10]
  cbz x0,91f
  cbnz x1,91f
  bl Ljit_depend
  cbz x0,91f
  str x8,[sp,-16]!
  bl Lopt_checkpoint
  bl Lopt_operand
  mov x1,x0
  mov w0,SSAOP_DYNOBJ
  ldur x4,[BCP,10]
  bl Lopt_unary
  opt_mark x0,NODE_CHECKED
  add x1,CTX,OPT_KEYS
  ldur x2,[BCP,18]
  str x2,[x1,x0,lsl 3]
  mov x9,x0
  mov w0,OP_GetNamed
  add x4,BCP,2
  bl Lopt_input
  ldr x8,[sp],16
  mov x1,x9
  mov w0,OP_GetNamedOwn
  ldur w4,[x8,14]
  bl Lopt_unary
  b Lopt_result
91:
  ldr x0,[CTX,OPT_BRANCH]
  ldr x1,[CTX,OPT_RECORD]
  orr x0,x0,x1
  cbnz x0,94f
  bl Lopt_accessor
  cbnz x0,Lopt_get_accessor
94:
  // An inlined body that returned on its other paths can resume here.
  ldr x0,[CTX,OPT_DEPTH]
  cbz x0,93f
  ldr x1,[CTX,OPT_BRANCH]
  ldr x2,[CTX,OPT_RECORD]
  orr x1,x1,x2
  cbnz x1,93f
  bl Lopt_shared_result
  cbz w9,93f
  ldr x1,[CTX,OPT_DESC]
  ldr x2,[x1,FNDESC_CODE]
  sub x2,BCP,x2
  mov w3,1
  bl Ljit_marked_at
  cbnz w0,Lopt_fail
  ldr x0,[CTX,OPT_DEPTH]
// Leave at the instruction that ends an inlined body and has no feedback.
// In: x0 = depth, x8 and w9 from Lopt_shared_result
Lopt_leave_inlined:
  mov x24,0
  mov w4,LEAVE_FEEDBACK
// The same for one that needs the accumulator, with w4 = LEAVE_*.
Lopt_leave_body:
  str wzr,[x8,x0,lsl 2]
  stp x9,x4,[sp,-16]!
  str xzr,[CTX,OPT_RESTART]
  bl Lopt_checkpoint
  mov w0,SSAOP_LEAVE
  ldr x4,[sp,8]
  bl Lopt_input
  ldr x9,[sp],16
  b Lopt_return_join
93:
  // A cold path may read a field already seen in the same function.
  // Recheck the shape at this site before using the earlier offset.
  bl Lopt_checkpoint
  bl Lopt_operand
  mov x1,x0
  ldr x8,[CTX,OPT_BRANCH]
  cbnz x8,Lopt_predict_branch
  // A cold return after a hot return can resume at the untrained
  // property read. Keep the completed arm in optimized code.
  ldur x0,[BCP,10]
  cbnz x0,9f
  ldr x8,[CTX,OPT_COUNT]
  cmp x8,3
  b.LO 9f
  opt_node x8,x8
  ldrb w0,[x8,NODE_OP]
  cmp w0,OP_LdaContext
  mov w3,OP_LdaGlobal
  ccmp w0,w3,4,NE
  b.NE 8f
  sub x8,x8,NODE_SIZE
  ldrb w0,[x8,NODE_OP]
  cmp w0,SSAOP_SCOPE
  sub x0,x8,NODE_SIZE
  csel x8,x0,x8,EQ
8:
  ldrb w0,[x8,NODE_OP]
  ldurb w2,[x8,-32]
  mov w3,OP_Return
  cmp w0,SSAOP_ELSE
  ccmp w2,w3,0,EQ
  b.NE 9f
  ldr x0,[CTX,OPT_DEPTH]
  cbnz x0,9f
  ldr x0,[CTX,OPT_LOOP]
  cbnz x0,9f
  ldr x0,[CTX,OPT_CHILD]
  cbnz x0,9f
  ldrh w0,[BCP,IC_GET+2]
  cmp w0,OP_Return
  b.NE 9f
  mov w0,SSAOP_LEAVE
  mov x4,LEAVE_FEEDBACK
  bl Lopt_input
  b Lopt_passes
9:
  ldr x8,[CTX,OPT_DESC]
  ldr x8,[x8,FNDESC_CODE]
  ldrh w9,[BCP,4]
  ldr x10,[CTX,JIT_OPLEN]
1:
  cmp x8,BCP
  b.HS Lopt_cold_tail
  ldrh w0,[x8],2
  cmp w0,OP_GetNamedOwn
  b.NE 2f
  ldrh w2,[x8,2]
  cmp w2,w9
  b.EQ 3f
2:
  ldrb w0,[x10,x0]
  add x8,x8,x0
  b 1b
3:
  mov w0,SSAOP_DYNOBJ
  ldr x4,[x8,8]
  bl Lopt_unary
  mov x1,x0
  mov w0,OP_GetNamedOwn
  ldr w4,[x8,4]
  bl Lopt_unary
Lopt_result:
  ldr x9,[CTX,OPT_HAS]
  cbnz x9,Lopt_has_element
  mov x24,x0
Lopt_next:
  ldr x9,[CTX,OPT_ACCESS]
  cbnz x9,Lopt_accessor_found
  ldr x9,[CTX,OPT_MCALL]
  cbz x9,1f
  ldp x1,x2,[x9]
  ldr x0,[CTX,OPT_DEPTH]
  cmp x1,BCP
  ccmp x2,x0,0,EQ
  b.EQ Lopt_method_end
1:
  ldrh w10,[BCP]
  cmp w10,OP_GetPrivate
  b.NE Lopt_advance_bytecode
  ldr x9,[BCP,2+PRIVATE_SITE_KIND]
  cbz x9,Lopt_advance_bytecode
  ldrh w9,[BCP,2+PRIVATE_SITE_RECORD]
  cbnz w9,Lopt_private_method
Lopt_advance_bytecode:
  ldr x9,[CTX,JIT_OPLEN]
  ldrh w10,[BCP],2
  ldrb w10,[x9,x10]
  add BCP,BCP,x10
  b Lopt_bytecode

// Leave the region if a script changed how arrays iterate. The slow path
// after this jump never runs here.
Lopt_arrays:
  ldr x0,[CTX,OPT_DEPTH]
  cbnz x0,Lopt_fail
  ldr x0,[S,ITERATION_CHANGED]
  cbnz x0,Lopt_fail
  bl Lopt_checkpoint
  mov x4,0
Lopt_over_slow:
  mov w0,w28
  mov x1,0
  bl Lopt_unary
  ldrsw x0,[BCP,2]
  add BCP,BCP,x0,lsl 1
  add BCP,BCP,6
  b Lopt_bytecode

// Leave if direct eval has declared a variable in one of the functions around
// this name. The static access follows.
Lopt_eval_var:
  ldrh w9,[BCP,2]
  subs w0,w9,EVAL_THROUGH
  b.HS 4f
  sub w0,w9,EVAL_DECLARE
  cmp w0,EVAL_OWNER-EVAL_DECLARE
  b.LO Lopt_fail
  ldr x8,[CTX,OPT_DESC]
  ldr x8,[x8,FNDESC_CONSTS]
  ldrh w9,[BCP,4]
  ldr x8,[x8,x9,lsl 3]
  ldr x9,[x8,EVAL_COUNT]
  cmp x9,0
  b.LE Lopt_fail
  add x8,x8,EVAL_OBJECTS
  stp x8,x9,[sp,-16]!
1:
  ldp x8,x9,[sp]
  ldp w0,w1,[x8],8
  sub x9,x9,1
  stp x8,x9,[sp]
  orr w4,w0,w1,lsl 16
  cmp w0,32
  mov w0,4095
  ccmp w1,w0,2,LS
  b.HS Lopt_fail
  bl Lopt_eval_object
  ldr x9,[sp,8]
  cbnz x9,1b
  add sp,sp,16
  ldrh w9,[BCP,2]
  cmp w9,EVAL_OWNER
  b.NE Lopt_next
  mov x4,JS_TAG
  bl Lopt_new_constant
  ldr w1,[BCP,6]
  str w0,[STA,x1,lsl 2]
  b Lopt_next
4:
  // The start of the assignment has looked for an owner.
  and w0,w0,EVAL_THROUGH_LOAD-1
  ldr w1,[STA,x0,lsl 2]
  cbz w1,Lopt_fail
  opt_node x5,x1
  ldrb w0,[x5,NODE_OP]
  cmp w0,SSAOP_CONST
  b.EQ Lopt_next
  str x1,[sp,-16]!
  bl Lopt_checkpoint
  ldr x1,[sp],16
  bl Lopt_undeclared
  b Lopt_next

// Check that a function has no eval object.
// In: w4 = context depth and slot of the object
// Clobbers: x0-x11 and flags
Lopt_eval_object:
  stp x30,x4,[sp,-32]!
  mov w1,0
  ldr x9,[CTX,OPT_DEPTH]
  cbz x9,1f
  ldr x9,[CTX,OPT_NREGS]
  add x9,x9,FRAME_CALLEE/8
  ldr w1,[STA,x9,lsl 2]
  cbz w1,Lopt_fail
  opt_node x5,x1
  ldrb w0,[x5,NODE_OP]
  cmp w0,OP_ClosureIn
  b.EQ Lopt_fail
1:
  // A check stays valid up to the next call.
  bl Lopt_known_binding
  cbnz x0,2f
  str x1,[sp,16]
  bl Lopt_checkpoint
  ldr x1,[sp,16]
  ldr x4,[sp,8]
  bl Lopt_scope_node
  mov w0,OP_LdaContext
  mov w3,0
  bl Lopt_node
  mov x1,x0
  bl Lopt_undeclared
2:
  ldp x30,x4,[sp],32
  ret

// In: x1 = node of an eval object
// Clobbers: x0, x2-x7 and flags
Lopt_undeclared:
  mov w0,OP_TDZ
  mov x4,TDZ_DECLARED
  b Lopt_unary

// Leave while the debugger can stop. One test is enough up to the next effect.
Lopt_debug:
  ldr x0,[CTX,OPT_RESTART]
  cbz x0,1f
  ldr x1,[CTX,OPT_DEBUGGED]
  cmp x0,x1
  b.EQ Lopt_next
1:
  bl Lopt_checkpoint
  str x0,[CTX,OPT_DEBUGGED]
  mov w0,OP_Debug
  mov x1,0
  mov x4,0
  bl Lopt_unary
  b Lopt_next

// The same if a class of the fused code gets another parent.
Lopt_fused:
  ldr x4,[CTX,OPT_DESC]
  ldr x4,[x4,FNDESC_CONSTS]
  ldr x0,[x4,CODE_HDR_UNFUSED]!
  cbnz x0,Lopt_fail
  str x4,[sp,-16]!
  bl Lopt_checkpoint
  ldr x4,[sp],16
  b Lopt_over_slow

// Only a fused constructor knows that this is the callee.
Lopt_new_target:
  ldr x0,[CTX,OPT_DESC]
  ldr x0,[x0,FLAGS]
  tst x0,FUSED_TARGET
  b.EQ Lopt_fail
  mov x0,FRAME_CALLEE/8
  bl Lopt_slot
  b Lopt_result

Lopt_ldar:
  bl Lopt_operand
  ldr x1,[CTX,OPT_DEPTH]
  cbz x1,Lopt_result
  ldr x1,[CTX,OPT_RECORD]
  cbnz x1,Lopt_result
  ldr x1,[CTX,OPT_MUTABLE]
  cbnz x1,Lopt_result
  ldrsh x1,[BCP,2]
  cmp x1,FRAME_THIS/8
  b.NE Lopt_result
  ldr x1,[CTX,OPT_DESC]
  ldr x1,[x1,FLAGS]
  tbnz x1,14,Lopt_result
  mov x24,x0
  mov x1,x0
  opt_node x5,x1
  mov w0,SSAOP_THIS
  mov x4,0
  bl Lopt_receiver
  b Lopt_next
Lopt_mov:
  ldrsh x1,[BCP,2]
  tbz x1,63,Lopt_fail
  bl Lopt_operand
  ldrsh x1,[BCP,4]
  b 1f
Lopt_star:
  mov x0,x24
  ldrsh x1,[BCP,2]
1:
  cbz x0,Lopt_fail
  mvn x1,x1
  ldr x2,[CTX,OPT_NREGS]
  cmp x1,x2
  b.HS Lopt_fail
  str w0,[STA,x1,lsl 2]
  b Lopt_next
Lopt_undefs:
  mov x4,JS_TAG
  mov w0,SSAOP_CONST
  bl Lopt_input
  mov w1,NODE_PRE
  strb w1,[x5,NODE_FLAGS]
  ldrsh x1,[BCP,2]
  mvn x1,x1
  ldrh w2,[BCP,4]
1:
  cbz w2,Lopt_next
  str w0,[STA,x1,lsl 2]
  add x1,x1,1
  sub w2,w2,1
  b 1b
Lopt_is_type:
  ldrh w4,[BCP,2]
  b 1f
Lopt_is_number:
  mov x4,0
1:
  cbz x24,Lopt_fail
  mov x1,x24
  mov w0,w28
  bl Lopt_unary
  b Lopt_result
// In:  x0 = depth of an inlined function
// Out: w9 = node of the result that its returns share so far, or 0,
//      x8 = table of these nodes
// Clobbers: none. Preserves: all others and flags
Lopt_shared_result:
  add x8,CTX,0x3000
  add x8,x8,OPT_RETURNS-0x3000-4
  ldr w9,[x8,x0,lsl 2]
  ret
// An arm of an inlined function that throws leaves for the interpreter. The
// arm can also be the rest of a body that returned on its other paths.
Lopt_throw_arm:
  ldr x10,[CTX,OPT_MUTABLE]
  cbz x10,Lopt_mutate
  ldr x0,[CTX,OPT_DEPTH]
  cbz x0,Lopt_fail
  ldr x10,[CTX,OPT_DIAMOND]
  cbz x10,1f
  ldr x1,[x10,DIAMOND_DEPTH]
  cmp x0,x1
  b.NE 1f
  mov w8,LEAVE_FORM
  b Lopt_cold_arm
1:
  ldr x1,[CTX,OPT_BRANCH]
  ldr x2,[CTX,OPT_RECORD]
  orr x1,x1,x2
  cbnz x1,Lopt_fail
  ldr x1,[CTX,OPT_DESC]
  ldr x2,[x1,FNDESC_CODE]
  sub x2,BCP,x2
  mov w3,1
  bl Ljit_marked_at
  cbnz w0,Lopt_fail
  ldr x0,[CTX,OPT_DEPTH]
  bl Lopt_shared_result
  cbz w9,Lopt_fail
  mov w4,LEAVE_FORM
  b Lopt_leave_body
Lopt_op_unary:
  cbz x24,Lopt_fail
  ldrh w0,[BCP,2]
  cmp w0,Throw
  b.EQ Lopt_throw_arm
  bl Lopt_marked
  cbnz w0,Lopt_invoke
  ldrh w0,[BCP,2]
  cmp w0,43
  b.EQ Lopt_convert
  sub w1,w0,TOK_TEXT
  cmp w1,TOK_ADDEND-TOK_TEXT
  b.LS Lopt_text
  cmp w0,126
  b.NE 1f
  // ~x is x ^ -1, including the numeric guard and low-word conversion.
  mov x4,0xbff0000000000000
  bl Lopt_new_constant
  mov x1,x24
  mov x2,x0
  mov w0,OP_BitXor
  ssa_math x1,x2,w0
  mov x4,0
  bl Lopt_binary
  b Lopt_result
1:
  // A numeric or indexed load guard establishes the type for typeof.
  cmp w0,Typeof
  b.NE Lopt_invoke
  opt_node x0,x24
  ldrb w0,[x0,NODE_OP]
  adr x4,Lbool_type
  cmp w0,SSAOP_BOOL
  b.EQ 2f
  adr x4,Lnumber_type
  sub w1,w0,OP_Add
  cmp w1,OP_Shr-OP_Add
  b.LS 2f
  sub w1,w0,OP_Inc
  cmp w1,OP_Neg-OP_Inc
  b.LS 2f
  cmp w0,SSAOP_LENGTH
  b.EQ 2f
  cmp w0,OP_GetArrayLength
  b.EQ 2f
  cmp w0,OP_GetKeyed
  mov w1,SSAOP_AT
  ccmp w0,w1,4,NE
  b.NE Lopt_invoke
  opt_mark x24,NODE_NUM
2:
  mov x0,StrTag
  orr x4,x4,x0
Lopt_folded:
  bl Lopt_new_constant
  b Lopt_result

// Branch if \word is the result of a bitwise operator and \term an element.
// Clobbers: x0, x3, x4 and flags
.macro opt_whole_pair word,term,found
  opt_node x3,\word
  ldrb w0,[x3,NODE_OP]
  sub w0,w0,OP_BitOr
  cmp w0,OP_Sar-OP_BitOr
  b.HI 988f
  opt_node x3,\term
  ldrb w0,[x3,NODE_OP]
  ldr x4,[x3,NODE_IMM]
  cmp w0,OP_GetKeyed
  mov w3,SSAOP_AT
  ccmp w0,w3,4,NE
  ccmp x4,0,0,EQ
  b.EQ \found
988:
.endm

// The sum of a word and an element of an array that can have any numbers.
// Guess that the element is a word as well, so that a sum which a bitwise
// operator uses in the next iteration stays an integer.
// In:  x1, x2 = inputs, w28 = opcode
// Out: x1, x2 = the same, or with the element as a word
// Clobbers: x0, x3-x9 and flags
Lopt_whole_term:
  ldr x0,[CTX,OPT_LOOP]
  ldr x3,[CTX,OPT_DEPTH]
  cmp x0,0
  ccmp x3,0,0,NE
  b.NE 3f
  mov x8,x1
  mov x9,x2
  cmp w28,OP_Sub
  b.EQ 1f
  cmp w28,OP_Add
  b.NE 3f
  mov x8,x2
  mov x9,x1
  opt_whole_pair x8,x9,2f
  mov x8,x1
  mov x9,x2
1:
  // The first input of a difference can be -0.
  opt_whole_pair x8,x9,2f
3:
  ret
2:
  stp x30,x9,[sp,-32]!
  stp x1,x2,[sp,16]
  bl Ljit_nospec
  cbnz w0,4f
  bl Lopt_checkpoint
  ldr x1,[sp,8]
  mov w0,OP_ToNumeric
  mov x4,NUMERIC_WORD
  bl Lopt_unary
  ldp x1,x2,[sp,16]
  ldr x9,[sp,8]
  cmp x1,x9
  csel x1,x0,x1,EQ
  cmp x2,x9
  csel x2,x0,x2,EQ
  ldp x30,x9,[sp],32
  ret
4:
  ldp x1,x2,[sp,16]
  ldp x30,x9,[sp],32
  ret

// In: x0 = node of the arithmetic at BCP
// Out: w0 = 1 if a guess about its result, or in the outer call that
//      inlines it, has failed before
// Clobbers: x0-x3, x6, x7 and flags
Lopt_math_marked:
  ldr x1,[CTX,OPT_DEPTH]
  cbz x1,Ljit_nospec
  // An exit can resume at the outer call. Remember the instruction itself.
  ldr x1,[CTX,OPT_DESC]
  sub x6,x1,S
  sub x7,BCP,S
  add x3,CTX,OPT_KEYS
  add x3,x3,x0,lsl 3
  stp w6,w7,[x3]
  str x30,[sp,-16]!
  bl Ljit_nospec
  ldr x30,[sp],16
  cbnz w0,1f
  ldr x1,[CTX,OPT_DESC]
  ldr x2,[x1,FNDESC_CODE]
  sub x2,BCP,x2
  mov w3,0
  b Ljit_marked_at
1:
  ret
// A string or a number can be a part of a text as it is.
Lopt_text:
  opt_node x1,x24
  bl Lopt_is_text
  b.EQ Lopt_next
  bl Lopt_guess_number
  b.LO Lopt_convert
  b Lopt_invoke

// In:  x1 = node
// Out: EQ if its value is always a string
// Clobbers: x2, x3
Lopt_is_text:
  ldrb w2,[x1,NODE_OP]
  cmp w2,OP_AddAny
  b.EQ 1f
  cmp w2,SSAOP_CONST
  b.NE 1f
  ldr x3,[x1,NODE_IMM]
  lsr x3,x3,48
  mov x2,StrTag>>48&65535
  cmp x3,x2
1:
  ret

Lopt_math:
  cbz x24,Lopt_fail
  cmp w28,OP_Add
  b.NE 3f
  // An addition that never ran has no feedback. A text operand decides it.
  bl Lopt_operand
  opt_node x1,x0
  bl Lopt_is_text
  b.EQ 5f
  opt_node x1,x24
  bl Lopt_is_text
  b.EQ 5f
3:
  cmp w28,OP_Shl
  b.NE 2f
  // Restart before a shifted add so the exit need not keep the
  // intermediate shift alive. Both operations can then share one add.
  ldrh w0,[BCP,4]
  cmp w0,OP_Add
  b.NE 1f
  bl Lopt_checkpoint
  str xzr,[CTX,OPT_SNAPSHOT]
  b 1f
2:
  cmp w28,OP_Mod
  b.HI 1f
  cmp w28,OP_Div
  b.EQ 1f
  bl Lopt_checkpoint
1:
  bl Lopt_operand
  bl Lopt_count_truth
  str x0,[sp,-16]!
  mov x0,x24
  bl Lopt_count_truth
  mov x2,x0
  ldr x1,[sp],16
  ssa_math x1,x2,w28
  // Compute an invariant word index (offset >> shift) only once.
  cmp w28,OP_Sar
  b.NE 4f
  opt_node x0,x1
  ldrb w3,[x0,NODE_OP]
  cmp w3,SSAOP_SLOT
  b.NE 4f
  ldrb w3,[x0,NODE_FLAGS]
  and w3,w3,NODE_PRE|NODE_PHI
  cmp w3,NODE_PRE
  b.NE 4f
  opt_node x0,x2
  ldrb w3,[x0,NODE_OP]
  cmp w3,SSAOP_CONST
  b.NE 4f
  // The slot's spill field is free until allocation.
  ssa_interval x9,x27,x1
  ldr x3,[x0,NODE_IMM]
  ldr w0,[x9,INTERVAL_SPILL]
  cbz w0,3f
  opt_node x5,x0
  ldr w5,[x5,NODE_B]
  opt_node x5,x5
  ldr x5,[x5,NODE_IMM]
  cmp x3,x5
  b.EQ Lopt_result
3:
  mov w0,w28
  mov x4,0
  bl Lopt_binary
  str w0,[x9,INTERVAL_SPILL]
  opt_mark x0,NODE_PRE
  b Lopt_result
4:
  bl Lopt_whole_term
  mov w0,w28
  mov x4,0
  bl Lopt_binary
  mov x24,x0
  bl Lopt_math_marked
  cbz w0,Lopt_next
  cmp w28,OP_Mod
  b.EQ Lopt_fail
  mov w0,REP_FP
  strb w0,[x5,NODE_REP]
  b Lopt_next
5:
  mov w28,OP_AddAny
  b Lopt_concat
Lssa_key:
  // A boolean is already a primitive key, not a number.
  cbz x24,Lopt_fail
  opt_node x1,x24
  bl Lopt_is_truth
  b.EQ Lopt_next
Lopt_convert:
  cbz x24,Lopt_fail
  mov x0,x24
  bl Lopt_count_truth
  opt_mark x0,NODE_NUM
  b Lopt_result
// Add a boolean to a number. Any other sum of this form joins strings
// until a guard fails.
Lopt_sum:
  cbz x24,Lopt_fail
  bl Lopt_marked
  cbnz w0,Lopt_invoke
  bl Lopt_operand
  mov x9,x0
  mov x10,x24
  mov w11,2
1:
  opt_node x1,x9
  bl Lopt_is_truth
  b.NE 2f
  opt_node x1,x10
  bl Lopt_is_truth
  b.EQ 3f
  bl Lopt_guess_number
  b.LO 3f
2:
  mov x0,x9
  mov x9,x10
  mov x10,x0
  subs w11,w11,1
  b.NE 1b
  b Lopt_concat
3:
  mov w28,OP_Add
  b Lopt_math

// In:  x1 = node
// Out: EQ if its value is always a boolean
// Clobbers: x2, x3
Lopt_is_truth:
  ldrb w2,[x1,NODE_OP]
  cmp w2,SSAOP_BOOL
  mov w3,OP_Not
  ccmp w2,w3,4,NE
  mov w3,SSAOP_EQUAL
  ccmp w2,w3,4,NE
  b.EQ 1f
  cmp w2,SSAOP_CONST
  b.NE 1f
  ldr x3,[x1,NODE_IMM]
  sub x3,x3,JS_TAG
  sub x3,x3,2
  cmp x3,1
  cset w3,HI
  cmp w3,0
1:
  ret

// A comparison of numbers gives 0 or 1 without a boolean.
// In: x0 = operand of an arithmetic operator
// Out: x0 = node with its number if it is a boolean, or the same node
// Clobbers: x1-x7 and flags
Lopt_count_truth:
  mov x6,x30
  opt_node x1,x0
  bl Lopt_is_truth
  mov x30,x6
  b.NE 1f
  ldr x4,[x1,NODE_IMM]
  cmp w2,SSAOP_CONST
  b.EQ 2f
  cmp w2,SSAOP_BOOL
  mov w3,OP_TestSne-OP_TestLt
  ccmp x4,x3,2,EQ
  b.HI 3f
  ldp w1,w2,[x1,NODE_A]
  mov w0,SSAOP_INT_BOOL
  b Lopt_binary
1:
  ret
2:
  tst x4,1
  mov x3,0x3ff0000000000000
  csel x4,x3,xzr,NE
  b Lopt_new_constant
3:
  mov x1,x0
  mov w0,OP_ToNumeric
  mov x4,0
  b Lopt_unary
Lssa_negate:
Lopt_step:
  cbz x24,Lopt_fail
  cmp w28,OP_Neg
  b.NE 2f
  opt_node x0,x24
  ldrb w1,[x0,NODE_OP]
  cmp w1,SSAOP_CONST
  b.NE 2f
  ldr x4,[x0,NODE_IMM]
  cmp x4,JS_TAG
  b.HS 2f
  eor x4,x4,0x8000000000000000
  b Lopt_folded
2:
  bl Lopt_checkpoint
  opt_mark x24,NODE_NUM
  cmp w28,OP_Neg
  b.EQ 1f
  // A field that is not in a register stays a double unless something else
  // needs an integer.
  opt_node x0,x24
  ldrb w0,[x0,NODE_OP]
  ldr x1,[CTX,OPT_MUTABLE]
  cmp w0,OP_GetNamedOwn
  ccmp x1,0,4,EQ
  b.NE 1f
  opt_mark x24,NODE_INDEX
1:
  mov w0,w28
  mov x1,x24
  mov x4,0
  bl Lopt_unary
  b Lopt_result

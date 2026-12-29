// Check nested loops and pending branches before ordinary dispatch.
// Reads BCP, sets w28. Scratch x0-x17, x30 and flags.
  str xzr,[CTX,OPT_SNAPSHOT]
89:
  ldr x9,[CTX,OPT_CHILD]
  cbz x9,80f
  ldr x10,[x9,LOOP_LEVEL]
  ldr x11,[CTX,OPT_DEPTH]
  cmp x10,x11
  b.NE 80f
  mov x15,x11
  ldp x10,x11,[x9,LOOP_START]
  cmp BCP,x10
  b.NE 88f
  // A loop without feedback runs its test once and leaves in its body.
  ldr x12,[CTX,OPT_COLD]
  cmp BCP,x12
  b.EQ 80f
  // Arms that meet at the loop header join before the loop starts.
  ldr x12,[CTX,OPT_DIAMOND]
  cbz x12,Lopt_child_start
  ldr x13,[x12,DIAMOND_DEPTH]
  cmp x13,x15
  b.NE Lopt_child_start
  ldr x13,[x12,DIAMOND_ELSE]
  ldr x14,[x12,DIAMOND_JOIN]
  cmp x13,0
  csel x13,x14,x13,EQ
  cmp x13,BCP
  b.NE Lopt_child_start
  b 80f
88:
  cmp BCP,x11
  b.EQ Lopt_child_back
  b.LO 80f
  // A cold arm can leave before this loop.
  ldr x0,[x9,LOOP_HEADER]
  cbnz x0,Lopt_cold_loop
  bl Lopt_next_child
  b 89b
80:
  // Both layouts hold ordinary fields. At emission the guarded shape
  // selects either inline storage or the current value vector.
  ldrh w28,[BCP]
  cmp w28,OP_GetNamedOutline
  mov w0,OP_GetNamedOwn
  csel w28,w0,w28,EQ
  cmp w28,OP_SetNamedOutline
  mov w0,OP_SetNamedOwn
  csel w28,w0,w28,EQ
  // The cell of a loop variable is part of the operand, see CONTEXT_CELL.
  sub w0,w28,OP_LdaCell
  cmp w0,OP_StaCell-OP_LdaCell
  sub w0,w28,OP_LdaCell-OP_LdaContext
  csel w28,w0,w28,LS
  // A comparison with true, false, null or undefined is never numeric.
  // Without feedback the bytecode does not say so.
  sub w0,w28,OP_TestEq
  cmp w0,OP_TestSne-OP_TestEq
  b.HI 81f
  cbz x24,81f
  opt_node x1,x24
  ldrb w2,[x1,NODE_OP]
  cmp w2,SSAOP_CONST
  b.NE 81f
  ldr x1,[x1,NODE_IMM]
  sub x1,x1,JS_TAG
  cmp x1,3
  add w0,w0,OP_TestEqAny
  csel w28,w0,w28,LS
81:
  cmp w28,OP_SaveArgs
  b.EQ Lopt_save_arguments
  ldr x9,[CTX,OPT_ARGS]
  ldr x10,[CTX,OPT_DEPTH]
  cbz x9,Lopt_plain_op
  cmp x9,x10
  b.EQ Lopt_argument_op
Lopt_plain_op:
  cmp w28,OP_JmpArrays
  b.EQ Lopt_arrays
  cmp w28,OP_JmpFused
  b.EQ Lopt_fused
  ldr x9,[CTX,OPT_DIAMOND]
  cbz x9,6f
  ldr x10,[x9,DIAMOND_DEPTH]
  ldr x9,[CTX,OPT_DEPTH]
  cmp x9,x10
  b.EQ 79f
  b 7f
6:
  ldr x9,[CTX,OPT_DEPTH]
  cbnz x9,7f
  ldr x9,[CTX,OPT_BRANCH]
  cbz x9,0f
7:
  bl Lopt_deferred_access
  ldr x9,[CTX,OPT_BRANCH]
  cbz x9,8f
  cmp BCP,x9
  b.NE 71f
  // An arm that does not return needs a join.
  ldr x9,[CTX,OPT_SHORT]
  cbz x9,Lopt_mutate
71:
  cmp w28,OP_Jmp
  b.EQ Lopt_jump
  cmp w28,OP_Call
  mov w0,OP_GetNamedMega
  ccmp w28,w0,4,NE
  b.EQ Lopt_fail
  cmp w28,OP_SetNamedOwn
  b.NE 81f
  ldr x9,[CTX,OPT_RECORD]
  cbz x9,Lopt_fail
81:
  cmp w28,OP_SetKeyed
  b.EQ Lopt_fail
8:
  ldr x9,[CTX,OPT_RECORD]
  cbz x9,9f
  cmp w28,OP_GetNamedOwn
  b.EQ Lopt_field
  cmp w28,OP_SetNamedOwn
  b.EQ Lopt_dynamic
  cmp w28,OP_GetNamedChain
  b.EQ Lopt_case_method
  cmp w28,OP_GetNamed
  b.EQ Lopt_case_field
  cmp w28,OP_GetNamedPoly
  b.EQ Lopt_case_field
  cmp w28,OP_Call
  b.EQ Lopt_call
  cmp w28,OP_ToNumeric
  b.LS 9f
  cmp w28,OP_Debug
  b.EQ 9f
  cmp w28,OP_Return
  b.NE Lopt_fail
9:
  ldr x9,[CTX,OPT_RECORD]
  ldr x10,[CTX,OPT_BRANCH]
  orr x9,x9,x10
  cbnz x9,90f
  bl Lopt_takes_bigint
  b.EQ Lopt_bigint_operator
  bl Lopt_takes_word
  b.EQ Lopt_word_element
90:
  cmp w28,OP_GetNamed
  b.EQ Lopt_predict
  cmp w28,OP_SetNamed
  b.EQ Lopt_dict_store
  sub w0,w28,OP_JmpIfTrue
  cmp w0,1
  b.LS Lopt_cond
  cmp w28,OP_GetArrayLength
  b.EQ Lopt_array
  cmp w28,OP_GetKeyed
  b.EQ Lopt_array
  cmp w28,OP_GetText
  b.EQ Lopt_text_index
  cmp w28,OP_Undefs
  b.EQ Lopt_undefs
  cmp w28,OP_Jmp
  b.EQ 791f
  sub w0,w28,OP_TestEqAny
  cmp w0,OP_TestSneAny-OP_TestEqAny
  b.LS Lopt_test
  cmp w28,OP_GetNamedPoly
  b.EQ Lopt_pick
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
  cmp w28,OP_Not
  b.EQ Lopt_not
  cmp w28,OP_Return
  b.EQ Lopt_return
  cmp w28,OP_SetNamedOwn
  b.EQ Lopt_field
  cmp w28,OP_SetNamedAdd
  b.EQ Lopt_initializer_end
  cmp w28,OP_SetNamedPoly
  b.EQ Lopt_poly_store
  cmp w28,OP_SetKeyed
  b.EQ Lopt_array
  cmp w28,OP_Mov
  b.EQ Lopt_test_equality
  sub w0,w28,OP_LdaContext
  cmp w0,1
  b.LS Lopt_context
  cmp w28,OP_LdaLate
  b.EQ Lopt_late
  cmp w28,OP_Unary
  b.EQ Lopt_op_unary
  adr x9,Lopt_inline_ops
  ldrb w0,[x9,x28]
  tbz w0,0,Lopt_fail
  tbnz w0,4,Lopt_fail
  b Lopt_test_equality
0:
  ldr x10,[CTX,OPT_ARMS]
  cbz x10,79f
  ldr x11,[CTX,OPT_SECOND]
  cbz x11,78f
  add x12,BCP,6
  cmp x12,x11
  b.EQ Lopt_switch_arm
  b.HI Lopt_fail
  b 77f
78:
  ldr x11,[CTX,OPT_MEET]
  cmp BCP,x11
  b.EQ Lopt_switch_arm
  b.HI Lopt_fail
77:
  ldr x0,[CTX,OPT_FILTER_PC]
  cmp BCP,x0
  b.EQ 801f
  sub w0,w28,OP_Jmp
  cmp w0,OP_JmpLoop-OP_Jmp
  b.LS Lopt_fail
  sub w0,w28,OP_TestLt
  cmp w0,OP_TestSne-OP_TestLt
  b.LS Lopt_fail
  sub w0,w28,OP_TestEqAny
  cmp w0,3
  b.LS Lopt_fail
79:
  ldr x10,[CTX,OPT_DIAMOND]
  cbnz x10,792f
  // The end of an arm whose other arm left the loop, or a protected range
  // before its handler.
  cmp w28,OP_Jmp
  b.NE 801f
791:
  bl Lopt_jump_target
  b.LO Lopt_jump
  b Lopt_fail
792:
  ldr x11,[x10,DIAMOND_ELSE]
  cbz x11,802f
  cmp BCP,x11
  b.EQ Lopt_then
  b.HI Lopt_shared_join
  cmp w28,OP_Jmp
  b.NE 803f
  bl Lopt_jump_target
  cmp x0,x11
  b.LO Lopt_jump
  mov x0,BCP
  bl Lopt_final
  b.NE Lopt_then
  cbz x24,Lopt_then
  mov BCP,x0
  b Lopt_arm_return
802:
  ldr x11,[x10,DIAMOND_JOIN]
  cmp BCP,x11
  b.EQ Lopt_merge
  b.HI Lopt_fail
  cmp w28,OP_Jmp
  b.NE 803f
  bl Lopt_jump_target
  mov BCP,x0
  cmp BCP,x11
  b.EQ Lopt_merge
  b.LO Lopt_bytecode
  // A break in the second arm can bypass the join.
  ldr x0,[CTX,OPT_DEPTH]
  cbnz x0,Lopt_fail
  ldr x0,[CTX,OPT_LOOP]
  cbz x0,Lopt_fail
  ldr x0,[CTX,JIT_OPT]
  cmp BCP,x0
  b.LO Lopt_fail
  b Lopt_join_arm
803:
  ldr x0,[CTX,OPT_LOOP]
  cbz x0,805f
  ldr x0,[CTX,OPT_DEPTH]
  cbnz x0,805f
  ldr x0,[CTX,JIT_CODE]
  sub x0,BCP,x0
  ldr x1,[CTX,JIT_TARGETS]
  add x1,x1,x0,lsl 2
  ldr x1,[x1]
  cbz x1,805f
  ldr x1,[x1,JIT_MARK_FLAGS]
  mov w8,LEAVE_FORM
  tbz x1,JIT_MARK_HEADER_BIT,805f
  ldr x0,[CTX,OPT_STRAIGHT]
  tbz x0,1,Lopt_cold_arm
  b Lopt_fail
805:
  ldr x0,[CTX,OPT_DEPTH]
  cbnz x0,806f
  mov x0,BCP
  bl Lopt_supported
  cbz w4,Lopt_unknown_arm
806:
  bl Lopt_deferred_access
  bl Lopt_text_operand
  b.EQ Lopt_untrained_arm
  cmp w28,OP_GetNamed
  b.NE 807f
  bl Lopt_accessor
  cbz x0,Lopt_untrained_arm
  b 801f
807:
  cmp w28,OP_SetNamed
  b.NE 808f
  bl Lopt_setter
  cbnz x0,801f
808:
  cmp w28,OP_Return
  b.EQ Lopt_arm_return
  cmp w28,OP_SetNamedPoly
  b.EQ 801f
  cmp w28,OP_SetNamedAdd
  b.EQ 801f
  sub w0,w28,OP_JmpIfPresent
  cmp w0,OP_JmpIfNullish-OP_JmpIfPresent
  b.LS 801f
  cmp w28,OP_New
  b.EQ 801f
  sub w0,w28,OP_GetNamedArray
  cmp w0,OP_GetNamedFn-OP_GetNamedArray
  b.LS 801f
  cmp w28,OP_GetNamedKind
  b.EQ 801f
  cmp w28,OP_GetNamedSame
  b.EQ 801f
  cmp w28,OP_GetNamedStr
  b.EQ 801f
  cmp w28,OP_GetNamedChain
  b.EQ 801f
  cmp w28,OP_Call
  b.NE 804f
  ldr x0,[CTX,OPT_DEPTH]
  cbnz x0,Lopt_call
  ldr x0,[CTX,JIT_CODE]
  sub x0,BCP,x0
  str x0,[CTX,JIT_POS]
  str x0,[CTX,JIT_DPOS]
  b Lopt_call
804:
  sub w0,w28,OP_IterOpen
  cmp w0,OP_IterClose-OP_IterOpen
  b.LS 801f
  cmp w28,OP_IsNumber
  b.EQ 801f
  cmp w28,OP_IsType
  b.EQ 801f
  cmp w28,OP_InstanceOf
  b.EQ 801f
  cmp w28,OP_Not
  b.EQ 801f
  // Field writes end the current checkpoint. A later exit restarts
  // inside the arm, with the map for that path.
  cmp w28,OP_GetArrayLength
  b.EQ 801f
  cmp w28,OP_GetTypedField
  b.EQ 801f
  cmp w28,OP_GetKeyed
  mov w0,OP_GetText
  ccmp w28,w0,4,NE
  b.EQ 801f
  sub w0,w28,OP_GetTyped
  cmp w0,2*SSA_TYPED_KINDS
  b.LO 801f
  cmp w28,OP_GetNamedPoly
  b.EQ 801f
  cmp w28,OP_GetNamedMega
  b.EQ 801f
  cmp w28,OP_GetNamedOwn
  b.EQ 801f
  cmp w28,OP_SetNamedOwn
  b.EQ 801f
  // Operators that have seen other values than numbers.
  sub w0,w28,OP_AddAny
  cmp w0,OP_TestSneAny-OP_AddAny
  b.LS 801f
  sub w0,w28,OP_BitOrAny
  cmp w0,OP_ShrAny-OP_BitOrAny
  b.LS 801f
  sub w0,w28,OP_Concat
  cmp w0,OP_Append-OP_Concat
  b.LS 801f
  cmp w28,OP_ToNumeric
  b.LS 801f
  sub w0,w28,OP_JmpIfTrue
  cmp w0,1
  b.LS 801f
  sub w0,w28,OP_LdaContext
  cmp w0,1
  b.LS 801f
  cmp w28,OP_TDZ
  b.EQ 801f
  cmp w28,OP_Debug
  b.EQ 801f
  cmp w28,OP_EvalVar
  b.EQ 801f
  cmp w28,OP_SuperBase
  mov w0,OP_CheckThis
  ccmp w28,w0,4,NE
  b.EQ 801f
  sub w0,w28,OP_GetPrivate
  cmp w0,OP_SetPrivate-OP_GetPrivate
  b.HI 805f
  ldr x0,[BCP,2+PRIVATE_SITE_KIND]
  ldrh w1,[BCP,2+PRIVATE_SITE_RECORD]
  orr x0,x0,x1
  cbz x0,Lopt_untrained_arm
  b 801f
805:
  ldr x0,[CTX,OPT_LOOP]
  cmp x0,0
  mov w0,OP_SetKeyed
  ccmp w28,w0,0,EQ
  b.EQ 801f
  cmp w28,OP_LocalClosure
  b.EQ 801f
  bl Lopt_takes_word
  b.NE Lopt_unknown_arm
801:
  bl Lopt_takes_bigint
  b.EQ Lopt_bigint_operator
  bl Lopt_takes_word
  b.EQ Lopt_word_element
  ldr x9,[CTX,OPT_DEPTH]
  cbnz x9,Lopt_test_equality
  ldr x9,[CTX,JIT_CODE]
  sub x9,BCP,x9
  str x9,[CTX,JIT_POS]
  str x9,[CTX,JIT_DPOS]
  bl Ljit_nospec
  cbz w0,Lopt_test_equality
  opt_no_guess w28,w0
  b.NE 7f
  ldr x0,[CTX,OPT_NESTED]
  cbnz x0,Lopt_test_equality
  // Without hoisting, each loop iteration has its own guards.
  ldr x0,[CTX,OPT_MUTABLE]
  cbnz x0,Lopt_test_equality
  b Lopt_mutate
7:
  cmp w28,OP_JmpIfNullish
  b.EQ Lopt_nullish
  // An object comparison may have replaced a numeric test.
  sub w1,w28,OP_TestEqAny
  cmp w1,1
  b.LS Lopt_test
  cmp w28,OP_GetArrayLength
  b.NE 70f
  ldr x0,[BCP,2+IC_LENGTH_KIND]
  cmp x0,Arguments
  // Baseline code reads this length and the elements without a call.
  b.EQ Lopt_fail
  b Lopt_text_length
70:
  cmp w28,OP_GetKeyed
  mov w0,OP_GetText
  ccmp w28,w0,4,NE
  b.EQ Lopt_invoke
  cmp w28,OP_Call
  b.NE 71f
  bl Lopt_calls_at
  b.EQ Lopt_call
71:
  cmp w28,OP_SetKeyed
  ldr x0,[CTX,OPT_LOOP]
  ccmp x0,0,0,EQ
  b.EQ Lopt_invoke
  cmp w28,OP_SetKeyed
  b.NE 72f
  bl Lopt_writes_object
  b.EQ Lopt_invoke
72:
  ssa_keyed_store w28,Lopt_append
  sub w1,w28,OP_GetTyped
  cmp w1,5
  b.LS Lopt_read_element
  // A dispatch needs new cases. Rebuilding this same graph may
  // have recorded the new count already.
  cmp w28,OP_SetNamedPoly
  b.NE 3f
  ldr x1,[CTX,OPT_RETRY]
  cbnz x1,Lopt_poly_store
  ldur w1,[BCP,6]
  ldur w2,[BCP,IC_SET_TRIED+2]
  add w1,w1,TRIED_LIMIT
  cmp w1,w2
  b.NE Lopt_poly_store
  ldr x0,[CTX,OPT_NESTED]
  cbnz x0,Lopt_poly_store
  b Lopt_fail
3:
  cmp w28,OP_GetNamedPoly
  b.NE 2f
  ldr x1,[CTX,OPT_RETRY]
  cbnz x1,Lopt_poly
  ldur x1,[BCP,42]
  ldr x2,[x1,IC_POLY_TRIED]
  ldr x1,[x1]
  add x1,x1,TRIED_LIMIT
  cmp x1,x2
  b.NE Lopt_poly
  // The inner OSR may have consumed these cases in its own graph.
  ldr x0,[CTX,OPT_NESTED]
  cbnz x0,Lopt_poly
  b Lopt_fail
2:
  cmp w28,OP_GetNamed
  b.EQ Lopt_predict
  cmp w28,OP_GetNamedMega
  mov w0,OP_SetNamed
  ccmp w28,w0,4,NE
  mov w0,OP_Call
  ccmp w28,w0,4,NE
  b.EQ Lopt_invoke
  // Operators on other values have a generic form.
  sub w1,w28,OP_AddAny
  cmp w1,OP_TestGeAny-OP_AddAny
  b.LS Lopt_test_equality
  sub w1,w28,OP_BitOrAny
  cmp w1,OP_ShrAny-OP_BitOrAny
  b.LS Lopt_test_equality
  cmp w28,OP_Unary
  b.EQ Lopt_op_unary
  // A failed integer specialization can still use double arithmetic.
  sub w1,w28,OP_Add
  cmp w1,OP_Mul-OP_Add
  b.HI Lopt_fail
Lopt_test_equality:
  sub w9,w28,OP_TestEqAny
  cmp w9,OP_TestSneAny-OP_TestEqAny
  b.LS Lopt_test
  cmp w28,OP_BitAndAny
  b.NE 4f
  ldr x0,[CTX,OPT_DEPTH]
  cbnz x0,Lopt_loose
  ldr x0,[CTX,OPT_LOOP]
  cbz x0,Lopt_loose
  bl Lopt_marked
  cbnz w0,Lopt_loose
  b Lopt_test
4:
  cmp w28,OP_NewTarget
  b.EQ Lopt_new_target
  sub w9,w28,OP_LdaOuter
  cmp w9,1
  b.LS Lopt_outer
  sub w1,w28,OP_SubAny
  cmp w1,OP_TestGeAny-OP_SubAny
  b.LS Lopt_loose
  sub w1,w28,OP_BitOrAny
  cmp w1,OP_ShrAny-OP_BitOrAny
  b.LS Lopt_loose
  cmp w28,OP_InstanceOf
  b.EQ Lopt_instance
  cmp w28,OP_Binary
  b.EQ Lopt_operator
  cmp w28,OP_AddAny
  b.EQ Lopt_sum
  cmp w28,OP_IsNumber
  b.EQ Lopt_is_number
  cmp w28,OP_IsType
  b.EQ Lopt_is_type
  cmp w28,OP_Unary
  b.EQ Lopt_op_unary
  sub w1,w28,OP_Concat
  cmp w1,OP_Append-OP_Concat
  b.LS Lopt_concat
  sub w1,w28,OP_JmpIfTrue
  cmp w1,OP_JmpIfFalse-OP_JmpIfTrue
  b.LS Lopt_cond
  sub w1,w28,OP_JmpIfPresent
  cmp w1,OP_JmpIfNullish-OP_JmpIfPresent
  b.LS Lopt_nullish
  cmp w28,OP_Not
  b.EQ Lopt_not
  cmp w28,OP_Debug
  b.EQ Lopt_debug
  cmp w28,OP_EvalVar
  b.EQ Lopt_eval_var
  cmp w28,OP_TDZ
  b.NE Lssa_dispatch
  cbz x24,Lopt_fail
  bl Lopt_checkpoint
  mov x1,x24
  mov w0,w28
  mov x4,0
  bl Lopt_unary
  b Lopt_next

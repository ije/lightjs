// Save the binding selected before evaluating a right-hand side.
Lgen_capture:
  entry
  imm(B,5)
  invoke(Lgen_eval_check)
  jz(A,1f)
  mov R,A
  invoke(Lgen_temp)
  st32(a,R,0)
  mov A,R
1:
  leave

// Assignment node R.
// Jump over a logical right-hand side if the accumulator wins.
Lgen_shortcut:
  imm(A,OP_JmpIfFalse)
  cmp B,TOK_AND
  eq Lgen_jump
  imm(A,OP_JmpIfTrue)
  cmp B,TOK_OR
  eq Lgen_jump
  imm(A,OP_JmpIfPresent)
  cmp B,TOK_NULLISH
  eq Lgen_jump
  imm(A,0)
  ret

// Sloppy call targets throw before the RHS or numeric conversion.
Lgen_invalid_call:
  invoke(Lgen_expr)
  gen_at R
  imm(A,OP_Unary)
  imm(B,Name)
  invoke(Lgen_op_u16)
  leave

// The right-hand side never runs, but its syntax must be checked.
Lgen_invalid_assign:
  invoke(Lgen_expr)
  gen_at R
  imm(A,OP_Unary)
  imm(B,Name)
  invoke(Lgen_op_u16)
  ld(A,R,AST_C)
  invoke(Lgen_expr)
  leave

// The errors of a store to a variable are at the assignment.
// In: R = assignment or update
// Clobbers: A
Lgen_place_store:
  ld(A,R,AST_B)
  ld(A,A,AST_B)
  jz(A,1f)
  ld32(a,A,VAR_KIND)
  cmp A,TOK_CONST
  eq 1f
  cmp A,VAR_SELF
  eq 1f
  ret
1:
  ld32(a,R,AST_POS)
  jump Lgen_place

Lgen_assign:
  ld(A,R,AST_B)
  ld32(b,A,AST_KIND)
  cmp B,AST_CALL
  eq Lgen_invalid_assign
  imm(A,0)
  keep(A,A)
  ld(A,S,GEN_TEMP)
  keep(A,A)
  ld(A,R,AST_B)
  ld32(b,A,AST_KIND)
  cmp B,AST_ARRAY
  eq 13f
  cmp B,AST_OBJECT
  ne 14f
13:
  ld(A,R,AST_C)
  invoke(Lgen_expr)
  ld(A,R,AST_B)
  ld32(b,A,AST_KIND)
  cmp B,AST_ARRAY
  ne 131f
  // It is the value that is not iterable.
  ld(B,R,AST_C)
  ld32(b,B,AST_POS)
  st32(b,A,AST_POS)
131:
  invoke(Lgen_pattern)
  jump Lgen_assign_done
14:
  cmp B,AST_IDENT
  ne Lgen_assign_property
  // Resolve the reference before a sloppy eval on the right can
  // introduce a nearer binding with the same name.
  ld(C,S,GEN_WITH)
  jnz(C,81f)
  ld(C,S,PARSE_FN)
  ld(C,C,FUNC_FLAGS)
  imm(D,FUNC_FLAG_EVAL_CALL+FUNC_FLAG_STRICT)
  mask(C,D)
81:
  st(C,SP,8)
  jz(C,10f)
  invoke(Lgen_capture)
  st(A,SP,8)
10:
  ld(A,R,AST_B)
  ld32(b,R,AST_KIND)
  cmp B,AST_USING_BIND
  eq 1f
  ld(B,R,AST_A)
  jz(B,1f)
  minus(B,TOK_OR)
  cmp B,TOK_NULLISH-TOK_OR
  hi 15f
  ld(C,S,GEN_WITH)
  jz(C,16f)
  ld(B,SP,8)
  jz(B,16f)
  invoke(Lgen_read_capture)
  jump 17f
16:
  invoke(Lgen_expr)
17:
  ld(B,R,AST_A)
  invoke(Lgen_shortcut)
  st(A,SP,16)
  jump 1f
15:
  // x op= v: read x first.
  ld(C,S,GEN_WITH)
  jz(C,11f)
  ld(B,SP,8)
  jz(B,11f)
  invoke(Lgen_read_capture)
  invoke(Lgen_temp)
  keep(A,A)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  jump 12f
11:
  // The discarded append is the only read allowed to keep its prefix
  // open. Evaluate the left side before any writes on the right.
  ld(B,R,AST_A)
  cmp B,TOK_APPEND
  ne 111f
  mov C,A
  gen_at C
  ld(A,C,AST_B)
  ld32(b,A,VAR_WHERE)
  invoke(Lgen_load_slot)
  invoke(Lgen_temp)
  keep(A,A)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  jump 12f
111:
  ld(B,R,AST_C)
  invoke(Lgen_to_reg)
  keep(A,A)
12:
  ld(A,R,AST_C)
  ld(B,R,AST_A)
  cmp B,TOK_APPEND
  ne 121f
  ld32(b,A,AST_KIND)
  cmp B,AST_BINARY
  ne 121f
  invoke(Lgen_is_text)
  ne 121f
  imm(B,TEXT_LEVELS)
  invoke(Lgen_parts)
  gen_at R
  take(B,C)
  imm(A,OP_Append)
  invoke(Lgen_join)
  jump 2f
121:
  invoke(Lgen_expr)
  gen_at R
  take(B,C)
  ld(A,R,AST_A)
  invoke(Lgen_emit_binary)
  jump 2f
1:
  ld(A,R,AST_C)
  // Assignment to an identifier gives an anonymous function its name.
  ld32(b,A,AST_KIND)
  cmp B,AST_CLASS
  eq 10f
  cmp B,AST_FUNCTION
  ne 11f
10:
  ld(B,A,AST_A)
  ld(C,B,FUNC_NAME)
  jnz(C,11f)
  ld(C,R,AST_B)
  ld32(d,C,AST_POS)
  shrq(D,31)
  jnz(D,11f)
  ld(C,C,AST_A)
  st(C,B,FUNC_NAME)
11:
  invoke(Lgen_expr)
  ld32(b,R,AST_KIND)
  cmp B,AST_USING_BIND
  ne 2f
  ld(A,R,AST_A)
  invoke(Lgen_resource_use)
2:
  invoke(Lgen_place_store)
  ld(A,R,AST_B)
  ld(B,SP,8)
  invoke(Lgen_store_binding)
  jump Lgen_assign_done
Lgen_assign_property:
  cmp B,AST_SUPER_GET
  ne 32f
  ld(B,R,AST_A)
  jnz(B,33f)
  invoke(Lgen_super_name)
  jz(A,33f)
  invoke(Lgen_super_store)
  jump Lgen_assign_done
33:
  ld(A,R,AST_B)
  ld(B,R,AST_A)
  invoke(Lgen_super_ref)
  keep(A,C)
  ld(B,R,AST_A)
  jz(B,Lgen_assign_rhs)
  jump Lgen_assign_compound
32:
  cmp B,AST_MEMBER
  ne 5f
  // o.k = v
  ld(A,A,AST_A)
  ld(B,R,AST_C)
  invoke(Lgen_to_reg)
  keep(A,A)
  ld(B,R,AST_A)
  jz(B,4f)
  mov B,A
  ld(C,R,AST_B)
  gen_at C
  imm(A,OP_GetNamed)
  invoke(Lgen_op_reg)
  keep(R,R)
  ld(R,R,AST_B)
  invoke(Lgen_key)
  take(R,A)
  ld(B,R,AST_A)
  invoke(Lgen_shortcut)
  jz(A,31f)
  st(A,SP,32)
  jump 4f
31:
  invoke(Lgen_temp)
  keep(A,A)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  ld(A,R,AST_C)
  invoke(Lgen_expr)
  gen_at R
  take(B,C)
  ld(A,R,AST_A)
  invoke(Lgen_emit_binary)
  jump 41f
4:
  ld(A,R,AST_C)
  invoke(Lgen_expr)
41:
  gen_at R
  take(B,C)
  invoke(Lgen_set_member)
  jump Lgen_assign_done
5:
  // o[k] = v
  keep(A,A)
  ld(A,A,AST_A)
  imm(B,0)
  invoke(Lgen_expr)
  invoke(Lgen_temp)
  mov B,A
  take(C,D)
  keep(A,C)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  ld(A,SP,8)
  ld(A,A,AST_B)
  invoke(Lgen_expr)
  ld(B,R,AST_A)
  jz(B,51f)
  ld(B,SP,0)
  invoke(Lgen_primitive_key)
51:
  invoke(Lgen_temp)
  st(A,SP,8)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  ld(B,R,AST_A)
  jz(B,Lgen_assign_rhs)
  ld(B,SP,0)
  invoke(Lgen_target_get)
Lgen_assign_compound:
  ld(B,R,AST_A)
  invoke(Lgen_shortcut)
  jz(A,52f)
  st(A,SP,32)
  jump Lgen_assign_rhs
52:
  invoke(Lgen_temp)
  keep(A,A)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  ld(A,R,AST_C)
  invoke(Lgen_expr)
  gen_at R
  take(B,C)
  ld(A,R,AST_A)
  invoke(Lgen_emit_binary)
  jump 7f
Lgen_assign_rhs:
  ld(A,R,AST_C)
  invoke(Lgen_expr)
7:
  gen_at R
  take(B,C)
  ld(A,R,AST_B)
  invoke(Lgen_set_keyed)
Lgen_assign_done:
  take(A,B)
  st(A,S,GEN_TEMP)
  take(A,B)
  jz(A,10f)
  invoke(Lgen_label)
10:
  leave

// G points to a saved lookup. D selects a load or a store.
Lgen_reuse_binding:
  ld16(c,G,-2)
  imm(E,WIDE_OPERAND)
  cmp C,E
  ne 1f
  ld32(b,G,-10)
  gen_op OP_Wide
  st32(b,J,0)
  plus(J,4)
1:
  ld32(b,G,0)
  plus(B,6)
  bits(B,D)
  gen_op OP_EvalVar
  st16(b,J,0)
  st16(c,J,2)
  plus(J,4)
  mov A,J
  plus(J,4)
  ret

// Store the accumulator in identifier node A.
Lgen_store_ident:
  imm(B,0)
Lgen_store_binding:
  entry
  mov R,A
  mov G,B
  ld(B,R,AST_A)
  ld32(b,B,NAME_STRICT)
  jz(B,1f)
  ld(B,S,PARSE_FN)
  ld(B,B,FUNC_FLAGS)
  mask(B,FUNC_FLAG_STRICT)
  jnz(B,Lreject_strict_store)
1:
  jz(G,11f)
  imm(D,0)
  invoke(Lgen_reuse_binding)
  jump 12f
11:
  imm(B,1)
  invoke(Lgen_eval_check)
12:
  keep(A,A)
  ld(A,R,AST_B)
  jz(A,1f)
  ld32(b,A,VAR_KIND)
  cmp B,VAR_PARAM
  eq 14f
  cmp B,TOK_LET
  eq 14f
  cmp B,TOK_CONST
  ne 15f
14:
  // Only the binding's own declaration may initialize the slot.
  ld32(c,A,VAR_INIT)
  ld32(d,R,AST_POS)
  xorq(D,C)
  mask(D,VAR_ESCAPES-1)
  jnz(D,140f)
  // A case label can skip a declaration.
  ld(C,S,GEN_LOOP)
142:
  jz(C,143f)
  ld(D,C,CONTROL_KIND)
  cmp D,CONTROL_SWITCH
  eq 13f
  ld(C,C,CONTROL_PARENT)
  jump 142b
143:
  gen_position
  st32(c,A,VAR_HOME)
  jump 13f
140:
  gen_check_ready A,141f
  cmp B,TOK_CONST
  eq 16f
  jump 13f
141:
  invoke(Lgen_temp)
  keep(A,A)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  ld(A,R,AST_B)
  invoke(Lgen_load_var)
  gen_at R
  gen_op OP_TDZ
  take(B,C)
  st(B,S,GEN_TEMP)
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
  ld(A,R,AST_B)
  ld32(b,A,VAR_KIND)
  cmp B,TOK_CONST
  eq 16f
  jump 13f
15:
  cmp B,VAR_SELF
  ne 13f
  ld(A,S,PARSE_FN)
  ld(A,A,FUNC_FLAGS)
  mask(A,FUNC_FLAG_STRICT)
  jz(A,2f)
16:
  imm(A,OP_Unary)
  imm(B,Const)
  invoke(Lgen_op_u16)
  jump 2f
13:
  invoke(Lgen_store_var)
  jump 2f
1:
  ld(A,R,AST_A)
  imm(B,0)
  invoke(Lgen_late_record)
  invoke(Lgen_operand)
  imm(A,OP_StaLate)
  invoke(Lgen_op_u16)
2:
  take(A,B)
  jz(A,3f)
  invoke(Lgen_label)
3:
  leave

// ++x, x++ and the same on properties. AST_C is set for a prefix update
// or when the old value is not used.
Lgen_update:
  ld(A,R,AST_B)
  ld32(b,A,AST_KIND)
  cmp B,AST_CALL
  eq Lgen_invalid_call
  ld(A,S,GEN_TEMP)
  keep(A,A)
  ld(A,R,AST_B)
  ld32(b,A,AST_KIND)
  cmp B,AST_IDENT
  ne 3f
  ld(C,S,GEN_WITH)
  st(C,SP,8)
  jz(C,11f)
  invoke(Lgen_capture)
  st(A,SP,8)
  jz(A,10f)
  mov B,A
  ld(A,R,AST_B)
  invoke(Lgen_read_capture)
  jump 12f
10:
  ld(A,R,AST_B)
11:
  invoke(Lgen_expr)
12:
  gen_at R
  ld(B,R,AST_C)
  jnz(B,1f)
  gen_op OP_ToNumeric
  invoke(Lgen_temp)
  keep(A,A)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  invoke(Lgen_step)
  ld(A,R,AST_B)
  ld(B,SP,24)
  invoke(Lgen_store_binding)
  take(B,C)
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
  jump Lgen_update_done
1:
  invoke(Lgen_step)
  ld(A,R,AST_B)
  ld(B,SP,8)
  invoke(Lgen_store_binding)
  jump Lgen_update_done
3:
  cmp B,AST_SUPER_GET
  ne 31f
  imm(B,1)
  invoke(Lgen_super_ref)
  keep(A,C)
  jump 51f
31:
  cmp B,AST_MEMBER
  ne 5f
  ld(A,A,AST_A)
  imm(B,0)
  invoke(Lgen_to_reg)
  keep(A,A)
  mov B,A
  ld(C,R,AST_B)
  gen_at C
  imm(A,OP_GetNamed)
  invoke(Lgen_op_reg)
  keep(R,R)
  ld(R,R,AST_B)
  invoke(Lgen_key)
  take(R,A)
  gen_at R
  imm(A,-1)
  ld(B,R,AST_C)
  jnz(B,4f)
  gen_op OP_ToNumeric
  invoke(Lgen_temp)
  keep(A,A)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  take(A,B)
4:
  keep(A,A)
  invoke(Lgen_step)
  ld(B,SP,16)
  ld(C,SP,0)
  cmp C,0
  negv 43f
  // The old value is the result.
  st(R,S,GEN_EFFECT)
43:
  invoke(Lgen_set_member)
  take(B,C)
  plus(SP,16)
  cmp B,0
  negv Lgen_update_done
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
  jump Lgen_update_done
5:
  keep(A,A)
  ld(A,A,AST_A)
  invoke(Lgen_expr)
  invoke(Lgen_temp)
  mov B,A
  take(C,D)
  keep(A,C)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  ld(A,SP,8)
  ld(A,A,AST_B)
  invoke(Lgen_expr)
  ld(B,SP,0)
  invoke(Lgen_primitive_key)
  invoke(Lgen_temp)
  st(A,SP,8)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  ld(B,SP,0)
  invoke(Lgen_target_get)
51:
  gen_at R
  imm(A,-1)
  ld(B,R,AST_C)
  jnz(B,6f)
  gen_op OP_ToNumeric
  invoke(Lgen_temp)
  keep(A,A)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  take(A,B)
6:
  keep(A,A)
  invoke(Lgen_step)
  ld(B,SP,16)
  ld(C,SP,24)
  ld(A,R,AST_B)
  invoke(Lgen_set_keyed)
  take(B,C)
  plus(SP,16)
  cmp B,0
  negv Lgen_update_done
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
Lgen_update_done:
  take(A,B)
  st(A,S,GEN_TEMP)
  leave

// Store the accumulator in the named member of assignment R. Keep a value that
// is still used in a register, so that machine code can run a setter in place:
// an exit in its body returns another value.
// In: B = object register, R = assignment or update (AST_*)
// Out: J advanced. The code preserves the accumulator
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, S, R
Lgen_set_member:
  entry
  keep(B,B)
  ld(C,S,GEN_EFFECT)
  cmp C,R
  eq 1f
  invoke(Lgen_temp)
  st(A,SP,8)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  ld(B,SP,0)
1:
  imm(A,OP_SetNamed)
  invoke(Lgen_op_reg)
  keep(R,R)
  ld(R,R,AST_B)
  invoke(Lgen_key)
  take(R,A)
  take(C,B)
  ld(D,S,GEN_EFFECT)
  cmp D,R
  eq 2f
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
2:
  leave

// Convert the computed key of the target of node R before it is used twice.
// In: B = object register, the key is in the accumulator
Lgen_primitive_key:
  ld(C,R,AST_B)
  ld(C,C,AST_B)
  ld32(c,C,AST_KIND)
  imm(A,OP_KeyPrimitive)
  cmp C,AST_PRIVATE
  ne Lgen_op_reg
  ret
// Read the target of node R.
// In: B = object register, the key is in the accumulator
Lgen_target_get:
  entry
  ld(R,R,AST_B)
  invoke(Lgen_get_keyed)
  leave

// Inc or Dec for update node R.
Lgen_step:
  imm(A,OP_Inc)
  ld(B,R,AST_A)
  cmp B,1
  eq 1f
  imm(A,OP_Dec)
1:
  st16(a,J,0)
  plus(J,2)
  ret

// A chain of + with text in it becomes one instruction that joins its operands.

// In: A = expression
// Out: EQ if its value is always text and the first nodes show it
// Clobbers: B, C, D
// Preserves: A, E, F, G, H, T, P, K, J, S, R
Lgen_is_text:
  entry
  mov R,A
  imm(C,TEXT_LEVELS+1)
  invoke(Lgen_text_node)
  mov A,R
  leave
Lgen_text_node:
  entry
1:
  minus(C,1)
  cmp C,0
  negv 9f
  ld32(b,A,AST_KIND)
  cmp B,AST_STRING
  eq 9f
  cmp B,AST_CONCAT
  eq 9f
  ld(D,A,AST_A)
  cmp B,AST_UNARY
  ne 2f
  cmp D,Template
  leave
2:
  cmp B,AST_BINARY
  ne 9f
  cmp D,43
  ne 9f
  keep(A,A)
  ld(A,A,AST_C)
  invoke(Lgen_text_node)
  take(A,B)
  eq 9f
  ld(A,A,AST_B)
  jump 1b
9:
  leave

// Evaluate the operands of a text to new registers. Each becomes a primitive
// before the next one runs, as with one operator after the other.
// In: A = expression that is always text, B = TEXT_LEVELS
// Out: GEN_TEMP and J advanced
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, S, R
Lgen_parts:
  entry
  mov R,A
  keep(B,B)
  jz(B,Lgen_part_leaf)
  ld32(b,R,AST_KIND)
  cmp B,AST_UNARY
  ne 1f
  ld(A,R,AST_B)
  imm(D,TOK_TEXT)
  jump 5f
1:
  cmp B,AST_BINARY
  ne Lgen_part_leaf
  ld(A,R,AST_B)
  invoke(Lgen_is_text)
  eq 3f
  ld(D,R,AST_C)
  ld32(b,D,AST_KIND)
  cmp B,AST_STRING
  eq 2f
  // The right operand runs before the left one becomes a primitive.
  ld(A,R,AST_B)
  invoke(Lgen_to_temp)
  keep(A,A)
  ld(A,R,AST_C)
  ld(B,SP,16)
  minus(B,1)
  invoke(Lgen_parts)
  ld(B,SP,0)
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
  gen_at R
  imm(A,OP_Unary)
  imm(B,TOK_ADDEND)
  invoke(Lgen_op_u16)
  take(B,C)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  jump 9f
2:
  ld(A,R,AST_B)
  imm(D,TOK_ADDEND)
  invoke(Lgen_part_operand)
  jump 4f
3:
  ld(A,R,AST_B)
  ld(B,SP,0)
  minus(B,1)
  invoke(Lgen_parts)
4:
  ld(A,R,AST_C)
  imm(D,TOK_ADDEND)
5:
  keep(D,D)
  invoke(Lgen_is_text)
  take(D,B)
  ne 6f
  ld(B,SP,0)
  minus(B,1)
  invoke(Lgen_parts)
  jump 9f
6:
  invoke(Lgen_part_operand)
9:
  take(B,C)
  leave
Lgen_part_leaf:
  ld32(b,R,AST_KIND)
  cmp B,AST_STRING
  ne 1f
  ld(A,R,AST_A)
  untag A
  byte(b,A,0)
  jz(B,9b)
1:
  mov A,R
  invoke(Lgen_to_temp)
  jump 9b

// In: A = operand, D = operator that makes it a primitive, R = node with its place
// Out: GEN_TEMP and J advanced
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, S, R
Lgen_part_operand:
  entry
  keep(D,D)
  ld32(b,A,AST_KIND)
  cmp B,AST_STRING
  hi 1f
  take(D,B)
  invoke(Lgen_to_temp)
  leave
1:
  invoke(Lgen_expr)
  gen_at R
  take(B,C)
  imm(A,OP_Unary)
  invoke(Lgen_op_u16)
  invoke(Lgen_temp)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  leave

// Join the registers from B to the last temporary one and release them.
// In: A = opcode, B = first register
// Out: J advanced
// Clobbers: A, C
// Preserves: B, D, E, F, G, H, T, P, K, S, R
Lgen_join:
  entry
  ld(C,S,GEN_TEMP)
  minus(C,B)
  st(B,S,GEN_TEMP)
  invoke(Lgen_op_reg)
  st16(c,J,0)
  plus(J,2)
  leave

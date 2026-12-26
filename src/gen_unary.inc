// Unary operators and delete.

Lgen_unary:
  ld(B,R,AST_A)
  cmp B,Typeof
  ne 1f
  // typeof of an unbound name must not throw.
  ld(A,R,AST_B)
  ld32(c,A,AST_KIND)
  cmp C,AST_IDENT
  ne 1f
  ld(C,A,AST_B)
  jnz(C,1f)
  imm(B,0)
  invoke(Lgen_eval_check)
  keep(A,A)
  ld(A,R,AST_B)
  ld(A,A,AST_A)
  imm(B,Typeof)
  invoke(Lgen_late_record)
  invoke(Lgen_operand)
  imm(A,OP_LdaLate)
  invoke(Lgen_op_u16)
  take(A,B)
  jz(A,2f)
  invoke(Lgen_label)
  jump 2f
1:
  cmp B,Delete
  eq Lgen_delete
  ld(A,R,AST_B)
  invoke(Lgen_expr)
2:
  ld(B,R,AST_A)
  cmp B,33
  ne 3f
  gen_op OP_Not
  leave
3:
  cmp B,45
  ne 4f
  gen_at R
  gen_op OP_Neg
  leave
4:
  cmp B,Void
  ne 5f
  gen_op OP_LdaUndefined
  leave
5:
  gen_at R
  imm(A,OP_Unary)
  invoke(Lgen_op_u16)
  leave
Lgen_delete:
  ld(A,S,GEN_TEMP)
  imm(B,0)
  keep(A,B)
  ld(R,R,AST_B)
  ld32(b,R,AST_KIND)
  cmp B,AST_CHAIN
  ne 11f
  st(R,SP,8)
  ld(R,R,AST_A)
  ld32(b,R,AST_KIND)
11:
  cmp B,AST_SUPER_GET
  ne 13f
  mov A,R
  invoke(Lgen_super_key)
  gen_at R
  imm(A,OP_Unary)
  imm(B,Name)
  invoke(Lgen_op_u16)
  jump Lgen_delete_done
13:
  cmp B,AST_INDEX
  ne 12f
  ld(C,R,AST_B)
  ld32(c,C,AST_KIND)
  cmp C,AST_PRIVATE
  eq Lreject_private_delete
12:
  cmp B,AST_MEMBER
  ne 1f
  ld(A,R,AST_A)
  invoke(Lgen_expr)
  invoke(Lgen_temp)
  keep(A,A)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  ld(A,R,AST_B)
  imm(B,StrTag)
  bits(A,B)
  invoke(Lgen_load_const)
  jump 2f
1:
  cmp B,AST_INDEX
  eq 1f
  cmp B,AST_IDENT
  ne 4f
  // A declared binding cannot be deleted. Strict code reports the error.
  ld(A,S,PARSE_FN)
  ld(A,A,FUNC_FLAGS)
  mask(A,FUNC_FLAG_STRICT)
  jnz(A,Lreject_strict_delete)
  mov A,R
  imm(B,2)
  invoke(Lgen_eval_check)
  keep(A,A)
  ld(A,R,AST_B)
  jnz(A,3f)
  ld(A,R,AST_A)
  imm(B,Delete)
  invoke(Lgen_late_record)
  invoke(Lgen_operand)
  imm(A,OP_LdaLate)
  invoke(Lgen_op_u16)
  jump 31f
3:
  gen_op OP_LdaFalse
31:
  take(A,B)
  jz(A,Lgen_delete_done)
  invoke(Lgen_label)
  jump Lgen_delete_done
4:
  mov A,R
  invoke(Lgen_expr)
  gen_op OP_LdaTrue
  jump Lgen_delete_done
1:
  ld(A,R,AST_A)
  invoke(Lgen_expr)
  invoke(Lgen_temp)
  keep(A,A)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  ld(A,R,AST_B)
  invoke(Lgen_expr)
2:
  gen_at R
  take(B,C)
  imm(A,Delete)
  invoke(Lgen_emit_binary)
  ld(A,S,PARSE_FN)
  ld(A,A,FUNC_FLAGS)
  mask(A,FUNC_FLAG_STRICT)
  jz(A,Lgen_delete_done)
  imm(A,OP_JmpIfTrue)
  invoke(Lgen_jump)
  keep(A,A)
  imm(A,OP_Unary)
  imm(B,Delete)
  invoke(Lgen_op_u16)
  take(A,B)
  invoke(Lgen_label)
Lgen_delete_done:
  take(A,B)
  st(A,S,GEN_TEMP)
  jz(B,10f)
  mov A,B
  imm(B,OP_LdaTrue)
  invoke(Lgen_finish_chain)
10:
  leave

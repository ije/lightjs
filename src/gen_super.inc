// Constructor calls, derived this and super references.

// Resolve the constructor frame before evaluating the arguments of super.
Lgen_constructor:
  entry
  ld(D,S,PARSE_FN)
1:
  ld(B,D,FUNC_FLAGS)
  mask(B,FUNC_FLAG_ARROW)
  jz(B,2f)
  ld(D,D,FUNC_PARENT)
  jump 1b
2:
  ld(B,D,FUNC_FLAGS)
  mask(B,FUNC_FLAG_DERIVED)
  jz(B,Lcompile_reject)
  ld(B,D,FUNC_FLAGS)
  mask(B,FUNC_FLAG_HAS_ARROW)
  jnz(B,3f)
  imm(A,OP_Ldar)
  imm(B,FRAME_CALLER/8)
  invoke(Lgen_op_u16)
  leave
3:
  invoke(Lgen_depth_fn)
  imm(G,OP_LdaContext)
  ld(E,D,FUNC_NCONTEXT)
  minus(E,1)
  invoke(Lgen_context_slot)
  leave

Lgen_derived_this:
  entry
  invoke(Lgen_constructor)
  gen_op OP_DerivedThis
  jump 1f
Lgen_check_this:
  entry
1:
  imm(A,OP_JmpIfPresent)
  invoke(Lgen_jump)
  keep(A,A)
  imm(A,OP_Unary)
  imm(B,Name)
  invoke(Lgen_op_u16)
  take(A,B)
  invoke(Lgen_label)
  leave

// Read super.name in a method, whose closure has the home object.
// In: R = AST_SUPER_GET
// Out: A = 1, or 0 if it needs the general code
Lgen_super_name:
  entry
  ld(A,R,AST_B)
  jz(A,9f)
  ld(B,S,PARSE_FN)
  ld(B,B,FUNC_FLAGS)
  imm32 C,FUNC_FLAG_METHOD+FUNC_FLAG_ARROW+FUNC_FLAG_CLASS+FUNC_FLAG_EVAL_CALL
  mask(B,C)
  cmp B,FUNC_FLAG_METHOD
  ne 8f
  imm(B,StrTag)
  bits(A,B)
  invoke(Lgen_const_any)
  cmp B,WIDE_START
  hs 8f
  ld(A,S,GEN_TEMP)
  keep(A,A)
  gen_op OP_SuperBase
  invoke(Lgen_temp)
  mov B,A
  keep(B,B)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  take(B,C)
  imm(A,OP_GetSuper)
  invoke(Lgen_op_reg)
  invoke(Lgen_key)
  take(A,B)
  st(A,S,GEN_TEMP)
  imm(A,1)
  jump 9f
8:
  imm(A,0)
9:
  leave

// Resolve this before the key, but defer ToPropertyKey until GetValue or
// PutValue. The key itself may change the prototype.
Lgen_super_key:
  entry
  mov R,A
  ld(A,S,PARSE_FN)
2:
  ld(B,A,FUNC_FLAGS)
  mov C,B
  mask(C,FUNC_FLAG_ARROW)
  jz(C,3f)
  ld(A,A,FUNC_PARENT)
  jump 2b
3:
  imm(C,FUNC_FLAG_CLASS+FUNC_FLAG_METHOD)
  mask(C,B)
  jz(C,Lcompile_reject)
  mask(B,FUNC_FLAG_DERIVED)
  jz(B,1f)
  invoke(Lgen_derived_this)
1:
  ld(A,R,AST_A)
  invoke(Lgen_expr)
  leave

// A = reference, B nonzero to read the old value. Return the pair in A,C.
Lgen_super_ref:
  entry
  mov R,B
  invoke(Lgen_super_key)
  invoke(Lgen_temp)
  keep(A,A)
  invoke(Lgen_temp)
  ld(B,SP,0)
  imm(A,OP_SuperRef)
  invoke(Lgen_op_reg)
  mov A,R
  st16(a,J,0)
  plus(J,2)
  take(A,B)
  imm(C,-1)
  leave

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
  // A name keeps its permanent address, which the member cache needs.
  ld(A,R,AST_A)
  ld32(b,A,AST_KIND)
  cmp B,AST_STRING
  eq 1f
  invoke(Lgen_expr)
  leave
1:
  ld(A,A,AST_A)
  imm(B,StrTag)
  bits(A,B)
  invoke(Lgen_load_const)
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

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
  jz(B,Lreject_super_node)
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

// In: PARSE_FN = function
// Out: flags NE if arrow functions or eval share its dispatch frame
// Clobbers: C, D
// Preserves: A, B, E, F, G, H, T, P, K, J, S, R
Lgen_shares_this:
  ld(D,S,PARSE_FN)
  ld(C,D,FUNC_FLAGS)
  mask(C,FUNC_FLAG_HAS_ARROW)
  jnz(C,Lgen_binds_once)
  ld(C,D,FUNC_FLAGS)
  imm(D,FUNC_FLAG_ARROW+FUNC_FLAG_SCRIPT)
  mask(C,D)
  cmp C,0
  ret

// Test if arrow functions can read the this of a derived constructor from its
// context, where a super() in a statement of the body stores it. They must
// not call super() or read its properties, and no eval may do so.
// In: D = function
// Out: flags EQ if so
// Clobbers: C
// Preserves: A, B, D, E, F, G, H, T, P, K, J, S, R
Lgen_binds_once:
  entry
  ld(R,D,FUNC_FLAGS)
  imm32 C,(FUNC_FLAG_DERIVED+FUNC_FLAG_ARROW+FUNC_FLAG_SCRIPT+FUNC_FLAG_EVAL+FUNC_FLAG_SUPER_ARROW)
  mask(R,C)
  cmp R,FUNC_FLAG_DERIVED
  ne 2f
  ld(R,D,FUNC_BODY)
1:
  jz(R,3f)
  ld32(c,R,AST_KIND)
  cmp C,AST_SUPER_CALL
  eq 2f
  ld(R,R,AST_NEXT)
  jump 1b
3:
  cmp R,1
2:
  leave

Lgen_derived_this:
  entry
  invoke(Lgen_shares_this)
  ne 2f
  imm(A,OP_Ldar)
  imm(B,FRAME_THIS/8)
  invoke(Lgen_op_u16)
  ld(A,S,PARSE_FN)
  ld(A,A,FUNC_FLAGS)
  mask(A,FUNC_FLAG_SUPER_DONE)
  jnz(A,3f)
  gen_op OP_CheckThis
3:
  leave
2:
  invoke(Lgen_constructor)
  invoke(Lgen_binds_once)
  ne 4f
  gen_op OP_CheckThis
  leave
4:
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

// Resolve this before the key of a super reference.
// In: PARSE_FN = function
// Out: J advanced past the check of this in a derived constructor
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, S, R
Lgen_super_this:
  entry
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
  jz(C,Lreject_super_node)
  mask(B,FUNC_FLAG_DERIVED)
  jz(B,1f)
  invoke(Lgen_derived_this)
1:
  leave

// Defer ToPropertyKey until GetValue or PutValue. The key itself may change
// the prototype.
Lgen_super_key:
  entry
  mov R,A
  invoke(Lgen_super_this)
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

// Emit the load of the object where the lookup of super starts.
// In: PARSE_FN = function that shares its this with no other
// Out: J advanced
// Clobbers: A, B, C
// Preserves: D, E, F, G, H, T, P, K, S, R
Lgen_super_base:
  ld(C,S,PARSE_FN)
  ld(C,C,FUNC_FLAGS)
  imm(B,SUPER_CLASS)
  mask(C,FUNC_FLAG_CLASS)
  jnz(C,1f)
  imm(B,SUPER_METHOD)
1:
  imm(A,OP_SuperBase)
  jump Lgen_op_u16

// Find the constant of a named property of super in a function that keeps its
// home object and this in the frame.
// In: A = AST_SUPER_GET, PARSE_FN = function
// Out: A = tagged name or 0
// Clobbers: B, C, D, E and as Lgen_const_any
// Preserves: P, K, J, S, R
Lgen_super_name:
  entry
  mov R,A
  ld(C,S,PARSE_FN)
  ld(D,C,FUNC_FLAGS)
  imm(E,FUNC_FLAG_ARROW+FUNC_FLAG_SCRIPT)
  mask(D,E)
  jnz(D,9f)
  ld(D,C,FUNC_FLAGS)
  mov E,D
  mask(D,FUNC_FLAG_DERIVED)
  jz(D,2f)
  mask(E,FUNC_FLAG_HAS_ARROW)
  jz(E,2f)
  mov D,C
  invoke(Lgen_binds_once)
  ne 9f
2:
  ld(A,R,AST_A)
  ld32(b,A,AST_KIND)
  cmp B,AST_STRING
  ne 9f
  ld(A,A,AST_A)
  untag A
  byte(b,A,0)
  minus(B,48)
  cmp B,9
  ls 9f
  imm(B,StrTag)
  bits(A,B)
  invoke(Lgen_const_any)
  cmp B,WIDE_START
  hs 9f
  leave
9:
  imm(A,0)
  leave

// Read a property of super. A name goes through the cache of a GetNamed.
// In: A = AST_SUPER_GET
// Out: J advanced; the code leaves the value in the accumulator
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, S, R
Lgen_super_get:
  entry
  mov R,A
  invoke(Lgen_super_name)
  jz(A,9f)
  keep(A,A)
  gen_at R
  invoke(Lgen_super_this)
  invoke(Lgen_super_base)
  imm(A,OP_Star)
  invoke(1f)
  imm(A,OP_GetNamed)
  invoke(1f)
  take(A,B)
  invoke(Lgen_name)
  leave
1:
  ld(B,S,PARSE_FN)
  ld(B,B,FUNC_HOME)
  jump Lgen_op_u16
9:
  mov A,R
  invoke(Lgen_super_key)
  gen_at R
  gen_op OP_SuperRead
  leave

// Generate super(...) for a constructor whose this no arrow or eval shares.
// The arguments and the frame are laid out as in Lgen_call.
// In: R = AST_SUPER_CALL
// Out: J advanced; the code leaves this in the accumulator
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, S, R
Lgen_super_call:
  entry
  invoke(Lgen_frame)
  keep(A,B)
  invoke(Lgen_super_parent)
  ld(B,SP,0)
  plus(B,6)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  ld(A,R,AST_A)
  imm(C,0)
1:
  jz(A,2f)
  ld32(d,A,AST_KIND)
  cmp D,AST_SPREAD
  eq 3f
  plus(C,1)
  ld(A,A,AST_NEXT)
  jump 1b
2:
  ld(B,S,GEN_TEMP)
  plus(B,C)
  cmp B,MAX_REGISTERS
  hs 3f
  keep(C,C)
  ld(A,R,AST_A)
  invoke(Lgen_argument_list)
  take(E,F)
  gen_at R
  imm(A,OP_SuperNew)
  jump 4f
3:
  ld(A,R,AST_A)
  invoke(Lgen_spread_array)
  gen_at R
  imm(E,0)
  imm(A,OP_SuperSpread)
4:
  ld(B,SP,0)
  invoke(Lgen_super_new)
  invoke(Lgen_super_position)
  ld(A,S,PARSE_FN)
  ld(B,A,FUNC_FLAGS)
  mask(B,FUNC_FLAG_FIELDS)
  jz(B,5f)
  invoke(Lgen_fields)
  imm(A,OP_Ldar)
  imm(B,FRAME_THIS/8)
  invoke(Lgen_op_u16)
5:
  take(A,B)
  st(B,S,GEN_TEMP)
  leave

// Only one super() in a statement of the body cannot run twice. Any other
// constructor needs a dispatch frame, which keeps new.target, like one that
// reads new.target.
// In: R = AST_SUPER_CALL
// Clobbers: A, B, C
// Preserves: D, E, F, G, H, T, P, K, J, S, R
Lgen_super_position:
  ld(A,S,PARSE_FN)
  ld(B,A,FUNC_FLAGS)
  mov C,B
  mask(C,FUNC_FLAG_SUPER_DONE)
  jnz(C,3f)
  ld(C,A,FUNC_BODY)
1:
  jz(C,3f)
  cmp C,R
  eq 2f
  ld(C,C,AST_NEXT)
  jump 1b
2:
  bits(B,FUNC_FLAG_SUPER_DONE)
  jump 4f
3:
  bits(B,FUNC_FLAG_TARGET)
4:
  st(B,A,FUNC_FLAGS)
  ret

// Leave code that changed the flags of the function. A super() in it can have
// asked for a dispatch frame.
// In: A = function (FUNC_*), B = flags before the code
// Clobbers: B
// Preserves: A, C, D, E, F, G, H, T, P, K, J, S, R
Lgen_restore_flags:
  entry
  keep(C,D)
  ld(C,A,FUNC_FLAGS)
  mask(C,FUNC_FLAG_TARGET)
  bits(B,C)
  st(B,A,FUNC_FLAGS)
  take(C,D)
  leave

// Load the parent class.
Lgen_super_parent:
  imm(A,OP_SuperBase)
  imm(B,SUPER_PARENT)
  jump Lgen_op_u16

// In: A = OP_SuperNew, OP_SuperSpread or OP_SuperForward, B = first register
//     of the frame, E = argument count
// Out: J advanced past the BindThis
// Clobbers: A, B
// Preserves: C, D, E, F, G, H, T, P, K, S, R
Lgen_super_new:
  entry
  plus(B,8)
  keep(B,B)
  invoke(Lgen_op_reg)
  st16(e,J,0)
  imm(A,0)
  st(A,J,2)
  plus(J,IC_SUPER-2)
  take(B,A)
  imm(A,OP_BindThis)
  invoke(Lgen_op_reg)
  ld(A,S,PARSE_FN)
  ld(B,A,FUNC_FLAGS)
  mask(B,FUNC_FLAG_HAS_ARROW)
  jz(B,1f)
  keep(C,D)
  keep(E,G)
  mov D,A
  invoke(Lgen_depth_fn)
  imm(G,OP_StaContext)
  ld(E,D,FUNC_NCONTEXT)
  minus(E,1)
  invoke(Lgen_context_slot)
  take(E,G)
  take(C,D)
1:
  leave

// The body of a default constructor. OP_SuperForward reads the incoming
// arguments, which a register could overwrite.
// In: R = function (FUNC_*)
// Out: J advanced
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, S, R
Lgen_default_constructor:
  entry
  invoke(Lgen_frame)
  keep(A,B)
  invoke(Lgen_super_parent)
  ld(B,SP,0)
  imm(E,0)
  imm(A,OP_SuperForward)
  invoke(Lgen_super_new)
  take(A,B)
  st(B,S,GEN_TEMP)
  ld(A,R,FUNC_FLAGS)
  bits(A,FUNC_FLAG_SUPER_DONE)
  st(A,R,FUNC_FLAGS)
  mask(A,FUNC_FLAG_FIELDS)
  jz(A,1f)
  invoke(Lgen_fields)
1:
  leave

// Run the field initializers of the class. One function of them is called
// here, so that its code can become part of the constructor's.
// Clobbers: A, B, C, D, E, F
// Preserves: G, H, T, P, K, S, R
Lgen_fields:
  entry
  invoke(Lgen_frame)
  keep(A,B)
  gen_op OP_ClassFields
  imm(A,-1)
  jump Lgen_optional_call
// Assign to a named property of super. The bytecode calls a setter itself, so
// that its code can become part of this function's.
// In: A = tagged name, R = AST_ASSIGN
// Out: J advanced; the code leaves the value in the accumulator
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, S, R
Lgen_super_store:
  entry
  keep(A,A)
  invoke(Lgen_temp)
  keep(A,A)
  invoke(Lgen_super_this)
  invoke(Lgen_super_base)
  ld(B,SP,0)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  ld(A,R,AST_C)
  invoke(Lgen_expr)
  invoke(Lgen_temp)
  keep(A,A)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  gen_at R
  ld(B,SP,16)
  imm(A,OP_SuperSetter)
  invoke(Lgen_op_reg)
  ld(A,SP,32)
  invoke(Lgen_const_any)
  st16(b,J,0)
  imm(A,0)
  st(A,J,2)
  plus(J,IC_SETTER-2)
  ld(A,SP,0)
  invoke(Lgen_setter_call)
  take(B,A)
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
  take(A,B)
  st(A,S,GEN_TEMP)
  take(A,B)
  leave
// In: A = register of the only argument
Lgen_setter_call:
  entry
  mov R,A
  invoke(Lgen_frame)
  keep(A,B)
  mov A,R
// Call the function in the accumulator with this, or go on for undefined.
// In: A = register of the only argument or -1, SP = frame and GEN_TEMP from
//     Lgen_frame, then the saved R
Lgen_optional_call:
  mov R,A
  imm(A,OP_JmpIfNullish)
  invoke(Lgen_jump)
  keep(A,A)
  ld(B,SP,16)
  plus(B,6)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  cmp R,-1
  eq 1f
  mov B,R
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
  invoke(Lgen_temp)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
1:
  imm(A,OP_Ldar)
  imm(B,FRAME_THIS/8)
  invoke(Lgen_op_u16)
  ld(B,SP,16)
  plus(B,7)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  ld(B,SP,16)
  plus(B,8)
  imm(A,OP_Call)
  invoke(Lgen_op_reg)
  mov A,R
  cmp A,-1
  eq 1f
  imm(A,0)
1:
  plus(A,1)
  st16(a,J,0)
  imm(A,0)
  st(A,J,2)
  plus(J,10)
  take(A,B)
  invoke(Lgen_label)
  take(A,B)
  st(B,S,GEN_TEMP)
  leave

// A derived constructor that can return before super() or return a value
// needs a dispatch frame, so that no new mistakes new.target for its object.
// In: A = value of a return statement (AST_*) or 0, PARSE_FN = function
// Clobbers: B, C, D
// Preserves: A, E, F, G, H, T, P, K, J, S, R
Lgen_return_frame:
  ld(D,S,PARSE_FN)
  ld(B,D,FUNC_FLAGS)
  mov C,B
  mask(C,FUNC_FLAG_DERIVED)
  jz(C,2f)
  jnz(A,1f)
  mov C,B
  mask(C,FUNC_FLAG_SUPER_DONE)
  jnz(C,2f)
1:
  bits(B,FUNC_FLAG_TARGET)
  st(B,D,FUNC_FLAGS)
2:
  ret

// Emit the return of the accumulator. A derived constructor returns its this
// for undefined and leaves any other value to Lconstruct.
// In: PARSE_FN = function
// Out: J advanced
// Clobbers: A, B, C, D
// Preserves: E, F, G, H, T, P, K, S, R
Lgen_return:
  entry
  ld(A,S,PARSE_FN)
  ld(B,A,FUNC_FLAGS)
  mov C,B
  mask(C,FUNC_FLAG_DERIVED)
  jz(C,1f)
  invoke(Lgen_shares_this)
  ne 1f
  ld(A,S,GEN_TEMP)
  keep(A,A)
  invoke(Lgen_temp)
  keep(A,A)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  gen_op OP_LdaUndefined
  ld(B,SP,0)
  imm(A,OP_TestSeq)
  invoke(Lgen_op_reg)
  imm(A,OP_JmpIfFalse)
  invoke(Lgen_jump)
  keep(A,A)
  invoke(Lgen_return_this)
  take(A,B)
  invoke(Lgen_label)
  take(B,C)
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
  take(A,B)
  st(A,S,GEN_TEMP)
1:
  gen_op OP_Return
  leave
Lgen_return_this:
  imm(A,OP_Ldar)
  imm(B,FRAME_THIS/8)
  st16(a,J,0)
  st16(b,J,2)
  imm(A,OP_Return)
  st16(a,J,4)
  plus(J,6)
  ret

// Emit the return at the end of the body.
// In: PARSE_FN = function
// Out: J advanced
// Clobbers: A, B, C, D
// Preserves: E, F, G, H, T, P, K, S, R
Lgen_function_end:
  entry
  ld(A,S,PARSE_FN)
  ld(B,A,FUNC_FLAGS)
  mov C,B
  mask(C,FUNC_FLAG_DERIVED)
  jz(C,1f)
  invoke(Lgen_shares_this)
  ne 1f
  mov C,B
  mask(C,FUNC_FLAG_SUPER_DONE)
  jnz(C,2f)
  bits(B,FUNC_FLAG_TARGET)
  st(B,A,FUNC_FLAGS)
2:
  invoke(Lgen_return_this)
  leave
1:
  gen_op OP_LdaUndefined
  gen_op OP_Return
  leave

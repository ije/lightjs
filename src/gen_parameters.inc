// Bind parameters and the arguments object.

Lgen_reserve_arguments:
  imm(B,ARGS_SLOTS)
  ld(A,R,FUNC_DEFAULTS)
  jnz(A,102f)
  ld(A,R,FUNC_FLAGS)
  mask(A,FUNC_FLAG_STRICT)
  jnz(A,102f)
  ld(A,R,FUNC_NPARAMS)
  plus(B,A)
102:
  st(B,R,FUNC_ARG_PREFIX)
  ld(A,R,FUNC_NCONTEXT)
  plus(A,B)
  st(A,R,FUNC_NCONTEXT)
  ld(A,R,FUNC_EVAL_SLOT)
  plus(A,B)
  st(A,R,FUNC_EVAL_SLOT)
Lgen_check_parameters:
  ld(A,R,FUNC_FLAGS)
  mov B,A
  mask(B,FUNC_FLAG_DUP_PARAMS)
  jz(B,10f)
  // A body directive or a later default can forbid a repeated name.
  imm(B,FUNC_FLAG_ARROW+FUNC_FLAG_METHOD+FUNC_FLAG_STRICT)
  mask(B,A)
  jnz(B,Lreject_parameter_names)
  ld(B,R,FUNC_DEFAULTS)
  jnz(B,Lreject_parameter_names)
10:
  // A return can ask for new.target after the slot of an arrow's super is fixed.
  mov B,A
  imm32 C,(FUNC_FLAG_DERIVED+FUNC_FLAG_SUPER_ARROW)
  mask(B,C)
  cmp B,C
  ne 101f
  bits(A,FUNC_FLAG_TARGET)
  st(A,R,FUNC_FLAGS)
101:
  ld(B,R,FUNC_BODY)
  cmp B,-1
  ne 102f
  ld(R,R,FUNC_DESC)
  jump Lgen_function_metadata
102:
  mask(A,FUNC_FLAG_HAS_ARROW)
  jz(A,1f)
  ld(A,R,FUNC_NCONTEXT)
  plus(A,1)
  ld(B,R,FUNC_FLAGS)
  mask(B,FUNC_FLAG_TARGET)
  jz(B,11f)
  plus(A,1)
11:
  ld(B,R,FUNC_FLAGS)
  mask(B,FUNC_FLAG_SUPER_ARROW)
  jz(B,13f)
  plus(A,1)
13:
  st(A,R,FUNC_NCONTEXT)
1:
  ld(A,R,FUNC_WITH)
11:
  jz(A,12f)
  ld(B,A,8)
  keep(B,B)
  ld(A,A,0)
  invoke(Lgen_with_capture)
  take(A,B)
  jump 11b
12:
  imm(A,-1)
  st(A,S,GEN_COMPLETION)
  ld(A,R,FUNC_NLOCALS)
  ld(B,R,FUNC_FLAGS)
  mask(B,FUNC_FLAG_SCRIPT)
  jz(B,1f)
  ld(B,S,MODULE_CURRENT)
  jz(B,11f)
  ld(B,S,EVAL_SITE)
  jz(B,1f)
11:
  st(A,S,GEN_COMPLETION)
  plus(A,1)
  st(A,R,FUNC_NLOCALS)
1:
  // Reads from this register pass FRAME_THIS to a getter.
  ld(B,R,FUNC_FLAGS)
  mask(B,FUNC_FLAG_SUPER)
  jz(B,1f)
  imm(B,-1)
  minus(B,A)
  st(B,R,FUNC_HOME)
  plus(A,1)
  st(A,R,FUNC_NLOCALS)
1:
  st(A,S,GEN_TEMP)
  // The frame covers all parameters.
  ld(B,R,FUNC_NPARAMS)
  cmp B,A
  hi 11f
  mov B,A
11:
  st(B,S,GEN_MAX_REG)
#ifdef __aarch64__
  // The arguments object reads the arguments before locals overwrite them.
  ld(B,R,FUNC_FLAGS)
  mask(B,FUNC_FLAG_ARGUMENTS+FUNC_FLAG_SCRIPT)
  cmp B,FUNC_FLAG_ARGUMENTS
  ne Lgen_arguments_done
  // A single read or forwarding call can leave every incoming argument
  // in place, even past the function's arity.
  ld(B,R,FUNC_DEFAULTS)
  jnz(B,Lgen_eager_args)
  ld(B,R,FUNC_FLAGS)
  imm(C,FUNC_FLAG_GENERATOR+FUNC_FLAG_ASYNC)
  bits(C,FUNC_FLAG_EVAL)
  mask(B,C)
  jnz(B,Lgen_eager_args)
  ld(B,R,FUNC_NPARAMS)
  plus(B,1)
  cmp A,B
  ne Lgen_eager_args
  ld(D,R,FUNC_BODY)
3:
  jz(D,Lgen_eager_args)
  ld32(b,D,AST_KIND)
  cmp B,AST_STRING
  ne 4f
  ld(D,D,AST_NEXT)
  jump 3b
4:
  ld(C,D,AST_NEXT)
  jnz(C,Lgen_eager_args)
  mov E,D
  cmp B,AST_CALL
  eq 40f
  cmp B,AST_RETURN
  ne Lgen_eager_args
  ld(E,D,AST_A)
  jz(E,Lgen_eager_args)
40:
  ld32(c,E,AST_KIND)
  cmp C,AST_MEMBER
  eq 41f
  cmp C,AST_INDEX
  eq 41f
  cmp C,AST_CALL
  ne Lgen_eager_args
  ld(C,E,AST_C)
  cmp C,2
  ne Lgen_eager_args
  ld(C,E,AST_B)
  ld32(b,C,AST_KIND)
  cmp B,AST_THIS
  ne Lgen_eager_args
  ld(C,C,AST_NEXT)
  jump 42f
41:
  ld(C,E,AST_A)
42:
  ld32(b,C,AST_KIND)
  cmp B,AST_IDENT
  ne Lgen_eager_args
  ld(G,C,AST_B)
  jz(G,Lgen_eager_args)
  ld32(b,G,VAR_KIND)
  cmp B,VAR_ARGUMENTS
  ne Lgen_eager_args
  ld32(b,E,AST_KIND)
  cmp B,AST_CALL
  eq 45f
  ld32(c,D,AST_KIND)
  cmp C,AST_RETURN
  ne Lgen_eager_args
  ld(A,E,AST_B)
  cmp B,AST_MEMBER
  ne 43f
  addr(B,Llength_name)
  system(strcmp)
  jnz(A,Lgen_eager_args)
  imm(B,0)
  jump 44f
43:
  ld32(b,A,AST_KIND)
  cmp B,AST_NUMBER
  ne Lgen_eager_args
  ld(A,A,AST_A)
  mov B,A
  to_int B
  imm(C,65535)
  cmp B,C
  hs Lgen_eager_args
  mov C,B
  to_double C
  cmp C,A
  ne Lgen_eager_args
  plus(B,1)
44:
  imm(A,OP_Argument)
  invoke(Lgen_op_u16)
  ld(B,R,FUNC_NPARAMS)
  st(B,R,FUNC_NLOCALS)
  st(B,S,GEN_MAX_REG)
  jump Lgen_function_return
45:
  // Read a chain of named properties rooted at this or an identifier.
  // The last lookup still runs normally, including getters and overrides.
  ld(H,E,AST_A)
  mov A,H
5:
  ld32(b,A,AST_KIND)
  cmp B,AST_MEMBER
  ne 6f
  ld(A,A,AST_A)
  jump 5b
6:
  cmp A,H
  eq Lgen_eager_args
  cmp B,AST_THIS
  eq 7f
  cmp B,AST_IDENT
  ne Lgen_eager_args
  ld(C,A,AST_B)
  cmp C,G
  eq Lgen_eager_args
7:
  // Link the property reads in evaluation order. FRAME_ARGS is free until
  // a replacement method actually needs the object.
  imm(C,0)
  st(C,R,FUNC_NCONTEXT)
  ld(B,R,FUNC_NPARAMS)
  st(B,R,FUNC_NLOCALS)
  st(B,S,GEN_MAX_REG)
8:
  st(C,H,AST_NEXT)
  mov C,H
  ld(H,H,AST_A)
  cmp H,A
  ne 8b
  keep(C,D)
  ld32(b,A,AST_KIND)
  cmp B,AST_IDENT
  ne 81f
  ld(C,A,AST_B)
  jz(C,81f)
  ld(B,C,VAR_FN)
  cmp B,R
  ne 81f
  ld32(b,C,VAR_HOME)
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
  jump 82f
81:
  invoke(Lgen_expr)
82:
  ld(R,SP,0)
83:
  imm(B,FRAME_ARGS/8)
  imm(A,OP_Star)
  invoke(Lgen_op_u16)
  imm(A,OP_GetNamed)
  invoke(Lgen_op_u16)
  invoke(Lgen_key)
  ld(R,R,AST_NEXT)
  jnz(R,83b)
  gen_op OP_Forward
  take(C,D)
  ld32(b,D,AST_KIND)
  cmp B,AST_RETURN
  eq Lgen_function_return
  gen_op OP_LdaUndefined
  jump Lgen_function_return
Lgen_eager_args:
  ld(E,R,FUNC_NCONTEXT)
  imm(A,65535)
  invoke(Lgen_prefix)
  mov C,A
  mov B,E
  imm(A,OP_CreateArguments)
  invoke(Lgen_op_u16)
  imm(B,0)
  ld(A,R,FUNC_DEFAULTS)
  jnz(A,2f)
  ld(A,R,FUNC_FLAGS)
  mask(A,FUNC_FLAG_STRICT)
  jnz(A,2f)
  ld(B,R,FUNC_NPARAMS)
2:
  // A wide context also gets a wide parameter count.
  imm(A,65535)
  cmp E,A
  ls 3f
  st32(b,J,-2)
  jump 4f
3:
  st16(b,J,0)
4:
  plus(J,2)
  ld(A,S,GEN_TEMP)
Lgen_arguments_done:
#endif
  // Collect extras before locals overwrite the caller's arguments.
  ld(B,R,FUNC_FLAGS)
  mask(B,FUNC_FLAG_REST)
  jz(B,1f)
  ld(B,R,FUNC_NPARAMS)
  minus(B,1)
  cmp B,LOCAL_REGISTERS
  hs 1f
  imm(A,OP_RestArgs)
  invoke(Lgen_op_reg)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  ld(A,S,GEN_TEMP)
1:
// Fall through to Lgen_init_locals.

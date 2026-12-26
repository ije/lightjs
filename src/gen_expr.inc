// Evaluate A for its effect. A postfix update needs no old value.
Lgen_effect:
  ld32(b,A,AST_KIND)
  cmp B,AST_ASSIGN
  ne Lgen_effect_update
  ld(B,A,AST_A)
  cmp B,0
  eq Lgen_swap
Lgen_effect_assign:
#ifdef __aarch64__
  jnz(B,10f)
  // Only a discarded, local assignment can avoid publishing the function.
  ld(C,A,AST_C)
  ld32(d,C,AST_KIND)
  cmp D,AST_FUNCTION
  ne Lgen_expr
  ld(D,C,AST_A)
  ld(E,D,FUNC_NAME)
  jnz(E,Lgen_expr)
  ld(E,D,FUNC_FLAGS)
  cmp E,FUNC_FLAG_STRICT
  hi Lgen_expr
  ld(E,D,FUNC_DEFAULTS)
  jnz(E,Lgen_expr)
  ld(E,A,AST_B)
  ld32(f,E,AST_KIND)
  cmp F,AST_IDENT
  ne Lgen_expr
  ld32(f,E,AST_POS)
  shrq(F,31)
  jnz(F,Lgen_expr)
  ld(F,E,AST_B)
  jz(F,Lgen_expr)
  ld32(g,F,VAR_KIND)
  cmp G,TOK_VAR
  ne Lgen_expr
  ld32(g,F,VAR_WHERE)
  cmp G,WHERE_CONTEXT
  hi Lgen_expr
  ld32(g,F,VAR_INIT)
  mask(G,VAR_ESCAPES)
  jnz(G,Lgen_expr)
  ld(G,F,VAR_FN)
  ld(H,S,PARSE_FN)
  cmp G,H
  ne Lgen_expr
  ld(G,G,FUNC_FLAGS)
  imm(H,FUNC_FLAG_SCRIPT+FUNC_FLAG_EVAL)
  mask(G,H)
  jnz(G,Lgen_expr)
  ld(G,S,GEN_WITH)
  jnz(G,Lgen_expr)
  ld(G,S,EVAL_BLOCK)
  jnz(G,Lgen_expr)
  ld(G,S,PARSE_FUNCTIONS)
  ld(G,G,FUNC_FLAGS)
  mask(G,FUNC_FLAG_REFLECT)
  jnz(G,Lgen_expr)
  ld(E,E,AST_A)
  st(E,D,FUNC_NAME)
  imm(B,AST_LOCAL_FN)
  st32(b,C,AST_KIND)
  jump Lgen_expr
10:
#endif
  cmp B,43
  ne Lgen_expr
  ld(B,S,GEN_WITH)
  jnz(B,Lgen_expr)
  ld(B,A,AST_B)
  ld32(c,B,AST_KIND)
  cmp C,AST_IDENT
  ne Lgen_expr
  ld(B,B,AST_B)
  jz(B,Lgen_expr)
  ld32(c,B,VAR_INIT)
  shrq(C,29)
  cmp C,3
  ne Lgen_expr
  ld32(c,B,VAR_KIND)
  cmp C,TOK_VAR
  eq 11f
  // Iterations copy a captured let. The read must need no check.
  ld32(c,B,VAR_WHERE)
  jnz(C,Lgen_expr)
  ld32(c,B,VAR_HOME)
  shrq(C,30)
  jz(C,Lgen_expr)
11:
  ld32(c,B,VAR_WHERE)
  cmp C,WHERE_CONTEXT
  hi Lgen_expr
  lo 2f
  // Only the owner can append. A nested call can read and seal the
  // prefix during evaluation of the right side, but cannot extend it.
  ld(C,B,VAR_FN)
  ld(D,S,PARSE_FN)
  cmp C,D
  ne Lgen_expr
  ld(C,C,FUNC_FLAGS)
  imm(D,FUNC_FLAG_EVAL+FUNC_FLAG_SCRIPT)
  mask(C,D)
  jnz(C,Lgen_expr)
2:
  imm(B,TOK_APPEND)
  st(B,A,AST_A)
  jump Lgen_expr
Lgen_effect_update:
  cmp B,AST_UPDATE
  ne Lgen_expr
  imm(B,1)
  st(B,A,AST_C)
  jump Lgen_expr

// Read from the same with reference the subsequent store will use.
Lgen_read_capture:
  entry
  mov R,A
  mov G,B
  imm(D,32768)
  invoke(Lgen_reuse_binding)
  jump Lgen_ident_static

// Emit code that evaluates node A into the bytecode accumulator.
// In: A = expression node, J = output
// Out: J advanced; the code leaves its value in the accumulator
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, S, R
Lgen_expr:
  entry
  check_stack 0,Lcompile_limit
  mov R,A
  ld32(b,R,AST_KIND)
#ifdef __aarch64__
  cmp B,AST_ARG_APPLY
  ne 11f
  invoke(Lgen_temp)
  keep(A,A)
  mov B,A
  ld(A,R,AST_A)
  invoke(Lgen_callee)
  take(B,C)
  st(B,S,GEN_TEMP)
  imm(A,OP_ApplyArgs)
  invoke(Lgen_op_reg)
  leave
11:
#endif
  cmp B,AST_ARG_AT
  ne Lgen_expr_arg_length
  ld(A,R,AST_B)
  invoke(Lgen_expr)
  gen_op OP_ArgAt
  leave
Lgen_expr_arg_length:
  cmp B,AST_ARG_LENGTH
  ne Lgen_expr_import
  gen_op OP_ArgLength
  leave
Lgen_expr_import:
  cmp B,AST_IMPORT
  ne Lgen_expr_private
  ld(A,R,AST_A)
  jnz(A,2f)
  ld(A,S,MODULE_CURRENT)
  plus(A,MODREC_META)
  invoke(Lgen_load_const)
  gen_op OP_Indirect
  leave
2:
  ld(B,S,GEN_TEMP)
  keep(B,B)
  ld(B,R,AST_B)
  invoke(Lgen_to_reg)
  st(A,SP,8)
  ld(A,R,AST_B)
  jz(A,3f)
  invoke(Lgen_expr)
  jump 4f
3:
  gen_op OP_LdaUndefined
4:
  take(A,B)
  st(A,S,GEN_TEMP)
  gen_at R
  imm(A,OP_Import)
  invoke(Lgen_op_reg)
  ld(A,S,MODULE_CURRENT)
  ld(B,R,AST_C)
  bits(A,B)
  invoke(Lgen_const)
  st16(b,J,0)
  plus(J,2)
  leave
Lgen_expr_private:
  cmp B,AST_PRIVATE
  ne Lgen_expr_ident
  ld(A,R,AST_B)
  jz(A,Lreject_private_node)
  ld32(b,A,VAR_KIND)
  cmp B,VAR_PRIVATE
  ne Lreject_private_node
  invoke(Lgen_load_var)
  leave
Lgen_expr_ident:
  cmp B,AST_IDENT
  ne Lgen_expr_number
  imm(B,0)
Lgen_ident:
  invoke(Lgen_eval_check)
Lgen_ident_static:
  keep(A,A)
  ld(A,R,AST_B)
  jz(A,2f)
  invoke(Lgen_load_var)
  ld(C,R,AST_B)
  ld32(b,C,VAR_KIND)
  cmp B,VAR_PARAM
  eq 12f
  minus(B,TOK_LET)
  cmp B,1
  hi 3f
12:
  gen_check_ready C,11f
  jump 3f
11:
  gen_at R
  gen_op OP_TDZ
  jump 3f
2:
  gen_at R
  ld(A,R,AST_A)
  imm(B,0)
  invoke(Lgen_late_record)
  invoke(Lgen_operand)
  imm(A,OP_LdaLate)
  invoke(Lgen_op_u16)
3:
  take(A,B)
  jz(A,4f)
  invoke(Lgen_label)
4:
  leave
Lgen_expr_number:
  cmp B,AST_NUMBER
  ne Lgen_expr_template
  ld(A,R,AST_A)
  mov B,A
  to_int B
  mov C,B
  to_double C
  cmp C,A
  ne 2f
  cmp B,MAX_REGISTERS
  hs 2f
  imm(A,OP_LdaSmi)
  invoke(Lgen_op_u16)
  leave
2:
  ld(A,R,AST_A)
3:
  invoke(Lgen_load_const)
  leave
Lgen_expr_template:
  cmp B,AST_TEMPLATE
  ne Lgen_expr_string
  // Each execution of direct eval has its own template sites.
  ld(B,S,EVAL_SITE)
  jz(B,12f)
  imm(C,0)
  st(C,B,-8)
12:
  gen_op OP_LdaUndefined
  imm(A,OP_Unary)
  imm(B,ArrayProto)
  invoke(Lgen_op_u16)
  ld(A,R,AST_A)
  jump 3b
Lgen_expr_string:
  cmp B,AST_STRING
  ne Lgen_expr_concat
  ld(A,R,AST_A)
10:
  imm(B,1)
  invoke(Lstring_node)
  jump 3b
Lgen_expr_concat:
  cmp B,AST_CONCAT
  ne Lgen_expr_binary
  ld(B,S,ARENA_END)
  mov D,B
  imm(C,ARENA_SCRATCH-16)
  plus(C,B)
  keep(R,R)
  ld(R,R,AST_A)
4:
  ld(A,R,AST_A)
  untag A
  byte(e,A,0)
  cmp E,237
  ne 5f
  invoke(Lstring_boundary)
5:
  byte(e,A,0)
  jz(E,6f)
  cmp D,C
  hs Lcompile_limit
  put(e,D,0)
  plus(D,1)
  plus(A,1)
  jump 5b
6:
  ld(R,R,AST_NEXT)
  jnz(R,4b)
  take(R,A)
  addr(A,Lempty)
  cmp B,D
  eq 7f
  mov C,B
  mov F,D
  imm(A,0)
  invoke(Lintern_name)
7:
  imm(B,StrTag)
  bits(A,B)
  st(A,R,AST_A)
  imm(B,AST_STRING)
  st32(b,R,AST_KIND)
  jump 10b
Lgen_expr_binary:
  cmp B,AST_BINARY
  ne Lgen_expr_assign
  ld(C,R,AST_A)
  cmp C,43
  ne 20f
  // A literal and one operand need no more than an ordinary addition.
  .irp side,AST_B,AST_C
    ld(A,R,\side)
    ld32(b,A,AST_KIND)
    cmp B,AST_STRING
    eq 19f
    cmp B,AST_CONCAT
    eq 19f
    invoke(Lgen_is_text)
    eq 21f
19:
  .endr
  jump 12f
21:
  ld(B,S,GEN_TEMP)
  keep(B,B)
  mov A,R
  imm(B,TEXT_LEVELS)
  invoke(Lgen_parts)
  gen_at R
  take(B,C)
  imm(A,OP_Concat)
  invoke(Lgen_join)
  leave
20:
  // Both operands of typeof x == "name" are strings, so == and === agree.
  ld(C,R,AST_A)
  minus(C,TOK_EQ)
  cmp C,TOK_SNE-TOK_EQ
  hi 12f
  ld(A,R,AST_B)
  ld(D,R,AST_C)
  ld32(b,A,AST_KIND)
  cmp B,AST_STRING
  ne 11f
  mov A,D
  ld(D,R,AST_B)
11:
  ld32(b,A,AST_KIND)
  cmp B,AST_UNARY
  ne 12f
  ld32(b,D,AST_KIND)
  cmp B,AST_STRING
  ne 12f
  ld(B,A,AST_A)
  cmp B,Typeof
  ne 12f
  ld(A,A,AST_B)
  ld32(c,A,AST_KIND)
  cmp C,AST_IDENT
  ne 13f
  // Unbound names need the non-throwing typeof lookup.
  ld(C,A,AST_B)
  jz(C,12f)
13:
  // Look the string up in the names that typeof can return.
  keep(A,A)
  ld(A,D,AST_A)
  untag A
  imm(D,0)
15:
  keep(A,D)
  addr(B,Ltype_names)
  shlq(D,TYPE_NAME_SHIFT)
  plus(B,D)
  system(strcmp)
#ifdef __aarch64__
  mov w4,w0
#else
  mov r8d,eax
#endif
  take(A,D)
  jz(E,16f)
  plus(D,1)
  cmp D,TYPE_COUNT
  lo 15b
  take(B,C)
  jump 12f
16:
  take(A,C)
  keep(D,D)
  invoke(Lgen_expr)
  take(B,C)
  cmp B,TYPE_NUMBER
  ne 17f
  gen_op OP_IsNumber
  jump 18f
17:
  imm(A,OP_IsType)
  invoke(Lgen_op_u16)
18:
  ld(A,R,AST_A)
  mask(A,1)
  jnz(A,14f)
  gen_op OP_Not
14:
  leave
12:
  ld(A,S,GEN_TEMP)
  keep(A,A)
  ld(A,R,AST_B)
  ld(B,R,AST_C)
  ld(C,R,AST_A)
  cmp C,Power
  ne 1f
  ld32(d,B,AST_KIND)
  cmp D,AST_NUMBER
  ne 1f
  ld(D,B,AST_A)
  imm(E,0x4000000000000000)
  cmp D,E
  ne 1f
  // x ** 2 is y * y with y = x * 1, which also rejects a BigInt.
  imm(B,0)
  invoke(Lgen_to_reg)
  keep(A,A)
  gen_at R
  imm(A,OP_LdaSmi)
  imm(B,1)
  invoke(Lgen_op_u16)
  take(B,C)
  imm(A,OP_Mul)
  invoke(Lgen_op_reg)
  invoke(Lgen_temp)
  keep(A,A)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  take(B,C)
  imm(A,OP_Mul)
  invoke(Lgen_op_reg)
  jump 4f
1:
  minus(C,TOK_EQ)
  cmp C,TOK_SNE-TOK_EQ
  hi 2f
  ld32(c,B,AST_KIND)
  cmp C,AST_STRING
  hi 2f
  invoke(Lgen_literal_test)
  jump 3f
2:
  invoke(Lgen_to_reg)
3:
  keep(A,A)
  ld(A,R,AST_C)
  invoke(Lgen_expr)
  gen_at R
  take(B,C)
  ld(A,R,AST_B)
  ld32(a,A,AST_KIND)
  cmp A,AST_PRIVATE
  ne 5f
  imm(A,OP_HasPrivate)
  invoke(Lgen_op_reg)
  jump 4f
5:
  ld(A,R,AST_A)
  invoke(Lgen_emit_binary)
4:
  take(A,B)
  st(A,S,GEN_TEMP)
  leave
Lgen_expr_assign:
  cmp B,AST_ASSIGN
  eq Lgen_assign
  cmp B,AST_USING_BIND
  eq Lgen_assign
  cmp B,AST_CALL
  eq Lgen_call
  cmp B,AST_TAIL
  eq Lgen_call
  cmp B,AST_MEMBER
  ne Lgen_expr_index
  ld(A,S,GEN_TEMP)
  keep(A,A)
  ld(A,R,AST_A)
  imm(B,0)
  invoke(Lgen_to_reg)
  mov B,A
  gen_at R
  imm(A,OP_GetNamed)
  invoke(Lgen_op_reg)
  invoke(Lgen_key)
  take(A,B)
  st(A,S,GEN_TEMP)
  leave
Lgen_expr_index:
  cmp B,AST_INDEX
  ne Lgen_expr_update
  ld(A,S,GEN_TEMP)
  keep(A,A)
  ld(A,R,AST_A)
  ld(B,R,AST_B)
  invoke(Lgen_to_reg)
  keep(A,A)
  ld(A,R,AST_B)
  invoke(Lgen_expr)
  take(B,C)
  invoke(Lgen_get_keyed)
  take(A,B)
  st(A,S,GEN_TEMP)
  leave
Lgen_expr_update:
  cmp B,AST_UPDATE
  eq Lgen_update
  cmp B,AST_SUPER_CALL
  ne Lgen_expr_super_get
  invoke(Lgen_shares_this)
  ne 1f
  ld(A,S,PARSE_FN)
  ld(A,A,FUNC_FLAGS)
  mask(A,FUNC_FLAG_DERIVED)
  jz(A,Lreject_super_node)
  invoke(Lgen_super_call)
  leave
1:
  invoke(Lgen_constructor)
  invoke(Lgen_temp)
  keep(A,A)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  gen_op OP_SuperPrepare
  invoke(Lgen_temp)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  ld(A,R,AST_A)
  invoke(Lgen_super_arguments)
  gen_at R
  take(B,C)
  st(B,S,GEN_TEMP)
  plus(B,1)
  imm(A,OP_SuperCall)
  invoke(Lgen_op_reg)
  leave
Lgen_expr_super_get:
  cmp B,AST_SUPER_GET
  ne Lgen_expr_this
  mov A,R
  invoke(Lgen_super_get)
  leave
Lgen_expr_this:
  cmp B,AST_THIS
  eq 21f
  cmp B,AST_NEW_TARGET
  ne 1f
21:
  ld(D,S,PARSE_FN)
  ld(C,D,FUNC_FLAGS)
  mask(C,FUNC_FLAG_ARROW)
  jz(C,Lgen_expr_new_target)
2:
  ld(D,D,FUNC_PARENT)
  ld(C,D,FUNC_FLAGS)
  mask(C,FUNC_FLAG_ARROW)
  jnz(C,2b)
  invoke(Lgen_depth_fn)
  imm(G,OP_LdaContext)
  ld(E,D,FUNC_NCONTEXT)
  minus(E,1)
  ld32(c,R,AST_KIND)
  cmp C,AST_NEW_TARGET
  ne 22f
  minus(E,1)
22:
  invoke(Lgen_context_slot)
  cmp C,AST_NEW_TARGET
  eq 23f
  ld(C,D,FUNC_FLAGS)
  mask(C,FUNC_FLAG_DERIVED)
  jz(C,23f)
  gen_at R
  invoke(Lgen_binds_once)
  ne 24f
  gen_op OP_CheckThis
  leave
24:
  gen_op OP_DerivedThis
  invoke(Lgen_check_this)
23:
  leave
Lgen_expr_new_target:
  cmp B,AST_NEW_TARGET
  ne 31f
  ld(C,D,FUNC_FLAGS)
  mask(C,FUNC_FLAG_SCRIPT)
  jz(C,33f)
  imm(G,OP_LdaContext)
  imm(B,0)
  ld32(c,D,FUNC_NITER)
  jz(C,331f)
  imm(B,1)
331:
  ld(E,D,FUNC_NCONTEXT)
  minus(E,2)
  invoke(Lgen_context_slot)
  leave
33:
  ld(C,D,FUNC_FLAGS)
  imm(B,FUNC_FLAG_GENERATOR+FUNC_FLAG_ASYNC)
  mask(C,B)
  jz(C,32f)
  gen_op OP_LdaUndefined
  leave
32:
  gen_op OP_NewTarget
  leave
31:
  ld(C,D,FUNC_FLAGS)
  mask(C,FUNC_FLAG_DERIVED)
  jz(C,32f)
  gen_at R
  invoke(Lgen_derived_this)
  leave
32:
  imm(A,OP_Ldar)
  imm(B,1)
  invoke(Lgen_op_u16)
  leave
1:
  imm(A,OP_LdaUndefined)
  cmp B,AST_UNDEFINED
  eq 2f
  imm(A,OP_LdaNull)
  cmp B,AST_NULL
  eq 2f
  imm(A,OP_LdaTrue)
  cmp B,AST_TRUE
  eq 2f
  imm(A,OP_LdaFalse)
  cmp B,AST_FALSE
  ne Lgen_expr_logical
2:
  st16(a,J,0)
  plus(J,2)
  leave
Lgen_expr_logical:
  cmp B,AST_LOGICAL
  ne Lgen_expr_cond
  ld(A,R,AST_B)
  invoke(Lgen_expr)
  ld(B,R,AST_A)
  invoke(Lgen_shortcut)
  keep(A,A)
  ld(A,R,AST_C)
  invoke(Lgen_expr)
  take(A,B)
  invoke(Lgen_label)
  leave
Lgen_expr_cond:
  cmp B,AST_COND
  ne Lgen_expr_unary
  ld(A,R,AST_A)
  invoke(Lgen_unless)
  keep(A,A)
  ld(A,R,AST_B)
  invoke(Lgen_expr)
  imm(A,OP_Jmp)
  invoke(Lgen_jump)
  mov B,A
  take(A,C)
  keep(B,B)
  invoke(Lgen_label)
  ld(A,R,AST_C)
  invoke(Lgen_expr)
  take(A,B)
  invoke(Lgen_label)
  leave
Lgen_expr_unary:
  cmp B,AST_UNARY
  eq Lgen_unary
  cmp B,AST_AWAIT
  ne Lgen_expr_yield
  ld(A,R,AST_A)
  invoke(Lgen_expr)
  gen_op OP_GenYield
  leave
Lgen_expr_yield:
  cmp B,AST_YIELD
  ne Lgen_expr_class
  ld(A,R,AST_A)
  jnz(A,2f)
  gen_op OP_LdaUndefined
  jump 3f
2:
  invoke(Lgen_expr)
  ld(A,R,AST_B)
  jz(A,3f)
  ld(A,S,GEN_TEMP)
  keep(A,A)
  invoke(Lgen_temp)
  invoke(Lgen_temp)
  invoke(Lgen_temp)
  invoke(Lgen_temp)
  mov B,A
  gen_at R
  imm(A,OP_GenDelegate)
  invoke(Lgen_op_reg)
  take(A,B)
  st(A,S,GEN_TEMP)
  jump 4f
3:
  gen_op OP_GenYield
  ld(A,S,PARSE_FN)
  ld(A,A,FUNC_FLAGS)
  mask(A,FUNC_FLAG_ASYNC)
  jz(A,4f)
  gen_op OP_AsyncYield
4:
  // A return request runs any enclosing finally blocks.
  imm(A,OP_Jmp)
  invoke(Lgen_jump)
  keep(A,A)
  imm(A,CONTROL_RETURN)
  imm(B,0)
  invoke(Lgen_goto)
  take(A,B)
  invoke(Lgen_label)
  leave
Lgen_expr_class:
  cmp B,AST_CLASS
  eq Lgen_class
#ifdef __aarch64__
  cmp B,AST_LOCAL_FN
  ne 1f
  ld(A,R,AST_A)
  ld(A,A,FUNC_DESC)
  imm(B,OP_LocalClosure)
  st16(b,J,0)
  st(A,J,2)
  plus(J,10)
  leave
1:
#endif
  cmp B,AST_FUNCTION
  ne Lgen_expr_regexp
  ld(A,R,AST_A)
  // A finally block can emit the same expression more than once.
  ld32(b,A,FUNC_CREATED)
  jnz(B,11f)
  gen_position
  st32(c,A,FUNC_CREATED)
11:
  ld(A,A,FUNC_DESC)
  invoke(Lgen_closure)
  leave
Lgen_expr_regexp:
  cmp B,AST_REGEXP
  ne Lgen_expr_new
  ld(A,R,AST_A)
  invoke(Lgen_operand)
  imm(A,OP_RegExp)
  invoke(Lgen_op_u16)
  leave
Lgen_expr_new:
  cmp B,AST_NEW
  eq Lgen_new
  cmp B,AST_ARRAY
  eq Lgen_array
  cmp B,AST_OBJECT
  eq Lgen_object
  cmp B,AST_CHAIN
  eq 3f
  cmp B,AST_OPTIONAL
  ne Lgen_expr_sequence
3:
  ld(A,R,AST_A)
  invoke(Lgen_expr)
  invoke(Lgen_optional)
  leave
Lgen_expr_sequence:
  cmp B,AST_SEQUENCE
  ne Lcompile_limit
  ld(R,R,AST_A)
2:
  mov A,R
#ifdef __aarch64__
  ld(B,R,AST_NEXT)
  jz(B,3f)
  ld32(b,R,AST_KIND)
  cmp B,AST_ASSIGN
  ne 3f
  ld(B,R,AST_A)
  jnz(B,3f)
  invoke(Lgen_effect)
  jump 4f
3:
#endif
  invoke(Lgen_expr)
4:
  ld(R,R,AST_NEXT)
  jnz(R,2b)
  leave

#include "gen_super.inc"

// In: R = member node, B = object register, the key is in the accumulator
Lgen_get_keyed:
  entry
  gen_at R
  ld(C,R,AST_B)
  ld32(c,C,AST_KIND)
  cmp C,AST_PRIVATE
  eq 1f
  imm(A,OP_GetKeyed)
  invoke(Lgen_op_reg)
  leave
1:
  imm(A,OP_GetPrivate)
  invoke(Lgen_op_reg)
#ifdef __aarch64__
  imm(A,0)
  st16(a,J,0)
  plus(J,2)
#endif
  jump Lgen_private_site

// A = member node, B = object register and C = key register. A negative key
// register denotes the saved super reference at B.
Lgen_set_keyed:
  entry
  cmp C,0
  negv 1f
  ld(A,A,AST_B)
  ld32(d,A,AST_KIND)
  cmp D,AST_PRIVATE
  eq 3f
  imm(A,OP_SetKeyed)
  ld(D,S,PARSE_FN)
  ld(D,D,FUNC_FLAGS)
  mask(D,FUNC_FLAG_CLASS_CONTEXT)
  jz(D,11f)
  imm(A,OP_SetKeyedStrict)
11:
  invoke(Lgen_op_reg)
  imm(A,-1)
  minus(A,C)
  jump 2f
1:
  imm(A,OP_SuperSet)
  invoke(Lgen_op_reg)
  ld(A,S,PARSE_FN)
  ld(A,A,FUNC_FLAGS)
  mask(A,FUNC_FLAG_STRICT)
2:
  st16(a,J,0)
  plus(J,2)
  leave
3:
  imm(A,OP_SetPrivate)
  invoke(Lgen_op_reg)
  imm(A,-1)
  minus(A,C)
  st16(a,J,0)
  plus(J,2)
Lgen_private_site:
  imm(A,0)
#ifdef __aarch64__
  str A,[J],8
  str A,[J],8
  str A,[J],8
  leave
#else
  jump 2b
#endif

// All ?. tests in one chain share the same short-circuit result.
Lgen_optional:
  ld32(b,R,AST_KIND)
  cmp B,AST_CHAIN
  eq 1f
  ld(B,R,AST_B)
  plus(B,AST_B)
  imm(A,OP_JmpIfNullish)
  jump Lgen_chain_jump
1:
  mov A,R
  imm(B,OP_LdaUndefined)
Lgen_finish_chain:
  entry
  mov R,A
  keep(B,B)
  imm(A,OP_Jmp)
  invoke(Lgen_jump)
  keep(A,A)
  ld(A,R,AST_B)
  invoke(Lgen_chain)
  take(A,C)
  take(B,C)
  st16(b,J,0)
  plus(J,2)
  invoke(Lgen_label)
  leave

// Emit the key of member node R as a constant operand.
Lgen_key:
  ld(A,R,AST_B)
  imm(B,StrTag)
  bits(A,B)
// A = tagged name.
Lgen_name:
  entry
  invoke(Lgen_const_any)
  cmp B,WIDE_START
  hs 4f
  st16(b,J,0)
  plus(J,2)
  // Room for the site's cache.
  ld16(a,J,-6)
  imm(C,0)
  imm(B,IC_GET-4)
  cmp A,OP_GetNamed
  eq 1f
  imm(B,IC_SET-4)
  // Strict code must see failed writes.
  ld(C,S,PARSE_FN)
  ld(C,C,FUNC_FLAGS)
  mask(C,FUNC_FLAG_STRICT)
1:
  imm(A,0)
2:
  st32(a,J,0)
  plus(J,4)
  minus(B,4)
  jnz(B,2b)
  jz(C,3f)
  imm(C,1)
  st32(c,J,-8)
3:
  leave
4:
  ld16(a,J,-4)
  cmp A,OP_GetNamed
  ne 5f
  ld16(c,J,-2)
  minus(J,4)
  invoke(Lgen_load_index)
  imm(A,OP_GetKeyed)
  st16(a,J,0)
  st16(c,J,2)
  plus(J,4)
  leave
5:
  invoke(Lgen_wide_key)
  st16(a,J,2)
  st16(b,J,4)
  imm(A,OP_SetKeyed)
  ld(B,S,PARSE_FN)
  ld(B,B,FUNC_FLAGS)
  mask(B,FUNC_FLAG_CLASS_CONTEXT)
  jz(B,6f)
  imm(A,OP_SetKeyedStrict)
6:
  st16(a,J,0)
  plus(J,6)
  leave

#include "gen_unary.inc"

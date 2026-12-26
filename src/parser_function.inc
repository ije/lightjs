Lparse_async_function:
  entry
  keep(A,B)
  invoke(Llex_next)
  invoke(Llex_next)
  take(A,B)
  invoke(Lparse_function)
  leave

// Validate expression statements and a final return without building an AST.
// Restart at the first token for captures or more complex syntax.
// In: R = ordinary function, K = first body token
// Out: A = -1 at the closing brace, or 0 at the first token
// Clobbers: B, C, D, E, F, G, H, T, P, K, J
// Preserves: S, R
Lparse_preparse_body:
  entry
  ld(A,S,TOK_START)
  ld(B,R,FUNC_SCOPE)
  ld(C,B,SCOPE_PARENT)
  ld(B,B,SCOPE_VARS)
  // Only a direct child of the script can resolve free names without
  // capturing a scope. A prelude has a separate set of globals.
  imm(D,0)
  ld(C,C,SCOPE_KIND)
  cmp C,SCOPE_SCRIPT
  ne 1f
  ld(C,S,EVAL_SITE)
  jnz(C,1f)
  ld(C,S,MODULE_CURRENT)
  jnz(C,1f)
  ld(C,S,MODULE_HOST)
  jz(C,2f)
  ld(C,C,80)
  jnz(C,1f)
2:
  mov D,R
1:
  keep(D,D)
  keep(A,B)
  // Two bits per group (0), call (1), or index (2). Roots end in 3.
  // 3 = return, 7 = statement head, 11 = rest of statement.
Lparse_preparse_statement:
  cmp K,TOK_NAME
  ne 1f
  imm(R,7)
  jump Lparse_preparse_operand
1:
  cmp K,TOK_RETURN
  ne Lparse_preparse_fallback
  imm(R,3)
  invoke(Llex_next)
  ld(B,S,TOK_NL)
  jnz(B,Lparse_preparse_fallback)
Lparse_preparse_operand:
  cmp K,TOK_NAME
  ne 2f
  ld(A,S,TOK_VALUE)
  ld32(b,A,NAME_STRICT)
  jnz(B,Lparse_preparse_fallback)
  ld(B,SP,8)
11:
  jz(B,13f)
  ld(C,B,VAR_NAME)
  cmp C,A
  eq 12f
  ld(B,B,VAR_NEXT)
  jump 11b
12:
  ld32(c,B,VAR_KIND)
  jnz(C,Lparse_preparse_fallback)
  jump 4f
13:
  // A declaration's own name would bind differently as an expression.
  ld(B,SP,16)
  jz(B,Lparse_preparse_fallback)
  ld(C,B,FUNC_NAME)
  cmp A,C
  eq Lparse_preparse_fallback
  jump 4f
2:
  cmp K,TOK_NUMBER
  ne 20f
  // A BigInt literal uses the current run's compact allocation cursor.
  byte(a,P,-1)
  cmp A,110
  eq Lparse_preparse_fallback
  jump 4f
20:
  cmp K,TOK_STRING
  eq 4f
  mov A,K
  minus(A,TOK_THIS)
  cmp A,TOK_FALSE-TOK_THIS
  ls 4f
  cmp K,40
  ne 21f
  mov A,R
  shrq(A,62)
  jnz(A,Lparse_preparse_fallback)
  shlq(R,2)
  jump Lparse_preparse_operator
21:
  cmp K,33
  eq Lparse_preparse_operator
  cmp K,126
  eq Lparse_preparse_operator
  cmp K,43
  eq Lparse_preparse_operator
  cmp K,45
  ne Lparse_preparse_fallback
Lparse_preparse_operator:
  invoke(Llex_next)
  jump Lparse_preparse_operand
4:
  invoke(Llex_next)
  // Only a bare name at the start of a statement can be assigned here.
  cmp R,7
  ne 40f
  imm(R,11)
  cmp K,61
  eq Lparse_preparse_operator
  cmp K,TOK_ASSIGN_OP
  eq Lparse_preparse_operator
40:
  cmp K,59
  eq 60f
  cmp K,41
  ne 401f
  mov A,R
  mask(A,3)
  cmp A,1
  ls 53f
  jump Lparse_preparse_fallback
401:
  cmp K,46
  ne 41f
  invoke(Llex_next)
  cmp K,TOK_NAME
  ne Lparse_preparse_fallback
  // The full parser records uses of caller and arguments for reflection.
  ld(A,S,TOK_VALUE)
  ld(B,S,ARGS_NAME)
  cmp A,B
  eq Lparse_preparse_fallback
  ld32(b,A,NAME_LENGTH)
  cmp B,6
  ne 4b
  ld(A,A,NAME_KEY)
  addr(B,Lcaller_key)
  system(strcmp)
  jnz(A,4b)
  jump Lparse_preparse_fallback
41:
  cmp K,40
  eq 42f
  cmp K,91
  ne 5f
42:
  mov A,R
  shrq(A,62)
  jnz(A,Lparse_preparse_fallback)
  shlq(R,2)
  cmp K,40
  eq 43f
  bits(R,2)
  jump Lparse_preparse_operator
43:
  bits(R,1)
  invoke(Llex_next)
  cmp K,41
  ne Lparse_preparse_operand
  jump 53f
5:
  mov A,R
  mask(A,3)
  cmp K,44
  ne 52f
  cmp A,1
  eq Lparse_preparse_operator
  jump Lparse_preparse_fallback
52:
  cmp K,93
  ne 6f
  cmp A,2
  ne Lparse_preparse_fallback
53:
  shrq(R,2)
  jump 4b
6:
  cmp K,255
  hi 60f
  // Nullish coalescing and exponentiation have extra grammar restrictions.
  cmp K,TOK_NULLISH
  eq Lparse_preparse_fallback
  cmp K,TOK_POW
  eq Lparse_preparse_fallback
  addr(A,Llex_precedence)
  plus(A,K)
  byte(a,A,0)
  jnz(A,Lparse_preparse_operator)
60:
  mov A,R
  mask(A,3)
  cmp A,3
  ne Lparse_preparse_fallback
  cmp K,59
  ne 61f
  invoke(Llex_next)
  jump 62f
61:
  cmp K,125
  eq 63f
  ld(A,S,TOK_NL)
  jz(A,Lparse_preparse_fallback)
62:
  cmp K,125
  eq 63f
  cmp R,11
  eq Lparse_preparse_statement
  jump Lparse_preparse_fallback
63:
  plus(SP,32)
  imm(A,-1)
  leave
Lparse_preparse_fallback:
  take(P,B)
  plus(SP,16)
  invoke(Llex_next)
  imm(A,0)
  leave

// A = 1 declaration, 2 arrow, 3 field, 4 static block, 5 generator method,
// 0 expression. Add 8 for async or 16 for an ordinary function keyword.
// B is the source start. K follows function or starts the arrow head.
Lparse_function:
  entry
  check_stack 0,Lcompile_deep
  keep(A,B)
  parse_alloc FUNC_BYTES
  mov R,A
  ld(B,S,PARSE_FN)
  st(B,R,FUNC_PARENT)
  ld(B,S,PARSE_FN_TAIL)
  st(R,B,FUNC_NEXT)
  st(R,S,PARSE_FN_TAIL)
  ld(B,SP,8)
  st(B,R,FUNC_START)
  ld(B,S,PARSE_FN)
  ld(C,B,FUNC_FLAGS)
  ld(A,SP,0)
  // Only an ordinary function has self-contained source that can be
  // parsed again as an expression. Methods can start with the same token.
  cmp A,16
  lo 401f
  st(A,R,FUNC_BODY)
  minus(A,16)
  st(A,SP,0)
401:
  mov D,C
  mask(D,FUNC_FLAG_STRICT)
  cmp A,8
  lo 40f
  minus(A,8)
  st(A,SP,0)
  bits(D,FUNC_FLAG_ASYNC)
  bits(D,FUNC_FLAG_PARAMETERS)
40:
  st(D,R,FUNC_FLAGS)
  cmp A,5
  eq 41f
  cmp A,3
  hs Lparse_field
  cmp A,2
  ne 1f
  ld(C,R,FUNC_FLAGS)
  bits(C,FUNC_FLAG_ARROW)
  bits(C,FUNC_FLAG_PARAMETERS)
  st(C,R,FUNC_FLAGS)
  imm(A,0)
  st(A,SP,0)
  jump Lparse_function_scope
1:
  cmp K,42
  ne 42f
  invoke(Llex_next)
  ld(C,R,FUNC_FLAGS)
  jump 43f
41:
  imm(A,0)
  st(A,SP,0)
  ld(C,R,FUNC_FLAGS)
43:
  bits(C,FUNC_FLAG_GENERATOR)
  bits(C,FUNC_FLAG_PARAMETERS)
  st(C,R,FUNC_FLAGS)
42:
  imm(G,0)
  // Expression names use the inner Yield and Await grammar parameters.
  ld(A,SP,0)
  jnz(A,421f)
  cmp K,TOK_YIELD
  eq 422f
  cmp K,TOK_AWAIT
  eq 423f
  cmp K,TOK_UNSUPPORTED
  ne 421f
  ld(B,S,TOK_VALUE)
  ld32(b,B,NAME_TOKEN)
  cmp B,TOK_YIELD
  eq 422f
  cmp B,TOK_AWAIT
  ne 421f
423:
  ld(B,S,MODULE_CURRENT)
  jz(B,422f)
  ld(B,S,EVAL_SITE)
  jz(B,Lcompile_reject)
422:
  imm(K,TOK_NAME)
421:
  cmp K,TOK_NAME
  ne 1f
  ld(G,S,TOK_VALUE)
  st(G,R,FUNC_NAME)
  ld(A,SP,0)
  jnz(A,45f)
  ld32(b,G,NAME_TOKEN)
  ld(C,R,FUNC_FLAGS)
  cmp B,TOK_AWAIT
  ne 46f
  mask(C,FUNC_FLAG_ASYNC)
  jnz(C,Lcompile_reject)
46:
  cmp B,TOK_YIELD
  ne 2f
  mask(C,FUNC_FLAG_GENERATOR)
  jnz(C,Lcompile_reject)
  jump 2f
45:
  mov A,G
  imm(B,TOK_FUNCTION)
  ld(C,S,PARSE_SCOPE)
  ld(C,C,SCOPE_KIND)
  jnz(C,44f)
  ld(C,R,FUNC_FLAGS)
  imm(D,FUNC_FLAG_GENERATOR+FUNC_FLAG_ASYNC)
  mask(C,D)
  jz(C,44f)
  // Annex B only allows duplicates for ordinary block functions.
  imm(B,TOK_LET)
44:
  invoke(Lparse_declare)
  st(A,SP,8)
2:
  invoke(Llex_next)
  jump Lparse_function_scope
1:
  // A declaration needs a name.
  ld(A,SP,0)
  jnz(A,Lreject_no_function_name)
Lparse_function_scope:
  st(R,S,PARSE_FN)
  imm(A,SCOPE_FUNCTION)
  invoke(Lparse_scope_open)
  st(A,R,FUNC_SCOPE)
  cmp K,60
  ne 30f
  invoke(Lparse_group)
  cmp K,40
  ne Lcompile_reject
30:
  cmp K,40
  eq 31f
  ld(B,R,FUNC_FLAGS)
  mask(B,FUNC_FLAG_ARROW)
  jz(B,Lcompile_reject)
  cmp K,TOK_NAME
  ne Lcompile_reject
  ld(A,S,TOK_VALUE)
  ld32(b,A,NAME_TOKEN)
  cmp B,TOK_AWAIT
  ne 32f
  ld(B,R,FUNC_FLAGS)
  mask(B,FUNC_FLAG_ASYNC)
  jnz(B,Lcompile_reject)
32:
  imm(B,0)
  invoke(Lparse_declare)
  invoke(Llex_next)
  jump Lparse_parameters_done
31:
  parse_expect 40
  cmp K,TOK_THIS
  ne 311f
  // A this parameter only has a type.
  ld(A,R,FUNC_FLAGS)
  mask(A,FUNC_FLAG_ARROW)
  jnz(A,Lcompile_reject)
  invoke(Lparse_erase_next)
  parse_annotation
  cmp K,44
  ne Lparse_parameters_close
  invoke(Lparse_erase_next)
311:
  cmp K,41
  eq Lparse_parameters_close
Lparse_parameter_next:
  cmp K,TOK_SPREAD
  ne 48f
  ld(A,R,FUNC_FLAGS)
  bits(A,FUNC_FLAG_REST)
  st(A,R,FUNC_FLAGS)
  invoke(Llex_next)
48:
  cmp K,91
  eq 45f
  cmp K,123
  ne 46f
45:
  // First reserve the incoming slot. The pattern's locals come after
  // all the parameters, so a later parameter still gets its own input.
  ld(A,R,FUNC_NLOCALS)
  plus(A,1)
  st(A,R,FUNC_NLOCALS)
  invoke(Lparse_primary)
  imm(B,0)
  keep(B,A)
  parse_annotation
  imm(A,0)
  cmp K,61
  ne 40f
  jump 47f
46:
  cmp K,TOK_NAME
  ne Lts_parameter_other
  ld(A,S,ANALYSIS)
  jnz(A,Lts_parameter)
Lparse_parameter_name:
  ld(A,S,TOK_VALUE)
  imm(B,0)
  invoke(Lparse_declare)
  imm(B,0)
  keep(A,B)
  invoke(Llex_next)
  cmp K,63
  ne 461f
  // An optional parameter has no initializer and is no rest parameter.
  ld(B,R,FUNC_FLAGS)
  mask(B,FUNC_FLAG_REST)
  jnz(B,Lcompile_reject)
  invoke(Lparse_erase_next)
  parse_annotation
  cmp K,61
  eq Lcompile_reject
461:
  parse_annotation
  cmp K,61
  eq 47f
  ld(B,R,FUNC_FLAGS)
  mask(B,FUNC_FLAG_REST)
  jnz(B,49f)
  ld(B,R,FUNC_DEFAULTS)
  jz(B,42f)
49:
  imm(A,0)
  jump 40f
47:
  ld(B,R,FUNC_FLAGS)
  mask(B,FUNC_FLAG_REST)
  jnz(B,Lreject_rest_start)
  invoke(Llex_next)
  invoke(Lparse_assign_in)
  ld(B,SP,0)
  jz(B,40f)
  ld32(c,A,AST_KIND)
  cmp C,AST_CLASS
  eq 401f
  cmp C,AST_FUNCTION
  ne 40f
401:
  ld(C,A,AST_A)
  ld(D,C,FUNC_NAME)
  jnz(D,40f)
  ld(D,B,VAR_NAME)
  st(D,C,FUNC_NAME)
40:
  ld(B,SP,0)
  st(B,J,0)
  st(A,J,8)
  ld(B,SP,8)
  st(B,J,24)
  ld(B,R,FUNC_NLOCALS)
  minus(B,1)
  st(B,J,32)
  ld(B,R,FUNC_SCOPE)
  ld(B,B,SCOPE_REFS)
  st(B,J,40)
  ld(C,R,FUNC_DEFAULT_TAIL)
  jz(C,41f)
  st(J,C,16)
  jump 411f
41:
  st(J,R,FUNC_DEFAULTS)
411:
  st(J,R,FUNC_DEFAULT_TAIL)
  plus(J,48)
42:
  take(A,B)
  jz(A,44f)
  // A self or forward reference needs a temporal dead zone check.
  ld(B,A,VAR_NAME)
  ld(C,R,FUNC_SCOPE)
  ld(C,C,SCOPE_REFS)
43:
  jz(C,44f)
  ld(D,C,AST_A)
  cmp D,B
  eq 431f
  ld(C,C,AST_C)
  jump 43b
431:
  imm(C,VAR_PARAM)
  st32(c,A,VAR_KIND)
  imm(C,0x80000000)
  st32(c,A,VAR_INIT)
44:
  ld(A,R,FUNC_FLAGS)
  mask(A,FUNC_FLAG_REST)
  jnz(A,Lparse_parameters_close)
  cmp K,44
  ne Lparse_parameters_close
  invoke(Llex_next)
  cmp K,41
  ne Lparse_parameter_next
Lparse_parameters_close:
  // The Function constructor parses parameters and body independently.
  ld(A,S,EVAL_SITE)
  jz(A,50f)
  ld(B,A,-16)
  cmp B,-2
  ne 50f
  ld(B,R,FUNC_START)
  ld(C,S,SOURCE)
  cmp B,C
  ne 50f
  ld(B,A,-24)
  plus(B,C)
  ld(C,S,TOK_START)
  cmp B,C
  ne Lreject_argument_end
  ld(A,R,FUNC_FLAGS)
  bits(A,FUNC_FLAG_ANONYMOUS)
  st(A,R,FUNC_FLAGS)
50:
  cmp K,41
  ne Lreject_parameter_end
  invoke(Llex_next)
  parse_annotation
Lparse_parameters_done:
  ld(A,R,FUNC_NLOCALS)
  st(A,R,FUNC_NPARAMS)
  ld(D,R,FUNC_DEFAULTS)
52:
  jz(D,54f)
  ld(A,D,24)
  jnz(A,521f)
  // Keep the incoming value separate from an uninitialized binding.
  ld(A,D,0)
  ld(B,R,FUNC_FLAGS)
  mask(B,FUNC_FLAG_EVAL)
  jz(B,522f)
  // An eval in a default can read any later parameter.
  imm(B,VAR_PARAM)
  st32(b,A,VAR_KIND)
  imm(B,0x80000000)
  st32(b,A,VAR_INIT)
522:
  ld32(b,A,VAR_KIND)
  cmp B,VAR_PARAM
  ne 53f
  ld(B,R,FUNC_NLOCALS)
  st(B,A,VAR_SLOT)
  plus(B,1)
  st(B,R,FUNC_NLOCALS)
  jump 53f
521:
  keep(D,D)
  // Find the names used elsewhere in the initializers so far.
  ld(C,D,40)
523:
  jz(C,525f)
  ld(D,C,AST_A)
  mov E,C
  ld(B,D,NAME_VAR)
  jz(B,524f)
  imm(E,-1)
524:
  st(E,D,NAME_VAR)
  ld(C,C,AST_C)
  jump 523b
525:
  imm(B,0)
  invoke(Lparse_pattern)
  take(D,B)
  imm(B,0)
  ld(C,D,40)
526:
  jz(C,53f)
  ld(E,C,AST_A)
  st(B,E,NAME_VAR)
  ld(C,C,AST_C)
  jump 526b
53:
  ld(D,D,16)
  jump 52b
54:
  // A named function expression can call itself by name.
  ld(A,SP,0)
  jnz(A,6f)
  ld(A,R,FUNC_NAME)
  jz(A,6f)
  ld(B,R,FUNC_FLAGS)
  mask(B,FUNC_FLAG_ANONYMOUS)
  jnz(B,6f)
  imm(B,VAR_SELF)
  invoke(Lparse_declare)
6:
  ld(A,R,FUNC_DEFAULTS)
  jz(A,60f)
  // Resolve initializers before body declarations become visible.
  ld(A,R,FUNC_FLAGS)
  mask(A,FUNC_FLAG_ARGUMENTS)
  jz(A,601f)
  invoke(Lparse_arguments_binding)
601:
  invoke(Lparse_scope_close)
  ld(A,R,FUNC_SCOPE)
  ld(B,R,FUNC_FLAGS)
  mask(B,FUNC_FLAG_EVAL)
  jz(B,602f)
  // Keep the parameter environment for eval sites in initializers. Body
  // declarations extend the same list without appearing in that snapshot.
  imm(B,SCOPE_PARAMS)
  st(B,A,SCOPE_KIND)
  ld(B,A,SCOPE_VARS)
  keep(B,B)
  imm(A,SCOPE_FUNCTION)
  invoke(Lparse_scope_open)
  take(B,C)
  st(B,A,SCOPE_VARS)
  st(R,A,SCOPE_EVAL)
  st(A,R,FUNC_SCOPE)
602:
  imm(B,0)
  st(B,A,SCOPE_REFS)
  st(A,S,PARSE_SCOPE)
60:
  ld(A,R,FUNC_FLAGS)
  mask(A,-1-FUNC_FLAG_PARAMETERS)
  st(A,R,FUNC_FLAGS)
  ld(A,S,PARSE_NO_IN)
  keep(A,A)
  ld(B,R,FUNC_FLAGS)
  mask(B,FUNC_FLAG_ARROW)
  jz(B,Lparse_function_block)
  ld(A,S,TOK_NL)
  jnz(A,Lcompile_reject)
  parse_expect TOK_ARROW
  cmp K,123
  eq Lparse_function_block
  invoke(Lparse_site)
  keep(A,A)
  parse_node AST_RETURN,24
  keep(A,A)
  invoke(Lparse_assign)
  take(B,C)
  st(A,B,AST_A)
  take(A,C)
  jz(A,11f)
  st(B,A,AST_NEXT)
  mov B,A
11:
  st(B,R,FUNC_BODY)
  ld(B,S,TOK_PREV_END)
  st(B,R,FUNC_END)
  jump Lparse_function_finish
Lparse_function_block:
  imm(A,0)
  st(A,S,PARSE_NO_IN)
  parse_expect 123
  cmp K,TOK_RETURN
  eq 619f
  cmp K,TOK_NAME
  ne 621f
619:
  ld(B,R,FUNC_BODY)
  jz(B,621f)
  ld(B,R,FUNC_FLAGS)
  cmp B,FUNC_FLAG_STRICT
  hi 621f
  ld(B,R,FUNC_DEFAULTS)
  jnz(B,621f)
  ld(B,S,EVAL_SITE)
  jz(B,620f)
  ld(B,B,-16)
  cmp B,-5
  eq 621f
620:
  ld(B,S,DEBUG_STATE)
  jnz(B,621f)
  ld(B,S,ANALYSIS)
  jnz(B,621f)
  invoke(Lparse_preparse_body)
  jnz(A,622f)
621:
  imm(A,125)
  invoke(Lparse_statements)
622:
  st(A,R,FUNC_BODY)
  st(P,R,FUNC_END)
  // The token after a closing brace uses the outer await/yield context.
  imm(K,-1)
Lparse_function_finish:
  invoke(Lanalysis_function)
  invoke(Lparse_annex_vars)
  take(B,C)
  st(B,S,PARSE_NO_IN)
  ld(A,R,FUNC_FLAGS)
  // A declaration's name is bound outside its own strict directive.
  mov C,A
  mask(C,FUNC_FLAG_STRICT)
  jz(C,64f)
  ld(B,R,FUNC_NAME)
  jz(B,64f)
  ld32(c,B,NAME_STRICT)
  jnz(C,Lreject_strict_binding)
64:
  mask(A,FUNC_FLAG_ARGUMENTS)
  jz(A,6f)
  ld(B,R,FUNC_FLAGS)
  mask(B,FUNC_FLAG_FIELD)
  jnz(B,Lreject_field_arguments_token)
  invoke(Lparse_arguments_binding)
6:
  invoke(Lparse_scope_close)
  // The object for the declarations of sloppy eval code.
  ld(A,R,FUNC_FLAGS)
  mask(A,FUNC_FLAG_EVAL_CALL)
  jz(A,61f)
  ld(A,R,FUNC_NCONTEXT)
  st(A,R,FUNC_EVAL_SLOT)
  plus(A,1)
  st(A,R,FUNC_NCONTEXT)
61:
  ld(A,R,FUNC_PARENT)
  st(A,S,PARSE_FN)
  cmp K,-1
  ne 641f
  invoke(Llex_next)
  jump 65f
641:
  // So does a yield or await after an expression body. Read it again.
  cmp K,TOK_NAME
  eq 642f
  cmp K,TOK_UNSUPPORTED
  eq 642f
  cmp K,TOK_YIELD
  eq 642f
  cmp K,TOK_AWAIT
  ne 65f
642:
  ld(A,S,TOK_VALUE)
  ld32(a,A,NAME_TOKEN)
  cmp A,TOK_YIELD
  eq 643f
  cmp A,TOK_AWAIT
  ne 65f
643:
  ld(A,S,TOK_PREV_END)
  ld(B,S,TOK_NL)
  keep(A,B)
  ld(P,S,TOK_START)
  invoke(Llex_next)
  take(A,B)
  st(A,S,TOK_PREV_END)
  st(B,S,TOK_NL)
65:
  take(A,B)
  jz(A,7f)
  // Create the closure when its scope starts.
  keep(B,B)
  parse_node AST_DECLARE,32
  take(B,C)
  st(R,A,AST_A)
  st(B,A,AST_B)
  ld(C,S,PARSE_SCOPE)
  ld(D,C,SCOPE_HOISTED_TAIL)
  jz(D,8f)
  st(A,D,AST_NEXT)
  jump 9f
8:
  st(A,C,SCOPE_HOISTED)
9:
  st(A,C,SCOPE_HOISTED_TAIL)
  ld(D,C,SCOPE_KIND)
  jnz(D,91f)
  ld(D,R,FUNC_FLAGS)
  imm(E,FUNC_FLAG_GENERATOR+FUNC_FLAG_ASYNC)
  mask(D,E)
  jnz(D,91f)
  ld(T,C,SCOPE_FN)
  ld(D,T,FUNC_FLAGS)
  mask(D,FUNC_FLAG_STRICT)
  jnz(D,91f)
  // The sloppy var receives the function only if execution reaches the
  // declaration. Lparse_annex_vars creates it at the end of the body.
  ld(D,C,SCOPE_PARENT)
  keep(B,D)
  parse_node AST_ANNEX,40
  take(B,D)
  st(B,A,AST_A)
  st(D,A,AST_C)
  ld(D,T,FUNC_ANNEX_TAIL)
  st(A,T,FUNC_ANNEX_TAIL)
  jz(D,92f)
  st(A,D,AST_B)
  leave
92:
  st(A,T,FUNC_ANNEX)
  leave
91:
  parse_node AST_EMPTY,16
  leave
7:
  parse_node AST_FUNCTION,24
  st(R,A,AST_A)
  leave

// Each initializer is a strict method invoked on the instance or class.
Lparse_field:
  st(R,S,PARSE_FN)
  imm(A,FUNC_FLAG_STRICT+FUNC_FLAG_METHOD+FUNC_FLAG_FIELD)
  ld(B,SP,0)
  cmp B,4
  ne 1f
  bits(A,FUNC_FLAG_STATIC_BLOCK)
1:
  st(A,R,FUNC_FLAGS)
  imm(A,SCOPE_FUNCTION)
  invoke(Lparse_scope_open)
  st(A,R,FUNC_SCOPE)
  ld(A,SP,0)
  imm(B,0)
  st(B,SP,0)
  ld(C,S,PARSE_NO_IN)
  keep(C,C)
  st(B,S,PARSE_NO_IN)
  cmp A,4
  eq Lparse_function_block
  parse_node AST_RETURN,24
  st(A,R,FUNC_BODY)
  cmp K,61
  ne 2f
  invoke(Llex_next)
  invoke(Lparse_assign)
  ld(B,R,FUNC_BODY)
  st(A,B,AST_A)
  ld32(b,A,AST_KIND)
  cmp B,AST_FUNCTION
  eq 1f
  cmp B,AST_CLASS
  ne 2f
1:
  ld(B,A,AST_A)
  ld(B,B,FUNC_NAME)
  jnz(B,2f)
  ld(B,R,FUNC_FLAGS)
  bits(B,FUNC_FLAG_FIELD_NAME)
  st(B,R,FUNC_FLAGS)
2:
  ld(B,S,TOK_PREV_END)
  st(B,R,FUNC_END)
  invoke(Lparse_semicolon)
  jump Lparse_function_finish

// R = a function whose body uses arguments, PARSE_SCOPE its scope. Bind the
// name and reserve the context slots the object reads.
Lparse_arguments_binding:
  entry
  ld(A,S,ARGS_NAME)
  ld(T,S,PARSE_SCOPE)
  ld(D,T,SCOPE_VARS)
1:
  jz(D,3f)
  ld(E,D,VAR_NAME)
  cmp E,A
  eq 2f
  ld(D,D,VAR_NEXT)
  jump 1b
2:
  ld32(e,D,VAR_KIND)
  cmp E,VAR_ARGUMENTS
  eq 6f
  cmp E,TOK_LET
  eq 6f
  cmp E,TOK_CONST
  eq 6f
  // A strict function cannot declare a binding named arguments.
  ld(E,R,FUNC_FLAGS)
  mask(E,FUNC_FLAG_STRICT)
  jnz(E,Lreject_strict_arguments)
  // A parameter of that name hides the object.
  ld32(e,D,VAR_KIND)
  cmp E,VAR_PARAM
  eq 9f
  jz(E,9f)
  ld(B,R,FUNC_DEFAULTS)
  jz(B,21f)
  // An independent body binding may shadow an existing parameter or
  // the arguments object that was already bound for the initializers.
  ld(B,D,VAR_NEXT)
22:
  jz(B,21f)
  ld(C,B,VAR_NAME)
  cmp C,A
  eq 6f
  ld(B,B,VAR_NEXT)
  jump 22b
21:
  mov A,D
  jump 4f
3:
  imm(B,TOK_VAR)
  invoke(Lparse_declare)
4:
  imm(E,VAR_ARGUMENTS)
  st32(e,A,VAR_KIND)
  ld(B,R,FUNC_FLAGS)
  mask(B,FUNC_FLAG_STRICT)
  jnz(B,6f)
  ld(B,R,FUNC_DEFAULTS)
  jnz(B,6f)
  // Mapped parameters immediately precede ordinary context slots.
  ld(C,R,FUNC_NPARAMS)
  ld(T,S,PARSE_SCOPE)
  ld(D,T,SCOPE_VARS)
5:
  jz(D,51f)
  ld32(e,D,VAR_KIND)
  jz(E,53f)
  cmp E,VAR_SHADOW
  ne 52f
53:
  imm(E,WHERE_CONTEXT)
  st32(e,D,VAR_WHERE)
  ld32(e,D,VAR_HOME)
  minus(E,C)
  st(E,D,VAR_SLOT)
52:
  ld(D,D,VAR_NEXT)
  jump 5b
51:
6:
  leave
9:
  ld(A,R,FUNC_FLAGS)
  mask(A,-1-FUNC_FLAG_ARGUMENTS)
  st(A,R,FUNC_FLAGS)
  leave

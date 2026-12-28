// Control flow statements.

Lparse_stmt_if:
  cmp K,TOK_IF
  ne Lparse_stmt_return
  parse_node AST_IF,40
  mov R,A
  invoke(Llex_next)
  parse_expect 40
  invoke(Lparse_expression)
  st(A,R,AST_A)
  parse_expect 41
  imm(A,2)
  invoke(Lparse_single)
  st(A,R,AST_B)
  cmp K,TOK_ELSE
  ne 2f
  invoke(Llex_next)
  imm(A,2)
  invoke(Lparse_single)
  st(A,R,AST_C)
2:
  mov A,R
  leave
Lparse_stmt_return:
  cmp K,TOK_RETURN
  ne Lparse_stmt_for
  ld(A,S,PARSE_FN)
  ld(A,A,FUNC_FLAGS)
  imm(B,FUNC_FLAG_SCRIPT+FUNC_FLAG_FIELD)
  mask(A,B)
  jnz(A,Lreject_return)
  parse_node AST_RETURN,24
  mov R,A
  invoke(Llex_next)
  cmp K,59
  eq 2f
  cmp K,125
  eq 2f
  cmp K,TOK_EOF
  eq 2f
  ld(A,S,TOK_NL)
  jnz(A,2f)
  invoke(Lparse_expression)
  st(A,R,AST_A)
2:
  invoke(Lparse_semicolon)
  mov A,R
  leave
Lparse_stmt_for:
  cmp K,TOK_FOR
  ne Lparse_stmt_while
  parse_node AST_FOR,64
  mov R,A
  invoke(Llex_next)
  cmp K,TOK_AWAIT
  ne 21f
  invoke(Lparse_await_flags)
  mask(A,FUNC_FLAG_ASYNC)
  jz(A,Lreject_reserved)
  st(A,R,AST_FOR_AWAIT)
  invoke(Llex_next)
21:
  cmp K,40
  ne Lcompile_reject
  invoke(Llex_next)
  cmp K,59
  eq Lparse_for_test
  // The target of for-in and for-of runs in every iteration.
  ld(B,S,PARSE_FN)
  ld32(a,B,FUNC_LOOP_DEPTH)
  plus(A,1)
  st32(a,B,FUNC_LOOP_DEPTH)
  imm(A,1)
  st(A,S,PARSE_NO_IN)
  cmp K,TOK_VAR
  eq 33f
  invoke(Lparse_let_head)
  cmp K,TOK_LET
  eq 34f
  cmp K,TOK_CONST
  eq 34f
  invoke(Lparse_using_head)
  jz(A,3f)
  ld(B,S,PARSE_SCOPE)
  st(B,R,AST_FOR_SCOPE)
  jump 35f
34:
  imm(A,SCOPE_BLOCK)
  invoke(Lparse_scope_open)
  st(A,R,AST_FOR_SCOPE)
33:
  invoke(Lparse_var)
35:
  imm(B,0)
  st(B,S,PARSE_NO_IN)
  cmp K,TOK_IN
  eq 31f
  cmp K,TOK_NAME
  ne Lparse_for_init
31:
  ld(B,A,AST_A)
  jz(B,311f)
  // Annex B permits a single initialized var before in.
  cmp K,TOK_IN
  ne Lreject_for_start
  ld(C,A,AST_C)
  cmp C,TOK_VAR
  ne Lreject_for_in_start
  ld(C,S,PARSE_FN)
  ld(C,C,FUNC_FLAGS)
  mask(C,FUNC_FLAG_STRICT)
  jnz(C,Lreject_for_in_start)
  ld(C,A,AST_B)
  jz(C,Lreject_for_in_start)
  ld32(c,C,AST_KIND)
  cmp C,AST_IDENT
  ne Lreject_for_in_start
  st(B,R,AST_B)
311:
  ld(A,A,AST_B)
  jz(A,Lreject_for_binding)
  jump 5f
3:
  // The start of the target, or 0 if it starts with let.
  ld(B,S,TOK_START)
  cmp K,TOK_NAME
  ne 301f
  mov C,P
  minus(C,B)
  cmp C,3
  ne 301f
  ld(C,S,TOK_VALUE)
  ld32(c,C,NAME_TOKEN)
  cmp C,TOK_LET
  ne 301f
  imm(B,0)
301:
  st(B,R,AST_D)
  invoke(Lparse_expression)
  imm(B,0)
  st(B,S,PARSE_NO_IN)
  cmp K,TOK_IN
  eq 32f
  cmp K,TOK_NAME
  ne Lparse_for_init
32:
  ld32(b,A,AST_KIND)
  cmp B,AST_ARRAY
  eq 33f
  cmp B,AST_OBJECT
  ne 34f
33:
  imm(B,-1)
  invoke(Lparse_pattern)
  jump 5f
34:
  invoke(Lparse_target)
  // Neither let nor a bare async can start a for-of assignment.
  cmp K,TOK_IN
  eq 5f
  ld(C,R,AST_D)
  jz(C,Lcompile_reject)
  ld(D,R,AST_FOR_AWAIT)
  jnz(D,5f)
  cmp B,AST_IDENT
  ne 5f
  ld(D,S,TOK_PREV_END)
  minus(D,C)
  cmp D,5
  ne 5f
  keep(A,A)
  mov A,C
  addr(B,Literation_async)
  mov C,D
  system(memcmp)
  mov B,A
  take(A,C)
  jz(B,Lcompile_reject)
5:
  // Both iteration forms reuse the for node. The contextual "of"
  // must be spelled literally and takes an AssignmentExpression.
  st(A,R,AST_A)
  ld(B,S,PARSE_FN)
  ld32(a,B,FUNC_LOOP_DEPTH)
  minus(A,1)
  st32(a,B,FUNC_LOOP_DEPTH)
  cmp K,TOK_IN
  eq 51f
  ld(B,S,TOK_START)
  mov C,P
  minus(C,B)
  cmp C,2
  ne Lcompile_reject
  ld16(b,B,0)
  imm(C,0x666f)
  cmp B,C
  ne Lcompile_reject
  imm(A,AST_FOROF)
  st32(a,R,AST_KIND)
  invoke(Llex_next)
  invoke(Lparse_assign)
  jump 52f
51:
  ld(B,R,AST_FOR_AWAIT)
  jnz(B,Lcompile_reject)
  imm(A,AST_FORIN)
  st32(a,R,AST_KIND)
  invoke(Llex_next)
  invoke(Lparse_expression)
  ld(B,R,AST_B)
  jz(B,52f)
  st(A,B,AST_NEXT)
  parse_node AST_SEQUENCE,24
  ld(B,R,AST_B)
  st(B,A,AST_A)
52:
  st(A,R,AST_B)
  parse_expect 41
  invoke(Lparse_loop_body)
  st(A,R,AST_C)
  jump Lparse_for_close
Lparse_for_init:
  st(A,R,AST_A)
  ld(B,S,PARSE_FN)
  ld32(a,B,FUNC_LOOP_DEPTH)
  minus(A,1)
  st32(a,B,FUNC_LOOP_DEPTH)
Lparse_for_test:
  ld(B,R,AST_FOR_AWAIT)
  jnz(B,Lcompile_reject)
  parse_expect 59
  cmp K,59
  eq 2f
  invoke(Lparse_loop_expression)
  st(A,R,AST_B)
2:
  parse_expect 59
  cmp K,41
  eq 2f
  invoke(Lparse_loop_expression)
  st(A,R,AST_C)
2:
  parse_expect 41
  invoke(Lparse_loop_body)
  st(A,R,AST_D)
Lparse_for_close:
  ld(B,R,AST_FOR_SCOPE)
  jz(B,9f)
  invoke(Lparse_scope_close)
  ld(B,R,AST_FOR_SCOPE)
  invoke(Lparse_loop_scope)
  ld(A,B,SCOPE_USING)
  jz(A,9f)
  ld32(c,R,AST_KIND)
  cmp C,AST_FOROF
  eq 71f
  st(R,A,AST_A)
  leave
71:
  ld(B,R,AST_C)
  st(B,A,AST_A)
  st(A,R,AST_C)
  imm(B,0)
  st(B,R,AST_A)
9:
  mov A,R
  leave
Lparse_stmt_while:
  cmp K,TOK_WHILE
  ne Lparse_stmt_do
  parse_node AST_WHILE,32
  mov R,A
  invoke(Llex_next)
  parse_expect 40
  invoke(Lparse_loop_expression)
  st(A,R,AST_A)
  parse_expect 41
  invoke(Lparse_loop_body)
  st(A,R,AST_B)
  mov A,R
  leave
Lparse_stmt_do:
  cmp K,TOK_DO
  ne Lparse_stmt_break
  parse_node AST_DO,32
  mov R,A
  invoke(Llex_next)
  invoke(Lparse_loop_body)
  st(A,R,AST_A)
  cmp K,TOK_WHILE
  ne Lcompile_reject
  invoke(Llex_next)
  parse_expect 40
  invoke(Lparse_loop_expression)
  st(A,R,AST_B)
  cmp K,41
  ne Lcompile_reject
  invoke(Llex_next)
  cmp K,59
  ne 2f
  invoke(Llex_next)
2:
  mov A,R
  leave
Lparse_stmt_break:
  cmp K,TOK_BREAK
  ne Lparse_stmt_continue
  imm(A,AST_BREAK)
  jump 2f
Lparse_stmt_continue:
  cmp K,TOK_CONTINUE
  ne Lparse_stmt_throw
  imm(A,AST_CONTINUE)
2:
  imm(B,24)
  invoke(Lparse_new_node)
  mov R,A
  invoke(Llex_next)
  cmp K,TOK_NAME
  ne 3f
  ld(A,S,TOK_NL)
  jnz(A,3f)
  ld(A,S,TOK_VALUE)
  st(A,R,AST_A)
  invoke(Lparse_jump_target)
  invoke(Llex_next)
  jump 4f
3:
  invoke(Lparse_jump_target)
4:
  invoke(Lparse_semicolon)
  mov A,R
  leave
// In: R = AST_BREAK or AST_CONTINUE
// Clobbers: A, B, C, D
// Preserves: E, F, G, H, T, P, K, J, S, R
Lparse_jump_target:
  ld(B,S,PARSE_FN)
  ld(A,R,AST_A)
  ld32(c,R,AST_KIND)
  minus(C,AST_BREAK)
  jnz(A,2f)
  ld32(d,B,FUNC_LOOP_DEPTH)
  jnz(D,1f)
  jnz(C,Lreject_continue)
  ld32(d,B,FUNC_SWITCH_DEPTH)
  jz(D,Lreject_break)
1:
  ret
2:
  ld(B,B,FUNC_LABELS)
3:
  jz(B,Lreject_label_undefined)
  ld(D,B,AST_A)
  cmp D,A
  eq 4f
  ld(B,B,AST_C)
  jump 3b
4:
  jz(C,1b)
  ld(B,B,AST_B)
  cmp B,0
  negv 1b
  jump Lreject_continue_label
Lparse_stmt_throw:
  cmp K,TOK_THROW
  ne Lparse_stmt_try
  parse_node AST_THROW,24
  mov R,A
  invoke(Llex_next)
  ld(A,S,TOK_NL)
  jnz(A,Lreject_throw)
  invoke(Lparse_expression)
  st(A,R,AST_A)
  invoke(Lparse_semicolon)
  mov A,R
  leave
Lparse_stmt_try:
  cmp K,TOK_TRY
  ne Lparse_stmt_with
  parse_node AST_TRY,48
  mov R,A
  invoke(Llex_next)
  cmp K,123
  ne Lcompile_reject
  invoke(Lparse_statement)
  st(A,R,AST_A)
  cmp K,TOK_CATCH
  ne 3f
  invoke(Llex_next)
  imm(A,SCOPE_BLOCK)
  invoke(Lparse_scope_open)
  parse_node AST_BLOCK,40
  st(A,R,AST_C)
  cmp K,40
  ne 2f
  invoke(Llex_next)
  cmp K,91
  eq 11f
  cmp K,123
  ne 12f
11:
  // Bind a catch pattern before the declarations of the catch block.
  invoke(Lparse_primary)
  imm(B,TOK_LET)
  invoke(Lparse_pattern)
  ld(B,R,AST_C)
  st(A,B,AST_B)
  ld(C,S,PARSE_SCOPE)
  ld(D,C,SCOPE_HOISTED)
  st(D,B,AST_C)
  imm(A,0)
  st(A,C,SCOPE_HOISTED)
  st(A,C,SCOPE_HOISTED_TAIL)
  keep(C,C)
  invoke(Lparse_scope_close)
  // The names of the block are not visible to functions in the pattern.
  imm(A,SCOPE_BLOCK)
  invoke(Lparse_scope_open)
  take(C,D)
  ld(B,C,SCOPE_VARS)
  st(B,A,SCOPE_VARS)
  ld(B,C,SCOPE_DECLS)
  st(B,A,SCOPE_DECLS)
  jump 13f
12:
  cmp K,TOK_NAME
  ne Lcompile_reject
  ld(A,S,TOK_VALUE)
  imm(B,VAR_CATCH)
  invoke(Lparse_declare)
  st(A,R,AST_B)
  invoke(Llex_next)
13:
  parse_expect 41
2:
  cmp K,123
  ne Lcompile_reject
  invoke(Llex_next)
  imm(A,125)
  invoke(Lparse_statements)
  ld(B,R,AST_C)
  st(A,B,AST_A)
  invoke(Lparse_scope_close)
  invoke(Llex_next)
3:
  cmp K,TOK_FINALLY
  ne 4f
  invoke(Llex_next)
  cmp K,123
  ne Lcompile_reject
  invoke(Lparse_statement)
  st(A,R,AST_D)
  jump 5f
4:
  ld(A,R,AST_C)
  jz(A,Lreject_try)
5:
  mov A,R
  leave
Lparse_stmt_with:
  cmp K,TOK_WITH
  ne Lparse_stmt_switch
  ld(A,S,PARSE_FN)
  ld(A,A,FUNC_FLAGS)
  mask(A,FUNC_FLAG_STRICT)
  jnz(A,Lreject_with)
  parse_node AST_WITH,56
  mov R,A
  invoke(Llex_next)
  parse_expect 40
  invoke(Lparse_expression)
  st(A,R,AST_A)
  parse_expect 41
  imm(A,SCOPE_BLOCK)
  invoke(Lparse_scope_open)
  st(A,R,AST_WITH_SCOPE)
  ld(A,S,PARSE_WITH)
  plus(A,1)
  st(A,S,PARSE_WITH)
  imm(A,0)
  invoke(Lparse_single)
  st(A,R,AST_B)
  ld(A,S,PARSE_WITH)
  minus(A,1)
  st(A,S,PARSE_WITH)
  mov A,R
  invoke(Lparse_with_refs)
  invoke(Lparse_scope_close)
  mov A,R
  leave
Lparse_stmt_switch:
  cmp K,TOK_SWITCH
  ne Lparse_stmt_debugger
  parse_node AST_SWITCH,40
  mov R,A
  invoke(Llex_next)
  parse_expect 40
  invoke(Lparse_expression)
  st(A,R,AST_A)
  parse_expect 41
  parse_expect 123
  imm(A,SCOPE_BLOCK)
  invoke(Lparse_scope_open)
  // The last case, the last statement and whether a default was seen.
  imm(A,0)
  keep(A,A)
  keep(A,A)
  ld(B,S,PARSE_FN)
  ld32(a,B,FUNC_SWITCH_DEPTH)
  plus(A,1)
  st32(a,B,FUNC_SWITCH_DEPTH)
2:
  cmp K,125
  eq 6f
  parse_node AST_CASE,40
  ld(B,SP,16)
  jz(B,3f)
  st(A,B,AST_NEXT)
  jump 4f
3:
  st(A,R,AST_B)
4:
  st(A,SP,16)
  cmp K,TOK_DEFAULT
  ne 41f
  ld(B,SP,8)
  jnz(B,Lreject_default_twice)
  imm(B,1)
  st(B,SP,8)
  invoke(Llex_next)
  jump 42f
41:
  parse_expect TOK_CASE
  invoke(Lparse_expression)
  ld(B,SP,16)
  st(A,B,AST_A)
42:
  parse_expect 58
  imm(A,0)
  st(A,SP,0)
5:
  cmp K,125
  eq 2b
  cmp K,TOK_CASE
  eq 2b
  cmp K,TOK_DEFAULT
  eq 2b
  cmp K,TOK_EOF
  eq Lcompile_reject
  imm(A,1)
  invoke(Lparse_single)
  ld(B,SP,0)
  jz(B,51f)
  st(A,B,AST_NEXT)
  jump 52f
51:
  ld(B,SP,16)
  st(A,B,AST_B)
52:
  st(A,SP,0)
  jump 5b
6:
  plus(SP,32)
  ld(B,S,PARSE_FN)
  ld32(a,B,FUNC_SWITCH_DEPTH)
  minus(A,1)
  st32(a,B,FUNC_SWITCH_DEPTH)
  ld(A,S,PARSE_SCOPE)
  ld(B,A,SCOPE_USING)
  jnz(B,Lcompile_reject)
  ld(A,A,SCOPE_HOISTED)
  st(A,R,AST_C)
  invoke(Lparse_scope_close)
  invoke(Llex_next)
  mov A,R
  leave

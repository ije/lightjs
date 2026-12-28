// Parse a whole script.
// In: P = source, J = zeroed arena
// Out: A = script function (FUNC_*)
// Clobbers: B, C, D, E, F, G, H, T, P, K, J
// Preserves: S, R
Lparse_program:
  entry
  parse_alloc FUNC_BYTES
  mov R,A
  st(R,S,PARSE_FN)
  st(R,S,PARSE_FUNCTIONS)
  st(R,S,PARSE_FN_TAIL)
  imm(A,FUNC_FLAG_SCRIPT)
  ld(B,S,MODULE_CURRENT)
  jz(B,1f)
  bits(A,FUNC_FLAG_STRICT)
1:
  st(A,R,FUNC_FLAGS)
  st(P,R,FUNC_START)
  imm(A,SCOPE_SCRIPT)
  invoke(Lparse_scope_open)
  st(A,R,FUNC_SCOPE)
  invoke(Llex_next)
  imm(A,TOK_EOF)
  invoke(Lparse_statements)
  st(A,R,FUNC_BODY)
  st(P,R,FUNC_END)
  invoke(Lparse_annex_vars)
  invoke(Lparse_scope_close)
  invoke(Lparse_cover_end)
  mov A,R
  leave

// An object literal with a = default or a second __proto__ had to become a
// pattern. Report the first one that didn't.
// In: PARSE_COVER = such literals, newest first
// Clobbers: A, B, C, R
// Preserves: D, E, F, G, H, T, P, K, J, S
Lparse_cover_end:
  ld(A,S,PARSE_COVER)
  imm(R,0)
1:
  jz(A,3f)
  ld(B,A,8)
  ld(C,B,AST_C)
  jz(C,2f)
  mov R,B
2:
  ld(A,A,0)
  jump 1b
3:
  jnz(R,4f)
  ret
4:
  ld(C,R,AST_C)
  cmp C,0
  negv 5f
  jump Lreject_proto_twice
5:
  ld(R,R,AST_A)
6:
  ld(C,R,AST_C)
  cmp C,0
  negv Lreject_shorthand
  ld(R,R,AST_NEXT)
  jump 6b

// Statements up to the token A. Returns the list.
// In: A = closing token, K = current token
// Out: A = first statement, K = the closing token
// Clobbers: B, C, D, E, F, G, H, T, P, J
// Preserves: S, R
Lparse_statements:
  entry
  imm(B,0)
  keep(A,B)
  keep(B,B)
  // Only a script or function body has a directive prologue.
  ld(R,S,PARSE_SCOPE)
  ld(R,R,SCOPE_KIND)
2:
  ld(A,SP,16)
  cmp K,A
  eq 4f
  cmp K,TOK_EOF
  eq Lcompile_reject
  invoke(Lparse_site)
  jz(A,20f)
  ld(B,SP,8)
  st(A,SP,8)
  jnz(B,19f)
  mov B,SP
  minus(B,AST_NEXT)
19:
  st(A,B,AST_NEXT)
20:
  jz(R,21f)
  cmp K,TOK_STRING
  ne 21f
  ld(A,S,TOK_START)
  mov B,P
  minus(B,A)
  keep(A,B)
  invoke(Lparse_statement)
  take(C,D)
  ld32(b,A,AST_KIND)
  cmp B,AST_STRING
  ne 22f
  cmp D,12
  ne 23f
  mov R,A
  mov A,C
  plus(A,1)
  addr(B,Lstrict_text)
  imm(C,10)
  system(memcmp)
  mov B,A
  mov A,R
  jnz(B,23f)
  ld(B,S,PARSE_FN)
  ld(C,B,FUNC_DEFAULTS)
  jnz(C,Lreject_strict_directive)
  ld(C,B,FUNC_FLAGS)
  mov D,C
  mask(D,FUNC_FLAG_ESCAPE)
  jnz(D,Lreject_octal_token)
  bits(C,FUNC_FLAG_STRICT)
  st(C,B,FUNC_FLAGS)
  jump 22f
21:
  ld(A,SP,16)
  jnz(A,24f)
  ld(A,S,MODULE_CURRENT)
  jz(A,24f)
  ld(A,S,EVAL_SITE)
  jnz(A,24f)
  cmp K,TOK_IMPORT
  eq 25f
  cmp K,TOK_EXPORT
  ne 24f
25:
  invoke(Lparse_module_item)
  jump 22f
24:
  invoke(Lparse_statement)
22:
  imm(R,0)
23:
  ld(B,SP,8)
  jz(B,3f)
  st(A,B,AST_NEXT)
  st(A,SP,8)
  jump 2b
3:
  st(A,SP,0)
  st(A,SP,8)
  jump 2b
4:
  take(A,B)
  plus(SP,16)
  ld(B,S,PARSE_SCOPE)
  ld(C,B,SCOPE_HOISTED_TAIL)
  jz(C,5f)
  st(A,C,AST_NEXT)
  ld(A,B,SCOPE_HOISTED)
5:
  ld(C,B,SCOPE_USING)
  jz(C,6f)
  keep(A,C)
  parse_node AST_BLOCK,24
  take(B,C)
  st(B,A,AST_A)
  st(A,C,AST_A)
  mov A,C
6:
  leave

#include "parser_lookahead.inc"

// A function declaration is valid as a list item. Sloppy if arms and
// labels in a statement list allow it as an Annex B extension.
// In: K = first token
// Out: A = node, K = next token
// Clobbers: B, C, D, E, F, G, H, T, P, J
// Preserves: S, R
Lparse_statement:
  imm(A,1)
  jump Lparse_statement_as

// In debug code, make a node that marks the next statement or expression.
// Blocks, functions and empty statements need none.
// In: K = its first token
// Out: A = node or 0
// Clobbers: B, C, D, E
// Preserves: F, G, H, T, P, K, S, R
Lparse_site:
  ld(A,S,DEBUG_STATE)
  jz(A,9f)
  imm(A,0)
  cmp K,123
  eq 9f
  cmp K,59
  eq 9f
  cmp K,TOK_FUNCTION
  eq 9f
  entry
  // The debugger finds the names around an object environment like eval.
  ld(E,S,PARSE_WITH)
  jz(E,1f)
  invoke(Lparse_expose)
1:
  parse_node AST_EMPTY,40
  ld32(b,A,AST_POS)
  st(B,A,AST_A)
  imm(B,-1)
  st32(b,A,AST_POS)
  ld(B,S,PARSE_SCOPE)
  st(B,A,AST_B)
  imm(B,0)
  cmp K,TOK_DEBUGGER
  ne 2f
  imm(B,1)
2:
  st(B,A,AST_C)
  leave
9:
  ret

// The same as Lparse_statement_as for a statement outside a list.
Lparse_single:
  entry
  keep(A,A)
  invoke(Lparse_site)
  ld(B,SP,0)
  st(A,SP,0)
  mov A,B
  invoke(Lparse_statement_as)
  take(R,B)
  jz(R,1f)
  st(A,R,AST_NEXT)
  parse_node AST_BLOCK,24
  st(R,A,AST_A)
1:
  leave
Lparse_loop_body:
  imm(B,0)
  jump 1f
Lparse_loop_expression:
  imm(B,1)
1:
  entry
  ld(R,S,PARSE_FN)
  ld32(a,R,FUNC_LOOP_DEPTH)
  plus(A,1)
  st32(a,R,FUNC_LOOP_DEPTH)
  jnz(B,2f)
  imm(A,0)
  invoke(Lparse_single)
  jump 3f
2:
  invoke(Lparse_expression)
3:
  ld32(b,R,FUNC_LOOP_DEPTH)
  minus(B,1)
  st32(b,R,FUNC_LOOP_DEPTH)
  leave
Lparse_statement_as:
  entry
  check_stack 0,Lcompile_deep
  mov R,A
  cmp K,123
  ne Lparse_stmt_declaration
  parse_node AST_BLOCK,24
  mov R,A
  invoke(Llex_next)
  imm(A,SCOPE_BLOCK)
  invoke(Lparse_scope_open)
  imm(A,125)
  invoke(Lparse_statements)
  st(A,R,AST_A)
  invoke(Lparse_scope_close)
  invoke(Llex_next)
  mov A,R
  leave
Lparse_stmt_declaration:
  cmp K,TOK_VAR
  eq 2f
  mov A,R
  invoke(Lparse_let_head)
  cmp K,TOK_LET
  eq 21f
  cmp K,TOK_CONST
  ne Lparse_stmt_using
21:
  cmp R,1
  ne Lreject_lexical
2:
  invoke(Lparse_var)
22:
  mov R,A
  invoke(Lparse_semicolon)
  mov A,R
  leave
Lparse_stmt_using:
  imm(A,0)
  invoke(Lparse_using_head)
  jz(A,Lparse_stmt_class)
  cmp R,1
  ne Lreject_lexical
  jump 22b
Lparse_stmt_class:
  cmp K,64
  eq 11f
  cmp K,TOK_CLASS
  ne Lparse_stmt_async
11:
  cmp R,1
  ne Lcompile_reject
  imm(A,1)
  invoke(Lparse_class_body)
  leave
Lparse_stmt_async:
  invoke(Lparse_async_ahead)
  cmp A,TOK_FUNCTION
  ne Lparse_stmt_function
  cmp R,1
  ne Lreject_async_place
  imm(A,9)
  invoke(Lparse_async_function)
  leave
Lparse_stmt_function:
  cmp K,TOK_FUNCTION
  ne Lparse_stmt_if
  jz(R,Lreject_function_place)
  cmp R,1
  eq 2f
  ld(A,S,PARSE_FN)
  ld(A,A,FUNC_FLAGS)
  mask(A,FUNC_FLAG_STRICT)
  jnz(A,Lreject_function_strict)
  cmp R,2
  ne 2f
  // Annex B treats a declaration in an if arm as a one-item block.
  imm(A,SCOPE_BLOCK)
  invoke(Lparse_scope_open)
2:
  ld(B,S,TOK_START)
  keep(B,B)
  invoke(Llex_next)
  take(B,C)
  cmp K,42
  ne 21f
  cmp R,1
  ne Lreject_generator_place
21:
  imm(A,17)
  invoke(Lparse_function)
  cmp R,2
  ne 3f
  ld(B,S,PARSE_SCOPE)
  ld(C,B,SCOPE_HOISTED)
  st(A,C,AST_NEXT)
  mov R,C
  invoke(Lparse_scope_close)
  parse_node AST_BLOCK,24
  st(R,A,AST_A)
3:
  leave

#include "parser_control.inc"

Lparse_stmt_debugger:
  cmp K,TOK_DEBUGGER
  ne Lparse_stmt_empty
  parse_node AST_EMPTY,16
  mov R,A
  invoke(Llex_next)
  invoke(Lparse_semicolon)
  mov A,R
  leave
Lparse_stmt_empty:
  cmp K,59
  ne Lparse_stmt_expression
  parse_node AST_EMPTY,16
  mov R,A
  invoke(Llex_next)
  mov A,R
  leave
Lparse_stmt_expression:
  // The root expression already has a list link.
  ld(B,S,TOK_START)
  keep(B,R)
  invoke(Lparse_expression)
  take(C,D)
  cmp K,58
  eq 2f
  mov R,A
  ld32(b,A,AST_KIND)
  cmp B,AST_ASSIGN
  ne 11f
  ld(B,A,AST_A)
  cmp B,43
  ne 11f
  ld(B,A,AST_B)
  ld32(c,B,AST_KIND)
  cmp C,AST_IDENT
  ne 11f
  ld32(c,B,AST_POS)
  bits(C,VAR_APPEND)
  ld(D,A,AST_C)
  ld32(d,D,AST_KIND)
  cmp D,AST_STRING
  ne 12f
  bits(C,VAR_STRING)
12:
  st32(c,B,AST_POS)
11:
  invoke(Lparse_semicolon)
  mov A,R
  leave
2:
  // A label is a lone name.
  ld32(b,A,AST_KIND)
  cmp B,AST_IDENT
  ne Lcompile_reject
  ld32(b,A,AST_POS)
  ld(E,S,SOURCE)
  minus(C,E)
  cmp B,C
  ne Lcompile_reject
  ld(B,S,PARSE_SCOPE)
  ld(C,A,AST_C)
  st(C,B,SCOPE_REFS)
  mask(D,1)
  keep(D,A)
  ld(R,A,AST_A)
  parse_node AST_LABEL,40
  ld(B,SP,8)
  ld32(b,B,AST_POS)
  st32(b,A,AST_POS)
  st(R,A,AST_A)
  ld(B,S,PARSE_FN)
  ld(C,B,FUNC_LABELS)
  st(C,A,AST_C)
  st(A,B,FUNC_LABELS)
21:
  jz(C,22f)
  ld(D,C,AST_A)
  cmp D,R
  eq Lreject_label
  ld(C,C,AST_C)
  jump 21b
22:
  mov R,A
  invoke(Llex_next)
  // A loop belongs to all labels in front of it.
  ld(A,S,TOK_START)
  st(A,R,AST_B)
  cmp K,TOK_FOR
  eq 23f
  cmp K,TOK_WHILE
  eq 23f
  cmp K,TOK_DO
  ne 25f
23:
  mov B,R
24:
  imm(C,0)
  minus(C,A)
  st(C,B,AST_B)
  ld32(a,B,AST_POS)
  ld(C,S,SOURCE)
  plus(A,C)
  ld(B,B,AST_C)
  jz(B,25f)
  ld(C,B,AST_B)
  cmp C,A
  eq 24b
25:
  take(A,B)
  jz(A,3f)
  imm(A,3)
3:
  invoke(Lparse_statement_as)
  st(A,R,AST_B)
  ld(B,S,PARSE_FN)
  ld(C,R,AST_C)
  st(C,B,FUNC_LABELS)
  mov A,R
  leave

#include "parser_pattern.inc"

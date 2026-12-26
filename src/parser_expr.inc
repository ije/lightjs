// Parse a comma expression starting at K.
// In: K = first token
// Out: A = node, K = next token
// Clobbers: B, C, D, E, F, G, H, T, P, J
// Preserves: S, R
Lparse_expression:
  entry
  invoke(Lparse_assign)
  cmp K,44
  ne 3f
  mov R,A
  parse_node AST_SEQUENCE,24
  st(R,A,AST_A)
  keep(A,R)
1:
  invoke(Llex_next)
  // Only an arrow head can have a trailing comma or a rest parameter. Stop
  // at the comma, which Lparse_primary_group alone accepts.
  cmp K,41
  eq 10f
  cmp K,TOK_SPREAD
  ne 11f
10:
  ld(P,S,TOK_START)
  imm(K,44)
  take(A,B)
  leave
11:
  invoke(Lparse_assign)
  ld(B,SP,8)
  st(A,B,AST_NEXT)
  st(A,SP,8)
  cmp K,44
  eq 1b
  take(A,B)
3:
  leave

// A checked expression statement starts with a name. Only that name
// can be an assignment target, and postfix updates were ruled out.
// In: K = first name of a preparsed statement
// Out: A = expression node, K = next token
// Clobbers: B, C, D, E, F, G, H, T, P, J
// Preserves: S, R
Lparse_lazy_expression:
  entry
  invoke(Lparse_call)
  cmp K,61
  eq Lparse_assign_tail
  cmp K,TOK_ASSIGN_OP
  eq Lparse_assign_tail
  imm(B,0)
  keep(B,B)
  jump Lparse_binary_next

// In: K = first token
// Out: A = AssignmentExpression node, K = next token
// Clobbers: B, C, D, E, F, G, H, T, P, J
// Preserves: S, R
Lparse_assign:
  ld(A,S,ANALYSIS)
  jnz(A,Lparse_assign_analyzed)
Lparse_assign_body:
  entry
  check_stack 0,Lcompile_deep
  cmp K,TOK_YIELD
  ne 10f
  ld(A,S,PARSE_FN)
  ld(A,A,FUNC_FLAGS)
  mov B,A
  mask(B,FUNC_FLAG_PARAMETERS)
  jnz(B,Lreject_yield_parameter)
  mov B,A
  mask(B,FUNC_FLAG_GENERATOR)
  jz(B,Lcompile_reject)
  parse_node AST_YIELD,32
  mov R,A
  invoke(Llex_next)
  ld(A,S,TOK_NL)
  jnz(A,13f)
  cmp K,42
  ne 11f
  imm(A,1)
  st(A,R,AST_B)
  invoke(Llex_next)
  jump 12f
11:
  cmp K,59
  eq 13f
  cmp K,125
  eq 13f
  cmp K,41
  eq 13f
  cmp K,93
  eq 13f
  cmp K,44
  eq 13f
  cmp K,58
  eq 13f
12:
  invoke(Lparse_assign)
  st(A,R,AST_A)
13:
  mov A,R
  leave
10:
  ld(R,S,TOK_START)
  // <T>(x) => x or JSX
  cmp K,60
  ne 99f
  invoke(Ljsx_ahead)
  jz(A,15f)
  jump 101f
99:
  invoke(Lparse_async_ahead)
  cmp A,60
  ne 100f
  invoke(Lparse_async_generic)
  jnz(A,14f)
100:
  cmp A,TOK_NAME
  ne 101f
  ld(B,S,PARSE_NO_IN)
  mask(B,NO_IN_FOR)
  jz(B,14f)
  // In a for head, distinguish async of => ... from async of <iterable>.
  mov B,R
  imm(A,1)
  invoke(Lparse_peek_at)
  cmp A,TOK_ARROW
  eq 14f
101:
  // The head of an outer arrow is parsed twice. Go straight to the arrows
  // that the first pass found in it, or nested heads take exponential time.
  ld(B,S,PARSE_ARROWS)
  jz(B,103f)
  ld(C,S,SOURCE)
  minus(B,C)
  plus(B,R)
  byte(b,B,0)
  jnz(B,107f)
103:
  ld(B,S,PARSE_SCOPE)
  ld(B,B,SCOPE_REFS)
  ld(C,S,PARSE_FN_TAIL)
  keep(B,C)
  invoke(Lparse_conditional)
  take(B,C)
  cmp K,TOK_ARROW
  ne 3f
  // Reparse the head without its provisional references or functions.
  ld(A,S,TOK_NL)
  jnz(A,Lcompile_reject)
  ld(A,S,PARSE_SCOPE)
  st(B,A,SCOPE_REFS)
  st(C,S,PARSE_FN_TAIL)
  imm(A,0)
  st(A,C,FUNC_NEXT)
  invoke(Lparse_arrow_found)
  mov P,R
  invoke(Llex_next)
  invoke(Lparse_async_ahead)
107:
  cmp A,40
  ne 15f
14:
  invoke(Llex_next)
  mov B,R
  imm(A,10)
  invoke(Lparse_function)
  jump 16f
15:
  mov B,R
  imm(A,2)
  invoke(Lparse_function)
16:
  cmp K,61
  eq Lreject_arrow
  cmp K,TOK_ASSIGN_OP
  eq Lreject_arrow
  leave
3:
Lparse_assign_tail:
  imm(R,0)
  cmp K,61
  eq 1f
  cmp K,TOK_ASSIGN_OP
  ne 9f
  ld(R,S,TOK_VALUE)
1:
  ld32(b,A,AST_KIND)
  cmp B,AST_IDENT
#ifdef __aarch64__
  ne 10f
  jnz(R,2f)
  ld(C,A,AST_D)
  bits(C,2)
  st(C,A,AST_D)
  jump 2f
10:
#else
  eq 2f
#endif
  cmp B,AST_MEMBER
  eq 2f
  cmp B,AST_INDEX
  eq 2f
  cmp B,AST_SUPER_GET
  eq 2f
  cmp B,AST_CHAIN
  eq Lreject_assign
  cmp B,AST_CALL
  ne 12f
  mov C,R
  minus(C,TOK_OR)
  cmp C,TOK_NULLISH-TOK_OR
  ls Lreject_assign
  invoke(Lparse_call_target_check)
  jump 2f
12:
  jnz(R,Lreject_assign)
  cmp B,AST_ARRAY
  eq 11f
  cmp B,AST_OBJECT
  ne Lreject_assign
11:
  imm(B,-1)
  invoke(Lparse_pattern)
2:
  keep(A,R)
  parse_node AST_ASSIGN,40
  take(B,C)
  st(B,A,AST_B)
  st(C,A,AST_A)
  mov R,A
  invoke(Llex_next)
  invoke(Lparse_assign)
  st(A,R,AST_C)
  mov A,R
9:
  cmp K,TOK_ARROW
  eq Lreject_arrow
  leave

// Record that an arrow starts at R. The first one reserves the map.
// In: R = start of the arrow in the source
// Clobbers: A, B, C, D, E, F, G, H, T, J
// Preserves: P, K, S, R
Lparse_arrow_found:
  entry
  ld(A,S,PARSE_ARROWS)
  jnz(A,1f)
  // The text behind a lazy function is not part of it.
  ld(B,S,EVAL_SITE)
  jz(B,11f)
  ld(C,B,-16)
  ld(A,B,-24)
  cmp C,-5
  eq 12f
11:
  ld(A,S,SOURCE)
  system(strlen)
12:
  mov B,J
  plus(J,A)
  plus(J,8)
  mask(J,-8)
  ld(A,S,ARENA_END)
  cmp J,A
  hs Lcompile_limit
  mov A,B
  st(A,S,PARSE_ARROWS)
1:
  ld(B,S,SOURCE)
  minus(A,B)
  plus(A,R)
  imm(B,1)
  put(b,A,0)
  leave

// Parse with the in operator allowed again.
Lparse_expression_in:
  addr(A,Lparse_expression)
  jump 1f
Lparse_assign_in:
  // A delimiter after a name or literal ends the whole list item.
  mov B,K
  minus(B,TOK_NAME)
  cmp B,TOK_STRING-TOK_NAME
  hi 2f
  ld(B,S,ANALYSIS)
  jnz(B,2f)
  byte(b,P,0)
  cmp B,41
  eq Lparse_primary
  cmp B,44
  eq Lparse_primary
  cmp B,93
  eq Lparse_primary
  cmp B,125
  eq Lparse_primary
2:
  addr(A,Lparse_assign)
1:
  entry
  ld(B,S,PARSE_NO_IN)
  keep(B,B)
  imm(B,0)
  st(B,S,PARSE_NO_IN)
  indirect(A)
  take(C,D)
  st(C,S,PARSE_NO_IN)
  leave

Lparse_conditional:
  entry
  imm(A,0)
  invoke(Lparse_binary)
  cmp K,63
  ne 9f
  mov R,A
  parse_node AST_COND,40
  st(R,A,AST_A)
  mov R,A
  invoke(Llex_next)
  // An optional parameter of an arrow head: x?: T, x?, or x?)
  cmp K,58
  eq 8f
  cmp K,44
  eq 8f
  cmp K,41
  eq 8f
  ld(B,S,PARSE_NO_IN)
  keep(B,B)
  imm(B,NO_IN_COLON)
  st(B,S,PARSE_NO_IN)
  invoke(Lparse_assign)
  take(B,C)
  st(B,S,PARSE_NO_IN)
  st(A,R,AST_B)
  parse_expect 58
  invoke(Lparse_assign)
  st(A,R,AST_C)
  mov A,R
9:
  leave
8:
  // Return at the ? for Lparse_arrow_head. No other caller accepts it.
  ld(P,S,TOK_START)
  imm(K,63)
  ld(A,R,AST_A)
  leave

// Operators that bind tighter than A.
Lparse_binary:
  entry
  keep(A,A)
  cmp K,TOK_PRIVATE
  ne 11f
  cmp A,7
  hs Lcompile_reject
  ld(A,S,PARSE_NO_IN)
  mask(A,NO_IN_FOR)
  jnz(A,Lcompile_reject)
  invoke(Lparse_ident)
  mov R,A
  invoke(Llex_next)
  cmp K,TOK_IN
  ne Lreject_private_node
  mov A,R
  jump Lparse_binary_next
11:
  mov B,K
  minus(B,TOK_NAME)
  cmp B,TOK_STRING-TOK_NAME
  hi 12f
  check_stack 0,Lcompile_deep
  invoke(Lparse_postfix)
  jump Lparse_binary_next
12:
  invoke(Lparse_unary)
Lparse_binary_next:
  // B = precedence, C = operator of K.
  imm(B,0)
  mov C,K
  cmp K,256
  hs 2f
  addr(B,Llex_precedence)
  plus(B,K)
  byte(b,B,0)
  jump 3f
2:
  cmp K,TOK_INSTANCEOF
  ne 21f
  imm(B,7)
  imm(C,InstanceOf)
  jump 3f
21:
  cmp K,TOK_IN
  ne 3f
  ld(D,S,PARSE_NO_IN)
  mask(D,NO_IN_FOR)
  jnz(D,3f)
  imm(B,7)
  imm(C,InOp)
3:
  ld(D,SP,0)
  cmp B,D
  ls Lparse_binary_done
  mov R,A
  keep(B,C)
  imm(A,AST_BINARY)
  cmp B,2
  hi 4f
  imm(A,AST_LOGICAL)
4:
  imm(B,40)
  invoke(Lparse_new_node)
  take(B,C)
  st(C,A,AST_A)
  st(R,A,AST_B)
  mov R,A
  keep(B,B)
  invoke(Llex_next)
  take(A,B)
  // ** groups to the right.
  cmp A,11
  ne 5f
  minus(A,1)
5:
  invoke(Lparse_binary)
  st(A,R,AST_C)
  // Nullish and boolean operators need parentheses when mixed.
  ld32(b,R,AST_KIND)
  cmp B,AST_LOGICAL
  ne 51f
  ld(B,R,AST_A)
  ld(C,R,AST_B)
52:
  ld32(d,C,AST_KIND)
  cmp D,AST_LOGICAL
  ne 53f
  ld32(d,C,AST_POS)
  shrq(D,31)
  jnz(D,53f)
  ld(D,C,AST_A)
  cmp D,B
  eq 53f
  cmp D,TOK_NULLISH
  eq Lreject_nullish
  cmp B,TOK_NULLISH
  eq Lreject_nullish
53:
  cmp C,A
  eq 8f
  mov C,A
  jump 52b
51:
  // Keep a chain of literal additions flat. The generator copies each
  // part once, even for a long left-associated expression.
  ld(B,R,AST_A)
  cmp B,43
  ne 8f
  ld(B,R,AST_B)
  mov C,B
  ld32(d,B,AST_KIND)
  cmp D,AST_STRING
  eq 6f
  cmp D,AST_CONCAT
  ne 8f
  ld(C,B,AST_B)
  ld(B,B,AST_A)
6:
  mov D,A
  ld32(e,A,AST_KIND)
  cmp E,AST_STRING
  eq 7f
  cmp E,AST_CONCAT
  ne 8f
  ld(D,A,AST_B)
  ld(A,A,AST_A)
7:
  st(A,C,AST_NEXT)
  st(B,R,AST_A)
  st(D,R,AST_B)
  imm(A,AST_CONCAT)
  st32(a,R,AST_KIND)
8:
  mov A,R
  jump Lparse_binary_next
Lparse_binary_done:
  cmp K,TOK_NAME
  eq Lparse_binary_as
Lparse_binary_end:
  plus(SP,16)
  leave
Lparse_binary_as:
  // x as T and x as const bind like a comparison.
  ld(D,SP,0)
  cmp D,7
  hs Lparse_binary_end
  ld(D,S,TOK_NL)
  jnz(D,Lparse_binary_end)
  mov R,A
  parse_word Las_word
  eq 3f
  typescript 4f
  parse_word Lts_satisfies_word
  eq 3f
4:
  mov A,R
  jump Lparse_binary_end
3:
  ld(A,S,TOK_START)
  keep(A,R)
  invoke(Llex_next)
  cmp K,TOK_CONST
  ne 1f
  invoke(Llex_next)
  jump 2f
1:
  invoke(Lparse_type)
2:
  take(C,R)
  imm(D,ERASED_AS)
  invoke(Lanalysis_erase)
  // The result is no assignment target or operand of a tighter operator.
  cmp K,61
  eq Lcompile_reject
  cmp K,TOK_ASSIGN_OP
  eq Lcompile_reject
  mov A,R
  cmp K,256
  hs Lparse_binary_next
  addr(B,Llex_precedence)
  plus(B,K)
  byte(b,B,0)
  cmp B,7
  ls Lparse_binary_next
  // TypeScript has (x as T) + 1 without parentheses.
  typescript Lcompile_reject
  jump Lparse_binary_next

Lparse_await_flags:
  ld(B,S,PARSE_FN)
  ld(A,B,FUNC_FLAGS)
  mov C,A
  mask(C,FUNC_FLAG_SCRIPT)
  jz(C,1f)
  ld(C,S,MODULE_CURRENT)
  jz(C,1f)
  ld(D,S,EVAL_SITE)
  jnz(D,1f)
  bits(A,FUNC_FLAG_ASYNC)
  st(A,B,FUNC_FLAGS)
  imm(D,1)
  st(D,C,MODREC_ASYNC)
1:
  ret

// In: K = first token
// Out: A = node, K = next token
// Clobbers: B, C, D, E, F, G, H, T, P, J
// Preserves: S, R
Lparse_unary:
  entry
  check_stack 0,Lcompile_deep
  cmp K,TOK_AWAIT
  ne 10f
  invoke(Lparse_await_flags)
  mask(A,FUNC_FLAG_ASYNC+FUNC_FLAG_PARAMETERS)
  imm(B,FUNC_FLAG_ASYNC)
  cmp A,B
  ne Lreject_await_outside
  parse_node AST_AWAIT,24
  mov R,A
  invoke(Llex_next)
  invoke(Lparse_unary)
  cmp K,TOK_POW
  eq Lreject_unary_power
  st(A,R,AST_A)
  mov A,R
  leave
10:
  cmp K,60
  eq Lts_assertion
Lparse_unary_operator:
  imm(B,0)
  cmp K,33
  eq 1f
  cmp K,45
  eq 1f
  cmp K,43
  eq 1f
  cmp K,126
  eq 1f
  imm(B,Typeof)
  cmp K,TOK_TYPEOF
  eq 1f
  imm(B,Void)
  cmp K,TOK_VOID
  eq 1f
  imm(B,Delete)
  cmp K,TOK_DELETE
  eq 1f
  imm(R,1)
  cmp K,TOK_INC
  eq 2f
  imm(R,-1)
  cmp K,TOK_DEC
  eq 2f
  invoke(Lparse_postfix)
  leave
1:
  jnz(B,3f)
  mov B,K
3:
  mov R,B
  parse_node AST_UNARY,32
  st(R,A,AST_A)
  mov R,A
  invoke(Llex_next)
  invoke(Lparse_unary)
  // Only an update expression or a parenthesized unary can precede **.
  cmp K,TOK_POW
  eq Lreject_unary_power
  st(A,R,AST_B)
  mov A,R
  leave
2:
  parse_node AST_UPDATE,40
  st(R,A,AST_A)
  imm(B,1)
  st(B,A,AST_C)
  mov R,A
  invoke(Llex_next)
  invoke(Lparse_unary)
  st(A,R,AST_B)
  invoke(Lparse_target)
  mov A,R
  leave

// A must be a variable or a property.
Lparse_target:
  ld32(b,A,AST_KIND)
  cmp B,AST_IDENT
  eq 1f
  cmp B,AST_MEMBER
  eq 1f
  cmp B,AST_SUPER_GET
  eq 1f
  cmp B,AST_CALL
  eq Lparse_call_target_check
  cmp B,AST_INDEX
  ne Lreject_target
1:
  ret
Lparse_call_target_check:
  ld(C,A,AST_B)
  jz(C,1f)
  ld32(c,C,AST_KIND)
  cmp C,AST_TEMPLATE
  eq Lreject_target
1:
  ld(C,S,PARSE_FN)
  ld(C,C,FUNC_FLAGS)
  mask(C,FUNC_FLAG_STRICT)
  jnz(C,Lreject_target)
  ret

Lparse_postfix:
  entry
  invoke(Lparse_call)
  imm(R,1)
  cmp K,TOK_INC
  eq 1f
  imm(R,-1)
  cmp K,TOK_DEC
  ne 9f
1:
  ld(B,S,TOK_NL)
  jnz(B,9f)
  invoke(Lparse_target)
  keep(A,R)
  parse_node AST_UPDATE,40
  take(B,C)
  st(B,A,AST_B)
  st(C,A,AST_A)
  mov R,A
  invoke(Llex_next)
  mov A,R
9:
  leave

#include "parser_call.inc"

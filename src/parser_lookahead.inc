// Lookahead that separates declarations from expressions.

// A = 1 for a for head. Return a declaration or restore the contextual
// words and leave A = 0. Neither word permits a following line break.
Lparse_using_head:
  cmp K,TOK_NAME
  eq 1f
  cmp K,TOK_AWAIT
  ne Lparse_using_absent
1:
  ld(B,S,TOK_START)
  mov C,P
  minus(C,B)
  cmp C,5
  ne Lparse_using_absent
  entry
  mov R,A
  keep(P,K)
  ld(C,S,TOK_PREV_END)
  keep(B,C)
  ld(B,S,TOK_VALUE)
  ld(C,S,TOK_NL)
  keep(B,C)
  cmp K,TOK_AWAIT
  ne 2f
  invoke(Llex_next)
  ld(B,S,TOK_NL)
  jnz(B,Lparse_using_restore)
  cmp K,TOK_NAME
  ne Lparse_using_restore
  plus(R,2)
2:
  addr(A,Lusing_word)
  ld(B,S,TOK_START)
  invoke(Lmodule_spelling)
  ne Lparse_using_restore
  keep(P,P)
  invoke(Llex_next)
  ld(B,S,TOK_NL)
  jnz(B,Lparse_using_drop_head)
  cmp K,TOK_NAME
  ne Lparse_using_drop_head
  cmp R,1
  ne 3f
  // In for (using of expr), using is the assignment target.
  ld(B,S,TOK_START)
  mov C,P
  minus(C,B)
  cmp C,2
  ne 3f
  ld16(b,B,0)
  imm(C,0x666f)
  cmp B,C
  ne 3f
  invoke(Llex_next)
  cmp K,61
  ne Lparse_using_drop_head
3:
  ld(P,SP,0)
  plus(SP,64)
  cmp R,2
  lo 31f
  invoke(Lparse_await_flags)
  mask(A,FUNC_FLAG_ASYNC)
  jz(A,Lcompile_reject)
31:
  mov A,R
  mask(A,1)
  jz(A,32f)
  imm(A,SCOPE_BLOCK)
  invoke(Lparse_scope_open)
  jump 4f
32:
  ld(A,S,PARSE_SCOPE)
  ld(A,A,SCOPE_KIND)
  cmp A,SCOPE_SCRIPT
  lo 4f
  ld(A,S,MODULE_CURRENT)
  jz(A,Lparse_using_outside)
  ld(A,S,EVAL_SITE)
  jnz(A,Lparse_using_outside)
4:
  imm(K,TOK_CONST)
  invoke(Lparse_var)
  cmp K,TOK_IN
  eq Lcompile_reject
  shrq(R,1)
  st(R,A,AST_C)
  mov R,A
  ld(B,S,PARSE_SCOPE)
  ld(A,B,SCOPE_USING)
  jnz(A,5f)
  parse_node AST_RESOURCES,AST_RESOURCES_SIZE
  ld(B,S,PARSE_SCOPE)
  st(A,B,SCOPE_USING)
5:
  st(A,R,AST_D)
  ld(B,R,AST_C)
  shlq(B,RESOURCES_AWAIT_SHIFT)
  ld(C,A,AST_D)
  bits(B,C)
  ld(C,R,AST_A)
  jnz(C,6f)
  plus(B,1)
  st(B,A,AST_D)
  ld(D,R,AST_B)
  jz(D,Lreject_using_start)
  ld32(e,D,AST_KIND)
  cmp E,AST_IDENT
  ne Lreject_using_start
  st(R,A,AST_C)
  mov A,R
  leave
6:
  ld(D,C,AST_B)
  ld32(e,D,AST_KIND)
  cmp E,AST_IDENT
  ne Lreject_using_start
  imm(E,AST_USING_BIND)
  st32(e,C,AST_KIND)
  st(R,C,AST_A)
  plus(B,1)
  ld(C,C,AST_NEXT)
  jnz(C,6b)
  st(B,A,AST_D)
  mov A,R
  leave
Lparse_using_outside:
  invoke(Llex_next)
  jump Lcompile_reject
Lparse_using_drop_head:
  plus(SP,16)
Lparse_using_restore:
  take(B,C)
  st(B,S,TOK_VALUE)
  st(C,S,TOK_NL)
  take(B,C)
  st(B,S,TOK_START)
  st(C,S,TOK_PREV_END)
  take(P,K)
  imm(A,0)
  leave
Lparse_using_absent:
  imm(A,0)
  ret

// The token after an unescaped async on the same line, or zero. Keep
// async as an ordinary name unless the next token starts an async head.
Lparse_async_ahead:
  imm(A,0)
  cmp K,TOK_NAME
  ne 9f
  ld(B,S,TOK_START)
  mov C,P
  minus(C,B)
  cmp C,5
  ne 9f
  addr(C,Literation_async)
  ld32(c,C,0)
  ld32(d,B,0)
  cmp C,D
  ne 9f
  byte(c,B,4)
  cmp C,99
  ne 9f
  entry
  invoke(Lparse_peek)
  jz(D,8f)
  imm(A,0)
8:
  leave
9:
  ret

// At the start of a statement or for head, an unescaped let followed
// by a binding starts a lexical declaration. A selects statement lists.
Lparse_let_head:
  cmp K,TOK_NAME
  ne 9f
  ld(B,S,TOK_VALUE)
  ld32(b,B,NAME_TOKEN)
  cmp B,TOK_LET
  ne 9f
  ld(B,S,TOK_START)
  mov C,P
  minus(C,B)
  cmp C,3
  ne 9f
  entry
  mov R,A
  invoke(Lparse_peek)
  cmp A,91
  ne 1f
  cmp R,1
  ne Lreject_lexical
  jump 2f
1:
  cmp R,1
  eq 11f
  jnz(D,3f)
  cmp A,TOK_NAME
  eq Lreject_lexical
  cmp A,123
  eq Lreject_lexical
  jump 3f
11:
  cmp A,TOK_YIELD
  eq Lcompile_reject
  cmp A,TOK_AWAIT
  eq Lcompile_reject
  cmp A,123
  eq 2f
  cmp A,TOK_NAME
  ne 3f
2:
  imm(K,TOK_LET)
3:
  leave
9:
  ret

// B = token start. Return the next token in A and its line break in D.
Lparse_peek:
  imm(A,0)
Lparse_peek_at:
  entry
  mov R,A
  keep(P,K)
  ld(C,S,TOK_PREV_END)
  keep(B,C)
  ld(B,S,TOK_VALUE)
  ld(C,S,TOK_NL)
  keep(B,C)
  jz(R,1f)
  invoke(Llex_next)
1:
  invoke(Llex_next)
  ld(D,S,TOK_NL)
  mov A,K
  take(B,C)
  st(B,S,TOK_VALUE)
  st(C,S,TOK_NL)
  take(B,C)
  st(B,S,TOK_START)
  st(C,S,TOK_PREV_END)
  take(P,K)
  leave

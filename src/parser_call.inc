// Calls, member access, new, tagged templates and with references.

Lparse_spread_item:
  entry
  parse_node AST_SPREAD,24
  mov R,A
  invoke(Llex_next)
  invoke(Lparse_assign_in)
  st(A,R,AST_A)
  mov A,R
  leave

// Arguments after the opening parenthesis. Returns the list in A and the
// count in B, or -1 for a list with spread.
Lparse_arguments:
  entry
  imm(R,0)
  imm(A,0)
  keep(A,A)
  cmp K,41
  eq 3f
1:
  cmp K,TOK_SPREAD
  ne 11f
  invoke(Lparse_spread_item)
  imm(R,-1)
  jump 12f
11:
  invoke(Lparse_assign_in)
  cmp R,0
  negv 12f
  plus(R,1)
12:
  ld(B,SP,8)
  jz(B,2f)
  st(A,B,AST_NEXT)
  st(A,SP,8)
  jump 4f
2:
  st(A,SP,0)
  st(A,SP,8)
4:
  cmp K,44
  ne 3f
  invoke(Llex_next)
  cmp K,41
  ne 1b
3:
  cmp K,41
  ne 5f
  invoke(Llex_next)
  cmp K,58
  ne 6f
  invoke(Lparse_arrow_type)
  jump 6f
5:
  // async (x: T) => x
  cmp K,63
  eq 51f
  cmp K,58
  ne Lreject_arguments
51:
  invoke(Lparse_arrow_head)
6:
  take(A,B)
  mov B,R
  leave

// Member accesses and calls.
Lparse_call:
  entry
  cmp K,TOK_NEW
  ne 1f
  invoke(Lparse_new)
  jump 2f
1:
  // Share the name reference, never the value loaded at a call site.
  cmp K,TOK_NAME
  ne 11f
  byte(b,P,0)
  cmp B,40
  ne 11f
  ld(B,S,PARSE_SCOPE)
  ld(R,B,SCOPE_CALLEE)
  jz(R,12f)
  // Reparsing an arrow head can discard provisional references.
  ld(C,B,SCOPE_REFS)
  cmp C,R
  ne 12f
  ld(C,R,AST_A)
  ld(D,S,TOK_VALUE)
  cmp C,D
  eq 13f
12:
  invoke(Lparse_ident)
  mov R,A
  ld(B,S,PARSE_SCOPE)
  st(R,B,SCOPE_CALLEE)
13:
  invoke(Llex_next)
  imm(A,0)
  keep(A,A)
  jump 51f
11:
  invoke(Lparse_primary)
2:
  mov R,A
  imm(A,0)
  keep(A,A)
3:
  cmp K,TOK_OPTIONAL
  ne 31f
  ld(A,SP,0)
  jnz(A,32f)
  parse_node AST_CHAIN,32
  st(A,SP,0)
32:
  parse_node AST_OPTIONAL,32
  st(R,A,AST_A)
  ld(B,SP,0)
  st(B,A,AST_B)
  mov R,A
  invoke(Llex_next)
  cmp K,60
  eq Lts_optional
Lparse_optional_call:
  cmp K,40
  eq 51f
  cmp K,91
  eq 4f
  invoke(Lparse_optional_name)
  jump 3b
31:
  cmp K,46
  ne 4f
  invoke(Lparse_member_name)
  jump 3b
4:
  cmp K,91
  ne 5f
  invoke(Lparse_member_index)
  jump 3b
5:
  cmp K,96
  ne 51f
  ld(A,SP,0)
  jnz(A,Lreject_optional_template)
  invoke(Lparse_tagged)
  jump 3b
51:
  cmp K,40
  ne 8f
#ifdef __aarch64__
  ld32(b,R,AST_KIND)
  cmp B,AST_IDENT
  ne 52f
  ld(C,R,AST_D)
  bits(C,2)
  st(C,R,AST_D)
52:
#endif
  invoke(Lparse_call_node)
  mov R,A
  jump 3b
8:
  cmp K,33
  eq 81f
  cmp K,58
  eq 81f
  cmp K,60
  eq 81f
  cmp K,TOK_SHL
  ne 9f
81:
  invoke(Lparse_erased_suffix)
  jnz(A,3b)
9:
  take(A,B)
  jz(A,91f)
  st(R,A,AST_A)
  leave
91:
  mov A,R
  leave

Lparse_call_node:
  entry
  parse_node AST_CALL,48
  st(R,A,AST_A)
  // The place of a call is the last name before it.
  ld32(b,R,AST_KIND)
  cmp B,AST_MEMBER
  eq 11f
  cmp B,AST_IDENT
  ne 12f
11:
  ld32(c,R,AST_POS)
  st32(c,A,AST_POS)
12:
  // A function that is called where it is written needs its code now.
  mov C,R
  ld32(b,R,AST_KIND)
  cmp B,AST_MEMBER
  ne 1f
  ld(C,R,AST_A)
1:
  ld32(d,C,AST_KIND)
  cmp D,AST_FUNCTION
  ne 2f
  ld(C,C,AST_A)
  imm(D,LAZY_NEVER)
  st(D,C,FUNC_LAZY)
2:
  // A direct eval needs the scope at run time.
  mov R,A
  cmp B,AST_IDENT
  ne 6f
  ld(B,A,AST_A)
  ld(B,B,AST_A)
  ld(C,S,EVAL_NAME)
  cmp B,C
  ne 6f
  ld(B,S,PARSE_SCOPE)
  st(B,R,AST_D)
  invoke(Lparse_direct_eval)
6:
  invoke(Llex_next)
  invoke(Lparse_arguments)
  st(A,R,AST_B)
  st(B,R,AST_C)
  mov A,R
  leave

// R = object. K is the dot. Leaves the member node in R.
Lparse_member_name:
  entry
  invoke(Llex_next)
  jump 11f
Lparse_optional_name:
  entry
11:
  cmp K,TOK_PRIVATE
  ne 12f
  parse_node AST_INDEX,32
  ld(B,SP,0)
  st(B,A,AST_A)
  st(A,SP,0)
  invoke(Lparse_ident)
  ld(B,SP,0)
  st(A,B,AST_B)
  invoke(Llex_next)
  leave
12:
  cmp K,TOK_NAME
  eq 1f
  cmp K,TOK_KEYWORD
  lo Lreject_optional_token
1:
  parse_node AST_MEMBER,32
  ld(B,SP,0)
  st(B,A,AST_A)
  ld(B,S,TOK_VALUE)
  ld(C,S,ARGS_NAME)
  cmp B,C
  eq 11f
  ld32(c,B,NAME_LENGTH)
  cmp C,6
  ne 2f
  keep(A,B)
  ld(A,B,NAME_KEY)
  addr(B,Lcaller_key)
  system(strcmp)
  mov C,A
  take(A,B)
  jnz(C,2f)
11:
  // f.arguments and f.caller both consult the active arguments object.
  ld(C,S,PARSE_FUNCTIONS)
  ld(D,C,FUNC_FLAGS)
  bits(D,FUNC_FLAG_REFLECT)
  st(D,C,FUNC_FLAGS)
  ld(C,S,PARSE_FN)
  invoke(Lparse_uses_arguments)
2:
  ld(B,B,NAME_KEY)
  st(B,A,AST_B)
  st(A,SP,0)
  invoke(Llex_next)
  leave
Lparse_member_index:
  entry
  parse_node AST_INDEX,32
  ld(B,SP,0)
  st(B,A,AST_A)
  st(A,SP,0)
  invoke(Llex_next)
  invoke(Lparse_expression_in)
  ld(B,SP,0)
  st(A,B,AST_B)
  parse_expect 93
  leave

Lparse_new:
  entry
  check_stack 0,Lcompile_deep
  parse_node AST_NEW,40
  mov R,A
  invoke(Llex_next)
  cmp K,46
  ne 3f
  invoke(Llex_next)
  cmp K,TOK_NAME
  ne Lcompile_reject
  ld(A,S,TOK_START)
  mov C,P
  minus(C,A)
  cmp C,6
  ne Lcompile_reject
  addr(B,Ltarget_word)
  system(memcmp)
  jnz(A,Lcompile_reject)
  ld(A,S,PARSE_FN)
1:
  ld(B,A,FUNC_FLAGS)
  mov C,B
  imm(D,FUNC_FLAG_SCRIPT+FUNC_FLAG_TARGET)
  mask(C,D)
  cmp C,FUNC_FLAG_SCRIPT
  eq Lreject_new_target
  mov C,B
  mask(C,FUNC_FLAG_ARROW)
  jz(C,2f)
  ld(A,A,FUNC_PARENT)
  jump 1b
2:
  bits(B,FUNC_FLAG_TARGET)
  st(B,A,FUNC_FLAGS)
  invoke(Lparse_use_this)
  imm(B,AST_NEW_TARGET)
  st32(b,R,AST_KIND)
  invoke(Llex_next)
  mov A,R
  leave
3:
  keep(R,R)
  cmp K,TOK_NEW
  ne 1f
  invoke(Lparse_new)
  jump 2f
1:
  cmp K,TOK_SUPER
  ne 11f
  invoke(Lparse_primary)
  ld32(b,A,AST_KIND)
  cmp B,AST_SUPER_CALL
  eq Lreject_super
  jump 2f
11:
  cmp K,TOK_IMPORT
  ne 12f
  invoke(Lparse_primary)
  ld(B,A,AST_A)
  jnz(B,Lreject_new_import)
  jump 2f
12:
  invoke(Lparse_primary)
2:
  mov R,A
3:
  cmp K,46
  ne 4f
  invoke(Lparse_member_name)
  jump 3b
4:
  cmp K,91
  ne 5f
  invoke(Lparse_member_index)
  jump 3b
5:
  cmp K,96
  ne 51f
  invoke(Lparse_tagged)
  jump 3b
51:
  invoke(Lparse_erased_suffix)
  jnz(A,3b)
  mov A,R
  take(R,B)
  st(A,R,AST_A)
  cmp K,TOK_OPTIONAL
  eq Lreject_optional_new
  cmp K,40
  ne 6f
  invoke(Llex_next)
  invoke(Lparse_arguments)
  st(A,R,AST_B)
  st(B,R,AST_C)
6:
  mov A,R
  leave

// A tagged site is a method or function call. Only its first argument
// is shared across evaluations. Substitutions keep their original types.
Lparse_tagged:
  entry
  // Functions of other evals with the same source need other site objects.
  ld(C,S,PARSE_FN)
  imm(D,0)
  invoke(Lparse_never_lazy)
  parse_node AST_CALL,48
  st(R,A,AST_A)
  mov R,A
  parse_node AST_TEMPLATE,24
  st(A,R,AST_B)
  keep(A,A)
  imm(C,91)
  invoke(Lunary)
  invoke(Lgen_keep)
  ld(B,R,AST_B)
  st(A,B,AST_A)
  keep(A,A)
  imm(C,91)
  invoke(Lunary)
  keep(A,A)
1:
  keep(P,P)
  invoke(Ltemplate_tail)
  take(B,C)
  invoke(Ltemplate_raw)
  ld(B,SP,0)
  imm(C,91)
  invoke(Lbinary)
  ld(A,S,TOK_VALUE)
  ld(B,SP,16)
  imm(C,91)
  invoke(Lbinary)
  ld(B,R,AST_C)
  plus(B,1)
  st(B,R,AST_C)
  cmp K,Template
  ne 2f
  invoke(Llex_next)
  invoke(Lparse_expression_in)
  cmp K,125
  ne Lreject_template_close
  ld(B,SP,32)
  st(A,B,AST_NEXT)
  st(A,SP,32)
  jump 1b
2:
  take(A,B)
  take(B,C)
  invoke(Ltemplate_pair)
  plus(SP,16)
  st(R,SP,0)
  invoke(Llex_next)
  leave

// Append a cooked span or a string-converted substitution to R.
Lparse_template_add:
  entry
  keep(A,A)
  parse_node AST_BINARY,40
  take(B,C)
  st(R,A,AST_B)
  st(B,A,AST_C)
  imm(B,43)
  st(B,A,AST_A)
  leave

// The high bits of a reference's function count the with scopes it
// crosses. A closure or eval also needs the object in the context.
Lparse_with_refs:
  entry
  ld(B,S,PARSE_SCOPE)
  ld(C,B,SCOPE_REFS)
  ld(D,S,PARSE_FN)
  ld(B,B,SCOPE_EVAL)
  mov H,B
1:
  jz(C,3f)
  ld16(f,C,AST_D+6)
  plus(F,1)
  st16(f,C,AST_D+6)
  ld(E,C,AST_D)
  untag E
#ifdef __aarch64__
  bic E,E,2
#endif
  cmp E,D
  eq 2f
  invoke(Lparse_with_link)
  keep(C,E)
  mov C,E
  invoke(Lparse_never_lazy)
  take(C,E)
2:
  ld(C,C,AST_C)
  jump 1b
3:
  // Even a call through a locally bound eval may see this object.
  jz(H,6f)
  mov C,D
5:
  ld(C,C,FUNC_NEXT)
  jz(C,6f)
  ld(F,C,FUNC_FLAGS)
  mask(F,FUNC_FLAG_EVAL)
  jz(F,5b)
  ld(F,C,FUNC_SCOPE)
  ld(G,A,AST_WITH_SCOPE)
51:
  jz(F,5b)
  cmp F,G
  eq 52f
  ld(F,F,SCOPE_PARENT)
  jump 51b
52:
  mov E,C
  invoke(Lparse_with_link)
  jump 5b
6:
  jz(B,4f)
  ld(F,A,AST_C)
  jnz(F,4f)
  ld32(f,D,FUNC_LOOP_DEPTH)
  jz(F,31f)
  ld32(f,D,FUNC_NITER)
  plus(F,1)
  st32(f,D,FUNC_NITER)
  ld(G,S,PARSE_SCOPE)
  st(F,G,SCOPE_ITER)
  imm(G,1)
  st32(g,A,AST_C+4)
  jump 32f
31:
  ld(F,D,FUNC_NCONTEXT)
  plus(F,1)
  st(F,D,FUNC_NCONTEXT)
32:
  st32(f,A,AST_C)
  st(D,A,AST_D)
  ld(F,D,FUNC_FLAGS)
  bits(F,FUNC_FLAG_WITH)
  st(F,D,FUNC_FLAGS)
4:
  leave

// Link environment A to the referencing function E once.
Lparse_with_link:
  ld(F,E,FUNC_WITH)
  jz(F,1f)
  ld(G,F,0)
  cmp G,A
  eq 2f
1:
  st(A,J,0)
  st(F,J,8)
  st(J,E,FUNC_WITH)
  plus(J,16)
  mov B,E
2:
  ret

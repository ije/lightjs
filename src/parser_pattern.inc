// Destructuring patterns and variable declarations.

// Validate a binding pattern parsed as an array or object literal.
// B = declaration kind, 0 for a parameter or -1 for assignment.
// NAME_VAR of a parameter holds its node, or -1 if it has other references.
Lparse_pattern:
  entry
  check_stack 0,Lcompile_deep
  keep(B,B)
  mov R,A
  ld32(d,R,AST_KIND)
  cmp D,AST_ASSIGN
  ne 1f
  ld32(e,R,AST_POS)
  shrq(E,31)
  jnz(E,Lreject_pattern)
  ld(E,R,AST_A)
  jnz(E,Lreject_pattern)
  ld(R,R,AST_B)
  ld32(d,R,AST_KIND)
1:
  ld32(e,R,AST_POS)
  shrq(E,31)
  jz(E,10f)
  cmp B,0
  negv 101f
  jump Lreject_pattern
101:
  cmp D,AST_ARRAY
  eq Lreject_pattern
  cmp D,AST_OBJECT
  eq Lreject_pattern
10:
  cmp D,AST_IDENT
  ne 3f
  cmp B,0
  negv Lparse_pattern_done
  ld(A,R,AST_A)
  jnz(B,2f)
  // An eval in an initializer can read any parameter.
  ld(D,S,PARSE_FN)
  ld(D,D,FUNC_FLAGS)
  mask(D,FUNC_FLAG_EVAL)
  jnz(D,13f)
  ld(D,A,NAME_VAR)
  cmp D,R
  eq 2f
13:
  invoke(Lparse_declare)
  imm(C,VAR_PARAM)
  st32(c,A,VAR_KIND)
  jump 21f
2:
  invoke(Lparse_declare)
21:
  ld32(c,R,AST_POS)
  st32(c,A,VAR_INIT)
  jump Lparse_pattern_done
3:
  cmp D,AST_ARRAY
  eq 4f
  cmp D,AST_OBJECT
  eq 4f
  cmp D,AST_IMPORT
  eq Lreject_pattern
  cmp B,0
  negv 31f
  jump Lreject_pattern
31:
  cmp D,AST_MEMBER
  eq Lparse_pattern_done
  cmp D,AST_INDEX
  eq Lparse_pattern_done
  cmp D,AST_SUPER_GET
  ne Lreject_pattern
  jump Lparse_pattern_done
4:
  keep(R,R)
  ld(R,R,AST_A)
5:
  jz(R,8f)
  mov A,R
  ld32(b,A,AST_KIND)
  cmp B,AST_HOLE
  eq 7f
  cmp B,AST_SPREAD
  eq 51f
  cmp B,AST_PROPERTY
  eq 52f
  cmp B,AST_COMPUTED
  ne 6f
52:
  ld(C,R,AST_C)
  ld(A,R,AST_B)
  jz(C,6f)
  cmp C,OwnProto
  eq 6f
  cmp C,0
  negv 6f
  cmp C,OwnSpread
  ne Lreject_pattern
  ld32(b,A,AST_KIND)
  cmp B,AST_IMPORT
  eq Lreject_pattern
  cmp B,AST_IDENT
  eq 521f
  cmp B,AST_MEMBER
  eq 521f
  cmp B,AST_SUPER_GET
  eq 521f
  cmp B,AST_INDEX
  ne Lreject_rest_target
521:
  ld(B,SP,0)
  imm(C,-1)
  st(C,B,AST_B)
  jump 53f
51:
  ld(A,R,AST_A)
  ld32(b,A,AST_KIND)
  cmp B,AST_ASSIGN
  eq Lreject_pattern
53:
  ld(B,R,AST_NEXT)
  jnz(B,Lreject_rest_place)
  ld32(b,R,AST_POS)
  shrq(B,31)
  jnz(B,Lreject_rest_place)
6:
  ld(B,SP,16)
  invoke(Lparse_pattern)
7:
  ld(R,R,AST_NEXT)
  jump 5b
8:
  take(R,A)
Lparse_pattern_done:
  mov A,R
  take(B,C)
  leave

// var a = 1, b. Returns an AST_VAR whose list holds an AST_ASSIGN for each
// initializer.
Lparse_var:
  entry
  parse_node AST_VAR,48
  mov R,A
  st(K,R,AST_C)
  imm(A,0)
  keep(A,A)
Lparse_var_next:
  invoke(Llex_next)
  cmp K,91
  eq 11f
  cmp K,123
  ne 12f
11:
  invoke(Lparse_primary)
  ld(B,R,AST_C)
  invoke(Lparse_pattern)
  keep(A,A)
  cmp K,58
  ne 111f
  invoke(Lparse_variable_type)
111:
  cmp K,61
  eq 13f
  ld(B,S,PARSE_NO_IN)
  jz(B,Lreject_pattern_start)
  cmp K,TOK_IN
  eq Lparse_var_uninitialized
  cmp K,TOK_NAME
  ne Lreject_pattern_start
  jump Lparse_var_uninitialized
12:
  cmp K,TOK_NAME
  ne Lcompile_reject
  invoke(Lparse_ident)
  keep(A,A)
  ld(A,A,AST_A)
  ld(B,R,AST_C)
  invoke(Lparse_declare)
  ld(B,SP,0)
#ifdef __aarch64__
  ld(C,B,AST_D)
  bits(C,2)
  st(C,B,AST_D)
#endif
  ld32(c,B,AST_POS)
  st32(c,A,VAR_INIT)
  invoke(Llex_next)
  cmp K,33
  ne 120f
  typescript Lcompile_reject
  invoke(Lparse_erase_next)
120:
  cmp K,58
  ne 122f
  invoke(Lparse_variable_type)
122:
  cmp K,61
  eq 13f
  ld(B,R,AST_C)
  cmp B,TOK_VAR
  eq Lparse_var_uninitialized
  ld(C,S,PARSE_NO_IN)
  jz(C,121f)
  cmp K,TOK_IN
  eq Lparse_var_uninitialized
  cmp K,TOK_NAME
  eq Lparse_var_uninitialized
121:
  cmp B,TOK_CONST
  eq Lreject_const_start
  parse_node AST_ASSIGN,40
  take(B,C)
  st(B,A,AST_B)
  keep(A,A)
  parse_node AST_UNDEFINED,16
  jump 14f
13:
  parse_node AST_ASSIGN,40
  take(B,C)
  st(B,A,AST_B)
  keep(A,A)
  invoke(Llex_next)
  invoke(Lparse_assign)
14:
  take(B,C)
  st(A,B,AST_C)
  ld32(c,A,AST_KIND)
  cmp C,AST_STRING
  ne 15f
  ld(C,R,AST_C)
  cmp C,TOK_VAR
  ne 15f
  ld(C,B,AST_B)
  ld32(d,C,AST_KIND)
  cmp D,AST_IDENT
  ne 15f
  ld32(d,C,AST_POS)
  bits(D,VAR_STRING)
  st32(d,C,AST_POS)
15:
  // Append to the list.
  ld(C,SP,0)
  jz(C,2f)
  st(B,C,AST_NEXT)
  st(B,SP,0)
  jump 4f
2:
  st(B,R,AST_A)
  st(B,SP,0)
  jump 4f
Lparse_var_uninitialized:
  take(B,C)
  st(B,R,AST_B)
4:
  cmp K,44
  ne 5f
  st(K,SP,8)
  jump Lparse_var_next
5:
  take(B,C)
  // Only a single declarator can be a for-in or for-of target.
  jnz(C,51f)
  jz(B,6f)
  ld(C,B,AST_B)
  st(C,R,AST_B)
  jump 6f
51:
  imm(C,0)
  st(C,R,AST_B)
6:
  mov A,R
  leave

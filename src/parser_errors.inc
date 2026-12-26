// Syntax errors whose text or place depends on more than the current token.
// The stubs Lreject_NAME come from exception_text.inc: a reject row is about
// the current token, a named row about the name entry in A and a placed row about
// the node in R.

// The last use of the name up to the current token is the place.
Lreject_named:
  mov R,A
#ifdef __aarch64__
  stub_text x30
#else
  pop A
  stub_text A
#endif
  ld(C,R,NAME_KEY)
  st(C,S,SYNTAX_NAME)
  ld(D,S,TOK_START)
1:
  ld(E,S,SOURCE)
  cmp D,E
  lo Lreject_place
  mov F,D
  mov G,C
2:
  byte(h,G,0)
  jz(H,3f)
  byte(e,F,0)
  plus(F,1)
  plus(G,1)
  cmp H,E
  eq 2b
  minus(D,1)
  jump 1b
3:
  // The rest of a longer name does not count.
  addr(G,Llex_class)
  mov P,F
  byte(e,F,0)
  plus(E,G)
  byte(e,E,0)
  ld(F,S,SOURCE)
  cmp D,F
  eq 4f
  byte(f,D,-1)
  plus(F,G)
  byte(f,F,0)
  cmp F,3
  eq 5f
4:
  cmp E,3
  eq 5f
  cmp E,4
  eq 5f
  st(D,S,TOK_START)
  jump Lreject_place
5:
  minus(D,1)
  jump 1b

Lreject_placed:
#ifdef __aarch64__
  stub_text x30
#else
  pop A
  stub_text A
#endif
  // A node in parentheses can have -1 for its position. Take the first item of
  // a list then, or stay at the current token.
1:
  ld32(c,R,AST_POS)
  shlq(C,35)
  shrq(C,35)
  imm(D,0x1fffffff)
  cmp C,D
  ne 2f
  ld32(d,R,AST_KIND)
  ld(R,R,AST_A)
  jz(R,Lreject_place)
  cmp D,AST_ARRAY
  eq 1b
  cmp D,AST_OBJECT
  eq 1b
  jump Lreject_place
2:
  ld(D,S,SOURCE)
  plus(D,C)
  st(D,S,TOK_START)
  jump Lreject_place

Lreject_dot:
  plus(P,1)
  st(P,S,TOK_START)
  plus(P,1)
  jump Lreject_token
Lreject_separator:
  cmp A,95
  eq Lreject_separator_twice
  jump Lreject_separator_end
Lreject_const_start:
  invoke(Lreject_step_back)
  jump Lreject_missing_const
Lreject_pattern_start:
  invoke(Lreject_step_back)
  jump Lreject_missing_pattern
// Take the end of the token before as the place.
Lreject_step_back:
  ld(D,S,TOK_START)
1:
  minus(D,1)
  byte(c,D,0)
  cmp C,32
  ls 1b
  st(D,S,TOK_START)
  ret
Lreject_octal_token:
  cmp K,TOK_STRING
  eq Lreject_octal_escape
  jump Lreject_octal
Lreject_constructor_again:
  ld(D,SP,0)
  st(D,S,TOK_START)
  jump Lreject_constructor_twice
Lreject_constructor_member_field:
  imm(K,0)
Lreject_constructor_member:
  ld(D,SP,0)
  st(D,S,TOK_START)
  cmp K,40
  eq Lreject_constructor_accessor
  jump Lreject_constructor_field
// C = 5 for a generator, 8 for an async method or 13 for both
Lreject_constructor_mode:
  ld(D,SP,0)
  st(D,S,TOK_START)
  cmp C,8
  eq Lreject_constructor_async
  jump Lreject_constructor_generator
Lreject_no_function_name:
  cmp K,40
  eq Lreject_function_name
  jump Lcompile_reject
Lreject_optional_token:
  cmp K,96
  eq Lreject_optional_template
  cmp K,Template
  eq Lreject_optional_template
  jump Lcompile_reject
// A = declaration
Lreject_for_start:
  ld(C,A,AST_B)
  jz(C,Lreject_for_binding)
  jump Lreject_for_of_start
// A = value of the element
Lreject_rest_place:
  mov R,A
  jump Lreject_rest_last
// R = function
Lreject_parameter_names:
  mov B,R
  invoke(Lreject_at_function)
  jump Lreject_parameter_twice
Lreject_at_function:
  ld(D,B,FUNC_START)
  st(D,S,TOK_START)
  ret
Lreject_static_prototype:
  ld(D,SP,0)
  st(D,S,TOK_START)
  addr(A,Ltext_static_prototype)
  jump Lreject_place
Lreject_import:
  ld(C,S,MODULE_CURRENT)
  jz(C,Lreject_import_outside)
  jump Lcompile_reject
// C = 0 for a getter or 1 for a setter, B = function
Lreject_accessor:
  invoke(Lreject_at_function)
  jz(C,Lreject_getter)
  ld(D,B,FUNC_FLAGS)
  mask(D,FUNC_FLAG_REST)
  jnz(D,Lreject_setter_rest)
  jump Lreject_setter
Lreject_member_accessor:
  ld(C,SP,8)
  ld(C,C,AST_C)
  mask(C,7)
  minus(C,1)
  jump Lreject_accessor
Lreject_rest_parameter:
  cmp K,44
  eq Lreject_rest_not_last
  jump Lcompile_reject
Lreject_parameter_end:
  ld(B,R,FUNC_FLAGS)
  mask(B,FUNC_FLAG_REST)
  jz(B,Lcompile_reject)
  jump Lreject_rest_parameter
Lreject_assign:
  mov R,A
  jump Lreject_assign_left
// A = node, R = 1 or -1 after a postfix operator, the operator of an
// assignment or 0, or the node of the parent
Lreject_target:
  mov C,R
  mov R,A
  jz(C,Lreject_assign_left)
  mov A,C
  plus(A,1)
  cmp A,2
  ls Lreject_postfix
  cmp C,TOK_KEYWORD
  lo Lreject_assign_left
  ld32(c,C,AST_KIND)
  cmp C,AST_UPDATE
  eq Lreject_prefix
  jump Lreject_for_left
Lreject_private_node:
  ld(A,R,AST_A)
  jump Lreject_private_undeclared
Lreject_private_reference:
  ld(A,A,AST_A)
  jump Lreject_private_undeclared
Lreject_function_place:
  ld(A,S,PARSE_FN)
  ld(A,A,FUNC_FLAGS)
  mask(A,FUNC_FLAG_STRICT)
  jnz(A,Lreject_function_strict)
  jump Lreject_function_sloppy
Lreject_label:
  mov A,R
  jump Lreject_label_twice
Lreject_redeclared_member:
  mov A,B
  jump Lreject_redeclared
Lreject_redeclared_global:
  mov A,G
  jump Lreject_redeclared
Lreject_strict_store:
  ld(B,R,AST_A)
// B = name entry
Lreject_strict_binding:
  mov A,B
  ld32(b,A,NAME_STRICT)
  cmp B,3
  ne Lreject_eval_arguments
  jump Lreject_strict_name
Lreject_strict_arguments:
  ld(A,S,ARGS_NAME)
  jump Lreject_eval_arguments
Lreject_field_arguments_token:
Lreject_field_arguments:
  ld(A,S,ARGS_NAME)
  jump Lreject_arguments_field
// A = label or 0, C = 0 for break or 1 for continue, R = node
Lreject_jump_target:
  jnz(A,Lreject_label_undefined)
  jz(C,Lreject_break)
  jump Lreject_continue

// A lone await is a name outside async functions, so the error is after it.
Lreject_statement_end:
  addr(A,Lawait_word+4)
  ld(D,S,TOK_START)
1:
  minus(D,1)
  byte(c,D,0)
  cmp C,32
  ls 1b
2:
  byte(c,D,0)
  byte(b,A,0)
  jz(B,3f)
  minus(D,1)
  minus(A,1)
  cmp C,B
  eq 2b
  jump Lcompile_reject
3:
  addr(B,Llex_class)
  plus(B,C)
  byte(b,B,0)
  cmp B,3
  eq Lcompile_reject
  plus(D,1)
  st(D,S,TOK_START)
  jump Lreject_await_outside
  .byte 0
Lawait_word: .ascii "await"
.p2align 2

// The parser side of ljs_analyze (analyze.c). ANALYSIS then points to a
// struct analysis, which gets each token, the extent of statements and
// assignment expressions, and the ranges that are only types. The source
// can be TypeScript, which has more syntax than the proposal. It is skipped
// here like types, with the contract of parser_type.inc.

.macro typescript_error error
  imm(A,\error)
  jump Lts_error
.endm

// Read a token and record it.
Llex_record:
  entry
  ld(A,S,TOK_START)
  keep(P,A)
  invoke(Llex_token)
  take(B,C)
  mov A,S
  mov D,P
  mov E,K
  system(js_analysis_token)
  leave

// The code from C to the current token is only types.
// In: C = its start, D = ERASED_*
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: A, P, K, J, S, R
Lanalysis_erase:
  ld(B,S,ANALYSIS)
  jz(B,1f)
  entry
  mov R,A
  mov A,S
  mov B,C
  mov C,D
  system(js_analysis_erase)
  mov A,R
  leave
1:
  ret

// A statement (D = 1) or an assignment expression (D = 0) goes from C to
// the current token. The contract of Lanalysis_erase.
Lanalysis_extent:
  entry
  mov R,A
  mov A,S
  mov B,C
  mov C,D
  system(js_analysis_extent)
  mov A,R
  leave

// The function R has been parsed.
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lanalysis_function:
  ld(B,S,ANALYSIS)
  jz(B,1f)
  entry
  mov A,S
  ld(B,R,FUNC_START)
  ld(C,R,FUNC_END)
  system(js_analysis_function)
  leave
1:
  ret

// The source is valid. End the compilation without code.
Lanalysis_done:
  imm(A,1)
  st32(a,B,ANALYSIS_DONE)
  jump Lcompile_reject

// Skip one token as types.
Lparse_erase_next:
  entry
  ld(C,S,TOK_START)
  keep(C,C)
  invoke(Llex_next)
  take(C,D)
  imm(D,ERASED_TYPE)
  invoke(Lanalysis_erase)
  leave

// Run the routine at C, which may only read tokens and add nodes. A syntax
// error in it ends it. Lparse_look always goes back to the current token.
// In: C = routine, which gets R and returns A
// Out: A = its result, or 0 after an error. With 0 the token stays.
// Clobbers: B, C, D, E, F, G, H, T, J
// Preserves: S, R
Lparse_look:
  imm(D,1)
  jump 1f
Lparse_try:
  imm(D,0)
1:
  entry
  keep(P,K)
  ld(A,S,TOK_PREV_END)
  ld(B,S,TOK_START)
  keep(A,B)
  ld(A,S,TOK_VALUE)
  ld(B,S,TOK_NL)
  keep(A,B)
  ld(B,S,ANALYSIS)
  ld(A,B,ANALYSIS_TRY)
  keep(A,D)
  mov A,SP
  st(A,B,ANALYSIS_TRY)
  indirect(C)
  jump 1f
Lparse_try_failed:
  imm(A,0)
1:
  take(C,D)
  ld(B,S,ANALYSIS)
  st(C,B,ANALYSIS_TRY)
  jnz(D,2f)
  jz(A,2f)
  plus(SP,48)
  leave
2:
  take(B,C)
  st(B,S,TOK_VALUE)
  st(C,S,TOK_NL)
  take(B,C)
  st(B,S,TOK_PREV_END)
  st(C,S,TOK_START)
  take(P,K)
  leave

// A = ANALYSIS_*. The place of the error is where the current try started.
Lts_error:
  ld(B,S,ANALYSIS)
  st32(a,B,ANALYSIS_ERROR)
  ld(C,B,ANALYSIS_TRY)
  jz(C,Lcompile_reject)
  ld(C,C,40)
  st(C,S,TOK_START)
  imm(C,0)
  st(C,B,ANALYSIS_TRY)
  jump Lcompile_reject

Lts_words:
  .byte 7
  .ascii "declare"
  .byte 9
  .ascii "namespace"
  .byte 6
  .ascii "module"
  .byte 6
  .ascii "global"
  .byte 5
  .ascii "async"
  .byte 3
  .ascii "let"
  .byte 5
  .ascii "using"
  .byte 0
#define TS_DECLARE   1
#define TS_NAMESPACE 2
#define TS_MODULE    3
#define TS_GLOBAL    4
#define TS_ASYNC     5
Lts_member_words:
  .byte 7
  .ascii "declare"
  .byte 6
  .ascii "static"
  .byte 8
  .ascii "accessor"
  .byte 3
  .ascii "get"
  .byte 3
  .ascii "set"
  .byte 8
  .ascii "abstract"
  .byte 0
#define TS_ACCESSOR 3
#define TS_ABSTRACT 6
// Types that take no arguments: x as number < y is a comparison.
Lts_keyword_types:
  .byte 3
  .ascii "any"
  .byte 6
  .ascii "number"
  .byte 6
  .ascii "string"
  .byte 7
  .ascii "boolean"
  .byte 6
  .ascii "bigint"
  .byte 7
  .ascii "unknown"
  .byte 6
  .ascii "object"
  .byte 5
  .ascii "never"
  .byte 6
  .ascii "symbol"
  .byte 9
  .ascii "undefined"
  .byte 0
Lts_enum_word: .asciz "enum"
Lts_namespace_word: .asciz "namespace"
Lts_satisfies_word: .asciz "satisfies"
.p2align 2

// A statement in TypeScript, or any statement of an analysis.
// The contract of Lparse_statement_as.
Lparse_statement_analyzed:
  entry
  ld(C,S,TOK_START)
  keep(A,C)
  typescript 1f
  addr(C,Lts_statement)
  invoke(Lparse_try)
  jnz(A,Lts_erased)
1:
  ld(A,SP,0)
  invoke(Lparse_statement_body)
2:
  take(B,C)
  imm(D,1)
  invoke(Lanalysis_extent)
  leave
Lts_erased:
  take(B,C)
  imm(D,ERASED_STATEMENT)
  invoke(Lanalysis_erase)
  parse_node AST_EMPTY,16
  leave
Lparse_module_item_analyzed:
  entry
  ld(C,S,TOK_START)
  keep(A,C)
  typescript 1f
  addr(C,Lts_item)
  invoke(Lparse_try)
  jnz(A,Lts_erased)
1:
  invoke(Lparse_module_item_body)
  jump 2b

// The same for Lparse_assign.
Lparse_assign_analyzed:
  entry
  ld(C,S,TOK_START)
  keep(C,C)
  invoke(Lparse_assign_body)
  take(C,D)
  imm(D,0)
  invoke(Lanalysis_extent)
  leave

// Skip a statement that is only types: an overload, or a declaration that
// the proposal does not have.
// Out: A = 1 if one was skipped
Lts_statement:
  entry
  cmp K,TOK_FUNCTION
  eq Lts_overload
  cmp K,TOK_CONST
  ne 1f
  invoke(Llex_next)
  cmp K,TOK_UNSUPPORTED
  ne Lts_no
1:
  cmp K,TOK_UNSUPPORTED
  ne 2f
  parse_word Lts_enum_word
  ne Lts_no
  typescript_error ANALYSIS_ENUM
2:
  cmp K,TOK_NAME
  ne Lts_no
  type_word Lts_words
  jz(A,Lts_no)
  cmp A,TS_ASYNC
  hi Lts_no
  mov R,A
  invoke(Llex_next)
  ld(A,S,TOK_NL)
  jnz(A,Lts_no)
  cmp R,TS_ASYNC
  ne 3f
  cmp K,TOK_FUNCTION
  eq Lts_overload
  jump Lts_no
3:
  cmp R,TS_DECLARE
  ne 4f
  invoke(Lts_ambient)
  leave
4:
  invoke(Lts_name)
  jz(A,Lts_no)
  cmp K,123
  ne Lts_no
  invoke(Lts_namespace)
Lts_yes:
  imm(A,1)
  leave
Lts_overload:
  invoke(Lts_function)
  cmp K,123
  eq Lts_no
Lts_end:
  invoke(Lparse_semicolon)
  jump Lts_yes
Lts_no:
  imm(A,0)
  leave

// The name of a namespace: a.b, "a" for a module and none for global.
// In: R = TS_*
// Out: A = 1 if there is one
Lts_name:
  entry
  cmp R,TS_GLOBAL
  eq Lts_yes
  cmp K,TOK_NAME
  eq 1f
  cmp R,TS_MODULE
  ne Lts_no
  cmp K,TOK_STRING
  ne Lts_no
1:
  invoke(Llex_next)
  cmp K,46
  ne Lts_yes
  invoke(Llex_next)
  jump 1b

// The body of a namespace with only types.
Lts_namespace:
  entry
  check_stack 0,Lcompile_limit
  invoke(Llex_next)
1:
  cmp K,125
  eq 4f
  cmp K,59
  ne 2f
  invoke(Llex_next)
  jump 1b
2:
  cmp K,TOK_EXPORT
  ne 21f
  invoke(Llex_next)
21:
  invoke(Lparse_type_head)
  jz(A,3f)
  cmp A,3
  eq 5f
  invoke(Lparse_type_declaration)
  jump 1b
3:
  cmp K,TOK_NAME
  ne 5f
  type_word Lts_words
  mov R,A
  cmp R,TS_NAMESPACE
  lo 5f
  cmp R,TS_MODULE
  hi 5f
  invoke(Llex_next)
  invoke(Lts_name)
  cmp K,123
  ne 5f
  invoke(Lts_namespace)
  jump 1b
4:
  invoke(Llex_next)
  leave
5:
  typescript_error ANALYSIS_NAMESPACE

// The head of a function without its body. K = function
Lts_function:
  entry
  invoke(Llex_next)
  cmp K,42
  ne 1f
  invoke(Llex_next)
1:
  cmp K,40
  eq 2f
  cmp K,60
  eq 2f
  invoke(Llex_next)
2:
  invoke(Lparse_type_list)
  cmp K,40
  ne Lcompile_reject
  invoke(Lparse_group)
  parse_annotation
  leave

// The declaration after declare.
// Out: A = 1 if there is one
Lts_ambient:
  entry
  cmp K,TOK_VAR
  eq 2f
  cmp K,TOK_FUNCTION
  eq 5f
  cmp K,TOK_CLASS
  eq 6f
  cmp K,TOK_UNSUPPORTED
  eq 6f
  cmp K,TOK_CONST
  ne 3f
  invoke(Llex_next)
  cmp K,TOK_UNSUPPORTED
  eq 6f
  jump 21f
2:
  invoke(Llex_next)
21:
  invoke(Lts_variables)
  jump Lts_end
3:
  cmp K,TOK_NAME
  ne Lts_no
  invoke(Lparse_type_head)
  cmp A,3
  eq 6f
  jz(A,4f)
  invoke(Lparse_type_declaration)
  jump Lts_yes
4:
  type_word Lts_words
  mov R,A
  cmp R,TS_NAMESPACE
  lo Lts_no
  invoke(Llex_next)
  cmp R,TS_ASYNC
  hi 21b
  eq 5f
  invoke(Lts_name)
  jz(A,Lts_no)
  cmp K,123
  ne Lts_end
  invoke(Lparse_group)
  jump Lts_yes
5:
  invoke(Lts_function)
  jump Lts_end
6:
  // A class or enum, up to its body.
  ld(A,S,TOK_START)
  byte(a,A,0)
  cmp A,123
  eq 7f
  cmp A,60
  eq 61f
  cmp A,40
  eq 61f
  cmp K,TOK_EOF
  eq Lcompile_reject
  invoke(Llex_next)
  jump 6b
61:
  invoke(Lparse_group)
  jump 6b
7:
  invoke(Lparse_group)
  jump Lts_yes

// a: T, {b}: U = 1
Lts_variables:
  entry
1:
  cmp K,123
  eq 2f
  cmp K,91
  eq 2f
  cmp K,TOK_NAME
  ne Lcompile_reject
  invoke(Llex_next)
  jump 3f
2:
  invoke(Lparse_group)
3:
  cmp K,33
  ne 31f
  invoke(Llex_next)
31:
  parse_annotation
  cmp K,61
  ne 4f
  invoke(Llex_next)
  invoke(Lparse_type)
4:
  cmp K,44
  ne 5f
  invoke(Llex_next)
  jump 1b
5:
  leave

// The same as Lts_statement for an import or export.
Lts_item:
  entry
  cmp K,TOK_IMPORT
  eq 3f
  invoke(Llex_next)
  cmp K,61
  ne 1f
  typescript_error ANALYSIS_EXPORT_EQUALS
1:
  cmp K,TOK_IMPORT
  eq 5f
  cmp K,TOK_DEFAULT
  ne 2f
  invoke(Llex_next)
  invoke(Lparse_type_head)
  cmp A,2
  ne 12f
  invoke(Lparse_type_declaration)
  jump Lts_yes
12:
  invoke(Lts_statement)
  leave
2:
  cmp K,TOK_NAME
  ne 12b
  parse_word Las_word
  ne 12b
  invoke(Llex_next)
  parse_word Lts_namespace_word
  ne Lts_no
  invoke(Llex_next)
  invoke(Llex_next)
  jump Lts_end
3:
  // import a = b, import type a = b
  invoke(Llex_next)
  cmp K,TOK_NAME
  ne Lts_no
  parse_word Limport_type_word
  imm(R,0)
  ne 31f
  imm(R,1)
31:
  invoke(Llex_next)
  cmp K,61
  eq 5f
  jz(R,Lts_no)
  cmp K,TOK_NAME
  ne Lts_no
  invoke(Llex_next)
  cmp K,61
  ne Lts_no
4:
  invoke(Llex_next)
  cmp K,TOK_NAME
  ne Lts_no
  invoke(Llex_next)
  cmp K,46
  eq 4b
  cmp K,40
  ne Lts_end
  invoke(Lparse_group)
  jump Lts_end
5:
  typescript_error ANALYSIS_IMPORT_EQUALS

// Skip a class member that is only types: an overload, or a declare or
// abstract member.
// With ANALYSIS_ASSIGN also a field without a value.
// In: R = class node
// Out: A = 1 if one was skipped
#define MEMBER_DECLARE  1
#define MEMBER_COMPUTED 2
#define MEMBER_PRIVATE  4
#define MEMBER_ACCESSOR 8
Lts_member:
  entry
  imm(R,0)
  cmp K,91
  ne 1f
  ld(B,S,TOK_START)
  imm(A,1)
  invoke(Lparse_peek_at)
  cmp A,58
  eq Lts_no
1:
  imm(A,0)
  keep(A,A)
  cmp K,42
  ne 11f
  invoke(Llex_next)
11:
  cmp K,91
  ne 12f
  bits(R,MEMBER_COMPUTED)
  invoke(Lparse_group)
  jump 3f
12:
  cmp K,TOK_PRIVATE
  ne 13f
  bits(R,MEMBER_PRIVATE)
  jump 2f
13:
  cmp K,TOK_NAME
  ne 14f
  type_word Lts_member_words
  st(A,SP,0)
  jump 2f
14:
  cmp K,TOK_NUMBER
  eq 2f
  cmp K,TOK_STRING
  eq 2f
  cmp K,TOK_KEYWORD
  lo Lts_member_no
2:
  invoke(Llex_next)
3:
  // Another key means that this one was a modifier.
  take(A,B)
  cmp K,91
  eq 31f
  cmp K,42
  eq 31f
  cmp K,TOK_NAME
  eq 31f
  cmp K,TOK_NUMBER
  eq 31f
  cmp K,TOK_STRING
  eq 31f
  cmp K,TOK_PRIVATE
  eq 31f
  cmp K,TOK_KEYWORD
  lo 4f
31:
  ld(B,S,TOK_NL)
  jnz(B,33f)
  cmp A,TS_DECLARE
  eq 311f
  cmp A,TS_ABSTRACT
  ne 32f
311:
  bits(R,MEMBER_DECLARE)
32:
  cmp A,TS_ACCESSOR
  ne 1b
  bits(R,MEMBER_ACCESSOR)
  jump 1b
33:
  // The next line starts another member, unless this is a modifier too.
  jnz(A,Lts_no)
4:
  cmp K,63
  eq 41f
  cmp K,33
  ne 42f
41:
  invoke(Llex_next)
42:
  invoke(Lparse_type_list)
  cmp K,40
  ne 5f
  invoke(Lparse_group)
  parse_annotation
  cmp K,123
  eq Lts_no
  jump Lts_end
5:
  parse_annotation
  mov A,R
  mask(A,MEMBER_DECLARE)
  jnz(A,Lts_end)
  ld(B,S,ANALYSIS)
  ld32(a,B,ANALYSIS_FLAGS)
  mask(A,ANALYSIS_ASSIGN)
  jz(A,Lts_no)
  mov A,R
  mask(A,MEMBER_PRIVATE+MEMBER_ACCESSOR)
  jnz(A,Lts_no)
  cmp K,61
  ne 51f
  ld(A,SP,0)
  ld(A,A,AST_CLASS_HERITAGE)
  jz(A,Lts_no)
  jump 52f
51:
  cmp K,123
  eq Lts_no
  mov A,R
  mask(A,MEMBER_COMPUTED)
  jz(A,Lts_end)
52:
  // An assignment in the constructor would have to replace this field.
  ld(A,B,ANALYSIS_FIELD)
  jnz(A,Lts_no)
  ld(A,B,ANALYSIS_TRY)
  ld(A,A,40)
  st(A,B,ANALYSIS_FIELD)
  jump Lts_no
Lts_member_no:
  take(A,B)
  jump Lts_no

// Out of line for a parameter at the name K. Two names are a parameter
// property.
Lts_parameter:
  typescript Lparse_parameter_name
  ld(B,S,TOK_START)
  invoke(Lparse_peek)
  cmp A,TOK_NAME
  ne Lparse_parameter_name
  typescript_error ANALYSIS_PROPERTY
Lts_parameter_other:
  cmp K,64
  ne Lcompile_reject
  typescript Lcompile_reject
  typescript_error ANALYSIS_DECORATOR

// a?.<T>(b) at the <
Lts_optional:
  typescript Lcompile_reject
  invoke(Lparse_group)
  cmp K,40
  ne Lcompile_reject
  jump Lparse_optional_call

// <T,U> after an expression, unless it is a comparison.
// Out: A = 1 if it was skipped
Lts_arguments:
  entry
  ld(P,S,TOK_START)
  plus(P,1)
1:
  invoke(Llex_next)
  invoke(Lparse_type)
  cmp K,44
  eq 1b
  ld(B,S,TOK_START)
  byte(a,B,0)
  cmp A,62
  ne Lts_no
  // No >> or >=
  byte(a,B,1)
  cmp A,62
  eq Lts_no
  cmp A,61
  eq Lts_no
  invoke(Llex_next)
  // A comparison if an operand follows.
  cmp K,40
  eq Lts_yes
  cmp K,96
  eq Lts_yes
  cmp K,60
  eq Lts_no
  cmp K,62
  eq Lts_no
  cmp K,43
  eq Lts_no
  cmp K,45
  eq Lts_no
  ld(A,S,TOK_NL)
  jnz(A,Lts_yes)
  cmp K,TOK_IN
  eq Lts_yes
  cmp K,TOK_INSTANCEOF
  eq Lts_yes
  cmp K,TOK_ASSIGN_OP
  eq Lts_yes
  cmp K,TOK_KEYWORD
  hs Lts_no
  cmp K,TOK_NAME
  ne 2f
  parse_word Las_word
  eq Lts_yes
  parse_word Lts_satisfies_word
  eq Lts_yes
  jump Lts_no
2:
  cmp K,TOK_NUMBER
  eq Lts_no
  cmp K,TOK_STRING
  eq Lts_no
  cmp K,TOK_PRIVATE
  eq Lts_no
  cmp K,TOK_INC
  eq Lts_no
  cmp K,TOK_DEC
  eq Lts_no
  cmp K,123
  eq Lts_no
  cmp K,91
  eq Lts_no
  cmp K,33
  eq Lts_no
  cmp K,126
  eq Lts_no
  cmp K,64
  eq Lts_no
  jump Lts_yes

// Tell <T>(x) => x from <T>(x) at the <.
// Out: A = 1 for an arrow function
Lts_arrow:
  entry
  invoke(Lparse_group)
  cmp K,40
  ne Lts_no
  invoke(Lparse_group)
  cmp K,58
  ne 1f
  ld(A,S,PARSE_NO_IN)
  mask(A,NO_IN_COLON)
  jnz(A,Lts_no)
  invoke(Lparse_annotation)
1:
  cmp K,TOK_ARROW
  eq Lts_yes
  jump Lts_no

// Tell a ? (b): T => c : d from a ? (b) : c => d at the first colon.
// Out: A = 1 for the return type of an arrow function
Lts_conditional:
  entry
  imm(R,0)
  invoke(Lparse_annotation)
  cmp K,TOK_ARROW
  ne Lts_no
1:
  invoke(Llex_next)
2:
  cmp K,58
  ne 3f
  jz(R,Lts_yes)
  minus(R,1)
  jump 1b
3:
  cmp K,63
  ne 4f
  plus(R,1)
  jump 1b
4:
  cmp K,40
  eq 5f
  cmp K,91
  eq 5f
  cmp K,123
  eq 5f
  cmp K,96
  eq 6f
  cmp K,44
  eq Lts_no
  cmp K,59
  eq Lts_no
  cmp K,TOK_EOF
  ne 1b
  jump Lts_no
5:
  invoke(Lparse_group)
  jump 2b
6:
  invoke(Ltype_template)
  jump 1b

// <T>x at the <, in a unary expression.
Lts_assertion:
  typescript Lparse_unary_operator
  jsx_module 1f
  jump Lparse_unary_operator
1:
  ld(C,S,TOK_START)
  keep(C,C)
  invoke(Llex_next)
  cmp K,TOK_CONST
  ne 2f
  invoke(Llex_next)
  jump 3f
2:
  invoke(Lparse_type)
3:
  ld(P,S,TOK_START)
  byte(a,P,0)
  cmp A,62
  ne Lcompile_reject
  plus(P,1)
  invoke(Llex_next)
  take(C,D)
  imm(D,ERASED_ASSERTION)
  invoke(Lanalysis_erase)
  invoke(Lparse_unary)
  leave

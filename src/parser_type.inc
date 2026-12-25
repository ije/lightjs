// Type syntax of the type annotations proposal. The parser skips it like a
// comment, so none of it reaches the AST. A bracket hides everything up to its
// match. Only the end of an unbracketed type needs a grammar.
// Unless a contract says otherwise, routines here take K = first token,
// return K = the token after the syntax, clobber A..H, T, P and J, and
// preserve S and R.

// Skip the annotation when K is its colon.
.macro parse_annotation
  cmp K,58
  ne 990f
  invoke(Lparse_annotation)
990:
.endm
// A = index of the name K in a table of counted words, or 0.
.macro type_word table
  ld(C,S,TOK_START)
  mov D,P
  addr(B,\table)
  invoke(Lspan_word_in)
.endm

Ltype_heads:
  .byte 4
  .ascii "type"
  .byte 9
  .ascii "interface"
  .byte 8
  .ascii "abstract"
  .byte 0
// Operators, then asserts, which takes a parameter name.
Ltype_operators:
  .byte 8
  .ascii "readonly"
  .byte 5
  .ascii "keyof"
  .byte 6
  .ascii "unique"
  .byte 5
  .ascii "infer"
  .byte 3
  .ascii "not"
  .byte 7
  .ascii "asserts"
  .byte 0
// In the order that a member allows them.
Ltype_modifiers:
  .byte 6
  .ascii "public"
  .byte 7
  .ascii "private"
  .byte 9
  .ascii "protected"
  .byte 8
  .ascii "abstract"
  .byte 8
  .ascii "override"
  .byte 8
  .ascii "readonly"
  .byte 0
Ltype_accessors:
  .byte 3
  .ascii "get"
  .byte 3
  .ascii "set"
  .byte 0
Lis_word: .asciz "is"
Ltype_abstract: .asciz "abstract"
Limplements_word: .asciz "implements"
.p2align 2
#define MODIFIER_ACCESS   3
#define MODIFIER_ABSTRACT 4
#define MODIFIER_SEEN_ABSTRACT 8

// Skip a bracketed group, but do not read the token after it. Brackets are
// matched by source byte, which also splits operators such as >> and >=.
// In: TOK_START = opening bracket
// Out: P = source after the closing bracket
Lparse_brackets:
  ld(P,S,TOK_START)
  byte(b,P,0)
  plus(P,1)
  imm(A,41)
  cmp B,40
  eq Lparse_brackets_to
  mov A,B
  plus(A,2)
// The same from inside the group. A = closing bracket.
Lparse_brackets_to:
  entry
  check_stack 0,Lcompile_limit
  mov R,A
1:
  invoke(Llex_next)
  ld(B,S,TOK_START)
  byte(a,B,0)
  cmp A,R
  eq 4f
  cmp A,40
  eq 2f
  cmp A,60
  eq 2f
  cmp A,91
  eq 2f
  cmp A,123
  eq 2f
  cmp A,96
  eq 3f
  cmp A,41
  eq Lcompile_reject
  cmp A,62
  eq Lcompile_reject
  cmp A,93
  eq Lcompile_reject
  cmp A,125
  eq Lcompile_reject
  cmp K,TOK_EOF
  ne 1b
  jump Lcompile_reject
2:
  invoke(Lparse_brackets)
  jump 1b
3:
  invoke(Ltype_template)
  jump 1b
4:
  mov P,B
  plus(P,1)
  leave

// Skip a template from the character after its first backtick.
Ltype_template:
  entry
1:
  invoke(Ltemplate_tail)
  cmp K,Template
  ne 2f
  imm(A,125)
  invoke(Lparse_brackets_to)
  jump 1b
2:
  leave

// Skip <...> if there is one.
Lparse_type_list:
  ld(A,S,TOK_START)
  byte(a,A,0)
  cmp A,60
  eq Lparse_group
  ret
// Skip a bracketed group and read the next token.
erased Lparse_group,ERASED_TYPE
  entry
  invoke(Lparse_brackets)
  invoke(Llex_next)
  leave

// K is the colon of a type annotation.
erased Lparse_annotation,ERASED_TYPE
  entry
  invoke(Llex_next)
  jump 1f
Lparse_type:
  entry
1:
  check_stack 0,Lcompile_limit
  invoke(Ltype_plain)
  cmp K,TOK_EXTENDS
  ne 2f
  ld(A,S,TOK_NL)
  jnz(A,2f)
  invoke(Llex_next)
  invoke(Ltype_plain)
  // T extends infer U extends V ? X : Y
  cmp K,TOK_EXTENDS
  ne 1f
  invoke(Llex_next)
  invoke(Ltype_plain)
1:
  parse_expect 63
  invoke(Lparse_type)
  parse_expect 58
  invoke(Lparse_type)
2:
  leave

// A function, constructor, union or intersection type.
Ltype_plain:
  entry
  cmp K,TOK_NAME
  ne 11f
  parse_word Ltype_abstract
  ne 4f
  ld(B,S,TOK_START)
  invoke(Lparse_peek)
  cmp A,TOK_NEW
  ne 4f
  invoke(Llex_next)
11:
  cmp K,TOK_NEW
  ne 1f
  invoke(Llex_next)
  jump 2f
1:
  ld(A,S,TOK_START)
  byte(a,A,0)
  cmp A,60
  ne 3f
2:
  invoke(Lparse_type_list)
  cmp K,40
  ne Lcompile_reject
  invoke(Lparse_group)
  cmp K,TOK_ARROW
  ne Lcompile_reject
21:
  invoke(Llex_next)
  invoke(Lparse_type)
  leave
3:
  // Only a type that starts with a group can turn out to be a function. In
  // (x): A | (B) => x and (x): (() => B) => x the arrow belongs to the value.
  cmp K,40
  ne 4f
  invoke(Ltype_parameters)
  mov R,A
  invoke(Lparse_group)
  jz(R,31f)
  cmp K,TOK_ARROW
  eq 21b
31:
  invoke(Ltype_postfix)
  jump 7f
4:
  cmp K,124
  ne 5f
  invoke(Llex_next)
5:
  cmp K,38
  ne 6f
  invoke(Llex_next)
6:
  invoke(Ltype_operand)
7:
  cmp K,124
  ne 8f
  invoke(Llex_next)
  jump 5b
8:
  cmp K,38
  ne 9f
  invoke(Llex_next)
  jump 6b
9:
  leave

// Tell the parameters of a function type from a type in parentheses.
// In: K = (
// Out: A = 1 if these can be parameters, or 0
// Preserves: P, K
Ltype_parameters:
  entry
  ld(R,S,TOK_START)
  invoke(Llex_next)
  cmp K,41
  eq 3f
  cmp K,TOK_SPREAD
  eq 3f
  cmp K,TOK_NAME
  eq 1f
  cmp K,TOK_THIS
  eq 1f
  cmp K,91
  eq 11f
  cmp K,123
  ne 2f
11:
  invoke(Lparse_group)
  jump 12f
1:
  invoke(Llex_next)
12:
  cmp K,41
  eq 3f
  cmp K,44
  eq 3f
  cmp K,58
  eq 3f
  cmp K,61
  eq 3f
  cmp K,63
  eq 3f
2:
  imm(A,0)
  jump 4f
3:
  imm(A,1)
4:
  mov P,R
  mov R,A
  invoke(Llex_next)
  mov A,R
  leave

Ltype_operand:
  entry
1:
  cmp K,TOK_NAME
  ne Ltype_literal
  typescript 11f
  type_word Lts_keyword_types
  jnz(A,Lts_keyword_type)
11:
  type_word Ltype_operators
  jz(A,Ltype_word)
  mov R,A
  invoke(Llex_next)
  // These words are plain names unless a type follows on the same line.
  ld(A,S,TOK_NL)
  jnz(A,Ltype_named)
  cmp R,6
  ne 2f
  cmp K,TOK_NAME
  eq Ltype_word
  cmp K,TOK_THIS
  eq Ltype_word
  jump Ltype_named
2:
  cmp K,91
  ne 3f
  byte(a,P,0)
  cmp A,93
  eq Ltype_named
  jump 1b
3:
  mov A,K
  minus(A,TOK_NAME)
  cmp A,TOK_STRING-TOK_NAME
  ls 1b
  mov A,K
  minus(A,TOK_THIS)
  cmp A,TOK_VOID-TOK_THIS
  ls 1b
  cmp K,TOK_IMPORT
  eq 1b
  cmp K,40
  eq 1b
  cmp K,123
  eq 1b
  cmp K,96
  eq 1b
  cmp K,45
  eq 1b
  jump Ltype_named
Lts_keyword_type:
  invoke(Llex_next)
  cmp K,TOK_NAME
  eq Ltype_named
  jump Ltype_suffix
Ltype_word:
  invoke(Llex_next)
Ltype_named:
  // x is T
  cmp K,TOK_NAME
  ne 1f
  ld(A,S,TOK_NL)
  jnz(A,1f)
  parse_word Lis_word
  ne 1f
  invoke(Llex_next)
  invoke(Lparse_type)
  leave
1:
  invoke(Ltype_reference)
  jump Ltype_suffix
Ltype_literal:
  cmp K,TOK_THIS
  eq Ltype_word
  cmp K,TOK_NUMBER
  eq Ltype_consume
  cmp K,TOK_STRING
  eq Ltype_consume
  cmp K,TOK_VOID
  eq Ltype_consume
  mov A,K
  minus(A,TOK_NULL)
  cmp A,TOK_FALSE-TOK_NULL
  ls Ltype_consume
  cmp K,45
  ne 1f
  invoke(Llex_next)
  ld(A,S,TOK_NL)
  jnz(A,Lcompile_reject)
  cmp K,TOK_NUMBER
  ne Lcompile_reject
  jump Ltype_consume
1:
  cmp K,96
  ne 2f
  invoke(Ltype_template)
Ltype_consume:
  invoke(Llex_next)
Ltype_suffix:
  invoke(Ltype_postfix)
  leave
2:
  cmp K,TOK_IMPORT
  ne 3f
  invoke(Ltype_import)
  invoke(Ltype_reference)
  jump Ltype_suffix
3:
  cmp K,TOK_TYPEOF
  eq 5f
  cmp K,40
  eq 4f
  cmp K,91
  eq 4f
  cmp K,123
  ne Lcompile_reject
4:
  invoke(Lparse_group)
  jump Ltype_suffix
5:
  // typeof a.b::<T>.c. A < after it compares the value.
  invoke(Llex_next)
  ld(A,S,TOK_NL)
  jnz(A,Lcompile_reject)
  cmp K,TOK_IMPORT
  ne 6f
  invoke(Ltype_import)
  jump 8f
6:
  cmp K,TOK_NAME
  eq 7f
  cmp K,TOK_KEYWORD
  lo Lcompile_reject
7:
  invoke(Llex_next)
8:
  invoke(Ltype_members)
  typescript 81f
  ld(A,S,TOK_NL)
  jnz(A,81f)
  cmp K,TOK_LE
  eq 81f
  invoke(Lparse_type_list)
81:
  cmp K,58
  ne Ltype_suffix
  byte(a,P,0)
  cmp A,58
  ne Ltype_suffix
  invoke(Lparse_type_arguments)
  jump 8b

// import("module")
Ltype_import:
  entry
  invoke(Llex_next)
  cmp K,40
  ne Lcompile_reject
  invoke(Lparse_group)
  leave

// The rest of a reference: .b.c<T>
Ltype_reference:
  entry
  invoke(Ltype_members)
  ld(A,S,TOK_NL)
  jnz(A,1f)
  cmp K,TOK_LE
  eq 1f
  invoke(Lparse_type_list)
1:
  leave

Ltype_members:
  entry
1:
  cmp K,46
  ne 3f
  invoke(Llex_next)
  cmp K,TOK_NAME
  eq 2f
  cmp K,TOK_KEYWORD
  lo Lcompile_reject
2:
  invoke(Llex_next)
  jump 1b
3:
  leave

// T[] and T[K]
Ltype_postfix:
  entry
1:
  cmp K,91
  ne 2f
  ld(A,S,TOK_NL)
  jnz(A,2f)
  invoke(Lparse_group)
  jump 1b
2:
  leave

// ::<T> starting at its first colon.
Lparse_type_arguments:
  entry
  plus(P,1)
  invoke(Llex_next)
  ld(A,S,TOK_START)
  byte(a,A,0)
  cmp A,60
  ne Lcompile_reject
  invoke(Lparse_group)
  leave

// A non-null assertion or type arguments after an expression.
// Out: A = 1 if one was skipped
erased Lparse_erased_suffix,ERASED_TYPE
  entry
  cmp K,33
  ne 1f
  ld(A,S,TOK_NL)
  jnz(A,3f)
  invoke(Llex_next)
  jump 2f
1:
  cmp K,58
  ne 4f
  byte(a,P,0)
  cmp A,58
  ne 3f
  invoke(Lparse_type_arguments)
2:
  imm(A,1)
  leave
3:
  imm(A,0)
  leave
4:
  typescript 3b
  ld(A,S,TOK_START)
  byte(a,A,0)
  cmp A,60
  ne 3b
  addr(C,Lts_arguments)
  invoke(Lparse_try)
  leave

// Look for a type declaration or an abstract class. Each was a syntax error
// before, so programs that use these words as names keep their meaning.
// Out: A = 1 for type, 2 for interface, 3 for an abstract class or 0
// Preserves: P, K
Lparse_type_head:
  cmp K,TOK_NAME
  ne 5f
  // Most statements start with another letter.
  ld(C,S,TOK_START)
  byte(a,C,0)
  cmp A,97
  eq 10f
  cmp A,105
  eq 10f
  cmp A,116
  ne 5f
10:
  entry
  type_word Ltype_heads
  jz(A,4f)
  mov R,A
  ld(B,S,TOK_START)
  invoke(Lparse_peek)
  jnz(D,3f)
  cmp R,3
  ne 1f
  cmp A,TOK_CLASS
  ne 3f
  jump 2f
1:
  cmp A,TOK_NAME
  ne 3f
  cmp R,1
  ne 2f
  // type as T is an expression.
  ld(B,S,TOK_START)
  imm(A,1)
  invoke(Lparse_peek_at)
  cmp A,61
  eq 2f
  cmp A,60
  ne 3f
2:
  mov A,R
  leave
3:
  imm(A,0)
4:
  leave
5:
  imm(A,0)
  ret

// In: A = 1 for type, 2 for interface
// Out: A = empty statement
erased Lparse_type_declaration,ERASED_STATEMENT
  entry
  mov R,A
  invoke(Llex_next)
  invoke(Llex_next)
  invoke(Lparse_type_list)
  cmp R,1
  ne 1f
  parse_expect 61
  invoke(Lparse_type)
  invoke(Lparse_semicolon)
  jump 3f
1:
  cmp K,TOK_EXTENDS
  ne 2f
  invoke(Lparse_type_names)
2:
  cmp K,123
  ne Lcompile_reject
  invoke(Lparse_group)
3:
  parse_node AST_EMPTY,16
  leave

// The references after extends or implements.
erased Lparse_type_names,ERASED_TYPE
  entry
1:
  invoke(Llex_next)
  cmp K,TOK_NAME
  ne Lcompile_reject
  invoke(Llex_next)
  invoke(Ltype_reference)
  cmp K,44
  eq 1b
  leave

// The type of a variable. A for-in or for-of binding cannot have one.
Lparse_variable_type:
  entry
  invoke(Lparse_annotation)
  ld(A,S,PARSE_NO_IN)
  jz(A,1f)
  cmp K,TOK_IN
  eq Lcompile_reject
  cmp K,TOK_NAME
  eq Lcompile_reject
1:
  leave

// An expression in parentheses has turned out to be the head of an arrow
// function: it has a type, a rest parameter or a trailing comma. Skip to
// the arrow. Lparse_assign then parses the head again as parameters.
// In: K = token after an item of the head
Lparse_arrow_head:
  entry
1:
  cmp K,63
  ne 2f
  invoke(Llex_next)
2:
  parse_annotation
  cmp K,61
  ne 3f
  invoke(Llex_next)
  invoke(Lparse_assign_in)
3:
  cmp K,44
  ne 5f
  invoke(Llex_next)
  cmp K,41
  eq 5f
  cmp K,TOK_SPREAD
  ne 4f
  invoke(Lparse_spread_item)
  jump 1b
4:
  invoke(Lparse_assign_in)
  jump 1b
5:
  parse_expect 41
  parse_annotation
  cmp K,TOK_ARROW
  ne Lcompile_reject
  leave

// K is a colon after a closing parenthesis. Skip the return type of an arrow
// function unless the colon belongs to a conditional or a case.
// Preserves: A, which an operator before the parentheses still reads
Lparse_arrow_type:
  byte(b,P,0)
  cmp B,58
  eq 1f
  ld(B,S,PARSE_NO_IN)
  mask(B,NO_IN_COLON)
  jnz(B,2f)
  entry
  mov R,A
  invoke(Lparse_annotation)
  cmp K,TOK_ARROW
  ne Lcompile_reject
  jump 3f
2:
  typescript 1f
  entry
  mov R,A
  addr(C,Lts_conditional)
  invoke(Lparse_look)
  jz(A,3f)
  invoke(Lparse_annotation)
3:
  mov A,R
  leave
1:
  ret

// Tell async <T>(x) => x from comparisons with a variable named async.
// In: K = async, R = its start. The next token is <.
// Out: A = 1 for an arrow function, or 0
// Preserves: P, K
Lparse_async_generic:
  entry
  keep(R,R)
  imm(R,0)
  invoke(Llex_next)
1:
  invoke(Llex_next)
  cmp K,62
  eq 3f
  cmp K,TOK_CONST
  eq 4f
  cmp K,TOK_NAME
  ne 5f
  invoke(Llex_next)
  cmp K,44
  eq 1b
  cmp K,TOK_EXTENDS
  eq 4f
  cmp K,61
  eq 4f
  cmp K,TOK_NAME
  ne 2f
  ld(A,S,TOK_NL)
  jz(A,4f)
  jump 5f
2:
  cmp K,62
  ne 5f
3:
  invoke(Llex_next)
  cmp K,40
  ne 5f
  invoke(Lparse_group)
  cmp K,TOK_ARROW
  eq 4f
  cmp K,58
  ne 5f
  ld(A,S,PARSE_NO_IN)
  mask(A,NO_IN_COLON)
  jnz(A,5f)
4:
  imm(R,1)
5:
  take(P,K)
  invoke(Llex_next)
  mov A,R
  leave

// Skip the modifiers of a class member. A word without a key after it on the
// same line is the key itself.
// Out: A = last modifier (index in Ltype_modifiers), with
//   MODIFIER_SEEN_ABSTRACT added after abstract
// In: A = last modifier so far
erased Lparse_modifiers,ERASED_MODIFIER
  entry
  mov R,A
1:
  cmp K,TOK_NAME
  ne 4f
  type_word Ltype_modifiers
  jz(A,4f)
  cmp A,MODIFIER_ACCESS
  hs 2f
  imm(A,MODIFIER_ACCESS)
2:
  keep(A,A)
  ld(B,S,TOK_START)
  invoke(Lparse_peek)
  mov B,A
  take(A,C)
  jnz(D,4f)
  cmp B,91
  eq 3f
  cmp B,42
  eq 3f
  cmp B,TOK_PRIVATE
  eq 3f
  cmp B,TOK_KEYWORD
  hs 3f
  minus(B,TOK_NAME)
  cmp B,TOK_STRING-TOK_NAME
  hi 4f
3:
  mov B,R
  mask(B,7)
  cmp A,B
  ls Lcompile_reject
  mask(R,MODIFIER_SEEN_ABSTRACT)
  bits(R,A)
  cmp A,MODIFIER_ABSTRACT
  ne 31f
  imm(R,MODIFIER_SEEN_ABSTRACT+MODIFIER_ABSTRACT)
31:
  invoke(Llex_next)
  jump 1b
4:
  mov A,R
  leave

// What can follow the key of a class member: ? or !, then type parameters or
// a field type.
// Out: K = ( for a method, A = 1 if the member can only be a field or an
//   optional method
erased Lparse_member_type,ERASED_TYPE
  entry
  imm(R,0)
  cmp K,63
  ne 1f
  invoke(Llex_next)
  imm(R,1)
  jump 2f
1:
  cmp K,33
  ne 2f
  invoke(Llex_next)
  cmp K,40
  eq Lcompile_reject
  cmp K,60
  eq Lcompile_reject
  imm(R,1)
2:
  cmp K,60
  ne 3f
  invoke(Lparse_group)
  cmp K,40
  ne Lcompile_reject
  jump 4f
3:
  cmp K,58
  ne 4f
  invoke(Lparse_annotation)
  cmp K,40
  eq Lcompile_reject
  imm(R,1)
4:
  mov A,R
  leave

// The same for an object literal, where only methods have types.
Lparse_method_type:
  cmp K,60
  eq 1f
  cmp K,63
  eq 1f
  ret
1:
  entry
  invoke(Lparse_member_type)
  cmp K,40
  ne Lcompile_reject
  leave

// Skip an abstract class member.
erased Lparse_erased_member,ERASED_MEMBER
  entry
  cmp K,TOK_NAME
  ne 1f
  type_word Ltype_accessors
  jz(A,3f)
  invoke(Llex_next)
  ld(A,S,TOK_NL)
  jnz(A,4f)
1:
  cmp K,91
  ne 2f
  invoke(Lparse_group)
  jump 4f
2:
  mov A,K
  minus(A,TOK_NAME)
  cmp A,TOK_STRING-TOK_NAME
  ls 3f
  cmp K,TOK_PRIVATE
  eq 3f
  // The accessor word itself can be the key.
  cmp K,TOK_KEYWORD
  lo 4f
3:
  invoke(Llex_next)
4:
  cmp K,63
  ne 5f
  invoke(Llex_next)
5:
  invoke(Lparse_type_list)
  cmp K,40
  ne 6f
  invoke(Lparse_group)
6:
  parse_annotation
  invoke(Lparse_semicolon)
  leave

// Skip a type-only import or export specifier. The word type can also be
// the name: { type }, { type as x } and { type as as }.
// Out: A = 1 if one was skipped, or 0 with K unchanged
erased Lparse_type_specifier,ERASED_SPECIFIER
  entry
  cmp K,TOK_NAME
  ne 5f
  parse_word Limport_type_word
  ne 5f
  ld(R,S,TOK_START)
  invoke(Llex_next)
  cmp K,44
  eq 4f
  cmp K,125
  eq 4f
  parse_word Las_word
  ne 1f
  invoke(Llex_next)
  cmp K,44
  eq 3f
  cmp K,125
  eq 3f
  parse_word Las_word
  ne 4f
  invoke(Llex_next)
  cmp K,44
  eq 4f
  cmp K,125
  eq 4f
  jump 2f
1:
  invoke(Lparse_module_name)
  parse_word Las_word
  ne 3f
  invoke(Llex_next)
2:
  invoke(Lparse_module_name)
3:
  imm(A,1)
  leave
4:
  mov P,R
  invoke(Llex_next)
5:
  imm(A,0)
  leave

// Skip the clause of import type or export type after the word type. No
// module is loaded.
// In: K = token after type
// Out: A = empty statement
erased Lparse_type_import,ERASED_STATEMENT
  entry
  cmp K,TOK_NAME
  ne 1f
  invoke(Llex_next)
  cmp K,44
  ne Lparse_type_from
  invoke(Llex_next)
1:
  cmp K,123
  ne Lparse_type_star
  invoke(Lparse_group)
  jump Lparse_type_from
Lparse_type_star:
  parse_expect 42
  parse_word Las_word
  ne Lcompile_reject
2:
  invoke(Llex_next)
  invoke(Lparse_module_name)
Lparse_type_from:
  parse_word Lfrom_word
  ne Lcompile_reject
  invoke(Llex_next)
  cmp K,TOK_STRING
  ne Lcompile_reject
  invoke(Llex_next)
  cmp K,TOK_WITH
  ne Lparse_type_end
  invoke(Llex_next)
  cmp K,123
  ne Lcompile_reject
  invoke(Lparse_group)
Lparse_type_end:
  invoke(Lparse_semicolon)
  parse_node AST_EMPTY,16
  leave
erased Lparse_type_export,ERASED_STATEMENT
  entry
  cmp K,123
  ne 1f
  invoke(Lparse_group)
  parse_word Lfrom_word
  eq Lparse_type_from
  jump Lparse_type_end
1:
  parse_expect 42
  parse_word Las_word
  eq 2b
  jump Lparse_type_from

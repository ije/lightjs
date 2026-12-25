// 1 space, 2 line break, 3 identifier start, 4 digit, 5 single punctuator,
// 6 operator, 7 quote, 8 slash, 9 dot, 10 end of source.
Llex_class:
  .byte 10,0,0,0,0,0,0,0,0,1,2,1,1,2,0,0
  .byte 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
  .byte 1,6,7,0,3,6,6,7,5,5,6,6,5,6,9,8
  .byte 4,4,4,4,4,4,4,4,4,4,5,5,6,6,6,6
  .byte 5,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3
  .byte 3,3,3,3,3,3,3,3,3,3,3,5,0,5,6,3
  .byte 5,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3
  .byte 3,3,3,3,3,3,3,3,3,3,3,5,6,5,5,0
  .space 128
// Binary operator precedence by token, 0 for other tokens.
Llex_precedence:
  .space 37
  .byte 10,5,0,0,0,10,9,0,9,0,10
  .space 12
  .byte 7,0,7
  .space 31
  .byte 4
  .space 29
  .byte 3
  .space 33
  .byte 1,2,1,6,6,6,6,7,7,11,8,8,8
  .space 85
Llex_keyword_list:
  .short TOK_VAR
  .asciz "var"
  .short TOK_IF
  .asciz "if"
  .short TOK_ELSE
  .asciz "else"
  .short TOK_FOR
  .asciz "for"
  .short TOK_WHILE
  .asciz "while"
  .short TOK_DO
  .asciz "do"
  .short TOK_BREAK
  .asciz "break"
  .short TOK_CONTINUE
  .asciz "continue"
  .short TOK_NEW
  .asciz "new"
  .short TOK_TYPEOF
  .asciz "typeof"
  .short TOK_VOID
  .asciz "void"
  .short TOK_DELETE
  .asciz "delete"
  .short TOK_IN
  .asciz "in"
  .short TOK_INSTANCEOF
  .asciz "instanceof"
  .short TOK_THROW
  .asciz "throw"
  .short TOK_LET
  .asciz "let"
  .short TOK_CONST
  .asciz "const"
  .short TOK_TRY
  .asciz "try"
  .short TOK_CATCH
  .asciz "catch"
  .short TOK_FINALLY
  .asciz "finally"
  .short TOK_SWITCH
  .asciz "switch"
  .short TOK_CASE
  .asciz "case"
  .short TOK_DEFAULT
  .asciz "default"
  .short TOK_CLASS
  .asciz "class"
  .short TOK_EXTENDS
  .asciz "extends"
  .short TOK_SUPER
  .asciz "super"
  .short TOK_WITH
  .asciz "with"
  .short TOK_YIELD
  .asciz "yield"
  .short TOK_AWAIT
  .asciz "await"
  .short TOK_IMPORT
  .asciz "import"
  .short TOK_EXPORT
  .asciz "export"
  .short TOK_DEBUGGER
  .asciz "debugger"
  .short TOK_UNSUPPORTED
  .asciz "enum"
  // Names with restrictions in strict code.
  .short 3
  .asciz "implements"
  .short 3
  .asciz "interface"
  .short 3
  .asciz "package"
  .short 3
  .asciz "private"
  .short 3
  .asciz "protected"
  .short 3
  .asciz "public"
  .short 3
  .asciz "static"
// Only these words can have special meaning in a preparsed script function.
Llex_lazy_keywords:
  .short TOK_FUNCTION
  .asciz "function"
  .short TOK_RETURN
  .asciz "return"
  .short TOK_THIS
  .asciz "this"
  .short TOK_NULL
  .asciz "null"
  .short TOK_TRUE
  .asciz "true"
  .short TOK_FALSE
  .asciz "false"
  .short 1
  .asciz "eval"
  .short 2
  .asciz "arguments"
  .short 0
// More words for the types of its parameters.
Llex_type_keywords:
  .short TOK_TYPEOF
  .asciz "typeof"
  .short TOK_VOID
  .asciz "void"
  .short TOK_NEW
  .asciz "new"
  .short TOK_EXTENDS
  .asciz "extends"
  .short TOK_IMPORT
  .asciz "import"
  .short 0
.p2align 2

// Add the keywords of types to the name table of a preparsed function.
// Preserves: P, K, S, R
Llex_enter_type_keywords:
  entry
  keep(P,K)
  addr(P,Llex_type_keywords)
  jump 1f

// Enter keywords in the name table.
Llex_keywords:
  entry
  keep(P,K)
  addr(P,Llex_keyword_list)
  ld(B,S,EVAL_SITE)
  jz(B,1f)
  ld(B,B,-16)
  cmp B,-5
  ne 1f
  ld(B,S,EVAL_BLOCK)
  jnz(B,1f)
  addr(P,Llex_lazy_keywords)
1:
  ld16(a,P,0)
  jz(A,2f)
  plus(P,2)
  keep(A,A)
  st(P,S,TOK_START)
  byte(k,P,0)
  invoke(Llex_name)
  ld(B,S,TOK_VALUE)
  take(A,C)
  cmp A,3
  hi 3f
  st32(a,B,NAME_STRICT)
  eq 4f
  mov C,A
  shlq(C,3)
  plus(C,S)
  st(B,C,EVAL_NAME-8)
4:
  imm(A,TOK_NAME)
3:
  st32(a,B,NAME_TOKEN)
  cmp A,TOK_LET
  eq 32f
  cmp A,TOK_YIELD
  ne 31f
32:
  imm(A,3)
  st32(a,B,NAME_STRICT)
31:
  plus(P,1)
  jump 1b
2:
  take(P,K)
  leave

// Read the next token into K.
// In: P = source cursor
// Out: K = token, P = source after it, TOK_START, TOK_VALUE and TOK_NL
//   describe it
// Clobbers: A, B, C, D, E, F, G, H, T, J
// Preserves: S, R
Llex_next:
  ld(A,S,ANALYSIS)
  jnz(A,Llex_record)
Llex_token:
  st(P,S,TOK_PREV_END)
  imm(A,0)
  st(A,S,TOK_NL)
Llex_skip:
  addr(B,Llex_class)
1:
  byte(k,P,0)
  byte(a,B,K)
  cmp A,1
  eq 2f
  cmp A,2
  ne 3f
  st(P,S,TOK_NL)
2:
  plus(P,1)
  jump 1b
3:
  st(P,S,TOK_START)
  cmp A,5
  ne 1f
  plus(P,1)
  ret
1:
  cmp A,3
  eq Llex_ascii_name
  cmp A,6
  eq Llex_operator
  cmp A,4
  eq Llex_number
  cmp A,7
  eq Llex_string
  cmp A,8
  eq Llex_slash
  cmp A,9
  ne 1f
  // A dot starts a number when a digit follows.
  byte(a,P,1)
  cmp A,48
  lo 2f
  cmp A,57
  ls Llex_decimal
2:
  cmp A,46
  ne 3f
  byte(a,P,2)
  cmp A,46
  ne Lcompile_reject
  plus(P,3)
  imm(K,TOK_SPREAD)
  ret
3:
  plus(P,1)
  ret
1:
  cmp K,128
  hs Llex_wide
  cmp K,92
  eq Llex_name
  cmp K,35
  ne 3f
  byte(a,P,1)
  cmp A,33
  ne 11f
  ld(A,S,SOURCE)
  cmp P,A
  ne Lcompile_reject
  jump Llex_line_comment
11:
  cmp A,128
  hs 12f
  cmp A,92
  eq 12f
  addr(B,Llex_class)
  plus(B,A)
  byte(a,B,0)
  cmp A,3
  ne Lcompile_reject
12:
  entry
  // Include # in the interned spelling so ordinary names never collide.
  invoke(Llex_name)
  ld32(b,A,NAME_LENGTH)
  cmp B,1
  eq Lcompile_reject
  imm(K,TOK_PRIVATE)
  leave
3:
  cmp A,10
  ne Lcompile_reject
  imm(K,TOK_EOF)
  ret
// A non-ASCII space, line terminator or name start.
Llex_wide:
  entry
  mov A,P
  invoke(Lspace_utf8)
  jz(B,1f)
  mov P,A
  cmp B,1
  ne 2f
  st(P,S,TOK_NL)
2:
  invoke(Llex_skip)
  leave
1:
  invoke(Llex_name)
  leave

.macro lex_line_break hit
  cmp A,10
  eq \hit
  cmp A,13
  eq \hit
  cmp A,226
  ne 990f
  byte(b,P,1)
  cmp B,128
  ne 990f
  byte(b,P,2)
  minus(B,168)
  cmp B,1
  ls \hit
990:
.endm

Llex_slash:
  byte(a,P,1)
  cmp A,47
  ne 2f
Llex_line_comment:
1:
  plus(P,1)
  byte(a,P,0)
  cmp A,0
  eq Llex_skip
  lex_line_break Llex_skip
  jump 1b
2:
  cmp A,42
  ne 4f
  plus(P,2)
3:
  byte(a,P,0)
  cmp A,0
  eq Lcompile_reject
  lex_line_break 5f
  plus(P,1)
  cmp A,42
  ne 3b
  byte(a,P,0)
  cmp A,47
  ne 3b
  plus(P,1)
  jump Llex_skip
5:
  st(P,S,TOK_NL)
  plus(P,1)
  jump 3b
4:
  plus(P,1)
  cmp A,61
  ne 6f
  plus(P,1)
  st(K,S,TOK_VALUE)
  imm(K,TOK_ASSIGN_OP)
6:
  ret

#include "parser_lexer_names.inc"
#include "parser_lexer_literals.inc"

// K is the first character at P.
Llex_operator:
  plus(P,1)
  byte(a,P,0)
  cmp K,61
  ne 1f
  cmp A,62
  ne 2f
  plus(P,1)
  imm(K,TOK_ARROW)
  ret
2:
  cmp A,61
  ne Llex_operator_done
  plus(P,1)
  imm(K,TOK_EQ)
  byte(a,P,0)
  cmp A,61
  ne Llex_operator_done
  plus(P,1)
  imm(K,TOK_SEQ)
  ret
1:
  cmp K,33
  ne 1f
  cmp A,61
  ne Llex_operator_done
  plus(P,1)
  imm(K,TOK_NE)
  byte(a,P,0)
  cmp A,61
  ne Llex_operator_done
  plus(P,1)
  imm(K,TOK_SNE)
  ret
1:
  cmp K,60
  ne 1f
  cmp A,33
  ne 21f
  byte(b,P,1)
  cmp B,45
  ne Llex_operator_done
  byte(b,P,2)
  cmp B,45
  eq 22f
  ret
21:
  cmp A,61
  ne 2f
  plus(P,1)
  imm(K,TOK_LE)
  ret
2:
  cmp A,60
  ne Llex_operator_done
  plus(P,1)
  imm(K,TOK_SHL)
  jump Llex_compound
1:
  cmp K,62
  ne 1f
  cmp A,61
  ne 2f
  plus(P,1)
  imm(K,TOK_GE)
  ret
2:
  cmp A,62
  ne Llex_operator_done
  plus(P,1)
  imm(K,TOK_SAR)
  byte(a,P,0)
  cmp A,62
  ne Llex_compound
  plus(P,1)
  imm(K,TOK_SHR)
  jump Llex_compound
1:
  cmp K,43
  ne 1f
  cmp A,43
  ne Llex_compound
  plus(P,1)
  imm(K,TOK_INC)
  ret
1:
  cmp K,45
  ne 1f
  cmp A,45
  ne Llex_compound
  plus(P,1)
  imm(K,TOK_DEC)
  byte(b,P,0)
  cmp B,62
  ne Llex_operator_done
  // An HTML close comment must be the first token on a line.
  ld(B,S,TOK_NL)
  jnz(B,22f)
  ld(B,S,TOK_PREV_END)
  ld(C,S,SOURCE)
  cmp B,C
  ne Llex_operator_done
22:
  ld(B,S,MODULE_CURRENT)
  jz(B,Llex_line_comment)
  ld(B,S,EVAL_SITE)
  jnz(B,Llex_line_comment)
  ret
1:
  cmp K,42
  ne 1f
  cmp A,42
  ne Llex_compound
  plus(P,1)
  imm(K,TOK_POW)
  jump Llex_compound
1:
  cmp K,38
  ne 1f
  cmp A,38
  ne Llex_compound
  plus(P,1)
  imm(K,TOK_AND)
  jump Llex_compound
1:
  cmp K,124
  ne 1f
  cmp A,124
  ne Llex_compound
  plus(P,1)
  imm(K,TOK_OR)
  jump Llex_compound
1:
  cmp K,63
  ne Llex_compound
  cmp A,63
  ne 1f
  plus(P,1)
  imm(K,TOK_NULLISH)
  jump Llex_compound
1:
  cmp A,46
  ne Llex_operator_done
  // ?. unless a digit follows.
  byte(a,P,1)
  minus(A,48)
  cmp A,9
  ls Llex_operator_done
  plus(P,1)
  imm(K,TOK_OPTIONAL)
  ret
Llex_compound:
  // A following = makes a compound assignment.
  cmp K,63
  eq Llex_operator_done
  byte(a,P,0)
  cmp A,61
  ne Llex_operator_done
  plus(P,1)
  st(K,S,TOK_VALUE)
  imm(K,TOK_ASSIGN_OP)
Llex_operator_done:
  ret

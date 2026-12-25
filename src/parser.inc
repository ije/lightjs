// Source to AST. P is the source cursor, K the token, J the cursor in the
// zeroed arena and S the script state. Node parsers return the node in A.
// A..H and T are scratch. entry/leave preserve R across recursive calls.
// Early errors use Lcompile_reject. Resource limits use Lcompile_limit.

.macro parse_alloc size
  mov A,J
  plus(J,\size)
.endm
.macro parse_expect token
  cmp K,\token
  ne Lcompile_reject
  invoke(Llex_next)
.endm
.macro parse_node kind,size
  imm(A,\kind)
  imm(B,\size)
  invoke(Lparse_new_node)
.endm

// Compare the token's source text with a word.
.macro parse_word word
  addr(A,\word)
  ld(B,S,TOK_START)
  invoke(Lmodule_spelling)
.endm

// Go to NONE unless the source is TypeScript. Clobbers: B
.macro typescript none
  ld(B,S,ANALYSIS)
  jz(B,\none)
  ld32(b,B,ANALYSIS_FLAGS)
  mask(B,ANALYSIS_TYPESCRIPT)
  jz(B,\none)
.endm
// Define NAME, which runs NAME_skip and marks what that skipped as types.
.macro erased name,kind
\name:
  entry
  ld(C,S,TOK_START)
  keep(C,C)
  invoke(\name\()_skip)
  take(C,D)
  imm(D,\kind)
  invoke(Lanalysis_erase)
  leave
\name\()_skip:
.endm

#include "parser_lexer.inc"
#include "parser_type.inc"
#include "parser_scope.inc"
#include "parser_statements.inc"
#include "parser_class.inc"
#include "parser_function.inc"
#include "parser_expr.inc"
#include "parser_primary.inc"

// AST to bytecode. J advances through the output. GEN_TEMP is the next free
// register above the locals. GEN_MAX_REG tracks the frame size.
// Lgen_expr and Lgen_statement take a node in A and save it in R. Their
// branches share that frame. Calls can clobber A..H and T.

.macro gen_op op
  imm(A,\op)
  st16(a,J,0)
  plus(J,2)
.endm

// The bytecode offset orders initializers and closure expressions even
// in patterns where the source order differs from the evaluation order.
.macro gen_position
  mov C,J
  ld(D,S,GEN_CODE_BASE)
  minus(C,D)
  bits(C,VAR_READY)
.endm

// The table of source positions after the bytecode lets an error find its
// place. Each entry has two varints: the distance in bytecode units and the
// zigzag distance in source bytes from the entry before. The first position
// is relative to the start of the function.
#define GEN_PLACES    (ARENA_SIZE-ARENA_PLACES) // arena offset
#define PLACES_END    0         // next free byte
#define PLACES_PC     8
#define PLACES_POS    16
#define PLACES_SIZE   24
#define PLACES_LIMIT  (ARENA_PLACES-16) // an entry has at most 10 bytes
// Record the source position of a node for the instruction that follows.
.macro gen_at node
  ld32(a,\node,AST_POS)
  invoke(Lgen_place)
.endm

.macro gen_check_ready var,miss
  ld32(d,\var,VAR_HOME)
  imm(E,VAR_READY)
  cmp D,E
  lo \miss
  ld(E,\var,VAR_FN)
  ld(F,S,PARSE_FN)
  cmp E,F
  eq 981f
  ld32(g,\var,VAR_WHERE)
  cmp G,WHERE_CONTEXT
  ne \miss
  ld(G,F,FUNC_PARENT)
  cmp E,G
  ne \miss
  ld32(g,F,FUNC_CREATED)
  cmp G,D
  ls \miss
981:
.endm

// GEN_LOOP points to the innermost stack record. Each keep pushes two
// words. gen_loop_begin, Lgen_unwind and gen_bind_begin push in reverse order.
#define CONTROL_PARENT       0
#define CONTROL_BREAKS       8
#define CONTROL_CONTINUES   16
#define CONTROL_LABELS      24  // outermost AST_LABEL
#define CONTROL_KIND        32
#define CONTROL_DISCRIMINANT 40 // switch
#define CONTROL_SIZE        48

// A cleanup reuses the jump chains. The token register follows the value.
#define CONTROL_CLEANUP     CONTROL_BREAKS
#define CONTROL_VALUE       CONTROL_CONTINUES
#define CONTROL_EXITS       40  // linked list of finally destinations

// Lgen_find relies on loop and switch coming first, in this order.
#define CONTROL_LOOP         0
#define CONTROL_SWITCH       1
#define CONTROL_LABEL        2
#define CONTROL_FINALLY      3
#define CONTROL_PATTERN      4

// Lgen_goto actions. Subtracting AST_BREAK gives 0 for break and 1 for continue.
.if AST_CONTINUE-AST_BREAK != 1
  .error "Lgen_find requires consecutive break and continue nodes"
.endif
#define CONTROL_RETURN       2

// Lgen_goto allocates one entry per (target, action) below GEN_EXIT_POS.
// Lgen_unwind dispatches the entries in token order.
#define CONTROL_EXIT_NEXT    0
#define CONTROL_EXIT_TARGET  8
#define CONTROL_EXIT_ACTION 16
#define CONTROL_EXIT_SIZE   24
#define CONTROL_TOKEN_NORMAL     0
#define CONTROL_TOKEN_THROW      1
#define CONTROL_TOKEN_FIRST_EXIT 2

.macro gen_loop_begin kind=CONTROL_LOOP
  imm(A,\kind)
  imm(B,0)
  keep(A,B)
  ld(A,S,GEN_LABELS)
  st(B,S,GEN_LABELS)
  keep(B,A)
  ld(A,S,GEN_LOOP)
  keep(A,B)
  mov A,SP
  st(A,S,GEN_LOOP)
.endm
.macro gen_loop_enter
#ifdef __x86_64__
  invoke(Lgen_clear_temps)
#endif
  gen_loop_begin
.endm
.macro gen_loop_end
  take(A,B)
  st(A,S,GEN_LOOP)
  mov A,B
  invoke(Lgen_chain)
  plus(SP,CONTROL_SIZE-16)
.endm

#include "gen_function.inc"
#include "gen_emit.inc"
#include "gen_statements.inc"
#include "gen_control.inc"
#include "gen_bindings.inc"
#include "gen_expr.inc"
#include "gen_assign.inc"
#include "gen_call.inc"
#include "gen_literals.inc"
#include "gen_text.inc"

// Nodes hold next, operation, operand, min, max, lazy and capture index.
// An alternative joins two independent lists. A group owns a nested list.
#define REGEXP_CHAR 0
#define REGEXP_ANY 1
#define REGEXP_SET 2
#define REGEXP_NOTSET 3
#define REGEXP_DIGIT 4
#define REGEXP_WORD 6
#define REGEXP_SPACE 8
#define REGEXP_REF 10
#define REGEXP_START 11
#define REGEXP_END 12
#define REGEXP_BOUND 13
#define REGEXP_NOTBOUND 14
#define REGEXP_BUFFER_START 15
#define REGEXP_BUFFER_END 16
#define REGEXP_SOFT_END 17
#define REGEXP_GROUP 18
#define REGEXP_AHEAD 19
#define REGEXP_NEGATIVE 20
#define REGEXP_OR 21
#define REGEXP_BEHIND 22
#define REGEXP_NOTBEHIND 23
#define REGEXP_FIXED_CAPTURE 24
#define REGEXP_REVERSE 256
#define REGEXP_TAIL 128 // field of the pattern with its steps from the end
#define REGEXP_FOLDS 136 // bits to ignore in the units of the literal
#define REGEXP_OTHERS 144 // blocks above ASCII that belong to the bitmap at 56
#define REGEXP_LITERAL 152 // last units of the required literal, up to four
#define REGEXP_FOLLOW 160 // set if the bitmap has the units behind the literal
#define REGEXP_PART 168 // 32 bits each: end of the last part of an input that became a string, in
                        // bytes, and what the parts behind it paid for the next way, see part_far
#define REGEXP_HEADER 176
#define REGEXP_FORMS 8 // more than the characters of one case class
#define REGEXP_TAIL_BYTES 2048 // decoded input that a replacement refers to
// Only appear inside sets.
#define REGEXP_EMOJI 20
#define REGEXP_STRINGS 21
#define REGEXP_PROPERTY 22
#define REGEXP_INTERSECT 24
#define REGEXP_SUBTRACT 25

// These atoms consume at most one match and leave no choice point.
.macro regexp_fixed_atom node,no
  ld(A,\node,8)
  cmp A,REGEXP_GROUP
  hs \no
  cmp A,REGEXP_SET
  ne 91f
  ld(A,\node,48)
  cmp A,0
  ne \no
91:
  ld(A,\node,24)
  cmp A,1
  ne \no
  ld(A,\node,32)
  cmp A,1
  ne \no
.endm
#ifdef __aarch64__
#define rx_unit(a,b) ldrh w##a,[b]
#else
#define rx_unit(a,b) movzx q##a,word ptr [b]
#endif

// A and B are the original pattern and flags. C is the end of a literal in the
// source, or 0.
Lregexp_compile:
  entry
  keep(P,K)
  regexp_alloc K,REGEXP_HEADER,D,E
  st(A,K,32)
  st(C,K,64)
  imm(C,0)
  st(C,K,8)
  st(C,K,16)
  st(C,K,56)
  st(C,K,72)
  st(C,K,80)
  st(C,K,88)
  st(C,K,96)
  st(C,K,104)
  st(C,K,REGEXP_TAIL)
  st(C,K,REGEXP_OTHERS)
  st(C,K,REGEXP_FOLLOW)
  st(C,K,REGEXP_PART)
  st(B,K,48)
  untag B
1:
  byte(c,B,0)
  cmp C,0
  eq 3f
  addr(D,Lregexp_letters)
  imm(E,1)
2:
  byte(f,D,0)
  cmp F,0
  eq Lregexp_bad_bad_flags
  cmp F,C
  eq 4f
  shlq(E,1)
  plus(D,1)
  jump 2b
4:
  ld(F,K,8)
  mov G,F
  mask(G,E)
  cmp G,0
  ne Lregexp_bad_bad_flags
  bits(F,E)
  mov G,F
  mask(G,REGEXP_U+REGEXP_V)
  cmp G,REGEXP_U+REGEXP_V
  eq Lregexp_bad_bad_flags
  st(F,K,8)
  plus(B,1)
  jump 1b
3:
  ld(A,K,8)
  invoke(Lregexp_flags_string)
  st(A,K,48)
  ld(A,K,32)
  invoke(Lregexp_source)
  st(A,K,24)
  ld(B,S,HEAP)
  st(B,K,104)
  ld(A,K,32)
  invoke(Lstring_units)
  mov P,A
  shlq(B,1)
  plus(B,A)
  st(B,K,40)
  // The parser may read one unit past the end. Allocating a cell can
  // align the heap, so end the pattern on a word for the release below.
  imm(E,0)
  st(E,B,0)
  plus(B,15)
  mask(B,-8)
  st(B,S,HEAP)
  regexp_alloc C,16,D,E
  imm(E,0)
  st(E,C,0)
  st(E,C,8)
  invoke(Lregexp_sequence)
  ld(B,K,40)
  cmp P,B
  ne Lregexp_bad_unmatched
  st(A,K,0)
  ld(A,K,8)
  mask(A,REGEXP_U+REGEXP_V)
  cmp A,0
  eq 1f
  ld(A,K,56)
  ld(B,K,16)
  cmp A,B
  hi Lregexp_bad_escape
1:
  ld(R,K,80)
3:
  cmp R,0
  eq 5f
  ld(B,K,72)
4:
  cmp B,0
  eq Lregexp_bad_reference
  keep(B,R)
  ld(A,R,8)
  ld(B,B,8)
  invoke(Lstring_compare)
  take(B,R)
  cmp A,0
  eq 6f
  ld(B,B,0)
  jump 4b
6:
  ld(A,B,16)
  ld(C,R,16)
  st(A,C,16)
  st(B,C,48)
  ld(R,R,0)
  jump 3b
5:
  ld(A,K,72)
  imm(B,0)
6:
  cmp A,0
  eq 7f
  ld(C,A,0)
  st(B,A,0)
  mov B,A
  mov A,C
  jump 6b
7:
  st(B,K,72)
  // Release the decoded pattern unless nodes or names follow it.
  ld(A,K,40)
  plus(A,15)
  mask(A,-8)
  ld(B,S,HEAP)
  cmp A,B
  ne 8f
  ld(A,K,104)
  st(A,S,HEAP)
8:
  // Reuse the parser's end pointer and disjunction stack for a required
  // literal or a bitmap of possible interior starts.
  imm(A,0)
  st(A,K,40)
  st(A,K,88)
  st(A,K,104)
  ld(A,K,0)
  cmp A,0
  eq 8f
  ld(B,K,8)
  ld(C,A,8)
  cmp C,REGEXP_START
  ne 9f
  mask(B,REGEXP_M)
  cmp B,0
  ne 9f
  imm(B,-1)
  st(B,K,40)
  // For a start anchor, keep the first required ASCII byte if known.
  imm(C,0)
  st(C,K,96)
  ld(A,A,0)
  cmp A,0
  eq 8f
  ld(B,A,8)
  cmp B,0
  ne 8f
  ld(C,A,16)
  cmp C,128
  hs 8f
  ld(B,A,24)
  cmp B,0
  eq 8f
  ld(B,A,56)
  mask(B,REGEXP_I)
  cmp B,0
  ne 8f
  st(C,K,96)
  jump 8f
9:
  imm(B,1)
  imm(D,0)
  invoke(Lregexp_prefix)
  ld(A,K,40)
  cmp A,0
  ne 8f
  imm(B,0)
  st(B,K,56)
  st(B,K,64)
  ld(A,K,0)
  invoke(Lregexp_first)
  cmp A,0
  ne 8f
  ld(B,K,56)
  ld(C,K,64)
  mask(B,C)
  plus(B,1)
  cmp B,0
  eq 8f
  imm(A,-2)
  st(A,K,40)
8:
#ifdef __aarch64__
  ldp B,C,[K,8]
  tst B,REGEXP_U+REGEXP_V
  ne Lregexp_edges_done
  cbnz C,Lregexp_edges_done
  // A global search for a maximal run of word characters already
  // starts and ends on word boundaries.
  tbz B,1,Lregexp_edges_done
  tbnz B,7,Lregexp_edges_done
  ldr A,[K]
  cbz A,Lregexp_edges_done
  ldr E,[A,8]
  cmp E,REGEXP_OR
  eq Lregexp_edges
  cmp E,REGEXP_START
  eq Lregexp_edges
  cmp E,REGEXP_BOUND
  ne 3f
  ldr A,[A]
  cbz A,Lregexp_edges_done
  ldr E,[A,8]
  cmp E,REGEXP_WORD
  ne Lregexp_edges_done
  b 4f
3:
  cmp E,REGEXP_REF
  hs Lregexp_edges_done
  ldr F,[A,48]
  tbz F,63,5f
  ldr C,[A]
  cbnz C,Lregexp_edges
4:
  ldp C,D,[A,24]
  cmp C,1
  ne Lregexp_edges_done
  mov C,0x7fffffff
  cmp D,C
  ne Lregexp_edges_done
  ldr F,[A,48]
  tbz F,63,Lregexp_edges_done
  ldr A,[A]
  cbz A,6f
  cmp E,REGEXP_WORD
  ne Lregexp_edges_done
  ldp C,D,[A]
  cmp C,0
  ccmp D,REGEXP_BOUND,0,EQ
  ne Lregexp_edges_done
6:
  str F,[K,88]
  b Lregexp_edges_done
5:
  // Packed ASCII literals leave the bitmap tag bit clear.
  mov F,0
  mov G,0
  mov H,0
2:
  ldp B,C,[A,8]
  cbnz B,Lregexp_edges_done
  sub B,C,1
  cmp B,126
  hi Lregexp_edges_done
  ldr B,[A,56]
  tbz B,2,4f
  orr B,C,32
  sub B,B,97
  cmp B,25
  hi 4f
  mov B,32
  lsl B,B,G
  orr H,H,B
  orr C,C,32
4:
  ldp D,E,[A,24]
  cmp D,1
  ccmp E,1,0,EQ
  ne Lregexp_edges_done
  tbnz G,6,Lregexp_edges_done
  lsl C,C,G
  orr F,F,C
  add G,G,8
  ldr A,[A]
  cbnz A,2b
  str F,[K,88]
  // The required prefix leaves the first-character bitmap unused.
  str H,[K,56]
  b Lregexp_edges_done
Lregexp_edges:
  // A greedy bitmap at either edge can be removed in one pass.
  // Keep the prefix and suffix separate to preserve alternative order.
  tbnz B,3,Lregexp_edges_done
  mov G,0
  mov H,A
  cmp E,REGEXP_OR
  ne 1f
  ldr H,[A,48]
  cbz H,Lregexp_edges_done
  ldr A,[A,16]
  cbz A,Lregexp_edges_done
  ldr E,[A,8]
  cmp E,REGEXP_START
  ne Lregexp_edges_done
1:
  cmp E,REGEXP_START
  ne 2f
  cmp H,A
  csel H,xzr,H,EQ
  ldr G,[A]
  cbz G,Lregexp_edges_done
  ldr C,[G]
  cbnz C,Lregexp_edges_done
  ldr C,[G,48]
  tbz C,63,Lregexp_edges_done
  ldr C,[G,32]
  mov D,0x7fffffff
  cmp C,D
  ne Lregexp_edges_done
  cbz H,3f
2:
  ldr C,[H,48]
  tbz C,63,Lregexp_edges_done
  ldr C,[H,32]
  mov D,0x7fffffff
  cmp C,D
  ne Lregexp_edges_done
  ldr C,[H]
  cbz C,Lregexp_edges_done
  ldp D,E,[C]
  cmp E,REGEXP_END
  ccmp D,0,0,EQ
  ne Lregexp_edges_done
3:
  regexp_alloc A,16,C,D
  stp G,H,[A]
  orr A,A,0xc000000000000000
  str A,[K,88]
Lregexp_edges_done:
#endif
  ld(A,K,40)
  cmp A,-1
  eq 1f
  invoke(Lregexp_tail)
1:
  invoke(Lregexp_program)
  mov A,K
  take(P,K)
  leave

// Tell the search what can follow the literal. Only machine code is worth it.
// In: K = pattern header
// Clobbers: A-H, T. Preserves: P, K, J, S, R
Lregexp_follow:
  ld(A,K,40)
  cmp A,0
  eq 1f
  cmp A,-2
  hs 1f
  // Other units repeat or belong to a list around this one.
  ld(B,A,32)
  cmp B,1
  ne 1f
  ld(A,A,0)
  jz(A,1f)
  entry
  imm(B,0)
  st(B,K,56)
  st(B,K,64)
  invoke(Lregexp_first)
  xorq(A,1)
  st(A,K,REGEXP_FOLLOW)
  leave
1:
  ret

// Return true if an interior match may be empty. Optional prefixes
// contribute their characters as well as those of the next atom.
Lregexp_first:
  entry
  check_stack
  mov R,A
1:
  cmp R,0
  eq 8f
  ld(A,R,8)
  cmp A,REGEXP_OR
  eq 5f
  cmp A,REGEXP_GROUP
  eq Lregexp_first_group
  cmp A,REGEXP_FIXED_CAPTURE
  eq Lregexp_first_group
  cmp A,REGEXP_REF
  eq 7f
  lo 2f
  // The matcher tests both endpoints separately.
  cmp A,REGEXP_END
  hi 6f
  ld(B,R,56)
  mask(B,REGEXP_M)
  cmp B,0
  eq 9f
  jump 6f
2:
  cmp A,REGEXP_ANY
  eq 7f
  mov C,K
  plus(C,56)
  invoke(Lregexp_start_units)
  ld(B,K,REGEXP_OTHERS)
  bits(A,B)
  st(A,K,REGEXP_OTHERS)
  jump 4f
Lregexp_first_group:
  ld(A,R,16)
  invoke(Lregexp_first)
  cmp A,0
  ne 6f
4:
  ld(A,R,24)
  cmp A,0
  ne 9f
  jump 6f
5:
  // An alternative ends its list. Visit its arms in a loop.
  imm(B,0)
  keep(B,B)
51:
  ld(A,R,16)
  invoke(Lregexp_first)
  ld(B,SP,0)
  bits(A,B)
  st(A,SP,0)
  ld(R,R,48)
  jz(R,52f)
  ld(A,R,8)
  cmp A,REGEXP_OR
  eq 51b
52:
  mov A,R
  invoke(Lregexp_first)
  take(B,C)
  bits(A,B)
  leave
6:
  ld(R,R,0)
  jump 1b
7:
  imm(A,-1)
  st(A,K,56)
  st(A,K,64)
8:
  imm(A,1)
  leave
9:
  imm(A,0)
  leave

// D bounds the width of the prefix in bytes. B is zero
// inside optional groups and alternatives, where no literal is required.
Lregexp_prefix:
  entry
  check_stack
  mov R,A
Lregexp_prefix_node:
  cmp R,0
  eq 8f
  ld(C,R,8)
  cmp C,REGEXP_OR
  eq 6f
  cmp C,REGEXP_GROUP
  eq 4f
  cmp C,REGEXP_FIXED_CAPTURE
  eq 4f
  cmp C,REGEXP_REF
  eq 7f
  hi 3f
  cmp C,0
  ne 2f
  cmp B,0
  eq 2f
  ld(A,R,24)
  cmp A,0
  eq 2f
  keep(B,D)
  invoke(Lregexp_literal)
  take(B,D)
  jnz(A,7f)
2:
  // A class with strings has no bound here.
  ld(A,R,48)
  cmp A,0
  negv 1f
  ne 7f
1:
  ld(A,R,32)
  shlq(A,1)
  ld(C,R,56)
  mask(C,REGEXP_U+REGEXP_V)
  jz(C,1f)
  shlq(A,1)
1:
  plus(D,A)
  cmp D,16
  hi 7f
3:
  ld(R,R,0)
  jump Lregexp_prefix_node
4:
  ld(A,R,32)
  cmp A,1
  hi 7f
  cmp A,0
  eq 3b
  keep(B,B)
  ld(A,R,24)
  cmp A,0
  ne 5f
  imm(B,0)
5:
  ld(A,R,16)
  invoke(Lregexp_prefix)
  take(B,C)
  cmp D,16
  ls 3b
  jump 8f
6:
  // The widest arm counts. The last one is a plain list.
  keep(D,D)
61:
  mov A,R
  jz(R,62f)
  ld(C,R,8)
  cmp C,REGEXP_OR
  ne 62f
  ld(A,R,16)
62:
  imm(B,0)
  ld(D,SP,0)
  invoke(Lregexp_prefix)
  ld(C,SP,8)
  cmp D,C
  ls 63f
  st(D,SP,8)
63:
  jz(R,64f)
  ld(C,R,8)
  cmp C,REGEXP_OR
  ne 64f
  ld(R,R,48)
  jump 61b
64:
  take(C,D)
  jump 8f
7:
  imm(D,17)
8:
  leave

// Save up to four required units for the search. It ignores the bits in which
// the characters that match a unit differ and looks for the last unit first.
// In: R = character node, D = bound of the width before it in bytes
// Out: A = 0 if the node does not match single units that are alike
// Clobbers: B-H, T. Preserves: P, K, J, S, R
Lregexp_literal:
  entry
  keep(P,J)
  keep(D,D)
  // Missing units have all bits ignored.
  imm(P,-1)
  imm(J,-1)
  st(P,SP,8)
1:
  ld(A,R,16)
  ld(B,R,56)
  mask(B,REGEXP_I)
  jnz(B,4f)
  cmp A,0xd000
  lo 5f
4:
  invoke(Lregexp_literal_unit)
  cmp A,-1
  eq 2f
5:
  shrq(P,16)
  shlq(A,48)
  bits(P,A)
  shrq(J,16)
  shlq(B,48)
  bits(J,B)
  st(R,K,40)
  ld(A,SP,8)
  plus(A,1)
  st(A,SP,8)
  ld(A,R,32)
  cmp A,1
  ne 2f
  ld(R,R,0)
  jz(R,2f)
  ld(A,R,8)
  cmp A,REGEXP_CHAR
  ne 2f
  ld(A,R,24)
  jnz(A,1b)
2:
  take(D,E)
  imm(A,0)
  cmp E,-1
  eq 3f
  st(P,K,REGEXP_LITERAL)
  st(J,K,REGEXP_FOLDS)
  shlq(E,1)
  plus(D,E)
  shlq(E,32)
  bits(D,E)
  st(D,K,96)
  imm(A,1)
3:
  take(P,J)
  leave

// In: R = character node
// Out: B = bits in which the units that match differ, A = unit with these bits
//   set, or -1 if not all of them are single units
// Clobbers: C-H, T. Preserves: P, K, J, S, R
Lregexp_literal_unit:
  ld(A,R,16)
  ld(B,R,56)
  mov C,A
  shrq(C,16)
  jnz(C,9f)
  mov C,B
  mask(C,REGEXP_U+REGEXP_V)
  jz(C,1f)
  mov C,A
  shrq(C,11)
  cmp C,27
  eq 9f
1:
  mov C,B
  mask(C,REGEXP_I)
  jz(C,4f)
  cmp A,128
  hs 3f
  // Only k and s match others above ASCII, and only in Unicode mode.
  mov C,A
  bits(C,32)
  minus(C,97)
  cmp C,25
  hi 4f
  bits(A,32)
  mask(B,REGEXP_U+REGEXP_V)
  jz(B,2f)
  cmp A,107
  eq 3f
  cmp A,115
  eq 3f
2:
  imm(B,32)
  ret
4:
  imm(B,0)
  ret
3:
  ld(A,R,16)
  ld(B,R,56)
  entry
  minus(SP,REGEXP_FORMS*8)
  mov C,SP
  invoke(Lregexp_case_forms)
  mov C,SP
  ld(D,R,16)
  imm(B,0)
2:
  ld(E,C,0)
  xorq(E,D)
  bits(B,E)
  plus(C,8)
  minus(A,1)
  jnz(A,2b)
  mov A,D
  bits(A,B)
  plus(SP,REGEXP_FORMS*8)
  leave
9:
  imm(A,-1)
  ret

// The stubs Lregexp_bad_NAME get here.
Lregexp_reject:
#ifdef __aarch64__
  stub_text x30
#else
  pop A
  stub_text A
#endif
  // Release the decoded pattern with what the parser left after it.
  ld(B,K,104)
  jz(B,1f)
  st(B,S,HEAP)
1:
  addr(B,Ltext_bad_bad_flags)
  ld(P,K,64)
  jz(P,1f)
  cmp A,B
  ne Lreject_place
  addr(A,Ltext_literal_flags)
  jump Lreject_place
1:
  cmp A,B
  ld(B,K,48)
  eq Lthrow_regexp_flags
  imm(B,-1)
  st(B,S,SYNTAX_END)
  invoke(Lerror_message)
  imm(B,SyntaxErr)
  jump Lraise_error

Lregexp_source:
  untag A
  byte(b,A,0)
  cmp B,0
  ne 1f
  addr(A,Lregexp_empty)
  imm(B,StrTag)
  bits(A,B)
  ret
1:
  ld(B,S,HEAP)
  mov C,B
  heap_end D
  minus(D,8)
  imm(E,0)
  imm(F,0)
1:
  cmp C,D
  hi Lthrow_limit
  byte(g,A,0)
  cmp G,0
  eq 6f
  plus(A,1)
  cmp G,10
  eq 4f
  cmp G,13
  eq 4f
  cmp G,226
  ne 2f
  byte(h,A,0)
  cmp H,128
  ne 2f
  byte(h,A,1)
  minus(H,168)
  cmp H,1
  hi 2f
  plus(A,2)
  cmp F,0
  ne 3f
  imm(G,92)
  put(g,C,0)
  plus(C,1)
3:
  imm(G,117)
  put(g,C,0)
  imm(G,50)
  put(g,C,1)
  put(g,C,3)
  imm(G,48)
  put(g,C,2)
  plus(C,4)
  mov G,H
  plus(G,56)
  imm(F,0)
  jump 5f
2:
  cmp F,0
  eq 2f
  imm(F,0)
  jump 5f
2:
  cmp G,92
  ne 3f
  imm(F,1)
  jump 5f
3:
  cmp G,91
  ne 3f
  imm(E,1)
3:
  cmp G,93
  ne 3f
  imm(E,0)
3:
  cmp G,47
  ne 5f
  cmp E,0
  ne 5f
4:
  cmp F,0
  ne 3f
  imm(H,92)
  put(h,C,0)
  plus(C,1)
3:
  imm(F,0)
  cmp G,47
  eq 5f
  cmp G,10
  ne 3f
  imm(G,110)
  jump 5f
3:
  imm(G,114)
5:
  put(g,C,0)
  plus(C,1)
  jump 1b
6:
  put(g,C,0)
  plus(C,1)
  st(C,S,HEAP)
  entry
  mov A,B
  invoke(Lpool_string)
  imm(B,StrTag)
  bits(A,B)
  leave

#include "regexp_alternatives.inc"
#include "regexp_compile_pattern.inc"
#include "regexp_starts.inc"
#include "regexp_program.inc"
#include "regexp_compile_escape.inc"

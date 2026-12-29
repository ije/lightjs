// A match of a pattern that ends with $ cannot start before some position.
// The compiler turns the pattern into a few steps. The matcher follows them
// back from the end of the input and searches from there. Each step stands for
// a part of the pattern and is never narrower than it, so no match is lost.
//
// Record: number of steps, 1 if there are also alternatives that start with ^,
// then the steps. Step: ASCII members, most units or REGEXP_WIDE without a
// limit, with the units that every match has in the high word, and the members
// above ASCII: 0 for none, 1 for all or the node that tests them.
#define REGEXP_STEPS 16
#define REGEXP_STEP 32
#define REGEXP_STEP_WIDTH 16
#define REGEXP_STEP_OTHERS 24
#define REGEXP_MAX_STEPS 4
#define REGEXP_WIDE 0x800000

.macro regexp_single node,no
  ld(A,\node,24)
  cmp A,1
  ne \no
  ld(A,\node,32)
  cmp A,1
  ne \no
.endm

// In: K = compiled pattern
// Out: K[REGEXP_TAIL] = record, if a start can be ruled out
// Clobbers: A-H, T. Preserves: P, K, J, S, R
Lregexp_tail:
  entry
  keep(P,J)
  ld(R,K,0)
1:
  // Look into a group that is the whole pattern.
  jz(R,9f)
  ld(A,R,8)
  cmp A,REGEXP_GROUP
  eq 2f
  cmp A,REGEXP_FIXED_CAPTURE
  ne 3f
2:
  ld(A,R,0)
  jnz(A,3f)
  regexp_single R,3f
  ld(R,R,16)
  jump 1b
3:
  // P is the arm that ends with $, or the disjunction if there are several.
  // The kept word tells if there is an arm that starts with ^.
  imm(P,0)
  keep(P,P)
  mov J,R
4:
  jz(J,8f)
  mov A,J
  ld(B,J,8)
  cmp B,REGEXP_OR
  ne 5f
  ld(A,J,16)
  jz(A,8f)
5:
  keep(A,A)
  invoke(Lregexp_starts)
  take(B,C)
  jz(A,6f)
  st(A,SP,0)
  jump 7f
6:
  mov A,B
  keep(A,A)
  invoke(Lregexp_ends)
  take(B,C)
  jz(A,8f)
  cmp P,0
  mov P,B
  eq 7f
  mov P,R
7:
  ld(A,J,8)
  cmp A,REGEXP_OR
  ne 1f
  ld(J,J,48)
  jump 4b
1:
  mov R,P
  regexp_alloc P,REGEXP_STEPS+REGEXP_STEP*(REGEXP_MAX_STEPS+1),C,D
  imm(A,0)
  st(A,P,0)
  ld(A,SP,0)
  st(A,P,8)
  mov A,R
  invoke(Lregexp_tail_list)
  st(P,K,REGEXP_TAIL)
8:
  plus(SP,16)
9:
  take(P,J)
  leave

// In: A = first node
// Out: A = 1 if the list can only match at the start of the input
// Clobbers: B. Preserves: the rest
Lregexp_starts:
  ld(B,A,8)
  cmp B,REGEXP_BUFFER_START
  eq 1f
  cmp B,REGEXP_START
  ne 2f
  ld(B,A,56)
  mask(B,REGEXP_M)
  jnz(B,2f)
1:
  imm(A,1)
  ret
2:
  imm(A,0)
  ret

// In: A = first node or 0
// Out: A = 1 if every match of the list ends at the end of the input
// Clobbers: B-H, T. Preserves: P, K, J, S, R
Lregexp_ends:
  entry
  check_stack
1:
  jz(A,9f)
  mov R,A
  ld(B,R,8)
  cmp B,REGEXP_OR
  eq 5f
2:
  ld(A,R,0)
  jz(A,3f)
  mov R,A
  jump 2b
3:
  ld(B,R,8)
  cmp B,REGEXP_BUFFER_END
  eq 8f
  cmp B,REGEXP_END
  ne 4f
  ld(A,R,56)
  mask(A,REGEXP_M)
  jz(A,8f)
  jump 9f
4:
  cmp B,REGEXP_GROUP
  eq 4f
  cmp B,REGEXP_FIXED_CAPTURE
  ne 9f
4:
  ld(A,R,24)
  jz(A,9f)
  ld(A,R,16)
  jump 1b
5:
  ld(A,R,16)
  invoke(Lregexp_ends)
  jz(A,9f)
  ld(R,R,48)
  mov A,R
  jz(A,9f)
  ld(B,R,8)
  cmp B,REGEXP_OR
  eq 5b
  jump 1b
8:
  imm(A,1)
  leave
9:
  imm(A,0)
  leave

// Add a step for each node. Groups that repeat or choose are one step.
// In: A = first node, P = record
// Clobbers: A-H, T. Preserves: P, K, J, S, R
Lregexp_tail_list:
  entry
  check_stack
  keep(J,J)
  mov R,A
1:
  jz(R,9f)
  ld(J,P,0)
  shlq(J,5)
  plus(J,P)
  plus(J,REGEXP_STEPS)
  imm(A,0)
  st(A,J,0)
  st(A,J,8)
  st(A,J,REGEXP_STEP_OTHERS)
  ld(A,R,8)
  cmp A,REGEXP_OR
  ne 2f
  mov A,R
  imm(R,0)
  invoke(Lregexp_list_width)
  invoke(Lregexp_add_step)
  jump 9f
2:
  cmp A,REGEXP_GROUP
  eq 3f
  cmp A,REGEXP_FIXED_CAPTURE
  ne 5f
3:
  regexp_single R,5f
  ld(A,R,16)
  jz(A,6f)
  ld(B,A,8)
  cmp B,REGEXP_OR
  eq 5f
  invoke(Lregexp_tail_list)
  jump 6f
5:
  invoke(Lregexp_node_width)
  invoke(Lregexp_add_step)
6:
  ld(R,R,0)
  jump 1b
9:
  take(J,A)
  leave

// In: A = units like Lregexp_node_width, J = step after the last one, P = record
// Clobbers: A-F. Preserves: G, H, T, P, K, J, S, R
Lregexp_add_step:
  entry
  jz(A,9f)
  st(A,J,REGEXP_STEP_WIDTH)
  ld(R,P,0)
  jz(R,3f)
  mov C,J
  minus(C,REGEXP_STEP)
  ld(D,C,REGEXP_STEP_WIDTH)
  plus(D,A)
  mov B,D
  low32 B
  cmp B,REGEXP_WIDE
  hs 3f
  // Neighbors with a limit are one step.
  mov A,J
  jump 5f
3:
  plus(R,1)
  st(R,P,0)
  cmp R,REGEXP_MAX_STEPS
  ls 9f
  // The end of the pattern matters most. Join the first two steps.
  mov C,P
  plus(C,REGEXP_STEPS)
  mov A,C
  plus(A,REGEXP_STEP)
  imm(D,REGEXP_WIDE)
  invoke(Lregexp_join_steps)
  imm(R,REGEXP_MAX_STEPS)
  st(R,P,0)
  mov C,P
  plus(C,REGEXP_STEPS+REGEXP_STEP)
4:
  ld(A,C,REGEXP_STEP)
  st(A,C,0)
  plus(C,8)
  cmp C,J
  lo 4b
  jump 9f
5:
  invoke(Lregexp_join_steps)
9:
  leave

// In: A = step, C = step that gets its members, D = the new width
// Clobbers: A, B, E, F. Preserves: the rest
Lregexp_join_steps:
  st(D,C,REGEXP_STEP_WIDTH)
  ld(E,A,0)
  ld(F,A,8)
  ld(B,A,REGEXP_STEP_OTHERS)
// Add the ASCII members E and F and the other members B to the step C.
Lregexp_join_members:
  ld(A,C,0)
  bits(A,E)
  st(A,C,0)
  ld(A,C,8)
  bits(A,F)
  st(A,C,8)
  jz(B,2f)
  ld(A,C,REGEXP_STEP_OTHERS)
  jz(A,1f)
  cmp A,B
  eq 2f
  imm(B,1)
1:
  st(B,C,REGEXP_STEP_OTHERS)
2:
  ret

// In: A = first node or 0, J = step that gets the members
// Out: A = most units of a match, REGEXP_WIDE without a limit
// Clobbers: B-H, T. Preserves: P, K, J, S, R
Lregexp_list_width:
  entry
  check_stack
  mov R,A
  imm(A,0)
  keep(A,A)
1:
  jz(R,9f)
  ld(A,R,8)
  cmp A,REGEXP_OR
  eq 3f
  invoke(Lregexp_node_width)
  low32 A
  ld(B,SP,0)
  plus(A,B)
  st(A,SP,0)
  ld(R,R,0)
  jump 1b
3:
  // The widest arm counts. The last one is a plain list.
  ld(A,R,16)
  invoke(Lregexp_list_width)
  ld(R,R,48)
4:
  ld(B,SP,0)
  cmp A,B
  ls 5f
  st(A,SP,0)
5:
  jz(R,9f)
  ld(A,R,8)
  cmp A,REGEXP_OR
  eq 3b
  mov A,R
  imm(R,0)
  invoke(Lregexp_list_width)
  jump 4b
9:
  take(A,B)
  cmp A,REGEXP_WIDE
  ls 1f
  imm(A,REGEXP_WIDE)
1:
  leave

// In: A = first node or 0
// Out: A = units that every match has at least, up to REGEXP_WIDE
// Clobbers: B-D, T. Preserves: the rest
Lregexp_least:
  entry
  check_stack
  keep(P,J)
  mov R,A
  imm(P,0)
1:
  jz(R,8f)
  ld(C,R,8)
  cmp C,REGEXP_OR
  eq 5f
  cmp C,REGEXP_GROUP
  eq 2f
  cmp C,REGEXP_FIXED_CAPTURE
  eq 2f
  // Assertions and references can match without input.
  cmp C,REGEXP_REF
  hs 4f
  imm(A,1)
  cmp C,REGEXP_SET
  ne 3f
  // So can a class with strings.
  ld(B,R,48)
  cmp B,0
  negv 3f
  ne 4f
  jump 3f
2:
  ld(A,R,16)
  invoke(Lregexp_least)
3:
  ld(B,R,24)
  cmp B,REGEXP_WIDE
  ls 31f
  imm(B,REGEXP_WIDE)
31:
  product A,B
  plus(P,A)
  cmp P,REGEXP_WIDE
  ls 4f
  imm(P,REGEXP_WIDE)
4:
  ld(R,R,0)
  jump 1b
5:
  // The shortest arm counts. The last one is a plain list.
  ld(A,R,16)
  invoke(Lregexp_least)
  mov P,A
6:
  ld(R,R,48)
  mov A,R
  jz(R,7f)
  ld(C,R,8)
  cmp C,REGEXP_OR
  ne 7f
  ld(A,R,16)
7:
  mov J,C
  invoke(Lregexp_least)
  cmp A,P
  hs 71f
  mov P,A
71:
  jz(R,8f)
  cmp J,REGEXP_OR
  eq 6b
8:
  mov A,P
  take(P,J)
  leave

// In: R = node, J = step that gets the members
// Out: A = most units of a match, at most REGEXP_WIDE, and in the high word
//   units that every match has. That is zero for a group.
// Clobbers: B-H, T. Preserves: P, K, J, S, R
Lregexp_node_width:
  entry
  ld(D,R,8)
  cmp D,REGEXP_REF
  lo 3f
  eq 2f
  cmp D,REGEXP_GROUP
  eq 1f
  cmp D,REGEXP_FIXED_CAPTURE
  eq 1f
  imm(A,0) // assertion
  leave
1:
  ld(A,R,16)
  invoke(Lregexp_list_width)
  imm(H,0)
  jump 7f
2:
  // A reference or a class with strings can match anything.
  imm(E,-1)
  mov F,E
  imm(B,1)
  mov C,J
  invoke(Lregexp_join_members)
  imm(A,REGEXP_WIDE)
  leave
3:
  ld(E,R,48)
  cmp E,0
  negv 4f
  ne 2b
  mov C,J
  ld(B,R,56)
  invoke(Lregexp_bitmap_add)
  imm(E,0)
  mov F,E
  jump 5f
4:
  untag E
  ld(F,E,8)
  ld(E,E,0)
5:
  // H tells if a character can take two units.
  ld(D,R,8)
  ld(G,R,56)
  mov H,G
  mask(H,REGEXP_U+REGEXP_V)
  mask(G,REGEXP_I)
  ld(A,R,16)
  imm(B,0)
  cmp D,REGEXP_DIGIT
  eq 6f
  // Only Unicode folding maps ASCII to other characters.
  jz(H,51f)
  jnz(G,53f)
51:
  cmp D,REGEXP_WORD
  eq 6f
  cmp D,REGEXP_CHAR
  ne 52f
  cmp A,128
  lo 6f
52:
  // Assume that a negated class has all of them.
  mov B,D
  mask(B,1)
  jnz(B,53f)
  mov B,R
  jz(H,6f)
53:
  imm(B,1)
6:
  mov C,J
  invoke(Lregexp_join_members)
  imm(A,1)
  jz(H,61f)
  imm(A,2)
61:
  ld(H,R,24)
  cmp H,REGEXP_WIDE
  ls 7f
  imm(H,REGEXP_WIDE)
7:
  ld(B,R,32)
  product A,B
  cmp A,REGEXP_WIDE
  ls 8f
  imm(A,REGEXP_WIDE)
8:
  shlq(H,32)
  bits(A,H)
  leave

// Search from P or from the first place that the steps allow.
Lregexp_seek:
  ld(D,K,40)
  ld(C,D,REGEXP_TAIL)
  jz(C,Lregexp_attempt)
  ld(A,D,8)
  mask(A,REGEXP_Y)
  jz(A,1f)
  ld(A,K,64)
  cmp A,RegExpSplit
  ne Lregexp_attempt
1:
  ld(B,K,8)
  cmp P,B
  hs Lregexp_attempt
  ld(A,C,8)
  jz(A,2f)
  ld(A,K,0)
  cmp P,A
  ne 2f
  invoke(Lregexp_execute)
  cmp A,0
  ne Lregexp_hit
  plus(P,2)
  ld(B,K,8)
  cmp P,B
  hs Lregexp_attempt
2:
  invoke(Lregexp_bound)
  jump Lregexp_attempt

// In: P = position in the input, K = match frame of a pattern with steps
// Out: P = position at or after it. No match starts between them.
// Clobbers: A-H, T. Preserves: K, J, S, R
Lregexp_bound:
  entry
  keep(P,J)
  st(P,K,80) // a stack overflow starts again here
  ld(J,K,40)
  ld(J,J,REGEXP_TAIL)
  ld(A,J,0)
  shlq(A,5)
  plus(J,A)
  plus(J,REGEXP_STEPS)
  ld(P,K,8)
  // The kept words are the end of the step and whether it is known exactly.
  imm(A,1)
  keep(P,A)
1:
  // J is the last step used.
  ld(A,K,40)
  ld(A,A,REGEXP_TAIL)
  plus(A,REGEXP_STEPS)
  cmp J,A
  eq 8f
  minus(J,REGEXP_STEP)
  st(P,SP,0)
2:
  // F is the first place that the step can reach.
  ld(F,SP,16)
  ld32(a,J,REGEXP_STEP_WIDTH)
  cmp A,REGEXP_WIDE
  eq 3f
  ld(B,SP,0)
  shlq(A,1)
  minus(B,A)
  cmp B,F
  ls 3f
  mov F,B
3:
  ld(D,J,0)
  ld(E,J,8)
  ld(G,J,REGEXP_STEP_OTHERS)
4:
  cmp P,F
  ls 6f
  minus(P,2)
  rx_unit(a,P)
  cmp A,128
  hs 5f
  cmp A,64
#ifdef __aarch64__
  csel C,D,E,LO
  lsr C,C,A
  tbnz C,0,4b
#else
  mov C,E
  cmovb C,D
  bt C,A
  jc 4b
#endif
  plus(P,2)
  jump 6f
5:
  cmp G,1
  eq 4b
  mov R,G
  plus(P,2)
  jz(G,6f)
  minus(P,2)
  ld(A,R,56)
  st(A,K,16)
  invoke(Lregexp_simple)
  jnz(A,51f)
  plus(P,2)
  jump 6f
51:
  minus(P,2)
  jump 2b
6:
  // Nothing matches if a step with a known end is too short.
  ld(A,SP,8)
  jz(A,7f)
  ld(A,J,REGEXP_STEP_WIDTH)
  mov B,A
  shrq(A,32)
  low32 B
  ld(C,SP,0)
  minus(C,P)
  shrq(C,1)
  cmp C,A
  ld(C,K,8)
  lo 82f
  cmp A,B
  eq 7f
  imm(A,0)
  st(A,SP,8)
7:
  ld(B,SP,16)
  cmp P,B
  hi 1b
  mov P,B
  jump 9f
82:
  mov P,C
  jump 9f
8:
  // Do not start inside a character.
  ld(B,K,8)
  cmp P,B
  hs 9f
  ld(A,K,40)
  ld(A,A,8)
  mask(A,REGEXP_U+REGEXP_V)
  jz(A,9f)
  mov D,P
  regexp_pair 9f
  mov P,D
9:
  mov A,P
  plus(SP,16)
  take(P,J)
  mov P,A
  leave

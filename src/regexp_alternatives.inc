// Arms of a disjunction that start with different characters exclude each
// other, so their order is free. Arms with the same first character keep their
// order and share it: cat|dog|cab becomes ca(?:t|b)|dog. A disjunction with
// only such arms finds the right one by its first unit, see Lrx_emit_switch.
// While arms move, each of them has an alternative of its own.
#define ALTERNATIVE_ARM 16
#define ALTERNATIVE_KEY 24    // first character of the arm after folding
#define ALTERNATIVE_COUNT 24  // number of arms if units can select them, or 0
#define ALTERNATIVE_NEXT 48
#define ALTERNATIVE_FEW 4     // so many arms stay in order unless all share a character
#define REGEXP_LEVELS 32      // nesting of shared prefixes
// Locals of the routines that build a list of alternatives. The link of the
// head is where that of an alternative is.
#define ARMS_LAST 0
#define ARMS_LEVELS 8
#define ARMS_REST 16
#define ARMS_COUNT 24
#define ARMS_EQUAL 32
#define ARMS_HEAD ALTERNATIVE_NEXT
#define ARMS_LOCALS 64

.macro arms_begin
  minus(SP,ARMS_LOCALS)
  st(B,SP,ARMS_LEVELS)
  mov B,SP
  st(B,SP,ARMS_LAST)
  imm(B,0)
  st(B,SP,ARMS_COUNT)
  st(B,SP,ARMS_EQUAL)
  st(B,SP,ARMS_HEAD)
.endm
// Append the alternatives from FIRST to LAST. Clobbers: C
.macro arms_append first,last
  ld(C,SP,ARMS_LAST)
  st(\first,C,ALTERNATIVE_NEXT)
  st(\last,SP,ARMS_LAST)
.endm

// In: A = operation, B = its list or arm, C = flags
// Out: A = node that runs once
// Clobbers: D. Preserves: the rest
Lregexp_node:
  entry
  keep(B,C)
  regexp_alloc R,64,D,E
  st(A,R,8)
  st(B,R,16)
  st(C,R,56)
  imm(D,0)
  st(D,R,0)
  st(D,R,40)
  st(D,R,48)
  imm(D,1)
  st(D,R,24)
  st(D,R,32)
  mov A,R
  take(B,C)
  leave

// In: A = list of the last arm, C = first alternative, D = last one
// Out: A = list of the disjunction
// Clobbers: B-H, T. Preserves: P, K, J, S, R
Lregexp_alternatives:
  entry
  keep(C,D)
  keep(A,A)
  mov R,C
  imm(E,ALTERNATIVE_FEW)
1:
  minus(E,1)
  jz(E,4f)
  ld(R,R,ALTERNATIVE_NEXT)
  jnz(R,1b)
  mov R,C
  ld(A,R,ALTERNATIVE_ARM)
  invoke(Lregexp_lead)
  cmp A,-1
  eq 5f
  mov E,A
2:
  ld(R,R,ALTERNATIVE_NEXT)
  ld(A,SP,0)
  jz(R,3f)
  ld(A,R,ALTERNATIVE_ARM)
3:
  invoke(Lregexp_lead)
  cmp A,E
  ne 5f
  jnz(R,2b)
4:
  take(B,A)
  ld(C,SP,0)
  ld(C,C,56)
  imm(A,REGEXP_OR)
  invoke(Lregexp_node)
  take(C,D)
  st(A,D,ALTERNATIVE_NEXT)
  mov A,C
  imm(B,REGEXP_LEVELS)
  invoke(Lregexp_share)
  leave
5:
  take(B,A)
  take(A,D)
  st(B,D,ALTERNATIVE_NEXT)
  leave

// Share the prefixes in each run of arms that start with a character.
// In: A = alternatives, B = levels that are left
// Out: A = list of the disjunction
// Clobbers: B-H, T. Preserves: P, K, J, S, R
Lregexp_share:
  entry
  check_stack
  keep(P,J)
  arms_begin
  mov R,A
1:
  jz(R,7f)
  ld(A,R,ALTERNATIVE_ARM)
  invoke(Lregexp_lead)
  cmp A,-1
  ne 2f
  mov A,R
  ld(R,R,ALTERNATIVE_NEXT)
  jump 6f
2:
  mov P,R
  imm(J,0)
3:
  st(A,R,ALTERNATIVE_KEY)
  plus(J,1)
  ld(R,R,ALTERNATIVE_NEXT)
  jz(R,4f)
  ld(A,R,ALTERNATIVE_ARM)
  invoke(Lregexp_lead)
  cmp A,-1
  ne 3b
4:
  st(R,SP,ARMS_REST)
  mov A,P
  mov B,J
  invoke(Lregexp_sort_arms)
  ld(B,SP,ARMS_LEVELS)
  invoke(Lregexp_join_arms)
  ld(C,SP,ARMS_HEAD)
  ld(D,SP,ARMS_REST)
  bits(C,D)
  jz(C,8f)
  // Other arms surround this run. It becomes one arm.
  ld(C,A,ALTERNATIVE_NEXT)
  jz(C,6f)
  ld(C,A,56)
  invoke(Lregexp_arm_list)
  mov B,A
  imm(A,REGEXP_GROUP)
  invoke(Lregexp_node)
  mov B,A
  imm(A,REGEXP_OR)
  invoke(Lregexp_node)
6:
  arms_append A,A
  jump 1b
7:
  ld(C,SP,ARMS_LAST)
  st(R,C,ALTERNATIVE_NEXT)
  ld(A,SP,ARMS_HEAD)
  imm(B,0)
8:
  invoke(Lregexp_arm_list)
  plus(SP,ARMS_LOCALS)
  take(P,J)
  leave

// In: A = list or 0
// Out: A = its first character after folding, or -1 if it starts otherwise
// Clobbers: B, D, G, H, T. Preserves: the rest
Lregexp_lead:
  jz(A,8f)
  ld(B,A,8)
  cmp B,REGEXP_CHAR
  ne 8f
  ld(B,A,24)
  cmp B,1
  ne 8f
  ld(B,A,32)
  cmp B,1
  ne 8f
  ld(B,A,56)
  ld(A,A,16)
  mov D,B
  mask(D,REGEXP_I)
  jz(D,9f)
  cmp A,128
  hs 1f
  mov D,A
  minus(D,65)
  cmp D,25
  hi 9f
  plus(A,32)
  ret
1:
  entry
  mov R,K
  minus(SP,32)
  mov K,SP
  st(B,K,16)
  invoke(Lregexp_fold)
  plus(SP,32)
  mov K,R
  leave
8:
  imm(A,-1)
9:
  ret

// Sort by key. Arms with the same key keep their order.
// In: A = alternatives, B = number of them to sort, at least 1
// Out: A = sorted alternatives, B = what followed them
// Clobbers: C-F. Preserves: the rest
Lregexp_sort_arms:
  entry
  cmp B,1
  hi 1f
  ld(B,A,ALTERNATIVE_NEXT)
  imm(C,0)
  st(C,A,ALTERNATIVE_NEXT)
  leave
1:
  mov C,B
  shrq(C,1)
  minus(B,C)
  keep(B,B)
  mov B,C
  invoke(Lregexp_sort_arms)
  take(C,D)
  keep(A,A)
  mov A,B
  mov B,C
  invoke(Lregexp_sort_arms)
  take(C,D)
  keep(B,B)
  minus(SP,ARMS_LOCALS)
  mov D,SP
2:
  jz(C,4f)
  jz(A,5f)
  ld(E,C,ALTERNATIVE_KEY)
  ld(F,A,ALTERNATIVE_KEY)
  cmp E,F
  hi 3f
  st(C,D,ALTERNATIVE_NEXT)
  mov D,C
  ld(C,C,ALTERNATIVE_NEXT)
  jump 2b
3:
  st(A,D,ALTERNATIVE_NEXT)
  mov D,A
  ld(A,A,ALTERNATIVE_NEXT)
  jump 2b
4:
  st(A,D,ALTERNATIVE_NEXT)
  jump 6f
5:
  st(C,D,ALTERNATIVE_NEXT)
6:
  ld(A,SP,ARMS_HEAD)
  plus(SP,ARMS_LOCALS)
  take(B,C)
  leave

// Join neighbors with the same key.
// In: A = sorted alternatives, B = levels that are left
// Out: A = alternatives, B = number of them, or 0 if some still have the
//   same key
// Clobbers: C-H, T. Preserves: P, K, J, S, R
Lregexp_join_arms:
  entry
  keep(P,J)
  arms_begin
  mov R,A
1:
  jz(R,6f)
  ld(C,SP,ARMS_COUNT)
  plus(C,1)
  st(C,SP,ARMS_COUNT)
  // J is the last arm with the key of R, P the one behind it.
  ld(A,R,ALTERNATIVE_KEY)
  mov P,R
2:
  mov J,P
  ld(P,J,ALTERNATIVE_NEXT)
  jz(P,3f)
  ld(B,P,ALTERNATIVE_KEY)
  cmp A,B
  eq 2b
3:
  cmp J,R
  eq 5f
  ld(B,SP,ARMS_LEVELS)
  jz(B,4f)
  imm(C,0)
  st(C,J,ALTERNATIVE_NEXT)
  mov A,R
  minus(B,1)
  invoke(Lregexp_join_prefix)
  mov R,A
  mov J,A
  jump 5f
4:
  st(R,SP,ARMS_EQUAL)
5:
  arms_append R,J
  mov R,P
  jump 1b
6:
  ld(C,SP,ARMS_LAST)
  st(R,C,ALTERNATIVE_NEXT)
  ld(A,SP,ARMS_HEAD)
  ld(B,SP,ARMS_COUNT)
  ld(C,SP,ARMS_EQUAL)
  jz(C,7f)
  imm(B,0)
7:
  plus(SP,ARMS_LOCALS)
  take(P,J)
  leave

// In: A = alternatives with the same first character, B = levels for the rest
// Out: A = one alternative with the common prefix and a group of the rests
// Clobbers: B-H, T. Preserves: P, K, J, S, R
Lregexp_join_prefix:
  entry
  keep(P,J)
  keep(B,B)
  mov R,A
  // The nodes of the first arm from P to J stay.
  ld(P,R,ALTERNATIVE_ARM)
1:
  ld(J,R,ALTERNATIVE_ARM)
  mov C,R
2:
  ld(A,C,ALTERNATIVE_ARM)
  ld(A,A,0)
  st(A,C,ALTERNATIVE_ARM)
  ld(C,C,ALTERNATIVE_NEXT)
  jnz(C,2b)
  ld(A,R,ALTERNATIVE_ARM)
  invoke(Lregexp_lead)
  cmp A,-1
  eq 4f
  mov E,A
  ld(F,R,ALTERNATIVE_NEXT)
3:
  ld(A,F,ALTERNATIVE_ARM)
  invoke(Lregexp_lead)
  cmp A,E
  ne 4f
  ld(F,F,ALTERNATIVE_NEXT)
  jnz(F,3b)
  jump 1b
4:
  mov A,R
  ld(B,SP,0)
  invoke(Lregexp_share)
  mov B,A
  ld(C,P,56)
  imm(A,REGEXP_GROUP)
  invoke(Lregexp_node)
  st(A,J,0)
  mov B,P
  imm(A,REGEXP_OR)
  invoke(Lregexp_node)
  take(B,C)
  take(P,J)
  leave

// Give the last arm its usual form, a plain list.
// In: A = alternatives, B = their number if the first characters differ, or 0
// Out: A = list of the disjunction
// Clobbers: B, D-G. Preserves: the rest
Lregexp_arm_list:
  ld(D,A,ALTERNATIVE_NEXT)
  jnz(D,1f)
  ld(A,A,ALTERNATIVE_ARM)
  ret
1:
  // One unit has to be enough to tell the arms apart.
  mov D,A
  jz(B,3f)
2:
  ld(E,D,ALTERNATIVE_ARM)
  ld(F,E,56)
  ld(E,E,16)
  mov G,F
  mask(G,REGEXP_REVERSE)
  jnz(G,4f)
  mov G,E
  shrq(G,16)
  jnz(G,4f)
  mask(F,REGEXP_U+REGEXP_V)
  jz(F,5f)
  shrq(E,11)
  cmp E,27
  eq 4f
5:
  ld(D,D,ALTERNATIVE_NEXT)
  jnz(D,2b)
  jump 3f
4:
  imm(B,0)
3:
  st(B,A,ALTERNATIVE_COUNT)
  mov D,A
6:
  mov E,D
  ld(D,E,ALTERNATIVE_NEXT)
  ld(F,D,ALTERNATIVE_NEXT)
  jnz(F,6b)
  ld(D,D,ALTERNATIVE_ARM)
  st(D,E,ALTERNATIVE_NEXT)
  ret

// In: A = character, B = flags, C = buffer for REGEXP_FORMS characters
// Out: A = number of characters that match A, which are in the buffer
// Clobbers: B-H, T. Preserves: P, K, J, S, R
Lregexp_case_forms:
  st(A,C,0)
  mov D,B
  mask(D,REGEXP_I)
  jnz(D,1f)
  imm(A,1)
  ret
1:
  entry
  keep(P,K)
  minus(SP,32)
  mov K,SP
  st(B,K,16)
  mov F,C
  mov P,C
  plus(P,8)
  invoke(Lregexp_fold)
  mov R,A
  cmp A,128
  hs 2f
  ld(B,K,16)
  mask(B,REGEXP_U+REGEXP_V)
  jnz(B,2f)
  // Without Unicode mode, no other character matches ASCII.
  mov E,A
  minus(E,97)
  cmp E,25
  hi 5f
  invoke(Lregexp_add_form)
  minus(A,32)
  invoke(Lregexp_add_form)
  jump 5f
2:
  // Unicode case peers include every legacy pair. Some do not match then.
  addr(B,Lregexp_fold_unicode)
  invoke(Lcase_lookup)
3:
  mov E,A
  invoke(Lregexp_fold)
  cmp A,R
  mov A,E
  ne 4f
  invoke(Lregexp_add_form)
4:
  addr(B,Lregexp_case_peer)
  invoke(Lcase_lookup)
  cmp A,E
  ne 3b
5:
  mov A,P
  minus(A,F)
  shrq(A,3)
  plus(SP,32)
  take(P,K)
  leave
// Add A to the characters from F to P. Clobbers: B, C
Lregexp_add_form:
  mov B,F
1:
  ld(C,B,0)
  cmp C,A
  eq 2f
  plus(B,8)
  cmp B,P
  lo 1b
  st(A,P,0)
  plus(P,8)
2:
  ret

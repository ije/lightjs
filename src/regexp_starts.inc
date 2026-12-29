// The units that can start a match of a character node. The search and the
// matcher skip others without a test of the node. Units above ASCII count in
// blocks of 1024, with a bit for each block. Surrogate pairs have two of them.
#define START_BLOCK 10
#define START_FOLDED 0x101  // U+017F and U+212A match s and k
.macro start_blocks reg,high,low
#ifdef __aarch64__
  mov \reg,\low
  movk \reg,\high,lsl 48
#else
  movabs \reg,\high<<48|\low
#endif
.endm
.macro start_pairs reg
  imm(\reg,0xc0)
  shlq(\reg,48)
.endm

// In: R = character node, C = bitmap of ASCII units that gets more members
// Out: A = blocks above ASCII that can start a match too
// Clobbers: B-H, T. Preserves: P, K, J, S, R
Lregexp_start_units:
  entry
  keep(P,J)
  mov P,C
  ld(J,R,56)
  ld(A,R,48)
  cmp A,0
  negv 1f
  mov B,J
  invoke(Lregexp_bitmap_add)
  ld(A,R,48)
  jz(A,2f)
  ld(B,R,16)
  invoke(Lregexp_string_starts)
  jnz(A,2f)
  // Every unit can follow an empty string.
  imm(A,-1)
  st(A,P,0)
  st(A,P,8)
  jump 4f
1:
  untag A
  ld(B,A,0)
  ld(C,A,8)
  ld(D,P,0)
  ld(E,P,8)
  bits(B,D)
  bits(C,E)
  st(B,P,0)
  st(C,P,8)
2:
  ld(D,R,8)
  ld(B,R,16)
  mov G,B
  cmp D,REGEXP_ANY
  ne 3f
  imm(D,REGEXP_NOTSET)
3:
  invoke(Lregexp_item_blocks)
  // The search can stop inside a pair that starts with another unit.
  start_pairs B
  mov C,A
  mask(C,B)
  jz(C,4f)
  bits(A,B)
4:
  take(P,J)
  leave

// In: D = operation below REGEXP_SET for a range or that of a set member, B =
//   first character of the range or operand, G = last character, J = flags
// Out: A = blocks above ASCII with units that can start a member
// Clobbers: B-H, T. Preserves: P, K, J, S, R
Lregexp_item_blocks:
  imm(A,-1)
  cmp D,REGEXP_SET
  eq Lregexp_list_blocks
  hi 1f
  cmp G,128
  hs Lregexp_wide_blocks
  cmp G,65
  lo 3f
  jump 2f
1:
  cmp D,REGEXP_DIGIT
  eq 3f
  cmp D,REGEXP_WORD
  eq 2f
  cmp D,REGEXP_SPACE
  eq 4f
  cmp D,REGEXP_EMOJI
  eq 5f
  cmp D,REGEXP_STRINGS
  eq Lregexp_string_blocks
  // The first operand has all members.
  cmp D,REGEXP_INTERSECT
  hs Lregexp_list_blocks
  ret
2:
  // Letters match other characters only with Unicode folding.
  mov B,J
  mask(B,REGEXP_I)
  jz(B,3f)
  mov B,J
  mask(B,REGEXP_U+REGEXP_V)
  jz(B,3f)
  imm(A,START_FOLDED)
  ret
3:
  imm(A,0)
  ret
4:
  start_blocks A,0x8000,0x1121
  ret
5:
  start_blocks A,0xc0,0x1701
  ret

Lregexp_wide_blocks:
  mov C,J
  mask(C,REGEXP_I)
  jz(C,Lregexp_range_blocks)
  cmp B,G
  eq 1f
  // The case forms of a range can be anywhere.
  ret
1:
  entry
  minus(SP,REGEXP_FORMS*8)
  mov A,B
  mov B,J
  mov C,SP
  invoke(Lregexp_case_forms)
  mov H,A
  mov R,SP
  imm(F,0)
2:
  ld(B,R,0)
  mov G,B
  invoke(Lregexp_range_blocks)
  bits(F,A)
  plus(R,8)
  minus(H,1)
  jnz(H,2b)
  mov A,F
  plus(SP,REGEXP_FORMS*8)
  leave

// In: B, G = first and last character. Out: A = their blocks above ASCII
// Clobbers: B-E, G. Preserves: the rest
Lregexp_range_blocks:
  imm(E,0)
  imm(C,0xffff)
  cmp G,C
  ls 1f
  start_pairs E
  mov A,E
  cmp B,C
  hi 3f
  mov G,C
1:
  cmp B,128
  hs 2f
  imm(B,128)
  imm(A,0)
  cmp G,B
  lo 3f
2:
  shrq(B,START_BLOCK)
  shrq(G,START_BLOCK)
  mov D,G
  minus(D,B)
  imm(A,2)
  regexp_shift A
  minus(A,1)
  mov D,B
  regexp_shift A
  bits(A,E)
3:
  ret

// The union of the blocks of the members in the list B
Lregexp_list_blocks:
  entry
  check_stack
  mov R,B
  imm(A,0)
1:
  keep(A,A)
  jz(R,2f)
  ld(D,R,8)
  ld(B,R,16)
  ld(G,R,24)
  invoke(Lregexp_item_blocks)
  take(B,C)
  bits(A,B)
  ld(R,R,0)
  jump 1b
Lregexp_string_blocks:
  entry
  mov R,B
  imm(A,0)
1:
  keep(A,A)
  jz(R,2f)
  ld(B,R,8)
  imm(A,0)
  // The empty string starts with no unit.
  jz(B,3f)
  ld(B,B,8)
  mov G,B
  imm(D,REGEXP_CHAR)
  invoke(Lregexp_item_blocks)
3:
  take(B,C)
  bits(A,B)
  ld(R,R,0)
  jump 1b
2:
  take(A,B)
  leave

// Add the ASCII units that start the strings of a class.
// In: B = members, P = bitmap, J = flags
// Out: A = 0 if a string is empty
// Clobbers: B-H, T. Preserves: P, K, J, S, R
Lregexp_string_starts:
  entry
  check_stack
  mov R,B
1:
  jz(R,8f)
  ld(D,R,8)
  ld(B,R,16)
  cmp D,REGEXP_STRINGS
  eq 3f
  cmp D,REGEXP_EMOJI
  eq 2f
  cmp D,REGEXP_SET
  eq 6f
  cmp D,REGEXP_INTERSECT
  lo 7f
6:
  invoke(Lregexp_string_starts)
  jz(A,9f)
  jump 7f
2:
  // Keycaps start with a digit, # or *.
  ld(A,P,0)
  imm(B,0x3ff000000000000)
  bits(A,B)
  imm(B,0x408)
  shlq(B,32)
  bits(A,B)
  st(A,P,0)
  jump 7f
3:
  ld(A,B,8)
  jz(A,9f)
  ld(A,A,8)
  keep(B,B)
  mov B,J
  invoke(Lregexp_add_start)
  take(B,C)
  ld(B,B,0)
  jnz(B,3b)
7:
  ld(R,R,0)
  jump 1b
8:
  imm(A,1)
9:
  leave

// In: A = character, B = flags, P = bitmap that gets the ASCII characters
//   that match it
// Clobbers: A-H, T. Preserves: P, K, J, S, R
Lregexp_add_start:
  entry
  minus(SP,REGEXP_FORMS*8)
  mov C,SP
  invoke(Lregexp_case_forms)
  mov R,A
  mov C,SP
1:
  ld(A,C,0)
  cmp A,128
  hs 2f
  mov D,A
  shrq(A,6)
  shlq(A,3)
  plus(A,P)
  imm(E,1)
  regexp_shift E
  ld(B,A,0)
  bits(B,E)
  st(B,A,0)
2:
  plus(C,8)
  minus(R,1)
  jnz(R,1b)
  plus(SP,REGEXP_FORMS*8)
  leave

// Units that every match has, in their order. The search for them ends in the
// match if there is one, so all searches of a global match are one pass.
#define NEED_NODES 32   // most nodes to look at
#define NEED_STACK 0x10000 // for the walk over the nodes
#define NEED_MEMBERS 16 // a set with as many ASCII members is not worth a search

// In: A = first node or 0, P = place in the input, K = match frame, J = nodes
//   to look at
// Out: A = 0 if a unit is missing after P, or 1 with P behind the last one
// Clobbers: B-H, T, J and the vector registers. Preserves: K, S, R
Lregexp_needs:
  entry
  check_stack
  minus(SP,32)
  mov R,A
1:
  jz(R,8f)
  jz(J,8f)
  minus(J,1)
  // The set to search for is on the stack.
  imm(A,0)
  st(A,SP,0)
  st(A,SP,8)
  st(A,SP,16)
  ld(D,R,8)
  cmp D,REGEXP_OR
  eq 4f
  ld(A,R,24)
  jz(A,3f)
  cmp D,REGEXP_GROUP
  eq 2f
  cmp D,REGEXP_FIXED_CAPTURE
  eq 2f
  mov C,SP
  invoke(Lregexp_need_units)
  jz(A,3f)
  mov C,SP
  invoke(Lregexp_need_find)
  jz(A,9f)
  jump 3f
2:
  ld(A,R,16)
  invoke(Lregexp_needs)
  jz(A,9f)
3:
  ld(R,R,0)
  jump 1b
4:
  // Every arm needs a unit. The last arm is a plain list.
  st(R,SP,24)
  ld(R,R,16)
  mov C,SP
  invoke(Lregexp_need_arm)
  jz(A,8f)
  ld(R,SP,24)
  ld(R,R,48)
  jz(R,8f)
  ld(D,R,8)
  cmp D,REGEXP_OR
  eq 4b
  mov C,SP
  invoke(Lregexp_need_arm)
  jz(A,8f)
  mov C,SP
  invoke(Lregexp_need_find)
  jz(A,9f)
8:
  imm(A,1)
9:
  plus(SP,32)
  leave

// Add the units of the first node that needs one to a set.
// In: R = first node of an arm or 0, C = set, J = nodes to look at
// Out: A = 1, or 0 without such a node. J is less
// Clobbers: B-H, T. Preserves: P, K, S, R
Lregexp_need_arm:
  entry
1:
  imm(A,0)
  jz(R,2f)
  jz(J,2f)
  minus(J,1)
  keep(C,C)
  invoke(Lregexp_need_units)
  take(C,D)
  ld(R,R,0)
  jz(A,1b)
2:
  leave

// In: R = node, C = set of ASCII members and blocks above them
// Out: A = 1 with the units that can start the node in the set, or 0 if the
//   node is not a character that every match has
// Clobbers: B-H, T. Preserves: P, K, J, S, R
Lregexp_need_units:
  imm(A,0)
  ld(D,R,8)
  cmp D,REGEXP_REF
  hs 2f
  ld(B,R,24)
  jz(B,2f)
  cmp D,REGEXP_SET
  ne 1f
  // Skip sets with strings.
  ld(B,R,48)
  cmp B,0
  negv 1f
  ret
1:
  entry
  keep(C,C)
  invoke(Lregexp_start_units)
  take(C,D)
  ld(B,C,16)
  bits(B,A)
  st(B,C,16)
  imm(A,1)
  leave
2:
  ret

// In: C = set, P = place, K = match frame
// Out: A = 0 if no unit from P on is in the set. Otherwise A = 1 with P behind
//   the first one, or with P unchanged if the set is too large to search for.
// Clobbers: B-H, T and the vector registers. Preserves: K, J, S, R
Lregexp_need_find:
  ld(A,C,0)
  ld(B,C,8)
  imm(E,NEED_MEMBERS)
1:
  // Take the lowest member away.
  jnz(A,2f)
  mov A,B
  imm(B,0)
  jz(A,3f)
2:
  mov D,A
  minus(D,1)
  mask(A,D)
  minus(E,1)
  jnz(E,1b)
  imm(A,1)
  ret
3:
  entry
  ld(G,C,16)
  minus(C,56)
  ld(B,K,8)
  invoke(Lregexp_next_unit)
  imm(A,0)
  ld(B,K,8)
  cmp P,B
  hs 4f
  plus(P,2)
  imm(A,1)
4:
  leave

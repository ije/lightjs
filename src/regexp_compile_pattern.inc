// Parse a disjunction. The frame holds the first and last node of the arm,
// the first and last alternative, the record of the current arm for K+96
// and the outer record with the capture count at the start.
Lregexp_sequence:
  entry
  check_stack
  ld(A,K,96)
  ld(B,K,16)
  keep(A,B)
  mov A,SP
  keep(A,B)
  imm(R,0)
  keep(R,R)
  keep(R,R)
Lregexp_parse_next:
  ld(A,K,40)
  cmp P,A
  hs Lregexp_parse_end
  rx_unit(a,P)
  cmp A,41
  eq Lregexp_parse_end
  plus(P,2)
  regexp_alloc R,64,C,D
  ld(B,K,8)
  st(B,R,56)
  imm(B,0)
  st(B,R,0)
  st(B,R,8)
  st(B,R,16)
  st(B,R,40)
  st(B,R,48)
  imm(B,1)
  st(B,R,24)
  st(B,R,32)
  cmp A,124
  ne 1f
  take(B,C)
  imm(A,REGEXP_OR)
  st(A,R,8)
  st(B,R,16)
  imm(A,0)
  st(A,R,ALTERNATIVE_COUNT)
  ld(B,SP,8)
  st(R,SP,8)
  jnz(B,2f)
  st(R,SP,0)
  jump 3f
2:
  st(R,B,48)
3:
  // Only captures in an earlier arm of this disjunction are exclusive.
  mov A,SP
  plus(A,16)
  st(A,K,96)
  ld(B,K,16)
  st(B,A,8)
  imm(A,0)
  keep(A,A)
  jump Lregexp_parse_next
1:
  cmp A,40
  eq Lregexp_parse_group
  cmp A,91
  eq Lregexp_parse_set
  cmp A,42
  eq Lregexp_bad_repeat
  cmp A,43
  eq Lregexp_bad_repeat
  cmp A,63
  eq Lregexp_bad_repeat
  cmp A,123
  ne 1f
  keep(A,P)
  invoke(Lregexp_count)
  cmp A,-1
  eq 2f
  rx_unit(a,P)
  cmp A,44
  ne 3f
  plus(P,2)
  invoke(Lregexp_count)
3:
  rx_unit(a,P)
  cmp A,125
  eq Lregexp_bad_repeat
2:
  take(A,P)
1:
  cmp A,46
  ne 1f
  imm(A,REGEXP_ANY)
  jump Lregexp_parse_op
1:
  cmp A,94
  ne 1f
  imm(A,REGEXP_START)
  jump Lregexp_parse_op
1:
  cmp A,36
  ne 1f
  imm(A,REGEXP_END)
  jump Lregexp_parse_op
1:
  cmp A,92
  ne 1f
  imm(E,0)
  invoke(Lregexp_escape)
  st(B,R,16)
  jump Lregexp_parse_op
1:
  ld(C,K,8)
  mask(C,REGEXP_U+REGEXP_V)
  cmp C,0
  eq 1f
  cmp A,93
  eq Lregexp_bad_brackets
  cmp A,123
  eq Lregexp_bad_brackets
  cmp A,125
  eq Lregexp_bad_brackets
  invoke(Lregexp_surrogate)
1:
  st(A,R,16)
  jump Lregexp_quantifier
Lregexp_parse_op:
  st(A,R,8)
  jump Lregexp_quantifier
Lregexp_parse_end:
  take(A,B)
  take(C,D)
  plus(SP,16)
  take(E,F)
  jz(D,1f)
  st(E,K,96)
  invoke(Lregexp_alternatives)
1:
  leave

Lregexp_parse_group:
  imm(C,REGEXP_GROUP)
  rx_unit(a,P)
  cmp A,63
  ne Lregexp_capture
  plus(P,2)
  rx_unit(a,P)
  plus(P,2)
  cmp A,58
  eq Lregexp_group_body
  imm(C,REGEXP_AHEAD)
  cmp A,61
  eq Lregexp_group_body
  imm(C,REGEXP_NEGATIVE)
  cmp A,33
  eq Lregexp_group_body
  cmp A,60
  ne Lregexp_modifiers
  rx_unit(a,P)
  plus(P,2)
  imm(C,REGEXP_BEHIND)
  cmp A,61
  eq Lregexp_group_body
  imm(C,REGEXP_NOTBEHIND)
  cmp A,33
  eq Lregexp_group_body
  minus(P,2)
  invoke(Lregexp_group_name)
  ld(B,K,72)
1:
  cmp B,0
  eq 2f
  keep(A,B)
  ld(B,B,8)
  invoke(Lstring_compare)
  cmp A,0
  take(A,B)
  eq Lregexp_duplicate_name
  ld(B,B,0)
  jump 1b
2:
  regexp_alloc D,32,E,F
  ld(B,K,72)
  st(B,D,0)
  st(D,K,72)
  jump Lregexp_register_name
Lregexp_duplicate_name:
  ld(C,B,16)
  ld(D,K,96)
1:
  cmp D,0
  eq Lregexp_bad_duplicate
  ld(E,D,8)
  ld(F,D,0)
  ld(D,F,0)
  cmp C,E
  hi 1b
  ld(E,F,8)
  cmp C,E
  ls 1b
  ld(E,B,24)
  cmp E,0
  eq 2f
  mov B,E
  jump Lregexp_duplicate_name
2:
  regexp_alloc D,32,E,F
  st(D,B,24)
Lregexp_register_name:
  imm(B,0)
  st(B,D,24)
  st(A,D,8)
  ld(B,K,16)
  plus(B,1)
  st(B,D,16)
  imm(C,REGEXP_GROUP)
Lregexp_capture:
  ld(A,K,16)
  plus(A,1)
  st(A,K,16)
  imm(A,1)
  st(A,R,48)
Lregexp_group_body:
  st(C,R,8)
  // Assertions choose their own direction. Captures inherit the parent.
  cmp C,REGEXP_GROUP
  eq 1f
  ld(A,K,8)
  mask(A,255)
  cmp C,REGEXP_BEHIND
  lo 2f
  bits(A,REGEXP_REVERSE)
2:
  st(A,K,8)
1:
  ld(B,K,16)
  ld(D,R,48)
  minus(B,D)
  keep(B,R)
  invoke(Lregexp_sequence)
  take(B,R)
  // High word counts enclosed captures. Low word holds the zero-based
  // start and one bit for whether the group itself captures.
  ld(C,K,16)
  minus(C,B)
  shlq(C,32)
  shlq(B,1)
  bits(C,B)
  ld(B,R,48)
  bits(C,B)
  st(C,R,48)
  ld(B,R,56)
  st(B,K,8)
  rx_unit(b,P)
  cmp B,41
  ne Lregexp_bad_group_end
  plus(P,2)
  st(A,R,16)
  jump Lregexp_quantifier

// Local i, m and s modifiers affect the nested list only.
Lregexp_modifiers:
  imm(D,0)
  imm(E,0)
  imm(F,0)
1:
  cmp A,58
  eq 5f
  cmp A,45
  ne 2f
  cmp F,0
  ne Lregexp_bad_group
  imm(F,1)
  jump 4f
2:
  imm(B,REGEXP_I)
  cmp A,105
  eq 3f
  imm(B,REGEXP_M)
  cmp A,109
  eq 3f
  imm(B,REGEXP_S)
  cmp A,115
  ne Lregexp_bad_group
3:
  mov C,D
  bits(C,E)
  mask(C,B)
  cmp C,0
  ne Lregexp_bad_repeated_flag
  cmp F,0
  ne 3f
  bits(D,B)
  jump 4f
3:
  bits(E,B)
4:
  rx_unit(a,P)
  plus(P,2)
  jump 1b
5:
  mov C,E
  bits(C,D)
  cmp C,0
  eq Lregexp_bad_flags
  imm(A,-1)
  xorq(E,A)
  ld(A,K,8)
  bits(A,D)
  mask(A,E)
  st(A,K,8)
  imm(C,REGEXP_GROUP)
  jump Lregexp_group_body

Lregexp_group_name:
  entry
  // Normalize escapes in the temporary UTF-16 buffer. The original
  // pattern used by source and toString remains unchanged.
  mov R,P
  ld(B,K,8)
  keep(P,B)
  imm(B,REGEXP_U)
  st(B,K,8)
1:
  rx_unit(a,P)
  cmp A,0
  eq Lregexp_bad_name
  cmp A,62
  eq 4f
  plus(P,2)
  cmp A,92
  ne 3f
  rx_unit(a,P)
  cmp A,117
  ne Lregexp_bad_name
  invoke(Lregexp_escape)
  mov A,B
  cmp A,62
  eq Lregexp_bad_name
  mov C,A
  shrq(C,16)
  cmp C,0
  eq 3f
  mov C,A
  shrq(C,10)
  imm(D,0xd7c0)
  plus(C,D)
  put(c,R,0)
  shrq(C,8)
  put(c,R,1)
  plus(R,2)
  mask(A,1023)
  imm(D,0xdc00)
  bits(A,D)
3:
  put(a,R,0)
  shrq(A,8)
  put(a,R,1)
  plus(R,2)
  jump 1b
4:
  put(a,R,0)
  imm(A,0)
  put(a,R,1)
  mov C,P
  plus(C,2)
  take(P,B)
  st(B,K,8)
  keep(C,R)
  mov A,P
1:
  rx_unit(b,P)
  cmp B,62
  eq 3f
  cmp B,36
  eq 2f
  cmp B,95
  eq 2f
  cmp B,128
  hs 4f
  mov C,B
  bits(C,32)
  minus(C,97)
  cmp C,25
  ls 2f
  cmp P,A
  eq Lregexp_bad_name
  minus(B,48)
  cmp B,9
  hi Lregexp_bad_name
2:
  plus(P,2)
  jump 1b
4:
  keep(A,P)
  mov A,B
  plus(P,2)
  ld(B,K,40)
  cmp P,B
  hs Lregexp_bad_name
  invoke(Lregexp_surrogate)
  invoke(Lidentifier_class)
  take(A,C)
  cmp B,0
  eq Lregexp_bad_name
  cmp B,2
  eq 1b
  cmp C,A
  eq Lregexp_bad_name
  jump 1b
3:
  mov B,P
  minus(B,A)
  cmp B,0
  eq Lregexp_bad_name
  shrq(B,1)
  take(P,R)
  invoke(Lstring_text)
  leave

Lregexp_quantifier:
  ld(A,R,8)
  cmp A,REGEXP_SET
  lo 9f
  cmp A,REGEXP_NOTSET
  hi 9f
  ld(B,K,8)
  mask(B,REGEXP_V)
  cmp B,0
  eq 9f
  ld(B,R,16)
  invoke(Lregexp_set_width)
  st(A,R,48)
  cmp A,0
  eq 9f
  ld(B,R,8)
  cmp B,REGEXP_NOTSET
  eq Lregexp_bad_negated
  invoke(Lregexp_class_arms)
9:
  rx_unit(a,P)
  imm(B,0)
  imm(C,0x7fffffff)
  cmp A,42
  eq 4f
  cmp A,43
  ne 1f
  imm(B,1)
  jump 4f
1:
  cmp A,63
  ne 1f
  imm(C,1)
  jump 4f
1:
  cmp A,123
  ne Lregexp_append
  keep(P,R)
  plus(P,2)
  invoke(Lregexp_count)
  cmp A,-1
  eq 3f
  mov B,A
  mov C,A
  rx_unit(a,P)
  cmp A,44
  ne 2f
  plus(P,2)
  invoke(Lregexp_count)
  mov C,A
  cmp A,-1
  ne 2f
  imm(C,0x7fffffff)
2:
  rx_unit(a,P)
  cmp A,125
  ne 3f
  cmp C,B
  lo Lregexp_bad_numbers
  plus(SP,16)
  jump 4f
3:
  take(P,R)
  jump Lregexp_append
4:
  ld(A,R,8)
  cmp A,REGEXP_START
  lo 5f
  cmp A,REGEXP_GROUP
  lo Lregexp_bad_repeat
  eq 5f
  cmp A,REGEXP_BEHIND
  hs Lregexp_bad_repeat
  ld(A,K,8)
  mask(A,REGEXP_U+REGEXP_V)
  cmp A,0
  ne Lregexp_bad_repeat
5:
  st(B,R,24)
  st(C,R,32)
  plus(P,2)
  rx_unit(a,P)
  cmp A,63
  ne Lregexp_append
  plus(P,2)
  imm(A,1)
  st(A,R,40)
Lregexp_append:
  // A greedy single-unit repetition can test an ASCII bitmap instead
  // of walking the character class on every step.
  ld(A,R,8)
  cmp A,REGEXP_REF
  hs 1f
  ld(B,R,56)
  mov C,B
  imm(D,REGEXP_U+REGEXP_V+REGEXP_REVERSE)
  mask(C,D)
  cmp C,0
  ne 1f
  ld(C,R,40)
  cmp C,0
  ne 1f
  ld(C,R,24)
  cmp C,1
  ne 2f
  ld(D,R,32)
  cmp D,1
#ifdef __aarch64__
  ne 2f
  // Only permanent programs can emit a native loop for a fixed class.
  cbz A,1f
  ldr C,[K,64]
  cbz C,1f
  ldr C,[S,EVAL_BLOCK]
  cbnz C,1f
#else
  eq 1f
#endif
2:
  invoke(Lregexp_bitmap)
1:
  // A fixed sequence of simple atoms has no choice points to revisit.
  ld(A,R,8)
  cmp A,REGEXP_GROUP
  ne 4f
  ld(B,R,48)
  mask(B,1)
  cmp B,0
  eq 4f
  ld(A,R,24)
  cmp A,1
  ne 4f
  ld(A,R,32)
  cmp A,1
  ne 4f
  ld(B,R,16)
3:
  cmp B,0
  eq 7f
  regexp_fixed_atom B,4f
  ld(B,B,0)
  jump 3b
7:
  imm(A,REGEXP_FIXED_CAPTURE)
  st(A,R,8)
  ld(A,K,16)
  st(A,R,48)
4:
  ld(B,R,56)
  mask(B,REGEXP_REVERSE)
  cmp B,0
  eq 1f
  ld(B,SP,0)
  st(B,R,0)
  st(R,SP,0)
  jump Lregexp_parse_next
1:
  ld(B,SP,8)
  cmp B,0
  eq 1f
  st(R,B,0)
  jump 2f
1:
  st(R,SP,0)
2:
  st(R,SP,8)
  jump Lregexp_parse_next

Lregexp_bitmap:
  regexp_alloc C,16,D,E
  imm(D,0)
  st(D,C,0)
  st(D,C,8)
  imm(D,0x8000000000000000)
  bits(D,C)
  st(D,R,48)
// Add the ASCII members of a character node to a bitmap.
// In: R = node, B = its flags, C = bitmap
// Clobbers: A-H, T. Preserves: P, K, J, S, R
Lregexp_bitmap_add:
  entry
  keep(B,C)
  mov H,B
  ld(D,R,8)
  ld(C,R,16)
  mov G,C
  invoke(Lregexp_ascii_item)
  take(B,C)
  cmp A,0
  eq 1f
  ld(A,C,0)
  ld(D,C,8)
  bits(A,E)
  bits(D,F)
  st(A,C,0)
  st(D,C,8)
  leave
1:
  // Ask the matcher about each character.
  keep(P,K)
  keep(B,C)
  minus(SP,16)
  mov K,SP
  // No input means there is no attempt for Lregexp_overflow to repeat.
  // The character is in memory, since a string class reads it before P.
  imm(A,0)
  st(A,K,8)
1:
  st(A,K,0)
  mov P,K
  plus(P,2)
  ld(D,R,8)
  ld(B,R,16)
  cmp D,0
  ne 2f
  invoke(Lregexp_equal)
  jump 3f
2:
  invoke(Lregexp_set_contains)
3:
  cmp A,0
  ld(A,K,0)
  eq 4f
  ld(C,K,24)
#ifdef __aarch64__
  lsr D,A,6
  ldr B,[C,D,lsl 3]
  mov E,1
  lsl E,E,A
  orr B,B,E
  str B,[C,D,lsl 3]
#else
  bts [C],A
#endif
4:
  plus(A,1)
  cmp A,128
  lo 1b
  plus(SP,32)
  take(P,K)
  leave

// Shift REG left by D bits.
.macro regexp_shift reg
#ifdef __aarch64__
  lsl \reg,\reg,D
#else
  shl \reg,cl
#endif
.endm

// In: D = operation, C = first character or set list, G = last character,
//   H = flags
// Out: E, F = ASCII members and A = 1, or A = 0 if they need the matcher
// Clobbers: B-D, G, T. Preserves: H, P, K, J, S, R
Lregexp_ascii_item:
  cmp D,REGEXP_CHAR
  ne 5f
  imm(E,0)
  imm(F,0)
  mov A,H
  mask(A,REGEXP_I)
  cmp G,128
  lo 2f
  cmp A,0
  eq 1f
  // Unicode folding maps two other characters to letters.
  mov B,H
  mask(B,REGEXP_U+REGEXP_V)
  cmp B,0
  ne 9f
1:
  imm(G,127)
2:
  cmp C,128
  hs 8f
  mov T,A
  imm(B,-1)
  mov D,C
  cmp C,64
  hs 3f
  mov E,B
  regexp_shift E
  mov F,B
  jump 4f
3:
  minus(D,64)
  mov F,B
  regexp_shift F
4:
  imm(A,2)
  mov D,G
  cmp G,64
  hs 4f
  regexp_shift A
  minus(A,1)
  mask(E,A)
  imm(F,0)
  jump 8f
4:
  minus(D,64)
  regexp_shift A
  minus(A,1)
  mask(F,A)
  cmp T,0
  eq 8f
  // Upper and lower case letters are 32 bits apart.
  mov A,F
  mov B,F
  shrq(A,32)
  bits(A,B)
  imm(B,0x07fffffe)
  mask(A,B)
  bits(F,A)
  shlq(A,32)
  bits(F,A)
  jump 8f
5:
  cmp D,REGEXP_ANY
  ne 5f
  imm(E,-1)
  imm(F,-1)
  mov A,H
  mask(A,REGEXP_S)
  cmp A,0
  ne 8f
  imm(E,0x2400)
  imm(F,0)
  jump 7f
5:
  cmp D,REGEXP_DIGIT
  lo 6f
  cmp D,REGEXP_REF
  hs 9f
  imm(E,0x03ff000000000000)
  imm(F,0)
  cmp D,REGEXP_WORD
  lo 5f
  cmp D,REGEXP_SPACE
  hs 4f
  imm(F,0x07fffffe)
  mov A,F
  shlq(F,32)
  bits(F,A)
  imm(A,0x80000000)
  bits(F,A)
  jump 5f
4:
  imm(E,0x100000000)
  imm(A,0x3e00)
  bits(E,A)
5:
  mask(D,1)
  cmp D,0
  eq 8f
7:
  imm(A,-1)
  xorq(E,A)
  xorq(F,A)
8:
  imm(A,1)
  ret
9:
  imm(A,0)
  ret
6:
  entry
  check_stack
  mov R,C
  imm(A,0)
  keep(A,A)
  keep(D,A)
1:
  cmp R,0
  eq 2f
  ld(D,R,8)
  ld(C,R,16)
  ld(G,R,24)
  // Any operation below REGEXP_SET is a range here.
  cmp D,REGEXP_SET
  hs 3f
  imm(D,REGEXP_CHAR)
3:
  invoke(Lregexp_ascii_item)
  cmp A,0
  eq 4f
  ld(A,SP,16)
  ld(B,SP,24)
  bits(A,E)
  bits(B,F)
  st(A,SP,16)
  st(B,SP,24)
  ld(R,R,0)
  jump 1b
2:
  ld(E,SP,16)
  ld(F,SP,24)
  ld(D,SP,0)
  mask(D,1)
  cmp D,0
  eq 3f
  imm(A,-1)
  xorq(E,A)
  xorq(F,A)
3:
  imm(A,1)
4:
  plus(SP,32)
  leave

Lregexp_count:
  rx_unit(a,P)
  minus(A,48)
  cmp A,9
  ls 1f
  imm(A,-1)
  ret
1:
  plus(P,2)
  rx_unit(d,P)
  minus(D,48)
  cmp D,9
  hi 2f
  imm(E,10)
  product A,E
  plus(A,D)
  imm(E,0x7fffffff)
  cmp A,E
  ls 1b
  mov A,E
  jump 1b
2:
  ret

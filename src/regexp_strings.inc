// A class string holds next, code points, unit count, code point count and
// the last link. The decoded pattern is freed, so nothing can point into it.
Lregexp_strings:
  entry
  rx_unit(a,P)
  cmp A,123
  ne Lregexp_bad_escape
  plus(P,2)
  imm(R,0)
1:
  regexp_alloc A,40,D,E
  st(R,A,0)
  mov R,A
  imm(A,0)
  st(A,R,8)
  st(A,R,16)
  st(A,R,24)
  mov A,R
  plus(A,8)
  st(A,R,32)
2:
  ld(A,K,40)
  cmp P,A
  hs Lregexp_bad_class_end
  rx_unit(a,P)
  cmp A,125
  eq 5f
  cmp A,124
  ne 3f
  plus(P,2)
  jump 1b
3:
  cmp A,91
  eq Lregexp_bad_escape
  cmp A,92
  ne 4f
  plus(P,2)
  imm(E,2)
  invoke(Lregexp_escape)
  cmp A,REGEXP_CHAR
  ne Lregexp_bad_escape
  jump 3f
4:
  invoke(Lregexp_set_char)
3:
  regexp_alloc A,16,D,E
  imm(C,0)
  st(C,A,0)
  st(B,A,8)
  ld(C,R,32)
  st(A,C,0)
  st(A,R,32)
  ld(C,R,24)
  plus(C,1)
  st(C,R,24)
  ld(C,R,16)
  plus(C,1)
  shrq(B,16)
  cmp B,0
  eq 4f
  plus(C,1)
4:
  st(C,R,16)
  jump 2b
5:
  plus(P,2)
  mov B,R
  imm(A,REGEXP_STRINGS)
  leave

#define CLASS_UNITS 2  // units of the longest character

// Return an upper bound in code units, or zero for a scalar-only class.
// It is at least CLASS_UNITS, as other members can be any character.
// The complement of a set that may contain strings is a syntax error.
Lregexp_set_width:
  entry
  check_stack
  imm(R,0)
1:
  cmp B,0
  eq 9f
  keep(B,R)
  ld(C,B,8)
  cmp C,REGEXP_SET
  lo 8f
  cmp C,REGEXP_NOTSET
  hi 2f
  keep(B,C)
  ld(B,B,16)
  invoke(Lregexp_set_width)
  take(B,C)
  cmp A,0
  eq 8f
  cmp C,REGEXP_NOTSET
  eq Lregexp_bad_negated
  jump 7f
2:
  cmp C,REGEXP_EMOJI
  ne 2f
  imm(A,16)
  jump 7f
2:
  cmp C,REGEXP_STRINGS
  ne 4f
  ld(B,B,16)
5:
  ld(A,B,24)
  cmp A,1
  eq 3f
  ld(A,B,16)
  cmp A,CLASS_UNITS
  hs 2f
  imm(A,CLASS_UNITS)
2:
  cmp R,A
  hs 3f
  mov R,A
3:
  ld(B,B,0)
  cmp B,0
  ne 5b
  jump 8f
4:
  cmp C,REGEXP_INTERSECT
  lo 8f
  ld(B,B,16)
  invoke(Lregexp_set_width)
  ld(B,SP,0)
  keep(A,B)
  ld(B,B,24)
  invoke(Lregexp_set_width)
  take(C,B)
  ld(D,B,8)
  cmp D,REGEXP_SUBTRACT
  eq 6f
  cmp C,A
  hi 7f
6:
  mov A,C
7:
  cmp R,A
  hs 8f
  mov R,A
8:
  take(B,A)
  ld(B,B,0)
  jump 1b
9:
  mov A,R
  leave

// A class whose strings are literal becomes a group of alternatives, the
// longest strings first: [\q{abc|de|}x-z] is (?:abc|de|[x-z]|). An emoji
// property is one alternative. Classes that intersect strings, or have both
// kinds of them, stay.
#define CLASS_SCALARS 0  // members that match one character
#define CLASS_ARMS 8     // first alternative
#define CLASS_COUNT 16   // strings of several characters
#define CLASS_EMOJI 24   // emoji property
#define CLASS_EMPTY 32   // set if a string is empty
#define CLASS_LOCALS 48

// In: R = class node with strings
// Out: R = the same node, perhaps with other contents
// Clobbers: A-H, T. Preserves: P, K, J, S
Lregexp_class_arms:
  entry
  keep(P,J)
  minus(SP,CLASS_LOCALS)
  mov J,R
  invoke(Lregexp_class_literal)
  jz(A,9f)
  imm(A,0)
  st(A,SP,CLASS_SCALARS)
  st(A,SP,CLASS_ARMS)
  st(A,SP,CLASS_COUNT)
  st(A,SP,CLASS_EMOJI)
  st(A,SP,CLASS_EMPTY)
  ld(R,J,16)
1:
  jz(R,3f)
  ld(P,R,0)
  ld(D,R,8)
  cmp D,REGEXP_STRINGS
  eq 5f
  cmp D,REGEXP_EMOJI
  eq 2f
  ld(A,SP,CLASS_SCALARS)
  st(A,R,0)
  st(R,SP,CLASS_SCALARS)
  mov R,P
  jump 1b
2:
  imm(A,0)
  st(A,R,0)
  st(R,SP,CLASS_EMOJI)
  mov R,P
  jump 1b
3:
  ld(A,SP,CLASS_ARMS)
  ld(B,SP,CLASS_COUNT)
  jz(B,4f)
  invoke(Lregexp_sort_arms)
  st(A,SP,CLASS_ARMS)
4:
  invoke(Lregexp_class_rest)
  mov R,J
  imm(B,REGEXP_GROUP)
  st(B,R,8)
  st(A,R,16)
  ld(B,K,16)
  shlq(B,1)
  st(B,R,48)
9:
  plus(SP,CLASS_LOCALS)
  take(P,J)
  leave
// Add the strings of the member R.
5:
  ld(R,R,16)
6:
  ld(A,R,24)
  cmp A,1
  eq 7f
  hi 8f
  imm(A,1)
  st(A,SP,CLASS_EMPTY)
  jump 61f
7:
  regexp_alloc A,32,C,D
  ld(B,SP,CLASS_SCALARS)
  st(B,A,0)
  st(A,SP,CLASS_SCALARS)
  imm(B,REGEXP_CHAR)
  st(B,A,8)
  ld(B,R,8)
  ld(B,B,8)
  st(B,A,16)
  st(B,A,24)
  jump 61f
8:
  ld(A,R,8)
  ld(C,J,56)
  invoke(Lregexp_string_nodes)
  mov B,A
  imm(A,REGEXP_OR)
  invoke(Lregexp_node)
  // Sort by falling length.
  ld(B,R,24)
  imm(D,0x7fffffff)
  minus(D,B)
  st(D,A,ALTERNATIVE_KEY)
  ld(B,SP,CLASS_ARMS)
  st(B,A,ALTERNATIVE_NEXT)
  st(A,SP,CLASS_ARMS)
  ld(B,SP,CLASS_COUNT)
  plus(B,1)
  st(B,SP,CLASS_COUNT)
61:
  ld(R,R,0)
  jnz(R,6b)
  mov R,P
  jump 1b

// In: J = class node
// Out: A = 1 if its strings can be alternatives
// Clobbers: B-H, T. Preserves: P, K, J, S, R
Lregexp_class_literal:
  entry
  ld(R,J,16)
  // E counts emoji properties, F other kinds of members, G is set if a string
  // has several characters.
  imm(E,0)
  imm(F,0)
  imm(G,0)
1:
  jz(R,5f)
  ld(D,R,8)
  cmp D,REGEXP_EMOJI
  eq 2f
  plus(F,1)
  cmp D,REGEXP_STRINGS
  eq 3f
  cmp D,REGEXP_SET
  eq 4f
  cmp D,REGEXP_INTERSECT
  hs 4f
  jump 6f
2:
  plus(E,1)
  jump 6f
3:
  ld(B,R,16)
31:
  ld(A,B,24)
  cmp A,1
  ls 32f
  imm(G,1)
32:
  ld(B,B,0)
  jnz(B,31b)
  jump 6f
4:
  keep(E,F)
  keep(G,G)
  ld(B,R,16)
  invoke(Lregexp_set_width)
  take(G,H)
  take(E,F)
  jnz(A,8f)
6:
  ld(R,R,0)
  jump 1b
5:
  // An emoji property alone needs no alternatives.
  imm(A,1)
  jz(E,7f)
  cmp E,1
  ne 8f
  jz(F,8f)
  jnz(G,8f)
7:
  leave
8:
  imm(A,0)
  leave

// Join the alternatives of strings with those for emoji, single characters and
// the empty string.
// In: J = class node, locals of Lregexp_class_arms at SP
// Out: A = list of the disjunction
// Clobbers: B-H, T. Preserves: P, K, J, S, R
Lregexp_class_rest:
  entry
  keep(P,P)
  mov P,SP
  plus(P,32)
  ld(B,P,CLASS_EMOJI)
  jz(B,1f)
  imm(A,REGEXP_SET)
  ld(C,J,56)
  invoke(Lregexp_node)
  ld(B,J,48)
  st(B,A,48)
  mov B,A
  invoke(Lregexp_class_arm)
1:
  ld(B,P,CLASS_SCALARS)
  jz(B,3f)
  imm(A,REGEXP_SET)
  ld(C,J,56)
  ld(D,B,0)
  jnz(D,2f)
  ld(D,B,8)
  cmp D,REGEXP_SET
  hs 2f
  ld(D,B,16)
  ld(E,B,24)
  cmp D,E
  ne 2f
  // One character needs no set.
  mov B,D
  imm(A,REGEXP_CHAR)
2:
  invoke(Lregexp_node)
  mov B,A
  invoke(Lregexp_class_arm)
3:
  ld(A,P,CLASS_EMPTY)
  jz(A,4f)
  imm(B,0)
  invoke(Lregexp_class_arm)
4:
  // The last alternative is a plain list.
  ld(C,P,CLASS_ARMS)
  imm(D,0)
  mov E,C
5:
  imm(A,0)
  st(A,E,ALTERNATIVE_COUNT)
  ld(A,E,ALTERNATIVE_NEXT)
  jz(A,6f)
  mov D,E
  mov E,A
  jump 5b
6:
  ld(A,E,ALTERNATIVE_ARM)
  jz(D,7f)
  imm(B,0)
  st(B,D,ALTERNATIVE_NEXT)
  invoke(Lregexp_alternatives)
7:
  take(P,B)
  leave
// Append an alternative with the list B. In: P = locals. Clobbers: A-D
Lregexp_class_arm:
  entry
  imm(A,REGEXP_OR)
  ld(C,J,56)
  invoke(Lregexp_node)
  mov C,P
  plus(C,CLASS_ARMS-ALTERNATIVE_NEXT)
1:
  ld(D,C,ALTERNATIVE_NEXT)
  jz(D,2f)
  mov C,D
  jump 1b
2:
  st(A,C,ALTERNATIVE_NEXT)
  leave

// In: A = characters of a string, C = flags
// Out: A = its nodes in the order in which they match
// Clobbers: B, D-F. Preserves: the rest
Lregexp_string_nodes:
  entry
  mov R,A
  imm(E,0)
  imm(F,0)
1:
  jz(R,4f)
  imm(A,REGEXP_CHAR)
  ld(B,R,8)
  invoke(Lregexp_node)
  ld(R,R,0)
  jz(E,3f)
  mov D,C
  mask(D,REGEXP_REVERSE)
  jnz(D,2f)
  st(A,F,0)
  mov F,A
  jump 1b
2:
  st(E,A,0)
  mov E,A
  jump 1b
3:
  mov E,A
  mov F,A
  jump 1b
4:
  mov A,E
  leave

// A positive value represents a scalar. Emoji sets, which always take
// Lregexp_multi, need it to end at P. A tagged pointer represents a
// candidate string from P to that pointer.
Lregexp_set_string:
  entry
  keep(P,R)
  ld(R,B,16)
  cmp D,REGEXP_EMOJI
  eq Lregexp_emoji_test
  mov F,A
  cmp A,0
  negv 3f
1:
  ld(B,R,24)
  cmp B,1
  ne 2f
  ld(B,R,8)
  ld(B,B,8)
  mov A,F
  invoke(Lregexp_equal)
  cmp A,0
  ne Lregexp_set_string_yes
2:
  ld(R,R,0)
  cmp R,0
  ne 1b
  jump Lregexp_set_string_no
3:
  untag F
4:
  ld(P,SP,0)
  ld(E,R,8)
5:
  cmp E,0
  eq 7f
  cmp P,F
  hs 8f
  rx_unit(a,P)
  plus(P,2)
  ld(B,K,8)
  cmp P,B
  hs 6f
  invoke(Lregexp_surrogate)
6:
  ld(B,E,8)
  invoke(Lregexp_equal)
  cmp A,0
  eq 8f
  ld(E,E,0)
  jump 5b
7:
  cmp P,F
  eq Lregexp_set_string_yes
8:
  ld(R,R,0)
  cmp R,0
  ne 4b
  jump Lregexp_set_string_no

Lregexp_emoji_test:
  mov B,P
  cmp A,0
  negv 1f
  minus(P,2)
  shrq(A,16)
  cmp A,0
  eq 2f
  minus(P,2)
  jump 2f
1:
  untag A
  mov B,A
2:
  addr(C,Lregexp_emoji_root)
1:
  cmp P,B
  hs 5f
  rx_unit(a,P)
  plus(P,2)
  plus(C,2)
  rx_unit(h,C)
  plus(C,2)
  imm(G,0)
2:
  cmp G,H
  hs Lregexp_set_string_no
  mov D,G
  plus(D,H)
  shrq(D,1)
  mov E,D
  shlq(E,2)
  plus(E,C)
  rx_unit(f,E)
  cmp A,F
  eq 4f
  hi 3f
  mov H,D
  jump 2b
3:
  mov G,D
  plus(G,1)
  jump 2b
4:
  plus(E,2)
  rx_unit(d,E)
  shlq(D,2)
  addr(C,Lregexp_emoji_nodes)
  plus(C,D)
  jump 1b
5:
  rx_unit(a,C)
  mask(A,R)
  cmp A,0
  eq Lregexp_set_string_no
Lregexp_set_string_yes:
  imm(A,1)
  take(P,R)
  leave
Lregexp_set_string_no:
  imm(A,0)
  take(P,R)
  leave

// Find the longest string of a class at P, or before P in a reverse node.
// In: B = class node, P = place, A = limit for Lregexp_next_string
// Out: A = 1, D = other end of the string, E = limit of shorter ones or 0 if
//   there are none, or A = 0
// Clobbers: B, C, F-H, T. Preserves: P, K, J, S, R
Lregexp_first_string:
  ld(A,B,48)
  shlq(A,1)
  ld(C,B,56)
  mask(C,REGEXP_REVERSE)
  jnz(C,1f)
  plus(A,P)
  ld(C,K,8)
  cmp A,C
  ls Lregexp_next_string
  mov A,C
  jump Lregexp_next_string
1:
  mov C,P
  minus(C,A)
  mov A,C
  ld(C,K,0)
  cmp A,C
  hs Lregexp_next_string
  mov A,C
Lregexp_next_string:
  entry
  mov R,B
  ld(B,R,56)
  st(B,K,16)
  ld(C,R,16)
  mask(B,REGEXP_REVERSE)
  jnz(B,3f)
  ld(D,C,0)
  jnz(D,2f)
  ld(D,C,8)
  cmp D,REGEXP_EMOJI
  eq Lregexp_emoji_find
2:
  keep(P,A)
  cmp P,A
  hs 1f
  rx_unit(a,P)
  plus(P,2)
  ld(B,K,8)
  cmp P,B
  hs 4f
  invoke(Lregexp_surrogate)
  jump 4f
3:
  keep(P,A)
  cmp P,A
  ls 1f
  ld(B,K,0)
  invoke(Lregexp_previous)
4:
  mov B,P
  jump 5f
1:
  mov B,P
  plus(B,2)
  imm(A,0)
5:
  // The character next to the place and its other end.
  keep(A,B)
Lrx_strings_candidate:
  ld(P,SP,16)
  ld(A,SP,24)
  ld(C,K,16)
  mask(C,REGEXP_REVERSE)
  cmp C,0
  eq 5f
  cmp A,P
  hi 8f
  ld(B,SP,8)
  cmp A,B
  eq 6f
  // The matcher consumes backward but compares strings in source order.
  mov B,A
  mov A,P
  mov P,B
  jump 1f
5:
  cmp A,P
  lo 8f
  ld(B,SP,8)
  cmp A,B
  eq 2f
1:
  imm(B,0x8000000000000000)
  bits(A,B)
  jump 3f
2:
  mov P,B
6:
  ld(A,SP,0)
3:
  ld(B,R,16)
  imm(D,REGEXP_SET)
  invoke(Lregexp_set_contains)
  // The next candidate is one unit shorter.
  ld(D,SP,24)
  ld(B,K,16)
  mask(B,REGEXP_REVERSE)
  cmp B,0
  eq 1f
  plus(D,4)
1:
  minus(D,2)
  cmp A,0
  ne 7f
  st(D,SP,24)
  jump Lrx_strings_candidate
7:
  mov E,D
  plus(SP,16)
  take(P,D)
  imm(A,1)
  leave
8:
  plus(SP,16)
  take(P,A)
  imm(A,0)
  leave

// The trie of emoji finds all of them on one way.
Lregexp_emoji_find:
  // R has the properties, B the limit, D and E the last two ends.
  ld(R,C,16)
  mov B,A
  imm(D,0)
  imm(E,0)
  keep(P,K)
  keep(D,E)
  addr(C,Lregexp_emoji_root)
1:
  cmp P,B
  hs 6f
  rx_unit(a,P)
  plus(P,2)
  plus(C,2)
  rx_unit(h,C)
  plus(C,2)
  imm(G,0)
2:
  cmp G,H
  hs 6f
  mov D,G
  plus(D,H)
  shrq(D,1)
  mov E,D
  shlq(E,2)
  plus(E,C)
  rx_unit(f,E)
  cmp A,F
  eq 4f
  hi 3f
  mov H,D
  jump 2b
3:
  mov G,D
  plus(G,1)
  jump 2b
4:
  plus(E,2)
  rx_unit(d,E)
  shlq(D,2)
  addr(C,Lregexp_emoji_nodes)
  plus(C,D)
  rx_unit(a,C)
  mask(A,R)
  jz(A,1b)
  ld(A,SP,0)
  st(A,SP,8)
  st(P,SP,0)
  jump 1b
6:
  take(D,E)
  take(P,K)
  mov A,D
  jz(A,7f)
  imm(A,1)
7:
  leave

#include "regexp_emoji.inc"

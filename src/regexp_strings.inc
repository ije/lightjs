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

// Return an upper bound in code units, or zero for a scalar-only class.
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
  cmp A,0
  ne 2f
  imm(A,1)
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

// Try longer strings first. The choice holds the next shorter end. These
// have no emitter, so such a pattern stays in the interpreter.
  .long 0
Lrx_strings:
  ld(A,B,48)
  shlq(A,1)
  ld(C,B,56)
  mask(C,REGEXP_REVERSE)
  cmp C,0
  eq 1f
  mov C,P
  minus(C,A)
  mov A,C
  ld(C,K,0)
  cmp A,C
  hs 2f
  mov A,C
  jump 2f
1:
  plus(A,P)
  ld(C,K,8)
  cmp A,C
  ls 2f
  mov A,C
  jump 2f
Lrx_strings_retry:
  take(A,C)
  minus(R,16)
2:
  keep(R,R)
  mov R,B
  ld(B,R,56)
  st(B,K,16)
  keep(P,A)
  mask(B,REGEXP_REVERSE)
  cmp B,0
  eq 4f
  cmp P,A
  ls 1f
  ld(B,K,0)
  invoke(Lregexp_previous)
  jump 2f
4:
  cmp P,A
  hs 1f
  rx_unit(a,P)
  plus(P,2)
  ld(B,K,8)
  cmp P,B
  hs 2f
  invoke(Lregexp_surrogate)
2:
  mov B,P
  jump 3f
1:
  mov B,P
  plus(B,2)
  imm(A,0)
3:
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
  ld(P,SP,24)
  ld(C,SP,16)
  plus(SP,32)
  take(R,A)
  keep(D,D)
  rx_push R,C
  plus(R,16)
  rx_next
8:
  plus(SP,48)
  jump Lrx_fail

#include "regexp_emoji.inc"

// Combine a leading surrogate in A with a trailing surrogate at P.
Lregexp_surrogate:
  mov B,A
  shrq(B,10)
  cmp B,54
  ne 1f
  rx_unit(b,P)
  mov C,B
  shrq(C,10)
  cmp C,55
  ne 1f
  mask(A,1023)
  plus(A,64)
  shlq(A,10)
  mask(B,1023)
  bits(A,B)
  plus(P,2)
1:
  ret

// In legacy mode a decimal escape can refer to a later capture. Scan the
// remaining pattern only on the first ambiguous escape, including \k.
Lregexp_legacy_captures:
  ld(A,K,88)
  cmp A,0
  ne 8f
  mov C,P
  ld(D,K,40)
  mov F,E
  ld(H,K,16)
  shlq(H,2)
  plus(H,1)
3:
  cmp C,D
  hs 7f
  rx_unit(a,C)
  plus(C,2)
  cmp A,92
  ne 4f
  plus(C,2)
  jump 3b
4:
  cmp A,91
  ne 4f
  imm(F,1)
4:
  cmp A,93
  ne 4f
  imm(F,0)
4:
  cmp A,40
  ne 3b
  cmp F,0
  ne 3b
  cmp C,D
  hs 7f
  rx_unit(a,C)
  cmp A,63
  ne 6f
  mov G,C
  plus(G,4)
  cmp G,D
  hs 7f
  minus(G,2)
  rx_unit(a,G)
  cmp A,60
  ne 3b
  plus(G,2)
  rx_unit(a,G)
  cmp A,61
  eq 3b
  cmp A,33
  eq 3b
  bits(H,2)
6:
  plus(H,4)
  jump 3b
7:
  st(H,K,88)
  mov A,H
8:
  mov C,A
  shrq(C,2)
  mask(A,2)
  ret

// Parse one escape. E distinguishes character classes from assertions.
Lregexp_escape:
  ld(B,K,40)
  cmp P,B
  hs Lregexp_bad_escape_end
  rx_unit(b,P)
  plus(P,2)
  mov A,B
  bits(A,32)
  cmp A,112
  eq Lregexp_property_escape
  cmp B,113
  ne 1f
  cmp E,1
  ne Lregexp_identity
  ld(C,K,8)
  mask(C,REGEXP_V)
  cmp C,0
  ne Lregexp_strings
1:
  cmp A,100
  ne 1f
  imm(A,REGEXP_DIGIT)
  jump 3f
1:
  cmp A,119
  ne 1f
  imm(A,REGEXP_WORD)
  jump 3f
1:
  cmp A,115
  ne 1f
  imm(A,REGEXP_SPACE)
  jump 3f
1:
  cmp A,98
  ne 2f
  cmp E,0
  eq 1f
  cmp B,98
  ne Lregexp_identity
  imm(B,8)
  jump Lregexp_escaped_char
1:
  imm(A,REGEXP_BOUND)
3:
  cmp B,97
  hs 1f
  plus(A,1)
1:
  ret
2:
  cmp B,107
  ne 2f
  entry
  ld(A,K,8)
  mask(A,REGEXP_U+REGEXP_V)
  cmp A,0
  ne 1f
  ld(A,K,72)
  cmp A,0
  ne 1f
  invoke(Lregexp_legacy_captures)
  cmp A,0
  ne 1f
  imm(A,REGEXP_CHAR)
  leave
1:
  cmp E,0
  ne Lregexp_bad_named_reference
  rx_unit(a,P)
  cmp A,60
  ne Lregexp_bad_named_reference
  plus(P,2)
  invoke(Lregexp_group_name)
  regexp_alloc D,24,E,F
  ld(B,K,80)
  st(B,D,0)
  st(A,D,8)
  st(R,D,16)
  st(D,K,80)
  imm(B,0)
  imm(A,REGEXP_REF)
  leave
2:
  cmp B,48
  lo Lregexp_identity
  cmp B,57
  hi 4f
  cmp B,48
  ne 1f
  rx_unit(a,P)
  minus(A,48)
  cmp A,9
  ls 2f
  imm(B,0)
  jump Lregexp_escaped_char
1:
  cmp E,0
  ne 2f
  entry
  keep(P,B)
  minus(P,2)
  invoke(Lregexp_count)
  ld(C,K,16)
  cmp A,C
  ls 3f
  ld(C,K,8)
  mask(C,REGEXP_U+REGEXP_V)
  cmp C,0
  ne 3f
  keep(A,R)
  imm(E,0)
  invoke(Lregexp_legacy_captures)
  take(A,R)
  cmp A,C
  ls 3f
  take(P,B)
  invoke(Lregexp_octal)
  leave
3:
  plus(SP,16)
  mov B,A
  ld(C,K,56)
  cmp A,C
  ls 3f
  st(A,K,56)
3:
  imm(A,REGEXP_REF)
  leave
2:
Lregexp_octal:
  ld(A,K,8)
  mask(A,REGEXP_U+REGEXP_V)
  cmp A,0
  ne Lregexp_bad_decimal
  minus(B,48)
  cmp B,7
  ls 2f
  plus(B,48)
  jump Lregexp_escaped_char
2:
  imm(C,2)
  cmp B,4
  lo 3f
  imm(C,1)
3:
  rx_unit(a,P)
  minus(A,48)
  cmp A,7
  hi Lregexp_escaped_char
  plus(P,2)
  shlq(B,3)
  bits(B,A)
  minus(C,1)
  cmp C,0
  ne 3b
  jump Lregexp_escaped_char
4:
  cmp B,102
  ne 1f
  imm(B,12)
  jump Lregexp_escaped_char
1:
  cmp B,110
  ne 1f
  imm(B,10)
  jump Lregexp_escaped_char
1:
  cmp B,114
  ne 1f
  imm(B,13)
  jump Lregexp_escaped_char
1:
  cmp B,116
  ne 1f
  imm(B,9)
  jump Lregexp_escaped_char
1:
  cmp B,118
  ne 1f
  imm(B,11)
  jump Lregexp_escaped_char
1:
  cmp B,99
  ne 1f
  rx_unit(a,P)
  mov C,A
  bits(C,32)
  minus(C,97)
  cmp C,25
  ls 2f
  ld(C,K,8)
  mask(C,REGEXP_U+REGEXP_V)
  cmp C,0
  ne Lregexp_bad_unicode
  cmp E,0
  eq 3f
  cmp A,95
  eq 2f
  mov C,A
  minus(C,48)
  cmp C,9
  ls 2f
3:
  minus(P,2)
  imm(B,92)
  jump Lregexp_escaped_char
2:
  plus(P,2)
  mov B,A
  mask(B,31)
  jump Lregexp_escaped_char
1:
  imm(C,2)
  cmp B,120
  eq 2f
  cmp B,117
  ne Lregexp_identity
  imm(C,4)
  ld(A,K,8)
  mask(A,REGEXP_U+REGEXP_V)
  cmp A,0
  eq 2f
  rx_unit(a,P)
  cmp A,123
  ne 2f
  plus(P,2)
  rx_unit(a,P)
  cmp A,125
  eq Lregexp_bad_unicode
  imm(C,0)
2:
  mov F,P
  imm(D,0)
3:
  rx_unit(a,P)
  cmp C,0
  ne 4f
  cmp A,125
  ne 4f
  plus(P,2)
  mov B,D
  jump Lregexp_escaped_char
4:
  minus(A,48)
  cmp A,9
  ls 5f
  plus(A,48)
  bits(A,32)
  minus(A,97)
  cmp A,5
  hi 7f
  plus(A,10)
5:
  shlq(D,4)
  bits(D,A)
  imm(A,0x110000)
  cmp D,A
  hs Lregexp_bad_unicode
  plus(P,2)
  cmp C,0
  eq 3b
  minus(C,1)
  cmp C,0
  ne 3b
6:
  mov B,D
  shrq(D,10)
  cmp D,54
  ne Lregexp_escaped_char
  ld(A,K,8)
  mask(A,REGEXP_U+REGEXP_V)
  cmp A,0
  eq Lregexp_escaped_char
  mov A,P
  plus(A,12)
  ld(C,K,40)
  cmp A,C
  hi Lregexp_escaped_char
  mov C,P
  rx_unit(a,C)
  cmp A,92
  ne Lregexp_escaped_char
  plus(C,2)
  rx_unit(a,C)
  cmp A,117
  ne Lregexp_escaped_char
  plus(C,2)
  rx_unit(a,C)
  bits(A,32)
  cmp A,100
  ne Lregexp_escaped_char
  plus(C,2)
  rx_unit(a,C)
  bits(A,32)
  minus(A,99)
  cmp A,3
  hi Lregexp_escaped_char
  entry
  keep(B,R)
  plus(P,2)
  invoke(Lregexp_escape)
  take(A,R)
  mask(A,1023)
  plus(A,64)
  shlq(A,10)
  mask(B,1023)
  bits(B,A)
  imm(A,REGEXP_CHAR)
  leave
7:
  mov P,F
Lregexp_identity:
  ld(A,K,8)
  mask(A,REGEXP_U+REGEXP_V)
  cmp A,0
  eq Lregexp_escaped_char
  cmp E,0
  ne 3f
  imm(A,REGEXP_BUFFER_START)
  cmp B,65
  eq 4f
  imm(A,REGEXP_BUFFER_END)
  cmp B,122
  eq 4f
  imm(A,REGEXP_SOFT_END)
  cmp B,90
  ne 1f
4:
  ret
3:
  cmp B,45
  eq Lregexp_escaped_char
  cmp A,REGEXP_V
  ne 1f
  addr(C,Lregexp_set_punct)
2:
  byte(a,C,0)
  cmp A,0
  eq 1f
  cmp A,B
  eq Lregexp_escaped_char
  plus(C,1)
  jump 2b
1:
  addr(C,Lregexp_syntax_chars)
1:
  byte(a,C,0)
  cmp A,0
  eq Lregexp_bad_escape
  plus(C,1)
  cmp A,B
  ne 1b
Lregexp_escaped_char:
  imm(A,REGEXP_CHAR)
  ret

  js_text Lregexp_syntax_chars,"^$\\.*+?()[]{}|/"
  js_text Lregexp_set_punct,"&!#%,$:;<=>@`~"
  js_text Lregexp_set_double,"&!#$%*+,.:;<=>?@^`~"
  js_text Lregexp_set_reserved,"()[{}/-|"
.p2align 2

Lregexp_parse_set:
  invoke(Lregexp_set_list)
  jump Lregexp_quantifier
Lregexp_set_list:
  entry
  check_stack
  imm(B,REGEXP_SET)
  rx_unit(a,P)
  cmp A,94
  ne 1f
  plus(B,1)
  plus(P,2)
1:
  st(B,R,8)
Lregexp_set_next:
  ld(A,K,40)
  cmp P,A
  hs Lregexp_bad_class_end
  rx_unit(a,P)
  cmp A,93
  ne 1f
  plus(P,2)
  leave
1:
  ld(D,K,8)
  mask(D,REGEXP_V)
  cmp D,0
  eq Lregexp_set_operand
  ld(D,R,16)
  cmp D,0
  eq Lregexp_set_operand
  imm(E,REGEXP_INTERSECT)
  cmp A,38
  eq 1f
  cmp A,45
  ne 2f
  imm(E,REGEXP_SUBTRACT)
1:
  mov C,P
  plus(C,2)
  rx_unit(b,C)
  cmp B,A
  eq Lregexp_set_operator
2:
  ld(B,D,8)
  cmp B,REGEXP_INTERSECT
  hs Lregexp_bad_set_operation
Lregexp_set_operand:
  invoke(Lregexp_set_char)
  mov C,B
  rx_unit(d,P)
  cmp D,45
  ne 2f
  plus(P,2)
  rx_unit(d,P)
  cmp D,93
  eq 1f
  cmp D,45
  ne 3f
  ld(E,K,8)
  mask(E,REGEXP_V)
  cmp E,0
  eq 3f
1:
  minus(P,2)
2:
  invoke(Lregexp_set_member)
  jump Lregexp_set_next
3:
  keep(A,B)
  keep(P,R)
  invoke(Lregexp_set_char)
  mov C,B
  mov D,A
  take(E,R)
  take(A,B)
  cmp A,0
  ne 4f
  cmp D,0
  ne 4f
  cmp C,B
  lo Lregexp_bad_range
  imm(A,1)
  jump 2b
4:
  // Annex B: an escape makes the hyphen a member like both of its sides.
  ld(E,K,8)
  mask(E,REGEXP_U+REGEXP_V)
  cmp E,0
  ne Lregexp_bad_class
  keep(C,D)
  mov C,B
  invoke(Lregexp_set_member)
  imm(A,REGEXP_CHAR)
  imm(B,45)
  mov C,B
  invoke(Lregexp_set_member)
  take(B,A)
  mov C,B
  jump 2b

// Add a member to the set in the frame of Lregexp_set_list.
// In: A = kind, B = first unit or operand, C = last unit
// Clobbers: D, E, F
// Preserves: A, B, C, P, K, J, S, R
Lregexp_set_member:
  entry
  keep(A,B)
  keep(C,C)
  regexp_alloc D,32,E,F
  take(C,F)
  take(A,B)
  ld(E,R,16)
  st(E,D,0)
  st(A,D,8)
  st(B,D,16)
  st(C,D,24)
  st(D,R,16)
  leave

// Set operators combine single operands. A union, a range, or a different
// operator must be nested in its own brackets.
Lregexp_set_operator:
  ld(C,D,0)
  cmp C,0
  ne Lregexp_bad_set_operation
  ld(C,D,8)
  cmp C,1
  eq Lregexp_bad_set_operation
  cmp C,REGEXP_INTERSECT
  lo 1f
  cmp C,E
  ne Lregexp_bad_set_operation
1:
  plus(P,4)
  rx_unit(a,P)
  cmp A,93
  eq Lregexp_bad_set_operation
  cmp A,38
  eq Lregexp_bad_set_operation
  keep(D,E)
  invoke(Lregexp_set_char)
  take(D,E)
  regexp_alloc F,32,G,H
  imm(C,0)
  st(C,F,0)
  st(A,F,8)
  st(B,F,16)
  st(B,F,24)
  regexp_alloc A,32,G,H
  st(C,A,0)
  st(E,A,8)
  st(D,A,16)
  st(F,A,24)
  st(A,R,16)
  jump Lregexp_set_next

Lregexp_set_char:
  ld(A,K,40)
  cmp P,A
  hs Lregexp_bad_class_end
  rx_unit(a,P)
  plus(P,2)
  cmp A,92
  ne 1f
  imm(E,1)
  jump Lregexp_escape
1:
  entry
  ld(B,K,8)
  mask(B,REGEXP_U+REGEXP_V)
  cmp B,0
  eq 2f
  cmp B,REGEXP_V
  ne 3f
  cmp A,91
  ne 4f
  regexp_alloc R,24,C,D
  imm(C,0)
  st(C,R,16)
  invoke(Lregexp_set_list)
  ld(A,R,8)
  ld(B,R,16)
  leave
4:
  addr(C,Lregexp_set_reserved)
4:
  byte(d,C,0)
  cmp D,0
  eq 5f
  cmp A,D
  eq Lregexp_bad_set_char
  plus(C,1)
  jump 4b
5:
  rx_unit(b,P)
  cmp A,B
  ne 3f
  addr(C,Lregexp_set_double)
4:
  byte(d,C,0)
  cmp D,0
  eq 3f
  cmp A,D
  eq Lregexp_bad_set_char
  plus(C,1)
  jump 4b
3:
  invoke(Lregexp_surrogate)
2:
  mov B,A
  imm(A,REGEXP_CHAR)
  leave

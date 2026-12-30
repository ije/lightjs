// Signs, currencies, units and grouping.

Lintl_pattern:
  invoke(Lintl_start)
  ld(H,R,64)
  ld(C,R,0)
  cmp C,117
  eq 1f
  // A relative time only needs the category.
  cmp C,100
  ne 4f
1:
  ld(B,H,496)
  cmp B,0
  eq 4f
  imm(D,PLURAL_OTHER)
  ld(C,R,56)
  cmp C,0
  ne 2f
  ld(A,R,16)
  ld(D,R,24)
  ld(E,R,32)
  ld(C,R,128)
  keep(H,H)
  invoke(Lintl_plural_category)
  mov D,H
  take(H,T)
2:
  st(D,H,504)
  ld(C,R,0)
  cmp C,117
  ne 4f
  ld(A,H,INTL_unit)
  imm(B,Tag)
  cmp A,B
  ne 1f
  ld(A,H,464)
  untag A
  invoke(Lintl_currency_text)
  addr(B,Lintl_currency)
  jump 11f
1:
  ld(C,H,INTL_unitText)
  cmp C,B
  eq 12f
  mov A,C
  untag A
  invoke(Lintl_unit_joined)
  addr(B,Lintl_unit)
  jump 11f
12:
  untag A
  ld(B,H,464)
  ld(C,H,INTL_unitDisplay)
  untag C
  byte(c,C,0)
  invoke(Lintl_unit_pattern)
  addr(B,Lintl_unit)
11:
  st(E,R,152)
  keep(B,B)
  mov G,A
  cmp E,0
  eq 31f
2:
  cmp G,E
  hs 31f
  byte(b,G,0)
  plus(G,1)
  cmp B,64
  ne 2b
  mov E,G
  minus(E,1)
  byte(c,E,-1)
  cmp C,32
  ne 2f
  minus(E,1)
2:
  ld(B,SP,0)
  invoke(Lintl_fragment)
  byte(c,G,-2)
  cmp C,32
  ne 2f
  addr(A,Lintl_space)
  invoke(Lintl_separator)
2:
  mov A,G
31:
  st(A,R,120)
  take(B,C)
4:
  ld(C,H,INTL_signDisplay)
  untag C
  byte(d,C,0)
  byte(e,C,2)
  // G is 0 without a sign, 1 for a minus and 2 for a plus.
  imm(G,0)
  cmp E,118
  eq Lintl_prefix
  cmp D,101
  eq 1f
  cmp D,110
  ne 3f
1:
  ld(B,R,56)
  cmp B,78
  eq Lintl_prefix
  cmp B,73
  eq 3f
  ld(A,R,16)
  ld(B,R,32)
2:
  cmp A,B
  hs Lintl_prefix
  byte(f,A,0)
  plus(A,1)
  cmp F,48
  eq 2b
3:
  imm(G,1)
  ld(B,R,8)
  cmp B,0
  ne Lintl_prefix
  imm(G,0)
  cmp D,101
  eq 5f
  cmp E,119
  ne Lintl_prefix
5:
  imm(G,2)
Lintl_prefix:
  ld(A,R,0)
  imm(C,8)
  cmp A,112
  eq 1f
  cmp A,99
  imm(C,4)
  ne 1f
  imm(C,12)
  cmp G,2
  eq 1f
  ld(B,H,INTL_currencySign)
  untag B
  byte(b,B,0)
  cmp B,97
  ne 1f
  imm(C,16)
1:
  cmp G,0
  eq 2f
  plus(C,2)
2:
  ld(A,H,480)
  plus(A,C)
  ld(A,A,0)
  mask(A,65535)
  addr(B,Lintl_number_patterns)
  plus(A,B)
  mov D,G
  invoke(Lintl_affix)
  st(A,R,40)
  ld(C,R,56)
  cmp C,0
  eq Lintl_integral
  ld(A,H,488)
  addr(B,Lintl_nan)
  cmp C,78
  eq 1f
  addr(A,Lintl_infinity)
  addr(B,Lintl_infinite)
1:
  invoke(Lintl_emit)
  jump Lintl_suffix

Lintl_integral:
  ld(B,R,64)
  ld(C,B,480)
  byte(d,C,2)
  ld(C,B,INTL_useGrouping)
  tagged B,2
  cmp C,B
  eq 1f
  untag C
  byte(c,C,1)
  cmp C,117
  eq 3f
  cmp C,105
  ne 2f
  cmp D,5
  hs 3f
  imm(D,5)
  jump 3f
1:
  imm(D,-1)
  jump 3f
2:
  imm(D,4)
3:
  ld(A,R,16)
  ld(H,R,24)
  mov E,H
  invoke(Lintl_group_digits)
  ld(G,R,32)
  cmp H,G
  hs Lintl_suffix
  invoke(Lintl_decimal_symbol)
  addr(B,Lintl_decimal)
  invoke(Lintl_emit)
  mov A,H
  mov E,G
  addr(B,Lintl_fraction)
  invoke(Lintl_fragment)
Lintl_suffix:
  ld(G,R,144)
  cmp G,0
  eq 1f
  byte(a,G,0)
  cmp A,32
  ne 2f
  plus(G,1)
  addr(A,Lintl_space)
  jump 3f
2:
  cmp A,194
  ne 2f
  plus(G,2)
  addr(A,Lintl_nbsp)
  jump 3f
2:
  cmp A,226
  ne 4f
  plus(G,3)
  addr(A,Lintl_narrow_space)
3:
  invoke(Lintl_separator)
4:
  mov E,G
2:
  byte(a,E,0)
  cmp A,32
  lo 3f
  plus(E,1)
  jump 2b
3:
  mov A,G
  addr(B,Lintl_compact_type)
  invoke(Lintl_fragment)
  jump Lintl_style_suffix
1:
  ld(A,R,136)
  cmp A,0
  eq Lintl_style_suffix
  addr(A,Lintl_exponent)
  addr(B,Lintl_exponent_sep)
  invoke(Lintl_emit)
  ld(G,R,128)
  cmp G,0
  negv 1f
  jump 2f
1:
  addr(A,Lintl_negative)
  addr(B,Lintl_exponent_sign)
  invoke(Lintl_emit)
  imm(A,0)
  minus(A,G)
  mov G,A
2:
  mov A,G
  mov B,R
  plus(B,168)
  mov E,B
3:
  calendar_div 10
  plus(C,48)
  minus(B,1)
  put(c,B,0)
  cmp A,0
  ne 3b
  mov A,B
  addr(B,Lintl_exponent_int)
  invoke(Lintl_fragment)
Lintl_style_suffix:
  ld(A,R,40)
  imm(D,0)
  invoke(Lintl_affix)
  ld(C,R,0)
  cmp C,117
  ne Lintl_finish
  ld(D,R,64)
  ld(D,D,INTL_unit)
  imm(C,Tag)
  addr(B,Lintl_unit)
  cmp D,C
  ne 1f
  addr(B,Lintl_currency)
1:
  ld(A,R,120)
  ld(E,R,152)
  cmp A,E
  eq Lintl_finish
  invoke(Lintl_unit_output)
  jump Lintl_finish

Lintl_decimal_symbol:
  ld(B,R,64)
  ld(B,B,480)
  byte(b,B,0)
  addr(A,Lintl_number_separators)
  plus(A,B)
  ret

// Emit an integer with the group separators of the locale.
// In: A = first digit, E = end, D = digits of the shortest grouped number
// Clobbers: A, B, C, D, E, F, T
// Preserves: G, H, P, K, J, S, R
Lintl_group_digits:
  entry
  keep(G,H)
  mov G,A
  mov H,E
  mov A,E
  minus(A,G)
  cmp A,D
  lo 3f
  ld(B,R,64)
  ld(B,B,480)
  byte(b,B,3)
  minus(A,3)
  cmp B,2
  eq 1f
  calendar_div 3
  imm(B,3)
  jump 4f
1:
  calendar_div 2
  imm(B,2)
4:
  keep(B,B)
  cmp C,0
  ne 2f
  mov C,B
2:
  mov A,G
  plus(G,C)
  mov E,G
  addr(B,Lintl_integer)
  invoke(Lintl_fragment)
  ld(B,R,64)
  ld(B,B,480)
  byte(b,B,1)
  addr(A,Lintl_number_separators)
  plus(A,B)
  addr(B,Lintl_group)
  invoke(Lintl_emit)
  ld(C,SP,0)
  mov A,H
  minus(A,G)
  cmp A,3
  hi 2b
  plus(SP,16)
3:
  mov A,G
  mov E,H
  addr(B,Lintl_integer)
  invoke(Lintl_fragment)
  take(G,H)
  leave

// Emit a pattern of Lintl_number_patterns up to its number or end.
// In: A = pattern, D = 2 to replace a minus with a plus
// Out: A = rest of the pattern
// Clobbers: B, C, D, E, F, T
// Preserves: G, H, P, K, J, S, R
Lintl_affix:
  entry
  keep(G,H)
  keep(D,D)
  mov G,A
Lintl_affix_next:
  byte(c,G,0)
  cmp C,0
  eq 5f
  plus(G,1)
  cmp C,35
  eq 5f
  cmp C,36
  eq Lintl_affix_money
  addr(B,Lintl_percent)
  addr(A,Lintl_pct)
  cmp C,37
  eq 4f
  addr(A,Lintl_arabic_pct)
  cmp C,38
  eq 4f
  ld(D,SP,0)
  cmp D,2
  addr(B,Lintl_minus)
  ne 1f
  addr(B,Lintl_plus)
1:
  addr(A,Lintl_negative)
  cmp C,45
  eq 3f
  addr(A,Lintl_wide_minus)
  cmp C,126
  eq 3f
  mov A,G
  minus(A,1)
  mov E,G
2:
  byte(c,E,0)
  mov D,C
  minus(D,40)
  cmp D,1
  ls 1f
  cmp C,32
  eq 1f
  cmp C,127
  lo 2f
1:
  plus(E,1)
  jump 2b
2:
  mov G,E
  addr(B,Lintl_literal)
  invoke(Lintl_fragment)
  jump Lintl_affix_next
3:
  cmp D,2
  ne 4f
  addr(A,Lintl_positive)
4:
  invoke(Lintl_emit)
  jump Lintl_affix_next
5:
  mov A,G
  plus(SP,16)
  take(G,H)
  leave

// A letter next to the number needs a space.
Lintl_affix_money:
  ld(A,R,64)
  ld(A,A,504)
  mov H,A
  byte(c,G,-2)
  cmp C,35
  ne 1f
  byte(c,H,0)
  bits(C,32)
  minus(C,97)
  cmp C,25
  hi 1f
  addr(A,Lintl_nbsp)
  invoke(Lintl_separator)
1:
  mov A,H
  addr(B,Lintl_currency)
  invoke(Lintl_emit)
  byte(c,G,0)
  cmp C,35
  ne Lintl_affix_next
2:
  byte(c,H,0)
  plus(H,1)
  cmp C,0
  ne 2b
  byte(c,H,-2)
  bits(C,32)
  minus(C,97)
  cmp C,25
  hi Lintl_affix_next
  addr(A,Lintl_nbsp)
  invoke(Lintl_separator)
  jump Lintl_affix_next

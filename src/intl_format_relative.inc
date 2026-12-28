// Intl.RelativeTimeFormat. intl_relative_data.inc has the patterns.

.macro if_rel_unit name,n
  .asciz "\name"
  .byte \n
  .asciz "\name"
  .asciz "\name\()s"
  .byte \n
  .asciz "\name"
.endm
Lintl_rel_units:
  if_rel_unit second,1
  if_rel_unit minute,2
  if_rel_unit hour,3
  if_rel_unit day,4
  if_rel_unit week,5
  if_rel_unit month,6
  if_rel_unit quarter,7
  if_rel_unit year,8
  .byte 0
  js_text Lintl_min2,"min2"
.p2align 2

Lintl_relative:
  invoke(Lto_number)
  mov B,A
  shrq(B,63)
  st(B,R,8)
  shlq(A,1)
  shrq(A,1)
  st(A,R,0)
  ld(A,R,112)
  imm(C,Template)
  invoke(Lunary)
  untag A
  addr(B,Lintl_rel_units)
  invoke(Llocale_alias)
  cmp B,0
  eq Lthrow_relative_unit
  byte(b,A,0)
  minus(B,1)
  st(B,R,24)
  plus(A,1)
  text_value A
  untag A
  st(A,R,16)
  ld(A,R,0)
  imm(C,0x7ff0000000000000)
  cmp A,C
  hs Lthrow_relative_number
  ld(G,R,64)
  ld(A,G,40)
  ld(A,A,LOCALE_LANG)
  untag A
  intl_table(B,TABLE_RELATIVE_CODES)
  invoke(Llocale_alias)
  imm(C,1)
  cmp B,0
  eq 1f
  byte(c,A,0)
1:
  st(C,R,32)
  minus(C,1)
  calendar_mul C,24
  ld(B,R,24)
  plus(C,B)
  ld(A,G,INTL_style)
  untag A
  byte(a,A,0)
  cmp A,108
  eq 2f
  plus(C,8)
  cmp A,115
  eq 2f
  plus(C,8)
2:
  calendar_mul C,42
  intl_table(H,TABLE_RELATIVE_RULES)
  plus(H,C)
  ld(A,R,0)
  invoke(Ldate_integer)
  mov B,A
  invoke(Ldate_number)
  ld(C,R,0)
  cmp A,C
  ne Lintl_relative_fractional
  cmp B,2
  hi 3f
  ld(A,G,INTL_numeric)
  untag A
  byte(a,A,1)
  cmp A,117
  ne 3f
  mov A,H
  plus(A,36)
  mov C,B
  shlq(C,1)
  ld(D,R,8)
  cmp D,0
  eq 2f
  minus(A,C)
  jump 9f
2:
  plus(A,C)
9:
  ld(A,A,0)
  mask(A,65535)
  cmp A,0
  eq 3f
  intl_table(B,TABLE_RELATIVE_TEXT)
  plus(A,B)
  imm(C,0)
  st(C,R,120)
  invoke(Lintl_start)
  invoke(Lintl_separator)
  jump Lintl_finish
3:
Lintl_relative_fractional:
  // The number has its own formatter, which also finds the category.
  st(H,R,144)
  ld(A,G,472)
  cmp A,0
  ne 1f
  ld(A,G,32)
  keep(A,A)
  mov D,SP
  plus(D,16)
  imm(F,1)
  imm(C,IntlNumber)
  invoke(Lintl_new)
  plus(SP,16)
  untag A
  ld(B,R,32)
  intl_table(C,TABLE_RELATIVE_PLURALS)
  plus(B,C)
  byte(b,B,0)
  shlq(B,3)
  addr(C,Lintl_plural_rules-8)
  plus(B,C)
  st(B,A,496)
  ld(G,R,64)
  st(A,G,472)
1:
  keep(G,R)
  st(A,R,64)
  imm(C,IntlNumber)
  st(C,R,104)
  ld(A,R,0)
  invoke(Lintl_range_parts)
  ld(C,R,64)
  ld(C,C,504)
  take(G,R)
  st(G,R,64)
  ld(H,R,144)
  st(A,R,144)
  st(B,R,152)
  cmp C,PLURAL_ONE
  eq Lintl_relative_pattern
  plus(H,4)
  cmp C,PLURAL_FEW
  eq Lintl_relative_pattern
  plus(H,4)
  cmp C,PLURAL_MANY
  eq Lintl_relative_pattern
  plus(H,4)
  // French and Portuguese keep the plural in the second column. The last
  // one holds the singular of 1.5.
  ld(C,R,32)
  cmp C,4
  eq 1f
  cmp C,7
  ne Lintl_relative_pattern
1:
  minus(H,8)
Lintl_relative_pattern:
  ld(A,R,8)
  shlq(A,4)
  plus(H,A)
  ld(A,H,0)
  mov B,A
  mask(A,65535)
  shrq(B,16)
  mask(B,65535)
  intl_table(C,TABLE_RELATIVE_TEXT)
  plus(A,C)
  plus(B,C)
  st(A,R,40)
  st(B,R,48)
  ld(G,R,144)
  ld(H,R,152)
  invoke(Lintl_start)
  imm(A,0)
  st(A,R,120)
  ld(A,R,40)
  byte(b,A,0)
  cmp B,0
  eq 1f
  invoke(Lintl_separator)
1:
  ld(A,R,16)
  st(A,R,120)
  invoke(Lintl_range_write)
  imm(A,0)
  st(A,R,120)
  ld(A,R,48)
  byte(b,A,0)
  cmp B,0
  eq Lintl_finish
  invoke(Lintl_separator)
  jump Lintl_finish

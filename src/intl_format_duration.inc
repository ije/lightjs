  js_text Lintl_auto,"auto"
  js_text Lintl_pair,"2-digit"
.p2align 4
.p2align 3
.set Lintl_duration_singular,.+STR_HEAD
  js_text_row Lintl_duration_singular_year,"year"
  js_text_row Lintl_duration_singular_month,"month"
  js_text_row Lintl_duration_singular_week,"week"
  js_text_row Lintl_duration_singular_day,"day"
  js_text_row Lintl_duration_singular_hour,"hour"
  js_text_row Lintl_duration_singular_minute,"minute"
  js_text_row Lintl_duration_singular_second,"second"
  js_text_row Lintl_duration_singular_millisecond,"millisecond"
  js_text_row Lintl_duration_singular_microsecond,"microsecond"
  js_text_row Lintl_duration_singular_nanosecond,"nanosecond"

Lintl_duration_defaults:
  ld(A,R,40)
  ld(A,A,LOCALE_LANG)
  untag A
  invoke(Lintl_unit_table)
  invoke(Lintl_number_record)
  jump Lintl_initialized

// Fill in and check the options of one unit as soon as both are read.
// In: D the display slot, R formatter.
Lintl_duration_unit:
  entry
  ld(H,R,INTL_style)
  untag H
  byte(h,H,0)
  mov B,D
  minus(B,8)
  mov G,B
  minus(G,R)
  minus(G,INTL_units)
  shrq(G,4)
  // F tells that the unit before this one is numeric.
  imm(F,0)
  cmp G,0
  eq 1f
  ld(C,B,-16)
  untag C
  byte(d,C,0)
  cmp D,50
  eq 2f
  byte(d,C,1)
  cmp D,117
  ne 1f
2:
  imm(F,1)
1:
  imm(E,Tag)
  ld(A,B,0)
  cmp A,E
  ne 3f
  cmp F,0
  ne 2f
  ld(A,R,INTL_style)
  cmp H,100
  ne 3f
  addr(A,Lintl_short)
  cmp G,4
  lo 2f
2:
  cmp G,4
  lo 2f
  addr(A,Lintl_numeric)
2:
  text_value A
3:
  mov C,A
  untag C
  byte(d,C,0)
  cmp D,50
  eq 4f
  byte(d,C,1)
  cmp D,117
  eq 4f
  cmp F,0
  ne Lthrow_duration_style
  jump 5f
4:
  cmp F,0
  eq 4f
  cmp G,6
  hi 4f
  addr(A,Lintl_pair)
  imm(D,StrTag)
  bits(A,D)
4:
  imm(F,1)
5:
  ld(D,B,0)
  st(A,B,0)
  ld(A,B,8)
  cmp A,E
  ne 7f
  addr(A,Lintl_auto)
  cmp D,E
  eq 9f
  cmp F,0
  eq 5f
9:
  cmp G,4
  lo 6f
  cmp G,6
  hi 6f
  cmp H,100
  eq 5f
  cmp F,0
  eq 6f
5:
  addr(A,Lintl_grouping)
6:
  text_value A
  st(A,B,8)
7:
  cmp G,7
  lo 8f
  cmp F,0
  eq 8f
  untag A
  byte(a,A,1)
  cmp A,108
  eq Lthrow_duration_style
8:
  leave

Lintl_duration_local:
  keep(A,R)
  imm(C,IntlDuration)
  invoke(Lintl_new)
  mov R,A
  untag R
  take(A,B)
  imm(C,IntlDuration)
  imm(G,29)
  jump Lintl_call

Lintl_duration:
  imm(C,TmDuration)
  invoke(Ltemporal_from)
  untag A
  st(A,R,0)
  ld(B,A,112)
  st(B,R,16)
  imm(B,0)
  st(B,R,8)
  st(B,R,32)
  st(B,R,48)
  st(B,R,112)
  ld(H,R,64)
  invoke(Lintl_list_pattern)
  st(A,R,40)
  plus(H,INTL_units)
  imm(G,0)
  minus(SP,320)
  check_stack
// Collect visible units before choosing list separators. Numeric time
// fields form one list element. Each record stores style, index, whole
// seconds (or an unscaled value) and nanoseconds.
Lintl_duration_step:
  ld(A,H,0)
  untag A
  byte(b,A,0)
  byte(c,A,1)
  cmp C,117
  ne 1f
  imm(B,117)
1:
  st(B,R,24)
  ld(F,R,0)
  mov A,G
  shlq(A,3)
  plus(A,F)
  ld(A,A,32)
  imm(C,0)
  cmp G,6
  lo Lintl_duration_test
  cmp G,9
  eq Lintl_duration_sub
  ld(D,H,16)
  untag D
  byte(d,D,1)
  cmp D,117
  ne 1f
  st(G,R,112)
  cmp G,6
  ne Lintl_duration_sub
  ld(D,F,120)
  plus(A,D)
  ld(C,F,128)
  jump Lintl_duration_test
1:
  cmp G,6
  eq Lintl_duration_test
Lintl_duration_sub:
  keep(H,G)
  imm(E,0)
  imm(C,0)
  ld(A,R,112)
  cmp A,0
  ne 1f
  cmp G,9
  ne 2f
1:
  literal 0x451dcd6500000000
  mov H,A
  ld(A,R,0)
  ld(A,A,104)
  calendar_const D,1000000000
  invoke(Lduration_split)
  mov E,A
  cmp G,9
  eq 4f
2:
  cmp G,8
  eq 2f
  ld(A,R,112)
  cmp A,0
  eq 3f
2:
  keep(E,C)
  literal 0x447e848000000000
  mov H,A
  ld(A,R,0)
  ld(A,A,96)
  calendar_const D,1000000
  invoke(Lduration_split)
  take(E,D)
  plus(E,A)
  calendar_mul C,1000
  plus(C,D)
  cmp G,8
  eq 4f
3:
  keep(E,C)
  literal 0x43df400000000000
  mov H,A
  ld(A,R,0)
  ld(A,A,88)
  imm(D,1000)
  invoke(Lduration_split)
  take(E,D)
  plus(E,A)
  calendar_mul C,1000000
  plus(C,D)
4:
  mov A,C
  calendar_div 1000000000
  plus(A,E)
  take(H,G)
Lintl_duration_test:
  cmp A,0
  ne 2f
  cmp C,0
  ne 2f
  ld(D,H,8)
  untag D
  byte(d,D,1)
  cmp D,108
  eq 2f
  cmp G,5
  ne Lintl_duration_next
  ld(D,R,32)
  cmp D,0
  eq Lintl_duration_next
  ld(D,H,24)
  untag D
  byte(d,D,1)
  cmp D,108
  eq 2f
  ld(F,R,0)
  ld(D,F,80)
  ld(E,F,120)
  bits(D,E)
  ld(E,F,128)
  bits(D,E)
  cmp D,0
  eq Lintl_duration_next
2:
  ld(D,R,16)
  cmp D,0
  negv 1f
  jump 2f
1:
  imm(D,0)
  minus(D,A)
  mov A,D
  imm(D,0)
  minus(D,C)
  mov C,D
2:
  ld(B,R,24)
  ld(D,R,8)
  mov E,D
  shlq(E,5)
  mov F,SP
  plus(F,E)
  st(B,F,0)
  st(G,F,8)
  st(A,F,16)
  st(C,F,24)
  plus(D,1)
  st(D,R,8)
  ld(D,R,32)
  cmp D,0
  ne Lintl_duration_next
  ld(D,R,48)
  plus(D,1)
  st(D,R,48)
  cmp B,50
  eq 1f
  cmp B,117
  ne Lintl_duration_next
1:
  st(D,R,32)
Lintl_duration_next:
  ld(A,R,112)
  cmp A,0
  ne 1f
  plus(G,1)
  plus(H,16)
  cmp G,10
  lo Lintl_duration_step
1:
  invoke(Lintl_start)
  ld(A,R,48)
  st(A,R,56)
  mov H,SP
Lintl_duration_emit:
  ld(A,R,8)
  cmp A,0
  eq Lintl_finish
  minus(A,1)
  st(A,R,8)
  ld(G,H,8)
  mov B,G
  shlq(B,TEXT_ROW_SHIFT)
  addr(A,Lintl_duration_singular)
  plus(A,B)
  st(A,R,120)
  ld(C,R,56)
  ld(B,R,48)
  cmp C,B
  eq 2f
  imm(A,0)
  st(A,R,120)
  cmp C,0
  ne 1f
  addr(A,Lintl_colon)
  jump 4f
1:
  ld(A,R,40)
  invoke(Lintl_list_separator)
4:
  byte(b,A,0)
  cmp B,0
  eq 1f
  invoke(Lintl_separator)
1:
  mov B,G
  shlq(B,TEXT_ROW_SHIFT)
  addr(A,Lintl_duration_singular)
  plus(A,B)
  st(A,R,120)
  jump 3f
2:
  ld(A,R,16)
  cmp A,0
  negv 2f
  jump 3f
2:
  ld(A,R,64)
  ld(A,A,480)
  ld(A,A,6)
  mask(A,65535)
  addr(B,Lintl_number_patterns)
  plus(A,B)
  imm(D,0)
  invoke(Lintl_affix)
3:
  ld(C,R,56)
  cmp C,0
  eq 4f
  minus(C,1)
  st(C,R,56)
4:
  mov F,R
  plus(F,148)
  ld(A,H,24)
  imm(E,9)
  invoke(Ldate_digits)
  imm(C,0x3030303030303030)
  st(C,F,0)
  mov F,B
  mov E,B
  cmp G,6
  ls 1f
  mov C,G
  minus(C,6)
  calendar_mul C,3
  plus(E,C)
1:
  st(E,R,24)
  ld(A,H,16)
1:
  calendar_div 10
  plus(C,48)
  minus(F,1)
  put(c,F,0)
  cmp A,0
  ne 1b
  ld(A,H,0)
  cmp A,50
  ne 2f
  mov C,E
  minus(C,F)
  cmp C,1
  ne 3f
  minus(F,1)
  imm(C,48)
  put(c,F,0)
  jump 3f
2:
  cmp A,117
  eq 3f
  mov A,E
  minus(A,1)
2:
  cmp F,A
  hs 2f
  byte(c,F,0)
  cmp C,48
  ne 2f
  plus(F,1)
  jump 2b
2:
  st(F,R,168)
  st(E,R,104)
  ld(B,R,64)
  ld(B,B,480)
  byte(d,B,2)
  jump 4f
3:
  imm(D,-1)
  st(F,R,168)
  st(E,R,104)
4:
  mov A,F
  invoke(Lintl_group_digits)
  ld(A,R,112)
  cmp A,0
  eq Lintl_duration_label
  cmp A,G
  ne Lintl_duration_label
  ld(B,R,24)
  mov F,B
  ld(A,R,64)
  ld(A,A,INTL_precision)
  imm(C,Tag)
  cmp A,C
  eq 3f
  invoke(Ldate_integer)
  plus(F,A)
  jump 4f
3:
  plus(F,9)
3:
  cmp F,B
  eq Lintl_duration_label
  byte(c,F,-1)
  cmp C,48
  ne 4f
  minus(F,1)
  jump 3b
4:
  st(F,R,104)
  cmp F,B
  eq Lintl_duration_label
  keep(B,F)
  invoke(Lintl_decimal_symbol)
  addr(B,Lintl_decimal)
  invoke(Lintl_emit)
  take(A,E)
  addr(B,Lintl_fraction)
  invoke(Lintl_fragment)
Lintl_duration_label:
  ld(C,H,0)
  cmp C,50
  eq 1f
  cmp C,117
  eq 1f
  ld(A,R,168)
  ld(D,R,24)
  ld(E,R,104)
  imm(C,0)
  ld(B,R,64)
  ld(B,B,496)
  keep(H,H)
  invoke(Lintl_plural_category)
  mov D,H
  take(H,T)
  ld(A,R,120)
  ld(B,R,64)
  ld(B,B,464)
  ld(C,H,0)
  invoke(Lintl_unit_pattern)
  addr(B,Lintl_unit)
  invoke(Lintl_unit_output)
1:
  plus(H,32)
  jump Lintl_duration_emit

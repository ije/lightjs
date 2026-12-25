Lintl_range_begin: .asciz "startRange"
Lintl_range_end: .asciz "endRange"
Lintl_shared: .asciz "shared"
Lintl_source: .asciz "source"
Lintl_dash: .asciz "–"
Lintl_spaced_dash: .asciz " – "
Lintl_portuguese_dash: .asciz " - "
Lintl_portugal: .asciz "pt-PT",""
Lintl_date_dash: .asciz " – "
Lintl_approx: .asciz "~"
Lintl_approx_type: .asciz "approximatelySign"
.p2align 2

// Partition each endpoint once, then merge matching fields by source.
Lintl_range:
  ld(B,R,112)
  imm(E,Tag)
  cmp A,E
  eq Lthrow_type_error
  cmp B,E
  eq Lthrow_type_error
  ld(C,R,104)
  cmp C,IntlDateTime
  ne 1f
  invoke(Lintl_formattable)
  keep(A,B)
  ld(A,R,112)
  invoke(Lintl_formattable)
  st(A,R,112)
  take(A,C)
  cmp B,C
  ne Lthrow_type_error
  cmp B,TmTime
  ne Lintl_range_dates
1:
  invoke(Lintl_range_both)
Lintl_range_compare:
  invoke(Lintl_start)
  ld(G,R,0)
  ld(H,R,8)
  ld(A,R,16)
  ld(B,R,24)
  cmp A,B
  ne Lintl_range_distinct
  st(A,R,32)
1:
  ld(A,R,32)
  cmp A,0
  eq 2f
  minus(A,1)
  st(A,R,32)
  ld(A,G,0)
  untag A
  ld(A,A,0)
  ld(A,A,16)
  ld(B,H,0)
  untag B
  ld(B,B,0)
  ld(B,B,16)
  keep(G,H)
  invoke(Lstring_compare)
  take(G,H)
  cmp A,0
  ne Lintl_range_distinct
  plus(G,8)
  plus(H,8)
  jump 1b
2:
  addr(A,Lintl_shared)
  st(A,R,120)
  ld(A,R,104)
  cmp A,IntlNumber
  ne 3f
  addr(A,Lintl_approx)
  addr(B,Lintl_approx_type)
  invoke(Lintl_emit)
3:
  ld(G,R,0)
  ld(H,R,16)
  invoke(Lintl_range_write)
  jump Lintl_finish

// Compare the dates of both endpoints, because hidden fields can differ.
// R+40 collects the difference: 1 for the day, 2 for the month, 4 for the year.
Lintl_range_dates:
  st(A,R,128)
  ld(B,R,64)
  st(B,R,136)
  minus(SP,INTL_SIZE)
  check_stack
  mov A,SP
  st(A,R,64)
  invoke(Lintl_range_copy)
  ld(B,R,64)
  imm(C,Tag)
  mov A,B
  plus(A,INTL_weekday)
1:
  st(C,A,0)
  plus(A,8)
  mov D,A
  minus(D,B)
  cmp D,INTL_formatMatcher
  lo 1b
  st(C,B,INTL_dateStyle)
  st(C,B,INTL_timeStyle)
  addr(A,Lintl_numeric)
  imm(E,StrTag)
  bits(A,E)
  st(A,B,INTL_year)
  st(A,B,INTL_month)
  st(A,B,INTL_day)
  addr(A,Lintl_short)
  bits(A,E)
  st(A,B,INTL_era)
  imm(A,0)
  st(A,B,488)
  st(A,R,40)
  ld(A,R,128)
  invoke(Lintl_range_both)
  ld(A,R,16)
  ld(B,R,24)
  cmp A,B
  eq 1f
  imm(C,7)
  st(C,R,40)
  jump 5f
1:
  ld(A,R,16)
  cmp A,0
  eq 5f
  imm(A,-1)
  invoke(Lintl_range_common)
  mov C,A
  ld(A,R,16)
  minus(A,1)
  st(A,R,16)
  st(A,R,24)
  cmp C,0
  ne 1b
  shlq(A,3)
  ld(B,R,0)
  plus(A,B)
  ld(A,A,0)
  untag A
  ld(A,A,0)
  ld(A,A,0)
  ld(A,A,16)
  untag A
  imm(C,1)
  addr(B,Lintl_fields+64)
  cmp A,B
  eq 3f
  imm(C,2)
  addr(B,Lintl_fields+48)
  cmp A,B
  eq 3f
  imm(C,4)
3:
  ld(B,R,40)
  bits(B,C)
  st(B,R,40)
  jump 1b
5:
  // Show the larger fields that differ and that the options leave out.
  ld(B,R,136)
  invoke(Lintl_range_copy)
  ld(B,R,64)
  ld(D,R,40)
  cmp D,0
  eq 9f
  imm(E,Tag)
  ld(A,B,INTL_dateStyle)
  cmp A,E
  ne 9f
  addr(F,Lintl_numeric)
  imm(A,StrTag)
  bits(F,A)
  ld(A,B,INTL_timeStyle)
  cmp A,E
  ne 6f
  ld(A,B,INTL_dayPeriod)
  cmp A,E
  ne 6f
  ld(A,B,INTL_hour)
  cmp A,E
  ne 6f
  ld(A,B,INTL_minute)
  cmp A,E
  ne 6f
  ld(A,B,INTL_second)
  cmp A,E
  ne 6f
  ld(A,B,INTL_fractionalSecondDigits)
  cmp A,E
  ne 6f
  ld(A,B,INTL_day)
  cmp A,E
  ne 7f
  ld(A,B,INTL_weekday)
  cmp A,E
  ne 9f
  // Smaller differences than the fields shown do not count.
  mask(D,6)
  ld(A,B,INTL_month)
  cmp A,E
  ne 8f
  mask(D,4)
  jump 8f
6:
  // A time without a date gets a full date.
  ld(A,B,INTL_day)
  cmp A,E
  ne 7f
  st(F,B,INTL_day)
  ld(A,B,INTL_weekday)
  cmp A,E
  ne 7f
  ld(A,B,INTL_month)
  cmp A,E
  ne 7f
  ld(A,B,INTL_year)
  cmp A,E
  ne 7f
  imm(D,7)
7:
  cmp D,2
  lo 9f
  ld(A,B,INTL_month)
  cmp A,E
  ne 1f
  st(F,B,INTL_month)
1:
  cmp D,4
  lo 9f
  ld(A,B,INTL_year)
  cmp A,E
  ne 9f
  st(F,B,INTL_year)
  jump 9f
8:
  st(D,R,40)
9:
  ld(A,R,128)
  invoke(Lintl_range_both)
  ld(A,R,40)
  cmp A,0
  eq Lintl_range_compare
  invoke(Lintl_start)

Lintl_range_distinct:
  imm(A,0)
  st(A,R,48)
  st(A,R,56)
  ld(B,R,104)
  cmp B,IntlDateTime
  eq Lintl_date_interval
  addr(A,Lintl_dash)
  st(A,R,40)
  ld(G,R,0)
  ld(B,G,0)
  untag B
  ld(B,B,0)
  ld(B,B,0)
  ld(B,B,16)
  untag B
  addr(C,Lintl_currency)
  cmp B,C
  eq 1f
  addr(C,Lintl_minus)
  cmp B,C
  eq 1f
  addr(C,Lintl_plus)
  cmp B,C
  ne 2f
1:
  addr(A,Lintl_spaced_dash)
  st(A,R,40)
2:
  ld(A,R,64)
  ld(A,A,40)
  ld(A,A,LOCALE_BASE)
  untag A
  addr(B,Lintl_portugal)
  invoke(Lintl_member)
  cmp A,0
  ne 2f
  jump 3f
2:
  addr(A,Lintl_portuguese_dash)
  st(A,R,40)
3:
  ld(A,R,64)
  ld(A,A,INTL_style)
  untag A
  byte(a,A,0)
  cmp A,99
  ne Lintl_interval_write
  // The end has the only name of a currency. Signs join symbols alone.
  ld(A,R,64)
  ld(A,A,496)
  cmp A,0
  ne Lintl_interval_tail
  imm(A,0)
  invoke(Lintl_range_common)
  addr(B,Lintl_plus)
  cmp A,B
  eq 4f
  addr(B,Lintl_minus)
  cmp A,B
  ne 6f
4:
  imm(A,1)
  st(A,R,48)
  invoke(Lintl_range_common)
  addr(B,Lintl_currency)
  cmp A,B
  ne 5f
  imm(A,2)
  st(A,R,48)
5:
  ld(A,R,40)
  addr(B,Lintl_spaced_dash)
  cmp A,B
  ne 6f
  addr(A,Lintl_dash)
  st(A,R,40)
6:
  imm(A,-1)
  invoke(Lintl_range_common)
  addr(B,Lintl_currency)
  cmp A,B
  ne Lintl_interval_write
  jump Lintl_interval_tail

Lintl_date_interval:
  addr(A,Lintl_date_dash)
  st(A,R,40)
  imm(A,0)
4:
  ld(B,R,16)
  cmp A,B
  hs 2f
  ld(B,R,0)
  mov C,A
  shlq(C,3)
  plus(B,C)
  ld(B,B,0)
  untag B
  ld(B,B,0)
  ld(B,B,0)
  ld(B,B,16)
  untag B
  addr(C,Lintl_fields+96)
  cmp B,C
  ne 1f
  st(A,R,48)
  jump Lintl_interval_write
1:
  st(A,R,32)
  invoke(Lintl_range_common)
  cmp A,0
  eq 2f
  ld(A,R,32)
  plus(A,1)
  jump 4b
2:
  ld(A,R,64)
  ld(B,A,INTL_month)
  imm(C,Tag)
  cmp B,C
  ne 1f
  ld(B,A,INTL_dateStyle)
  cmp B,C
  eq Lintl_interval_write
  untag B
  byte(b,B,0)
  cmp B,115
  eq Lintl_interval_write
  jump 2f
1:
  untag B
  byte(b,B,0)
  cmp B,108
  eq 2f
  cmp B,115
  ne Lintl_interval_write
2:
  imm(A,-1)
  invoke(Lintl_range_common)
  addr(B,Lintl_fields+32)
  cmp A,B
  ne Lintl_interval_write
  imm(A,0)
  invoke(Lintl_range_common)
  addr(B,Lintl_fields+48)
  cmp A,B
  ne Lintl_interval_tail
  imm(A,2)
  st(A,R,48)
Lintl_interval_tail:
  imm(A,-2)
  invoke(Lintl_range_common)
  addr(B,Lintl_literal)
  cmp A,B
  ne Lintl_interval_write
  imm(A,2)
  st(A,R,56)
Lintl_interval_write:
  ld(A,R,48)
  ld(B,R,56)
  plus(B,A)
  ld(C,R,16)
  ld(D,R,24)
  cmp C,B
  ls 1f
  cmp D,B
  hi 2f
1:
  imm(A,0)
  imm(B,0)
  st(A,R,48)
  st(A,R,56)
2:
  minus(C,B)
  minus(D,B)
  st(C,R,16)
  st(D,R,24)
  ld(G,R,0)
  ld(B,R,8)
  mov H,A
  shlq(A,3)
  plus(B,A)
  st(B,R,8)
  plus(A,G)
  st(A,R,0)
  addr(A,Lintl_shared)
  st(A,R,120)
  invoke(Lintl_range_write)
  addr(A,Lintl_range_begin)
  st(A,R,120)
  ld(G,R,0)
  ld(H,R,16)
  invoke(Lintl_range_write)
  addr(A,Lintl_shared)
  st(A,R,120)
  ld(A,R,40)
  invoke(Lintl_separator)
  addr(A,Lintl_range_end)
  st(A,R,120)
  ld(G,R,8)
  ld(H,R,24)
  invoke(Lintl_range_write)
  ld(H,R,56)
  addr(A,Lintl_shared)
  st(A,R,120)
  invoke(Lintl_range_write)
  jump Lintl_finish

// Return the part type at a matching position, counting from either end.
Lintl_range_common:
  entry
  mov B,A
  ld(C,R,16)
  ld(D,R,24)
  cmp A,0
  negv 1f
  jump 2f
1:
  plus(A,C)
  plus(B,D)
2:
  cmp A,C
  hs 3f
  cmp B,D
  hs 3f
  shlq(A,3)
  shlq(B,3)
  ld(C,R,0)
  ld(D,R,8)
  plus(A,C)
  plus(B,D)
  ld(A,A,0)
  ld(B,B,0)
  untag A
  untag B
  ld(A,A,0)
  ld(B,B,0)
  ld(C,A,0)
  ld(D,B,0)
  ld(C,C,16)
  ld(D,D,16)
  cmp C,D
  ne 3f
  mov R,C
  ld(A,A,16)
  ld(B,B,16)
  invoke(Lstring_compare)
  cmp A,0
  ne 3f
  mov A,R
  untag A
  leave
3:
  imm(A,0)
  leave

Lintl_formattable:
  entry
  mov B,A
  shrq(B,48)
  imm(F,0xfffd)
  cmp B,F
  ne 1f
  mov B,A
  untag B
  ld(B,B,8)
  cmp B,TmDate
  lo 1f
  cmp B,TmZoned
  hi 1f
  mov C,B
  mask(C,127)
  cmp C,0
  eq 2f
1:
  invoke(Lto_number)
  imm(B,0)
2:
  leave

// Copy the formatter at B over the private copy in R+64.
Lintl_range_copy:
  ld(A,R,64)
  mov D,A
  plus(D,INTL_SIZE)
1:
  ld(C,B,0)
  st(C,A,0)
  plus(A,8)
  plus(B,8)
  cmp A,D
  lo 1b
  ret

// Partition A into R+0 and R+16, and the second endpoint into R+8 and R+24.
Lintl_range_both:
  entry
  invoke(Lintl_range_parts)
  st(A,R,0)
  st(B,R,16)
  ld(A,R,112)
  invoke(Lintl_range_parts)
  st(A,R,8)
  st(B,R,24)
  leave

Lintl_range_parts:
  entry
  ld(C,R,104)
  keep(A,A)
  mov D,SP
  plus(D,16)
  imm(F,1)
  ld(A,R,64)
  imm(B,ObjTag)
  bits(A,B)
  plus(C,30)
  invoke(Lintl_method)
  plus(SP,16)
  untag A
  ld(B,A,0)
  ld(A,A,16)
  cmp B,0
  eq Lthrow_type_error
  mov D,A
  mov E,B
2:
  ld(F,D,0)
  untag F
  ld(F,F,0)
  ld(F,F,0)
  ld(F,F,16)
  untag F
  addr(G,Lintl_nan)
  cmp F,G
  eq Lthrow_range_error
  plus(D,8)
  minus(E,1)
  cmp E,0
  ne 2b
  leave

// Only read our own newly created { type, value } records.
Lintl_range_write:
  entry
1:
  cmp H,0
  eq 2f
  ld(A,G,0)
  untag A
  ld(C,A,0)
  ld(A,C,16)
  untag A
  ld(B,C,0)
  ld(B,B,16)
  untag B
  invoke(Lintl_emit)
  plus(G,8)
  minus(H,1)
  jump 1b
2:
  leave

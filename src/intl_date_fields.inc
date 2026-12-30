// Write one date field.

// The pattern emits the same fields and literals for format and formatToParts.
Lintl_date_token:
  cmp C,16
  ne 1f
  addr(G,Lintl_dmy+5)
  imm(B,4)
  st(B,R,136)
  jump Lintl_date_field
1:
  cmp C,50
  lo 2f
  minus(C,50)
  shlq(C,1)
  intl_table(A,TABLE_DATE_LITERALS)
  plus(A,C)
  ld(A,A,0)
  mask(A,65535)
  intl_table(B,TABLE_DATE_NAMES)
  plus(A,B)
  addr(B,Lintl_literal)
  jump Lintl_date_word
2:
  cmp C,27
  ne 3f
  mov A,G
  invoke(Lskip_name)
  addr(B,Lintl_fields_era)
  jump Lintl_date_word
3:
  cmp C,26
  hs Lintl_date_label
  // 17..19 force numeric, 20..22 use the option, 23..25 force two digits.
  imm(E,1)
  cmp C,20
  hs 1f
  minus(C,15)
  jump 2f
1:
  cmp C,23
  lo 1f
  imm(E,2)
  minus(C,21)
  jump 2f
1:
  minus(C,18)
  mov B,C
  shlq(B,3)
  mov A,H
  plus(A,B)
  ld(A,A,INTL_weekday)
  untag A
  cmp A,0
  eq 2f
  byte(a,A,0)
  cmp A,50
  ne 2f
  imm(E,2)
2:
  mov B,C
  shlq(B,TEXT_ROW_SHIFT)
  addr(A,Lintl_fields)
  plus(B,A)
  cmp C,2
  eq Lintl_date_year
  ld(A,R,16)
  cmp C,4
  eq 3f
  ld(A,R,8)
  plus(A,1)
3:
  cmp A,10
  lo Lintl_date_digits
  imm(E,2)
  jump Lintl_date_digits

Lintl_date_label:
  ld(A,H,INTL_dateData)
  cmp C,26
  ne 1f
  ld(C,R,144)
  plus(A,C)
  jump 2f
1:
  mov D,C
  mask(D,1)
  minus(C,26)
  mask(C,-2)
  plus(A,C)
  cmp D,0
  eq 1f
2:
  addr(B,Lintl_fields)
  ld(C,R,56)
  jump 3f
1:
  addr(B,Lintl_fields_month)
  ld(C,R,8)
3:
  ld(A,A,0)
  mask(A,65535)
  keep(G,H)
  intl_table(G,TABLE_DATE_NAMES)
  plus(G,A)
4:
  cmp C,0
  eq 5f
  invoke(Lskip_name)
  minus(C,1)
  jump 4b
5:
  mov A,G
  take(G,H)
  jump Lintl_date_word

Lintl_date_region:
  ld(B,R,64)
  ld(B,B,40)
  ld(B,B,LOCALE_MAX)
  ld(G,B,LOCALE_REGION)
  untag G
  cmp G,0
  ne 1f
  addr(G,Llocale_world)
1:
  addr(A,Lintl_dmy)
  st(A,R,120)
  addr(A,Lintl_slash)
  st(A,R,128)
  mov A,G
  addr(B,Lintl_mdy_regions)
  invoke(Lintl_member)
  cmp A,0
  eq 1f
  addr(A,Lintl_mdy)
  st(A,R,120)
  jump 3f
1:
  mov A,G
  addr(B,Lintl_ymd_regions)
  invoke(Lintl_member)
  cmp A,0
  eq 2f
  addr(A,Lintl_ymd)
  st(A,R,120)
  addr(A,Lintl_negative)
  st(A,R,128)
  jump 3f
2:
  mov A,G
  addr(B,Lintl_dot_regions)
  invoke(Lintl_member)
  cmp A,0
  eq 3f
  addr(A,Lintl_dot)
  st(A,R,128)
3:
  mov A,G
  addr(B,Lintl_pad_regions)
  invoke(Lintl_member)
  st(A,R,144)
  ld(H,R,64)
  ld(G,R,120)
  imm(A,-1)
  st(A,R,136)
  imm(A,0)
  ld(B,H,INTL_month)
  untag B
  cmp B,0
  eq 1f
  byte(a,B,1)
  cmp A,117
  eq 2f
  cmp A,45
  eq 2f
  jump 3f
1:
  ld(B,H,INTL_dateStyle)
  untag B
  cmp B,0
  eq 3f
  byte(a,B,0)
  cmp A,115
  ne 3f
2:
  imm(A,0)
3:
  ld(B,R,72)
  cmp B,0
  eq 3f
  ld(B,B,16)
  cmp B,4
  ne 3f
  addr(B,Lintl_dmy)
  st(B,R,120)
  mov G,B
  imm(A,108)
3:
  st(A,R,152)
  invoke(Lintl_start)

Lintl_date_field:
  byte(c,G,0)
  cmp C,255
  ne 1f
  ld(A,R,136)
  cmp A,-1
  eq Lthrow_date_kind
  jump Lintl_finish
1:
  plus(G,1)
  cmp C,16
  hs Lintl_date_token
  cmp C,1
  ne 1f
  ld(B,R,72)
  cmp B,0
  eq 1f
  ld(B,B,8)
  cmp B,0
  eq Lintl_date_field
1:
  ld(B,R,112)
  plus(B,C)
  byte(b,B,0)
  cmp B,48
  eq Lintl_date_field
  mov B,C
  shlq(B,3)
  plus(B,H)
  ld(D,B,INTL_weekday)
  imm(A,Tag)
  cmp D,A
  eq Lintl_date_style
  cmp C,9
  ne 1f
  mov A,D
  invoke(Ldate_integer)
  mov D,A
  jump Lintl_date_include
1:
  untag D
  byte(a,D,0)
  cmp A,110
  ne 1f
  byte(a,D,1)
1:
  mov D,A
  jump Lintl_date_include
Lintl_date_style:
  cmp C,4
  hi 4f
  ld(B,H,INTL_dateStyle)
  cmp C,1
  ne 1f
  // The year of other calendars needs its era, except in the Hebrew pattern.
  ld(E,R,72)
  cmp E,0
  eq Lintl_date_field
  ld(E,E,16)
  cmp E,4
  eq Lintl_date_field
  ld(E,R,112)
  byte(e,E,2)
  cmp E,48
  eq Lintl_date_field
  imm(D,115)
  cmp A,B
  ne Lintl_date_include
  ld(B,H,INTL_year)
  cmp A,B
  ne Lintl_date_include
  jump Lintl_date_field
1:
  untag B
  cmp B,0
  eq Lintl_date_field
  byte(b,B,0)
  imm(D,117)
  cmp C,1
  hi 1f
  cmp B,102
  ne Lintl_date_field
  imm(D,108)
  jump Lintl_date_include
1:
  cmp C,2
  ne 2f
  cmp B,115
  ne Lintl_date_include
  ld(A,R,120)
  addr(B,Lintl_mdy)
  cmp A,B
  ne Lintl_date_include
  ld(A,R,72)
  cmp A,0
  ne Lintl_date_include
  imm(D,50)
  jump Lintl_date_include
2:
  cmp C,3
  ne Lintl_date_include
  cmp B,115
  eq Lintl_date_include
  imm(D,108)
  cmp B,109
  ne Lintl_date_include
  imm(D,115)
  jump Lintl_date_include
4:
  cmp C,5
  ne 5f
  ld(B,H,INTL_hour12)
  mask(B,1)
  cmp B,0
  eq Lintl_date_field
  imm(D,115)
  jump Lintl_date_include
5:
  ld(B,H,INTL_timeStyle)
  untag B
  cmp B,0
  eq Lintl_date_field
  imm(D,117)
  cmp C,6
  eq Lintl_date_include
  imm(D,50)
  cmp C,8
  lo Lintl_date_include
  byte(b,B,0)
  cmp C,9
  eq Lintl_date_field
  lo 1f
  imm(D,108)
  cmp B,102
  eq Lintl_date_include
  imm(D,115)
  cmp B,108
  eq Lintl_date_include
  jump Lintl_date_field
1:
  cmp B,115
  eq Lintl_date_field

Lintl_date_include:
  st(D,R,160)
  ld(E,R,136)
  st(C,R,136)
  cmp E,10
  hi Lintl_date_part
  addr(A,Lintl_comma_space)
  cmp E,0
  eq 2f
  cmp C,6
  lo 1f
  cmp E,5
  hs 9f
  // The locale joins date and time by the width of the month.
  ld(B,H,INTL_dateData)
  jz(B,2f)
  imm(D,Tag)
  plus(B,28)
  imm(E,109)
  ld(A,H,INTL_dateStyle)
  cmp A,D
  ne 4f
  ld(A,H,INTL_month)
  cmp A,D
  eq 6f
  imm(E,115)
4:
  untag A
  byte(d,A,0)
  cmp D,E
  eq 5f
  cmp D,108
  eq 4f
  cmp D,102
  ne 6f
4:
  minus(B,2)
5:
  minus(B,2)
6:
  ld16(b,B,0)
  intl_table(A,TABLE_DATE_NAMES)
  plus(A,B)
  jump 2f
9:
  addr(A,Lintl_space)
  cmp C,10
  eq 2f
  addr(A,Lintl_dot)
  cmp C,9
  ne 3f
  ld(B,H,INTL_numberingSystem)
  untag B
  byte(d,B,0)
  cmp D,97
  ne 2f
  byte(d,B,1)
  cmp D,114
  ne 2f
  addr(A,Lintl_arabic_separator)
  jump 2f
3:
  addr(A,Lintl_colon)
  ld(B,H,INTL_dateData)
  jz(B,2f)
  byte(b,B,30)
  mask(B,1)
  cmp B,0
  eq 2f
  addr(A,Lintl_dot)
  jump 2f
1:
  addr(A,Lintl_space)
  cmp C,5
  eq 2f
  cmp C,1
  eq 2f
  ld(B,R,152)
  cmp B,0
  ne 1f
  ld(A,R,128)
  jump 2f
1:
  cmp C,2
  ne 2f
  ld(B,R,120)
  addr(D,Lintl_mdy)
  cmp B,D
  ne 2f
  addr(A,Lintl_comma_space)
2:
  invoke(Lintl_separator)
Lintl_date_part:
  ld(C,R,136)
  ld(D,R,160)
  mov B,C
  shlq(B,TEXT_ROW_SHIFT)
  addr(A,Lintl_fields)
  plus(B,A)
  cmp C,10
  ne 1f
  addr(B,Lintl_fields_timeZoneName)
  jump Lintl_zone_name
1:
  cmp C,0
  ne 1f
  addr(A,Lintl_days)
  ld(C,H,40)
  ld(C,C,LOCALE_LANG)
  untag C
  ld(C,C,0)
  mask(C,65535)
  imm(E,0x6564)
  cmp C,E
  ne 2f
  addr(A,Lintl_de_days)
  cmp D,115
  ne 2f
  addr(A,Lintl_de_short_days)
2:
  ld(C,R,56)
  jump Lintl_date_name
1:
  cmp C,1
  ne 1f
  ld(A,R,72)
  cmp A,0
  eq 2f
  ld(A,A,8)
  keep(B,G)
  addr(B,Lintl_era_names)
  invoke(Llocale_alias)
  take(B,G)
  jump Lintl_date_word
2:
  addr(A,Lintl_ad)
  ld(C,R,0)
  cmp C,1
  negv 2f
  jump Lintl_date_word
2:
  addr(A,Lintl_bc)
  jump Lintl_date_word
1:
  cmp C,5
  ne 1f
  ld(C,R,24)
  ld(A,H,INTL_dayPeriod)
  imm(E,Tag)
  cmp A,E
  eq 2f
  addr(A,Lintl_night)
  cmp C,6
  lo Lintl_date_word
  cmp C,21
  hs Lintl_date_word
  addr(A,Lintl_morning)
  cmp C,12
  lo Lintl_date_word
  addr(A,Lintl_evening)
  cmp C,18
  hs Lintl_date_word
  addr(A,Lintl_afternoon)
  cmp C,12
  ne Lintl_date_word
  ld(E,R,32)
  cmp E,0
  ne Lintl_date_word
  addr(A,Lintl_noon)
  cmp D,97
  ne Lintl_date_word
  addr(A,Lintl_noon_short)
  jump Lintl_date_word
2:
  addr(A,Lintl_am)
  cmp C,12
  lo Lintl_date_word
  addr(A,Lintl_pm)
  jump Lintl_date_word
1:
  imm(E,1)
  cmp D,50
  ne 1f
  imm(E,2)
1:
  cmp C,2
  ne 2f
  ld(A,R,72)
  cmp A,0
  eq 1f
  ld(A,A,16)
  mask(A,1)
  cmp A,0
  eq 1f
  addr(B,Lintl_related_year)
1:
Lintl_date_year:
  ld(A,R,0)
  cmp A,1
  negv 1f
  jump 3f
1:
  imm(C,1)
  ld(D,R,72)
  cmp D,0
  eq 4f
  // A year before the only era of a calendar stays negative.
  ld(F,D,8)
  ld(D,D,TEMPORAL_CAL)
  untag D
  plus(D,56)
  cmp F,0
  eq 1f
  cmp F,D
  ne 5f
1:
  imm(C,0)
  minus(C,A)
  mov A,C
  jump 3f
5:
  minus(C,A)
  st(C,R,0)
  mov A,C
  jump 3f
4:
  minus(C,A)
  mov A,C
3:
  cmp E,2
  eq Lintl_date_digits
  cmp A,100
  lo 3f
  imm(E,3)
  cmp A,1000
  lo Lintl_date_digits
  imm(E,4)
  imm(C,10000)
  cmp A,C
  lo Lintl_date_digits
  imm(E,5)
  calendar_const C,100000
  cmp A,C
  lo Lintl_date_digits
  imm(E,6)
  jump Lintl_date_digits
3:
  cmp A,10
  lo Lintl_date_digits
  imm(E,2)
  jump Lintl_date_digits
2:
  cmp C,4
  hi 4f
  ld(A,R,16)
  eq 2f
  ld(C,R,8)
  ld(A,R,152)
  cmp A,0
  eq 1f
  ld(A,R,72)
  cmp A,0
  ne 5f
  addr(A,Lintl_months)
  jump Lintl_date_name
5:
  ld(F,A,16)
  ld(A,A,0)
  cmp F,3
  eq Lintl_date_leap
  cmp F,1
  eq Lintl_date_name
  cmp D,97
  eq 7f
  cmp F,4
  hs 6f
  // The first letters of these names are not enough.
  addr(F,Lintl_islamic_months)
  cmp A,F
  ne Lintl_date_name
  cmp D,108
  eq Lintl_date_name
  addr(A,Lintl_islamic_short)
6:
  imm(D,108)
  jump Lintl_date_name
7:
  // The narrow form is a number, which counts Adar I in all Hebrew years.
  addr(F,Lintl_hebrew_months)
  cmp A,F
  ne 8f
  cmp C,5
  lo 8f
  plus(C,1)
8:
  mov A,C
  plus(A,1)
  imm(E,1)
  jump 3b
1:
  mov A,C
  plus(A,1)
2:
  ld(C,R,152)
  cmp C,0
  ne 3b
  ld(C,R,144)
  cmp C,0
  eq 3b
  imm(E,2)
  jump Lintl_date_digits
4:
  cmp C,6
  ne 5f
  ld(A,R,24)
  ld(D,H,INTL_hourCycle)
  untag D
  byte(d,D,2)
  cmp D,51
  hs 4f
  calendar_div 12
  mov A,C
  cmp A,0
  ne 3b
  ld(D,H,INTL_hourCycle)
  untag D
  byte(d,D,2)
  cmp D,50
  ne Lintl_date_digits
  imm(A,12)
  jump 3b
4:
  imm(E,2)
  cmp D,52
  ne 4f
  cmp A,0
  ne 4f
  imm(A,24)
4:
  ld(D,R,160)
  cmp D,117
  ne Lintl_date_digits
  ld(D,H,INTL_dateData)
  jz(D,Lintl_date_digits)
  byte(d,D,30)
  cmp D,2
  lo Lintl_date_digits
  imm(E,1)
  jump 3b
  jump Lintl_date_digits
5:
  cmp C,9
  ne 6f
  ld(A,R,48)
  mov E,D
  cmp D,3
  eq Lintl_date_digits
  hi Lthrow_date_width
  cmp D,1
  ne 5f
  calendar_div 100
  jump Lintl_date_digits
5:
  calendar_div 10
  jump Lintl_date_digits
6:
  ld(A,R,32)
  cmp C,7
  eq 5f
  ld(A,R,40)
5:
  imm(E,1)
  cmp D,117
  eq 3b
  imm(E,2)
  jump Lintl_date_digits

// Append the leap month mark at E.
.macro mark_leap
  imm(C,98)
  put(c,E,0)
  imm(C,105)
  put(c,E,1)
  imm(C,115)
  put(c,E,2)
  plus(E,3)
.endm

Lintl_date_digits:
  st(B,R,160)
  mov F,R
  plus(F,168)
  invoke(Ldate_digits)
  mov E,F
  mov A,B
  ld(B,R,160)
  ld(C,R,72)
  cmp C,0
  eq 1f
  ld(D,R,136)
  cmp D,2
  ne 2f
  ld(D,R,0)
  cmp D,0
  negv 3f
  jump 1f
3:
  minus(A,1)
  imm(D,45)
  put(d,A,0)
  jump 1f
2:
  ld(C,C,16)
  cmp C,3
  ne 1f
  cmp D,3
  ne 1f
  mark_leap
1:
  addr(C,Lintl_related_year)
  cmp C,B
  eq Lintl_sexagenary
  invoke(Lintl_fragment)
  jump Lintl_date_field
Lintl_sexagenary:
  invoke(Lintl_fragment)
  ld(A,R,152)
  cmp A,0
  ne 1f
  ld(A,H,INTL_month)
  imm(B,Tag)
  cmp A,B
  ne Lintl_date_field
  ld(A,H,INTL_dateStyle)
  cmp A,B
  ne Lintl_date_field
1:
  ld(A,R,72)
  ld(B,A,24)
  cmp B,0
  ne 1f
  addr(A,Lintl_account_open)
  invoke(Lintl_separator)
1:
  ld(A,R,72)
  plus(A,32)
  addr(B,Lintl_year_name)
  invoke(Lintl_emit)
  ld(A,R,72)
  ld(B,A,24)
  addr(A,Lintl_year_mark)
  cmp B,0
  ne 1f
  addr(A,Lintl_account_close)
1:
  invoke(Lintl_separator)
  jump Lintl_date_field
Lintl_date_name:
  shlq(C,4)
  plus(A,C)
  cmp D,108
  eq Lintl_date_word
  mov E,A
  plus(E,1)
  cmp D,97
  eq Lintl_date_fragment
  plus(E,2)
Lintl_date_fragment:
  invoke(Lintl_fragment)
  jump Lintl_date_field
Lintl_date_leap:
  shlq(C,4)
  plus(A,C)
  minus(SP,32)
  check_stack
  ld(F,A,0)
  st(F,SP,0)
  ld(F,A,8)
  st(F,SP,8)
  mov A,SP
  mov E,A
1:
  plus(E,1)
  mov F,E
  minus(F,A)
  cmp F,3
  ne 2f
  cmp D,108
  ne 3f
2:
  byte(c,E,0)
  cmp C,0
  ne 1b
3:
  mark_leap
  jump Lintl_date_fragment
Lintl_date_word:
  invoke(Lintl_emit)
  jump Lintl_date_field

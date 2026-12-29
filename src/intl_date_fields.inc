// Choose the patterns of a date and a time and write their fields.
// H is the formatter and G the pattern while the fields are written.
#define LAYOUT_NAMED 128  // beside DATE_ZONE_WIDTH in INTL_layoutKey, below the fields

// Convert the date to the calendar of the formatter.
// In: R = frame with the fields of the ISO date
// Out: year, month, day, DATE_ERA, DATE_RELATED, DATE_ORDINAL, DATE_LEAP
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lintl_date_convert:
  entry
  imm(E,0)
  st(E,R,DATE_LEAP)
  ld(A,R,DATE_MONTH)
  plus(A,1)
  st(A,R,DATE_ORDINAL)
  ld(B,R,64)
  ld(A,B,INTL_calendar)
  untag A
  byte(b,A,0)
  cmp B,103
  eq 1f
  byte(c,A,2)
  cmp B,105
  ne Lintl_date_calendar
  cmp C,111
  ne Lintl_date_calendar
1:
  // gregory or iso8601: the year before 1 is 1 BC.
  imm(B,1)
  ld(A,R,DATE_YEAR)
  cmp A,1
  negv 1f
  jump 2f
1:
  minus(B,A)
  st(B,R,DATE_YEAR)
  imm(B,0)
2:
  st(B,R,DATE_ERA)
  leave

Lintl_date_calendar:
  imm(B,StrTag)
  bits(A,B)
  invoke(Ltemporal_calendar)
  minus(SP,112)
  check_stack
  st(A,SP,TEMPORAL_CAL)
  ld(A,R,DATE_YEAR)
  st(A,SP,TEMPORAL_Y)
  ld(A,R,DATE_ORDINAL)
  st(A,SP,TEMPORAL_M)
  ld(A,R,DATE_DAY)
  st(A,SP,TEMPORAL_D)
  mov A,SP
  keep(A,R)
  mov R,A
  invoke(Lcalendar_fields)
  keep(B,C)
  keep(F,R)
  invoke(Lcalendar_year_era)
  take(F,R)
  take(B,C)
  take(D,R)
  st(A,R,DATE_YEAR)
  st(B,R,DATE_ORDINAL)
  st(C,R,DATE_DAY)
  imm(C,0)
  st(C,R,DATE_ERA)
  ld(H,D,TEMPORAL_CAL)
  untag H
  addr(C,Ltemporal_calendars)
  minus(H,C)
  cmp H,832
  eq Lintl_date_hebrew
  cmp H,704
  eq Lintl_date_cycle
  cmp H,768
  eq Lintl_date_cycle
  minus(B,1)
  st(B,R,DATE_MONTH)
  jz(E,2f)
  mov A,E
  addr(B,Lintl_era_slots)
  invoke(Llocale_alias)
  jz(B,2f)
  byte(a,A,0)
  minus(A,1)
  st(A,R,DATE_ERA)
2:
  plus(SP,112)
  leave

// Adar I and II follow the months of a common year in the lists.
Lintl_date_hebrew:
  minus(B,1)
  jz(F,2f)
  cmp B,5
  lo 2f
  cmp B,7
  hs 1f
  plus(B,8)
1:
  minus(B,1)
2:
  st(B,R,DATE_MONTH)
  plus(SP,112)
  leave

// A leap month has the number of the month before it. The names of leap months
// follow the others.
Lintl_date_cycle:
  imm(D,0)
  jz(F,2f)
  cmp B,F
  lo 2f
  ne 1f
  imm(D,12)
1:
  minus(B,1)
2:
  st(B,R,DATE_ORDINAL)
  st(D,R,DATE_LEAP)
  minus(B,1)
  plus(B,D)
  st(B,R,DATE_MONTH)
  st(A,R,DATE_RELATED)
  // The first year of the cycle is congruent to 4 mod 60.
  minus(A,4)
  calendar_floor 60
  plus(C,1)
  st(C,R,DATE_YEAR)
  plus(SP,112)
  leave

// Number the width of a field.
// In: C = field in the order of Lintl_fields, H = formatter, R = frame
// Out: A = 0 without the field, 1 long, 2 short, 3 narrow, 4 numeric, 5 for two digits
// Clobbers: B, C
Lintl_field_width:
  ld(B,R,DATE_MASK)
  plus(B,C)
  byte(b,B,0)
  cmp B,48
  eq 1f
  shlq(C,3)
  plus(C,H)
  ld(A,C,INTL_weekday)
  imm(B,Tag)
  cmp A,B
  eq 1f
  untag A
  byte(b,A,1)
  imm(A,1)
  cmp B,111
  eq 2f
  imm(A,2)
  cmp B,104
  eq 2f
  imm(A,3)
  cmp B,97
  eq 2f
  imm(A,4)
  cmp B,117
  eq 2f
  imm(A,5)
2:
  ret
1:
  imm(A,0)
  ret

// Out: D = 0 to 3 for the style full to short in B. Clobbers: B
Lintl_style_number:
  untag B
  byte(b,B,0)
  imm(D,0)
  cmp B,102
  eq 1f
  imm(D,1)
  cmp B,108
  eq 1f
  imm(D,2)
  cmp B,109
  eq 1f
  imm(D,3)
1:
  ret

// Choose the pattern of the date fields.
// In: H = formatter, R = frame
// Out: A = number of the pattern, 0 without a date. E = joint for a time
// Clobbers: B, C, D
Lintl_date_choice:
  entry
  ld(B,H,INTL_dateStyle)
  imm(C,Tag)
  cmp B,C
  eq 2f
  invoke(Lintl_style_number)
  mov E,D
  imm(A,0)
  ld(B,R,DATE_MASK)
  addr(C,Lintl_time_mask)
  cmp B,C
  eq 9f
  imm(A,PATTERN_STYLES)
  plus(A,D)
  addr(C,Lintl_ym_mask)
  cmp B,C
  eq 1f
  addr(C,Lintl_md_mask)
  cmp B,C
  ne 3f
  plus(A,4)
1:
  plus(A,4)
  jump 9f
3:
  // ICU chooses the pattern again for hours that are unusual in the locale.
  ld(B,H,INTL_timeStyle)
  imm(C,Tag)
  cmp B,C
  ne 31f
  ld(B,H,INTL_hour)
  cmp B,C
  eq 9f
31:
  ld(B,H,INTL_unusualHours)
  jz(B,9f)
  plus(A,12)
  jump 9f
2:
  // weekday + 4 * year + 12 * day + 36 * month
  imm(C,0)
  invoke(Lintl_field_width)
  mov D,A
  imm(C,2)
  invoke(Lintl_field_width)
  jz(A,1f)
  minus(A,3)
  shlq(A,2)
  plus(D,A)
1:
  imm(C,4)
  invoke(Lintl_field_width)
  jz(A,1f)
  minus(A,3)
  calendar_mul A,12
  plus(D,A)
1:
  imm(C,3)
  invoke(Lintl_field_width)
  // A long month joins a time like a long style, or a full one with a weekday.
  mov E,A
  cmp A,2
  eq 1f
  imm(E,3)
  cmp A,1
  ne 1f
  imm(E,0)
  mov B,D
  mask(B,3)
  jnz(B,1f)
  imm(E,1)
1:
  calendar_mul A,36
  plus(D,A)
  imm(C,1)
  invoke(Lintl_field_width)
  jz(A,1f)
  mov B,A
  // An interval of weekdays or months has the pattern of a short era.
  ld(C,H,INTL_ranged)
  jz(C,11f)
  ld(C,H,INTL_day)
  imm(A,Tag)
  cmp A,C
  ne 11f
  imm(B,2)
11:
  mov A,D
  plus(D,PATTERN_ERA)
  cmp B,2
  eq 1f
  // A long or narrow era alone with a month or a day
  imm(D,PATTERN_LONG_ERA)
  lo 2f
  plus(D,PATTERN_PAGE)
2:
  keep(A,D)
  calendar_div 36
  mov B,A
  mov A,C
  calendar_div 12
  shlq(B,2)
  jz(A,3f)
  jnz(B,4f)
  mov B,A
  shlq(B,2)
  plus(B,20)
3:
  cmp C,4
  hs 4f
  take(A,D)
  plus(D,B)
  plus(D,C)
  jump 1f
4:
  take(D,A)
  plus(D,PATTERN_ERA)
1:
  mov A,D
9:
  leave

// Choose the pattern of the time fields.
// In: H = formatter, R = frame
// Out: A = number of the pattern, 0 without a time
// Clobbers: B, C, D
Lintl_time_choice:
  entry
  ld(B,H,INTL_timeStyle)
  imm(C,Tag)
  cmp B,C
  eq 3f
  ld(C,R,DATE_MASK)
  imm(A,0)
  byte(c,C,6)
  cmp C,48
  eq Lreturn_value
  invoke(Lintl_style_number)
  imm(B,108)
  cmp D,0
  eq 1f
  imm(B,115)
1:
  st(B,R,DATE_ZONE_WIDTH)
  // Without its zone a long style is a medium one.
  ld(C,R,DATE_MASK)
  byte(c,C,10)
  cmp C,48
  ne 1f
  cmp D,2
  hs 1f
  imm(D,2)
1:
  mov A,D
  shlq(A,1)
  plus(A,TIME_STYLES)
  ld(B,H,INTL_hour12)
  mask(B,1)
  xorq(B,1)
  plus(A,B)
  leave
3:
  ld(B,H,INTL_timeZoneName)
  untag B
  jz(B,1f)
  byte(b,B,0)
1:
  st(B,R,DATE_ZONE_WIDTH)
  imm(C,5)
  invoke(Lintl_field_width)
  mov D,A
  imm(C,6)
  invoke(Lintl_field_width)
  jz(A,2f)
  ld(B,H,INTL_hour12)
  mask(B,1)
  imm(A,2)
  jz(B,3f)
  imm(A,1)
  jz(D,3f)
  imm(A,3)
  jump 3f
2:
  jz(D,3f)
  imm(A,4)
3:
  mov D,A
  calendar_mul D,TIME_CLOCK
  imm(C,7)
  invoke(Lintl_field_width)
  jz(A,1f)
  plus(D,TIME_MINUTE)
1:
  imm(C,8)
  invoke(Lintl_field_width)
  jz(A,1f)
  plus(D,TIME_SECOND)
1:
  imm(C,10)
  invoke(Lintl_field_width)
  jz(A,1f)
  plus(D,TIME_ZONE)
1:
  // The digits of the fraction are a number.
  ld(B,R,DATE_MASK)
  byte(b,B,9)
  cmp B,48
  eq 1f
  ld(B,H,INTL_fractionalSecondDigits)
  imm(C,Tag)
  cmp B,C
  eq 1f
  plus(D,TIME_FRACTION)
1:
  jz(D,1f)
  ld(B,H,INTL_timeDigits)
  jz(B,1f)
  plus(D,TIME_PADDED)
1:
  mov A,D
  leave

// Find a pattern.
// In: A = number of the pattern, B = its table, ROW_DATES or ROW_TIMES, H = formatter
// Out: A = pattern
// Clobbers: B, C, D
Lintl_date_pattern:
  ld(C,H,INTL_dateData)
  plus(C,B)
  ld16(b,C,0)
  calendar_div PATTERN_PAGE
  plus(B,A)
  shlq(B,1)
  intl_table(A,TABLE_DATE_TABLES)
  plus(A,B)
  ld16(b,A,0)
  calendar_mul B,PATTERN_PAGE/PATTERN_BLOCK
  mov A,C
  calendar_div PATTERN_BLOCK
  plus(B,A)
  shlq(B,1)
  intl_table(A,TABLE_DATE_PAGES)
  plus(A,B)
  ld16(b,A,0)
  calendar_mul B,PATTERN_BLOCK/4
  mov D,C
  shrq(D,2)
  plus(B,D)
  shlq(B,1)
  intl_table(A,TABLE_DATE_BLOCKS)
  plus(A,B)
  ld16(b,A,0)
  shlq(B,2)
  mask(C,3)
  plus(B,C)
  shlq(B,1)
  intl_table(A,TABLE_DATE_GROUPS)
  plus(A,B)
  ld16(b,A,0)
  shlq(B,1)
  intl_table(A,TABLE_DATE_PATTERNS)
  plus(A,B)
  ret

// Find the name of the zone before any text is written, as it can need memory.
// In: G = number of the pattern of a time, H = formatter, R = frame
// Out: DATE_NAME, DATE_PLACE, A = LAYOUT_NAMED or 0 without a name
// Clobbers: B, C, D, T
// Preserves: E, F, G, H, P, K, J, S, R
Lintl_date_named_zone:
  mov A,G
  minus(A,TIME_STYLES)
  cmp A,4
  lo 1f
  ld(A,H,INTL_timeZoneName)
  untag A
  jnz(A,1f)
  ret
1:
Lintl_date_name_zone:
  entry
  keep(E,F)
  keep(G,G)
  invoke(Lzone_format)
  invoke(Lzone_name)
  st(A,R,DATE_NAME)
  st(B,R,DATE_PLACE)
  jz(B,2f)
  jz(A,2f)
  imm(A,0)
  imm(B,FORMAT_PLACES)
  invoke(Lzone_find)
2:
  invoke(Lintl_start)
  take(G,A)
  take(E,F)
  imm(A,LAYOUT_NAMED)
  leave

// Patterns with a zone depend on its name.
// In: G = number of the pattern of a time, H = formatter
// Out: G = number for the name in the options
// Clobbers: A, B, C, D
Lintl_date_zone:
  // Only a clock of 12 or 24 hours with minutes: 25 to 47
  mov A,G
  cmp A,TIME_STYLES
  lo 2f
  cmp A,TIME_PADDED
  lo 9f
  minus(A,TIME_PADDED)
2:
  mov C,A
  mask(C,TIME_ZONE)
  jz(C,9f)
  mov C,A
  mask(C,TIME_MINUTE)
  jz(C,9f)
  minus(A,TIME_CLOCK)
  cmp A,2*TIME_CLOCK
  hs 9f
  // The clock, the fraction and seconds
  mov D,A
  shrq(D,1)
  mask(D,3)
  mask(A,TIME_CLOCK)
  shrq(A,2)
  plus(D,A)
  cmp G,TIME_PADDED
  lo 3f
  plus(D,8)
3:
  ld(B,H,INTL_timeZoneName)
  untag B
  byte(c,B,0)
  imm(A,1)
  cmp C,108
  eq 4f
  imm(A,0)
  plus(B,1)
4:
  byte(c,B,4)
  cmp C,79
  eq 5f
  cmp C,71
  eq 6f
  // short has the patterns above, and long the first ones here.
  jz(A,9f)
  imm(A,0)
  jump 7f
6:
  // With only minutes most calendars lack a pattern for shortGeneric. ICU finds that of
  // short for other digits than usual where 24 hours are the default.
  jnz(A,61f)
  imm(C,Tag)
  ld(B,H,INTL_second)
  cmp B,C
  ne 61f
  ld(B,H,INTL_hourCycle)
  untag B
  byte(c,B,1)
  cmp C,50
  ne 61f
  byte(c,B,2)
  ld(B,H,INTL_unusualHours)
  cmp C,52
  eq 62f
  jnz(B,61f)
  ld(B,H,INTL_hour)
  untag B
  byte(b,B,0)
  cmp B,50
  eq 9f
  jump 61f
62:
  cmp B,1
  eq 9f
61:
  plus(A,2)
5:
  plus(A,1)
7:
  shlq(A,4)
  mov G,A
  plus(G,D)
  plus(G,TIME_NAMES)
9:
  ret

// Put the patterns of a date and a time in order with the text of the locale. The
// formatter keeps them for the next value.
Lintl_date_layout:
  ld(H,R,64)
  imm(A,0)
  st(A,R,DATE_JOINT)
  st(A,R,DATE_NEXT)
  ld(A,H,INTL_interval)
  jz(A,1f)
  minus(A,1)
  imm(B,ROW_INTERVALS)
  invoke(Lintl_date_pattern)
  mov G,A
  jump Lintl_date_field
1:
  ld(A,H,INTL_layoutKey)
  mov B,A
  shrq(A,8)
  ld(C,R,DATE_MASK)
  cmp A,C
  ne 1f
  mov C,B
  mask(C,LAYOUT_NAMED-1)
  st(C,R,DATE_ZONE_WIDTH)
  mask(B,LAYOUT_NAMED)
  jz(B,4f)
  invoke(Lintl_date_name_zone)
4:
  ld(G,H,INTL_layoutNext)
  st(G,R,DATE_NEXT)
  ld(G,H,INTL_layoutFirst)
  ld(A,H,INTL_layoutJoint)
  jz(A,Lintl_date_field)
  jump 5f
1:
  invoke(Lintl_date_choice)
  mov F,A
  invoke(Lintl_time_choice)
  mov G,A
  invoke(Lintl_date_named_zone)
  ld(B,R,DATE_ZONE_WIDTH)
  bits(A,B)
  st(A,H,INTL_layoutKey)
  mov A,G
  jz(A,1f)
  cmp F,4
  hs 3f
  jz(F,3f)
  cmp G,TIME_ZONE
  eq 1f
  // A weekday and a time have a pattern.
  calendar_mul F,TIME_CLOCK*5
  plus(F,TIME_PADDED)
  cmp G,TIME_PADDED
  lo 2f
  minus(G,TIME_PADDED)
2:
  plus(G,F)
  imm(F,0)
  jump 1f
3:
  invoke(Lintl_date_zone)
  mov A,G
1:
  bits(A,F)
  jz(A,Lthrow_date_kind)
  jz(F,1f)
  mov A,F
  imm(B,ROW_DATES)
  invoke(Lintl_date_pattern)
  mov F,A
  jz(G,2f)
1:
  mov A,G
  imm(B,ROW_TIMES)
  invoke(Lintl_date_pattern)
  mov G,A
  jz(F,6f)
  ld(A,H,INTL_dateData)
  ld16(a,A,ROW_JOINTS)
  mov C,E
  plus(C,E)
  plus(C,E)
  invoke(Lintl_date_text)
  byte(b,A,0)
  cmp B,1
  ne 3f
  // The time comes first.
  plus(A,1)
  mov B,F
  mov F,G
  mov G,B
3:
  st(G,R,DATE_NEXT)
  mov G,F
  invoke(Lintl_date_keep)
5:
  invoke(Lintl_date_append)
  st(A,R,DATE_JOINT)
  jump Lintl_date_field
2:
  mov G,F
6:
  imm(A,0)
  invoke(Lintl_date_keep)
  jump Lintl_date_field

// Keep the layout in the formatter.
// In: A = texts around the patterns or 0, G = first pattern, H = formatter, R = frame
// Clobbers: B, C
// Preserves: A, D, E, F, G, H, T, P, K, J, S, R
Lintl_date_keep:
  st(A,H,INTL_layoutJoint)
  st(G,H,INTL_layoutFirst)
  ld(B,R,DATE_NEXT)
  st(B,H,INTL_layoutNext)
  ld(B,R,DATE_MASK)
  shlq(B,8)
  ld(C,H,INTL_layoutKey)
  bits(B,C)
  st(B,H,INTL_layoutKey)
  ret

// Write the next field or literal of the pattern.
Lintl_date_field:
  byte(c,G,0)
  plus(G,1)
  jz(C,Lintl_date_end)
  cmp C,TOKEN_LITERAL
  hs Lintl_date_literal
  cmp C,TOKEN_FRACTION
  lo Lintl_date_numeric
  eq Lintl_date_fraction
  cmp C,TOKEN_NAMED
  hs Lintl_date_named
  addr(B,Lintl_fields_timeZoneName)
  cmp C,TOKEN_ZONE
  eq Lintl_zone_name
  cmp C,TOKEN_WEEKDAY
  eq 1f
  cmp C,TOKEN_ERA
  eq 2f
  cmp C,TOKEN_RELATED
  eq 3f
  cmp C,TOKEN_HEBREW
  eq Lintl_date_hebrew_year
  // The first year of an era can have a character.
  ld(A,R,DATE_YEAR)
  addr(B,Lintl_fields_year)
  imm(E,1)
  cmp A,1
  ne Lintl_date_number
  addr(A,Lintl_first_year)
  jump Lintl_date_word
1:
  imm(C,0)
  invoke(Lintl_field_width)
  minus(A,1)
  addr(B,Lintl_fields)
  ld(C,R,DATE_WEEKDAY)
  jump Lintl_date_name
2:
  imm(C,1)
  invoke(Lintl_field_width)
  plus(A,(ROW_ERAS-ROW_WEEKDAYS)/2-1)
  addr(B,Lintl_fields_era)
  ld(C,R,DATE_ERA)
  jump Lintl_date_name
3:
  imm(C,2)
  invoke(Lintl_field_width)
  mov C,A
  ld(A,R,DATE_RELATED)
  addr(B,Lintl_related_year)
  imm(E,1)
  // Two digits only add a zero here.
  cmp C,5
  ne Lintl_date_number
  cmp A,10
  hs Lintl_date_number
  imm(E,2)
  jump Lintl_date_number

// The end of a pattern
Lintl_date_end:
  ld(A,R,DATE_JOINT)
  jz(A,2f)
  invoke(Lintl_date_append)
  ld(G,R,DATE_NEXT)
  jz(G,2f)
  st(A,R,DATE_JOINT)
  imm(A,0)
  st(A,R,DATE_NEXT)
  jump Lintl_date_field
2:
  invoke(Lintl_date_flush)
  jump Lintl_finish

Lintl_date_literal:
  minus(C,TOKEN_LITERAL)
  cmp C,TOKEN_LONG_LITERAL-TOKEN_LITERAL
  lo 1f
  // The rest of the literals are in pages of 255.
  minus(C,TOKEN_LONG_LITERAL-TOKEN_LITERAL)
  calendar_mul C,255
  byte(a,G,0)
  plus(G,1)
  plus(C,A)
  plus(C,TOKEN_LONG_LITERAL-TOKEN_LITERAL-1)
1:
  shlq(C,1)
  intl_table(A,TABLE_DATE_LITERALS)
  plus(A,C)
  ld16(a,A,0)
  imm(C,0)
  invoke(Lintl_date_text)
  invoke(Lintl_date_append)
  jump Lintl_date_field

// A name in a list of the row
Lintl_date_named:
  byte(a,G,0)
  plus(G,1)
  addr(B,Lintl_fields)
  cmp C,TOKEN_NAMED+1
  eq 2f
  hi 3f
  ld(C,R,DATE_WEEKDAY)
  jump Lintl_date_name
2:
  addr(B,Lintl_fields_month)
  ld(C,R,DATE_MONTH)
  jump Lintl_date_name
3:
  cmp C,TOKEN_NAMED+3
  eq 1f
  hi 4f
  addr(B,Lintl_fields_day)
  ld(C,R,DATE_DAY)
  minus(C,1)
  jump Lintl_date_name
1:
  addr(B,Lintl_fields_era)
  ld(C,R,DATE_ERA)
  jump Lintl_date_name
4:
  cmp C,TOKEN_NAMED+5
  eq 1f
  hi Lintl_date_period
  addr(B,Lintl_year_name)
  ld(C,R,DATE_YEAR)
  minus(C,1)
  jump Lintl_date_name
1:
  // AM or PM
  addr(B,Lintl_fields_dayPeriod)
  ld(D,R,DATE_HOUR)
  imm(C,0)
  cmp D,12
  lo Lintl_date_name
  imm(C,1)
  jump Lintl_date_name

// A period of the day. Noon and midnight need the exact time if it is shown.
// In: G is one byte too far
Lintl_date_period:
  minus(G,1)
  ld(D,R,DATE_HOUR)
  imm(E,24)
  cmp D,0
  eq 1f
  imm(E,25)
  cmp D,12
  ne 3f
1:
  imm(C,Tag)
  ld(A,H,INTL_minute)
  cmp A,C
  eq 1f
  ld(A,R,DATE_MINUTE)
  jnz(A,3f)
1:
  ld(A,H,INTL_second)
  cmp A,C
  eq 2f
  ld(A,R,DATE_SECOND)
  jnz(A,3f)
2:
  mov D,E
3:
  ld(A,H,INTL_dateData)
  ld16(a,A,ROW_PERIODS)
  calendar_mul A,PERIOD_HOURS
  plus(D,A)
  intl_table(A,TABLE_DATE_PERIODS)
  plus(D,A)
  byte(d,D,0)
  // The times of some locales have short periods by default.
  imm(C,5)
  invoke(Lintl_field_width)
  jnz(A,4f)
  imm(A,2)
4:
  plus(A,(ROW_PERIOD_NAMES-ROW_WEEKDAYS)/2-1)
  addr(B,Lintl_fields_dayPeriod)
  mov C,D

// In: A = list of the row, B = type, C = index in the list
Lintl_date_name:
  keep(B,B)
  ld(B,H,INTL_dateData)
  shlq(A,1)
  plus(A,B)
  ld16(a,A,ROW_WEEKDAYS)
  invoke(Lintl_date_text)
  take(B,C)
// Write text that keeps its digits.
// In: A = raw text, B = type, G = pattern, H = formatter, R = frame
Lintl_date_word:
  keep(A,B)
  invoke(Lintl_date_flush)
  ld(A,SP,0)
  invoke(Lintl_date_append)
  take(A,B)
  mov E,A
  invoke(Lintl_fragment)
  jump Lintl_date_field

// In: A = place of a list, C = index in the list
// Out: A = raw text
// Clobbers: B, C
Lintl_date_text:
  shlq(A,2)
  intl_table(B,TABLE_DATE_NAMES)
  plus(A,B)
1:
  jz(C,3f)
2:
  byte(b,A,0)
  plus(A,1)
  jnz(B,2b)
  minus(C,1)
  jump 1b
3:
  ret

// Add text to the current part.
// In: A = raw text, R = frame
// Out: A = address after its end
// Clobbers: C, D, F
Lintl_date_append:
  ld(D,R,96)
  mov F,S
  plus(F,SCRIPT_SIZE)
1:
  cmp D,F
  hs Lthrow_limit
  byte(c,A,0)
  plus(A,1)
  jz(C,2f)
  put(c,D,0)
  plus(D,1)
  jump 1b
2:
  st(D,R,96)
  ret

// Literals can meet between two patterns. End them before another part.
// In: R = frame
// Clobbers: A, B, C, D, E, F, T
// Preserves: G, H, P, K, J, S, R
Lintl_date_flush:
  entry
  ld(A,R,80)
  jz(A,1f)
  ld(A,R,88)
  ld(E,R,96)
  cmp A,E
  eq 1f
  mov A,E
  addr(B,Lintl_literal)
  invoke(Lintl_fragment)
1:
  leave

// A number of a field with a mode: the width of the option, numeric or two digits
Lintl_date_numeric:
  mov A,C
  minus(A,1)
  calendar_div 3
  // Eras come after the weekday, and periods after the day.
  plus(A,2)
  cmp A,5
  lo 1f
  plus(A,1)
1:
  mov D,A
  imm(E,1)
  cmp C,1
  eq 2f
  imm(E,2)
  hi 2f
  mov C,D
  invoke(Lintl_field_width)
  cmp A,5
  eq 2f
  imm(E,1)
2:
  mov B,D
  shlq(B,TEXT_ROW_SHIFT)
  addr(A,Lintl_fields)
  plus(B,A)
  ld(A,R,DATE_YEAR)
  cmp D,2
  eq Lintl_date_number
  ld(A,R,DATE_DAY)
  cmp D,4
  eq Lintl_date_number
  lo Lintl_date_month
  ld(A,R,DATE_MINUTE)
  cmp D,7
  eq Lintl_date_number
  ld(A,R,DATE_SECOND)
  hi Lintl_date_number
  // The hour from 0 or 1 to 11, 12, 23 or 24
  ld(A,R,DATE_HOUR)
  ld(D,H,INTL_hourCycle)
  untag D
  byte(d,D,2)
  cmp D,51
  hs 1f
  cmp A,12
  lo 1f
  minus(A,12)
1:
  jnz(A,Lintl_date_number)
  imm(C,12)
  cmp D,50
  eq 2f
  imm(C,24)
  cmp D,52
  ne Lintl_date_number
2:
  mov A,C

// In: A = number, B = type, E = 2 for two digits
Lintl_date_number:
  mov F,R
  minus(F,DATE_SPACE)
Lintl_date_affixed:
  keep(B,E)
  cmp A,0
  negv 1f
  jump 2f
1:
  date_char 45
  imm(C,0)
  minus(C,A)
  mov A,C
2:
  imm(C,10)
  cmp E,2
  eq 4f
3:
  cmp A,C
  lo 4f
  plus(E,1)
  calendar_mul C,10
  jump 3b
4:
  invoke(Ldate_digits)
  take(B,E)
  ld(A,R,DATE_LEAP)
  jz(A,Lintl_date_digits)
  addr(C,Lintl_fields_month)
  cmp B,C
  ne Lintl_date_digits
  imm(C,1)
  invoke(Lintl_date_affix)
// In: B = type, F = end of the text at DATE_NUMBER
Lintl_date_digits:
  keep(B,F)
  invoke(Lintl_date_flush)
  take(B,E)
  mov A,R
  minus(A,DATE_SPACE)
  invoke(Lintl_fragment)
  jump Lintl_date_field

// The number of a leap month has a mark on one side.
Lintl_date_month:
  ld(A,R,DATE_ORDINAL)
  ld(C,R,DATE_LEAP)
  jz(C,Lintl_date_number)
  mov F,R
  minus(F,DATE_SPACE)
  keep(A,E)
  imm(C,0)
  invoke(Lintl_date_affix)
  take(A,E)
  jump Lintl_date_affixed

// Copy text of the row to a number.
// In: C = index in the list of affixes, F = end of the number, H = formatter
// Out: F = new end
// Clobbers: A, C, D
// Preserves: B, E, G, H, T, P, K, J, S, R
Lintl_date_affix:
  entry
  keep(B,B)
  ld(A,H,INTL_dateData)
  ld16(a,A,ROW_AFFIXES)
  invoke(Lintl_date_text)
1:
  byte(c,A,0)
  plus(A,1)
  jz(C,2f)
  put(c,F,0)
  plus(F,1)
  jump 1b
2:
  take(B,A)
  leave

// The letters of the hundreds, tens and ones of a year, with a mark before the last.
Lintl_date_hebrew_year:
  ld(A,R,DATE_YEAR)
  addr(B,Lintl_fields_year)
  imm(E,1)
  cmp A,1
  negv Lintl_date_number
  calendar_div 1000
  mov A,C
  addr(B,Lintl_fields_year)
  jz(A,Lintl_date_number)
  mov F,R
  minus(F,DATE_SPACE)
  calendar_div 100
  keep(C,C)
  mov C,A
  plus(C,20)
  invoke(Lintl_date_affix)
  take(A,C)
  // 15 and 16 are 9 and a rest.
  mov C,A
  minus(C,15)
  imm(E,9)
  cmp C,2
  lo 1f
  calendar_div 10
  mov E,C
  mov C,A
  plus(C,10)
  invoke(Lintl_date_affix)
  mov C,E
  jump 2f
1:
  keep(A,A)
  mov C,E
  invoke(Lintl_date_affix)
  take(C,A)
  minus(C,9)
2:
  invoke(Lintl_date_affix)
  // Letters and marks have two bytes.
  mov A,R
  minus(A,DATE_SPACE)
  mov C,F
  minus(C,A)
  imm(D,HEBREW_GERESH)
  cmp C,2
  eq 3f
  ld16(d,F,-2)
  st16(d,F,0)
  minus(F,2)
  imm(D,HEBREW_GERSHAYIM)
  st16(d,F,0)
  plus(F,4)
  jump 4f
3:
  st16(d,F,0)
  plus(F,2)
4:
  addr(B,Lintl_fields_year)
  jump Lintl_date_digits

Lintl_date_fraction:
  // Arabic digits have a decimal separator of their own.
  ld(A,H,INTL_numberingSystem)
  untag A
  ld32(a,A,0)
  calendar_const C,0x62617261  // "arab"
  cmp A,C
  ne 1f
  ld(A,R,96)
  byte(c,A,-1)
  cmp C,46
  eq 2f
  cmp C,44
  ne 1f
2:
  imm(C,ARABIC_DECIMAL)
  st16(c,A,-1)
  plus(A,1)
  st(A,R,96)
1:
  ld(A,H,INTL_fractionalSecondDigits)
  invoke(Ldate_integer)
  mov E,A
  ld(A,R,DATE_FRACTION)
  cmp E,3
  eq 2f
  hi Lthrow_date_width
  cmp E,1
  ne 1f
  calendar_div 100
  jump 2f
1:
  calendar_div 10
2:
  mov F,R
  minus(F,DATE_SPACE)
  invoke(Ldate_digits)
  addr(B,Lintl_fields_fractionalSecond)
  jump Lintl_date_digits

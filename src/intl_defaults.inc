// Resolve defaults for each formatter.
#define ISO_CALENDAR_SLOT 15

Lintl_number_defaults:
  imm(A,0)
  imm(B,3)
  ld(C,R,8)
  cmp C,IntlPlural
  eq Lintl_plural_defaults
  invoke(Lintl_number_locale)
  imm(A,0)
  imm(B,3)
  ld(C,R,INTL_style)
  untag C
  byte(d,C,0)
  imm(E,Tag)
  cmp D,99
  eq 1f
  st(E,R,INTL_currency)
  st(E,R,INTL_currencyDisplay)
  st(E,R,INTL_currencySign)
  jump Lintl_unit_default
1:
  ld(C,R,INTL_currency)
  cmp C,E
  eq Lthrow_currency_missing
  ld(G,R,INTL_notation)
  untag G
  byte(g,G,1)
  cmp G,116
  ne Lintl_unit_default
  mov G,C
  untag G
  mov A,G
  addr(B,Lintl_currency0)
  invoke(Lintl_member)
  cmp A,0
  eq 1f
  imm(A,0)
  jump 2f
1:
  mov A,G
  addr(B,Lintl_currency3)
  invoke(Lintl_member)
  cmp A,0
  eq 1f
  imm(A,3)
  jump 2f
1:
  mov A,G
  addr(B,Lintl_currency4)
  invoke(Lintl_member)
  cmp A,0
  eq 1f
  imm(A,4)
  jump 2f
1:
  imm(A,2)
2:
  mov B,A
  imm(D,99)
  imm(E,Tag)
Lintl_unit_default:
  cmp D,117
  ne 3f
  ld(C,R,INTL_unit)
  cmp C,E
  eq Lthrow_unit_missing
  jump 4f
3:
  st(E,R,INTL_unit)
  st(E,R,INTL_unitDisplay)
4:
  cmp D,112
  ne 5f
  imm(B,0)
5:
// A and B are the default limits of the fraction digits. E is undefined.
Lintl_notation_defaults:
  ld(C,R,INTL_notation)
  untag C
  byte(d,C,0)
  cmp D,99
  eq 6f
  st(E,R,INTL_compactDisplay)
  jump Lintl_fraction_defaults
6:
  ld(C,R,INTL_roundingPriority)
  untag C
  byte(c,C,0)
  cmp C,97
  ne Lintl_fraction_defaults
  ld(C,R,INTL_minimumFractionDigits)
  cmp C,E
  ne Lintl_fraction_defaults
  ld(C,R,INTL_maximumFractionDigits)
  cmp C,E
  ne Lintl_fraction_defaults
  ld(C,R,INTL_minimumSignificantDigits)
  cmp C,E
  ne Lintl_fraction_defaults
  ld(C,R,INTL_maximumSignificantDigits)
  cmp C,E
  ne Lintl_fraction_defaults
  addr(C,Lintl_more)
  imm(D,StrTag)
  bits(C,D)
  st(C,R,INTL_roundingPriority)
  imm(C,0x4000)
  shlq(C,48)
  st(C,R,INTL_maximumSignificantDigits)
  imm(B,0)
Lintl_fraction_defaults:
  ld(C,R,INTL_roundingIncrement)
  imm(D,One)
  cmp C,D
  eq 1f
  ld(C,R,INTL_roundingPriority)
  untag C
  byte(c,C,0)
  cmp C,97
  ne Lthrow_rounding
  imm(D,Tag)
  ld(C,R,INTL_minimumSignificantDigits)
  cmp C,D
  ne Lthrow_rounding
  ld(C,R,INTL_maximumSignificantDigits)
  cmp C,D
  ne Lthrow_rounding
  mov B,A
1:
  invoke(Ldate_number)
  mov G,A
  mov A,B
  invoke(Ldate_number)
  mov H,A
  imm(E,Tag)
  ld(A,R,INTL_minimumSignificantDigits)
  ld(B,R,INTL_maximumSignificantDigits)
  cmp A,E
  ne 1f
  ld(C,R,INTL_roundingPriority)
  untag C
  byte(c,C,0)
  cmp C,97
  ne 2f
  cmp B,E
  eq 4f
2:
  imm(A,One)
  st(A,R,INTL_minimumSignificantDigits)
1:
  cmp B,E
  ne 2f
  imm(B,0x4035)
  shlq(B,48)
  st(B,R,INTL_maximumSignificantDigits)
2:
  cmp A,B
  hi Lthrow_fraction
  ld(C,R,INTL_roundingPriority)
  untag C
  byte(c,C,0)
  cmp C,97
  ne 4f
  st(E,R,INTL_minimumFractionDigits)
  st(E,R,INTL_maximumFractionDigits)
  jump Lintl_initialized
4:
  ld(A,R,INTL_minimumFractionDigits)
  ld(B,R,INTL_maximumFractionDigits)
  cmp A,E
  ne 5f
  mov A,G
  cmp A,B
  ls 4f
  mov A,B
4:
  st(A,R,INTL_minimumFractionDigits)
5:
  cmp B,E
  ne 6f
  mov B,H
  cmp B,A
  hs 5f
  mov B,A
5:
  st(B,R,INTL_maximumFractionDigits)
6:
  cmp A,B
  hi Lthrow_fraction
  eq Lintl_initialized
  ld(C,R,INTL_roundingIncrement)
  imm(D,One)
  cmp C,D
  ne Lthrow_fraction
  jump Lintl_initialized

// Append a requested Unicode extension only when the resolved option
// matches it. C points to the extension key.
Lintl_resolved_key:
  entry
  imm(D,Tag)
  cmp B,D
  eq 3f
  cmp A,D
  eq 3f
  keep(A,C)
  invoke(Lstring_compare)
  cmp A,0
  take(B,C)
  ne 3f
  keep(B,C)
  ld(A,R,32)
  ld(B,R,40)
  ld(B,B,LOCALE_BASE)
  cmp A,B
  ne 1f
  untag A
  addr(B,Llocale_unicode)
  invoke(Llocale_join)
  jump 2f
1:
  untag A
2:
  ld(B,SP,8)
  invoke(Llocale_join)
  take(B,C)
  untag B
  byte(c,B,0)
  cmp C,0
  eq 2f
  invoke(Llocale_join)
2:
  imm(B,StrTag)
  bits(A,B)
  st(A,R,32)
3:
  leave

// Find the row of date patterns for the locale and calendar of a formatter.
// In: R = formatter
// Out: INTL_dateData
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lintl_date_row:
  entry
  intl_table(B,TABLE_DATE_LOCALES)
  mov A,R
  invoke(Lintl_local_entry)
  imm(C,0)
  jz(B,1f)
  byte(c,A,0)
  minus(C,1)
1:
  ld(A,R,INTL_calendar)
  keep(C,C)
  // iso8601 follows the calendars of Temporal.
  imm(G,ISO_CALENDAR_SLOT)
  mov B,A
  untag B
  byte(c,B,0)
  byte(d,B,2)
  cmp C,105
  ne 1f
  cmp D,111
  eq 2f
1:
  invoke(Ltemporal_calendar)
  mov G,A
  untag G
  addr(B,Ltemporal_calendars)
  minus(G,B)
  shrq(G,6)
2:
  take(C,B)
  shlq(C,4)
  plus(C,G)
  shlq(C,1)
  intl_table(A,TABLE_DATE_INDEX)
  plus(A,C)
  ld16(b,A,0)
  shlq(B,1)
  intl_table(A,TABLE_DATE_ROWS)
  plus(A,B)
  st(A,R,INTL_dateData)
  leave

Lintl_date_defaults:
  ld(A,R,40)
  invoke(Llocale_data)
  invoke(Lintl_date_row)
  ld(A,R,INTL_hour12)
  keep(A,R)
  invoke(Lintl_hour_defaults)
  // The digits of h11 to h24 end differently.
  ld(B,R,40)
  ld(B,B,LOCALE_REGDATA)
  byte(b,B,6)
  ld(A,R,INTL_hourCycle)
  untag A
  byte(a,A,2)
  minus(A,B)
  st(A,R,INTL_unusualHours)
  ld(B,R,40)
  ld(A,B,LOCALE_BASE)
  st(A,R,32)
  ld(B,B,LOCALE_CAL)
  ld(A,R,INTL_calendar)
  addr(C,Llocale_keywords)
  invoke(Lintl_resolved_key)
  take(A,R)
  imm(B,Tag)
  cmp A,B
  ne 1f
  ld(B,R,40)
  ld(B,B,104)
  ld(A,R,INTL_hourCycle)
  addr(C,Llocale_keywords+9)
  invoke(Lintl_resolved_key)
1:
  ld(B,R,40)
  ld(B,B,128)
  ld(A,R,INTL_numberingSystem)
  addr(C,Llocale_keywords+18)
  invoke(Lintl_resolved_key)
  ld(A,R,INTL_hourCycle)
  st(A,R,496)
  imm(B,0)
  st(B,R,488)
  imm(E,Tag)
  ld(A,R,INTL_dateStyle)
  ld(B,R,INTL_timeStyle)
  mov C,R
  plus(C,INTL_weekday)
  mov D,R
  plus(D,INTL_timeZoneName+8)
Lintl_defaults_next:
  ld(F,C,0)
  cmp F,E
  eq 1f
  mov F,C
  minus(F,R)
  cmp F,INTL_era
  eq 5f
  cmp F,INTL_timeZoneName
  ne 2f
5:
  cmp A,E
  ne Lthrow_date_style
  cmp B,E
  ne Lthrow_date_style
1:
  plus(C,8)
  cmp C,D
  lo Lintl_defaults_next
  cmp A,E
  ne 3f
  cmp B,E
  ne 3f
  addr(A,Lintl_numeric)
  imm(C,StrTag)
  bits(A,C)
  st(A,R,INTL_year)
  st(A,R,INTL_month)
  st(A,R,INTL_day)
  imm(B,1)
  st(B,R,488)
  jump 3f
2:
  cmp A,E
  ne Lthrow_date_style
  cmp B,E
  ne Lthrow_date_style
3:
  invoke(Lintl_time_digits)
  // Minutes and seconds have two digits unless they stand alone.
  ld(A,R,INTL_hour)
  ld(B,R,INTL_minute)
  ld(C,R,INTL_second)
  addr(F,Lintl_pair)
  imm(D,StrTag)
  bits(F,D)
  cmp B,E
  eq 1f
  cmp A,E
  ne 2f
  cmp C,E
  eq 4f
2:
  st(F,R,INTL_minute)
  jump 2f
1:
  cmp A,E
  eq 4f
2:
  cmp C,E
  eq 4f
  st(F,R,INTL_second)
4:
  cmp A,E
  ne Lintl_initialized
  ld(A,R,INTL_timeStyle)
  cmp A,E
  ne Lintl_initialized
  st(E,R,INTL_hourCycle)
  st(E,R,INTL_hour12)
  jump Lintl_initialized

// Test if no minutes, seconds or fractions differ from two digits. After an hour with
// two digits, minutes or seconds suffice.
// In: R = formatter
// Out: INTL_timeDigits, E = Tag
// Clobbers: A, B
Lintl_time_digits:
  imm(E,Tag)
  ld(A,R,INTL_second)
  cmp A,E
  eq 3f
  ld(A,R,INTL_hour)
  cmp A,E
  eq 3f
  untag A
  byte(a,A,0)
  cmp A,50
  ne 3f
  imm(B,1)
  ld(A,R,INTL_minute)
  untag A
  byte(a,A,0)
  cmp A,50
  eq 2f
  ld(A,R,INTL_second)
  untag A
  byte(a,A,0)
  cmp A,50
  eq 2f
3:
  imm(B,0)
  ld(A,R,INTL_minute)
  cmp A,E
  eq 2f
  untag A
  byte(a,A,0)
  cmp A,50
  ne 4f
  ld(A,R,INTL_second)
  cmp A,E
  eq 1f
  untag A
  byte(a,A,0)
  cmp A,50
  ne 5f
  imm(B,1)
  jump 2f
1:
  ld(A,R,INTL_fractionalSecondDigits)
  cmp A,E
  ne 2f
  imm(B,1)
  jump 2f
4:
  ld(A,R,INTL_second)
  cmp A,E
  eq 2f
  untag A
  byte(a,A,0)
  cmp A,50
  ne 2f
5:
  // Only one has two digits. The nearest pattern of ICU then depends on the clock and the zone.
  ld(A,R,INTL_hour)
  cmp A,E
  eq 2f
  ld(A,R,INTL_hourCycle)
  untag A
  byte(a,A,2)
  cmp A,52
  eq 6f
  ld(A,R,INTL_timeZoneName)
  cmp A,E
  eq 1f
  // shortOffset
  untag A
  byte(b,A,0)
  byte(a,A,5)
  shlq(A,8)
  bits(A,B)
  imm(B,79<<8|115)
  cmp A,B
  eq 6f
  imm(B,0)
  jump 2f
1:
  // Spanish has another pattern for the calendars besides the Gregorian one.
  ld(A,R,40)
  ld(A,A,LOCALE_LANG)
  untag A
  ld16(a,A,0)
  imm(B,0x7365)
  cmp A,B
  imm(B,0)
  ne 2f
  ld(A,R,INTL_calendar)
  untag A
  byte(a,A,0)
  cmp A,103
  eq 2f
6:
  imm(B,1)
2:
  st(B,R,INTL_timeDigits)
  ret

Lintl_hour_defaults:
  entry
  imm(E,Tag)
  ld(A,R,INTL_hour12)
  cmp A,E
  ne 3f
  ld(A,R,INTL_hourCycle)
  cmp A,E
  ne 1f
  ld(B,R,40)
  ld(A,B,104)
  cmp A,E
  ne 1f
  ld(G,B,LOCALE_REGDATA)
  plus(G,4)
  imm(B,3)
  invoke(Llocale_slice)
1:
  st(A,R,INTL_hourCycle)
  untag A
  byte(b,A,1)
  tagged A,2
  cmp B,49
  ne 2f
  plus(A,1)
2:
  st(A,R,INTL_hour12)
  leave
3:
  addr(B,Llocale_hours+8)
  mask(A,1)
  cmp A,0
  eq 4f
  addr(B,Llocale_hours+4)
  // Test262 wants the clock of CLDR for Japanese.
  ld(C,R,40)
  ld(C,C,LOCALE_LANG)
  untag C
  ld(C,C,0)
  mask(C,65535)
  imm(D,0x616a)
  cmp C,D
  ne 4f
  addr(B,Llocale_hours)
4:
  imm(A,StrTag)
  bits(A,B)
  st(A,R,INTL_hourCycle)
  leave

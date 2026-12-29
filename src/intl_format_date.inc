#include "intl_date_names.inc"

// The frame of Lintl_call for a date
#define DATE_YEAR 0  // of the era, or from 1 in a cycle of 60
#define DATE_MONTH 8  // index in the lists of names
#define DATE_DAY 16
#define DATE_HOUR 24
#define DATE_MINUTE 32
#define DATE_SECOND 40
#define DATE_FRACTION 48
#define DATE_WEEKDAY 56
#define DATE_ERA 72  // index in the lists of names
#define DATE_MASK 112  // fields that the type of the value has
#define DATE_ZONE_WIDTH 160  // of the zone in a style: l or s
#define DATE_INSTANT 168  // milliseconds since 1970
// and below it
#define DATE_RELATED -8  // Gregorian year of a year in a cycle
#define DATE_ORDINAL -16  // number of the month
#define DATE_LEAP -24
#define DATE_NEXT -32  // pattern after the current one
#define DATE_JOINT -40  // text after the current pattern, before the text after the next one
#define DATE_NAME -48  // name of the zone or 0, and 1 for a location
#define DATE_PLACE -56
#define DATE_SPACE 128  // with the text of a number at its start

// A row of the date tables, in shorts
#define ROW_DATES 0
#define ROW_TIMES 2
#define ROW_INTERVALS 4
#define ROW_PERIODS 6
#define ROW_JOINTS 8  // three texts for each style
#define ROW_INTERVAL_JOINT 10  // text between a date and two times, and between long times
#define ROW_AFFIXES 12  // text around the number of a leap month, or Hebrew numerals
#define ROW_WEEKDAYS 14
#define ROW_ERAS 20
#define ROW_PERIOD_NAMES 28
#define PATTERN_PAGE 36  // patterns in a page of a table
#define PATTERN_BLOCK 12
#define PATTERN_STYLES 216  // full to short, then those of a year and month, of a month and day and for other hours
#define PATTERN_ERA 252
#define PATTERN_LONG_ERA 468  // next to a month or a day, then with a narrow era
#define TIME_STYLES 80
#define TIME_PADDED 88  // with two digits for minutes and seconds, then after a weekday
#define TIME_NAMES 408  // hours and minutes with other names of zones: long, two offsets and two generic ones
#define TIME_ZONE 8  // bits of the parts of a time
#define TIME_FRACTION 4
#define TIME_SECOND 2
#define TIME_MINUTE 1
#define TIME_CLOCK 16  // 12 or 24 hours, 12 with a period or only a period
#define PERIOD_HOURS 26  // the hours, midnight and noon in a rule for periods

// Tokens of patterns. The first ones are numbers with a field and a mode.
#define TOKEN_FRACTION 19
#define TOKEN_ZONE 20
#define TOKEN_WEEKDAY 21  // with the width of the option, as the era
#define TOKEN_ERA 22
#define TOKEN_RELATED 23
#define TOKEN_HEBREW 24
#define TOKEN_NAMED 26  // weekday, month, day, era, year of a cycle, AM or PM, period of the day
#define TOKEN_LITERAL 33
#define TOKEN_LONG_LITERAL 254  // and 255
#define ARABIC_DECIMAL 0xabd9  // in UTF-8
#define HEBREW_GERESH 0xb3d7
#define HEBREW_GERSHAYIM 0xb4d7

Lintl_temporal:
  cmp C,TmDuration
  eq Lintl_duration_local
  jump Lintl_local
Lintl_date_local:
  entry
  mov B,A
  shlq(B,1)
  imm(E,0xffe0000000000000)
  cmp B,E
  lo Lintl_local
  addr(A,Ldate_invalid_text)
  jump Lreturn_string
Lintl_local:
  keep(A,C)
  imm(C,IntlDateTime)
  invoke(Lintl_reuse)
  mov R,A
  untag R
  take(A,B)
  imm(C,IntlDateTime)
  imm(G,38)
  jump Lintl_call

Lintl_date:
  mov G,A
  imm(H,0)
  ld(A,R,72)
  cmp A,38
  ne 1f
  ld(H,R,112)
1:
  addr(A,Lintl_full_mask)
  st(A,R,112)
  mov A,G
  shrq(A,48)
  imm(B,0xfffd)
  cmp A,B
  ne Lintl_legacy_date
  mov A,G
  untag A
  ld(B,A,8)
  cmp B,TmDate
  lo Lintl_legacy_date
  cmp B,TmZoned
  hi Lintl_legacy_date
  mov C,B
  mask(C,127)
  cmp C,0
  ne Lintl_legacy_date
  cmp B,TmDuration
  eq Lthrow_date_kind
  cmp B,TmZoned
  ne 2f
  cmp H,TmZoned
  ne Lthrow_date_kind
2:
  mov H,B
  mov G,A
  cmp H,TmTime
  eq Lintl_adjust
  cmp H,TmInstantCtor
  eq Lintl_adjust
  ld(A,G,TEMPORAL_CAL)
  ld(B,R,64)
  ld(B,B,INTL_calendar)
  keep(G,H)
  invoke(Lstring_compare)
  take(G,H)
  cmp A,0
  eq Lintl_adjust
  // toLocaleString checks the options before the calendar.
  cmp H,TmDateTime
  eq 3f
  cmp H,TmZoned
  eq 3f
  ld(A,R,72)
  cmp A,38
  ne 3f
  ld(A,R,64)
  ld(A,A,INTL_timeStyle)
  imm(B,Tag)
  cmp A,B
  ne Lthrow_date_kind
3:
  cmp H,TmYearMonth
  eq Lthrow_date_calendar
  cmp H,TmMonthDay
  eq Lthrow_date_calendar
  ld(A,G,TEMPORAL_CAL)
  addr(B,Liso_calendar)
  keep(G,H)
  invoke(Lstring_compare)
  take(G,H)
  cmp A,0
  ne Lthrow_date_calendar
  jump Lintl_adjust
Lintl_legacy_date:
  mov A,G
  cmp H,0
  eq Lintl_to_ms
Lintl_adjust:
  // Temporal values need their own choice of defaults on each call.
  // Use a private copy so the next call can format a different type.
  minus(SP,INTL_SIZE)
  check_stack
  ld(B,R,64)
  mov A,SP
  st(A,R,64)
1:
  ld(C,B,0)
  st(C,A,0)
  plus(A,8)
  plus(B,8)
  cmp A,R
  lo 1b
  ld(B,R,64)
  imm(C,0)
  st(C,B,INTL_layoutKey)
  imm(C,Tag)
  cmp H,TmZoned
  ne 1f
  ld(D,B,480)
  cmp D,0
  ne Lthrow_date_kind
  ld(D,G,TEMPORAL_ZONE)
  st(D,B,INTL_timeZone)
  imm(D,0)
  st(D,B,INTL_zoneRules)
  st(C,B,INTL_zoneTo)
  ld(D,G,TEMPORAL_OFFSET)
  st(D,R,104)
  ld(D,B,488)
  cmp D,0
  eq 1f
  ld(D,B,INTL_timeZoneName)
  cmp D,C
  ne 1f
  addr(D,Lintl_short)
  imm(E,StrTag)
  bits(D,E)
  st(D,B,INTL_timeZoneName)
1:
  cmp H,DateLocale+1
  eq Lintl_date_legacy
  cmp H,DateLocale+2
  eq Lintl_time_legacy
  cmp H,TmDateTime
  ne 2f
  addr(A,Lintl_datetime_mask)
  st(A,R,112)
  jump Lintl_adjust_default
2:
  cmp H,TmTime
  ne 4f
  ld(A,B,INTL_dateStyle)
  cmp A,C
  eq 3f
  ld(A,R,72)
  cmp A,38
  eq Lthrow_date_kind
  ld(A,B,INTL_timeStyle)
  cmp A,C
  eq Lthrow_date_kind
3:
  addr(A,Lintl_time_mask)
  st(A,R,112)
  jump Lintl_adjust_default
4:
  addr(A,Lintl_date_mask)
  cmp H,TmDate
  eq 5f
  addr(A,Lintl_ym_mask)
  cmp H,TmYearMonth
  eq 5f
  addr(A,Lintl_md_mask)
  cmp H,TmMonthDay
  ne Lintl_adjust_default
5:
  st(A,R,112)
  ld(A,B,INTL_timeStyle)
  cmp A,C
  eq Lintl_adjust_result
  ld(A,R,72)
  cmp A,38
  eq Lthrow_date_kind
  ld(A,B,INTL_dateStyle)
  cmp A,C
  eq Lthrow_date_kind
  jump Lintl_adjust_result
Lintl_date_legacy:
  ld(A,B,INTL_timeStyle)
  cmp A,C
  ne Lthrow_date_kind
  ld(A,B,INTL_dateStyle)
  cmp A,C
  ne Lintl_adjust_result
  ld(A,B,INTL_weekday)
  cmp A,C
  ne Lintl_adjust_result
  ld(A,B,INTL_year)
  cmp A,C
  ne Lintl_adjust_result
  ld(A,B,INTL_month)
  cmp A,C
  ne Lintl_adjust_result
  ld(A,B,INTL_day)
  cmp A,C
  ne Lintl_adjust_result
  addr(A,Lintl_numeric)
  imm(E,StrTag)
  bits(A,E)
  st(A,B,INTL_year)
  st(A,B,INTL_month)
  st(A,B,INTL_day)
  jump Lintl_adjust_result
Lintl_time_legacy:
  ld(A,B,INTL_dateStyle)
  cmp A,C
  ne Lthrow_date_kind
  ld(A,B,488)
  cmp A,0
  ne 1f
  ld(A,B,INTL_timeStyle)
  cmp A,C
  ne Lintl_adjust_result
  mov A,B
  plus(A,INTL_dayPeriod)
2:
  ld(D,A,0)
  cmp D,C
  ne Lintl_adjust_result
  plus(A,8)
  mov D,A
  minus(D,B)
  cmp D,INTL_timeZoneName
  lo 2b
  jump Lintl_add_time
1:
  st(C,B,INTL_year)
  st(C,B,INTL_month)
  st(C,B,INTL_day)
  jump Lintl_add_time
Lintl_adjust_default:
  ld(A,B,488)
  cmp A,0
  eq Lintl_adjust_result
Lintl_add_time:
  addr(A,Lintl_numeric)
  imm(E,StrTag)
  bits(A,E)
  st(A,B,INTL_hour)
  addr(A,Lintl_pair)
  bits(A,E)
  st(A,B,INTL_minute)
  st(A,B,INTL_second)
  ld(A,B,496)
  st(A,B,INTL_hourCycle)
  untag A
  byte(a,A,1)
  plus(C,2)
  cmp A,49
  ne 1f
  plus(C,1)
1:
  st(C,B,INTL_hour12)
Lintl_adjust_result:
  mov A,G
  cmp H,TmDate
  lo Lintl_to_ms
  cmp H,TmInstantCtor
  ne 1f
  ld(A,G,136)
  jump Lintl_offset
1:
  keep(G,R)
  mov R,G
  invoke(Ltemporal_millis)
  take(G,R)
  jump Lintl_split

Lintl_to_ms:
  imm(B,Tag)
  cmp A,B
  ne 1f
  system(js_now)
  jump 2f
1:
  invoke(Lintl_time_value)
2:
Lintl_offset:
  ld(B,R,64)
  keep(A,R)
  mov R,B
  plus(R,INTL_SIZE-48-TEMPORAL_ZONE)
  invoke(Ltemporal_zone_offset)
  take(B,R)
  st(A,R,104)
  plus(A,B)
Lintl_split:
  ld(B,R,104)
  mov C,A
  minus(C,B)
  st(C,R,DATE_INSTANT)
  mov B,R
  invoke(Ldate_split)
  minus(SP,DATE_SPACE)
  check_stack
  invoke(Lintl_date_convert)
  invoke(Lintl_start)
  jump Lintl_date_layout

// Read the time value of a date.
// In: A = value
// Out: A = milliseconds since 1970
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lintl_time_value:
  entry
  invoke(Lto_number)
  invoke(Ldate_integer)
  calendar_const D,100000000
  calendar_mul D,86400000
  mov C,A
  plus(C,D)
  plus(D,D)
  cmp C,D
  hi Lthrow_time
  leave

#include "intl_zone.inc"
#include "intl_date_fields.inc"

#include "intl_date_data.inc"
#include "intl_date_names.inc"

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
  eq Lthrow_type_error
  cmp B,TmZoned
  ne 2f
  cmp H,TmZoned
  ne Lthrow_type_error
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
  ne Lthrow_type_error
3:
  cmp H,TmYearMonth
  eq Lthrow_range_error
  cmp H,TmMonthDay
  eq Lthrow_range_error
  ld(A,G,TEMPORAL_CAL)
  addr(B,Liso_calendar)
  keep(G,H)
  invoke(Lstring_compare)
  take(G,H)
  cmp A,0
  ne Lthrow_range_error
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
  imm(C,Tag)
  cmp H,TmZoned
  ne 1f
  ld(D,B,480)
  cmp D,0
  ne Lthrow_type_error
  ld(D,G,TEMPORAL_ZONE)
  st(D,B,INTL_timeZone)
  imm(D,0)
  st(D,B,INTL_zoneRules)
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
  eq Lthrow_type_error
  ld(A,B,INTL_timeStyle)
  cmp A,C
  eq Lthrow_type_error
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
  eq Lthrow_type_error
  ld(A,B,INTL_dateStyle)
  cmp A,C
  eq Lthrow_type_error
  jump Lintl_adjust_result
Lintl_date_legacy:
  ld(A,B,INTL_timeStyle)
  cmp A,C
  ne Lthrow_type_error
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
  ne Lthrow_type_error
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
  addr(A,Lintl_time_mask)
  st(A,R,112)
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
  invoke(Lto_number)
  invoke(Ldate_integer)
  calendar_const D,100000000
  calendar_mul D,86400000
  mov C,A
  plus(C,D)
  plus(D,D)
  cmp C,D
  hi Lthrow_range_error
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
  mov B,R
  invoke(Ldate_split)
  imm(A,0)
  st(A,R,72)
  ld(B,R,64)
  ld(A,B,INTL_calendar)
  untag A
  byte(b,A,0)
  cmp B,103
  eq Lintl_gregorian
  cmp B,105
  ne 2f
  byte(b,A,2)
  cmp B,111
  eq Lintl_date_region
2:
  imm(B,StrTag)
  bits(A,B)
  invoke(Ltemporal_calendar)
  minus(SP,112)
  check_stack
  st(A,SP,TEMPORAL_CAL)
  ld(A,R,0)
  st(A,SP,TEMPORAL_Y)
  ld(A,R,8)
  plus(A,1)
  st(A,SP,TEMPORAL_M)
  ld(A,R,16)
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
  st(A,R,0)
  st(C,R,16)
  st(D,R,72)
  st(E,D,8)
  imm(E,0)
  addr(G,Lintl_months)
  ld(H,D,TEMPORAL_CAL)
  untag H
  addr(C,Ltemporal_calendars)
  minus(H,C)
  cmp H,512
  hs 5f
  cmp H,256
  lo 4f
  imm(E,8)
  addr(G,Lintl_indian_months)
  eq 4f
  addr(G,Lintl_coptic_months)
  cmp H,320
  eq 4f
  addr(G,Lintl_ethiopic_months)
  jump 4f
5:
  cmp H,640
  hi 1f
  addr(G,Lintl_islamic_months)
  jump 4f
1:
  cmp H,896
  ne 1f
  imm(E,8)
  addr(G,Lintl_persian_months)
  jump 4f
1:
  cmp H,832
  ne 2f
  imm(E,4)
  addr(G,Lintl_hebrew_months)
  cmp F,0
  eq 4f
  addr(G,Lintl_hebrew_leap)
  jump 4f
2:
  cmp H,768
  hi 4f
  addr(G,Lintl_chinese_months)
  imm(E,1)
  cmp F,0
  eq 4f
  cmp B,F
  lo 4f
  ne 3f
  imm(E,3)
3:
  minus(B,1)
4:
  st(G,D,0)
  st(E,D,16)
  minus(B,1)
  st(B,R,8)
  mask(E,1)
  cmp E,0
  eq Lintl_date_region
  // The first year of the sexagenary cycle is congruent to 4 mod 60.
  minus(A,4)
  mov G,A
  calendar_floor 10
  mov F,C
  mov A,G
  calendar_floor 12
  plus(C,10)
  ld(B,R,64)
  ld(B,B,40)
  ld(B,B,LOCALE_LANG)
  untag B
  ld(B,B,0)
  mask(B,65535)
  imm(A,0x687a)
  cmp A,B
  ne 5f
  st(A,SP,24)
  calendar_mul C,3
  calendar_mul F,3
  addr(A,Lintl_chinese_han)
  plus(F,A)
  plus(C,A)
  ld(B,F,0)
  st(B,SP,32)
  ld(B,C,0)
  st(B,SP,35)
  imm(A,0)
  put(a,SP,38)
  jump Lintl_date_region
5:
  imm(A,0)
  st(A,SP,24)
  shlq(F,4)
  shlq(C,4)
  addr(A,Lintl_chinese_cycle)
  plus(F,A)
  plus(C,A)
  mov B,SP
  plus(B,32)
6:
  byte(a,F,0)
  plus(F,1)
  put(a,B,0)
  plus(B,1)
  cmp A,0
  ne 6b
  imm(A,45)
  put(a,B,-1)
  ld(A,C,0)
  st(A,B,0)
  jump Lintl_date_region

// Pick the date pattern after applying Temporal's per-call field mask.
Lintl_gregorian:
  ld(H,R,64)
  ld(F,H,INTL_dateData)
  cmp F,0
  eq Lintl_date_region
  ld(C,R,112)
  addr(B,Lintl_full_mask)
  cmp C,B
  eq 1f
  addr(B,Lintl_date_mask)
  cmp C,B
  eq 1f
  addr(B,Lintl_datetime_mask)
  cmp C,B
  ne Lintl_date_region
1:
  imm(E,Tag)
  ld(A,H,INTL_era)
  cmp A,E
  ne Lintl_date_region
  ld(B,H,INTL_dateStyle)
  cmp B,E
  eq 2f
  untag B
  byte(b,B,0)
  imm(D,216)
  cmp B,102
  eq 6f
  plus(D,1)
  cmp B,108
  eq 6f
  plus(D,1)
  cmp B,109
  eq 6f
  plus(D,1)
  jump 6f
2:
  // weekday + 4 * year + 12 * day + 36 * month
  imm(D,0)
  ld(B,H,INTL_month)
  cmp B,E
  eq 3f
  untag B
  byte(b,B,1)
  imm(D,36)
  cmp B,111
  eq 3f
  imm(D,72)
  cmp B,104
  eq 3f
  imm(D,108)
  cmp B,97
  eq 3f
  imm(D,144)
  cmp B,117
  eq 3f
  imm(D,180)
3:
  ld(B,H,INTL_weekday)
  cmp B,E
  eq 4f
  untag B
  byte(b,B,0)
  plus(D,1)
  cmp B,108
  eq 4f
  plus(D,1)
  cmp B,115
  eq 4f
  plus(D,1)
4:
  ld(B,H,INTL_year)
  cmp B,E
  eq 5f
  plus(D,4)
  untag B
  byte(b,B,0)
  cmp B,50
  ne 5f
  plus(D,4)
5:
  ld(B,H,INTL_day)
  cmp B,E
  eq 6f
  plus(D,12)
  untag B
  byte(b,B,0)
  cmp B,50
  ne 6f
  plus(D,12)
6:
  cmp D,0
  eq Lintl_date_region
  ld(B,F,0)
  mask(B,65535)
  addr(A,Lintl_date_tables)
  plus(A,B)
  mov C,D
  mask(C,3)
  shlq(C,1)
  shrq(D,2)
  shlq(D,1)
  plus(A,D)
  ld(A,A,0)
  mask(A,65535)
  addr(B,Lintl_date_groups)
  plus(A,B)
  plus(A,C)
  ld(A,A,0)
  mask(A,65535)
  cmp C,0
  ne 1f
  imm(C,2)
1:
  st(C,R,144)
  addr(G,Lintl_date_patterns)
  plus(G,A)
  invoke(Lintl_start)
  jump Lintl_date_field

#include "intl_date_fields.inc"
#include "intl_zone_names.inc"

Lintl_zone_name:
  keep(B,G)
  ld(A,H,INTL_timeZone)
  untag A
  // Keep the rules of the zone in the formatter, or 1 if it has none.
  ld(B,H,INTL_zoneRules)
  cmp B,0
  ne 2f
  addr(B,Lintl_zone_codes)
  invoke(Llocale_alias)
  cmp B,0
  imm(B,1)
  eq 1f
  byte(b,A,1)
  minus(B,1)
  shlq(B,7)
  byte(a,A,0)
  minus(A,1)
  plus(B,A)
  calendar_mul B,20
  addr(A,Lintl_zone_rules)
  plus(B,A)
1:
  st(B,H,INTL_zoneRules)
2:
  cmp B,1
  eq Lintl_zone_gmt
  ld(A,R,104)
  calendar_div 60000
  plus(A,1440)
  ld(C,B,0)
  mask(C,65535)
  cmp C,A
  eq 1f
  plus(B,10)
  ld(C,B,0)
  mask(C,65535)
  cmp C,A
  ne Lintl_zone_gmt
1:
  ld(A,H,INTL_timeZoneName)
  untag A
  cmp A,0
  ne 4f
  plus(B,2)
  ld(C,R,160)
  cmp C,108
  ne 3f
  plus(B,2)
  jump 3f
4:
  byte(c,A,0)
  plus(B,2)
  plus(A,4)
  cmp C,108
  ne 1f
  plus(B,2)
  jump 2f
1:
  plus(A,1)
2:
  byte(a,A,0)
  cmp A,79
  eq Lintl_zone_gmt
  cmp A,71
  ne 3f
  plus(B,4)
3:
  ld(A,B,0)
  mask(A,65535)
  addr(B,Lintl_zone_names)
  plus(A,B)
  take(B,G)
  jump Lintl_date_word
Lintl_zone_gmt:
  minus(SP,16)
  mov F,SP
  date_char 71
  date_char 77
  date_char 84
  ld(A,R,104)
  cmp A,0
  eq 5f
  negv 1f
  date_char 43
  jump 2f
1:
  date_char 45
  imm(B,0)
  minus(B,A)
  mov A,B
2:
  calendar_div 60000
  calendar_div 60
  ld(B,R,160)
  imm(E,2)
  cmp B,108
  eq 3f
  cmp A,10
  hs 3f
  imm(E,1)
3:
  keep(B,C)
  invoke(Ldate_digits)
  take(B,A)
  cmp B,108
  eq 4f
  cmp A,0
  eq 5f
4:
  date_char 58
  imm(E,2)
  invoke(Ldate_digits)
5:
  mov A,SP
  mov E,F
  ld(B,SP,16)
  invoke(Lintl_fragment)
  plus(SP,16)
  take(B,G)
  jump Lintl_date_field

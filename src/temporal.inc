#include "temporal_names.inc"

.p2align 2
Ltemporal_object:
  entry
  invoke(Lnew_object)
  mov R,C
  addr(G,Ltemporal_classes)
  tagged H,TmDate
1:
  mov A,H
  mov B,G
  plus(B,12)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
  plus(G,32)
  plus(H,128)
  tagged A,TmNow
  cmp H,A
  lo 1b
  invoke(Lnew_object)
  mov G,C
  imm(A,TmNow)
  invoke(Ltemporal_props)
  tag_object A,C
  mov C,R
  addr(B,Ltemporal_classes+268)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
  addr(A,Ltemporal_key)
  invoke(Ltemporal_tag)
  tag_object A,R
  leave

Ltemporal_tag:
  entry
  text_value A
  keep(A,C)
  literal Tag+ToStringTagSymbol
  mov B,A
  take(A,C)
  invoke(Ladd_property)
  imm(E,CONFIG)
  st(E,D,24)
  leave

// Native ids use the low seven bits for the operation.
Ltemporal_native:
  mov G,R
  mask(G,127)
  cmp G,0
  eq 1f
  minus(G,1)
  shlq(G,5)
  addr(A,Ltemporal_ops)
  plus(G,A)
  byte(h,G,3)
  plus(G,4)
  jump Lnative_fields
1:
  keep(C,R)
  invoke(Lnew_object)
  mov G,C
  imm(A,Tag)
  plus(A,R)
  addr(B,Lconstructor_key)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
  ld(C,SP,0)
  mov A,R
  invoke(Ltemporal_props)
  take(C,R)
  tag_object A,G
  mov G,R
  minus(G,TmDate)
  shrq(G,2)
  addr(B,Ltemporal_classes)
  plus(G,B)
  byte(h,G,2)
  plus(G,12)
  jump Lnative_proto

Ltemporal_props:
  entry
  mov R,A
  keep(C,G)
  minus(A,TmDate)
  shrq(A,2)
  addr(B,Ltemporal_classes)
  plus(A,B)
  ld(H,A,0)
  mask(H,65535)
  plus(A,3)
  mov C,G
  invoke(Ltemporal_tag)
  addr(G,Ltemporal_ops)
  imm(A,Tag)
  plus(R,A)
1:
  plus(R,1)
  ld(A,G,0)
  mask(A,H)
  cmp A,0
  eq 4f
  mov A,R
  mov B,G
  plus(B,4)
  byte(d,G,2)
  ld(C,SP,0)
  cmp D,0
  eq 2f
  ld(C,SP,8)
  cmp D,2
  ne 2f
  plus(B,4)
  invoke(Ladd_property)
  imm(E,ACCESSOR+CONFIG)
  jump 3f
2:
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
3:
  st(E,D,24)
4:
  plus(G,32)
  addr(A,Ltemporal_end)
  cmp G,A
  lo 1b
  take(C,G)
  leave

#define TEMPORAL_Y 32
#define TEMPORAL_M 40
#define TEMPORAL_D 48
#define TEMPORAL_H 56
#define TEMPORAL_MIN 64
#define TEMPORAL_SEC 72
#define TEMPORAL_MS 80
#define TEMPORAL_US 88
#define TEMPORAL_NS 96
#define TEMPORAL_CAL 104
#define TEMPORAL_ZONE 112
#define DURATION_SIGN 112
#define DURATION_BYTES 136
#define TEMPORAL_OFFSET 120
#define TEMPORAL_EPOCH 128
#define TEMPORAL_ZONE_FILE 152

#include "temporal_new.inc"

Ltemporal_method:
  entry
  mov B,C
  mask(B,127)
  minus(C,B)
  cmp B,0
  eq Lthrow_temporal_type
  cmp C,TmNow
  eq Ltemporal_now
  cmp B,TmFrom
  eq Ltemporal_input
  cmp B,TmCompare
  eq Ltemporal_compare
  cmp B,TmFromEpochMilliseconds
  eq Ltemporal_epoch
  cmp B,TmFromEpochNanoseconds
  eq Ltemporal_epoch
  imm(E,ObjTag)
  cmp A,E
  lo Lthrow_temporal_type
  mov R,A
  untag R
  ld(E,R,8)
  cmp E,C
  ne Lthrow_temporal_type
  cmp B,TmEquals
  eq Ltemporal_equals
  cmp B,TmRound
  eq Ltemporal_round
  cmp B,TmTotal
  eq Lduration_total
  cmp B,TmAdd
  eq Ltemporal_add
  cmp B,TmSubtract
  eq Ltemporal_add
  cmp B,TmUntil
  eq Ltemporal_difference
  cmp B,TmSince
  eq Ltemporal_difference
  cmp B,TmWith
  eq Ltemporal_with
  cmp B,TmWithCalendar
  eq Ltemporal_with_calendar
  cmp B,TmWithPlainTime
  eq Ltemporal_with_time
  cmp B,TmGetTimeZoneTransition
  eq Ltemporal_transition
  cmp B,TmStartOfDay
  eq Ltemporal_start_day
  cmp B,TmWithTimeZone
  eq Ltemporal_to_zoned
  cmp B,TmToZonedDateTime
  eq Ltemporal_to_zoned
  cmp B,TmToZonedDateTimeISO
  eq Ltemporal_to_zoned
  cmp B,TmToPlainDateTime
  eq Ltemporal_with_time
  cmp B,TmToString
  lo 1f
  cmp B,TmToLocaleString
#ifndef LJS_NO_INTL
  eq Lintl_temporal
  lo Ltemporal_format
#else
  ls Ltemporal_format
#endif
1:
  cmp B,TmNegated
  hs Ltemporal_convert
  cmp B,TmDay
  ls 2f
  cmp B,TmEra
  lo 3f
  cmp B,TmWeekOfYear
  hi 3f
  cmp B,TmDaysInWeek
  eq 3f
  cmp B,TmDayOfWeek
  eq 3f
2:
  ld(D,R,TEMPORAL_CAL)
  untag D
  addr(E,Liso_calendar)
  cmp D,E
  ne Ltemporal_cal_get
3:
  cmp B,TmDaysInYear
  eq Ltemporal_day
  cmp B,TmInLeapYear
  eq Ltemporal_day
  cmp B,TmDayOfWeek
  lo 1f
  cmp B,TmWeekOfYear
  ls Ltemporal_day
1:
  cmp B,TmYears
  lo 5f
  cmp B,TmNanoseconds
  hi 2f
  cmp B,TmMilliseconds
  lo 1f
  minus(B,TmMilliseconds)
  shlq(B,3)
  plus(B,R)
  ld(A,B,88)
  imm(C,0x20000000000000)
  mov D,A
  plus(D,C)
  shlq(C,1)
  cmp D,C
  lo Ltemporal_number
  cmp A,0
  negv 3f
  leave
3:
  imm(C,0)
  minus(C,A)
  imm(A,0x8000000000000000)
  bits(A,C)
  leave
1:
  minus(B,TmYears-TmYear)
5:
  shlq(B,3)
  plus(B,R)
  ld(A,B,24)
  jump Ltemporal_number
2:
  cmp B,TmCalendarId
  ne 3f
  ld(A,R,TEMPORAL_CAL)
  untag A
  jump Lreturn_text
3:
  cmp B,TmSign
  ne 4f
  ld(A,R,112)
  jump Ltemporal_number
4:
  cmp B,TmBlank
  ne 5f
  ld(A,R,112)
  cmp A,0
  eq Lreturn_true
  jump Lreturn_false
5:
  cmp B,TmEraYear
  ls Lreturn_undefined
  cmp B,TmDaysInMonth
  ne 6f
  ld(A,R,TEMPORAL_Y)
  ld(B,R,TEMPORAL_M)
  invoke(Ldays_in_month)
  jump Ltemporal_number
6:
  cmp B,TmMonthsInYear
  ne 7f
  imm(A,12)
  jump Ltemporal_number
7:
  cmp B,TmDaysInWeek
  ne 8f
  imm(A,7)
  jump Ltemporal_number
8:
  cmp B,TmEpochNanoseconds
  ne 1f
  ld(A,R,TEMPORAL_EPOCH)
  leave
1:
  cmp B,TmEpochMilliseconds
  ne 1f
  ld(A,R,136)
  jump Ltemporal_number
1:
  cmp B,TmTimeZoneId
  ne 1f
  ld(A,R,TEMPORAL_ZONE)
  leave
1:
  cmp B,TmHoursInDay
  eq Ltemporal_hours_in_day
  cmp B,TmOffsetNanoseconds
  ne 1f
  ld(A,R,TEMPORAL_OFFSET)
  calendar_mul A,1000000
  jump Ltemporal_number
1:
  cmp B,TmOffset
  ne 1f
  invoke(Ltemporal_offset_id)
  leave
1:
  cmp B,TmMonthCode
  ne Lthrow_temporal_type
  ld(A,R,TEMPORAL_M)
Ltemporal_month_code:
  invoke(Ltemporal_make_month_code)
  leave
Ltemporal_make_month_code:
  entry
  calendar_div 10
  ld(B,S,HEAP)
  mov D,B
  plus(D,8)
  mov E,S
  plus(E,SCRIPT_SIZE)
  cmp D,E
  hi Lthrow_limit
  st(D,S,HEAP)
  imm(E,77)
  st(E,B,0)
  plus(A,48)
  plus(C,48)
  put(a,B,1)
  put(c,B,2)
  mov A,B
  jump Lreturn_pooled_string

#include "temporal_epoch.inc"

Ltemporal_clone:
  entry
  mov R,A
  invoke(Ltemporal_new)
  .irp field,32,40,48,56,64,72,80,88,96,104,112,120,128,136,TEMPORAL_ZONE_FILE
    ld(F,R,\field)
    st(F,C,\field)
  .endr
  ld(D,C,8)
  cmp D,TmDate
  eq 2f
  cmp D,TmYearMonth
  eq 2f
  cmp D,TmMonthDay
  ne 3f
2:
  invoke(Ltemporal_clear_time)
3:
  leave

// A date has no time. In: C = object. Clobbers: T
Ltemporal_clear_time:
  imm(T,0)
  .irp field,TEMPORAL_H,TEMPORAL_MIN,TEMPORAL_SEC,TEMPORAL_MS,TEMPORAL_US,TEMPORAL_NS
    st(T,C,\field)
  .endr
  ret

Ltemporal_convert:
  cmp B,TmToPlainDateAlt
  eq Ltemporal_complete_date
  mov A,R
  cmp B,TmToInstant
  ne 1f
  imm(C,TmInstantCtor)
  jump 5f
1:
  cmp B,TmToPlainDate
  ne 1f
  imm(C,TmDate)
  jump 5f
1:
  cmp B,TmToPlainTime
  ne 1f
  imm(C,TmTime)
  jump 5f
1:
  cmp B,TmToPlainYearMonth
  ne 1f
  imm(C,TmYearMonth)
  invoke(Ltemporal_clone)
  ld(B,C,TEMPORAL_CAL)
  untag B
  addr(D,Liso_calendar)
  cmp B,D
  eq 2f
  mov R,C
  invoke(Lcalendar_month_start)
  jump Ltemporal_result
2:
  imm(B,1)
  st(B,C,TEMPORAL_D)
  leave
1:
  cmp B,TmToPlainMonthDay
  ne 1f
  imm(C,TmMonthDay)
  invoke(Ltemporal_clone)
  mov R,C
  ld(B,R,TEMPORAL_CAL)
  untag B
  addr(C,Liso_calendar)
  cmp B,C
  eq Liso_month_day
  jump Lcalendar_month_day
1:
  cmp B,TmAbs
  eq 2f
  cmp B,TmNegated
  ne Lthrow_temporal_type
2:
  keep(B,B)
  imm(C,TmDuration)
  invoke(Ltemporal_clone)
  take(B,D)
  mov R,C
  ld(E,R,112)
  cmp B,TmNegated
  eq 2f
  cmp E,0
  negv 2f
  leave
2:
Lduration_negate:
  mov B,R
  plus(B,32)
  imm(D,10)
3:
  ld(A,B,0)
  imm(C,0)
  minus(C,A)
  st(C,B,0)
  plus(B,8)
  minus(D,1)
  cmp D,0
  ne 3b
  jump Lduration_validate
5:
  invoke(Ltemporal_clone)
  jump Ltemporal_strip_zone

Ltemporal_with_calendar:
  cmp F,0
  eq Lthrow_temporal_type
  ld(A,D,-16)
  invoke(Ltemporal_calendar_like)
  keep(A,A)
  mov A,R
  ld(C,R,8)
  invoke(Ltemporal_clone)
  take(B,D)
  st(B,C,TEMPORAL_CAL)
  leave

Ltemporal_calendar_like:
  entry
  imm(B,ObjTag)
  cmp A,B
  lo 2f
  untag A
  ld(B,A,8)
  cmp B,TmZoned
  eq 1f
  cmp B,TmTime
  eq Lthrow_temporal_type
  cmp B,TmDate
  lo Lthrow_temporal_type
  cmp B,TmMonthDay
  hi Lthrow_temporal_type
  mask(B,127)
  cmp B,0
  ne Lthrow_temporal_type
1:
  ld(A,A,TEMPORAL_CAL)
  leave
2:
  imm(B,StrTag)
  cmp A,B
  lo Lthrow_temporal_type
  imm(B,ArrTag)
  cmp A,B
  hs Lthrow_temporal_type
  invoke(Lflatten)
  mov D,A
  untag D
  byte(b,D,0)
  cmp B,43
  eq 3f
  cmp B,45
  eq 3f
  mov C,B
  minus(C,48)
  cmp C,9
  ls 3f
  bits(B,32)
  cmp B,116
  eq 3f
  invoke(Ltemporal_calendar)
  leave
3:
  imm(C,TmZoned)
  keep(A,C)
  invoke(Ltemporal_new)
  mov R,C
  take(A,B)
  imm(D,2)
  st(D,R,144)
  invoke(Ltemporal_parse_zone)
  untag A
  ld(A,A,TEMPORAL_CAL)
  leave

Ltemporal_with_time:
  cmp B,TmToPlainDateTime
  ne 1f
  cmp C,TmZoned
  ne 1f
  mov A,R
  imm(C,TmDateTime)
  invoke(Ltemporal_clone)
  leave
1:
  cmp F,0
  eq 2f
  ld(A,D,-16)
  imm(B,Tag)
  cmp A,B
  eq 2f
  imm(C,TmTime)
  invoke(Ltemporal_from)
  untag A
  jump 3f
2:
  ld(B,R,8)
  cmp B,TmZoned
  eq Ltemporal_start_day
  imm(C,TmTime)
  invoke(Ltemporal_new)
  mov A,C
3:
  keep(A,A)
  mov A,R
  ld(C,R,8)
  cmp C,TmZoned
  eq 4f
  imm(C,TmDateTime)
4:
  invoke(Ltemporal_clone)
  mov R,C
  take(B,D)
  imm(E,6)
5:
  ld(A,B,TEMPORAL_H)
  st(A,C,TEMPORAL_H)
  plus(C,8)
  plus(B,8)
  minus(E,1)
  cmp E,0
  ne 5b
  ld(C,R,8)
  cmp C,TmZoned
  eq Ltemporal_update_epoch
  jump Ltemporal_result

#include "temporal_options.inc"
#include "temporal_iso.inc"
#include "temporal_arithmetic.inc"
#include "temporal_duration.inc"
#include "temporal_zone.inc"
#ifndef LJS_NO_INTL
#include "temporal_calendar.inc"
#endif

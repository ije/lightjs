// Classes and members of Temporal.

.macro temporal_class key,arity,bit
  .short \bit
  .byte \arity
  .asciz "Temporal.\key"
  .p2align 5
.endm
.p2align 5
Ltemporal_classes:
  temporal_class PlainDate,3,1
  temporal_class PlainTime,0,2
  temporal_class PlainDateTime,3,4
  temporal_class PlainYearMonth,2,8
  temporal_class PlainMonthDay,2,16
  temporal_class Duration,0,32
  temporal_class Instant,1,64
  temporal_class ZonedDateTime,2,128
  temporal_class Now,0,256

// Class mask, placement (static, method or getter), arity and name.
.macro temporal_op id,num,classes,kind,n,key
  .set \id,\num
  .short \classes
  .byte \kind,\n
  .asciz "\key"
  .p2align 5
.endm
Ltemporal_ops:
  temporal_op TmYear,1,141,2,0,"get year"
  temporal_op TmMonth,2,141,2,0,"get month"
  temporal_op TmDay,3,149,2,0,"get day"
  temporal_op TmHour,4,134,2,0,"get hour"
  temporal_op TmMinute,5,134,2,0,"get minute"
  temporal_op TmSecond,6,134,2,0,"get second"
  temporal_op TmMillisecond,7,134,2,0,"get millisecond"
  temporal_op TmMicrosecond,8,134,2,0,"get microsecond"
  temporal_op TmNanosecond,9,134,2,0,"get nanosecond"
  temporal_op TmYears,10,32,2,0,"get years"
  temporal_op TmMonths,11,32,2,0,"get months"
  temporal_op TmWeeks,12,32,2,0,"get weeks"
  temporal_op TmDays,13,32,2,0,"get days"
  temporal_op TmHours,14,32,2,0,"get hours"
  temporal_op TmMinutes,15,32,2,0,"get minutes"
  temporal_op TmSeconds,16,32,2,0,"get seconds"
  temporal_op TmMilliseconds,17,32,2,0,"get milliseconds"
  temporal_op TmMicroseconds,18,32,2,0,"get microseconds"
  temporal_op TmNanoseconds,19,32,2,0,"get nanoseconds"
  temporal_op TmSign,20,32,2,0,"get sign"
  temporal_op TmBlank,21,32,2,0,"get blank"
  temporal_op TmCalendarId,22,157,2,0,"get calendarId"
  temporal_op TmEra,23,141,2,0,"get era"
  temporal_op TmEraYear,24,141,2,0,"get eraYear"
  temporal_op TmMonthCode,25,157,2,0,"get monthCode"
  temporal_op TmDaysInMonth,26,141,2,0,"get daysInMonth"
  temporal_op TmDaysInYear,27,141,2,0,"get daysInYear"
  temporal_op TmMonthsInYear,28,141,2,0,"get monthsInYear"
  temporal_op TmInLeapYear,29,141,2,0,"get inLeapYear"
  temporal_op TmDaysInWeek,30,133,2,0,"get daysInWeek"
  temporal_op TmDayOfWeek,31,133,2,0,"get dayOfWeek"
  temporal_op TmDayOfYear,32,133,2,0,"get dayOfYear"
  temporal_op TmYearOfWeek,33,133,2,0,"get yearOfWeek"
  temporal_op TmWeekOfYear,34,133,2,0,"get weekOfYear"
  temporal_op TmTimeZoneId,35,128,2,0,"get timeZoneId"
  temporal_op TmTimeZoneIdAlt,36,256,0,0,"timeZoneId"
  temporal_op TmHoursInDay,37,128,2,0,"get hoursInDay"
  temporal_op TmOffset,38,128,2,0,"get offset"
  temporal_op TmOffsetNanoseconds,39,128,2,0,"get offsetNanoseconds"
  temporal_op TmEpochMilliseconds,40,192,2,0,"get epochMilliseconds"
  temporal_op TmEpochNanoseconds,41,192,2,0,"get epochNanoseconds"
  temporal_op TmFrom,42,255,0,1,"from"
  temporal_op TmCompare,43,239,0,2,"compare"
  temporal_op TmFromEpochMilliseconds,44,64,0,1,"fromEpochMilliseconds"
  temporal_op TmFromEpochNanoseconds,45,64,0,1,"fromEpochNanoseconds"
  temporal_op TmAdd,46,239,1,1,"add"
  temporal_op TmSubtract,47,239,1,1,"subtract"
  temporal_op TmWith,48,191,1,1,"with"
  temporal_op TmWithCalendar,49,133,1,1,"withCalendar"
  temporal_op TmWithTimeZone,50,128,1,1,"withTimeZone"
  temporal_op TmWithPlainTime,51,132,1,0,"withPlainTime"
  temporal_op TmUntil,52,207,1,1,"until"
  temporal_op TmSince,53,207,1,1,"since"
  temporal_op TmRound,54,230,1,1,"round"
  temporal_op TmTotal,55,32,1,1,"total"
  temporal_op TmEquals,56,223,1,1,"equals"
  temporal_op TmNegated,57,32,1,0,"negated"
  temporal_op TmAbs,58,32,1,0,"abs"
  temporal_op TmToString,59,255,1,0,"toString"
  temporal_op TmToJSON,60,255,1,0,"toJSON"
  temporal_op TmToLocaleString,61,255,1,0,"toLocaleString"
  temporal_op TmValueOf,62,255,1,0,"valueOf"
  temporal_op TmToPlainDate,63,132,1,0,"toPlainDate"
  temporal_op TmToPlainDateAlt,64,24,1,1,"toPlainDate"
  temporal_op TmToPlainTime,65,132,1,0,"toPlainTime"
  temporal_op TmToPlainDateTime,66,129,1,0,"toPlainDateTime"
  temporal_op TmToPlainYearMonth,67,1,1,0,"toPlainYearMonth"
  temporal_op TmToPlainMonthDay,68,1,1,0,"toPlainMonthDay"
  temporal_op TmToZonedDateTime,69,5,1,1,"toZonedDateTime"
  temporal_op TmToZonedDateTimeISO,70,64,1,1,"toZonedDateTimeISO"
  temporal_op TmToInstant,71,128,1,0,"toInstant"
  temporal_op TmStartOfDay,72,128,1,0,"startOfDay"
  temporal_op TmGetTimeZoneTransition,73,128,1,1,"getTimeZoneTransition"
  temporal_op TmInstant,74,256,0,0,"instant"
  temporal_op TmPlainDateISO,75,256,0,0,"plainDateISO"
  temporal_op TmPlainTimeISO,76,256,0,0,"plainTimeISO"
  temporal_op TmPlainDateTimeISO,77,256,0,0,"plainDateTimeISO"
  temporal_op TmZonedDateTimeISO,78,256,0,0,"zonedDateTimeISO"
Ltemporal_end:
  js_text Ltemporal_key,"Temporal"
  js_text Liso_calendar,"iso8601"
  js_text Ltemporal_day_input,"day"
  js_text Ltemporal_year_input,"year"

// Option slots are shared by the formatters. The table order is observable.
#define INTL_usage 72
#define INTL_localeMatcher 80
#define INTL_collation 88
#define INTL_numeric 96
#define INTL_caseFirst 104
#define INTL_sensitivity 112
#define INTL_compactRule 112  // NumberFormat only
#define INTL_ignorePunctuation 120
#define INTL_calendar 128
#define INTL_numberingSystem 136
#define INTL_hour12 144
#define INTL_hourCycle 152
#define INTL_timeZone 160
#define INTL_weekday 168
#define INTL_era 176
#define INTL_year 184
#define INTL_month 192
#define INTL_day 200
#define INTL_dayPeriod 208
#define INTL_hour 216
#define INTL_minute 224
#define INTL_second 232
#define INTL_fractionalSecondDigits 240
#define INTL_timeZoneName 248
#define INTL_formatMatcher 256
#define INTL_dateStyle 264
#define INTL_timeStyle 272
#define INTL_style 280
#define INTL_dateData 280
#define INTL_unusualHours 288  // DateTimeFormat only: the cycle is not that of the locale
#define INTL_type 288
#define INTL_timeDigits 296  // DateTimeFormat only: minutes and seconds were asked for with two digits
#define INTL_fallback 296
#define INTL_languageDisplay 304
#define INTL_ranged 304  // DateTimeFormat only: one of two dates that differ
#define INTL_currency 312
#define INTL_zoneFormat 312  // DateTimeFormat only: names of zones in the locale
#define INTL_currencyDisplay 320
#define INTL_zoneNames 320  // DateTimeFormat only: number and text of the last two names of zones
#define INTL_currencySign 328
#define INTL_unit 336
#define INTL_unitDisplay 344
#define INTL_notation 352
#define INTL_layoutKey 352  // DateTimeFormat only: fields and zone of the last layout, or 0
#define INTL_minimumIntegerDigits 360
#define INTL_interval 360  // DateTimeFormat only: a pattern for one of two times, plus one
#define INTL_minimumFractionDigits 368
#define INTL_zoneFrom 368  // DateTimeFormat only: the name of the zone from here
#define INTL_zoneTo 376  // up to this time,
#define INTL_zoneOffset 384  // at this offset,
#define INTL_zoneText 392  // its text
#define INTL_zonePlace 400  // and its place
#define INTL_zoneEnd 408  // end of the last metazone
#define INTL_zoneGolden 416  // the zone that stands for it
#define INTL_zoneGoldenFile 424  // and its rules
#define INTL_maximumFractionDigits 376
#define INTL_minimumSignificantDigits 384
#define INTL_maximumSignificantDigits 392
#define INTL_roundingIncrement 400
#define INTL_roundingMode 408
#define INTL_roundingPriority 416
#define INTL_trailingZeroDisplay 424
#define INTL_compactDisplay 432
#define INTL_layoutFirst 432  // DateTimeFormat only: its first pattern,
#define INTL_useGrouping 440
#define INTL_layoutNext 440  // the second one or 0
#define INTL_signDisplay 448
#define INTL_layoutJoint 448  // and the texts around both
#define INTL_granularity 456
#define INTL_zoneRules 456  // DateTimeFormat only: number of the zone
#define INTL_SIZE 512
971:
Lintl_options:
970:
  .short 2,72,0
  .byte 0,0
  .asciz "usage"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz "sort"
  .space 52-(.-970b)
  .asciz "sort","search",""
971:
Lintl_matcher:
970:
  .short 1022,80,0
  .byte 0,0
  .asciz "localeMatcher"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz "best fit"
  .space 52-(.-970b)
  .asciz "lookup","best fit",""
971:
970:
  .short 2,88,0
  .byte 3,0
  .asciz "collation"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz "default"
  .space 52-(.-970b)
  .asciz "",""
971:
970:
  .short 2,96,0
  .byte 1,0
  .asciz "numeric"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz "false"
  .space 52-(.-970b)
  .asciz "",""
971:
970:
  .short 2,104,0
  .byte 0,0
  .asciz "caseFirst"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz "false"
  .space 52-(.-970b)
  .asciz "upper","lower","false",""
971:
970:
  .short 2,112,0
  .byte 0,0
  .asciz "sensitivity"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz "variant"
  .space 52-(.-970b)
  .asciz "base","accent","case","variant",""
971:
970:
  .short 2,120,0
  .byte 1,0
  .asciz "ignorePunctuation"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz "false"
  .space 52-(.-970b)
  .asciz "",""
971:
970:
  .short 4,128,0
  .byte 3,0
  .asciz "calendar"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz "gregory"
  .space 52-(.-970b)
  .asciz "",""
971:
970:
  .short 340,136,0
  .byte 3,0
  .asciz "numberingSystem"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz "latn"
  .space 52-(.-970b)
  .asciz "",""
971:
970:
  .short 4,144,0
  .byte 1,0
  .asciz "hour12"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz ""
  .space 52-(.-970b)
  .asciz "",""
971:
970:
  .short 4,152,0
  .byte 0,0
  .asciz "hourCycle"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz ""
  .space 52-(.-970b)
  .asciz "h11","h12","h23","h24",""
971:
970:
  .short 4,160,0
  .byte 6,0
  .asciz "timeZone"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz "UTC"
  .space 52-(.-970b)
  .asciz "",""
971:
970:
  .short 4,168,0
  .byte 0,0
  .asciz "weekday"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz ""
  .space 52-(.-970b)
  .asciz "narrow","short","long",""
971:
970:
  .short 4,176,0
  .byte 0,0
  .asciz "era"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz ""
  .space 52-(.-970b)
  .asciz "narrow","short","long",""
971:
970:
  .short 4,184,0
  .byte 0,0
  .asciz "year"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz ""
  .space 52-(.-970b)
  .asciz "numeric","2-digit",""
971:
970:
  .short 4,192,0
  .byte 0,0
  .asciz "month"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz ""
  .space 52-(.-970b)
  .asciz "numeric","2-digit","narrow","short","long",""
971:
970:
  .short 4,200,0
  .byte 0,0
  .asciz "day"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz ""
  .space 52-(.-970b)
  .asciz "numeric","2-digit",""
971:
970:
  .short 4,208,0
  .byte 0,0
  .asciz "dayPeriod"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz ""
  .space 52-(.-970b)
  .asciz "narrow","short","long",""
971:
970:
  .short 4,216,0
  .byte 0,0
  .asciz "hour"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz ""
  .space 52-(.-970b)
  .asciz "numeric","2-digit",""
971:
970:
  .short 4,224,0
  .byte 0,0
  .asciz "minute"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz ""
  .space 52-(.-970b)
  .asciz "numeric","2-digit",""
971:
970:
  .short 4,232,0
  .byte 0,0
  .asciz "second"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz ""
  .space 52-(.-970b)
  .asciz "numeric","2-digit",""
971:
970:
  .short 4,240,3
  .byte 2,1
  .asciz "fractionalSecondDigits"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz ""
  .space 52-(.-970b)
  .asciz "",""
971:
970:
  .short 4,248,0
  .byte 0,0
  .asciz "timeZoneName"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz ""
  .space 52-(.-970b)
  .asciz "short","long","shortOffset","longOffset","shortGeneric","longGeneric",""
971:
970:
  .short 4,256,0
  .byte 0,0
  .asciz "formatMatcher"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz "best fit"
  .space 52-(.-970b)
  .asciz "basic","best fit",""
971:
970:
  .short 4,264,0
  .byte 0,0
  .asciz "dateStyle"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz ""
  .space 52-(.-970b)
  .asciz "full","long","medium","short",""
971:
970:
  .short 4,272,0
  .byte 0,0
  .asciz "timeStyle"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz ""
  .space 52-(.-970b)
  .asciz "full","long","medium","short",""
971:
970:
  .short 32,288,0
  .byte 0,0
  .asciz "type"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz "conjunction"
  .space 52-(.-970b)
  .asciz "conjunction","disjunction","unit",""
971:
970:
  .short 296,280,0
  .byte 0,0
  .asciz "style"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz "long"
  .space 52-(.-970b)
  .asciz "long","short","narrow",""
971:
970:
  .short 8,288,0
  .byte 0,0
  .asciz "type"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz ""
  .space 52-(.-970b)
  .asciz "language","region","script","currency","calendar","dateTimeField",""
971:
970:
  .short 8,296,0
  .byte 0,0
  .asciz "fallback"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz "code"
  .space 52-(.-970b)
  .asciz "code","none",""
971:
970:
  .short 8,304,0
  .byte 0,0
  .asciz "languageDisplay"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz "dialect"
  .space 52-(.-970b)
  .asciz "dialect","standard",""
971:
970:
  .short 16,280,0
  .byte 0,0
  .asciz "style"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz "short"
  .space 52-(.-970b)
  .asciz "long","short","narrow","digital",""
971:
970:
  .short 64,280,0
  .byte 0,0
  .asciz "style"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz "decimal"
  .space 52-(.-970b)
  .asciz "decimal","percent","currency","unit",""
971:
970:
  .short 64,312,0
  .byte 4,0
  .asciz "currency"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz ""
  .space 52-(.-970b)
  .asciz "",""
971:
970:
  .short 64,320,0
  .byte 0,0
  .asciz "currencyDisplay"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz "symbol"
  .space 52-(.-970b)
  .asciz "code","symbol","narrowSymbol","name",""
971:
970:
  .short 64,328,0
  .byte 0,0
  .asciz "currencySign"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz "standard"
  .space 52-(.-970b)
  .asciz "standard","accounting",""
971:
970:
  .short 64,336,0
  .byte 5,0
  .asciz "unit"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz ""
  .space 52-(.-970b)
  .asciz "",""
971:
970:
  .short 64,344,0
  .byte 0,0
  .asciz "unitDisplay"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz "short"
  .space 52-(.-970b)
  .asciz "short","long","narrow",""
971:
970:
  .short 64,352,0
  .byte 0,0
  .asciz "notation"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz "standard"
  .space 52-(.-970b)
  .asciz "standard","scientific","engineering","compact",""
971:
970:
  .short 128,288,0
  .byte 0,0
  .asciz "type"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz "cardinal"
  .space 52-(.-970b)
  .asciz "cardinal","ordinal",""
971:
970:
  .short 128,352,0
  .byte 0,0
  .asciz "notation"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz "standard"
  .space 52-(.-970b)
  .asciz "standard","compact","scientific","engineering",""
971:
970:
  .short 128,432,0
  .byte 0,0
  .asciz "compactDisplay"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz "short"
  .space 52-(.-970b)
  .asciz "long","short",""
971:
970:
  .short 192,360,21
  .byte 2,1
  .asciz "minimumIntegerDigits"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz "1"
  .space 52-(.-970b)
  .asciz "",""
971:
970:
  .short 192,368,100
  .byte 2,0
  .asciz "minimumFractionDigits"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz ""
  .space 52-(.-970b)
  .asciz "",""
971:
970:
  .short 192,376,100
  .byte 2,0
  .asciz "maximumFractionDigits"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz ""
  .space 52-(.-970b)
  .asciz "",""
971:
970:
  .short 192,384,21
  .byte 2,1
  .asciz "minimumSignificantDigits"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz ""
  .space 52-(.-970b)
  .asciz "",""
971:
970:
  .short 192,392,21
  .byte 2,1
  .asciz "maximumSignificantDigits"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz ""
  .space 52-(.-970b)
  .asciz "",""
971:
970:
  .short 192,400,5000
  .byte 2,1
  .asciz "roundingIncrement"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz "1"
  .space 52-(.-970b)
  .asciz "",""
971:
970:
  .short 192,408,0
  .byte 0,0
  .asciz "roundingMode"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz "halfExpand"
  .space 52-(.-970b)
  .asciz "ceil","floor","expand","trunc","halfCeil","halfFloor","halfExpand","halfTrunc","halfEven",""
971:
970:
  .short 192,416,0
  .byte 0,0
  .asciz "roundingPriority"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz "auto"
  .space 52-(.-970b)
  .asciz "auto","morePrecision","lessPrecision",""
971:
970:
  .short 192,424,0
  .byte 0,0
  .asciz "trailingZeroDisplay"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz "auto"
  .space 52-(.-970b)
  .asciz "auto","stripIfInteger",""
971:
970:
  .short 64,432,0
  .byte 0,0
  .asciz "compactDisplay"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz "short"
  .space 52-(.-970b)
  .asciz "short","long",""
971:
970:
  .short 64,440,0
  .byte 7,0
  .asciz "useGrouping"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz "auto"
  .space 52-(.-970b)
  .asciz "auto","always","min2","true","false",""
971:
970:
  .short 64,448,0
  .byte 0,0
  .asciz "signDisplay"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz "auto"
  .space 52-(.-970b)
  .asciz "auto","never","always","exceptZero","negative",""
971:
970:
  .short 256,96,0
  .byte 0,0
  .asciz "numeric"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz "always"
  .space 52-(.-970b)
  .asciz "always","auto",""
971:
970:
  .short 512,456,0
  .byte 0,0
  .asciz "granularity"
  .space 39-(.-970b)
  .byte 971f-970b
  .asciz "grapheme"
  .space 52-(.-970b)
  .asciz "grapheme","word","sentence",""
971:
#define INTL_units 288
#define INTL_precision 448
.macro duration_unit key,n
970:
  .short 16,INTL_units+16*\n,0
  .byte 0,0
  .asciz "\key"
  .space 39-(.-970b)
  .byte 971f-970b
  .space 52-(.-970b)
  .asciz "long","short","narrow"
  .if \n >= 4
    .asciz "numeric"
    .if \n <= 6
      .asciz "2-digit"
    .endif
  .endif
  .byte 0
971:
970:
  .short 16,INTL_units+16*\n+8,0
  .byte 0,0
  .asciz "\key\()Display"
  .space 39-(.-970b)
  .byte 971f-970b
  .space 52-(.-970b)
  .asciz "auto","always",""
971:
.endm
  duration_unit years,0
  duration_unit months,1
  duration_unit weeks,2
  duration_unit days,3
  duration_unit hours,4
  duration_unit minutes,5
  duration_unit seconds,6
  duration_unit milliseconds,7
  duration_unit microseconds,8
  duration_unit nanoseconds,9
970:
  .short 16,INTL_precision,9
  .byte 2,0
  .asciz "fractionalDigits"
  .space 39-(.-970b)
  .byte 971f-970b
  .space 52-(.-970b)
971:
Lintl_options_end:
.p2align 2

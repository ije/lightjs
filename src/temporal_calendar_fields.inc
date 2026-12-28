// Calendar dates to ISO dates and back.

// Decode an ISO date into year, ordinal month, day, month size, month
// lengths, leap month, day of year and year size.
Lcalendar_fields:
  entry
  ld(A,R,TEMPORAL_Y)
  ld(B,R,TEMPORAL_M)
  ld(C,R,TEMPORAL_D)
  invoke(Ldays_from_civil)
  jump 1f
Lcalendar_day_fields:
  entry
1:
  keep(A,A)
  ld(B,R,TEMPORAL_CAL)
  untag B
  imm(C,0)
  invoke(Lcalendar_find)
  take(G,H)
  minus(G,B)
  mov H,D
  mov T,C
  mov E,C
  mov C,G
  plus(G,1)
  imm(B,1)
1:
  mov D,E
  mask(D,3)
  plus(D,28)
  cmp B,13
  ne 2f
  cmp F,0
  ne 3f
  minus(D,23)
  jump 3f
2:
  cmp C,D
  lo 3f
  minus(C,D)
  shrq(E,2)
  plus(B,1)
  jump 1b
3:
  mov E,T
  plus(C,1)
  leave

Ltemporal_cal_get:
  cmp B,TmWeekOfYear
  eq Lreturn_undefined
  cmp B,TmYearOfWeek
  eq Lreturn_undefined
  keep(B,B)
  invoke(Lcalendar_fields)
  ld(T,SP,0)
  plus(SP,16)
  cmp T,TmYear
  eq Ltemporal_number
  cmp T,TmEra
  eq Ltemporal_era
  cmp T,TmEraYear
  eq Ltemporal_era
  mov A,B
  cmp T,TmMonth
  eq Ltemporal_number
  cmp T,TmMonthCode
  eq 3f
  mov A,C
  cmp T,TmDay
  eq Ltemporal_number
  mov A,D
  cmp T,TmDaysInMonth
  eq Ltemporal_number
  mov A,G
  cmp T,TmDayOfYear
  eq Ltemporal_number
  mov A,H
  cmp T,TmDaysInYear
  eq Ltemporal_number
  cmp T,TmInLeapYear
  ne 2f
  shrq(E,30)
  mask(E,1)
  cmp E,0
  ne Lreturn_true
  jump Lreturn_false
2:
  imm(A,12)
  ld(B,R,TEMPORAL_CAL)
  untag B
  addr(C,Ltemporal_calendars+320)
  cmp B,C
  lo Ltemporal_number
  addr(C,Ltemporal_calendars+512)
  cmp B,C
  lo 2f
  cmp F,0
  eq Ltemporal_number
2:
  plus(A,1)
  jump Ltemporal_number
3:
  cmp F,0
  eq Ltemporal_month_code
  cmp A,F
  lo Ltemporal_month_code
  minus(A,1)
  cmp B,F
  ne Ltemporal_month_code
  invoke(Ltemporal_leap_code)
  leave

Ltemporal_leap_code:
  entry
  invoke(Ltemporal_make_month_code)
  mov B,A
  untag B
  imm(C,76)
  put(c,B,3)
  imm(C,0)
  put(c,B,4)
  mov A,B
  invoke(Ltext_seal)
  jump Lreturn_string

Ltemporal_era:
  keep(T,T)
  invoke(Lcalendar_year_era)
  take(T,D)
  cmp E,0
  eq Lreturn_undefined
  cmp T,TmEraYear
  eq Ltemporal_number
  mov A,E
  jump Lreturn_text

// R supplies the ISO date and calendar. Return the era year in A
// and the era code in E, or zero when the calendar has no eras.
Lcalendar_year_era:
  ld(B,R,TEMPORAL_CAL)
  untag B
  mov E,B
  plus(E,56)
  byte(c,E,0)
  cmp C,0
  ne 1f
  imm(E,0)
  ret
1:
  addr(C,Ltemporal_calendars)
  minus(B,C)
  cmp B,192
  ne 6f
  ld(C,R,TEMPORAL_M)
  ld(D,R,TEMPORAL_D)
  mov F,A
  calendar_mul F,100
  plus(F,C)
  calendar_mul F,100
  plus(F,D)
  calendar_const D,20190501
  cmp F,D
  negv 1f
  minus(A,2018)
  addr(E,Ltemporal_reiwa)
  jump 8f
1:
  calendar_const D,19890108
  cmp F,D
  negv 2f
  minus(A,1988)
  addr(E,Ltemporal_heisei)
  jump 8f
2:
  calendar_const D,19261225
  cmp F,D
  negv 3f
  minus(A,1925)
  addr(E,Ltemporal_showa)
  jump 8f
3:
  calendar_const D,19120730
  cmp F,D
  negv 4f
  minus(A,1911)
  addr(E,Ltemporal_taisho)
  jump 8f
4:
  calendar_const D,18730101
  cmp F,D
  negv 6f
  minus(A,1867)
  addr(E,Ltemporal_meiji)
  jump 8f
6:
  cmp A,1
  negv 6f
  jump 8f
6:
  cmp B,384
  ne 6f
  addr(E,Ltemporal_aa)
  calendar_const D,5500
  plus(A,D)
  jump 8f
6:
  cmp B,0
  eq 7f
  cmp B,192
  eq 7f
  cmp B,128
  ne 6f
  addr(E,Ltemporal_broc)
  jump 9f
6:
  cmp B,512
  lo 8f
  cmp B,640
  hi 8f
  addr(E,Ltemporal_bh)
  jump 9f
7:
  addr(E,Ltemporal_bce)
9:
  imm(C,1)
  minus(C,A)
  mov A,C
8:
  ret

Ltemporal_calendar_bag:
  invoke(Lcalendar_resolve)
  invoke(Lcivil_from_days)
  st(A,R,TEMPORAL_Y)
  st(B,R,TEMPORAL_M)
  st(C,R,TEMPORAL_D)
  invoke(Ltemporal_check_date)
  ld(B,R,8)
  cmp B,TmMonthDay
  ne Ltemporal_regulate_time

Lcalendar_month_day:
  invoke(Lcalendar_fields)
  mov D,B
  cmp F,0
  eq Lcalendar_reference_day
  cmp B,F
  lo Lcalendar_reference_day
  minus(D,1)
  cmp B,F
  ne Lcalendar_reference_day
  plus(D,16)

Lcalendar_reference_day:
  cmp C,0
  eq Lthrow_temporal_type
  ld(B,R,TEMPORAL_CAL)
  untag B
  addr(E,Ltemporal_calendars)
  minus(B,E)
  addr(E,Lcalendar_reference)
  mov H,B
  shlq(H,2)
  plus(E,H)
1:
  mov A,D
  shlq(A,3)
  plus(A,E)
  ld(A,A,0)
2:
  mov G,A
  mask(G,31)
  cmp C,G
  ls 5f
  mov H,A
  shrq(H,21)
  cmp H,0
  eq 3f
  mov A,H
  jump 2b
3:
  st(C,R,144)
  cmp D,17
  lo 4f
  cmp D,28
  hi Lthrow_temporal_range
  cmp G,30
  eq 4f
  cmp B,704
  eq 3f
  cmp B,768
  ne 4f
3:
  minus(D,16)
  jump 1b
4:
  cmp G,0
  eq Lthrow_temporal_range
  mov C,G
5:
  shrq(A,5)
  mask(A,65535)
  imm(B,32768)
  minus(A,B)
  plus(A,C)
  invoke(Lcivil_from_days)
  st(A,R,TEMPORAL_Y)
  st(B,R,TEMPORAL_M)
  st(C,R,TEMPORAL_D)
  jump Ltemporal_finish_overflow

// Resolve calendar fields to an epoch day. D holds a month code (bit 4
// marks a leap month), G indicates whether an ordinal was also provided.
Lcalendar_resolve:
  entry
  keep(D,G)
  ld(A,R,TEMPORAL_Y)
  calendar_const B,300000
  plus(B,A)
  calendar_const C,600000
  cmp B,C
  hi Lthrow_temporal_range
  ld(B,R,TEMPORAL_CAL)
  untag B
  imm(C,1)
  invoke(Lcalendar_find)
  take(A,G)
  ld(H,R,TEMPORAL_M)
  cmp A,0
  eq 5f
  cmp A,16
  lo 3f
  minus(A,16)
  plus(A,1)
  cmp A,F
  eq 4f
  ld(D,R,TEMPORAL_CAL)
  untag D
  addr(T,Ltemporal_calendars+832)
  cmp D,T
  ne 2f
  cmp A,6
  ne Lthrow_temporal_range
  jump 1f
2:
  addr(T,Ltemporal_calendars+704)
  minus(D,T)
  cmp D,64
  hi Lthrow_temporal_range
  minus(A,1)
  cmp A,12
  hi Lthrow_temporal_range
1:
  imm(T,-1)
  st(T,R,144)
3:
  cmp A,13
  ne 3f
  ld(D,R,TEMPORAL_CAL)
  untag D
  addr(T,Ltemporal_calendars+320)
  minus(D,T)
  cmp D,128
  hi Lthrow_temporal_range
3:
  cmp F,0
  eq 4f
  cmp A,F
  lo 4f
  plus(A,1)
4:
  cmp G,0
  eq 4f
  cmp H,A
  ne Lthrow_temporal_range
4:
  mov H,A
5:
  cmp H,0
  eq Lthrow_temporal_type
  cmp H,E
  ls 6f
  mov H,E
  st(E,R,144)
6:
  imm(E,1)
7:
  mov D,C
  mask(D,3)
  plus(D,28)
  cmp E,13
  ne 8f
  cmp F,0
  ne 9f
  minus(D,23)
  jump 9f
8:
  cmp E,H
  eq 9f
  plus(B,D)
  shrq(C,2)
  plus(E,1)
  jump 7b
9:
  ld(A,R,TEMPORAL_D)
  cmp A,0
  eq Lthrow_temporal_type
  cmp A,D
  ls 1f
  mov A,D
  st(D,R,144)
1:
  minus(A,1)
  plus(A,B)
  leave

.macro calendar_era name,calendar,origin=0,sign=1
  .asciz "\name"
  .p2align 4
  .long \calendar,\sign
  .quad \origin
.endm
.p2align 4
Lcalendar_eras:
  calendar_era ce,0
  calendar_era ad,0
  calendar_era bce,0,1,-1
  calendar_era bc,0,1,-1
  calendar_era be,64
  calendar_era roc,128
  calendar_era broc,128,1,-1
  calendar_era ce,192
  calendar_era ad,192
  calendar_era bce,192,1,-1
  calendar_era bc,192,1,-1
  calendar_era meiji,192,1867
  calendar_era taisho,192,1911
  calendar_era showa,192,1925
  calendar_era heisei,192,1988
  calendar_era reiwa,192,2018
  calendar_era shaka,256
  calendar_era am,320
  calendar_era am,384
  calendar_era aa,384,-5500
  calendar_era aa,448
  calendar_era ah,512
  calendar_era bh,512,1,-1
  calendar_era ah,576
  calendar_era bh,576,1,-1
  calendar_era ah,640
  calendar_era bh,640,1,-1
  calendar_era am,832
  calendar_era ap,896
Lcalendar_eras_end:

Lcalendar_era_year:
  entry
  ld(C,R,TEMPORAL_CAL)
  untag C
  addr(D,Ltemporal_calendars)
  minus(C,D)
  addr(R,Lcalendar_eras)
1:
  calendar_day D,R,16
  cmp D,C
  ne 2f
  keep(A,B)
  keep(C,R)
  mov B,R
  system(strcmp)
  take(C,R)
  cmp A,0
  take(A,B)
  eq 3f
2:
  plus(R,32)
  addr(D,Lcalendar_eras_end)
  cmp R,D
  lo 1b
  jump Lthrow_temporal_range
3:
  calendar_day D,R,20
  product B,D
  ld(A,R,24)
  plus(A,B)
  leave

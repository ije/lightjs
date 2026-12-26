.p2align 2
Ltemporal_fields:
  .byte TmDay,TmEra,TmEraYear,TmHour,TmMicrosecond,TmMillisecond,TmMinute,TmMonth
  .byte TmMonthCode,TmNanosecond,TmOffset,TmSecond,TmTimeZoneId,TmYear,0
Lduration_fields:
  .byte TmDays,TmHours,TmMicroseconds,TmMilliseconds,TmMinutes
  .byte TmMonths,TmNanoseconds,TmSeconds,TmWeeks,TmYears,0
Lcalendar_prop: .asciz "calendar"
Lzone_prop: .asciz "timeZone"
Loverflow_prop: .asciz "overflow"
Lconstrain_option: .asciz "constrain"
Ltime_max: .byte 23,59,59
.p2align 2

Ltemporal_complete_date:
  cmp F,0
  eq Lthrow_temporal_type
  ld(A,D,-16)
  imm(B,ArrTag)
  cmp A,B
  hs 1f
  invoke(Lcallable)
  ne Lthrow_temporal_type
1:
  ld(C,R,8)
  addr(B,Ltemporal_day_input)
  cmp C,TmYearMonth
  eq 2f
  ld(B,R,TEMPORAL_CAL)
  untag B
  addr(C,Liso_calendar)
  cmp B,C
  eq 1f
  byte(c,B,56)
  cmp C,0
  eq 1f
  keep(A,A)
  addr(B,Ltemporal_ops+712)
  invoke(Ltemporal_option)
  imm(B,Tag)
  cmp A,B
  eq 3f
  imm(B,2)
  invoke(Lto_primitive)
  invoke(Lis_symbol)
  eq Lthrow_temporal_type
  invoke(Lto_text)
3:
  st(A,SP,8)
  ld(A,SP,0)
  addr(B,Ltemporal_ops+744)
  invoke(Ltemporal_option)
  imm(B,Tag)
  cmp A,B
  ne 3f
  take(A,C)
  cmp C,B
  ne Lthrow_temporal_type
1:
  addr(B,Ltemporal_year_input)
2:
  invoke(Ltemporal_option)
  imm(B,Tag)
  cmp A,B
  eq Lthrow_temporal_type
  invoke(Ltemporal_int)
  jump 4f
3:
  invoke(Ltemporal_int)
  mov B,A
  ld(A,SP,8)
  imm(C,Tag)
  cmp A,C
  eq Lthrow_temporal_type
  invoke(Lcalendar_era_year)
  take(C,B)
  keep(A,A)
  mov A,C
  addr(B,Ltemporal_year_input)
  invoke(Ltemporal_option)
  imm(B,Tag)
  cmp A,B
  eq 3f
  invoke(Ltemporal_int)
  ld(B,SP,0)
  cmp A,B
  ne Lthrow_temporal_range
3:
  take(A,B)
4:
  ld(B,R,8)
  keep(A,B)
  mov A,R
  imm(C,TmDate)
  invoke(Ltemporal_clone)
  mov R,C
  ld(B,R,TEMPORAL_CAL)
  untag B
  addr(D,Liso_calendar)
  cmp B,D
  ne 4f
  take(A,B)
  cmp B,TmYearMonth
  ne 3f
  cmp A,0
  eq Lthrow_temporal_range
  negv Lthrow_temporal_range
  st(A,R,TEMPORAL_D)
  jump 2f
3:
  st(A,R,TEMPORAL_Y)
2:
  ld(A,R,TEMPORAL_Y)
  ld(B,R,TEMPORAL_M)
  invoke(Ldays_in_month)
  ld(C,R,TEMPORAL_D)
  cmp C,A
  ls 3f
  st(A,R,TEMPORAL_D)
3:
  invoke(Ltemporal_check_date)
  jump Ltemporal_result
4:
  invoke(Lcalendar_fields)
  take(G,H)
  cmp H,TmYearMonth
  ne 5f
  cmp G,0
  eq Lthrow_temporal_range
  negv Lthrow_temporal_range
  mov C,G
  imm(D,0)
  jump 6f
5:
  mov A,G
  mov D,B
  cmp F,0
  eq 6f
  cmp B,F
  lo 6f
  minus(D,1)
  cmp B,F
  ne 6f
  plus(D,16)
6:
  st(A,R,TEMPORAL_Y)
  st(B,R,TEMPORAL_M)
  st(C,R,TEMPORAL_D)
  imm(G,0)
  jump Ltemporal_calendar_bag

Ltemporal_bag:
  keep(A,H)
  invoke(Ltemporal_new)
  mov R,C
  take(A,H)
  st(H,R,TEMPORAL_EPOCH)
  imm(B,0x8000000000000000)
  st(B,R,136)
  ld(B,R,8)
  imm(D,0)
  jump Ltemporal_read_fields

Ltemporal_with:
  cmp F,0
  eq Lthrow_temporal_type
  imm(H,Tag)
  cmp F,2
  lo 1f
  ld(H,D,-32)
1:
  keep(H,H)
  ld(A,D,-16)
  invoke(Lis_object)
  lo Lthrow_temporal_type
  cmp C,TmDuration
  eq 2f
  imm(E,ObjTag)
  cmp A,E
  lo 2f
  mov E,A
  untag E
  ld(E,E,8)
  cmp E,TmZoned
  eq Lthrow_temporal_type
  cmp E,TmDate
  lo 2f
  cmp E,TmMonthDay
  hi 2f
  mask(E,127)
  cmp E,0
  eq Lthrow_temporal_type
2:
  keep(A,C)
  mov A,R
  invoke(Ltemporal_clone)
  mov R,C
  take(A,B)
  take(H,E)
  st(H,R,TEMPORAL_EPOCH)
  ld(H,R,TEMPORAL_OFFSET)
  calendar_mul H,1000000
  st(H,R,136)
  cmp B,TmDuration
  eq 1f
  cmp B,TmTime
  eq 1f
  ld(C,R,TEMPORAL_CAL)
  untag C
  addr(D,Liso_calendar)
  cmp C,D
  eq 1f
  keep(A,B)
  invoke(Lcalendar_fields)
  st(A,R,TEMPORAL_Y)
  st(B,R,TEMPORAL_M)
  st(C,R,TEMPORAL_D)
  mov D,B
  cmp F,0
  eq 2f
  cmp B,F
  lo 2f
  minus(D,1)
  cmp B,F
  ne 2f
  plus(D,16)
2:
  take(A,B)
  jump Ltemporal_read_fields
1:
  imm(D,1)

Ltemporal_read_fields:
  imm(E,0)
  imm(H,0x8000000000000000)
  keep(E,H)
  keep(E,E)
  keep(E,E)
  keep(A,D)
  addr(G,Lduration_fields)
  cmp B,TmDuration
  eq Ltemporal_next_field
  cmp B,TmTime
  ne 2f
  cmp D,0
  eq 1f
2:
  mov B,A
  addr(A,Lcalendar_prop)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  imm(B,Tag)
  cmp A,B
  eq 1f
  ld(B,SP,8)
  cmp B,0
  ne Lthrow_temporal_type
  invoke(Ltemporal_calendar_like)
  st(A,R,TEMPORAL_CAL)
1:
  addr(G,Ltemporal_fields)
  ld(B,SP,8)
  cmp B,0
  eq 2f
  ld(B,SP,0)
  addr(A,Lzone_prop)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  imm(B,Tag)
  cmp A,B
  ne Lthrow_temporal_type
  addr(G,Ltemporal_fields)
  jump Ltemporal_next_field
2:
  ld(B,R,8)
  cmp B,TmTime
  eq Ltemporal_next_field
  cmp B,TmYearMonth
  ne 3f
  imm(A,1)
  st(A,R,TEMPORAL_D)
3:
  cmp B,TmMonthDay
  ne Ltemporal_next_field
  imm(A,1972)
  st(A,R,TEMPORAL_Y)

Ltemporal_next_field:
  byte(h,G,0)
  cmp H,0
  eq Ltemporal_finish_bag
  plus(G,1)
  mov A,H
  minus(A,1)
  shlq(A,5)
  addr(B,Ltemporal_ops)
  plus(A,B)
  ld(B,R,8)
  cmp B,TmMonthDay
  ne 1f
  imm(B,TmDate)
1:
  minus(B,TmDate)
  shrq(B,2)
  addr(C,Ltemporal_classes)
  plus(B,C)
  ld(C,A,0)
  ld(B,B,0)
  mask(C,B)
  mask(C,65535)
  cmp C,0
  eq Ltemporal_next_field
  plus(A,8)
  cmp H,TmEra
  eq 2f
  cmp H,TmEraYear
  ne 3f
2:
  ld(B,R,TEMPORAL_CAL)
  untag B
  addr(C,Liso_calendar)
  cmp B,C
  eq Ltemporal_next_field
  byte(c,B,56)
  cmp C,0
  eq Ltemporal_next_field
3:
  cmp H,TmTimeZoneId
  ne 1f
  ld(B,SP,8)
  cmp B,0
  ne Ltemporal_next_field
  addr(A,Lzone_prop)
1:
  imm(C,StrTag)
  bits(A,C)
  ld(B,SP,0)
  keep(G,H)
  imm(C,At)
  invoke(Lbinary)
  take(G,H)
  imm(C,Tag)
  cmp A,C
  eq Ltemporal_next_field
  imm(B,1)
  st(B,SP,16)
  cmp H,TmOffset
  ne 1f
  keep(G,H)
  imm(B,2)
  invoke(Lto_primitive)
  imm(B,StrTag)
  cmp A,B
  lo Lthrow_temporal_type
  mov B,A
  untag B
  byte(h,B,0)
  cmp H,43
  eq 2f
  cmp H,45
  ne Lthrow_temporal_range
2:
  imm(G,0)
  invoke(Liso_read_offset)
  byte(a,B,0)
  cmp A,0
  ne Lthrow_temporal_range
  st(E,R,136)
  take(G,H)
  jump Ltemporal_next_field
1:
  cmp H,TmEra
  ne 1f
  keep(G,H)
  imm(B,2)
  invoke(Lto_primitive)
  invoke(Lis_symbol)
  eq Lthrow_temporal_type
  invoke(Lto_text)
  take(G,H)
  st(A,SP,48)
  jump Ltemporal_next_field
1:
  cmp H,TmTimeZoneId
  ne 1f
  keep(G,H)
  invoke(Ltemporal_zone_like)
  take(G,H)
  jump Ltemporal_next_field
1:
  cmp H,TmMonthCode
  ne 2f
  keep(G,H)
  imm(B,2)
  invoke(Lto_primitive)
  invoke(Lflatten)
  take(G,H)
  imm(B,StrTag)
  cmp A,B
  lo Lthrow_temporal_type
  untag A
  byte(b,A,0)
  cmp B,77
  ne Lthrow_temporal_range
  mov B,A
  plus(B,1)
  iso_read 2
  byte(c,B,0)
  minus(A,1)
  cmp A,12
  ls 3f
  imm(A,31)
3:
  plus(A,1)
  cmp C,0
  eq 1f
  cmp C,76
  ne Lthrow_temporal_range
  byte(c,B,1)
  cmp C,0
  ne Lthrow_temporal_range
  plus(A,16)
1:
  st(A,SP,24)
  jump Ltemporal_next_field
2:
  keep(G,H)
  invoke(Ltemporal_int)
  take(G,H)
  cmp H,TmEraYear
  ne 1f
  st(A,SP,56)
  jump Ltemporal_next_field
1:
  cmp H,TmYear
  ne 1f
  imm(B,1)
  st(B,SP,32)
1:
  cmp H,TmMonth
  ne 1f
  imm(B,1)
  st(B,SP,40)
  jump 2f
1:
  cmp H,TmDay
  ne 3f
2:
  cmp A,0
  eq Lthrow_temporal_range
  negv Lthrow_temporal_range
3:
  cmp H,TmYears
  lo 4f
  minus(H,TmYears-TmYear)
4:
  shlq(H,3)
  plus(H,R)
  st(A,H,24)
  jump Ltemporal_next_field

Ltemporal_finish_bag:
  ld(A,R,TEMPORAL_EPOCH)
  ld(E,SP,8)
  invoke(Ltemporal_input_options)
  st(A,R,TEMPORAL_EPOCH)
  ld(A,SP,48)
  ld(B,SP,56)
  imm(C,0x8000000000000000)
  cmp A,0
  ne 1f
  cmp B,C
  ne Lthrow_temporal_type
  jump 3f
1:
  cmp B,C
  eq Lthrow_temporal_type
  invoke(Lcalendar_era_year)
  ld(B,SP,32)
  cmp B,0
  eq 2f
  ld(B,R,TEMPORAL_Y)
  cmp A,B
  ne Lthrow_temporal_range
2:
  st(A,R,TEMPORAL_Y)
  imm(B,1)
  st(B,SP,32)
3:
  take(A,E)
  take(B,D)
  take(F,G)
  plus(SP,16)
  cmp B,0
  eq Lthrow_temporal_type
  ld(H,R,8)
  cmp H,TmDuration
  eq Lduration_validate
  cmp H,TmTime
  eq Ltemporal_regulate_time
  ld(C,R,TEMPORAL_D)
  cmp C,0
  eq Lthrow_temporal_type
  cmp E,0
  ne 2f
  cmp F,0
  ne 2f
  cmp H,TmMonthDay
  ne Lthrow_temporal_type
2:
  cmp D,29
  hi Lthrow_temporal_range
  ld(C,R,TEMPORAL_CAL)
  untag C
  addr(B,Liso_calendar)
  cmp B,C
  eq 1f
  cmp G,0
  ne 2f
  cmp D,0
  ne 2f
  mov D,E
2:
  cmp H,TmMonthDay
  ne Ltemporal_calendar_bag
  cmp F,0
  ne Ltemporal_calendar_bag
  cmp G,0
  ne Lthrow_temporal_type
  cmp D,0
  eq Lthrow_temporal_type
  ld(C,R,TEMPORAL_D)
  jump Lcalendar_reference_day
1:
  cmp D,12
  hi Lthrow_temporal_range
  ld(B,R,TEMPORAL_M)
  cmp D,0
  eq 3f
  cmp G,0
  eq 2f
  cmp D,B
  ne Lthrow_temporal_range
2:
  mov B,D
  st(B,R,TEMPORAL_M)
3:
  cmp B,0
  eq Lthrow_temporal_type
  cmp B,12
  ls 4f
  imm(B,12)
  st(B,R,TEMPORAL_M)
  st(B,R,144)
4:
  ld(A,R,TEMPORAL_Y)
  invoke(Ldays_in_month)
  ld(C,R,TEMPORAL_D)
  cmp C,0
  eq Lthrow_temporal_type
  cmp C,A
  ls 5f
  st(A,R,TEMPORAL_D)
  st(A,R,144)
5:
  ld(B,R,8)
  cmp B,TmMonthDay
  eq Liso_month_day
  invoke(Ltemporal_check_date)
  jump Ltemporal_regulate_time
Liso_month_day:
  imm(A,1972)
  st(A,R,TEMPORAL_Y)
  jump Ltemporal_finish_overflow

Ltemporal_regulate_time:
  imm(A,0)
  mov B,R
  plus(B,TEMPORAL_H)
1:
  imm(C,999)
  cmp A,3
  hs 2f
  addr(C,Ltime_max)
  plus(C,A)
  byte(c,C,0)
2:
  ld(D,B,0)
  cmp D,C
  ls 4f
  cmp D,0
  negv 3f
  jump 2f
3:
  imm(C,0)
2:
  st(C,B,0)
  st(B,R,144)
4:
  plus(B,8)
  plus(A,1)
  cmp A,6
  lo 1b
Ltemporal_finish_overflow:
  ld(B,R,144)
  cmp B,0
  eq 1f
  ld(A,R,TEMPORAL_EPOCH)
  mask(A,16)
  cmp A,0
  ne Lthrow_temporal_range
1:
  ld(B,R,8)
  cmp B,TmZoned
  ne Ltemporal_result
  ld(B,R,TEMPORAL_ZONE)
  cmp B,-1
  eq Ltemporal_result
  cmp B,0
  eq Lthrow_temporal_type
  imm(G,0)
  jump Ltemporal_resolve_zone

Ltemporal_overflow:
  entry
  imm(B,Tag)
  cmp A,B
  eq 2f
  invoke(Lis_object)
  lo Lthrow_temporal_type
  mov B,A
  addr(A,Loverflow_prop)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  imm(B,Tag)
  cmp A,B
  eq 2f
  imm(B,2)
  invoke(Lto_primitive)
  invoke(Lis_symbol)
  eq Lthrow_temporal_type
  invoke(Lto_text)
  mov R,A
  addr(B,Lreject_key)
  system(strcmp)
  cmp A,0
  ne 1f
  imm(A,1)
  leave
1:
  mov A,R
  addr(B,Lconstrain_option)
  system(strcmp)
  cmp A,0
  ne Lthrow_temporal_range
2:
  imm(A,0)
  leave

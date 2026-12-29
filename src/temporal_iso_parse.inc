// B is the next input byte. Read exactly D decimal digits into A.
Liso_read:
  imm(A,0)
1:
  byte(c,B,0)
  minus(C,48)
  cmp C,9
  hi Lthrow_temporal_range
  calendar_mul A,10
  plus(A,C)
  plus(B,1)
  minus(D,1)
  cmp D,0
  ne 1b
  ret

.macro iso_read digits
  imm(D,\digits)
  invoke(Liso_read)
.endm

Liso_read_fraction:
  plus(B,1)
  imm(A,0)
  imm(D,9)
1:
  byte(c,B,0)
  minus(C,48)
  cmp C,9
  hi 2f
  cmp D,0
  eq Lthrow_temporal_range
  calendar_mul A,10
  plus(A,C)
  plus(B,1)
  minus(D,1)
  jump 1b
2:
  cmp D,9
  eq Lthrow_temporal_range
3:
  cmp D,0
  eq 4f
  calendar_mul A,10
  minus(D,1)
  jump 3b
4:
  ret

// G tracks the parts of the input:
//   1 time, 2 offset, 4 Z, 8 zone, 16 key and value, 32 critical calendar,
//   64 offset colon, 128 offset seconds, 256 no full date, 512 no date,
//   1024 calendar.
// Slot 144 of a ZonedDateTime is one to read only a zone from any kind of
// input, or two to read only a calendar.
Ltemporal_parse:
  flat_leaf
  mov B,A
  untag B
  ld(F,R,8)
  cmp F,TmDuration
  eq Lduration_parse
  imm(G,0)
  byte(c,B,0)
  cmp F,TmTime
  eq 1f
  ld(A,R,144)
  cmp A,0
  eq 2f
  cmp C,45
  ne 1f
  byte(d,B,1)
  cmp D,45
  ne 1f
  plus(B,2)
  jump Liso_short_month
1:
  cmp C,84
  eq 1f
  cmp C,116
  ne 7f
1:
  plus(B,1)
  jump Liso_only_time
7:
  cmp C,43
  eq 3f
  cmp C,45
  eq 3f
  mov D,B
  imm(E,0)
1:
  byte(c,D,0)
  minus(C,48)
  cmp C,9
  hi 1f
  plus(D,1)
  plus(E,1)
  jump 1b
1:
  cmp E,8
  eq 3f
  byte(c,D,0)
  cmp C,45
  ne 4f
  cmp E,2
  eq 1f
  cmp E,4
  ne Liso_only_time
1:
  plus(D,1)
  byte(c,D,0)
  minus(C,48)
  cmp C,9
  hi Lthrow_temporal_range
  byte(c,D,1)
  minus(C,48)
  cmp C,9
  hi Lthrow_temporal_range
  plus(D,2)
  byte(c,D,0)
  cmp E,4
  ne 1f
  cmp C,45
  eq 3f
1:
  plus(E,2)
4:
  cmp C,0
  eq 1f
  cmp C,91
  ne Liso_only_time
1:
  cmp E,4
  eq 1f
  cmp E,6
  ne Liso_only_time
1:
  mov H,B
  mov B,D
  minus(B,2)
  iso_read 2
  mov B,H
  cmp A,0
  eq Liso_only_time
  cmp E,6
  ne 1f
  cmp A,12
  hi Liso_only_time
  ld(A,R,144)
  cmp A,0
  eq Lthrow_temporal_range
  jump 3f
1:
  keep(B,A)
  iso_read 2
  mov B,A
  minus(B,1)
  cmp B,11
  hi 5f
  plus(B,1)
  imm(A,1972)
  invoke(Ldays_in_month)
  ld(C,SP,8)
  cmp C,A
  hi 5f
  ld(A,R,144)
  cmp A,0
  eq Lthrow_temporal_range
  take(B,D)
  jump Liso_short_month
5:
  take(B,D)
  jump Liso_only_time
2:
  cmp F,TmMonthDay
  ne 3f
  cmp C,45
  ne 1f
  byte(c,B,1)
  cmp C,45
  ne 3f
  plus(B,2)
  jump Liso_short_month
1:
  cmp C,43
  eq 3f
  iso_read 2
  byte(c,B,0)
  minus(B,2)
  cmp C,45
  eq Liso_short_month
  iso_read 4
  byte(c,B,0)
  minus(B,4)
  cmp C,0
  eq Liso_short_month
  cmp C,91
  eq Liso_short_month
3:
  byte(e,B,0)
  cmp E,43
  eq 4f
  cmp E,45
  eq 4f
  iso_read 4
  jump 5f
4:
  plus(B,1)
  iso_read 6
  cmp E,45
  ne 5f
  cmp A,0
  eq Lthrow_temporal_range
  imm(E,0)
  minus(E,A)
  mov A,E
5:
  st(A,R,TEMPORAL_Y)
  byte(e,B,0)
  cmp E,45
  ne 6f
  plus(B,1)
6:
  iso_read 2
  st(A,R,TEMPORAL_M)
  byte(c,B,0)
  cmp F,TmYearMonth
  eq 2f
  ld(A,R,144)
  cmp A,0
  eq 7f
2:
  imm(A,1)
  st(A,R,TEMPORAL_D)
  cmp C,0
  eq 1f
  cmp C,91
  ne 7f
1:
  bits(G,256)
  jump Liso_annotations
7:
  cmp E,45
  ne 8f
  cmp C,45
  ne Lthrow_temporal_range
  plus(B,1)
8:
  iso_read 2
  st(A,R,TEMPORAL_D)
  byte(c,B,0)
  cmp C,84
  eq Liso_time_designator
  cmp C,116
  eq Liso_time_designator
  cmp C,32
  eq Liso_time_designator
  cmp F,TmTime
  eq Lthrow_temporal_range
  cmp F,TmInstantCtor
  eq Lthrow_temporal_range
  jump Liso_annotations

Liso_short_month:
  bits(G,256)
  imm(A,1972)
  st(A,R,TEMPORAL_Y)
  iso_read 2
  st(A,R,TEMPORAL_M)
  byte(c,B,0)
  cmp C,45
  ne 1f
  plus(B,1)
1:
  iso_read 2
  st(A,R,TEMPORAL_D)
  jump Liso_annotations

Liso_only_time:
  bits(G,512)
  jump Liso_parse_time
Liso_time_designator:
  plus(B,1)
Liso_parse_time:
  bits(G,1)
  iso_read 2
  st(A,R,TEMPORAL_H)
  byte(e,B,0)
  cmp E,58
  ne 1f
  plus(B,1)
  jump 2f
1:
  mov C,E
  minus(C,48)
  cmp C,9
  hi Liso_offset
2:
  iso_read 2
  st(A,R,TEMPORAL_MIN)
  byte(c,B,0)
  cmp E,58
  ne 3f
  cmp C,58
  ne Liso_offset
  plus(B,1)
  jump 4f
3:
  minus(C,48)
  cmp C,9
  hi Liso_offset
4:
  iso_read 2
  cmp A,60
  ne 5f
  minus(A,1)
5:
  st(A,R,TEMPORAL_SEC)
  byte(c,B,0)
  cmp C,46
  eq 6f
  cmp C,44
  ne Liso_offset
6:
  invoke(Liso_read_fraction)
  calendar_div 1000
  st(C,R,TEMPORAL_NS)
  calendar_div 1000
  st(C,R,TEMPORAL_US)
  st(A,R,TEMPORAL_MS)
Liso_offset:
  byte(h,B,0)
  cmp H,90
  eq 1f
  cmp H,122
  ne 2f
1:
  cmp F,TmInstantCtor
  lo Lthrow_temporal_range
  mov C,G
  mask(C,512)
  cmp C,0
  ne Lthrow_temporal_range
  bits(G,6)
  plus(B,1)
  jump Liso_annotations
2:
  cmp H,43
  eq 3f
  cmp H,45
  ne Liso_annotations
3:
  invoke(Liso_read_offset)
  st(E,R,TEMPORAL_OFFSET)
  jump Liso_annotations
Liso_read_offset:
  entry
  bits(G,2)
  plus(B,1)
  iso_read 2
  cmp A,23
  hi Lthrow_temporal_range
  mov E,A
  calendar_mul E,60
  byte(c,B,0)
  cmp C,58
  ne 4f
  bits(G,64)
  plus(B,1)
  jump 5f
4:
  minus(C,48)
  cmp C,9
  hi 6f
5:
  iso_read 2
  cmp A,59
  hi Lthrow_temporal_range
  plus(E,A)
  byte(c,B,0)
  mov D,G
  mask(D,64)
  cmp D,0
  eq 5f
  cmp C,58
  ne 6f
  plus(B,1)
  jump 8f
5:
  minus(C,48)
  cmp C,9
  hi 6f
8:
  iso_read 2
  bits(G,128)
  cmp A,59
  hi Lthrow_temporal_range
  calendar_mul E,60
  plus(E,A)
  calendar_mul E,1000000000
  byte(c,B,0)
  cmp C,44
  eq 5f
  cmp C,46
  ne 9f
5:
  invoke(Liso_read_fraction)
  plus(E,A)
  jump 9f
6:
  calendar_mul E,60000
  calendar_mul E,1000000
9:
  cmp H,45
  ne 7f
  imm(A,0)
  minus(A,E)
  mov E,A
7:
  leave
Liso_annotations:
  byte(c,B,0)
  cmp C,0
  eq Liso_parsed
  cmp C,91
  ne Lthrow_temporal_range
  plus(B,1)
  byte(c,B,0)
  imm(E,0)
  cmp C,33
  ne 1f
  plus(B,1)
  imm(E,1)
1:
  mov D,B
  imm(H,0)
2:
  byte(c,B,0)
  cmp C,0
  eq Lthrow_temporal_range
  cmp C,93
  eq 4f
  cmp C,61
  ne 3f
  cmp H,0
  ne Lthrow_temporal_range
  mov H,B
3:
  plus(B,1)
  jump 2b
4:
  cmp B,D
  eq Lthrow_temporal_range
  plus(B,1)
  cmp H,0
  ne 6f
  mov A,G
  mask(A,24)
  cmp A,0
  ne Lthrow_temporal_range
  bits(G,8)
  cmp F,TmZoned
  ne 5f
  ld(C,R,144)
  cmp C,2
  ne 4f
  // Only the syntax of an unused zone counts.
5:
  byte(c,D,0)
  cmp C,43
  eq 1f
  cmp C,45
  ne 2f
1:
  keep(B,G)
  mov B,D
  imm(G,0)
  invoke(Liso_read_offset)
  mask(G,128)
  cmp G,0
  ne Lthrow_temporal_range
  byte(c,B,0)
  cmp C,93
  ne Lthrow_temporal_range
  take(B,G)
  jump Liso_annotations
2:
  imm(H,0)
3:
  byte(c,D,0)
  plus(D,1)
  mov A,C
  bits(A,32)
  minus(A,97)
  cmp A,25
  ls 1f
  cmp C,46
  eq 1f
  cmp C,95
  eq 1f
  cmp H,0
  eq Lthrow_temporal_range
  cmp C,93
  eq Liso_annotations
  cmp C,47
  eq 2b
  cmp C,43
  eq 1f
  cmp C,45
  eq 1f
  minus(C,48)
  cmp C,9
  hi Lthrow_temporal_range
1:
  imm(H,1)
  jump 3b
4:
  ld(A,R,TEMPORAL_OFFSET)
  st(A,R,136)
  jump 8f
6:
  bits(G,16)
  mov A,D
1:
  byte(c,A,0)
  cmp C,95
  eq 2f
  mov T,C
  minus(T,97)
  cmp T,25
  ls 2f
  cmp A,D
  eq Lthrow_temporal_range
  cmp C,61
  eq 3f
  cmp C,45
  eq 2f
  minus(C,48)
  cmp C,9
  hi Lthrow_temporal_range
2:
  plus(A,1)
  jump 1b
  // The value consists of letters and digits joined by hyphens.
3:
  plus(A,1)
  byte(c,A,0)
  mov T,C
  minus(T,48)
  cmp T,9
  ls 3b
  mov T,C
  bits(T,32)
  minus(T,97)
  cmp T,25
  ls 3b
  byte(t,A,-1)
  cmp T,45
  eq Lthrow_temporal_range
  cmp T,61
  eq Lthrow_temporal_range
  cmp C,45
  eq 3b
  cmp C,93
  ne Lthrow_temporal_range
  mov A,H
  minus(A,D)
  cmp A,4
  ne 7f
  ld(A,D,0)
  low32 A
  calendar_const C,0x61632d75
  cmp A,C
  ne 7f
  mov A,G
  mask(A,1024)
  cmp A,0
  ne 6f
  bits(G,1024)
  cmp E,0
  eq 5f
  bits(G,32)
5:
  cmp F,TmInstantCtor
  eq Liso_annotations
  cmp F,TmTime
  eq Liso_annotations
  mov D,H
  plus(D,1)
  jump 8f
6:
  mov A,G
  mask(A,32)
  cmp A,0
  ne Lthrow_temporal_range
  cmp E,0
  ne Lthrow_temporal_range
  jump Liso_annotations
7:
  cmp E,0
  ne Lthrow_temporal_range
  jump Liso_annotations
8:
  mov A,B
  minus(A,D)
  cmp A,64
  ls 1f
  // The start of a long name tells that an unused calendar is not the ISO one.
  jz(H,Lthrow_temporal_range)
  ld(C,R,144)
  cmp C,1
  ne Lthrow_temporal_range
  imm(A,64)
1:
  keep(B,G)
  keep(F,H)
  keep(D,A)
  imm(B,64)
  invoke(Lallocate_object)
  take(D,A)
  minus(A,1)
  imm(E,0)
1:
  cmp E,A
  eq 2f
  byte(b,D,0)
  put(b,C,0)
  plus(D,1)
  plus(C,1)
  plus(E,1)
  jump 1b
2:
  imm(B,0)
  put(b,C,0)
  minus(C,A)
  imm(A,StrTag)
  bits(A,C)
  ld(H,SP,8)
  cmp H,0
  eq 3f
  ld(C,R,144)
  cmp C,1
  ne 1f
  // The same for an unused calendar. Keep whether it is the ISO one.
  keep(A,A)
  untag A
  addr(B,Liso_calendar)
  system(strcasecmp)
  cmp A,0
  take(A,B)
  ne 2f
1:
  invoke(Ltemporal_calendar)
2:
  st(A,R,TEMPORAL_CAL)
  jump 4f
3:
  invoke(Ltemporal_zone)
4:
  take(F,H)
  take(B,G)
  jump Liso_annotations

Liso_parsed:
  keep(F,G)
  invoke(Ltemporal_validate_time)
  mov A,G
  mask(A,512)
  cmp A,0
  ne 2f
  // A date that is read only for its time, zone or calendar has no limits.
  ld(A,R,144)
  cmp A,0
  ne 3f
  cmp F,TmTime
  eq 3f
  cmp F,TmMonthDay
  ne 1f
  ld(A,R,TEMPORAL_CAL)
  untag A
  addr(B,Liso_calendar)
  cmp A,B
  ne 1f
3:
  ld(A,R,TEMPORAL_Y)
  ld(B,R,TEMPORAL_M)
  minus(B,1)
  cmp B,11
  hi Lthrow_temporal_range
  plus(B,1)
  invoke(Ldays_in_month)
  ld(C,R,TEMPORAL_D)
  cmp C,0
  eq Lthrow_temporal_range
  cmp C,A
  hi Lthrow_temporal_range
  imm(A,1972)
  st(A,R,TEMPORAL_Y)
  jump 2f
1:
  invoke(Ltemporal_check_date)
2:
  ld(A,R,144)
  cmp A,0
  ne 2f
  ld(A,R,TEMPORAL_EPOCH)
  imm(E,0)
  invoke(Ltemporal_input_options)
  st(A,R,TEMPORAL_EPOCH)
2:
  take(F,G)
  cmp F,TmDate
  eq 2f
  cmp F,TmYearMonth
  eq 2f
  cmp F,TmMonthDay
  ne 4f
2:
  mov C,R
  invoke(Ltemporal_clear_time)
  cmp F,TmDate
  eq Ltemporal_result
  ld(B,R,TEMPORAL_CAL)
  untag B
  addr(C,Liso_calendar)
  cmp B,C
  eq 3f
  mask(G,256)
  cmp G,0
  ne Lthrow_temporal_range
  cmp F,TmMonthDay
  eq Lcalendar_month_day
  invoke(Lcalendar_month_start)
  jump Ltemporal_result
3:
  cmp F,TmMonthDay
  eq Liso_month_day
  imm(A,1)
  st(A,R,TEMPORAL_D)
  jump Ltemporal_result
4:
  cmp F,TmInstantCtor
  lo Ltemporal_result
  cmp F,TmZoned
  ne 1f
  ld(B,R,144)
  cmp B,0
  ne Ltemporal_parsed_zone
  mov A,G
  mask(A,8)
  cmp A,0
  eq Lthrow_temporal_range
  mov A,G
  mask(A,1)
  cmp A,0
  eq Ltemporal_first_instant
  mov A,G
  mask(A,2)
  cmp A,0
  ne Ltemporal_resolve_zone
  imm(B,0x8000000000000000)
  st(B,R,136)
  jump Ltemporal_resolve_zone
1:
  mask(G,2)
  cmp G,0
  eq Lthrow_temporal_range
  ld(B,R,TEMPORAL_OFFSET)
  imm(A,0)
  st(A,R,TEMPORAL_OFFSET)
  keep(B,B)
  invoke(Ltemporal_millis)
  take(B,C)
Ltemporal_apply_offset:
  mov E,A
  mov A,B
  calendar_div 1000000
  minus(E,A)
  ld(A,R,TEMPORAL_US)
  calendar_mul A,1000
  ld(B,R,TEMPORAL_NS)
  plus(A,B)
  minus(A,C)
  calendar_floor 1000000
  plus(E,A)
  mov A,C
  calendar_div 1000
  st(A,R,TEMPORAL_US)
  st(C,R,TEMPORAL_NS)
  mov A,E
  invoke(Linstant_write_ms)
  jump Ltemporal_zoned

Ltemporal_millis:
  entry
  ld(A,R,TEMPORAL_Y)
  ld(B,R,TEMPORAL_M)
  ld(C,R,TEMPORAL_D)
  invoke(Ldays_from_civil)
  calendar_mul A,24
  ld(B,R,TEMPORAL_H)
  plus(A,B)
  calendar_mul A,60
  ld(B,R,TEMPORAL_MIN)
  plus(A,B)
  calendar_mul A,60
  ld(B,R,TEMPORAL_SEC)
  plus(A,B)
  calendar_mul A,1000
  ld(B,R,TEMPORAL_MS)
  plus(A,B)
  leave

Lduration_parse:
  imm(G,0)
  byte(c,B,0)
  cmp C,45
  ne 1f
  imm(G,1)
  jump 2f
1:
  cmp C,43
  ne 3f
2:
  plus(B,1)
  byte(c,B,0)
3:
  bits(C,32)
  cmp C,112
  ne Lthrow_temporal_range
  plus(B,1)
  imm(F,0)
  imm(H,0)
Lduration_component:
  byte(c,B,0)
  bits(C,32)
  cmp C,116
  ne 1f
  cmp F,0
  ne Lthrow_temporal_range
  imm(F,4)
  plus(B,1)
1:
  byte(c,B,0)
  minus(C,48)
  cmp C,9
  hi Lthrow_temporal_range
  imm(E,0)
2:
  literal 900719925474099
  cmp E,A
  hi Lthrow_temporal_range
  calendar_mul E,10
  plus(E,C)
  plus(B,1)
  byte(c,B,0)
  minus(C,48)
  cmp C,9
  ls 2b
  byte(c,B,0)
  cmp C,46
  eq 3f
  cmp C,44
  eq 3f
  imm(A,-1)
  jump 4f
3:
  cmp F,0
  eq Lthrow_temporal_range
  invoke(Liso_read_fraction)
4:
  byte(c,B,0)
  bits(C,32)
  plus(B,1)
  mov D,F
5:
  keep(A,B)
  addr(A,Lduration_suffix)
  plus(A,D)
  byte(b,A,0)
  mov T,B
  take(A,B)
  plus(D,1)
  cmp T,C
  eq 6f
  cmp D,4
  eq Lthrow_temporal_range
  cmp D,7
  eq Lthrow_temporal_range
  jump 5b
6:
  cmp D,H
  ls Lthrow_temporal_range
  mov H,D
  shlq(D,3)
  plus(D,R)
  st(E,D,24)
  byte(c,B,0)
  cmp A,0
  negv 9f
  cmp C,0
  ne Lthrow_temporal_range
  cmp H,5
  ne 7f
  calendar_mul A,60
  calendar_div 1000000000
  st(A,R,72)
  mov A,C
7:
  cmp H,7
  eq 8f
  calendar_mul A,60
  calendar_div 1000000000
  st(A,R,80)
  mov A,C
8:
  calendar_div 1000
  st(C,R,104)
  calendar_div 1000
  st(C,R,96)
  st(A,R,88)
  jump 1f
9:
  cmp C,0
  ne Lduration_component
1:
  cmp G,0
  eq Lduration_validate
  jump Lduration_negate

Lduration_suffix: .ascii "ymwdhms"
.p2align 2

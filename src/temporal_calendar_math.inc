// Calendar arithmetic.

// D = mean month of the lunisolar calendar of R in milliseconds.
.macro lunar_month
  ld(C,R,TEMPORAL_CAL)
  untag C
  addr(E,Ltemporal_calendars+832)
  cmp C,E
  calendar_const D,2551443333
  eq 981f
  calendar_const D,LUNAR_MONTH
981:
.endm

// Shift a calendar date by B years and A months, preserving its month
// code through a leap year. Return an epoch day and the overflow flag.
Lcalendar_shift:
  entry
  keep(A,B)
  mov A,R
  ld(C,R,8)
  invoke(Ltemporal_clone)
  mov R,C
  invoke(Lcalendar_fields)
  take(G,H)
  st(C,R,TEMPORAL_D)
  st(B,R,TEMPORAL_M)
  plus(A,H)
  st(A,R,TEMPORAL_Y)
  cmp H,0
  eq 4f
  mov D,B
  cmp F,0
  eq 2f
  cmp D,F
  lo 2f
  minus(D,1)
  cmp B,F
  ne 2f
  plus(D,16)
2:
  cmp G,0
  ne 3f
  invoke(Lcalendar_resolve)
  jump 8f
3:
  keep(G,C)
  imm(A,1)
  st(A,R,TEMPORAL_D)
  imm(G,0)
  invoke(Lcalendar_resolve)
  invoke(Lcivil_from_days)
  st(A,R,TEMPORAL_Y)
  st(B,R,TEMPORAL_M)
  st(C,R,TEMPORAL_D)
  invoke(Lcalendar_fields)
  take(G,C)
  st(C,R,TEMPORAL_D)
4:
  plus(G,B)
  ld(B,R,TEMPORAL_CAL)
  untag B
  addr(C,Ltemporal_calendars)
  minus(B,C)
  cmp B,704
  lo 4f
  cmp B,832
  ls 5f
4:
  imm(D,12)
  cmp B,320
  lo 4f
  cmp B,448
  hi 4f
  imm(D,13)
4:
  mov H,A
  mov A,G
  minus(A,1)
  calendar_floor_div
  plus(A,H)
  mov G,C
  plus(G,1)
  jump 7f
5:
  mov C,G
  plus(C,36)
  cmp C,72
  ls 5f
  // Skip most years at once. The distance between two new years gives
  // the exact number of months, as the mean drifts by less than a day.
  calendar_const C,8000000
  mov D,G
  plus(D,C)
  shlq(C,1)
  cmp D,C
  hi Lthrow_temporal_range
  keep(G,A)
  ld(B,R,TEMPORAL_CAL)
  untag B
  imm(C,1)
  invoke(Lcalendar_find)
  ld(G,SP,0)
  st(B,SP,8)
  lunar_month
  mov A,G
  product A,D
  calendar_floor 86400000
  ld(B,SP,8)
  plus(A,B)
  ld(B,R,TEMPORAL_CAL)
  untag B
  imm(C,0)
  invoke(Lcalendar_find)
  take(G,C)
  keep(A,A)
  minus(B,C)
  mov A,B
  calendar_mul A,86400000
  lunar_month
  mov C,D
  shrq(C,1)
  plus(A,C)
  calendar_floor_div
  minus(G,A)
  take(A,B)
5:
  cmp G,1
  negv 5f
  jump 6f
5:
  minus(A,1)
  keep(G,A)
  ld(B,R,TEMPORAL_CAL)
  untag B
  imm(C,1)
  invoke(Lcalendar_find)
  take(G,A)
  plus(G,E)
  cmp G,1
  negv 5b
6:
  keep(G,A)
  ld(B,R,TEMPORAL_CAL)
  untag B
  imm(C,1)
  invoke(Lcalendar_find)
  take(G,A)
  cmp G,E
  ls 7f
  minus(G,E)
  plus(A,1)
  jump 6b
7:
  st(A,R,TEMPORAL_Y)
  st(G,R,TEMPORAL_M)
  imm(D,0)
  invoke(Lcalendar_resolve)
8:
  ld(B,R,144)
  leave

// Move R to the first day of its calendar month and check the limits.
Lcalendar_month_start:
  entry
  invoke(Lcalendar_fields)
  keep(C,C)
  ld(A,R,TEMPORAL_Y)
  ld(B,R,TEMPORAL_M)
  ld(C,R,TEMPORAL_D)
  invoke(Ldays_from_civil)
  take(B,C)
  minus(A,B)
  plus(A,1)
  invoke(Lcivil_from_days)
  st(A,R,TEMPORAL_Y)
  st(B,R,TEMPORAL_M)
  st(C,R,TEMPORAL_D)
  invoke(Ltemporal_check_date)
  leave

// Compare month codes independently of the position of the leap month.
Lcalendar_order:
  mov G,B
  shlq(G,1)
  cmp F,0
  eq 1f
  cmp B,F
  lo 1f
  minus(G,1)
  cmp B,F
  eq 1f
  minus(G,1)
1:
  shlq(G,5)
  plus(G,C)
  ret

// Count from the date in R to an epoch day. Lunisolar years vary, so the
// months start from an estimate.
// In: A = epoch day, B = largest unit (0 or 1), D = direction, R = start
// Out: A = years, B = months, C = remaining days
// Preserves: P, K, J, S, R
Lcalendar_until:
  entry
  keep(A,D)
  keep(B,B)
  invoke(Lcalendar_fields)
  invoke(Lcalendar_order)
  keep(A,B)
  keep(G,D)
  ld(A,SP,48)
  invoke(Lcalendar_day_fields)
  invoke(Lcalendar_order)
  take(C,D)
  minus(G,C)
  take(C,D)
  minus(A,C)
  minus(B,D)
  take(C,D)
  // Frame: years, months, found flag, days left, target, direction.
  imm(E,0)
  keep(E,E)
  keep(E,E)
  ld(D,SP,40)
  cmp C,0
  ne 3f
  product G,D
  cmp G,0
  negv 1f
  jump 2f
1:
  minus(A,D)
2:
  st(A,SP,0)
  imm(B,0)
  ld(C,SP,32)
  invoke(Lcalendar_surpasses)
  ld(A,SP,0)
  ld(D,SP,40)
  negv 1b
  mov A,C
  calendar_div 31
  ld(D,SP,40)
  product A,D
  jump 5f
3:
  ld(C,R,TEMPORAL_CAL)
  untag C
  addr(E,Ltemporal_calendars)
  minus(C,E)
  cmp C,704
  lo 3f
  cmp C,832
  hi 3f
  invoke(Ltemporal_millis)
  calendar_floor 86400000
  ld(B,SP,32)
  minus(B,A)
  mov A,B
  calendar_mul A,86400000
  lunar_month
  calendar_floor_div
  jump 5f
3:
  imm(D,12)
  cmp C,320
  lo 4f
  cmp C,448
  hi 4f
  imm(D,13)
4:
  product A,D
  plus(A,B)
5:
  st(A,SP,8)
6:
  ld(A,SP,0)
  ld(B,SP,8)
  ld(C,SP,32)
  ld(D,SP,40)
  invoke(Lcalendar_surpasses)
  ld(B,SP,8)
  ld(D,SP,40)
  negv 7f
  st(C,SP,24)
  cmp C,0
  eq 8f
  st(D,SP,16)
  plus(B,D)
  st(B,SP,8)
  jump 6b
7:
  minus(B,D)
  st(B,SP,8)
  ld(C,SP,16)
  jz(C,6b)
8:
  take(A,B)
  take(E,C)
  ld(D,SP,8)
  product C,D
  plus(SP,16)
  leave

// Compare the date A years and B months from R with the epoch day C. A
// clamped day counts as the original, later day.
// In: D = direction
// Out: C = days left in this direction. The flags are less when negative.
// Preserves: P, K, J, S, R
Lcalendar_surpasses:
  entry
  keep(C,D)
  mov C,A
  mov A,B
  mov B,C
  invoke(Lcalendar_shift)
  take(C,D)
  minus(C,A)
  product C,D
  cmp C,0
  ne 1f
  cmp D,1
  ne 1f
  cmp B,0
  negv 1f
  minus(C,B)
1:
  cmp C,0
  leave

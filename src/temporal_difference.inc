// since, until and rounding relative to a date.

Ltemporal_difference:
  cmp F,0
  eq Lthrow_temporal_type
  ld(A,D,-16)
  imm(E,ObjTag)
  cmp A,E
  lo 1f
  mov E,A
  untag E
  ld(G,E,8)
  cmp G,C
  ne 1f
  mov A,E
  jump 2f
1:
  keep(D,F)
  keep(B,C)
  invoke(Ltemporal_from)
  untag A
  take(B,C)
  take(D,F)
2:
  cmp C,TmTime
  eq 1f
  cmp C,TmInstantCtor
  eq 1f
  ld(E,A,TEMPORAL_CAL)
  ld(G,R,TEMPORAL_CAL)
  cmp E,G
  ne Lthrow_temporal_range
1:
  keep(A,B)
  imm(A,Tag)
  cmp F,2
  lo 1f
  ld(A,D,-32)
1:
  invoke(Ltemporal_settings)
  mov H,A
  take(A,B)
Ltemporal_diff_resolved:
  ld(C,R,8)
  cmp C,TmYearMonth
  ne 2f
  ld(D,R,TEMPORAL_Y)
  ld(E,A,TEMPORAL_Y)
  cmp D,E
  ne 1f
  ld(D,R,TEMPORAL_M)
  ld(E,A,TEMPORAL_M)
  cmp D,E
  ne 1f
  ld(D,R,TEMPORAL_D)
  ld(E,A,TEMPORAL_D)
  cmp D,E
  eq 3f
1:
  // Without rounding, ISO months need no days.
  ld(D,R,TEMPORAL_CAL)
  untag D
  addr(E,Liso_calendar)
  cmp D,E
  ne 1f
  ld(D,H,TEMPORAL_OPT_SMALL)
  cmp D,1
  ne 1f
  ld(D,H,TEMPORAL_OPT_STEP)
  cmp D,1
  eq Ltemporal_month_span
1:
  keep(H,B)
  keep(A,A)
  mov A,R
  invoke(Ltemporal_month_start)
  mov R,A
  take(A,B)
  invoke(Ltemporal_month_start)
  take(H,B)
  jump 3f
2:
  ld(E,H,TEMPORAL_OPT_LARGE)
  cmp C,TmZoned
  ne 2f
  cmp E,3
  hi 1f
  keep(A,B)
  invoke(Ltemporal_zone_key)
  mov D,A
  mov A,R
  invoke(Ltemporal_zone_key)
  cmp A,D
  take(A,B)
  ne Lthrow_temporal_range
  jump 3f
2:
  cmp E,2
  hi 1f
3:
  cmp B,TmSince
  ne 5f
  ld(D,H,TEMPORAL_OPT_MODE)
  mov E,D
  mask(E,3)
  cmp E,2
  lo 5f
  xorq(D,1)
  st(D,H,TEMPORAL_OPT_MODE)
5:
  keep(H,H)
  invoke(Lspan_split)
  ld(C,R,8)
  take(R,H)
  cmp A,0
  ne Lspan_round
  // Equal dates give a zero duration without any limit check. Only
  // Duration.round relative to a zoned date still rounds.
  cmp C,TmZoned
  ne Lspan_finish
  ld(C,R,TEMPORAL_OPT_METHOD)
  cmp C,TmRound
  ne Lspan_finish
  jump Lspan_round
1:
  cmp B,TmSince
  ne 2f
  mov B,R
  mov R,A
  mov A,B
2:
  keep(H,H)
  keep(A,C)
  invoke(Ltemporal_difference_ms)
  take(D,C)
  keep(R,A)
  mov R,D
  invoke(Ltemporal_difference_ms)
  take(E,D)
  minus(A,D)
  calendar_div 1000
  mov B,C
  calendar_mul B,1000000
  ld(D,R,TEMPORAL_US)
  ld(F,E,TEMPORAL_US)
  minus(D,F)
  calendar_mul D,1000
  plus(B,D)
  ld(D,R,TEMPORAL_NS)
  plus(B,D)
  ld(D,E,TEMPORAL_NS)
  minus(B,D)
  take(H,D)
  jump Ltemporal_round_span

// Return the months between two ISO year-months. They need no validation.
// In: R = start, A = end, B = method, H = settings
Ltemporal_month_span:
  ld(D,R,TEMPORAL_Y)
  ld(E,A,TEMPORAL_Y)
  calendar_mul D,12
  calendar_mul E,12
  ld(C,R,TEMPORAL_M)
  plus(D,C)
  ld(C,A,TEMPORAL_M)
  plus(E,C)
  // The first day of the first month lies before the limits.
  calendar_const F,271821*12-4
  mov C,D
  plus(C,F)
  jz(C,Lthrow_temporal_range)
  plus(F,E)
  jz(F,Lthrow_temporal_range)
  cmp B,TmSince
  ne 1f
  mov C,D
  mov D,E
  mov E,C
1:
  minus(E,D)
  ld(H,H,TEMPORAL_OPT_LARGE)
  keep(E,H)
  imm(C,TmDuration)
  invoke(Ltemporal_new)
  mov R,C
  take(A,H)
  imm(B,0)
  cmp A,0
  eq 1f
  imm(B,-1)
  negv 1f
  imm(B,1)
1:
  st(B,R,DURATION_SIGN)
  jnz(H,2f)
  calendar_div 12
  st(A,R,32)
  mov A,C
2:
  st(A,R,40)
  jump Ltemporal_result

Ltemporal_difference_ms:
  ld(C,R,8)
  cmp C,TmInstantCtor
  lo 1f
  ld(A,R,136)
  ret
1:
  cmp C,TmTime
  ne Ltemporal_millis
Ltemporal_time_ms:
  ld(A,R,TEMPORAL_H)
  calendar_mul A,60
  ld(B,R,TEMPORAL_MIN)
  plus(A,B)
  calendar_mul A,60
  ld(B,R,TEMPORAL_SEC)
  plus(A,B)
  calendar_mul A,1000
  ld(B,R,TEMPORAL_MS)
  plus(A,B)
  ret

// Return the first day of the year-month A within the limits.
// In: A = year-month
// Out: A = a date, or the same object if it already holds the first day
// Preserves: P, K, J, S, R
Ltemporal_month_start:
  entry
  mov R,A
  ld(B,R,TEMPORAL_CAL)
  untag B
  addr(C,Liso_calendar)
  cmp B,C
  ne 2f
  ld(B,R,TEMPORAL_D)
  cmp B,1
  eq 1f
  imm(C,TmDate)
  invoke(Ltemporal_clone)
  mov R,C
  imm(B,1)
  st(B,R,TEMPORAL_D)
  // Only the first month starts before the limits.
1:
  ld(B,R,TEMPORAL_Y)
  calendar_const C,271821
  plus(B,C)
  jnz(B,3f)
  ld(B,R,TEMPORAL_M)
  cmp B,4
  eq Lthrow_temporal_range
  jump 3f
2:
  imm(C,TmDate)
  invoke(Ltemporal_clone)
  mov R,C
  invoke(Lcalendar_month_start)
3:
  mov A,R
  leave

// Split the time between two dates into calendar units, whole days and time.
// In: R = start, A = end, H = settings with the largest unit
// Out: A = 0 if the dates are equal, the SPAN fields
// Preserves: P, K, J, S, R
Lspan_split:
  entry
  keep(A,H)
  st(R,H,SPAN_START)
  ld(B,A,TEMPORAL_US)
  ld(C,R,TEMPORAL_US)
  minus(B,C)
  calendar_mul B,1000
  ld(C,A,TEMPORAL_NS)
  plus(B,C)
  ld(C,R,TEMPORAL_NS)
  minus(B,C)
  st(B,H,SPAN_EXTRA)
  imm(B,0)
  .irp field,SPAN_YEARS,SPAN_MONTHS,SPAN_WEEKS,SPAN_DAYS,SPAN_NS,SPAN_SHIFTED
    st(B,H,\field)
  .endr
  invoke(Lspan_day)
  st(A,H,SPAN_ORIGIN)
  keep(E,F)
  ld(R,SP,16)
  invoke(Lspan_day)
  st(A,H,SPAN_DEST)
  ld(R,H,SPAN_START)
  take(G,C)
  ld(B,H,SPAN_ORIGIN)
  minus(A,B)
  cmp A,0
  ne 1f
  ld(A,H,SPAN_EXTRA)
1:
  imm(D,1)
  cmp A,0
  eq 3f
  negv 2f
  jump 3f
2:
  imm(D,-1)
3:
  st(D,H,SPAN_SIGN)
  cmp A,0
  eq 9f
  cmp G,E
  ne 4f
  // On the same date the elapsed time is exact.
  ld(B,H,SPAN_DEST)
  ld(A,H,SPAN_ORIGIN)
  minus(B,A)
  calendar_mul B,1000000
  ld(C,H,SPAN_EXTRA)
  plus(B,C)
  st(B,H,SPAN_NS)
  jump 8f
  // Go back from the end date to the last day on which the start's wall
  // time is not past the end, first in wall time and then in exact time.
4:
  st(E,H,SPAN_DAYS)
  keep(G,E)
  minus(F,C)
  calendar_mul F,1000000
  ld(B,H,SPAN_EXTRA)
  plus(F,B)
  ld(D,H,SPAN_SIGN)
  product F,D
  cmp F,0
  negv 5f
  jump 6f
5:
  ld(A,SP,8)
  minus(A,D)
  st(A,SP,8)
6:
  ld(A,SP,8)
  invoke(Lspan_instant)
  ld(H,SP,24)
  ld(B,H,SPAN_DEST)
  minus(B,A)
  calendar_mul B,1000000
  ld(C,H,SPAN_EXTRA)
  plus(B,C)
  st(B,H,SPAN_NS)
  ld(D,H,SPAN_SIGN)
  product B,D
  cmp B,0
  negv 5b
  take(E,A)
  ld(B,H,TEMPORAL_OPT_LARGE)
  cmp B,2
  lo 6f
  minus(A,E)
  cmp B,2
  mov C,A
  ne 5f
  calendar_div 7
  st(A,H,SPAN_WEEKS)
5:
  st(C,H,SPAN_DAYS)
  jump 8f
6:
  ld(C,R,TEMPORAL_CAL)
  untag C
  addr(E,Liso_calendar)
  cmp C,E
  eq 7f
  invoke(Lcalendar_until)
  ld(H,SP,8)
  st(A,H,SPAN_YEARS)
  st(B,H,SPAN_MONTHS)
  st(C,H,SPAN_DAYS)
  jump 8f
  // The day of the month is compared before it is clamped.
7:
  keep(A,A)
  ld(B,H,SPAN_DAYS)
  cmp A,B
  eq 1f
  invoke(Lcivil_from_days)
  ld(H,SP,24)
  jump 2f
1:
  ld(E,SP,16)
  ld(A,E,TEMPORAL_Y)
  ld(B,E,TEMPORAL_M)
  ld(C,E,TEMPORAL_D)
2:
  ld(E,R,TEMPORAL_Y)
  minus(A,E)
  calendar_mul A,12
  plus(A,B)
  ld(E,R,TEMPORAL_M)
  minus(A,E)
  ld(E,R,TEMPORAL_D)
  minus(C,E)
  ld(D,H,SPAN_SIGN)
  product C,D
  st(A,H,SPAN_MONTHS)
  cmp C,0
  eq 6f
  negv 5f
  // Going forward within the month, the start's day is not clamped.
  cmp D,1
  eq 6f
  jump 1f
5:
  minus(A,D)
  st(A,H,SPAN_MONTHS)
1:
  imm(B,0)
  invoke(Ltemporal_shift)
  ld(C,SP,0)
  minus(C,A)
  ld(H,SP,24)
6:
  plus(SP,16)
  st(C,H,SPAN_DAYS)
  ld(B,H,TEMPORAL_OPT_LARGE)
  jnz(B,8f)
  ld(A,H,SPAN_MONTHS)
  calendar_div 12
  st(A,H,SPAN_YEARS)
  st(C,H,SPAN_MONTHS)
8:
  imm(A,1)
9:
  plus(SP,16)
  leave

// The wall date and time of a date.
// In: R = date
// Out: A = its instant in milliseconds, E = epoch day, F = milliseconds in
//   the day
// Preserves: H, P, K, J, S, R
Lspan_day:
  entry
  ld(A,R,8)
  cmp A,TmZoned
  ne 1f
  ld(A,R,136)
  ld(C,R,TEMPORAL_OFFSET)
  plus(A,C)
  calendar_floor 86400000
  mov E,A
  mov F,C
  ld(A,R,136)
  leave
1:
  ld(A,R,TEMPORAL_Y)
  ld(B,R,TEMPORAL_M)
  ld(C,R,TEMPORAL_D)
  invoke(Ldays_from_civil)
  mov E,A
  invoke(Ltemporal_time_ms)
  mov F,A
  mov A,E
  calendar_mul A,86400000
  plus(A,F)
  leave

// The instant of the start's wall time on another day.
// In: A = epoch day, R = start
// Out: A = milliseconds. A date or instant outside the limits throws.
// Preserves: P, K, J, S, R
Lspan_instant:
  calendar_const D,100000001
  mov B,A
  plus(B,D)
  shlq(D,1)
  cmp B,D
  hs Lthrow_temporal_range
  entry
  calendar_mul A,86400000
  keep(A,A)
  invoke(Ltemporal_time_ms)
  take(B,D)
  plus(A,B)
  ld(C,R,8)
  cmp C,TmZoned
  ne 2f
  ld(C,R,TEMPORAL_OFFSET)
  keep(C,C)
  invoke(Ltemporal_zone_wall)
  take(C,D)
  st(C,R,TEMPORAL_OFFSET)
  mov B,A
  literal 8640000000000000
  mov C,A
  mov A,B
  plus(B,C)
  shlq(C,1)
  cmp B,C
  hi Lthrow_temporal_range
  ne 2f
  ld(B,R,TEMPORAL_US)
  ld(C,R,TEMPORAL_NS)
  bits(B,C)
  jnz(B,Lthrow_temporal_range)
2:
  leave

// The instant after the date part of the span, or after A years, B months
// and C days.
// In: R = settings
// Out: A = milliseconds
// Preserves: P, K, J, S, R
Lspan_anchor:
  ld(A,R,SPAN_YEARS)
  ld(B,R,SPAN_MONTHS)
  ld(C,R,SPAN_WEEKS)
  calendar_mul C,7
  ld(D,R,SPAN_DAYS)
  plus(C,D)
Lspan_anchor_at:
  calendar_const D,8000000
  mov E,B
  plus(E,D)
  shlq(D,1)
  cmp E,D
  hi Lthrow_temporal_range
  entry
  ld(R,R,SPAN_START)
  keep(C,C)
  mov C,A
  mov A,B
  mov B,C
  invoke(Ltemporal_shift)
  take(B,C)
  plus(A,B)
  invoke(Lspan_instant)
  leave

// Store the count A of unit B and clear the smaller units and the time.
// In: R = settings
// Clobbers: B, C, D
Lspan_set:
  shlq(B,3)
  plus(B,R)
  plus(B,SPAN_YEARS)
  st(A,B,0)
  mov C,R
  plus(C,SPAN_NS)
  imm(D,0)
1:
  plus(B,8)
  st(D,B,0)
  cmp B,C
  ne 1b
  ret

// Find the interval of the smallest unit that holds the end. The date part
// of the span becomes the end of the interval.
// In: R = settings
// Out: A = interval end, F = interval start, E = whole steps before it
// Preserves: P, K, J, S, R
Lspan_window:
  entry
  ld(B,R,TEMPORAL_OPT_SMALL)
  mov C,B
  shlq(C,3)
  plus(C,R)
  ld(A,C,SPAN_YEARS)
  cmp B,2
  ne 1f
  mov E,A
  ld(A,R,SPAN_DAYS)
  calendar_div 7
  plus(A,E)
1:
  ld(E,R,TEMPORAL_OPT_STEP)
#ifdef __aarch64__
  sdiv A,A,E
#else
  cqo
  idiv E
#endif
  keep(A,A)
  product A,E
  invoke(Lspan_set)
  // The origin can be the later instant of an overlap.
  ld(A,R,SPAN_YEARS)
  ld(B,R,SPAN_MONTHS)
  bits(A,B)
  ld(B,R,SPAN_WEEKS)
  bits(A,B)
  ld(B,R,SPAN_DAYS)
  bits(A,B)
  cmp A,0
  ld(A,R,SPAN_ORIGIN)
  eq 2f
  invoke(Lspan_anchor)
2:
  st(A,SP,8)
  ld(B,R,TEMPORAL_OPT_SMALL)
  shlq(B,3)
  plus(B,R)
  ld(A,B,SPAN_YEARS)
  ld(C,R,TEMPORAL_OPT_STEP)
  ld(D,R,SPAN_SIGN)
  product C,D
  plus(A,C)
  st(A,B,SPAN_YEARS)
  invoke(Lspan_anchor)
  // A clamped month end can lie before the target. Then the target
  // belongs to the next interval.
  ld(B,R,SPAN_DEST)
  minus(B,A)
  cmp B,0
  ne 3f
  ld(B,R,SPAN_EXTRA)
3:
  ld(D,R,SPAN_SIGN)
  product B,D
  cmp B,0
  eq 4f
  negv 4f
  ld(B,SP,0)
  plus(B,D)
  st(B,SP,0)
  st(D,R,SPAN_SHIFTED)
  jump 2b
4:
  take(E,F)
  leave

// Round the span in R to the smallest unit and return the duration.
Lspan_round:
  ld(A,R,TEMPORAL_OPT_CLASS)
  ld(B,R,TEMPORAL_OPT_SMALL)
  ld(C,R,TEMPORAL_OPT_STEP)
  imm(D,9)
  cmp A,TmDate
  ne 1f
  imm(D,3)
1:
  cmp A,TmYearMonth
  ne 1f
  imm(D,1)
1:
  cmp B,D
  ne 1f
  cmp C,1
  eq Lspan_finish
1:
  ld(A,R,SPAN_START)
  ld(A,A,8)
  cmp B,3
  lo 1f
  cmp A,TmZoned
  ne Lspan_round_days
  cmp B,3
  hi Lspan_round_zoned
1:
  invoke(Lspan_window)
  keep(A,F)
  keep(E,E)
  ld(B,R,SPAN_DEST)
  ld(C,R,SPAN_EXTRA)
  ld(D,R,SPAN_SIGN)
  mov H,R
  invoke(Ltemporal_nudge)
  calendar_div 4
  take(E,F)
  take(B,C)
  cmp A,E
  ne 2f
  mov B,C
  ld(D,R,TEMPORAL_OPT_SMALL)
  shlq(D,3)
  plus(D,R)
  ld(E,R,TEMPORAL_OPT_STEP)
  product A,E
  st(A,D,SPAN_YEARS)
  ld(C,R,SPAN_SHIFTED)
  jz(C,Lspan_finish)
2:
  ld(E,R,TEMPORAL_OPT_SMALL)
  cmp E,2
  eq Lspan_finish
  imm(C,0)
  jump Lspan_bubble

// Days without a zone have 24 hours.
Lspan_round_days:
  ld(A,R,SPAN_NS)
  calendar_div 1000000000
  mov B,C
  ld(C,R,SPAN_DAYS)
  calendar_mul C,86400
  plus(A,C)
  keep(A,B)
  mov H,R
  invoke(Ltemporal_round_seconds)
  take(E,F)
  mov G,A
  minus(G,E)
  calendar_mul G,1000
  ld(D,R,SPAN_DEST)
  plus(G,D)
  mov H,B
  minus(H,F)
  ld(D,R,SPAN_EXTRA)
  plus(H,D)
  calendar_div 86400
  calendar_mul C,1000000000
  plus(C,B)
  ld(B,R,SPAN_DAYS)
  st(A,R,SPAN_DAYS)
  st(C,R,SPAN_NS)
  // Without any days or time the larger units are still checked.
  bits(E,F)
  cmp E,0
  eq 1f
  minus(A,B)
  ld(D,R,SPAN_SIGN)
  product A,D
  cmp A,0
  eq Lspan_finish
  negv Lspan_finish
1:
  mov B,G
  mov C,H
  jump 2f

// The time is rounded within the exact length of the next day.
Lspan_round_zoned:
  invoke(Lspan_anchor)
  keep(A,A)
  ld(A,R,SPAN_DAYS)
  ld(D,R,SPAN_SIGN)
  plus(A,D)
  st(A,R,SPAN_DAYS)
  invoke(Lspan_anchor)
  take(B,C)
  minus(B,A)
  calendar_mul B,1000000
  keep(A,B)
  ld(A,R,SPAN_NS)
  ld(B,R,TEMPORAL_OPT_NS)
  ld(G,R,TEMPORAL_OPT_MODE)
  invoke(Ltemporal_round_integer)
  st(A,R,SPAN_NS)
  take(E,F)
  plus(A,F)
  ld(D,R,SPAN_SIGN)
  mov C,A
  product C,D
  cmp C,0
  negv 1f
  keep(E,E)
  ld(B,R,TEMPORAL_OPT_NS)
  ld(G,R,TEMPORAL_OPT_MODE)
  invoke(Ltemporal_round_integer)
  st(A,R,SPAN_NS)
  mov C,A
  take(B,D)
  jump 2f
1:
  ld(A,R,SPAN_DAYS)
  minus(A,D)
  st(A,R,SPAN_DAYS)
  jump Lspan_finish
2:
  mov A,C
  calendar_div 1000000
  plus(B,A)
  imm(E,3)

// Carry a rounded span into the larger units that it completes.
// In: R = settings, B and C = rounded end in milliseconds and nanoseconds,
//   E = smallest unit
Lspan_bubble:
  keep(B,C)
  keep(E,E)
1:
  take(E,F)
  minus(E,1)
  ld(F,R,TEMPORAL_OPT_LARGE)
  cmp E,F
  negv 4f
  keep(E,E)
  cmp E,2
  ne 2f
  cmp F,2
  ne 1b
2:
  ld(A,R,SPAN_YEARS)
  ld(B,R,SPAN_MONTHS)
  imm(C,0)
  ld(D,R,SPAN_SIGN)
  cmp E,1
  eq 3f
  hi 2f
  plus(A,D)
  imm(B,0)
  jump 5f
2:
  ld(C,R,SPAN_WEEKS)
  plus(C,D)
  calendar_mul C,7
  jump 5f
3:
  plus(B,D)
5:
  invoke(Lspan_anchor_at)
  ld(B,SP,16)
  minus(B,A)
  cmp B,0
  ne 6f
  ld(B,SP,24)
6:
  ld(D,R,SPAN_SIGN)
  product B,D
  cmp B,0
  negv 3f
  ld(B,SP,0)
  mov C,B
  shlq(C,3)
  plus(C,R)
  ld(A,C,SPAN_YEARS)
  plus(A,D)
  invoke(Lspan_set)
  jump 1b
3:
  plus(SP,16)
4:
  plus(SP,16)

Lspan_finish:
  imm(C,TmDuration)
  invoke(Ltemporal_new)
  mov H,R
  mov R,C
  .irp field,0,8,16,24
    ld(A,H,SPAN_YEARS+\field)
    st(A,R,32+\field)
  .endr
  ld(A,H,SPAN_NS)
  jz(A,1f)
  calendar_div 1000
  st(C,R,104)
  calendar_div 1000
  st(C,R,96)
  calendar_div 1000
  st(C,R,88)
  calendar_div 60
  st(C,R,80)
  calendar_div 60
  st(C,R,72)
  st(A,R,64)
1:
  ld(C,H,TEMPORAL_OPT_METHOD)
  cmp C,TmSince
  eq Lduration_negate
  jump Lduration_validate

// Choose between E and E + D increments from the start F, the end A,
// the target B and its extra nanoseconds C. Return four times the choice.
Ltemporal_nudge:
  minus(A,F)
  product A,D
  cmp A,0
  eq Lthrow_temporal_range
  negv Lthrow_temporal_range
  minus(B,F)
  product B,D
  product C,D
  imm(F,0)
  cmp B,0
  ne 1f
  cmp C,0
  eq 4f
1:
  shlq(B,1)
  minus(B,A)
  cmp B,A
  ne 1f
  cmp C,0
  ne 1f
  imm(F,4)
  jump 4f
1:
  imm(F,1)
  cmp B,0
  ne 2f
  mov B,C
2:
  cmp B,0
  negv 4f
  eq 3f
  plus(F,1)
3:
  plus(F,1)
4:
  product F,D
  mov A,E
  shlq(A,2)
  plus(A,F)
  ld(G,H,TEMPORAL_OPT_MODE)
  imm(B,4)
  jump Ltemporal_round_integer

Ltemporal_balance_remainder:
  entry
  jump Ltemporal_round_span

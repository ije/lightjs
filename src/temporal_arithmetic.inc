// Carry the sub-day components from nanoseconds up to whole days.
.macro temporal_carry slot,base
  ld(B,R,\slot)
  plus(A,B)
  ld(B,H,\slot+8)
  plus(A,B)
  calendar_floor \base
  st(C,R,\slot)
.endm

.macro temporal_fraction
  ld(A,H,128)
  ld(B,R,TEMPORAL_NS)
  plus(A,B)
  calendar_floor 1000
  st(C,R,TEMPORAL_NS)
  ld(B,R,TEMPORAL_US)
  plus(A,B)
  calendar_floor 1000
  st(C,R,TEMPORAL_US)
  ld(B,H,120)
  calendar_mul B,1000
  plus(A,B)
.endm

Ltemporal_add:
  cmp F,0
  eq Lthrow_temporal_type
  keep(D,F)
  keep(B,R)
  ld(A,D,-16)
  imm(C,TmDuration)
  invoke(Ltemporal_from)
  take(B,R)
  take(D,F)
  untag A
  mov H,A
  cmp B,TmSubtract
  ne 2f
  mov B,A
  imm(C,13)
1:
  ld(A,B,32)
  imm(E,0)
  minus(E,A)
  st(E,B,32)
  plus(B,8)
  minus(C,1)
  cmp C,0
  ne 1b
2:
  ld(C,R,8)
  cmp C,TmDuration
  eq Lduration_add
  imm(E,0)
  cmp C,TmTime
  eq 3f
  cmp C,TmInstantCtor
  eq 3f
  cmp F,2
  lo 3f
  keep(H,C)
  ld(A,D,-32)
  invoke(Ltemporal_overflow)
  mov E,A
  take(H,C)
3:
Ltemporal_add_fields:
  cmp C,TmYearMonth
  ne 1f
  keep(H,E)
  mov A,R
  invoke(Ltemporal_month_start)
  mov R,A
  take(H,E)
  imm(C,TmYearMonth)
  st(C,R,8)
  mov B,H
  plus(B,48)
  imm(D,8)
2:
  ld(F,B,0)
  cmp F,0
  ne Lthrow_temporal_range
  plus(B,8)
  minus(D,1)
  cmp D,0
  ne 2b
1:
  keep(H,E)
  mov A,R
  invoke(Ltemporal_clone)
  mov R,C
  ld(B,R,8)
  cmp B,TmZoned
  eq Ltemporal_add_zoned
  cmp B,TmInstantCtor
  ne 4f
  ld(H,SP,0)
  ld(A,H,32)
  ld(C,H,40)
  bits(A,C)
  ld(C,H,48)
  bits(A,C)
  ld(C,H,56)
  bits(A,C)
  cmp A,0
  ne Lthrow_temporal_range
  jump Ltemporal_add_elapsed
4:
  ld(H,SP,0)
  ld(A,H,64)
  .irp field,72,80,120,128
    ld(B,H,\field)
    bits(A,B)
  .endr
  jz(A,4f)
  temporal_fraction
  ld(B,R,TEMPORAL_MS)
  plus(A,B)
  calendar_floor 1000
  st(C,R,TEMPORAL_MS)
  temporal_carry TEMPORAL_SEC,60
  temporal_carry TEMPORAL_MIN,60
  temporal_carry TEMPORAL_H,24
4:
  take(H,E)
  ld(G,R,8)
  cmp G,TmTime
  eq Ltemporal_result
  cmp G,TmDate
  eq 5f
  cmp G,TmYearMonth
  ne 7f
5:
  mov B,R
  plus(B,TEMPORAL_H)
  imm(C,6)
  imm(D,0)
  imm(F,0)
5:
  ld(T,B,0)
  bits(F,T)
  st(D,B,0)
  plus(B,8)
  minus(C,1)
  cmp C,0
  ne 5b
  cmp F,0
  eq 7f
  cmp A,0
  negv 6f
  jump 7f
6:
  plus(A,1)
7:
  invoke(Ltemporal_add_calendar)
  ld(B,R,8)
  cmp B,TmYearMonth
  ne 9f
  ld(D,R,TEMPORAL_CAL)
  untag D
  addr(C,Liso_calendar)
  cmp D,C
  eq 8f
  invoke(Lcalendar_month_start)
  jump Ltemporal_result
8:
  imm(C,1)
  st(C,R,TEMPORAL_D)
9:
  cmp B,TmInstantCtor
  hs Ltemporal_update_epoch
  invoke(Ltemporal_check_date)
  jump Ltemporal_result

// Add calendar days in wall time, then exact time on the instant timeline.
Ltemporal_add_zoned:
  ld(H,SP,0)
  ld(A,H,32)
  ld(B,H,40)
  bits(A,B)
  ld(B,H,48)
  bits(A,B)
  ld(B,H,56)
  bits(A,B)
  cmp A,0
  eq Ltemporal_add_elapsed
  ld(E,SP,8)
  imm(A,0)
  invoke(Ltemporal_add_calendar)
  invoke(Ltemporal_millis)
  invoke(Ltemporal_zone_wall)
  st(A,R,136)
Ltemporal_add_elapsed:
  take(H,E)
  temporal_fraction
  ld(B,H,64)
  calendar_mul B,60
  ld(C,H,72)
  plus(B,C)
  calendar_mul B,60
  ld(C,H,80)
  plus(B,C)
  calendar_mul B,1000
  plus(A,B)
  ld(B,R,136)
  plus(A,B)
  invoke(Linstant_write_ms)
  ld(B,R,8)
  cmp B,TmZoned
  eq Ltemporal_zoned
  jump Ltemporal_result

Ltemporal_add_calendar:
  entry
  ld(B,H,56)
  plus(A,B)
  ld(B,H,48)
  calendar_mul B,7
  plus(A,B)
  keep(A,E)
  ld(A,H,40)
  ld(B,H,32)
  invoke(Ltemporal_shift)
  take(F,E)
  cmp B,0
  eq 1f
  cmp E,0
  ne Lthrow_temporal_range
1:
  plus(A,F)
  calendar_const D,100000001
  mov B,A
  plus(B,D)
  shlq(D,1)
  cmp B,D
  hi Lthrow_temporal_range
  invoke(Lcivil_from_days)
  st(A,R,TEMPORAL_Y)
  st(B,R,TEMPORAL_M)
  st(C,R,TEMPORAL_D)
  leave

// Add years and months to a date.
// In: A = months, B = years, R = date
// Out: A = epoch day, B = nonzero if the day or month code was clamped
// Preserves: P, K, J, S, R
Ltemporal_shift:
  ld(C,R,TEMPORAL_CAL)
  untag C
  addr(D,Liso_calendar)
  cmp C,D
  ne Lcalendar_shift
  entry
  ld(C,R,TEMPORAL_Y)
  plus(B,C)
  calendar_mul B,12
  plus(A,B)
  ld(C,R,TEMPORAL_M)
  plus(A,C)
  minus(A,1)
  calendar_floor 12
  mov B,C
  plus(B,1)
  keep(A,B)
  invoke(Ldays_in_month)
  mov D,A
  take(A,B)
  imm(E,0)
  ld(C,R,TEMPORAL_D)
  cmp C,D
  ls 1f
  mov C,D
  imm(E,1)
1:
  keep(E,E)
  invoke(Ldays_from_civil)
  take(B,C)
  leave

Ltemporal_update_epoch:
  invoke(Ltemporal_millis)
  invoke(Ltemporal_zone_wall)
  invoke(Linstant_write_ms)
  jump Ltemporal_zoned

#include "temporal_balance.inc"
#include "temporal_difference.inc"

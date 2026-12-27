// What Temporal and strings use in a library without Intl and calendars.

Lintl_values_timeZone:
#include "zone_list.inc"
  .byte 0
.p2align 2
#include "alias.inc"

// Compare two strings by their code units after canonical composition.
// In: A and B values, an open entry frame.
// Out: leaves the frame with A = -1, 0 or 1.
Lintl_compare:
  keep(B,R)
  invoke(Lflatten)
  imm(B,1)
  invoke(Lnormalize_string)
  take(B,R)
  keep(A,R)
  mov A,B
  invoke(Lflatten)
  imm(B,1)
  invoke(Lnormalize_string)
  // The sign is that of B minus A.
  take(B,R)
  invoke(Lstring_compare)
  mov B,A
  cmp B,0
  imm(A,0)
  eq 1f
  imm(A,1)
  negv 2f
  jump 1f
2:
  imm(A,-1)
1:
  invoke(Ldate_number)
  leave

// ISO 8601 is the only calendar, so no value has another one.
Ltemporal_find_calendar:
Lcalendar_era_year:
Lcalendar_fields:
Lcalendar_month_day:
Lcalendar_reference_day:
Lcalendar_month_start:
Lcalendar_shift:
Lcalendar_until:
Ltemporal_cal_get:
Ltemporal_calendar_bag:
  jump Lthrow_temporal_range

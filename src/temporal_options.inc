  js_text Ltemporal_largest,"largestUnit"
  js_text Ltemporal_smallest,"smallestUnit"
  js_text Ltemporal_increment,"roundingIncrement"
  js_text Ltemporal_mode,"roundingMode"
Ltemporal_units: .asciz "year","month","week","day","hour","minute","second"
  .asciz "millisecond","microsecond","nanosecond","auto",""
Ltemporal_modes: .asciz "trunc","expand","ceil","floor","halfTrunc","halfExpand"
  .asciz "halfCeil","halfFloor","halfEven",""
.p2align 3
Ltemporal_unit_ns:
  .quad 0,0,604800000000000,86400000000000,3600000000000
  .quad 60000000000,1000000000,1000000,1000,1
Ltemporal_bases:
  .quad 0,0,0,1,24,60,60,1000,1000,1000
.p2align 2

Ltemporal_option:
  imm(C,Tag)
  cmp A,C
  eq 1f
  mov C,A
  mov A,B
  mov B,C
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  jump Lbinary
1:
  ret

// Match a string option against a NUL-terminated list of choices.
Ltemporal_unit:
  addr(B,Ltemporal_units)
Ltemporal_choice:
  entry
  mov R,B
  imm(B,2)
  invoke(Lto_primitive)
  invoke(Lis_symbol)
  eq Lthrow_temporal_type
  invoke(Lto_text)
  imm(D,0)
1:
  byte(c,R,0)
  cmp C,0
  eq Lthrow_temporal_range
  mov E,A
2:
  byte(c,R,0)
  byte(b,E,0)
  cmp C,0
  eq 4f
  cmp C,B
  ne 3f
  plus(E,1)
  plus(R,1)
  jump 2b
3:
  byte(c,R,0)
  cmp C,0
  eq 5f
  plus(R,1)
  jump 3b
4:
  cmp B,0
  eq 6f
  cmp B,115
  ne 5f
  // Units have a plural form, "auto" does not.
  byte(b,E,-1)
  cmp B,111
  eq 5f
  addr(C,Ltemporal_units)
  cmp R,C
  lo 5f
  addr(C,Ltemporal_modes)
  cmp R,C
  hs 5f
  byte(b,E,1)
  cmp B,0
  eq 6f
5:
  plus(R,1)
  plus(D,1)
  jump 1b
6:
  mov A,D
  leave

#define TEMPORAL_OPT_INPUT 0
#define TEMPORAL_OPT_CLASS 8
#define TEMPORAL_OPT_METHOD 16
#define TEMPORAL_OPT_SMALL 24
#define TEMPORAL_OPT_LARGE 32
#define TEMPORAL_OPT_STEP 40
#define TEMPORAL_OPT_MODE 48
#define TEMPORAL_OPT_NS 56
#define TEMPORAL_OPT_RELATIVE 64
#define TEMPORAL_OPT_DURATION 72

// A span follows the options in the settings record. The date part is
// counted from the start, and the time part is the exact time after it.
#define SPAN_START 80
#define SPAN_YEARS 88
#define SPAN_MONTHS 96
#define SPAN_WEEKS 104
#define SPAN_DAYS 112
#define SPAN_NS 120
#define SPAN_SIGN 128
#define SPAN_ORIGIN 136   // the start in milliseconds
#define SPAN_DEST 144     // the end in milliseconds
#define SPAN_EXTRA 152    // the end's nanoseconds in its millisecond minus the start's
#define SPAN_SHIFTED 160  // the end was past the first interval
#define SPAN_SIZE 168

Ltemporal_settings:
  entry
  keep(A,B)
  keep(C,C)
  imm(B,SPAN_SIZE)
  allocate_object KIND_UNKNOWN
  st(R,C,TEMPORAL_OPT_DURATION)
  imm(D,0)
  st(D,C,TEMPORAL_OPT_RELATIVE)
  mov R,C
  take(C,D)
  take(A,B)
  st(A,R,TEMPORAL_OPT_INPUT)
  st(C,R,TEMPORAL_OPT_CLASS)
  st(B,R,TEMPORAL_OPT_METHOD)
  imm(E,10)
  st(E,R,TEMPORAL_OPT_LARGE)
  imm(D,1)
  st(D,R,TEMPORAL_OPT_STEP)
  imm(D,0)
  st(D,R,TEMPORAL_OPT_MODE)
  st(D,R,TEMPORAL_OPT_NS)
  cmp B,TmRound
  ne 1f
  imm(D,5)
  st(D,R,TEMPORAL_OPT_MODE)
  imm(D,StrTag)
  cmp A,D
  lo 1f
  imm(D,ArrTag)
  cmp A,D
  hs 1f
  st(E,R,TEMPORAL_OPT_SMALL)
  invoke(Ltemporal_unit)
  jump Ltemporal_set_small
1:
  imm(E,9)
  cmp C,TmDate
  ne 1f
  imm(E,3)
1:
  cmp C,TmYearMonth
  ne 1f
  imm(E,1)
1:
  cmp B,TmRound
  ne 1f
  imm(E,10)
1:
  st(E,R,TEMPORAL_OPT_SMALL)
  imm(D,Tag)
  cmp A,D
  eq Ltemporal_settings_ready
  imm(D,ArrTag)
  cmp A,D
  hs 1f
  invoke(Lcallable)
  ne Lthrow_temporal_type
1:
  cmp B,TmRound
  ne 1f
  cmp C,TmDuration
  ne 2f
1:
  addr(B,Ltemporal_largest)
  invoke(Ltemporal_option)
  imm(B,Tag)
  cmp A,B
  eq 2f
  invoke(Ltemporal_unit)
  cmp A,10
  ne 3f
  imm(A,11)
3:
  st(A,R,TEMPORAL_OPT_LARGE)
2:
  ld(A,R,TEMPORAL_OPT_CLASS)
  cmp A,TmDuration
  ne 2f
  ld(A,R,TEMPORAL_OPT_INPUT)
  invoke(Ltemporal_relative)
  st(A,R,TEMPORAL_OPT_RELATIVE)
2:
  ld(A,R,TEMPORAL_OPT_INPUT)
  addr(B,Ltemporal_increment)
  invoke(Ltemporal_option)
  imm(B,Tag)
  cmp A,B
  eq 3f
  invoke(Larray_integer)
  minus(A,1)
  calendar_const B,1000000000
  cmp A,B
  hs Lthrow_temporal_range
  plus(A,1)
  st(A,R,TEMPORAL_OPT_STEP)
3:
  ld(A,R,TEMPORAL_OPT_INPUT)
  addr(B,Ltemporal_mode)
  invoke(Ltemporal_option)
  imm(B,Tag)
  cmp A,B
  eq 4f
  addr(B,Ltemporal_modes)
  invoke(Ltemporal_choice)
  st(A,R,TEMPORAL_OPT_MODE)
4:
  ld(A,R,TEMPORAL_OPT_INPUT)
  addr(B,Ltemporal_smallest)
  invoke(Ltemporal_option)
  imm(B,Tag)
  cmp A,B
  eq Ltemporal_settings_ready
  invoke(Ltemporal_unit)
Ltemporal_set_small:
  cmp A,10
  eq Lthrow_temporal_range
  st(A,R,TEMPORAL_OPT_SMALL)
Ltemporal_settings_ready:
  ld(C,R,TEMPORAL_OPT_CLASS)
  ld(E,R,TEMPORAL_OPT_SMALL)
  ld(F,R,TEMPORAL_OPT_LARGE)
  ld(B,R,TEMPORAL_OPT_METHOD)
  cmp E,10
  ne 1f
  cmp C,TmDuration
  ne Lthrow_temporal_range
  cmp F,10
  eq Lthrow_temporal_range
  imm(E,9)
  st(E,R,TEMPORAL_OPT_SMALL)
1:
  cmp F,10
  lo 4f
  cmp C,TmDuration
  ne 2f
  imm(F,0)
  ld(D,R,TEMPORAL_OPT_DURATION)
1:
  ld(G,D,32)
  cmp G,0
  ne 5f
  plus(F,1)
  plus(D,8)
  cmp F,9
  lo 1b
  jump 5f
2:
  imm(F,3)
  cmp C,TmTime
  eq 2f
  cmp C,TmZoned
  ne 1f
2:
  imm(F,4)
1:
  cmp C,TmInstantCtor
  ne 1f
  imm(F,6)
1:
  cmp C,TmYearMonth
  ne 1f
  imm(F,0)
1:
5:
  cmp F,E
  ls 3f
  mov F,E
3:
  st(F,R,TEMPORAL_OPT_LARGE)
4:
  cmp F,E
  hi Lthrow_temporal_range
  eq 4f
  cmp C,TmDuration
  ne 4f
  cmp E,3
  hi 4f
  ld(D,R,TEMPORAL_OPT_STEP)
  cmp D,1
  ne Lthrow_temporal_range
4:
  cmp C,TmYearMonth
  ne 4f
  cmp E,1
  hi Lthrow_temporal_range
4:
  cmp C,TmDate
  ne 4f
  cmp E,3
  hi Lthrow_temporal_range
4:
  cmp C,TmTime
  eq 5f
  cmp C,TmInstantCtor
  ne 6f
5:
  cmp F,4
  lo Lthrow_temporal_range
6:
  cmp B,TmRound
  ne 6f
  cmp C,TmDuration
  eq 6f
  cmp E,3
  lo Lthrow_temporal_range
6:
  mov B,E
  shlq(B,3)
  addr(A,Ltemporal_unit_ns)
  plus(A,B)
  ld(A,A,0)
  ld(D,R,TEMPORAL_OPT_STEP)
  product A,D
  st(A,R,TEMPORAL_OPT_NS)
  cmp E,3
  lo 9f
  hi 7f
  ld(B,R,TEMPORAL_OPT_METHOD)
  cmp B,TmRound
  ne 9f
  cmp C,TmDuration
  eq 9f
  cmp D,1
  ne Lthrow_temporal_range
  jump 9f
7:
  cmp C,TmInstantCtor
  ne 8f
  ld(C,R,TEMPORAL_OPT_METHOD)
  cmp C,TmRound
  ne 8f
  mov D,A
  literal 86400000000000
  cmp D,0
  eq Lthrow_temporal_range
  cmp D,A
  hi Lthrow_temporal_range
  jump 7f
8:
  addr(A,Ltemporal_bases)
  plus(A,B)
  ld(A,A,0)
  cmp D,A
  hs Lthrow_temporal_range
7:
#ifdef __aarch64__
  udiv T,A,D
  msub C,T,D,A
#else
  xor C,C
  div D
#endif
  cmp C,0
  ne Lthrow_temporal_range
9:
  mov A,R
  leave

// Round signed A to a multiple of positive B. G selects the tie rule.
Ltemporal_round_integer:
  imm(E,1)
  cmp A,0
  negv 1f
  jump 2f
1:
  imm(E,-1)
  imm(C,0)
  minus(C,A)
  mov A,C
2:
#ifdef __aarch64__
  udiv T,A,B
  msub C,T,B,A
  mov A,T
#else
  xor C,C
  div B
#endif
  cmp C,0
  eq 6f
  cmp G,4
  lo 3f
  mov D,B
  minus(D,C)
  cmp C,D
  lo 6f
  hi 5f
  cmp G,8
  ne 2f
  mov C,A
  mask(C,1)
  cmp C,0
  eq 6f
  jump 5f
2:
  minus(G,4)
3:
  cmp G,0
  eq 6f
  cmp G,1
  eq 5f
  cmp G,2
  ne 4f
  cmp E,1
  ne 6f
  jump 5f
4:
  cmp E,1
  eq 6f
5:
  plus(A,1)
6:
  product A,B
  product A,E
  ret

Ltemporal_round:
  cmp F,0
  eq Lthrow_temporal_type
  ld(A,D,-16)
  imm(E,Tag)
  cmp A,E
  eq Lthrow_temporal_type
  invoke(Ltemporal_settings)
Ltemporal_round_time:
  ld(B,R,8)
  cmp B,TmDuration
  ne 1f
  ld(E,A,TEMPORAL_OPT_RELATIVE)
  cmp E,0
  eq 2f
  keep(E,A)
  mov A,E
  invoke(Lduration_elapsed)
  take(R,H)
  mov A,E
  imm(B,TmUntil)
  jump Ltemporal_diff_resolved
2:
  ld(B,A,TEMPORAL_OPT_LARGE)
  cmp B,3
  lo Lthrow_temporal_range
  keep(A,A)
  imm(A,0)
  invoke(Lduration_elapsed)
  mov B,G
  take(H,C)
  jump Ltemporal_round_span
1:
  keep(A,A)
  mov A,R
  ld(C,R,8)
  invoke(Ltemporal_clone)
  mov R,C
  ld(B,R,8)
  cmp B,TmZoned
  ne 2f
  ld(H,SP,0)
  ld(B,H,TEMPORAL_OPT_NS)
  literal 86400000000000
  cmp A,B
  eq Ltemporal_round_day
2:
  invoke(Ltemporal_difference_ms)
  ld(B,R,8)
  cmp B,TmZoned
  ne 1f
  ld(B,R,TEMPORAL_OFFSET)
  plus(A,B)
1:
  calendar_floor 86400000
  mov F,A
  mov A,C
  calendar_mul A,1000000
  ld(B,R,TEMPORAL_US)
  calendar_mul B,1000
  plus(A,B)
  ld(B,R,TEMPORAL_NS)
  plus(A,B)
  take(H,B)
  ld(B,H,TEMPORAL_OPT_NS)
  ld(G,H,TEMPORAL_OPT_MODE)
  cmp B,0
  eq Lthrow_temporal_range
  // Halves round to an even count since the epoch for an instant and since
  // the start of the next larger unit for a time.
  ld(D,R,8)
  cmp D,TmInstantCtor
  ne 3f
  imm(C,0)
  mov D,F
  mask(D,1)
  cmp D,0
  eq 5f
  addr(D,Ltemporal_unit_ns)
  ld(D,D,24)
  minus(C,D)
  jump 5f
3:
  addr(D,Ltemporal_unit_ns)
  plus(D,72)
4:
  ld(C,D,0)
  minus(D,8)
  cmp C,B
  ls 4b
  keep(A,B)
  mov B,C
  mov D,G
  keep(D,D)
  imm(G,0)
  invoke(Ltemporal_round_integer)
  mov C,A
  take(G,D)
  take(A,B)
5:
  keep(C,C)
  minus(A,C)
  invoke(Ltemporal_round_integer)
  take(C,D)
  plus(A,C)
  calendar_div 1000
  st(C,R,TEMPORAL_NS)
  calendar_div 1000
  st(C,R,TEMPORAL_US)
  calendar_mul F,86400000
  plus(A,F)
  ld(B,R,8)
  cmp B,TmInstantCtor
  lo 2f
  cmp B,TmZoned
  ne 1f
  ld(B,R,TEMPORAL_OFFSET)
  minus(A,B)
  keep(A,B)
  invoke(Ltemporal_zone_offset)
  take(C,B)
  cmp A,B
  mov A,C
  eq 3f
  plus(A,B)
  invoke(Ltemporal_zone_wall)
  jump 1f
3:
  // The rounded local date has the limits of a PlainDate.
  plus(B,A)
  literal -8640000000000000
  cmp B,A
  mov A,C
  negv Lthrow_temporal_range
1:
  invoke(Linstant_write_ms)
  jump Ltemporal_zoned
2:
  invoke(Ltemporal_split)
  ld(B,R,8)
  cmp B,TmTime
  eq Ltemporal_result
  invoke(Ltemporal_check_date)
  jump Ltemporal_result

// Round seconds and nanoseconds separately so the full Temporal
// range never has to fit in a signed 64-bit nanosecond count.
Ltemporal_round_span:
  invoke(Ltemporal_round_seconds)
  ld(H,H,TEMPORAL_OPT_LARGE)
  cmp H,2
  lo Lthrow_temporal_range
  shlq(H,3)
  jump Lduration_balance

// Round A seconds and B nanoseconds to the smallest unit in H.
Ltemporal_round_seconds:
  entry
  ld(E,H,TEMPORAL_OPT_SMALL)
  ld(G,H,TEMPORAL_OPT_MODE)
  cmp E,6
  hi 6f
  mov F,A
  shlq(F,2)
  imm(C,1)
  cmp B,0
  eq 4f
  negv 1f
  jump 2f
1:
  imm(C,-1)
  imm(D,0)
  minus(D,B)
  mov B,D
2:
  // Quarter seconds distinguish both sides of an exact half.
  plus(F,C)
  calendar_const D,500000000
  cmp B,D
  lo 4f
  plus(F,C)
  cmp B,D
  eq 4f
  plus(F,C)
4:
  shlq(E,3)
  addr(A,Ltemporal_unit_ns)
  plus(A,E)
  ld(A,A,0)
  calendar_div 1000000000
  ld(B,H,TEMPORAL_OPT_STEP)
  product B,A
  shlq(B,2)
  mov A,F
  cmp B,0
  eq Lthrow_temporal_range
  invoke(Ltemporal_round_integer)
  calendar_div 4
  imm(B,0)
  jump 9f
6:
  ld(D,H,TEMPORAL_OPT_NS)
  cmp D,1
  eq 9f
  cmp D,0
  eq Lthrow_temporal_range
  // Include one or two seconds for the sign and the half-even tie parity.
  imm(E,0)
  cmp A,0
  eq 7f
  imm(E,2)
  mov F,A
  mask(F,1)
  minus(E,F)
  cmp A,0
  negv 6f
  jump 7f
6:
  imm(F,0)
  minus(F,E)
  mov E,F
7:
  minus(A,E)
  mov F,A
  calendar_mul E,1000000000
  mov A,B
  plus(A,E)
  mov B,D
  invoke(Ltemporal_round_integer)
  calendar_div 1000000000
  plus(A,F)
  mov B,C
9:
  leave

  js_text Ltemporal_calendar_name,"calendarName"
  js_text Ltemporal_fraction_digits,"fractionalSecondDigits"
  js_text Ltemporal_offset_name,"offset"
  js_text Ltemporal_zone_name,"timeZoneName"
Ltemporal_display: .asciz "auto","never","critical","always",""
Ltemporal_offset_display: .asciz "auto","never",""
Ltemporal_auto: .asciz "auto",""
.p2align 3
Ltemporal_default_format: .quad 0,0,0,-1,0,0,0,1,0,0

#define FMT_DIGITS 24
#define FMT_CAL 32
#define FMT_OFFSET 40
#define FMT_ZONE 64
#define FMT_ZONE_ID 72

Ltemporal_format_settings:
  entry
  keep(A,R)
  imm(B,80)
  allocate_object KIND_UNKNOWN
  take(A,B)
  mov R,C
  ld(B,B,8)
  st(A,R,TEMPORAL_OPT_INPUT)
  st(B,R,TEMPORAL_OPT_CLASS)
  imm(D,0)
  st(D,R,FMT_CAL)
  st(D,R,FMT_OFFSET)
  st(D,R,FMT_ZONE)
  st(D,R,FMT_ZONE_ID)
  st(D,R,TEMPORAL_OPT_MODE)
  minus(D,1)
  st(D,R,FMT_DIGITS)
  imm(D,1)
  st(D,R,TEMPORAL_OPT_NS)
  cmp B,TmInstantCtor
  eq 2f
  cmp B,TmDuration
  eq 2f
  cmp B,TmTime
  eq 2f
  addr(B,Ltemporal_calendar_name)
  invoke(Ltemporal_option)
  imm(B,Tag)
  cmp A,B
  eq 1f
  addr(B,Ltemporal_display)
  invoke(Ltemporal_choice)
  st(A,R,FMT_CAL)
1:
  ld(B,R,TEMPORAL_OPT_CLASS)
  cmp B,TmDateTime
  eq 2f
  cmp B,TmZoned
  ne 9f
2:
  ld(A,R,TEMPORAL_OPT_INPUT)
  addr(B,Ltemporal_fraction_digits)
  invoke(Ltemporal_option)
  imm(B,Tag)
  cmp A,B
  eq 4f
  lo 2f
  addr(B,Ltemporal_auto)
  invoke(Ltemporal_choice)
  jump 4f
2:
  imm(B,0x4024000000000000)
  cmp A,B
  lo 3f
  shlq(A,1)
  cmp A,0
  ne Lthrow_temporal_range
3:
  invoke(Larray_integer)
  st(A,R,FMT_DIGITS)
  imm(B,9)
  minus(B,A)
  imm(A,1)
3:
  cmp B,0
  eq 3f
  calendar_mul A,10
  minus(B,1)
  jump 3b
3:
  st(A,R,TEMPORAL_OPT_NS)
4:
  ld(B,R,TEMPORAL_OPT_CLASS)
  cmp B,TmZoned
  ne 5f
  ld(A,R,TEMPORAL_OPT_INPUT)
  addr(B,Ltemporal_offset_name)
  invoke(Ltemporal_option)
  imm(B,Tag)
  cmp A,B
  eq 5f
  addr(B,Ltemporal_offset_display)
  invoke(Ltemporal_choice)
  st(A,R,FMT_OFFSET)
5:
  ld(A,R,TEMPORAL_OPT_INPUT)
  addr(B,Ltemporal_mode)
  invoke(Ltemporal_option)
  imm(B,Tag)
  cmp A,B
  eq 6f
  addr(B,Ltemporal_modes)
  invoke(Ltemporal_choice)
  st(A,R,TEMPORAL_OPT_MODE)
6:
  ld(A,R,TEMPORAL_OPT_INPUT)
  addr(B,Ltemporal_smallest)
  invoke(Ltemporal_option)
  imm(B,Tag)
  cmp A,B
  eq 8f
  invoke(Ltemporal_unit)
  cmp A,5
  lo 6f
  cmp A,9
  ls 7f
6:
  imm(A,0)
  st(A,R,TEMPORAL_OPT_NS)
  jump 8f
7:
  mov C,A
  shlq(C,3)
  addr(B,Ltemporal_unit_ns)
  plus(B,C)
  ld(B,B,0)
  st(B,R,TEMPORAL_OPT_NS)
  cmp A,5
  ne 6f
  ld(B,R,TEMPORAL_OPT_CLASS)
  cmp B,TmDuration
  eq Lthrow_temporal_range
  imm(A,-2)
  jump 7f
6:
  minus(A,6)
  calendar_mul A,3
7:
  st(A,R,FMT_DIGITS)
8:
  ld(C,R,TEMPORAL_OPT_CLASS)
  cmp C,TmInstantCtor
  ne 8f
  ld(A,R,TEMPORAL_OPT_INPUT)
  addr(B,Lzone_prop)
  invoke(Ltemporal_option)
  imm(B,Tag)
  cmp A,B
  eq 9f
  st(A,R,FMT_ZONE_ID)
  jump 9f
8:
  cmp C,TmZoned
  ne 9f
  ld(A,R,TEMPORAL_OPT_INPUT)
  addr(B,Ltemporal_zone_name)
  invoke(Ltemporal_option)
  imm(B,Tag)
  cmp A,B
  eq 9f
  addr(B,Ltemporal_display)
  invoke(Ltemporal_choice)
  cmp A,3
  eq Lthrow_temporal_range
  st(A,R,FMT_ZONE)
9:
  ld(A,R,TEMPORAL_OPT_NS)
  cmp A,0
  eq Lthrow_temporal_range
  mov A,R
  leave

Ltemporal_format_round:
  entry
  ld(B,R,8)
  cmp B,TmDuration
  eq 1f
  cmp B,TmZoned
  ne Ltemporal_round_time
  // Round the instant, not the wall time.
  keep(A,A)
  mov A,R
  imm(C,TmInstantCtor)
  invoke(Ltemporal_clone)
  mov R,C
  take(A,B)
  invoke(Ltemporal_format_round)
  mov C,A
  untag C
  imm(B,TmZoned)
  st(B,C,8)
  leave
1:
  // Formatting carries time into the largest existing unit, at most days.
  imm(C,0)
  mov D,R
1:
  ld(B,D,32)
  cmp B,0
  ne 2f
  plus(D,8)
  plus(C,1)
  cmp C,6
  lo 1b
2:
  cmp C,3
  hs 3f
  imm(C,3)
3:
  st(C,A,TEMPORAL_OPT_LARGE)
  ld(B,A,FMT_DIGITS)
  keep(A,B)
  imm(B,9)
  st(B,A,TEMPORAL_OPT_SMALL)
  mov H,R
  invoke(Lduration_seconds)
  ld(H,SP,0)
  mov B,G
  invoke(Ltemporal_balance_remainder)
  take(H,B)
  st(B,H,FMT_DIGITS)
  mov C,A
  untag C
  ld(B,R,32)
  st(B,C,32)
  ld(B,R,40)
  st(B,C,40)
  ld(B,R,48)
  st(B,C,48)
  mov R,C
  jump Lduration_validate

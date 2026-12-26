// Constructors and validation.

// Allocate a Temporal instance and initialize its internal slots.
Ltemporal_new:
  entry
  mov R,C
  imm(C,Tag)
  plus(C,R)
  string_key Lproto_key
  invoke(Llookup)
  keep(A,R)
  imm(B,160)
  invoke(Lallocate_object)
  take(B,R)
  st(B,C,PROTO)
  st(R,C,8)
  imm(B,0)
  .irp field,32,40,48,56,64,72,80,88,96,104,112,120,128,136,144,152
    st(B,C,\field)
  .endr
  cmp R,TmDuration
  eq 2f
  addr(B,Liso_calendar)
  imm(D,StrTag)
  bits(B,D)
  st(B,C,TEMPORAL_CAL)
2:
  leave

Ltemporal_ctor:
  entry
  mov F,A
  mov A,C
  mask(A,127)
  cmp A,0
  ne Lthrow_temporal_type
  cmp C,TmNow
  hs Lthrow_temporal_type
  keep(D,F)
  invoke(Ltemporal_new)
  take(D,F)
  mov R,C
  ld(B,R,8)
  cmp B,TmInstantCtor
  hs Ltemporal_epoch_ctor
  imm(E,0)
  cmp B,TmTime
  ne 1f
  imm(E,3)
1:
  cmp B,TmMonthDay
  ne 2f
  imm(E,1)
  imm(A,1972)
  st(A,R,TEMPORAL_Y)
2:
  cmp B,TmYearMonth
  ne 3f
  imm(A,1)
  st(A,R,TEMPORAL_D)
3:
  cmp F,0
  eq 8f
  ld(B,R,8)
  cmp B,TmDuration
  eq 4f
  cmp B,TmDateTime
  eq 5f
  cmp B,TmTime
  eq 5f
  cmp E,3
  hs 6f
  cmp B,TmYearMonth
  ne 7f
  cmp E,2
  eq 6f
  jump 7f
5:
  cmp E,9
  lo 7f
  cmp B,TmTime
  eq 8f
  jump 6f
4:
  cmp E,10
  hs 8f
7:
  minus(D,16)
  ld(A,D,0)
  imm(C,Tag)
  cmp A,C
  ne 4f
  cmp B,TmDuration
  eq 5f
  cmp E,3
  hs 5f
4:
  keep(E,B)
  keep(D,F)
  invoke(Ltemporal_int)
  take(D,F)
  take(E,B)
  mov C,E
  shlq(C,3)
  plus(C,R)
  st(A,C,32)
5:
  plus(E,1)
  minus(F,1)
  jump 3b
6:
  ld(A,D,-16)
  imm(C,Tag)
  cmp A,C
  eq 6f
  keep(D,F)
  invoke(Ltemporal_calendar)
  take(D,F)
  st(A,R,TEMPORAL_CAL)
6:
  cmp F,2
  lo 8f
  ld(B,R,8)
  cmp B,TmYearMonth
  eq 6f
  cmp B,TmMonthDay
  ne 8f
6:
  ld(A,D,-32)
  imm(C,Tag)
  cmp A,C
  eq 8f
  invoke(Ltemporal_int)
  ld(B,R,8)
  cmp B,TmYearMonth
  ne 7f
  st(A,R,TEMPORAL_D)
  jump 8f
7:
  st(A,R,TEMPORAL_Y)
8:
  ld(B,R,8)
  cmp B,TmDuration
  eq Lduration_validate
  cmp B,TmTime
  eq Ltemporal_check_time
  invoke(Ltemporal_check_date)
Ltemporal_check_time:
  invoke(Ltemporal_validate_time)
  jump Ltemporal_result
Ltemporal_validate_time:
  ld(A,R,TEMPORAL_H)
  cmp A,23
  hi Lthrow_temporal_range
  ld(A,R,TEMPORAL_MIN)
  cmp A,59
  hi Lthrow_temporal_range
  ld(A,R,TEMPORAL_SEC)
  cmp A,59
  hi Lthrow_temporal_range
  ld(A,R,TEMPORAL_MS)
  cmp A,999
  hi Lthrow_temporal_range
  ld(A,R,TEMPORAL_US)
  cmp A,999
  hi Lthrow_temporal_range
  ld(A,R,TEMPORAL_NS)
  cmp A,999
  hi Lthrow_temporal_range
  ret
Ltemporal_result:
  ld(B,R,8)
  cmp B,TmDateTime
  ne 2f
  ld(B,R,TEMPORAL_Y)
  calendar_const C,271821
  plus(B,C)
  cmp B,0
  ne 2f
  ld(B,R,TEMPORAL_M)
  cmp B,4
  ne 2f
  ld(B,R,TEMPORAL_D)
  cmp B,19
  ne 2f
  mov C,R
  plus(C,TEMPORAL_H)
  imm(D,6)
1:
  ld(B,C,0)
  cmp B,0
  ne 2f
  plus(C,8)
  minus(D,1)
  cmp D,0
  ne 1b
  jump Lthrow_temporal_range
2:
  tag_object A,R
  leave

Ltemporal_int:
  entry
  invoke(Lto_number)
Ltemporal_integer_value:
  mov B,A
  shlq(B,1)
  ld(C,R,8)
  cmp C,TmDuration
  ne 1f
  imm(C,0x8680000000000000)
  cmp B,C
  hs Lduration_large_int
1:
  imm(C,0x87c0000000000000)
  cmp B,C
  hs Lthrow_temporal_range
  argfp(A)
#ifdef __aarch64__
  fcvtzs A,d0
#else
  cvttsd2si A,xmm0
#endif
  ld(B,R,8)
  cmp B,TmDuration
  eq 2f
  cmp B,TmInstantCtor
  ne 1f
2:
#ifdef __aarch64__
  scvtf d1,A
  fcmp d1,d0
#else
  cvtsi2sd xmm1,A
  ucomisd xmm1,xmm0
#endif
  ne Lthrow_temporal_range
1:
  leave

// Large duration fields store the binary64 magnitude with an integer
// sign, so sign checks and negation work across the full range.
Lduration_large_int:
  mov C,A
  shrq(B,1)
  literal 0x451dcd6500000000
  cmp B,A
  hs Lthrow_temporal_range
  mov A,B
  cmp C,0
  negv 1f
  leave
1:
  imm(A,0)
  minus(A,B)
  leave

Ltemporal_calendar:
  entry
  imm(B,StrTag)
  cmp A,B
  lo Lthrow_temporal_type
  imm(B,ArrTag)
  cmp A,B
  hs Lthrow_temporal_type
  untag A
  mov R,A
  addr(B,Liso_calendar)
  system(strcasecmp)
  cmp A,0
  ne Ltemporal_find_calendar
  addr(A,Liso_calendar)
  imm(B,StrTag)
  bits(A,B)
  leave

Ltemporal_check_date:
  entry
  ld(A,R,TEMPORAL_Y)
  ld(B,R,TEMPORAL_M)
  mov C,A
  calendar_const D,271821
  plus(C,D)
  calendar_const D,547581
  cmp C,D
  hi Lthrow_temporal_range
  mov C,B
  minus(C,1)
  cmp C,11
  hi Lthrow_temporal_range
  invoke(Ldays_in_month)
  ld(C,R,TEMPORAL_D)
  cmp C,0
  eq Lthrow_temporal_range
  cmp C,A
  hi Lthrow_temporal_range
  ld(A,R,TEMPORAL_Y)
  ld(B,R,TEMPORAL_M)
  ld(D,R,8)
  cmp D,TmYearMonth
  ne 1f
  calendar_const D,271821
  plus(D,A)
  cmp D,0
  ne 2f
  cmp B,4
  lo Lthrow_temporal_range
  leave
2:
  calendar_const E,547581
  cmp D,E
  ne 1f
  cmp B,9
  hi Lthrow_temporal_range
  leave
1:
  invoke(Ldays_from_civil)
  calendar_const D,100000001
  plus(A,D)
  calendar_const D,200000001
  cmp A,D
  hi Lthrow_temporal_range
  leave

Lduration_validate:
  imm(B,0)
  imm(C,0)
  mov D,R
  plus(D,32)
1:
  ld(A,D,0)
  cmp A,0
  eq 4f
  negv 2f
  imm(E,1)
  jump 3f
2:
  imm(E,-1)
3:
  cmp B,0
  eq 3f
  cmp B,E
  ne Lthrow_temporal_range
3:
  mov B,E
  cmp C,3
  hs 4f
  imm(E,0)
  cmp A,0
  negv 3f
  mov E,A
  jump 5f
3:
  minus(E,A)
5:
  shrq(E,32)
  cmp E,0
  ne Lthrow_temporal_range
4:
  plus(D,8)
  plus(C,1)
  cmp C,10
  lo 1b
  st(B,R,DURATION_SIGN)
  invoke(Lduration_fraction)
  mov H,R
  invoke(Lduration_seconds)
  jump Ltemporal_result

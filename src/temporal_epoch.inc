// Epoch values, Instant and time zones.

Ltemporal_number:
#ifdef __aarch64__
  scvtf d0,A
#else
  cvtsi2sd xmm0,A
#endif
  fpout(A)
  leave

// Preserve sub-millisecond precision even at the edges of the instant range.
Linstant_from_ms:
  entry
  keep(A,A)
  imm(C,TmInstantCtor)
  invoke(Ltemporal_new)
  mov R,C
  take(A,B)
  invoke(Linstant_write_ms)
  jump Ltemporal_result

Linstant_write_ms:
  entry
  st(A,R,136)
  invoke(Linstant_check)
  ld(A,R,136)
  mov B,A
  shrq(B,32)
  low32 A
  calendar_mul A,1000000
  ld(C,R,TEMPORAL_US)
  calendar_mul C,1000
  plus(A,C)
  ld(C,R,TEMPORAL_NS)
  plus(A,C)
  mov E,S
  plus(E,BIG_TMP)
  mov D,A
  low32 D
  st(D,E,0)
  shrq(A,32)
#ifdef __aarch64__
  sxtw B,w1
#else
  movsxd B,esi
#endif
  calendar_mul B,1000000
  plus(A,B)
  mov D,A
  low32 D
  st(D,E,8)
  shrq(A,32)
  st(A,E,16)
  imm(B,0)
  shrq(A,31)
  minus(B,A)
  low32 B
  mov C,E
  plus(C,24)
  mov D,E
  plus(D,BIG_SIZE)
1:
  st(B,C,0)
  plus(C,8)
  cmp C,D
  lo 1b
  mov A,E
  invoke(Lbigint_pack)
  st(A,R,TEMPORAL_EPOCH)
  leave

Linstant_read_ns:
  entry
  imm(B,1)
  invoke(Lto_primitive)
  imm(B,Tag)
  cmp A,B
  lo Lthrow_temporal_type
  imm(C,Big)
  invoke(Lunary)
  st(A,R,TEMPORAL_EPOCH)
  mov B,A
  cell_ptr B
  ld(C,B,0)
  cmp C,24
  hi Lthrow_temporal_range
  mov B,S
  plus(B,BIG_TMP)
  invoke(Lbigint_load)
  mov G,S
  plus(G,BIG_TMP)
  ld(H,G,BIG_SIGN_OFFSET)
  cmp H,0
  eq 1f
  mov A,G
  invoke(Lbigint_negate)
1:
  ld(C,G,16)
  cmp C,468
  hi Lthrow_temporal_range
  shlq(C,32)
  ld(A,G,8)
  plus(A,C)
  calendar_div 1000000
  mov F,A
  shlq(F,32)
  shlq(C,32)
  ld(A,G,0)
  plus(A,C)
  calendar_div 1000000
  plus(A,F)
  cmp H,0
  eq 2f
  imm(B,0)
  minus(B,A)
  mov A,B
  cmp C,0
  eq 2f
  minus(A,1)
  calendar_const D,1000000
  minus(D,C)
  mov C,D
2:
  st(A,R,136)
  mov A,C
  calendar_div 1000
  st(A,R,TEMPORAL_US)
  st(C,R,TEMPORAL_NS)
  ld(A,R,136)
  invoke(Linstant_check)
  leave

Linstant_check:
  literal 8640000000000000
  ld(B,R,136)
  plus(B,A)
  shlq(A,1)
  cmp B,A
  hi Lthrow_temporal_range
  ne 1f
  ld(A,R,TEMPORAL_US)
  ld(B,R,TEMPORAL_NS)
  bits(A,B)
  cmp A,0
  ne Lthrow_temporal_range
1:
  ret

Ltemporal_split:
  entry
  calendar_floor 86400000
  keep(C,C)
  invoke(Lcivil_from_days)
  st(A,R,TEMPORAL_Y)
  st(B,R,TEMPORAL_M)
  st(C,R,TEMPORAL_D)
  take(A,B)
  calendar_div 1000
  st(C,R,TEMPORAL_MS)
  calendar_div 60
  st(C,R,TEMPORAL_SEC)
  calendar_div 60
  st(C,R,TEMPORAL_MIN)
  st(A,R,TEMPORAL_H)
  leave

  js_text Lzone_utc,"UTC"
.p2align 2
Ltemporal_zone:
  entry
  invoke(Lflatten)
  imm(B,StrTag)
  cmp A,B
  lo Lthrow_temporal_type
  imm(B,ArrTag)
  cmp A,B
  hs Lthrow_temporal_type
  st(A,R,TEMPORAL_ZONE)
  imm(B,0)
  st(B,R,TEMPORAL_ZONE_FILE)
  untag A
  byte(b,A,0)
  cmp B,43
  eq 1f
  cmp B,45
  eq 1f
  keep(A,A)
  addr(B,Lzone_utc)
  system(strcasecmp)
  cmp A,0
  take(A,B)
  ne Ltemporal_zone_file
  addr(A,Lzone_utc)
  imm(B,StrTag)
  bits(A,B)
  st(A,R,TEMPORAL_ZONE)
  imm(A,0)
  st(A,R,TEMPORAL_OFFSET)
  leave
1:
  mov D,A
  plus(D,1)
  imm(A,0)
  imm(E,0)
2:
  byte(c,D,0)
  minus(C,48)
  cmp C,9
  hi Lthrow_temporal_range
  calendar_mul A,10
  plus(A,C)
  plus(D,1)
  plus(E,1)
  cmp E,2
  ne 3f
  cmp A,23
  hi Lthrow_temporal_range
  mov F,A
  imm(A,0)
  byte(c,D,0)
  cmp C,0
  eq 5f
  cmp C,58
  ne 2b
  plus(D,1)
  jump 2b
3:
  cmp E,4
  lo 2b
  byte(c,D,0)
  cmp C,0
  ne Lthrow_temporal_range
  cmp A,59
  hi Lthrow_temporal_range
5:
  calendar_mul F,60
  plus(A,F)
  calendar_mul A,60000
  cmp B,45
  ne 4f
  imm(B,0)
  minus(B,A)
  mov A,B
4:
  st(A,R,TEMPORAL_OFFSET)
  invoke(Ltemporal_offset_id)
  st(A,R,TEMPORAL_ZONE)
  leave

Ltemporal_epoch_ctor:
  cmp F,0
  eq Lthrow_temporal_type
  ld(A,D,-16)
  keep(D,F)
  invoke(Linstant_read_ns)
  take(D,F)
  ld(B,R,8)
  cmp B,TmInstantCtor
  eq Ltemporal_result
  cmp F,2
  lo Lthrow_temporal_type
  ld(A,D,-32)
  keep(D,F)
  invoke(Ltemporal_zone)
  take(D,F)
  cmp F,3
  lo Ltemporal_zoned
  ld(A,D,-48)
  imm(B,Tag)
  cmp A,B
  eq Ltemporal_zoned
  invoke(Ltemporal_calendar)
  st(A,R,TEMPORAL_CAL)
Ltemporal_zoned:
  ld(A,R,136)
  invoke(Ltemporal_zone_offset)
  st(A,R,TEMPORAL_OFFSET)
  ld(B,R,136)
  plus(A,B)
  invoke(Ltemporal_split)
  jump Ltemporal_result

Ltemporal_epoch:
  cmp F,0
  ne 1f
  cmp B,TmFromEpochMilliseconds
  eq Lthrow_temporal_range
  jump Lthrow_temporal_type
1:
  cmp B,TmFromEpochNanoseconds
  ne 2f
  mov A,F
  invoke(Ltemporal_ctor)
  leave
2:
  ld(A,D,-16)
  keep(A,A)
  invoke(Ltemporal_new)
  mov R,C
  take(A,B)
  invoke(Ltemporal_int)
  invoke(Linstant_write_ms)
  jump Ltemporal_result

Ltemporal_day:
  cmp B,TmDaysInYear
  eq 1f
  cmp B,TmInLeapYear
  ne 3f
1:
  keep(B,B)
  ld(A,R,TEMPORAL_Y)
  imm(B,2)
  invoke(Ldays_in_month)
  take(B,C)
  cmp B,TmInLeapYear
  ne 2f
  cmp A,29
  eq Lreturn_true
  jump Lreturn_false
2:
  plus(A,337)
  jump Ltemporal_number
3:
  keep(B,B)
  ld(A,R,TEMPORAL_Y)
  ld(B,R,TEMPORAL_M)
  ld(C,R,TEMPORAL_D)
  invoke(Ldays_from_civil)
  mov F,A
  plus(A,3)
  calendar_floor 7
  take(B,D)
  cmp B,TmDayOfWeek
  ne 4f
  mov A,C
  plus(A,1)
  jump Ltemporal_number
4:
  ld(A,R,TEMPORAL_Y)
  cmp B,TmDayOfYear
  eq 5f
  // The Thursday of the week determines its ISO week year.
  plus(F,3)
  minus(F,C)
  keep(B,F)
  mov A,F
  invoke(Lcivil_from_days)
  take(B,F)
  cmp B,TmYearOfWeek
  eq Ltemporal_number
5:
  keep(B,F)
  imm(B,1)
  imm(C,1)
  invoke(Ldays_from_civil)
  take(B,F)
  minus(F,A)
  mov A,F
  cmp B,TmDayOfYear
  eq 6f
  calendar_div 7
6:
  plus(A,1)
  jump Ltemporal_number

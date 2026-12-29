  js_text Ltemporal_relative_key,"relativeTo"
  js_text Ltemporal_unit_key,"unit"
.p2align 2

// Plain dates start at midnight. A time zone keeps the wall time and offset.
Ltemporal_relative:
  entry
  imm(B,Tag)
  cmp A,B
  eq Ltemporal_no_date
  imm(B,ArrTag)
  cmp A,B
  hs 1f
  invoke(Lcallable)
  ne Lthrow_temporal_type
1:
  addr(B,Ltemporal_relative_key)
  invoke(Ltemporal_option)
  imm(B,Tag)
  cmp A,B
  eq Ltemporal_no_date
  imm(B,StrTag)
  cmp A,B
  lo Lthrow_temporal_type
  imm(B,ArrTag)
  cmp A,B
  lo 3f
  imm(B,ObjTag)
  cmp A,B
  lo 2f
  mov B,A
  untag B
  ld(C,B,8)
  cmp C,TmZoned
  eq 6f
  cmp C,TmDate
  eq 1f
  cmp C,TmDateTime
  ne 2f
1:
  mov A,B
  imm(C,TmDateTime)
  invoke(Ltemporal_clone)
  jump 6f
2:
  invoke(Ltemporal_relative_fields)
  jump 6f
3:
  invoke(Lflatten)
  mov B,A
  untag B
  imm(C,TmDate)
4:
  byte(d,B,0)
  cmp D,0
  eq 5f
  plus(B,1)
  cmp D,91
  ne 4b
4:
  byte(d,B,0)
  cmp D,0
  eq Lthrow_temporal_range
  plus(B,1)
  cmp D,61
  eq 5f
  cmp D,93
  ne 4b
  imm(C,TmZoned)
5:
  invoke(Ltemporal_from)
6:
  untag A
  ld(B,A,8)
  cmp B,TmZoned
  ne 1f
  ld(B,A,TEMPORAL_ZONE)
  cmp B,-1
  ne 8f
1:
  imm(B,TmDateTime)
  st(B,A,8)
  mov C,A
  invoke(Ltemporal_clear_time)
8:
  leave
Ltemporal_no_date:
  imm(A,0)
  leave

Ltemporal_relative_fields:
  entry
  keep(A,A)
  imm(C,TmZoned)
  invoke(Ltemporal_new)
  mov R,C
  imm(E,-1)
  st(E,R,TEMPORAL_ZONE)
  imm(B,Tag)
  st(B,R,TEMPORAL_EPOCH)
  imm(B,0x8000000000000000)
  st(B,R,136)
  take(A,B)
  imm(B,TmZoned)
  imm(D,0)
  jump Ltemporal_read_fields

Lduration_compare:
  keep(D,F)
  ld(A,D,-16)
  invoke(Ltemporal_from)
  mov R,A
  untag R
  ld(D,SP,0)
  ld(A,D,-32)
  imm(C,TmDuration)
  invoke(Ltemporal_from)
  untag A
  take(D,F)
  keep(A,R)
  imm(A,Tag)
  cmp F,3
  lo 1f
  ld(A,D,-48)
1:
  invoke(Ltemporal_relative)
  take(B,R)
  imm(E,32)
2:
  mov D,R
  plus(D,E)
  ld(D,D,0)
  mov F,B
  plus(F,E)
  ld(F,F,0)
  cmp D,F
  ne 3f
  plus(E,8)
  cmp E,112
  lo 2b
  imm(A,0)
  leave
3:
  ld(C,R,32)
  ld(D,R,40)
  bits(C,D)
  ld(D,R,48)
  bits(C,D)
  ld(D,B,32)
  bits(C,D)
  ld(D,B,40)
  bits(C,D)
  ld(D,B,48)
  bits(C,D)
  // Days need an anchor only when a zone can change their length.
  cmp A,0
  eq 4f
  ld(D,A,8)
  cmp D,TmZoned
  ne 5f
  ld(D,R,56)
  bits(C,D)
  ld(D,B,56)
  bits(C,D)
5:
  cmp C,0
  ne 4f
  imm(A,0)
4:
  keep(A,B)
  invoke(Lduration_measure)
  take(B,C)
  keep(A,G)
  mov R,C
  mov A,B
  invoke(Lduration_measure)
  take(B,D)
  cmp B,A
  ne 4f
  cmp D,G
  ne 4f
  imm(A,0)
  leave
4:
  negv 5f
  imm(A,One)
  leave
5:
  imm(A,0xbff0000000000000)
  leave

// Measure a duration for a comparison. Only the date units of one with a
// plain anchor move it through the calendar, so the time can be any length.
// In: R = duration, A = relative date or zero
// Out: A = seconds, G = signed nanoseconds
// Clobbers: B, C, D, E, F, H, T
// Preserves: P, K, J, S, R
Lduration_measure:
  cmp A,0
  eq Lduration_elapsed
  ld(B,A,8)
  cmp B,TmZoned
  eq Lduration_elapsed
  ld(B,R,DURATION_SIGN)
  cmp B,0
  eq Lduration_elapsed
  entry
  keep(A,R)
  imm(B,DURATION_BYTES)
  allocate_object KIND_UNKNOWN
  mov H,C
  // Take the time units first.
  imm(E,32)
1:
  mov B,R
  plus(B,E)
  ld(D,B,0)
  cmp E,64
  hs 2f
  imm(D,0)
2:
  mov B,H
  plus(B,E)
  st(D,B,0)
  plus(E,8)
  cmp E,DURATION_BYTES
  lo 1b
  keep(H,H)
  invoke(Lduration_seconds)
  take(H,F)
  keep(A,G)
  // Then the date units, with the sign.
  imm(E,32)
3:
  mov B,R
  plus(B,E)
  ld(D,B,0)
  cmp E,64
  lo 4f
  cmp E,DURATION_SIGN
  eq 4f
  imm(D,0)
4:
  mov B,H
  plus(B,E)
  st(D,B,0)
  plus(E,8)
  cmp E,DURATION_BYTES
  lo 3b
  mov R,H
  ld(A,SP,16)
  invoke(Lduration_elapsed)
  take(B,D)
  plus(A,B)
  plus(G,D)
  take(B,D)
  imm(B,0x1fffffffffffff)
  mov D,A
  plus(D,B)
  shlq(B,1)
  cmp D,B
  hi Lthrow_temporal_range
  leave

Lduration_total:
  cmp F,0
  eq Lthrow_temporal_type
  ld(A,D,-16)
  imm(B,StrTag)
  cmp A,B
  lo Lthrow_temporal_type
  imm(B,ArrTag)
  cmp A,B
  hs 1f
  imm(B,0)
  keep(B,R)
  jump 2f
1:
  keep(A,R)
  invoke(Ltemporal_relative)
  take(B,R)
  keep(A,R)
  mov A,B
  addr(B,Ltemporal_unit_key)
  invoke(Ltemporal_option)
  imm(B,Tag)
  cmp A,B
  eq Lthrow_temporal_range
2:
  invoke(Ltemporal_unit)
  cmp A,10
  hs Lthrow_temporal_range
  take(B,R)
  cmp B,0
  ne 3f
  cmp A,3
  lo Lthrow_temporal_range
3:
  keep(A,B)
  mov A,B
  invoke(Lduration_elapsed)
  take(B,D)
  cmp B,2
  lo Lduration_calendar_total
  cmp B,3
  hi 1f
  cmp D,0
  eq 1f
  cmp B,2
  eq Lduration_calendar_total
  ld(C,D,8)
  cmp C,TmZoned
  eq Lduration_calendar_total
1:
  shlq(B,3)
  addr(H,Ltemporal_unit_ns)
  plus(H,B)
  ld(H,H,0)
  jump Lduration_ratio

// R is the duration, A the relative date or zero. Return seconds and
// signed nanoseconds in A and G, and the calendar endpoint in E.
Lduration_elapsed:
  ld(B,R,DURATION_SIGN)
  cmp B,0
  ne 2f
  mov E,A
  imm(A,0)
  imm(G,0)
  ret
2:
  cmp A,0
  ne 1f
  ld(B,R,32)
  ld(C,R,40)
  bits(B,C)
  ld(C,R,48)
  bits(B,C)
  cmp B,0
  ne Lthrow_temporal_range
  mov H,R
  jump Lduration_seconds
1:
  entry
  keep(A,R)
  mov R,A
  invoke(Ltemporal_difference_ms)
  ld(C,R,8)
  cmp C,TmDateTime
  ne 2f
  mov C,A
  literal 8640000086400000
  plus(A,C)
  cmp A,0
  eq Lthrow_temporal_range
  mov A,C
2:
  ld(H,SP,8)
  st(A,SP,8)
  invoke(Lduration_end)
  untag A
  mov R,A
  invoke(Ltemporal_difference_ms)
  take(B,D)
  minus(A,D)
  ld(G,R,TEMPORAL_US)
  ld(D,B,TEMPORAL_US)
  minus(G,D)
  calendar_mul G,1000
  ld(D,R,TEMPORAL_NS)
  plus(G,D)
  ld(D,B,TEMPORAL_NS)
  minus(G,D)
  cmp A,0
  eq 4f
  negv 2f
  cmp G,0
  negv 3f
  jump 4f
2:
  cmp G,0
  eq 4f
  negv 4f
  plus(A,1)
  calendar_const D,1000000
  minus(G,D)
  jump 4f
3:
  minus(A,1)
  calendar_const D,1000000
  plus(G,D)
4:
  calendar_div 1000
  calendar_mul C,1000000
  plus(G,C)
  mov E,R
  leave
Lduration_end:
  entry
  ld(C,R,8)
  imm(E,0)
  jump Ltemporal_add_fields

// Interpolate within the calendar unit, or zoned day, that holds the end.
// In: B = unit, D = relative date, E = end
Lduration_calendar_total:
  mov R,D
  keep(E,B)
  imm(B,SPAN_SIZE)
  allocate_object KIND_UNKNOWN
  mov H,C
  take(A,B)
  st(B,H,TEMPORAL_OPT_SMALL)
  st(B,H,TEMPORAL_OPT_LARGE)
  imm(B,1)
  st(B,H,TEMPORAL_OPT_STEP)
  keep(H,H)
  invoke(Lspan_split)
  ld(C,R,8)
  take(R,H)
  cmp A,0
  ne 1f
  cmp C,TmZoned
  eq 1f
  leave
1:
  invoke(Lspan_window)
  minus(A,F)
  ld(D,R,SPAN_SIGN)
  product A,D
  cmp A,0
  eq Lthrow_temporal_range
  negv Lthrow_temporal_range
  calendar_div 1000
  mov H,A
  ld(A,R,SPAN_DEST)
  minus(A,F)
  ld(G,R,SPAN_EXTRA)
  // Give the nanoseconds the sign of the span.
  ld(D,R,SPAN_SIGN)
  mov C,G
  product C,D
  cmp C,0
  negv 2f
  jump 3f
2:
  minus(A,D)
  calendar_mul D,1000000
  plus(G,D)
3:
  calendar_div 1000
  calendar_mul C,1000000
  plus(G,C)
  product E,H
  plus(A,E)
  // Whole seconds are exact in binary64.
  imm(F,0)
  jz(G,Lduration_divide)
  calendar_mul H,1000000000
  jump Lduration_ratio

// Divide exact nanoseconds by H with a single binary64 rounding.
Lduration_unit_value:
  entry
  invoke(Lduration_unit_double)
  jump Ltemporal_integer_value
Lduration_unit_double:
  entry
Lduration_ratio:
  imm(F,0)
  cmp A,0
  negv 1f
  ne 2f
  cmp G,0
  eq 9f
  negv 1f
  jump 2f
1:
  imm(F,0x8000000000000000)
  imm(B,0)
  minus(B,A)
  mov A,B
  imm(B,0)
  minus(B,G)
  mov G,B
2:
  calendar_const D,1000000000
#ifdef __aarch64__
  umulh C,A,D
  mul A,A,D
  adds A,A,G
  adc C,C,xzr
#else
  mul D
  add A,G
  adc C,0
#endif
  cmp C,0
  ne 3f
  imm(B,0x20000000000000)
  cmp A,B
  hs 3f
Lduration_divide:
#ifdef __aarch64__
  scvtf d0,A
  scvtf d1,H
  fdiv d0,d0,d1
#else
  cvtsi2sd xmm0,A
  cvtsi2sd xmm1,H
  divsd xmm0,xmm1
#endif
  fpout(A)
  bits(A,F)
  leave
3:
  mov E,A
  shlq(E,32)
  shrq(A,32)
  shlq(C,32)
  bits(A,C)
#ifdef __aarch64__
  udiv T,A,H
  msub C,T,H,A
  mov A,T
#else
  xor C,C
  div H
#endif
  // Exponent bias, 32 pending input bits and a 52-bit fraction.
  imm(D,1106)
  imm(B,0x10000000000000)
4:
  cmp A,B
  hs 6f
  minus(D,1)
  shlq(A,1)
  shlq(C,1)
  mov G,E
  shrq(G,63)
  bits(C,G)
  shlq(E,1)
  cmp C,H
  lo 4b
  minus(C,H)
  plus(A,1)
  jump 4b
6:
  shlq(C,1)
  mov G,E
  shrq(G,63)
  bits(C,G)
  shlq(E,1)
  cmp C,H
  lo 8f
  hi 7f
  mov B,A
  mask(B,1)
  bits(B,E)
  cmp B,0
  eq 8f
7:
  plus(A,1)
8:
  shlq(D,52)
  plus(A,D)
  bits(A,F)
9:
  leave

#include "zones.inc"

// Return the canonical spelling in B, hash slot in G and primary ID in H.
// B is zero for an unknown name.
Ltemporal_zone_lookup:
  mov D,A
  imm(G,0)
1:
  byte(c,D,0)
  cmp C,0
  eq 2f
  bits(C,32)
  calendar_mul G,33
  plus(G,C)
  plus(D,1)
  jump 1b
2:
  mask(G,1023)
  addr(D,Ltemporal_zone_index)
  mov H,G
  shlq(H,2)
  plus(D,H)
  ld(H,D,0)
  low32 H
  mov B,H
  cmp H,0
  eq 7f
  mov E,H
  mask(E,65535)
  shrq(H,16)
  minus(E,1)
  addr(B,Lintl_values_timeZone)
  imm(C,32768)
  cmp E,C
  lo 3f
  minus(E,C)
  addr(B,Ltemporal_zone_extra)
3:
  plus(B,E)
  mov D,A
  mov E,B
4:
  byte(c,D,0)
  byte(f,E,0)
  cmp C,F
  eq 5f
  mov T,C
  bits(T,32)
  minus(T,97)
  cmp T,25
  hi 6f
  bits(F,32)
  minus(F,97)
  cmp T,F
  ne 6f
5:
  plus(D,1)
  plus(E,1)
  cmp C,0
  ne 4b
7:
  ret
6:
  plus(G,1)
  jump 2b

Ltemporal_zone_file:
  // The last two entries cache the host zone and its name.
  imm(G,1024)
  imm(B,0)
  cmp A,0
  eq 1f
  invoke(Ltemporal_zone_lookup)
  cmp B,0
  eq Lthrow_temporal_range
1:
  ld(D,S,ZONE_CACHE)
  cmp D,0
  ne 3f
  ld(D,S,HEAP)
  mov E,D
  plus(E,8192)
  plus(E,16)
  mov C,S
  plus(C,SCRIPT_SIZE)
  cmp E,C
  hi Lthrow_limit
  st(E,S,HEAP)
  st(D,S,ZONE_CACHE)
  mov C,D
  imm(F,0)
2:
  st(F,C,0)
  plus(C,8)
  cmp C,E
  lo 2b
3:
  shlq(G,3)
  plus(G,D)
  ld(C,G,0)
  keep(B,B)
  cmp B,0
  ne 4f
  ld(B,G,8)
  cmp C,0
  eq 3f
  st(B,SP,0)
4:
  cmp C,0
  ne 7f
  mov A,B
  addr(B,Ltemporal_zone_links)
  invoke(Llocale_alias)
  mov B,A
3:
  keep(G,H)
  imm(C,1)
  invoke(Lload_zone)
  take(G,H)
  cmp A,0
  eq Ltemporal_zone_missing
  mov C,A
  ld(B,SP,0)
  cmp B,0
  ne 4f
  keep(C,G)
  plus(A,16)
  invoke(Ltemporal_zone_lookup)
  take(C,G)
  // Drop a host table whose name is not a zone ID.
  cmp B,0
  ne 5f
  st(C,S,HEAP)
  jump Ltemporal_zone_missing
5:
  st(B,G,8)
  st(B,SP,0)
4:
  st(C,G,0)
  // The host name is no longer needed after lookup.
  st(H,C,16)
7:
  take(B,D)
  st(C,R,TEMPORAL_ZONE_FILE)
  mov A,B
  text_value A
  st(A,R,TEMPORAL_ZONE)
  ld(A,R,136)
  invoke(Ltemporal_zone_offset)
  st(A,R,TEMPORAL_OFFSET)
  leave

// A host zone without a usable name or table keeps its current offset.
Ltemporal_zone_missing:
  take(B,D)
  cmp B,0
  ne Lthrow_temporal_range
  system(js_now)
  imm(B,0)
  system(js_timezone)
  calendar_div 60000
  calendar_mul A,60000
  st(A,R,TEMPORAL_OFFSET)
  imm(B,0)
  st(B,R,TEMPORAL_ZONE_FILE)
  cmp A,0
  addr(A,Lzone_utc)
  eq 1f
  invoke(Ltemporal_offset_id)
1:
  text_value A
  st(A,R,TEMPORAL_ZONE)
  leave

Ltemporal_zone_key:
  ld(B,A,TEMPORAL_ZONE_FILE)
  cmp B,0
  eq 1f
  ld(A,B,16)
  ret
1:
  ld(B,A,TEMPORAL_ZONE)
  untag B
  addr(C,Lzone_utc)
  cmp B,C
  eq 2f
  ld(A,A,TEMPORAL_OFFSET)
  calendar_const B,86400000
  plus(A,B)
  ret
2:
  imm(A,0)
  ret

// Search for the last transition at or before the instant in A.
Ltemporal_zone_offset:
  ld(B,R,TEMPORAL_ZONE_FILE)
  cmp B,0
  ne 1f
  ld(A,R,TEMPORAL_OFFSET)
  ret
1:
Ltemporal_zone_search:
  ld(C,B,72)
  cmp A,C
  negv Ltemporal_zone_find
  // Two POSIX rules follow the TZif table. Cache the previous, current
  // and next year so transition queries can cross a year boundary.
  entry
  keep(A,P)
  keep(G,H)
  keep(K,K)
  ld(D,B,0)
  shlq(D,4)
  mov P,B
  plus(P,D)
  plus(P,160)
  calendar_floor 86400000
  invoke(Lcivil_from_days)
  ld(B,P,16)
  cmp A,B
  eq 4f
  st(A,P,16)
  mov R,A
  minus(R,1)
  mov K,A
  plus(K,2)
  mov G,P
  plus(G,96)
1:
  mov H,P
  minus(H,80)
2:
  mov A,R
  ld(B,H,0)
  ld(C,H,8)
  invoke(Ldays_from_civil)
  mov E,A
  ld(A,H,16)
  minus(A,4)  // The epoch was a Thursday.
  minus(A,E)
  calendar_floor 7
  plus(E,C)
  calendar_mul E,86400000
  ld(A,H,24)
  plus(A,E)
  ld(B,G,-16)
  cmp A,B
  negv 3f
  eq 3f
  st(A,G,0)
  ld(A,H,32)
  st(A,G,8)
  plus(G,16)
3:
  plus(H,40)
  cmp H,P
  lo 2b
  plus(R,1)
  cmp R,K
  ne 1b
  minus(G,P)
  minus(G,80)
  shrq(G,4)
  st(G,P,0)
4:
  mov B,P
  take(K,D)
  take(G,H)
  take(A,P)
  invoke(Ltemporal_zone_find)
  leave
Ltemporal_zone_find:
  ld(D,B,0)
  imm(C,0)
2:
  cmp C,D
  hs 4f
  mov E,C
  plus(E,D)
  shrq(E,1)
  mov F,E
  shlq(F,4)
  plus(F,B)
  ld(F,F,80)
  cmp A,F
  negv 3f
  mov C,E
  plus(C,1)
  jump 2b
3:
  mov D,E
  jump 2b
4:
  cmp C,0
  ne 5f
  ld(A,B,8)
  ret
5:
  mov E,C
  shlq(E,4)
  plus(E,B)
  ld(A,E,72)
  ret

// Test both offsets around a transition. Two valid instants mean an
// overlap, two invalid instants mean a gap.
Ltemporal_zone_wall:
  imm(H,0)
Ltemporal_zone_disambiguate:
  entry
  ld(B,R,TEMPORAL_ZONE_FILE)
  cmp B,0
  eq 7f
  keep(A,R)
  invoke(Ltemporal_wall_offset)
  st(A,R,TEMPORAL_OFFSET)
  take(A,R)
7:
  ld(B,R,TEMPORAL_OFFSET)
  minus(A,B)
  leave
Ltemporal_wall_offset:
  entry
  mov R,B
  keep(A,H)
  calendar_const D,86400000
  minus(A,D)
  invoke(Ltemporal_zone_search)
  mov G,A
  ld(A,SP,0)
  calendar_const D,86400000
  plus(A,D)
  mov B,R
  invoke(Ltemporal_zone_search)
  mov H,A
  cmp G,H
  eq 6f
  ld(A,SP,0)
  minus(A,G)
  mov B,R
  invoke(Ltemporal_zone_search)
  keep(A,A)
  ld(A,SP,16)
  minus(A,H)
  mov B,R
  invoke(Ltemporal_zone_search)
  take(B,C)
  ld(D,SP,8)
  cmp G,B
  ne 1f
  cmp A,H
  ne 6f
  cmp D,2
  eq 5f
  jump 2f
1:
  cmp A,H
  eq 5f
  cmp D,1
  eq 5f
2:
  cmp D,3
  eq Lthrow_temporal_range
  jump 6f
5:
  mov G,H
6:
  mov A,G
  plus(SP,16)
  leave

// Before the instant is written, slot 136 holds the supplied offset
// and TEMPORAL_EPOCH holds the parsed options.
Ltemporal_resolve_zone:
  keep(G,G)
  invoke(Ltemporal_millis)
  take(G,B)
  ld(B,R,136)
  // A Z gives the instant for all options.
  mov D,G
  mask(D,4)
  cmp D,0
  ne Ltemporal_apply_offset
  ld(H,R,TEMPORAL_EPOCH)
  mov C,H
  mask(C,12)
  cmp C,12
  eq 6f
  imm(D,0x8000000000000000)
  cmp B,D
  eq 6f
  cmp C,8
  eq Ltemporal_apply_offset
  mov E,A
  literal 8640000000000000
  plus(A,E)
  cmp A,0
  negv Lthrow_temporal_range
  mov A,B
  calendar_div 1000000
  mov B,A
  mov A,E
  cmp C,0
  ne 5f
  cmp G,0
  eq 3f
  mask(G,128)
  cmp G,0
  ne 3f
  // A minute-only offset can match the first of two possible
  // instants even when the second matches to the exact second.
  keep(A,B)
  imm(D,0)
  keep(H,D)
4:
  ld(A,SP,16)
  ld(H,SP,8)
  invoke(Ltemporal_zone_disambiguate)
  keep(A,A)
  invoke(Ltemporal_zone_offset)
  mov G,A
  calendar_const C,30000
  cmp A,0
  negv 1f
  plus(A,C)
  jump 2f
1:
  minus(A,C)
2:
  calendar_div 60000
  calendar_mul A,60000
  take(E,D)
  ld(B,SP,24)
  cmp A,B
  ne 2f
  mov A,E
  plus(A,G)
  ld(D,SP,16)
  cmp A,D
  ne 2f
  mov A,E
  plus(SP,32)
  jump 7f
2:
  ld(D,SP,8)
  imm(C,2)
  st(C,SP,8)
  cmp D,0
  eq 4b
  take(H,D)
  take(A,B)
3:
  keep(A,B)
  minus(A,B)
  invoke(Ltemporal_zone_offset)
  mov E,A
  take(A,B)
  cmp E,B
  ne 5f
  minus(A,B)
  jump 7f
5:
  mov D,H
  mask(D,12)
  cmp D,0
  eq Lthrow_temporal_range
6:
  mask(H,3)
  invoke(Ltemporal_zone_disambiguate)
7:
  invoke(Linstant_write_ms)
  jump Ltemporal_zoned

  js_text Ltemporal_direction,"direction"
Ltemporal_directions: .asciz "next","previous",""
.p2align 2
Ltemporal_transition:
  cmp F,0
  eq Lthrow_temporal_type
  ld(A,D,-16)
  imm(B,ArrTag)
  cmp A,B
  hs 1f
  imm(B,StrTag)
  cmp A,B
  hs 2f
  invoke(Lcallable)
  ne Lthrow_temporal_type
1:
  addr(B,Ltemporal_direction)
  invoke(Ltemporal_option)
2:
  addr(B,Ltemporal_directions)
  invoke(Ltemporal_choice)
  mov G,A
  ld(B,R,TEMPORAL_ZONE_FILE)
  cmp B,0
  eq 6f
  ld(A,R,136)
  cmp G,0
  eq 3f
  ld(C,R,TEMPORAL_US)
  ld(D,R,TEMPORAL_NS)
  bits(C,D)
  cmp C,0
  ne 3f
  minus(A,1)
3:
  invoke(Ltemporal_zone_offset)
  minus(C,G)
  ld(A,B,0)
  cmp C,A
  hs 6f
  shlq(C,4)
  plus(C,B)
  ld(A,C,80)
  mov B,A
  literal 8640000000000000
  plus(B,A)
  shlq(A,1)
  cmp B,A
  hi 6f
  ld(A,C,80)
  keep(A,A)
  mov A,R
  imm(C,TmZoned)
  invoke(Ltemporal_clone)
  mov R,C
  take(A,B)
  jump Ltemporal_exact_ms
6:
  literal Tag+1
  leave

Ltemporal_start_day:
  mov A,R
  imm(C,TmZoned)
  invoke(Ltemporal_clone)
  mov R,C
Ltemporal_first_instant:
  invoke(Ltemporal_midnight)
  invoke(Ltemporal_day_start)
Ltemporal_exact_ms:
  imm(B,0)
  st(B,R,TEMPORAL_US)
  st(B,R,TEMPORAL_NS)
  invoke(Linstant_write_ms)
  jump Ltemporal_zoned

Ltemporal_round_day:
  invoke(Ltemporal_day_bounds)
  mov D,B
  take(H,C)
  keep(D,A)
  mov B,A
  minus(B,D)
  calendar_mul B,1000000
  ld(A,R,136)
  minus(A,D)
  calendar_mul A,1000000
  ld(C,R,TEMPORAL_US)
  calendar_mul C,1000
  plus(A,C)
  ld(C,R,TEMPORAL_NS)
  plus(A,C)
  cmp A,B
  lo 1f
  mov A,B
  minus(A,1)
1:
  ld(G,H,TEMPORAL_OPT_MODE)
  invoke(Ltemporal_round_integer)
  take(B,C)
  cmp A,0
  eq 2f
  mov B,C
2:
  mov A,B
  jump Ltemporal_exact_ms

Ltemporal_day_bounds:
  entry
  invoke(Ltemporal_midnight)
  keep(A,A)
  invoke(Ltemporal_day_start)
  ld(B,SP,0)
  st(A,SP,0)
  mov A,B
  calendar_const C,86400000
  plus(A,C)
  invoke(Ltemporal_day_start)
  take(B,C)
  leave

Ltemporal_hours_in_day:
  invoke(Ltemporal_day_bounds)
  minus(A,B)
  calendar_div 1000
  imm(G,0)
  mov B,A
  literal 3600000000000
  mov H,A
  mov A,B
  jump Lduration_ratio

Ltemporal_midnight:
  entry
  ld(A,R,TEMPORAL_Y)
  ld(B,R,TEMPORAL_M)
  ld(C,R,TEMPORAL_D)
  invoke(Ldays_from_civil)
  calendar_mul A,86400000
  leave

// If a gap straddles midnight, the new day starts at the transition.
Ltemporal_day_start:
  entry
  ld(B,R,TEMPORAL_OFFSET)
  keep(B,B)
  invoke(Ltemporal_zone_wall)
  ld(B,R,TEMPORAL_OFFSET)
  take(D,E)
  st(D,R,TEMPORAL_OFFSET)
  keep(A,B)
  invoke(Ltemporal_zone_offset)
  take(E,D)
  cmp A,D
  eq 1f
  shlq(C,4)
  plus(C,B)
  ld(E,C,64)
1:
  literal 8640000000000000
  mov C,A
  plus(C,E)
  shlq(A,1)
  cmp C,A
  hi Lthrow_temporal_range
  mov A,E
  leave

Ltemporal_now:
  cmp B,TmInstant
  ne 1f
  system(js_now)
  invoke(Linstant_from_ms)
  leave
1:
  imm(A,Tag)
  cmp F,0
  eq 1f
  ld(A,D,-16)
1:
  keep(A,B)
  imm(C,TmZoned)
  invoke(Ltemporal_new)
  mov R,C
  system(js_now)
  invoke(Linstant_write_ms)
  take(A,B)
  keep(B,B)
  cmp B,TmTimeZoneIdAlt
  eq 2f
  imm(C,Tag)
  cmp A,C
  eq 2f
  invoke(Ltemporal_zone_like)
  jump 3f
2:
  invoke(Ltemporal_default_zone)
3:
  take(B,D)
  cmp B,TmTimeZoneIdAlt
  ne 4f
  ld(A,R,TEMPORAL_ZONE)
  leave
4:
  cmp B,TmZonedDateTimeISO
  eq Ltemporal_zoned
  imm(C,TmTime)
  cmp B,TmPlainTimeISO
  eq 5f
  imm(C,TmDate)
  cmp B,TmPlainDateISO
  eq 5f
  imm(C,TmDateTime)
5:
  keep(C,C)
  ld(A,R,136)
  ld(B,R,TEMPORAL_OFFSET)
  plus(A,B)
  invoke(Ltemporal_split)
  take(C,B)
  mov A,R
  invoke(Ltemporal_clone)
  jump Ltemporal_strip_zone

Ltemporal_default_zone:
  entry
  imm(A,0)
  jump Ltemporal_zone_file

Ltemporal_strip_zone:
  imm(B,0)
  st(B,C,TEMPORAL_ZONE)
  st(B,C,TEMPORAL_ZONE_FILE)
  st(B,C,TEMPORAL_OFFSET)
  leave

Ltemporal_zone_like:
  entry
  invoke(Lflatten)
  imm(B,ObjTag)
  cmp A,B
  lo 1f
  untag A
  ld(B,A,8)
  cmp B,TmZoned
  ne Lthrow_temporal_type
  ld(A,A,TEMPORAL_ZONE)
1:
  imm(B,StrTag)
  cmp A,B
  lo Lthrow_temporal_type
  imm(B,ArrTag)
  cmp A,B
  hs Lthrow_temporal_type
  mov D,A
  untag D
  byte(c,D,0)
  minus(C,48)
  cmp C,9
  ls 2f
  byte(c,D,0)
  cmp C,43
  eq 1f
  cmp C,45
  eq 1f
  bits(C,32)
  cmp C,116
  ne 3f
  byte(c,D,1)
  minus(C,48)
  cmp C,9
  ls 2f
  jump 3f
1:
  keep(A,A)
  mov A,D
  system(strlen)
  cmp A,7
  take(A,B)
  lo 3f
2:
  keep(A,R)
  imm(C,TmZoned)
  invoke(Ltemporal_new)
  mov R,C
  imm(B,1)
  st(B,R,144)
  ld(A,SP,0)
  invoke(Ltemporal_parse_zone)
  take(B,R)
  untag A
  ld(A,A,TEMPORAL_ZONE)
3:
  invoke(Ltemporal_zone)
  leave
Ltemporal_parse_zone:
  entry
  jump Ltemporal_parse

Ltemporal_parsed_zone:
  ld(A,R,TEMPORAL_CAL)
  untag A
  addr(C,Liso_calendar)
  cmp A,C
  eq 1f
  mov A,G
  mask(A,256)
  cmp A,0
  ne Lthrow_temporal_range
1:
  cmp B,2
  eq Ltemporal_result
  mov B,G
  mask(B,8)
  cmp B,0
  ne Ltemporal_result
  mov B,G
  mask(B,128)
  cmp B,0
  ne Lthrow_temporal_range
  mov B,G
  mask(B,4)
  cmp B,0
  eq 1f
  addr(A,Lzone_utc)
  imm(B,StrTag)
  bits(A,B)
  st(A,R,TEMPORAL_ZONE)
  jump Ltemporal_result
1:
  mask(G,2)
  cmp G,0
  eq Lthrow_temporal_range
  ld(A,R,TEMPORAL_OFFSET)
  calendar_div 1000000
  st(A,R,TEMPORAL_OFFSET)
  invoke(Ltemporal_offset_id)
  st(A,R,TEMPORAL_ZONE)
  jump Ltemporal_result

Ltemporal_offset_id:
  entry
  imm(B,32)
  allocate_object KIND_UNKNOWN
  keep(C,C)
  mov E,C
  ld(A,R,TEMPORAL_OFFSET)
  cmp A,0
  negv 1f
  iso_char 43
  jump 2f
1:
  iso_char 45
  imm(B,0)
  minus(B,A)
  mov A,B
2:
  calendar_div 1000
  calendar_div 60
  keep(C,C)
  calendar_div 60
  keep(C,C)
  imm(B,2)
  invoke(Liso_number)
  iso_char 58
  take(A,B)
  imm(B,2)
  invoke(Liso_number)
  take(A,B)
  cmp A,0
  eq 3f
  iso_char 58
  imm(B,2)
  invoke(Liso_number)
3:
  imm(C,0)
  put(c,E,0)
  take(A,B)
  jump Lreturn_text

Ltemporal_to_zoned:
  cmp F,0
  eq Lthrow_temporal_type
  ld(A,D,-16)
  imm(B,Tag)
  cmp F,2
  lo 1f
  ld(B,D,-32)
1:
  keep(A,B)
  mov A,R
  imm(C,TmZoned)
  invoke(Ltemporal_clone)
  ld(E,R,8)
  mov R,C
  take(A,B)
  cmp E,TmDate
  ne 1f
  imm(C,ObjTag)
  cmp A,C
  lo 1f
  mov C,A
  untag C
  ld(D,C,8)
  cmp D,TmZoned
  eq 1f
  keep(A,A)
  addr(B,Lzone_prop)
  invoke(Ltemporal_option)
  imm(B,Tag)
  cmp A,B
  eq Lthrow_temporal_type
  invoke(Ltemporal_zone_like)
  take(A,B)
  addr(B,Ltemporal_plain_time)
  invoke(Ltemporal_option)
  imm(B,Tag)
  cmp A,B
  eq Ltemporal_first_instant
  imm(C,TmTime)
  invoke(Ltemporal_from)
  untag A
  imm(B,6)
  mov C,R
2:
  ld(D,A,TEMPORAL_H)
  st(D,C,TEMPORAL_H)
  plus(C,8)
  plus(A,8)
  minus(B,1)
  cmp B,0
  ne 2b
  jump Ltemporal_update_epoch
1:
  keep(E,B)
  invoke(Ltemporal_zone_like)
  take(E,A)
  cmp E,TmInstantCtor
  hs Ltemporal_zoned
  cmp E,TmDate
  eq Ltemporal_first_instant
  imm(B,Tag)
  cmp A,B
  eq Ltemporal_update_epoch
  imm(B,ArrTag)
  cmp A,B
  hs 2f
  invoke(Lcallable)
  ne Lthrow_temporal_type
2:
  addr(B,Ltemporal_disambiguation)
  invoke(Ltemporal_option)
  imm(B,Tag)
  cmp A,B
  eq Ltemporal_update_epoch
  addr(B,Ltemporal_disambiguations)
  invoke(Ltemporal_choice)
  keep(A,A)
  invoke(Ltemporal_millis)
  take(H,B)
  invoke(Ltemporal_zone_disambiguate)
  invoke(Linstant_write_ms)
  jump Ltemporal_zoned

  js_text Ltemporal_plain_time,"plainTime"
.p2align 2

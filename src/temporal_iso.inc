// Emit at least B digits at E, leaving E at the next character.
Liso_number:
  mov F,SP
  minus(SP,32)
1:
  calendar_div 10
  plus(C,48)
  minus(F,1)
  put(c,F,0)
  cmp B,0
  eq 2f
  minus(B,1)
2:
  cmp A,0
  ne 1b
  cmp B,0
  ne 1b
  mov D,SP
  plus(D,32)
3:
  byte(c,F,0)
  put(c,E,0)
  plus(F,1)
  plus(E,1)
  cmp F,D
  ne 3b
  plus(SP,32)
  ret

.macro iso_char ch
  imm(C,\ch)
  put(c,E,0)
  plus(E,1)
.endm
.macro iso_field slot,digits
  ld(A,R,\slot)
  imm(B,\digits)
  invoke(Liso_number)
.endm

Ltemporal_format:
  addr(H,Ltemporal_default_format)
  cmp B,TmToString
  ne 1f
  cmp F,0
  eq 1f
  ld(A,D,-16)
  imm(B,Tag)
  cmp A,B
  eq 1f
  imm(B,ArrTag)
  cmp A,B
  hs 2f
  invoke(Lcallable)
  ne Lthrow_temporal_type
2:
  invoke(Ltemporal_format_settings)
  mov H,A
  ld(B,H,TEMPORAL_OPT_NS)
  cmp B,1
  eq 1f
  keep(H,H)
  invoke(Ltemporal_format_round)
  take(H,B)
  mov R,A
  untag R
1:
  ld(A,R,8)
  cmp A,TmInstantCtor
  ne 1f
  keep(H,H)
  ld(A,H,FMT_ZONE_ID)
  cmp A,0
  eq 2f
  mov A,R
  imm(C,TmInstantCtor)
  invoke(Ltemporal_clone)
  mov R,C
  ld(H,SP,0)
  ld(A,H,FMT_ZONE_ID)
  invoke(Ltemporal_zone_like)
2:
  ld(A,R,136)
  ld(B,R,TEMPORAL_OFFSET)
  plus(A,B)
  invoke(Ltemporal_split)
  take(H,B)
1:
  imm(B,224)
  invoke(Lallocate_object)
  keep(C,H)
  mov E,C
  ld(G,R,8)
  cmp G,TmDuration
  eq Lduration_format
  cmp G,TmTime
  eq Liso_time
  ld(A,R,TEMPORAL_CAL)
  untag A
  addr(B,Liso_calendar)
  cmp A,B
  ne 5f
  ld(A,H,FMT_CAL)
  cmp A,2
  hs 5f
  cmp G,TmMonthDay
  eq 4f
5:
  ld(A,R,TEMPORAL_Y)
  calendar_const B,9999
  cmp A,B
  hi 1f
  imm(B,4)
  jump 3f
1:
  cmp A,0
  negv 2f
  iso_char 43
  jump 1f
2:
  iso_char 45
  imm(B,0)
  minus(B,A)
  mov A,B
1:
  imm(B,6)
3:
  invoke(Liso_number)
  iso_char 45
4:
  iso_field TEMPORAL_M,2
  cmp G,TmYearMonth
  ne 5f
  ld(A,R,TEMPORAL_CAL)
  untag A
  addr(B,Liso_calendar)
  cmp A,B
  ne 5f
  ld(A,H,FMT_CAL)
  cmp A,2
  lo Liso_end
5:
  iso_char 45
  iso_field TEMPORAL_D,2
  cmp G,TmYearMonth
  eq Liso_end
  cmp G,TmDate
  eq Liso_end
  cmp G,TmMonthDay
  eq Liso_end
  iso_char 84
Liso_time:
  iso_field TEMPORAL_H,2
  iso_char 58
  iso_field TEMPORAL_MIN,2
  ld(B,H,FMT_DIGITS)
  imm(C,-2)
  cmp B,C
  eq Liso_suffix
  iso_char 58
  iso_field TEMPORAL_SEC,2
  ld(A,R,TEMPORAL_MS)
  calendar_mul A,1000
  ld(B,R,TEMPORAL_US)
  plus(A,B)
  calendar_mul A,1000
  ld(B,R,TEMPORAL_NS)
  plus(A,B)
  invoke(Liso_fraction)
Liso_suffix:
  cmp G,TmInstantCtor
  ne 1f
  ld(B,H,FMT_ZONE_ID)
  cmp B,0
  ne 3f
  iso_char 90
  jump Liso_end
1:
  cmp G,TmZoned
  ne Liso_end
  ld(B,H,FMT_OFFSET)
  cmp B,1
  eq 4f
3:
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
  calendar_const C,30000
  plus(A,C)
  calendar_div 60000
  calendar_div 60
  keep(C,C)
  imm(B,2)
  invoke(Liso_number)
  iso_char 58
  take(A,B)
  imm(B,2)
  invoke(Liso_number)
4:
  cmp G,TmInstantCtor
  eq Liso_end
  ld(A,H,FMT_ZONE)
  cmp A,1
  eq Liso_end
  iso_char 91
  cmp A,2
  ne 4f
  iso_char 33
4:
  ld(A,R,TEMPORAL_ZONE)
  untag A
1:
  byte(c,A,0)
  cmp C,0
  eq 2f
  put(c,E,0)
  plus(A,1)
  plus(E,1)
  jump 1b
2:
  iso_char 93
Liso_end:
  ld(B,SP,8)
  ld(A,B,FMT_CAL)
  cmp A,1
  eq 4f
  ld(B,R,8)
  cmp B,TmDuration
  eq 4f
  cmp B,TmInstantCtor
  eq 4f
  cmp B,TmTime
  eq 4f
  ld(B,R,TEMPORAL_CAL)
  untag B
  cmp A,0
  ne 1f
  addr(D,Liso_calendar)
  cmp D,B
  eq 4f
1:
  iso_char 91
  cmp A,2
  ne 1f
  iso_char 33
1:
  iso_char 117
  iso_char 45
  iso_char 99
  iso_char 97
  iso_char 61
2:
  byte(c,B,0)
  cmp C,0
  eq 3f
  put(c,E,0)
  plus(E,1)
  plus(B,1)
  jump 2b
3:
  iso_char 93
4:
  imm(C,0)
  put(c,E,0)
  take(A,B)
  jump Lreturn_string

Liso_fraction:
  entry
  ld(B,SP,24)
  ld(B,B,FMT_DIGITS)
  cmp B,0
  eq 2f
  negv 3f
  keep(B,B)
  iso_char 46
  imm(B,9)
  invoke(Liso_number)
  take(B,C)
  minus(E,9)
  plus(E,B)
  leave
3:
  cmp A,0
  eq 2f
  iso_char 46
  imm(B,9)
  invoke(Liso_number)
1:
  byte(c,E,-1)
  cmp C,48
  ne 2f
  minus(E,1)
  jump 1b
2:
  leave

Lduration_units: .ascii "YMWDHM"
.p2align 2
Lduration_format:
  ld(B,R,112)
  cmp B,0
  negv 1f
  jump 2f
1:
  iso_char 45
2:
  iso_char 80
  imm(H,0)
  imm(G,0)
3:
  mov D,H
  shlq(D,3)
  plus(D,R)
  ld(A,D,32)
  cmp A,0
  eq 6f
  negv 4f
  jump 5f
4:
  imm(B,0)
  minus(B,A)
  mov A,B
5:
  cmp H,4
  lo 5f
  cmp G,0
  ne 5f
  iso_char 84
  imm(G,1)
5:
  imm(B,1)
  invoke(Liso_number)
  addr(D,Lduration_units)
  plus(D,H)
  byte(c,D,0)
  put(c,E,0)
  plus(E,1)
6:
  plus(H,1)
  cmp H,6
  lo 3b
  ld(A,R,120)
  ld(H,R,128)
  ld(B,R,80)
  plus(A,B)
  mov D,A
  bits(D,H)
  cmp D,0
  ne 7f
  ld(B,SP,8)
  ld(B,B,FMT_DIGITS)
  cmp B,-1
  ne 7f
  ld(B,R,112)
  cmp B,0
  ne Liso_end
7:
  cmp G,0
  ne 7f
  iso_char 84
7:
  ld(B,R,112)
  cmp B,0
  negv 8f
  jump 9f
8:
  imm(B,0)
  minus(B,A)
  mov A,B
  imm(B,0)
  minus(B,H)
  mov H,B
9:
  imm(B,1)
  invoke(Liso_number)
  mov A,H
  invoke(Liso_fraction)
  iso_char 83
  jump Liso_end

Ltemporal_input:
  cmp F,0
  eq Lthrow_temporal_type
  ld(A,D,-16)
  imm(H,Tag)
  cmp F,2
  lo 1f
  ld(H,D,-32)
1:
  invoke(Ltemporal_from_options)
  leave

Ltemporal_disambiguation: .asciz "disambiguation"
Ltemporal_disambiguations: .asciz "compatible","earlier","later","reject",""
Ltemporal_offsets: .asciz "reject","prefer","use","ignore",""
.p2align 2

// Read options after field conversion and before calendar validation.
// Bits 0-1 select disambiguation, 2-3 offset handling, 4 overflow.
Ltemporal_input_options:
  entry
  ld(B,R,8)
  cmp B,TmDuration
  eq 5f
  cmp B,TmInstantCtor
  eq 5f
  imm(C,Tag)
  cmp A,C
  eq 1f
  imm(C,ArrTag)
  cmp A,C
  hs 1f
  keep(A,E)
  invoke(Lcallable)
  ne Lthrow_temporal_type
  take(A,E)
  ld(B,R,8)
1:
  cmp B,TmZoned
  ne 4f
  imm(C,0)
  cmp E,0
  eq 2f
  imm(C,4)
2:
  keep(A,C)
  addr(B,Ltemporal_disambiguation)
  invoke(Ltemporal_option)
  imm(B,Tag)
  cmp A,B
  eq 2f
  addr(B,Ltemporal_disambiguations)
  invoke(Ltemporal_choice)
  ld(C,SP,8)
  plus(C,A)
  st(C,SP,8)
2:
  ld(A,SP,0)
  addr(B,Ltemporal_offset_name)
  invoke(Ltemporal_option)
  imm(B,Tag)
  cmp A,B
  eq 3f
  addr(B,Ltemporal_offsets)
  invoke(Ltemporal_choice)
  shlq(A,2)
  ld(C,SP,8)
  mask(C,3)
  plus(C,A)
  st(C,SP,8)
3:
  take(A,C)
  keep(C,C)
  invoke(Ltemporal_overflow)
  take(C,D)
  shlq(A,4)
  plus(A,C)
  leave
4:
  invoke(Ltemporal_overflow)
  shlq(A,4)
  leave
5:
  imm(A,0)
  leave

Ltemporal_compare:
  cmp F,2
  lo Lthrow_temporal_type
  cmp C,TmDuration
  eq Lduration_compare
  keep(D,C)
  ld(A,D,-16)
  invoke(Ltemporal_from)
  take(D,C)
  mov R,A
  untag R
  ld(A,D,-32)
  imm(B,TmCompare)
  jump Ltemporal_compare_pair
Ltemporal_equals:
  cmp F,0
  eq Lthrow_temporal_type
  ld(A,D,-16)
Ltemporal_compare_pair:
  keep(B,C)
  invoke(Ltemporal_from)
  take(G,C)
  untag A
  cmp G,TmEquals
  ne 1f
  cmp C,TmInstantCtor
  eq 1f
  cmp C,TmTime
  eq 1f
  ld(D,A,TEMPORAL_CAL)
  ld(E,R,TEMPORAL_CAL)
  cmp D,E
  ne Lreturn_false
  cmp C,TmZoned
  ne 1f
  keep(A,C)
  invoke(Ltemporal_zone_key)
  mov D,A
  mov A,R
  invoke(Ltemporal_zone_key)
  cmp A,D
  take(A,C)
  ne Lreturn_false
1:
  imm(B,32)
  imm(D,104)
  cmp C,TmInstantCtor
  lo 1f
  ld(E,R,136)
  ld(F,A,136)
  cmp E,F
  ne 5f
  imm(B,88)
  jump 3f
1:
  cmp C,TmTime
  ne 2f
  imm(B,56)
  jump 3f
2:
  cmp C,TmDateTime
  eq 3f
  imm(D,56)
3:
  mov E,R
  plus(E,B)
  ld(E,E,0)
  mov F,A
  plus(F,B)
  ld(F,F,0)
  cmp E,F
  ne 5f
  plus(B,8)
  cmp B,D
  lo 3b
  cmp G,TmEquals
  eq Lreturn_true
  imm(A,0)
  leave
5:
  negv 6f
  imm(A,1)
  jump 7f
6:
  imm(A,-1)
7:
  cmp G,TmEquals
  eq Lreturn_false
  jump Ltemporal_number

Ltemporal_from:
  imm(H,Tag)
Ltemporal_from_options:
  entry
  imm(B,StrTag)
  cmp A,B
  hs 1f
  invoke(Lcallable)
  ne Lthrow_temporal_type
  jump 3f
1:
  imm(B,ArrTag)
  cmp A,B
  lo 2f
  imm(B,ObjTag)
  cmp A,B
  lo 3f
  mov D,A
  untag D
  ld(B,D,8)
  cmp B,C
  eq 1f
  cmp C,TmInstantCtor
  ne 1f
  cmp B,TmZoned
  ne 3f
1:
  cmp B,C
  eq 1f
  cmp B,TmZoned
  ne 4f
  cmp C,TmDateTime
  ls 1f
  cmp C,TmInstantCtor
  eq 1f
  jump 3f
4:
  cmp B,TmDateTime
  ne 5f
  cmp C,TmTime
  eq 1f
  cmp C,TmDate
  eq 1f
  jump 3f
5:
  cmp B,TmDate
  ne 3f
  cmp C,TmDateTime
  ne 3f
1:
  keep(H,B)
  mov A,D
  invoke(Ltemporal_clone)
  mov R,C
  take(A,E)
  cmp E,TmDate
  ne 4f
  imm(B,0)
  st(B,R,TEMPORAL_H)
  st(B,R,TEMPORAL_MIN)
  st(B,R,TEMPORAL_SEC)
  st(B,R,TEMPORAL_MS)
  st(B,R,TEMPORAL_US)
  st(B,R,TEMPORAL_NS)
4:
  imm(E,0)
  invoke(Ltemporal_input_options)
  jump Ltemporal_result
2:
  keep(A,H)
  invoke(Ltemporal_new)
  mov R,C
  take(A,H)
  st(H,R,TEMPORAL_EPOCH)
  jump Ltemporal_parse
3:
  cmp C,TmInstantCtor
  ne Ltemporal_bag
  imm(B,2)
  invoke(Lto_primitive)
  invoke(Lis_symbol)
  eq Lthrow_temporal_type
  invoke(Lto_text)
  imm(B,StrTag)
  bits(A,B)
  imm(C,TmInstantCtor)
  imm(H,Tag)
  jump 2b

#include "temporal_iso_parse.inc"
#include "temporal_iso_fields.inc"

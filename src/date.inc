Ldate_init:
  entry
  tag_object A,C
  st(A,S,DATE_PROTO)
  addr(G,Ldate_methods)
  addr(H,Ldate_methods_end)
1:
  ld(E,G,0)
  mask(E,65535)
  plus(G,5)
  imm(A,Tag)
  bits(A,E)
  mov B,G
  invoke(Ladd_property)
  imm(E,CONFIG+WRITABLE)
  st(E,D,24)
  invoke(Lskip_name)
  cmp G,H
  lo 1b
  proto_method Ldate_gmt,NativeRef+DateRFC
  literal Tag+NativeRef+DatePrimitive
  tagged B,Primitive
  invoke(Ladd_property)
  imm(E,CONFIG)
  st(E,D,24)
  leave

  js_text Ldate_gmt,"toGMTString"
  js_text Ldate_invalid_text,"Invalid Date"
  js_text Ldate_iso_key,"toISOString"
.p2align 2

Ldate_construct:
  mov F,A
  mov D,R
  imm(C,DateCtor)
  invoke(Ldate_fields)
  mov D,R
  leave

// B is the zone name or null for local time. A nonzero C throws when the heap is full.
Lload_zone:
  entry
  ld(R,S,HEAP)
  plus(R,7)
  mask(R,-8)
  calendar_const D,ZONE_BYTES
  plus(D,R)
  mov E,S
  plus(E,SCRIPT_SIZE)
  cmp D,E
  ls 1f
  cmp C,0
  ne Lthrow_limit
  imm(A,0)
  leave
1:
  mov A,R
  system(js_zone_file)
  cmp A,0
  eq 2f
  plus(A,R)
  st(A,S,HEAP)
  mov A,R
2:
  leave

// Open the cache of dates once per script run. This reads the host time zone.
// Out: C = the cache, or -1 if the heap is full.
// Clobbers: D..H, T
// Preserves: A, B
Ldate_open:
  entry
  keep(A,B)
  ld(R,S,HEAP)
  plus(R,7)
  mask(R,-8)
  mov D,R
  plus(D,DATE_CACHE_SIZE)
  mov E,S
  plus(E,SCRIPT_SIZE)
  imm(C,-1)
  cmp D,E
  hi 1f
  st(D,S,HEAP)
  imm(B,Tag)
  .irp field,DATE_LOCAL,DATE_UTC,DATE_OFFSET,DATE_LOCAL+DATE_ENTRY_DAY,DATE_UTC+DATE_ENTRY_DAY
    st(B,R,\field)
  .endr
#if defined(__aarch64__) || (!defined(LJS_VM_NOJIT) && !defined(LJS_VM_NOOPT))
  addr(B,Ldate_refresh)
  st(B,R,DATE_REFRESH)
#endif
  imm(B,DATE_INVALID)
  st(B,R,DATE_SPAN_START)
  st(B,R,DATE_SPAN_END)
  imm(B,0)
  imm(C,0)
  invoke(Lload_zone)
  st(A,R,DATE_FILE)
  mov C,R
1:
  st(C,S,DATE_ZONE)
  take(A,B)
  leave

// The offset of the host time zone.
// In: A = instant or wall time in milliseconds, B = 0 or 1 for wall time
// Out: A = offset in milliseconds
// Clobbers: B..H, T
Ldate_timezone:
  ld(C,S,DATE_ZONE)
  cmp C,0
  ne 1f
  entry
  invoke(Ldate_open)
  invoke(Ldate_timezone)
  leave
1:
  cmp C,-1
  eq Ldate_host_offset
  cmp B,0
  ne Ldate_wall_offset
Ldate_instant_offset:
  ld(D,C,DATE_SPAN_START)
  cmp A,D
  negv 1f
  ld(D,C,DATE_SPAN_END)
  cmp A,D
  negv Ldate_span_offset
1:
  ld(D,C,DATE_FILE)
  jz(D,Ldate_host_offset)
  entry
  mov R,C
  keep(A,A)
  mov B,D
  invoke(Ltemporal_zone_search)
  take(D,E)
  st(A,R,DATE_SPAN_SHIFT)
  // C counts the changes up to the instant. Only the table of the file knows
  // what applies before its first change, and what follows the last one.
  ld(F,R,DATE_FILE)
  mov G,C
  shlq(G,4)
  plus(G,B)
  imm(E,DATE_INVALID)
  cmp C,0
  ne 2f
  cmp B,F
  eq 3f
  mov E,D
  jump 3f
2:
  ld(E,G,64)
3:
  st(E,R,DATE_SPAN_START)
  ld(E,B,0)
  cmp C,E
  hs 4f
  ld(E,G,80)
  jump 6f
4:
  ld(E,B,72)
  cmp B,F
  eq 6f
  mov E,D
  plus(E,1)
6:
  st(E,R,DATE_SPAN_END)
  leave
Ldate_span_offset:
  ld(A,C,DATE_SPAN_SHIFT)
  ret

// A wall time a day or more away from both ends of the span has its offset.
Ldate_wall_offset:
  entry
  mov R,A
  keep(C,C)
  invoke(Ldate_instant_offset)
  take(C,D)
  ld(B,C,DATE_FILE)
  jz(B,2f)
  calendar_const D,86400000
  mov E,R
  minus(E,D)
  ld(F,C,DATE_SPAN_START)
  cmp E,F
  negv 1f
  mov E,R
  plus(E,D)
  ld(F,C,DATE_SPAN_END)
  cmp E,F
  negv 3f
1:
  mov A,R
  imm(H,0)
  invoke(Ltemporal_wall_offset)
3:
  leave
2:
  mov A,R
  imm(B,1)
  system(js_timezone)
  leave

Ldate_host_offset:
  entry
  system(js_timezone)
  leave

// In: A = receiver
// Out: A = its time value, C = the cache of dates or -1
// Clobbers: B, D..H, T
// Preserves: P, K, J, S, R
Ldate_time:
  mov B,A
  shrq(B,48)
  imm(D,ObjTag>>48&65535)
  cmp B,D
  ne Lthrow_not_date
  untag A
  ld(B,A,8)
  cmp B,DateCtor
  ne Lthrow_not_date
  ld(A,A,32)
  ld(C,S,DATE_ZONE)
  jz(C,1f)
  ret
1:
  entry
  invoke(Ldate_open)
  leave

// In: A = receiver, E = 2 * field, plus 1 for UTC. The frame of Ldispatch is open.
Ldate_getter:
  keep(E,E)
  invoke(Ldate_time)
  take(E,F)
  cmp C,-1
  ne 2f
  minus(SP,DATE_UTC)
  mov G,SP
  imm(B,Tag)
  st(B,G,DATE_ENTRY_DAY)
  jump 4f
2:
  mov G,C
  mov F,E
  mask(F,1)
  jz(F,3f)
  plus(G,DATE_UTC)
3:
  ld(B,G,0)
  cmp A,B
  eq 5f
4:
  keep(E,G)
  keep(A,A)
  invoke(Ldate_integer)
  imm(B,DATE_INVALID)
  cmp A,B
  eq 6f
  mask(E,1)
  jnz(E,7f)
  keep(A,A)
  imm(B,0)
  invoke(Ldate_timezone)
  take(B,C)
  plus(A,B)
7:
  ld(B,SP,24)
  plus(B,DATE_FIELDS)
  invoke(Ldate_split_near)
  take(A,B)
  take(E,G)
  st(A,G,0)
5:
  shrq(E,1)
  shlq(E,3)
  plus(G,E)
  ld(A,G,DATE_FIELDS)
  invoke(Ldate_number)
  jump Ldispatch_done
6:
  imm(A,NaNValue)
  jump Ldispatch_done

// In: A = receiver. The frame of Ldispatch is open.
Ldate_offset_getter:
  invoke(Ldate_time)
  invoke(Ldate_integer)
  imm(B,DATE_INVALID)
  cmp A,B
  eq 6b
  imm(B,0)
  invoke(Ldate_timezone)
  invoke(Ldate_offset_minutes)
  jump Ldispatch_done

// In: A = offset in milliseconds
// Out: A = result of getTimezoneOffset
// Clobbers: B, v0, v1
Ldate_offset_minutes:
  mov B,A
  imm(A,0)
  minus(A,B)
  imm(B,60000)
#ifdef __aarch64__
  scvtf d0,A
  scvtf d1,B
  fdiv d0,d0,d1
#else
  cvtsi2sd xmm0,A
  cvtsi2sd xmm1,B
  divsd xmm0,xmm1
#endif
  fpout(A)
  ret

Ldate_native:
  mov E,C
  minus(E,DateGet)
  cmp E,DateOffset-DateGet
  lo Ldate_getter
  eq Ldate_offset_getter
  cmp C,DateCtor
  eq 1f
  cmp C,DateNow
  ne 2f
1:
  keep(C,C)
  system(js_now)
  invoke(Ldate_number)
  take(C,D)
  cmp C,DateNow
  eq Ldispatch_done
  imm(B,DateLocalString)
  invoke(Ldate_local_text)
  jump Ldispatch_done
2:
  cmp C,DatePrimitive
  ne 3f
  invoke(Ldate_hint)
  jump Ldispatch_done
3:
  cmp C,DateJSON
  ne 4f
  invoke(Ldate_json)
  jump Ldispatch_done
4:
  invoke(Ldate_fields)
  jump Ldispatch_done

Ldate_hint:
  entry
  imm(B,ObjTag)
  cmp A,B
  lo Lthrow_not_date
  mov R,A
  cmp F,0
  eq Lthrow_no_hint
  ld(A,D,-16)
  imm(B,StrTag)
  cmp A,B
  lo Lthrow_hint
  imm(B,ArrTag)
  cmp A,B
  hs Lthrow_hint
  keep(A,R)
  string_key Lnumber_type
  invoke(Lstring_compare)
  cmp A,0
  take(A,R)
  eq 1f
  keep(A,R)
  string_key Lstring_type
  invoke(Lstring_compare)
  cmp A,0
  take(A,R)
  eq 2f
  string_key Ldefault_hint
  invoke(Lstring_compare)
  cmp A,0
  ne Lthrow_hint_lost
2:
  imm(B,2)
  jump Lordinary_primitive
1:
  imm(B,1)
  jump Lordinary_primitive

Ldate_json:
  entry
  mov R,A
  imm(B,1)
  invoke(Lto_primitive)
  imm(B,Tag)
  cmp A,B
  hs 1f
  shlq(A,1)
  imm(B,0xffe0000000000000)
  cmp A,B
  lo 1f
  literal Tag+1
  leave
1:
  addr(A,Ldate_iso_key)
  imm(B,StrTag)
  bits(A,B)
  mov B,R
  imm(C,At)
  invoke(Lbinary)
  keep(A,R)
  mov B,SP
  imm(A,0)
  invoke(Ldispatch)
  plus(SP,16)
  leave

// Date fields are year, zero-based month, day, hour, minute, second,
// millisecond and weekday. Keep time arithmetic signed until TimeClip.
Ldate_fields:
  entry
  minus(SP,128)
  check_stack
  mov R,SP
  st(C,R,72)
  st(D,R,80)
  st(F,R,88)
  imm(B,0)
  st(B,R,0)
  st(B,R,8)
  st(B,R,24)
  st(B,R,32)
  st(B,R,40)
  st(B,R,48)
  st(B,R,64)
  st(B,R,96)
  st(B,R,112)
  imm(E,1)
  st(E,R,16)
  imm(E,7)
  st(E,R,104)
  cmp C,DateParse
  eq Ldate_parse_arg
  cmp C,DateUTC
  eq Ldate_change
  cmp C,DateCtor
  ne Ldate_receiver
  cmp F,2
  hs Ldate_change
  cmp F,0
  ne 1f
  system(js_now)
  jump Ldate_done
1:
  ld(A,D,-16)
  mov B,A
  shrq(B,48)
  imm(E,0xfffd)
  cmp B,E
  ne 1f
  mov B,A
  untag B
  ld(C,B,8)
  cmp C,DateCtor
  ne 1f
  ld(A,B,32)
  jump Ldate_box
1:
  imm(B,0)
  invoke(Lto_primitive)
  mov B,A
  shrq(B,48)
  imm(C,0xfffa)
  cmp B,C
  eq Ldate_parse
  jump Ldate_single
Ldate_parse_arg:
  cmp F,0
  eq Ldate_bad
  ld(A,D,-16)
  imm(C,Template)
  invoke(Lunary)
  jump Ldate_parse

Ldate_receiver:
  mov B,A
  shrq(B,48)
  imm(E,0xfffd)
  cmp B,E
  ne Lthrow_not_date
  untag A
  ld(E,A,8)
  cmp E,DateCtor
  ne Lthrow_not_date
  st(A,R,64)
  cmp C,DateSetTime
  ne 1f
  cmp F,0
  eq Ldate_bad
  ld(A,D,-16)
Ldate_single:
  invoke(Lto_number)
  invoke(Ldate_integer)
  jump Ldate_done
1:
  ld(A,A,32)
  cmp C,DateInstant
  ne 3f
  invoke(Ldate_integer)
  imm(B,DATE_INVALID)
  cmp A,B
  eq Lthrow_time
  invoke(Linstant_from_ms)
  jump Ldate_return
3:
  cmp C,DateDayString
  lo 1f
  cmp C,DateLocale
  hs 2f
  mov B,C
  invoke(Ldate_local_text)
  jump Ldate_return
2:
  ld(D,R,80)
  ld(F,R,88)
  invoke(Lintl_date_local)
  jump Ldate_return
1:
  invoke(Ldate_integer)
  st(A,R,120)
  ld(G,R,72)
  imm(B,DATE_INVALID)
  cmp A,B
  ne 2f
  cmp G,DateISO
  eq Lthrow_time
  cmp G,DateRFC
  ne 1f
  addr(A,Ldate_invalid_text)
  imm(B,StrTag)
  bits(A,B)
  jump Ldate_return
1:
  cmp G,DateSet
  lo Ldate_bad
  cmp G,DateGetYear
  eq Ldate_bad
  cmp G,DateSet+1
  ls Ldate_select
  cmp G,DateSetYear
  eq Ldate_select
  st(B,R,112)
  jump Ldate_select
2:
  cmp G,DateISO
  hs 4f
  cmp G,DateGetYear
  hs 2f
  mov E,G
  minus(E,DateSet)
  mask(E,1)
  cmp E,0
  ne 4f
2:
  imm(B,0)
  invoke(Ldate_timezone)
  ld(B,R,120)
  plus(A,B)
4:
  mov B,R
  invoke(Ldate_split)
  ld(G,R,72)
  cmp G,DateISO
  hs Ldate_format
  cmp G,DateGetYear
  ne Ldate_select
  ld(A,R,0)
  minus(A,1900)
  jump Ldate_output

Ldate_select:
  cmp G,DateSetYear
  ne 2f
  imm(E,1)
  st(E,R,104)
  jump Ldate_change
2:
  minus(G,DateSet)
  shrq(G,1)
  st(G,R,96)
  cmp G,3
  hs Ldate_change
  imm(E,3)
  st(E,R,104)
Ldate_change:
  invoke(Ldate_field_numbers)
  ld(F,R,88)
  cmp F,0
  eq Ldate_bad
1:
  ld(D,R,80)
  minus(D,16)
  st(D,R,80)
  ld(A,D,0)
  invoke(Lto_number)
  ld(E,R,96)
  cmp E,2
  lo 4f
  argfp(A)
#ifdef __aarch64__
  frintz d0,d0
#else
  roundsd xmm0,xmm0,3
#endif
  fpout(A)
  jump 2f
4:
  invoke(Ldate_integer)
  imm(B,DATE_INVALID)
  cmp A,B
  ne 2f
  st(A,R,112)
2:
  ld(E,R,96)
  mov G,E
  shlq(G,3)
  plus(G,R)
  st(A,G,0)
  plus(E,1)
  st(E,R,96)
  ld(B,R,104)
  cmp E,B
  hs 3f
  ld(F,R,88)
  minus(F,1)
  st(F,R,88)
  cmp F,0
  ne 1b
3:
  ld(A,R,112)
  cmp A,0
  ne Ldate_bad
  ld(G,R,72)
  cmp G,DateSetYear
  eq 4f
  cmp G,DateSet
  hs 5f
4:
  ld(A,R,0)
  cmp A,99
  hi 5f
  plus(A,1900)
  st(A,R,0)
5:
  invoke(Ldate_make)
  ld(G,R,72)
  cmp G,DateUTC
  eq Ldate_done
  cmp G,DateCtor
  eq Ldate_local
  cmp G,DateSetYear
  eq Ldate_local
  minus(G,DateSet)
  mask(G,1)
  cmp G,0
  ne Ldate_done
Ldate_local:
  imm(B,DATE_INVALID)
  cmp A,B
  eq Ldate_bad
  keep(A,R)
  imm(B,1)
  invoke(Ldate_timezone)
  take(B,R)
  minus(B,A)
  mov A,B
Ldate_done:
  calendar_const D,100000000
  calendar_mul D,86400000
  mov C,A
  cmp C,0
  negv 1f
  jump 2f
1:
  imm(C,0)
  minus(C,A)
2:
  cmp C,D
  hi Ldate_bad
Ldate_output:
  invoke(Ldate_number)
  jump Ldate_box
Ldate_bad:
  imm(A,NaNValue)
Ldate_box:
  ld(C,R,72)
  cmp C,DateCtor
  ne 1f
  invoke(Lunary)
  jump Ldate_return
1:
  cmp C,DateSet
  lo Ldate_return
  cmp C,DateGetYear
  eq Ldate_return
  cmp C,DateSet+1
  ls 2f
  cmp C,DateSetTime
  hs 2f
  ld(E,R,120)
  imm(B,DATE_INVALID)
  cmp E,B
  eq Ldate_return
2:
  ld(C,R,64)
  st(A,C,32)
Ldate_return:
  plus(SP,128)
  leave

Ldate_integer:
  mov D,A
  shlq(D,1)
  imm(T,0x4360)
  shlq(T,49)
  cmp D,T
  hs 1f
  argfp(A)
#ifdef __aarch64__
  fcvtzs A,d0
#else
  cvttsd2si A,xmm0
#endif
  ret
1:
  imm(A,DATE_INVALID)
  ret
Ldate_number:
#ifdef __aarch64__
  scvtf d0,A
#else
  cvtsi2sd xmm0,A
#endif
  fpout(A)
  ret

// Split a time into the fields of Ldate_fields, in this order.
// In: A = milliseconds, B = fields
// Clobbers: A..H, T
Ldate_split:
  entry
  mov R,B
  calendar_floor 86400000
  invoke(Ldate_split_time)
  invoke(Ldate_split_day)
  leave

// The same for an entry of the cache, which knows the day of its fields.
Ldate_split_near:
  entry
  mov R,B
  calendar_floor 86400000
  invoke(Ldate_split_time)
  ld(C,R,DATE_ENTRY_DAY-DATE_FIELDS)
  cmp A,C
  eq 1f
  st(A,R,DATE_ENTRY_DAY-DATE_FIELDS)
  invoke(Ldate_split_day)
1:
  leave

// In: C = millisecond of the day, R = fields
// Clobbers: B, C, D, T
// Preserves: A
Ldate_split_time:
  mov B,A
  mov A,C
  calendar_div 1000
  st(C,R,48)
  calendar_div 60
  st(C,R,40)
  calendar_div 60
  st(C,R,32)
  st(A,R,24)
  mov A,B
  ret

// In: A = days since 1970-01-01, R = fields
// Clobbers: A..H, T
Ldate_split_day:
  entry
  mov B,A
  plus(A,4)
  calendar_floor 7
  st(C,R,56)
  mov A,B
  invoke(Lcivil_from_days)
  minus(B,1)
  st(A,R,0)
  st(B,R,8)
  st(C,R,16)
  leave

// Keep enough headroom for normalizing overflow in adjacent fields.
.macro date_check reg,shift
  mov T,\reg
  shrq(T,\shift)
  plus(T,1)
  cmp T,1
  ls 992f
  imm(D,-1)
  shrq(D,\shift)
  plus(D,1)
  cmp T,D
  ne Ldate_join_overflow
992:
.endm
Ldate_field_numbers:
  mov E,R
  plus(E,16)
  imm(F,5)
1:
  ld(A,E,0)
#ifdef __aarch64__
  scvtf d0,A
  str d0,[E]
#else
  cvtsi2sd xmm0,A
  movsd qword ptr [E],xmm0
#endif
  plus(E,8)
  minus(F,1)
  cmp F,0
  ne 1b
  ret

Ldate_join:
  entry
  invoke(Ldate_field_numbers)
  invoke(Ldate_make)
  leave
Ldate_make:
  entry
  ld(A,R,8)
  calendar_floor 12
  mov B,C
  plus(B,1)
  ld(C,R,0)
  plus(A,C)
  date_check A,24
  imm(C,1)
  invoke(Ldays_from_civil)
  minus(A,1)
  // MakeDay and MakeTime are rounded separately before their final sum.
  calendar_const B,86400000
  calendar_const C,3600000
  imm(D,60000)
  imm(E,1000)
#ifdef __aarch64__
  scvtf d0,A
  ldr d1,[R,16]
  fadd d0,d0,d1
  scvtf d1,B
  fmul d0,d0,d1
  ldr d1,[R,24]
  scvtf d2,C
  fmul d1,d1,d2
  ldr d2,[R,32]
  scvtf d3,D
  fmul d2,d2,d3
  fadd d1,d1,d2
  ldr d2,[R,40]
  scvtf d3,E
  fmul d2,d2,d3
  fadd d1,d1,d2
  ldr d2,[R,48]
  fadd d1,d1,d2
  fadd d0,d0,d1
#else
  cvtsi2sd xmm0,A
  addsd xmm0,[R+16]
  cvtsi2sd xmm1,B
  mulsd xmm0,xmm1
  cvtsi2sd xmm1,C
  mulsd xmm1,[R+24]
  cvtsi2sd xmm2,D
  mulsd xmm2,[R+32]
  addsd xmm1,xmm2
  cvtsi2sd xmm2,E
  mulsd xmm2,[R+40]
  addsd xmm1,xmm2
  addsd xmm1,[R+48]
  addsd xmm0,xmm1
#endif
  fpout(A)
  invoke(Ldate_integer)
  leave
Ldate_join_overflow:
  imm(A,DATE_INVALID)
  leave

#include "date_format.inc"
#include "date_parse.inc"

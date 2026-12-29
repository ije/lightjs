  js_text Lintl_range_begin,"startRange"
  js_text Lintl_range_end,"endRange"
  js_text Lintl_shared,"shared"
  js_text Lintl_source,"source"
  js_text Lintl_dash,"–",1
// The dash of ranges and the sign of equal endpoints by locale.
Lintl_range_dashes:
  .asciz "bg"," – ","bs"," – ","ca","-","da","-","es","-","et","‒","eu","-","fil","-"
  .asciz "fy","-","gu","-","hr"," – ","it","-","ja","～","jv"," – ","ka","-","kea"," – "
  .asciz "ko","~","lij","-","mk"," – ","ml","-","my"," - ","nl","-","oc-ES","-"
  .asciz "pt-PT"," - ","ro"," - ","sk"," – ","sq","-","th","-","to","—","tt","-","vec","-"
  .asciz "vi","-","yue","-","zh","-",""
Lintl_range_signs:
  .asciz "be","≈","bs","≈","de","≈","dsb","≈","eo","≈","et","≈","fr-CA","≈","fr","≃"
  .asciz "hsb","≈","ja","約","ka","≈","lt","∼","mk","≈","nb","ca.","nn","≈","no","ca."
  .asciz "rm","≈","ru","≈","sq","≈","yo","dáàṣì",""
  js_text Lintl_approx,"~"
  js_text Lintl_approx_type,"approximatelySign"
.p2align 2

// An endpoint: its parts, the first ones before the number that are not of a unit,
// those after it up to a unit, and whether there is an exponent.
#define RANGE_BEFORE   8
#define RANGE_AFTER    24
#define RANGE_EXPONENT 40
#define RANGE_PARTS     48

// Partition each endpoint once, then merge matching fields by source.
Lintl_range:
  ld(B,R,112)
  imm(E,Tag)
  cmp A,E
  eq Lthrow_range_missing
  cmp B,E
  eq Lthrow_range_missing
  ld(C,R,104)
  cmp C,IntlDateTime
  ne 1f
  invoke(Lintl_formattable)
  keep(A,B)
  ld(A,R,112)
  invoke(Lintl_formattable)
  st(A,R,112)
  take(A,C)
  cmp B,C
  ne Lthrow_range_kind
  st(B,R,56)
  jump Lintl_range_dates
1:
  ld(B,R,64)
  st(B,R,136)
  ld(C,B,496)
  ld(D,R,104)
  cmp D,IntlNumber
  ne 2f
  jz(C,2f)
  // In many languages the unit of a range has the last plural form.
  keep(A,R)
  mov R,B
  invoke(Lintl_plural_rule)
  byte(c,A,2)
  mov B,R
  take(A,R)
  cmp C,PLURAL_RANGE_LAST
  ls 2f
  minus(SP,INTL_SIZE)
  mov C,SP
  st(C,R,64)
  keep(A,B)
  invoke(Lintl_range_copy)
  take(A,B)
  ld(B,R,64)
  addr(C,Lintl_plural_rules)
  st(C,B,496)
2:
  invoke(Lintl_range_both)
Lintl_range_compare:
  invoke(Lintl_start)
  ld(G,R,0)
  ld(H,R,8)
  ld(A,R,16)
  ld(B,R,24)
  cmp A,B
  ne Lintl_range_distinct
  st(A,R,32)
1:
  ld(A,R,32)
  cmp A,0
  eq 2f
  minus(A,1)
  st(A,R,32)
  ld(A,G,0)
  untag A
  ld(A,A,0)
  ld(A,A,16)
  ld(B,H,0)
  untag B
  ld(B,B,0)
  ld(B,B,16)
  keep(G,H)
  invoke(Lstring_compare)
  take(G,H)
  cmp A,0
  ne Lintl_range_distinct
  plus(G,8)
  plus(H,8)
  jump 1b
2:
  addr(A,Lintl_shared)
  st(A,R,120)
  ld(A,R,104)
  cmp A,IntlNumber
  ne 3f
  // Equal endpoints have the plural form of their number.
  ld(A,R,136)
  st(A,R,64)
  ld(A,R,112)
  invoke(Lintl_range_parts)
  st(A,R,0)
  st(B,R,16)
  invoke(Lintl_start)
  // The sign follows a unit before the number.
  minus(SP,RANGE_PARTS)
  ld(A,R,0)
  ld(B,R,16)
  mov C,SP
  invoke(Lintl_range_layout)
  ld(G,R,0)
  ld(H,SP,RANGE_BEFORE)
  invoke(Lintl_range_write)
  ld(A,R,64)
  addr(B,Lintl_range_signs)
  invoke(Lintl_local_entry)
  jnz(B,31f)
  addr(A,Lintl_approx)
31:
  addr(B,Lintl_approx_type)
  invoke(Lintl_emit)
  ld(H,R,16)
  ld(A,SP,RANGE_BEFORE)
  minus(H,A)
  plus(SP,RANGE_PARTS)
  jump 32f
3:
  ld(G,R,0)
  ld(H,R,16)
32:
  invoke(Lintl_range_write)
  jump Lintl_finish

// Compare the dates of both endpoints, because hidden fields can differ.
// R+40 collects the difference: 1 for the day, 2 for the month, 4 for the year.
// R+56 is the type of the endpoints.
Lintl_range_dates:
  st(A,R,128)
  ld(B,R,64)
  st(B,R,136)
  minus(SP,INTL_SIZE)
  check_stack
  mov A,SP
  st(A,R,64)
  invoke(Lintl_range_copy)
  ld(C,R,56)
  imm(A,0)
  st(A,R,40)
  cmp C,TmTime
  eq Lintl_range_times
  jnz(C,1f)
  // Times of the same day have equal dates.
  imm(B,1)
  invoke(Lintl_range_near)
  jnz(A,Lintl_range_times)
1:
  ld(B,R,64)
  imm(A,INTL_weekday)
  imm(D,INTL_formatMatcher)
  invoke(Lintl_range_clear)
  st(C,B,INTL_dateStyle)
  st(C,B,INTL_timeStyle)
  st(C,B,INTL_hour12)
  addr(A,Lintl_numeric)
  imm(E,StrTag)
  bits(A,E)
  st(A,B,INTL_year)
  st(A,B,INTL_month)
  st(A,B,INTL_day)
  addr(A,Lintl_short)
  bits(A,E)
  st(A,B,INTL_era)
  imm(A,0)
  st(A,B,488)
  ld(A,R,128)
  invoke(Lintl_range_both)
  ld(A,R,16)
  ld(B,R,24)
  cmp A,B
  eq 1f
  imm(C,7)
  st(C,R,40)
  jump 5f
1:
  ld(A,R,16)
  cmp A,0
  eq 5f
  imm(A,-1)
  invoke(Lintl_range_common)
  mov C,A
  ld(A,R,16)
  minus(A,1)
  st(A,R,16)
  st(A,R,24)
  cmp C,0
  ne 1b
  shlq(A,3)
  ld(B,R,0)
  plus(A,B)
  ld(A,A,0)
  untag A
  ld(A,A,0)
  ld(A,A,0)
  ld(A,A,16)
  untag A
  imm(C,1)
  addr(B,Lintl_fields_day)
  cmp A,B
  eq 3f
  imm(C,2)
  addr(B,Lintl_fields_month)
  cmp A,B
  eq 3f
  imm(C,4)
3:
  ld(B,R,40)
  bits(B,C)
  st(B,R,40)
  jump 1b
5:
  // Show the larger fields that differ and that the options leave out.
  ld(B,R,136)
  invoke(Lintl_range_copy)
  ld(B,R,64)
  ld(D,R,40)
  cmp D,0
  eq 9f
  imm(E,Tag)
  ld(A,B,INTL_dateStyle)
  cmp A,E
  ne 9f
  addr(F,Lintl_numeric)
  imm(A,StrTag)
  bits(F,A)
  ld(A,B,INTL_timeStyle)
  cmp A,E
  ne 6f
  ld(A,B,INTL_dayPeriod)
  cmp A,E
  ne 6f
  ld(A,B,INTL_hour)
  cmp A,E
  ne 6f
  ld(A,B,INTL_minute)
  cmp A,E
  ne 6f
  ld(A,B,INTL_second)
  cmp A,E
  ne 6f
  ld(A,B,INTL_fractionalSecondDigits)
  cmp A,E
  ne 6f
  ld(A,B,INTL_day)
  cmp A,E
  ne 7f
  ld(A,B,INTL_weekday)
  cmp A,E
  ne 9f
  // Smaller differences than the fields shown do not count.
  mask(D,6)
  ld(A,B,INTL_month)
  cmp A,E
  ne 8f
  mask(D,4)
  jump 8f
6:
  // A time without a date gets a full date.
  ld(A,B,INTL_day)
  cmp A,E
  ne 7f
  st(F,B,INTL_day)
  ld(A,B,INTL_weekday)
  cmp A,E
  ne 7f
  ld(A,B,INTL_month)
  cmp A,E
  ne 7f
  ld(A,B,INTL_year)
  cmp A,E
  ne 7f
  imm(D,7)
7:
  cmp D,2
  lo 9f
  ld(A,B,INTL_month)
  cmp A,E
  ne 1f
  st(F,B,INTL_month)
1:
  cmp D,4
  lo 9f
  ld(A,B,INTL_year)
  cmp A,E
  ne 9f
  st(F,B,INTL_year)
  jump 9f
8:
  st(D,R,40)
9:
  ld(A,R,40)
  jz(A,Lintl_range_times)
  ld(B,R,64)
  invoke(Lintl_range_style)
  // The patterns of ICU for intervals do not tell the digits of minutes.
  imm(A,1)
  st(A,B,INTL_ranged)
  imm(A,0)
  st(A,B,INTL_timeDigits)
  st(A,B,INTL_layoutKey)
  ld(A,R,128)
  invoke(Lintl_range_both)
  invoke(Lintl_start)
  jump Lintl_range_distinct
Lintl_range_times:
  ld(A,R,128)
  invoke(Lintl_range_both)
  jump Lintl_range_compare

Lintl_range_distinct:
  ld(B,R,104)
  cmp B,IntlDateTime
  ne 1f
  ld(A,R,40)
  jnz(A,Lintl_date_interval)
  ld(B,R,136)
  ld(A,B,488)
  jnz(A,Lintl_date_interval)
  jump Lintl_time_interval
1:
  minus(SP,2*RANGE_PARTS)
  keep(P,K)
  mov P,SP
  plus(P,16)
  mov K,P
  plus(K,RANGE_PARTS)
  ld(A,R,0)
  ld(B,R,16)
  mov C,P
  invoke(Lintl_range_layout)
  ld(A,R,8)
  ld(B,R,24)
  mov C,K
  invoke(Lintl_range_layout)
  // The endpoints share a unit or name, which has the plural of the range.
  // They share signs and symbols that are equal and more than one character.
  imm(D,0)
  mov C,P
  plus(C,RANGE_BEFORE)
  invoke(Lintl_range_points)
  mov C,P
  plus(C,RANGE_AFTER)
  invoke(Lintl_range_points)
  mov H,D
  cmp D,2
  lo 1f
  imm(A,RANGE_BEFORE)
  invoke(Lintl_range_same)
  jz(A,1f)
  imm(A,RANGE_AFTER)
  invoke(Lintl_range_same)
  jz(A,1f)
  imm(H,0)
  ld(A,P,RANGE_BEFORE+8)
  st(A,P,RANGE_BEFORE)
  ld(A,K,RANGE_BEFORE+8)
  st(A,K,RANGE_BEFORE)
  ld(A,K,RANGE_AFTER)
  st(A,K,RANGE_AFTER+8)
  ld(A,P,RANGE_AFTER)
  st(A,P,RANGE_AFTER+8)
1:
  // Anything that the endpoints repeat sets the dash apart.
  ld(A,P,RANGE_EXPONENT)
  bits(H,A)
  addr(A,Lintl_shared)
  st(A,R,120)
  invoke(Lintl_range_dash)
  st(A,R,40)
  ld(G,K,0)
  ld(H,K,RANGE_BEFORE)
  invoke(Lintl_range_write)
  addr(A,Lintl_range_begin)
  mov C,P
  invoke(Lintl_range_endpoint)
  addr(A,Lintl_shared)
  st(A,R,120)
  ld(A,R,40)
  invoke(Lintl_separator)
  addr(A,Lintl_range_end)
  mov C,K
  invoke(Lintl_range_endpoint)
  addr(A,Lintl_shared)
  st(A,R,120)
  ld(H,R,24)
  ld(A,K,RANGE_AFTER+8)
  minus(H,A)
  invoke(Lintl_range_write)
  take(P,K)
  plus(SP,2*RANGE_PARTS)
  jump Lintl_finish

// Write the parts that an endpoint has alone.
// In: A = source, C = layout
// Out: G = rest of the parts
// Clobbers: A, B, C, D, E, F, H, T
// Preserves: P, K, J, S, R
Lintl_range_endpoint:
  st(A,R,120)
  ld(G,C,0)
  ld(H,C,RANGE_BEFORE)
  ld(A,C,RANGE_AFTER+8)
  minus(A,H)
  shlq(H,3)
  plus(G,H)
  mov H,A
  jump Lintl_range_write

// Find the number, its sign and symbols and its unit in the parts of an endpoint.
// In: A = parts, B = their count, C = layout to fill, R as in Lintl_range
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lintl_range_layout:
  entry
  keep(P,K)
  mov P,A
  mov K,C
  mov H,B
  st(P,K,0)
  imm(A,0)
  st(A,K,RANGE_BEFORE)
  st(A,K,RANGE_EXPONENT)
  st(B,K,RANGE_AFTER+8)
  imm(G,-1)
1:
  plus(G,1)
  invoke(Lintl_range_type)
  addr(A,Lintl_integer)
  cmp F,A
  eq 2f
  addr(A,Lintl_infinite)
  cmp F,A
  ne 1b
2:
  st(G,K,RANGE_BEFORE+8)
  mov G,H
3:
  minus(G,1)
  invoke(Lintl_range_type)
  addr(A,Lintl_integer)
  cmp F,A
  eq 4f
  addr(A,Lintl_fraction)
  cmp F,A
  eq 4f
  addr(A,Lintl_infinite)
  cmp F,A
  eq 4f
  addr(A,Lintl_exponent_int)
  cmp F,A
  ne 3b
  st(H,K,RANGE_EXPONENT)
4:
  plus(G,1)
  st(G,K,RANGE_AFTER)
  ld(A,R,64)
  ld(A,A,496)
  jz(A,6f)
  // The unit comes first or last, next to a space.
  imm(G,0)
  invoke(Lintl_range_unit)
  ne 5f
  plus(G,1)
  invoke(Lintl_range_type)
  addr(A,Lintl_literal)
  cmp F,A
  ne 41f
  plus(G,1)
41:
  st(G,K,RANGE_BEFORE)
  jump 6f
5:
  mov G,H
  minus(G,1)
  invoke(Lintl_range_unit)
  ne 6f
  minus(G,1)
  invoke(Lintl_range_type)
  addr(A,Lintl_literal)
  cmp F,A
  eq 51f
  plus(G,1)
51:
  st(G,K,RANGE_AFTER+8)
6:
  take(P,K)
  leave

// In: G = index in the parts at P
// Out: F = raw type
// Clobbers: none
Lintl_range_type:
  mov F,G
  shlq(F,3)
  plus(F,P)
  ld(F,F,0)
  untag F
  ld(F,F,0)
  ld(F,F,0)
  ld(F,F,16)
  untag F
  ret

// Compare the type of part G with a unit or currency. Clobbers A and F.
Lintl_range_unit:
  entry
  invoke(Lintl_range_type)
  addr(A,Lintl_unit)
  cmp F,A
  eq 1f
  addr(A,Lintl_currency)
  cmp F,A
1:
  leave

// Compare the same parts of both endpoints.
// In: A = RANGE_BEFORE or RANGE_AFTER, P and K = layouts
// Out: A = 0 if they differ
// Clobbers: B, C, D, E, F, G, T
// Preserves: H, P, K, J, S, R
Lintl_range_same:
  entry
  keep(H,H)
  mov B,A
  plus(A,P)
  plus(B,K)
  ld(G,A,0)
  ld(R,A,8)
  minus(R,G)
  ld(H,B,0)
  ld(C,B,8)
  minus(C,H)
  cmp C,R
  ne 2f
  shlq(G,3)
  ld(A,P,0)
  plus(G,A)
  shlq(H,3)
  ld(A,K,0)
  plus(H,A)
1:
  jz(R,3f)
  mov A,G
  mov B,H
  keep(G,H)
  invoke(Lintl_range_equal)
  take(G,H)
  jz(A,2f)
  plus(G,8)
  plus(H,8)
  minus(R,1)
  jump 1b
2:
  imm(A,0)
  jump 4f
3:
  imm(A,1)
4:
  take(H,T)
  leave

// Count the characters of parts.
// In: C = address of the indices of the first part and the end, D = count so far,
//     P = layout
// Out: D = new count
// Clobbers: A, B, C, E
// Preserves: F, G, H, T, P, K, J, S, R
Lintl_range_points:
  ld(B,C,0)
  ld(C,C,8)
  minus(C,B)
  shlq(B,3)
  ld(A,P,0)
  plus(B,A)
1:
  jz(C,3f)
  ld(A,B,0)
  untag A
  ld(A,A,0)
  ld(A,A,16)
  untag A
2:
  byte(e,A,0)
  plus(A,1)
  jz(E,4f)
  shrq(E,6)
  cmp E,2
  eq 2b
  plus(D,1)
  jump 2b
4:
  plus(B,8)
  minus(C,1)
  jump 1b
3:
  ret

// Find the dash of a range of numbers.
// In: H = 0 unless it needs spaces, R as in Lintl_range
// Out: A = raw text
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lintl_range_dash:
  entry
  ld(A,R,64)
  addr(B,Lintl_range_dashes)
  invoke(Lintl_local_entry)
  jnz(B,1f)
  addr(A,Lintl_dash)
1:
  jz(H,3f)
  byte(b,A,0)
  cmp B,32
  eq 3f
  ld(D,S,HEAP)
  mov G,D
  imm(C,32)
2:
  put(c,D,0)
  plus(D,1)
  byte(c,A,0)
  plus(A,1)
  jnz(C,2b)
  imm(B,32)
  put(b,D,0)
  put(c,D,1)
  plus(D,2)
  st(D,S,HEAP)
  mov A,G
  invoke(Lpool_string)
3:
  leave

Lintl_date_interval:
  imm(C,1)
  invoke(Lintl_interval_text)
  st(A,R,40)
  imm(A,0)
  st(A,R,48)
  st(A,R,56)
4:
  ld(B,R,16)
  cmp A,B
  hs 2f
  ld(B,R,0)
  mov C,A
  shlq(C,3)
  plus(B,C)
  ld(B,B,0)
  untag B
  ld(B,B,0)
  ld(B,B,0)
  ld(B,B,16)
  untag B
  addr(C,Lintl_fields_hour)
  cmp B,C
  ne 1f
  st(A,R,48)
  jump Lintl_interval_write
1:
  st(A,R,32)
  invoke(Lintl_range_common)
  cmp A,0
  eq 2f
  ld(A,R,32)
  plus(A,1)
  jump 4b
2:
  ld(A,R,64)
  ld(B,A,INTL_month)
  imm(C,Tag)
  cmp B,C
  ne 1f
  ld(B,A,INTL_dateStyle)
  cmp B,C
  eq Lintl_interval_write
  untag B
  byte(b,B,0)
  cmp B,115
  eq Lintl_interval_write
  jump 2f
1:
  untag B
  byte(b,B,0)
  cmp B,108
  eq 2f
  cmp B,115
  ne Lintl_interval_write
2:
  imm(A,-1)
  invoke(Lintl_range_common)
  addr(B,Lintl_fields_year)
  cmp A,B
  ne Lintl_interval_write
  imm(A,0)
  invoke(Lintl_range_common)
  addr(B,Lintl_fields_month)
  cmp A,B
  ne Lintl_interval_tail
  imm(A,2)
  st(A,R,48)
Lintl_interval_tail:
  imm(A,-2)
  invoke(Lintl_range_common)
  addr(B,Lintl_literal)
  cmp A,B
  ne Lintl_interval_write
  imm(A,2)
  st(A,R,56)
Lintl_interval_write:
  ld(A,R,48)
  ld(B,R,56)
  plus(B,A)
  ld(C,R,16)
  ld(D,R,24)
  cmp C,B
  ls 1f
  cmp D,B
  hi 2f
1:
  imm(A,0)
  imm(B,0)
  st(A,R,48)
  st(A,R,56)
2:
  minus(C,B)
  minus(D,B)
  st(C,R,16)
  st(D,R,24)
  ld(G,R,0)
  ld(B,R,8)
  mov H,A
  shlq(A,3)
  plus(B,A)
  st(B,R,8)
  plus(A,G)
  st(A,R,0)
  addr(A,Lintl_shared)
  st(A,R,120)
  invoke(Lintl_range_write)
  addr(A,Lintl_range_begin)
  st(A,R,120)
  ld(G,R,0)
  ld(H,R,16)
  invoke(Lintl_range_write)
  addr(A,Lintl_shared)
  st(A,R,120)
  ld(A,R,40)
  invoke(Lintl_separator)
  addr(A,Lintl_range_end)
  st(A,R,120)
  ld(G,R,8)
  ld(H,R,24)
  invoke(Lintl_range_write)
  ld(H,R,56)
  addr(A,Lintl_shared)
  st(A,R,120)
  invoke(Lintl_range_write)
  jump Lintl_finish

// Write two times of a day after their date.
// In: R as in Lintl_range with a private formatter, R+56 = type of the endpoints, then in R+40
// R+32 becomes the number of the interval pattern or -1, R+48 and R+56 the parts of the date.
Lintl_time_interval:
  ld(H,R,56)
  st(H,R,40)
  imm(A,0)
  st(A,R,56)
  cmp H,TmTime
  eq 3f
  ld(B,R,64)
  imm(C,Tag)
  ld(A,B,INTL_dateStyle)
  cmp A,C
  ne 2f
  mov A,B
  plus(A,INTL_weekday)
  mov E,B
  plus(E,INTL_dayPeriod)
1:
  ld(D,A,0)
  cmp D,C
  ne 2f
  plus(A,8)
  cmp A,E
  lo 1b
  jump 3f
2:
  imm(A,INTL_dayPeriod)
  imm(D,INTL_formatMatcher)
  invoke(Lintl_range_clear)
  st(C,B,INTL_timeStyle)
  ld(A,R,128)
  invoke(Lintl_range_parts)
  st(A,R,48)
  st(B,R,56)
  ld(B,R,136)
  invoke(Lintl_range_copy)
3:
  ld(B,R,64)
  imm(A,INTL_weekday)
  imm(D,INTL_dayPeriod)
  invoke(Lintl_range_clear)
  st(C,B,INTL_dateStyle)
  imm(A,0)
  st(A,B,INTL_timeDigits)
  // Only hours and minutes have patterns for intervals.
  imm(G,-1)
  imm(H,6)
  ld(B,R,64)
  imm(C,Tag)
  ld(A,B,INTL_timeStyle)
  cmp A,C
  eq 4f
  untag A
  byte(a,A,1)
  cmp A,104
  eq 5f
  jump 7f
4:
  ld(A,B,INTL_dayPeriod)
  cmp A,C
  ne 7f
  ld(A,B,INTL_hour)
  cmp A,C
  eq 7f
  ld(A,B,INTL_second)
  cmp A,C
  ne 7f
  ld(A,B,INTL_fractionalSecondDigits)
  cmp A,C
  ne 7f
  ld(A,B,INTL_timeZoneName)
  cmp A,C
  ne 7f
  ld(A,B,INTL_minute)
  cmp A,C
  ne 5f
  imm(H,0)
5:
  ld(A,B,INTL_hour12)
  mask(A,1)
  jnz(A,6f)
  plus(H,4)
  jump 8f
6:
  // Tell if the halves of the day differ.
  keep(H,H)
  ld(A,R,40)
  jnz(A,61f)
  imm(B,0)
  invoke(Lintl_range_near)
  jump 62f
61:
  ld(A,R,128)
  invoke(Lintl_range_both)
  ld(A,R,0)
  ld(B,R,16)
  addr(C,Lintl_fields_dayPeriod)
  invoke(Lintl_range_find)
  ld(B,R,0)
  invoke(Lintl_range_at)
  keep(A,A)
  ld(A,R,8)
  ld(B,R,24)
  addr(C,Lintl_fields_dayPeriod)
  invoke(Lintl_range_find)
  ld(B,R,8)
  invoke(Lintl_range_at)
  mov B,A
  take(A,C)
  invoke(Lintl_range_equal)
62:
  take(H,B)
  jnz(A,8f)
  plus(H,2)
8:
  ld(B,R,64)
  mov A,H
  plus(A,1)
  st(A,B,INTL_interval)
  keep(H,H)
  ld(A,R,128)
  invoke(Lintl_range_parts)
  st(A,R,0)
  st(B,R,16)
  take(H,B)
  ld(B,R,64)
  mov A,H
  plus(A,2)
  st(A,B,INTL_interval)
  keep(H,H)
  ld(A,R,112)
  invoke(Lintl_range_parts)
  st(A,R,8)
  st(B,R,24)
  take(G,B)
  jump 71f
7:
  ld(A,R,128)
  invoke(Lintl_range_both)
  imm(G,-1)
71:
  st(G,R,32)
  addr(A,Lintl_shared)
  st(A,R,120)
  invoke(Lintl_start)
  ld(A,R,56)
  jnz(A,1f)
  invoke(Lintl_interval_times)
  jump 3f
1:
  imm(C,0)
  invoke(Lintl_interval_text)
  byte(b,A,0)
  cmp B,1
  eq 2f
  keep(A,A)
  invoke(Lintl_interval_date)
  take(A,B)
  invoke(Lintl_date_append)
  invoke(Lintl_interval_times)
  jump 3f
2:
  // The times come first.
  plus(A,1)
  keep(A,A)
  invoke(Lintl_interval_times)
  addr(A,Lintl_shared)
  imm(H,0)
  invoke(Lintl_range_join)
  take(A,B)
  invoke(Lintl_date_append)
  invoke(Lintl_interval_date)
3:
  invoke(Lintl_date_flush)
  jump Lintl_finish

// In: C = 0 for the text between a date and two times, 1 for that between long times
// Out: A = raw text
// Clobbers: B, C
Lintl_interval_text:
  ld(A,R,64)
  ld(A,A,INTL_dateData)
  ld16(a,A,ROW_INTERVAL_JOINT)
  jump Lintl_date_text

// Write the parts of the date of an interval.
Lintl_interval_date:
  ld(G,R,48)
  ld(H,R,56)
  addr(A,Lintl_shared)
  jump Lintl_range_join

// Write the times of an interval. The endpoints own their numbers, and periods if
// both have one. The dash is the last part of the first one, or comes from the locale.
// In: R as in Lintl_time_interval
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lintl_interval_times:
  entry
  ld(A,R,32)
  cmp A,0
  negv 5f
  keep(P,K)
  addr(C,Lintl_fields_dayPeriod)
  ld(A,R,0)
  ld(B,R,16)
  invoke(Lintl_range_find)
  mov P,A
  addr(C,Lintl_fields_dayPeriod)
  ld(A,R,8)
  ld(B,R,24)
  invoke(Lintl_range_find)
  mov K,A
  cmp P,0
  negv 1f
  cmp K,0
  negv 1f
  jump 2f
1:
  // The endpoints share a period.
  ld(P,R,16)
  imm(K,-1)
2:
  addr(C,Lintl_fields_hour)
  ld(A,R,0)
  ld(B,R,16)
  invoke(Lintl_range_find)
  cmp P,A
  lo 1f
  mov P,A
1:
  addr(C,Lintl_fields_minute)
  ld(A,R,8)
  ld(B,R,24)
  invoke(Lintl_range_find)
  cmp A,0
  negv 1f
  jump 2f
1:
  addr(C,Lintl_fields_hour)
  ld(A,R,8)
  ld(B,R,24)
  invoke(Lintl_range_find)
2:
  cmp K,0
  negv 1f
  cmp K,A
  hi 3f
1:
  mov K,A
3:
  plus(K,1)
  addr(A,Lintl_shared)
  ld(G,R,0)
  mov H,P
  invoke(Lintl_range_join)
  addr(A,Lintl_range_begin)
  ld(H,R,16)
  minus(H,P)
  minus(H,1)
  invoke(Lintl_range_join)
  addr(A,Lintl_shared)
  imm(H,1)
  invoke(Lintl_range_join)
  addr(A,Lintl_range_end)
  ld(G,R,8)
  mov H,K
  invoke(Lintl_range_join)
  addr(A,Lintl_shared)
  ld(H,R,24)
  minus(H,K)
  invoke(Lintl_range_join)
  take(P,K)
  leave
5:
  addr(A,Lintl_range_begin)
  ld(G,R,0)
  ld(H,R,16)
  invoke(Lintl_range_join)
  addr(A,Lintl_shared)
  imm(H,0)
  invoke(Lintl_range_join)
  imm(C,1)
  invoke(Lintl_interval_text)
  invoke(Lintl_date_append)
  addr(A,Lintl_range_end)
  ld(G,R,8)
  ld(H,R,24)
  invoke(Lintl_range_join)
  leave

// Write parts from one source. Literals join those before them.
// In: A = source, G = parts, H = count, R as in Lintl_range
// Out: G = part after the last one
// Clobbers: A, B, C, D, E, F, H, T
// Preserves: P, K, J, S, R
Lintl_range_join:
  entry
  ld(B,R,120)
  cmp A,B
  eq 1f
  keep(A,A)
  invoke(Lintl_date_flush)
  take(A,B)
  st(A,R,120)
1:
  jz(H,3f)
  ld(A,G,0)
  untag A
  ld(C,A,0)
  ld(A,C,16)
  untag A
  ld(B,C,0)
  ld(B,B,16)
  untag B
  addr(C,Lintl_literal)
  cmp B,C
  ne 2f
  invoke(Lintl_date_append)
  jump 4f
2:
  keep(A,B)
  invoke(Lintl_date_flush)
  take(A,B)
  invoke(Lintl_emit)
4:
  plus(G,8)
  minus(H,1)
  jump 1b
3:
  leave

// Find a part.
// In: A = parts, B = count, C = raw type
// Out: A = index or -1
// Clobbers: D, E, F
Lintl_range_find:
  mov D,A
  imm(A,0)
1:
  cmp A,B
  hs 2f
  ld(E,D,0)
  untag E
  ld(E,E,0)
  ld(E,E,0)
  ld(E,E,16)
  untag E
  cmp E,C
  eq 3f
  plus(D,8)
  plus(A,1)
  jump 1b
2:
  imm(A,-1)
3:
  ret

// In: A = index or -1 for the first part, B = parts
// Out: A = address of the part
Lintl_range_at:
  cmp A,0
  negv 1f
  shlq(A,3)
  plus(A,B)
  ret
1:
  mov A,B
  ret

// Replace the style of times by its fields for 12 hours in a locale with 24 hours. The
// patterns of ICU for intervals have no zero before such hours.
// In: B = formatter, R as in Lintl_range
// Clobbers: A, C, D, E, F
// Preserves: B, G, H, T, P, K, J, S, R
Lintl_range_style:
  // Other types can lack the time.
  ld(A,R,56)
  jz(A,1f)
  cmp A,TmDateTime
  eq 1f
  cmp A,TmInstantCtor
  ne 4f
1:
  ld(A,B,INTL_timeStyle)
  imm(E,Tag)
  cmp A,E
  eq 4f
  ld(C,B,INTL_unusualHours)
  jz(C,4f)
  ld(C,B,INTL_hour12)
  mask(C,1)
  jz(C,4f)
  untag A
  byte(a,A,0)
  st(E,B,INTL_timeStyle)
  addr(C,Lintl_numeric)
  imm(D,StrTag)
  bits(C,D)
  st(C,B,INTL_hour)
  addr(C,Lintl_pair)
  bits(C,D)
  st(C,B,INTL_minute)
  cmp A,115
  eq 4f
  st(C,B,INTL_second)
  // Full and long times have a zone.
  addr(C,Lintl_long)
  cmp A,102
  eq 2f
  addr(C,Lintl_short)
  cmp A,108
  ne 4f
2:
  bits(C,D)
  st(C,B,INTL_timeZoneName)
4:
  ret

// Tell if two dates that are numbers are in the same day or half of a day.
// In: B = 1 for days or 0 for halves, R as in Lintl_range with a formatter
// Out: A = 1 or 0
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lintl_range_near:
  entry
  keep(P,K)
  mov P,B
  ld(A,R,128)
  invoke(Lintl_range_local)
  mov K,A
  ld(A,R,112)
  invoke(Lintl_range_local)
  cmp A,K
  imm(A,0)
  ne 1f
  imm(A,1)
1:
  take(P,K)
  leave

// In: A = date, P = 1 for days or 0 for halves, R as above
// Out: A = number of the unit in local time
Lintl_range_local:
  entry
  invoke(Lintl_time_value)
  ld(R,R,64)
  plus(R,INTL_SIZE-48-TEMPORAL_ZONE)
  keep(A,A)
  invoke(Ltemporal_zone_offset)
  take(C,D)
  plus(A,C)
  calendar_floor 43200000
  jz(P,1f)
  // Halves count from the epoch. Move them above zero to drop the last bit.
  calendar_const B,0x100000000
  plus(A,B)
  shrq(A,1)
1:
  leave

// Remove options from a formatter.
// In: B = formatter, A = first option, D = end
// Out: C = Tag
// Clobbers: A, D
Lintl_range_clear:
  imm(C,0)
  st(C,B,INTL_layoutKey)
  imm(C,Tag)
  plus(A,B)
  plus(D,B)
1:
  st(C,A,0)
  plus(A,8)
  cmp A,D
  lo 1b
  ret

// Return the part type at a matching position, counting from either end.
Lintl_range_common:
  entry
  mov B,A
  ld(C,R,16)
  ld(D,R,24)
  cmp A,0
  negv 1f
  jump 2f
1:
  plus(A,C)
  plus(B,D)
2:
  cmp A,C
  hs 3f
  cmp B,D
  hs 3f
  shlq(A,3)
  shlq(B,3)
  ld(C,R,0)
  ld(D,R,8)
  plus(A,C)
  plus(B,D)
  invoke(Lintl_range_equal)
  leave
3:
  imm(A,0)
  leave

// Compare two parts.
// In: A and B = addresses of the tagged parts
// Out: A = raw type or 0 if they differ
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lintl_range_equal:
  entry
  ld(A,A,0)
  ld(B,B,0)
  untag A
  untag B
  ld(A,A,0)
  ld(B,B,0)
  ld(C,A,0)
  ld(D,B,0)
  ld(C,C,16)
  ld(D,D,16)
  cmp C,D
  ne 3f
  mov R,C
  ld(A,A,16)
  ld(B,B,16)
  invoke(Lstring_compare)
  cmp A,0
  ne 3f
  mov A,R
  untag A
  leave
3:
  imm(A,0)
  leave

Lintl_formattable:
  entry
  mov B,A
  shrq(B,48)
  imm(F,0xfffd)
  cmp B,F
  ne 1f
  mov B,A
  untag B
  ld(B,B,8)
  cmp B,TmDate
  lo 1f
  cmp B,TmZoned
  hi 1f
  mov C,B
  mask(C,127)
  cmp C,0
  eq 2f
1:
  invoke(Lto_number)
  imm(B,0)
2:
  leave

// Copy the formatter at B over the private copy in R+64.
Lintl_range_copy:
  ld(A,R,64)
  mov D,A
  plus(D,INTL_SIZE)
1:
  ld(C,B,0)
  st(C,A,0)
  plus(A,8)
  plus(B,8)
  cmp A,D
  lo 1b
  ret

// Partition A into R+0 and R+16, and the second endpoint into R+8 and R+24.
Lintl_range_both:
  entry
  invoke(Lintl_range_parts)
  st(A,R,0)
  st(B,R,16)
  ld(A,R,112)
  invoke(Lintl_range_parts)
  st(A,R,8)
  st(B,R,24)
  leave

Lintl_range_parts:
  entry
  ld(C,R,104)
  keep(A,A)
  mov D,SP
  plus(D,16)
  imm(F,1)
  ld(A,R,64)
  imm(B,ObjTag)
  bits(A,B)
  plus(C,30)
  invoke(Lintl_method)
  plus(SP,16)
  untag A
  ld(B,A,0)
  ld(A,A,16)
  cmp B,0
  eq Lthrow_range_kind
  mov D,A
  mov E,B
2:
  ld(F,D,0)
  untag F
  ld(F,F,0)
  ld(F,F,0)
  ld(F,F,16)
  untag F
  addr(G,Lintl_nan)
  cmp F,G
  eq Lthrow_time
  plus(D,8)
  minus(E,1)
  cmp E,0
  ne 2b
  leave

// Only read our own newly created { type, value } records.
Lintl_range_write:
  entry
1:
  cmp H,0
  eq 2f
  ld(A,G,0)
  untag A
  ld(C,A,0)
  ld(A,C,16)
  untag A
  ld(B,C,0)
  ld(B,B,16)
  untag B
  invoke(Lintl_emit)
  plus(G,8)
  minus(H,1)
  jump 1b
2:
  leave

// Parse the standard date-time format first. An omitted time zone means
// UTC for a date alone and local time for a date with a clock. Other text
// goes to the legacy parser, unless it failed after the T.
.macro date_expect value
  byte(b,G,0)
  cmp B,\value
  ne Ldate_parse_bad
  plus(G,1)
.endm
.macro date_field offset,max
  invoke(Ldate_read_pair)
  cmp A,\max
  hi Ldate_parse_bad
  st(A,R,\offset)
.endm
// Pack the first three letters of a word into 5 bits each.
.macro date_key a,b,c
  .short ((\a & 31) << 10) | ((\b & 31) << 5) | (\c & 31)
.endm

Ldate_parse:
  mov G,A
  untag G
  st(G,R,56)
  imm(A,0)
  st(A,R,88)
  st(A,R,120)
  byte(f,G,0)
  imm(E,4)
  cmp F,45
  eq 1f
  cmp F,43
  ne 2f
1:
  plus(G,1)
  imm(E,6)
2:
  invoke(Ldate_read_digits)
  cmp F,45
  ne 3f
  cmp A,0
  ne 4f
  // The legacy parser goes on behind the year -000000 as V8 does.
  st(G,R,56)
  jump Ldate_parse_bad
4:
  imm(C,0)
  minus(C,A)
  mov A,C
3:
  st(A,R,0)
  invoke(Ldate_accept)
  cmp B,45
  ne Ldate_parse_clock
  plus(G,1)
  invoke(Ldate_read_pair)
  minus(A,1)
  cmp A,11
  hi Ldate_parse_bad
  st(A,R,8)
  invoke(Ldate_accept)
  cmp B,45
  ne Ldate_parse_clock
  plus(G,1)
  date_field 16,31
  cmp A,0
  eq Ldate_parse_bad
  invoke(Ldate_accept)
Ldate_parse_clock:
  byte(b,G,0)
  cmp B,0
  eq Ldate_parse_finish
  bits(B,32)
  cmp B,116
  ne Ldate_parse_bad
  st(G,R,64)
  plus(G,1)
  date_field 24,24
  date_expect 58
  date_field 32,59
  byte(b,G,0)
  cmp B,58
  ne Ldate_parse_zone
  plus(G,1)
  date_field 40,59
  byte(b,G,0)
  cmp B,46
  ne Ldate_parse_zone
  plus(G,1)
  invoke(Ldate_fraction)
Ldate_parse_zone:
  byte(b,G,0)
  cmp B,0
  ne 1f
  imm(A,1)
  st(A,R,112)
  jump Ldate_parse_finish
1:
  mov F,B
  bits(B,32)
  cmp B,122
  eq Ldate_parse_z
  cmp F,45
  eq 4f
  cmp F,43
  ne Ldate_parse_bad
4:
  plus(G,1)
  imm(E,2)
  invoke(Ldate_read_digits)
  cmp A,23
  hi Ldate_parse_bad
  mov H,A
  calendar_mul H,60
  byte(b,G,0)
  cmp B,58
  ne 5f
  plus(G,1)
5:
  imm(E,2)
  invoke(Ldate_read_digits)
  cmp A,59
  hi Ldate_parse_bad
  plus(A,H)
  calendar_mul A,60000
  cmp F,43
  eq 6f
  imm(C,0)
  minus(C,A)
  mov A,C
6:
  st(A,R,120)
  jump Ldate_parse_end
Ldate_parse_z:
  plus(G,1)
Ldate_parse_end:
  byte(b,G,0)
  cmp B,0
  ne Ldate_parse_bad
// R+112 is set for local time, otherwise R+120 holds the offset.
Ldate_parse_finish:
  ld(A,R,24)
  cmp A,24
  ne 1f
  ld(A,R,32)
  ld(B,R,40)
  bits(A,B)
  ld(B,R,48)
  bits(A,B)
  cmp A,0
  ne Ldate_bad
1:
  invoke(Ldate_join)
  ld(B,R,112)
  cmp B,0
  ne Ldate_local
  ld(B,R,120)
  minus(A,B)
  jump Ldate_done

Ldate_parse_bad:
  mov SP,R
  ld(C,R,64)
  cmp C,0
  ne Ldate_bad

// The legacy format follows V8: words, numbers and signs in any order.
// Up to three numbers form the date and numbers with colons the clock.
// H counts the date numbers and F the clock numbers. Date numbers that the
// standard format accepted stay.
Ldate_legacy:
  ld(G,R,56)
  st(G,R,64)
  imm(A,1)
  st(A,R,112)
  imm(F,0)
  ld(H,R,88)
  ld(B,R,8)
  plus(B,1)
  st(B,R,8)
  cmp H,3
  hs Ldate_token
  st(A,R,16)
  cmp H,2
  hs Ldate_dash
  st(A,R,8)
  cmp H,1
  hs Ldate_dash
  st(A,R,0)
Ldate_token:
  byte(b,G,0)
  cmp B,128
  lo 1f
  invoke(Ldate_space)
  cmp B,2
  eq 2f
  byte(b,G,0)
1:
  cmp B,0
  eq Ldate_legacy_end
  mov A,B
  minus(A,48)
  cmp A,9
  ls Ldate_parse_number
  plus(G,1)
  cmp B,65
  hs Ldate_parse_word
  cmp B,40
  eq Ldate_comment
  cmp B,41
  eq Ldate_stray
  cmp B,43
  eq Ldate_sign
  cmp B,45
  eq Ldate_sign
  jump Ldate_token
2:
  mov G,A
  jump Ldate_token

// In: G = a byte above 127. Out: B = 2 and A = the byte behind it if white space
// starts there. V8 takes a line separator (1) for a letter. Clobbers: C
Ldate_space:
  mov A,G
  jump Lspace_utf8

Ldate_comment:
  imm(E,1)
1:
  byte(b,G,0)
  cmp B,0
  eq Ldate_token
  plus(G,1)
  cmp B,40
  ne 2f
  plus(E,1)
2:
  cmp B,41
  ne 1b
  minus(E,1)
  cmp E,0
  ne 1b
  jump Ldate_token

Ldate_parse_number:
  invoke(Ldate_parse_digits)
  byte(b,G,0)
  cmp B,58
  ne 1f
  plus(G,1)
  cmp F,3
  hs Ldate_bad
  mov C,F
  shlq(C,3)
  plus(C,R)
  st(A,C,24)
  plus(F,1)
  jump Ldate_token
1:
  cmp B,46
  ne 2f
  plus(G,1)
  cmp A,59
  hi 2f
  cmp F,1
  eq Ldate_bad
  cmp F,2
  ne 2f
  st(A,R,40)
  invoke(Ldate_fraction)
  imm(F,4)
  jump Ldate_token
// After one or two clock numbers, a minute or second ends the clock.
2:
  mov C,F
  minus(C,1)
  cmp C,1
  hi 3f
  cmp A,59
  hi 3f
  shlq(C,3)
  plus(C,R)
  st(A,C,32)
  imm(F,4)
  byte(b,G,0)
  cmp B,32
  ls Ldate_token
  cmp B,43
  eq Ldate_token
  cmp B,45
  eq Ldate_token
  cmp B,128
  hs Ldate_clock_space
  bits(B,32)
  cmp B,122
  ne Ldate_bad
  jump Ldate_token
3:
  cmp H,3
  hs Ldate_bad
  mov C,H
  shlq(C,3)
  plus(C,R)
  st(A,C,0)
  plus(H,1)
Ldate_dash:
  byte(b,G,0)
  cmp B,45
  ne Ldate_token
  plus(G,1)
  jump Ldate_token

// A clock can end at Unicode white space, but not at a letter.
Ldate_clock_space:
  invoke(Ldate_space)
  cmp B,2
  eq Ldate_token
  jump Ldate_bad

Ldate_parse_word:
  imm(A,0)
  imm(E,0)
1:
  cmp E,3
  hs 2f
  cmp B,128
  lo 4f
  // No key has this letter.
  imm(B,31)
4:
  mask(B,31)
  shlq(A,5)
  plus(A,B)
2:
  plus(E,1)
  byte(b,G,0)
  cmp B,65
  lo 3f
  cmp B,128
  lo 4f
  keep(A,E)
  invoke(Ldate_space)
  mov C,B
  take(A,E)
  cmp C,2
  eq 3f
  byte(b,G,0)
4:
  plus(G,1)
  jump 1b
3:
  addr(D,Ldate_keys)
  imm(C,0)
4:
  mov B,D
  plus(B,C)
  read16(b,B)
  cmp B,A
  eq 5f
  plus(C,2)
  cmp C,52
  lo 4b
  jump Ldate_garbage
5:
  cmp C,24
  hs 6f
  shrq(C,1)
  plus(C,1)
  st(C,R,96)
  jump Ldate_dash
6:
  cmp E,3
  hi Ldate_garbage
  cmp C,28
  hs 8f
  cmp F,0
  eq Ldate_garbage
  ld(A,R,24)
  cmp A,12
  hi Ldate_bad
  ne 7f
  imm(A,0)
7:
  cmp C,24
  eq 9f
  plus(A,12)
9:
  st(A,R,24)
  jump Ldate_token
8:
  mov A,H
  bits(A,F)
  cmp A,0
  eq Ldate_garbage
  imm(A,0)
  cmp C,36
  lo Ldate_zone
  minus(C,34)
  shrq(C,2)
  plus(C,4)
  calendar_mul C,60
  minus(A,C)
  jump Ldate_zone

// A sign starts an offset after a clock or after a zone name of UTC.
Ldate_sign:
  mov D,B
  cmp F,0
  ne 1f
  ld(A,R,112)
  ld(C,R,120)
  bits(A,C)
  cmp A,0
  ne Ldate_stray
1:
  invoke(Ldate_parse_digits)
  byte(b,G,0)
  cmp B,58
  ne 2f
  plus(G,1)
  calendar_mul A,60
  mov C,A
  invoke(Ldate_parse_digits)
  plus(A,C)
  jump 4f
2:
  cmp E,0
  eq Ldate_bad
  cmp E,4
  hi Ldate_bad
  cmp E,2
  hi 3f
  calendar_mul A,100
// hhmm to minutes: subtract 40 for each hundred.
3:
  mov C,A
  calendar_mul C,5243
  shrq(C,19)
  calendar_mul C,40
  minus(A,C)
4:
  cmp D,45
  ne Ldate_zone
  imm(C,0)
  minus(C,A)
  mov A,C
// A holds the offset in minutes.
Ldate_zone:
  calendar_mul A,60000
  st(A,R,120)
  imm(A,0)
  st(A,R,112)
  jump Ldate_token

// Unknown words may only come before the first number.
Ldate_garbage:
  byte(b,G,0)
  minus(B,48)
  cmp B,9
  ls Ldate_bad
Ldate_stray:
  mov A,H
  bits(A,F)
  cmp A,0
  ne Ldate_bad
  jump Ldate_token

// Missing date numbers are 1. A first number that cannot be a day is the
// year, otherwise the year comes after the month and the day.
Ldate_legacy_end:
  cmp H,0
  eq Ldate_bad
  ld(B,R,0)
  ld(C,R,8)
  ld(D,R,16)
  ld(A,R,96)
  mov E,B
  minus(E,1)
  cmp E,30
  ls 1f
  mov E,B
  mov B,C
  mov C,D
  jump 2f
1:
  mov E,D
  cmp A,0
  eq 2f
  mov E,C
2:
  cmp A,0
  eq 3f
  mov C,B
  mov B,A
3:
  minus(B,1)
  cmp B,11
  hi Ldate_bad
  mov D,C
  minus(D,1)
  cmp D,30
  hi Ldate_bad
  cmp E,100
  hs 4f
  cmp E,50
  hs 5f
  plus(E,100)
5:
  plus(E,1900)
4:
  st(E,R,0)
  st(B,R,8)
  st(C,R,16)
  ld(A,R,24)
  cmp A,24
  hi Ldate_bad
  ld(A,R,32)
  cmp A,59
  hi Ldate_bad
  ld(A,R,40)
  cmp A,59
  hi Ldate_bad
  jump Ldate_parse_finish

Ldate_keys:
  date_key 'j','a','n'
  date_key 'f','e','b'
  date_key 'm','a','r'
  date_key 'a','p','r'
  date_key 'm','a','y'
  date_key 'j','u','n'
  date_key 'j','u','l'
  date_key 'a','u','g'
  date_key 's','e','p'
  date_key 'o','c','t'
  date_key 'n','o','v'
  date_key 'd','e','c'
  date_key 0,'a','m'
  date_key 0,'p','m'
  date_key 0,'u','t'
  date_key 'u','t','c'
  date_key 0,0,'z'
  date_key 'g','m','t'
  date_key 'e','d','t'
  date_key 'e','s','t'
  date_key 'c','d','t'
  date_key 'c','s','t'
  date_key 'm','d','t'
  date_key 'm','s','t'
  date_key 'p','d','t'
  date_key 'p','s','t'

// A = up to 16 significant digits at G, E = all digits.
Ldate_parse_digits:
  imm(A,0)
  imm(E,0)
1:
  byte(b,G,0)
  minus(B,48)
  cmp B,9
  hi 2f
  plus(G,1)
  plus(E,1)
  cmp E,16
  hi 1b
  calendar_mul A,10
  plus(A,B)
  jump 1b
2:
  ret

// Keep a date number that ends at G for the legacy parser.
// Out: B = next byte. Clobbers: C
Ldate_accept:
  byte(b,G,0)
  mov C,B
  minus(C,48)
  cmp C,9
  ls Ldate_parse_bad
  st(G,R,56)
  ld(C,R,88)
  plus(C,1)
  st(C,R,88)
  ret

// Milliseconds from the first three digits of a fraction.
Ldate_fraction:
  imm(A,0)
  imm(E,0)
1:
  byte(b,G,0)
  minus(B,48)
  cmp B,9
  hi 2f
  plus(G,1)
  cmp E,3
  hs 1b
  calendar_mul A,10
  plus(A,B)
  plus(E,1)
  jump 1b
2:
  cmp E,0
  eq Ldate_parse_bad
3:
  cmp E,3
  eq 4f
  calendar_mul A,10
  plus(E,1)
  jump 3b
4:
  st(A,R,48)
  ret

Ldate_read_pair:
  imm(E,2)
Ldate_read_digits:
  imm(A,0)
1:
  byte(b,G,0)
  minus(B,48)
  cmp B,9
  hi Ldate_parse_bad
  calendar_mul A,10
  plus(A,B)
  plus(G,1)
  minus(E,1)
  cmp E,0
  ne 1b
  ret

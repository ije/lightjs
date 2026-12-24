// Rounding modes and increments.

// Every permitted increment divides 100000. Five retained digits
// therefore determine the remainder and the quotient's parity.
Lintl_round:
  entry
  keep(B,H)
  keep(F,G)
  ld(G,H,INTL_roundingMode)
  untag G
  ld(A,H,INTL_roundingIncrement)
  invoke(Ldate_integer)
  mov H,A
  mov B,E
  minus(B,5)
  imm(A,0)
1:
  calendar_mul A,10
  byte(c,B,0)
  plus(A,C)
  minus(A,48)
  plus(B,1)
  cmp B,E
  lo 1b
  mov D,H
  calendar_floor_div
  mov F,A
  calendar_mul C,10
  byte(b,E,0)
  minus(B,48)
  plus(B,C)
  shlq(B,1)
  mov D,H
  calendar_mul D,10
  cmp B,D
  eq 2f
  cmp B,0
  ne 4f
2:
  mov A,E
  plus(A,1)
  ld(C,R,120)
3:
  cmp A,C
  hs 4f
  byte(h,A,0)
  plus(A,1)
  cmp H,48
  eq 3b
  plus(B,1)
4:
  mov A,D
  calendar_div 10
  mov H,A
  cmp B,0
  eq Lintl_round_down
  byte(c,G,0)
  cmp C,104
  ne 5f
  mov D,H
  calendar_mul D,10
  cmp B,D
  lo Lintl_round_down
  hi Lintl_round_up
  byte(c,G,4)
  bits(C,32)
  cmp C,101
  ne 5f
  byte(c,G,5)
  cmp C,118
  ne Lintl_round_up
  mov C,F
  mask(C,1)
  cmp C,0
  eq Lintl_round_down
  jump Lintl_round_up
5:
  cmp C,116
  eq Lintl_round_down
  cmp C,101
  eq Lintl_round_up
  ld(D,R,8)
  cmp C,99
  ne 6f
  cmp D,0
  ne Lintl_round_down
  jump Lintl_round_up
6:
  cmp D,0
  eq Lintl_round_down
Lintl_round_up:
  plus(F,1)
Lintl_round_down:
  mov A,F
  product A,H
  mov B,E
  imm(F,5)
1:
  calendar_div 10
  plus(C,48)
  minus(B,1)
  put(c,B,0)
  minus(F,1)
  cmp F,0
  ne 1b
  cmp A,0
  eq 3f
2:
  minus(B,1)
  byte(c,B,0)
  plus(C,1)
  cmp C,58
  lo 2f
  imm(C,48)
  put(c,B,0)
  jump 2b
2:
  put(c,B,0)
3:
  mov A,B
  take(F,G)
  take(B,H)
  leave

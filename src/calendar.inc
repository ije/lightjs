// Signed quotient in A and remainder in C. Dates before the epoch need
// floor division to keep the day within its Gregorian cycle.
.macro calendar_div n
  calendar_const D,\n
#ifdef __aarch64__
  sdiv T,A,D
  msub C,T,D,A
  mov A,T
#else
  cqo
  idiv D
#endif
.endm
.macro calendar_floor n
  calendar_div \n
  cmp C,0
  negv 991f
  jump 992f
991:
  minus(A,1)
  plus(C,D)
992:
.endm
.macro calendar_mul reg,n
  calendar_const T,\n
  product \reg,T
.endm

// March begins the year so February's leap day falls at the end.
// A=year, B=month (1..12), C=day (1..31) -> A=days since 1970-01-01.
Ldays_from_civil:
  mov E,C
  cmp B,2
  hi 1f
  minus(A,1)
  plus(B,12)
1:
  minus(B,3)
  calendar_floor 400
  calendar_mul A,146097
  plus(E,A)
  mov A,C
  calendar_mul C,365
  plus(E,C)
  mov F,A
  shrq(F,2)
  plus(E,F)
  calendar_div 100
  minus(E,A)
  mov A,B
  calendar_mul A,153
  plus(A,2)
  calendar_div 5
  plus(A,E)
  calendar_const T,719469
  minus(A,T)
  ret

// A=epoch days -> A=year, B=month (1..12), C=day (1..31).
Lcivil_from_days:
  calendar_const T,719468
  plus(A,T)
  calendar_floor 146097
  mov E,A
  calendar_mul E,400
  mov F,C
  mov A,F
  calendar_div 1460
  mov G,F
  minus(G,A)
  mov A,F
  calendar_div 36524
  plus(G,A)
  mov A,F
  calendar_div 146096
  minus(G,A)
  mov A,G
  calendar_div 365
  plus(E,A)
  mov G,A
  calendar_mul G,365
  minus(F,G)
  mov G,A
  shrq(G,2)
  minus(F,G)
  calendar_div 100
  plus(F,A)
  mov A,F
  calendar_mul A,5
  plus(A,2)
  calendar_div 153
  mov B,A
  calendar_mul A,153
  plus(A,2)
  calendar_div 5
  mov C,F
  minus(C,A)
  plus(C,1)
  plus(B,3)
  cmp B,12
  ls 1f
  minus(B,12)
  plus(E,1)
1:
  mov A,E
  ret

Lcalendar_lengths: .byte 31,28,31,30,31,30,31,31,30,31,30,31
.p2align 2
Ldays_in_month:
  cmp B,2
  eq 1f
  addr(A,Lcalendar_lengths)
  plus(A,B)
  byte(a,A,-1)
  ret
1:
  mov C,A
  mask(C,3)
  cmp C,0
  ne 2f
  calendar_div 100
  cmp C,0
  ne 3f
  mask(A,3)
  cmp A,0
  eq 3f
2:
  imm(A,28)
  ret
3:
  imm(A,29)
  ret

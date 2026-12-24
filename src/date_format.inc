Ldate_week: .ascii "SunMonTueWedThuFriSat"
Ldate_months: .ascii "JanFebMarAprMayJunJulAugSepOctNovDec"
.p2align 2

.macro date_char n
  imm(D,\n)
  put(d,F,0)
  plus(F,1)
.endm
.macro date_digits offset,width
  ld(A,R,\offset)
  imm(E,\width)
  invoke(Ldate_digits)
.endm

Ldate_local_text:
  entry
  minus(SP,128)
  mov R,SP
  st(B,R,72)
  invoke(Ldate_integer)
  imm(B,DATE_INVALID)
  cmp A,B
  ne 1f
  addr(A,Ldate_invalid_text)
  imm(B,StrTag)
  bits(A,B)
  jump Ldate_return
1:
  st(A,R,120)
  imm(B,0)
  invoke(Ldate_timezone)
  st(A,R,112)
  ld(B,R,120)
  plus(A,B)
  mov B,R
  invoke(Ldate_split)
  ld(G,R,72)

Ldate_format:
  ld(H,S,HEAP)
  mov F,H
  plus(F,64)
  mov C,S
  plus(C,SCRIPT_SIZE)
  cmp F,C
  hi Lthrow_limit
  mov F,H
  cmp G,DateISO
  ne 1f
  invoke(Ldate_year)
  date_char 45
  ld(A,R,8)
  plus(A,1)
  imm(E,2)
  invoke(Ldate_digits)
  date_char 45
  date_digits 16,2
  date_char 84
  jump Ldate_clock
1:
  cmp G,DateTimeString
  eq Ldate_clock
  ld(A,R,56)
  addr(B,Ldate_week)
  invoke(Ldate_word)
  cmp G,DateRFC
  ne 2f
  date_char 44
  date_char 32
  date_digits 16,2
2:
  date_char 32
  ld(A,R,8)
  addr(B,Ldate_months)
  invoke(Ldate_word)
  date_char 32
  cmp G,DateRFC
  eq 3f
  date_digits 16,2
  date_char 32
3:
  invoke(Ldate_year)
  cmp G,DateDayString
  eq Ldate_finish
  date_char 32
Ldate_clock:
  date_digits 24,2
  date_char 58
  date_digits 32,2
  date_char 58
  date_digits 40,2
  cmp G,DateISO
  ne 1f
  date_char 46
  date_digits 48,3
  date_char 90
  jump Ldate_finish
1:
  date_char 32
  date_char 71
  date_char 77
  date_char 84
  cmp G,DateRFC
  eq Ldate_finish
  ld(A,R,112)
  cmp A,0
  negv 1f
  date_char 43
  jump 2f
1:
  date_char 45
  imm(B,0)
  minus(B,A)
  mov A,B
2:
  calendar_div 60000
  calendar_div 60
  calendar_mul A,100
  plus(A,C)
  imm(E,4)
  invoke(Ldate_digits)
Ldate_finish:
  date_char 0
  st(F,S,HEAP)
  mov A,H
  invoke(Lpool_string)
  imm(B,StrTag)
  bits(A,B)
  jump Ldate_return

Ldate_word:
  calendar_mul A,3
  plus(B,A)
  byte(a,B,0)
  put(a,F,0)
  byte(a,B,1)
  put(a,F,1)
  byte(a,B,2)
  put(a,F,2)
  plus(F,3)
  ret

Ldate_year:
  ld(A,R,0)
  imm(E,4)
  cmp A,0
  negv 1f
  imm(D,9999)
  cmp A,D
  ls Ldate_digits
  cmp G,DateISO
  ne 2f
  date_char 43
  jump 3f
1:
  date_char 45
  imm(B,0)
  minus(B,A)
  mov A,B
  cmp G,DateISO
  eq 3f
2:
  imm(D,9999)
  cmp A,D
  ls Ldate_digits
  imm(E,5)
  calendar_const D,99999
  cmp A,D
  ls Ldate_digits
3:
  imm(E,6)
Ldate_digits:
  plus(F,E)
  mov B,F
1:
  minus(B,1)
  calendar_div 10
  plus(C,48)
  put(c,B,0)
  minus(E,1)
  cmp E,0
  ne 1b
  ret

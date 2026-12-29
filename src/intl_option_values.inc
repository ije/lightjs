// Read and validate one option.

// P is the options object. K points at an option descriptor.
Lintl_option:
  entry
  mov R,K
  mov B,P
  keep(P,K)
  ld(P,SP,32)
  ld(K,SP,40)
  invoke(Lintl_option_value)
  take(P,K)
  leave

Lintl_option_value:
  entry
  imm(A,Tag)
  cmp B,A
  eq Lintl_option_default
  plus(A,1)
  cmp B,A
  eq Lthrow_to_object
  mov A,R
  plus(A,8)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  imm(B,Tag)
  cmp A,B
  eq Lintl_option_default
  byte(d,R,6)
  cmp D,1
  eq Lintl_option_boolean
  cmp D,2
  eq Lintl_option_integer
  cmp D,7
  ne 1f
  keep(A,R)
  invoke(Lis_truthy)
  cmp A,0
  take(A,R)
  eq Lreturn_false
  tagged B,3
  cmp A,B
  ne 1f
  addr(A,Lintl_grouping)
  jump Lreturn_string
1:
  imm(C,Template)
  invoke(Lunary)
  byte(d,R,6)
  cmp D,3
  eq Lintl_option_type
  untag A
  cmp D,4
  eq Lintl_option_currency
  cmp D,5
  eq Lintl_option_unit
  cmp D,6
  eq Lintl_option_zone
  mov B,R
  plus(B,52)
  invoke(Lintl_member)
  cmp A,0
  eq Lthrow_option
  byte(d,R,6)
  cmp D,7
  ne Lreturn_string
  byte(d,A,0)
  cmp D,116
  eq Lintl_option_default
  cmp D,102
  eq Lintl_option_default
  jump Lreturn_string

Lintl_option_default:
  byte(d,R,6)
  ld(B,R,0)
  mask(B,65535)
  cmp B,2
  eq Lintl_collator_default
  cmp D,6
  eq Lintl_default_zone
  cmp D,7
  ne 1f
  ld(B,SP,32)
  ld(B,B,INTL_notation)
  untag B
  byte(b,B,0)
  cmp B,99
  ne 3f
  addr(A,Lintl_min2)
  jump Lreturn_string
1:
  cmp D,4
  lo 2f
  ld(B,SP,32)
  ld(B,B,INTL_style)
  untag B
  byte(b,B,0)
  cmp D,4
  ne 1f
  cmp B,99
  eq Lthrow_currency_missing
  jump Lreturn_undefined
1:
  cmp B,117
  eq Lthrow_unit_missing
  jump Lreturn_undefined
2:
  cmp D,3
  ne 1f
  ld(B,R,0)
  shrq(B,16)
  mask(B,65535)
  cmp B,INTL_numberingSystem
  eq Lintl_default_numbering
  cmp B,INTL_calendar
  ne 1f
  ld(B,SP,32)
  ld(B,B,40)
  ld(A,B,LOCALE_CAL)
  imm(B,Tag)
  cmp A,B
  eq 2f
  untag A
  addr(B,Lintl_values_calendar)
  invoke(Lintl_member)
  cmp A,0
  ne Lreturn_string
2:
  ld(B,SP,32)
  ld(A,B,40)
  invoke(Lintl_locale_calendar)
  jnz(B,Lreturn_string)
  imm(D,3)
1:
3:
Lintl_option_static:
  mov A,R
  plus(A,40)
  byte(b,A,0)
  cmp B,0
  eq Lreturn_undefined
  cmp D,1
  eq Lreturn_false
  cmp D,2
  ne Lreturn_string
  mov A,B
  minus(A,48)
  invoke(Ldate_number)
  leave
// In: A = locale. Out: A = its calendar if it is not Gregorian, else B = 0.
// Clobbers: C-E
Lintl_locale_calendar:
  entry
  keep(A,A)
  ld(A,A,LOCALE_BASE)
  untag A
  addr(B,Lintl_locale_calendars)
  invoke(Llocale_alias)
  take(C,D)
  jnz(B,1f)
  ld(A,C,LOCALE_LANG)
  untag A
  addr(B,Lintl_locale_calendars)
  invoke(Llocale_alias)
  jz(B,2f)
1:
  byte(c,A,0)
  cmp C,103
  ne 2f
  imm(B,0)
2:
  leave

Lintl_locale_calendars:
  .asciz "fa","persian","lrc","persian","lrc-IQ","gregory","mzn","persian","ps","persian","ps-PK","gregory"
  .asciz "th","buddhist","ckb-IR","persian","shn-TH","buddhist","uz-AF","persian","uz-Arab","persian","uz-Arab-AF","persian",""
.p2align 2

Lintl_option_boolean:
  invoke(Lis_truthy)
  cmp A,0
  ne Lreturn_true
  jump Lreturn_false
Lintl_option_integer:
  invoke(Lto_number)
  mov E,A
  invoke(Ldate_integer)
  byte(b,R,7)
  cmp A,B
  lo Lthrow_option
  ld(C,R,0)
  shrq(C,32)
  mask(C,65535)
  cmp A,C
  hi Lthrow_option
  imm(B,DATE_INVALID)
  cmp E,B
  hi Lthrow_option
  mov B,A
  mov A,C
  invoke(Ldate_number)
  cmp E,A
  ls 1f
  imm(D,DATE_INVALID)
  cmp E,D
  ne Lthrow_option
1:
  mov A,B
  cmp C,4096
  lo 2f
  addr(B,Lintl_increment)
1:
  ld(D,B,0)
  mask(D,65535)
  cmp D,0
  eq Lthrow_option
  plus(B,2)
  cmp D,A
  ne 1b
2:
  invoke(Ldate_number)
  leave

Lintl_option_currency:
  mov C,A
  imm(B,3)
1:
  byte(d,C,0)
  bits(D,32)
  minus(D,97)
  cmp D,25
  hi Lthrow_currency
  plus(C,1)
  minus(B,1)
  cmp B,0
  ne 1b
  byte(d,C,0)
  cmp D,0
  ne Lthrow_currency
  mov G,A
  imm(B,3)
  invoke(Llocale_slice)
  mov C,A
  untag C
  imm(B,3)
1:
  byte(d,C,0)
  mask(D,-33)
  put(d,C,0)
  plus(C,1)
  minus(B,1)
  cmp B,0
  ne 1b
  leave

Lintl_option_type:
  invoke(Llocale_lower)
  keep(P,K)
  mov P,A
  invoke(Llocale_type)
  byte(b,P,0)
  cmp B,0
  ne Lthrow_option
  take(P,K)
  cmp A,0
  eq Lthrow_option
  ld(B,R,0)
  shrq(B,16)
  mask(B,65535)
  cmp B,INTL_calendar
  ne 1f
  addr(B,Llocale_types)
  invoke(Llocale_alias)
  addr(B,Lintl_values_calendar)
  jump 2f
1:
  cmp B,INTL_collation
  ne 1f
  addr(B,Lintl_values_collation)
  jump 2f
1:
  addr(B,Lintl_values_numberingSystem)
2:
  invoke(Lintl_member)
  cmp A,0
  eq Lintl_option_default
  jump Lreturn_string

Lintl_option_unit:
  mov R,A
  addr(B,Lintl_values_unit)
  invoke(Lintl_member)
  cmp A,0
  ne Lreturn_string
  mov C,R
1:
  byte(d,C,0)
  cmp D,0
  eq Lthrow_zone
  plus(C,1)
  cmp D,45
  ne 1b
  byte(d,C,0)
  cmp D,112
  ne 1b
  byte(d,C,1)
  cmp D,101
  ne 1b
  byte(d,C,2)
  cmp D,114
  ne 1b
  byte(d,C,3)
  cmp D,45
  ne 1b
  mov B,C
  minus(B,R)
  minus(B,1)
  mov G,R
  invoke(Llocale_slice)
  untag A
  addr(B,Lintl_values_unit)
  invoke(Lintl_member)
  cmp A,0
  eq Lthrow_option
  mov A,G
  plus(A,5)
  addr(B,Lintl_values_unit)
  invoke(Lintl_member)
  cmp A,0
  eq Lthrow_option
  mov A,R
  jump Lreturn_string

Lintl_option_zone:
  mov R,A
  addr(G,Lintl_values_timeZone)
1:
  mov B,G
  mov C,R
2:
  byte(d,B,0)
  byte(e,C,0)
  bits(E,32)
  mov F,D
  bits(F,32)
  cmp E,F
  ne 3f
  plus(B,1)
  plus(C,1)
  cmp D,0
  ne 2b
  mov A,G
  jump Lintl_set_zone
3:
  invoke(Lskip_name)
  byte(d,G,0)
  cmp D,0
  ne 1b
  mov A,R
Lintl_set_zone:
  // The final 48 bytes mirror Temporal's zone, offset and transition slots.
  ld(R,SP,32)
  imm(B,1)
  st(B,R,480)
  plus(R,INTL_SIZE-48-TEMPORAL_ZONE)
  imm(B,StrTag)
  bits(A,B)
  invoke(Ltemporal_zone)
  ld(A,R,TEMPORAL_ZONE)
  leave
Lintl_default_zone:
  ld(R,SP,32)
  plus(R,INTL_SIZE-48-TEMPORAL_ZONE)
  invoke(Ltemporal_default_zone)
  ld(A,R,TEMPORAL_ZONE)
  leave

#define LOCALE_MAX 208
#define LOCALE_REGDATA 216
#define LOCALE_LANGDATA 224
Llocale_world: .asciz "001"
Llocale_fallback: .asciz "emoji,eor;latn"
Llocale_ltr: .asciz "ltr"
Llocale_rtl: .asciz "rtl"
Llocale_direction: .asciz "direction"
Llocale_first: .asciz "firstDay"
Llocale_weekend: .asciz "weekend"
.p2align 2

// Resolve likely subtags in descending order of specificity.
Llocale_unknown: .asciz "en-Latn-US"
.p2align 2
Llocale_data:
  entry
  mov R,A
  ld(A,R,LOCALE_MAX)
  cmp A,0
  ne Llocale_cached
  // An undefined language has a table without the language in its keys.
  ld(G,R,LOCALE_LANG)
  untag G
  intl_table(H,TABLE_MAXIMUM)
  ld(C,G,0)
  low32 C
  calendar_const D,0x646e75
  cmp C,D
  ne 1f
  intl_table(H,TABLE_UNDEFINED)
  imm(G,0)
1:
  ld(B,R,LOCALE_SCRIPT)
  untag B
  ld(C,R,LOCALE_REGION)
  untag C
  bits(C,B)
  cmp C,0
  eq Llocale_by_language
  mov A,G
  invoke(Llocale_join)
  keep(A,R)
  ld(B,R,LOCALE_REGION)
  untag B
  invoke(Llocale_join)
  mov B,H
  invoke(Llocale_find)
  take(C,R)
  cmp B,0
  ne 3f
  cmp C,0
  eq Llocale_by_language
  mov A,C
  mov B,H
  invoke(Llocale_find)
  cmp B,0
  ne 3f
  ld(B,R,LOCALE_REGION)
  untag B
  cmp B,0
  eq Llocale_by_language
  mov A,G
  invoke(Llocale_join)
  mov B,H
  invoke(Llocale_find)
  cmp B,0
  ne 3f
Llocale_by_language:
  mov A,G
  cmp A,0
  ne 1f
  addr(A,Llocale_unknown)
  jump 3f
1:
  mov B,H
  invoke(Llocale_find)
  cmp B,0
  ne 3f
  byte(c,A,2)
  cmp C,0
  eq 1f
  byte(c,A,3)
  cmp C,0
  ne 3f
1:
  byte(c,A,0)
  minus(C,96)
  calendar_mul C,27
  byte(d,A,1)
  plus(C,D)
  minus(C,96)
  calendar_mul C,27
  byte(d,A,2)
  cmp D,0
  eq 2f
  plus(C,D)
  minus(C,96)
2:
  keep(A,C)
  mov A,C
  shlq(A,16)
  intl_table(B,TABLE_LIKELY)
  invoke(Lnormalize_find)
  low32 B
  mov E,B
  shrq(E,16)
  take(A,C)
  cmp E,C
  ne 3f
  mov G,B
  mask(G,255)
  shlq(G,2)
  intl_table(D,TABLE_REGIONS)
  plus(G,D)
  shrq(B,8)
  mask(B,255)
  calendar_mul B,5
  intl_table(D,TABLE_SCRIPTS)
  plus(B,D)
  invoke(Llocale_join)
  mov B,G
  invoke(Llocale_join)
3:
  imm(B,StrTag)
  bits(A,B)
  imm(B,Tag)
  invoke(Llocale_new)
  untag A
  st(A,R,LOCALE_MAX)
  mov D,A
  imm(B,Tag)
  ld(C,R,LOCALE_SCRIPT)
  cmp B,C
  eq 1f
  st(C,D,LOCALE_SCRIPT)
1:
  ld(C,R,LOCALE_REGION)
  cmp B,C
  eq 1f
  st(C,D,LOCALE_REGION)
1:
  ld(A,R,LOCALE_OVERRIDE)
  cmp A,0
  ne 2f
  ld(A,R,LOCALE_REGION)
  untag A
  cmp A,0
  ne 5f
  ld(A,R,LOCALE_SUBDIVISION)
  cmp A,0
  eq 4f
2:
  record_cell B,8
  byte(c,A,0)
  byte(e,A,1)
  cmp C,97
  lo 3f
  minus(C,32)
  minus(E,32)
  put(c,B,0)
  put(e,B,1)
  imm(C,0)
  put(c,B,2)
  jump 3f
3:
  cmp C,32
  hs 7f
  mov A,B
  jump 5f
7:
  put(c,B,0)
  put(e,B,1)
  byte(c,A,2)
  put(c,B,2)
  imm(C,0)
  put(c,B,3)
  mov A,B
  jump 5f
4:
  ld(A,D,LOCALE_REGION)
  untag A
  cmp A,0
  ne 5f
  addr(A,Llocale_world)
5:
  keep(A,R)
  intl_table(B,TABLE_REGION)
  invoke(Llocale_find)
  cmp B,0
  ne 6f
  addr(A,Llocale_world)
  intl_table(B,TABLE_REGION)
  invoke(Llocale_find)
6:
  st(A,R,LOCALE_REGDATA)
  take(B,R)
  ld(A,R,LOCALE_LANG)
  untag A
  ld(C,R,LOCALE_REGION)
  imm(D,Tag)
  cmp C,D
  ne 1f
  byte(c,B,0)
  cmp C,48
  ne 7f
1:
  invoke(Llocale_join)
  intl_table(B,TABLE_LANGUAGE)
  invoke(Llocale_find)
  cmp B,0
  ne 8f
  ld(A,R,LOCALE_LANG)
  untag A
7:
  intl_table(B,TABLE_LANGUAGE)
  invoke(Llocale_find)
  cmp B,0
  ne 8f
  addr(A,Llocale_fallback)
8:
  st(A,R,LOCALE_LANGDATA)
Llocale_cached:
  ld(A,R,LOCALE_MAX)
  leave

Llocale_info:
  keep(A,R)
  invoke(Llocale_data)
  take(C,G)
  mov R,C
  cmp G,19
  ls Llocale_subtags
  cmp G,24
  eq Llocale_direction_info
  cmp G,26
  eq Llocale_week_info
  cmp G,25
  eq Llocale_zones
  mov D,G
  minus(D,20)
  shlq(D,3)
  cmp G,22
  lo 1f
  plus(D,8)
  cmp G,23
  ne 1f
  plus(D,16)
1:
  plus(D,R)
  ld(A,D,LOCALE_CAL)
  imm(B,Tag)
  cmp A,B
  ne Llocale_single_value
  cmp G,20
  ne 2f
  ld(G,R,LOCALE_REGDATA)
  plus(G,8)
  jump Llocale_array
2:
  cmp G,21
  ne 2f
  ld(G,R,LOCALE_LANGDATA)
  jump Llocale_array
2:
  ld(B,R,LOCALE_LANGDATA)
  invoke(Llocale_advance)
  cmp G,23
  ne 2f
  mov G,B
  jump Llocale_array
2:
  invoke(Llocale_advance)
  byte(a,B,0)
  cmp A,0
  ne 3f
  ld(B,R,LOCALE_REGDATA)
  plus(B,4)
3:
  mov G,B
  imm(B,3)
  invoke(Llocale_slice)
Llocale_single_value:
  keep(A,A)
  mov B,SP
  imm(A,1)
  imm(C,ArrayOf)
  invoke(Lunary)
  plus(SP,16)
  leave

Llocale_basic:
  entry
  keep(A,G)
  ld(B,A,LOCALE_SCRIPT)
  untag B
  ld(A,A,LOCALE_LANG)
  untag A
  invoke(Llocale_join)
  ld(C,SP,0)
  ld(B,C,LOCALE_REGION)
  untag B
  invoke(Llocale_join)
  take(C,G)
  leave

Llocale_subtags:
  invoke(Llocale_basic)
  cmp G,19
  ne 1f
  // Drop subtags only when adding likely subtags recovers the same
  // maximum. Prefer language, then language-region, then language-script.
  imm(G,0)
  keep(A,G)
2:
  ld(C,R,LOCALE_MAX)
  ld(A,C,LOCALE_LANG)
  untag A
  cmp G,0
  eq 3f
  ld(B,C,LOCALE_REGION)
  cmp G,1
  eq 4f
  ld(B,C,LOCALE_SCRIPT)
4:
  untag B
  invoke(Llocale_join)
3:
  keep(A,G)
  imm(B,StrTag)
  bits(A,B)
  imm(B,Tag)
  invoke(Llocale_new)
  untag A
  invoke(Llocale_data)
  invoke(Llocale_basic)
  ld(B,SP,16)
  invoke(Lstring_compare)
  cmp A,0
  take(A,G)
  eq 3f
  plus(G,1)
  cmp G,3
  lo 2b
  ld(A,SP,0)
3:
  plus(SP,16)
1:
  ld(B,R,LOCALE_VARIANTS)
  untag B
  invoke(Llocale_join)
  ld(B,R,LOCALE_EXT_LIST)
  invoke(Llocale_flatten)
  ld(B,R,LOCALE_PRIVATE)
  invoke(Llocale_join)
  imm(B,StrTag)
  bits(A,B)
  imm(B,Tag)
  invoke(Llocale_new)
  leave

Llocale_direction_info:
  ld(A,A,LOCALE_SCRIPT)
  untag A
  imm(R,Tag)
  cmp A,0
  eq 2f
  mov G,A
  addr(B,Lintl_rtl)
  invoke(Lintl_member)
  cmp A,0
  ne 1f
  mov A,G
  addr(B,Lintl_ltr)
  invoke(Lintl_member)
  cmp A,0
  eq 2f
  addr(R,Llocale_ltr)
  jump 3f
1:
  addr(R,Llocale_rtl)
3:
  imm(A,StrTag)
  bits(R,A)
2:
  invoke(Lnew_object)
  mov A,R
  addr(B,Llocale_direction)
  invoke(Ladd_property)
  tag_object A,C
  leave

Llocale_week_info:
  invoke(Lnew_object)
  keep(C,R)
  ld(B,R,LOCALE_REGDATA)
  byte(a,B,0)
  minus(A,48)
  ld(D,R,96)
  untag D
  cmp D,0
  eq 4f
  addr(B,Llocale_days+4)
  imm(E,1)
1:
  mov G,B
  mov F,D
2:
  byte(c,G,0)
  byte(h,F,0)
  cmp C,H
  ne 3f
  plus(F,1)
  plus(G,1)
  cmp C,0
  ne 2b
  mov A,E
  jump 4f
3:
  plus(B,4)
  plus(E,1)
  cmp E,7
  ls 1b
4:
  invoke(Ldate_number)
  ld(C,SP,0)
  addr(B,Llocale_first)
  invoke(Ladd_property)
  ld(B,R,LOCALE_REGDATA)
  byte(a,B,1)
  minus(A,48)
  byte(e,B,2)
  minus(E,48)
  mov F,A
  invoke(Ldate_number)
  keep(A,A)
  imm(A,1)
  cmp E,F
  eq 1f
  mov A,E
  invoke(Ldate_number)
  keep(A,A)
  imm(A,2)
1:
  mov B,SP
  imm(C,ArrayOf)
  invoke(Lunary)
  mov SP,F
  take(C,R)
  addr(B,Llocale_weekend)
  invoke(Ladd_property)
  tag_object A,C
  leave

Llocale_zones:
  ld(A,R,LOCALE_REGION)
  imm(B,Tag)
  cmp A,B
  eq Lreturn_undefined
  ld(B,R,LOCALE_REGDATA)
  invoke(Llocale_advance)
  mov G,B
  jump Llocale_array

Llocale_advance:
  byte(a,B,0)
  cmp A,0
  eq 2f
  plus(B,1)
  cmp A,59
  ne Llocale_advance
2:
  ret

Llocale_array:
  keep(G,R)
  imm(C,91)
  invoke(Lunary)
  take(G,R)
  mov R,A
1:
  mov B,G
2:
  byte(c,B,0)
  cmp C,0
  eq 3f
  cmp C,59
  eq 3f
  cmp C,44
  eq 3f
  plus(B,1)
  jump 2b
3:
  minus(B,G)
  cmp B,0
  eq 4f
  invoke(Llocale_slice)
  mov B,R
  keep(G,R)
  imm(C,91)
  invoke(Lbinary)
  take(G,R)
  byte(c,G,0)
  plus(G,1)
  cmp C,44
  eq 1b
4:
  mov A,R
  leave

Llocale_slice:
  entry
  ld(A,S,HEAP)
  mov D,A
  plus(D,B)
  plus(D,1)
  mov C,S
  plus(C,SCRIPT_SIZE)
  cmp D,C
  hi Lthrow_limit
  st(D,S,HEAP)
  mov D,A
1:
  cmp B,0
  eq 2f
  byte(e,G,0)
  put(e,D,0)
  plus(G,1)
  plus(D,1)
  minus(B,1)
  jump 1b
2:
  imm(E,0)
  put(e,D,0)
  jump Lreturn_pooled_string

// The rules of the language, or zero.
#define INTL_sortMode 464
#define INTL_nativeScripts 472  // ranges that sort before Latin or 0
#define COLLATION_RANGES 10  // two starts with their sizes and flags
Lintl_sort_default: .asciz "default"
Lintl_thai: .asciz "th",""
Lintl_upper_first: .asciz "da","mt",""
Lintl_upper_name: .asciz "upper"
#include "intl_collation_data.inc"

Lintl_collator_default:
  ld(B,R,0)
  shrq(B,16)
  mask(B,65535)
  ld(C,SP,32)
  ld(C,C,40)
  cmp B,INTL_numeric
  ne 1f
  ld(A,C,LOCALE_NUMERIC)
  leave
1:
  cmp B,INTL_caseFirst
  ne 2f
  ld(A,C,112)
  untag A
  cmp A,0
  eq 1f
  addr(B,Llocale_case)
  invoke(Lintl_member)
  cmp A,0
  ne Lreturn_string
1:
  ld(C,SP,32)
  ld(C,C,40)
  ld(A,C,LOCALE_LANG)
  untag A
  addr(B,Lintl_upper_first)
  invoke(Lintl_member)
  cmp A,0
  imm(D,0)
  eq Lintl_option_static
  addr(A,Lintl_upper_name)
  jump Lreturn_string
2:
  cmp B,INTL_ignorePunctuation
  ne Lintl_option_static
  ld(A,C,LOCALE_LANG)
  untag A
  addr(B,Lintl_thai)
  invoke(Lintl_member)
  cmp A,0
  eq Lreturn_false
  jump Lreturn_true

// Locale data starts with the comma-separated supported collations.
Lintl_collation:
  ld(B,R,40)
  ld(B,B,LOCALE_LANGDATA)
  untag A
  cmp A,0
  eq 5f
1:
  mov C,A
2:
  byte(d,B,0)
  byte(e,C,0)
  cmp D,44
  eq 3f
  cmp D,59
  eq 3f
  cmp D,0
  eq 3f
  plus(B,1)
  plus(C,1)
  cmp D,E
  eq 2b
4:
  byte(d,B,0)
  plus(B,1)
  cmp D,44
  eq 1b
  cmp D,59
  eq 4f
  cmp D,0
  ne 4b
4:
  imm(A,0)
5:
  ret
3:
  cmp E,0
  eq 5b
  cmp D,44
  ne 4b
  plus(B,1)
  jump 1b

Lintl_collator_defaults:
  ld(A,R,40)
  invoke(Llocale_data)
  ld(A,R,INTL_collation)
  invoke(Lintl_collation)
  cmp A,0
  ne 1f
  ld(B,R,40)
  ld(A,B,88)
  invoke(Lintl_collation)
  cmp A,0
  ne 1f
  addr(A,Lintl_sort_default)
1:
  imm(B,StrTag)
  bits(A,B)
  st(A,R,INTL_collation)
  ld(B,R,40)
  ld(B,B,88)
  addr(C,Llocale_keywords+3)
  invoke(Lintl_resolved_key)
  ld(A,R,INTL_caseFirst)
  ld(B,R,40)
  ld(B,B,112)
  addr(C,Llocale_keywords+12)
  invoke(Lintl_resolved_key)
  ld(B,R,40)
  ld(C,B,LOCALE_NUMERIC)
  ld(A,R,INTL_numeric)
  cmp A,C
  ne 4f
  ld(B,B,LOCALE_KEY_LIST)
2:
  cmp B,0
  eq 4f
  ld(D,B,8)
  ld(D,D,0)
  mask(D,65535)
  imm(E,0x6e6b)
  cmp D,E
  eq 3f
  ld(B,B,0)
  jump 2b
3:
  mask(A,1)
  cmp A,0
  addr(A,Llocale_false)
  eq 3f
  addr(A,Lempty)
3:
  imm(B,StrTag)
  bits(A,B)
  mov B,A
  addr(C,Llocale_keywords+15)
  invoke(Lintl_resolved_key)
4:
  addr(A,Lintl_collation_languages)
  ld(D,R,INTL_collation)
  untag D
  ld(D,D,0)
  mask(D,65535)
  // phonebk
  imm(E,0x6870)
  cmp D,E
  eq 1f
  ld(A,R,40)
  ld(A,A,LOCALE_LANG)
  untag A
  // A search in German also reads ä as ae.
  ld(D,R,INTL_usage)
  untag D
  byte(d,D,1)
  cmp D,101
  ne 1f
  ld(D,A,0)
  low32 D
  imm(E,0x6564)
  cmp D,E
  ne 1f
  addr(A,Lintl_collation_languages)
1:
  addr(B,Lintl_collation_languages)
  invoke(Llocale_alias)
  cmp B,0
  eq 1f
  byte(a,A,0)
  shlq(A,1)
  addr(B,Lintl_collation_offsets-2)
  plus(A,B)
  ld16(a,A,0)
  shlq(A,2)
  addr(B,Lintl_collation_rules)
  plus(B,A)
1:
  st(B,R,INTL_sortMode)
  mov A,R
  addr(B,Lintl_collation_scripts)
  invoke(Lintl_local_entry)
  jz(B,1f)
  byte(a,A,0)
  minus(A,1)
  calendar_mul A,COLLATION_RANGES
  addr(B,Lintl_collation_ranges)
  plus(B,A)
1:
  // Chinese has more orders of ideographs: Pinyin, strokes and the others.
  ld(C,R,INTL_collation)
  untag C
  byte(c,C,0)
  jz(B,2f)
  ld16(d,B,0)
  imm(E,0x3400)
  cmp D,E
  ne 2f
  imm(D,RANGE_UNIHAN)
  cmp C,117
  eq 1f
  cmp C,122
  eq 1f
  imm(D,RANGE_PINYIN)
  cmp C,112
  eq 1f
  cmp C,115
  ne 2f
  imm(D,RANGE_STROKE)
1:
  mov B,D
  calendar_mul B,COLLATION_RANGES
  addr(A,Lintl_collation_ranges)
  plus(B,A)
2:
  st(B,R,INTL_nativeScripts)
  jump Lintl_initialized

#include "intl_collate.inc"

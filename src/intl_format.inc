#include "intl_options.inc"
  js_text Lintl_locale,"locale"
  js_text Lintl_numeric,"numeric"
  js_text Lintl_grouping,"always"
  js_text Lintl_more,"morePrecision"
Lintl_number_tail:
  .byte INTL_useGrouping/8, INTL_notation/8, INTL_compactDisplay/8, INTL_signDisplay/8
  .byte INTL_roundingIncrement/8, INTL_roundingMode/8, INTL_roundingPriority/8, INTL_trailingZeroDisplay/8, 0
Lintl_date_order:
  .byte INTL_calendar/8, INTL_numberingSystem/8, INTL_timeZone/8, INTL_hourCycle/8, INTL_hour12/8
  .byte INTL_weekday/8, INTL_era/8, INTL_year/8, INTL_month/8, INTL_day/8, INTL_dayPeriod/8
  .byte INTL_hour/8, INTL_minute/8, INTL_second/8, INTL_fractionalSecondDigits/8
  .byte INTL_timeZoneName/8, INTL_dateStyle/8, INTL_timeStyle/8, 0
Lintl_list_order: .byte INTL_type/8, INTL_style/8, 0
Lintl_collator_order:
  .byte INTL_usage/8, INTL_sensitivity/8, INTL_ignorePunctuation/8, INTL_collation/8, INTL_numeric/8, INTL_caseFirst/8, 0
.p2align 1
Lintl_increment: .short 1,2,5,10,20,25,50,100,200,250,500,1000,2000,2500,5000,0
.p2align 2

Lintl_supported_method:
  imm(A,Tag)
  cmp F,0
  eq 1f
  ld(A,D,-16)
1:
  cmp C,IntlCanonical
  ne 2f
  invoke(Lintl_list)
  leave
2:
  keep(F,D)
  invoke(Lintl_supported_list)
  take(F,D)
  cmp F,2
  lo 3f
  keep(A,R)
  keep(P,K)
  ld(P,D,-32)
  addr(K,Lintl_matcher)
  invoke(Lintl_option)
  take(P,K)
  take(A,R)
3:
  leave

Lintl_format_new:
  keep(P,K)
  keep(B,R)
  invoke(Lintl_supported_list)
  untag A
  ld(B,A,0)
  cmp B,0
  ne 1f
  addr(A,Lintl_default)
  imm(B,StrTag)
  bits(A,B)
  jump 2f
1:
  ld(A,A,16)
  ld(A,A,0)
2:
  imm(B,Tag)
  invoke(Llocale_new)
  untag A
  take(P,R)
  keep(A,R)
  // Only the older classes convert primitive options.
  .irp class,IntlList,IntlDisplay,IntlDuration,IntlSegmenter
    cmp R,\class
    eq 2f
  .endr
  jump 1f
2:
  imm(B,Tag)
  cmp P,B
  eq 1f
  imm(B,ArrTag)
  cmp P,B
  hs 1f
  mov A,P
  invoke(Lcallable)
  ne Lthrow_intl_options
1:
  mov C,R
  invoke(Lintl_alloc)
  take(B,R)
  mov D,R
  minus(D,IntlLocale)
  shrq(D,1)
  addr(E,Lintl_classes)
  plus(D,E)
  ld(D,D,0)
  mask(D,65535)
  st(D,C,56)
  st(B,C,40)
  ld(A,B,LOCALE_BASE)
  st(A,C,32)
  mov R,C
  addr(K,Lintl_options)
1:
  ld(D,R,56)
  ld(E,K,0)
  mask(E,D)
  cmp E,0
  eq 2f
  invoke(Lintl_option)
  ld(D,K,0)
  shrq(D,16)
  mask(D,65535)
  mov B,D
  plus(D,R)
  st(A,D,0)
  // The type of display names has no default.
  cmp B,INTL_type
  ne 3f
  ld(D,R,8)
  cmp D,IntlDisplay
  ne 3f
  imm(D,Tag)
  cmp A,D
  eq Lthrow_display_type
3:
  minus(B,INTL_units)
  ld(A,R,8)
  cmp A,IntlDuration
  ne 2f
  cmp B,160
  hs 2f
  mask(B,8)
  cmp B,0
  eq 2f
  invoke(Lintl_duration_unit)
2:
  byte(d,K,39)
  plus(K,D)
  addr(D,Lintl_options_end)
  cmp K,D
  lo 1b
  ld(A,R,INTL_numberingSystem)
  cmp A,0
  eq 1f
  invoke(Lintl_set_numbering)
1:
  ld(B,R,8)
  cmp B,IntlCollator
  eq Lintl_collator_defaults
  cmp B,IntlNumber
  eq Lintl_number_defaults
  cmp B,IntlPlural
  eq Lintl_number_defaults
  cmp B,IntlDateTime
  eq Lintl_date_defaults
  cmp B,IntlDuration
  eq Lintl_duration_defaults
  cmp B,IntlDisplay
  ne Lintl_initialized
  ld(A,R,INTL_type)
  untag A
  byte(b,A,0)
  cmp B,108
  eq Lintl_initialized
  imm(A,Tag)
  st(A,R,INTL_languageDisplay)
Lintl_initialized:
  tag_object A,R
  take(P,K)
  leave

#include "intl_option_values.inc"
#include "intl_defaults.inc"

Lintl_format_method:
  cmp R,4
  ne Lintl_format_value
  mov R,A
  invoke(Lnew_object)
  ld(A,R,32)
  addr(B,Lintl_locale)
  invoke(Ladd_property)
  ld(A,R,8)
  addr(G,Lintl_date_order)
  cmp A,IntlDateTime
  eq Lintl_resolved_order
  addr(G,Lintl_list_order)
  cmp A,IntlList
  eq Lintl_resolved_order
  addr(G,Lintl_collator_order)
  cmp A,IntlCollator
  eq Lintl_resolved_order
  addr(G,Lintl_options)
1:
  ld(H,R,56)
  ld(D,G,0)
  mov E,D
  mask(E,H)
  cmp E,0
  eq 2f
  shrq(D,16)
  mask(D,65535)
  cmp D,INTL_localeMatcher
  eq 2f
  cmp D,INTL_formatMatcher
  eq 2f
  ld(A,R,8)
  cmp A,IntlNumber
  ne 3f
  cmp D,INTL_notation
  eq 2f
  cmp D,INTL_roundingIncrement
  eq Lintl_resolved_number_tail
3:
  cmp D,INTL_numberingSystem
  ne 3f
  ld(A,R,8)
  cmp A,IntlRelative
  eq 2f
3:
  cmp D,INTL_roundingIncrement
  ne 3f
  ld(E,R,8)
  cmp E,IntlPlural
  ne 3f
  keep(C,G)
  invoke(Lintl_plural_values)
  take(C,G)
  addr(B,Lintl_categories)
  invoke(Ladd_property)
  imm(D,INTL_roundingIncrement)
3:
  plus(D,R)
  ld(A,D,0)
  imm(B,Tag)
  cmp A,B
  eq 2f
  mov B,G
  plus(B,8)
  invoke(Ladd_property)
2:
  byte(a,G,39)
  plus(G,A)
  addr(A,Lintl_options_end)
  cmp G,A
  lo 1b
  ld(A,R,8)
  cmp A,IntlRelative
  ne 1f
  ld(A,R,INTL_numberingSystem)
  addr(B,Lintl_numbering)
  invoke(Ladd_property)
1:
  tag_object A,C
  leave

// Several formatters expose options in a different order from the
// constructor's property reads.
Lintl_resolved_number_tail:
  addr(G,Lintl_number_tail)
Lintl_resolved_order:
1:
  byte(d,G,0)
  cmp D,0
  eq 4f
  plus(G,1)
  shlq(D,3)
  mov A,D
  plus(A,R)
  ld(A,A,0)
  imm(B,Tag)
  cmp A,B
  eq 1b
  addr(B,Lintl_options)
2:
  ld(E,B,0)
  shrq(E,16)
  mask(E,65535)
  cmp E,D
  eq 3f
  byte(e,B,39)
  plus(B,E)
  addr(E,Lintl_options_end)
  cmp B,E
  lo 2b
  jump Lthrow_limit
3:
  plus(B,8)
  invoke(Ladd_property)
  jump 1b
4:
  tag_object A,C
  leave

Lintl_format_value:
  mov G,R
  mov R,A
  cmp G,28
  ls Lintl_bound
  imm(A,Tag)
  mov B,A
  cmp F,0
  eq 1f
  ld(A,D,-16)
  cmp F,2
  lo 1f
  ld(B,D,-32)
1:
  cmp C,IntlCollator
  eq Lintl_compare
  cmp C,IntlSegmenter
  eq Lintl_segment
  cmp C,IntlDisplay
  eq Lintl_display
Lintl_call:
  minus(SP,176)
  check_stack
  st(R,SP,64)
  mov R,SP
  st(G,R,72)
  st(C,R,104)
  st(B,R,112)
  imm(E,0)
  st(E,R,80)
  cmp G,30
  eq 1f
  cmp G,32
  ne 2f
1:
  keep(A,C)
  imm(C,91)
  invoke(Lunary)
  st(A,R,80)
  take(A,C)
2:
  ld(G,R,72)
  cmp G,31
  eq Lintl_range
  cmp G,32
  eq Lintl_range
  cmp C,IntlNumber
  eq Lintl_number
  cmp C,IntlDateTime
  eq Lintl_date
  cmp C,IntlList
  eq Lintl_format_list
  cmp C,IntlDuration
  eq Lintl_duration
  cmp C,IntlPlural
  eq Lintl_plural
  cmp C,IntlRelative
  eq Lintl_relative
  jump Lthrow_intl_object

// Getter results are stable bound function objects.
Lintl_bound:
  ld(A,R,48)
  cmp A,0
  ne 2f
  imm(B,88)
  invoke(Lallocate_object)
  imm(B,0)
  st(B,C,FRAME_SIZE)
  st(B,C,FN_START)
  st(B,C,FN_SIZE)
  st(B,C,80)
  addr(B,Lempty)
  st(B,C,FN_NAME)
  imm(B,BOUND+LEXICAL)
  st(B,C,FLAGS)
  imm(B,1)
  cmp G,27
  ne 1f
  imm(B,2)
1:
  st(B,C,ARITY)
  imm(B,Tag)
  ld(A,R,8)
  plus(A,37)
  plus(A,B)
  st(A,C,64)
  tag_object B,R
  st(B,C,72)
  mov A,C
  invoke(Lclosure)
  st(A,R,48)
2:
  leave

#include "intl_collator.inc"
#include "intl_parts.inc"
#include "intl_digits.inc"
#include "intl_format_plural.inc"
#include "intl_format_number.inc"
#include "intl_format_list.inc"
#include "intl_format_date.inc"
#include "intl_format_duration.inc"
#include "intl_format_range.inc"
#include "intl_format_relative.inc"
#include "intl_segmenter.inc"
#include "intl_display_names.inc"
#include "intl_currency.inc"

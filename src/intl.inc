#include "intl_data.inc"
#include "intl_locale.inc"
#include "intl_locale_info.inc"

.macro intl_class name,arity,bit
  .short \bit
  .byte \arity
  .asciz "Intl.\name"
  .p2align 5
.endm
.p2align 5
Lintl_classes:
  intl_class Locale,1,1
  intl_class Collator,0,2
  intl_class DateTimeFormat,0,4
  intl_class DisplayNames,2,8
  intl_class DurationFormat,0,16
  intl_class ListFormat,0,32
  intl_class NumberFormat,0,64
  intl_class PluralRules,0,128
  intl_class RelativeTimeFormat,0,256
  intl_class Segmenter,0,512

// Mask of classes, placement (static, method, getter), arity, name.
.macro intl_op classes,place,n,key
  .short \classes
  .byte \place,\n
  .asciz "\key"
  .p2align 5
.endm
Lintl_ops:
  intl_op 0,0,1,"getCanonicalLocales"
  intl_op 0,0,1,"supportedValuesOf"
  intl_op 1022,0,1,"supportedLocalesOf"
  intl_op 1022,1,0,"resolvedOptions"
  intl_op 1,1,0,"toString"
  intl_op 1,2,0,"get baseName"
  intl_op 1,2,0,"get language"
  intl_op 1,2,0,"get script"
  intl_op 1,2,0,"get region"
  intl_op 1,2,0,"get variants"
  intl_op 1,2,0,"get calendar"
  intl_op 1,2,0,"get collation"
  intl_op 1,2,0,"get firstDayOfWeek"
  intl_op 1,2,0,"get hourCycle"
  intl_op 1,2,0,"get caseFirst"
  intl_op 1,2,0,"get numeric"
  intl_op 1,2,0,"get numberingSystem"
  intl_op 1,1,0,"maximize"
  intl_op 1,1,0,"minimize"
  intl_op 1,1,0,"getCalendars"
  intl_op 1,1,0,"getCollations"
  intl_op 1,1,0,"getHourCycles"
  intl_op 1,1,0,"getNumberingSystems"
  intl_op 1,1,0,"getTextInfo"
  intl_op 1,1,0,"getTimeZones"
  intl_op 1,1,0,"getWeekInfo"
  intl_op 2,2,0,"get compare"
  intl_op 68,2,0,"get format"
  intl_op 304,1,1,"format"
  intl_op 372,1,1,"formatToParts"
  intl_op 68,1,2,"formatRange"
  intl_op 68,1,2,"formatRangeToParts"
  intl_op 8,1,1,"of"
  intl_op 128,1,1,"select"
  intl_op 128,1,2,"selectRange"
  intl_op 512,1,1,"segment"
  intl_op 0,1,1,""
  intl_op 0,1,1,"containing"
  intl_op 0,1,0,"[Symbol.iterator]"
  intl_op 0,1,0,"next"
Lintl_end:
  js_text Lintl_key,"Intl"
  js_text Lintl_legacy,"IntlLegacyConstructedSymbol"
  js_text Lintl_default,"en-US"
.p2align 2

Lintl_object:
  entry
  invoke(Lnew_object)
  mov R,C
  addr(G,Lintl_classes)
  tagged H,IntlLocale
1:
  mov A,H
  mov B,G
  plus(B,8)
  invoke(Ladd_property)
  imm(E,CONFIG+WRITABLE)
  st(E,D,24)
  plus(G,32)
  plus(H,64)
  addr(A,Lintl_ops)
  cmp G,A
  lo 1b
  proto_method Lintl_ops+4,IntlCanonical
  proto_method Lintl_ops+36,IntlValues
  addr(A,Lintl_key)
  invoke(Ltemporal_tag)
  tag_object A,R
  leave

Lintl_native:
  mov G,R
  mask(G,63)
  cmp G,0
  eq 1f
  minus(G,1)
  shlq(G,5)
  addr(A,Lintl_ops)
  plus(G,A)
  byte(h,G,3)
  plus(G,4)
  cmp R,IntlRelative+29
  eq 2f
  cmp R,IntlRelative+30
  ne Lnative_fields
2:
  imm(H,2)
  jump Lnative_fields
1:
  keep(C,R)
  invoke(Lnew_object)
  imm(A,Tag)
  plus(A,R)
  addr(B,Lconstructor_key)
  invoke(Ladd_property)
  imm(E,CONFIG+WRITABLE)
  st(E,D,24)
  mov G,R
  minus(G,IntlLocale)
  shrq(G,1)
  addr(B,Lintl_classes)
  plus(G,B)
  ld(H,G,0)
  mask(H,65535)
  mov A,G
  plus(A,3)
  invoke(Ltemporal_tag)
  keep(C,G)
  addr(G,Lintl_ops)
  imm(A,Tag)
  plus(R,A)
1:
  plus(R,1)
  ld(A,G,0)
  mask(A,H)
  cmp A,0
  eq 4f
  mov A,R
  mov B,G
  plus(B,4)
  byte(d,G,2)
  ld(C,SP,16)
  cmp D,0
  eq 2f
  ld(C,SP,0)
  cmp D,2
  ne 2f
  plus(B,4)
  invoke(Ladd_property)
  imm(E,ACCESSOR+CONFIG)
  jump 3f
2:
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
3:
  st(E,D,24)
4:
  plus(G,32)
  addr(A,Lintl_end)
  cmp G,A
  lo 1b
  take(A,G)
  take(C,R)
  imm(B,ObjTag)
  bits(A,B)
  byte(h,G,2)
  plus(G,8)
  jump Lnative_proto

Lintl_ctor:
  mov F,A
  mov D,R
  invoke(Lintl_new)
  mov D,R
  leave

Lintl_symbol:
  ld(A,S,INTL_FALLBACK)
  cmp A,0
  ne 1f
  entry
  addr(A,Lintl_legacy)
  imm(B,StrTag)
  bits(A,B)
  imm(C,SymbolFn)
  invoke(Lunary)
  st(A,S,INTL_FALLBACK)
  leave
1:
  ret

Lintl_method:
  entry
  mov R,C
  mask(R,63)
  cmp R,0
  ne 1f
  cmp C,IntlCollator
  eq 3f
  cmp C,IntlDateTime
  eq 2f
  cmp C,IntlNumber
  ne Lthrow_intl_new
2:
  imm(B,ObjTag)
  cmp A,B
  lo 3f
  mov R,A
  invoke(Lintl_new)
  keep(A,R)
  untag A
  ld(B,A,PROTO)
  mov A,R
  invoke(Lhas_proto)
  cmp A,0
  take(A,R)
  eq 4f
  keep(A,R)
  invoke(Lnew_object)
  take(A,R)
  addr(B,Ldata_key)
  invoke(Ladd_property)
  tag_object A,C
  keep(A,R)
  invoke(Lintl_symbol)
  mov B,A
  take(A,C)
  jump Ldefine_object
3:
  invoke(Lintl_new)
4:
  leave
1:
  cmp C,IntlValues
  eq Lintl_values
  cmp C,IntlCanonical
  eq Lintl_supported_method
  cmp R,3
  eq Lintl_supported_method
  mov B,A
  shrq(B,48)
  imm(E,0xfffd)
  cmp B,E
  ne Lthrow_intl_receiver
  untag A
  ld(B,A,8)
  minus(C,R)
  cmp C,IntlSegmenter
  ne 1f
  cmp R,38
  hs Lsegmenter_method
1:
  cmp C,B
  eq 3f
  cmp R,4
  eq 2f
  cmp R,28
  ne Lthrow_intl_kind
2:
  cmp C,IntlNumber
  eq 2f
  cmp C,IntlDateTime
  ne Lthrow_intl_kind
2:
  imm(B,ObjTag)
  bits(A,B)
  keep(C,A)
  imm(B,Tag)
  plus(C,B)
  string_key Lproto_key
  invoke(Llookup)
  mov B,A
  ld(A,SP,8)
  invoke(Lhas_proto)
  cmp A,0
  eq Lthrow_intl_object
  invoke(Lintl_symbol)
  ld(B,SP,8)
  imm(C,At)
  invoke(Lbinary)
  take(C,B)
  mov B,A
  shrq(B,48)
  imm(E,0xfffd)
  cmp B,E
  ne Lthrow_intl_object
  untag A
  ld(B,A,8)
  cmp B,C
  ne Lthrow_intl_object
3:
  cmp C,IntlLocale
  ne Lintl_format_method
  cmp R,17
  hi Llocale_info
  minus(R,5)
  shlq(R,3)
  plus(A,R)
  ld(A,A,32)
  leave

Lintl_new:
  entry
  mov R,C
  mask(C,63)
  cmp C,0
  ne Lthrow_intl_method
  cmp R,IntlSegmenter
  hi Lthrow_intl_method
  imm(A,Tag)
  mov B,A
  cmp F,0
  eq 1f
  ld(A,D,-16)
  cmp F,2
  lo 1f
  ld(B,D,-32)
1:
  cmp R,IntlLocale
  ne Lintl_format_new
  invoke(Llocale_new)
  leave

// Get a formatter for a call such as toLocaleString. Reuse the last one of
// the class when the locale is the same string and there are no options.
// In: C class, D arguments, F count. Out: A formatter. Clobbers: B-H, T.
Lintl_reuse:
  entry
  imm(E,Tag)
  mov A,E
  cmp F,0
  eq 1f
  ld(A,D,-16)
  cmp A,E
  eq 2f
  mov B,A
  shrq(B,47)
  imm(G,StrTag)
  shrq(G,47)
  cmp B,G
  ne 4f
2:
  cmp F,2
  lo 1f
  ld(B,D,-32)
  cmp B,E
  ne 4f
1:
  // Each class has a pair of the locale and the formatter.
  mov G,C
  minus(G,IntlCollator)
  shrq(G,2)
  ld(B,S,LOCAL_FORMATS)
  cmp B,0
  eq 2f
1:
  plus(G,B)
  ld(B,G,32)
  cmp B,A
  ne 3f
  ld(A,G,40)
  leave
2:
  keep(A,C)
  keep(D,F)
  keep(G,G)
  imm(B,128)
  invoke(Lallocate_object)
  st(C,S,LOCAL_FORMATS)
  mov B,C
  mov E,C
  plus(E,128)
  plus(C,32)
  imm(A,0)
2:
  st(A,C,0)
  plus(C,8)
  cmp C,E
  lo 2b
  take(G,E)
  take(D,F)
  take(A,C)
  jump 1b
3:
  keep(A,G)
  invoke(Lintl_new)
  take(B,G)
  st(B,G,32)
  st(A,G,40)
  leave
4:
  invoke(Lintl_new)
  leave

// Allocate a branded instance with empty internal slots.
Lintl_alloc:
  entry
  mov R,C
  imm(C,Tag)
  plus(C,R)
  string_key Lproto_key
  invoke(Llookup)
  keep(A,R)
  imm(B,256)
  cmp R,IntlLocale
  eq 1f
  imm(B,512)
1:
  invoke(Lallocate_object)
  take(B,R)
  st(B,C,PROTO)
  st(R,C,8)
  imm(B,0)
  mov D,C
  plus(D,32)
  mov E,C
  plus(E,256)
  cmp R,IntlLocale
  eq 1f
  plus(E,256)
1:
  st(B,D,0)
  plus(D,8)
  cmp D,E
  lo 1b
  leave

#define LOCALE_KEY 48  // more than the longest key of a list and a rest

// Look up the locale of a formatter in a list for Llocale_alias. Leave out its
// last subtags until the list has the rest.
// In: A = formatter, B = list
// Out: A = value, B = 0 if absent
// Clobbers: C, D, E, F
// Preserves: G, H, T, P, K, J, S, R
Lintl_local_entry:
  entry
  minus(SP,LOCALE_KEY)
  keep(B,G)
  ld(A,A,40)
  ld(A,A,LOCALE_BASE)
  untag A
  mov G,SP
  plus(G,16)
  mov D,G
  plus(D,LOCALE_KEY-1)
  mov C,G
1:
  byte(e,A,0)
  put(e,C,0)
  jz(E,2f)
  plus(A,1)
  plus(C,1)
  cmp C,D
  lo 1b
  imm(E,0)
  put(e,C,0)
2:
  mov F,C
3:
  mov A,G
  ld(B,SP,0)
  invoke(Llocale_alias)
  jnz(B,5f)
4:
  minus(F,1)
  cmp F,G
  ls 6f
  byte(c,F,0)
  cmp C,45
  ne 4b
  imm(C,0)
  put(c,F,0)
  jump 3b
6:
  // The lists have no under its other name nb.
  byte(c,G,0)
  cmp C,110
  ne 5f
  byte(c,G,1)
  cmp C,111
  ne 5f
  byte(c,G,2)
  jnz(C,5f)
  imm(C,98)
  put(c,G,1)
  jump 3b
5:
  take(C,G)
  plus(SP,LOCALE_KEY)
  leave

// Look up a string in a large list with an index like that of Llocale_find.
Lintl_find:
  byte(c,A,0)
  mask(C,31)
  shlq(C,1)
  plus(C,B)
  ld16(c,C,0)
  plus(B,C)
// Look up a raw string in a double-NUL-terminated list. Return a pointer
// to the canonical spelling in the list or zero when absent.
Lintl_member:
  mov H,B
1:
  byte(c,H,0)
  cmp C,0
  eq 4f
  mov D,A
  mov B,H
2:
  byte(c,H,0)
  byte(e,D,0)
  cmp C,E
  ne 3f
  plus(H,1)
  plus(D,1)
  cmp C,0
  ne 2b
  mov A,B
  ret
3:
  byte(c,H,0)
  plus(H,1)
  cmp C,0
  ne 3b
  jump 1b
4:
  imm(A,0)
  ret

Lintl_values:
  cmp F,0
  eq Lthrow_no_intl_key
  ld(A,D,-16)
  imm(C,Template)
  invoke(Lunary)
  mov R,A
  addr(G,Lintl_values_data)
1:
  byte(a,G,0)
  cmp A,0
  eq Lthrow_intl_key
  mov A,R
  mov B,G
  keep(G,R)
  invoke(Lstring_compare)
  take(G,R)
  keep(A,R)
  invoke(Lskip_name)
  take(A,R)
  cmp A,0
  eq Lintl_strings
2:
  byte(a,G,0)
  plus(G,1)
  cmp A,0
  eq 1b
  invoke(Lskip_name)
  jump 2b

Lintl_strings:
  keep(G,R)
  imm(C,91)
  invoke(Lunary)
  take(G,R)
  mov R,A
1:
  byte(a,G,0)
  cmp A,0
  eq 2f
  mov A,G
  text_value A
  mov B,R
  imm(C,91)
  keep(G,R)
  invoke(Lbinary)
  take(G,R)
  invoke(Lskip_name)
  jump 1b
2:
  mov A,R
  leave

Lintl_list:
  imm(B,0)
  jump 1f
Lintl_supported_list:
  imm(B,1)
1:
  entry
  keep(B,B)
  imm(B,0)
  keep(B,B)
  keep(A,B)
  mov R,SP
  imm(C,91)
  invoke(Lunary)
  st(A,R,16)
  ld(A,R,0)
  imm(B,Tag)
  cmp A,B
  eq Lintl_list_end
  plus(B,1)
  cmp A,B
  eq Lthrow_to_object
  mov C,A
  shrq(C,48)
  imm(B,0xfffa)
  cmp C,B
  hs 2f
  imm(C,Wrap)
  invoke(Lunary)
  st(A,R,0)
  jump 1f
2:
  eq Lintl_list_item
  plus(B,3)
  cmp C,B
  ne 1f
  mov B,A
  untag B
  ld(B,B,8)
  cmp B,IntlLocale
  eq Lintl_list_item
1:
  mov B,A
  addr(A,Llength_name)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  invoke(Lstring_integer)
  cmp A,0
  negv Lintl_list_end
  cmp A,262144
  hs Lthrow_limit
  st(A,R,8)
Lintl_list_next:
  ld(A,R,24)
  ld(B,R,8)
  cmp A,B
  hs Lintl_list_end
  plus(A,1)
  st(A,R,24)
  minus(A,1)
  invoke(Ldate_number)
  keep(A,R)
  mov B,A
  ld(A,R,0)
  imm(C,InOp)
  invoke(Lbinary)
  tagged B,2
  cmp A,B
  take(A,R)
  eq Lintl_list_next
  ld(B,R,0)
  imm(C,At)
  invoke(Lbinary)
Lintl_list_item:
  imm(B,Tag)
  invoke(Llocale_new)
  untag A
  ld(B,R,32)
  cmp B,0
  eq 1f
  keep(A,R)
  ld(A,A,LOCALE_LANG)
  untag A
  intl_table(B,TABLE_SUPPORTED)
  invoke(Lintl_find)
  cmp A,0
  take(A,R)
  eq Lintl_list_next
1:
  ld(A,A,LOCALE_TAG)
  ld(C,R,16)
  untag C
  ld(D,C,0)
  ld(C,C,16)
2:
  cmp D,0
  eq 3f
  ld(B,C,0)
  keep(A,R)
  keep(C,D)
  invoke(Lstring_compare)
  take(C,D)
  cmp A,0
  take(A,R)
  eq Lintl_list_next
  plus(C,8)
  minus(D,1)
  jump 2b
3:
  ld(B,R,16)
  imm(C,91)
  invoke(Lbinary)
  jump Lintl_list_next
Lintl_list_end:
  ld(A,R,16)
  plus(SP,48)
  leave

#include "intl_format.inc"

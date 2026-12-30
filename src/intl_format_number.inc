  js_text Lintl_integer,"integer"
  js_text Lintl_group,"group"
  js_text Lintl_decimal,"decimal"
  js_text Lintl_fraction,"fraction"
  js_text Lintl_minus,"minusSign"
  js_text Lintl_plus,"plusSign"
  js_text Lintl_positive,"+"
  js_text Lintl_negative,"-"
  js_text Lintl_nan,"nan"
  js_text Lintl_NaN,"NaN"
  js_text Lintl_infinite,"infinity"
  js_text Lintl_infinity,"∞",1
  js_text Lintl_percent,"percentSign"
  js_text Lintl_pct,"%"
  js_text Lintl_currency,"currency"
  js_text Lintl_unit,"unit"
  js_text Lintl_exponent,"E"
  js_text Lintl_exponent_sep,"exponentSeparator"
  js_text Lintl_exponent_sign,"exponentMinusSign"
  js_text Lintl_exponent_int,"exponentInteger"
  js_text Lintl_wide_minus,"−",1
  js_text Lintl_arabic_pct,"٪",1
  js_text Lintl_narrow_space," ",1
  js_text Lintl_account_open,"("
  js_text Lintl_account_close,")"
  js_text Lintl_compact_type,"compact"
Lintl_regional: .asciz "zh-TW","zh-Hant","zh-Hant-TW","zh-HK","en-IN","en-CA","en-AU","en-NZ",""
Lintl_nan_local: .asciz "zh-TW","非數值","zh-HK","非數值","zh-Hant","非數值","zh-Hant-TW","非數值","fi","epäluku","ru","не число","ar","ليس رقمًا",""
Lintl_usd_local:
  .asciz "ko","US$","zh","US$","zh-TW","US$","zh-HK","US$","zh-Hant","US$","zh-Hant-TW","US$"
  .asciz "en-CA","US$","en-AU","USD","en-NZ","US$","fr","$US","it","USD","pl","USD","pt","US$","es","US$","ar","US$","nl","US$",""
// Descending exponents precede the compact suffixes. Control bytes separate rows.
  js_text Lintl_short_en,"\014T\011B\006M\003K"
  js_text Lintl_long_en,"\014 trillion\011 billion\006 million\003 thousand"
Lintl_short_local:
  .asciz "de","\014 Bio.\011 Mrd.\006 Mio.","fr","\014 Bn\011 Md\006 M\003 k"
  .asciz "en-IN","\014LCr\012KCr\007Cr\005L\003K"
  .asciz "hi","\015 नील\013 ख॰\011 अ॰\007 क॰\005 लाख\003 हज़ार",""
Lintl_long_local:
  .asciz "de","\014 Billionen\011 Milliarden\006 Millionen\003 Tausend"
  .asciz "fr","\014 billions\011 milliards\006 millions\003 mille"
  .asciz "en-IN","\014 lakh crore\007 crore\005 lakh\003 thousand"
  .asciz "hi","\013 खरब\011 अरब\007 करोड़\005 लाख\003 हज़ार",""
Lintl_compact_local:
  .asciz "ja","\020京\014兆\010億\004万","ko","\014조\010억\004만\003천"
  .asciz "zh","\014万亿\010亿\004万","zh-TW","\014兆\010億\004萬"
  .asciz "zh-Hant","\014兆\010億\004萬","zh-Hant-TW","\014兆\010億\004萬",""
Lintl_symbols: .asciz "USD","$","EUR","€","GBP","£","JPY","¥","INR","₹","CNY","CN¥","CAD","CA$","AUD","A$","KRW","₩","BRL","R$","MXN","MX$","NZD","NZ$","HKD","HK$"
  .asciz "ILS","₪","PHP","₱","TWD","NT$","VND","₫","XAF","FCFA","XCD","EC$","XOF","F CFA","XPF","CFPF","XXX","¤",""
Lintl_narrow_symbols:
  .asciz "AFN","؋","AMD","֏","AOA","Kz","ARS","$","AUD","$","AZN","₼","BAM","KM","BBD","$","BDT","৳","BMD","$","BND","$"
  .asciz "BOB","Bs","BSD","$","BWP","P","BZD","$","CAD","$","CLP","$","CNY","¥","COP","$","CRC","₡","CUC","$","CUP","$"
  .asciz "CZK","Kč","DKK","kr","DOP","$","EGP","E£","FJD","$","FKP","£","GEL","₾","GHS","GH₵","GIP","£","GNF","FG","GTQ","Q"
  .asciz "GYD","$","HKD","$","HNL","L","HRK","kn","HUF","Ft","IDR","Rp","ISK","kr","JMD","$","KGS","⃀","KHR","៛","KMF","CF"
  .asciz "KPW","₩","KYD","$","KZT","₸","LAK","₭","LBP","L£","LKR","Rs","LRD","$","MGA","Ar","MMK","K","MNT","₮","MUR","Rs"
  .asciz "MXN","$","MYR","RM","NAD","$","NGN","₦","NIO","C$","NOK","kr","NPR","Rs","NZD","$","PKR","Rs","PLN","zł","PYG","₲"
  .asciz "RON","lei","RUB","₽","RWF","RF","SBD","$","SEK","kr","SGD","$","SHP","£","SRD","$","SSP","£","STN","Db","SYP","£"
  .asciz "THB","฿","TOP","T$","TRY","₺","TTD","$","TWD","$","UAH","₴","UYU","$","XCD","$","ZAR","R","ZMW","ZK",""
Lintl_currency0: .asciz "BIF","CLP","DJF","GNF","ISK","JPY","KMF","KRW","PYG","RWF","UGX","VND","VUV","XAF","XOF","XPF",""
Lintl_currency3: .asciz "BHD","IQD","JOD","KWD","LYD","OMR","TND",""
Lintl_currency4: .asciz "CLF","UYW",""
#include "intl_number_data.inc"
.p2align 2

// Find the unit names of a language and its plural rule.
// In: A = raw language, R = formatter
// Out: A = unit table; slots 464 and 496 of the formatter
Lintl_unit_table:
  entry
  intl_table(B,TABLE_UNIT_LANGUAGES)
  invoke(Llocale_alias)
  cmp B,0
  ne 1f
  intl_table(A,TABLE_UNIT_ENGLISH)
1:
  byte(a,A,0)
  minus(A,48)
  intl_table(B,TABLE_UNIT_RULES)
  plus(B,A)
  byte(b,B,0)
  minus(B,1)
  st(B,R,496)
  shlq(A,1)
  intl_table(B,TABLE_UNIT_OFFSETS)
  plus(A,B)
  ld(A,A,0)
  mask(A,65535)
  plus(A,B)
  st(A,R,464)
  ld(B,R,496)
  shlq(B,3)
  addr(C,Lintl_plural_rules)
  plus(B,C)
  st(B,R,496)
  leave

// Join the texts of a unit like "megabit-per-second" that has no row.
// In: R = formatter with its unit table
// Out: slot INTL_unitText = singular and plural in the style, or undefined
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
#define JOIN_TEXT 64
#define JOIN_SIZE 512
Lintl_unit_join:
  entry
  keep(P,K)
  imm(A,Tag)
  st(A,R,INTL_unitText)
  ld(P,R,INTL_unit)
  untag P
  mov A,P
  calendar_const C,0x2d726570
1:
  byte(b,A,0)
  jz(B,9f)
  plus(A,1)
  cmp B,45
  ne 1b
  ld32(b,A,0)
  cmp B,C
  ne 1b
  mov K,A
  mov A,P
  imm(D,PLURAL_ONE)
  invoke(Lintl_unit_label)
  jnz(E,9f)
  minus(SP,JOIN_SIZE)
  check_stack
  mov B,SP
2:
  byte(c,P,0)
  put(c,B,0)
  plus(P,1)
  plus(B,1)
  cmp P,K
  lo 2b
  imm(C,0)
  put(c,B,-1)
  mov A,K
  imm(D,PLURAL_ONE)
  invoke(Lintl_unit_label)
  mov G,A
  mov H,E
  mov K,SP
  plus(K,JOIN_TEXT)
  imm(F,PLURAL_ONE)
3:
  mov A,SP
  mov D,F
  invoke(Lintl_unit_label)
  byte(b,H,-1)
  cmp B,64
  ne 6f
  // The second unit goes before the number, which the first one can place.
  mov P,A
  mov D,E
  mov A,G
  mov E,H
  invoke(Lintl_unit_copy)
  mov A,P
  mov E,D
4:
  byte(b,P,0)
  plus(P,1)
  cmp B,64
  eq 5f
  cmp P,E
  lo 4b
  jump 7f
5:
  minus(K,1)
  jump 7f
6:
  invoke(Lintl_unit_copy)
  mov A,G
  mov E,H
7:
  invoke(Lintl_unit_copy)
  cmp F,PLURAL_OTHER
  eq 8f
  imm(F,PLURAL_OTHER)
  imm(B,126)
  put(b,K,0)
  plus(K,1)
  jump 3b
8:
  imm(B,0)
  put(b,K,0)
  mov A,SP
  plus(A,JOIN_TEXT)
  invoke(Lcopy_cstring)
  imm(B,StrTag)
  bits(A,B)
  st(A,R,INTL_unitText)
  plus(SP,JOIN_SIZE)
9:
  take(P,K)
  leave

// Append the text A..E at K. It is not empty.
// Out: K = end of the copy
// Clobbers: A, B
Lintl_unit_copy:
  byte(b,A,0)
  put(b,K,0)
  plus(A,1)
  plus(K,1)
  cmp A,E
  lo Lintl_unit_copy
  ret

// In: A = unit name, D = plural category, R = formatter
// Out: A..E = its text in the style of the formatter, E = 0 without a row
// Clobbers: B, C, D
Lintl_unit_label:
  ld(B,R,464)
  ld(C,R,INTL_unitDisplay)
  untag C
  byte(c,C,0)
// A unit name, B locale table, C style initial, D plural category.
// Return the raw pattern span A..E, including an optional prefix.
Lintl_unit_pattern:
  entry
  keep(C,D)
  invoke(Llocale_alias)
  cmp B,0
  ne 1f
  intl_table(B,TABLE_UNITS_EN)
  invoke(Llocale_alias)
1:
  take(C,D)
  cmp B,0
  eq 6f
  cmp C,115
  eq Lintl_unit_form
  imm(B,1)
  cmp C,110
  eq 2f
  imm(B,2)
2:
  byte(c,A,0)
  plus(A,1)
  cmp C,124
  ne 2b
  minus(B,1)
  cmp B,0
  ne 2b
  jump Lintl_unit_form
6:
  imm(E,0)
  leave

// Pick the text of plural category D in A.
Lintl_unit_joined:
  entry
Lintl_unit_form:
  mov E,A
4:
  byte(c,E,0)
  cmp C,0
  eq 5f
  cmp C,124
  eq 5f
  cmp C,126
  ne 7f
  cmp D,PLURAL_ONE
  eq 5f
  mov A,E
  plus(A,1)
7:
  plus(E,1)
  jump 4b
5:
  leave

// Find the text for a plural category in those of a currency.
// In: A = raw texts, D = PLURAL_* category
// Out: A = start of the text, E = its end
// Clobbers: C, D
// Preserves: B, F, G, H, T, P, K, J, S, R
Lintl_currency_text:
  mov E,A
1:
  byte(c,E,0)
  jz(C,3f)
  cmp C,126
  eq 2f
  plus(E,1)
  jump 1b
2:
  jz(D,3f)
  minus(D,1)
  plus(E,1)
  mov A,E
  jump 1b
3:
  ret

// Emit a label after its number. A leading space becomes a literal.
// In: A = label, B = part type, E = its end
// Clobbers: A, B, C, D, E, F, T
// Preserves: G, H, P, K, J, S, R
Lintl_unit_output:
  entry
  keep(B,B)
  byte(b,A,0)
  imm(C,1)
  cmp B,32
  eq 1f
  imm(C,2)
  cmp B,194
  ne 3f
  byte(b,A,1)
  cmp B,160
  eq 1f
  jump 2f
3:
  cmp B,226
  ne 2f
  byte(b,A,1)
  cmp B,128
  ne 2f
  byte(b,A,2)
  cmp B,175
  ne 2f
  imm(C,3)
1:
  mov D,A
  plus(D,C)
  keep(D,E)
  mov E,D
  addr(B,Lintl_literal)
  invoke(Lintl_fragment)
  take(A,E)
2:
  take(B,C)
  invoke(Lintl_fragment)
  leave

// Find the symbols and patterns of the formatter's locale.
// In: R = formatter
// Out: slot 480 of the formatter = row of Lintl_number_records
// Clobbers: A, B, C, D, E, F, H, T
// Preserves: G, P, K, J, S, R
Lintl_number_record:
  entry
  keep(G,G)
  ld(G,R,40)
  ld(A,G,LOCALE_LANG)
  untag A
  imm(B,0)
  imm(D,3)
1:
  calendar_mul B,27
  byte(c,A,0)
  cmp C,0
  eq 2f
  plus(A,1)
  mask(C,31)
  plus(B,C)
2:
  minus(D,1)
  cmp D,0
  ne 1b
  calendar_mul B,729
  mov D,B
  ld(A,G,LOCALE_REGION)
  untag A
  cmp A,0
  eq 4f
  byte(c,A,0)
  cmp C,57
  hi 3f
  // Latin America is the only area with its own row.
  cmp C,52
  ne 4f
  plus(D,1)
  jump 4f
3:
  mask(C,31)
  calendar_mul C,27
  plus(D,C)
  byte(c,A,1)
  mask(C,31)
  plus(D,C)
4:
  shlq(B,7)
  shlq(D,7)
  keep(B,B)
  ld(A,R,INTL_numberingSystem)
  untag A
  addr(G,Lintl_number_rows)
  imm(E,0)
  ld32(c,A,0)
  calendar_const B,0x62617261
  cmp C,B
  ne 5f
  addr(G,Lintl_number_arabic)
  imm(E,NUMBER_ARAB)
  byte(c,A,4)
  cmp C,0
  eq 5f
  imm(E,NUMBER_ARABEXT)
5:
  keep(E,E)
  mov A,D
  mov B,G
  keep(G,G)
  invoke(Lnormalize_find)
  take(G,T)
  low32 B
  mov C,B
  minus(C,A)
  cmp C,128
  lo 6f
  ld(A,SP,16)
  mov B,G
  invoke(Lnormalize_find)
  low32 B
  mov C,B
  minus(C,A)
  cmp C,128
  lo 6f
  ld(C,SP,0)
6:
  plus(SP,32)
  calendar_mul C,20
  addr(A,Lintl_number_records)
  plus(A,C)
  st(A,R,480)
  take(G,T)
  leave

// In: G language or regional locale, R formatter with style currency.
// Out: A text of the currency. Preserves G.
Lintl_money:
  entry
  ld(A,R,INTL_currency)
  imm(C,Tag)
  cmp A,C
  eq Lintl_money_end
  untag A
  ld(C,R,INTL_currencyDisplay)
  untag C
  byte(d,C,0)
  cmp D,99
  eq Lintl_money_end
  cmp D,115
  eq 1f
  byte(d,C,2)
  // narrowSymbol, but not name.
  cmp D,114
  eq 3f
  jump 4f
1:
  keep(A,G)
  ld(C,A,0)
  low32 C
  calendar_const D,0x445355
  cmp C,D
  ne 2f
  mov A,G
  addr(B,Lintl_usd_local)
  invoke(Llocale_alias)
  take(C,G)
  cmp B,0
  ne Lintl_money_end
  mov A,C
  jump 4f
2:
  // Currency codes start with the region. A locale uses the short symbol of
  // its own currency, except Hong Kong.
  ld(A,R,40)
  ld(C,A,LOCALE_REGION)
  untag C
  cmp C,0
  ne 2f
  invoke(Llocale_data)
  ld(C,A,LOCALE_REGION)
  untag C
2:
  take(A,G)
  cmp C,0
  eq 4f
  ld(C,C,0)
  low32 C
  ld(D,A,0)
  mask(D,65535)
  cmp C,D
  ne 4f
  imm(D,0x4b48)
  cmp C,D
  eq 4f
3:
  addr(B,Lintl_narrow_symbols)
  invoke(Llocale_alias)
  cmp B,0
  ne Lintl_money_end
4:
  addr(B,Lintl_symbols)
  invoke(Llocale_alias)
Lintl_money_end:
  leave

Lintl_number_locale:
  entry
  ld(G,R,40)
  ld(A,G,LOCALE_BASE)
  untag A
  addr(B,Lintl_regional)
  invoke(Lintl_member)
  cmp A,0
  ne 1f
  ld(A,G,LOCALE_LANG)
  untag A
1:
  mov G,A
  ld(A,R,8)
  cmp A,IntlNumber
  ne 1f
  invoke(Lintl_number_record)
  imm(A,0)
  st(A,R,496)
  ld(A,R,INTL_style)
  untag A
  byte(a,A,0)
  cmp A,99
  ne 2f
  invoke(Lintl_money)
  st(A,R,504)
  invoke(Lintl_currency_names)
  jump 1f
2:
  cmp A,117
  ne 1f
  mov A,G
  invoke(Lintl_unit_table)
  keep(G,G)
  invoke(Lintl_unit_join)
  take(G,A)
1:
  mov A,G
  addr(B,Lintl_nan_local)
  invoke(Llocale_alias)
  cmp B,0
  ne 1f
  addr(A,Lintl_NaN)
1:
  st(A,R,488)
  ld(A,R,INTL_notation)
  untag A
  byte(a,A,0)
  cmp A,99
  ne 4f
  mov A,G
  addr(B,Lintl_compact_local)
  invoke(Llocale_alias)
  cmp B,0
  ne 3f
  ld(B,R,INTL_compactDisplay)
  untag B
  byte(b,B,0)
  cmp B,108
  eq 1f
  addr(B,Lintl_short_local)
  addr(G,Lintl_short_en)
  jump 2f
1:
  addr(B,Lintl_long_local)
  addr(G,Lintl_long_en)
2:
  invoke(Llocale_alias)
  cmp B,0
  ne 3f
  mov A,G
3:
  st(A,R,472)
4:
  leave

// Select the highest exponent that fits the decimal magnitude in A.
Lintl_compact:
  ld(C,H,472)
1:
  byte(d,C,0)
  cmp D,0
  eq 3f
  plus(C,1)
  cmp A,D
  negv 2f
  jump 4f
2:
  byte(d,C,0)
  cmp D,32
  lo 1b
  plus(C,1)
  jump 2b
3:
  imm(C,0)
4:
  st(C,R,144)
  mov A,D
  ret

Lintl_number_local:
  entry
  keep(A,R)
  imm(C,IntlNumber)
  invoke(Lintl_reuse)
  mov R,A
  untag R
  take(A,B)
  imm(G,37)
  imm(C,IntlNumber)
  jump Lintl_call

// Keep decimal digits contiguous, with a movable decimal point for
// exponent notation, percentages and rounding. R points past scratch.
Lintl_number:
  imm(B,1)
  invoke(Lto_primitive)
  big_test A,B
  ne Lintl_numeric_value
  invoke(Lto_text)
  imm(B,0)
  byte(c,A,0)
  cmp C,45
  ne 2f
  imm(B,1)
  jump 2f
Lintl_numeric_value:
  imm(B,StrTag)
  cmp A,B
  lo Lintl_double
  untag A
  mov C,A
  imm(B,0)
  imm(E,0)
  byte(d,C,0)
  cmp D,45
  ne 3f
  plus(C,1)
  imm(B,1)
3:
  byte(d,C,0)
  minus(D,48)
  cmp D,9
  hi 4f
  plus(C,1)
  byte(d,C,0)
  cmp D,0
  eq 5f
  cmp D,46
  ne 3b
  cmp E,0
  ne 4f
  imm(E,1)
  plus(C,1)
  jump 3b
5:
  minus(C,A)
  cmp C,300
  lo 2f
4:
  // Zero, NaN and infinity follow the number. Other strings keep all digits.
  text_value A
  keep(A,A)
  invoke(Lto_number)
  take(C,B)
  mov B,A
  shrq(B,63)
  mov D,A
  shlq(D,1)
  cmp D,0
  eq Lintl_double
  imm(E,0xffe0000000000000)
  cmp D,E
  hs Lintl_double
  mov A,C
  untag C
5:
  byte(d,C,0)
  cmp D,46
  eq 6f
  mov E,D
  minus(E,48)
  plus(C,1)
  cmp E,9
  hi 5b
  minus(C,1)
  cmp D,48
  ne 6f
  byte(d,C,1)
  bits(D,32)
  cmp D,98
  eq 7f
  cmp D,111
  eq 7f
  cmp D,120
  eq 7f
6:
  mov A,C
  jump 2f
7:
  invoke(Lbigint_convert)
  invoke(Lto_text)
  imm(B,0)
  jump 2f
Lintl_double:
  invoke(Lto_number)
  mov B,A
  shlq(B,1)
  imm(C,0x7ff0)
  shlq(C,49)
  cmp B,C
  ls 1f
  imm(A,NaNValue)
1:
  mov B,A
  shrq(B,63)
  keep(B,R)
  invoke(Lformat_number)
  invoke(Lpool_string)
  take(B,R)
2:
  st(B,R,8)
  imm(C,0)
  st(C,R,56)
  st(C,R,128)
  st(C,R,136)
  st(C,R,144)
  st(C,R,152)
  st(C,R,168)
  mov G,A
  byte(c,G,0)
  cmp C,45
  ne 1f
  plus(G,1)
1:
  ld(H,R,64)
  ld(C,H,INTL_style)
  untag C
  byte(c,C,0)
  cmp C,99
  ne 1f
  ld(D,H,496)
  cmp D,0
  eq 1f
  imm(C,117)
1:
  // The name of a currency follows the number like a unit.
  st(C,R,0)
  byte(c,G,0)
  cmp C,73
  eq Lintl_special
  cmp C,78
  eq Lintl_special

  // Leave room for zeros on both sides of the digits.
  mov D,G
2:
  byte(c,D,0)
  plus(D,1)
  cmp C,0
  ne 2b
  minus(D,G)
  plus(D,1536+15)
  mask(D,-16)
  cmp D,0x200000
  hi Lthrow_limit
  minus(SP,D)
  check_stack
  mov F,SP
  plus(F,448)
  mov D,F
  imm(B,0)
  mov E,R
  minus(E,128)
1:
  byte(c,G,0)
  plus(G,1)
  cmp C,46
  ne 2f
  mov B,D
  jump 1b
2:
  mov A,C
  minus(A,48)
  cmp A,9
  hi 4f
  // A leading zero only moves the point.
  cmp D,F
  ne 3f
  cmp A,0
  ne 3f
  cmp B,0
  eq 1b
  minus(B,1)
  jump 1b
3:
  cmp D,E
  hs Lthrow_limit
  put(c,D,0)
  plus(D,1)
  jump 1b
4:
  cmp B,0
  ne 5f
  mov B,D
5:
  bits(C,32)
  cmp C,101
  ne 6f
  byte(e,G,0)
  mov C,E
  minus(C,48)
  cmp C,9
  ls 5f
  plus(G,1)
5:
  imm(A,0)
3:
  byte(c,G,0)
  plus(G,1)
  minus(C,48)
  cmp C,9
  hi 4f
  calendar_mul A,10
  plus(A,C)
  jump 3b
4:
  cmp E,45
  ne 5f
  minus(B,A)
  jump 6f
5:
  plus(B,A)
6:
  cmp D,F
  ne 1f
  imm(C,48)
  put(c,D,0)
  plus(D,1)
  mov B,D
1:
  ld(C,R,0)
  cmp C,112
  ne 1f
  plus(B,2)
1:
  st(B,R,24)
  st(D,R,120)
  // Rounding and padding read up to 32 zeros before the digits and the
  // point and 112 after them.
  imm(E,0x3030303030303030)
  mov A,F
  cmp A,B
  ls 1f
  mov A,B
1:
  minus(A,32)
  mov C,F
2:
  minus(C,8)
  st(E,C,0)
  cmp C,A
  hi 2b
  mov A,D
  cmp A,B
  hs 1f
  mov A,B
1:
  plus(A,112)
2:
  st(E,D,0)
  plus(D,8)
  cmp D,A
  lo 2b
2:
  byte(c,F,0)
  cmp C,48
  ne 2f
  mov F,B
  minus(F,1)
2:
  ld(C,H,INTL_notation)
  untag C
  byte(d,C,0)
  mov A,B
  minus(A,F)
  minus(A,1)
  cmp D,99
  ne 1f
  invoke(Lintl_compact)
  imm(G,0)
  jump Lintl_normalize
1:
  imm(G,1)
  cmp D,101
  ne 2f
  calendar_floor 3
  calendar_mul A,3
  imm(G,3)
  jump Lintl_normalize
2:
  byte(c,C,1)
  cmp C,99
  ne Lintl_digits_start
Lintl_normalize:
  st(A,R,128)
  st(G,R,136)
  minus(B,A)
  st(B,R,24)
Lintl_digits_start:
  ld(A,H,INTL_maximumSignificantDigits)
  imm(C,Tag)
  cmp A,C
  eq 3f
  invoke(Ldate_integer)
  plus(A,F)
  mov E,A
  ld(A,H,INTL_maximumFractionDigits)
  cmp A,C
  eq 2f
  invoke(Ldate_integer)
  plus(A,B)
  ld(C,H,INTL_roundingPriority)
  untag C
  byte(c,C,0)
  cmp C,109
  ne 1f
  cmp E,A
  lo 3f
  jump 2f
1:
  cmp E,A
  hs 3f
2:
  imm(A,1)
  st(A,R,168)
  ld(A,H,INTL_minimumSignificantDigits)
  invoke(Ldate_integer)
  plus(A,F)
  mov G,A
  jump 4f
3:
  ld(A,H,INTL_minimumFractionDigits)
  invoke(Ldate_integer)
  plus(A,B)
  mov G,A
  ld(A,H,INTL_maximumFractionDigits)
  invoke(Ldate_integer)
  plus(A,B)
  mov E,A
4:
  invoke(Lintl_round)
5:
  cmp A,E
  hs 6f
  cmp A,F
  hs 6f
  byte(c,A,0)
  cmp C,48
  ne 5f
  plus(A,1)
  jump 5b
5:
  mov F,A
  ld(C,H,472)
  cmp C,0
  eq 1f
  ld(A,R,128)
  plus(A,B)
  minus(A,F)
  minus(A,1)
  invoke(Lintl_compact)
  ld(D,R,128)
  st(A,R,128)
  minus(A,D)
  mov D,A
  jump 2f
1:
  ld(D,R,136)
  cmp D,0
  eq 5f
  mov A,B
  minus(A,F)
  cmp A,D
  ls 5f
  ld(A,R,128)
  plus(A,D)
  st(A,R,128)
2:
  minus(B,D)
  st(B,R,24)
  ld(A,R,168)
  cmp A,0
  ne 5f
  minus(G,D)
5:
  ld(A,R,168)
  cmp A,0
  eq 6f
  minus(G,1)
6:
  cmp E,B
  hs 7f
  imm(C,48)
6:
  put(c,E,0)
  plus(E,1)
  cmp E,B
  lo 6b
7:
  cmp E,G
  ls 8f
  cmp E,B
  ls 8f
  byte(c,E,-1)
  cmp C,48
  ne 8f
  minus(E,1)
  jump 7b
8:
  ld(A,H,INTL_trailingZeroDisplay)
  untag A
  byte(a,A,0)
  cmp A,115
  ne 1f
  mov A,B
2:
  cmp A,E
  hs 3f
  byte(c,A,0)
  cmp C,48
  ne 1f
  plus(A,1)
  jump 2b
3:
  mov E,B
1:
  st(E,R,32)
  mov C,B
  minus(C,1)
8:
  cmp F,C
  hs 8f
  byte(a,F,0)
  cmp A,48
  ne 8f
  plus(F,1)
  jump 8b
8:
  ld(A,H,INTL_minimumIntegerDigits)
  invoke(Ldate_integer)
  minus(B,A)
  cmp B,F
  hs 9f
  mov F,B
9:
  st(F,R,16)
  ld(C,R,104)
  cmp C,IntlPlural
  eq Lintl_plural_operands
  jump Lintl_pattern
Lintl_special:
  ld(D,R,104)
  cmp D,IntlPlural
  eq Lintl_plural_other
  st(C,R,56)

// Fall through to Lintl_pattern.
#include "intl_number_pattern.inc"
#include "intl_number_round.inc"

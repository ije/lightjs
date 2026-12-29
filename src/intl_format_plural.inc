// Cardinal and ordinal categories by language.
#include "intl_plural_data.inc"

Lintl_plural_defaults:
  addr(A,Lintl_decimal)
  imm(B,StrTag)
  bits(A,B)
  st(A,R,INTL_style)
  invoke(Lintl_number_locale)
  invoke(Lintl_plural_rule)
  // Both types of numbers share the categories of ranges.
  byte(c,A,2)
  minus(C,1)
  calendar_mul C,PLURAL_RANGE_BYTES
  addr(B,Lintl_plural_ranges)
  plus(C,B)
  st(C,R,480)
  ld(B,R,INTL_type)
  untag B
  byte(b,B,0)
  cmp B,111
  ne 2f
  plus(A,1)
2:
  byte(a,A,0)
  minus(A,1)
  shlq(A,3)
  addr(B,Lintl_plural_rules)
  plus(A,B)
  st(A,R,464)
  imm(A,0)
  imm(B,3)
  imm(E,Tag)
  jump Lintl_notation_defaults

// Find the plural rules of the formatter's language.
// In: R = formatter
// Out: A = numbers of the cardinal and ordinal rule and of the row for ranges
// Clobbers: B, C, D, E, F, H
// Preserves: G, T, P, K, J, S, R
Lintl_plural_rule:
  entry
  mov A,R
  addr(B,Lintl_plural_languages)
  invoke(Lintl_local_entry)
  jnz(B,1f)
  addr(A,Lintl_plural_default)
1:
  leave

Lintl_plural_values:
  entry
  ld(G,R,464)
  byte(g,G,0)
  shlq(G,5)
  addr(A,Lintl_category_names)
  plus(G,A)
  jump Llocale_array

// In: A = BigInt, decimal string or other range operand
// Out: A = the nearest number
Lintl_plural_operand:
  entry
  imm(B,1)
  invoke(Lto_primitive)
  big_test A,B
  ne 1f
  invoke(Lto_text)
  imm(B,StrTag)
  bits(A,B)
1:
  invoke(Lto_number)
  leave

Lintl_plural:
  ld(C,R,72)
  cmp C,35
  ne Lintl_number
  imm(C,Tag)
  cmp A,C
  eq Lthrow_range_missing
  ld(B,R,112)
  cmp B,C
  eq Lthrow_range_missing
  invoke(Lintl_plural_operand)
  st(A,R,0)
  ld(A,R,112)
  invoke(Lintl_plural_operand)
  st(A,R,112)
  ld(B,R,0)
  shlq(B,1)
  imm(C,0xffe0000000000000)
  cmp B,C
  hi Lthrow_range_number
  shlq(A,1)
  cmp A,C
  hi Lthrow_range_number
  ld(A,R,112)
  ld(B,R,0)
  cmp A,B
  ne 2f
  invoke(Lintl_plural_select)
  jump Lintl_result
2:
  invoke(Lintl_plural_select)
  invoke(Lintl_plural_row)
  st(A,R,112)
  ld(A,R,0)
  invoke(Lintl_plural_select)
  invoke(Lintl_plural_row)
  calendar_mul A,6
  ld(C,R,112)
  plus(A,C)
  ld(B,R,64)
  ld(B,B,480)
  plus(A,B)
  byte(h,A,0)
  jump Lintl_plural_result

// The first two bytes tell the names apart.
// In: A = name of a category
// Out: A = its row in Lintl_plural_names
// Clobbers: B, C, D, E
Lintl_plural_row:
  entry
  untag A
  byte(c,A,0)
  byte(d,A,1)
  imm(A,0)
  addr(B,Lintl_plural_names)
1:
  byte(e,B,0)
  cmp E,C
  ne 2f
  byte(e,B,1)
  cmp E,D
  eq 3f
2:
  plus(B,8)
  plus(A,1)
  jump 1b
3:
  leave

// In: A = number, R = frame of a call. Out: A = name of the category, a copy
Lintl_plural_select:
  entry
  ld(R,R,64)
  imm(G,34)
  imm(C,IntlPlural)
  jump Lintl_call

// Read the digits from A up to D as an operand in B, and without trailing
// zeros in C. Digits from E on are zero. Clobbers A, F, G.
Lintl_plural_digits:
  imm(B,0)
  imm(C,0)
1:
  cmp A,D
  hs 5f
  mov F,B
  shlq(F,2)
  plus(B,F)
  shlq(B,1)
  imm(F,0)
  cmp A,E
  hs 2f
  byte(f,A,0)
  minus(F,48)
  plus(B,F)
2:
  plus(A,1)
  calendar_const G,2000000
3:
  cmp B,G
  lo 4f
  shrq(G,1)
  minus(B,G)
  shlq(G,1)
  jump 3b
4:
  cmp F,0
  eq 1b
  mov C,B
  jump 1b
5:
  ret

// Select the plural category of a rounded number.
// In: A = first digit, D = decimal point, E = end of the digits,
//     C = exponent of a compact or scientific notation, B = plural rule
// Out: H = PLURAL_* category
// Clobbers: A, B, C, D, E, F, G, T
// Preserves: P, K, J, S, R
Lintl_plural_category:
  entry
  minus(SP,48)
  keep(B,B)
  st(C,SP,PLURAL_c*8+16)
  plus(D,C)
  invoke(Lintl_plural_digits)
  st(B,SP,PLURAL_i*8+16)
  mov A,D
  mov D,E
  minus(E,A)
  cmp D,A
  hs 1f
  imm(E,0)
1:
  st(E,SP,PLURAL_v*8+16)
  mov E,D
  invoke(Lintl_plural_digits)
  take(G,F)
  st(B,SP,PLURAL_f*8)
  st(C,SP,PLURAL_t*8)
  ld(B,SP,PLURAL_i*8)
  cmp C,0
  eq 1f
  imm(B,-1)
1:
  st(B,SP,PLURAL_n*8)
  // Walk the cases. E is set while all tests of the case in H hold.
  plus(G,1)
  imm(E,0)
1:
  byte(a,G,0)
  plus(G,1)
  cmp A,PLURAL_CASE
  lo 2f
  cmp E,0
  ne 5f
  mov H,A
  minus(H,PLURAL_END-PLURAL_OTHER)
  cmp A,PLURAL_END
  eq 5f
  imm(E,1)
  mov H,A
  minus(H,PLURAL_CASE)
  jump 1b
2:
  plus(G,4)
  cmp E,0
  eq 1b
  mov F,A
  mask(A,7)
  shlq(A,3)
  mov B,SP
  plus(B,A)
  ld(A,B,0)
  mov C,A
  cmp A,0
  negv 3f
  mov B,F
  shrq(B,3)
  mask(B,7)
  shlq(B,2)
  addr(C,Lintl_plural_mods)
  plus(B,C)
  ld32(d,B,0)
  calendar_floor_div
3:
  ld16(a,G,-4)
  ld16(b,G,-2)
  mov D,F
  mask(D,63)
  cmp D,PLURAL_THOUSANDS*8
  lo 4f
  calendar_mul A,1000
  calendar_mul B,1000
4:
  minus(B,A)
  minus(C,A)
  imm(A,1)
  cmp C,B
  ls 4f
  imm(A,0)
4:
  shrq(F,6)
  cmp A,F
  ne 1b
  imm(E,0)
  jump 1b
5:
  plus(SP,48)
  leave

Lintl_plural_operands:
  ld(A,R,16)
  ld(D,R,24)
  ld(E,R,32)
  ld(C,R,128)
  ld(B,R,64)
  ld(B,B,464)
  invoke(Lintl_plural_category)
  jump Lintl_plural_result
Lintl_plural_other:
  imm(H,PLURAL_OTHER)
Lintl_plural_result:
  shlq(H,3)
  addr(A,Lintl_plural_names)
  plus(A,H)
  text_value A
  jump Lintl_result

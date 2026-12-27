// Intl.DisplayNames. intl_display_data.inc has the names.

Lintl_display:
  imm(C,Template)
  invoke(Lunary)
  ld(B,R,INTL_type)
  untag B
  byte(c,B,0)
  cmp C,108
  eq Ldisplay_names_language
  cmp C,100
  eq Ldisplay_names_field
  cmp C,99
  ne 1f
  byte(c,B,1)
  cmp C,117
  eq Ldisplay_names_currency
  invoke(Llocale_lower)
  keep(P,K)
  mov P,A
  invoke(Llocale_type)
  byte(b,P,0)
  take(P,K)
  cmp B,0
  ne Lthrow_display_code
  cmp A,0
  eq Lthrow_display_code
  addr(B,Llocale_types)
  invoke(Llocale_alias)
  imm(G,12)
  jump Ldisplay_names_lookup
1:
  keep(C,R)
  invoke(Llocale_lower)
  take(G,R)
  invoke(Llocale_class)
  byte(e,D,0)
  cmp E,0
  ne Lthrow_display_code
  cmp G,114
  ne 1f
  invoke(Llocale_region)
  imm(G,4)
  jump Ldisplay_names_lookup
1:
  invoke(Llocale_script)
  imm(G,8)
  jump Ldisplay_names_lookup
Ldisplay_names_language:
  imm(B,Tag)
  invoke(Llocale_new)
  untag A
  ld(B,A,LOCALE_EXT_LIST)
  cmp B,0
  ne Lthrow_display_code
  ld(B,A,LOCALE_PRIVATE)
  cmp B,0
  ne Lthrow_display_code
  keep(P,K)
  mov K,A
  // A dialect can have a name of its own.
  ld(C,R,INTL_languageDisplay)
  untag C
  byte(c,C,0)
  cmp C,100
  ne 1f
  ld(A,K,LOCALE_BASE)
  untag A
  imm(G,0)
  invoke(Ldisplay_names_find)
  cmp B,0
  eq 1f
  take(P,K)
  jump Lreturn_string
1:
  ld(A,K,LOCALE_LANG)
  untag A
  imm(G,0)
  invoke(Ldisplay_names_name)
  mov P,A
  ld(A,R,40)
  ld(A,A,LOCALE_LANG)
  untag A
  ld(A,A,0)
  mask(A,65535)
  addr(G,Ldisplay_names_marks)
1:
  ld(B,G,0)
  cmp B,0
  eq 2f
  cmp A,B
  eq 2f
  plus(G,32)
  jump 1b
2:
  plus(G,8)
  imm(H,LOCALE_SCRIPT)
  // Stack: offset of the part, next mark, marks of the display language, name.
  minus(SP,32)
  st(G,SP,16)
Ldisplay_names_part:
  st(H,SP,0)
  st(G,SP,8)
  imm(B,Tag)
  cmp P,B
  eq 4f
  mov A,K
  plus(A,H)
  ld(A,A,0)
  cmp A,B
  eq 3f
  untag A
  imm(G,8)
  cmp H,LOCALE_REGION
  lo 2f
  imm(G,4)
  eq 2f
  imm(B,StrTag)
  bits(A,B)
  jump 1f
2:
  invoke(Ldisplay_names_name)
  imm(B,Tag)
  cmp A,B
  ne 1f
  mov P,A
  jump 4f
1:
  st(A,SP,24)
  mov B,P
  ld(A,SP,8)
  imm(C,StrTag)
  bits(A,C)
  imm(C,43)
  invoke(Lbinary)
  mov B,A
  ld(A,SP,24)
  imm(C,43)
  invoke(Lbinary)
  mov P,A
  ld(G,SP,16)
  plus(G,8)
  st(G,SP,8)
3:
  ld(H,SP,0)
  ld(G,SP,8)
  plus(H,8)
  cmp H,LOCALE_VARIANTS
  ls Ldisplay_names_part
  ld(A,SP,16)
  cmp G,A
  eq 4f
  plus(A,16)
  imm(C,StrTag)
  bits(A,C)
  mov B,P
  imm(C,43)
  invoke(Lbinary)
  mov P,A
4:
  mov A,P
  plus(SP,32)
  take(P,K)
  leave
// Marks before the first part, between parts and at the end.
.macro name_marks key,open,next,close
  .quad \key
  .asciz "\open"
  .p2align 3
  .asciz "\next"
  .p2align 3
  .asciz "\close"
  .p2align 3
.endm
.p2align 3
Ldisplay_names_marks:
  name_marks 0x616a," (","、",")"
  name_marks 0x687a,"（","，","）"
  name_marks 0x6f6b,"(",", ",")"
  name_marks 0," (",", ",")"
Ldisplay_names_field:
  untag A
  imm(G,16)
  invoke(Ldisplay_names_find)
  cmp B,0
  ne Lreturn_string
  jump Lthrow_display_code
Ldisplay_names_currency:
  untag A
  invoke(Ldisplay_names_currency_code)
  untag A
  keep(P,K)
  mov P,A
  // supportedValuesOf does not have XXX, so it needs the fallback too.
  ld32(b,P,0)
  calendar_const C,0x585858
  cmp B,C
  eq 1f
  invoke(Lcurrency_line)
  jz(A,1f)
  invoke(Lcurrency_display)
  take(P,K)
  jump Lreturn_string
1:
  mov A,P
  take(P,K)
  invoke(Ldisplay_names_fallback)
  leave
Ldisplay_names_lookup:
  invoke(Ldisplay_names_name)
  leave

// In: A code, G table (0 language, 4 region, 8 script, 12 calendar, 16 field),
// R formatter.
// Out: A name. A code without a name returns itself or undefined.
Ldisplay_names_name:
  entry
  invoke(Ldisplay_names_find)
  cmp B,0
  ne Lreturn_string
  jump 1f
Ldisplay_names_fallback:
  entry
1:
  ld(B,R,INTL_fallback)
  untag B
  byte(b,B,0)
  cmp B,110
  eq Lreturn_undefined
  jump Lreturn_string

// In: as above. Out: A name, B zero if the table has none. Then A is the code.
Ldisplay_names_find:
  entry
  mov H,A
  ld(A,R,40)
  ld(A,A,LOCALE_LANG)
  untag A
  intl_table(B,TABLE_DISPLAY_LANGUAGES)
  invoke(Llocale_alias)
  intl_table(D,TABLE_DISPLAY_TABLES)
  cmp B,0
  eq 1f
  byte(a,A,0)
  minus(A,1)
  calendar_mul A,20
  plus(G,A)
1:
  plus(G,D)
  ld(B,G,0)
  low32 B
  plus(B,D)
  mov A,H
  invoke(Llocale_alias)
  leave
Ldisplay_names_currency_code:
  entry
  jump Lintl_option_currency

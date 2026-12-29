// Locale constructor options.

Llocale_options:
  ld(B,R,LOCALE_OPTIONS)
  imm(A,Tag)
  cmp B,A
  eq Llocale_finish
  plus(A,1)
  cmp B,A
  eq Lthrow_to_object
  invoke(Llocale_base_alias)
  imm(K,0)
Llocale_option_next:
  ld(B,R,LOCALE_OPTIONS)
  mov A,K
  plus(A,6)
  shlq(A,5)
  addr(C,Lintl_ops+8)
  plus(A,C)
  text_value A
  imm(C,At)
  keep(P,K)
  ld(P,SP,16)
  ld(K,SP,24)
  invoke(Lbinary)
  take(P,K)
  imm(B,Tag)
  cmp A,B
  eq Llocale_next
  cmp K,9
  ne 1f
  invoke(Lis_truthy)
  addr(D,Llocale_false)
  cmp A,0
  eq Llocale_set_option
  imm(D,0)
  jump Llocale_set_option
1:
  imm(C,Template)
  keep(P,K)
  ld(P,SP,16)
  ld(K,SP,24)
  invoke(Lunary)
  take(P,K)
  cmp K,7
  lo 1f
  cmp K,8
  hi 1f
  untag A
  addr(B,Llocale_hours)
  cmp K,7
  eq 2f
  addr(B,Llocale_case)
2:
  invoke(Lintl_member)
  cmp A,0
  eq Lthrow_locale
  mov D,A
  jump Llocale_set_option
1:
  invoke(Llocale_lower)
  mov P,A
  invoke(Llocale_class)
  cmp K,3
  hs 2f
  byte(e,D,0)
  cmp E,0
  ne Lthrow_locale
  cmp K,0
  ne 1f
  invoke(Llocale_language)
  st(A,R,LOCALE_LANG)
  jump Llocale_next
1:
  cmp K,1
  ne 1f
  invoke(Llocale_script)
  st(A,R,LOCALE_SCRIPT)
  jump Llocale_next
1:
  invoke(Llocale_region)
  st(A,R,LOCALE_REGION)
  jump Llocale_next
2:
  cmp K,3
  ne 3f
  imm(A,0)
  st(A,R,LOCALE_VARIANT_LIST)
  invoke(Llocale_variants)
  byte(a,P,0)
  cmp A,0
  ne Lthrow_locale
  jump Llocale_next
3:
  cmp K,6
  ne 4f
  cmp B,1
  ne 4f
  byte(c,D,0)
  cmp C,0
  ne Lthrow_locale
  byte(c,P,0)
  minus(C,48)
  cmp C,7
  hi Lthrow_locale
  shlq(C,2)
  addr(D,Llocale_days)
  plus(D,C)
  jump Llocale_set_option
4:
  invoke(Llocale_type)
  cmp A,0
  eq Lthrow_locale
  byte(b,P,0)
  cmp B,0
  ne Lthrow_locale
  mov D,A
Llocale_set_option:
  mov C,K
  minus(C,4)
  calendar_mul C,3
  addr(A,Llocale_keywords)
  plus(A,C)
  imm(B,2)
  invoke(Llocale_key)
Llocale_next:
  plus(K,1)
  cmp K,11
  lo Llocale_option_next
  jump Llocale_finish

Llocale_inherited: .asciz "Zinh"
.p2align 2
Llocale_base_alias:
  entry
  ld(A,R,LOCALE_LANG)
  addr(B,Lintl_language_alias)
  invoke(Llocale_find)
  cmp B,0
  eq 2f
  text_value A
  invoke(Llocale_lower)
  st(A,R,LOCALE_LANG)
  invoke(Llocale_class)
  byte(c,D,0)
  cmp C,0
  eq 2f
  mov A,D
  invoke(Llocale_class)
  cmp B,4
  ne 1f
  ld(E,R,LOCALE_SCRIPT)
  cmp E,0
  ne 2f
  invoke(Llocale_script)
  st(A,R,LOCALE_SCRIPT)
  jump 2f
1:
  ld(E,R,LOCALE_REGION)
  cmp E,0
  ne 2f
  invoke(Llocale_region)
  st(A,R,LOCALE_REGION)
2:
  // The only alias of a script.
  ld(A,R,LOCALE_SCRIPT)
  jz(A,1f)
  ld32(c,A,0)
  calendar_const D,0x69616151  // "Qaai"
  cmp C,D
  ne 1f
  addr(A,Llocale_inherited)
  st(A,R,LOCALE_SCRIPT)
1:
  ld(A,R,LOCALE_REGION)
  cmp A,0
  eq 3f
  ld(B,R,LOCALE_LANG)
  byte(c,B,0)
  cmp C,115
  ne 1f
  mov C,A
  mov A,B
  mov B,C
  invoke(Llocale_join)
  addr(B,Lintl_sign)
  invoke(Llocale_alias)
  cmp B,0
  eq 1f
  st(A,R,LOCALE_LANG)
  imm(A,0)
  st(A,R,LOCALE_REGION)
  jump 3f
1:
  ld(A,R,LOCALE_REGION)
  addr(B,Lintl_region_alias)
  invoke(Llocale_find)
  cmp B,0
  eq 3f
  ld(C,R,LOCALE_REGION)
  st(A,R,LOCALE_REGION)
  mov A,C
  addr(B,Llocale_choices)
  invoke(Llocale_alias)
  cmp B,0
  eq 3f
  keep(A,R)
  ld(A,R,LOCALE_LANG)
  ld(B,R,LOCALE_SCRIPT)
  invoke(Llocale_join)
  text_value A
  imm(B,Tag)
  invoke(Llocale_new)
  untag A
  invoke(Llocale_data)
  ld(A,A,LOCALE_REGION)
  untag A
  take(B,R)
  cmp A,0
  eq 3f
1:
  byte(c,B,0)
  cmp C,0
  eq 3f
  byte(d,A,0)
  cmp C,D
  ne 2f
  byte(c,B,1)
  byte(d,A,1)
  cmp C,D
  eq 4f
2:
  plus(B,2)
  jump 1b
4:
  st(A,R,LOCALE_REGION)
3:
  mov G,R
  plus(G,LOCALE_VARIANT_LIST)
  imm(A,0)
  keep(A,A)
1:
  ld(H,G,0)
  cmp H,0
  eq 4f
  ld(A,R,LOCALE_LANG)
  ld(B,H,8)
  invoke(Llocale_join)
  addr(B,Llocale_aliases)
  invoke(Llocale_alias)
  cmp B,0
  eq 2f
  st(A,R,LOCALE_LANG)
3:
  ld(A,H,0)
  st(A,G,0)
  jump 1b
2:
  ld(A,H,8)
  addr(B,Llocale_variant_actions)
  invoke(Llocale_alias)
  cmp B,0
  eq 7f
  byte(c,A,0)
  cmp C,0
  eq 3b
  cmp C,65
  ne 5f
  ld(C,R,LOCALE_REGION)
  cmp C,0
  ne 3b
  st(A,R,LOCALE_REGION)
  jump 3b
5:
  cmp C,97
  ne 6f
  st(A,SP,8)
  jump 3b
6:
  cmp C,107
  ne 6f
  st(G,SP,0)
  jump 7f
6:
  st(A,H,8)
7:
  mov G,H
  jump 1b
4:
  // The preferred romanization variant supersedes the older pair.
  take(B,A)
  cmp A,0
  eq 2f
  cmp B,0
  eq 1f
  ld(C,B,0)
  ld(C,C,0)
  st(C,B,0)
1:
  mov C,R
  plus(C,LOCALE_VARIANT_LIST)
  imm(B,0)
  imm(D,0)
  invoke(Llocale_insert)
2:
  leave

Llocale_finish:
  invoke(Llocale_base_alias)
  ld(B,R,LOCALE_VARIANT_LIST)
  imm(A,0)
  invoke(Llocale_flatten)
  st(A,R,LOCALE_VARIANTS)
  ld(A,R,LOCALE_LANG)
  ld(B,R,LOCALE_SCRIPT)
  invoke(Llocale_join)
  ld(B,R,LOCALE_REGION)
  invoke(Llocale_join)
  ld(B,R,LOCALE_VARIANTS)
  invoke(Llocale_join)
  st(A,R,LOCALE_BASE)
  ld(B,R,LOCALE_ATTR_LIST)
  imm(A,0)
  invoke(Llocale_flatten)
  ld(B,R,LOCALE_KEY_LIST)
  invoke(Llocale_flatten)
  cmp A,0
  eq 2f
  mov D,A
  addr(A,Llocale_unicode)
  mov C,R
  plus(C,LOCALE_EXT_LIST)
  imm(B,2)
  invoke(Llocale_insert)
2:
  ld(A,R,LOCALE_BASE)
  ld(B,R,LOCALE_EXT_LIST)
  invoke(Llocale_flatten)
  ld(B,R,LOCALE_PRIVATE)
  invoke(Llocale_join)
  st(A,R,LOCALE_TAG)
  tagged A,2
  st(A,R,LOCALE_NUMERIC)
  ld(P,R,LOCALE_KEY_LIST)
Llocale_keyword_slots:
  cmp P,0
  eq Llocale_box_strings
  addr(G,Llocale_keywords)
  ld(F,P,8)
  imm(H,0)
1:
  byte(a,F,0)
  byte(b,G,0)
  cmp A,B
  ne 2f
  byte(a,F,1)
  byte(b,G,1)
  cmp A,B
  eq 3f
2:
  plus(G,3)
  plus(H,1)
  cmp H,9
  lo 1b
  jump Llocale_keyword_next
3:
  ld(D,P,16)
  cmp H,5
  ne 4f
  cmp D,0
  ne Llocale_keyword_next
  tagged A,3
  st(A,R,LOCALE_NUMERIC)
  jump Llocale_keyword_next
4:
  cmp H,7
  lo 5f
  ne 4f
  st(D,R,LOCALE_OVERRIDE)
  jump Llocale_keyword_next
4:
  st(D,R,LOCALE_SUBDIVISION)
  jump Llocale_keyword_next
5:
  cmp D,0
  ne 6f
  addr(D,Lempty)
6:
  shlq(H,3)
  plus(H,R)
  st(D,H,LOCALE_CAL)
Llocale_keyword_next:
  ld(P,P,0)
  jump Llocale_keyword_slots
Llocale_box_strings:
  imm(E,32)
1:
  cmp E,LOCALE_NUMERIC
  eq 3f
  mov D,R
  plus(D,E)
  ld(A,D,0)
  untag A
  cmp A,0
  ne 2f
  imm(A,Tag)
  jump 4f
2:
  // Subtags and aliases are parts of longer texts without counts.
  text_value A
4:
  st(A,D,0)
3:
  plus(E,8)
  cmp E,136
  lo 1b
  tag_object A,R
  take(P,K)
  leave

// Slots 32..128 mirror the Locale accessors in Lintl_ops. While parsing,
// they hold raw strings. Sorted lists keep variants and extensions unique.
#define LOCALE_TAG 32
#define LOCALE_BASE 40
#define LOCALE_LANG 48
#define LOCALE_SCRIPT 56
#define LOCALE_REGION 64
#define LOCALE_VARIANTS 72
#define LOCALE_CAL 80
#define LOCALE_NUMERIC 120
#define LOCALE_VARIANT_LIST 136
#define LOCALE_KEY_LIST 144
#define LOCALE_ATTR_LIST 152
#define LOCALE_EXT_LIST 160
#define LOCALE_PRIVATE 168
#define LOCALE_OPTIONS 176
#define LOCALE_OVERRIDE 192
#define LOCALE_SUBDIVISION 200

Llocale_unicode: .asciz "u"
Llocale_keywords: .asciz "ca","co","fw","hc","kf","kn","nu","rg","sd"
Llocale_false: .asciz "false"
Llocale_days: .asciz "sun","mon","tue","wed","thu","fri","sat","sun"
Llocale_hours: .asciz "h11","h12","h23","h24",""
Llocale_case: .asciz "upper","lower","false",""
Llocale_aliases:
  .asciz "cel-gaulish","xtg"
  .asciz "art-lojban","jbo","zh-guoyu","zh","zh-hakka","hak","zh-xiang","hsn"
  .asciz "hy-arevela","hy","hy-arevmda","hyw","no-bokmal","nb","no-nynorsk","nn","aa-saaho","ssy",""
Llocale_variant_actions:
  .asciz "arevela","","arevmda","","bokmal","","hakka","","lojban","","nynorsk","","saaho","","xiang",""
  .asciz "polytoni","polyton","aaland","AX","hepburn","keep","heploc","alalc97",""
Llocale_choices:
  .asciz "SU","RUAMAZBYEEGEKZKGLVLTMDTJTMUAUZ","810","RUAMAZBYEEGEKZKGLVLTMDTJTMUAUZ"
  .asciz "CS","RSME","YU","RSME","891","RSME","890","RSMESIHRMKBA"
  .asciz "AN","CWBQSX","530","CWBQSX","532","CWBQSX","NT","SAIQ","536","SAIQ"
  .asciz "200","CZSK","PC","FMMHPWMP","582","FMMHPWMP",""
Llocale_transforms:
  .asciz "names","prprname",""
Llocale_types:
  .asciz "islamicc","islamic-civil","ethioaa","ethioaa","ethiopic-amete-alem","ethioaa"
  .asciz "primary","level1","tertiary","level3","imperial","uksystem",""
.p2align 2

// Look up a string in a large table. It starts with the offsets of 32 lists,
// one for each value of the low five bits of the first character.
// In: A string, B table. Out: as Llocale_alias. Clobbers: C-E.
Llocale_find:
  byte(c,A,0)
  mask(C,31)
  shlq(C,1)
  plus(C,B)
  ld16(c,C,0)
  plus(B,C)
// A points to a string. B points to zero-terminated key/value pairs.
Llocale_alias:
  byte(c,B,0)
  cmp C,0
  eq 4f
  mov D,A
1:
  byte(c,B,0)
  byte(e,D,0)
  cmp C,E
  ne 2f
  plus(B,1)
  plus(D,1)
  cmp C,0
  ne 1b
  mov A,B
  mov B,D
  ret
2:
  byte(c,B,0)
  plus(B,1)
  cmp C,0
  ne 2b
3:
  byte(c,B,0)
  plus(B,1)
  cmp C,0
  ne 3b
  jump Llocale_alias
4:
  imm(B,0)
  ret

// Normalize case and split ASCII subtags in a private copy.
Llocale_lower:
  untag A
  ld(B,S,HEAP)
  mov D,B
  mov H,S
  plus(H,SCRIPT_SIZE)
  minus(H,2)
  imm(F,0)
1:
  cmp D,H
  hi Lthrow_limit
  byte(c,A,0)
  plus(A,1)
  cmp C,45
  eq 3f
  cmp C,0
  eq 4f
  mov E,C
  minus(E,48)
  cmp E,9
  ls 2f
  bits(C,32)
  mov E,C
  minus(E,97)
  cmp E,25
  hi Lthrow_range_error
2:
  plus(F,1)
  cmp F,8
  hi Lthrow_range_error
  put(c,D,0)
  plus(D,1)
  jump 1b
3:
  cmp F,0
  eq Lthrow_range_error
  imm(F,0)
  put(f,D,0)
  plus(D,1)
  jump 1b
4:
  cmp F,0
  eq Lthrow_range_error
  put(c,D,0)
  put(c,D,1)
  plus(D,2)
  st(D,S,HEAP)
  mov A,B
  jump Lpool_string

// Return length, character classes (letters=1, digits=2) and next subtag.
Llocale_class:
  mov D,A
  imm(C,0)
1:
  byte(b,D,0)
  cmp B,0
  eq 3f
  plus(D,1)
  cmp B,97
  lo 2f
  bits(C,1)
  jump 1b
2:
  bits(C,2)
  jump 1b
3:
  mov B,D
  minus(B,A)
  plus(D,1)
  ret

Llocale_join:
  cmp B,0
  eq 4f
  cmp A,0
  ne 1f
  mov A,B
  ret
1:
  ld(C,S,HEAP)
  mov D,C
  mov F,S
  plus(F,SCRIPT_SIZE)
2:
  cmp D,F
  hs Lthrow_limit
  byte(e,A,0)
  put(e,D,0)
  plus(A,1)
  plus(D,1)
  cmp E,0
  ne 2b
  cmp B,0
  eq 3f
  imm(E,45)
  put(e,D,-1)
  mov A,B
  imm(B,0)
  jump 2b
3:
  st(D,S,HEAP)
  mov A,C
  jump Lpool_string
4:
  ret

// Insert A -> D into the list at C. B is 0 to keep the first value,
// 1 to reject duplicates or 2 to overwrite an existing option.
Llocale_insert:
  ld(E,C,0)
  cmp E,0
  eq 4f
  ld(F,E,8)
  mov G,A
1:
  byte(h,G,0)
  byte(e,F,0)
  cmp H,E
  lo 4f
  hi 3f
  plus(F,1)
  plus(G,1)
  cmp H,0
  ne 1b
  cmp B,1
  eq Lthrow_range_error
  lo 2f
  ld(E,C,0)
  st(D,E,16)
2:
  ret
3:
  ld(C,C,0)
  jump Llocale_insert
4:
  record_cell E,24
  ld(F,C,0)
  st(F,E,0)
  st(A,E,8)
  st(D,E,16)
  st(E,C,0)
  ret

Llocale_flatten:
  entry
  mov R,B
1:
  cmp R,0
  eq 2f
  ld(B,R,8)
  invoke(Llocale_join)
  ld(B,R,16)
  invoke(Llocale_join)
  ld(R,R,0)
  jump 1b
2:
  leave

Llocale_text:
  mov C,A
  shrq(C,48)
  imm(D,0xfffa)
  cmp C,D
  lo Lthrow_type_error
  eq Lflatten
  plus(D,3)
  cmp C,D
  ne 1f
  mov B,A
  untag B
  ld(D,B,8)
  cmp D,IntlLocale
  ne 1f
  ld(A,B,LOCALE_TAG)
  ret
1:
  imm(C,Template)
  jump Lunary
2:
  ret

Llocale_new:
  entry
  keep(P,K)
  keep(B,B)
  invoke(Llocale_text)
  keep(A,R)
  imm(C,IntlLocale)
  invoke(Lintl_alloc)
  mov R,C
  take(A,D)
  take(B,D)
  st(B,R,LOCALE_OPTIONS)
  invoke(Llocale_lower)
  invoke(Llocale_class)
  invoke(Llocale_language)
  st(A,R,LOCALE_LANG)
  mov P,D
  mov A,P
  invoke(Llocale_class)
  cmp B,4
  ne 1f
  cmp C,1
  ne 1f
  invoke(Llocale_script)
  st(A,R,LOCALE_SCRIPT)
  mov P,D
  mov A,P
  invoke(Llocale_class)
1:
  cmp B,2
  ne 2f
  cmp C,1
  ne 3f
  jump 4f
2:
  cmp B,3
  ne 3f
  cmp C,2
  ne 3f
4:
  invoke(Llocale_region)
  st(A,R,LOCALE_REGION)
  mov P,D
3:
  invoke(Llocale_variants)
  jump Llocale_extensions

Llocale_language:
  cmp C,1
  ne Lthrow_range_error
  cmp B,2
  lo Lthrow_range_error
  cmp B,4
  eq Lthrow_range_error
  ret
Llocale_script:
  cmp C,1
  ne Lthrow_range_error
  cmp B,4
  ne Lthrow_range_error
  byte(e,A,0)
  minus(E,32)
  put(e,A,0)
  ret
Llocale_region:
  cmp C,2
  ne 1f
  cmp B,3
  ne Lthrow_range_error
  ret
1:
  cmp C,1
  ne Lthrow_range_error
  cmp B,2
  ne Lthrow_range_error
  byte(e,A,0)
  minus(E,32)
  put(e,A,0)
  byte(e,A,1)
  minus(E,32)
  put(e,A,1)
  ret

Llocale_variants:
  entry
1:
  mov A,P
  invoke(Llocale_class)
  cmp B,1
  ls 3f
  cmp B,4
  lo Lthrow_range_error
  hi 2f
  byte(e,A,0)
  cmp E,57
  hi Lthrow_range_error
2:
  mov P,D
  mov C,R
  plus(C,LOCALE_VARIANT_LIST)
  imm(B,1)
  imm(D,0)
  invoke(Llocale_insert)
  jump 1b
3:
  leave

#include "intl_locale_extensions.inc"
#include "intl_locale_options.inc"

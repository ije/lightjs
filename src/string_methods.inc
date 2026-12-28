#ifdef __aarch64__
#define write16(a,b) strh w##a,[b]
#else
#define write16(a,b) mov word ptr [b],h##a
#define ha ax
#define he r8w
#endif

#define STRING_METHOD_charAt 0
#define STRING_METHOD_charCodeAt 1
// Linvoke_builtin_one knows this number.
#define STRING_METHOD_codePointAt 2
#define STRING_METHOD_at 3
#define STRING_METHOD_slice 4
#define STRING_METHOD_substring 5
#define STRING_METHOD_substr 6
#define STRING_METHOD_repeat 7
#define STRING_METHOD_indexOf 8
#define STRING_METHOD_lastIndexOf 9
#define STRING_METHOD_startsWith 10
#define STRING_METHOD_endsWith 11
#define STRING_METHOD_includes 12
#define STRING_METHOD_trim 13
#define STRING_METHOD_trimStart 14
#define STRING_METHOD_trimEnd 15
#define STRING_METHOD_concat 16
#define STRING_METHOD_isWellFormed 17
#define STRING_METHOD_toWellFormed 18
#define STRING_METHOD_toString 19
#define STRING_METHOD_valueOf 20
#define STRING_METHOD_padStart 21
#define STRING_METHOD_padEnd 22
#define STRING_METHOD_split 23
#define STRING_METHOD_match 24
#define STRING_METHOD_search 25
#define STRING_METHOD_replace 26
#define STRING_METHOD_replaceAll 27
#define STRING_METHOD_toLower 28
#define STRING_METHOD_toUpper 29
#define STRING_METHOD_toLocaleLower 30
#define STRING_METHOD_toLocaleUpper 31
#define STRING_METHOD_localeCompare 32
#define STRING_METHOD_matchAll 33
#define STRING_METHOD_normalize 34
#define STRING_METHOD_html 35

#include "string_text.inc"
#include "case.inc"
#include "normalize.inc"

Lstring_names:
  .byte STRING_METHOD_charAt,1
  .asciz "charAt"
  .byte STRING_METHOD_charCodeAt,1
  .asciz "charCodeAt"
  .byte STRING_METHOD_codePointAt,1
  .asciz "codePointAt"
  .byte STRING_METHOD_at,1
  .asciz "at"
  .byte STRING_METHOD_slice,2
  .asciz "slice"
  .byte STRING_METHOD_substring,2
  .asciz "substring"
  .byte STRING_METHOD_substr,2
  .asciz "substr"
  .byte STRING_METHOD_repeat,1
  .asciz "repeat"
  .byte STRING_METHOD_indexOf,1
  .asciz "indexOf"
  .byte STRING_METHOD_lastIndexOf,1
  .asciz "lastIndexOf"
  .byte STRING_METHOD_startsWith,1
  .asciz "startsWith"
  .byte STRING_METHOD_endsWith,1
  .asciz "endsWith"
  .byte STRING_METHOD_includes,1
  .asciz "includes"
  .byte STRING_METHOD_trim,0
  .asciz "trim"
  .byte STRING_METHOD_trimStart,0
  .asciz "trimStart"
  .byte STRING_METHOD_trimEnd,0
  .asciz "trimEnd"
  .byte STRING_METHOD_concat,1
  .asciz "concat"
  .byte STRING_METHOD_isWellFormed,0
  .asciz "isWellFormed"
  .byte STRING_METHOD_toWellFormed,0
  .asciz "toWellFormed"
  .byte STRING_METHOD_toString,0
  .asciz "toString"
  .byte STRING_METHOD_valueOf,0
  .asciz "valueOf"
  .byte STRING_METHOD_padStart,1
  .asciz "padStart"
  .byte STRING_METHOD_padEnd,1
  .asciz "padEnd"
  .byte STRING_METHOD_split,2
  .asciz "split"
  .byte STRING_METHOD_match,1
  .asciz "match"
  .byte STRING_METHOD_search,1
  .asciz "search"
  .byte STRING_METHOD_replace,2
  .asciz "replace"
  .byte STRING_METHOD_replaceAll,2
  .asciz "replaceAll"
  .byte STRING_METHOD_toLower,0
  .asciz "toLowerCase"
  .byte STRING_METHOD_toUpper,0
  .asciz "toUpperCase"
  .byte STRING_METHOD_toLocaleLower,0
  .asciz "toLocaleLowerCase"
  .byte STRING_METHOD_toLocaleUpper,0
  .asciz "toLocaleUpperCase"
  .byte STRING_METHOD_localeCompare,1
  .asciz "localeCompare"
  .byte STRING_METHOD_matchAll,1
  .asciz "matchAll"
  .byte STRING_METHOD_normalize,0
  .asciz "normalize"
  .byte STRING_METHOD_trimStart,0
  .asciz "trimLeft"
  .byte STRING_METHOD_trimEnd,0
  .asciz "trimRight"
  .byte STRING_METHOD_html+0,1
  .asciz "anchor"
  .byte STRING_METHOD_html+1,1
  .asciz "link"
  .byte STRING_METHOD_html+2,1
  .asciz "fontcolor"
  .byte STRING_METHOD_html+3,1
  .asciz "fontsize"
  .byte STRING_METHOD_html+4,0
  .asciz "big"
  .byte STRING_METHOD_html+5,0
  .asciz "blink"
  .byte STRING_METHOD_html+6,0
  .asciz "bold"
  .byte STRING_METHOD_html+7,0
  .asciz "fixed"
  .byte STRING_METHOD_html+8,0
  .asciz "italics"
  .byte STRING_METHOD_html+9,0
  .asciz "small"
  .byte STRING_METHOD_html+10,0
  .asciz "strike"
  .byte STRING_METHOD_html+11,0
  .asciz "sub"
  .byte STRING_METHOD_html+12,0
  .asciz "sup"
  .byte 255
  js_text Lpad_space," "
.p2align 2

Lstring_raw:
  entry
  cmp F,0
  eq Lthrow_to_object
  keep(D,F)
  ld(A,D,-16)
  addr(B,Lraw_key)
  invoke(Lregexp_get)
  keep(A,A)
  addr(B,Llength_name)
  invoke(Lregexp_get)
  invoke(Lstring_integer)
  addr(B,Lempty)
  imm(D,StrTag)
  bits(B,D)
  imm(C,0)
  keep(C,A)
  mov R,SP
  cmp A,0
  negv 3f
  eq 3f
1:
  keep(B,R)
  ld(A,R,0)
  invoke(Llength_number_value)
  ld(B,R,16)
  imm(C,At)
  invoke(Lbinary)
  imm(C,Template)
  invoke(Lunary)
  take(B,R)
  invoke(Lappend_string)
  mov B,A
  ld(A,R,0)
  plus(A,1)
  st(A,R,0)
  ld(C,R,8)
  cmp A,C
  hs 3f
  ld(C,R,40)
  cmp A,C
  hs 1b
  ld(D,R,32)
  shlq(A,4)
  minus(D,A)
  ld(A,D,-16)
  keep(B,R)
  imm(C,Template)
  invoke(Lunary)
  take(B,R)
  invoke(Lappend_string)
  mov B,A
  jump 1b
3:
  imm(A,0)
  st(A,S,APPEND_OPEN)
  mov A,B
  plus(SP,48)
  leave

#ifdef __aarch64__
// charCodeAt for string A and an integer index E if the text is ASCII.
// Otherwise return non-zero in x15. Change only x10 to x15 and d0.
Lstring_code:
  cmp E,JS_TAG
  hs 8f
  fmov d0,E
  fcvtzs x13,d0
  mov x14,A
  interp_char_code x14,x13,w10,x10,x11,x12,8f
  b.HS 8f
  ucvtf d0,x10
  fmov A,d0
  mov x15,0
  ret
8:
  mov x15,1
  ret
#endif

Lstring_methods:
#ifdef __aarch64__
  cmp C,StringMethods+STRING_METHOD_charCodeAt
  ccmp F,0,4,EQ
  eq 8f
  ldur E,[D,-16]
  mov x16,x30
  bl Lstring_code
  mov x30,x16
  cbnz x15,8f
  ret
8:
#else
  // The same test as Lstring_code. Keep A, C, D and F.
  cmp C,StringMethods+STRING_METHOD_charCodeAt
  ne 8f
  jz(F,8f)
  ld(E,D,-16)
  imm(B,Tag)
  cmp E,B
  hs 8f
  movq xmm0,E
  cvttsd2si H,xmm0
  cvtsi2sd xmm1,H
  ucomisd xmm0,xmm1
  jne 8f
  jp 8f
  mov B,A
  shr B,47
  sub B,StrTag>>47&0x1ffff
  cmp B,1
  ja 8f
  mov G,A
  rope_node G
  mov E,[G+STR_COUNTS]
  text_wide E,B,8f
  mov esi,r8d
  cmp H,B
  jae 8f
  bt A,47
  jnc 7f
  mov G,[G+STR_DATA]
  test G,G
  jz 8f
7:
  movzx eax,byte ptr [G+H]
  cvtsi2sd xmm0,rax
  movq A,xmm0
  ret
8:
#endif
  entry
  mov R,C
  minus(R,StringMethods)
  // These read flat text. The others take any string.
  cmp R,STRING_METHOD_toLower
  lo 1f
  cmp R,STRING_METHOD_matchAll
  eq 1f
  invoke(Lflatten)
1:
  imm(E,Tag)
  mov G,A
  minus(G,E)
  cmp G,1
  ls Lthrow_this_missing_string
  cmp R,STRING_METHOD_toString
  eq Lstring_value
  cmp R,STRING_METHOD_valueOf
  eq Lstring_value
  cmp R,STRING_METHOD_matchAll
  eq 2f
  cmp R,STRING_METHOD_split
  lo 1f
  cmp R,STRING_METHOD_replaceAll
  hi 1f
2:
  imm(E,Tag)
  mov H,E
  cmp F,0
  eq Lregexp_string
  ld(E,D,-16)
  cmp F,2
  lo Lregexp_string
  ld(H,D,-32)
  jump Lregexp_string
1:
  keep(D,F)
  mov B,S
  plus(B,STRING_PROTO)
  imm(C,ObjTag)
  bits(B,C)
  cmp A,B
  ne 1f
  addr(A,Lempty)
  imm(C,StrTag)
  bits(A,C)
  jump 2f
1:
  imm(C,Template)
  invoke(Lunary_code)
2:
  take(D,F)
  cmp R,STRING_METHOD_concat
  eq Lstring_concat
  cmp R,STRING_METHOD_trim
  lo 1f
  cmp R,STRING_METHOD_trimEnd
  ls Lstring_trim
1:
  imm(E,Tag)
  mov H,E
  cmp F,0
  eq 2f
  ld(E,D,-16)
  cmp F,1
  eq 2f
  ld(H,D,-32)
2:
  cmp R,STRING_METHOD_localeCompare
  eq Lstring_locale_compare
  cmp R,STRING_METHOD_html
  hs Lstring_html
  cmp R,STRING_METHOD_normalize
  eq Lstring_normalize
  cmp R,STRING_METHOD_toLower
  hs Lcase_string
  cmp R,STRING_METHOD_startsWith
  lo 1f
  cmp R,STRING_METHOD_includes
  ls Lregexp_string
1:
  keep(A,F)
  keep(E,H)
  cmp R,STRING_METHOD_padStart
  hs Lstring_padding
  cmp R,STRING_METHOD_isWellFormed
  hs Lstring_ready
  mov A,E
  cmp R,STRING_METHOD_indexOf
  hs Lstring_needle
  invoke(Lstring_integer)
  st(A,SP,0)
  cmp R,STRING_METHOD_repeat
  eq Lstring_repeat
  cmp R,STRING_METHOD_slice
  lo Lstring_ready
  ld(A,SP,8)
  imm(B,Tag)
  cmp A,B
  eq Lstring_default_end
  invoke(Lstring_integer)
  jump Lstring_position

  js_text Lhtml_quote,"&quot;"
.p2align 4
Lhtml_tags:
  .asciz "<a name=\""
  .p2align 4
  .asciz "</a>"
  .p2align 4
  .asciz "<a href=\""
  .p2align 4
  .asciz "</a>"
  .p2align 4
  .asciz "<font color=\""
  .p2align 4
  .asciz "</font>"
  .p2align 4
  .asciz "<font size=\""
  .p2align 4
  .asciz "</font>"
  .p2align 4
  .asciz "<big>"
  .p2align 4
  .asciz "</big>"
  .p2align 4
  .asciz "<blink>"
  .p2align 4
  .asciz "</blink>"
  .p2align 4
  .asciz "<b>"
  .p2align 4
  .asciz "</b>"
  .p2align 4
  .asciz "<tt>"
  .p2align 4
  .asciz "</tt>"
  .p2align 4
  .asciz "<i>"
  .p2align 4
  .asciz "</i>"
  .p2align 4
  .asciz "<small>"
  .p2align 4
  .asciz "</small>"
  .p2align 4
  .asciz "<strike>"
  .p2align 4
  .asciz "</strike>"
  .p2align 4
  .asciz "<sub>"
  .p2align 4
  .asciz "</sub>"
  .p2align 4
  .asciz "<sup>"
  .p2align 4
  .asciz "</sup>"
  .p2align 4

Lstring_html:
  minus(R,STRING_METHOD_html)
  untag A
  keep(A,R)
  imm(H,0)
  cmp R,4
  hs 1f
  mov A,E
  imm(C,Template)
  invoke(Lunary)
  mov H,A
  untag H
1:
  shlq(R,5)
  addr(A,Lhtml_tags)
  plus(A,R)
  st(A,SP,8)
  imm(R,0)
  ld(B,S,CONCAT_TOP)
  mov D,B
  imm(C,SCRIPT_MAPPING)
  plus(C,S)
  invoke(Lconcat_copy)
  minus(D,1)
  cmp H,0
  eq 5f
2:
  byte(e,H,0)
  plus(H,1)
  cmp E,0
  eq 4f
  cmp E,34
  ne 3f
  addr(A,Lhtml_quote)
  invoke(Lconcat_copy)
  minus(D,1)
  jump 2b
3:
  cmp D,C
  hs Lthrow_limit
  put(e,D,0)
  plus(D,1)
  jump 2b
4:
  plus(D,2)
  cmp D,C
  hs Lthrow_limit
  imm(E,34)
  put(e,D,-2)
  imm(E,62)
  put(e,D,-1)
5:
  take(A,R)
  plus(R,16)
  invoke(Lconcat_copy)
  invoke(Lconcat_result)
  leave

#include "string_methods_decode.inc"
#include "string_methods_slice.inc"
#include "string_methods_search.inc"

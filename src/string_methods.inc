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
Lpad_space: .asciz " "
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
// charCodeAt for string A and an integer index E, if the text is already
// decoded or known to be ASCII. Otherwise return non-zero in x15. Change
// only x10 to x15, d0 and q31.
Lstring_code:
  cmp E,JS_TAG
  hs 8f
  fmov d0,E
  fcvtzs x13,d0
  mov x14,A
  interp_char_code x14,x13,w10,x10,x11,x12,w11
  hs 8f
  ucvtf d0,x10
  fmov A,d0
  mov x15,0
  ret
8:
  mov x15,1
  ret
#else
// Read a unit of a string that is already decoded or known to be ASCII.
// In: A = string, H = index, not negative
// Out: A = unit and E = 0, or A as before and E = 1
// Clobbers: B, G
// Preserves: C, D, F, H, T, P, K, J, S, R
Lstring_code:
  mov G,A
  mov B,A
  shr B,47
  cmp B,0x1fff4
  eq 5f
  cmp B,0x1fff5
  ne 8f
  rope_node G
  mov E,[G]
  test E,E
  js 4f
  mov esi,dword ptr [G+20]
  and esi,0x1fffffff
  cmp H,B
  hs 8f
  test E,E
  jnz 2f
  ld(E,G,8)
  test E,E
  jnz 3f
  cmp esi,dword ptr [G+16]
  jne 8f
  ld(G,G,24)
  movzx eax,byte ptr [G+H]
  jump 9f
3:
  movzx eax,word ptr [E+H*2]
  jump 9f
2:
  cmp qword ptr [G+8],0
  jl 3f
  cmp esi,dword ptr [G+16]
  jne 4f
  mov esi,dword ptr [G+8]
  add E,B
  movzx eax,byte ptr [E+H]
  jmp 9f
3:
  mov B,[G+8]
  view_units E,B
  movzx eax,word ptr [E+H*2]
  jmp 9f
4:
  ld(G,G,24)
  cmp G,0
  eq 8f
  imm(B,StrTag)
  bits(G,B)
5:
  ld(B,S,UNITS_SOURCE)
  cmp B,G
  ne 6f
  cmp H,[S+UNITS_COUNT]
  hs 8f
  ld(B,S,UNITS_DATA)
  jump 7f
6:
  ld(B,S,VIEW_SOURCE)
  cmp B,G
  ne 6f
  cmp H,[S+VIEW_UNITS]
  hs 8f
  ld(B,S,LENGTH_DATA)
7:
  movzx eax,word ptr [B+H*2]
  jump 9f
6:
  untag G
  ld(B,S,ASCII_BASE)
  cmp B,G
  ne 8f
  cmp H,[S+ASCII_COUNT]
  hs 8f
  movzx eax,byte ptr [G+H]
9:
  imm(E,0)
  ret
8:
  imm(E,1)
  ret
#endif
// A decoded view of the open buffer must be invalidated by Lappend_general.
.macro disable_byte_append source,tmp
#ifdef __aarch64__
  ldr \tmp,[S,APPEND_OPEN]
  cmp \tmp,\source
  b.NE 997f
  ldr \tmp,[S,APPEND_END]
  orr \tmp,\tmp,0x8000000000000000
  str \tmp,[S,APPEND_END]
997:
#endif
.endm

Lstring_methods:
#ifdef __aarch64__
  sub x9,C,StringMethods+STRING_METHOD_charCodeAt
  cmp x9,STRING_METHOD_codePointAt-STRING_METHOD_charCodeAt
  hi 8f
  cbz F,8f
  ldur E,[D,-16]
  mov x16,x30
  mov x17,A
  bl Lstring_code
  cbnz x15,7f
  cbz x9,6f
  lsr x11,x10,10
  cmp x11,54
  ne 6f
  // Join a high surrogate and the next unit.
  mov x9,x10
  // The index can be a fraction or NaN.
  fmov d0,E
  fcvtzs x10,d0
  add x10,x10,1
  scvtf d0,x10
  fmov E,d0
  mov A,x17
  bl Lstring_code
  cbnz x15,7f
  lsr x11,x10,10
  cmp x11,55
  ne 5f
  and x9,x9,1023
  add x9,x9,64
  and x10,x10,1023
  orr x9,x10,x9,lsl 10
5:
  ucvtf d0,x9
  fmov A,d0
6:
  mov x30,x16
  ret
7:
  mov x30,x16
8:
#else
  // The same test as Lstring_code on ARM64. Keep A, C, D and F.
  mov B,C
  minus(B,StringMethods+STRING_METHOD_charCodeAt)
  cmp B,STRING_METHOD_codePointAt-STRING_METHOD_charCodeAt
  hi 8f
  cmp F,0
  eq 8f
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
  test H,H
  js 8f
  mov T,A
  invoke(Lstring_code)
  jnz(E,8f)
  cmp C,StringMethods+STRING_METHOD_charCodeAt
  eq 6f
  mov B,A
  shrq(B,10)
  cmp B,54
  ne 6f
  // Join a high surrogate and the next unit.
  movq xmm1,A
  mov A,T
  plus(H,1)
  invoke(Lstring_code)
  jnz(E,8f)
  mov B,A
  shrq(B,10)
  cmp B,55
  movq B,xmm1
  ne 5f
  mask(B,1023)
  plus(B,64)
  shlq(B,10)
  mask(A,1023)
  bits(B,A)
5:
  mov A,B
6:
  cvtsi2sd xmm0,A
  movq A,xmm0
  ret
8:
#endif
  entry
  mov R,C
  minus(R,StringMethods)
  // Indexing, searching, slicing, concat and trim read nodes. Others read
  // flat text.
  cmp R,STRING_METHOD_substr
  ls 1f
  mov G,R
  minus(G,STRING_METHOD_indexOf)
  cmp G,STRING_METHOD_concat-STRING_METHOD_indexOf
  ls 1f
  minus(G,STRING_METHOD_match-STRING_METHOD_indexOf)
  cmp G,STRING_METHOD_search-STRING_METHOD_match
  ls 1f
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
  hi 1f
  mov B,E
  shrq(B,48)
  imm(C,(StrTag>>48)&65535)
  cmp B,C
  ne Lregexp_string
1:
  keep(A,F)
  keep(E,H)
  cmp R,STRING_METHOD_padStart
  hs Lstring_padding
  cmp R,STRING_METHOD_isWellFormed
  hs Lstring_decode
  mov A,E
  cmp R,STRING_METHOD_indexOf
  hs Lstring_needle
  invoke(Lstring_integer)
  st(A,SP,0)
  cmp R,STRING_METHOD_repeat
  eq Lstring_repeat
  cmp R,STRING_METHOD_slice
  lo Lstring_decode
  ld(A,SP,8)
  imm(B,Tag)
  cmp A,B
  eq Lstring_default_end
  invoke(Lstring_integer)
  jump Lstring_position

Lhtml_quote: .asciz "&quot;"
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

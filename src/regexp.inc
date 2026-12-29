// Original pattern and compiled nodes are immutable. Literal evaluation
// creates a fresh wrapper and lastIndex property.
#define REGEXP_D 1
#define REGEXP_G 2
#define REGEXP_I 4
#define REGEXP_M 8
#define REGEXP_S 16
#define REGEXP_U 32
#define REGEXP_V 64
#define REGEXP_Y 128
#define REGEXP_QUOTED 512
#define REGEXP_STACK_CAPTURES 4096
// Words in the match frame behind the captures. J counts the failures of an
// attempt down to the end of a window. See regexp_memo.
#define MATCH_SP 0       // stack pointer of the first choice
#define MATCH_SAVED 8    // J of the caller
#define MATCH_START 16   // start of the attempt when the last window ended
#define MATCH_FAILS 24   // failures of the attempt in complete windows
#define MATCH_MEMO 32    // memory of states or zero
#define MATCH_LIMIT 40   // failures before the next change to or from the memory
#define MATCH_NEEDS 48   // 1 after the search for what every match needs
#define MATCH_WORDS 56
#ifndef MATCH_WINDOW
#define MATCH_WINDOW 1024
#endif
#define MATCH_FIRST (MATCH_WINDOW/4+1) // failures before that search

Lregexp_exec_key: .asciz "exec"
Lregexp_test_key: .asciz "test"
Lregexp_source_key: .asciz "source"
Lregexp_flags_key: .asciz "flags"
Lregexp_last_key: .asciz "lastIndex"
Lregexp_index_key: .asciz "index"
Lregexp_input_key: .asciz "input"
Lregexp_groups_key: .asciz "groups"
Lregexp_indices_key: .asciz "indices"
Lregexp_empty: .asciz "(?:)"
Lregexp_slash: .asciz "/"
Lregexp_letters: .asciz "dgimsuvy"
Lregexp_flag_names:
  .asciz "hasIndices"
Lregexp_global_name: .asciz "global"
Lregexp_icase_name: .asciz "ignoreCase"
Lregexp_multiline_name: .asciz "multiline"
Lregexp_dotall_name: .asciz "dotAll"
Lregexp_unicode_name: .asciz "unicode"
Lregexp_sets_name: .asciz "unicodeSets"
Lregexp_sticky_name: .asciz "sticky"
.p2align 2

.macro regexp_alloc dest,bytes,top,endreg
  record_cell \dest,\bytes
.endm

.macro regexp_linear dest,bytes,top,endreg
  ld(\dest,S,HEAP)
  mov \top,\dest
  plus(\top,\bytes)
  mov \endreg,S
  plus(\endreg,SCRIPT_SIZE)
  cmp \top,\endreg
  hi Lthrow_limit
  st(\top,S,HEAP)
.endm

.macro regexp_is value,tmp,other,no
  mov \tmp,\value
  shrq(\tmp,48)
  imm(\other,0xfffd)
  cmp \tmp,\other
  ne \no
  mov \tmp,\value
  untag \tmp
  ld(\other,\tmp,8)
  cmp \other,RegExpCtor
  ne \no
.endm

#include "regexp_legacy.inc"
#include "regexp_object.inc"

Lregexp_native:
  imm(C,0)
  invoke(Lregexp_constructor)
  jump Ldispatch_done

Lregexp_method:
  entry
  mov R,C
  cmp R,RegExpText
  eq Lregexp_text
  cmp R,RegExpFlags
  eq Lregexp_get_flags
  cmp R,RegExpTest
  eq Lregexp_test_method
  cmp R,RegExpAll
  eq Lregexp_symbol
  cmp R,RegExpMatch
  eq Lregexp_symbol
  cmp R,RegExpSearch
  eq Lregexp_symbol
  cmp R,RegExpSplit
  eq Lregexp_symbol
  cmp R,RegExpReplace
  eq Lregexp_symbol
  regexp_is A,B,E,Lregexp_prototype_get
  cmp R,RegExpSource
  lo 1f
  cmp R,RegExpMatch
  hs 1f
  ld(B,B,32)
  cmp R,RegExpSource
  ne 2f
  ld(A,B,24)
  leave
2:
  ld(A,B,8)
  minus(R,RegExpFirstFlag)
2:
  cmp R,0
  eq 3f
  shrq(A,1)
  minus(R,1)
  jump 2b
3:
  mask(A,1)
  cmp A,0
  ne Lreturn_true
  jump Lreturn_false
1:
  keep(A,R)
  imm(A,Tag)
  cmp F,0
  eq 2f
  ld(A,D,-16)
2:
  imm(C,Template)
  invoke(Lunary_code)
  take(B,C)
  cmp C,RegExpMatch
  eq Lregexp_match_string
  invoke(Lregexp_run)
  leave

Lregexp_prototype_get:
  mov B,S
  plus(B,REGEXP_PROTO)
  imm(C,ObjTag)
  bits(B,C)
  cmp B,A
  ne Lthrow_regexp_receiver
  cmp R,RegExpSource
  lo Lthrow_regexp_receiver
  cmp R,RegExpMatch
  hs Lthrow_regexp_receiver
  cmp R,RegExpSource
  ne Lreturn_undefined
  addr(A,Lregexp_empty)
  jump Lreturn_string

Lregexp_text:
  invoke(Lis_object)
  lo Lthrow_regexp_receiver
  mov R,A
  mov C,A
  string_key Lregexp_source_key
  invoke(Lprimitive_get)
  imm(C,Template)
  invoke(Lunary)
  string_key Lregexp_slash
  imm(C,43)
  invoke(Lbinary)
  keep(A,R)
  mov C,R
  string_key Lregexp_flags_key
  invoke(Lprimitive_get)
  imm(C,Template)
  invoke(Lunary)
  string_key Lregexp_slash
  imm(C,43)
  invoke(Lbinary)
  take(B,R)
  jump Lconcat

Lregexp_get_flags:
  invoke(Lregexp_plain_flags)
  cmp B,0
  eq 1f
  mov A,C
  mask(A,255)
  invoke(Lregexp_flags_string)
  leave
1:
  invoke(Lis_object)
  lo Lthrow_regexp_receiver
  mov R,A
  addr(G,Lregexp_flag_names)
  imm(H,1)
  imm(E,0)
1:
  keep(E,H)
  keep(G,R)
  mov C,R
  imm(B,StrTag)
  bits(B,G)
  invoke(Lprimitive_get)
  invoke(Lis_truthy)
  take(G,R)
  take(E,H)
  cmp A,0
  eq 2f
  bits(E,H)
2:
  mov F,E
  invoke(Lskip_name)
  mov E,F
  shlq(H,1)
  cmp H,256
  lo 1b
  mov A,E
  invoke(Lregexp_flags_string)
  leave

Lregexp_flags_string:
  regexp_alloc B,9,C,D
  mov D,B
  addr(E,Lregexp_letters)
1:
  cmp A,0
  eq 3f
  mov C,A
  mask(C,1)
  cmp C,0
  eq 2f
  byte(c,E,0)
  put(c,D,0)
  plus(D,1)
2:
  shrq(A,1)
  plus(E,1)
  jump 1b
3:
  imm(A,0)
  put(a,D,0)
  imm(A,StrTag)
  bits(A,B)
  ret

#include "regexp_compile.inc"
#include "regexp_property.inc"
#include "regexp_match.inc"
#include "regexp_tail.inc"
#include "regexp_strings.inc"
#include "regexp_symbols.inc"
#include "regexp_string.inc"
#include "regexp_replace.inc"
#include "regexp_escape.inc"

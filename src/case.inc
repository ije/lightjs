#include "case_data.inc"

Lcase_string:
  keep(P,K)
  imm(B,0)
#ifndef LJS_NO_INTL
  cmp R,STRING_METHOD_toLocaleLower
  lo 4f
  keep(A,R)
  mov A,E
  invoke(Lintl_list)
  untag A
  ld(B,A,0)
  cmp B,0
  eq 3f
  ld(A,A,16)
  ld(A,A,0)
  untag A
  byte(c,A,0)
  byte(d,A,1)
  byte(e,A,2)
  imm(B,0)
  cmp E,0
  eq 1f
  cmp E,45
  ne 3f
1:
  cmp C,116
  ne 2f
  cmp D,114
  ne 3f
  imm(B,1)
  jump 3f
2:
  cmp C,108
  ne 2f
  cmp D,116
  ne 3f
  imm(B,2)
  jump 3f
2:
  cmp C,97
  ne 3f
  cmp D,122
  ne 3f
  imm(B,1)
3:
  take(A,R)
4:
#endif
  // Map ASCII text byte by byte. Stop at the first other byte.
  cmp B,0
  ne 5f
  mov C,A
  untag C
  ld(D,S,HEAP)
  mov E,D
  mov F,S
  plus(F,SCRIPT_SIZE)
  mov T,R
  mask(T,1)
  shlq(T,5)
  plus(T,65)
1:
  byte(g,C,0)
  cmp G,128
  hs 5f
  mov H,G
  minus(H,T)
  cmp H,25
  hi 2f
  xorq(G,32)
2:
  cmp E,F
  hs Lthrow_limit
  put(g,E,0)
  plus(C,1)
  plus(E,1)
  cmp G,0
  ne 1b
  st(E,S,HEAP)
  mov A,D
  take(P,K)
  jump Lreturn_pooled_string
5:
  mask(R,1)
  keep(R,B)
  invoke(Lstring_units)
  mov P,A
  mov K,B
  shlq(K,1)
  plus(K,P)
  ld(R,S,HEAP)
  mov D,R
  keep(P,D)
Lcase_next:
  cmp P,K
  hs Lcase_end
  read16(a,P)
  plus(P,2)
  cmp P,K
  hs 1f
  invoke(Lregexp_surrogate)
1:
  ld(E,SP,16)
  ld(F,SP,24)
  cmp E,0
  ne Lcase_up
  cmp A,931
  eq Lcase_sigma
  cmp F,0
  eq 1f
  cmp F,2
  eq Lcase_lt
  cmp A,775
  eq Lcase_dot
  cmp A,304
  ne 2f
  imm(A,105)
  jump Lcase_write
2:
  cmp A,73
  ne 1f
  mov A,P
  mov B,K
  imm(C,1)
  invoke(Lcase_neighbor)
  cmp A,775
  ne 2f
  imm(A,105)
  jump Lcase_write
2:
  imm(A,305)
  jump Lcase_write
1:
Lcase_down:
  addr(B,Lcase_lower)
  cmp A,128
  hs Lcase_map
  mov B,A
  minus(B,65)
  cmp B,25
  hi Lcase_write
  plus(A,32)
  jump Lcase_write
Lcase_up:
  cmp F,2
  ne 2f
  cmp A,775
  eq Lcase_dot
  jump 1f
2:
  cmp F,0
  eq 1f
  cmp A,105
  ne 1f
  imm(A,304)
  jump Lcase_write
1:
  addr(B,Lcase_upper)
  cmp A,128
  hs Lcase_map
  mov B,A
  minus(B,97)
  cmp B,25
  hi Lcase_write
  minus(A,32)
  jump Lcase_write
Lcase_map:
  invoke(Lcase_lookup)
  imm(B,0x110000)
  cmp A,B
  lo Lcase_write
  minus(A,B)
  shlq(A,4)
  addr(B,Lcase_extensions)
  plus(B,A)
  ld(H,B,0)
  low32 H
1:
  plus(B,4)
  ld(A,B,0)
  low32 A
  invoke(Lcase_emit)
  minus(H,1)
  cmp H,0
  ne 1b
  jump Lcase_next

// Lithuanian keeps a visible dot below other above accents.
Lcase_lt:
  imm(H,768)
  cmp A,204
  eq 1f
  imm(H,769)
  cmp A,205
  eq 1f
  cmp A,296
  ne 2f
  imm(H,771)
1:
  imm(A,105)
  invoke(Lcase_emit)
  imm(A,775)
  invoke(Lcase_emit)
  mov A,H
  jump Lcase_write
2:
  cmp A,73
  eq 3f
  cmp A,74
  eq 3f
  cmp A,302
  ne Lcase_down
3:
  keep(A,A)
  mov A,P
  mov B,K
  imm(C,1)
  invoke(Lcase_neighbor)
  cmp B,230
  take(A,B)
  ne Lcase_down
  cmp A,302
  ne 4f
  plus(A,1)
  jump 5f
4:
  plus(A,32)
5:
  invoke(Lcase_emit)
  imm(A,775)
  jump Lcase_write

Lcase_dot:
  mov A,P
  minus(A,2)
  ld(B,SP,0)
  imm(C,-1)
  invoke(Lcase_neighbor)
  ld(F,SP,24)
  cmp F,2
  eq 1f
  cmp A,73
  eq Lcase_next
  jump 2f
1:
  addr(B,Lregexp_soft_dotted)
  invoke(Lcase_check)
  cmp A,0
  ne Lcase_next
2:
  imm(A,775)
  jump Lcase_write

// A final sigma follows a cased character and precedes no cased character,
// ignoring characters with the Case_Ignorable property on both sides.
Lcase_sigma:
  mov A,P
  minus(A,2)
  ld(B,SP,0)
  imm(C,-2)
  invoke(Lcase_neighbor)
  cmp A,0
  eq 1f
  mov A,P
  mov B,K
  imm(C,2)
  invoke(Lcase_neighbor)
  cmp A,0
  ne 1f
  imm(A,962)
  jump Lcase_write
1:
  imm(A,963)
Lcase_write:
  invoke(Lcase_emit)
  jump Lcase_next
Lcase_emit:
  entry
  ld(D,SP,24)
  mov C,S
  plus(C,SCRIPT_SIZE)
  invoke(Lencode_utf8)
  st(D,SP,24)
  leave
Lcase_end:
  ld(D,SP,8)
  mov B,S
  plus(B,SCRIPT_SIZE)
  cmp D,B
  hs Lthrow_limit
  imm(A,0)
  put(a,D,0)
  plus(D,1)
  st(D,S,HEAP)
  mov A,R
  ld(B,SP,0)
  plus(SP,32)
  take(P,K)
  jump Lreturn_pooled_scratch

Lcase_neighbor:
  entry
  keep(P,K)
  mov P,A
  mov K,B
  mov R,C
1:
  cmp P,K
  eq 4f
  cmp R,0
  negv 2f
  read16(a,P)
  plus(P,2)
  cmp P,K
  hs 3f
  invoke(Lregexp_surrogate)
  jump 3f
2:
  minus(P,2)
  read16(a,P)
  cmp P,K
  eq 3f
  mov B,A
  shrq(B,10)
  cmp B,55
  ne 3f
  mov B,P
  minus(B,2)
  read16(c,B)
  shrq(C,10)
  cmp C,54
  ne 3f
  read16(c,B)
  mask(C,1023)
  plus(C,64)
  shlq(C,10)
  mask(A,1023)
  bits(A,C)
  mov P,B
3:
  // With a direction of ±1, stop at a starter or a mark above.
  mov B,R
  plus(B,1)
  cmp B,2
  hi 5f
  cmp A,768
  lo 6f
  shlq(A,8)
  addr(B,Lnormalize_classes)
  invoke(Lnormalize_find)
  low32 B
  shrq(A,8)
  mov C,B
  shrq(C,8)
  cmp C,A
  ne 6f
  mask(B,255)
  cmp B,230
  ne 1b
  take(P,K)
  leave
5:
  keep(A,R)
  addr(B,Lcase_ignore)
  invoke(Lcase_check)
  cmp A,0
  take(A,R)
  ne 1b
  addr(B,Lcase_cased)
  invoke(Lcase_check)
  take(P,K)
  leave
4:
  imm(A,0)
6:
  imm(B,0)
  take(P,K)
  leave
Lcase_check:
  imm(D,0)
  ld(E,B,0)
  low32 E
  jump Lregexp_property_direct

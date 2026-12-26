// Unicode binary properties accept a bare name. General categories may
// also use gc=, while script names always need a property prefix.
Lregexp_property_prefixes:
  .byte 1
  .asciz "gc="
  .byte 1
  .asciz "General_Category="
  .byte 2
  .asciz "sc="
  .byte 2
  .asciz "Script="
  .byte 3
  .asciz "scx="
  .byte 3
  .asciz "Script_Extensions="
  .byte 0
.p2align 2

Lregexp_property_escape:
  ld(A,K,8)
  mask(A,REGEXP_U+REGEXP_V)
  cmp A,0
  eq Lregexp_identity
  rx_unit(a,P)
  cmp A,123
  ne Lregexp_bad_property
  plus(P,2)
  entry
  keep(B,E)
  mov R,P
  addr(B,Lregexp_property_prefixes)
1:
  byte(h,B,0)
  cmp H,0
  eq 5f
  plus(B,1)
  mov C,R
2:
  byte(d,B,0)
  cmp D,0
  eq 4f
  rx_unit(a,C)
  cmp A,D
  ne 3f
  plus(C,2)
  plus(B,1)
  jump 2b
3:
  byte(d,B,0)
  plus(B,1)
  cmp D,0
  ne 3b
  jump 1b
4:
  mov R,C
5:
  addr(B,Lregexp_unicode_binary)
  cmp H,0
  eq Lregexp_find_property
  addr(B,Lregexp_unicode_gc)
  cmp H,1
  eq Lregexp_find_property
  addr(B,Lregexp_unicode_sc)
  cmp H,2
  eq Lregexp_find_property
  addr(B,Lregexp_unicode_scx)
Lregexp_find_property:
  ld(G,B,0)
  low32 G
  cmp G,0
  ne 1f
  cmp H,4
  eq 6f
  cmp H,0
  ne Lregexp_bad_property
  ld(A,K,8)
  mask(A,REGEXP_V)
  cmp A,0
  eq 6f
  imm(H,4)
  addr(B,Lregexp_emoji_properties)
  jump Lregexp_find_property
6:
  imm(H,1)
  addr(B,Lregexp_unicode_gc)
  jump Lregexp_find_property
1:
  plus(B,4)
  mov C,R
2:
  byte(d,B,0)
  rx_unit(a,C)
  cmp D,0
  eq 3f
  cmp A,D
  ne 4f
  plus(C,2)
  plus(B,1)
  jump 2b
3:
  cmp A,125
  eq 5f
4:
  byte(d,B,0)
  plus(B,1)
  cmp D,0
  ne 4b
  jump Lregexp_find_property
5:
  mov P,C
  plus(P,2)
  take(C,E)
  cmp H,4
  ne 3f
  cmp C,112
  ne Lregexp_bad_property
  imm(A,REGEXP_EMOJI)
  jump 1f
3:
  imm(A,REGEXP_PROPERTY)
  cmp C,112
  eq 1f
  plus(A,1)
1:
  mov B,G
  cmp E,0
  ne 2f
  regexp_alloc B,32,C,D
  imm(D,0)
  st(D,B,0)
  st(A,B,8)
  st(G,B,16)
  st(G,B,24)
  imm(A,REGEXP_SET)
2:
  leave

// Locate a page of sixteen alternating inclusive starts and exclusive
// ends. Its first boundary is absolute and the rest are positive deltas.
Lregexp_property_member:
  ld(E,B,16)
  ld(T,K,16)
  mask(T,REGEXP_I)
  cmp T,0
  eq Lregexp_property_direct
  entry
  imm(R,0)
  ld(T,K,16)
  mask(T,REGEXP_V)
  cmp T,0
  eq 1f
  // With v, complement the folded set. With u, fold the complement.
  mov R,D
  mask(R,1)
  imm(D,REGEXP_PROPERTY)
1:
  keep(E,D)
  invoke(Lregexp_fold)
2:
  ld(E,SP,0)
  ld(D,SP,8)
  keep(A,R)
  invoke(Lregexp_property_direct)
  take(B,R)
  cmp A,0
  ne 3f
  mov A,B
  keep(B,R)
  addr(B,Lregexp_case_peer)
  invoke(Lcase_lookup)
  take(B,R)
  cmp A,B
  ne 2b
  imm(A,0)
3:
  xorq(A,R)
  plus(SP,16)
  leave
Lregexp_property_direct:
  mov F,E
  mask(F,65535)
  shlq(F,3)
  addr(B,Lregexp_property_pages)
  plus(F,B)
  shrq(E,16)
  mov H,E
  plus(H,15)
  shrq(H,4)
  imm(G,0)
1:
  cmp G,H
  hs 3f
  mov C,G
  plus(C,H)
  shrq(C,1)
  mov T,C
  shlq(T,3)
  plus(T,F)
  ld(B,T,0)
  low32 B
  cmp B,A
  hi 2f
  mov G,C
  plus(G,1)
  jump 1b
2:
  mov H,C
  jump 1b
3:
  mask(D,1)
  cmp G,0
  eq 9f
  minus(G,1)
  shlq(G,3)
  plus(F,G)
  shlq(G,1)
  minus(E,G)
  cmp E,16
  ls 4f
  imm(E,16)
4:
  ld(B,F,0)
  mov G,B
  low32 B
  shrq(G,32)
  addr(F,Lregexp_property_ranges)
  plus(F,G)
5:
  xorq(D,1)
  minus(E,1)
  cmp E,0
  eq 9f
  byte(g,F,0)
  plus(F,1)
  cmp G,128
  lo 8f
  cmp G,192
  lo 6f
  mask(G,63)
  shlq(G,8)
  byte(h,F,0)
  bits(G,H)
  plus(F,1)
  jump 7f
6:
  mask(G,63)
7:
  shlq(G,8)
  byte(h,F,0)
  bits(G,H)
  plus(F,1)
8:
  plus(B,G)
  cmp B,A
  ls 5b
9:
  mov A,D
  ret

#include "regexp_unicode_data.inc"

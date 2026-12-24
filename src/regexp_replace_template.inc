// Expand $ patterns in a replacement string.

Lregexp_repl_scan:
  byte(g,F,0)
  cmp G,0
  eq Lregexp_repl_tail
  plus(F,1)
  cmp G,36
  ne Lregexp_repl_scan
  byte(g,F,0)
  cmp G,36
  eq Lregexp_repl_dollar
  cmp G,38
  eq Lregexp_repl_capture
  cmp G,96
  eq Lregexp_repl_prefix
  cmp G,39
  eq Lregexp_repl_suffix
  cmp G,60
  eq Lregexp_repl_named
  minus(G,48)
  cmp G,9
  hi Lregexp_repl_scan
  ld(T,R,24)
  cmp T,RegExpReplace
  ne 1f
  ld(D,R,72)
  jump 2f
1:
  ld(D,K,32)
2:
  cmp G,D
  hi Lregexp_repl_scan
  byte(h,F,1)
  minus(H,48)
  cmp H,9
  hi 1f
  imm(C,10)
  product C,G
  plus(C,H)
  cmp C,D
  hi 1f
  cmp C,0
  eq Lregexp_repl_scan
  mov G,C
  imm(H,2)
  jump 2f
1:
  cmp G,0
  eq Lregexp_repl_scan
  imm(H,1)
  jump 2f
Lregexp_repl_capture:
  imm(G,0)
  imm(H,1)
2:
Lregexp_repl_index:
  shlq(G,4)
  ld(T,R,24)
  cmp T,RegExpReplace
  ne 1f
  ld(A,R,120)
  minus(A,G)
  ld(A,A,0)
  jump Lregexp_repl_text
1:
  plus(G,K)
  ld(A,G,80)
  ld(B,G,88)
  jump Lregexp_repl_emit

Lregexp_repl_named:
  ld(T,R,24)
  cmp T,RegExpReplace
  ne 1f
  ld(C,R,96)
  imm(T,Tag)
  cmp C,T
  eq Lregexp_repl_scan
  jump 2f
1:
  ld(C,K,40)
  ld(C,C,72)
  cmp C,0
  eq Lregexp_repl_scan
2:
  mov G,F
1:
  plus(G,1)
  byte(h,G,0)
  cmp H,0
  eq Lregexp_repl_scan
  cmp H,62
  ne 1b
  mov H,G
  minus(H,F)
  plus(H,1)
  ld(T,R,24)
  cmp T,RegExpReplace
  eq Lregexp_repl_group
1:
  cmp C,0
  eq 4f
  ld(B,C,8)
  untag B
  mov D,F
2:
  plus(D,1)
  byte(a,B,0)
  cmp D,G
  eq 3f
  keep(C,H)
  byte(c,D,0)
  plus(B,1)
  cmp A,C
  take(C,H)
  eq 2b
  jump 5f
3:
  cmp A,0
  ne 5f
  mov A,C
  invoke(Lregexp_named_index)
  mov G,A
  jump Lregexp_repl_index
5:
  ld(C,C,0)
  jump 1b
4:
  imm(A,0)
  imm(B,0)
  jump Lregexp_repl_emit

Lregexp_repl_dollar:
  mov A,E
  mov B,F
  keep(F,R)
  invoke(Lregexp_join_bytes)
  take(F,R)
  plus(F,1)
  mov E,F
  jump Lregexp_repl_scan
Lregexp_repl_suffix:
  ld(T,R,24)
  cmp T,RegExpReplace
  ne 2f
  ld(A,R,112)
  ld(B,R,88)
  jump 1f
2:
  ld(A,K,88)
  ld(B,K,8)
  jump 1f
Lregexp_repl_prefix:
  ld(T,R,24)
  cmp T,RegExpReplace
  ne 2f
  ld(A,R,80)
  ld(B,R,104)
  jump 1f
2:
  ld(A,K,0)
  ld(B,K,80)
1:
  imm(H,1)
Lregexp_repl_emit:
  mov C,F
  plus(F,H)
  keep(F,R)
  keep(A,B)
  mov A,E
  mov B,C
  minus(B,1)
  invoke(Lregexp_join_bytes)
  take(A,B)
  invoke(Lregexp_join_slice)
  take(F,R)
  mov E,F
  jump Lregexp_repl_scan
Lregexp_repl_group:
  keep(E,F)
  keep(H,R)
  mov A,F
  plus(A,1)
  mov B,G
  invoke(Lregexp_bytes)
  ld(B,R,96)
  imm(C,At)
  invoke(Lbinary)
  imm(C,Tag)
  cmp A,C
  eq 1f
  imm(C,Template)
  invoke(Lunary)
1:
  take(H,R)
  take(E,F)
Lregexp_repl_text:
  mov B,F
  minus(B,1)
  plus(F,H)
  keep(F,A)
  mov A,E
  invoke(Lregexp_join_bytes)
  ld(A,SP,8)
  imm(C,Tag)
  cmp A,C
  eq 1f
  invoke(Lregexp_join_piece)
1:
  take(F,A)
  mov E,F
  jump Lregexp_repl_scan
Lregexp_repl_tail:
  mov A,E
  mov B,F
  invoke(Lregexp_join_bytes)
  ld(T,R,24)
  cmp T,RegExpReplace
  eq Lregexp_custom_replaced
  jump Lregexp_replaced

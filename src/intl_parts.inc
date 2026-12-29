// Build the output as a string or as parts.

  js_text Lintl_type,"type"
  js_text Lintl_numbering,"numberingSystem"
  js_text Lintl_literal,"literal"
  js_text Lintl_space," "
  js_text Lintl_nbsp," ",1
  js_text Lintl_comma_space,", "
  js_text Lintl_dot,"."
  js_text Lintl_colon,":"
.p2align 2

// R is the formatting frame. Emit the same fragments for both APIs.
Lintl_start:
  ld(B,S,HEAP)
  st(B,R,88)
  st(B,R,96)
  ret
Lintl_separator:
  addr(B,Lintl_literal)
Lintl_emit:
  imm(E,0)
Lintl_fragment:
  entry
  keep(G,H)
  ld(D,R,96)
  ld(H,R,64)
  ld(H,H,INTL_usage)
  mov F,S
  plus(F,SCRIPT_SIZE)
1:
  cmp D,F
  hs Lthrow_limit
  cmp A,E
  eq 2f
  byte(c,A,0)
  cmp C,0
  eq 2f
  cmp H,0
  eq 3f
  mov G,C
  minus(G,48)
  cmp G,9
  hi 3f
  byte(c,H,0)
  product G,C
  plus(G,H)
  keep(E,H)
  mov E,C
4:
  cmp D,F
  hs Lthrow_limit
  byte(c,G,1)
  put(c,D,0)
  plus(D,1)
  plus(G,1)
  minus(E,1)
  cmp E,0
  ne 4b
  take(E,H)
  plus(A,1)
  jump 1b
3:
  put(c,D,0)
  plus(A,1)
  plus(D,1)
  jump 1b
2:
  st(D,R,96)
  ld(A,R,80)
  cmp A,0
  eq 3f
  imm(C,0)
  put(c,D,0)
  plus(D,1)
  st(D,S,HEAP)
  ld(A,R,88)
  invoke(Lpool_string)
  st(A,R,88)
  keep(B,R)
  invoke(Lnew_object)
  take(A,R)
  imm(B,StrTag)
  bits(A,B)
  addr(B,Lintl_type)
  invoke(Ladd_property)
  ld(A,R,88)
  imm(B,StrTag)
  bits(A,B)
  addr(B,Ldata_key)
  invoke(Ladd_property)
  ld(A,R,72)
  cmp A,32
  ne 2f
  ld(A,R,120)
  imm(B,StrTag)
  bits(A,B)
  addr(B,Lintl_source)
  invoke(Ladd_property)
  jump 1f
2:
  ld(A,R,64)
  ld(A,A,8)
  cmp A,IntlRelative
  eq 2f
  cmp A,IntlDuration
  ne 1f
2:
  ld(A,R,120)
  cmp A,0
  eq 1f
  imm(B,StrTag)
  bits(A,B)
  addr(B,Lintl_unit)
  invoke(Ladd_property)
1:
  tag_object A,C
  ld(B,R,80)
  imm(C,91)
  invoke(Lbinary)
  invoke(Lintl_start)
3:
  take(G,H)
  leave

Lintl_finish:
  ld(A,R,80)
  cmp A,0
  ne Lintl_result
  ld(D,R,96)
  mov F,S
  plus(F,SCRIPT_SIZE)
  cmp D,F
  hs Lthrow_limit
  imm(C,0)
  put(c,D,0)
  plus(D,1)
  st(D,S,HEAP)
  ld(A,R,88)
  invoke(Lpool_string)
  imm(B,StrTag)
  bits(A,B)
Lintl_result:
  mov SP,R
  plus(SP,176)
  leave

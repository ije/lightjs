// Re-read the full spelling for doubles, separators, radix prefixes and BigInts.
Llex_decimal:
  entry
Llex_extended:
  ld(P,S,TOK_START)
  st(P,S,START)
  byte(k,P,0)
  plus(P,1)
  cmp K,48
  ne Lliteral_decimal
  byte(a,P,0)
  bits(A,32)
  imm(B,2)
  cmp A,98
  eq Lliteral_radix
  imm(B,8)
  cmp A,111
  eq Lliteral_radix
  imm(B,16)
  cmp A,120
  eq Lliteral_radix
  minus(A,48)
  cmp A,7
  hi Lliteral_decimal
  mov C,P
1:
  byte(a,C,0)
  minus(A,48)
  cmp A,9
  hi 2f
  cmp A,7
  hi Lliteral_decimal
  plus(C,1)
  jump 1b
2:
  imm(B,8)
  minus(P,1)
  jump Lliteral_radix
Lliteral_decimal:
  ld(A,S,START)
  invoke(Lread_decimal)
  mov P,B
  byte(c,P,0)
  cmp C,95
  eq Ldecimal_separators
  jump Lliteral_value

// Only separated literals need a compact spelling.
Ldecimal_separators:
  ld(P,S,START)
  byte(a,P,0)
  cmp A,48
  ne 1f
  byte(a,P,1)
  cmp A,95
  eq Lthrow_syntax_error
  minus(A,48)
  cmp A,9
  hi 1f
  // A legacy decimal takes separators only after its integer digits.
  mov C,P
9:
  plus(C,1)
  byte(a,C,0)
  cmp A,95
  eq Lthrow_syntax_error
  minus(A,48)
  cmp A,9
  ls 9b
1:
  ld(R,S,HEAP)
  mov D,R
  mov E,S
  plus(E,SCRIPT_SIZE)
  imm(F,0)
2:
  byte(a,P,0)
  mov C,A
  minus(C,48)
  cmp C,9
  ls 5f
  cmp A,95
  ne 3f
  byte(c,P,-1)
  minus(C,48)
  cmp C,9
  hi Lthrow_syntax_error
  plus(P,1)
  byte(a,P,0)
  mov C,A
  minus(C,48)
  cmp C,9
  hi Lthrow_syntax_error
  jump 5f
3:
  cmp A,46
  ne 4f
  cmp F,0
  ne 6f
  imm(F,1)
  jump 5f
4:
  mov C,A
  bits(C,32)
  cmp C,101
  ne 7f
  cmp F,2
  hs Lthrow_syntax_error
  imm(F,2)
  jump 5f
7:
  cmp A,43
  eq 8f
  cmp A,45
  ne 6f
8:
  byte(c,P,-1)
  bits(C,32)
  cmp C,101
  ne 6f
5:
  cmp D,E
  hs Lthrow_limit
  put(a,D,0)
  plus(D,1)
  plus(P,1)
  jump 2b
6:
  cmp D,E
  hs Lthrow_limit
  imm(A,0)
  put(a,D,0)
  keep(D,D)
  mov A,R
  invoke(Lread_decimal)
  take(C,D)
  cmp B,C
  ne Lthrow_syntax_error
  jump Lliteral_value

Lliteral_radix:
  plus(P,1)
  mov R,P
1:
  byte(a,P,0)
  cmp A,95
  ne 4f
  cmp P,R
  eq Lthrow_syntax_error
  ld(C,S,START)
  plus(C,2)
  cmp C,R
  ne Lthrow_syntax_error
  plus(P,1)
  byte(a,P,0)
4:
  mov C,A
  minus(A,48)
  cmp A,9
  ls 2f
  mov A,C
  bits(A,32)
  minus(A,97)
  cmp A,5
  hi 3f
  plus(A,10)
2:
  cmp A,B
  hs 3f
  plus(P,1)
  jump 1b
3:
  cmp P,R
  eq Lthrow_syntax_error
  byte(c,P,-1)
  cmp C,95
  eq Lthrow_syntax_error
  mov A,R
  mov F,B
  imm(E,95)
  invoke(Lradix_value)
Lliteral_value:
  byte(b,P,0)
  cmp B,110
  eq Lbigint_literal
Lnumber_token:
  byte(k,P,0)
  cmp K,128
  lo Llex_number_suffix
  st(A,S,TOK_VALUE)
  mov A,P
  invoke(Lspace_utf8)
  cmp B,0
  eq Lthrow_syntax_error
  imm(K,TOK_NUMBER)
  leave

// B is the start of the span just read by Ltemplate_tail.
Ltemplate_raw:
  entry
  mov E,P
  minus(E,1)
  cmp K,Template
  ne 1f
  minus(E,1)
1:
  ld(D,S,HEAP)
  mov A,D
  mov F,S
  plus(F,SCRIPT_SIZE)
2:
  cmp D,F
  hs Lthrow_limit
  cmp B,E
  hs 4f
  byte(c,B,0)
  plus(B,1)
  cmp C,13
  ne 3f
  imm(C,10)
  byte(g,B,0)
  cmp G,10
  ne 3f
  plus(B,1)
3:
  put(c,D,0)
  plus(D,1)
  jump 2b
4:
  imm(C,0)
  put(c,D,0)
  plus(D,1)
  st(D,S,HEAP)
  invoke(Ltext_own)
  imm(C,StrTag)
  bits(A,C)
  leave

// A = raw strings, B = cooked strings.
Ltemplate_pair:
  entry
  keep(A,B)
  invoke(Lfreeze_template)
  ld(A,SP,8)
  invoke(Lfreeze_template)
  take(A,B)
  addr(B,Lraw_key)
  invoke(Ladd_property)
  imm(E,0)
  st(E,D,24)
  leave

Lfreeze_template:
  entry
  mov R,A
  shlq(R,16)
  shrq(R,16)
  imm(B,40)
  invoke(Lallocate_object)
  imm(D,0)
  st(D,C,32)
  st(A,R,24)
  mov D,S
  plus(D,ARRAY_PROTO)
  imm(E,ObjTag)
  bits(D,E)
  st(D,C,PROTO)
  imm(D,1)
  st(D,C,NONEXT)
  ld(D,R,8)
  bits(D,FROZEN_FLAG)
  st(D,R,8)
  leave
Lraw_key:
  .asciz "raw"
.p2align 2

Ltemplate_tail:
  entry
  imm(K,96)
  ld(R,S,HEAP)
  mov D,R
  mov C,S
  plus(C,SCRIPT_SIZE)
Lstring_next:
1:
  byte(a,P,0)
  cmp A,0
  eq Lthrow_syntax_error
  cmp A,36
  ne 7f
  byte(b,P,1)
  cmp B,123
  ne 7f
  plus(P,2)
  imm(K,Template)
  jump 5f
7:
  cmp A,13
  ne 8f
  imm(A,10)
  byte(b,P,1)
  cmp B,10
  ne 8f
  plus(P,1)
8:
  plus(P,1)
  cmp A,96
  eq 5f
  cmp A,92
  ne 4f
  byte(a,P,0)
  cmp A,0
  eq Lthrow_syntax_error
  plus(P,1)
  cmp A,10
  eq 1b
  cmp A,13
  ne 2f
  byte(a,P,0)
  cmp A,10
  ne 1b
  plus(P,1)
  jump 1b
2:
  cmp A,226
  ne 3f
  byte(b,P,0)
  cmp B,128
  ne 4f
  byte(b,P,1)
  minus(B,168)
  cmp B,1
  hi 4f
  plus(P,2)
  jump 1b
3:
  cmp A,117
  eq Lescape_unicode
  cmp A,120
  eq Lescape_hex
  mov B,A
  minus(B,48)
  cmp B,9
  ls Lescape_decimal
  addr(B,Lescapes)
2:
  byte(e,B,0)
  cmp E,0
  eq 4f
  plus(B,2)
  cmp E,A
  ne 2b
  byte(a,B,-1)
4:
  cmp A,237
  eq Lescape_surrogate
  cmp D,C
  hs Lthrow_limit
  put(a,D,0)
  plus(D,1)
  jump 1b
5:
  cmp D,C
  hs Lthrow_limit
  imm(A,0)
  put(a,D,0)
  plus(D,1)
  st(D,S,HEAP)
  mov A,R
  invoke(Ltext_own)
  imm(B,StrTag)
  bits(A,B)
  st(A,S,TOK_VALUE)
Ltemplate_done:
  leave

Lescape_surrogate:
  surrogate_tail P
  jump Lescape_encode
Lescape_decimal:
  jnz(B,Lbad_template)
  byte(e,P,0)
  minus(E,48)
  cmp E,9
  ls Lbad_template
  imm(A,0)
  jump Lescape_encode
Lescape_hex:
  imm(B,2)
  jump Lescape_digits
Lescape_unicode:
  imm(B,4)
  byte(a,P,0)
  cmp A,123
  ne Lescape_digits
  plus(P,1)
  imm(B,0)
  byte(a,P,0)
  cmp A,125
  eq Lbad_template
Lescape_digits:
  imm(A,0)
1:
  byte(e,P,0)
  plus(P,1)
  cmp B,0
  ne 2f
  cmp E,125
  eq Lescape_encode
2:
  minus(E,48)
  cmp E,9
  ls 3f
  plus(E,48)
  bits(E,32)
  minus(E,97)
  cmp E,5
  hi Lbad_digit
  plus(E,10)
3:
  shlq(A,4)
  bits(A,E)
  imm(F,0x110000)
  cmp A,F
  hs Lbad_template
  cmp B,0
  eq 1b
  minus(B,1)
  cmp B,0
  ne 1b
Lescape_encode:
  invoke(Lencode_utf8)
  jump Lstring_next

// Tagged templates keep invalid escapes in raw text and cook to undefined.
Lbad_digit:
  minus(P,1)
Lbad_template:
  imm(A,Tag)
  st(A,S,TOK_VALUE)
1:
  byte(a,P,0)
  plus(P,1)
  cmp A,0
  eq Lthrow_syntax_error
  cmp A,96
  eq Ltemplate_done
  cmp A,92
  ne 2f
  byte(a,P,0)
  cmp A,0
  eq Lthrow_syntax_error
  plus(P,1)
  jump 1b
2:
  cmp A,36
  ne 1b
  byte(a,P,0)
  cmp A,123
  ne 1b
  plus(P,1)
  imm(K,Template)
  leave

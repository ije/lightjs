// RegExp.escape.

  js_text Lregexp_hex_digits,"0123456789abcdef"
  js_text Lregexp_punctuators,",-=<>#&!%:;@~'`\" "
  js_text Lregexp_short_escapes,"tnvfr"
.p2align 2

// RegExp.escape uses hex for a leading ASCII alphanumeric so a preceding
// decimal or hexadecimal escape cannot consume the first character.
Lregexp_escape_text:
  entry
  cmp F,0
  eq Lthrow_string_argument
  ld(A,D,-16)
  imm(B,StrTag)
  cmp A,B
  lo Lthrow_string_argument
  imm(B,ArrTag)
  cmp A,B
  hs Lthrow_string_argument
  invoke(Lstring_units)
  // The decoded input is scratch. Release it with the result.
  keep(A,A)
  mov F,A
  mov H,B
  ld(R,S,HEAP)
  mov D,R
  mov C,S
  plus(C,SCRIPT_SIZE)
  minus(C,8)
Lregexp_escape_next:
  cmp D,C
  hi Lthrow_limit
  cmp H,0
  eq Lregexp_escape_end
  rx_unit(a,F)
  plus(F,2)
  minus(H,1)
  cmp A,128
  hs Lregexp_escape_wide
  cmp D,R
  ne 1f
  mov B,A
  minus(B,48)
  cmp B,9
  ls Lregexp_escape_byte
  mov B,A
  bits(B,32)
  minus(B,97)
  cmp B,25
  ls Lregexp_escape_byte
1:
  mov B,A
  minus(B,9)
  cmp B,4
  hi 2f
  addr(E,Lregexp_short_escapes)
  plus(E,B)
  byte(a,E,0)
  jump Lregexp_escape_slash
2:
  addr(E,Lregexp_syntax_chars)
1:
  byte(b,E,0)
  cmp B,0
  eq 2f
  cmp A,B
  eq Lregexp_escape_slash
  plus(E,1)
  jump 1b
2:
  addr(E,Lregexp_punctuators)
1:
  byte(b,E,0)
  cmp B,0
  eq Lregexp_escape_plain
  cmp A,B
  eq Lregexp_escape_byte
  plus(E,1)
  jump 1b
Lregexp_escape_slash:
  imm(B,92)
  put(b,D,0)
  plus(D,1)
Lregexp_escape_plain:
  invoke(Lencode_utf8)
  jump Lregexp_escape_next
Lregexp_escape_wide:
  mov B,A
  shrq(B,10)
  cmp B,55
  eq Lregexp_escape_unit
  cmp B,54
  ne 1f
  cmp H,0
  eq Lregexp_escape_unit
  rx_unit(b,F)
  shrq(B,10)
  cmp B,55
  ne Lregexp_escape_unit
  invoke(Lencode_utf8)
  rx_unit(a,F)
  plus(F,2)
  minus(H,1)
  jump Lregexp_escape_plain
1:
  keep(A,C)
  invoke(Lregexp_whitespace)
  cmp A,0
  take(A,C)
  eq Lregexp_escape_plain
  cmp A,256
  lo Lregexp_escape_byte
Lregexp_escape_unit:
  imm(B,117)
  imm(E,4)
  jump 1f
Lregexp_escape_byte:
  imm(B,120)
  imm(E,2)
1:
  imm(G,92)
  put(g,D,0)
  put(b,D,1)
  plus(D,2)
  plus(D,E)
  mov B,D
1:
  mov G,A
  mask(G,15)
  mov T,G
  addr(G,Lregexp_hex_digits)
  plus(G,T)
  byte(g,G,0)
  minus(B,1)
  put(g,B,0)
  shrq(A,4)
  minus(E,1)
  cmp E,0
  ne 1b
  jump Lregexp_escape_next
Lregexp_escape_end:
  imm(A,0)
  put(a,D,0)
  plus(D,1)
  st(D,S,HEAP)
  mov A,R
  take(B,C)
  jump Lreturn_pooled_scratch

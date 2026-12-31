// The parser leaves P at the offending byte. Only string decoding reads
// one byte ahead.
Ljson_bad_string:
  minus(P,1)
  jz(A,Ljson_unterminated)
  jump Ljson_control
Ljson_bad_escape:
  minus(P,1)
  jz(A,Ljson_invalid)
  jump Ljson_escape
Ljson_bad_unicode:
  minus(P,1)
  jump Ljson_unicode
Ljson_no_digit:
  cmp A,45
  ne Ljson_invalid
  jump Ljson_minus
Ljson_no_digits:
  byte(a,P,-1)
  cmp A,46
  eq Ljson_fraction
  jump Ljson_exponent

.macro json_reason name,string
Ljson_\name:
  addr(D,1f)
  jump Ljson_error
1: .asciz "\string in"
.p2align 2
.endm
  json_reason unterminated,"Unterminated string"
  json_reason control,"Bad control character in string literal"
  json_reason escape,"Bad escaped character"
  json_reason unicode,"Bad Unicode escape"
  json_reason minus,"No number after minus sign"
  json_reason bad_zero,"Unexpected number"
  json_reason fraction,"Unterminated fractional number"
  json_reason exponent,"Exponent part is missing a number"
  json_reason bad_first_key,"Expected property name or '}'"
  json_reason bad_key,"Expected double-quoted property name"
  json_reason bad_colon,"Expected ':' after property name"
  json_reason bad_member,"Expected ',' or '}' after property value"
  json_reason bad_element,"Expected ',' or ']' after array element"
.purgem json_reason

Ljson_trailing:
  addr(D,1f)
  jump Ljson_error
1: .asciz "Unexpected non-whitespace character after"
  js_text Ljson_raw_error,"Invalid value for JSON.rawJSON"
  js_text Ljson_end_error,"Unexpected end of JSON input"
Ljson_at: .asciz "\4A JSON at position \6B (line \6C column \6D)"
Ljson_token_start: .asciz "Unexpected token '"
Ljson_token_end: .asciz "', "
Ljson_dots: .asciz "..."
Ljson_not_valid: .asciz " is not valid JSON"
.p2align 2

Ljson_bad_raw:
  addr(A,Ljson_raw_error)
  jump Ljson_raise
Ljson_invalid:
  imm(D,0)
Ljson_error:
  ld(B,S,MODULE_CURRENT)
  jz(B,1f)
  addr(C,Ltext_json_module_text)
  jump Lresolution_text
1:
  ld(J,S,JSON_SOURCE)
  jz(D,Ljson_unexpected)
  // Count UTF-16 units, treating CRLF as one line break.
  imm(E,0)
  imm(F,1)
  imm(G,1)
2:
  cmp J,P
  hs 5f
  byte(a,J,0)
  plus(J,1)
  mov B,A
  mask(B,192)
  cmp B,128
  eq 2b
  plus(E,1)
  plus(G,1)
  cmp A,240
  lo 3f
  plus(E,1)
  plus(G,1)
  jump 2b
3:
  cmp A,10
  eq 4f
  cmp A,13
  ne 2b
  byte(a,J,0)
  cmp A,10
  eq 2b
4:
  plus(F,1)
  imm(G,1)
  jump 2b
5:
  keep(F,G)
  keep(D,E)
  addr(A,Ljson_at)
  mov B,SP
  invoke(Lerror_message)
Ljson_raise:
  imm(B,SyntaxErr)
  jump Lraise_error

// Show the token and up to ten units on either side. Keep pairs whole.
Ljson_unexpected:
  byte(b,P,0)
  addr(A,Ljson_end_error)
  jz(B,Ljson_raise)
  mov R,P
  minus(SP,256)
  mov P,SP
  .irp word,undefined,nan_key,infinity_text,object_text
    mov A,J
    addr(B,L\word)
    system(strcmp)
    jz(A,Ljson_quote_source)
  .endr
  addr(A,Ljson_token_start)
  invoke(Ltext_put)
  mov A,R
  imm(E,1)
  invoke(Ltext_advance)
  mov C,A
  minus(C,R)
  mov A,R
  invoke(Ltext_add)
  addr(A,Ljson_token_end)
  invoke(Ltext_put)
Ljson_quote_source:
  // Module text has no STR_COUNTS. More than 60 bytes always exceed
  // 20 UTF-16 units, so a bad first token need not scan the whole input.
  mov A,R
  imm(B,61)
  system(strnlen)
  mov H,A
  plus(H,R)
  mov B,A
  mov A,R
  invoke(Ltext_counts)
  text_units F,B
  mov D,R
  minus(D,J)
  cmp D,60
  hi 4f
  mov A,J
  mov B,D
  invoke(Ltext_counts)
  text_units D,B
  mov C,F
  plus(C,D)
  cmp C,20
  ls 2f
4:
  cmp F,10
  ls 1f
  mov A,R
  imm(E,10)
  invoke(Ltext_advance)
  mov H,A
1:
  cmp D,10
  ls 2f
  mov A,R
  imm(E,10)
  invoke(Ltext_retreat)
  cmp A,J
  eq 2f
  mov J,A
  addr(A,Ljson_dots)
  invoke(Ltext_put)
2:
  imm(B,34)
  put(b,P,0)
  plus(P,1)
  mov A,J
  mov C,H
  minus(C,J)
  invoke(Ltext_add)
  imm(B,34)
  put(b,P,0)
  plus(P,1)
  byte(b,H,0)
  jz(B,3f)
  addr(A,Ljson_dots)
  invoke(Ltext_put)
3:
  addr(A,Ljson_not_valid)
  invoke(Ltext_put)
  imm(B,0)
  put(b,P,0)
  mov B,SP
  mov C,P
  minus(C,B)
  plus(C,1)
  invoke(Lerror_copy)
  jump Ljson_raise

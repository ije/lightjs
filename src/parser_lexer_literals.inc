// Number and string literals.

Llex_number:
  entry
  cmp K,48
  ne 1f
  byte(b,P,1)
  bits(B,32)
  cmp B,120
  eq Llex_hex
  cmp B,98
  eq Llex_extended
  cmp B,111
  eq Llex_extended
  minus(B,48)
  cmp B,9
  hi 1f
  // A legacy numeric literal is forbidden in strict code, including
  // the token already read just past a use strict directive.
  ld(B,S,PARSE_FN)
  ld(C,B,FUNC_FLAGS)
  bits(C,FUNC_FLAG_ESCAPE)
  st(C,B,FUNC_FLAGS)
  mask(C,FUNC_FLAG_STRICT)
  jnz(C,Lreject_octal)
  jump Llex_extended
1:
  mov A,K
  minus(A,48)
  mov D,P
2:
  plus(P,1)
  byte(k,P,0)
  mov B,K
  minus(B,48)
  cmp B,9
  hi 3f
#ifdef __aarch64__
  add A,A,A,lsl 2
  add A,B,A,lsl 1
#else
  lea A,[A+A*4]
  lea A,[B+A*2]
#endif
  jump 2b
3:
  plus(D,15)
  cmp P,D
  hi Llex_extended
  cmp K,46
  eq Llex_extended
  mov B,K
  bits(B,32)
  cmp B,101
  eq Llex_extended
  to_double A
Llex_number_end:
  byte(k,P,0)
  cmp K,110
  eq Llex_extended
  cmp K,95
  eq Llex_extended
Llex_number_suffix:
  // No identifier may follow a number.
  addr(B,Llex_class)
  byte(b,B,K)
  cmp B,3
  eq Lreject_illegal
  cmp B,4
  eq Lreject_illegal
  cmp K,92
  eq Lreject_illegal
  st(A,S,TOK_VALUE)
  imm(K,TOK_NUMBER)
  leave
Llex_hex:
  plus(P,2)
  imm(A,0)
  imm(D,0)
1:
  byte(k,P,0)
  mov B,K
  minus(B,48)
  cmp B,9
  ls 2f
  mov B,K
  bits(B,32)
  minus(B,97)
  cmp B,5
  hi 3f
  plus(B,10)
2:
  shlq(A,4)
  plus(A,B)
  plus(D,1)
  plus(P,1)
  jump 1b
3:
  cmp D,0
  eq Lreject_illegal
  cmp D,13
  hi Llex_extended
  to_double A
  jump Llex_number_end

// A hexadecimal digit at P into B. Advances P.
Llex_hex_digit:
  byte(b,P,0)
  plus(P,1)
  mov C,B
  minus(C,48)
  cmp C,9
  ls 1f
  mov C,B
  bits(C,32)
  minus(C,97)
  cmp C,5
  hi Lreject_unicode
  plus(C,10)
1:
  mov B,C
  ret

// A braced Unicode escape permits any number of leading zeros.
Llex_braced_codepoint:
  entry
  plus(P,1)
  imm(A,0)
1:
  invoke(Llex_hex_digit)
  shlq(A,4)
  plus(A,B)
  imm(B,0x110000)
  cmp A,B
  hs Lreject_code_point_escape
  byte(b,P,0)
  cmp B,125
  ne 1b
  plus(P,1)
  leave

Llex_string:
  entry
  mov R,K
  plus(P,1)
  mov C,P
1:
  byte(a,P,0)
  cmp A,R
  eq 2f
  cmp A,92
  eq 4f
  cmp A,10
  eq Lreject_illegal
  cmp A,13
  eq Lreject_illegal
  cmp A,0
  eq Lreject_illegal
  plus(P,1)
  jump 1b
2:
  mov F,P
  plus(P,1)
Llex_string_intern:
  cmp C,F
  eq 9f
  imm(A,0)
  invoke(Lintern_name)
  jump 8f
9:
  addr(A,Lempty)
8:
  imm(B,StrTag)
  bits(A,B)
  st(A,S,TOK_VALUE)
  imm(K,TOK_STRING)
  leave
4:
  // Decode escapes into the scratch space past the arena end, then intern
  // the result. New nodes rely on cleared arena memory.
  ld(D,S,ARENA_END)
  mov B,D
  imm(E,ARENA_SCRATCH-16)
  plus(B,E)
  mov E,P
  minus(E,C)
  plus(E,D)
  cmp E,B
  hs Lcompile_limit
5:
  cmp C,P
  eq Llex_string_decode
  byte(a,C,0)
  put(a,D,0)
  plus(C,1)
  plus(D,1)
  jump 5b
Llex_string_decode:
  ld(B,S,ARENA_END)
  imm(E,ARENA_SCRATCH-16)
  plus(B,E)
  cmp D,B
  hs Lcompile_limit
  byte(a,P,0)
  plus(P,1)
  cmp A,R
  eq Llex_string_decoded
  cmp A,10
  eq Lreject_illegal
  cmp A,13
  eq Lreject_illegal
  cmp A,0
  eq Lreject_illegal
  cmp A,92
  ne Llex_string_raw
  byte(a,P,0)
  jz(A,Lreject_illegal)
  plus(P,1)
  cmp A,110
  ne 61f
  imm(A,10)
  jump Llex_string_byte
61:
  cmp A,116
  ne 61f
  imm(A,9)
  jump Llex_string_byte
61:
  cmp A,114
  ne 61f
  imm(A,13)
  jump Llex_string_byte
61:
  cmp A,98
  ne 61f
  imm(A,8)
  jump Llex_string_byte
61:
  cmp A,102
  ne 61f
  imm(A,12)
  jump Llex_string_byte
61:
  cmp A,118
  ne 61f
  imm(A,11)
  jump Llex_string_byte
61:
  cmp A,10
  eq Llex_string_decode
  cmp A,13
  ne 61f
  byte(a,P,0)
  cmp A,10
  ne Llex_string_decode
  plus(P,1)
  jump Llex_string_decode
61:
  cmp A,48
  ne 61f
  byte(a,P,0)
  minus(A,48)
  cmp A,9
  ls 68f
  imm(A,0)
  jump Llex_string_codepoint
68:
  // Legacy octal escapes and \8 \9 in sloppy code.
  ld(C,S,PARSE_FN)
  ld(B,C,FUNC_FLAGS)
  bits(B,FUNC_FLAG_ESCAPE)
  st(B,C,FUNC_FLAGS)
  mask(B,FUNC_FLAG_STRICT)
  jnz(B,Lreject_octal_escape)
  byte(a,P,-1)
  minus(A,48)
  cmp A,7
  hi 69f
  byte(b,P,0)
  minus(B,48)
  cmp B,7
  hi Llex_string_codepoint
  plus(P,1)
  shlq(A,3)
  plus(A,B)
  cmp A,32
  hs Llex_string_codepoint
  byte(b,P,0)
  minus(B,48)
  cmp B,7
  hi Llex_string_codepoint
  plus(P,1)
  shlq(A,3)
  plus(A,B)
  jump Llex_string_codepoint
69:
  plus(A,48)
  jump Llex_string_byte
61:
  cmp A,120
  ne 61f
  invoke(Llex_hex_digit)
  mov A,B
  shlq(A,4)
  invoke(Llex_hex_digit)
  plus(A,B)
  jump Llex_string_codepoint
61:
  cmp A,117
  ne 61f
  imm(A,0)
  imm(G,4)
  byte(b,P,0)
  cmp B,123
  ne 63f
  invoke(Llex_braced_codepoint)
  jump Llex_string_codepoint
63:
  invoke(Llex_hex_digit)
  shlq(A,4)
  plus(A,B)
  minus(G,1)
  cmp G,0
  ne 63b
  jump Llex_string_codepoint
61:
  cmp A,49
  lo Llex_string_byte
  cmp A,57
  ls 68b
  // Escaped LS and PS continue the line. Other UTF-8 bytes copy as-is.
  cmp A,226
  ne Llex_string_raw
  byte(b,P,0)
  cmp B,128
  ne Llex_string_byte
  byte(b,P,1)
  minus(B,168)
  cmp B,1
  hi Llex_string_byte
  plus(P,2)
  jump Llex_string_decode
Llex_string_raw:
  cmp A,237
  ne Llex_string_byte
  surrogate_tail P
  jump Llex_string_codepoint
Llex_string_byte:
  put(a,D,0)
  plus(D,1)
  jump Llex_string_decode
Llex_string_codepoint:
  // Encode a code point as WTF-8. U+0000 is C0 80 and an escaped
  // surrogate pair joins into one character.
  keep(R,R)
  ld(R,S,ARENA_END)
  mov C,R
  imm(E,ARENA_SCRATCH)
  plus(C,E)
  invoke(Lencode_utf8)
  take(R,C)
  jump Llex_string_decode
Llex_string_decoded:
  ld(C,S,ARENA_END)
  mov F,D
  jump Llex_string_intern

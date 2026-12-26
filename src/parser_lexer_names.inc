// Identifiers, keywords and name interning.

// An identifier or keyword. TOK_VALUE is its name entry.
Llex_name:
  entry
  imm(R,0)
  addr(B,Llex_class)
  cmp K,128
  hs Llex_unicode
  cmp K,92
  eq Llex_unicode
  jump 1f
Llex_ascii_name:
  entry
  imm(R,0)
1:
#ifdef __aarch64__
  add w23,w23,w23,lsl 8
  add w23,w23,w20
  ldrb w20,[P,1]!
  ldrb w0,[B,K]
#else
  imul dr,dr,257
  add dr,dk
  plus(P,1)
  byte(k,P,0)
  byte(a,B,K)
#endif
  minus(A,3)
  cmp A,1
  ls 1b
  cmp K,128
  hs Llex_unicode
  cmp K,92
  eq Llex_unicode
  ld(C,S,TOK_START)
  mov F,P
  invoke(Llex_name_entry)
  st(A,S,TOK_VALUE)
  ld32(k,A,NAME_TOKEN)
  cmp K,TOK_LET
  eq Llex_identifier
  cmp K,TOK_YIELD
  lo 9f
  imm(R,0)
  jump Llex_contextual
9:
  leave

// Escapes and non-ASCII characters: decode the name into the arena first.
// R is 1 once an escape was seen.
.macro lex_name_continue
  ld(B,S,ARENA_END)
  cmp D,B
  eq Lreject_illegal
  plus(B,1)
  cmp D,B
  ne 990f
  byte(b,B,-1)
  cmp B,35
  eq Lreject_illegal
990:
.endm
Llex_unicode:
  ld(C,S,TOK_START)
  ld(D,S,ARENA_END)
  mov B,P
  minus(B,C)
  imm(E,ARENA_SCRATCH-4)
  cmp B,E
  hs Lcompile_limit
  imm(R,0)
1:
  cmp C,P
  hs Llex_unicode_next
  byte(a,C,0)
  put(a,D,0)
  plus(C,1)
  plus(D,1)
  jump 1b
Llex_unicode_next:
  ld(B,S,ARENA_END)
  imm(E,ARENA_SCRATCH-4)
  plus(B,E)
  cmp D,B
  hs Lcompile_limit
  byte(a,P,0)
  imm(H,0)
  cmp A,92
  eq 4f
  cmp A,128
  hs 5f
  addr(B,Llex_class)
  plus(B,A)
  byte(b,B,0)
  cmp B,3
  eq 3f
  cmp B,4
  ne Llex_unicode_end
  lex_name_continue
3:
  put(a,D,0)
  plus(D,1)
  plus(P,1)
  jump Llex_unicode_next
4:
  // \uXXXX or \u{X...}
  byte(a,P,1)
  cmp A,117
  ne Lreject_illegal
  plus(P,2)
  imm(R,1)
  imm(A,0)
  byte(b,P,0)
  cmp B,123
  eq 41f
  imm(G,4)
40:
  invoke(Llex_hex_digit)
  shlq(A,4)
  plus(A,B)
  minus(G,1)
  jnz(G,40b)
  jump 6f
41:
  invoke(Llex_braced_codepoint)
  jump 6f
5:
  // A UTF-8 sequence of H bytes. Decode its code point.
  imm(H,2)
  mov B,A
  mask(A,31)
  cmp B,224
  lo 51f
  imm(H,3)
  mask(A,15)
  cmp B,240
  lo 51f
  imm(H,4)
  mask(A,7)
51:
  imm(G,1)
52:
  mov B,P
  plus(B,G)
  byte(b,B,0)
  minus(B,128)
  cmp B,63
  hi Lreject_illegal
  shlq(A,6)
  bits(A,B)
  plus(G,1)
  cmp G,H
  lo 52b
6:
  // A = code point, H = its source bytes or 0 for an escape.
  cmp A,128
  hs 61f
  jnz(H,Lreject_unicode)
  addr(B,Llex_class)
  plus(B,A)
  byte(b,B,0)
  cmp B,3
  eq 62f
  cmp B,4
  ne Lreject_unicode
  lex_name_continue
62:
  put(a,D,0)
  plus(D,1)
  jump Llex_unicode_next
61:
  imm(B,0x110000)
  cmp A,B
  hs Lreject_code_point_escape
  keep(A,D)
  keep(H,R)
  invoke(Lidentifier_class)
  take(H,R)
  take(A,D)
  cmp B,0
  ne 63f
  // Not part of a name: an escape is an error, a character ends it.
  jz(H,Lreject_unicode)
  jump Llex_unicode_end
63:
  cmp B,2
  eq 64f
  lex_name_continue
64:
  jz(H,65f)
  // Copy the source bytes.
  byte(b,P,0)
  put(b,D,0)
  plus(P,1)
  plus(D,1)
  minus(H,1)
  jnz(H,64b)
  jump Llex_unicode_next
65:
  keep(R,R)
  ld(R,S,ARENA_END)
  mov C,R
  imm(E,ARENA_SCRATCH)
  plus(C,E)
  invoke(Lencode_utf8)
  take(R,C)
  jump Llex_unicode_next
Llex_unicode_end:
  ld(B,S,ARENA_END)
  cmp D,B
  eq Lreject_illegal
  // The hash of the decoded name.
  keep(R,R)
  ld(C,S,ARENA_END)
  mov F,D
  imm(R,0)
9:
  byte(a,C,0)
  mov B,R
  shlq(B,8)
  plus(R,B)
  plus(R,A)
  plus(C,1)
  cmp C,F
  lo 9b
  ld(C,S,ARENA_END)
  invoke(Llex_name_entry)
  st(A,S,TOK_VALUE)
  ld32(k,A,NAME_TOKEN)
  take(R,B)
Llex_contextual:
  cmp K,TOK_LET
  eq 4f
  cmp K,TOK_AWAIT
  ne 1f
  ld(B,S,MODULE_CURRENT)
  jz(B,11f)
  ld(C,S,EVAL_SITE)
  jz(C,2f)
11:
  imm(C,FUNC_FLAG_ASYNC)
  bits(C,FUNC_FLAG_STATIC_BLOCK)
  jump 3f
1:
  cmp K,TOK_YIELD
  ne 2f
  imm(C,FUNC_FLAG_GENERATOR)
3:
  ld(B,S,PARSE_FN)
  jz(B,4f)
31:
  ld(D,B,FUNC_FLAGS)
  mov E,D
  mask(E,C)
  jnz(E,2f)
  // An arrow head retains the outer Yield and Await parameters.
  imm(E,FUNC_FLAG_ARROW)
  bits(E,FUNC_FLAG_PARAMETERS)
  mask(D,E)
  cmp D,E
  ne 4f
  ld(B,B,FUNC_PARENT)
  jnz(B,31b)
4:
Llex_identifier:
  imm(K,TOK_NAME)
  leave
2:
  // An escaped reserved word remains valid as a property name.
  jz(R,9f)
  cmp K,TOK_NAME
  eq 9f
  imm(K,TOK_UNSUPPORTED)
9:
  leave

// The name entry of the text C..F with hash R in A.
Llex_name_entry:
  entry
  shlq(R,32)
  shrq(R,32)
  mov D,F
  minus(D,C)
  ld(E,S,PARSE_NAMES)
  // Spread numbered names, whose hashes are nearly consecutive.
  mov F,R
  calendar_const H,0x9e3779b1
  product F,H
  shrq(F,20)
  ld32(h,S,NAME_MASK)
2:
  mask(F,H)
  mov G,F
  shlq(G,3)
  plus(G,E)
  ld(A,G,0)
  jz(A,5f)
  ld32(b,A,NAME_HASH)
  cmp B,R
  ne 4f
  ld32(b,A,NAME_LENGTH)
  cmp B,D
  ne 4f
  // Base 257 holds up to four UTF-8 bytes exactly in 32 bits.
  cmp D,4
  ls 7f
  ld(H,A,NAME_KEY)
  mov T,C
  // Compare the two ends of a short identifier without reading past it.
  cmp D,8
  hi 30f
  ld32(b,H,0)
  ld32(k,T,0)
  cmp B,K
  ne 41f
  plus(H,D)
  plus(T,D)
  ld32(b,H,-4)
  ld32(k,T,-4)
  cmp B,K
  eq 7f
  jump 41f
30:
#ifdef __aarch64__
  mov x9,D
31:
  cmp x9,8
  lo 32f
  ldr B,[H],8
  ldr K,[T],8
  cmp B,K
  ne 41f
  sub x9,x9,8
  b 31b
32:
  cbz x9,7f
#endif
3:
  byte(b,H,0)
  cmp B,0
  eq 7f
  byte(k,T,0)
  cmp B,K
  ne 41f
  plus(H,1)
  plus(T,1)
  jump 3b
41:
  ld32(h,S,NAME_MASK)
4:
  plus(F,1)
  jump 2b
5:
  // A new name. Share its text with the property keys of the runtime.
  ld32(a,S,NAME_LEFT)
  minus(A,1)
  st32(a,S,NAME_LEFT)
  // Keywords already have permanent, NUL-terminated storage.
  addr(B,Llex_keyword_list)
  cmp C,B
  lo 51f
  addr(B,Llex_keywords)
  cmp C,B
  hs 51f
  mov B,C
  jump 6f
51:
  keep(G,D)
  mov F,C
  plus(F,D)
  imm(A,1)
  invoke(Lintern_name)
  take(G,D)
  mov B,A
6:
  parse_alloc NAME_SIZE
  st(B,A,NAME_KEY)
  st32(r,A,NAME_HASH)
  st32(d,A,NAME_LENGTH)
  imm(B,TOK_NAME)
  st32(b,A,NAME_TOKEN)
  st(A,G,0)
  ld32(b,S,NAME_LEFT)
  jnz(B,7f)
  // Half full: move the entries to a table of twice the size.
  ld32(h,S,NAME_MASK)
  plus(H,1)
  st32(h,S,NAME_LEFT)
  ld(C,S,PARSE_NAMES)
  mov D,H
  shlq(D,3)
  plus(D,C)
  mov E,J
  mov F,H
  shlq(F,4)
  plus(J,F)
  ld(F,S,ARENA_END)
  cmp J,F
  hs Lcompile_limit
  st(E,S,PARSE_NAMES)
  shlq(H,1)
  minus(H,1)
  st32(h,S,NAME_MASK)
8:
  ld(R,C,0)
  jz(R,10f)
  ld32(b,R,NAME_HASH)
  calendar_const F,0x9e3779b1
  product F,B
  shrq(F,20)
9:
  mask(F,H)
  mov G,F
  shlq(G,3)
  plus(G,E)
  plus(F,1)
  ld(B,G,0)
  jnz(B,9b)
  st(R,G,0)
10:
  plus(C,8)
  cmp C,D
  lo 8b
7:
  leave

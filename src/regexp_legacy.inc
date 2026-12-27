Lregexp_compile_name: .asciz "compile"
Lregexp_legacy_names:
  .byte 0
  .asciz "input"
  .byte 0
  .asciz "$_"
  .byte 1
  .asciz "lastMatch"
  .byte 1
  .asciz "$&"
  .byte 2
  .asciz "lastParen"
  .byte 2
  .asciz "$+"
  .byte 3
  .asciz "leftContext"
  .byte 3
  .asciz "$\140"
  .byte 4
  .asciz "rightContext"
  .byte 4
  .asciz "$'"
  .byte 5
  .asciz "$1"
  .byte 6
  .asciz "$2"
  .byte 7
  .asciz "$3"
  .byte 8
  .asciz "$4"
  .byte 9
  .asciz "$5"
  .byte 10
  .asciz "$6"
  .byte 11
  .asciz "$7"
  .byte 12
  .asciz "$8"
  .byte 13
  .asciz "$9"
  .byte 255
.p2align 2
Lregexp_legacy_init:
  entry
  addr(G,Lregexp_legacy_names)
1:
  byte(h,G,0)
  plus(G,1)
  cmp H,255
  eq 3f
  literal Tag+NativeRef+RegExpInput
  plus(A,H)
  mov B,G
  invoke(Ladd_property)
  imm(E,ACCESSOR+CONFIG)
  st(E,D,24)
  cmp H,0
  ne 2f
  literal Tag+NativeRef+RegExpInput-1
  st(A,D,32)
2:
  invoke(Lskip_name)
  jump 1b
3:
  leave

Lregexp_recompile:
  regexp_is A,B,E,Lthrow_regexp_receiver
  mov R,B
  ld(E,R,PROTO)
  mov B,S
  plus(B,REGEXP_PROTO)
  imm(C,ObjTag)
  bits(B,C)
  cmp B,E
  ne Lthrow_regexp_receiver
  imm(A,Tag)
  mov B,A
  cmp F,0
  eq 1f
  ld(A,D,-16)
  cmp F,2
  lo 1f
  ld(B,D,-32)
1:
  regexp_is A,D,E,2f
  imm(A,Tag)
  cmp B,A
  ne Lthrow_regexp_pattern
  ld(A,D,32)
  jump 3f
2:
  keep(B,R)
  invoke(Lregexp_optional_text)
  take(B,R)
  keep(A,R)
  mov A,B
  invoke(Lregexp_optional_text)
  mov B,A
  take(A,R)
  imm(C,0)
  invoke(Lregexp_compile)
3:
  st(A,R,32)
  ld(D,R,40)
  ld(E,D,24)
  mask(E,WRITABLE)
  cmp E,0
  eq Lthrow_last_index
  imm(A,0)
  st(A,D,16)
  tag_object A,R
  leave

// Save only spans into the original immutable string. The hot test()
// path can still release the UTF-16 scratch buffer after a match.
Lregexp_remember:
  ld(B,K,40)
  ld(B,B,8)
  mask(B,REGEXP_QUOTED)
  cmp B,0
  ne 3f
  ld(B,S,REGEXP_STATE)
  cmp B,0
  eq 3f
  ld(A,K,48)
  st(A,B,0)
  st(A,B,8)
  ld(C,K,0)
  ld(D,K,32)
  st(D,B,16)
  mov E,K
  plus(E,80)
  plus(B,24)
  mov F,D
  shlq(F,4)
  plus(F,E)
#ifdef __aarch64__
  // Keep the match, the first nine captures and the last capture.
  add T,E,144
  cmp F,T
  csel G,F,T,LS
1:
  ldp A,H,[E],16
  cmp A,0
  csel D,C,xzr,NE
  sub A,A,D
  sub H,H,D
  stp A,H,[B],16
  cmp E,G
  ls 1b
  cmp G,F
  eq 3f
  mov E,F
  mov G,F
  b 1b
#else
  imm(G,10)
1:
  ld(A,E,0)
  ld(H,E,8)
  cmp A,0
  eq 2f
  minus(A,C)
  minus(H,C)
2:
  st(A,B,0)
  st(H,B,8)
  plus(E,16)
  plus(B,16)
  minus(G,1)
  cmp G,0
  ne 2f
  cmp D,9
  ls 3f
  mov E,F
  imm(D,0)
  imm(G,1)
  jump 1b
2:
  cmp E,F
  ls 1b
#endif
3:
  ret

Lregexp_legacy:
  entry
  cmp C,RegExpCompile
  eq Lregexp_recompile
  tagged B,NativeRef+RegExpCtor
  cmp A,B
  ne Lthrow_regexp_receiver
  ld(R,S,REGEXP_STATE)
  cmp C,RegExpInput
  hi 2f
  eq 1f
  imm(A,Tag)
  cmp F,0
  eq 1f
  ld(A,D,-16)
  jump 3f
1:
  cmp C,RegExpInput
  ne 3f
  ld(A,R,8)
  cmp A,0
  eq Lregexp_legacy_empty
  leave
3:
  imm(C,Template)
  invoke(Lunary)
  st(A,R,8)
  jump Lreturn_undefined
2:
  minus(C,RegExpInput)
  ld(A,R,0)
  cmp A,0
  eq Lregexp_legacy_empty
  // Lstring_result expects the frame of a string method.
  minus(SP,48)
  ld(B,S,HEAP)
  st(B,SP,0)
  keep(C,R)
  invoke(Lflatten)
  invoke(Lstring_shared)
  take(C,R)
  cmp C,3
  ne 1f
  ld(B,R,24)
  shrq(B,1)
  jump 5f
1:
  cmp C,4
  ne 2f
  ld(C,R,32)
  plus(A,C)
  shrq(C,1)
  minus(B,C)
  jump 5f
2:
  ld(D,R,16)
  cmp C,2
  ne 3f
  cmp D,0
  eq 6f
  mov C,D
  cmp C,9
  ls 4f
  imm(C,10)
  jump 4f
3:
  cmp C,1
  ne 3f
  imm(C,0)
  jump 4f
3:
  minus(C,4)
  cmp C,D
  hi 6f
4:
  shlq(C,4)
  plus(C,R)
  ld(D,C,24)
  ld(B,C,32)
  minus(B,D)
  shrq(B,1)
  plus(A,D)
5:
  jump Lstring_result
6:
  imm(B,0)
  jump Lstring_result
Lregexp_legacy_empty:
  addr(A,Lempty)
  jump Lreturn_string

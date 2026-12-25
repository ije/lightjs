#include "string_index.inc"

Lstrict_text: .ascii "use strict"
.p2align 2

Lclass_words:
  .byte 6
  .ascii "static"
  .byte 3
  .ascii "get"
  .byte 3
  .ascii "set"
  .byte 11
  .ascii "constructor"
  .byte 9
  .ascii "prototype"
  .byte 5
  .ascii "yield"
  .byte 9
  .ascii "arguments"
  .byte 10
  .ascii "implements"
  .byte 9
  .ascii "interface"
  .byte 7
  .ascii "package"
  .byte 7
  .ascii "private"
  .byte 9
  .ascii "protected"
  .byte 6
  .ascii "public"
  .byte 5
  .ascii "await"
  .byte 4
  .ascii "eval"
  .byte 3
  .ascii "let"
  .byte 8
  .ascii "accessor"
  .byte 0
.p2align 2
Lspan_word:
  addr(B,Lclass_words)
// The same for the table of counted words at B.
Lspan_word_in:
  mov T,D
  minus(D,C)
  imm(A,0)
1:
  byte(e,B,0)
  cmp E,0
  eq 4f
  plus(A,1)
  plus(B,1)
  cmp E,D
  ne 3f
  mov F,B
  mov G,C
2:
  byte(h,F,0)
  byte(e,G,0)
  cmp E,H
  ne 3f
  plus(G,1)
  plus(F,1)
  cmp G,T
  lo 2b
  ret
3:
  byte(e,B,-1)
  plus(B,E)
  jump 1b
4:
  imm(A,0)
  ret

Ltarget_word: .ascii "target"
Lescapes:
  .byte 110,10,114,13,116,9,98,8,102,12,118,11,92,92,34,34,39,39,47,47,0
.p2align 2

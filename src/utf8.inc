// In: D = non-ASCII lead byte, C = next byte, P = end
// Out: C = end of the character, or the first unconsumed byte on failure
// Clobbers: D, E, F
// Preserves: all other registers
.macro utf8_tail bad
  cmp D,0xc2
  lo \bad
  cmp D,0xf4
  hi \bad
  imm(E,1)
  cmp D,0xe0
  lo 4f
  cmp C,P
  eq \bad
  byte(f,C,0)
  plus(E,1)
  cmp D,0xe0
  ne 2f
  cmp F,0xa0
  lo \bad
2:
  cmp D,0xed
  ne 3f
  cmp F,0xa0
  hs \bad
3:
  cmp D,0xf0
  lo 4f
  plus(E,1)
  cmp D,0xf0
  ne 5f
  cmp F,0x90
  lo \bad
5:
  cmp D,0xf4
  ne 4f
  cmp F,0x90
  hs \bad
4:
  cmp C,P
  hs \bad
  byte(d,C,0)
  mask(D,0xc0)
  cmp D,0x80
  ne \bad
  plus(C,1)
  minus(E,1)
  cmp E,0
  ne 4b
.endm

// Lists of keys and values. Temporal needs them without Intl too.

// Look up a string in a large table. It starts with the offsets of 32 lists,
// one for each value of the low five bits of the first character.
// In: A string, B table. Out: as Llocale_alias. Clobbers: C-E.
Llocale_find:
  byte(c,A,0)
  mask(C,31)
  shlq(C,1)
  plus(C,B)
  ld16(c,C,0)
  plus(B,C)
// A points to a string. B points to zero-terminated key/value pairs.
Llocale_alias:
  byte(c,B,0)
  cmp C,0
  eq 4f
  mov D,A
1:
  byte(c,B,0)
  byte(e,D,0)
  cmp C,E
  ne 2f
  plus(B,1)
  plus(D,1)
  cmp C,0
  ne 1b
  mov A,B
  mov B,D
  ret
2:
  byte(c,B,0)
  plus(B,1)
  cmp C,0
  ne 2b
3:
  byte(c,B,0)
  plus(B,1)
  cmp C,0
  ne 3b
  jump Llocale_alias
4:
  imm(B,0)
  ret

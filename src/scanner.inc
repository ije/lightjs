#include "unicode.inc"
#include "identifier.inc"

// Advance over a Unicode space. B is 1 for line breaks, 2 for other spaces.
Lspace_utf8:
  byte(b,A,0)
  byte(c,A,1)
  cmp C,0
  eq 9f
  cmp B,194
  ne 1f
  cmp C,160
  ne 9f
  plus(A,2)
  imm(B,2)
  ret
1:
  shlq(B,8)
  bits(B,C)
  byte(c,A,2)
  shlq(B,8)
  bits(B,C)
  imm(C,0xe280)
  shlq(C,8)
  plus(C,128)
  minus(B,C)
  cmp B,10
  ls 2f
  cmp B,40
  eq 3f
  cmp B,41
  eq 3f
  cmp B,47
  eq 2f
  cmp B,287
  eq 2f
  plus(B,C)
  imm(C,0xe19a)
  shlq(C,8)
  plus(C,128)
  cmp B,C
  eq 2f
  imm(C,0xe380)
  shlq(C,8)
  plus(C,128)
  cmp B,C
  eq 2f
  imm(C,0xefbb)
  shlq(C,8)
  plus(C,191)
  cmp B,C
  ne 9f
2:
  plus(A,3)
  imm(B,2)
  ret
3:
  plus(A,3)
  imm(B,1)
  ret
9:
  imm(B,0)
  ret

#include "scanner_literal.inc"
#include "scanner_string.inc"

// The JIT keeps G, H and T live across integer reads.
Lu32:
  read(a)
  cmp A,128
  lo Ldecoded
  imm(E,32)
  imm(F,0)
  jump Lleb
Lu64:
  read(a)
  cmp A,128
  lo Ldecoded
  imm(E,64)
  imm(F,0)
  jump Lleb

Lconstant:
  cmp A,0x43
  lo 2f
  ne 1f
  plus(P,4)
  cmp P,K
  hi Lbad
  ld32(a,P,-4)
  ret
1:
  plus(P,8)
  cmp P,K
  hi Lbad
  ld(A,P,-8)
  ret
2:
  imm(E,32)
  cmp A,0x41
  eq 3f
  imm(E,64)
3:
  imm(F,1)
  read(a)
  cmp A,128
  hs Lleb
#ifdef __aarch64__
  sbfx A,A,0,7
#else
  shl A,57
  sar A,57
#endif
  jump Ltruncate

// A is the first byte, E the bit width and F the signed flag.
Lleb:
  mask(A,127)
  imm(D,7)
1:
  read(b)
  mov C,B
  mask(C,127)
  shlq(C,ShiftCount)
  bits(A,C)
  plus(D,7)
  cmp B,128
  lo 2f
  cmp D,E
  hs Lbad
  jump 1b
2:
  cmp D,E
  ls 4f
  // Unused bits of the last byte must match the sign or be zero.
  minus(D,E)
  imm(C,7)
  minus(C,D)
  minus(C,F)
  mov D,C
  cmp F,0
  eq 3f
  cmp B,64
  lo 3f
  xorq(B,127)
3:
  shrq(B,ShiftCount)
  cmp B,0
  ne Lbad
  jump Ltruncate
4:
  cmp F,0
  eq Ldecoded
  cmp B,64
  lo Ldecoded
  imm(C,-1)
  shlq(C,ShiftCount)
  bits(A,C)
Ltruncate:
  cmp E,32
  ne Ldecoded
#ifdef __aarch64__
  mov w0,w0
#else
  mov eax,eax
#endif
Ldecoded:
  ret

// Validate UTF-8 without copying. Return the length in A and start in B.
Lname:
  entry
  invoke(Lu32)
  imm(C,0x80000000)
  cmp A,C
  hs Llimit
  mov B,P
  plus(P,A)
  cmp P,K
  hi Lbad
  mov C,B
1:
  cmp C,P
  eq 6f
  byte(d,C,0)
  plus(C,1)
  cmp D,128
  lo 1b
  cmp D,0xc2
  lo Lbad
  cmp D,0xf4
  hi Lbad
  imm(E,1)
  cmp D,0xe0
  lo 4f
  cmp C,P
  eq Lbad
  byte(f,C,0)
  plus(E,1)
  cmp D,0xe0
  ne 2f
  cmp F,0xa0
  lo Lbad
2:
  cmp D,0xed
  ne 3f
  cmp F,0xa0
  hs Lbad
3:
  cmp D,0xf0
  lo 4f
  plus(E,1)
  cmp D,0xf0
  ne 5f
  cmp F,0x90
  lo Lbad
5:
  cmp D,0xf4
  ne 4f
  cmp F,0x90
  hs Lbad
4:
  cmp C,P
  hs Lbad
  byte(d,C,0)
  plus(C,1)
  mask(D,0xc0)
  cmp D,0x80
  ne Lbad
  minus(E,1)
  cmp E,0
  ne 4b
  jump 1b
6:
  leave

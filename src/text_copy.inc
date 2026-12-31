#include "utf8.inc"

// Convert host UTF-8 to WTF-8, or measure it when the output is null.
// In: arg0 (A at Ltext_copy) = output, B = input, C = bytes, D = optional invalid flag
// Out: A = STR_COUNTS. Set the flag to 1 for any replacement.
// Clobbers: B, C, D, E, F, G, H, T, v0, v1
// Preserves: P, K, J, S, R
wasm_entry js_text_copy
#ifdef __x86_64__
  mov A,arg0
#endif
Ltext_copy:
  keep(P,R)
  mov T,A
  mov H,D
  mov P,B
  plus(P,C)
  mov C,B
  imm(G,0)
Ltext_copy_ascii:
  mov D,P
  minus(D,C)
  cmp D,16
  lo Ltext_copy_next
#ifdef __aarch64__
  ldr q0,[C]
  sminv b1,v0.16b
  smov wd,v1.b[0]
  cmp wd,0
  b.le Ltext_copy_next
  cbz T,1f
  str q0,[A]
#else
  movdqu xmm0,[C]
  pxor xmm1,xmm1
  pcmpeqb xmm1,xmm0
  por xmm1,xmm0
  pmovmskb dd,xmm1
  test dd,dd
  jnz Ltext_copy_next
  jz(T,1f)
  movdqu [A],xmm0
#endif
1:
  plus(G,16)
  plus(A,16)
  plus(C,16)
  jump Ltext_copy_ascii
Ltext_copy_next:
  cmp C,P
  eq Ltext_copy_done
  mov B,C
  byte(d,C,0)
  plus(C,1)
  plus(G,1)
  jz(D,Ltext_copy_zero)
  cmp D,128
  hs Ltext_copy_tail
  jz(T,1f)
  put(d,A,0)
1:
  plus(A,1)
  jump Ltext_copy_ascii

Ltext_copy_tail:
  utf8_tail Ltext_copy_bad
  mov E,C
  minus(E,B)
  cmp E,4
  ne 1f
  plus(G,1)
  jz(T,2f)
  ld32(d,B,0)
  st32(d,A,0)
  jump 2f
1:
  jz(T,2f)
  ld16(d,B,0)
  st16(d,A,0)
  cmp E,3
  ne 2f
  byte(d,B,2)
  put(d,A,2)
2:
  plus(A,E)
  jump Ltext_copy_next

Ltext_copy_zero:
  jz(T,1f)
  imm(D,0x80c0)
  st16(d,A,0)
1:
  plus(A,2)
  jump Ltext_copy_next
Ltext_copy_bad:
  jz(H,1f)
  imm(D,1)
  st32(d,H,0)
1:
  jz(T,2f)
  imm(D,0xbfef)
  st16(d,A,0)
  imm(D,0xbd)
  put(d,A,2)
2:
  plus(A,3)
  jump Ltext_copy_next
Ltext_copy_done:
  minus(A,T)
  shlq(G,32)
  bits(A,G)
  take(P,R)
  ret

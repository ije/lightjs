#include "normalize_data.inc"

// Bit 0 requests composition, bit 1 compatibility decomposition.
Lstring_normalize:
  imm(B,Tag)
  cmp E,B
  ne 1f
  imm(B,1)
  jump 4f
1:
  keep(A,R)
  mov A,E
  imm(C,Template)
  invoke(Lunary)
  untag A
  byte(c,A,0)
  cmp C,78
  ne Lthrow_normalize_form
  byte(c,A,1)
  cmp C,70
  ne Lthrow_normalize_form
  imm(B,0)
  plus(A,2)
  byte(c,A,0)
  cmp C,75
  ne 2f
  plus(A,1)
  byte(c,A,0)
  imm(B,2)
2:
  cmp C,68
  eq 3f
  cmp C,67
  ne Lthrow_normalize_form
  plus(B,1)
3:
  byte(c,A,1)
  cmp C,0
  ne Lthrow_normalize_form
  take(A,R)
4:
  invoke(Lnormalize_string)
  untag A
  mov B,C
  jump Lbox_result

// Find the first packed row whose key is at least A.
Lnormalize_find:
  ld(C,B,0)
  plus(B,8)
Lnormalize_rows_find:
  imm(D,0)
  mov H,C
1:
  cmp D,C
  hs 3f
  mov E,D
  plus(E,C)
  shrq(E,1)
  mov F,E
  shlq(F,2)
  plus(F,B)
  ld(G,F,0)
  low32 G
  cmp G,A
  lo 2f
  mov C,E
  jump 1b
2:
  mov D,E
  plus(D,1)
  jump 1b
3:
  cmp D,H
  hs 4f
  shlq(D,2)
  plus(B,D)
  ld(B,B,0)
  ret
4:
  imm(B,0)
  ret

Lnormalize_string:
  mov C,A
  untag C
1:
  byte(d,C,0)
  cmp D,0
  eq 2f
  plus(C,1)
  cmp D,128
  lo 1b
  entry
  keep(P,K)
  minus(SP,64)
  mov R,SP
  st(B,R,0)
  invoke(Lstring_units)
  mov P,A
  st(A,R,24)
  shlq(B,1)
  plus(B,A)
  st(B,R,8)
  mov K,B
  st(K,R,16)
  mov A,S
  plus(A,SCRIPT_SIZE)
  minus(A,8)
  st(A,R,56)
  imm(A,0)
  st(A,R,32)
1:
  read16(a,P)
  plus(P,2)
  ld(B,R,8)
  cmp P,B
  hs 3f
  invoke(Lregexp_surrogate)
3:
  invoke(Lnormalize_decompose)
  ld(B,R,8)
  cmp P,B
  lo 1b
  ld(A,R,32)
  jz(A,4f)
  invoke(Lnormalize_order)
4:
  ld(A,R,0)
  mask(A,1)
  cmp A,0
  eq Lnormalize_encode
  jump Lnormalize_compose
2:
  mov B,A
  untag B
  minus(C,B)
  plus(C,1)
  ret

Lnormalize_decompose:
  cmp A,128
  lo Lnormalize_insert
  imm(B,0xac00)
  mov C,A
  minus(C,B)
  imm(B,11172)
  cmp C,B
  lo Lnormalize_hangul
  entry
  keep(A,R)
  shrq(A,8)
  shlq(A,16)
  addr(B,Lnormalize_pages)
  invoke(Lnormalize_find)
  mov C,B
  low32 C
  shrq(C,16)
  shrq(A,16)
  cmp A,C
  ne 3f
  mov C,B
  shrq(C,32)
  mask(C,65535)
  mask(B,65535)
  minus(C,B)
  shlq(B,2)
  addr(A,Lnormalize_rows)
  plus(B,A)
  ld(A,SP,0)
  mask(A,255)
  shlq(A,24)
  invoke(Lnormalize_rows_find)
  low32 B
  mov C,B
  shrq(C,24)
  shrq(A,24)
  cmp A,C
  ne 3f
  mov D,B
  mask(D,0x800000)
  cmp D,0
  eq 1f
  ld(D,R,0)
  mask(D,2)
  cmp D,0
  eq 3f
1:
  mov A,B
  mask(A,0x1fffff)
  mask(B,0x400000)
  cmp B,0
  ne 1f
  plus(SP,16)
  invoke(Lnormalize_decompose)
  leave
1:
  addr(B,Lnormalize_lists)
  plus(B,A)
  byte(c,B,0)
  plus(B,1)
2:
  ld(A,B,0)
  mask(A,0xffffff)
  keep(B,C)
  invoke(Lnormalize_decompose)
  take(B,C)
  plus(B,3)
  minus(C,1)
  cmp C,0
  ne 2b
  plus(SP,16)
  leave
3:
  take(A,R)
  invoke(Lnormalize_insert)
  leave

Lnormalize_hangul:
  entry
  mov A,C
  calendar_div 588
  keep(C,R)
  imm(B,0x1100)
  plus(A,B)
  invoke(Lnormalize_insert)
  take(A,R)
  calendar_div 28
  keep(C,R)
  imm(B,0x1161)
  plus(A,B)
  invoke(Lnormalize_insert)
  take(A,R)
  cmp A,0
  eq 1f
  imm(B,0x11a7)
  plus(A,B)
  invoke(Lnormalize_insert)
1:
  leave

// Sort each run of combining marks by class with one pass for each class.
// In: R = frame, K = end of the characters
// Clobbers: A, B, C, D, E, F, G, H, P
// Preserves: T, K, J, S, R
Lnormalize_order:
  ld(P,R,16)
1:
  cmp P,K
  hs 8f
  mov H,P
2:
  cmp H,K
  hs 3f
  ld(A,H,0)
  shrq(A,24)
  jz(A,3f)
  plus(H,8)
  jump 2b
3:
  // Collect the run behind the characters. E is the class to copy.
  mov D,H
  minus(D,P)
  plus(D,K)
  ld(B,R,56)
  cmp D,B
  hi Lthrow_limit
  mov D,K
  imm(E,0)
4:
  imm(F,256)
  mov G,P
5:
  cmp G,H
  hs 7f
  ld(A,G,0)
  mov B,A
  shrq(B,24)
  plus(G,8)
  cmp B,E
  lo 5b
  ne 6f
  st(A,D,0)
  plus(D,8)
  jump 5b
6:
  cmp B,F
  hs 5b
  mov F,B
  jump 5b
7:
  mov E,F
  cmp F,256
  ne 4b
  mov G,K
71:
  cmp P,H
  hs 72f
  ld(A,G,0)
  st(A,P,0)
  plus(G,8)
  plus(P,8)
  jump 71b
72:
  // Skip the character without a class.
  plus(P,8)
  jump 1b
8:
  ret

// Stable ordering by canonical combining class between starters. A mark moves
// at most NORMALIZE_STEPS places here.
#define NORMALIZE_STEPS 32
Lnormalize_insert:
  ld(B,R,56)
  cmp K,B
  hi Lthrow_limit
  cmp A,768
  lo 3f
  entry
  shlq(A,8)
  addr(B,Lnormalize_classes)
  invoke(Lnormalize_find)
  low32 B
  shrq(A,8)
  mov C,B
  shrq(C,8)
  mov D,K
  cmp C,A
  ne 2f
  mask(B,255)
  shlq(B,24)
  bits(A,B)
  ld(C,R,16)
  mov G,K
  minus(G,NORMALIZE_STEPS*8)
1:
  cmp D,C
  ls 2f
  ld(E,D,-8)
  mov F,E
  mask(F,-16777216)
  cmp F,B
  ls 2f
  st(E,D,0)
  minus(D,8)
  cmp D,G
  hs 1b
  // Leave the rest of a long run to Lnormalize_order.
  st(D,R,32)
2:
  st(A,D,0)
  plus(K,8)
  leave
3:
  st(A,K,0)
  plus(K,8)
  ret

Lnormalize_compose:
  ld(P,R,16)
  st(P,R,40)
  imm(A,0)
  st(A,R,32)
  st(A,R,48)
Lnormalize_next:
  cmp P,K
  hs Lnormalize_composed
  ld(A,P,0)
  plus(P,8)
  ld(B,R,32)
  cmp B,0
  eq Lnormalize_copy
  ld(C,R,48)
  cmp C,0
  eq 1f
  mov D,A
  shrq(D,24)
  cmp C,D
  hs Lnormalize_copy
1:
  mask(A,0x1fffff)
  ld(B,B,0)
  imm(D,0x1100)
  mov C,B
  minus(C,D)
  cmp C,19
  hs 2f
  imm(D,0x1161)
  mov E,A
  minus(E,D)
  cmp E,21
  hs Lnormalize_lookup_pair
  calendar_mul C,21
  plus(C,E)
  calendar_mul C,28
  imm(A,0xac00)
  plus(A,C)
  jump Lnormalize_merge
2:
  imm(D,0xac00)
  mov C,B
  minus(C,D)
  imm(D,11172)
  cmp C,D
  hs Lnormalize_lookup_pair
  imm(D,0x11a8)
  minus(A,D)
  cmp A,27
  hs Lnormalize_copy
  mov E,A
  mov A,C
  calendar_div 28
  cmp C,0
  ne Lnormalize_copy
  mov A,B
  plus(A,E)
  plus(A,1)
  jump Lnormalize_merge

Lnormalize_lookup_pair:
  shlq(B,42)
  shlq(A,21)
  bits(A,B)
  addr(B,Lnormalize_pairs)
  ld(C,B,0)
  plus(B,8)
  imm(D,0)
1:
  cmp D,C
  hs Lnormalize_copy
  mov E,D
  plus(E,C)
  shrq(E,1)
  mov F,E
  shlq(F,3)
  plus(F,B)
  ld(G,F,0)
  mov H,G
  mask(H,-2097152)
  cmp H,A
  eq 3f
  lo 2f
  mov C,E
  jump 1b
2:
  mov D,E
  plus(D,1)
  jump 1b
3:
  mov A,G
  mask(A,0x1fffff)
Lnormalize_merge:
  ld(B,R,32)
  st(A,B,0)
  jump Lnormalize_next
Lnormalize_copy:
  ld(A,P,-8)
  ld(B,R,40)
  st(A,B,0)
  shrq(A,24)
  st(A,R,48)
  cmp A,0
  ne 1f
  st(B,R,32)
1:
  plus(B,8)
  st(B,R,40)
  jump Lnormalize_next
Lnormalize_composed:
  ld(K,R,40)

// The output is shorter than the temporary array of eight-byte slots.
Lnormalize_encode:
  ld(P,R,16)
  ld(R,R,24)
  mov D,R
  mov C,S
  plus(C,SCRIPT_SIZE)
1:
  ld(A,P,0)
  mask(A,0x1fffff)
  invoke(Lencode_utf8)
  plus(P,8)
  cmp P,K
  lo 1b
  imm(A,0)
  put(a,D,0)
  plus(D,1)
  st(D,S,HEAP)
  mov A,R
  mov C,D
  minus(C,A)
  plus(SP,64)
  take(P,K)
  jump Lreturn_pooled_string

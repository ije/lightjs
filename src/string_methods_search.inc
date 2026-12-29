// Find A[0..B) in C[0..D). E is the starting index and F the step.
Lstring_find:
  cmp B,D
  hi 4f
  mov T,D
  minus(T,B)
  cmp E,T
  ls 1f
  cmp F,-1
  ne 4f
  mov E,T
1:
  cmp B,0
  eq 5f
  cmp F,1
  eq Lunits_find
  hi 6f
  mov H,E
  shlq(H,1)
  plus(H,C)
  mov G,B
  keep(A,C)
  keep(D,E)
3:
  read16(d,A)
  read16(e,H)
  cmp D,E
  ne 7f
  plus(A,2)
  plus(H,2)
  minus(G,1)
  jnz(G,3b)
  take(D,E)
  take(A,C)
  ret
7:
  take(D,E)
  take(A,C)
4:
  imm(E,-1)
5:
  ret
6:
  entry
  keep(A,B)
  keep(C,D)
  mov D,C
  mov C,B
  mov B,A
  shlq(C,1)
  mov A,E
  shlq(A,1)
  plus(A,D)
  invoke(Lsearch_units_last)
  mov E,A
  take(C,D)
  take(A,B)
  jz(E,7f)
  minus(E,C)
  shrq(E,1)
  leave
7:
  imm(E,-1)
  leave

.macro load_step reg,base,size
#ifdef __aarch64__
  .if \size == 1
    ldrb \reg,[\base]
  .else
    ldrh \reg,[\base]
  .endif
#else
  .if \size == 1
    movzx \reg,byte ptr [\base]
  .else
    movzx \reg,word ptr [\base]
  .endif
#endif
.endm
#ifdef __aarch64__
#define read_step(r,b) load_step w##r,b,\size
#else
#define read_step(r,b) load_step q##r,b,\size
#endif

// Search back from A for a needle of C bytes at B in steps of \size bytes.
// Switch to a rolling hash like Lbytes_find.
// In: A = highest place, B = needle, C = its size, at least one step,
//   D = lowest place
// Out: A = last match or 0
// Clobbers: E, F, G, H, T. Preserves: B, C, D, P, K, J, S, R
.macro search_last size
  entry
  keep(P,K)
  keep(J,D)
  mov P,A
  mov R,A
  imm(T,0)
  read_step(j,B)
1:
  cmp P,D
  lo 7f
  read_step(e,P)
  minus(P,\size)
  cmp E,J
  ne 1b
  plus(P,\size)
  mov F,B
  mov G,P
  mov H,C
2:
  read_step(a,F)
  read_step(e,G)
  cmp A,E
  ne 3f
  plus(F,\size)
  plus(G,\size)
  minus(H,\size)
  jnz(H,2b)
  jump 8f
3:
  // T is the size of the false candidates.
  minus(F,B)
  plus(T,F)
  minus(P,\size)
  mov G,R
  minus(G,P)
  shlq(G,2)
  plus(G,4096)
  cmp T,G
  ls 1b
  cmp P,D
  lo 7f
  // E and F hash the needle and the text, G is the factor of a leaving step.
  calendar_const H,0x9e3779b1
  mov K,C
  imm(E,0)
  imm(F,0)
  imm(G,1)
4:
  minus(K,\size)
  product E,H
  mov T,B
  plus(T,K)
  read_step(j,T)
  plus(E,J)
  product F,H
  mov T,P
  plus(T,K)
  read_step(j,T)
  plus(F,J)
  product G,H
  jnz(K,4b)
5:
  cmp E,F
  ne 6f
  // Compare whole windows. K counts up to the size.
  imm(K,0)
51:
  mov T,B
  plus(T,K)
  read_step(j,T)
  mov T,P
  plus(T,K)
  read_step(a,T)
  cmp J,A
  ne 6f
  plus(K,\size)
  cmp K,C
  lo 51b
  jump 8f
6:
  mov T,P
  plus(T,C)
  minus(T,\size)
  read_step(j,T)
  product J,G
  product F,H
  minus(F,J)
  minus(P,\size)
  cmp P,D
  lo 7f
  read_step(j,P)
  plus(F,J)
  jump 5b
7:
  imm(P,0)
8:
  mov A,P
  take(J,D)
  take(P,K)
  leave
.endm
Lsearch_bytes_last:
  search_last 1
Lsearch_units_last:
  search_last 2

// Find units like Lbytes_find: switch to a rolling hash when most of the time
// goes to false candidates.
// In: A = needle, B = its count, at least 1, C = text, D = its count,
//   E = first index, at most D - B
// Out: E = index of the first match or -1
// Clobbers: F, G, H, T. Preserves: A, B, C, D, P, K, J, S, R
Lunits_find:
  entry
  keep(P,K)
  keep(J,D)
  keep(A,C)
  mov P,E
  shlq(P,1)
  plus(P,C)
  // K is the last place for a match and R bounds the time.
  mov K,D
  minus(K,B)
  shlq(K,1)
  plus(K,C)
  mov R,P
  minus(R,B)
  minus(R,B)
  imm(T,0)
  read16(j,A)
#ifdef __aarch64__
  dup v2.8h,wj
#else
  movd xmm2,r14d
  pshuflw xmm2,xmm2,0
  punpcklqdq xmm2,xmm2
#endif
1:
  // Look for the first unit in eight places.
  mov G,P
  plus(G,14)
  cmp G,K
  hi 12f
#ifdef __aarch64__
  ldr q0,[P]
  cmeq v0.8h,v0.8h,v2.8h
  shrn v0.8b,v0.8h,4
  fmov G,d0
  cbz G,11f
  rbit G,G
  clz G,G
  add P,P,G,lsr 2
#else
  movdqu xmm0,[P]
  pcmpeqw xmm0,xmm2
  pmovmskb G,xmm0
  test G,G
  jz 11f
  bsf G,G
  add P,G
#endif
  jump 2f
11:
  plus(P,16)
  jump 1b
12:
  cmp P,K
  hi 9f
  read16(d,P)
  cmp D,J
  eq 2f
  plus(P,2)
  jump 1b
2:
  mov F,A
  mov G,P
  mov H,B
3:
  read16(d,F)
  read16(e,G)
  cmp D,E
  ne 4f
  plus(F,2)
  plus(G,2)
  minus(H,1)
  jnz(H,3b)
  jump 8f
4:
  minus(F,A)
  plus(T,F)
  plus(P,2)
  mov G,P
  minus(G,R)
  shlq(G,2)
  cmp T,G
  ls 1b
  cmp P,K
  hi 9f
  // D and E hash the needle and the text, T is the factor of a leaving unit.
  calendar_const J,0x9e3779b1
  mov F,A
  mov G,P
  mov H,B
  imm(D,0)
  imm(E,0)
  imm(T,1)
5:
  product D,J
  read16(r,F)
  plus(D,R)
  product E,J
  read16(r,G)
  plus(E,R)
  product T,J
  plus(F,2)
  plus(G,2)
  minus(H,1)
  jnz(H,5b)
6:
  cmp D,E
  ne 7f
  mov F,A
  mov H,P
61:
  cmp H,G
  eq 8f
  read16(r,F)
  read16(c,H)
  plus(F,2)
  plus(H,2)
  cmp R,C
  eq 61b
7:
  cmp P,K
  hs 9f
  product E,J
  read16(r,G)
  plus(E,R)
  read16(r,P)
  product R,T
  minus(E,R)
  plus(P,2)
  plus(G,2)
  jump 6b
8:
  mov E,P
  take(A,C)
  minus(E,C)
  shrq(E,1)
  jump 1f
9:
  take(A,C)
  imm(E,-1)
1:
  take(J,D)
  take(P,K)
  leave

// Join a trailing high surrogate and a leading low surrogate when copying.
Lstring_boundary:
  byte(e,A,1)
  minus(E,176)
  cmp E,15
  hi 1f
  byte(g,A,2)
  minus(G,128)
  cmp G,63
  hi 1f
  entry
  mov F,A
  plus(F,3)
  imm(A,0xdc00)
  shlq(E,6)
  bits(A,E)
  bits(A,G)
  mov R,B
  invoke(Lencode_utf8)
  mov A,F
  leave
1:
  ret

Lstring_concat:
  cmp F,0
  eq 2f
1:
  minus(D,16)
  keep(D,F)
  keep(A,R)
  ld(A,D,0)
  imm(C,Template)
  invoke(Lunary_code)
  take(B,R)
  imm(C,43)
  invoke(Lbinary)
  take(D,F)
  minus(F,1)
  cmp F,0
  ne 1b
2:
  leave


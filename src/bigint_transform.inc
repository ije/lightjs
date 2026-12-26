// Multiply large operands with a number theoretic transform modulo
// p = 2^64 - 2^32 + 1. Coefficients have 16 bits, so a sum of products stays
// below p for every size that fits. The transform reorders the coefficients.
// The inverse starts from that order, so nothing has to sort them.
#define LIMBS_TRANSFORM 3072*8
#define NTT_ROOT 0x185629dcda58878c  // of order 2^32
#define NTT_INVERSE 0x76b6b635b6fc8719
#define NTT_RATES 31                 // one for each order from 2^2 on
#define NTT_TABLE 256                // bytes for the rates of one direction

// A = A * src mod p, below p. E = 2^32 - 1. Clobbers B and C.
.macro ntt_product src
  wide_mul \src
  // 2^64 = 2^32 - 1 and 2^96 = -1.
#ifdef __aarch64__
  lsr B,C,32
  subs A,A,B
  csel B,E,xzr,LO
  sub A,A,B
  and C,C,E
  lsl B,C,32
  sub B,B,C
  adds A,A,B
  csel B,E,xzr,HS
  add A,A,B
#else
  mov B,C
  shr B,32
  sub A,B
  sbb B,B
  and B,E
  sub A,B
  and C,E
  mov B,C
  shl B,32
  sub B,C
  add A,B
  sbb B,B
  and B,E
  add A,B
#endif
  ntt_below
.endm
// Bring A below p. Clobbers B.
.macro ntt_below
#ifdef __aarch64__
  adds B,A,E
  csel A,B,A,HS
#else
  mov B,A
  add B,E
  cmovc A,B
#endif
.endm
// D = D + A at F and A = D - A. A is below p. Clobbers B and C.
.macro ntt_butterfly
  ld(D,F,0)
#ifdef __aarch64__
  adds B,D,A
  csel C,E,xzr,HS
  add B,B,C
  subs A,D,A
  csel C,E,xzr,LO
  sub A,A,C
#else
  mov B,D
  add B,A
  sbb C,C
  and C,E
  add B,C
  sub D,A
  mov A,D
  sbb C,C
  and C,E
  sub A,C
#endif
  st(B,F,0)
.endm

// Every block of a stage has its own factor T. The number of trailing zeros
// in the number of the next block selects the step to its factor.
// In: P = coefficients, J = their bytes, a power of two times 8,
//   R = rates of this direction, E = 2^32 - 1
// Clobbers: A-D, F-H, T, K. Preserves: E, P, J, S, R
.macro ntt_stages inverse
  .if \inverse
    imm(K,8)
  .else
    mov K,J
    shrq(K,1)
  .endif
1:
  mov F,P
  imm(T,1)
  imm(G,0)
2:
  mov H,F
  plus(H,K)
3:
#ifdef __aarch64__
  ldr A,[F,K]
#else
  mov A,[F+K]
#endif
  .if \inverse
    ntt_below
    ntt_butterfly
    ntt_product T
  .else
    ntt_product T
    ntt_butterfly
  .endif
#ifdef __aarch64__
  str A,[F,K]
#else
  mov [F+K],A
#endif
  plus(F,8)
  cmp F,H
  lo 3b
  plus(F,K)
  mov A,P
  plus(A,J)
  cmp F,A
  hs 4f
  plus(G,1)
#ifdef __aarch64__
  rbit C,G
  clz C,C
  ldr A,[R,C,lsl 3]
#else
  bsf C,G
  mov A,[R+C*8]
#endif
  ntt_product T
  mov T,A
  jump 2b
4:
  .if \inverse
    shlq(K,1)
    cmp K,J
    lo 1b
  .else
    shrq(K,1)
    cmp K,8
    hs 1b
  .endif
  ret
.endm
Lntt_forward:
  ntt_stages 0
Lntt_inverse:
  ntt_stages 1

// In: R = two tables, E = 2^32 - 1
// Out: rates of the forward and the inverse transform
// Clobbers: A-D, F-H, T. Preserves: E, P, K, J, S, R
Lntt_tables:
  // The roots of order 2^2 to 2^32.
  literal NTT_INVERSE
  mov H,A
  literal NTT_ROOT
  mov D,A
  mov F,R
  plus(F,NTT_RATES*8)
1:
  minus(F,8)
  st(D,F,0)
  st(H,F,NTT_TABLE)
  mov A,D
  ntt_product D
  mov D,A
  mov A,H
  ntt_product H
  mov H,A
  cmp F,R
  hi 1b
  // Each rate also undoes the roots before it.
  imm(G,1)
  imm(T,1)
2:
  ld(D,F,0)
  ld(H,F,NTT_TABLE)
  mov A,D
  ntt_product G
  st(A,F,0)
  mov A,H
  ntt_product T
  st(A,F,NTT_TABLE)
  mov A,G
  ntt_product H
  mov G,A
  mov A,T
  ntt_product D
  mov T,A
  plus(F,8)
  mov A,R
  plus(A,NTT_RATES*8)
  cmp F,A
  lo 2b
  ret

// In: F = limbs, H = their size, P = target
// Clobbers: A, C, F, H
Lntt_load:
  mov C,P
  plus(H,F)
1:
  read16(a,F)
  st(A,C,0)
  plus(F,2)
  plus(C,8)
  cmp F,H
  lo 1b
  ret

// In: P = target, K, J = operands, R = their size
// Clobbers: A-H, T
Llimbs_transform:
  entry
  keep(P,K)
  keep(J,R)
  // D is the size of the smallest transform for the product and C is
  // (p - 1) / D, so the inverse of D is -C.
  imm(D,1)
  imm(C,-1)
  shlq(C,32)
1:
  shlq(D,1)
  shrq(C,1)
  cmp D,R
  lo 1b
  shlq(D,3)
  imm(E,-1)
  shrq(E,32)
  plus(C,E)
  imm(B,0)
  minus(B,C)
  keep(D,B)
  mov A,D
  shlq(A,1)
  plus(A,NTT_TABLE*2)
  system(js_vm_arena)
  jz(A,9f)
  keep(A,A)
  mov R,A
  imm(E,-1)
  shrq(E,32)
  invoke(Lntt_tables)
  ld(J,SP,16)
  mov P,R
  plus(P,NTT_TABLE*2)
  ld(F,SP,56)
  ld(H,SP,40)
  invoke(Lntt_load)
  invoke(Lntt_forward)
  plus(P,J)
  ld(F,SP,32)
  ld(H,SP,40)
  invoke(Lntt_load)
  invoke(Lntt_forward)
  // Multiply the values. The coefficients follow from the inverse.
  mov F,P
  minus(P,J)
  mov G,P
  mov H,F
2:
  ld(A,G,0)
  ld(D,F,0)
  ntt_product D
  st(A,G,0)
  plus(G,8)
  plus(F,8)
  cmp G,H
  lo 2b
  plus(R,NTT_TABLE)
  invoke(Lntt_inverse)
  // Divide by the size and carry.
  ld(T,SP,24)
  ld(H,SP,40)
  ld(G,SP,48)
  shlq(H,1)
  plus(H,G)
  imm(D,0)
3:
  ld(A,P,0)
  ntt_product T
  plus(A,D)
  st16(a,G,0)
  shrq(A,16)
  mov D,A
  plus(P,8)
  plus(G,2)
  cmp G,H
  lo 3b
  take(A,B)
  ld(B,SP,0)
  shlq(B,1)
  plus(B,NTT_TABLE*2)
  system(js_vm_release)
  plus(SP,16)
  take(J,R)
  take(P,K)
  leave
9:
  // There is no room for the coefficients.
  plus(SP,16)
  take(J,R)
  take(P,K)
  mov E,R
  invoke(Llimbs_school)
  leave

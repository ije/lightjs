// Sweep until a free run is linked or the used part of the pool ends.
// Clear marks and join adjacent dead allocations into runs. A short gap
// can be reused on a later sweep if either neighbor dies.
Lpool_sweep:
  entry
  ld(C,S,POOL_START)
  ld(E,S,POOL_MARK)
  ld(T,S,POOL_FRESH)
  minus(T,C)
  shrq(T,3)
  plus(T,E)
  ld(P,S,POOL_SWEEP)
  ld(R,S,POOL_GAP)
  imm(J,0)
  imm(D,32)
#ifdef __aarch64__
#ifdef YOUNG_BYTES
  mov x16,0
  b 1f
Lyoung_sweep:
  entry
  mov P,E
  add T,E,D,lsr 3
  add x16,C,D
  mov R,C
  ldr J,[S,POOL_FREE]
  mov D,32
1:
#endif
  // Compact each block of mark bits to a mask. Only live boundaries
  // matter. Everything between them is a single free run.
  movi v3.16b,128
  movi v4.16b,0
  movi v6.8h,5
  shl v6.8h,v6.8h,6
  // Sweep one MiB of allocations at a time. Keep an unfinished gap
  // intact until the next live boundary or the end of the pool.
Lpool_chunk:
  add x12,P,0x20000
  cmp x12,T
  csel x12,x12,T,LO
3:
  cmp P,x12
  hs 6f
  ldp q0,q1,[P]
  orr v2.16b,v0.16b,v1.16b
  umaxv b2,v2.16b
  umov w9,v2.b[0]
  tbnz x9,7,4f
  stp q4,q4,[P],32
  b 3b
4:
  // Saturating subtraction clears dead tags and keeps the live sizes.
  cmlt v2.16b,v0.16b,0
  cmlt v5.16b,v1.16b,0
  uqsub v0.16b,v0.16b,v3.16b
  uqsub v1.16b,v1.16b,v3.16b
  stp q0,q1,[P]
  // Pack four consecutive tags into bits 0, 2, 4 and 6.
  and v2.16b,v2.16b,v6.16b
  and v5.16b,v5.16b,v6.16b
  shrn v2.8b,v2.8h,6
  shrn2 v2.16b,v5.8h,6
  usra v2.8h,v2.8h,4
  xtn v2.8b,v2.8h
  fmov x9,d2
5:
  rbit x11,x9
  clz x11,x11
  lsr x11,x11,1
  ldrb wh,[P,x11]
  add x11,P,x11
  sub x11,x11,E
  add x11,C,x11,lsl 3
  sub K,x11,R
  cmp K,D
  lo 7f
  stp J,x11,[R]
  mov J,R
7:
  cmp H,127
  ne 9f
  ldr H,[x11]
9:
  add R,x11,H,lsl 3
  sub x11,x9,1
  ands x9,x9,x11
  ne 5b
  add P,P,32
  b 3b
#else
  // Extract the live boundaries. Saturating subtraction clears dead
  // tags and removes the mark bit from every live size.
  mov eax,0x80808080
  movd xmm1,eax
  pshufd xmm1,xmm1,0
  pxor xmm3,xmm3
Lpool_chunk:
  lea A,[P+0x20000]
  cmp A,T
  cmova A,T
2:
  // Clear groups of 64 tags without a live boundary.
  lea H,[P+64]
  cmp H,A
  ja 3f
  movdqu xmm0,[P]
  movdqu xmm2,[P+16]
  por xmm0,xmm2
  movdqu xmm2,[P+32]
  por xmm0,xmm2
  movdqu xmm2,[P+48]
  por xmm0,xmm2
  pmovmskb esi,xmm0
  test esi,esi
  jnz 3f
  movdqu [P],xmm3
  movdqu [P+16],xmm3
  movdqu [P+32],xmm3
  movdqu [P+48],xmm3
  mov P,H
  jmp 2b
3:
  cmp P,A
  jae 6f
  movdqu xmm0,[P]
  pmovmskb esi,xmm0
  psubusb xmm0,xmm1
  movdqu [P],xmm0
  add P,16
  test esi,esi
  jz 2b
5:
  bsf dg,esi
  lea G,[P+G-16]
  movzx dh,byte ptr [G]
  sub G,E
  lea G,[C+G*8]
  mov K,G
  sub K,R
  cmp K,D
  jb 7f
  mov [R],J
  mov [R+8],G
  mov J,R
7:
  cmp H,127
  jne 9f
  mov H,[G]
9:
  lea R,[G+H*8]
  lea K,[B-1]
  and B,K
  jnz 5b
  jmp 3b
#endif
6:
  cmp P,T
  hs 6f
#ifdef YOUNG_BYTES
  cbnz x16,Lpool_chunk
#endif
  cmp J,0
  eq Lpool_chunk
  st(P,S,POOL_SWEEP)
  st(R,S,POOL_GAP)
  st(J,S,POOL_FREE)
  leave
6:
  imm(A,0)
  st(A,S,POOL_SWEEP)
  ld(F,S,POOL_FRESH)
#ifdef YOUNG_BYTES
  cmp x16,0
  csel F,x16,F,NE
#endif
  // Take the reserve of a full pool back once it is free.
  ld(A,S,POOL_MARK)
  cmp F,A
  ne 7f
  minus(A,GC_RECLAIM)
  cmp R,A
  hi 7f
  mov F,A
  st(F,S,POOL_FRESH)
7:
  mov K,F
  minus(K,R)
  cmp K,D
  lo 7f
  st(J,R,0)
  mov J,R
  st(F,J,8)
7:
  st(J,S,POOL_FREE)
  leave

// Sweep the rest of the pool and keep all free runs. Those from GC_RELEASE go to POOL_COLD.
// Clobbers: all but S and R
Lpool_gather:
  entry
1:
  ld(A,S,POOL_SWEEP)
  jz(A,Lreturn_value)
  ld(A,S,POOL_FREE)
  keep(A,A)
  invoke(Lpool_sweep)
  take(A,B)
  imm(G,GC_RELEASE)
  invoke(Lpool_shelve)
  jump 1b

// Move the long free runs to POOL_COLD, where cells from GC_CHUNK look for one.
// In: A = other free runs, G = shortest run to move
// Out: POOL_FREE = the runs of A and the shorter ones of POOL_FREE
// Clobbers: A, B, D, K, J
// Preserves: C, E, F, G, H, T, P, S, R
Lpool_shelve:
  ld(K,S,POOL_FREE)
1:
  jz(K,4f)
  ld(J,K,0)
  ld(D,K,8)
  minus(D,K)
  cmp D,G
  hs 2f
  st(A,K,0)
  mov A,K
  jump 3f
2:
  ld(B,S,POOL_COLD)
  st(B,K,0)
  // The third word tells that this run can have pages.
  imm(B,0)
  st(B,K,16)
  st(K,S,POOL_COLD)
3:
  mov K,J
  jump 1b
4:
  st(A,S,POOL_FREE)
  ret

// Set free runs aside for the handler of the next RangeError while cells use the
// end of the pool, which is the reserve of the first one. A script can thus
// allocate until GC_RECLAIM bytes are left: if it catches the error and drops N
// bytes, it can allocate N bytes again. Long runs come first. Cells that die one
// by one between live ones leave short runs, which only fit such cells.
// In: S = realm after a mark
// Clobbers: all but S and R
Lpool_reserve:
  entry
  ld(C,S,POOL_FRESH)
  ld(A,S,POOL_MARK)
  minus(A,GC_RECLAIM)
  cmp C,A
  ls Lreturn_value
  // The end of the sweep can take the end of the pool back.
  invoke(Lpool_gather)
  ld(C,S,POOL_FRESH)
  ld(A,S,POOL_MARK)
  minus(A,GC_RECLAIM)
  cmp C,A
  ls Lreturn_value
  // C is what the reserve lacks.
  minus(C,A)
  imm(A,POOL_COLD)
  invoke(Lspare_runs)
  imm(A,POOL_FREE)
  invoke(Lspare_runs)
  leave

// Move free runs to POOL_SPARE.
// In: A = POOL_FREE or POOL_COLD, C = bytes to move
// Out: C = bytes still to move
// Clobbers: A, B, D, E, F
// Preserves: G, H, T, P, K, J, S, R
Lspare_runs:
  // B is the link to run E.
  mov B,S
  plus(B,A)
1:
  cmp C,32
  lo 9f
  ld(E,B,0)
  jz(E,9f)
  ld(D,E,8)
  mov F,D
  minus(F,E)
  mov A,C
  plus(A,GC_RELEASE)
  cmp F,A
  hs 3f
  // Take the whole run.
  ld(A,E,0)
  st(A,B,0)
  ld(A,S,POOL_SPARE)
  st(A,E,0)
  st(E,S,POOL_SPARE)
  cmp F,C
  hs 2f
  minus(C,F)
  jump 1b
2:
  imm(C,0)
  ret
3:
  // Take the end of a longer run. The third word of a run without pages is its end.
  mov A,D
  minus(A,C)
  st(A,E,8)
  ld(C,E,16)
  cmp C,D
  ne 4f
  st(A,E,16)
4:
  st(D,A,8)
  ld(D,S,POOL_SPARE)
  st(D,A,0)
  st(A,S,POOL_SPARE)
  imm(C,0)
9:
  ret

#ifdef YOUNG_BYTES
#include "gc_young_arm64.inc"
#endif

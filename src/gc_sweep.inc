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
  // Runs of F bytes go to Lsweep_long. For a trim this is at first any run.
  mov F,D
  ld(A,S,SWEEP_LONG)
  jnz(A,1f)
  imm(F,-1)
1:
#ifdef __aarch64__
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
  lo Lsweep_next
  cmp K,F
  hs Lsweep_long
Lsweep_link:
  stp J,x11,[R]
  mov J,R
Lsweep_next:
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
  jb Lsweep_next
  cmp K,F
  jae Lsweep_long
Lsweep_link:
  mov [R],J
  mov [R+8],G
  mov J,R
Lsweep_next:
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
  ld(A,S,SWEEP_LONG)
  jz(A,9f)
  cmp K,PAGE_MAX
  lo 8f
  ld(B,A,TRIM_LONG)
  st(B,R,0)
  st(F,R,8)
  st(R,A,TRIM_LONG)
  jump 7f
8:
  jnz(J,9f)
  st(R,A,TRIM_TAIL)
9:
  st(J,R,0)
  mov J,R
  st(F,J,8)
7:
  st(J,S,POOL_FREE)
  leave

// A trim wants the last short run and a list of the long ones.
// In: R = start of a free run, K = its size, x11 or G = its end
// Clobbers: K
// Preserves: A, B, C, D, E, G, H, T, P, J, R, x9, x11, x12
Lsweep_long:
  cmp K,PAGE_MAX
  ld(K,S,SWEEP_LONG)
  hs 1f
  st(R,K,TRIM_TAIL)
  imm(F,PAGE_MAX)
  jump Lsweep_link
1:
  keep(H,A)
  ld(H,K,TRIM_LONG)
  st(H,R,0)
#ifdef __aarch64__
  str x11,[R,8]
#else
  mov [R+8],G
#endif
  st(R,K,TRIM_LONG)
  take(H,A)
  jump Lsweep_next

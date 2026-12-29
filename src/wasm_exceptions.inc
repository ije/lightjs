Ltags:
  imm(T,0)
Ltag:
  cmp R,0
  eq Lsection_end
  ld32(a,J,TagCount)
  imm32 B,MaxEntries
  cmp A,B
  hs Llimit
  mov S,A
  plus(A,1)
  st32(a,J,TagCount)
  shlq(S,3)
  plus_at S,J,AtTags
  read(a)
  cmp A,0
  ne Lbad
  invoke(Ltag_type)
  ld32(b,A,24)
  cmp B,0
  ne Lbad
  st(A,S,0)
  cmp T,0
  ne Limport_next
  minus(R,1)
  jump Ltag
Ltag_type:
  entry
  invoke(Lu32)
  ld32(b,J,Types)
  cmp A,B
  hs Lbad
  check_func_type
  shlq(A,5)
  plus(A,VmTypes)
  plus(A,J)
  leave

// A protected range links to the previous range. Each clause points to a
// branch stub, patched by the same chain used by normal forward branches.
Lcatch_table:
  entry
  mov R,A
  invoke(Lu32)
  // Each clause takes at least two bytes, so the pool has room.
  mov B,K
  minus(B,P)
  cmp A,B
  hi Lbad
  mov H,A
  ld(G,J,CatchCursor)
  st(G,R,FrameTarget)
  ld(B,J,Handlers)
  st(B,G,0)
  st(G,J,Handlers)
  st32(h,G,24)
#ifdef __aarch64__
  str w15,[G,28]
#else
  mov esi,[rbp+WindowBase]
  mov [G+28],esi
#endif
  plus(G,32)
  mov C,A
  shlq(C,1)
  plus(C,A)
  shlq(C,3)
  plus(C,G)
  st(C,J,CatchCursor)
Lcatch_clause:
  cmp H,0
  eq Lcatch_ready
  ld(A,J,WritableEnd)
  cmp S,A
  hs Llimit
  read(a)
  cmp A,3
  hi Lbad
  mov B,A
  mask(B,1)
  st32(b,G,4)
  imm(T,0)
  cmp A,2
  hs 1f
  invoke(Lu32)
  ld32(b,J,TagCount)
  cmp A,B
  hs Lbad
  mov T,A
  plus(T,1)
1:
  st32(t,G,0)
  st(S,G,8)
  invoke(Lu32)
  plus(A,1)
  shlq(A,FrameShift)
  mov B,R
  minus(B,J)
  imm(D,VmBlocks)
  minus(B,D)
  cmp A,B
  hi Lbad
  mov D,R
  minus(D,A)
  ld32(b,D,FrameHeight)
  shlq(B,3)
  st32(b,G,16)
  mov F,D
  plus(F,FrameResult)
  ld32(a,D,FrameKind)
  cmp A,OpLoop
  ne 2f
  minus(F,FrameResult-FrameParams)
2:
  ld32(c,F,8)
  ld(F,F,0)
  ld32(b,G,4)
  minus(C,B)
  imm(A,0)
  cmp T,0
  eq 3f
  minus(T,1)
  shlq(T,3)
  plus_at T,J,AtTags
  ld(T,T,0)
  ld32(a,T,8)
3:
  cmp A,C
  ne Lbad
  cmp C,0
  eq 5f
  ld(E,T,0)
  ld32(c,T,12)
  st32(c,G,20)
  mov C,A
4:
  ld32(a,F,0)
  ld32(b,E,0)
  invoke(Lmatch_type)
  plus(E,4)
  plus(F,4)
  minus(C,1)
  cmp C,0
  ne 4b
5:
  ld32(a,G,4)
  cmp A,0
  eq 6f
  ld32(a,F,0)
  imm(B,0xe9)
  invoke(Lmatch_type)
6:
  keep(G,H)
#ifdef __aarch64__
  mov x10,D
  bl Ljump
#else
  mov r8,D
  cmp byte ptr [r8+FrameKind],OpLoop
  jne 7f
  mov rax,[r8+FrameTarget]
  sub rax,r15
  sub eax,5
  call Lemit_branch
  jmp 8f
7:
  call Lforward
8:
#endif
  take(G,H)
  plus(G,24)
  minus(H,1)
  jump Lcatch_clause
Lcatch_ready:
  ld(A,R,FrameTarget)
  st(S,A,8)
  leave

// Replace the list of protected ranges by an array in code order: a count,
// then the ranges. Link each range to the one around it. The pool has room,
// since a range takes at least four bytes of source.
// In: J = module
// Clobbers: A, B, C, D, E, F, G, H, flags
// Preserves: P, K, J, S, R
Lcatch_index:
  ld(E,J,Handlers)
  cmp E,0
  eq 6f
  mov A,E
  imm(B,0)
1:
  plus(B,1)
  ld(A,A,0)
  cmp A,0
  ne 1b
  ld(D,J,CatchCursor)
  st(D,J,Handlers)
  st(B,D,0)
  mov C,B
  shlq(C,3)
  plus(C,D)
  mov A,C
  plus(A,8)
  st(A,J,CatchCursor)
2:
  st(E,C,0)
  minus(C,8)
  ld(E,E,0)
  cmp E,0
  ne 2b
  imm(F,0)
3:
  plus(C,8)
  ld(E,C,0)
  ld(G,E,16)
4:
  // Leave the ranges that end before this one.
  cmp F,0
  eq 5f
  ld(H,F,16)
  cmp H,G
  hs 5f
  ld(F,F,0)
  jump 4b
5:
  st(F,E,0)
  mov F,E
  minus(B,1)
  cmp B,0
  ne 3b
6:
  ret

// A throw captures the payload before unwinding any guest frames.
Lmake_exception:
  enter_vm
  mov R,arg0
  mov P,C
  mov S,D
  ld(J,S,Module)
  cmp P,0
  ne 1f
  ld(A,R,0)
  leave_vm
1:
  imm(K,1)
  cmp P,-1
  eq 4f
  mov K,P
  minus(K,1)
  shlq(K,3)
  plus_at K,J,AtTags
  ld(K,K,0)
  ld32(k,K,12)
4:
  mov B,K
  shlq(B,3)
  mov D,R
  plus(D,B)
  plus(B,71)
  mask(B,-16)
  imm(C,0)
  invoke(Lgc_allocate)
  ld(B,S,VmException)
  st(B,A,-GcWrapper)
  imm(B,0)
  st(B,S,VmException)
  imm(B,0x69)
  st(B,A,0)
  mov B,K
  plus(B,1)
  st(B,A,8)
  st(P,A,16)
  cmp K,0
  eq 3f
  mov B,A
  plus(B,24)
2:
  ld(C,R,0)
  st(C,B,0)
  plus(R,8)
  plus(B,8)
  minus(K,1)
  cmp K,0
  ne 2b
3:
  leave_vm

// A exception, B return PC, C instance, D guest frame. Return B landing
// address and C end of the catch operands. A survives unsuccessful searches.
Lfind_catch:
  ld(T,C,AtTagObjects)
  minus(T,8)
  ld(C,C,Module)
  ld(E,C,Handlers)
  cmp E,0
  eq 8f
  // Find the last range that starts before the PC. Its links lead to all
  // ranges that can hold the PC, from the inside out.
  imm(G,0)
  ld(F,E,0)
10:
  cmp G,F
  hs 12f
  mov C,G
  plus(C,F)
  shrq(C,1)
  mov H,C
  shlq(H,3)
  plus(H,E)
  ld(H,H,8)
  ld(H,H,8)
  cmp H,B
  hs 11f
  mov G,C
  plus(G,1)
  jump 10b
11:
  mov F,C
  jump 10b
12:
  cmp G,0
  eq 8f
  shlq(G,3)
  plus(E,G)
  ld(E,E,0)
  ld(H,A,16)
1:
  cmp E,0
  eq 8f
  ld(C,E,8)
  cmp B,C
  ls 4f
  ld(C,E,16)
  cmp B,C
  hi 4f
  ld32(f,E,24)
  mov G,E
  plus(G,32)
2:
  cmp F,0
  eq 4f
  ld32(c,G,0)
  cmp C,0
  eq 5f
  cmp C,H
  eq 5f
  cmp H,-1
  eq 3f
  shlq(C,3)
  ld(C,T,C)
  cmp C,0
  eq 3f
  keep(B,D)
  mov B,H
  shlq(B,3)
  ld(B,T,B)
  cmp B,C
  take(B,D)
  eq 5f
3:
  plus(G,24)
  minus(F,1)
  jump 2b
4:
  ld(E,E,0)
  jump 1b
5:
  ld32(c,G,16)
  plus(C,D)
  ld32(d,E,28)
  ld32(f,G,20)
  mov E,A
  plus(E,24)
  cmp F,0
  eq 7f
6:
  ld(B,E,0)
  st(B,C,0)
  plus(E,8)
  plus(C,8)
  minus(F,1)
  cmp F,0
  ne 6b
7:
  ld32(b,G,4)
  cmp B,0
  eq 9f
  st(A,C,0)
  plus(C,8)
9:
  ld(B,G,8)
  ret
8:
  imm(B,0)
  ret

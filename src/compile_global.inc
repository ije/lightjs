// A = text. B = -1 indirect eval, -2 Function, -3 host script, -4 shadow
// realm eval. C = parameter boundary for Function and zero otherwise.
Lcompile_indirect_eval:
  imm(B,-1)
  imm(C,0)
Lcompile_global_eval:
  entry
  check_stack
  keep(K,A)
  keep(B,C)
  cmp B,-3
  eq 1f
  ld(D,S,INDIRECT_SOURCE)
  jz(D,1f)
  ld(E,D,0)
  cmp E,B
  ne 1f
  ld(E,D,8)
  cmp E,C
  ne 1f
  ld(B,D,16)
  ld(C,S,INDIRECT_NAMES)
  ld(D,S,NEXT_NAME)
  cmp C,D
  ne 1f
  system(strcmp)
  jnz(A,1f)
  ld(A,S,INDIRECT_CODE)
  jump 2f
1:
  // A temporary empty scope. Host scripts stage new global declarations.
  ld(A,SP,24)
  ld(B,SP,0)
  ld(C,SP,8)
  imm(D,-1)
  imm(E,0)
  keep(D,E)
  keep(E,E)
  mov D,SP
  keep(B,A)
  keep(E,C)
  mov F,E
  cmp B,-3
  ne 11f
  ld(E,S,SLOTS)
  ld(F,S,NEXT_NAME)
11:
  keep(E,F)
  imm(E,0)
  keep(E,E)
  mov B,D
  invoke(Lcompile_eval)
  ld(C,SP,56)
  ld(D,SP,48)
  ld(E,SP,16)
  ld(F,SP,24)
  plus(SP,96)
  cmp D,-3
  eq 5f
  // Tagged templates must get fresh site objects on every evaluation.
  jz(C,2f)
  st(A,S,INDIRECT_CODE)
  st(C,S,INDIRECT_SOURCE)
  ld(C,S,NEXT_NAME)
  st(C,S,INDIRECT_NAMES)
2:
  mov K,S
  plus(K,ROOT_ENV)
#ifdef __aarch64__
  mov x9,A
#else
  mov E,A
#endif
  imm(A,0)
  invoke(Linterp_run)
  plus(SP,16)
  take(K,B)
  leave
5:
  ld(C,SP,8)
  cmp C,SKELETON_ONLY
  ne 51f
  ld(A,S,PARSE_SKELETON)
  plus(SP,16)
  take(K,B)
  leave
51:
  // Validate all declarations before publishing any of them.
  mov R,A
  ld(A,S,NEXT_NAME)
  ld(B,S,SLOTS)
  mov C,S
  plus(C,CACHE_PAGE)
  st(A,C,STAGED_NAMES-CACHE_PAGE)
  st(F,S,NEXT_NAME)
  st(E,S,SLOTS)
  keep(E,F)
  keep(B,A)
  mov B,A
  mov A,F
  imm(D,2)
  invoke(Lcheck_globals)
  take(E,H)
  take(B,G)
  st(E,S,SLOTS)
  st(H,S,NEXT_NAME)
  cmp G,H
  eq 8f
  ld(A,S,SCRIPT_BINDINGS)
  jnz(A,6f)
  st(G,S,SCRIPT_BINDINGS)
6:
  mov D,S
  plus(D,GLOBALS)
  plus(B,D)
  plus(E,D)
  imm(A,Tag)
7:
  cmp B,E
  hs 71f
  plus(B,8)
  st(A,B,0)
  jump 7b
71:
  mov A,G
  mov B,H
  invoke(Lexport_globals)
8:
  mov A,R
  jump 2b

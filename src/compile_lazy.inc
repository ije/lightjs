// Functions wait for their first call. Until then the descriptor has what a
// closure needs and where to parse the function again (LAZY_*). The names of the
// scopes around it (NAMES_*) and a record of each function around it
// (ENCLOSING_*) say what its free names are.

// The entry of a descriptor without code. Callers compare it.
Lcompile_lazy_entry:
#ifdef __aarch64__
  brk 4
#else
  ud2
#endif

// What a failed compilation restores: the pool's current run and the descriptor.
#define LAZY_RUN    0
#define LAZY_TEXT   16 // TEXT_END
#define LAZY_COPY   32
#define LAZY_SAVED  (LAZY_COPY+(FNDESC_SIZE+15)/16*16)

// Compile a function for its first call.
// In: E = descriptor (LAZY_*)
// Out: the descriptor has code
// Clobbers: F, G, T
// Preserves: A, B, C, D, E, H, P, K, J, S, R
Lcompile_lazy:
  entry
  check_stack
  keep(A,B)
  keep(C,D)
  keep(E,H)
  keep(P,K)
  mov R,E
  ld(C,S,SOURCE_COPY)
  keep(J,C)
  ld(C,S,SOURCE)
  ld(D,S,SCRIPT_DESC)
  keep(C,D)
  ld(C,S,MODULE_CURRENT)
  ld(D,S,HEAP)
  keep(C,D)
  ld(G,R,LAZY_OUTER)
  ld(G,G,ENCLOSING_UNIT)
  mov D,S
  plus(D,STRINGS)
  ld(D,D,0)
  keep(G,D)
  minus(SP,LAZY_SAVED)
  ld(C,S,POOL_TOP)
  st(C,SP,LAZY_RUN)
  ld(C,S,POOL_END)
  st(C,SP,LAZY_RUN+8)
  ld(C,S,TEXT_END)
  st(C,SP,LAZY_TEXT)
  mov A,SP
  plus(A,LAZY_COPY)
  mov B,R
  imm(C,FNDESC_SIZE)
  system(memcpy)
  ld(G,SP,LAZY_SAVED)
  st(R,S,COMPILE_LAZY)
  mov C,SP
  st(C,S,COMPILE_FAIL_SP)
  imm(A,0)
  st(A,S,ARENA)
  st(A,S,EVAL_SITE)
  st(A,S,EVAL_TARGET)
  st(A,S,EVAL_VARS)
  st(A,S,PARSE_WITH)
  ld(A,G,UNIT_MODULE)
  st(A,S,MODULE_CURRENT)
  ld(A,G,UNIT_BLOCK)
  st(A,S,EVAL_BLOCK)
  ld(A,G,UNIT_POS)
  st(A,S,EVAL_POS)
  ld(A,G,UNIT_END)
  st(A,S,EVAL_END)
  mov C,S
  imm(D,SCRIPT_BYTES-0x100000)
  plus(C,D)
  ld(D,S,HEAP_START)
  cmp R,D
  hs 1f
  // The code of the main script has a range of its own before the pool. Without
  // a current run in the pool, its cells go there too.
  imm(C,0)
  st(C,S,POOL_TOP)
  st(C,S,POOL_END)
  st(C,S,TEXT_END)
  ld(C,S,LAZY_NEXT)
  st(C,S,HEAP)
  ld(C,S,LAZY_END)
  jump 2f
1:
#ifdef __aarch64__
  begin_dynamic_keys
#endif
2:
  st(C,S,COMPILE_HEAP_LIMIT)
  ld(A,G,UNIT_TEXT)
  jnz(A,3f)
  ld(A,S,SOURCE_COPY)
3:
  st(A,S,SOURCE)
  ld(R,R,FN_SIZE)
  invoke(Lcompile_arena)
  ld(A,SP,LAZY_SAVED)
  ld(A,A,UNIT_SKELETON)
  st(A,S,PARSE_SKELETON)
  invoke(Lcompile_lazy_scopes)
  invoke(Lparse_lazy_function)
  ld(R,A,AST_A)
  ld(A,S,COMPILE_LAZY)
  ld32(a,A,LAZY_FLAGS)
  ld(B,R,FUNC_FLAGS)
  bits(B,A)
  ld(A,SP,LAZY_SAVED)
  ld(A,A,UNIT_FLAGS)
  bits(B,A)
  st(B,R,FUNC_FLAGS)
4:
  ld(A,S,PARSE_SCOPE)
  jz(A,5f)
  invoke(Lparse_scope_close)
  jump 4b
5:
  invoke(Lparse_cover_end)
  invoke(Lgen_functions)
  mov A,S
  ld(B,S,ARENA)
  ld(C,S,ARENA_TOP)
  system(js_vm_recycle)
  imm(R,0)
  jump Lcompile_lazy_restore
// In: R = -1 for a syntax error or the kind of another one
Lcompile_lazy_fail:
  ld(A,S,COMPILE_FAIL_SP)
  mov SP,A
  ld(A,S,COMPILE_LAZY)
  mov B,SP
  plus(B,LAZY_COPY)
  imm(C,FNDESC_SIZE)
  system(memcpy)
  ld(A,S,ARENA)
  jz(A,Lcompile_lazy_restore)
  imm(B,ARENA_SIZE)
  system(js_vm_release)
Lcompile_lazy_restore:
  // Names of a failed compilation can stay in use, so keep all that it wrote.
  ld(F,SP,LAZY_RUN)
  ld(G,SP,LAZY_RUN+8)
  ld(T,SP,LAZY_TEXT)
  plus(SP,LAZY_SAVED)
  take(C,D)
  gen_unit_save C,B
  ld(E,S,COMPILE_LAZY)
  take(A,B)
  st(A,S,MODULE_CURRENT)
  ld(A,S,HEAP_START)
  cmp E,A
  hs 1f
  st(F,S,POOL_TOP)
  st(G,S,POOL_END)
  st(T,S,TEXT_END)
  ld(A,S,HEAP)
  st(A,S,LAZY_NEXT)
  st(B,S,HEAP)
  // Runs start behind the BigInts of the script.
  mov B,S
  plus(B,STRINGS)
  ld(A,B,0)
  cmp A,D
  eq 1f
  st(A,B,8)
1:
  compile_eval_restore
  st(A,S,COMPILE_LAZY)
  take(P,K)
  jnz(R,2f)
  take(E,H)
  take(C,D)
  take(A,B)
  leave
2:
  plus(SP,48)
  mov B,R
#ifdef __aarch64__
  take(R,x30)
#else
  pop R
  add SP,8
#endif
  cmp B,-1
  eq Lraise_syntax
  ld(A,S,SYNTAX_MESSAGE)
  jump Lraise_error

// Rebuild the functions and scopes around a function that was parsed before.
// Lparse_eval_name adds the variables that the code uses.
// In: COMPILE_LAZY = descriptor, J = arena
// Out: PARSE_FN, PARSE_SCOPE
// Clobbers: A, B, C, D, E, F, G, H, T, J
// Preserves: P, K, S, R
Lcompile_lazy_scopes:
  entry
  ld(R,S,COMPILE_LAZY)
  ld(G,R,LAZY_OUTER)
  // Outer functions come first in the arena.
  mov F,G
1:
  parse_alloc FUNC_BYTES
  ld(F,F,ENCLOSING_PARENT)
  jnz(F,1b)
  mov D,A
  st(D,S,PARSE_FN)
2:
  st(G,D,FUNC_RECORD)
  ld32(a,G,ENCLOSING_FLAGS)
  st(A,D,FUNC_FLAGS)
  ld32(a,G,ENCLOSING_NCONTEXT)
  st(A,D,FUNC_NCONTEXT)
  ld32(a,G,ENCLOSING_NITER)
  st32(a,D,FUNC_NITER)
  ld32(a,G,ENCLOSING_ONCE)
  jz(A,3f)
  // Lgen_binds_once looks for the statement.
  st(J,D,FUNC_BODY)
  imm(A,AST_SUPER_CALL)
  st32(a,J,AST_KIND)
  plus(J,24)
3:
  ld(C,G,ENCLOSING_OUTER)
  mov B,C
  mask(B,OUTER_ALL)
  mask(C,-1-OUTER_ALL)
  jz(C,5f)
  mov E,D
  mov F,G
4:
  minus(E,FUNC_BYTES)
  ld(F,F,ENCLOSING_PARENT)
  cmp F,C
  ne 4b
  bits(B,E)
5:
  st(B,D,FUNC_OUTER)
  ld(G,G,ENCLOSING_PARENT)
  jz(G,6f)
  mov A,D
  minus(A,FUNC_BYTES)
  st(A,D,FUNC_PARENT)
  mov D,A
  jump 2b
6:
  // The scopes, innermost first. T links to the next one.
  ld(G,R,LAZY_NAMES)
  ld(D,S,PARSE_FN)
  mov T,S
  imm(A,PARSE_SCOPE)
  plus(T,A)
7:
  jz(G,81f)
  ld(A,G,NAMES_FN)
8:
  ld(B,D,FUNC_RECORD)
  cmp A,B
  eq 81f
  ld(D,D,FUNC_PARENT)
  jump 8b
81:
  parse_alloc SCOPE_SIZE
  st(G,A,SCOPE_NAMES)
  st(D,A,SCOPE_FN)
  imm(B,SCOPE_FUNCTION)
  st(B,A,SCOPE_KIND)
  st(A,T,0)
  // The last one has no names and looks for globals.
  jz(G,9f)
  mov T,A
  plus(T,SCOPE_PARENT)
  ld(G,G,NAMES_PARENT)
  jump 7b
9:
  leave

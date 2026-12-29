// The code of a direct eval, from the cache if the site ran the same text.
// In: A = the source text, B = the record of the call site
// Out: A = descriptor
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Leval_code:
  // The site starts with a strict bit or the descriptor of a precompiled
  // literal. Each run gets a fresh frame.
  ld(C,B,0)
  cmp C,1
  ls 1f
  mov A,C
  ret
1:
  entry
  keep(A,B)
  imm(C,0)
  invoke(Leval_find)
  take(C,B)
  jnz(A,3f)
  keep(B,B)
  mov A,C
  // A tagged template clears this, because it is new in every evaluation.
  imm(C,1)
  st(C,B,-8)
  invoke(Lcompile_eval)
  mov D,A
  mov A,B
  take(B,C)
  ld(C,B,-8)
  jz(C,2f)
  imm(C,0)
  invoke(Leval_keep)
  jump 3f
2:
  mov A,D
3:
  leave

// The row for a text in the cache.
// In: A = text, B = site (EVAL_ROW_SITE), EVAL_CACHE = rows
// Out: A = row
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Leval_row:
  entry
  keep(A,B)
  system(strlen)
  take(C,D)
  shrq(D,3)
  cmp A,EVAL_LARGE
  hi 3f
  // The last characters differ most often.
  plus(C,A)
  imm(E,8)
  cmp A,E
  hs 1f
  mov E,A
1:
  jz(E,2f)
  minus(C,1)
  byte(f,C,0)
  mov G,D
  shlq(D,5)
  minus(D,G)
  plus(D,F)
  minus(E,1)
  jump 1b
2:
  calendar_const G,0x9e3779b1
  product D,G
  shlq(D,32)
  shrq(D,64-EVAL_ROW_BITS)
  jump 4f
3:
  imm(D,0)
4:
  // The size of a row is 5 << 3.
  mov A,D
  shlq(A,2)
  plus(A,D)
  shlq(A,3)
  ld(B,S,EVAL_CACHE)
  plus(A,B)
  leave

// In: A = text, B = site (EVAL_ROW_SITE), C = parameter boundary
// Out: A = descriptor, or 0
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Leval_find:
  ld(D,S,EVAL_CACHE)
  jnz(D,1f)
  imm(A,0)
  ret
1:
  entry
  keep(A,B)
  keep(C,C)
  invoke(Leval_row)
  mov R,A
  take(C,D)
  take(A,B)
  ld(D,R,EVAL_ROW_SITE)
  cmp D,B
  ne 2f
  ld(D,R,EVAL_ROW_PART)
  cmp D,C
  ne 2f
  ld(D,R,EVAL_ROW_NAMES)
  ld(E,S,NEXT_NAME)
  cmp D,E
  ne 2f
  ld(B,R,EVAL_ROW_TEXT)
  system(strcmp)
  jnz(A,2f)
  ld(A,R,EVAL_ROW_CODE)
  leave
2:
  imm(A,0)
  leave

// In: A = text that lives as long as the code, B = site (EVAL_ROW_SITE),
//   C = parameter boundary, D = descriptor
// Out: A = descriptor
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Leval_keep:
  entry
  keep(A,B)
  keep(C,D)
  ld(D,S,EVAL_CACHE)
  jnz(D,2f)
  imm(C,EVAL_ROWS*EVAL_ROW_SIZE)
  invoke(Lallocate_cell)
  st(C,S,EVAL_CACHE)
  imm(D,0)
  imm(E,EVAL_ROWS*EVAL_ROW_SIZE/8)
1:
  st(D,C,0)
  plus(C,8)
  minus(E,1)
  jnz(E,1b)
2:
  invoke(Leval_row)
  mov R,A
  take(C,A)
  take(D,B)
  st(B,R,EVAL_ROW_SITE)
  st(C,R,EVAL_ROW_PART)
  st(D,R,EVAL_ROW_TEXT)
  st(A,R,EVAL_ROW_CODE)
  ld(C,S,NEXT_NAME)
  st(C,R,EVAL_ROW_NAMES)
  leave

// Compile eval code at run time. A = the source text, B = the
// record of the call site (see Lgen_snapshot). Returns the descriptor of
// the code in A and the copy of its text in B.
Lcompile_eval:
  entry
  keep(P,K)
  ld(C,S,SOURCE_COPY)
  keep(J,C)
  ld(C,S,SOURCE)
  ld(D,S,SCRIPT_DESC)
  keep(C,D)
  st(B,S,EVAL_SITE)
  ld(C,S,EVAL_PENDING)
  jz(C,11f)
  mov C,SP
  st(C,B,-40)
  jump 2f
11:
#ifdef __aarch64__
  begin_dynamic_keys
#endif
  imm(C,0)
  st(C,S,ARENA)
  st(C,S,EVAL_POS)
  st(C,S,EVAL_END)
  imm(C,-1)
  st(C,S,EVAL_BLOCK)
  mov C,S
  imm(D,SCRIPT_BYTES-0x100000)
  plus(C,D)
  st(C,S,COMPILE_HEAP_LIMIT)
  mov C,SP
  st(C,S,COMPILE_FAIL_SP)
2:
  // Function sources point into a copy in the compile heap.
  st(A,S,SOURCE)
  ld(B,S,EVAL_SITE)
  ld(C,B,-16)
  cmp C,-5
  ne 21f
  ld(C,B,-8)
  ld(D,S,POOL_START)
  cmp C,D
  hs 20f
  // Script code has a range reserved before the runtime pool.
  ld(E,S,HEAP)
  st(E,B,-48)
  ld(D,S,LAZY_NEXT)
  st(D,S,HEAP)
  ld(D,S,LAZY_END)
  st(D,S,COMPILE_HEAP_LIMIT)
  imm(D,0)
  st(D,S,EVAL_BLOCK)
  // The script already owns the source through the closing brace.
  ld(R,B,-24)
  jump 22f
20:
  ld(R,B,-24)
  mov A,R
  plus(A,8)
  mask(A,-8)
  invoke(Lgen_heap)
  ld(B,S,SOURCE)
  st(A,S,SOURCE)
  mov C,R
  system(memcpy)
  jump 22f
21:
  system(strlen)
  mov R,A
  plus(A,8)
  mask(A,-8)
  ld(B,S,EVAL_SITE)
  ld(B,B,-16)
  cmp B,0
  negv 11f
  invoke(Lgen_heap)
  jump 12f
11:
  // A global source record holds its mode, parameter boundary and text.
  // Indirect eval (-1) seals its input, and a host script (-3) is a new
  // string. Keep a large pooled string only at the start of its allocation
  // so a suffix won't pin a large parent.
  bits(B,2)
  cmp B,-1
  ne 111f
  ld(C,S,SOURCE)
  ld(D,S,POOL_START)
  minus(C,D)
  imm(D,POOL_BYTES)
  cmp C,D
  hs 111f
  shrq(C,3)
  jz(C,111f)
  ld(D,S,POOL_MARK)
  plus(C,D)
  byte(d,C,-1)
  mask(D,127)
  cmp D,127
  ne 111f
  imm(A,0)
111:
  keep(A,A)
  plus(A,24)
  invoke(Lgen_heap)
  ld(B,S,EVAL_SITE)
  st(A,B,-8)
  ld(C,B,-16)
  st(C,A,0)
  ld(C,B,-24)
  st(C,A,8)
  take(B,C)
  jnz(B,112f)
  ld(C,S,SOURCE)
  st(C,A,16)
  jump 22f
112:
  mov C,A
  plus(C,24)
  st(C,A,16)
  mov A,C
12:
  ld(B,S,SOURCE)
  st(A,S,SOURCE)
  mov C,R
  plus(C,1)
  system(memcpy)
22:
  ld(B,S,REALM_ROOT)
  plus(B,CACHE_PAGE)
  ld(A,B,ARENA_CACHE-CACHE_PAGE)
  jz(A,23f)
  imm(C,0)
  st(C,B,ARENA_CACHE-CACHE_PAGE)
  jump 24f
23:
  imm(A,ARENA_SIZE)
  system(js_vm_arena)
  jz(A,Lcompile_limit)
24:
  st(A,S,ARENA)
  mov J,A
  // Reserve one slot per two source bytes, plus keywords and short
  // names. The table stays at most half full.
  plus(R,256)
  imm(B,512)
  imm(A,NAME_SLOTS)
1:
  cmp B,R
  hs 2f
  shlq(B,1)
  cmp B,A
  lo 1b
2:
  invoke(Lcompile_arena_setup)
  mov A,S
  system(js_debug_source)
  ld(B,S,EVAL_SITE)
  ld(B,B,-16)
  cmp B,-3
  ne 11f
  ld(P,S,SOURCE)
  invoke(Lparse_program)
  jump 12f
11:
  cmp B,-5
  ne 111f
  ld(A,S,EVAL_BLOCK)
  jz(A,Lcompile_lazy_body)
  imm(A,0)
  jump 112f
111:
  invoke(Lcompile_eval_scopes)
112:
  ld(P,S,SOURCE)
  invoke(Lcompile_eval_program)
12:
  invoke(Lgen_functions)
Lcompile_eval_recycle:
  mov A,S
  ld(B,S,ARENA)
  ld(C,S,ARENA_TOP)
  system(js_vm_recycle)
  ld(R,S,SCRIPT_DESC)
  jump 1f
// Invalid source is a runtime exception only if this eval executes. Keep the
// strict bit of the site, so that the eval compiles it again.
Lcompile_eval_early:
  ld(R,A,0)
  ld(A,A,-40)
  mov SP,A
  ld(A,S,ARENA)
  imm(B,ARENA_SIZE)
  system(js_vm_release)
1:
  ld(B,S,SOURCE)
  compile_eval_restore
  mov A,R
  take(P,K)
  leave
// The heap keeps what the failed compilation used: run-time interned keys
// may point into it.
Lcompile_eval_fail:
  ld(A,S,COMPILE_FAIL_SP)
  mov SP,A
  ld(A,S,ARENA)
  jz(A,1f)
  imm(B,ARENA_SIZE)
  system(js_vm_release)
1:
  ld(A,S,EVAL_SITE)
  ld(B,A,-16)
  cmp B,-5
  ne 11f
  ld(C,A,-48)
  jz(C,11f)
  ld(D,S,HEAP)
  st(D,S,LAZY_NEXT)
  st(C,S,HEAP)
11:
  cmp B,-3
  ne 12f
  ld(C,A,-40)
  st(C,S,NEXT_NAME)
  ld(C,A,-48)
  st(C,S,SLOTS)
12:
  cmp B,-4
  ne 13f
  cmp R,-1
  ne 13f
  // The caller distinguishes parse errors from exceptions thrown by JS.
  compile_eval_restore
  literal Tag+ShadowSyntax
  jump Lraise
13:
  compile_eval_restore
  mov B,R
  take(P,K)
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

// Build the functions and scopes that eval code sees from the record at
// EVAL_SITE: a function for each context of the caller and a scope for each
// one with names. Lparse_eval_name adds the variables that the code uses.
// In: EVAL_SITE = record, J = arena
// Out: A = function of the caller's context
// Clobbers: B, C, D, E, F, G, H, T, J
// Preserves: P, K, S, R
Lcompile_eval_scopes:
  entry
  ld(R,S,EVAL_SITE)
  // The deepest context.
  imm(H,0)
  ld(A,R,SITE_TARGET)
  imm(B,-1)
  cmp A,B
  eq 1f
  shrq(A,32)
  mov H,A
1:
  ld32(a,R,-44)
  cmp A,H
  ls 11f
  mov H,A
11:
  ld32(g,R,SITE_OBJECTS)
  mov F,R
  plus(F,SITE_LIST)
2:
  jz(G,3f)
  ld32(a,F,0)
  cmp A,H
  ls 21f
  mov H,A
21:
  plus(F,8)
  minus(G,1)
  jump 2b
3:
  ld32(a,R,SITE_HOPS)
  ld(G,R,SITE_NAMES)
31:
  jz(G,32f)
  ld32(b,G,NAMES_UP)
  plus(A,B)
  ld(G,G,NAMES_PARENT)
  jump 31b
32:
  cmp A,H
  ls 33f
  mov H,A
33:
  // The functions from the outermost in, in an array at E.
  mov A,H
  plus(A,1)
  shlq(A,3)
  mov E,J
  plus(J,A)
  imm(G,0)
4:
  parse_alloc FUNC_BYTES
  imm(B,1)
  st(B,A,FUNC_NCONTEXT)
  st(G,A,FUNC_PARENT)
  st(G,A,FUNC_OUTER)
  mov G,A
  mov B,H
  shlq(B,3)
  plus(B,E)
  st(A,B,0)
  jz(H,5f)
  minus(H,1)
  jump 4b
5:
  keep(G,G)
  // The eval objects and the function that takes declarations.
  ld32(g,R,SITE_OBJECTS)
  mov F,R
  plus(F,SITE_LIST)
6:
  jz(G,7f)
  ld32(a,F,0)
  shlq(A,3)
  plus(A,E)
  ld(A,A,0)
  ld(B,A,FUNC_FLAGS)
  bits(B,FUNC_FLAG_EVAL_CALL)
  st(B,A,FUNC_FLAGS)
  ld32(b,F,4)
  st(B,A,FUNC_EVAL_SLOT)
  plus(F,8)
  minus(G,1)
  jump 6b
7:
  imm(A,0)
  ld(B,R,SITE_TARGET)
  imm(C,-1)
  cmp B,C
  eq 71f
  shrq(B,32)
  shlq(B,3)
  plus(B,E)
  ld(A,B,0)
71:
  st(A,S,EVAL_TARGET)
  // The scopes, innermost first. T links to the next one.
  imm(A,0)
  st(A,S,EVAL_VARS)
  st(A,S,PARSE_SCOPE)
  mov T,S
  imm(A,PARSE_SCOPE)
  plus(T,A)
  ld(G,R,SITE_NAMES)
  ld32(h,R,SITE_HOPS)
8:
  jz(G,9f)
  parse_alloc SCOPE_SIZE
  st(G,A,SCOPE_NAMES)
  st(G,A,SCOPE_EVAL)
  imm(B,SCOPE_FUNCTION)
  st(B,A,SCOPE_KIND)
  mov B,H
  shlq(B,3)
  plus(B,E)
  ld(B,B,0)
  st(B,A,SCOPE_FN)
  st(A,T,0)
  mov T,A
  plus(T,SCOPE_PARENT)
  ld(B,R,SITE_OWN)
  cmp B,G
  ne 81f
  st(A,S,EVAL_VARS)
81:
  ld32(b,G,NAMES_UP)
  plus(H,B)
  ld(G,G,NAMES_PARENT)
  jump 8b
9:
  take(A,B)
  leave

// The program of eval code. A = the function of the caller's context.
Lcompile_eval_program:
  entry
  keep(A,A)
  parse_alloc FUNC_BYTES
  mov R,A
  take(A,B)
  st(A,R,FUNC_PARENT)
  st(R,S,PARSE_FN)
  st(R,S,PARSE_FUNCTIONS)
  st(R,S,PARSE_FN_TAIL)
  ld(A,S,EVAL_SITE)
  ld32(b,A,-32)
  ld32(c,A,-28)
  imm(D,FUNC_FLAG_METHOD+FUNC_FLAG_FIELD)
  bits(D,FUNC_FLAG_DERIVED)
  mask(C,D)
  ld(A,A,0)
  mask(A,FUNC_FLAG_STRICT)
  bits(A,FUNC_FLAG_SCRIPT)
  bits(A,C)
  jz(B,1f)
  bits(A,FUNC_FLAG_TARGET+FUNC_FLAG_HAS_ARROW)
1:
  st(A,R,FUNC_FLAGS)
  st(P,R,FUNC_START)
  ld(B,S,EVAL_SITE)
  ld(G,B,-56)
  mov T,R
  plus(T,FUNC_WITH)
10:
  jz(G,11f)
  parse_alloc 56
  st(A,J,0)
  st(J,T,0)
  mov T,J
  plus(T,8)
  plus(J,16)
  ld32(c,G,16)
  st(C,A,AST_C)
  ld(C,R,FUNC_PARENT)
  ld32(b,G,20)
12:
  jz(B,13f)
  ld(C,C,FUNC_PARENT)
  minus(B,1)
  jump 12b
13:
  st(C,A,AST_D)
  // Insert the object environment after any nearer block bindings.
  ld(C,S,PARSE_SCOPE)
  mov F,A
  imm(A,SCOPE_BLOCK)
  invoke(Lparse_scope_open)
  st(A,F,AST_WITH_SCOPE)
  ld(B,R,FUNC_PARENT)
  st(B,A,SCOPE_FN)
  ld(B,G,8)
  st(B,A,SCOPE_EVAL)
  mov D,S
  imm(E,PARSE_SCOPE)
  plus(D,E)
14:
  jz(C,15f)
  ld(E,C,SCOPE_EVAL)
  cmp E,B
  eq 15f
  st(C,D,0)
  mov D,C
  ld(C,C,SCOPE_PARENT)
  jump 14b
15:
  st(A,D,0)
  st(C,A,SCOPE_PARENT)
  ld(G,G,0)
  jump 10b
11:
  imm(A,SCOPE_EVAL_CODE)
  invoke(Lparse_scope_open)
  st(A,R,FUNC_SCOPE)
  invoke(Llex_next)
  ld(A,S,EVAL_SITE)
  ld(B,A,-16)
  cmp B,-5
  eq 161f
  cmp B,-2
  ne 16f
  // The whole source must be a single function expression.
161:
  invoke(Lparse_primary)
  cmp K,TOK_EOF
  ne Lcompile_reject
  ld32(b,A,AST_KIND)
  cmp B,AST_FUNCTION
  ne Lcompile_reject
  ld(B,A,AST_A)
  ld(B,B,FUNC_END)
  cmp B,P
  ne Lcompile_reject
  ld(B,S,EVAL_SITE)
  ld(B,B,-16)
  cmp B,-5
  ne 17f
  // Generate only the actual function, not a script creating a closure.
  ld(A,A,AST_A)
  st(A,S,PARSE_FUNCTIONS)
  imm(A,0)
  jump 17f
16:
  imm(A,TOK_EOF)
  invoke(Lparse_statements)
17:
  st(A,R,FUNC_BODY)
  st(P,R,FUNC_END)
  invoke(Lparse_annex_vars)
  invoke(Lparse_scope_close)
1:
  ld(B,S,PARSE_SCOPE)
  jz(B,2f)
  ld(D,R,FUNC_WITH)
10:
  jz(D,11f)
  ld(A,D,0)
  ld(D,D,8)
  ld(C,A,AST_WITH_SCOPE)
  cmp C,B
  ne 10b
  invoke(Lparse_with_refs)
11:
  invoke(Lparse_scope_close)
  jump 1b
2:
  mov A,R
  leave

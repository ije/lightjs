// The skeleton of a text lists the functions that can wait for their first call.
// The parser skips them and only replays what they do to the code around them.
// It has offsets into the text and nothing that depends on the engine's state.

.macro skip_index reg,tmp
  mov \tmp,\reg
  shlq(\reg,2)
  plus(\reg,\tmp)
  shlq(\reg,2)
.endm

// Decide if a function can wait for its first call.
// In: R = function (FUNC_*) after parsing
// Out: A = 1 if it can, or 0
// Clobbers: B, C
// Preserves: D, E, F, G, H, T, P, K, J, S, R
Lskeleton_waits:
  imm(A,0)
  ld(B,R,FUNC_PARENT)
  jz(B,9f)
  ld(C,S,DEBUG_STATE)
  jnz(C,9f)
  ld32(c,R,FUNC_AT)
  jz(C,9f)
  shrq(C,31)
  jnz(C,9f)
  // Evals and with find names at run time.
  ld(C,R,FUNC_WITH)
  jnz(C,9f)
  ld(C,R,FUNC_FLAGS)
  mask(C,FUNC_FLAG_EVAL)
  jnz(C,9f)
  ld(C,S,EVAL_SITE)
  jz(C,1f)
  ld(C,C,-16)
  cmp C,0
  negv 1f
  ret
1:
  ld(C,B,FUNC_FLAGS)
  mask(C,FUNC_FLAG_EVAL_CALL)
  jnz(C,9f)
  ld(C,B,FUNC_FLAGS)
  mask(C,FUNC_FLAG_WITH)
  jnz(C,9f)
  ld(B,B,FUNC_PARENT)
  jnz(B,1b)
  imm(A,1)
9:
  ret

// Write the skeleton of the parsed text.
// In: PARSE_FUNCTIONS
// Out: PARSE_SKELETON = skeleton (SKELETON_*), or 0 without such a function
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lskeleton_write:
  entry
  // G functions with H names.
  imm(G,0)
  imm(H,0)
  ld(R,S,PARSE_FUNCTIONS)
1:
  invoke(Lskeleton_waits)
  jz(A,4f)
  plus(G,1)
  ld(D,R,FUNC_FREE)
2:
  jz(D,4f)
  ld(A,D,FREE_REF)
  ld(A,A,AST_B)
  jz(A,3f)
  plus(H,1)
3:
  ld(D,D,FREE_NEXT)
  jump 2b
4:
  ld(R,R,FUNC_NEXT)
  jnz(R,1b)
  jz(G,9f)
  mov A,G
  skip_index A,B
  shlq(H,2)
  plus(A,H)
  plus(A,SKELETON_LIST+7)
  mask(A,-8)
  keep(G,G)
  invoke(Lgen_heap)
  take(G,H)
  st(A,S,PARSE_SKELETON)
  st32(g,A,SKELETON_COUNT)
  // F = next function, E = next name, T = number of names so far.
  mov F,A
  plus(F,SKELETON_LIST)
  mov E,G
  skip_index E,B
  plus(E,F)
  imm(T,0)
  ld(R,S,PARSE_FUNCTIONS)
5:
  invoke(Lskeleton_waits)
  jz(A,8f)
  ld32(a,R,FUNC_AT)
  st32(a,F,SKIP_AT)
  ld32(a,R,FUNC_STOP)
  st32(a,F,SKIP_END)
  ld(A,R,FUNC_FLAGS)
  imm32 B,SKIP_FLAG_BITS
  mask(A,B)
  // An arrow has none of its own bits here.
  ld32(b,R,FUNC_UP)
  mov C,B
  mask(C,FUNC_FLAG_HAS_ARROW)
  bits(A,C)
  mov C,B
  mask(C,FUNC_FLAG_TARGET)
  bits(A,C)
  mask(B,FUNC_FLAG_SUPER_ARROW)
  jz(B,51f)
  bits(A,FUNC_FLAG_SUPER)
51:
  ld(B,R,FUNC_NPARAMS)
  st16(b,F,SKIP_NPARAMS)
  // The length is the number of parameters before the first initializer.
  ld(D,R,FUNC_DEFAULTS)
  jz(D,54f)
  bits(A,FUNC_FLAG_PARAMETERS)
  ld(B,R,FUNC_NPARAMS)
  ld(C,R,FUNC_FLAGS)
  mask(C,FUNC_FLAG_REST)
  jz(C,52f)
  minus(B,1)
52:
  jz(D,54f)
  ld(C,D,8)
  jnz(C,53f)
  ld(D,D,16)
  jump 52b
53:
  ld(B,D,DEFAULT_REGISTER)
54:
  st16(b,F,SKIP_LENGTH)
  st32(a,F,SKIP_FLAGS)
  ld(D,R,FUNC_FREE)
6:
  jz(D,7f)
  ld(A,D,FREE_REF)
  ld(A,A,AST_B)
  jz(A,61f)
  ld32(a,D,FREE_PLACE)
  st32(a,E,0)
  plus(E,4)
  plus(T,1)
61:
  ld(D,D,FREE_NEXT)
  jump 6b
7:
  st32(t,F,SKIP_NAMES)
  plus(F,SKIP_SIZE)
8:
  ld(R,R,FUNC_NEXT)
  jnz(R,5b)
9:
  leave

// Find a function that the parser can skip. The parser moves forward except for
// the heads of arrows, so the last place is close.
// In: A = offset of its first token (FUNC_AT)
// Out: A = record (SKIP_*), or 0
// Clobbers: B, C, D, E
// Preserves: F, G, H, T, P, K, J, S, R
Lskeleton_find:
  ld(C,S,PARSE_SKELETON)
  jz(C,9f)
  ld32(b,C,SKELETON_COUNT)
  skip_index B,E
  plus(C,SKELETON_LIST)
  plus(B,C)
  ld(D,S,PARSE_SKIP)
  jnz(D,1f)
  mov D,C
1:
  cmp D,B
  hs 2f
  ld32(e,D,SKIP_AT)
  cmp E,A
  hs 2f
  plus(D,SKIP_SIZE)
  jump 1b
2:
  cmp D,C
  ls 3f
  ld32(e,D,SKIP_AT-SKIP_SIZE)
  cmp E,A
  lo 3f
  minus(D,SKIP_SIZE)
  jump 2b
3:
  st(D,S,PARSE_SKIP)
  cmp D,B
  hs 9f
  ld32(e,D,SKIP_AT)
  cmp E,A
  ne 9f
  mov A,D
  ret
9:
  imm(A,0)
  ret

// Skip a function.
// In: A = record (SKIP_*), R = its FUNC_*
// Out: PARSE_FN = the function, P = its end, K = -1
// Clobbers: A, B, C, D, E, F, G, H, T, J
// Preserves: S, R
Lskeleton_skip:
  entry
  mov K,A
  ld32(b,K,SKIP_END)
  ld(A,S,SOURCE)
  plus(B,A)
  st(B,R,FUNC_END)
  ld16(b,K,SKIP_NPARAMS)
  st(B,R,FUNC_NPARAMS)
  parse_alloc SCOPE_SIZE
  st(A,R,FUNC_SCOPE)
  ld(B,S,PARSE_SCOPE)
  st(B,A,SCOPE_PARENT)
  st(R,A,SCOPE_FN)
  st(R,S,PARSE_FN)
  imm(A,-1)
  st(A,R,FUNC_BODY)
  ld32(g,K,SKIP_FLAGS)
  mov B,G
  mask(B,FUNC_FLAG_PARAMETERS)
  jz(B,1f)
  xorq(G,B)
  // Only the length needs the initializers.
  parse_alloc 48
  st(A,R,FUNC_DEFAULTS)
  st(A,A,8)
  ld16(b,K,SKIP_LENGTH)
  st(B,A,DEFAULT_REGISTER)
1:
  mov B,G
  mask(B,FUNC_FLAG_ARROW)
  jz(B,3f)
  mov E,G
  mask(E,FUNC_FLAG_HAS_ARROW+FUNC_FLAG_TARGET)
  mov B,G
  mask(B,FUNC_FLAG_SUPER)
  jz(B,2f)
  bits(E,FUNC_FLAG_SUPER_ARROW)
2:
  mask(G,-1-FUNC_FLAG_HAS_ARROW-FUNC_FLAG_TARGET)
  mask(G,-1-FUNC_FLAG_SUPER)
  jz(E,3f)
  invoke(Lparse_use_outer)
3:
  st(G,R,FUNC_FLAGS)
  // Refer to the names once more. R = the next one.
  keep(R,R)
  ld(D,S,PARSE_SKELETON)
  ld32(a,D,SKELETON_COUNT)
  skip_index A,E
  plus(D,SKELETON_LIST)
  plus(A,D)
  ld32(b,K,SKIP_NAMES)
  shlq(B,2)
  plus(B,A)
  mov R,A
  cmp K,D
  ls 4f
  ld32(c,K,SKIP_NAMES-SKIP_SIZE)
  shlq(C,2)
  plus(R,C)
4:
  keep(B,B)
5:
  ld(B,SP,0)
  cmp R,B
  hs 6f
  ld32(a,R,0)
  mask(A,SKIP_PLACE)
  ld(P,S,SOURCE)
  plus(P,A)
  invoke(Llex_next)
  invoke(Lparse_ident)
  ld32(b,R,0)
  mov C,B
  mask(C,0x7fffffff)
  st32(c,A,AST_POS)
#ifdef __aarch64__
  tbz B,31,51f
  ld(C,A,AST_D)
  bits(C,2)
  st(C,A,AST_D)
51:
#endif
  plus(R,4)
  jump 5b
6:
  take(A,B)
  take(R,A)
  ld(P,R,FUNC_END)
  imm(K,-1)
  leave

// Record that function C, whose last scope closes, uses the name of a reference
// from outside.
// In: A = reference, C = function
// Clobbers: B, C, D, E, J
// Preserves: A, F, G, H, T, P, K, S, R
Lskeleton_free:
  ld32(e,A,AST_POS)
  mov D,E
  shrq(D,31)
  jz(D,1f)
  // Parentheses only matter to the flags.
  mask(E,SKIP_PLACE)
1:
#ifdef __aarch64__
  ld(D,A,AST_D)
  ubfx D,D,1,1
  orr E,E,D,lsl 31
#endif
  ld(B,A,AST_A)
  ld(D,B,NAME_FREE)
  jz(D,2f)
  ld(D,D,FREE_FN)
  cmp D,C
  ne 2f
  // One mark for all references: the flags of any, bit 31 of all.
  ld(D,B,NAME_FREE)
  ld32(b,D,FREE_PLACE)
  mov C,E
  mask(C,VAR_STRING+VAR_APPEND)
  bits(C,B)
  shrq(E,31)
  jnz(E,11f)
  mask(C,0x7fffffff)
11:
  st32(c,D,FREE_PLACE)
  ret
2:
  st(J,B,NAME_FREE)
  st(C,J,FREE_FN)
  st(A,J,FREE_REF)
  st32(e,J,FREE_PLACE)
  ld(B,C,FUNC_FREE)
  st(B,J,FREE_NEXT)
  st(J,C,FUNC_FREE)
  plus(J,FREE_SIZE)
  ret

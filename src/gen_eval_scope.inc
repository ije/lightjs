// Record the names visible to direct eval and to late bindings.

// Eval code may declare a name in the eval object of a function between
// a reference and its binding. Before a load (B=0), store (1) or delete
// (2) of identifier node A, emit OP_EvalVar for those objects. Returns the
// address of its jump operand, to point past the access that follows, or
// 0 when there are none. The record is the tagged name, the count and a
// pair of context hops and slot (32 bits each) for each object.
Lgen_eval_check:
  entry
  keep(A,B)
  ld(H,A,AST_B)
  jz(H,1f)
  ld(H,H,VAR_FN)
  ld16(d,A,AST_D)
  mask(D,1)
  jz(D,1f)
  ld(H,H,FUNC_PARENT)
1:
  imm(G,0)
  ld(C,S,PARSE_FN)
2:
  cmp C,H
  eq 3f
  jz(C,3f)
  ld(D,C,FUNC_FLAGS)
  mask(D,FUNC_FLAG_EVAL_CALL)
  jz(D,21f)
  plus(G,1)
21:
  ld(C,C,FUNC_PARENT)
  jump 2b
3:
  imm(R,0)
  jz(G,6f)
  mov A,G
  shlq(A,3)
  plus(A,16)
  invoke(Lgen_heap)
  mov R,A
  ld(B,SP,0)
  ld(B,B,AST_A)
  ld(B,B,NAME_KEY)
  imm(C,StrTag)
  bits(B,C)
  st(B,R,0)
  st(G,R,8)
  mov G,R
  plus(G,16)
  ld(F,S,PARSE_FN)
4:
  cmp F,H
  eq 6f
  jz(F,6f)
  ld(D,F,FUNC_FLAGS)
  mask(D,FUNC_FLAG_EVAL_CALL)
  jz(D,5f)
  mov D,F
  invoke(Lgen_depth_fn)
  st32(b,G,0)
  ld(B,F,FUNC_EVAL_SLOT)
  st32(b,G,4)
  plus(G,8)
5:
  ld(F,F,FUNC_PARENT)
  jump 4b
6:
  ld(A,S,GEN_WITH)
  jz(A,Lgen_eval_check_strict)
  ld(B,SP,0)
  ld16(b,B,AST_D+6)
  jz(B,Lgen_eval_check_strict)
  // The object environments a reference crosses, inside out.
  imm(A,72)
  invoke(Lgen_heap)
  mov F,R
  mov R,A
  imm(A,-1)
  st(A,R,8)
  imm(A,WITH_REF)
  ld(B,S,PARSE_FN)
  ld(B,B,FUNC_FLAGS)
  mask(B,FUNC_FLAG_STRICT)
  jz(B,59f)
  bits(A,STRICT_FN)
59:
  ld(B,SP,8)
  cmp B,6
  lo 60f
  // A call also needs the receiver selected by HasBinding.
  minus(B,5)
  shlq(B,3)
  st(B,R,16)
  imm(B,0)
  st(B,SP,8)
60:
  cmp B,2
  ne 61f
  plus(A,Delete)
61:
  st(A,R,32)
  ld(A,S,GEN_WITH)
  st(A,R,40)
  ld(B,SP,0)
  ld16(b,B,AST_D+6)
62:
  jz(A,63f)
  jz(B,63f)
  ld(A,A,0)
  minus(B,1)
  jump 62b
63:
  st(A,R,64)
  ld(A,SP,0)
  ld(A,A,AST_A)
  ld(A,A,NAME_KEY)
  imm(B,StrTag)
  bits(A,B)
  st(A,R,48)
  imm(A,1)
  st(A,R,56)
  // A closure can introduce eval declarations inside a captured with.
  // Merge by context depth, placing the function's eval object last
  // among the environments it owns.
  jz(F,Lgen_eval_check_strict)
  ld(H,F,8)
  plus(F,16)
  ld(T,R,40)
  mov G,R
  plus(G,40)
64:
  jz(H,68f)
  imm(A,40)
  invoke(Lgen_heap)
  st(A,G,0)
  mov G,A
  ld(B,R,64)
  cmp T,B
  eq 66f
  ld(C,T,32)
  ld32(b,F,0)
  plus(B,C)
  plus(B,1)
  cmp B,0
  negv 66f
  ld(B,T,24)
  st(B,A,24)
  st(C,A,32)
  ld(T,T,0)
  jump 64b
66:
  imm(B,1)
  st(B,A,16)
  ld32(b,F,4)
  plus(B,1)
  shlq(B,3)
  st(B,A,24)
  ld32(b,F,0)
  imm(C,-1)
  minus(C,B)
  st(C,A,32)
  plus(F,8)
  minus(H,1)
  jump 64b
68:
  st(T,G,0)
Lgen_eval_check_strict:
  jnz(R,8f)
  ld(B,SP,8)
  cmp B,5
  ne 9f
  ld(A,SP,0)
  ld(B,A,AST_B)
  jnz(B,9f)
  ld(B,S,PARSE_FN)
  ld(B,B,FUNC_FLAGS)
  mask(B,FUNC_FLAG_STRICT)
  jz(B,9f)
  // Remember an unresolvable strict reference across the right side.
  ld(A,A,AST_A)
  imm(B,STRICT_FN)
  invoke(Lgen_late_unique)
  mov R,A
  imm(B,-3)
  st(B,R,8)
8:
  mov A,R
  invoke(Lgen_operand)
  take(A,C)
  imm(A,OP_EvalVar)
  st16(a,J,0)
  st16(c,J,2)
  st16(b,J,4)
  mov A,J
  plus(A,6)
  plus(J,10)
  leave
9:
  plus(SP,16)
  imm(A,0)
  leave

// WHERE_EVAL variable A of sloppy eval code: declare it (B=3) or store the
// acc in it (B=4), in the caller's eval object or the global object.
Lgen_eval_declare:
  entry
  keep(A,B)
  imm(A,24)
  invoke(Lgen_heap)
  mov R,A
  ld(B,SP,0)
  ld(B,B,VAR_NAME)
  ld(B,B,NAME_KEY)
  imm(C,StrTag)
  bits(B,C)
  st(B,R,0)
  ld(D,S,EVAL_TARGET)
  jz(D,1f)
  imm(B,1)
  st(B,R,8)
  keep(D,D)
  invoke(Lgen_depth_fn)
  take(D,C)
  st32(b,R,16)
  ld(B,D,FUNC_EVAL_SLOT)
  st32(b,R,20)
1:
  mov A,R
  invoke(Lgen_operand)
  take(A,C)
  imm(A,OP_EvalVar)
  st16(a,J,0)
  st16(c,J,2)
  st16(b,J,4)
  imm(A,0)
  st32(a,J,6)
  plus(J,10)
  leave

// The record of a direct eval at scope A (SITE_*), which Lcompile_eval_scopes
// reads. An eval object is the target of declarations in sloppy eval code.
// In: A = scope
// Out: A = record
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lgen_snapshot:
  entry
  keep(A,A)
  // The scope of the caller's own variables.
  imm(T,0)
  ld(C,S,PARSE_FN)
  ld(D,C,FUNC_FLAGS)
  mov E,D
  mask(E,FUNC_FLAG_STRICT)
  jnz(E,1f)
  ld(T,C,FUNC_SCOPE)
  mask(D,FUNC_FLAG_SCRIPT)
  jz(D,1f)
  ld(T,S,EVAL_VARS)
1:
  st(T,SP,8)
  imm(G,0)
  ld(C,S,PARSE_FN)
2:
  jz(C,3f)
  ld(D,C,FUNC_FLAGS)
  mask(D,FUNC_FLAG_EVAL_CALL)
  jz(D,21f)
  plus(G,1)
21:
  ld(C,C,FUNC_PARENT)
  jump 2b
3:
  mov A,G
  keep(G,G)
  shlq(A,3)
  plus(A,SITE_HEAD+SITE_LIST)
  invoke(Lgen_heap)
  plus(A,SITE_HEAD)
  mov R,A
  take(G,H)
  st32(g,R,SITE_OBJECTS)
  ld(A,SP,0)
  invoke(Lgen_scope_names)
  st(A,R,SITE_NAMES)
  st32(b,R,SITE_HOPS)
  ld(T,SP,8)
  jz(T,4f)
  ld(A,T,SCOPE_NAMES)
  cmp A,1
  ls 4f
  st(A,R,SITE_OWN)
4:
  // The eval objects of the enclosing functions.
  mov F,R
  plus(F,SITE_LIST)
  ld(A,S,PARSE_FN)
5:
  jz(A,7f)
  ld(B,A,FUNC_FLAGS)
  mask(B,FUNC_FLAG_EVAL_CALL)
  jz(B,6f)
  mov D,A
  invoke(Lgen_depth_fn)
  st32(b,F,0)
  ld(B,A,FUNC_EVAL_SLOT)
  st32(b,F,4)
  plus(F,8)
6:
  ld(A,A,FUNC_PARENT)
  jump 5b
7:
  // Preserve each object environment and the names around it.
  ld(F,S,GEN_WITH)
8:
  jz(F,9f)
  keep(F,F)
  ld(A,F,8)
  invoke(Lgen_scope_names)
  keep(A,A)
  imm(A,24)
  invoke(Lgen_heap)
  take(H,B)
  take(F,B)
  ld(B,R,-56)
  st(B,A,0)
  st(A,R,-56)
  st(H,A,8)
  ld(B,F,24)
  shrq(B,3)
  st32(b,A,16)
  ld(B,F,32)
  imm(C,-1)
  minus(C,B)
  st32(c,A,20)
  st32(c,R,-44)
  ld(F,F,0)
  jump 8b
9:
  ld(D,S,PARSE_FN)
10:
  ld(C,D,FUNC_FLAGS)
  mask(C,FUNC_FLAG_ARROW)
  jz(C,101f)
  ld(D,D,FUNC_PARENT)
  jump 10b
101:
  invoke(Lgen_depth_fn)
  // Nonzero is the caller's saved new.target context slot plus one.
  ld(C,D,FUNC_FLAGS)
  mask(C,FUNC_FLAG_TARGET)
  jz(C,11f)
  ld(C,D,FUNC_NCONTEXT)
  minus(C,1)
  st32(c,R,-32)
  st32(b,R,-48)
11:
  ld(C,S,PARSE_FN)
  ld(D,D,FUNC_FLAGS)
  imm(E,FUNC_FLAG_METHOD+FUNC_FLAG_FIELD)
  bits(E,FUNC_FLAG_DERIVED)
  mask(E,D)
  mask(D,FUNC_FLAG_CLASS)
  jz(D,12f)
  bits(E,FUNC_FLAG_METHOD)
12:
  jz(E,13f)
  ld(D,C,FUNC_FLAGS)
  mask(D,FUNC_FLAG_ARROW)
  jz(D,13f)
  bits(E,FUNC_FLAG_SUPER_ARROW)
13:
  st32(e,R,-28)
  ld(D,C,FUNC_FLAGS)
  mask(D,FUNC_FLAG_STRICT)
  st(D,R,0)
  imm(A,-1)
  jnz(D,4f)
  ld(D,C,FUNC_FLAGS)
  mask(D,FUNC_FLAG_EVAL_CALL)
  jz(D,2f)
  mov D,C
  jump 3f
2:
  ld(D,S,EVAL_TARGET)
  jz(D,4f)
3:
  keep(D,D)
  invoke(Lgen_depth_fn)
  take(D,C)
  ld(A,D,FUNC_EVAL_SLOT)
  shlq(B,32)
  bits(A,B)
4:
  st(A,R,16)
  mov A,R
  plus(SP,16)
  leave

// The names from scope A outwards that a direct eval sees. Contexts have
// their final layout during code generation, so a scope needs one list.
// In: A = scope
// Out: A = names (NAMES_*) of the innermost scope that has any, or 0,
//   B = context hops to its function
// Clobbers: C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lgen_scope_names:
  entry
  mov R,A
  imm(A,0)
  keep(A,A)
  // F links to the next names. G is the hops of the last ones.
  mov F,SP
  imm(G,0)
1:
  jz(R,9f)
  keep(F,G)
  invoke(Lgen_scope_list)
  take(F,G)
  cmp A,1
  eq 5f
  st(A,F,NAMES_PARENT)
  ld(D,R,SCOPE_FN)
  invoke(Lgen_depth_fn)
  mov C,SP
  cmp F,C
  ne 3f
  st(B,SP,8)
  jump 4f
3:
  mov C,B
  minus(C,G)
  st32(c,F,NAMES_UP)
4:
  mov G,B
  mov F,A
5:
  ld(R,R,SCOPE_PARENT)
  jump 1b
9:
  take(A,B)
  leave

// The names from scope A outwards that a waiting function can use.
// In: A = scope
// Out: A = names of the innermost scope that has any, or 0
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lgen_lazy_names:
  entry
  mov R,A
  imm(A,0)
  keep(A,A)
1:
  jz(R,9f)
  invoke(Lgen_scope_list)
  cmp A,1
  eq 3f
  ld(B,SP,8)
  jnz(B,11f)
  st(A,SP,0)
  jump 12f
11:
  st(A,B,NAMES_PARENT)
12:
  st(A,SP,8)
  // Known names already have their parents.
  ld(B,A,NAMES_FN)
  jnz(B,9f)
  ld(A,R,SCOPE_FN)
  invoke(Lgen_enclosing)
  ld(B,SP,8)
  st(A,B,NAMES_FN)
3:
  ld(R,R,SCOPE_PARENT)
  jump 1b
9:
  take(A,B)
  leave

// Record what the parser needs to know about a function around waiting ones.
// In: A = function
// Out: A = record (ENCLOSING_*)
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lgen_enclosing:
  ld(B,A,FUNC_RECORD)
  jz(B,1f)
  mov A,B
  ret
1:
  entry
  check_stack 0,Lcompile_limit
  mov R,A
  imm(B,0)
  ld(A,R,FUNC_PARENT)
  jz(A,2f)
  invoke(Lgen_enclosing)
  mov B,A
  ld(C,B,ENCLOSING_UNIT)
  st(C,S,GEN_UNIT)
2:
  keep(B,B)
  ld(C,S,GEN_UNIT)
  jnz(C,4f)
  imm(A,UNIT_SIZE)
  invoke(Lgen_heap)
  st(A,S,GEN_UNIT)
  ld(B,S,MODULE_CURRENT)
  st(B,A,UNIT_MODULE)
  ld(B,S,PARSE_FUNCTIONS)
  ld(B,B,FUNC_FLAGS)
  mask(B,FUNC_FLAG_REFLECT)
  st(B,A,UNIT_FLAGS)
  ld(B,S,PARSE_SKELETON)
  st(B,A,UNIT_SKELETON)
  // The text of the main script moves, see Lfunction_source.
  ld(C,S,SOURCE)
#ifdef __aarch64__
  ld(D,S,HEAP_START)
  jnz(D,3f)
#endif
  mov D,S
  plus(D,STRINGS)
  cmp C,D
  lo 4f
  mov D,S
  plus(D,SCRIPT_SIZE)
  cmp C,D
  hs 4f
3:
  st(C,A,UNIT_TEXT)
4:
  imm(A,ENCLOSING_SIZE)
  invoke(Lgen_heap)
  st(A,R,FUNC_RECORD)
  take(B,C)
  st(B,A,ENCLOSING_PARENT)
  ld(B,S,GEN_UNIT)
  st(B,A,ENCLOSING_UNIT)
  ld(B,R,FUNC_FLAGS)
  st32(b,A,ENCLOSING_FLAGS)
  ld(B,R,FUNC_NCONTEXT)
  st32(b,A,ENCLOSING_NCONTEXT)
  ld32(b,R,FUNC_NITER)
  st32(b,A,ENCLOSING_NITER)
  ld(B,R,FUNC_OUTER)
  mov C,B
  mask(C,OUTER_ALL)
  mask(B,-1-OUTER_ALL)
  jz(B,5f)
  ld(B,B,FUNC_RECORD)
  bits(C,B)
5:
  st(C,A,ENCLOSING_OUTER)
  mov D,R
  invoke(Lgen_binds_once)
  ne 6f
  imm(B,1)
  st32(b,A,ENCLOSING_ONCE)
6:
  leave

// Branch if eval doesn't need variable A of scope R. Clobbers: B
.macro if_eval_hidden label
  ld32(b,A,VAR_WHERE)
  cmp B,WHERE_REGISTER
  eq \label
  cmp B,WHERE_EVAL
  eq \label
  cmp B,WHERE_GLOBAL
  ne 981f
  // Eval finds script variables by name. Module variables have no name.
  ld(B,R,SCOPE_KIND)
  cmp B,SCOPE_SCRIPT
  ne 981f
  ld(B,S,MODULE_CURRENT)
  jz(B,\label)
981:
  ld32(b,A,VAR_KIND)
  cmp B,VAR_SHADOW
  eq \label
.endm

// List the names of one scope for code that is compiled later.
// In: R = scope
// Out: A = its SCOPE_NAMES
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lgen_scope_list:
  ld(A,R,SCOPE_NAMES)
  jz(A,1f)
  ret
1:
  entry
  imm(G,0)
  ld(A,R,SCOPE_VARS)
1:
  jz(A,3f)
  if_eval_hidden 2f
  plus(G,1)
2:
  ld(A,A,VAR_NEXT)
  jump 1b
3:
  imm(A,1)
  jz(G,9f)
  // At most half of the index is used.
  imm(H,2)
4:
  shlq(H,1)
  mov B,G
  shlq(B,1)
  cmp H,B
  lo 4b
  keep(G,H)
  mov A,G
  shlq(A,1)
  plus(A,G)
  shlq(A,3)
  shlq(H,2)
  plus(A,H)
  plus(A,NAMES_LIST)
  invoke(Lgen_heap)
  take(G,H)
  minus(H,1)
  st32(g,A,NAMES_COUNT)
  st32(h,A,NAMES_MASK)
  keep(A,A)
  mov F,A
  plus(F,NAMES_LIST)
  // The index follows the entries.
  mov C,G
  shlq(G,1)
  plus(G,C)
  shlq(G,3)
  plus(G,F)
  imm(T,0)
  ld(A,R,SCOPE_VARS)
5:
  jz(A,8f)
  if_eval_hidden 7f
  invoke(Lgen_eval_name)
  // The newest binding of a name comes first in the list, so a search
  // also finds it first.
  ld(D,A,VAR_NAME)
  ld32(c,D,NAME_HASH)
  spread_hash C,E
6:
  mask(C,H)
  mov B,C
  shlq(B,2)
  plus(B,G)
  plus(C,1)
  ld32(e,B,0)
  jnz(E,6b)
  plus(T,1)
  st32(t,B,0)
  plus(F,EVAL_NAME_SIZE)
7:
  ld(A,A,VAR_NEXT)
  jump 5b
8:
  take(A,B)
9:
  st(A,R,SCOPE_NAMES)
  leave

// Write the entry of variable A at F.
// In: A = variable (VAR_*), F = entry (EVAL_NAME_*), R = scope
// Clobbers: B, C, D, E
// Preserves: A, F, G, H, T, P, K, J, S, R
Lgen_eval_name:
  ld(B,A,VAR_NAME)
  ld(B,B,NAME_KEY)
  st(B,F,EVAL_NAME_TEXT)
  ld(D,A,VAR_FN)
  ld(B,A,VAR_SLOT)
  ld32(c,A,VAR_WHERE)
  cmp C,WHERE_ITER
  eq 2f
  cmp C,WHERE_CONTEXT
  eq 1f
  shrq(B,3)
  jump 2f
1:
  ld(E,D,FUNC_ARG_PREFIX)
  plus(B,E)
2:
  st32(b,F,EVAL_NAME_SLOT)
  ld32(b,A,VAR_HOME)
  st32(b,F,EVAL_NAME_HOME)
  ld32(b,A,VAR_INIT)
  st32(b,F,EVAL_NAME_INIT)
  ld32(b,A,VAR_KIND)
  mov E,B
  shlq(E,4)
  bits(C,E)
  st16(c,F,EVAL_NAME_WHERE)
  // A sloppy eval inside the parameter list cannot redeclare a parameter
  // or the arguments binding. Both remain writable after initialization.
  ld(C,R,SCOPE_KIND)
  jnz(C,3f)
  // A function declared in a block is lexical, even in sloppy code.
  cmp B,TOK_FUNCTION
  ne 6f
  imm(B,TOK_LET)
  jump 6f
3:
  cmp C,SCOPE_PARAMS
  ne 4f
  cmp B,VAR_SELF
  eq 6f
  imm(B,TOK_LET)
  jump 6f
4:
  ld(C,D,FUNC_DEFAULTS)
  jz(C,6f)
  jz(B,5f)
  cmp B,VAR_PARAM
  eq 5f
  cmp B,VAR_ARGUMENTS
  ne 6f
5:
  imm(B,VAR_OUTER)
6:
  st16(b,F,EVAL_NAME_KIND)
  ret

// A = name entry, B = Typeof or 0. Returns a reference record for a
// global that no declaration in this script binds.
Lgen_late_record:
  jnz(B,Lgen_late_unique)
  ld(D,S,PARSE_FN)
  ld(D,D,FUNC_FLAGS)
  mask(D,FUNC_FLAG_STRICT)
  jz(D,1f)
  imm(B,STRICT_FN)
1:
  // Scope resolution has released NAME_VAR. Loads and stores of the
  // same unbound name can now share one record in the same mode.
  ld(C,A,NAME_VAR)
  jz(C,2f)
  ld(D,C,32)
  cmp D,B
  ne 2f
  mov A,C
  ret
2:
  entry
  keep(A,B)
  imm(A,LATE_SIZE)
  invoke(Lgen_heap)
  take(B,C)
  st(A,B,NAME_VAR)
  jump 3f
Lgen_late_unique:
  entry
  keep(A,B)
  imm(A,LATE_SIZE)
  invoke(Lgen_heap)
  take(B,C)
3:
  ld(B,B,NAME_KEY)
  imm(D,StrTag)
  bits(B,D)
  st(B,A,16)
  st(C,A,32)
  leave

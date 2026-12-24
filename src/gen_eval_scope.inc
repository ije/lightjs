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

// The record of a direct eval at scope A, which Lcompile_eval_scopes reads:
// [0] 1 in strict code, [8] the number of entries, [16] where sloppy
// declarations go: context hops << 32 | slot, or -1 for the global
// object. Entries of 24 bytes: the name text or 0 for an eval object,
// context hops and slot, the kind and the scope number << 1, plus 1 for
// the caller's own variables (32 bits each). The upper half of the kind
// holds VAR_WHERE. Module variables use global slot numbers.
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
  mov H,A
  imm(F,0)
  invoke(Lgen_snap_walk)
  mov A,G
  shlq(A,3)
  mov B,A
  shlq(B,1)
  plus(A,B)
  plus(A,80)
  invoke(Lgen_heap)
  plus(A,56)
  mov R,A
  mov F,A
  plus(F,24)
  ld(H,SP,0)
  ld(T,SP,8)
  invoke(Lgen_snap_walk)
  st(G,R,8)
  // Preserve each object environment and its position among lexical scopes.
  ld(F,S,GEN_WITH)
  ld(G,SP,0)
  imm(H,0)
7:
  jz(F,9f)
  ld(D,F,8)
8:
  cmp G,D
  eq 81f
  jz(G,Lcompile_limit)
  ld(G,G,SCOPE_PARENT)
  plus(H,2)
  jump 8b
81:
  imm(A,24)
  invoke(Lgen_heap)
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
  jump 7b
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
// Entries of the scopes from H out, written at F unless F is 0, counted
// in G. T is the scope of the caller's own variables.
Lgen_snap_walk:
  entry
  imm(G,0)
  imm(R,0)
Lgen_snap_scope:
  jz(H,Lgen_snap_eval)
  ld(A,H,SCOPE_VARS)
2:
  jz(A,5f)
  ld32(b,A,VAR_WHERE)
  cmp B,WHERE_REGISTER
  eq 4f
  cmp B,WHERE_EVAL
  eq 4f
  cmp B,WHERE_GLOBAL
  ne 21f
  // Eval finds script variables by name. Module variables have no name.
  ld(B,H,SCOPE_KIND)
  cmp B,SCOPE_SCRIPT
  ne 21f
  ld(B,S,MODULE_CURRENT)
  jz(B,4f)
21:
  ld32(b,A,VAR_KIND)
  cmp B,VAR_SHADOW
  eq 4f
  plus(G,1)
  jz(F,4f)
  ld(B,A,VAR_NAME)
  ld(B,B,NAME_KEY)
  st(B,F,0)
  invoke(Lgen_depth)
  st32(b,F,8)
  ld(B,A,VAR_SLOT)
  ld32(c,A,VAR_WHERE)
  cmp C,WHERE_ITER
  eq 221f
  cmp C,WHERE_CONTEXT
  eq 22f
  shrq(B,3)
  jump 221f
22:
  ld(E,D,FUNC_ARG_PREFIX)
  plus(B,E)
221:
  st32(b,F,12)
  st16(c,F,18)
  ld32(b,A,VAR_KIND)
  // A sloppy eval inside the parameter list cannot redeclare a parameter
  // or the arguments binding. Both remain writable after initialization.
  ld(C,H,SCOPE_KIND)
  jnz(C,222f)
  // A function declared in a block is lexical, even in sloppy code.
  cmp B,TOK_FUNCTION
  ne 23f
  imm(B,TOK_LET)
  jump 23f
222:
  cmp C,4
  ne 223f
  cmp B,VAR_SELF
  eq 23f
  imm(B,TOK_LET)
  jump 23f
223:
  ld(C,D,FUNC_DEFAULTS)
  jz(C,23f)
  jz(B,224f)
  cmp B,VAR_PARAM
  eq 224f
  cmp B,VAR_ARGUMENTS
  ne 23f
224:
  imm(B,VAR_OUTER)
23:
  st16(b,F,16)
  mov B,R
  shlq(B,1)
  cmp H,T
  ne 3f
  plus(B,1)
3:
  st32(b,F,20)
  plus(F,24)
4:
  ld(A,A,VAR_NEXT)
  jump 2b
5:
  plus(R,1)
  ld(H,H,SCOPE_PARENT)
  jump Lgen_snap_scope
Lgen_snap_eval:
  // The eval objects of the enclosing functions.
  ld(A,S,PARSE_FN)
7:
  jz(A,9f)
  ld(B,A,FUNC_FLAGS)
  mask(B,FUNC_FLAG_EVAL_CALL)
  jz(B,8f)
  plus(G,1)
  jz(F,8f)
  mov D,A
  invoke(Lgen_depth_fn)
  st32(b,F,8)
  ld(B,A,FUNC_EVAL_SLOT)
  st32(b,F,12)
  plus(F,24)
8:
  ld(A,A,FUNC_PARENT)
  jump 7b
9:
  leave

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

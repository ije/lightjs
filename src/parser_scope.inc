// In: A = kind (AST_*), B = size in bytes
// Out: A = node with its kind and source position
// Clobbers: B, C, J
// Preserves: D, E, F, G, H, T, P, K, S, R
Lparse_new_node:
  mov C,J
  plus(J,B)
  ld(B,S,ARENA_END)
  cmp J,B
  hs Lcompile_limit
  st32(a,C,AST_KIND)
  ld(A,S,TOK_START)
  ld(B,S,SOURCE)
  minus(A,B)
  st32(a,C,AST_POS)
  mov A,C
  ret

// A statement ends at a semicolon, a line break, a closing brace or the end.
Lparse_semicolon:
  cmp K,59
  eq Llex_next
  cmp K,125
  eq 1f
  cmp K,TOK_EOF
  eq 1f
  ld(A,S,TOK_NL)
  jnz(A,1f)
  jump Lreject_statement_end
1:
  ret

// In: A = kind (SCOPE_*)
// Out: A = PARSE_SCOPE = new scope
// Clobbers: B, J
// Preserves: C, D, E, F, G, H, T, P, K, S, R
Lparse_scope_open:
  mov B,A
  parse_alloc SCOPE_SIZE
  st(B,A,SCOPE_KIND)
  ld(B,S,PARSE_SCOPE)
  st(B,A,SCOPE_PARENT)
  ld(B,S,PARSE_FN)
  st(B,A,SCOPE_FN)
  st(A,S,PARSE_SCOPE)
  ret

// Look up an enclosing global lexical or a deferred function's script slot.
// In: B = name entry
// Out: C = global symbol or zero
// Clobbers: D, E, F, G, H
// Preserves: A, B, T, P, K, J, S, R
Lparse_global_binding:
  entry
  keep(A,B)
  keep(T,T)
  imm(E,1)
  // Leave out the declarations of the script being compiled.
  ld(A,S,MODULE_BASE)
  ld(D,S,COMPILE_LAZY)
  jz(D,2f)
  ld(A,S,NEXT_NAME)
  ld(D,S,EVAL_BLOCK)
  jnz(D,1f)
  // Code of the main script survives reruns. Bind all original script slots,
  // excluding globals added by host scripts during this run.
  imm(E,0)
  ld(D,S,SCRIPT_BINDINGS)
  jz(D,1f)
  mov A,D
  jump 1f
2:
  ld(C,S,MODULE_CURRENT)
  jnz(C,1f)
  ld(A,S,PRELUDE_END)
  ld(C,S,EVAL_SITE)
  jz(C,1f)
  ld(A,S,NEXT_NAME)
  ld(D,C,-16)
  cmp D,-3
  ne 1f
  ld(A,C,-40)
1:
  ld(C,B,NAME_KEY)
  ld32(t,B,NAME_LENGTH)
  plus(T,C)
  mov B,E
  invoke(Lfind_global)
  mov C,A
  take(T,D)
  take(A,B)
  leave

// Bind the references made in the innermost scope to its variables and
// hand the rest to the enclosing scope. A variable used by an inner
// function moves to the context.
// In: PARSE_SCOPE = scope to resolve
// Out: PARSE_SCOPE = its parent
// Clobbers: A, B, C, D, E, F, G, H, T, J
// Preserves: P, K, S, R
Lparse_scope_close:
  entry
  ld(T,S,PARSE_SCOPE)
  imm(A,0)
  st(A,T,SCOPE_CALLEE)
  ld(A,T,SCOPE_VARS)
  ld(H,T,SCOPE_FN)
  ld(H,H,FUNC_FLAGS)
1:
  jz(A,2f)
  // A name that sloppy eval code declares stays dynamic.
  ld32(c,A,VAR_WHERE)
  cmp C,WHERE_EVAL
  eq 12f
  ld(B,A,VAR_NAME)
  // A function's own directive also governs its parameters.
  mov D,H
  mask(D,FUNC_FLAG_STRICT)
  jz(D,11f)
  ld32(d,B,NAME_STRICT)
  jz(D,11f)
  ld32(d,A,VAR_KIND)
  cmp D,VAR_ARGUMENTS
  ne Lreject_strict_binding
11:
  // A body lexical binding shadows the function name or arguments binding
  // used by default parameters. The body declaration comes first.
  ld(D,B,NAME_VAR)
  jnz(D,12f)
  st(A,B,NAME_VAR)
  // A direct eval may read any variable: keep it in the context.
  cmp C,WHERE_REGISTER
  ne 12f
  ld(C,T,SCOPE_EVAL)
  jz(C,12f)
  imm(C,WHERE_CONTEXT)
  st32(c,A,VAR_WHERE)
  ld(B,T,SCOPE_FN)
  ld(C,B,FUNC_NCONTEXT)
  st(C,A,VAR_SLOT)
  plus(C,1)
  st(C,B,FUNC_NCONTEXT)
12:
  ld(A,A,VAR_NEXT)
  jump 1b
2:
  ld(A,T,SCOPE_REFS)
  // "arguments" may label a statement in a field but cannot be read.
  mask(H,FUNC_FLAG_FIELD)
  jz(H,22f)
  mov B,A
  ld(C,S,ARGS_NAME)
21:
  jz(B,22f)
  ld(D,B,AST_A)
  cmp D,C
  eq Lreject_field_arguments
  ld(B,B,AST_C)
  jump 21b
22:
  ld(H,T,SCOPE_PARENT)
Lparse_scope_resolve:
  jz(A,Lparse_scope_clear_names)
  ld(G,A,AST_C)
  ld(B,A,AST_A)
  ld(B,B,NAME_VAR)
  jz(B,Lparse_scope_unresolved)
  st(B,A,AST_B)
#ifdef __aarch64__
  // A call or plain store marks its reference in the aligned function pointer.
  ld(C,A,AST_D)
  tbz C,1,28f
  bic C,C,2
  st(C,A,AST_D)
  b 29f
28:
  ld32(e,B,VAR_KIND)
  cmp E,TOK_VAR
  ne 29f
  ld32(e,B,VAR_INIT)
  bits(E,VAR_ESCAPES)
  st32(e,B,VAR_INIT)
29:
#endif
  // Transfer string initializers and discarded += uses to their
  // resolved var or let binding.
  ld32(e,A,AST_POS)
  // A parenthesized identifier has bit 31.
  mov F,E
  shrq(F,31)
  jnz(F,30f)
  mask(E,VAR_STRING+VAR_APPEND)
  jz(E,30f)
  // The debugger reads variables, so they never hold an open string buffer.
  ld(F,S,DEBUG_STATE)
  jnz(F,30f)
  ld32(f,B,VAR_KIND)
  cmp F,TOK_VAR
  eq 28f
  cmp F,TOK_LET
  ne 30f
28:
  ld32(f,B,VAR_INIT)
  bits(F,E)
  st32(f,B,VAR_INIT)
30:
  ld(C,A,AST_D)
  untag C
  ld(D,B,VAR_FN)
  // Sloppy eval can introduce a binding between the body and the
  // parameter list or function expression name. Remember that boundary.
  ld(E,D,FUNC_FLAGS)
  mask(E,FUNC_FLAG_EVAL_CALL)
  jz(E,31f)
  ld32(e,B,VAR_KIND)
  cmp E,VAR_SELF
  eq 32f
  cmp E,VAR_OUTER
  eq 32f
  jz(E,33f)
  cmp E,VAR_PARAM
  eq 33f
  cmp E,VAR_ARGUMENTS
  ne 31f
33:
  ld(E,D,FUNC_DEFAULTS)
  jz(E,31f)
  ld(E,D,FUNC_FLAGS)
  mask(E,FUNC_FLAG_PARAMETERS)
  jnz(E,31f)
32:
  mov E,C
  bits(E,1)
  st16(e,A,AST_D)
31:
  cmp C,D
  eq 4f
  ld32(e,B,VAR_WHERE)
  cmp E,WHERE_GLOBAL
  eq 4f
  cmp E,WHERE_IMPORT
  eq 4f
  ld(C,A,AST_D)
  untag C
  mask(C,-8)
  invoke(Lparse_use_context)
  ld32(e,B,VAR_WHERE)
  cmp E,WHERE_REGISTER
  ne 4f
  imm(E,WHERE_CONTEXT)
  st32(e,B,VAR_WHERE)
  ld(E,D,FUNC_NCONTEXT)
  st(E,B,VAR_SLOT)
  plus(E,1)
  st(E,D,FUNC_NCONTEXT)
  jump 4f
Lparse_scope_unresolved:
  ld(C,T,SCOPE_NAMES)
  jz(C,50f)
  keep(A,H)
  ld(A,A,AST_A)
  invoke(Lparse_eval_name)
  mov B,A
  take(A,H)
  ld(G,A,AST_C)
  jz(D,50f)
  // Later references to the name find it at once.
  st(D,B,NAME_VAR)
  jump Lparse_scope_resolve
50:
  jnz(H,51f)
  // Generation skips some operands, so check private names here.
  ld32(c,A,AST_KIND)
  cmp C,AST_PRIVATE
  eq Lreject_private_reference
#ifdef __aarch64__
  ld(C,A,AST_D)
  bic C,C,2
  st(C,A,AST_D)
#endif
  ld(C,S,PRELUDE_END)
  ld(D,S,EVAL_SITE)
  bits(C,D)
  ld(D,S,COMPILE_LAZY)
  bits(C,D)
  jz(C,4f)
  keep(A,G)
  ld(B,A,AST_A)
  invoke(Lparse_global_binding)
  take(A,G)
  imm(H,0)
  jz(C,4f)
  st(J,A,AST_B)
  st(B,J,VAR_NAME)
  // All references in a standalone function share the same global slot.
  ld(D,T,SCOPE_KIND)
  cmp D,SCOPE_FUNCTION
  ne 522f
  st(J,B,NAME_VAR)
  ld(D,T,SCOPE_FN)
  st(D,J,VAR_FN)
522:
  ld(D,C,16)
  plus(D,TOK_LET-Let)
  cmp D,TOK_CONST
  ls 523f
  imm(D,TOK_VAR)
523:
  st32(d,J,VAR_KIND)
  imm(D,WHERE_GLOBAL)
  st32(d,J,VAR_WHERE)
  ld(D,C,24)
  minus(D,GLOBALS)
  st(D,J,VAR_SLOT)
  imm(D,-2)
  st32(d,J,VAR_INIT)
  plus(J,VAR_SIZE)
  jump 4f
51:
  ld(C,T,SCOPE_FN)
  ld(D,H,SCOPE_FN)
  cmp C,D
  eq 52f
  ld(D,S,PARSE_SKELETON)
  jnz(D,52f)
  invoke(Lskeleton_free)
52:
  ld(B,H,SCOPE_REFS)
  st(B,A,AST_C)
  st(A,H,SCOPE_REFS)
4:
  mov A,G
  jump Lparse_scope_resolve
Lparse_scope_clear_names:
  ld(A,T,SCOPE_VARS)
  imm(C,0)
7:
  jz(A,8f)
  ld(B,A,VAR_NAME)
  st(C,B,NAME_VAR)
  ld(A,A,VAR_NEXT)
  jump 7b
8:
  st(H,S,PARSE_SCOPE)
  ld(A,T,SCOPE_KIND)
  jnz(A,9f)
  mov B,T
  ld(A,T,SCOPE_ITER)
  invoke(Lparse_scope_height)
  ld(A,T,SCOPE_FN)
  ld32(a,A,FUNC_LOOP_DEPTH)
  jz(A,9f)
  invoke(Lparse_loop_scope)
9:
  // Registers have 16-bit operands. Keep later variables in the context.
  ld(D,T,SCOPE_FN)
  ld(A,D,FUNC_NLOCALS)
  cmp A,LOCAL_REGISTERS
  ls 12f
  ld(A,T,SCOPE_VARS)
10:
  jz(A,12f)
  ld32(c,A,VAR_WHERE)
  cmp C,WHERE_REGISTER
  ne 11f
  ld(C,A,VAR_SLOT)
  cmp C,LOCAL_REGISTERS
  lo 11f
  imm(C,WHERE_CONTEXT)
  st32(c,A,VAR_WHERE)
  ld(C,D,FUNC_NCONTEXT)
  st(C,A,VAR_SLOT)
  plus(C,1)
  st(C,D,FUNC_NCONTEXT)
11:
  ld(A,A,VAR_NEXT)
  jump 10b
12:
  leave

// Function C or one inside it uses the context of function D around it.
// Outer functions come first in the arena.
// In: C = innermost function, D = owner of the context
// Clobbers: C, E
// Preserves: A, B, D, F, G, H, T, P, K, J, S, R
Lparse_use_context:
  cmp C,D
  eq 2f
  ld(E,C,FUNC_OUTER)
  cmp E,D
  hs 1f
  st(D,C,FUNC_OUTER)
1:
  ld(C,C,FUNC_PARENT)
  jump Lparse_use_context
2:
  ret

// The innermost function reads this, new.target or super. An arrow gets
// them from the context of the function around it.
// Clobbers: B, C, D, E
// Preserves: A, F, G, H, T, P, K, J, S, R
Lparse_use_this:
  imm(E,FUNC_FLAG_HAS_ARROW)
// The same with E = FUNC_FLAG_HAS_ARROW and other flags for the function around
// the arrow: FUNC_FLAG_SUPER_ARROW and FUNC_FLAG_TARGET.
Lparse_use_outer:
  ld(D,S,PARSE_FN)
1:
  ld(C,D,FUNC_FLAGS)
  mov B,C
  mask(B,FUNC_FLAG_ARROW)
  jz(B,2f)
  ld32(b,D,FUNC_UP)
  bits(B,E)
  st32(b,D,FUNC_UP)
  ld(D,D,FUNC_PARENT)
  jump 1b
2:
  ld(B,S,PARSE_FN)
  cmp B,D
  eq 3f
  bits(C,E)
  st(C,D,FUNC_FLAGS)
  mov C,B
  jump Lparse_use_context
3:
  ret

// Captured loop variables get their own cells. Ordinary context slots
// remain shared with closures from previous iterations. A scope takes
// slots of its own as long as there are some. One more tells whether a
// closure can hold its cells. Later scopes take the slots after those of
// the scopes inside them, and share them if they lie side by side, since
// each starts with a new context.
// In: B = closed scope
// Clobbers: A, C, D, E
// Preserves: B, F, G, H, T, P, K, J, S, R
Lparse_loop_scope:
  entry
  keep(F,G)
  imm(F,0)
  ld(C,B,SCOPE_VARS)
1:
  jz(C,2f)
  ld32(e,C,VAR_WHERE)
  cmp E,WHERE_CONTEXT
  ne 11f
  plus(F,1)
11:
  ld(C,C,VAR_NEXT)
  jump 1b
2:
  ld(A,B,SCOPE_ITER)
  jz(F,7f)
  ld(D,B,SCOPE_FN)
  ld32(e,D,FUNC_NITER)
  // The debugger can make closures anywhere.
  ld(C,S,DEBUG_STATE)
  jnz(C,3f)
  mov G,E
  plus(G,F)
  cmp G,ITER_OWNED
  hs 3f
  mov A,E
  st32(g,B,SCOPE_CLEAN)
  st32(f,B,SCOPE_CELLS)
  imm(G,1)
  jump 5f
3:
  imm(G,0)
  imm(C,ITER_OWNED)
  cmp C,E
  ls 4f
  mov C,E
4:
  cmp A,C
  hs 5f
  mov A,C
5:
  ld(C,B,SCOPE_VARS)
51:
  jz(C,6f)
  ld32(e,C,VAR_WHERE)
  cmp E,WHERE_CONTEXT
  ne 53f
  imm(E,WHERE_ITER)
  st32(e,C,VAR_WHERE)
  st(A,C,VAR_SLOT)
  jz(G,52f)
  st(B,C,VAR_LOOP)
52:
  plus(A,1)
53:
  ld(C,C,VAR_NEXT)
  jump 51b
6:
  plus(A,G)
  ld32(e,D,FUNC_NITER)
  cmp A,E
  ls 7f
  st32(a,D,FUNC_NITER)
7:
  take(F,G)
  invoke(Lparse_scope_height)
  leave
// Tell the parent of scope B that A slots are in use inside it.
Lparse_scope_height:
  ld(C,B,SCOPE_PARENT)
  jz(C,1f)
  ld(D,C,SCOPE_ITER)
  cmp A,D
  ls 1f
  st(A,C,SCOPE_ITER)
1:
  ret

// Branch if function FN encloses TARGET, which takes eval declarations.
// The code of an outer eval and per-iteration contexts lie inside it.
.macro if_encloses fn,target,tmp,label
  mov \tmp,\target
981:
  ld(\tmp,\tmp,FUNC_PARENT)
  cmp \tmp,\fn
  eq \label
  jnz(\tmp,981b)
.endm

// Find the newest item of a list by name. Variables and declarations both
// start with a link and a name entry. Each new item is looked up before it
// is added, so the index is at most one item behind.
// In: A = name entry, D = address of the list head, E = address of its index
// Out: D = item or zero
// Clobbers: E, F, G, H, J
// Preserves: A, B, C, T, P, K, S, R
#define LIST_HEAD 0
#define LIST_FREE 8
#define LIST_MASK 16
#define LIST_SLOTS 24
Lparse_find:
  ld(F,E,0)
  jnz(F,3f)
  mov H,D
  imm(G,24)
1:
  ld(D,D,0)
  jz(D,2f)
  ld(F,D,VAR_NAME)
  cmp F,A
  eq 2f
  minus(G,1)
  jnz(G,1b)
  mov D,H
  entry
  jump Lparse_list_index
2:
  ret
3:
  entry
  ld(G,D,0)
  ld(H,F,LIST_HEAD)
  cmp G,H
  eq Lparse_list_probe
  ld(R,G,0)
  cmp R,H
  ne Lparse_list_index
  ld(H,F,LIST_FREE)
  minus(H,1)
  jz(H,Lparse_list_index)
  st(H,F,LIST_FREE)
  st(G,F,LIST_HEAD)
  ld(D,G,VAR_NAME)
  invoke(Lparse_list_slot)
  st(G,E,LIST_SLOTS)
Lparse_list_probe:
  mov D,A
  invoke(Lparse_list_slot)
  ld(D,E,LIST_SLOTS)
  leave
// Build an index with four slots per item. The arena is zero-filled.
Lparse_list_index:
  mov R,D
  mov H,D
  imm(G,0)
1:
  ld(H,H,0)
  jz(H,2f)
  plus(G,32)
  jump 1b
2:
  imm(F,1024)
3:
  cmp F,G
  hs 4f
  shlq(F,1)
  jump 3b
4:
  mov H,J
  st(H,E,0)
  plus(J,F)
  plus(J,LIST_SLOTS)
  ld(E,S,ARENA_END)
  cmp J,E
  hs Lcompile_limit
  mov E,F
  minus(E,8)
  st(E,H,LIST_MASK)
  // Rebuild once half of the slots are used.
  shrq(F,4)
  shrq(G,5)
  minus(F,G)
  st(F,H,LIST_FREE)
  mov F,H
  ld(G,R,0)
  st(G,F,LIST_HEAD)
5:
  ld(D,G,VAR_NAME)
  invoke(Lparse_list_slot)
  ld(H,E,LIST_SLOTS)
  jnz(H,6f)
  st(G,E,LIST_SLOTS)
6:
  ld(G,G,0)
  jnz(G,5b)
  jump Lparse_list_probe
// D = name entry, F = index. Return the slot address less LIST_SLOTS in E.
Lparse_list_slot:
  mov E,D
  shrq(E,3)
  calendar_const H,0x9e3779b1
  product E,H
  shrq(E,13)
  mask(E,-8)
1:
  ld(H,F,LIST_MASK)
  mask(E,H)
  plus(E,F)
  ld(H,E,LIST_SLOTS)
  jz(H,2f)
  ld(H,H,VAR_NAME)
  cmp H,D
  eq 2f
  minus(E,F)
  plus(E,8)
  jump 1b
2:
  ret

// Spread the hash in REG over the index of a list of names. debug.c does it too.
.macro spread_hash reg,tmp
  calendar_const \tmp,0x9e3779b1
  product \reg,\tmp
  shrq(\reg,20)
.endm

// Find a variable of scope T. The caller's scopes of eval code hold only the
// variables found so far. Take another one from the names of the scope.
// In: A = name entry, T = scope
// Out: D = variable or zero
// Clobbers: E, F, G, H, J
// Preserves: A, B, C, T, P, K, S, R
Lparse_eval_name:
  entry
  mov D,T
  plus(D,SCOPE_VARS)
  mov E,T
  plus(E,SCOPE_VARS_INDEX)
  invoke(Lparse_find)
  jnz(D,9f)
  ld(R,T,SCOPE_NAMES)
  jz(R,9f)
  keep(A,B)
  keep(C,T)
  ld32(g,A,NAME_HASH)
  spread_hash G,F
1:
  ld32(f,R,NAMES_MASK)
  mask(G,F)
  // The index follows the entries.
  ld32(h,R,NAMES_COUNT)
  mov D,H
  shlq(D,1)
  plus(H,D)
  shlq(H,1)
  plus(H,G)
  shlq(H,2)
  plus(H,R)
  ld32(d,H,NAMES_LIST)
  jz(D,8f)
  minus(D,1)
  mov B,D
  shlq(D,1)
  plus(D,B)
  shlq(D,3)
  plus(D,R)
  plus(D,NAMES_LIST)
  keep(G,D)
  ld(B,SP,32)
  ld(B,B,NAME_KEY)
  ld(A,D,EVAL_NAME_TEXT)
  system(strcmp)
  take(G,D)
  jz(A,2f)
  plus(G,1)
  jump 1b
2:
  ld(T,SP,8)
  parse_alloc VAR_SIZE
  ld(B,SP,16)
  st(B,A,VAR_NAME)
  ld(B,T,SCOPE_FN)
  st(B,A,VAR_FN)
  ld16(b,D,EVAL_NAME_KIND)
  st32(b,A,VAR_KIND)
  imm(B,-2)
  st32(b,A,VAR_INIT)
  ld(B,S,COMPILE_LAZY)
  jz(B,21f)
  // The code was part of the text, so it knows more than an eval.
  ld16(b,D,EVAL_NAME_WHERE)
  shrq(B,4)
  st32(b,A,VAR_KIND)
  ld32(b,D,EVAL_NAME_HOME)
  st32(b,A,VAR_HOME)
  ld32(b,D,EVAL_NAME_INIT)
  st32(b,A,VAR_INIT)
21:
  ld32(c,D,EVAL_NAME_SLOT)
  ld16(b,D,EVAL_NAME_WHERE)
  mask(B,15)
  st32(b,A,VAR_WHERE)
  cmp B,WHERE_GLOBAL
  eq 3f
  cmp B,WHERE_IMPORT
  ne 4f
3:
  shlq(C,3)
4:
  st(C,A,VAR_SLOT)
  ld(B,T,SCOPE_VARS)
  st(B,A,VAR_NEXT)
  st(A,T,SCOPE_VARS)
  mov D,A
8:
  take(C,T)
  take(A,B)
9:
  leave

// Search a list of scope T without an open frame.
.macro parse_find list,index
  mov D,T
  plus(D,\list)
  mov E,T
  plus(E,\index)
  entry
  invoke(Lparse_find)
#ifdef __aarch64__
  take(R,x30)
#else
  pop R
#endif
.endm

// A = name entry, B = kind: 0 parameter, 1 own name of a function
// expression, TOK_VAR, TOK_FUNCTION or TOK_LET for a binding of the innermost
// block.
// In: A = name entry, B = kind
// Out: A = variable (VAR_*)
// Clobbers: B, C, D, E, F, G, H, T, J
// Preserves: P, K, S, R
Lparse_declare:
  ld(T,S,PARSE_SCOPE)
  ld(C,T,SCOPE_KIND)
  mov D,B
  minus(D,TOK_LET)
  cmp D,1
  hi 9f
  ld32(d,A,NAME_TOKEN)
  cmp D,TOK_LET
  eq Lreject_let_name
// The same for the name of a function, which can be let in sloppy code.
Lparse_declare_function:
  ld(T,S,PARSE_SCOPE)
9:
  cmp B,VAR_CATCH
  eq 2f
1:
  ld(C,T,SCOPE_KIND)
  cmp C,SCOPE_BLOCK
  ne 2f
  // A block-level function conflicts with a catch parameter or var in
  // the same block. The cases of a switch share one block.
  cmp B,TOK_VAR
  eq 11f
  cmp B,TOK_LET
  eq 11f
  cmp B,TOK_CONST
  eq 11f
  cmp B,TOK_FUNCTION
  ne 15f
  ld(D,S,PARSE_SCOPE)
  cmp T,D
  ne 15f
  parse_find SCOPE_VARS,SCOPE_VARS_INDEX
  jz(D,11f)
  ld32(e,D,VAR_KIND)
  cmp E,VAR_CATCH
  eq Lreject_redeclared
11:
  parse_find SCOPE_DECLS,SCOPE_DECLS_INDEX
  jz(D,14f)
  ld(E,D,16)
  cmp B,E
  ne Lreject_redeclared
  cmp B,TOK_VAR
  eq 15f
  ld(E,T,SCOPE_FN)
  ld(E,E,FUNC_FLAGS)
  mask(E,FUNC_FLAG_STRICT)
  jnz(E,Lreject_redeclared)
  jump 15f
14:
  ld(D,T,SCOPE_DECLS)
  st(D,J,0)
  st(A,J,8)
  st(B,J,16)
  st(J,T,SCOPE_DECLS)
  plus(J,24)
15:
  cmp B,TOK_LET
  eq 2f
  cmp B,TOK_CONST
  eq 2f
  cmp B,TOK_FUNCTION
  eq 2f
  ld(T,T,SCOPE_PARENT)
  jump 1b
// T = scope that owns the declaration, C = its kind.
Lparse_declare_owner:
2:
  parse_find SCOPE_VARS,SCOPE_VARS_INDEX
  jz(D,Lparse_declare_check_eval)
  // Keep each incoming slot for arguments. Only the last declaration
  // binds the parameter name, including for closures and direct eval.
  cmp B,0
  ne 44f
  ld(E,T,SCOPE_FN)
  ld(F,E,FUNC_FLAGS)
  bits(F,FUNC_FLAG_DUP_PARAMS)
  st(F,E,FUNC_FLAGS)
  imm(E,VAR_SHADOW)
  st32(e,D,VAR_KIND)
  jump Lparse_declare_new
44:
  ld32(e,D,VAR_KIND)
  cmp C,SCOPE_SCRIPT
  ne 43f
  ld(F,S,MODULE_CURRENT)
  jz(F,43f)
  cmp B,TOK_FUNCTION
  eq Lreject_redeclared
  cmp E,TOK_FUNCTION
  eq Lreject_redeclared
  cmp B,TOK_VAR
  ne 43f
  ld(F,F,MODULE_EXPORTING)
  jnz(F,Lparse_export_var)
43:
  cmp B,TOK_LET
  eq 45f
  cmp B,TOK_CONST
  ne 46f
45:
  cmp E,VAR_SELF
  eq Lparse_declare_new
  cmp E,VAR_ARGUMENTS
  eq Lparse_declare_new
  jump Lreject_redeclared
46:
  cmp E,TOK_LET
  eq Lreject_redeclared
  cmp E,TOK_CONST
  eq Lreject_redeclared
  // A hoisted declaration still writes through a mapped parameter.
  cmp E,VAR_PARAM
  eq 401f
  cmp E,VAR_ARGUMENTS
  eq 401f
  jnz(E,40f)
  // Non-simple functions need a separate binding for a redeclaration.
401:
  cmp B,VAR_SELF
  eq 42f
  ld(E,D,VAR_FN)
  ld(E,E,FUNC_DEFAULTS)
  jz(E,42f)
  // Body vars start with the parameter value. Closures created by an
  // initializer retain the parameter, even when the body reassigns it.
  cmp B,TOK_FUNCTION
  eq Lparse_declare_new
  ld(E,T,SCOPE_DECLS)
  st(E,J,0)
  st(D,J,8)
  st(J,T,SCOPE_DECLS)
  plus(J,24)
  st(J,J,-8)
  jump Lparse_declare_new
40:
  cmp E,VAR_SELF
  ne 41f
  ld(E,D,VAR_FN)
  ld(E,E,FUNC_DEFAULTS)
  jnz(E,Lparse_declare_new)
  st32(b,D,VAR_KIND)
41:
  cmp B,TOK_FUNCTION
  ne 42f
  st32(b,D,VAR_KIND)
  cmp C,SCOPE_SCRIPT
  ne 42f
  ld32(e,D,VAR_WHERE)
  cmp E,WHERE_EVAL
  ne 42f
  // Unlike a var, a function replaces an accessor of the global object.
  mov G,A
  mov A,D
  jump Lparse_declare_global
42:
  mov A,D
  ret
Lparse_declare_check_eval:
  cmp C,SCOPE_EVAL_CODE
  ne Lparse_declare_new
  cmp B,TOK_LET
  eq 500f
  cmp B,TOK_CONST
  ne 501f
500:
  // The list has the names that the eval code redeclares for its caller.
  parse_find SCOPE_DECLS,SCOPE_DECLS_INDEX
  jnz(D,Lreject_redeclared)
  imm(C,SCOPE_EVAL_CODE)
  jump Lparse_declare_new
501:
  // Sloppy eval code declares in the variables of its caller, else in
  // the caller's eval object or the global object.
  ld(D,T,SCOPE_FN)
  ld(D,D,FUNC_FLAGS)
  mask(D,FUNC_FLAG_STRICT)
  jnz(D,Lparse_declare_new)
  // A sloppy eval cannot introduce a var across an intervening let or
  // const. Search up to and including the caller's variable environment.
  ld(F,S,EVAL_TARGET)
  ld(G,T,SCOPE_PARENT)
501:
  jz(G,53f)
  ld(D,G,SCOPE_NAMES)
  jz(D,511f)
  jz(F,502f)
  ld(E,G,SCOPE_FN)
  if_encloses E,F,H,52f
502:
  // The newest binding of the name hides its parameter or own name.
  keep(T,G)
  mov T,G
  entry
  invoke(Lparse_eval_name)
#ifdef __aarch64__
  take(R,x30)
#else
  pop R
#endif
  take(T,G)
  ld(F,S,EVAL_TARGET)
  jz(D,511f)
  ld32(e,D,VAR_KIND)
  cmp E,VAR_SELF
  eq 511f
  cmp E,VAR_OUTER
  eq 511f
  minus(E,TOK_LET)
  cmp E,1
  ls Lreject_redeclared
  ld(E,S,EVAL_VARS)
  cmp G,E
  ne 511f
  ld(E,T,SCOPE_DECLS)
  st(E,J,0)
  st(A,J,8)
  st(B,J,16)
  st(J,T,SCOPE_DECLS)
  plus(J,24)
  jump 42b
511:
  ld(G,G,SCOPE_PARENT)
  jump 501b
53:
  jnz(F,52f)
  entry
  keep(A,B)
  mov B,A
  invoke(Lparse_global_binding)
  take(A,B)
  jnz(C,Lreject_redeclared)
#ifdef __aarch64__
  take(R,x30)
#else
  pop R
#endif
52:
  imm(C,4)
Lparse_declare_new:
  mov G,A
  parse_alloc VAR_SIZE
  st(G,A,VAR_NAME)
  st32(b,A,VAR_KIND)
  ld(D,T,SCOPE_VARS)
  st(D,A,VAR_NEXT)
  st(A,T,SCOPE_VARS)
  ld(D,T,SCOPE_FN)
  st(D,A,VAR_FN)
  cmp B,TOK_LET
  eq 501f
  cmp B,TOK_CONST
  ne 502f
501:
  // Lexical bindings start uninitialized on entry to the block.
  imm(E,AST_DECLARE)
  st32(e,J,AST_KIND)
  st(A,J,AST_B)
  ld(E,T,SCOPE_HOISTED)
  st(E,J,AST_NEXT)
  st(J,T,SCOPE_HOISTED)
  jnz(E,5011f)
  st(J,T,SCOPE_HOISTED_TAIL)
5011:
  plus(J,32)
502:
  cmp C,4
  ne 53f
  imm(E,WHERE_EVAL)
  st32(e,A,VAR_WHERE)
  ret
53:
  cmp C,SCOPE_SCRIPT
  eq 6f
  ld(E,D,FUNC_NLOCALS)
  st(E,A,VAR_SLOT)
  st32(e,A,VAR_HOME)
  plus(E,1)
  st(E,D,FUNC_NLOCALS)
  ret
6:
Lparse_declare_global:
  // A script variable is a global slot. Describe it in the symbol table,
  // which the global object and later scripts read.
  imm(E,WHERE_GLOBAL)
  st32(e,A,VAR_WHERE)
  ld(C,S,EVAL_SITE)
  jz(C,60f)
  // A later script reuses established var slots. Lexical declarations
  // cannot collide with an earlier script's declarations.
  entry
  keep(A,B)
  keep(G,T)
  ld(A,C,-40)
  imm(B,0)
  ld(C,G,NAME_KEY)
  ld32(t,G,NAME_LENGTH)
  plus(T,C)
  invoke(Lfind_global)
  mov D,A
  take(G,T)
  take(A,B)
  jz(D,601f)
  ld(E,D,16)
  minus(E,Let)
  cmp E,1
  ls Lreject_redeclared_global
  cmp B,TOK_LET
  eq Lreject_redeclared_global
  cmp B,TOK_CONST
  eq Lreject_redeclared_global
  ld(E,D,24)
  minus(E,GLOBALS)
  st(E,A,VAR_SLOT)
  leave
601:
  cmp B,TOK_VAR
  ne 602f
  // A var keeps an accessor of the global object, so its name stays dynamic.
  mov C,S
  plus(C,GLOBAL_THIS)
  ld(E,C,8)
  cmp E,GlobalThis
  eq 602f
  keep(A,B)
  keep(G,T)
  ld(B,G,NAME_KEY)
  invoke(Lscan_own)
  take(G,T)
  take(A,B)
  jz(D,602f)
  ld(E,D,24)
  mask(E,ACCESSOR)
  jz(E,602f)
  imm(E,WHERE_EVAL)
  st32(e,A,VAR_WHERE)
  leave
602:
#ifdef __aarch64__
  take(R,x30)
#else
  pop R
#endif
60:
  ld(C,S,NEXT_NAME)
  mov D,C
  plus(D,40)
  mov E,S
  plus_far E,SYMBOLS_END
  cmp D,E
  hi Lcompile_limit
  st(D,S,NEXT_NAME)
  ld(D,G,NAME_KEY)
  st(D,C,0)
  ld32(e,G,NAME_LENGTH)
  st(E,C,8)
  imm(D,Var)
  cmp B,TOK_LET
  ne 61f
  imm(D,Let)
  jump 7f
61:
  cmp B,TOK_CONST
  ne 62f
  imm(D,Const)
  jump 7f
62:
  cmp B,TOK_FUNCTION
  ne 7f
  imm(D,Function)
7:
  st(D,C,16)
  ld(E,S,SLOTS)
  plus(E,8)
  imm(D,MAX_GLOBALS*8)
  cmp E,D
  hs Lcompile_limit
  st(E,S,SLOTS)
  st(E,A,VAR_SLOT)
  plus(E,GLOBALS)
  st(E,C,24)
  imm(E,0)
  st(E,C,32)
  ret

// Create the vars of block functions once all lexical declarations are known.
// A function gets no var if a parameter or an enclosing lexical has its name.
// In: PARSE_FN = function, PARSE_SCOPE = its body scope
// Clobbers: A, B, C, D, E, F, G, H, T, J
// Preserves: P, K, S, R
Lparse_annex_vars:
  entry
  ld(R,S,PARSE_FN)
  ld(R,R,FUNC_ANNEX)
  ld(T,S,PARSE_SCOPE)
1:
  jz(R,9f)
  ld(A,R,AST_A)
  ld(A,A,VAR_NAME)
  ld(D,R,AST_C)
2:
  keep(D,T)
  mov T,D
  invoke(Lparse_eval_name)
  mov E,D
  take(D,T)
3:
  jz(E,5f)
  ld(F,E,VAR_NAME)
  cmp F,A
  ne 4f
  ld32(f,E,VAR_KIND)
  cmp F,TOK_LET
  eq 8f
  cmp F,TOK_CONST
  eq 8f
  cmp D,T
  eq 31f
  ld(G,D,SCOPE_KIND)
  jnz(G,4f)
  cmp F,TOK_FUNCTION
  eq 8f
  jump 4f
31:
  jz(F,8f)
  cmp F,VAR_PARAM
  eq 8f
  // Only the body of a function with defaults can hide a parameter.
  ld(G,T,SCOPE_FN)
  ld(G,G,FUNC_DEFAULTS)
  jz(G,5f)
4:
  ld(E,E,VAR_NEXT)
  jump 3b
5:
  cmp D,T
  ne 51f
  ld(C,T,SCOPE_KIND)
  cmp C,SCOPE_FUNCTION
  eq 7f
  cmp C,SCOPE_SCRIPT
  eq 6f
51:
  // Eval code also passes the caller's scopes up to its variables.
  ld(F,S,EVAL_VARS)
  cmp D,F
  eq 7f
  ld(D,D,SCOPE_PARENT)
  jz(D,6f)
  ld(E,D,SCOPE_VARS)
  ld(F,D,SCOPE_NAMES)
  bits(E,F)
  jz(E,5b)
  ld(F,S,EVAL_TARGET)
  jz(F,2b)
  ld(E,D,SCOPE_FN)
  if_encloses E,F,G,7f
  jump 2b
6:
  // Then lexicals of the prelude or an earlier script.
  ld(F,S,EVAL_TARGET)
  jnz(F,7f)
  ld(F,S,EVAL_SITE)
  jnz(F,61f)
  ld(F,S,PRELUDE_END)
  jz(F,7f)
61:
  mov B,A
  invoke(Lparse_global_binding)
  mov A,B
  jnz(C,8f)
7:
  imm(B,TOK_VAR)
  ld(C,T,SCOPE_KIND)
  invoke(Lparse_declare_owner)
  jump 81f
8:
  imm(A,0)
81:
  ld(B,R,AST_B)
  st(A,R,AST_B)
  mov R,B
  jump 1b
9:
  leave

// A reference to the name in TOK_VALUE.
// In: K = token, TOK_VALUE = name entry
// Out: A = AST_IDENT or AST_PRIVATE node
// Clobbers: B, C, D, E, J
// Preserves: F, G, H, T, P, K, S, R
Lparse_ident:
  entry
  parse_node AST_IDENT,48
  cmp K,TOK_PRIVATE
  ne 11f
  imm(B,AST_PRIVATE)
  st32(b,A,AST_KIND)
11:
  ld(B,S,TOK_VALUE)
  st(B,A,AST_A)
  ld32(c,B,NAME_STRICT)
  cmp C,3
  ne 2f
  ld(C,S,PARSE_FN)
  ld(C,C,FUNC_FLAGS)
  mask(C,FUNC_FLAG_STRICT)
  jnz(C,Lreject_strict_reserved)
2:
  // The innermost function then needs its arguments object.
  ld(C,S,ARGS_NAME)
  cmp B,C
  ne 1f
  keep(A,A)
  ld(C,S,PARSE_FN)
  invoke(Lparse_uses_arguments)
  take(A,B)
1:
  ld(B,S,PARSE_FN)
  st(B,A,AST_D)
  ld(B,S,PARSE_SCOPE)
  ld(C,B,SCOPE_REFS)
  st(C,A,AST_C)
  st(A,B,SCOPE_REFS)
  leave

// C = the function whose body uses the arguments object.
Lparse_uses_arguments:
  ld(D,C,FUNC_FLAGS)
  mov E,D
  mask(E,FUNC_FLAG_ARROW)
  jz(E,1f)
  ld(C,C,FUNC_PARENT)
  jump Lparse_uses_arguments
1:
  mov E,D
  mask(E,FUNC_FLAG_FIELD)
  jnz(E,9f)
  mov E,D
  mask(E,FUNC_FLAG_ARGUMENTS+FUNC_FLAG_SCRIPT)
  jnz(E,9f)
  bits(D,FUNC_FLAG_ARGUMENTS)
  st(D,C,FUNC_FLAGS)
9:
  ret

// The call node in R is a direct eval. It sees the variables of every
// enclosing function and the arguments object of its own.
Lparse_direct_eval:
  ld(C,S,PARSE_FN)
  ld(D,C,FUNC_FLAGS)
  mov E,D
  mask(E,FUNC_FLAG_SCRIPT+FUNC_FLAG_STRICT)
  jnz(E,Lparse_expose)
  bits(D,FUNC_FLAG_EVAL_CALL)
  st(D,C,FUNC_FLAGS)
// Keep all that the code here can name for later code.
Lparse_expose:
  entry
  invoke(Lparse_use_this)
  ld(C,S,PARSE_FN)
  ld(D,C,FUNC_FLAGS)
  mov E,D
  mask(E,FUNC_FLAG_ARROW)
  jz(E,5f)
  // Eval in an arrow uses the enclosing receiver and home object.
  bits(D,FUNC_FLAG_SUPER_ARROW)
  st(D,C,FUNC_FLAGS)
4:
  ld(C,C,FUNC_PARENT)
  ld(D,C,FUNC_FLAGS)
  mov E,D
  mask(E,FUNC_FLAG_ARROW)
  jnz(E,4b)
  bits(D,FUNC_FLAG_SUPER_ARROW)
  st(D,C,FUNC_FLAGS)
5:
  mov E,D
  mask(E,FUNC_FLAG_SCRIPT)
  jnz(E,6f)
  // Eval and its arrows can capture this and new.target after return.
  bits(D,FUNC_FLAG_TARGET+FUNC_FLAG_HAS_ARROW)
  bits(D,FUNC_FLAG_SUPER)
  st(D,C,FUNC_FLAGS)
6:
  ld(C,S,PARSE_FN)
  ld(D,C,FUNC_FLAGS)
  mask(D,FUNC_FLAG_FIELD)
  jnz(D,11f)
  invoke(Lparse_uses_arguments)
11:
  ld(E,S,PARSE_SCOPE)
2:
  jz(E,3f)
  ld(C,E,SCOPE_FN)
  st(C,E,SCOPE_EVAL)
  ld(D,C,FUNC_FLAGS)
  bits(D,FUNC_FLAG_EVAL)
  st(D,C,FUNC_FLAGS)
  ld(E,E,SCOPE_PARENT)
  jump 2b
3:
  leave

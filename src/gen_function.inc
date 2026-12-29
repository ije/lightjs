// Allocate descriptors before emitting code so closures can refer forward.
// In: PARSE_FUNCTIONS = parsed functions
// Out: one descriptor per function, J advanced
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, S, R
Lgen_functions:
  entry
  ld(B,S,EVAL_BLOCK)
  // The block identifies this compilation even when evals share a string.
  st(B,S,SCRIPT_DESC)
#ifdef __aarch64__
  // Set bit 0 for a closed function that was compiled by its first call.
  // Other evals share it, so a call site can keep it (Linterp_record_target).
  jz(B,1f)
  ld(A,S,EVAL_SITE)
  ld(A,A,-16)
  cmp A,-5
  ne 1f
  plus(B,1)
  st(B,S,SCRIPT_DESC)
1:
  ld(B,S,EVAL_BLOCK)
#endif
  ld(R,S,PARSE_FUNCTIONS)
  // Allocate the descriptor of a dynamic script with its bytecode.
  // Its inner functions can then outlive their enclosing script.
  jz(B,1f)
  ld(B,R,FUNC_FLAGS)
  mask(B,FUNC_FLAG_SCRIPT)
  jz(B,1f)
  ld(B,R,FUNC_NEXT)
  jz(B,1f)
  mov R,B
1:
  jz(R,2f)
  ld(A,S,EVAL_BLOCK)
  jz(A,10f)
  invoke(Lgen_choose_lazy)
  ld(A,R,FUNC_LAZY)
  cmp A,LAZY_INNER
  ne 10f
  imm(A,0)
  jump 12f
10:
#ifdef __aarch64__
  // Before every descriptor: the block of its compilation, or 0 for code that
  // lives as long as the realm. Linterp_record_target compares these words.
  imm(A,FNDESC_SIZE+8)
  invoke(Lgen_heap)
  ld(B,S,SCRIPT_DESC)
  st(B,A,0)
  plus(A,8)
#else
  imm(A,FNDESC_SIZE)
  invoke(Lgen_heap)
#endif
12:
  st(A,R,FUNC_DESC)
  ld(R,R,FUNC_NEXT)
  jump 1b
2:
  // Direct eval and with find names at run time, so functions inside them
  // keep the whole chain. The program of a direct eval has a parent too.
  // The debugger shows the variables of all functions around the code.
  ld(R,S,PARSE_FUNCTIONS)
  ld(D,R,FUNC_PARENT)
  ld(A,S,DEBUG_STATE)
  bits(D,A)
21:
  ld(A,R,FUNC_FLAGS)
  imm(B,FUNC_FLAG_EVAL)
  bits(B,FUNC_FLAG_WITH)
  mask(A,B)
  bits(A,D)
  ld(B,R,FUNC_PARENT)
  jnz(A,22f)
  jz(B,23f)
  ld(A,B,FUNC_OUTER)
  mask(A,OUTER_ALL)
  jz(A,23f)
22:
  plus(B,OUTER_ALL)
  st(B,R,FUNC_OUTER)
23:
  ld(R,R,FUNC_NEXT)
  jnz(R,21b)
  st(J,S,ARENA_TOP)
  ld(R,S,PARSE_FUNCTIONS)
3:
  jz(R,4f)
  invoke(Lgen_function)
  ld(R,R,FUNC_NEXT)
  jump 3b
4:
  ld(A,S,PARSE_FUNCTIONS)
  ld(A,A,FUNC_DESC)
  st(A,S,SCRIPT_DESC)
  ld(B,S,EVAL_BLOCK)
  jnz(B,7f)
  ld(B,S,HEAP_START)
  jnz(B,8f)
  // Keep lazy bytecode in the script arena across runs. A named load is
  // the largest operation here (50 bytes for at least two chars).
  ld(R,S,PARSE_FUNCTIONS)
  ld(C,S,LAZY_END)
5:
  ld(B,R,FUNC_BODY)
  cmp B,-1
  ne 6f
  ld(A,R,FUNC_DESC)
  ld(B,A,FN_SIZE)
  shlq(B,5)
  plus(B,512)
  plus(C,B)
6:
  ld(R,R,FUNC_NEXT)
  jnz(R,5b)
  st(C,S,LAZY_END)
8:
  leave
7:
  invoke(Lgen_trim_block)
  leave

// Decide if a function of eval code waits for its first call. It must
// compile to the same code from its own source text.
// In: R = function (FUNC_*) after its parent
// Out: FUNC_LAZY
// Clobbers: A, B
// Preserves: C, D, E, F, G, H, T, P, K, J, S, R
Lgen_choose_lazy:
  ld(B,S,DEBUG_STATE)
  jnz(B,9f)
  ld(B,R,FUNC_PARENT)
  jz(B,9f)
  ld(A,B,FUNC_LAZY)
  cmp A,LAZY_CHECKED
  hs 3f
  ld(A,R,FUNC_LAZY)
  jnz(A,9f)
  // Compiling twice takes longer, so do it only to save memory.
  ld(A,S,POOL_FRESH)
  ld(B,S,POOL_START)
  minus(A,B)
  imm(B,LAZY_POOL)
  cmp A,B
  lo 9f
  ld(A,R,FUNC_FLAGS)
  imm(B,-1-FUNC_FLAG_STRICT-FUNC_FLAG_ARGUMENTS-FUNC_FLAG_HAS_ARROW-FUNC_FLAG_REST)
  mask(A,B)
  jnz(A,9f)
  ld(A,R,FUNC_WITH)
  jnz(A,9f)
  // The first call compiles all of a function.
  ld(A,S,EVAL_SITE)
  ld(A,A,-16)
  cmp A,-5
  eq 9f
  // Code elsewhere in the script may inspect the arguments object.
  ld(A,R,FUNC_FLAGS)
  mask(A,FUNC_FLAG_ARGUMENTS)
  jz(A,1f)
  ld(A,S,PARSE_FUNCTIONS)
  ld(A,A,FUNC_FLAGS)
  mask(A,FUNC_FLAG_REFLECT)
  jnz(A,9f)
1:
  // A name can turn up in the eval object of an outer function.
  ld(B,R,FUNC_PARENT)
2:
  ld(A,B,FUNC_FLAGS)
  mask(A,FUNC_FLAG_EVAL_CALL)
  jnz(A,9f)
  ld(B,B,FUNC_PARENT)
  jnz(B,2b)
  imm(A,LAZY_CHECKED)
  jump 4f
3:
  imm(A,LAZY_INNER)
4:
  st(A,R,FUNC_LAZY)
9:
  ret

// Return the unused end of the last block of an eval compilation.
// Clobbers: A, B, C, D
Lgen_trim_block:
  ld(A,S,EVAL_BLOCK)
  ld(B,S,EVAL_END)
  minus(A,8)
  mov C,B
  minus(C,A)
  // Smaller blocks have no size word, and the linear heap has no tags.
  cmp C,1024
  ls 1f
  ld(D,S,POOL_START)
  cmp A,D
  lo 1f
  ld(D,S,POOL_MARK)
  cmp A,D
  hs 1f
  ld(C,S,EVAL_POS)
  minus(C,A)
  plus(C,7)
  shrq(C,3)
  cmp C,127
  hs 2f
  imm(C,127)
2:
  st(C,A,0)
  shlq(C,3)
  plus(C,A)
  st(C,S,EVAL_END)
  ld(D,S,POOL_LARGE)
  cmp D,B
  ne 1f
  st(C,S,POOL_LARGE)
1:
  ret

#include "gen_body_check.inc"

// In: R = function (FUNC_*), J = output
// Out: bytecode at GEN_CODE_BASE, J = its end
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, S, R
Lgen_function:
  entry
  keep(R,R)
  st(R,S,PARSE_FN)
  st(J,S,GEN_CODE_BASE)
  ld(A,S,ARENA)
  imm(B,GEN_PLACES)
  plus(A,B)
  mov B,A
  plus(B,PLACES_SIZE)
  st(B,A,PLACES_END)
  imm(B,0)
  st(B,A,PLACES_PC)
  ld(B,R,FUNC_START)
  ld(C,S,SOURCE)
  // The distances are never 0.
  minus(B,C)
  minus(B,1)
  st(B,A,PLACES_POS)
  ld(A,S,GEN_HANDLERS)
  imm(B,ARENA_RANGES)
  plus(A,B)
  st(A,S,GEN_EXIT_POS)
  imm(A,0)
  st(A,S,GEN_NCONSTS)
  st(A,S,GEN_NWIDE)
  st(A,S,GEN_WITH)
  st(A,S,GEN_LOOP)
  st(A,S,GEN_LABELS)
  ld(A,S,GEN_HANDLERS)
  st(A,S,GEN_HANDLER_POS)
  // In a dynamic script defer closed functions with ordinary parameters
  // even when their statements required the full parser. A -5 site is
  // already compiling the body for its first invocation.
  ld(A,S,DEBUG_STATE)
  jnz(A,90f)
  ld(A,S,EVAL_BLOCK)
  jz(A,90f)
  ld(A,R,FUNC_LAZY)
  cmp A,LAZY_NEVER
  eq 90f
  ld(A,R,FUNC_FLAGS)
  cmp A,FUNC_FLAG_STRICT
  hi 90f
  ld(A,R,FUNC_DEFAULTS)
  jnz(A,90f)
  ld(A,R,FUNC_NCONTEXT)
  jnz(A,90f)
  ld(A,R,FUNC_WITH)
  jnz(A,90f)
  ld(A,R,FUNC_SCOPE)
  ld(A,A,SCOPE_HOISTED)
  jnz(A,90f)
  ld(A,S,EVAL_SITE)
  ld(A,A,-16)
  cmp A,-5
  eq 90f
  ld(A,R,FUNC_BODY)
  cmp A,-1
  eq 90f
  imm(C,-1)
  mov D,R
  invoke(Lgen_check_body)
  jz(A,90f)
  imm(A,-1)
  st(A,R,FUNC_BODY)
90:
  // Other variables are in the context. The prologue also moves simple
  // parameters there, before their registers serve as temporaries.
  ld(A,R,FUNC_NLOCALS)
  cmp A,LOCAL_REGISTERS
  ls 92f
  imm(A,LOCAL_REGISTERS)
  st(A,R,FUNC_NLOCALS)
  // Incoming values wait in context slots of their own until each is bound.
  ld(C,R,FUNC_NCONTEXT)
  ld(D,R,FUNC_DEFAULTS)
91:
  jz(D,93f)
  ld(B,D,DEFAULT_REGISTER)
  cmp B,A
  lo 911f
  st(C,D,DEFAULT_SLOT)
  plus(C,1)
911:
  ld(D,D,16)
  jump 91b
93:
  st(C,R,FUNC_NCONTEXT)
92:
  // A use of arguments may follow a captured block or a private name.
  // Lay out its slots only after the entire function has been parsed.
  ld(A,R,FUNC_FLAGS)
  mask(A,FUNC_FLAG_ARGUMENTS)
  jz(A,Lgen_check_parameters)
  // No escapes, generators, dynamic scopes or direct eval. Keep the incoming
  // vector until a property lookup needs an object. On x64 the function can
  // have simple parameters, see Lgen_unmap.
  ld(B,R,FUNC_FLAGS)
#ifdef __aarch64__
  imm(A,-1-FUNC_FLAG_ARGUMENTS-FUNC_FLAG_STRICT)
#else
  imm(A,-1-FUNC_FLAG_ARGUMENTS-FUNC_FLAG_STRICT-FUNC_FLAG_METHOD)
#endif
  mask(B,A)
  jnz(B,Lgen_reserve_arguments)
  ld(B,R,FUNC_NPARAMS)
#ifndef __aarch64__
  jz(B,96f)
  // The debugger looks for mapped parameters in the context.
  ld(B,S,DEBUG_STATE)
  jnz(B,Lgen_reserve_arguments)
96:
  ld(B,R,FUNC_DEFAULTS)
#endif
  jnz(B,Lgen_reserve_arguments)
  ld(B,R,FUNC_NCONTEXT)
  jnz(B,Lgen_reserve_arguments)
  ld(B,R,FUNC_WITH)
  jnz(B,Lgen_reserve_arguments)
  ld(B,S,PARSE_FUNCTIONS)
  ld(B,B,FUNC_FLAGS)
  mask(B,FUNC_FLAG_REFLECT)
  jnz(B,Lgen_reserve_arguments)
  ld(B,R,FUNC_SCOPE)
  ld(B,B,SCOPE_HOISTED)
98:
  jz(B,99f)
  // Lexical bindings only. A hoisted function can capture anything. The
  // first statement of the body follows the last binding.
  ld32(a,B,AST_KIND)
  cmp A,AST_DECLARE
  ne 99f
  ld(A,B,AST_A)
  jnz(A,Lgen_reserve_arguments)
  ld(B,B,AST_NEXT)
  jump 98b
99:
  ld(B,R,FUNC_BODY)
#ifdef __aarch64__
  // Lone forwarding calls and constant reads use incoming slots directly.
  jz(B,Lgen_reserve_arguments)
  ld(A,B,AST_NEXT)
  jnz(A,1010f)
  ld32(a,B,AST_KIND)
  cmp A,AST_CALL
  eq Lgen_reserve_arguments
  cmp A,AST_RETURN
  ne 1010f
  ld(A,B,AST_A)
  jz(A,Lgen_reserve_arguments)
  ld32(a,A,AST_KIND)
  cmp A,AST_CALL
  eq Lgen_reserve_arguments
1010:
  ld32(a,B,AST_KIND)
  cmp A,AST_RETURN
  ne 1001f
  ld(A,B,AST_A)
  jz(A,Lgen_reserve_arguments)
  ld32(c,A,AST_KIND)
  cmp C,AST_MEMBER
  eq Lgen_reserve_arguments
  cmp C,AST_INDEX
  ne 1001f
  ld(A,A,AST_B)
  ld32(a,A,AST_KIND)
  cmp A,AST_NUMBER
  eq Lgen_reserve_arguments
1001:
#endif
  imm(C,0)
  imm(D,0)
91:
  jz(B,94f)
  ld32(a,B,AST_KIND)
  cmp A,AST_VAR
  ne 94f
  ld(A,B,AST_A)
  jz(A,93f)
  ld(F,A,AST_NEXT)
  jnz(F,93f)
  ld(F,A,AST_C)
  ld32(g,F,AST_KIND)
  cmp G,AST_IDENT
  ne 93f
  ld(F,F,AST_B)
  jz(F,93f)
  ld32(g,F,VAR_KIND)
  cmp G,VAR_ARGUMENTS
  ne 93f
  ld(A,A,AST_B)
  ld32(f,A,AST_KIND)
  cmp F,AST_IDENT
  ne Lgen_reserve_arguments
  ld(C,A,AST_B)
  jz(C,Lgen_reserve_arguments)
  ld32(f,C,VAR_KIND)
  cmp F,TOK_VAR
  ne Lgen_reserve_arguments
  mov D,B
  jump 94f
93:
  ld(B,B,AST_NEXT)
  jump 91b
94:
  imm(E,0)
  ld(A,R,FUNC_BODY)
  keep(C,D)
  invoke(Lgen_check_body)
  take(C,D)
  jz(A,Lgen_reserve_arguments)
  jz(E,Lgen_reserve_arguments)
  jz(D,95f)
  imm(A,AST_EMPTY)
  st32(a,D,AST_KIND)
95:
#ifndef __aarch64__
  xor F,F                    // reads of arguments[i]
951:
#endif
  ld32(a,E,AST_KIND)
#ifdef __aarch64__
  cmp A,AST_CALL
  ne 96f
  imm(A,AST_ARG_APPLY)
  st32(a,E,AST_KIND)
  ld(E,E,AST_B)
  ld(E,E,AST_NEXT)
  ld(E,E,AST_C)
  jnz(E,95b)
  jump 97f
96:
#endif
  plus(A,AST_ARG_LENGTH-AST_MEMBER)
  st32(a,E,AST_KIND)
  ld(E,E,AST_A)
  ld(E,E,AST_C)
#ifdef __aarch64__
  jnz(E,95b)
#else
  minus(A,AST_ARG_LENGTH)
  bits(F,A)
  jnz(E,951b)
#endif
97:
  ld(A,R,FUNC_FLAGS)
  mask(A,-1-FUNC_FLAG_ARGUMENTS)
  st(A,R,FUNC_FLAGS)
#ifdef __aarch64__
  // This body has no parameters, context, or hidden prologue. Keep
  // two incoming values between the locals and the call temporaries.
  ld(B,R,FUNC_NLOCALS)
  imm(A,OP_SaveArgs)
  invoke(Lgen_op_u16)
  imm(A,-1)
  st(A,S,GEN_COMPLETION)
  mov A,B
  plus(B,2)
  st(B,S,GEN_TEMP)
  st(B,S,GEN_MAX_REG)
  jump Lgen_init_locals
#else
  gen_op OP_SaveArgs
  jz(F,Lgen_unmap)
  jump Lgen_check_parameters

// Without a read of arguments[i] nothing shows that the parameters of a
// sloppy function are mapped. Keep them in registers like all others.
// Otherwise LdaArg and StaArg access them.
Lgen_unmap:
  ld(D,R,FUNC_SCOPE)
  ld(D,D,SCOPE_VARS)
1:
  jz(D,Lgen_check_parameters)
  ld32(a,D,VAR_WHERE)
  cmp A,WHERE_CONTEXT
  ne 2f
  imm(A,WHERE_REGISTER)
  st32(a,D,VAR_WHERE)
  ld(A,D,VAR_SLOT)
  add A,[R+FUNC_NPARAMS]
  st(A,D,VAR_SLOT)
2:
  ld(D,D,VAR_NEXT)
  jump 1b
#endif

#include "gen_parameters.inc"

Lgen_init_locals:
  // Variables start undefined.
  ld(B,R,FUNC_NPARAMS)
  cmp A,B
  ls 1f
  minus(A,B)
  mov C,A
  imm(A,OP_Undefs)
  invoke(Lgen_op_reg)
  st16(c,J,0)
  plus(J,2)
1:
  ld(B,R,FUNC_NCONTEXT)
  jz(B,1f)
  ld(A,R,FUNC_FLAGS)
  mask(A,FUNC_FLAG_ARGUMENTS+FUNC_FLAG_SCRIPT)
  cmp A,FUNC_FLAG_ARGUMENTS
  eq 1f
  invoke(Lgen_push_context)
1:
  ld(A,R,FUNC_NPARAMS)
  cmp A,LOCAL_REGISTERS
  ls 1f
  invoke(Lgen_save_parameters)
1:
  ld(A,R,FUNC_FLAGS)
  mask(A,FUNC_FLAG_HAS_ARROW)
  jz(A,Lgen_init_super)
  // A derived constructor can be initialized by an escaping arrow.
  // All references must share the dispatch frame's live receiver.
  ld(A,R,FUNC_FLAGS)
  mask(A,FUNC_FLAG_DERIVED)
  jz(A,101f)
  ld(A,R,FUNC_FLAGS)
  mask(A,FUNC_FLAG_SCRIPT)
  jnz(A,102f)
  // Otherwise super() stores this in the context.
  mov D,R
  invoke(Lgen_binds_once)
  eq 105f
  imm(B,FRAME_CALLER/8)
  jump 103f
102:
  ld(C,S,EVAL_SITE)
  ld32(b,C,-48)
  plus(B,1)
  ld32(e,C,-32)
  imm(G,OP_LdaContext)
  invoke(Lgen_context_slot)
  jump 104f
101:
  imm(B,FRAME_THIS/8)
103:
  imm(A,OP_Ldar)
  invoke(Lgen_op_u16)
104:
  imm(G,OP_StaContext)
  imm(B,0)
  ld(E,R,FUNC_NCONTEXT)
  minus(E,1)
  invoke(Lgen_context_slot)
105:
  ld(A,R,FUNC_FLAGS)
  mask(A,FUNC_FLAG_TARGET)
  jz(A,Lgen_init_super)
  ld(A,R,FUNC_FLAGS)
  mask(A,FUNC_FLAG_SCRIPT)
  jz(A,11f)
  ld(C,S,EVAL_SITE)
  ld32(b,C,-48)
  plus(B,1)
  ld32(d,C,-28)
  mask(D,FUNC_FLAG_SUPER_ARROW)
  jz(D,111f)
  // The arrow's method comes before new.target in the owner's context.
  imm(G,OP_LdaContext)
  ld32(e,C,-32)
  minus(E,2)
  invoke(Lgen_context_slot)
  keep(B,B)
  imm(A,OP_Star)
  imm(B,FRAME_CALLEE/8)
  invoke(Lgen_op_u16)
  take(B,C)
111:
  imm(G,OP_LdaContext)
  ld(E,S,EVAL_SITE)
  ld32(e,E,-32)
  minus(E,1)
  invoke(Lgen_context_slot)
  jump 12f
11:
  ld(A,R,FUNC_FLAGS)
  imm(B,FUNC_FLAG_GENERATOR+FUNC_FLAG_ASYNC)
  mask(A,B)
  jz(A,13f)
  gen_op OP_LdaUndefined
  jump 12f
13:
  gen_op OP_NewTarget
12:
  imm(G,OP_StaContext)
  imm(B,0)
  ld(E,R,FUNC_NCONTEXT)
  minus(E,2)
  invoke(Lgen_context_slot)
Lgen_init_super:
  // A lexical super uses the owner's method and receiver, even when the
  // arrow outlives that activation. Reserve self before new.target and this.
  ld(A,R,FUNC_FLAGS)
  mask(A,FUNC_FLAG_SUPER_ARROW)
  jz(A,1f)
  ld(A,R,FUNC_FLAGS)
  mask(A,FUNC_FLAG_ARROW)
  jnz(A,14f)
  imm(A,OP_Ldar)
  imm(B,FRAME_CALLEE/8)
  invoke(Lgen_op_u16)
  ld(E,R,FUNC_NCONTEXT)
  minus(E,2)
  ld(B,R,FUNC_FLAGS)
  mask(B,FUNC_FLAG_TARGET)
  jz(B,15f)
  minus(E,1)
15:
  imm(G,OP_StaContext)
  imm(B,0)
  invoke(Lgen_context_slot)
  jump 1f
14:
  mov D,R
16:
  ld(D,D,FUNC_PARENT)
  ld(C,D,FUNC_FLAGS)
  mask(C,FUNC_FLAG_ARROW)
  jnz(C,16b)
  invoke(Lgen_depth_fn)
  // The arrow's own iteration context is pushed after this load.
  ld32(c,R,FUNC_NITER)
  jz(C,161f)
  minus(B,1)
161:
  imm(G,OP_LdaContext)
  ld(E,D,FUNC_NCONTEXT)
  minus(E,1)
  invoke(Lgen_context_slot)
  jz(C,162f)
  plus(B,1)
162:
  mov A,E
  ld(C,D,FUNC_FLAGS)
  mask(C,FUNC_FLAG_TARGET)
  jz(C,17f)
  minus(A,1)
17:
  shlq(B,32)
  bits(A,B)
  ld(C,R,FUNC_DESC)
  jz(C,171f)
  st(A,C,FNDESC_SUPER)
171:
  ld(A,D,FUNC_FLAGS)
  mask(A,FUNC_FLAG_DERIVED)
  jz(A,18f)
  gen_op OP_DerivedThis
  jump 1f
18:
  imm(A,OP_Star)
  imm(B,FRAME_THIS/8)
  invoke(Lgen_op_u16)
1:
  ld32(b,R,FUNC_NITER)
  jz(B,1f)
  invoke(Lgen_push_context)
1:
  // Captured parameters move to the context. The own name of a function
  // expression holds the callee.
  ld(A,R,FUNC_SCOPE)
  ld(R,A,SCOPE_VARS)
2:
  jz(R,5f)
  ld32(b,R,VAR_KIND)
  jz(B,21f)
  cmp B,VAR_SHADOW
  ne 3f
21:
  ld32(b,R,VAR_WHERE)
  cmp B,WHERE_CONTEXT
  ne 4f
#ifndef __aarch64__
  mov A,R
  call Lgen_saved_parameter
  je 4f
#endif
  ld32(b,R,VAR_HOME)
  mov E,B
  imm(A,32767)
  invoke(Lgen_prefix)
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
  mov A,R
  invoke(Lgen_store_var)
  jump 4f
3:
  cmp B,VAR_PARAM
  ne 31f
  tagged A,ArrayHole
  invoke(Lgen_load_const)
  mov A,R
  invoke(Lgen_store_var)
  jump 4f
31:
  // The own name holds the callee, the arguments binding the object.
  cmp B,VAR_ARGUMENTS
  hi 4f
  ne 311f
  ld(C,R,VAR_FN)
  ld(C,C,FUNC_FLAGS)
  mask(C,FUNC_FLAG_ARGUMENTS)
  jz(C,4f)
311:
  imm(A,OP_Ldar)
  plus(B,1)
  invoke(Lgen_op_u16)
  mov A,R
  invoke(Lgen_store_var)
4:
  ld(R,R,VAR_NEXT)
  jump 2b
5:
  // Sloppy eval code declares its variables in the caller's scope.
  ld(R,SP,0)
  ld(R,R,FUNC_SCOPE)
  ld(A,R,SCOPE_KIND)
  cmp A,SCOPE_EVAL_CODE
  ne 58f
  ld(R,R,SCOPE_VARS)
  jz(R,58f)
  ld(A,S,EVAL_TARGET)
  jnz(A,56f)
  // Global eval must validate all declarations before creating any.
  // Use the symbol layout accepted by Lcheck_globals.
  mov C,R
  imm(A,16)
50:
  ld32(b,C,VAR_WHERE)
  cmp B,WHERE_EVAL
  ne 501f
  plus(A,40)
501:
  ld(C,C,VAR_NEXT)
  jnz(C,50b)
  cmp A,16
  eq 58f
  invoke(Lgen_heap)
  keep(A,A)
  plus(A,16)
51:
  ld32(b,R,VAR_WHERE)
  cmp B,WHERE_EVAL
  ne 53f
  ld(B,R,VAR_NAME)
  ld(C,B,NAME_KEY)
  st(C,A,0)
  ld32(c,B,NAME_LENGTH)
  st(C,A,8)
  imm(B,Var)
  ld32(c,R,VAR_KIND)
  cmp C,TOK_FUNCTION
  ne 52f
  imm(B,Function)
52:
  st(B,A,16)
  plus(A,40)
53:
  ld(R,R,VAR_NEXT)
  jnz(R,51b)
  take(B,C)
  st(A,B,0)
  mov A,B
  imm(B,-2)
  st(B,A,8)
  invoke(Lgen_const)
  imm(A,OP_EvalVar)
  st16(a,J,0)
  imm(A,3)
  st16(a,J,2)
  st16(b,J,4)
  imm(A,0)
  st32(a,J,6)
  plus(J,10)
  jump 58f
56:
  jz(R,58f)
  ld32(a,R,VAR_WHERE)
  cmp A,WHERE_EVAL
  ne 57f
  ld32(a,R,VAR_KIND)
  cmp A,TOK_VAR
  ne 57f
  mov A,R
  imm(B,3)
  invoke(Lgen_eval_declare)
57:
  ld(R,R,VAR_NEXT)
  jump 56b
58:
  // Async functions reject their promise if parameter evaluation throws.
  // Generator parameter errors are synchronous.
  ld(R,SP,0)
  ld(A,R,FUNC_FLAGS)
  imm(B,FUNC_FLAG_GENERATOR+FUNC_FLAG_ASYNC)
  mask(A,B)
  imm(B,FUNC_FLAG_ASYNC)
  cmp A,B
  ne 59f
  imm(A,OP_GenStart)
  ld(B,S,GEN_TEMP)
  invoke(Lgen_op_u16)
59:
  // A derived class gets its fields from super().
  ld(A,R,FUNC_FLAGS)
  mask(A,FUNC_FLAG_DERIVED)
  jnz(A,591f)
  ld(A,R,FUNC_FLAGS)
  mask(A,FUNC_FLAG_FIELDS)
  jz(A,591f)
  invoke(Lgen_fields)
591:
  // Evaluate defaults in source order before any hoisted function.
  ld(A,R,FUNC_NPARAMS)
  ld(R,R,FUNC_DEFAULTS)
  jz(R,7f)
  cmp A,LOCAL_REGISTERS
  ls 6f
  // The saved values take turns in the first temporary register.
  invoke(Lgen_temp)
6:
  jz(R,7f)
  ld(B,R,DEFAULT_REGISTER)
  cmp B,LOCAL_REGISTERS
  lo 605f
  ld(E,R,DEFAULT_SLOT)
  st(B,R,DEFAULT_SLOT)
  imm(B,LOCAL_REGISTERS)
  st(B,R,DEFAULT_REGISTER)
  ld(D,SP,0)
  ld(C,D,FUNC_ARG_PREFIX)
  plus(E,C)
  imm(B,0)
  ld32(c,D,FUNC_NITER)
  jz(C,604f)
  imm(B,1)
604:
  imm(G,OP_LdaContext)
  invoke(Lgen_context_slot)
  imm(A,OP_Star)
  imm(B,LOCAL_REGISTERS)
  invoke(Lgen_op_reg)
  // The prologue could not store the array of a rest parameter.
  ld(A,R,0)
  jz(A,605f)
  ld32(b,A,VAR_KIND)
  cmp B,VAR_PARAM
  eq 605f
  invoke(Lgen_store_var)
605:
  ld(A,R,8)
  jz(A,62f)
  gen_op OP_LdaUndefined
  ld(B,R,DEFAULT_REGISTER)
  imm(A,OP_TestSeq)
  invoke(Lgen_op_reg)
  imm(A,OP_JmpIfFalse)
  invoke(Lgen_jump)
  keep(A,A)
  ld(A,R,8)
  invoke(Lgen_expr)
  ld(A,R,0)
  jz(A,60f)
  ld32(b,A,VAR_KIND)
  cmp B,VAR_PARAM
  eq 60f
  invoke(Lgen_store_var)
  jump 61f
60:
  ld(B,R,DEFAULT_REGISTER)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
61:
  take(A,B)
  invoke(Lgen_label)
62:
  ld(A,R,24)
  jnz(A,621f)
  ld(A,R,0)
  ld32(b,A,VAR_KIND)
  cmp B,VAR_PARAM
  ne 63f
  ld(B,R,DEFAULT_REGISTER)
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
  ld(A,R,0)
  gen_position
  st32(c,A,VAR_HOME)
  invoke(Lgen_store_var)
  jump 63f
621:
  ld(B,R,DEFAULT_REGISTER)
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
  ld(A,R,24)
  invoke(Lgen_pattern)
63:
  // The arity still needs the position.
  ld(B,R,DEFAULT_REGISTER)
  cmp B,LOCAL_REGISTERS
  ne 64f
  ld(B,R,DEFAULT_SLOT)
  st(B,R,DEFAULT_REGISTER)
64:
  ld(R,R,16)
  jump 6b
7:
  ld(R,SP,0)
  ld(R,R,FUNC_SCOPE)
  // The scope of eval code lists names for early errors there.
  ld(A,R,SCOPE_KIND)
  cmp A,SCOPE_EVAL_CODE
  eq 73f
  ld(R,R,SCOPE_DECLS)
72:
  jz(R,73f)
  ld(A,R,8)
  invoke(Lgen_load_var)
  ld(A,R,16)
  invoke(Lgen_store_var)
  ld(R,R,0)
  jump 72b
73:
  ld(R,SP,0)
  ld(A,R,FUNC_FLAGS)
  mask(A,FUNC_FLAG_GENERATOR)
  jz(A,71f)
  imm(A,OP_GenStart)
  ld(B,S,GEN_TEMP)
  invoke(Lgen_op_u16)
71:
  ld(A,R,FUNC_FLAGS)
  mask(A,FUNC_FLAG_DEFAULT)
  jz(A,74f)
  invoke(Lgen_default_constructor)
74:
  ld(A,R,FUNC_BODY)
  invoke(Lgen_statements)
  ld(B,S,GEN_COMPLETION)
  cmp B,0
  negv 8f
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
  jump Lgen_function_return
8:
  invoke(Lgen_function_end)
  jump 81f
Lgen_function_return:
  gen_op OP_Return
81:
  ld(R,SP,0)
  ld(A,R,FUNC_LAZY)
  cmp A,LAZY_CHECKED
  lo 89f
  // The body is valid. Its first call compiles it again. The functions
  // inside still read the bodies of the ones around them.
  ne 86f
  imm(A,-1)
  st(A,R,FUNC_BODY)
86:
  ld(A,S,ARENA_TOP)
  cmp A,J
  hs 88f
  st(J,S,ARENA_TOP)
88:
  ld(J,S,GEN_CODE_BASE)
  ld(R,R,FUNC_DESC)
  jump Lgen_function_metadata
89:
  // Move the code, its source positions and the constants to the compile heap.
  ld(R,R,FUNC_DESC)
  ld(B,S,ARENA)
  imm(C,GEN_PLACES)
  plus(B,C)
  st(J,B,PLACES_PC)
  ld(C,B,PLACES_END)
  plus(B,PLACES_SIZE)
  mov A,C
  minus(A,B)
  plus(A,J)
  ld(D,S,ARENA_END)
  cmp A,D
  hs Lcompile_limit
1:
  cmp B,C
  hs 2f
  ld(A,B,0)
  st(A,J,0)
  plus(B,8)
  plus(J,8)
  jump 1b
2:
  // C - B is at most 0 and above -8.
  minus(C,B)
  plus(J,C)
  imm(A,0)
  st(A,J,0)
  ld(C,S,GEN_CODE_BASE)
  mov A,J
  minus(A,C)
  plus(A,7)
  mask(A,-8)
  keep(A,A)
  ld(C,S,GEN_NCONSTS)
  ld(B,S,GEN_NWIDE)
  jz(B,90f)
  imm(C,WIDE_START)
  plus(C,B)
90:
  shlq(C,3)
  plus(C,32)
  plus(A,C)
  jz(R,91f)
  invoke(Lgen_heap)
  jump 92f
91:
  // Keep the source and closure chain reachable from the script.
  mov C,A
  plus(C,FNDESC_SIZE+8)
  invoke(Lallocate_cell)
  ld(B,S,SCRIPT_DESC)
  st(B,C,0)
  plus(C,8)
  mov R,C
  st(R,S,SCRIPT_DESC)
  ld(B,SP,16)
  st(R,B,FUNC_DESC)
  mov A,R
  imm(B,0)
  imm(C,FNDESC_SIZE)
  system(memset)
  mov A,R
  plus(A,FNDESC_SIZE)
92:
  take(B,C)
  plus(B,A)
  plus(B,24)
  st(B,R,FNDESC_CONSTS)
  st(A,R,FNDESC_CODE)
  ld(C,S,GEN_CODE_BASE)
  ld(B,S,ARENA)
  imm(D,GEN_PLACES)
  plus(B,D)
  ld(B,B,PLACES_PC)
  minus(B,C)
  plus(B,A)
  st(B,R,FNDESC_CODE_END)
  imm(B,JIT_CALL_THRESHOLD)
  st(B,R,FNDESC_COUNTER)
  imm(B,0)
  st(B,R,FNDESC_DEOPTS)
  mov B,C
  mov C,J
  minus(C,B)
  plus(C,7)
  mask(C,-8)
  system(memcpy)
  ld(A,S,ARENA_TOP)
  cmp A,J
  hs 21f
  st(J,S,ARENA_TOP)
21:
  ld(J,S,GEN_CODE_BASE)
  // The try ranges, if any.
  imm(G,0)
  ld(C,S,GEN_HANDLERS)
  ld(D,S,GEN_HANDLER_POS)
  cmp C,D
  eq 22f
  mov A,D
  minus(A,C)
  // Include the 32-bit terminator and round to a whole word.
  plus(A,4+7)
  mask(A,-8)
  invoke(Lgen_heap)
  mov G,A
  ld(C,S,GEN_HANDLERS)
  ld(D,S,GEN_HANDLER_POS)
21:
  ld32(b,C,0)
  st32(b,A,0)
  plus(C,4)
  plus(A,4)
  cmp C,D
  lo 21b
  imm(B,-1)
  st32(b,A,RANGE_START)
22:
  ld(A,R,FNDESC_CONSTS)
  st(R,A,CODE_HDR_DESC)
  st(G,A,CODE_HDR_HANDLERS)
  ld(B,R,FNDESC_CODE)
  st(B,A,CODE_HDR_CODE)
  ld(C,S,GEN_CONSTS)
  ld(D,S,GEN_NCONSTS)
3:
  jz(D,4f)
  ld(B,C,0)
  st(B,A,0)
  plus(C,8)
  plus(A,8)
  minus(D,1)
  jump 3b
4:
  ld(D,S,GEN_NWIDE)
  jz(D,6f)
  // The wide constants start at a fixed index. Clear the unused ones.
  ld(C,S,GEN_NCONSTS)
  imm(B,0)
5:
  st(B,A,0)
  plus(A,8)
  plus(C,1)
  cmp C,WIDE_START
  lo 5b
  ld(C,S,ARENA_END)
  imm(E,ARENA_SCRATCH)
  plus(C,E)
  st(B,S,GEN_NWIDE)
  jump 3b
6:
  ld(A,S,GEN_MAX_REG)
  shlq(A,3)
#ifdef __aarch64__
  // Room for extra arguments keeps short calls on the direct path.
  ld(B,SP,0)
  ld(B,B,FUNC_FLAGS)
  mask(B,FUNC_FLAG_REST)
  jz(B,61f)
  plus(A,REST_ROOM)
61:
#endif
  plus(A,15)
  mask(A,-16)
  st(A,R,FNDESC_FRAME)

  // First call of a script function. Keep its original source and name.
  ld(B,R,ENTRY_PC)
  jz(B,Lgen_function_metadata)
  take(C,A)
  ld(A,C,FUNC_FLAGS)
  mask(A,FUNC_FLAG_TAIL)
  jz(A,7f)
  ld(A,R,FLAGS)
  bits(A,RETURNS_CALL)
  st(A,R,FLAGS)
7:
  addr(A,Linterp_enter)
  st(A,R,ENTRY_PC)
  leave

#include "gen_metadata.inc"

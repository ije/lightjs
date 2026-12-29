// Give the bindings of a scope cells of their own for a new iteration. The
// old cells do if no closure can hold them. Their scope has a slot for that.
// In: A = list head, B = 0 fresh variables, 1 copy the loop bindings before
//   the update, 2 block declarations, 3 single binding
// Out: J advanced. The code preserves the accumulator only for 0 and 3
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, S, R
#define ITER_FRESH  0
#define ITER_COPY   1
#define ITER_BLOCK  2
#define ITER_SINGLE 3
Lgen_iteration:
  ld(C,S,PARSE_FN)
  ld32(c,C,FUNC_NITER)
  jz(C,9f)
  entry
  keep(A,B)
  invoke(Lgen_clean_scope)
  mov R,A
  take(A,B)
  jnz(R,1f)
  invoke(Lgen_fresh_cells)
  leave
1:
  ld(C,S,GEN_TEMP)
  keep(C,C)
  keep(A,B)
  jnz(B,2f)
  invoke(Lgen_temp)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
2:
  imm(G,OP_LdaContext)
  invoke(Lgen_clean_slot)
  imm(A,OP_JmpIfTrue)
  invoke(Lgen_jump)
  mov C,A
  take(A,B)
  keep(A,B)
  keep(C,C)
  invoke(Lgen_fresh_cells)
  gen_op OP_LdaTrue
  imm(G,OP_StaContext)
  invoke(Lgen_clean_slot)
  take(A,B)
  ld(B,SP,8)
  cmp B,ITER_COPY
  eq 3f
  mov C,A
  imm(A,OP_Jmp)
  invoke(Lgen_jump)
  keep(A,A)
  mov A,C
  invoke(Lgen_label)
  invoke(Lgen_empty_cells)
  take(A,B)
3:
  invoke(Lgen_label)
  take(A,B)
  jnz(B,4f)
  ld(B,SP,0)
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
4:
  take(A,B)
  st(A,S,GEN_TEMP)
  leave
9:
  ret

// Access the slot SCOPE_CLEAN of scope R in this frame.
// In: G = OP_LdaContext or OP_StaContext
// Out: J advanced
// Clobbers: A, B, E
// Preserves: C, D, F, G, H, T, P, K, S, R
Lgen_clean_slot:
  imm(B,0)
  ld32(e,R,SCOPE_CLEAN)
  jump Lgen_context_slot

// The scope that owns all cells of a list, if it has a SCOPE_CLEAN.
// In: A, B as for Lgen_iteration
// Out: A = scope or 0
// Clobbers: C, D, E, F, G, H
// Preserves: B, T, P, K, J, S, R
Lgen_clean_scope:
  mov D,A
  imm(A,0)
  imm(H,0)
  cmp B,ITER_SINGLE
  eq 9f
1:
  jz(D,5f)
  mov E,D
  cmp B,ITER_BLOCK
  ne 2f
  ld32(f,D,AST_KIND)
  cmp F,AST_DECLARE
  ne 5f
  ld(E,D,AST_B)
2:
  ld32(f,E,VAR_WHERE)
  cmp F,WHERE_ITER
  ne 3f
  ld(G,E,VAR_LOOP)
  jz(G,8f)
  mov A,G
  plus(H,1)
3:
  cmp B,ITER_BLOCK
  ne 4f
  ld(D,D,AST_NEXT)
  jump 1b
4:
  ld(D,D,VAR_NEXT)
  jump 1b
5:
  jz(A,9f)
  ld32(f,A,SCOPE_CELLS)
  cmp F,H
  eq 9f
8:
  imm(A,0)
9:
  ret

// Empty all cells of scope R.
// Out: J advanced
// Clobbers: A, B, C, D, E, F, G, H
// Preserves: T, P, K, S, R
Lgen_empty_cells:
  entry
  tagged A,ArrayHole
  invoke(Lgen_load_const)
  ld(H,R,SCOPE_VARS)
1:
  jz(H,2f)
  ld(A,H,VAR_LOOP)
  cmp A,R
  ne 11f
  imm(G,OP_StaCell)
  imm(B,0)
  ld(E,H,VAR_SLOT)
  invoke(Lgen_context_slot)
11:
  ld(H,H,VAR_NEXT)
  jump 1b
2:
  leave

// The code that follows makes a closure that can hold the cells of scope A
// and of the ones around it.
// In: A = innermost scope
// Out: J advanced. The code clobbers the accumulator
// Clobbers: A, B, C, D, E, G
// Preserves: F, H, T, P, K, S, R
Lgen_reach_cells:
  entry
  mov R,A
1:
  jz(R,9f)
  ld(D,R,SCOPE_FN)
  ld(C,S,PARSE_FN)
  cmp D,C
  ne 2f
  ld32(c,R,SCOPE_CLEAN)
  jz(C,2f)
  gen_op OP_LdaUndefined
  imm(G,OP_StaContext)
  invoke(Lgen_clean_slot)
2:
  ld(R,R,SCOPE_PARENT)
  jump 1b
9:
  leave

// The first captured binding copies the context. The rest share that copy.
// In: A, B as for Lgen_iteration
// Out: J advanced. The code preserves the accumulator
// Clobbers: A, C, D, E, F, G
// Preserves: B, H, T, P, K, S, R
Lgen_fresh_cells:
  entry
  ld(C,S,PARSE_FN)
  ld32(c,C,FUNC_NITER)
  jz(C,9f)
  mov D,A
1:
  jz(D,9f)
  mov E,D
  cmp B,2
  ne 2f
  ld32(f,D,AST_KIND)
  cmp F,AST_DECLARE
  ne 9f
  ld(E,D,AST_B)
2:
  ld32(f,E,VAR_WHERE)
  cmp F,WHERE_ITER
  ne 4f
  ld(F,E,VAR_SLOT)
  cmp B,1
  ne 3f
  imm(G,0x80000000)
  bits(F,G)
3:
  invoke(Lgen_reset_iteration)
  imm(C,0)
4:
  cmp B,3
  eq 9f
  cmp B,2
  ne 5f
  ld(D,D,AST_NEXT)
  jump 1b
5:
  ld(D,D,VAR_NEXT)
  jump 1b
9:
  leave

// Large functions use 32-bit operands.
// In: F = slot, bit 31 copies the old value, C = context size to clone or 0
// Out: J advanced
// Clobbers: A, F, G
// Preserves: B, C, D, E, H, T, P, K, S, R
Lgen_reset_iteration:
  ld(G,S,PARSE_FN)
  ld32(g,G,FUNC_NITER)
  imm(A,32767)
  cmp G,A
  ls 1f
  gen_op OP_Wide
  st32(f,J,0)
  plus(J,4)
  gen_op OP_ResetIteration
  st32(c,J,0)
  jump 2f
1:
  gen_op OP_ResetIteration
  mov G,F
  shrq(G,31)
  shlq(G,15)
  bits(F,G)
  st16(f,J,0)
  st16(c,J,2)
2:
  plus(J,4)
  ret

// Statement list A.
Lgen_statements:
  entry
  mov R,A
  imm(B,2)
  invoke(Lgen_iteration)
1:
  jz(R,2f)
  mov A,R
  invoke(Lgen_statement)
  ld(R,R,AST_NEXT)
  jump 1b
2:
  leave

// Jump out when test A is false. Returns the operand address in A.
Lgen_unless:
  entry
  // A negated binary test can branch on the original predicate.
  ld32(b,A,AST_KIND)
  cmp B,AST_UNARY
  ne 1f
  ld(B,A,AST_A)
  cmp B,33
  ne 1f
  ld(C,A,AST_B)
  ld32(b,C,AST_KIND)
  cmp B,AST_BINARY
  ne 1f
  mov A,C
  invoke(Lgen_expr)
  imm(A,OP_JmpIfTrue)
  jump 2f
1:
  invoke(Lgen_expr)
  imm(A,OP_JmpIfFalse)
2:
  invoke(Lgen_jump)
  leave

// The value of a loop, switch, if or try starts at undefined. A plain
// block instead keeps the previous value until a statement replaces it.
Lgen_reset_completion:
  ld(B,S,GEN_COMPLETION)
  cmp B,0
  negv 1f
  gen_op OP_LdaUndefined
  imm(A,OP_Star)
  jump Lgen_op_reg
1:
  ret

// Only the last sequence operand, right logical operand and either arm of
// a conditional can pass a tail result through to the caller.
Lgen_mark_tail:
  ld(B,S,PARSE_FN)
  ld(B,B,FUNC_FLAGS)
  imm(C,FUNC_FLAG_GENERATOR+FUNC_FLAG_ASYNC)
  mask(C,B)
  jnz(C,9f)
  imm(C,FUNC_FLAG_STRICT+FUNC_FLAG_TRY)
  // A derived constructor must still validate the return value.
  bits(C,FUNC_FLAG_DERIVED)
  mask(B,C)
  cmp B,FUNC_FLAG_STRICT
  ne 9f
  mov B,A
1:
  ld32(c,B,AST_KIND)
  cmp C,AST_CALL
  ne 2f
  imm(C,AST_TAIL)
  st32(c,B,AST_KIND)
  ld(B,S,PARSE_FN)
  ld(C,B,FUNC_FLAGS)
  bits(C,FUNC_FLAG_TAIL)
  st(C,B,FUNC_FLAGS)
  ret
2:
  cmp C,AST_SEQUENCE
  ne 4f
  ld(B,B,AST_A)
3:
  ld(C,B,AST_NEXT)
  jz(C,1b)
  mov B,C
  jump 3b
4:
  cmp C,AST_LOGICAL
  eq 5f
  cmp C,AST_COND
  ne 9f
  entry
  check_stack 0,Lcompile_limit
  keep(A,B)
  ld(A,B,AST_B)
  invoke(Lgen_mark_tail)
  ld(B,SP,8)
  ld(A,B,AST_C)
  invoke(Lgen_mark_tail)
  take(A,B)
  leave
5:
  ld(B,B,AST_C)
  jump 1b
9:
  ret

// Emit statement A. Branches to loop and cleanup emitters carry R = node.
// In: A = statement node, J = output
// Out: J advanced
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, S, R
Lgen_statement:
  entry
  check_stack 0,Lcompile_limit
  mov R,A
  ld32(b,R,AST_KIND)
  mov C,B
  minus(C,AST_FIELD)
  cmp C,AST_RESOURCES-AST_FIELD
  hi Lgen_stmt_expression
  cmp B,AST_DECLARE
  ne Lgen_stmt_annex
  ld(C,R,AST_B)
  ld32(d,C,VAR_HOME)
  mask(D,-1-VAR_READY)
  st32(d,C,VAR_HOME)
  ld32(d,C,VAR_WHERE)
  cmp D,WHERE_IMPORT
  eq 13f
  cmp D,WHERE_GLOBAL
  ne 14f
  ld(D,S,MODULE_CURRENT)
  jz(D,14f)
  ld(A,R,AST_A)
  jz(A,14f)
  // All functions in a cycle exist before the first module body runs.
  imm(A,24)
  invoke(Lgen_heap)
  ld(B,S,MODULE_CURRENT)
  ld(C,B,MODULE_HOISTS)
  st(C,A,0)
  st(A,B,MODULE_HOISTS)
  ld(B,R,AST_B)
  ld(B,B,VAR_SLOT)
  plus(B,GLOBALS)
  plus(B,S)
  st(B,A,8)
  ld(B,R,AST_A)
  ld(B,B,FUNC_DESC)
  st(B,A,16)
13:
  leave
14:
  ld(A,R,AST_A)
  jz(A,11f)
  invoke(Lgen_closure)
  jump 12f
11:
  tagged A,ArrayHole
  invoke(Lgen_load_const)
12:
  ld(A,R,AST_B)
  invoke(Lgen_store_var)
  leave
Lgen_stmt_field:
  // Take the key's constant first. The value can use many more.
  ld(A,S,GEN_TEMP)
  keep(A,A)
  ld(A,R,AST_A)
  imm(B,StrTag)
  bits(A,B)
  invoke(Lgen_const)
  st(B,SP,8)
  ld(A,R,AST_C)
  invoke(Lgen_to_temp)
  keep(A,A)
  ld(A,R,AST_B)
  jnz(A,1f)
  gen_op OP_LdaUndefined
  jump 2f
1:
  invoke(Lgen_expr)
2:
  take(B,C)
  imm(A,OP_SetNamed)
  invoke(Lgen_op_reg)
  take(A,B)
  st(A,S,GEN_TEMP)
  st16(b,J,0)
  plus(J,2)
  imm(A,0)
  imm(B,IC_SET-4)
3:
  st32(a,J,0)
  plus(J,4)
  minus(B,4)
  jnz(B,3b)
  imm(A,FIELD_STORE)
  st32(a,J,-8)
  leave
Lgen_stmt_annex:
  cmp B,AST_FIELD
  eq Lgen_stmt_field
  cmp B,AST_ANNEX
  ne Lgen_stmt_var
  ld(A,R,AST_B)
  jz(A,Lgen_stmt_done)
  ld(A,R,AST_A)
  invoke(Lgen_load_var)
  ld(A,R,AST_B)
  invoke(Lgen_store_var)
  leave
Lgen_stmt_expression:
  ld(B,S,GEN_COMPLETION)
  cmp B,0
  negv 2f
  invoke(Lgen_expr)
  ld(B,S,GEN_COMPLETION)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  leave
2:
  invoke(Lgen_effect)
  leave
Lgen_stmt_var:
  cmp B,AST_VAR
  ne Lgen_stmt_return
  ld(R,R,AST_A)
2:
  jz(R,Lgen_stmt_done)
  mov A,R
  invoke(Lgen_effect)
  ld(R,R,AST_NEXT)
  jump 2b
Lgen_stmt_return:
  cmp B,AST_RETURN
  ne Lgen_stmt_if
  ld(A,R,AST_A)
  invoke(Lgen_return_frame)
  jz(A,2f)
  invoke(Lgen_mark_tail)
  invoke(Lgen_expr)
  ld(B,S,PARSE_FN)
  ld(B,B,FUNC_FLAGS)
  imm(C,FUNC_FLAG_ASYNC+FUNC_FLAG_GENERATOR)
  mask(B,C)
  cmp B,C
  ne 3f
  gen_op OP_GenYield
  jump 3f
2:
  gen_op OP_LdaUndefined
3:
  imm(A,CONTROL_RETURN)
  imm(B,0)
  invoke(Lgen_goto)
  leave
Lgen_stmt_if:
  cmp B,AST_IF
  ne Lgen_stmt_block
  invoke(Lgen_reset_completion)
  ld(A,R,AST_A)
  invoke(Lgen_unless)
  keep(A,A)
  ld(A,R,AST_B)
  invoke(Lgen_statement)
  ld(A,R,AST_C)
  jz(A,2f)
  imm(A,OP_Jmp)
  invoke(Lgen_jump)
  mov B,A
  take(A,C)
  keep(B,B)
  invoke(Lgen_label)
  ld(A,R,AST_C)
  invoke(Lgen_statement)
2:
  take(A,B)
  invoke(Lgen_label)
  leave
Lgen_stmt_block:
  cmp B,AST_BLOCK
  ne Lgen_stmt_resources
  ld(A,R,AST_A)
  invoke(Lgen_statements)
  leave
Lgen_stmt_resources:
  cmp B,AST_RESOURCES
  ne Lgen_stmt_for
  ld(C,R,AST_D)
  cmp C,RESOURCES_INLINE
  hi 1f
  // A declaration runs at most once in its block, so each has its registers.
  ld(B,S,GEN_TEMP)
  st(B,R,AST_B)
  st(B,R,AST_RESOURCES_NEXT)
  imm(A,OP_Undefs)
  invoke(Lgen_op_reg)
  plus(C,C)
  st16(c,J,0)
  plus(J,2)
  plus(C,B)
  minus(C,1)
  st(C,S,GEN_TEMP)
  invoke(Lgen_temp)
  jump 2f
1:
  invoke(Lgen_temp)
  st(A,R,AST_B)
  mov B,A
  imm(A,OP_ResourceOpen)
  invoke(Lgen_op_reg)
2:
  ld(A,R,AST_B)
  keep(A,J)
  jump Lgen_unwind
Lgen_stmt_for:
  cmp B,AST_FOR
  eq 11f
  cmp B,AST_FORIN
  eq 11f
  cmp B,AST_FOROF
  ne Lgen_stmt_while
11:
  // Keep the label on the loop itself when preparing lexical bindings.
  ld(A,R,AST_FOR_SCOPE)
  jz(A,13f)
  ld(A,A,SCOPE_HOISTED)
  invoke(Lgen_statements)
  ld32(b,R,AST_KIND)
13:
  cmp B,AST_FOR
  eq Lgen_for
  cmp B,AST_FORIN
  eq Lgen_forin
  jump Lgen_forof
Lgen_stmt_while:
  cmp B,AST_WHILE
  eq Lgen_while
  cmp B,AST_DO
  eq Lgen_do
  cmp B,AST_SWITCH
  eq Lgen_switch
  cmp B,AST_BREAK
  eq 2f
  cmp B,AST_CONTINUE
  ne Lgen_stmt_label
2:
  minus(B,AST_BREAK)
  mov C,B
  ld(A,R,AST_A)
  invoke(Lgen_find)
  mov A,C
  invoke(Lgen_goto)
  leave
Lgen_stmt_label:
  cmp B,AST_LABEL
  ne Lgen_stmt_throw
  // The labels go to the record of a loop or switch, else to a record
  // of their own that only a labeled break targets.
  mov A,R
2:
  ld(A,A,AST_B)
  ld32(b,A,AST_KIND)
  cmp B,AST_LABEL
  eq 2b
  st(R,S,GEN_LABELS)
  cmp B,AST_RESOURCES
  ne 21f
  ld(B,A,AST_A)
  ld32(b,B,AST_KIND)
21:
  cmp B,AST_FOR
  lo 3f
  cmp B,AST_DO
  ls 4f
3:
  cmp B,AST_SWITCH
  eq 4f
  cmp B,AST_FORIN
  eq 4f
  cmp B,AST_FOROF
  eq 4f
  keep(A,A)
  gen_loop_begin CONTROL_LABEL
  ld(A,SP,CONTROL_SIZE)
  invoke(Lgen_statement)
  gen_loop_end
  plus(SP,16)
  leave
4:
  invoke(Lgen_statement)
  leave
Lgen_stmt_throw:
  cmp B,AST_THROW
  ne Lgen_stmt_with
  ld(A,R,AST_A)
  invoke(Lgen_expr)
  imm(A,OP_Unary)
  imm(B,Throw)
  invoke(Lgen_op_u16)
  leave
Lgen_stmt_with:
  cmp B,AST_WITH
  ne Lgen_stmt_try
  invoke(Lgen_reset_completion)
  ld(A,R,AST_A)
  invoke(Lgen_expr)
  gen_at R
  gen_op OP_With
  ld32(e,R,AST_C)
  jz(E,11f)
  minus(E,1)
  ld(D,S,PARSE_FN)
  ld32(c,D,FUNC_NITER)
  ld32(a,R,AST_C+4)
  jz(A,101f)
  // Closures from earlier iterations keep the previous object. The slot
  // past the end only copies the context.
  mov F,C
  invoke(Lgen_reset_iteration)
  imm(B,0)
  jump 10f
101:
  ld(A,D,FUNC_ARG_PREFIX)
  plus(E,A)
  imm(B,0)
  jz(C,10f)
  imm(B,1)
10:
  imm(G,OP_StaContext)
  invoke(Lgen_context_slot)
  ld(A,S,GEN_TEMP)
  ld(B,S,GEN_WITH)
  keep(A,B)
  mov A,R
  invoke(Lgen_with_capture)
  jump 13f
11:
  ld(A,S,GEN_TEMP)
  ld(B,S,GEN_WITH)
  keep(A,B)
  invoke(Lgen_temp)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  // Lwith_resolve uses a byte offset from K at the current depth.
  imm(A,40)
  invoke(Lgen_heap)
  ld(B,SP,8)
  st(B,A,0)
  ld(B,SP,0)
  plus(B,1)
  shlq(B,3)
  imm(C,0)
  minus(C,B)
  st(C,A,24)
  imm(C,1)
  st(C,A,32)
  st(A,S,GEN_WITH)
13:
  ld(A,R,AST_B)
  invoke(Lgen_statement)
  take(A,B)
  st(A,S,GEN_TEMP)
  st(B,S,GEN_WITH)
  leave
Lgen_stmt_try:
  cmp B,AST_TRY
  ne Lgen_stmt_empty
  invoke(Lgen_reset_completion)
  ld(A,R,AST_D)
  jnz(A,Lgen_finally)
  invoke(Lgen_try_catch)
  leave
Lgen_stmt_empty:
  cmp B,AST_EMPTY
  ne Lcompile_limit
  ld32(b,R,AST_POS)
  plus(B,1)
  shrq(B,32)
  jz(B,Lgen_stmt_done)
  // The statement starts here in debug code.
  mov A,S
  mov B,R
  system(js_debug_site)
  mov B,A
  gen_op OP_Debug
  st32(b,J,0)
  plus(J,4)
Lgen_stmt_done:
  leave

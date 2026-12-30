// A = label or zero, C = 0 for break or 1 for continue. Return the target
// in B. Preserve A and C. Clobber D..F.
Lgen_find:
  ld(B,S,GEN_LOOP)
Lgen_find_record:
  ld(D,B,CONTROL_KIND)
  jnz(A,Lgen_find_label)
  // Unlabeled break accepts loops and switches. Continue requires a loop.
  mov E,D
  plus(E,C)
  cmp E,CONTROL_SWITCH
  ls Lgen_find_done
  jump Lgen_find_parent
Lgen_find_label:
  ld(E,B,CONTROL_LABELS)
Lgen_find_next_label:
  jz(E,Lgen_find_parent)
  ld32(f,E,AST_KIND)
  cmp F,AST_LABEL
  ne Lgen_find_parent
  ld(F,E,AST_A)
  cmp F,A
  eq Lgen_find_done
  ld(E,E,AST_B)
  jump Lgen_find_next_label
Lgen_find_parent:
  ld(B,B,CONTROL_PARENT)
  jump Lgen_find_record
Lgen_find_done:
  ret

// If cleanup intervenes, emit a token and resume the jump after cleanup.
// In: A = action, B = target record or zero
// Out: J advanced
// Clobbers: A, B, C, D, E, F
// Preserves: G, H, T, P, K, S, R
Lgen_goto:
  entry
  keep(A,B)
  ld(R,S,GEN_LOOP)
Lgen_goto_record:
  ld(B,SP,8)
  cmp R,B
  eq Lgen_goto_target
  ld(C,R,CONTROL_KIND)
  cmp C,CONTROL_PATTERN
  eq Lgen_goto_cleanup
  cmp C,CONTROL_FINALLY
  ne Lgen_goto_parent
  ld(A,SP,0)
  // Only distinct destinations need tokens. Record the target directly,
  // independent of how many loops and labels this exit crosses.
  mov F,R
  plus(F,CONTROL_EXITS)
  imm(E,CONTROL_TOKEN_FIRST_EXIT)
Lgen_goto_find_exit:
  ld(D,F,0)
  jz(D,Lgen_goto_add_exit)
  ld(C,D,CONTROL_EXIT_TARGET)
  cmp C,B
  ne Lgen_goto_next_exit
  ld(C,D,CONTROL_EXIT_ACTION)
  cmp C,A
  eq Lgen_goto_save_value
Lgen_goto_next_exit:
  mov F,D
  plus(E,1)
  jump Lgen_goto_find_exit
Lgen_goto_add_exit:
  ld(D,S,GEN_EXIT_POS)
  minus(D,CONTROL_EXIT_SIZE)
  ld(C,S,GEN_HANDLER_POS)
  cmp D,C
  lo Lcompile_limit
  st(D,S,GEN_EXIT_POS)
  st(D,F,0)
  imm(C,0)
  st(C,D,CONTROL_EXIT_NEXT)
  st(B,D,CONTROL_EXIT_TARGET)
  st(A,D,CONTROL_EXIT_ACTION)
Lgen_goto_save_value:
  cmp A,CONTROL_RETURN
  ne Lgen_goto_token
  ld(B,R,CONTROL_VALUE)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
Lgen_goto_token:
  imm(A,OP_LdaSmi)
  mov B,E
  invoke(Lgen_op_u16)
Lgen_goto_cleanup:
  mov B,R
  plus(B,CONTROL_CLEANUP)
  imm(A,OP_Jmp)
  invoke(Lgen_chain_jump)
  jump Lgen_goto_done
Lgen_goto_parent:
  ld(R,R,CONTROL_PARENT)
  jump Lgen_goto_record
Lgen_goto_target:
  ld(A,SP,0)
  cmp A,CONTROL_RETURN
  ne Lgen_goto_loop
  invoke(Lgen_return)
  jump Lgen_goto_done
Lgen_goto_loop:
  mov B,R
  plus(B,CONTROL_BREAKS)
  jz(A,Lgen_goto_jump)
  plus(B,CONTROL_CONTINUES-CONTROL_BREAKS)
Lgen_goto_jump:
  imm(A,OP_Jmp)
  invoke(Lgen_chain_jump)
Lgen_goto_done:
  plus(SP,16)
  leave

// A = range start, J = end, B = bytes from J to the handler.
// Append a range to GEN_HANDLERS. Clobbers A, C and D.
Lgen_range:
  ld(C,S,GEN_HANDLER_POS)
  ld(D,S,GEN_EXIT_POS)
  minus(D,RANGE_SIZE)
  cmp C,D
  hi Lcompile_limit
  ld(D,S,GEN_CODE_BASE)
  minus(A,D)
  st32(a,C,RANGE_START)
  mov A,J
  minus(A,D)
  st32(a,C,RANGE_END)
  plus(A,B)
  st32(a,C,RANGE_HANDLER)
  plus(C,RANGE_SIZE)
  st(C,S,GEN_HANDLER_POS)
  ret

// Try block and catch clause of node R. The handler follows the jump
// over it.
Lgen_try_catch:
  entry
  ld(A,S,PARSE_FN)
  ld(B,A,FUNC_FLAGS)
  keep(A,B)
  bits(B,FUNC_FLAG_TRY)
  st(B,A,FUNC_FLAGS)
  keep(J,J)
  ld(A,R,AST_A)
  invoke(Lgen_statement)
  take(A,B)
  imm(B,6)
  invoke(Lgen_range)
  take(A,B)
  invoke(Lgen_restore_flags)
  imm(A,OP_Jmp)
  invoke(Lgen_jump)
  keep(A,A)
  ld(A,R,AST_B)
  jz(A,1f)
  imm(B,3)
  invoke(Lgen_iteration)
  ld(A,R,AST_B)
  invoke(Lgen_store_var)
  jump 2f
1:
  ld(A,R,AST_C)
  ld(A,A,AST_B)
  jz(A,2f)
  invoke(Lgen_temp)
  keep(A,A)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  ld(A,R,AST_C)
  ld(A,A,AST_C)
  invoke(Lgen_statements)
  take(B,C)
  st(B,S,GEN_TEMP)
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
  ld(A,R,AST_C)
  ld(A,A,AST_B)
  invoke(Lgen_pattern)
2:
  invoke(Lgen_reset_completion)
  ld(A,R,AST_C)
  invoke(Lgen_statement)
  take(A,B)
  invoke(Lgen_label)
  leave

// Register the resource in the accumulator, which keeps its value.
// In: A = using declaration
// Out: J advanced
// Clobbers: A, B, C, D, E, F
// Preserves: G, H, T, P, K, S, R
Lgen_resource_use:
  entry
  ld(C,A,AST_C)
  ld(B,A,AST_D)
  ld(D,B,AST_D)
  cmp D,RESOURCES_INLINE
  hi 1f
  ld(R,B,AST_RESOURCES_NEXT)
  mov C,R
  plus(C,2)
  st(C,B,AST_RESOURCES_NEXT)
  mov B,R
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  imm(A,OP_JmpIfNullish)
  invoke(Lgen_jump)
  keep(A,A)
  imm(A,OP_Require)
  imm(B,0)
  invoke(Lgen_op_u16)
  mov B,R
  imm(A,OP_GetNamed)
  invoke(Lgen_op_reg)
  literal Tag+IteratorSymbol+12
  invoke(Lgen_name)
  imm(A,OP_Require)
  imm(B,1)
  invoke(Lgen_op_u16)
  mov B,R
  plus(B,1)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  take(A,B)
  invoke(Lgen_label)
  mov B,R
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
  leave
1:
  // One stack register is shared by all resources of the scope.
  ld(B,B,AST_B)
  imm(A,OP_ResourceUse)
  invoke(Lgen_op_reg)
  st16(c,J,0)
  plus(J,2)
  leave

// Dispose the resources that stayed in registers, the last one first.
// In: A = register of the completion value, before that of its token,
//   R = AST_RESOURCES
// Out: J advanced
// Clobbers: A, B, C, D, E
// Preserves: F, G, H, T, P, K, S, R
Lgen_resource_close:
  entry
  keep(P,K)
  mov P,A
  ld(K,R,AST_RESOURCES_NEXT)
  ld(R,R,AST_B)
1:
  cmp K,R
  eq 2f
  minus(K,2)
  mov B,K
  plus(B,1)
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
  imm(A,OP_JmpIfNullish)
  invoke(Lgen_jump)
  ld(E,S,GEN_TEMP)
  keep(A,E)
  keep(J,J)
#ifdef __aarch64__
  plus(E,1) // FRAME_BCP above the regular header
#endif
  bits(E,1)
  mov A,E
  plus(A,FRAME_HEADER-1)
  st(A,S,GEN_TEMP)
  invoke(Lgen_temp)
  mov B,E
  plus(B,6)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  mov B,K
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
  mov B,E
  plus(B,7)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  plus(B,1)
  imm(A,OP_Call)
  invoke(Lgen_op_reg)
  imm(A,0)
  st16(a,J,0)
  st(A,J,2)
  plus(J,10)
  take(A,B)
  imm(B,6)
  invoke(Lgen_range)
  imm(A,OP_Jmp)
  invoke(Lgen_jump)
  mov E,A
  // The error replaces the completion, or suppresses the error before it.
  mov B,P
  imm(A,OP_Suppress)
  invoke(Lgen_op_reg)
  imm(A,-2)
  minus(A,P)
  st16(a,J,0)
  plus(J,2)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  imm(A,OP_LdaSmi)
  imm(B,CONTROL_TOKEN_THROW)
  invoke(Lgen_op_u16)
  mov B,P
  plus(B,1)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  mov A,E
  invoke(Lgen_label)
  take(A,E)
  st(E,S,GEN_TEMP)
  invoke(Lgen_label)
  jump 1b
2:
  take(P,K)
  leave

// For-of opens the iterator before the protected assignment and body.
// Its four registers have the layout used by Literation_open.
Lgen_forof:
  invoke(Lgen_reset_completion)
  ld(A,R,AST_B)
  invoke(Lgen_expr)
  ld(A,S,GEN_TEMP)
  keep(A,J)
  invoke(Lgen_temp)
  invoke(Lgen_temp)
  invoke(Lgen_temp)
  invoke(Lgen_temp)
  st(A,R,AST_D)
  mov B,A
  ld(C,R,AST_B)
  gen_at C
  imm(A,OP_IterOpen)
  ld(C,R,AST_FOR_AWAIT)
  jz(C,1f)
  imm(A,OP_AsyncOpen)
1:
  invoke(Lgen_op_reg)
  jump Lgen_unwind

// Enter the cleanup with a token in the accumulator. A return or throw
// also saves its payload. [SP] holds GEN_TEMP and [SP+8] the range start
// on entry to Lgen_unwind, before pushing the CONTROL_FINALLY record.
Lgen_finally:
  ld(A,S,GEN_TEMP)
  keep(A,J)
Lgen_unwind:
  invoke(Lgen_temp)
  invoke(Lgen_temp)
  mov D,A
  minus(D,1)
#ifdef __aarch64__
  // Normal completion and loop jumps have no payload. Give the JIT a
  // defined slot when they merge with a throw or a return.
  mov B,D
  imm(A,OP_Undefs)
  invoke(Lgen_op_reg)
  imm(A,1)
  st16(a,J,0)
  plus(J,2)
#endif
  imm(A,CONTROL_FINALLY)
  imm(B,0)
  keep(A,B)
  imm(A,0)
  keep(D,A)
  ld(B,S,GEN_LOOP)
  keep(B,A)
  mov A,SP
  st(A,S,GEN_LOOP)
  ld(A,S,PARSE_FN)
  ld(B,A,FUNC_FLAGS)
  keep(A,B)
  bits(B,FUNC_FLAG_TRY)
  st(B,A,FUNC_FLAGS)
  ld32(a,R,AST_KIND)
  cmp A,AST_RESOURCES
  ne Lgen_unwind_forof
  ld(A,R,AST_C)
  jz(A,Lgen_unwind_body)
  // For-of registers each value before assigning its binding.
  invoke(Lgen_resource_use)
  ld(A,R,AST_C)
  ld(A,A,AST_B)
  invoke(Lgen_assign_acc)
  jump Lgen_unwind_body
Lgen_unwind_forof:
  cmp A,AST_FOROF
  ne Lgen_unwind_try
  invoke(Lgen_for_each)
  // IteratorStep, done and value access must not close on failure.
  ld(A,R,AST_B)
  plus(A,4)
  st(A,SP,16+CONTROL_SIZE+8)
  jump Lgen_unwind_handler
Lgen_unwind_try:
  ld(A,R,AST_C)
  jz(A,Lgen_unwind_body)
  invoke(Lgen_try_catch)
  jump Lgen_unwind_handler
Lgen_unwind_body:
  ld(A,R,AST_A)
  invoke(Lgen_statement)
Lgen_unwind_handler:
  take(A,B)
  invoke(Lgen_restore_flags)
  ld(A,SP,CONTROL_SIZE+8)
  imm(B,10)
  invoke(Lgen_range)
  imm(A,OP_LdaSmi)
  imm(B,CONTROL_TOKEN_NORMAL)
  invoke(Lgen_op_u16)
  imm(A,OP_Jmp)
  invoke(Lgen_jump)
  st(A,SP,CONTROL_SIZE+8)
  ld(B,SP,CONTROL_VALUE)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  imm(A,OP_LdaSmi)
  imm(B,CONTROL_TOKEN_THROW)
  invoke(Lgen_op_u16)
  ld(A,SP,CONTROL_SIZE+8)
  invoke(Lgen_label)
  ld(A,SP,CONTROL_CLEANUP)
  invoke(Lgen_chain)
  ld(B,SP,CONTROL_VALUE)
  plus(B,1)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  ld(A,SP,CONTROL_PARENT)
  st(A,S,GEN_LOOP)
  ld32(a,R,AST_KIND)
  cmp A,AST_RESOURCES
  ne Lgen_unwind_iterator
  ld(A,SP,CONTROL_VALUE)
  ld(C,R,AST_D)
  cmp C,RESOURCES_INLINE
  hi 1f
  invoke(Lgen_resource_close)
  jump Lgen_unwind_dispatch
1:
  ld(B,R,AST_B)
  imm(A,OP_ResourceClose)
  invoke(Lgen_op_reg)
  ld(B,SP,CONTROL_VALUE)
  imm(A,-1)
  minus(A,B)
  st16(a,J,0)
  plus(J,2)
  jump Lgen_unwind_dispatch
Lgen_unwind_iterator:
  cmp A,AST_FOROF
  ne Lgen_unwind_finally
  ld(B,R,AST_D)
  ld(C,R,AST_FOR_AWAIT)
  jnz(C,Lgen_unwind_async)
  imm(A,OP_IterClose)
  invoke(Lgen_op_reg)
  jump Lgen_unwind_dispatch
Lgen_unwind_async:
  // AsyncIteratorClose preserves a pending throw if return rejects.
  keep(J,J)
  imm(A,OP_AsyncClose)
  invoke(Lgen_op_reg)
  imm(A,OP_AsyncClosed)
  invoke(Lgen_op_reg)
  take(A,B)
  imm(B,6)
  invoke(Lgen_range)
  imm(A,OP_Jmp)
  invoke(Lgen_jump)
  keep(A,A)
  invoke(Lgen_temp)
  st(A,SP,8)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  imm(A,OP_LdaSmi)
  imm(B,CONTROL_TOKEN_THROW)
  invoke(Lgen_op_u16)
  ld(B,SP,16+CONTROL_VALUE)
  plus(B,1)
  imm(A,OP_TestSeq)
  invoke(Lgen_op_reg)
  imm(A,OP_JmpIfTrue)
  invoke(Lgen_jump)
  take(C,B)
  keep(A,C)
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
  imm(A,OP_Unary)
  imm(B,Throw)
  invoke(Lgen_op_u16)
  ld(A,SP,0)
  invoke(Lgen_label)
  take(B,A)
  invoke(Lgen_label)
  jump Lgen_unwind_dispatch
Lgen_unwind_finally:
  // An abrupt finally keeps its own value. Only a normal exit restores
  // the value saved from the try or catch.
  ld(B,S,GEN_COMPLETION)
  cmp B,0
  negv 21f
  invoke(Lgen_temp)
  keep(A,A)
  mov C,A
  ld(B,S,GEN_COMPLETION)
  invoke(Lgen_move)
  invoke(Lgen_reset_completion)
21:
  ld(A,R,AST_D)
  invoke(Lgen_statement)
  ld(C,S,GEN_COMPLETION)
  cmp C,0
  negv Lgen_unwind_dispatch
  take(B,D)
  invoke(Lgen_move)
Lgen_unwind_dispatch:
  // Dispatch the throw first, then the targets in their assigned order.
  // Point at the list head first so CONTROL_EXIT_NEXT also works for throw.
  mov B,SP
  plus(B,CONTROL_EXITS)
  imm(A,CONTROL_TOKEN_THROW)
  keep(A,B)
Lgen_unwind_next_token:
  ld(B,SP,0)
  imm(A,OP_LdaSmi)
  invoke(Lgen_op_u16)
  ld(B,SP,16+CONTROL_VALUE)
  plus(B,1)
  imm(A,OP_TestSeq)
  invoke(Lgen_op_reg)
  imm(A,OP_JmpIfFalse)
  invoke(Lgen_jump)
  keep(A,A)
  ld(B,SP,32+CONTROL_VALUE)
  imm(A,OP_Ldar)
  ld(C,SP,16)
  cmp C,CONTROL_TOKEN_THROW
  ne Lgen_unwind_exit
  invoke(Lgen_op_reg)
  imm(A,OP_Unary)
  imm(B,Throw)
  invoke(Lgen_op_u16)
  jump Lgen_unwind_next_exit
Lgen_unwind_exit:
  ld(D,SP,24)
  ld(C,D,CONTROL_EXIT_ACTION)
  cmp C,CONTROL_RETURN
  ne 43f
  invoke(Lgen_op_reg)
43:
  ld(A,D,CONTROL_EXIT_ACTION)
  ld(B,D,CONTROL_EXIT_TARGET)
  invoke(Lgen_goto)
Lgen_unwind_next_exit:
  take(A,B)
  invoke(Lgen_label)
  ld(A,SP,0)
  plus(A,1)
  st(A,SP,0)
  ld(B,SP,8)
  ld(B,B,CONTROL_EXIT_NEXT)
  st(B,SP,8)
  jnz(B,Lgen_unwind_next_token)
  ld32(a,R,AST_KIND)
  cmp A,AST_FOROF
  ne 61f
  ld(A,R,AST_B)
  invoke(Lgen_label)
61:
  ld(A,SP,16+CONTROL_SIZE)
  st(A,S,GEN_TEMP)
  plus(SP,16+CONTROL_SIZE+16)
  leave

// Look a string up in the names that typeof can return.
// In: A = AST_STRING
// Out: D = TYPE_*, or TYPE_COUNT if it is none
// Clobbers: A, B, C, E, F, G, H, T
// Preserves: P, K, J, S, R
Lgen_type_of_name:
  entry
  ld(A,A,AST_A)
  untag A
  imm(D,0)
1:
  keep(A,D)
  addr(B,Ltype_names)
  shlq(D,TEXT_ROW_SHIFT)
  plus(B,D)
  system(strcmp)
#ifdef __aarch64__
  mov w4,w0
#else
  mov r8d,eax
#endif
  take(A,D)
  jz(E,2f)
  plus(D,1)
  cmp D,TYPE_COUNT
  lo 1b
2:
  leave

// Test the type of the accumulator.
// In: B = TYPE_*
// Out: J advanced
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, S, R
Lgen_type_test:
  entry
  cmp B,TYPE_NUMBER
  ne 1f
  gen_op OP_IsNumber
  leave
1:
  imm(A,OP_IsType)
  invoke(Lgen_op_u16)
  leave

// Find a switch over typeof that has only names of types as cases.
// In: R = AST_SWITCH
// Out: A = operand of typeof, or zero
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lgen_typeof_operand:
  entry
  ld(A,R,AST_A)
  ld32(b,A,AST_KIND)
  cmp B,AST_UNARY
  ne 9f
  ld(B,A,AST_A)
  cmp B,Typeof
  ne 9f
  ld(A,A,AST_B)
  ld32(c,A,AST_KIND)
  cmp C,AST_IDENT
  ne 1f
  // Unbound names need the non-throwing typeof lookup.
  ld(C,A,AST_B)
  jz(C,9f)
1:
  keep(A,A)
  ld(R,R,AST_B)
2:
  jz(R,4f)
  ld(A,R,AST_A)
  jz(A,3f)
  ld32(b,A,AST_KIND)
  cmp B,AST_STRING
  ne 8f
  invoke(Lgen_type_of_name)
  cmp D,TYPE_COUNT
  eq 8f
3:
  ld(R,R,AST_NEXT)
  jump 2b
4:
  take(A,B)
  leave
8:
  plus(SP,16)
9:
  imm(A,0)
  leave

#define SWITCH_TYPES 0x100000000  // the cases test the type of the discriminant

// Keep the discriminant in the switch record while compiling cases.
Lgen_switch:
  invoke(Lgen_reset_completion)
  ld(A,S,GEN_TEMP)
  keep(A,A)
  gen_loop_begin CONTROL_SWITCH
  invoke(Lgen_typeof_operand)
  imm(B,SWITCH_TYPES)
  jnz(A,5f)
  ld(A,R,AST_A)
  imm(B,0)
5:
  st(B,SP,CONTROL_DISCRIMINANT)
  ld(B,R,AST_C)
  jnz(B,8f)
  ld(B,R,AST_B)
6:
  jz(B,7f)
  ld(C,B,AST_A)
  jz(C,61f)
  ld32(c,C,AST_KIND)
  cmp C,AST_STRING
  hi 8f
61:
  ld(B,B,AST_NEXT)
  jump 6b
7:
  invoke(Lgen_literal_test)
  jump 9f
8:
  invoke(Lgen_to_temp)
9:
  ld(B,SP,CONTROL_DISCRIMINANT)
  bits(A,B)
  st(A,SP,CONTROL_DISCRIMINANT)
  ld(A,R,AST_C)
  invoke(Lgen_statements)
  // Without a match go to the default or out. K is the head of those jumps.
  mov B,SP
  plus(B,CONTROL_BREAKS)
  keep(R,R)
  keep(P,K)
  mov K,B
  ld(R,R,AST_B)
1:
  jz(R,2f)
  imm(B,0)
  st(B,R,AST_C)
  ld(A,R,AST_A)
  jnz(A,11f)
  mov K,R
  plus(K,AST_C)
11:
  ld(R,R,AST_NEXT)
  jump 1b
2:
  ld(R,SP,16)
  ld(B,SP,32+CONTROL_DISCRIMINANT)
  shrq(B,32)
  jnz(B,20f)
  invoke(Lgen_switch_numbers)
  jnz(A,3f)
20:
  ld(R,R,AST_B)
21:
  jz(R,22f)
  ld(A,R,AST_A)
  jz(A,23f)
  ld(B,SP,32+CONTROL_DISCRIMINANT)
  mov C,B
  shrq(C,32)
  jz(C,24f)
  ld32(b,SP,32+CONTROL_DISCRIMINANT)
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
  ld(A,R,AST_A)
  invoke(Lgen_type_of_name)
  mov B,D
  invoke(Lgen_type_test)
  jump 25f
24:
  invoke(Lgen_expr)
  ld(B,SP,32+CONTROL_DISCRIMINANT)
  imm(A,OP_TestSeq)
  invoke(Lgen_op_reg)
25:
  imm(A,OP_JmpIfTrue)
  invoke(Lgen_jump)
  st(A,R,AST_C)
23:
  ld(R,R,AST_NEXT)
  jump 21b
22:
  mov B,K
  imm(A,OP_Jmp)
  invoke(Lgen_chain_jump)
3:
  take(P,K)
  ld(R,SP,0)
  ld(R,R,AST_B)
4:
  jz(R,5f)
  ld(A,R,AST_C)
  jz(A,42f)
  ld(B,R,AST_A)
  jz(B,41f)
  invoke(Lgen_label)
  jump 42f
41:
  invoke(Lgen_chain)
42:
  ld(A,R,AST_B)
  invoke(Lgen_statements)
  ld(R,R,AST_NEXT)
  jump 4b
5:
  take(R,A)
  gen_loop_end
  take(A,B)
  st(A,S,GEN_TEMP)
  leave

// Find the case of a switch over many number literals, or many string literals, by
// binary search. CaseIndex turns a string into the slot of its case in a table among
// the constants of the function (CASE_*), which Lcase_find searches. Free slots are 0.
// In: R = AST_SWITCH whose control record starts 32 bytes above SP,
//   K = head of the jumps to the default
// Out: A = 0 if the cases need a test one by one, J advanced otherwise
// Clobbers: B, C, D, E, F, G, H, T, P
// Preserves: K, S, R
#define SWITCH_SEARCH_MIN 24
#define SWITCH_NAMES_MIN 12
#define CASE_SLOTS_MAX 16384 // slots are operands of LdaSmi
Lgen_switch_numbers:
#ifdef __aarch64__
  ld(P,SP,32+CONTROL_DISCRIMINANT)
#else
  ld(P,SP,40+CONTROL_DISCRIMINANT)
#endif
  entry
  // Collect pairs of a sortable value and the case between the try ranges
  // and the finally targets. Negative numbers sort by the inverted magnitude.
  ld(R,R,AST_B)
  ld(C,S,GEN_HANDLER_POS)
  plus(C,7)
  mask(C,-8)
  mov G,C
  ld(H,S,GEN_EXIT_POS)
  minus(H,16)
  mov A,R
  imm(T,0)
11:
  jz(A,12f)
  ld(B,A,AST_A)
  ld(A,A,AST_NEXT)
  jz(B,11b)
  ld32(b,B,AST_KIND)
  cmp B,AST_STRING
  ne 1f
  plus(T,1)
  jump 11b
12:
  cmp T,SWITCH_NAMES_MIN
  lo 9f
  keep(C,H)
  invoke(Lgen_case_table)
  take(C,H)
  jz(A,9f)
  st(A,S,GEN_CASES)
2:
  jz(R,Lgen_switch_sort)
  ld(A,R,AST_A)
  jz(A,3f)
  cmp G,H
  hi 9f
  keep(C,H)
  keep(G,G)
  ld(A,A,AST_A)
  invoke(Lgen_string)
  mov B,A
  ld(C,S,GEN_CASES)
  invoke(Lcase_insert)
  take(G,E)
  take(C,H)
  st(A,G,0)
  st(R,G,8)
  plus(G,16)
3:
  ld(R,R,AST_NEXT)
  jump 2b
1:
  jz(R,4f)
  ld(A,R,AST_A)
  jz(A,3f)
  imm(E,0)
  ld32(b,A,AST_KIND)
  cmp B,AST_UNARY
  ne 2f
  ld(B,A,AST_A)
  cmp B,45
  ne 9f
  ld(A,A,AST_B)
  ld32(b,A,AST_KIND)
  imm(E,1)
  shlq(E,63)
2:
  cmp B,AST_NUMBER
  ne 9f
  cmp G,H
  hi 9f
  ld(D,A,AST_A)
  xorq(D,E)
  mov E,D
  shrq(E,63)
  jz(E,21f)
  // This also maps minus zero to zero.
  imm(E,-1)
  shrq(E,1)
  xorq(D,E)
  plus(D,1)
21:
  st(D,G,0)
  st(R,G,8)
  plus(G,16)
3:
  ld(R,R,AST_NEXT)
  jump 1b
9:
  imm(A,0)
  leave
4:
  mov T,G
  minus(T,C)
  cmp T,SWITCH_SEARCH_MIN*16
  lo 9b
Lgen_switch_sort:
  mov T,G
  minus(T,C)
  // Shell sort. Equal values stay in source order.
5:
  shrq(T,5)
  shlq(T,4)
  jz(T,Lgen_switch_unique)
  mov E,C
  plus(E,T)
6:
  cmp E,G
  hs 5b
  ld(A,E,0)
  ld(B,E,8)
  mov D,E
7:
  mov F,D
  minus(F,C)
  cmp F,T
  lo 8f
  mov F,D
  minus(F,T)
  ld(H,F,0)
  cmp A,H
  negv 71f
  ne 8f
  ld(R,F,8)
  cmp B,R
  hs 8f
71:
  st(H,D,0)
  ld(R,F,8)
  st(R,D,8)
  mov D,F
  jump 7b
8:
  st(A,D,0)
  st(B,D,8)
  plus(E,16)
  jump 6b
Lgen_switch_unique:
  // Only the first of several equal cases can match.
  mov D,C
  mov E,C
1:
  plus(E,16)
  cmp E,G
  hs 2f
  ld(A,E,0)
  ld(B,D,0)
  cmp A,B
  eq 1b
  plus(D,16)
  st(A,D,0)
  ld(B,E,8)
  st(B,D,8)
  jump 1b
2:
  plus(D,16)
  keep(C,D)
  ld(A,C,8)
  ld(A,A,AST_A)
  ld32(a,A,AST_KIND)
  cmp A,AST_STRING
  ne 3f
  mov B,P
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
  ld(B,S,GEN_CASES)
  ld(C,S,GEN_CONSTS)
  minus(B,C)
  shrq(B,3)
  imm(A,OP_CaseIndex)
  invoke(Lgen_op_u16)
  invoke(Lgen_temp)
  mov P,A
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  imm(A,OP_LdaSmi)
  imm(B,0)
  invoke(Lgen_op_u16)
  mov B,P
  imm(A,OP_TestLt)
  invoke(Lgen_op_reg)
  mov B,K
  imm(A,OP_JmpIfTrue)
  invoke(Lgen_chain_jump)
  jump 4f
3:
  // The comparisons must not convert an object.
  mov B,P
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
  gen_op OP_IsNumber
  mov B,K
  imm(A,OP_JmpIfFalse)
  invoke(Lgen_chain_jump)
4:
  take(A,B)
  invoke(Lgen_switch_range)
  imm(A,1)
  leave

// Reserve an empty table for CaseIndex among the constants.
// In: T = number of names
// Out: A = its address, or 0 if there is no room
// Clobbers: B, C, D, E, F
// Preserves: G, H, T, P, K, J, S, R
Lgen_case_table:
  imm(E,16)
1:
  cmp E,CASE_SLOTS_MAX
  hi 9f
  mov F,E
  shrq(F,1)
  cmp F,T
  hs 2f
  shlq(E,1)
  jump 1b
2:
  ld(D,S,GEN_NCONSTS)
  mov F,D
  plus(F,E)
  plus(F,1)
  imm(B,SHORT_CONSTS)
  cmp F,B
  hs 9f
  st(F,S,GEN_NCONSTS)
  shlq(D,3)
  ld(A,S,GEN_CONSTS)
  plus(A,D)
  minus(E,1)
  st(E,A,0)
  plus(E,1)
  imm(B,0)
  mov C,A
3:
  plus(C,8)
  st(B,C,0)
  minus(E,1)
  jnz(E,3b)
  ret
9:
  imm(A,0)
  ret

// Load the value of a pair of Lgen_switch_range.
// In: R = pair
// Out: J advanced
// Preserves: P, K, S, R
Lgen_switch_value:
  entry
  ld(B,R,0)
  ld(R,R,8)
  ld(R,R,AST_A)
  ld32(a,R,AST_KIND)
  cmp A,AST_STRING
  eq 1f
  mov A,R
  invoke(Lgen_expr)
  leave
1:
  imm(A,OP_LdaSmi)
  invoke(Lgen_op_u16)
  leave

// In: A..B = sorted pairs, P = register of the number to find, K = head of
//   the jumps to the default
// Out: J advanced
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, S, R
Lgen_switch_range:
  entry
  mov R,A
  keep(B,B)
  mov C,B
  minus(C,A)
  cmp C,4*16
  ls 2f
  shrq(C,5)
  shlq(C,4)
  plus(R,C)
  keep(A,R)
  invoke(Lgen_switch_value)
  mov B,P
  imm(A,OP_TestLt)
  invoke(Lgen_op_reg)
  imm(A,OP_JmpIfTrue)
  invoke(Lgen_jump)
  mov C,A
  mov A,R
  ld(R,SP,0)
  st(C,SP,0)
  ld(B,SP,16)
  st(A,SP,16)
  invoke(Lgen_switch_range)
  take(A,B)
  invoke(Lgen_label)
  mov A,R
  take(B,C)
  invoke(Lgen_switch_range)
  leave
2:
  invoke(Lgen_switch_value)
  mov B,P
  imm(A,OP_TestSeq)
  invoke(Lgen_op_reg)
  imm(A,OP_JmpIfTrue)
  invoke(Lgen_jump)
  ld(B,R,8)
  st(A,B,AST_C)
  plus(R,16)
  ld(B,SP,0)
  cmp R,B
  lo 2b
  mov B,K
  imm(A,OP_Jmp)
  invoke(Lgen_chain_jump)
  take(A,B)
  leave

// The enumeration record lives in four registers b..b+3: current object
// in the prototype chain, object, key end and key cursor, so that its
// address is that of b+3.
Lgen_forin:
  invoke(Lgen_reset_completion)
  ld(A,S,GEN_TEMP)
  keep(A,A)
  ld(A,R,AST_B)
  invoke(Lgen_expr)
  invoke(Lgen_temp)
  keep(A,A)
  invoke(Lgen_temp)
  invoke(Lgen_temp)
  invoke(Lgen_temp)
  ld(B,SP,0)
  plus(B,1)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  imm(A,OP_LdaSmi)
  imm(B,0)
  invoke(Lgen_op_u16)
  ld(B,SP,0)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  ld(B,SP,0)
  plus(B,2)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  ld(B,SP,0)
  plus(B,3)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  take(B,C)
  plus(B,3)
  st(B,R,AST_D)
  invoke(Lgen_for_each)
  ld(A,R,AST_B)
  invoke(Lgen_label)
  take(A,B)
  st(A,S,GEN_TEMP)
  leave

// The jump on exhaustion is patched after the optional iterator close.
Lgen_for_each:
  entry
  gen_loop_enter
  keep(J,J)
  ld(B,R,AST_D)
  ld32(a,R,AST_KIND)
  cmp A,AST_FOROF
  imm(A,OP_ForIn)
  ne 1f
  imm(A,OP_IterNext)
  ld(C,R,AST_FOR_AWAIT)
  jz(C,1f)
  imm(A,OP_AsyncNext)
  invoke(Lgen_op_reg)
  imm(A,OP_AsyncValue)
1:
  invoke(Lgen_op_reg)
  st(J,R,AST_B)
  plus(J,4)
  imm(B,0)
  invoke(Lgen_loop_bindings)
  ld(A,R,AST_A)
  jz(A,2f)
  invoke(Lgen_assign_acc)
2:
  ld(A,R,AST_C)
  invoke(Lgen_statement)
  ld(A,SP,16+CONTROL_CONTINUES)
  invoke(Lgen_chain)
  take(B,C)
  imm(A,OP_JmpLoop)
  invoke(Lgen_jump_back)
  gen_loop_end
  leave

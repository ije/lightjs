// A = a pattern. Preserve the source for the assignment expression.
// A return from a suspended assignment leaves the protected range before
// closing this iterator, so a throwing return method cannot run twice.
// CONTROL_PATTERN saves the protected range start in place of CONTROL_CONTINUES.
.macro gen_bind_begin
  imm(C,CONTROL_PATTERN)
  imm(D,0)
  keep(C,D)
  keep(J,D)
  ld(C,S,GEN_LOOP)
  keep(C,D)
  mov C,SP
  st(C,S,GEN_LOOP)
.endm
.macro gen_bind_end
  take(C,D)
  st(C,S,GEN_LOOP)
  ld(C,SP,0)
  plus(SP,CONTROL_SIZE-16)
.endm
// [a, b] = [c, d] without a use of its value. The arrays stay virtual unless
// a script changed their iterator. Both paths contain the targets, so only
// accept names and properties with a simple base and key.
// A = the assignment, B = 0.
Lgen_swap:
  ld(C,A,AST_B)
  ld(D,A,AST_C)
  ld32(e,C,AST_KIND)
  ld32(f,D,AST_KIND)
  cmp E,AST_ARRAY
  ne Lgen_effect_assign
  cmp F,AST_ARRAY
  ne Lgen_effect_assign
  ld(E,D,AST_B)
  minus(E,1)
  cmp E,15
  hi Lgen_effect_assign
  ld(C,C,AST_A)
  ld(D,D,AST_A)
1:
  jz(C,5f)
  jz(D,Lgen_effect_assign)
  ld32(e,D,AST_KIND)
  cmp E,AST_HOLE
  eq Lgen_effect_assign
  cmp E,AST_SPREAD
  eq Lgen_effect_assign
  ld(D,D,AST_NEXT)
  ld32(e,C,AST_KIND)
  cmp E,AST_IDENT
  eq 4f
  cmp E,AST_MEMBER
  eq 3f
  cmp E,AST_INDEX
  ne Lgen_effect_assign
  ld(F,C,AST_B)
  ld32(e,F,AST_KIND)
  cmp E,AST_BINARY
  ne 2f
  ld(G,F,AST_C)
  ld32(e,G,AST_KIND)
  cmp E,AST_NUMBER
  ne Lgen_effect_assign
  ld(F,F,AST_B)
  ld32(e,F,AST_KIND)
2:
  cmp E,AST_IDENT
  eq 3f
  cmp E,AST_NUMBER
  ne Lgen_effect_assign
3:
  ld(F,C,AST_A)
  ld32(e,F,AST_KIND)
  cmp E,AST_IDENT
  eq 4f
  cmp E,AST_THIS
  ne Lgen_effect_assign
4:
  ld(C,C,AST_NEXT)
  jump 1b
5:
  jnz(D,Lgen_effect_assign)
  entry
  mov R,A
  ld(A,S,GEN_TEMP)
  keep(A,R)
  ld(R,R,AST_C)
  ld(R,R,AST_A)
6:
  mov A,R
  invoke(Lgen_expr)
  invoke(Lgen_temp)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  ld(R,R,AST_NEXT)
  jnz(R,6b)
  imm(A,OP_JmpArrays)
  invoke(Lgen_jump)
  keep(A,A)
  ld(B,SP,16)
  imm(A,OP_Array)
  invoke(Lgen_op_reg)
  ld(R,SP,24)
  ld(A,R,AST_C)
  ld(A,A,AST_B)
  st16(a,J,0)
  plus(J,2)
  ld(A,R,AST_B)
  invoke(Lgen_pattern)
  imm(A,OP_Jmp)
  invoke(Lgen_jump)
  take(B,C)
  keep(A,A)
  mov A,B
  invoke(Lgen_label)
  ld(R,R,AST_B)
  ld(R,R,AST_A)
  ld(B,SP,16)
  keep(B,B)
7:
  mov A,R
  invoke(Lgen_bind_capture)
  keep(A,A)
  ld(B,SP,16)
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
  take(B,C)
  mov A,R
  invoke(Lgen_bind)
  ld(B,SP,0)
  plus(B,1)
  st(B,SP,0)
  ld(R,R,AST_NEXT)
  jnz(R,7b)
  take(A,B)
  take(A,B)
  invoke(Lgen_label)
  take(A,B)
  st(A,S,GEN_TEMP)
  leave

Lgen_pattern:
  entry
  check_stack 0,Lcompile_limit
  mov R,A
  ld(A,S,GEN_TEMP)
  keep(A,A)
  invoke(Lgen_temp)
  invoke(Lgen_temp)
  keep(A,A)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  ld32(b,R,AST_KIND)
  cmp B,AST_ARRAY
  eq Lgen_pattern_array
  ld(B,R,AST_A)
  jnz(B,10f)
  mov B,R
10:
  gen_at B
  gen_op OP_RequireObject
  ld(B,R,AST_B)
  shrq(B,63)
#ifdef __aarch64__
  cbz B,11f
  // The names are known unless a key is computed or can be an index.
  ldr A,[R,AST_A]
  bl Lgen_count_names
  ldr C,[S,GEN_NCONSTS]
  mov B,SHORT_CONSTS
  cmp C,B
  cset B,HS
  hs 11f
  mov B,1
  cbz D,11f
  ldr C,[D,AST_C]
  cmp C,OwnSpread
  cset B,NE
  ne 11f
  // Let the rest element find its site.
  ldr A,[R,AST_A]
  str A,[D,AST_A]
  str E,[D,AST_D]
11:
#endif
  keep(B,J)
  jz(B,1f)
  gen_op OP_Object
  ld(B,SP,16)
  minus(B,1)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  invoke(Lgen_temp)
  st(A,SP,8)
1:
  ld(R,R,AST_A)
2:
  jz(R,Lgen_pattern_done)
  ld(B,R,AST_C)
  cmp B,OwnSpread
  ne 21f
  ld(A,R,AST_B)
  invoke(Lgen_bind_capture)
  keep(A,A)
#ifdef __aarch64__
  ldr B,[SP,16]
  cbnz B,20f
  ldr B,[SP,32]
  mov A,OP_Ldar
  bl Lgen_op_reg
  ldr A,[R,AST_A]
  ldr E,[R,AST_D]
  mov C,COPY_REST
  bl Lgen_copy_fields
  jump 4f
20:
#endif
  gen_at R
  ld(B,SP,32)
  imm(A,OP_CopyRest)
  invoke(Lgen_op_reg)
  jump 4f
21:
  ld(A,R,AST_A)
  ld32(b,R,AST_KIND)
  cmp B,AST_COMPUTED
  ne 22f
  invoke(Lgen_expr)
  ld(B,SP,16)
  imm(A,OP_KeyPrimitive)
  invoke(Lgen_op_reg)
  jump 23f
22:
  mov H,J
  invoke(Lgen_load_const)
23:
  ld(B,SP,0)
  jz(B,3f)
  // Exclude this key from the remaining properties.
  ld(B,SP,8)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  gen_op OP_LdaUndefined
  ld(B,SP,16)
  minus(B,1)
  imm(A,OP_DefineKeyed)
  invoke(Lgen_op_reg)
  ld(B,SP,8)
  imm(A,-1)
  minus(A,B)
  st16(a,J,0)
  imm(A,OwnData)
  st16(a,J,2)
  plus(J,4)
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
3:
  keep(J,H)
  ld(A,R,AST_B)
  invoke(Lgen_bind_capture)
  take(E,F)
  keep(A,A)
  ld32(b,R,AST_KIND)
  cmp B,AST_COMPUTED
  eq 32f
  // A name that cannot be an index gets a named load with a cache.
  ld(A,R,AST_A)
  imm(D,StrTag)
  xorq(D,A)
  mov B,D
  shrq(B,47)
  jnz(B,32f)
  byte(b,D,0)
  cmp B,45
  eq 32f
  minus(B,48)
  cmp B,10
  lo 32f
  // Drop the key load unless the rest or the target needs it.
  cmp E,J
  ne 31f
  ld(B,SP,16)
  jnz(B,31f)
  mov J,F
  // A first load that follows directly also rejects null and undefined.
  ld(B,SP,24)
  cmp B,J
  ne 31f
  minus(J,2)
31:
  gen_at R
  ld(B,SP,32)
  imm(A,OP_GetNamed)
  invoke(Lgen_op_reg)
  ld(A,R,AST_A)
  invoke(Lgen_name)
  jump 4f
32:
  gen_at R
  ld(B,SP,32)
  imm(A,OP_GetKeyed)
  invoke(Lgen_op_reg)
4:
  take(B,C)
  ld(A,R,AST_B)
  invoke(Lgen_bind)
  ld(R,R,AST_NEXT)
  jump 2b
Lgen_pattern_array:
  invoke(Lgen_temp)
  invoke(Lgen_temp)
  invoke(Lgen_temp)
  invoke(Lgen_temp)
  keep(A,A)
  mov B,A
  gen_at R
  imm(A,OP_IterOpen)
  invoke(Lgen_op_reg)
  ld(R,R,AST_A)
6:
  jz(R,7f)
  ld(B,SP,0)
  ld32(a,R,AST_KIND)
  cmp A,AST_HOLE
  ne 61f
  imm(A,OP_BindSkip)
  invoke(Lgen_op_reg)
  jump 69f
61:
  gen_bind_begin
  cmp A,AST_SPREAD
  mov A,R
  ne 611f
  ld(A,R,AST_A)
611:
  invoke(Lgen_bind_capture)
  gen_bind_end
  keep(A,A)
  cmp C,J
  eq 612f
  mov A,C
  ld(B,SP,16)
  ld(C,SP,32)
  invoke(Lgen_bind_close)
612:
  ld(B,SP,16)
  ld32(a,R,AST_KIND)
  cmp A,AST_SPREAD
  ne 62f
  imm(A,OP_BindRest)
  invoke(Lgen_op_reg)
  take(B,C)
  ld(A,R,AST_A)
  invoke(Lgen_bind)
  jump 7f
62:
  imm(A,OP_BindNext)
  invoke(Lgen_op_reg)
  // A failed binding closes the iterator. A failed step does not.
  take(B,C)
  gen_bind_begin
  mov A,R
  invoke(Lgen_bind)
  gen_bind_end
  mov A,C
  ld(B,SP,0)
  ld(C,SP,16)
  invoke(Lgen_bind_close)
69:
  ld(R,R,AST_NEXT)
  jump 6b
7:
  imm(A,OP_LdaSmi)
  imm(B,0)
  invoke(Lgen_op_u16)
  ld(B,SP,0)
  imm(A,OP_IterClose)
  invoke(Lgen_op_reg)
Lgen_pattern_done:
  plus(SP,16)
  take(B,C)
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
  take(A,B)
  st(A,S,GEN_TEMP)
  leave

// Close iterator B on a throw since A or a return through jump chain D.
// The register before C is free.
Lgen_bind_close:
  entry
  mov R,D
  minus(C,1)
  keep(B,C)
  imm(B,6)
  invoke(Lgen_range)
  imm(A,OP_Jmp)
  invoke(Lgen_jump)
  keep(A,A)
  ld(B,SP,24)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  imm(A,OP_LdaSmi)
  imm(B,CONTROL_TOKEN_THROW)
  invoke(Lgen_op_u16)
  imm(A,OP_IterClose)
  ld(B,SP,16)
  invoke(Lgen_op_reg)
  ld(B,SP,24)
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
  imm(A,OP_Unary)
  imm(B,Throw)
  invoke(Lgen_op_u16)
  jz(R,1f)
  mov A,R
  invoke(Lgen_chain)
  ld(B,SP,24)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  imm(A,OP_LdaSmi)
  imm(B,CONTROL_TOKEN_NORMAL)
  invoke(Lgen_op_u16)
  ld(B,SP,16)
  imm(A,OP_IterClose)
  invoke(Lgen_op_reg)
  ld(B,SP,24)
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
  imm(A,CONTROL_RETURN)
  imm(B,0)
  invoke(Lgen_goto)
1:
  take(A,B)
  invoke(Lgen_label)
  plus(SP,16)
  leave

// Resolve the reference after key coercion but before GetV or IteratorStep.
Lgen_bind_capture:
  ld32(b,A,AST_KIND)
  cmp B,AST_ASSIGN
  ne 1f
  ld(A,A,AST_B)
  ld32(b,A,AST_KIND)
1:
  cmp B,AST_IDENT
  eq Lgen_capture
  cmp B,AST_SUPER_GET
  eq 2f
  cmp B,AST_MEMBER
  eq 2f
  cmp B,AST_INDEX
  eq 2f
  imm(A,0)
  ret
2:
  entry
  mov R,A
  // Keep the source key across evaluation of the target's base and key.
  invoke(Lgen_temp)
  keep(A,A)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  ld32(b,R,AST_KIND)
  cmp B,AST_SUPER_GET
  ne 21f
  mov A,R
  imm(B,0)
  invoke(Lgen_super_ref)
  st(A,SP,8)
  jump 3f
21:
  ld(A,R,AST_A)
  invoke(Lgen_expr)
  invoke(Lgen_temp)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  ld32(b,R,AST_KIND)
  cmp B,AST_INDEX
  ne 3f
  ld(A,R,AST_B)
  invoke(Lgen_expr)
  invoke(Lgen_temp)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
3:
  take(B,C)
  keep(C,C)
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
  take(A,C)
  ld32(b,R,AST_KIND)
  cmp B,AST_SUPER_GET
  eq 4f
  plus(A,1)
4:
  leave

// A default runs only for undefined, including an exhausted iterator.
Lgen_bind:
  ld32(c,A,AST_KIND)
  cmp C,AST_ASSIGN
  ne 2f
  entry
  mov R,A
  keep(B,B)
  invoke(Lgen_temp)
  keep(A,A)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  gen_op OP_LdaUndefined
  imm(A,OP_TestSeq)
  invoke(Lgen_op_reg)
  imm(A,OP_JmpIfTrue)
  invoke(Lgen_jump)
  ld(B,SP,0)
  st(A,SP,8)
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
  imm(A,OP_Jmp)
  invoke(Lgen_jump)
  ld(B,SP,8)
  st(A,SP,8)
  mov A,B
  invoke(Lgen_label)
  ld(A,R,AST_C)
  ld32(b,A,AST_KIND)
  cmp B,AST_CLASS
  eq 11f
  cmp B,AST_FUNCTION
  ne 1f
11:
  ld(B,A,AST_A)
  ld(C,B,FUNC_NAME)
  jnz(C,1f)
  ld(C,R,AST_B)
  ld32(d,C,AST_KIND)
  cmp D,AST_IDENT
  ne 1f
  ld(C,C,AST_A)
  st(C,B,FUNC_NAME)
1:
  invoke(Lgen_expr)
  take(B,A)
  st(B,S,GEN_TEMP)
  invoke(Lgen_label)
  ld(A,R,AST_B)
  take(B,C)
  invoke(2f)
  leave
2:
  jz(B,Lgen_assign_acc)
  ld32(c,A,AST_KIND)
  cmp C,AST_IDENT
  eq Lgen_store_binding
  cmp C,AST_SUPER_GET
  ne 21f
  imm(C,-1)
  jump Lgen_set_keyed
21:
  cmp C,AST_MEMBER
  ne 3f
  entry
  mov R,A
  gen_at R
  imm(A,OP_SetNamed)
  invoke(Lgen_op_reg)
  invoke(Lgen_key)
  leave
3:
  mov C,B
  plus(C,1)
  jump Lgen_set_keyed

// Store the acc in target A: a variable or a property.
Lgen_assign_acc:
  ld32(b,A,AST_KIND)
  cmp B,AST_CALL
  ne 1f
  entry
  jump Lgen_invalid_call
1:
  cmp B,AST_IDENT
  eq Lgen_store_ident
  cmp B,AST_ARRAY
  eq Lgen_pattern
  cmp B,AST_OBJECT
  eq Lgen_pattern
  entry
  keep(R,R)
  mov R,A
  ld(A,S,GEN_TEMP)
  keep(A,A)
  invoke(Lgen_temp)
  keep(A,A)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  ld32(b,R,AST_KIND)
  cmp B,AST_SUPER_GET
  ne 11f
  mov A,R
  imm(B,0)
  invoke(Lgen_super_ref)
  keep(A,C)
  ld(B,SP,16)
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
  take(B,C)
  mov A,R
  invoke(Lgen_set_keyed)
  jump 2f
11:
  cmp B,AST_MEMBER
  ne 1f
  ld(A,R,AST_A)
  imm(B,0)
  invoke(Lgen_to_reg)
  keep(A,A)
  ld(B,SP,16)
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
  gen_at R
  take(B,C)
  imm(A,OP_SetNamed)
  invoke(Lgen_op_reg)
  invoke(Lgen_key)
  jump 2f
1:
  ld(A,R,AST_A)
  ld(B,R,AST_B)
  invoke(Lgen_to_reg)
  keep(A,A)
  ld(A,R,AST_B)
  imm(B,0)
  invoke(Lgen_to_reg)
  keep(A,A)
  ld(B,SP,32)
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
  take(C,D)
  take(B,D)
  mov A,R
  invoke(Lgen_set_keyed)
2:
  take(A,B)
  take(A,B)
  st(A,S,GEN_TEMP)
  take(R,A)
  leave

Lgen_loop_bindings:
  ld(A,R,AST_FOR_SCOPE)
  jz(A,1f)
  jnz(B,2f)
  ld(C,R,AST_A)
  jz(C,2f)
  ld32(c,C,AST_KIND)
  minus(C,AST_ARRAY)
  cmp C,AST_OBJECT-AST_ARRAY
  hi 2f
  // Pattern defaults can read a binding before its turn. Keep the
  // iterator value while resetting both local and captured bindings.
  entry
  ld(A,A,SCOPE_HOISTED)
  keep(A,A)
  invoke(Lgen_temp)
  st(A,SP,8)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  ld(A,SP,0)
  invoke(Lgen_statements)
  take(C,B)
  st(B,S,GEN_TEMP)
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
  leave
2:
  ld(A,A,SCOPE_VARS)
  jump Lgen_iteration
1:
  ret

Lgen_for:
  invoke(Lgen_reset_completion)
  ld(A,R,AST_A)
  jz(A,1f)
  invoke(Lgen_statement_no_completion)
1:
  imm(B,1)
  invoke(Lgen_loop_bindings)
  gen_loop_enter
  keep(J,J)
  ld(A,R,AST_B)
  jz(A,2f)
  invoke(Lgen_unless)
  st(A,SP,8)
  jump 3f
2:
  imm(A,0)
  st(A,SP,8)
3:
  ld(A,R,AST_D)
  invoke(Lgen_statement)
  ld(A,SP,16+CONTROL_CONTINUES)
  invoke(Lgen_chain)
  imm(B,1)
  invoke(Lgen_loop_bindings)
  ld(A,R,AST_C)
  jz(A,4f)
  invoke(Lgen_effect)
4:
  take(B,C)
  keep(C,C)
  imm(A,OP_JmpLoop)
  invoke(Lgen_jump_back)
  take(A,B)
  jz(A,5f)
  invoke(Lgen_label)
5:
  gen_loop_end
  leave

Lgen_while:
  invoke(Lgen_reset_completion)
  gen_loop_enter
  keep(J,J)
  ld(A,R,AST_A)
  invoke(Lgen_unless)
  st(A,SP,8)
  ld(A,R,AST_B)
  invoke(Lgen_statement)
  ld(A,SP,16+CONTROL_CONTINUES)
  invoke(Lgen_chain)
  take(B,C)
  keep(C,C)
  imm(A,OP_JmpLoop)
  invoke(Lgen_jump_back)
  take(A,B)
  invoke(Lgen_label)
  gen_loop_end
  leave

Lgen_do:
  invoke(Lgen_reset_completion)
  gen_loop_enter
  keep(J,J)
  ld(A,R,AST_A)
  invoke(Lgen_statement)
  ld(A,SP,16+CONTROL_CONTINUES)
  invoke(Lgen_chain)
  ld(A,R,AST_B)
  // A literal false test has no back edge. Continues already land here.
  ld32(b,A,AST_KIND)
  cmp B,AST_FALSE
  eq 1f
  cmp B,AST_NUMBER
  ne 2f
  ld(B,A,AST_A)
  jnz(B,2f)
1:
  take(B,C)
  jump 3f
2:
  invoke(Lgen_expr)
  imm(A,OP_JmpIfFalse)
  invoke(Lgen_jump)
  take(B,C)
  keep(A,A)
  imm(A,OP_JmpLoop)
  invoke(Lgen_jump_back)
  take(A,B)
  invoke(Lgen_label)
3:
  gen_loop_end
  leave

// The init of a for statement does not set the completion value.
Lgen_statement_no_completion:
  entry
  ld(B,S,GEN_COMPLETION)
  keep(B,B)
  imm(B,-1)
  st(B,S,GEN_COMPLETION)
  invoke(Lgen_statement)
  take(B,C)
  st(B,S,GEN_COMPLETION)
  leave

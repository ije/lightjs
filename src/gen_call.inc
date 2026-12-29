// Load callee A and store its receiver in register B. Parenthesized
// optional chains preserve a reference through their end.
Lgen_callee:
  entry
  mov R,A
  ld32(c,A,AST_KIND)
  cmp C,AST_CHAIN
  ne 11f
  // A short circuit skips the member load and its receiver store.
  gen_op OP_LdaUndefined
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  jump 1f
11:
  cmp C,AST_OPTIONAL
  ne 2f
1:
  check_stack 0,Lcompile_limit
  ld(A,R,AST_A)
  invoke(Lgen_callee)
  invoke(Lgen_optional)
  leave
2:
  cmp C,AST_SUPER_GET
  ne 22f
  keep(B,B)
  imm(A,OP_Ldar)
  imm(B,1)
  invoke(Lgen_op_u16)
  take(B,C)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  mov A,R
  invoke(Lgen_expr)
  leave
22:
  cmp C,AST_MEMBER
  eq 3f
  cmp C,AST_INDEX
  eq 3f
  gen_op OP_LdaUndefined
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  mov A,R
  cmp C,AST_IDENT
  ne 21f
  ld16(c,R,AST_D+6)
  jz(C,20f)
  plus(B,6)
  jump Lgen_ident
20:
  imm(B,0)
  jump Lgen_ident
21:
  invoke(Lgen_expr)
  leave
3:
  keep(B,B)
  ld(A,R,AST_A)
  invoke(Lgen_expr)
  take(B,C)
  mov A,R
  invoke(Lgen_callee_member)
  leave

// Load callee A from the object in the accumulator, which goes to register B.
// In: A = AST_MEMBER or AST_INDEX, B = register of the receiver
// Out: J advanced; the code leaves the callee in the accumulator
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, S, R
Lgen_callee_member:
  entry
  mov R,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  ld32(c,R,AST_KIND)
  cmp C,AST_INDEX
  eq 4f
  gen_at R
  imm(A,OP_GetNamed)
  invoke(Lgen_op_reg)
  invoke(Lgen_key)
  leave
4:
  keep(B,B)
  ld(A,R,AST_B)
  invoke(Lgen_expr)
  take(B,C)
  invoke(Lgen_get_keyed)
  leave

// What Lgen_call evaluates before it reserves the frame.
#define CALLEE_READY  1  // the callee
#define CALLEE_OBJECT 2  // the object that the callee is a member of

// A call lays out the callee's frame header and the arguments in
// consecutive registers.
Lgen_call:
  ld(A,R,AST_D)
  jz(A,1f)
  // The code of a direct eval can make closures.
  invoke(Lgen_reach_cells)
1:
  // For f()() and f()?.(), the inner call can use the same frame.
  ld(A,R,AST_A)
  ld32(b,A,AST_KIND)
  cmp B,AST_OPTIONAL
  ne 1f
  ld(B,A,AST_A)
  ld32(b,B,AST_KIND)
1:
  cmp B,AST_CALL
  eq 13f
  // For f().g() too, or a long chain runs out of registers.
  cmp B,AST_MEMBER
  eq 12f
  cmp B,AST_INDEX
  ne 2f
12:
  ld32(b,A,AST_KIND)
  cmp B,AST_OPTIONAL
  eq 2f
  ld(A,A,AST_A)
  ld32(b,A,AST_KIND)
  cmp B,AST_CALL
  ne 2f
  invoke(Lgen_expr)
  imm(B,CALLEE_OBJECT)
  jump 3f
13:
  invoke(Lgen_expr)
  imm(B,CALLEE_READY)
  jump 3f
2:
  imm(B,0)
3:
  mov D,B
  invoke(Lgen_frame)
  keep(B,B)
  mov B,D
  keep(A,B)
  jz(B,4f)
  cmp B,CALLEE_OBJECT
  eq 42f
  ld(B,SP,0)
  plus(B,6)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  gen_op OP_LdaUndefined
  ld(B,SP,0)
  plus(B,7)
  jump 41f
42:
  ld(A,R,AST_A)
  ld(B,SP,0)
  plus(B,7)
  invoke(Lgen_callee_member)
  ld(B,SP,0)
  plus(B,6)
  jump 41f
4:
  ld(A,R,AST_A)
  ld(B,SP,0)
  plus(B,7)
  invoke(Lgen_callee)
  ld(B,SP,0)
  plus(B,6)
41:
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  ld(A,R,AST_C)
  cmp A,0
  negv Lgen_spread
  ld(B,S,GEN_TEMP)
  plus(B,A)
  cmp B,MAX_REGISTERS
  hs Lgen_many_args
  invoke(Lgen_arguments)
  ld(A,R,AST_D)
  jz(A,6f)
Lgen_call_eval:
  // A direct eval: the record of what the code sees follows.
  invoke(Lgen_snapshot)
  ld(B,S,EVAL_SITE)
  jnz(B,52f)
  ld(B,R,AST_B)
  jz(B,52f)
  ld32(c,B,AST_KIND)
  cmp C,AST_STRING
  ne 52f
  ld(B,B,AST_A)
  untag B
  st(B,A,-8)
  ld(B,S,EVAL_PENDING)
  st(B,A,-16)
  ld32(c,R,AST_POS)
  st(C,A,-24)
  st(A,S,EVAL_PENDING)
52:
  mov B,A
  gen_at R
  mov A,B
  invoke(Lgen_operand)
  keep(B,B)
  ld(B,SP,16)
  plus(B,8)
  imm(A,OP_CallEval)
  ld32(c,R,AST_KIND)
  cmp C,AST_TAIL
  ne 51f
  imm(A,OP_TailEval)
51:
  invoke(Lgen_op_reg)
  ld(A,R,AST_C)
  st16(a,J,0)
  take(B,C)
  st16(b,J,2)
  plus(J,4)
  jump 7f
6:
  gen_at R
  ld(B,SP,0)
  plus(B,8)
  imm(A,OP_Call)
  invoke(Lgen_op_reg)
  ld(A,R,AST_C)
  st16(a,J,0)
  plus(J,2)
7:
  // The function that the call reaches, for the machine code.
  imm(A,0)
  st(A,J,0)
  plus(J,8)
  take(A,B)
  take(A,B)
  st(A,S,GEN_TEMP)
  leave

// Reserve the header of a call frame. Its base is odd to align the stack.
// In: GEN_TEMP = next free register
// Out: A = first register of the frame, B = old GEN_TEMP
// Clobbers: C
// Preserves: D, E, F, G, H, T, P, K, J, S, R
Lgen_frame:
  entry
  ld(A,S,GEN_TEMP)
  keep(A,A)
#ifdef __aarch64__
  plus(A,1) // FRAME_BCP above the regular header
#endif
  bits(A,1)
  keep(A,A)
  plus(A,FRAME_HEADER-1)
  st(A,S,GEN_TEMP)
  invoke(Lgen_temp)
  take(A,B)
  take(B,C)
  leave

// Evaluate the arguments of node R into fresh registers.
Lgen_arguments:
  ld(A,R,AST_B)
// In: A = first argument or 0
Lgen_argument_list:
  entry
  keep(R,R)
  mov R,A
1:
  jz(R,2f)
  mov A,R
  invoke(Lgen_expr)
  invoke(Lgen_temp)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  ld(R,R,AST_NEXT)
  jump 1b
2:
  take(R,A)
  leave

// Build the argument array of super. Without spread it gets its exact size.
// In: A = first argument or 0
Lgen_super_arguments:
  mov C,A
  imm(B,0)
1:
  jz(C,2f)
  ld32(d,C,AST_KIND)
  cmp D,AST_SPREAD
  eq Lgen_spread_array
  plus(B,1)
  ld(C,C,AST_NEXT)
  jump 1b
2:
  cmp B,SUPER_REGISTERS
  hi Lgen_spread_array
  jump Lgen_exact_array

// Build a literal or argument list, consuming each iterable before
// evaluating the next element.
Lgen_spread_array:
  entry
  mov R,A
  invoke(Lgen_temp)
  keep(A,A)
  mov B,A
  jz(R,1f)
  ld32(c,R,AST_KIND)
  cmp C,AST_SPREAD
  ne 1f
  // The first SpreadAppend makes the array.
  gen_op OP_LdaUndefined
  ld(B,SP,8)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  ld(A,R,AST_A)
  invoke(Lgen_expr)
  ld(B,R,AST_A)
  gen_at B
  ld(B,SP,8)
  imm(A,OP_SpreadAppend)
  invoke(Lgen_op_reg)
  ld(B,SP,8)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  jump 4f
1:
  imm(A,OP_Array)
  invoke(Lgen_op_reg)
  imm(A,0)
  st16(a,J,0)
  plus(J,2)
  ld(B,SP,8)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  jz(R,5f)
2:
  ld32(b,R,AST_KIND)
  cmp B,AST_SPREAD
  ne 3f
  ld(A,R,AST_A)
  invoke(Lgen_expr)
  ld(B,R,AST_A)
  gen_at B
  ld(B,SP,8)
  imm(A,OP_SpreadAppend)
  invoke(Lgen_op_reg)
  jump 4f
3:
  cmp B,AST_HOLE
  ne 31f
  tagged A,ArrayHole
  invoke(Lgen_load_const)
  jump 32f
31:
  mov A,R
  invoke(Lgen_expr)
32:
  ld(B,SP,8)
  imm(A,91)
  invoke(Lgen_emit_binary)
4:
  ld(R,R,AST_NEXT)
  jnz(R,2b)
5:
  take(A,B)
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
  leave

// A long argument list need not reserve a register per argument.
Lgen_many_args:
  imm(A,-1)
  st(A,R,AST_C)
Lgen_spread:
  ld(A,R,AST_B)
  invoke(Lgen_spread_array)
  gen_at R
  ld(B,SP,0)
  plus(B,6)
  ld32(c,R,AST_KIND)
  imm(A,OP_SpreadNew)
  cmp C,AST_NEW
  eq 5f
  ld(A,R,AST_D)
  jnz(A,Lgen_call_eval)
  imm(A,OP_SpreadCall)
  cmp C,AST_TAIL
  ne 41f
  imm(A,OP_SpreadTail)
41:
  invoke(Lgen_op_reg)
  ld(B,SP,0)
  plus(B,7)
  imm(A,-1)
  minus(A,B)
  st16(a,J,0)
  plus(J,2)
  jump 6f
5:
  invoke(Lgen_op_reg)
6:
  take(A,B)
  take(A,B)
  st(A,S,GEN_TEMP)
  leave

Lgen_new:
  // The frame of the constructor, as for a call.
  invoke(Lgen_frame)
  keep(B,B)
  keep(A,A)
  ld(A,R,AST_A)
  invoke(Lgen_expr)
  ld(B,SP,0)
  plus(B,6)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  ld(A,R,AST_C)
  cmp A,0
  negv Lgen_spread
  ld(B,S,GEN_TEMP)
  plus(B,A)
  cmp B,MAX_REGISTERS
  hs Lgen_many_args
  invoke(Lgen_arguments)
  gen_at R
  ld(B,SP,0)
  plus(B,8)
  imm(A,OP_New)
  invoke(Lgen_op_reg)
  ld(A,R,AST_C)
  st16(a,J,0)
  imm(A,0)
  st(A,J,2)
#ifdef __aarch64__
  st(A,J,10)
  st(A,J,18)
  st(A,J,26)
#endif
  plus(J,IC_NEW-2)
  ld(B,SP,0)
  plus(B,8)
  imm(A,OP_NewResult)
  invoke(Lgen_op_reg)
  take(A,B)
  take(A,B)
  st(A,S,GEN_TEMP)
  leave

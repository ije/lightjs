// Return a new temporary register in A. Clobbers B and C.
Lgen_temp:
  ld(A,S,GEN_TEMP)
  mov B,A
  plus(B,1)
  cmp B,MAX_REGISTERS
  hs Lcompile_limit
  st(B,S,GEN_TEMP)
  ld(C,S,GEN_MAX_REG)
  cmp B,C
  ls 1f
  st(B,S,GEN_MAX_REG)
1:
  ret

.macro gen_varint
1:
  cmp A,128
  lo 2f
  mov B,A
  bits(B,128)
  put(b,E,0)
  plus(E,1)
  shrq(A,7)
  jump 1b
2:
  put(a,E,0)
  plus(E,1)
.endm

// In: A = source position (AST_POS), J = start of the instruction
// Clobbers: A
// Preserves: B, C, D, E, F, G, H, T, P, K, J, S, R
Lgen_place:
  keep(B,C)
  keep(D,E)
  ld(D,S,ARENA)
  imm(E,GEN_PLACES)
  plus(D,E)
  // The high bits mark parentheses and appends. Some nodes have no position.
  imm(B,0x1fffffff)
  mask(A,B)
  cmp A,B
  eq 9f
  ld(C,D,PLACES_POS)
  cmp A,C
  eq 9f
  ld(E,D,PLACES_END)
  mov B,E
  minus(B,D)
  imm(C,PLACES_LIMIT)
  cmp B,C
  hs Lcompile_limit
  mov C,A
  mov A,J
  ld(B,S,GEN_CODE_BASE)
  minus(A,B)
  shrq(A,1)
  ld(B,D,PLACES_PC)
  st(A,D,PLACES_PC)
  minus(A,B)
  gen_varint
  mov A,C
  ld(B,D,PLACES_POS)
  st(A,D,PLACES_POS)
  minus(A,B)
  mov B,A
  sarq(B,63)
  shlq(A,1)
  xorq(A,B)
  gen_varint
  st(E,D,PLACES_END)
9:
  take(D,E)
  take(B,C)
  ret

// Move register B to C.
Lgen_move:
  gen_op OP_Mov
  imm(A,-1)
  minus(A,B)
  st16(a,J,0)
  imm(A,-1)
  minus(A,C)
  st16(a,J,2)
  plus(J,4)
  ret

// A = opcode, B = register.
Lgen_op_reg:
  st16(a,J,0)
  imm(A,-1)
  minus(A,B)
  st16(a,J,2)
  plus(J,4)
  ret
// A = opcode, B = offset of a global slot.
Lgen_op_global:
  shrq(B,3)
  st16(a,J,0)
  st32(b,J,2)
  plus(J,6)
  ret
// B = number of slots.
Lgen_push_context:
  entry
  mov E,B
  imm(A,65535)
  invoke(Lgen_prefix)
  imm(A,OP_PushContext)
  invoke(Lgen_op_u16)
  leave
// A = opcode, B = operand.
Lgen_op_u16:
  st16(a,J,0)
  st16(b,J,2)
  plus(J,4)
  ret

// The descriptor is unique to this instruction. Keep it in the stream.
// In: A = function (FUNC_*)
// Out: J advanced
// Clobbers: A, B, C, D, E, G
// Preserves: F, H, T, P, K, S, R
Lgen_closure:
  imm(B,OP_Closure)
// The same with B = opcode.
Lgen_closure_op:
  entry
  keep(A,B)
  // Does it use the context of this function?
  ld(C,A,FUNC_OUTER)
  mask(C,-1-OUTER_ALL)
  ld(D,S,PARSE_FN)
  cmp C,D
  ne 1f
  ld32(d,D,FUNC_NITER)
  jz(D,1f)
  ld(A,A,FUNC_SCOPE)
  invoke(Lgen_reach_cells)
1:
  take(A,B)
  ld(A,A,FUNC_DESC)
  st16(b,J,0)
  st(A,J,2)
  plus(J,10)
  leave

// In: A = tagged value
// Out: B = constant index, above 65535 only from Lgen_const_any
// Clobbers: C, D, E, F
// Preserves: A, G, H, T, P, K, J, S, R
Lgen_const_any:
  imm(F,SHORT_CONSTS)
  jump 1f
Lgen_const:
  imm(F,65535)
1:
  ld(C,S,GEN_CONSTS)
  ld(D,S,GEN_NCONSTS)
  // Recheck the index and value so each function can reuse the cache.
#ifdef __aarch64__
  eor E,A,A,lsr 32
  eor E,E,E,lsr 17
  eor E,E,E,lsr 10
  and E,E,1023
  add E,C,E,lsl 1
  sub E,E,2048
  ldrh wb,[E]
  cmp B,D
  hs 2f
  ldr x9,[C,B,lsl 3]
  cmp x9,A
#else
  mov E,A
  shr E,32
  xor E,A
  mov B,E
  shr B,17
  xor E,B
  mov B,E
  shr B,10
  xor E,B
  and E,1023
  lea E,[C+E*2-2048]
  ld16(b,E,0)
  cmp B,D
  hs 2f
  cmp A,[C+B*8]
#endif
  ne 2f
  ret
2:
  mov B,D
  cmp B,F
  hs 3f
  st16(b,E,0)
  shlq(D,3)
  plus(D,C)
  st(A,D,0)
  mov D,B
  plus(D,1)
  st(D,S,GEN_NCONSTS)
  ret
3:
  imm(C,65535)
  cmp F,C
  eq Lcompile_limit
  ld(B,S,GEN_NWIDE)
  cmp B,ARENA_WIDE/8
  hs Lcompile_limit
  mov D,B
  plus(D,1)
  st(D,S,GEN_NWIDE)
  shlq(D,3)
  ld(C,S,ARENA_END)
  plus(D,C)
  imm(C,ARENA_SCRATCH-8)
  plus(D,C)
  st(A,D,0)
  plus(B,WIDE_START)
  ret

// Move incoming values whose registers serve as temporaries to the context.
// In: R = function (FUNC_*)
// Out: J advanced
// Clobbers: A, B, C, D, E, F, G, H
// Preserves: T, P, K, S, R
Lgen_save_parameters:
  entry
  ld(H,R,FUNC_DEFAULTS)
1:
  jz(H,5f)
  ld(B,H,DEFAULT_REGISTER)
  cmp B,LOCAL_REGISTERS
  lo 4f
  mov E,B
  imm(A,32767)
  invoke(Lgen_prefix)
  imm(A,OP_Ldar)
  ld(C,H,16)
  jnz(C,2f)
  ld(C,R,FUNC_FLAGS)
  mask(C,FUNC_FLAG_REST)
  jz(C,2f)
  imm(A,OP_RestArgs)
2:
  invoke(Lgen_op_reg)
  ld(E,H,DEFAULT_SLOT)
  ld(C,R,FUNC_ARG_PREFIX)
  plus(E,C)
  imm(G,OP_StaContext)
  imm(B,0)
  invoke(Lgen_context_slot)
4:
  ld(H,H,16)
  jump 1b
5:
  leave

// Announce an operand that does not fit into the instruction emitted next.
// In: A = largest value that fits, E = operand
// Out: J advanced past a prefix
// Clobbers: A
// Preserves: B, C, D, E, F, G, H, T, P, K, S, R
Lgen_prefix:
  cmp E,A
  ls 1f
  gen_op OP_Wide
  st32(e,J,0)
  plus(J,4)
1:
  ret

// Get the operand of a constant for the instruction that is emitted next.
// An index above 16 bits goes into a prefix.
// In: A = tagged value
// Out: B = 16-bit operand, J advanced past a prefix
// Clobbers: A, C, D, E, F
// Preserves: G, H, T, P, K, S, R
Lgen_operand:
  entry
  invoke(Lgen_const_any)
  cmp B,WIDE_START
  lo 1f
  gen_op OP_Wide
  st32(b,J,0)
  plus(J,4)
  imm(B,WIDE_OPERAND)
1:
  leave

// Load constant A into the accumulator.
// In: A = tagged value
// Out: J advanced
// Clobbers: A, B, C, D, E, F
// Preserves: G, H, T, P, K, S, R
Lgen_load_const:
  entry
  invoke(Lgen_const_any)
  invoke(Lgen_load_index)
  leave
Lgen_load_index:
  imm(A,OP_LdaConst)
  cmp B,WIDE_START
  lo Lgen_op_u16
  imm(A,OP_LdaWide)
  st16(a,J,0)
  st32(b,J,2)
  plus(J,6)
  ret

// Named instructions have no wide form. Take back the opcode and the object
// register that were just emitted, and load the key into a register.
// In: B = constant index from WIDE_START
// Out: A = object operand, B = key operand; the accumulator is kept
// Clobbers: C, D, E, F
// Preserves: G, H, T, P, K, S, R
Lgen_wide_key:
  entry
  keep(R,R)
  minus(J,4)
  ld16(a,J,2)
  keep(A,B)
  ld(R,S,GEN_TEMP)
  invoke(Lgen_temp)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  ld(B,SP,8)
  invoke(Lgen_load_index)
  invoke(Lgen_temp)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  mov B,R
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
  st(R,S,GEN_TEMP)
  imm(B,-2)
  minus(B,R)
  take(A,C)
  take(R,C)
  leave

// In: A = jump opcode
// Out: A = address of its operand for Lgen_label, J advanced
// Clobbers: none
// Preserves: B, C, D, E, F, G, H, T, P, K, S, R
Lgen_jump:
  st16(a,J,0)
  mov A,J
  plus(A,2)
  plus(J,6)
#ifndef __aarch64__
  cmp word ptr [A-2],OP_JmpIfTrue
  jb 1f
  cmp word ptr [A-2],OP_JmpIfFalse
  ja 1f
  mov dword ptr [J],0
  plus(J,JMPIF_SIZE-4)
1:
#endif
  ret
// Point the jump whose operand is at A here.
// In: A = operand address from Lgen_jump
// Out: the jump lands at J
// Clobbers: B
// Preserves: A, C, D, E, F, G, H, T, P, K, J, S, R
Lgen_label:
  mov B,J
  minus(B,A)
  minus(B,4)
  shrq(B,1)
  st32(b,A,0)
  ret
// In: A = jump opcode, B = target
// Out: J advanced
// Clobbers: C, D
// Preserves: A, B, E, F, G, H, T, P, K, S, R
Lgen_jump_back:
  st16(a,J,0)
  plus(J,6)
  mov C,J
  minus(C,B)
  shrq(C,1)
  imm(D,0)
  minus(D,C)
  st32(d,J,-4)
  // The loop counter and the entry of the compiled loop.
  imm(C,JIT_LOOP_THRESHOLD)
  st32(c,J,0)
  imm(C,0)
  st32(c,J,4)
  st32(c,J,8)
#ifndef __aarch64__
  st32(c,J,12)
#endif
  plus(J,JMPLOOP_SIZE-4)
  ret
// A = head of a chain of jumps through their operands. Point all here.
Lgen_chain:
  entry
  mov R,A
1:
  jz(R,2f)
  ld(A,S,GEN_CODE_BASE)
  plus(A,R)
  ld32(r,A,0)
  invoke(Lgen_label)
  jump 1b
2:
  leave
// Add a jump to a chain.
// In: A = jump opcode, B = address of the chain's head
// Out: J advanced
// Clobbers: C, D
// Preserves: A, B, E, F, G, H, T, P, K, S, R
Lgen_chain_jump:
  entry
  mov R,A
  invoke(Lgen_jump)
  ld(C,B,0)
  st32(c,A,0)
  ld(D,S,GEN_CODE_BASE)
  minus(A,D)
  st(A,B,0)
  mov A,R
  leave

// Context hops from the current function to the owner of variable A, in B.
Lgen_depth:
  ld(D,A,VAR_FN)
// The same to the context of function D.
Lgen_depth_fn:
  ld(C,S,PARSE_FN)
  imm(B,0)
1:
  ld32(e,C,FUNC_NITER)
  jz(E,11f)
  plus(B,1)
11:
  cmp C,D
  eq 2f
  ld(E,C,FUNC_NCONTEXT)
  jz(E,3f)
  plus(B,1)
3:
  ld(C,C,FUNC_OUTER)
  mask(C,-1-OUTER_ALL)
  jump 1b
2:
  ret

// Load variable A into the accumulator.
// In: A = variable (VAR_*)
// Out: J advanced
// Clobbers: A, B, C, D, E, G
// Preserves: F, H, T, P, K, S, R
Lgen_load_var:
  ld32(b,A,VAR_WHERE)
  cmp B,WHERE_IMPORT
  ne 1f
  entry
  ld(B,A,VAR_SLOT)
  imm(A,OP_LdaGlobal)
  invoke(Lgen_op_global)
  gen_op OP_Indirect
  leave
1:
  cmp B,WHERE_CONTEXT
  hi 1f
  ld32(c,A,VAR_INIT)
  shrq(C,29)
  cmp C,3
  ne Lgen_load_slot
  ld32(c,A,VAR_KIND)
  cmp C,TOK_VAR
  eq 11f
  jnz(B,Lgen_load_slot)
11:
  entry
  invoke(Lgen_load_slot)
  imm(A,OP_Unary)
  imm(B,TOK_SEAL)
  invoke(Lgen_op_u16)
  leave
Lgen_load_slot:
  cmp B,WHERE_REGISTER
  ne 2f
  ld(B,A,VAR_SLOT)
  imm(A,OP_Ldar)
  jump Lgen_op_reg
1:
  cmp B,WHERE_GLOBAL
  ne 2f
  ld(B,A,VAR_SLOT)
  imm(A,OP_LdaGlobal)
  jump Lgen_op_global
2:
  imm(G,OP_LdaContext)
Lgen_context_op:
#ifndef __aarch64__
  call Lgen_saved_parameter
  jne 1f
  mov B,[A+VAR_SLOT]
  mov C,[A+VAR_FN]
  add B,[C+FUNC_NPARAMS]
  lea A,[G+OP_LdaArg-OP_LdaContext]
  jump Lgen_op_reg
#if OP_StaArg-OP_LdaArg != OP_StaContext-OP_LdaContext
#error "Context and parameter opcodes differ"
#endif

// Test for a mapped parameter of a function that starts with SaveArgs.
// In: A = variable
// Out: ZF = 1 if it is one
// Clobbers: C
// Preserves: all others
Lgen_saved_parameter:
  cmp dword ptr [A+VAR_WHERE],WHERE_CONTEXT
  jne 2f
  // Mapped parameters precede the ordinary slots. No other function reserves
  // no slots for them.
  cmp qword ptr [A+VAR_SLOT],0
  jge 3f
  mov C,[A+VAR_FN]
  cmp qword ptr [C+FUNC_ARG_PREFIX],0
2:
  ret
3:
  test SP,SP
  ret
1:
#endif
  entry
  invoke(Lgen_depth)
  ld(E,A,VAR_SLOT)
  ld32(c,A,VAR_WHERE)
  cmp C,WHERE_ITER
  ne 1f
  minus(B,1)
  plus(G,OP_LdaCell-OP_LdaContext)
  jump 2f
1:
  ld(C,D,FUNC_ARG_PREFIX)
  plus(E,C)
2:
  invoke(Lgen_context_slot)
  leave
// In: G = opcode, B = context hops, E = slot
// Out: J advanced
// Clobbers: A
// Preserves: B, C, D, E, F, G, H, T, P, K, S, R
Lgen_context_slot:
  entry
  imm(A,65535)
  invoke(Lgen_prefix)
  st16(g,J,0)
  st16(b,J,2)
  st16(e,J,4)
  plus(J,6)
  leave
// Store the accumulator in variable A.
// In: A = variable (VAR_*)
// Out: J advanced
// Clobbers: A, B, C, D, E, F, G
// Preserves: H, T, P, K, S, R
Lgen_store_var:
  ld32(b,A,VAR_WHERE)
  cmp B,WHERE_REGISTER
  ne 1f
  ld(B,A,VAR_SLOT)
  imm(A,OP_Star)
  jump Lgen_op_reg
1:
  cmp B,WHERE_GLOBAL
  ne 2f
  ld(B,A,VAR_SLOT)
  imm(A,OP_StaGlobal)
  jump Lgen_op_global
2:
  cmp B,WHERE_EVAL
  ne 3f
  imm(B,4)
  jump Lgen_eval_declare
3:
  imm(G,OP_StaContext)
  jump Lgen_context_op

#include "gen_eval_scope.inc"

// A = binary operator token. Returns its opcode in A, or 0.
Lgen_binop:
  mov B,A
  imm(A,OP_Add)
  cmp B,43
  eq 9f
  imm(A,OP_Sub)
  cmp B,45
  eq 9f
  imm(A,OP_Mul)
  cmp B,42
  eq 9f
  imm(A,OP_Div)
  cmp B,47
  eq 9f
  imm(A,OP_Mod)
  cmp B,37
  eq 9f
  imm(A,OP_BitOr)
  cmp B,124
  eq 9f
  imm(A,OP_BitAnd)
  cmp B,38
  eq 9f
  imm(A,OP_BitXor)
  cmp B,94
  eq 9f
  imm(A,OP_Shl)
  cmp B,TOK_SHL
  eq 9f
  imm(A,OP_Sar)
  cmp B,TOK_SAR
  eq 9f
  imm(A,OP_Shr)
  cmp B,TOK_SHR
  eq 9f
  imm(A,OP_TestLt)
  cmp B,60
  eq 9f
  imm(A,OP_TestGt)
  cmp B,62
  eq 9f
  imm(A,OP_TestLe)
  cmp B,TOK_LE
  eq 9f
  imm(A,OP_TestGe)
  cmp B,TOK_GE
  eq 9f
  imm(A,OP_TestEq)
  cmp B,TOK_EQ
  eq 9f
  imm(A,OP_TestNe)
  cmp B,TOK_NE
  eq 9f
  imm(A,OP_TestSeq)
  cmp B,TOK_SEQ
  eq 9f
  imm(A,OP_TestSne)
  cmp B,TOK_SNE
  eq 9f
  imm(A,0)
9:
  ret

// Emit operator A (a token) on register B and the accumulator.
// In: A = operator token, B = left register; right operand in the accumulator
// Out: J advanced
// Clobbers: A, C
// Preserves: B, D, E, F, G, H, T, P, K, S, R
Lgen_emit_binary:
  entry
  keep(A,B)
  invoke(Lgen_binop)
  take(C,B)
  jz(A,1f)
  invoke(Lgen_op_reg)
  leave
1:
  cmp C,InstanceOf
  ne 2f
  imm(A,OP_InstanceOf)
  invoke(Lgen_op_reg)
  imm(A,0)
  st(A,J,0)
  st(A,J,8)
  st(A,J,16)
  st(A,J,24)
  plus(J,IC_INSTANCE-2)
  leave
2:
  imm(A,OP_Binary)
  invoke(Lgen_op_reg)
  st16(c,J,0)
  plus(J,2)
  leave

// Evaluate A into a register and return it in A. A local variable is
// used in place when evaluating B cannot change it.
// In: A = node, B = node evaluated later or zero
// Out: A = register that holds the value, J advanced
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, S, R
Lgen_to_reg:
  imm(E,0)
  jump 4f
// Comparing a local to literals never exposes an open string buffer.
Lgen_literal_test:
  imm(E,1)
4:
  entry
  ld(C,S,GEN_WITH)
  jnz(C,1f)
  ld32(c,A,AST_KIND)
  cmp C,AST_IDENT
  ne 1f
  ld(C,A,AST_B)
  jz(C,1f)
  ld32(d,C,VAR_KIND)
  cmp D,VAR_PARAM
  eq 21f
  minus(D,TOK_LET)
  cmp D,1
  hi 3f
21:
  ld32(d,C,VAR_HOME)
  mask(D,VAR_READY)
  jz(D,1f)
3:
  ld32(d,C,VAR_WHERE)
  cmp D,WHERE_REGISTER
  ne 1f
  jnz(E,2f)
  ld32(d,C,VAR_INIT)
  shrq(D,29)
  cmp D,3
  eq 1f
  jz(B,2f)
  ld32(d,B,AST_KIND)
  cmp D,AST_FALSE
  hi 1f
2:
  ld(A,C,VAR_SLOT)
  leave
// In: A = node
// Out: A = new temporary register, J advanced
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, S, R
Lgen_to_temp:
  entry
1:
  invoke(Lgen_expr)
  invoke(Lgen_temp)
  mov R,A
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  mov A,R
  leave

#ifdef __x86_64__
// Before an outermost loop, clear the free registers that earlier code used.
// The baseline JIT has no liveness, so an old value would stay alive for as
// long as the loop runs, such as the start of a growing list.
// Clobbers: A, B, C
// Preserves: everything else but J, which advances
Lgen_clear_temps:
  ld(B,S,GEN_LOOP)
1:
  jz(B,2f)
  ld(A,B,CONTROL_KIND)
  cmp A,CONTROL_LOOP
  eq 9f
  ld(B,B,CONTROL_PARENT)
  jump 1b
2:
  ld(B,S,GEN_TEMP)
  ld(C,S,GEN_MAX_REG)
  cmp B,C
  hs 9f
  gen_op OP_LdaUndefined
3:
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  plus(B,1)
  cmp B,C
  lo 3b
9:
  ret
#endif

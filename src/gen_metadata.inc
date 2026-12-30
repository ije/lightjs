// Fill the function descriptor used by closures and both JITs.

// In: R = descriptor or 0, SP = function (FUNC_*) and the frame of the caller
Lgen_function_metadata:
  jz(R,9f)
  // Count the contexts between the parent and the one that is used.
  ld(C,SP,0)
  ld(D,C,FUNC_OUTER)
  mask(D,-1-OUTER_ALL)
  ld(C,C,FUNC_PARENT)
  imm(B,0)
1:
  cmp C,D
  eq 3f
  ld32(a,C,FUNC_NITER)
  jz(A,11f)
  plus(B,1)
11:
  ld(A,C,FUNC_NCONTEXT)
  jz(A,2f)
  plus(B,1)
2:
  ld(C,C,FUNC_OUTER)
  mask(C,-1-OUTER_ALL)
  jump 1b
3:
  st32(b,R,FNDESC_SKIP)
  ld(C,SP,0)
  ld(A,C,FUNC_NPARAMS)
  st(A,R,FNDESC_NPARAMS)
  mov B,A
  ld(D,C,FUNC_FLAGS)
  mask(D,FUNC_FLAG_REST)
  jz(D,40f)
  minus(B,1)
40:
  ld(D,C,FUNC_DEFAULTS)
4:
  jz(D,5f)
  ld(E,D,8)
  jnz(E,41f)
  ld(D,D,16)
  jump 4b
41:
  ld(B,D,DEFAULT_REGISTER)
5:
  st(B,R,ARITY)
  shlq(A,3)
  plus(A,FIRST_SLOT+15)
#ifndef __aarch64__
  // Ldispatch builds the arguments object. Its heap frame doubles as
  // the context, including the slots aliased by sloppy parameters.
  test qword ptr [C+FUNC_FLAGS],FUNC_FLAG_ARGUMENTS
  jz 5f
  mov B,[C+FUNC_NCONTEXT]
  lea B,[B*8+8+15]
  cmp A,B
  cmovb A,B
5:
#endif
  mask(A,-16)
  ld(B,C,FUNC_FLAGS)
  imm(D,FUNC_FLAG_TARGET)
  bits(D,FUNC_FLAG_DERIVED)
  mask(B,D)
  jz(B,5f)
  plus(A,16)
  // A fused default constructor has the parameters of its parent.
  imm(B,FRAME_BYTES+16)
  cmp A,B
  hs 5f
  mov A,B
5:
  st(A,R,FRAME_SIZE)
  addr(A,Linterp_enter)
  ld(B,C,FUNC_BODY)
  cmp B,-1
  ne 51f
  addr(A,Lcompile_lazy_entry)
51:
  st(A,R,ENTRY_PC)
  imm(A,0)
  ld(B,C,FUNC_DEFAULTS)
  jz(B,5f)
  imm(A,UNMAPPED_ARGS)
5:
  ld(B,C,FUNC_FLAGS)
  mov D,B
  mask(B,FUNC_FLAG_STRICT)
  jz(B,5f)
  bits(A,STRICT_FN)
5:
  mov B,D
  mask(B,FUNC_FLAG_ARROW)
  jz(B,5f)
  bits(A,LEXICAL)
5:
  mov B,D
  mask(B,FUNC_FLAG_TARGET)
  jz(B,5f)
  bits(A,NEED_TARGET)
5:
  mov B,D
  mask(B,FUNC_FLAG_SCRIPT)
  shlq(B,SCRIPT_SHIFT-1)
  bits(A,B)
  mov B,D
  mask(B,FUNC_FLAG_FIELD)
  shlq(B,FIELD_SHIFT-14)
  bits(A,B)
#ifndef __aarch64__
  test D,FUNC_FLAG_ARGUMENTS
  jz 5f
  bits(A,NEED_ARGS)
5:
#endif
  mask(D,FUNC_FLAG_METHOD)
  jz(D,5f)
  bits(A,METHOD)
5:
  ld(B,C,FUNC_FLAGS)
  mov D,B
  mask(D,FUNC_FLAG_ASYNC)
  jz(D,52f)
  bits(A,ASYNC_BODY)
  mask(B,FUNC_FLAG_GENERATOR)
  jz(B,53f)
  bits(A,ASYNC_GEN)
  jump 53f
52:
  mask(B,FUNC_FLAG_GENERATOR)
  jz(B,5f)
53:
  bits(A,GENERATOR)
  bits(A,METHOD)
5:
  ld(B,C,FUNC_FLAGS)
  mask(B,FUNC_FLAG_CLASS)
  jz(B,5f)
  bits(A,IS_CLASS)
  addr(B,Linterp_class_enter)
  ld(D,C,FUNC_FLAGS)
  mask(D,FUNC_FLAG_DERIVED)
  jz(D,51f)
  bits(A,DERIVED)
  ld(D,C,FUNC_BODY)
  cmp D,-1
  eq 52f
  ld(D,C,FUNC_FLAGS)
  mask(D,FUNC_FLAG_HAS_ARROW)
  jz(D,52f)
  keep(C,C)
  mov D,C
  invoke(Lgen_binds_once)
  take(C,D)
  eq 52f
  bits(A,ESCAPES)
52:
  ld(D,C,FUNC_FLAGS)
  mask(D,FUNC_FLAG_DEFAULT)
  jz(D,51f)
  bits(A,DEFAULT_CTOR)
51:
  ld(D,C,FUNC_BODY)
  cmp D,-1
  eq 5f
  st(B,R,ENTRY_PC)
5:
  ld(B,C,FUNC_FLAGS)
  mask(B,FUNC_FLAG_FIELD_NAME)
  jz(B,5f)
  bits(A,NAMED_FIELD)
5:
  ld(B,C,FUNC_FLAGS)
  mask(B,FUNC_FLAG_TAIL)
  jz(B,5f)
  bits(A,RETURNS_CALL)
5:
  // Lhosted_function marks its closures before their first call.
  ld(B,R,FLAGS)
  imm(D,HOSTED_METHOD)
  mask(B,D)
  bits(A,B)
  st(A,R,FLAGS)
#ifdef __aarch64__
  // Count the targets this.x of assignments, also in a sequence. Each capacity has its own transition tree, so
  // later additions always check the right limit. One below the default
  // needs a body with nothing else. T marks other statements.
  ldr E,[R,FNDESC_CTOR_FIELDS]
  cmn E,1
  b.NE 70f
  str xzr,[R,FNDESC_CTOR_FIELDS]
  b 7f
70:
  ld(D,C,FUNC_FLAGS)
  .irp flag,FUNC_FLAG_STRICT,FUNC_FLAG_CLASS,FUNC_FLAG_METHOD,FUNC_FLAG_CLASS_CONTEXT,FUNC_FLAG_REFLECT
  bic D,D,\flag
  .endr
  jnz(D,7f)
  ld(D,C,FUNC_BODY)
  cmp D,-1
  eq 7f
  mov E,0
  mov T,0
  mov B,0
71:
  cbnz D,72f
  cbz B,74f
  // Go on behind the sequence.
  ldr D,[B,AST_NEXT]
  mov B,0
  b 71b
72:
  ldr wf,[D,AST_KIND]
  cmp F,AST_SEQUENCE
  ccmp B,0,0,EQ
  b.NE 721f
  mov B,D
  ldr D,[D,AST_A]
  b 71b
721:
  // Each target of a chain like this.a = this.b = 0 can be a field.
  mov G,D
  mov x9,E
722:
  ldr wf,[G,AST_KIND]
  cmp F,AST_ASSIGN
  b.NE 73f
  ldr F,[G,AST_A]
  cbnz F,73f
  ldp x10,G,[G,AST_B]
  ldr wf,[x10,AST_KIND]
  cmp F,AST_MEMBER
  b.NE 722b
  ldr F,[x10,AST_A]
  ldr wf,[F,AST_KIND]
  cmp F,AST_THIS
  cinc E,E,EQ
  b 722b
73:
  cmp E,x9
  csinc T,T,xzr,NE
  ldr D,[D,AST_NEXT]
  b 71b
74:
  cmp E,SHAPE_FIELDS
  hi 75f
  jnz(T,7f)
75:
  st(E,R,FNDESC_CTOR_FIELDS)
7:
#endif
  // A first call keeps the name and the source of the closure.
  ld(A,S,COMPILE_LAZY)
  cmp A,R
  eq 9f
  addr(A,Lempty)
  ld(B,C,FUNC_NAME)
  jz(B,6f)
  ld(A,B,NAME_KEY)
  untag A
6:
  st(A,R,FN_NAME)
  ld(A,C,FUNC_START)
  ld(B,C,FUNC_END)
  minus(B,A)
  st(B,R,FN_SIZE)
  mov C,A
  invoke(Lfunction_source)
9:
  take(R,A)
  leave

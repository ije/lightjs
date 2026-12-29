// Fused constructors. A derived class that is used more than once gets a copy
// of its bytecode with the field initializers and the body of its parent in
// place of super(...). The copy is the code of an ordinary base class, so
// every tier runs it without a dispatch frame, an argument array or a hidden
// receiver.
//
// A fused closure has the new descriptor. Its INSTANCE_LIST has a record with
// the original list and the fused subclasses.
// Lunfuse undoes this when the class gets another parent.
//
// FNDESC_FUSED counts constructions in the original descriptor (-1 after an
// attempt that failed, 0 again after another) and has the original in a fused one.

// The end of the area below HEAP_START is scratch memory. The state of one
// function comes first.
#define FU_MAP           0        // output position of each source unit
#define FU_FIXES         8        // jumps: output position, source unit, target unit
#define FU_NFIX          16
#define FU_CODE          24
#define FU_DESC          32
#define FU_KIND          40
#define FU_BASE          48       // registers below those of this function
#define FU_LAST          56       // previous opcode
#define FU_CLOSURE       64       // raw closure with another context, or 0
#define FU_FRAME         72       // frame of this function in the list of places
#define FU_LEVEL_WORDS   10
#define FU_OUT           80
#define FU_NCONST        88
#define FU_SELF          96       // raw closures
#define FU_PARENT        104
#define FU_NEXT_BASE     112
#define FU_REGISTERS     120
#define FU_ARGS_OUT      128      // output position of the first argument of super
#define FU_ARGS_FIX      136
#define FU_ARGC          144      // arguments of super, -1 if they stay in place
#define FU_SP            152
#define FU_ARGS          160      // their registers
#define FU_TARGET        408      // a constructor reads new.target
#define FU_STATE         416
#define FU_SPREAD        424      // the code spreads arrays into super(...)
#define FU_REST          432      // rest parameter that is only spread, from 1, or 0
#define FU_REST_SHIFT    440      // registers between the parameters and the others
#define FU_REST_COUNT    448      // parameters of the fused code
#define FU_REST_ARRAY    456      // register of the array of arguments
#define FU_PRIVATE       464      // output position of the first DefinePrivate, or 0
#define FU_PRIVATE_END   472      // size of the private record
#define FU_RECHECK       480      // the jump behind the body of the parent if it did, or 0
#define FU_CUT           488      // first source unit after super(...)
#define FU_DEPTH         496      // 1 if the frame has its own context in front of the one of the class
#define FU_CONSTS        576
#define FU_CHANGES       568      // code before super(...) could change the parent
#define FU_MAPS          0x2000
#define FU_JUMPS         0x6000
#define FU_LOG           0x8000   // places of the output, see JIT_LOG
#define FUSE_SCRATCH     0x12000
#define FUSE_MAX_PLACES  ((FUSE_SCRATCH-FU_LOG-LOG_ITEMS)/16)
#define FUSE_CODE_BYTES  0x2000   // largest function to copy
#define FUSE_MAX_CONSTS  952
#define FUSE_MAX_FIXES   512
#define FUSE_MAX_ARGS    31
#define FUSE_MAX_REGS    360
#define FUSE_POSITIONS   0xf000   // output positions, below the marker of the maps
#define FUSE_ROOM        128      // output of one instruction and more
#define FUSE_GUARD_TEST  8        // JmpIfFalse in the code of Lfuse_guard
#define FUSE_GUARD_CALL  (FUSE_GUARD_TEST+2+JMPIF_SIZE)
#define FUSE_GUARD_BYTES (FUSE_GUARD_CALL+10)

// Classes from the same code can be fused while this much of the area is free.
#ifdef __aarch64__
#define FUSE_REPEAT_ROOM (NAME_AREA_BYTES/4*3)
#else
#define FUSE_REPEAT_ROOM (FUSE_BYTES/4*3)
#endif

#define FUSE_OWN         0
#define FUSE_BODY        1
#define FUSE_FIELDS      2
#define FUSE_VALUE       3        // the initializer of a private field returns its value
#define FUSE_BEFORE      0        // before super, in its arguments and after it
#define FUSE_INSIDE      1
#define FUSE_AFTER       2
#define FUSE_CHANGES_EARLY 1      // before super reads the parent
#define FUSE_CHANGES_LATE 2       // in the arguments
#define FUSE_CONTEXT_REGS 2       // registers for the context of an inlined function, behind its parameters
#define FUSE_MISMATCH    1        // the high half of FU_KIND: its closure has another context
#define FUSE_PUSHED      2        // it has made its own context
#define FUSE_SLOW_CALL   12       // from the first register of the slow paths to their call
#define FUSE_SLOW_ARGS   (FUSE_SLOW_CALL+1)
#define FUSE_SLOW_REGS   20       // registers of Lfuse_recheck besides the arguments

// Descriptor flags that need the frame of the original function.
#define FUSE_REFUSE (ESCAPES+LEXICAL+NEED_ARGS+BOUND+GENERATOR+RETURNS_CALL+ASYNC_BODY+ASYNC_GEN)

// What to change in the copy of an instruction. Opcodes without FT_OK stay
// out of fused code.
#define FT_OK     1
#define FT_R1     2      // the first operand is a register
#define FT_R2     4
#define FT_K1     8      // the first operand is a constant index
#define FT_K2     16
#define FT_ENV    32     // uses the context of the closure
#define FT_JUMP   64
#define FT_USER   128    // can run other code
#define FT_CLEAR  256    // forget the cache from byte 6
#define FT_SET    512    // the same up to the mode word
#define FT_W1     1024   // writes its first operand
#define FT_W2     2048
#define FT_RANGE  4096   // the first operand names several registers
#define FT_OWN    8192   // only in the constructor itself
#define FT_GET    (FT_OK+FT_R1+FT_K2+FT_USER+FT_CLEAR)
#define FT_PUT    (FT_OK+FT_R1+FT_K2+FT_USER+FT_SET)
#define FT_MATH   (FT_OK+FT_R1+FT_USER)

// The tagged parent of the class.
.macro fuse_parent dst
  ld(\dst,R,FU_PARENT)
  imm(A,FnTag)
  bits(\dst,A)
.endm
.macro native_value dst,id
  imm(\dst,Tag)
  plus(\dst,NativeRef+\id)
.endm

.macro fuse_row id,len,fmt,acc,token,handler,inline
  op_check \id
  .set Lfuse_flags,0
  .irp op,OP_LdaUndefined,OP_LdaNull,OP_LdaTrue,OP_LdaFalse,OP_LdaSmi,OP_LdaGlobal,OP_Not,OP_Return,OP_Object,OP_TDZ,OP_IsNumber,OP_IsType
    .if (\id) == \op
      .set Lfuse_flags,FT_OK
    .endif
  .endr
  .irp op,OP_StaGlobal,OP_Inc,OP_Dec,OP_Neg,OP_Unary,OP_ToNumeric,OP_RequireObject
    .if (\id) == \op
      .set Lfuse_flags,FT_OK+FT_USER
    .endif
  .endr
  .irp op,OP_LdaConst,OP_RegExp,OP_CloneArray,OP_NewObject
    .if (\id) == \op
      .set Lfuse_flags,FT_OK+FT_K1
    .endif
  .endr
  .irp op,OP_LdaLate,OP_StaLate
    .if (\id) == \op
      .set Lfuse_flags,FT_OK+FT_K1+FT_USER
    .endif
  .endr
  .irp op,OP_Jmp,OP_JmpIfTrue,OP_JmpIfFalse,OP_JmpIfPresent,OP_JmpIfNullish,OP_JmpArrays,OP_JmpFused
    .if (\id) == \op
      .set Lfuse_flags,FT_OK+FT_JUMP
    .endif
  .endr
  .if (\id) == OP_JmpLoop
    .set Lfuse_flags,FT_OK+FT_JUMP+FT_CLEAR
  .endif
  .if ((\id) >= OP_Add && (\id) <= OP_TestNe) || (\id) == OP_Binary || ((\id) >= OP_AddAny && (\id) <= OP_TestNeAny) || ((\id) >= OP_BitOrAny && (\id) <= OP_ShrAny)
    .set Lfuse_flags,FT_MATH
  .endif
  .irp op,OP_GetKeyed,OP_KeyPrimitive,OP_HasPrivate,OP_GetPrivate
    .if (\id) == \op
      .set Lfuse_flags,FT_MATH
    .endif
  .endr
#ifdef __aarch64__
  .if (\id) == OP_GetText
    .set Lfuse_flags,FT_MATH
  .endif
#endif
  .irp op,OP_TestSeq,OP_TestSne,OP_TestSeqAny,OP_TestSneAny,OP_InitField,OP_NewResult
    .if (\id) == \op
      .set Lfuse_flags,FT_OK+FT_R1
    .endif
  .endr
  .irp op,OP_SetKeyed,OP_SetKeyedStrict,OP_DefineKeyed,OP_SetPrivate
    .if (\id) == \op
      .set Lfuse_flags,FT_MATH+FT_R2
    .endif
  .endr
  .irp op,OP_LdaContext,OP_Closure
    .if (\id) == \op
      .set Lfuse_flags,FT_OK+FT_ENV
    .endif
  .endr
  .irp op,OP_Call,OP_New
    .if (\id) == \op
      .set Lfuse_flags,FT_MATH+FT_CLEAR+FT_RANGE
    .endif
  .endr
  .irp op,OP_DefineNamed,OP_DefineOwn
    .if (\id) == \op
      .set Lfuse_flags,FT_MATH+FT_K2
    .endif
  .endr
  .irp op,OP_GetNamed,OP_GetNamedOwn,OP_GetNamedProto,OP_GetNamedChain,OP_GetNamedPoly,OP_GetNamedMega,OP_GetArrayLength,OP_GetNamedOutline,OP_GetNamedSame,OP_GetNamedArray,OP_GetNamedOne,OP_GetNamedFn,OP_GetTypedField,OP_GetNamedStr,OP_GetNamedKind
    .if (\id) == \op
      .set Lfuse_flags,FT_GET
    .endif
  .endr
  .irp op,OP_SetNamed,OP_SetNamedOwn,OP_SetNamedAdd,OP_SetNamedOutline,OP_SetNamedPoly
    .if (\id) == \op
      .set Lfuse_flags,FT_PUT
    .endif
  .endr
  .if (\id) == OP_StaContext
    .set Lfuse_flags,FT_OK+FT_ENV
  .elseif (\id) == OP_Ldar
    .set Lfuse_flags,FT_OK+FT_R1
  .elseif (\id) == OP_Star
    .set Lfuse_flags,FT_OK+FT_R1+FT_W1
  .elseif (\id) == OP_Mov
    .set Lfuse_flags,FT_OK+FT_R1+FT_R2+FT_W2
  .elseif (\id) == OP_Undefs || (\id) == OP_Array || (\id) == OP_Concat || (\id) == OP_Append
    .set Lfuse_flags,FT_OK+FT_R1+FT_RANGE
  .elseif (\id) == OP_InstanceOf
    .set Lfuse_flags,FT_MATH+FT_CLEAR
  .elseif (\id) == OP_LdaCell || (\id) == OP_StaCell
    .set Lfuse_flags,FT_OK+FT_ENV
  .elseif (\id) == OP_PushContext || (\id) == OP_ResetIteration
    .set Lfuse_flags,FT_OWN
  .elseif (\id) == OP_CopyRest
    .set Lfuse_flags,FT_OWN+FT_R1+FT_RANGE+FT_USER
  .elseif (\id) == OP_SpreadAppend
    .set Lfuse_flags,FT_OWN+FT_R1+FT_USER
  .elseif (\id) == OP_SpreadCall
    .set Lfuse_flags,FT_OWN+FT_R1+FT_R2+FT_USER
  .elseif (\id) == OP_SuperBase || (\id) == OP_SuperNew || (\id) == OP_SuperSpread || (\id) == OP_CheckThis
    .set Lfuse_flags,FT_OWN
  .elseif (\id) == OP_NewContext
    .set Lfuse_flags,FT_OK+FT_K1
#ifdef __aarch64__
  .elseif (\id) == OP_LdaOuter || (\id) == OP_StaOuter
    .set Lfuse_flags,FT_OK+FT_K1
  .elseif (\id) == OP_CopyFields
    .set Lfuse_flags,FT_OK+FT_K1+FT_USER
#endif
  .elseif (\id) == OP_LdaIn || (\id) == OP_StaIn || (\id) == OP_ClosureIn
    .set Lfuse_flags,FT_OK+FT_R1
  .elseif (\id) == OP_NewTarget || (\id) == OP_SpreadGuard
    .set Lfuse_flags,FT_OK
  .elseif (\id) == OP_DefinePrivate
    .set Lfuse_flags,FT_OK+FT_K1+FT_USER
  .elseif (\id) == OP_RestArgs
    .set Lfuse_flags,FT_OK+FT_R1+FT_OWN
  .endif
  .short Lfuse_flags
.endm
.p2align 2
Lfuse_table:
  op_list fuse_row
.purgem fuse_row
.p2align 2

// Load the address of the cursor in the area of the fused constructors.
.macro fuse_cursor reg
#ifdef __aarch64__
  ldr \reg,[S,NAME_AREA]
  add \reg,\reg,NAME_AREA_NEXT
  add \reg,\reg,16
#else
  mov \reg,[S+HEAP_START]
  sub \reg,FUSE_BYTES
#endif
.endm

// Count a construction with a class that cannot make its objects directly and
// fuse it when it is warm.
// In: A = raw closure of this realm
// Out: A = 1 if the class is an ordinary base class now, or 0
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lfuse_warm:
  ld(D,A,8)
  mov E,D
  minus(E,S)
  cmp E,SCRIPT_SIZE
  hs 1f
  ld(E,D,FLAGS)
  mov F,E
  mask(F,IS_CLASS)
  jz(F,1f)
  ld(F,D,FNDESC_FUSED)
  cmp F,-1
  eq 1f
  cmp F,FUSE_COUNT
  hi 1f
  imm(F,DERIVED+NEED_TARGET)
  mask(E,F)
  jnz(E,3f)
  // The optimizer inlines a base class only if it has no initializers.
  ld(E,A,INSTANCE_LIST)
  jz(E,1f)
3:
  ld(E,D,FNDESC_FUSED)
  plus(E,1)
  st(E,D,FNDESC_FUSED)
  cmp E,FUSE_COUNT
  hs Lfuse
1:
  imm(A,0)
  ret

// In: A = raw closure of a class
// Out: A = 1 if it is fused, or 0
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lfuse:
  entry
  keep(P,J)
  keep(K,K)
  mov P,A
  ld(D,P,8)
  ld(E,D,FLAGS)
  imm32 A,FUSE_REFUSE+METHOD
  mask(A,E)
  jnz(A,Lfuse_no)
  ld(A,D,ENTRY_PC)
  addr(B,Linterp_class_enter)
  cmp A,B
  ne Lfuse_no
  imm(R,0)
  ld(A,D,FLAGS)
  mask(A,DERIVED)
  jz(A,21f)
  // The parent has to be a class of this realm, itself fused if derived.
  ld(C,P,PROTO)
  imm(A,FnTag)
  cmp C,A
  lo Lfuse_no
  untag C
  mov A,C
  minus(A,S)
  cmp A,SCRIPT_SIZE
  hs Lfuse_no
  mov R,C
  ld(D,R,8)
  mov A,D
  minus(A,S)
  cmp A,SCRIPT_SIZE
  hs Lfuse_no
  ld(E,D,FLAGS)
  mask(E,DERIVED)
  jz(E,2f)
  ld(E,D,FNDESC_FUSED)
  cmp E,-1
  eq Lfuse_no
  mov A,R
  invoke(Lfuse)
  jz(A,Lfuse_no)
  ld(D,R,8)
2:
  ld(E,D,ENTRY_PC)
  addr(B,Linterp_class_enter)
  cmp E,B
  ne Lfuse_no
  ld(E,D,FLAGS)
  imm32 A,FUSE_REFUSE+METHOD+DERIVED
  mask(A,E)
  jnz(A,Lfuse_no)
21:
  ld(C,S,HEAP_START)
  minus(C,FUSE_SCRATCH)
  fuse_cursor J
  ld(J,J,0)
  mov E,J
  plus(E,FNDESC_SIZE+FUSE_ROOM)
  cmp E,C
  hs Lfuse_no
  st(P,C,FU_SELF)
  st(R,C,FU_PARENT)
  mov R,C
  mov A,SP
  st(A,R,FU_SP)
  plus(J,FNDESC_SIZE)
  st(J,R,FU_OUT)
  imm(A,0)
  st(A,R,FU_NCONST)
  st(A,R,FU_TARGET)
  st(A,R,FU_PRIVATE)
  st(A,R,FU_CUT)
  st(A,R,FU_DEPTH)
  st(A,R,FU_CHANGES)
  st(A,R,FU_RECHECK)
  st(A,R,FU_REGISTERS)
  st(A,R,FU_NEXT_BASE)
  st(A,R,FU_FRAME)
  st(A,R,FU_CODE)
  mov C,R
  plus(C,FU_LOG)
  st(A,C,LOG_COUNT)
  st(A,C,LOG_FRAME+8)
  imm(B,1)
  st32(b,C,LOG_FRAMES)
  ld(D,P,8)
  st(D,C,LOG_FRAME)
  invoke(Lfuse_spread)
  ld(D,P,8)
  ld(E,D,FLAGS)
  mask(E,DEFAULT_CTOR)
  jz(E,3f)
  // A default constructor passes its arguments on where they are.
  imm(A,-1)
  st(A,R,FU_ARGC)
  // It has no code behind super(...).
  imm(A,0)
  st(A,R,FU_CODE)
  invoke(Lfuse_super)
  imm(A,OP_LdaUndefined)
  st16(a,J,0)
  imm(A,OP_Return)
  st16(a,J,2)
  plus(J,4)
  jump 4f
3:
  ld(A,D,FNDESC_FRAME)
  shrq(A,3)
  ld(B,R,FU_REST_SHIFT)
  plus(A,B)
  st(A,R,FU_NEXT_BASE)
  imm(A,FUSE_BEFORE)
  st(A,R,FU_STATE)
  ld(A,R,FU_PARENT)
  jnz(A,31f)
  // A base class has this from the start.
  imm(A,FUSE_AFTER)
  st(A,R,FU_STATE)
  mov A,P
  ld(B,R,FU_NEXT_BASE)
  invoke(Lfuse_fields)
31:
  mov A,P
  imm(B,0)
  imm(C,FUSE_OWN)
  invoke(Lfuse_function)
  ld(A,R,FU_STATE)
  cmp A,FUSE_AFTER
  ne Lfuse_fail
4:
  invoke(Lfuse_install)
  // Other classes from the same code can follow, unless there are many.
  ld(D,P,8)
  ld(D,D,FNDESC_FUSED)
  imm(A,-1)
  fuse_cursor E
  ld(E,E,0)
  ld(F,S,HEAP_START)
  minus(F,E)
  imm(E,FUSE_REPEAT_ROOM)
  cmp F,E
  lo 5f
  imm(A,0)
5:
  st(A,D,FNDESC_FUSED)
  imm(A,1)
  jump Lfuse_done
// A function that cannot be copied. Nothing refers to the output yet.
Lfuse_fail:
  ld(R,S,HEAP_START)
  minus(R,FUSE_SCRATCH)
  ld(A,R,FU_SP)
  mov SP,A
  ld(P,R,FU_SELF)
Lfuse_no:
  ld(D,P,8)
  imm(A,-1)
  st(A,D,FNDESC_FUSED)
  imm(A,0)
Lfuse_done:
  take(K,T)
  take(P,J)
  leave

// Prepare for super(...) with a rest parameter. The parameters of the parent
// become parameters of the fused code if the array has no other use.
// In: P = closure, J = output, R = state
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, S, R
Lfuse_spread:
  entry
  imm(A,0)
  st(A,R,FU_SPREAD)
  st(A,R,FU_REST)
  st(A,R,FU_REST_SHIFT)
  ld(C,R,FU_PARENT)
  jz(C,9f)
  ld(C,C,8)
  ld(A,C,FNDESC_CODE)
  jz(A,Lfuse_fail)
  ld16(b,A,6)
  cmp B,OP_SpreadGuard
  ne 1f
  st(A,R,FU_SPREAD)
1:
  ld(D,P,8)
  invoke(Lfuse_rest)
  jz(A,3f)
  st(A,R,FU_SPREAD)
  st(A,R,FU_REST)
  // Frames of calls need an even number of registers.
  ld(A,C,FNDESC_NPARAMS)
  mask(A,-2)
  st(A,R,FU_REST_SHIFT)
3:
  ld(A,R,FU_SPREAD)
  jz(A,9f)
  st(A,R,FU_TARGET)
  invoke(Larray_untouched)
  jz(A,Lfuse_fail)
  invoke(Lfuse_guard)
9:
  leave

// Find a rest parameter that a class spreads.
// In: D = descriptor
// Out: A = its number from 1, or 0
// Clobbers: B, E, F, G, H
// Preserves: C, D, T, P, K, J, S, R
Lfuse_rest:
  ld(G,D,FNDESC_CODE)
  jz(G,8f)
  ld(H,D,FNDESC_CODE_END)
  ld(E,D,FNDESC_NPARAMS)
  imm(F,65536)
  minus(F,E)
  ld16(a,G,0)
  cmp A,OP_RestArgs
  ne 8f
  ld16(a,G,2)
  cmp A,F
  ne 8f
  ld16(a,G,4)
  cmp A,OP_Star
  ne 8f
  ld16(a,G,6)
  cmp A,F
  ne 8f
1:
  cmp G,H
  hs 8f
  ld16(a,G,0)
  cmp A,OP_COUNT
  hs 8f
  cmp A,OP_Ldar
  ne 2f
  ld16(b,G,2)
  cmp B,F
  ne 2f
  ld16(b,G,4)
  cmp B,OP_SpreadAppend
  ne 2f
  mov A,E
  ret
2:
  addr(B,Lop_length)
  plus(B,A)
  byte(b,B,0)
  plus(G,B)
  plus(G,2)
  jump 1b
8:
  imm(A,0)
  ret

// Begin with a test of the iteration of arrays. If a script has changed it,
// the original makes the object, which replaces the one of this frame:
//   JmpArrays 1f; SpreadGuard; JmpIfFalse 1f
//   RestArgs first; SpreadNew callee; Return
// 1:
// In: J = output
// Out: J behind the code
// Clobbers: A
// Preserves: all others
Lfuse_guard:
  imm(A,OP_JmpArrays)
  st16(a,J,0)
  imm(A,(FUSE_GUARD_BYTES-6)/2)
  st32(a,J,2)
  imm(A,OP_SpreadGuard)
  st16(a,J,6)
  // The jump can have feedback, which starts at zero.
  imm(A,0)
  st32(a,J,FUSE_GUARD_CALL-4)
  imm(A,OP_JmpIfFalse)
  st16(a,J,FUSE_GUARD_TEST)
  imm(A,(FUSE_GUARD_BYTES-FUSE_GUARD_TEST-6)/2)
  st32(a,J,FUSE_GUARD_TEST+2)
  imm(A,OP_RestArgs)
  st16(a,J,FUSE_GUARD_CALL)
  imm(A,65535)
  st16(a,J,FUSE_GUARD_CALL+2)
  imm(A,OP_SpreadNew)
  st16(a,J,FUSE_GUARD_CALL+4)
  imm(A,FRAME_CALLEE/8)
  st16(a,J,FUSE_GUARD_CALL+6)
  imm(A,OP_Return)
  st16(a,J,FUSE_GUARD_CALL+8)
  plus(J,FUSE_GUARD_BYTES)
  ret

// In: A = raw callee
// Out: A = false if spreading an array runs no script. Otherwise A = true and
//      the callee has its original code
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lspread_guard:
  entry
  mov R,A
  invoke(Larray_untouched)
  jnz(A,2f)
  ld(A,R,8)
  ld(A,A,FNDESC_FUSED)
  cmp A,4096
  negv 1f
  mov A,R
  invoke(Lunfuse)
1:
  imm(A,Tag)
  plus(A,3)
  leave
2:
  imm(A,Tag)
  plus(A,2)
  leave

// Write the initializers and the body of the parent, then the initializers of
// the class itself.
// In: J = output, R = state
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, S, R
Lfuse_super:
  entry
  keep(P,K)
  ld(P,R,FU_PARENT)
  ld(P,P,8)
  ld(A,P,FLAGS)
  imm32 B,FUSED_TARGET
  mask(A,B)
  jz(A,1f)
  st(A,R,FU_TARGET)
1:
  // Parameters that stay in place have to survive the initializers.
  ld(B,P,FNDESC_FRAME)
  shrq(B,3)
  ld(A,R,FU_NEXT_BASE)
  plus(B,A)
  ld(A,R,FU_PARENT)
  invoke(Lfuse_fields)
  ld(A,R,FU_ARGC)
  cmp A,-1
  eq 3f
  // Missing arguments are undefined.
  ld(B,P,FNDESC_NPARAMS)
  cmp B,FUSE_MAX_ARGS
  hi Lfuse_fail
  cmp B,A
  ls 1f
  minus(B,A)
  imm(C,OP_Undefs)
  st16(c,J,0)
  ld(C,R,FU_NEXT_BASE)
  plus(C,A)
  plus(C,1)
  imm(D,0)
  minus(D,C)
  st16(d,J,2)
  st16(b,J,4)
  plus(J,6)
1:
  // The body reads the other arguments from the registers of the caller,
  // unless it assigns to the parameter.
  invoke(Lfuse_writes)
3:
  ld(A,R,FU_PARENT)
  ld(B,R,FU_NEXT_BASE)
  imm(C,FUSE_BODY)
  invoke(Lfuse_function)
  // The slow path of Lfuse_recheck continues here.
  ld(B,R,FU_RECHECK)
  jz(B,4f)
  mov A,J
  minus(A,B)
  minus(A,6)
  shrq(A,1)
  st32(a,B,2)
4:
  take(P,K)
  invoke(Lfuse_bound)
  keep(P,K)
  ld(A,R,FU_SELF)
  ld(B,R,FU_NEXT_BASE)
  invoke(Lfuse_fields)
  // Its object has the private fields of the parent already.
  ld(A,R,FU_RECHECK)
  jz(A,5f)
  ld(A,R,FU_PRIVATE)
  jnz(A,Lfuse_fail)
5:
  take(P,K)
  leave

// Arrow functions can read this from the context of the constructor. Store it
// before the initializers run.
// In: P = instruction behind super(...), J = output, R = state
// Out: P and J behind the store
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: K, S, R
Lfuse_bound:
  ld(A,R,FU_CODE)
  jz(A,9f)
  ld16(a,P,0)
  cmp A,OP_StaContext
  ne 9f
  entry
  invoke(Lfuse_load_this)
  imm(A,OP_StaContext)
  imm(G,FT_OK+FT_ENV)
  invoke(Lfuse_copy)
  leave
9:
  ret

// Write one instruction with an operand of 16 bits.
// In: A = opcode, B = operand, J = output
// Out: J behind it
// Preserves: all others
Lfuse_emit:
  st16(a,J,0)
  st16(b,J,2)
  plus(J,4)
  ret

// The first register of the slow paths around super(...). The body of the
// parent uses these registers later. The parent is in the first one. The
// header of a call takes the registers up to FUSE_SLOW_CALL.
// In: R = state
// Out: A = number of the register
// Clobbers: flags
// Preserves: all others
Lfuse_slow_base:
  ld(A,R,FU_NEXT_BASE)
  plus(A,2)
  mask(A,-2)
  ret

// Load a register, constant or literal and store it.
// In: A = opcode, B = operand, C = number of the register, J = output
// Out: J behind the code
// Clobbers: A, B
// Preserves: C, D, E, F, G, H, T, P, K, S, R
Lfuse_load_to:
  entry
  invoke(Lfuse_emit)
  imm(A,OP_Star)
  imm(B,65536)
  minus(B,C)
  invoke(Lfuse_emit)
  leave

// In: B = value, C = number of the register, J = output, R = state
// Out: J behind the code
// Clobbers: A, B, D, E
// Preserves: C, F, G, H, T, P, K, S, R
Lfuse_constant_to:
  entry
  keep(C,C)
  invoke(Lfuse_live_constant)
  mov B,A
  take(C,D)
  imm(A,OP_LdaConst)
  invoke(Lfuse_load_to)
  leave

// Call a built-in function whose arguments are in place.
// In: A = tagged function, B = number of arguments, J = output, R = state
// Out: J behind the call
// Clobbers: A, B, C, D, E
// Preserves: F, G, H, T, P, K, S, R
Lfuse_call_native:
  entry
  keep(B,B)
  mov B,A
  invoke(Lfuse_slow_base)
  mov C,A
  plus(C,FUSE_SLOW_CALL-FRAME_CALLEE/8)
  invoke(Lfuse_constant_to)
  imm(A,OP_LdaUndefined)
  st16(a,J,0)
  plus(J,2)
  imm(A,OP_Star)
  imm(B,65535)
  minus(B,C)
  invoke(Lfuse_emit)
  take(D,E)
  imm(A,OP_Call)
  imm(B,65534)
  minus(B,C)
  invoke(Lfuse_emit)
  st16(d,J,0)
  imm(A,0)
  st32(a,J,2)
  st32(a,J,6)
  plus(J,10)
  leave

// Keep the parent at the time when super reads it:
//   LdaConst parent; Star r; JmpFused 1f
//   r = Reflect.getPrototypeOf(callee)
// 1:
// In: J = output, R = state
// Out: J behind the code
// Clobbers: A, B, C, D, E
// Preserves: F, G, H, T, P, K, S, R
Lfuse_read_parent:
  entry
  invoke(Lfuse_slow_base)
  mov C,A
  fuse_parent B
  invoke(Lfuse_constant_to)
  imm(A,OP_JmpFused)
  st16(a,J,0)
  keep(J,J)
  plus(J,6)
  plus(C,FUSE_SLOW_ARGS)
  imm(A,OP_Ldar)
  imm(B,FRAME_CALLEE/8)
  invoke(Lfuse_load_to)
  native_value A,RefGetProto
  imm(B,1)
  invoke(Lfuse_call_native)
  invoke(Lfuse_slow_base)
  imm(B,65536)
  minus(B,A)
  imm(A,OP_Star)
  invoke(Lfuse_emit)
  take(C,D)
  mov A,J
  minus(A,C)
  minus(A,6)
  shrq(A,1)
  st32(a,C,2)
  leave

// The arguments of super(...) ran other code. If the class or one of its
// parents got another parent, construct the object like Lsuper_bind does:
//   JmpFused 1f
//   this = Reflect.construct(parent, [arguments], callee); Jmp 2f
// 1: body of the parent
// 2:
// In: J = output, R = state
// Out: J behind the code, FU_RECHECK = position of the last jump
// Clobbers: A, B, C, D, E, F
// Preserves: G, H, T, P, K, S, R
Lfuse_recheck:
  entry
  ld(A,R,FU_ARGC)
  cmp A,FUSE_MAX_ARGS
  hi Lfuse_fail
  // Room for the registers and the frame of the call.
  mov B,A
  invoke(Lfuse_slow_base)
  plus(A,FUSE_SLOW_REGS)
  plus(A,B)
  ld(B,R,FU_REGISTERS)
  cmp A,B
  ls 1f
  st(A,R,FU_REGISTERS)
1:
  cmp A,FUSE_MAX_REGS
  hi Lfuse_fail
  imm(A,OP_JmpFused)
  st16(a,J,0)
  keep(J,J)
  plus(J,6)
  invoke(Lfuse_slow_base)
  mov C,A
  plus(C,FUSE_SLOW_ARGS)
  imm(D,0)
2:
  ld(A,R,FU_ARGC)
  cmp D,A
  hs 3f
  mov E,D
  shlq(E,3)
  plus(E,R)
  ld(B,E,FU_ARGS)
  imm(A,OP_Ldar)
  invoke(Lfuse_load_to)
  mov A,J
  plus(A,FUSE_ROOM)
  cmp A,R
  hs Lfuse_fail
  plus(C,1)
  plus(D,1)
  jump 2b
3:
  minus(C,D)
  imm(A,OP_Array)
  imm(B,65536)
  minus(B,C)
  invoke(Lfuse_emit)
  st16(d,J,0)
  plus(J,2)
  plus(C,1)
  imm(A,OP_Star)
  imm(B,65536)
  minus(B,C)
  invoke(Lfuse_emit)
  plus(C,1)
  imm(A,OP_Ldar)
  imm(B,FRAME_CALLEE/8)
  invoke(Lfuse_load_to)
  minus(C,2)
  ld(A,R,FU_CHANGES)
  cmp A,FUSE_CHANGES_EARLY
  eq 4f
  fuse_parent B
  invoke(Lfuse_constant_to)
  jump 5f
4:
  imm(A,OP_Ldar)
  imm(B,65536)
  plus(B,FUSE_SLOW_ARGS)
  minus(B,C)
  invoke(Lfuse_load_to)
5:
  native_value A,RefConstruct
  imm(B,3)
  invoke(Lfuse_call_native)
  imm(A,OP_Star)
  imm(B,FRAME_THIS/8)
  invoke(Lfuse_emit)
  imm(A,OP_Jmp)
  st16(a,J,0)
  st(J,R,FU_RECHECK)
  plus(J,6)
  take(C,D)
  mov A,J
  minus(A,C)
  minus(A,6)
  shrq(A,1)
  st32(a,C,2)
  leave

// Give each parameter that the parent assigns to its own register.
// In: P = descriptor of the parent, J = output, R = state
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, S, R
Lfuse_writes:
  ld(G,P,FNDESC_CODE)
  ld(H,P,FNDESC_CODE_END)
1:
  cmp G,H
  hs 9f
  ld16(a,G,0)
  cmp A,OP_COUNT
  hs Lfuse_fail
  addr(B,Lfuse_table)
  mov C,A
  shlq(C,1)
  plus(B,C)
  ld16(b,B,0)
  mov D,G
  mov C,B
  mask(C,FT_W1)
  jnz(C,2f)
  plus(D,2)
  mask(B,FT_W2)
  jz(B,4f)
2:
  // Register -i is parameter i.
  ld16(c,D,2)
  imm(D,65536)
  minus(D,C)
  ld(E,R,FU_ARGC)
  cmp D,E
  hi 4f
  ld(E,P,FNDESC_NPARAMS)
  cmp D,E
  hi 4f
  mov E,D
  shlq(E,3)
  plus(E,R)
  ld(F,E,FU_ARGS-8)
  jz(F,4f)
  imm(B,0)
  st(B,E,FU_ARGS-8)
  imm(B,OP_Mov)
  st16(b,J,0)
  st16(f,J,2)
  ld(F,R,FU_NEXT_BASE)
  minus(C,F)
  st16(c,J,4)
  plus(J,6)
4:
  addr(B,Lop_length)
  plus(B,A)
  byte(b,B,0)
  plus(G,B)
  plus(G,2)
  jump 1b
9:
  ret

// Copy the field initializers of a class.
// In: A = raw closure of the class, B = registers in use, J = output, R = state
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, S, R
Lfuse_fields:
  entry
  keep(P,K)
  mov K,B
  // A fused parent has its initializers in its code.
  ld(D,A,8)
  ld(D,D,FNDESC_FUSED)
  cmp D,4096
  gev 9f
  ld(P,A,INSTANCE_LIST)
1:
  jz(P,9f)
  // Only private fields and functions that define their fields themselves.
  ld(A,P,8)
  jz(A,2f)
  if_private A,D,2f
  jump Lfuse_fail
2:
  ld(A,P,32)
  jnz(A,Lfuse_fail)
  ld(A,P,24)
  mask(A,7)
  cmp A,3
  lo Lfuse_methods
  ld(A,P,16)
  untag A
  ld(C,A,8)
  ld(D,C,ENTRY_PC)
  addr(E,Linterp_enter)
  cmp D,E
  ne Lfuse_fail
  ld(D,C,FLAGS)
  imm32 E,FUSE_REFUSE
  mask(D,E)
  jnz(D,Lfuse_fail)
  ld(D,C,FLAGS)
  mask(D,NEED_TARGET)
  jnz(D,Lfuse_fail)
  mov B,K
  ld(D,P,8)
  jnz(D,3f)
  imm(C,FUSE_FIELDS)
  invoke(Lfuse_function)
  jump 4f
3:
  // An anonymous function gets the name of the field.
  ld(D,C,FLAGS)
  mask(D,NAMED_FIELD)
  jnz(D,Lfuse_fail)
  imm(C,FUSE_VALUE)
  invoke(Lfuse_function)
5:
  ld(B,P,8)
  invoke(Lfuse_private)
4:
  ld(P,P,0)
  jump 1b
9:
  take(P,K)
  leave
// The table of the private methods.
Lfuse_methods:
  ld(B,P,16)
  invoke(Lfuse_live_constant)
  imm(B,OP_LdaConst)
  st16(b,J,0)
  st16(a,J,2)
  plus(J,4)
  jump 5b

// Define a private field with the value in the accumulator.
// In: B = name, J = output, R = state
// Out: J behind the instruction
// Clobbers: A, B, C, D, E
// Preserves: F, G, H, T, P, K, S, R
Lfuse_private:
  entry
#ifdef __aarch64__
  private_text C,B,D
  eq Lfuse_hidden
#endif
  invoke(Lfuse_live_constant)
  imm(B,OP_DefinePrivate)
  st16(b,J,0)
  st16(a,J,2)
  ld(A,R,FU_PRIVATE)
  imm(B,PRIVATE_FIRST)
  jz(A,1f)
  ld(B,R,FU_PRIVATE_END)
1:
  st16(b,J,4)
  invoke(Lfuse_private_entry)
  plus(J,8)
  leave

#ifdef __aarch64__
// Store a field with key C like a public one.
Lfuse_hidden:
  mov B,StrTag
  orr B,B,C
  bl Lfuse_live_constant
  mov B,OP_SetNamed
  strh wb,[J],2
  mov B,FRAME_THIS/8
  strh wb,[J]
  strh wa,[J,2]
  add B,J,IC_SET
  add J,J,4
1:
  str wzr,[J],4
  cmp J,B
  lo 1b
  mov A,FIELD_STORE
  stur wa,[J,-8]
  leave
#endif

// Count the DefinePrivate at J. The first one makes a record for all.
// In: B = offset of its entry
// Clobbers: A, B
// Preserves: C, D, E, F, G, H, T, P, K, J, S, R
Lfuse_private_entry:
  plus(B,PRIVATE_ENTRY)
  cmp B,PRIVATE_LIMIT
  hi Lfuse_fail
  st(B,R,FU_PRIVATE_END)
  st16(b,J,6)
  ld(A,R,FU_PRIVATE)
  jnz(A,1f)
  mov A,J
  st(A,R,FU_PRIVATE)
1:
  st16(b,A,6)
  ret

// Add a constant that only the fused code can refer to. The compiled constants
// are not roots.
// In: B = value
// Out: A = index in the fused function
// Clobbers: B, C, D, E
// Preserves: F, G, H, T, P, K, J, S, R
Lfuse_live_constant:
  entry
  keep(B,B)
  ld(A,R,FU_NCONST)
  keep(A,A)
  invoke(Lfuse_constant_value)
  take(D,E)
  take(B,E)
  ld(C,R,FU_NCONST)
  cmp C,D
  eq 1f
  imm(C,FUSE_RECORD)
  invoke(Lallocate_cell)
  ld(D,S,FUSED_CLOSURES)
  st(D,C,0)
  st(B,C,8)
  st(C,S,FUSED_CLOSURES)
1:
  leave

// A fused constructor that reads new.target only works for the callee. Another
// new.target needs the original.
// In: B = receiver made for new.target, C = callee, E = its descriptor
// Out: E = descriptor to run
// Clobbers: F, G
// Preserves: A, B, C, D, H, T, P, K, J, S, R
Ltarget_descriptor:
  ld(F,E,FLAGS)
  imm32 G,FUSED_TARGET
  mask(F,G)
  jz(F,1f)
  mov F,B
  untag F
  ld(G,F,OBJ_KIND)
  // A shaped receiver has no room for new.target.
  imm(F,Tag)
  cmp G,F
  hs 2f
  ld(G,S,NEW_TARGET)
2:
  cmp G,C
  eq 1f
  ld(E,E,FNDESC_FUSED)
1:
  ret

// Copy the bytecode of one function.
// In: A = raw closure, B = registers in use, C = FUSE_OWN, FUSE_BODY or
//     FUSE_FIELDS, J = output, R = state
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, S, R
Lfuse_function:
  entry
  keep(P,K)
  // The class of the parent runs in the middle of the constructor.
  imm(D,0)
1:
  mov E,R
  plus(E,D)
  ld(F,E,0)
  keep(F,F)
  plus(D,8)
  cmp D,FU_LEVEL_WORDS*8
  lo 1b
  // An error shows the parent and the initializers as calls.
  jz(C,10f)
  mov D,R
  plus(D,FU_LOG)
  ld32(e,D,LOG_FRAMES)
  cmp E,JIT_LOG_FRAMES
  hs Lfuse_fail
  ld(F,R,FU_FRAME)
  st(E,R,FU_FRAME)
  mov G,E
  plus(G,1)
  st32(g,D,LOG_FRAMES)
  shlq(E,4)
  plus(D,E)
  ld(E,A,8)
  st(E,D,LOG_FRAME)
  st32(f,D,LOG_FRAME+8)
  // super(...), or before the code of a base class
  ld(E,R,FU_CUT)
  shlq(E,1)
  minus(E,2)
  st32(e,D,LOG_FRAME+12)
10:
  imm(D,0)
  st(D,R,FU_CLOSURE)
  mov P,A
  // Only the closure's own context is at hand.
  ld(D,R,FU_SELF)
  ld(D,D,32)
  ld(E,A,32)
  xorq(D,E)
  ld(P,A,8)
  jz(D,11f)
  st(A,R,FU_CLOSURE)
11:
  st(P,R,FU_DESC)
  // A mismatch sets the high half.
  imm(E,0)
#ifndef __aarch64__
  jz(D,2f)
  imm(E,FUSE_MISMATCH)
  shlq(E,32)
2:
#endif
  bits(E,C)
  st(E,R,FU_KIND)
  st(B,R,FU_BASE)
  ld(A,P,FNDESC_FRAME)
  shrq(A,3)
  plus(A,B)
  plus(A,FUSE_CONTEXT_REGS)
  ld(B,R,FU_REGISTERS)
  cmp A,B
  ls 3f
  st(A,R,FU_REGISTERS)
3:
  cmp A,FUSE_MAX_REGS
  hi Lfuse_fail
  ld(A,P,FNDESC_CONSTS)
  jz(A,Lfuse_fail)
  ld(A,A,CODE_HDR_HANDLERS)
  jnz(A,Lfuse_fail)
  imm(A,0)
  st(A,R,FU_NFIX)
  st(A,R,FU_LAST)
  mov D,R
  mov E,R
  plus(D,FU_MAPS)
  plus(E,FU_JUMPS)
  jz(C,4f)
  plus(D,FUSE_CODE_BYTES)
  plus(E,FUSE_MAX_FIXES*8)
4:
  st(D,R,FU_MAP)
  st(E,R,FU_FIXES)
  ld(K,P,FNDESC_CODE_END)
  ld(P,P,FNDESC_CODE)
  jz(P,Lfuse_fail)
  st(P,R,FU_CODE)
  // No instruction starts at these units yet.
  mov A,K
  minus(A,P)
  cmp A,FUSE_CODE_BYTES
  hs Lfuse_fail
  plus(A,D)
  imm(B,65535)
5:
  st16(b,D,0)
  plus(D,2)
  cmp D,A
  ls 5b
  // The test of the parent is at the start of the whole code.
  cmp C,FUSE_BODY
  ne Lfuse_next
  ld16(a,P,6)
  cmp A,OP_SpreadGuard
  ne Lfuse_next
  plus(P,FUSE_GUARD_BYTES)

Lfuse_next:
  cmp P,K
  hs Lfuse_jumps
  mov A,J
  plus(A,FUSE_ROOM)
  cmp A,R
  hs Lfuse_fail
  invoke(Lfuse_position)
  ld16(a,P,0)
  cmp A,OP_COUNT
  hs Lfuse_fail
  addr(B,Lfuse_table)
  mov C,A
  shlq(C,1)
  plus(B,C)
  ld16(g,B,0)
  cmp A,OP_ClassFields
  eq Lfuse_skip_fields
  jz(G,Lfuse_fail)
  ld32(b,R,FU_KIND)
  jnz(B,2f)
  invoke(Lfuse_own)
  jz(A,Lfuse_next)
  jump 3f
2:
  mov C,G
  mask(C,FT_OWN)
  jz(C,22f)
  cmp A,OP_PushContext
  ne Lfuse_fail
22:
  cmp A,OP_Return
  eq Lfuse_leave
3:
  st(A,R,FU_LAST)
  cmp A,OP_NewTarget
  ne 4f
  st(A,R,FU_TARGET)
4:
  invoke(Lfuse_copy)
  jump Lfuse_next

// Lfuse_fields has copied the initializers that this code calls:
//   ClassFields; JmpIfNullish 1f; ... 1:
Lfuse_skip_fields:
  ld32(a,P,4)
  shlq(A,1)
  plus(P,A)
  plus(P,8)
  jump Lfuse_next

// A return continues behind the copied function.
Lfuse_leave:
  cmp B,FUSE_VALUE
  eq 2f
  // Only a plain return: a constructor can also replace its object.
  ld(B,R,FU_LAST)
  cmp B,OP_LdaUndefined
  ne Lfuse_fail
  st(A,R,FU_LAST)
  minus(J,2)
  // Another path cannot bring a value here.
  mov A,P
  ld(B,R,FU_CODE)
  minus(A,B)
  ld(B,R,FU_MAP)
  plus(B,A)
  imm(C,65535)
  st16(c,B,0)
1:
  plus(P,2)
  cmp P,K
  hs Lfuse_next
  imm(A,OP_Jmp)
  st16(a,J,0)
  mov A,K
  mov B,P
  invoke(Lfuse_fix)
  plus(J,6)
  jump Lfuse_next
2:
  // Leave out the return at the end of every function.
  mov A,K
  minus(A,P)
  cmp A,6
  ne 1b
  ld16(a,P,2)
  cmp A,OP_LdaUndefined
  ne 1b
  mov P,K
  jump Lfuse_next

// Point the copied jumps at their targets.
Lfuse_jumps:
  invoke(Lfuse_position)
  ld(C,R,FU_FIXES)
  ld(D,R,FU_NFIX)
  ld32(b,R,FU_KIND)
1:
  jz(D,5f)
  ld16(f,C,4)
  ld16(g,C,6)
  jnz(B,2f)
  // No jump enters or leaves the part up to super(...).
  ld(H,R,FU_CUT)
  cmp F,H
  hs 11f
  cmp G,H
  hs Lfuse_fail
  jump 2f
11:
  cmp G,H
  lo Lfuse_fail
2:
  ld(E,R,FU_MAP)
  shlq(G,1)
  plus(G,E)
  ld16(g,G,0)
  cmp G,FUSE_POSITIONS
  hs Lfuse_fail
  shlq(G,1)
  ld32(f,C,0)
  minus(G,F)
  minus(G,6)
  shrq(G,1)
  ld(E,R,FU_OUT)
  plus(F,E)
  st32(g,F,2)
  plus(C,8)
  minus(D,1)
  jump 1b
5:
  imm(D,FU_LEVEL_WORDS*8)
6:
  minus(D,8)
  take(F,G)
  mov E,R
  plus(E,D)
  st(F,E,0)
  cmp D,0
  ne 6b
  take(P,K)
  leave

// Map the source position P to the output position J.
// Clobbers: A, B, C
// Preserves: D, E, F, G, H, T, P, K, J, S, R
Lfuse_position:
  mov A,P
  ld(B,R,FU_CODE)
  minus(A,B)
  ld(B,R,FU_MAP)
  plus(B,A)
  mov C,J
  ld(A,R,FU_OUT)
  minus(C,A)
  shrq(C,1)
  cmp C,FUSE_POSITIONS
  hs Lfuse_fail
  st16(c,B,0)
  mov B,R
  plus(B,FU_LOG)
  ld32(a,B,LOG_COUNT)
  cmp A,FUSE_MAX_PLACES
  hs 1f
  plus(A,1)
  st32(a,B,LOG_COUNT)
  shlq(A,4)
  plus(B,A)
  shlq(C,1)
  st(C,B,LOG_ITEMS-16)
  ld(C,R,FU_FRAME)
  st32(c,B,LOG_ITEMS-4)
  mov A,P
  ld(C,R,FU_CODE)
  minus(A,C)
  st32(a,B,LOG_ITEMS-8)
1:
  ret

// Record a jump at J.
// In: A = source address of the target, B = source address of the jump
// Clobbers: A, B, C, D
// Preserves: E, F, G, H, T, P, K, J, S, R
Lfuse_fix:
  ld(C,R,FU_CODE)
  cmp A,C
  lo Lfuse_fail
  cmp A,K
  hi Lfuse_fail
  minus(A,C)
  shrq(A,1)
  minus(B,C)
  shrq(B,1)
  ld(C,R,FU_NFIX)
  cmp C,FUSE_MAX_FIXES
  hs Lfuse_fail
  mov D,C
  plus(C,1)
  st(C,R,FU_NFIX)
  shlq(D,3)
  ld(C,R,FU_FIXES)
  plus(D,C)
  st16(b,D,4)
  st16(a,D,6)
  mov A,J
  ld(B,R,FU_OUT)
  minus(A,B)
  st32(a,D,0)
  ret

// Recognize super(...), reads of this and returns of the constructor itself.
// In: A = opcode, G = its flags, P = source, J = output
// Out: A = 0 if the instruction is done, or unchanged
// Clobbers: B, C, D, E, F, H, T
// Preserves: G if A is not 0, K, S, R
Lfuse_own:
  ld(D,R,FU_STATE)
  ld(B,R,FU_REST)
  jnz(B,Lfuse_own_rest)
Lfuse_own_plain:
  cmp A,OP_Ldar
  eq Lfuse_own_load
  cmp A,OP_Return
  eq 4f
  cmp A,OP_CheckThis
  eq Lfuse_own_check
  cmp A,OP_SuperBase
  eq Lfuse_own_parent
  cmp A,OP_SuperNew
  eq Lfuse_own_super
  cmp A,OP_SuperSpread
  eq Lfuse_fail
  cmp D,FUSE_AFTER
  eq 9f
  // Other code could change the parent of a class before super reads it.
  mov B,G
  mask(B,FT_USER)
  jz(B,9f)
  // It also runs before anything reads the prototype of another new.target.
  st(B,R,FU_TARGET)
  // It could also change the iteration of arrays after the test.
  ld(B,R,FU_SPREAD)
  jnz(B,Lfuse_fail)
  cmp D,FUSE_BEFORE
  eq 2f
  // The parent is known now, but its own parent matters if it is fused.
  ld(B,R,FU_PARENT)
  ld(B,B,8)
  ld(B,B,FNDESC_FUSED)
  cmp B,4096
  negv 9f
  ld(B,R,FU_CHANGES)
  jnz(B,9f)
  imm(B,FUSE_CHANGES_LATE)
  jump 3f
2:
  imm(B,FUSE_CHANGES_EARLY)
3:
  st(B,R,FU_CHANGES)
  ret
4:
  ld(B,R,FU_PARENT)
  jz(B,9f)
  // A base class ignores a primitive result that a derived one rejects.
  cmp D,FUSE_AFTER
  ne Lfuse_fail
  ld(B,R,FU_LAST)
  cmp B,OP_LdaUndefined
  ne Lfuse_fail
  ld(B,R,FU_CHANGES)
  jz(B,9f)
  // The object of the slow path replaces the one of this frame:
  //   JmpFused 1f; Ldar this; Return; 1: Return
  imm(B,OP_JmpFused)
  st16(b,J,0)
  imm(B,3)
  st32(b,J,2)
  imm(B,OP_Ldar)
  st16(b,J,6)
  imm(B,FRAME_THIS/8)
  st16(b,J,8)
  imm(B,OP_Return)
  st16(b,J,10)
  plus(J,12)
9:
  ret

// This is an object behind super(...).
Lfuse_own_check:
  cmp D,FUSE_AFTER
  ne Lfuse_fail
  plus(P,2)
  imm(A,0)
  ret

Lfuse_early_super:
  entry
  invoke(Lfuse_read_parent)
  invoke(Lfuse_inside)
  leave

// SuperBase SUPER_PARENT; Star r. Others work in the copy.
Lfuse_own_parent:
  ld16(b,P,2)
  cmp B,SUPER_PARENT
  ne 9f
  cmp D,FUSE_BEFORE
  ne Lfuse_fail
  ld16(b,P,4)
  cmp B,OP_Star
  ne Lfuse_fail
  ld(A,R,FU_CHANGES)
  jnz(A,Lfuse_early_super)
Lfuse_inside:
  imm(A,FUSE_INSIDE)
  st(A,R,FU_STATE)
  imm(A,0)
  st(A,R,FU_ARGC)
  st(J,R,FU_ARGS_OUT)
  ld(A,R,FU_NFIX)
  st(A,R,FU_ARGS_FIX)
  plus(P,8)
  imm(A,0)
9:
  ret

// A derived constructor returns this. The fused one does so by itself.
Lfuse_own_load:
  ld(B,R,FU_PARENT)
  jz(B,1f)
  ld16(b,P,2)
  cmp B,FRAME_THIS/8
  ne 1f
  ld16(b,P,4)
  cmp B,OP_Return
  ne 1f
  cmp D,FUSE_AFTER
  ne Lfuse_fail
  imm(B,OP_LdaUndefined)
  st(B,R,FU_LAST)
  st16(b,J,0)
  plus(J,2)
  plus(P,4)
  imm(A,0)
1:
  ret

Lfuse_load_this:
  imm(A,OP_Ldar)
  st(A,R,FU_LAST)
  st16(a,J,0)
  imm(A,FRAME_THIS/8)
  st16(a,J,2)
  plus(J,4)
  imm(A,0)
  ret

// The same for a class that spreads its rest parameter, number B. It makes no
// arrays: the arguments before the spread go to registers of their own.
Lfuse_own_rest:
  imm(C,65536)
  minus(C,B)
  cmp A,OP_RestArgs
  ne 1f
  plus(P,8)
  imm(A,0)
  ret
1:
  cmp D,FUSE_INSIDE
  ne Lfuse_own_plain
  cmp A,OP_Ldar
  eq 3f
  cmp A,OP_LdaUndefined
  eq 5f
  cmp A,OP_Array
  eq 6f
  cmp A,OP_Binary
  ne Lfuse_own_plain
  // Append one argument.
  ld16(b,P,2)
  ld(E,R,FU_REST_ARRAY)
  cmp B,E
  ne Lfuse_fail
  ld(E,R,FU_ARGC)
  cmp E,FUSE_MAX_ARGS
  hs Lfuse_fail
  imm(B,OP_Star)
  st16(b,J,0)
  ld(F,R,FU_NEXT_BASE)
  plus(F,1)
  st(F,R,FU_NEXT_BASE)
  imm(B,65536)
  minus(B,F)
  st16(b,J,2)
  plus(J,4)
  mov F,E
  shlq(F,3)
  plus(F,R)
  st(B,F,FU_ARGS)
  plus(E,1)
  st(E,R,FU_ARGC)
  plus(P,6)
2:
  imm(A,0)
  ret
3:
  ld16(b,P,2)
  cmp B,C
  eq Lfuse_own_spread
  // An argument from a register.
  cmp B,32768
  lo Lfuse_own_plain
  ret
5:
  // The array starts with the spread.
  ld16(b,P,6)
  cmp B,OP_Ldar
  ne 9f
  ld16(b,P,8)
  cmp B,C
  ne 9f
  ld16(b,P,2)
  cmp B,OP_Star
  ne 9f
  plus(P,6)
  jump 2b
6:
  ld16(b,P,4)
  jnz(B,Lfuse_fail)
  ld16(b,P,6)
  cmp B,OP_Star
  ne Lfuse_fail
  ld16(b,P,8)
  st(B,R,FU_REST_ARRAY)
  plus(P,10)
  jump 2b
9:
  ret

// The spread has to be the last argument.
Lfuse_own_spread:
  entry
  ld16(b,P,4)
  cmp B,OP_SpreadAppend
  ne Lfuse_fail
  plus(P,8)
  ld16(b,P,0)
  cmp B,OP_Star
  ne 1f
  plus(P,4)
1:
  ld16(b,P,0)
  cmp B,OP_Ldar
  ne Lfuse_fail
  ld16(b,P,4)
  cmp B,OP_SuperSpread
  ne Lfuse_fail
  ld16(b,P,6+IC_SUPER)
  cmp B,OP_BindThis
  ne Lfuse_fail
  plus(P,10+IC_SUPER)
  // The parent gets as many parameters as it declares.
  ld(D,R,FU_ARGC)
  ld(E,R,FU_PARENT)
  ld(E,E,8)
  ld(E,E,FNDESC_NPARAMS)
  cmp E,FUSE_MAX_ARGS
  hi Lfuse_fail
  ld(G,R,FU_REST)
  minus(G,1)
2:
  cmp D,E
  hs 3f
  mov F,D
  shlq(F,3)
  plus(F,R)
  st(C,F,FU_ARGS)
  minus(C,1)
  plus(D,1)
  plus(G,1)
  jump 2b
3:
  st(D,R,FU_ARGC)
  st(G,R,FU_REST_COUNT)
  ld(A,R,FU_NEXT_BASE)
  plus(A,1)
  mask(A,-2)
  st(A,R,FU_NEXT_BASE)
  jump Lfuse_own_called

Lfuse_own_super:
  entry
  cmp D,FUSE_INSIDE
  ne Lfuse_fail
  ld16(c,P,4)
  cmp C,FUSE_MAX_ARGS
  hi Lfuse_fail
  st(C,R,FU_ARGC)
  ld16(b,P,2+IC_SUPER)
  cmp B,OP_BindThis
  ne Lfuse_fail
  // The arguments follow the frame, as for a call.
  ld16(b,P,2)
  minus(B,1)
  imm(D,0)
1:
  cmp D,C
  hs 2f
  mov E,D
  shlq(E,3)
  plus(E,R)
  mov F,B
  minus(F,D)
  st(F,E,FU_ARGS)
  plus(D,1)
  jump 1b
2:
  // Read the last arguments directly if they are only copies.
  ld(E,R,FU_ARGS_FIX)
  ld(F,R,FU_NFIX)
  cmp E,F
  ne 5f
  ld(D,R,FU_ARGS_OUT)
3:
  jz(C,5f)
  mov E,J
  minus(E,8)
  cmp E,D
  lo 5f
  mov F,C
  shlq(F,3)
  plus(F,R)
  ld16(a,E,0)
  cmp A,OP_Ldar
  ne 5f
  ld16(a,E,4)
  cmp A,OP_Star
  ne 5f
  ld16(a,E,6)
  ld(H,F,FU_ARGS-8)
  cmp A,H
  ne 5f
  ld16(a,E,2)
  cmp A,32768
  lo 5f
  st(A,F,FU_ARGS-8)
  mov J,E
  minus(C,1)
  jump 3b
5:
  plus(P,6+IC_SUPER)
Lfuse_own_called:
  imm(A,FUSE_AFTER)
  st(A,R,FU_STATE)
  mov A,P
  ld(B,R,FU_CODE)
  minus(A,B)
  shrq(A,1)
  st(A,R,FU_CUT)
  ld(A,R,FU_CHANGES)
  jz(A,51f)
  invoke(Lfuse_recheck)
51:
  invoke(Lfuse_super)
  imm(A,OP_Star)
  st(A,R,FU_LAST)
  // The value of super(...) is this. Most statements drop it.
  ld16(a,P,0)
  minus(A,OP_LdaUndefined)
  cmp A,OP_Ldar-OP_LdaUndefined
  ls 6f
  invoke(Lfuse_load_this)
6:
  imm(A,0)
  leave

// Copy the instruction at P and correct its operands.
// In: A = opcode, G = flags, P = source, J = output
// Out: P and J behind the instruction
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: K, S, R
Lfuse_copy:
  entry
  invoke(Lfuse_context)
  jz(A,99f)
#ifdef __aarch64__
  invoke(Lfuse_outer)
  jz(A,99f)
#endif
  addr(B,Lop_length)
  plus(B,A)
  byte(h,B,0)
  plus(H,2)
  imm(D,0)
1:
  mov E,P
  plus(E,D)
  ld16(b,E,0)
  mov E,J
  plus(E,D)
  st16(b,E,0)
  plus(D,2)
  cmp D,H
  lo 1b
  mov B,G
  mask(B,FT_ENV)
  jz(B,2f)
  ld(B,R,FU_KIND)
  shrq(B,32)
  jnz(B,Lfuse_fail)
2:
  mov B,G
  mask(B,FT_R1)
  jz(B,3f)
  ld16(a,P,2)
  invoke(Lfuse_register)
  st16(a,J,2)
3:
  mov B,G
  mask(B,FT_R2)
  jz(B,4f)
  ld16(a,P,4)
  invoke(Lfuse_register)
  st16(a,J,4)
4:
  mov B,G
  mask(B,FT_K1)
  jz(B,5f)
  ld16(a,P,2)
  invoke(Lfuse_constant)
  st16(a,J,2)
  ld16(b,P,0)
  cmp B,OP_DefinePrivate
  ne 5f
  // The fields of the parent come first.
  ld16(b,P,4)
  invoke(Lfuse_private_entry)
5:
  mov B,G
  mask(B,FT_K2)
  jz(B,6f)
  ld16(a,P,4)
  invoke(Lfuse_constant)
  st16(a,J,4)
6:
  mov B,G
  mask(B,FT_JUMP)
  jz(B,7f)
  ld32(a,P,2)
  // Sign-extend the distance in units.
  shlq(A,32)
#ifdef __aarch64__
  asr A,A,31
#else
  sar A,31
#endif
  plus(A,P)
  plus(A,6)
  mov B,P
  invoke(Lfuse_fix)
7:
  mov B,G
  mask(B,FT_CLEAR+FT_SET)
  jz(B,9f)
  // The copy learns its own caches.
  mov C,H
  mask(B,FT_SET)
  jz(B,8f)
  imm(C,2+IC_SET-8)
8:
  imm(A,0)
  imm(D,6)
81:
  cmp D,C
  hs 82f
  mov E,J
  plus(E,D)
  st16(a,E,0)
  plus(D,2)
  jump 81b
82:
  mov B,G
  mask(B,FT_JUMP)
  jz(B,84f)
  imm(A,JIT_LOOP_THRESHOLD)
  st32(a,J,6)
84:
  mov B,G
  mask(B,FT_K2)
  jz(B,9f)
  mov B,G
  mask(B,FT_SET)
  imm(A,OP_GetNamed)
  jz(B,83f)
  imm(A,0)
  st32(a,J,2+IC_SET-4)
  imm(A,OP_SetNamed)
83:
  st16(a,J,0)
9:
  plus(P,H)
  plus(J,H)
99:
  leave

// The context of an inlined function stays in a register, so the frame keeps
// its own. Its parent is a constant.
// In: A = opcode, P = source, J = output, R = state
// Out: A = 0 if the instruction is done, or unchanged
// Clobbers: B, C, D, E
// Preserves: F, G, H, T, K, S, R
Lfuse_context:
  ld32(b,R,FU_KIND)
  jz(B,7f)
  ld32(b,R,FU_KIND+4)
  cmp A,OP_PushContext
  eq 2f
  cmp A,OP_Closure
  eq 3f
  mask(B,FUSE_PUSHED)
  jz(B,6f)
  imm(C,OP_LdaIn)
  cmp A,OP_LdaContext
  eq 1f
  imm(C,OP_StaIn)
  cmp A,OP_StaContext
  ne 9f
1:
  entry
  ld16(d,P,2)
  jnz(D,11f)
  st16(c,J,0)
  invoke(Lfuse_context_register)
  st16(b,J,2)
  ld16(b,P,4)
  st16(b,J,4)
  plus(J,6)
  jump 12f
11:
  // The frame or the closure has the outer contexts.
  ld32(d,P,2)
  minus(D,1)
  ld(B,R,FU_CLOSURE)
#ifdef __aarch64__
  jz(B,13f)
  invoke(Lfuse_outer_access)
  jump 12f
13:
#else
  jnz(B,Lfuse_fail)
#endif
  ld(B,R,FU_DEPTH)
14:
  plus(D,B)
  st16(a,J,0)
  st32(d,J,2)
  plus(J,6)
12:
  plus(P,6)
  jump 82f
2:
  entry
  mask(B,FUSE_PUSHED)
  jnz(B,Lfuse_fail)
  ld16(c,P,2)
  invoke(Lfuse_new_context)
  ld32(b,R,FU_KIND+4)
  imm(C,FUSE_PUSHED)
  bits(B,C)
  st32(b,R,FU_KIND+4)
  plus(P,4)
  jump 82f
3:
  mask(B,FUSE_PUSHED)
  jnz(B,4f)
  ld(B,R,FU_CLOSURE)
  jnz(B,31f)
  ld(B,R,FU_DEPTH)
  jz(B,9f)
31:
  entry
  imm(C,0)
  invoke(Lfuse_new_context)
  jump 5f
4:
  entry
5:
  imm(A,OP_ClosureIn)
  st16(a,J,0)
  invoke(Lfuse_context_register)
  st16(b,J,2)
  ld(A,P,2)
  st(A,J,4)
  plus(J,12)
  plus(P,10)
82:
  imm(A,0)
  leave
6:
  // The context of the class is behind the one of the frame.
  ld(B,R,FU_CLOSURE)
  jnz(B,9f)
  mov B,G
  mask(B,FT_ENV)
  jz(B,9f)
  ld(B,R,FU_DEPTH)
  jz(B,9f)
  entry
  ld32(d,P,2)
  jump 14b
7:
  cmp A,OP_PushContext
  ne 9f
  imm(B,1)
  st(B,R,FU_DEPTH)
9:
  ret

// The register of the context of an inlined function.
// In: R = state
// Out: B = operand
// Clobbers: D
// Preserves: all others
Lfuse_context_register:
  imm(B,65535)
  ld(D,R,FU_BASE)
  minus(B,D)
  ld(D,R,FU_DESC)
  ld(D,D,FNDESC_NPARAMS)
  minus(B,D)
  ret

// Make a context for an inlined function, or load the one of its closure.
// In: C = slots or 0, J = output, R = state
// Out: J behind the code
// Clobbers: A, B, C, D, E
// Preserves: F, G, H, T, P, K, S, R
Lfuse_new_context:
  entry
  keep(C,C)
  ld(A,R,FU_CLOSURE)
  jnz(A,1f)
  ld(A,R,FU_SELF)
1:
  ld(B,A,32)
  invoke(Lfuse_live_constant)
  take(C,D)
  imm(B,OP_NewContext)
  st16(b,J,0)
  st16(a,J,2)
  st16(c,J,4)
  plus(J,6)
  invoke(Lfuse_context_register)
  imm(A,OP_Star)
  invoke(Lfuse_emit)
  leave

#ifdef __aarch64__
// Copy an instruction that uses the context of a parent.
// In: A = opcode, G = flags, P = source, J = output
// Out: A = 0 if the instruction is done, or unchanged
// Clobbers: B, C, D, E, x9
// Preserves: F, G, H, T, K, S, R
Lfuse_outer:
  tbz w6,5,9f                // FT_ENV
  ldr x1,[R,FU_CLOSURE]
  cbz x1,9f
  entry
  ldur w3,[P,2]
  bl Lfuse_outer_access
  add P,P,6
  mov x0,0
  leave
9:
  ret

// In: A = OP_LdaContext or OP_StaContext, B = raw closure,
//     w3 = depth from its context and slot, J = output, R = state
// Out: J behind the instruction
// Clobbers: A, B, C, D, E, x9
// Preserves: F, G, H, T, P, K, S, R
Lfuse_outer_access:
  mov w9,OP_LdaOuter
  cmp w0,OP_LdaContext
  b.EQ 1f
  mov w9,OP_StaOuter
  cmp w0,OP_StaContext
  b.NE Lfuse_fail
1:
  strh w9,[J],2
  entry
  keep(D,D)
  orr x1,x1,FUNCTION_TAG
  bl Lfuse_live_constant
  take(D,E)
  strh w0,[J],2
  str w3,[J],4
  leave
#endif

// In: A = register operand, G = flags
// Out: A = register in the fused frame
// Clobbers: B, C, D, E
// Preserves: F, G, H, T, P, K, J, S, R
Lfuse_register:
  ld32(d,R,FU_KIND)
  cmp A,32768
  hs 1f
  // Only this and, in the constructor itself, the callee keep their meaning.
  cmp A,FRAME_THIS/8
  eq 9f
  cmp A,FRAME_CALLEE/8
  ne Lfuse_fail
  jnz(D,Lfuse_fail)
9:
  ret
1:
  jnz(D,10f)
  ld(C,R,FU_REST)
  jz(C,2f)
  // The new parameters move the other registers.
  imm(B,65536)
  minus(B,A)
  cmp B,C
  lo 9b
  eq Lfuse_fail
  ld(B,R,FU_REST_SHIFT)
  minus(A,B)
  ret
10:
  cmp D,FUSE_BODY
  ne 2f
  imm(B,65536)
  minus(B,A)
  ld(C,R,FU_ARGC)
  cmp C,-1
  eq 2f
  cmp B,C
  hi 2f
  ld(C,R,FU_DESC)
  ld(C,C,FNDESC_NPARAMS)
  cmp B,C
  hi 2f
  shlq(B,3)
  plus(B,R)
  ld(B,B,FU_ARGS-8)
  jz(B,2f)
  mov C,G
  mask(C,FT_RANGE)
  jnz(C,Lfuse_fail)
  mov A,B
  ret
2:
  ld(B,R,FU_BASE)
  jz(D,3f)
  // The context is behind the parameters.
  ld(C,R,FU_DESC)
  ld(C,C,FNDESC_NPARAMS)
  imm(E,65536)
  minus(E,A)
  cmp E,C
  ls 3f
  plus(B,FUSE_CONTEXT_REGS)
3:
  minus(A,B)
  ret

// In: A = constant index of the current function
// Out: A = index in the fused function
// Clobbers: B, C, D, E
// Preserves: F, G, H, T, P, K, J, S, R
Lfuse_constant:
  ld(B,R,FU_DESC)
  ld(B,B,FNDESC_CONSTS)
  shlq(A,3)
  plus(B,A)
  ld(B,B,0)
// The same for the value in B.
Lfuse_constant_value:
  ld(C,R,FU_NCONST)
  mov D,R
  plus(D,FU_CONSTS)
  imm(A,0)
1:
  cmp A,C
  eq 2f
  ld(E,D,0)
  cmp E,B
  eq 3f
  plus(D,8)
  plus(A,1)
  jump 1b
2:
  cmp C,FUSE_MAX_CONSTS
  hs Lfuse_fail
  st(B,D,0)
  plus(C,1)
  st(C,R,FU_NCONST)
3:
  ret

// Write the descriptor and the constants of the fused code.
// In: J = end of the code, R = state
// Out: P = closure, D = its descriptor, H = the new one
// Clobbers: A, B, C, E, F, G, T, K
// Preserves: J, S, R
Lfuse_build:
  entry
  ld(P,R,FU_SELF)
  ld(D,P,8)
  fuse_cursor H
  ld(H,H,0)
  // The places, the header and the constants follow the code.
  keep(D,H)
  mov C,J
  plus(C,7)
  mask(C,-8)
  mov B,R
  minus(B,C)
  mov A,R
  plus(A,FU_LOG)
  mov D,J
  ld(E,R,FU_OUT)
  minus(D,E)
  mov K,C
  system(js_fuse_places)
  jz(A,Lfuse_fail)
  plus(K,A)
  take(D,H)
  mov A,K
  ld(B,R,FU_NCONST)
  shlq(B,3)
  plus(A,B)
  plus(A,CODE_HDR_SIZE)
  cmp A,R
  hs Lfuse_fail
  keep(A,D)
  mov C,D
  mov E,H
  imm(F,FNDESC_SIZE/8)
1:
  ld(G,C,0)
  st(G,E,0)
  plus(C,8)
  plus(E,8)
  minus(F,1)
  jnz(F,1b)
  st(D,H,FNDESC_FUSED)
  imm(A,0)
  st(A,H,FNDESC_JIT)
  st(A,H,FNDESC_DEOPTS)
#ifdef __aarch64__
  str wzr,[H,FNDESC_WORK]
#else
  st(A,H,FNDESC_DIRECT)
#endif
  mov C,K
  plus(K,CODE_HDR_SIZE)
1:
  st(A,C,0)
  plus(C,8)
  cmp C,K
  lo 1b
  // Only the constructor itself can read super here.
  ld(B,H,FNDESC_CONSTS)
  ld(B,B,CODE_HDR_HOME)
  jz(B,11f)
  ld(C,R,FU_REST_SHIFT)
  minus(B,C)
  st(B,K,CODE_HDR_HOME)
11:
  imm(A,JIT_CALL_THRESHOLD)
  st(A,H,FNDESC_COUNTER)
  ld(A,H,FLAGS)
  mask(A,DEFAULT_CTOR)
  jz(A,2f)
  // A default constructor takes the parameters of its parent.
  ld(C,R,FU_PARENT)
  ld(C,C,8)
  ld(A,C,FNDESC_NPARAMS)
  st(A,H,FNDESC_NPARAMS)
  ld(B,C,ARITY)
  st(B,H,ARITY)
  jump 21f
2:
  ld(A,R,FU_REST)
  jz(A,22f)
  ld(A,R,FU_REST_COUNT)
  st(A,H,FNDESC_NPARAMS)
21:
  // Active frames find new.target from the size, so it cannot change.
  shlq(A,3)
  plus(A,FIRST_SLOT+16)
  ld(B,H,FRAME_SIZE)
  cmp A,B
  hi Lfuse_fail
22:
  ld(A,R,FU_REGISTERS)
  shlq(A,3)
  plus(A,15)
  mask(A,-16)
  st(A,H,FNDESC_FRAME)
  ld(A,R,FU_OUT)
  st(A,H,FNDESC_CODE)
  st(J,H,FNDESC_CODE_END)
  st(H,K,CODE_HDR_DESC)
  st(A,K,CODE_HDR_CODE)
  st(K,H,FNDESC_CONSTS)
  ld(B,R,FU_NCONST)
  mov C,R
  plus(C,FU_CONSTS)
3:
  jz(B,4f)
  ld(A,C,0)
  st(A,K,0)
  plus(C,8)
  plus(K,8)
  minus(B,1)
  jump 3b
4:
  take(A,D)
  fuse_cursor B
  st(A,B,0)
  leave

// Give the fused code to the class.
// In: J = end of the code, R = state
// Clobbers: A, B, C, D, E, F, G, H, T, P, K
// Preserves: S, R
Lfuse_install:
  entry
  invoke(Lfuse_build)
  imm(A,0)
  st(A,H,FNDESC_SUPER)
  ld(A,H,FLAGS)
  imm32 B,DERIVED+DEFAULT_CTOR+TARGET_FLAGS
  bits(A,B)
  xorq(A,B)
  ld(B,R,FU_TARGET)
  jz(B,1f)
  imm32 B,FUSED_TARGET
  bits(A,B)
1:
  st(A,H,FLAGS)
  // The next closure of the same class can also be fused.
  imm(A,0)
  st(A,D,FNDESC_FUSED)
  record_cell B,FUSE_RECORD
  ld(A,P,INSTANCE_LIST)
  st(A,B,FUSE_LIST)
  imm(A,0)
  st(A,B,FUSE_CHILDREN)
  st(B,P,INSTANCE_LIST)
  st(H,P,8)
  // A parent that is fused too has to know this class.
  ld(C,R,FU_PARENT)
  jz(C,5f)
  ld(D,C,8)
  ld(D,D,FNDESC_FUSED)
  cmp D,4096
  negv 5f
  record_cell B,FUSE_RECORD
  ld(C,C,INSTANCE_LIST)
  ld(A,C,FUSE_CHILDREN)
  st(A,B,0)
  st(P,B,8)
  st(B,C,FUSE_CHILDREN)
5:
  forget_descriptors C,D
  leave

// An object gets another prototype. Undo what depends on the parent of a
// class.
// In: A = object, B = the same, raw
// Clobbers: C, D, F, G, H, T
// Preserves: A, B, E, P, K, J, S, R
Lunfuse_object:
  imm(C,FnTag)
  cmp A,C
  lo 9f
  // The function can belong to another realm.
  ld(C,S,REALM_ROOT)
1:
  mov D,B
  minus(D,C)
  cmp D,SCRIPT_SIZE
  lo 2f
  ld(C,C,REALM_NEXT)
  jnz(C,1b)
  ret
2:
  ld(D,B,8)
  mov F,D
  minus(F,C)
  cmp F,SCRIPT_SIZE
  hs 9f
  ld(F,D,FLAGS)
  mask(F,IS_CLASS)
  jz(F,9f)
  ld(D,D,FNDESC_FUSED)
  cmp D,4096
  negv 9f
  entry
  keep(A,B)
  keep(E,E)
  mov A,B
  invoke(Lunfuse)
  take(E,F)
  take(A,B)
  leave
9:
  ret

// In: A = raw closure of a fused class
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lunfuse:
  entry
  mov R,A
  ld(D,R,8)
  ld(C,D,FNDESC_FUSED)
  // One that changes its parent once can do so again.
  imm(A,-1)
  st(A,C,FNDESC_FUSED)
  ld(D,D,FNDESC_CONSTS)
  st(A,D,CODE_HDR_UNFUSED)
  st(C,R,8)
  ld(B,R,INSTANCE_LIST)
  ld(A,B,FUSE_LIST)
  st(A,R,INSTANCE_LIST)
  ld(B,B,FUSE_CHILDREN)
  // Machine code depends on the class for its fused body and on the prototype
  // of the instances.
  keep(B,B)
  invalidate_prototype R
  take(B,F)
  addr(C,Lproto_key)
  ld(D,R,OBJ_HEAD)
1:
  jz(D,3f)
  ld(A,D,PROP_KEY)
  cmp A,C
  eq 2f
  ld(D,D,PROP_NEXT)
  jump 1b
2:
  ld(D,D,PROP_VALUE)
  untag D
  keep(B,B)
  invalidate_prototype D
  take(B,F)
3:
  jz(B,5f)
  ld(A,B,8)
  ld(B,B,0)
  // A subclass can have left on its own.
  ld(C,A,8)
  ld(C,C,FNDESC_FUSED)
  cmp C,4096
  negv 3b
  keep(B,B)
  invoke(Lunfuse)
  take(B,F)
  jump 3b
5:
  // The constructor cache only has classes that make their objects directly.
  forget_descriptors C,D
  leave

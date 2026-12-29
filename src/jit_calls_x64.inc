// Calls stage their argument pairs below the native continuation.
Ljit_call:
  entry
  add J,2
  mov [S+INTERP_PC],J
  movsx T,word ptr [J]
  lea G,[K+T*8]
  movzx eax,word ptr [J+2]
#ifndef LJS_VM_NOOPT
  // A leaf can use the receiver and argument slots at the call site.
  cmp word ptr [J-2],OP_Call
  jne Ljit_construct
  jit_callee [G+FRAME_CALLEE],8f,Ljit_native
  mov F,[E+FNDESC_JIT]
  test F,F
  jz 8f
  test byte ptr [E+FNDESC_DIRECT],1
  jnz Ljit_local
  mov T,[E+FNDESC_DIRECT]
  and T,-3
  cmp F,T
  jne 8f
  cmp A,[E+FNDESC_NPARAMS]
  jb 8f
  // Cache only immutable script descriptors. Eval code can be reclaimed.
  cmp E,[S+HEAP_START]
  jae Ljit_call_leaf
  // A cache hit reaching here already failed an optimized guard.
  cmp [J+4],E
  je Ljit_stage
  mov [J+4],E
Ljit_call_leaf:
  keep(K,A)
  mov K,G
  mov D,1
  add F,2
  call F
  mov G,K
  take(K,B)
  test A,A
  jz 9f
  mov A,R
  add SP,8
  ret
9:
  mov A,B
8:
#endif
Ljit_stage:
  mov H,A
  shl H,4
  neg H
  lea H,[SP+H+TAIL_SPACE]
  cmp H,BP
  jb Ljit_stage_deep
Ljit_stage_ready:
  cmp word ptr [J-2],OP_Array
  je 2f
  mov H,Tag
  cmp word ptr [J-2],OP_New
  je 1f
  mov H,[G+FRAME_THIS]
1:
  push H
  push qword ptr [G+FRAME_CALLEE]
  sub G,8
2:
  mov F,-8
Ljit_stage_slots:
  mov D,SP
  mov H,A
3:
  test H,H
  jz 4f
  mov B,[G]
  keep(B,B)
  add G,F
  dec H
  jmp 3b
4:
  mov B,SP
  cmp word ptr [J-2],OP_Array
  je 5f
  cmp word ptr [J-2],OP_New
  je 6f
  cmp word ptr [J-2],OP_SpreadNew
  je 6f
  cmp word ptr [J-2],OP_SuperNew
  jae 8f
  call Ldispatch
  jmp 7f
5:
  mov C,ArrayOf
  call Lunary
  jmp 7f
8:
  call Lsuper_new
  jmp 7f
6:
  call Lconstruct
7:
  mov D,[K+FRAME_SP]
  lea SP,[D-16]
  pop R
  ret

// Call with the arguments of an array.
// In: J = OP_SpreadCall or OP_SpreadNew, R = array
// Out: A = result
Ljit_spread:
  entry
  add J,2
  mov [S+INTERP_PC],J
  movsx T,word ptr [J]
  mov B,[K+T*8]
  mov H,Tag
  cmp word ptr [J-2],OP_SpreadNew
  je 1f
  movsx T,word ptr [J+2]
  mov H,[K+T*8]
1:
  mov G,R
  untag G
  mov A,[G]
  mov G,[G+16]
  mov F,8
// In: A = argument count, B = callee, H = this, G = first argument,
//     F = distance to the next one, J = operands of the instruction
Ljit_stage_pair:
  mov T,A
  shl T,4
  neg T
  lea T,[SP+T+CALL_BUDGET-16]
  cmp T,BP
  jb Lcall_overflow
  push H
  push B
  jmp Ljit_stage_slots

Ljit_stage_deep:
  add H,CALL_BUDGET-TAIL_SPACE
  cmp H,BP
  jb Lcall_overflow
  cmp word ptr [J-2],OP_Call
  jne Ljit_stage_ready
  lea T,[J+12]
  call Linterp_replaceable
  jne Ljit_stage_ready
  mov SP,[K+FRAME_SP]
  mov F,-8
  mov C,OP_TailEval
  jmp Linterp_call_frame

#ifndef LJS_VM_NOOPT
Ljit_construct:
  cmp word ptr [J-2],OP_Array
  je 1f
  mov T,Tag+ArrayCtor
  cmp T,[G+FRAME_CALLEE]
  jne Ljit_new
1:
  test A,A
  jnz Ljit_stage
Ljit_empty:
  // Reserve space for the first four appends in the same cell.
  mov B,64
  reserve_cell 1f,KIND_OBJECT
2:
  lea D,[C+32]
  mov qword ptr [C],0
  mov qword ptr [C+8],4
  mov [C+16],D
  mov qword ptr [C+24],0
  tag_array A,C
  leave
1:
  reserve KIND_OBJECT
  jmp 2b

// A plain local constructor uses the same frame as a direct call.
// Keep the fresh receiver across the call for a primitive return.
Ljit_new:
  jit_callee [G+FRAME_CALLEE],Ljit_stage,,4f
3:
  test qword ptr [E+FLAGS],DERIVED
  jnz Ljit_new_derived
  // Object code can run the constructor before it has its own code.
  test qword ptr [E+FLAGS],NEED_ARGS
  jnz 7f
  cmp E,[S+HEAP_START]
  jae 1f
  mov T,E
  sub T,S
  mov [J+4],edi
1:
  test byte ptr [E+FNDESC_DIRECT],1
  jz Ljit_stage
  test qword ptr [E+FLAGS],METHOD+LEXICAL+GENERATOR+RETURNS_CALL
  jnz Ljit_stage
  cmp A,[E+FNDESC_NPARAMS]
  jne Ljit_stage
  lea T,[A*8]
  cmp [E+FNDESC_FRAME],T
  jb Ljit_stage
  lea T,[rip+Lproto_key]
  mov C,B
1:
  mov C,[C]
  test C,C
  jz Ljit_stage
  cmp [C+8],T
  jne 1b
  // The prototype of a class is read-only.
  test qword ptr [C+24],~WRITABLE
  jnz Ljit_stage
  mov H,[C+16]
  mov F,ObjTag
  xor F,H
  sub F,S
  cmp F,SCRIPT_SIZE
  jae Ljit_stage
  fresh_layout H
  mov F,D
  reserve_cell Ljit_stage,KIND_OBJECT
  mov qword ptr [C],0
  mov [C+8],F
  mov [C+PROTO],H
  mov qword ptr [C+NONEXT],0
  tag_object F,C
  mov B,[G+FRAME_CALLEE]
  untag B
  keep(F,R)
  call 2f
  take(F,R)
  mov T,ArrTag
  cmp A,T
  jae 1f
  // A built-in function is an object below ArrTag.
  call Lcallable
  cmovne A,F
1:
  leave
2:
  entry
  mov H,[E+FNDESC_FRAME]
  jmp Ljit_local_frame
4:
  // A base class starts like a function.
  lea T,[rip+Linterp_class_enter]
  cmp [E+ENTRY_PC],T
  je 3b
  jmp Ljit_stage
7:
  call Lflow_learn
  jmp Ljit_stage

// Check the resolved function, so that aliases and replacements behave like named calls.
Ljit_native:
  mov C,[G+FRAME_CALLEE]
  mov T,Tag+NativeCall
  cmp C,T
  je Ljit_native_call
  call Lnative_try
  jc Ljit_stage
  leave

// f.call(receiver, ...). Move the pair of the call down by one slot, over the
// first argument. The slot below the pair is free. Call f from there.
Ljit_native_call:
  test A,A
  jz Ljit_stage
  mov T,[G-8]
  mov [G],T
  sub G,8
  dec A
  jit_callee [G+FRAME_CALLEE],Ljit_stage
  mov F,[E+FNDESC_JIT]
  test F,F
  jz Ljit_stage
  test byte ptr [E+FNDESC_DIRECT],1
  jnz Ljit_local_ready
  mov T,[E+FNDESC_DIRECT]
  and T,-3
  cmp F,T
  jne Ljit_stage
  cmp A,[E+FNDESC_NPARAMS]
  jb Ljit_stage
  jmp Ljit_call_leaf

// Additional numeric inputs may reside on different receivers.
// A failed field guard feeds the normal numeric exit.
Ljit_read_field:
  push R
  keep(T,D)
  interp_field 1f,1,1f
  mov A,R
  jmp 2f
1:
  mov A,Tag
2:
  take(T,D)
  pop R
  ret

// A wrapper can forward a single push or pop without a call frame.
// Resolve the current property before committing the only effect.
Ljit_array_forward:
  push R
  interp_other_field 1f,1
  test dword ptr [C+ARR_CAPACITY],INT_ELEMENTS+FROZEN_FLAG+LENGTH_LOCK+SEALED_FLAG
  jnz 1f
  mov H,[C]
  mov B,[C+16]
  test wg,wg
  jz 2f
  mov T,Tag+ArrayMethods
  cmp R,T
  jne 1f
  mov dt,[C+ARR_CAPACITY]
  and dt,SEALED_FLAG-1
  cmp H,T
  jae 1f
  cmp qword ptr [S+INDEXED_PROTO],0
  jne 1f
  mov A,[K-8]
  mov T,Tag
  cmp A,T
  jb 4f
  and dword ptr [C+ARR_CAPACITY],~DOUBLE_ELEMENTS
4:
  mov [B+H*8],A
  inc H
  mov [C],H
  mov R,H
  to_double R
  jmp 3f
1:
  pop R
  xor eax,eax
  ret
2:
  mov T,Tag+ArrayMethods+2
  cmp R,T
  jne 1b
  mov R,Tag
  test H,H
  jz 3f
  dec H
  mov R,[B+H*8]
  mov T,Tag+ArrayHole
  cmp R,T
  je 1b
  mov [B+H*8],T
  mov [C],H
3:
  test G,256
  jz 4f
  mov R,Tag
4:
  add SP,8
  mov eax,1
  ret

// A forwarding method can call a guarded leaf in its caller's slots.
// The exact entry comparison excludes another forwarder, including
// recursive calls. On a miss restore the original call unchanged.
// B = operands of the lookup, H = constants of the function they are in.
Ljit_invoke_this:
  keep(H,R)
  xor F,F
  xor G,G
  mov C,[K+FRAME_THIS]
  jmp Ljit_resolve
Ljit_forward:
  keep(H,R)
  mov F,C
Ljit_resolve:
  interp_field 3f,1,6f
4:
  pop H
  jit_callee R,1f
  mov A,[E+FNDESC_JIT]
  test A,A
  jz 1f
  cmp A,[E+FNDESC_DIRECT]
  jne 1f
  cmp G,[E+FNDESC_NPARAMS]
  jb 1f
  mov D,1
  add A,2
  test F,F
  jz 2f
  push qword ptr [K+FRAME_THIS]
  mov [K+FRAME_THIS],F
  call A
  pop qword ptr [K+FRAME_THIS]
  test A,A
  jz 1f
  add SP,8
  ret
6:
  pop H
1:
  pop R
  xor eax,eax
  ret
2:
  add SP,8
  jmp A
3:
  mov T,[SP]
  keep(F,G)
  mov F,T
  mov D,ObjTag
  or C,D
  call Lfield_other
  take(F,G)
  jne 6b
  mov R,A
  jmp 4b

// An ordinary local callee needs no separate dispatch environment.
// Copy its arguments once, keeping the interpreter's handler layout.
Ljit_local:
  // The fast path of the call site relies on enough arguments.
  cmp A,[E+FNDESC_NPARAMS]
  jb Ljit_stage
  cmp E,[S+HEAP_START]
  jae 1f
  mov [J+4],E
1:
Ljit_local_ready:
  cmp A,[E+FNDESC_NPARAMS]
  jne Ljit_stage
  mov F,[G+FRAME_THIS]
  mov T,[E+FLAGS]
  test T,IS_CLASS
  jnz Ljit_stage
  test T,LEXICAL
  jnz 2f
  test T,STRICT_FN
  jnz 1f
  cmp dword ptr [G+FRAME_THIS+4],ArrTag>>32
  jae 1f
  movabs T,-Tag
  add T,F
  cmp T,1
  ja Ljit_stage
  mov F,[S+ROOT_ENV+RECEIVER]
  jmp 1f
2:
  mov F,[B+32]
  mov F,[F+RECEIVER]
1:
  mov H,[E+FNDESC_FRAME]
  lea T,[A*8]
  cmp H,T
  jb Ljit_stage
  test dword ptr [E+FLAGS],RETURNS_CALL
  jz Ljit_local_frame
  // Below TAIL_SPACE its tail calls need a dispatch frame.
  lea T,[SP+TAIL_SPACE-TAIL_MARGIN]
  sub T,H
  cmp T,BP
  jb Ljit_stage
Ljit_local_frame:
  lea T,[SP+CALL_BUDGET-160]
  sub T,H
  cmp T,BP
  jb Lcall_overflow
  interrupted Linterrupted
  mov C,FnTag
  or C,B
  mov D,A
  keep(K,J)
  keep(K,J)
  addr(A,Linterp_caught)
  protect
  sub SP,80
  mov T,SP
  sub SP,H
  mov [T+FRAME_CALLEE],C
  untag C
  mov C,[C+32]
  mov [T+FRAME_CONTEXT],C
  mov [T+FRAME_THIS],F
  mov A,Tag
  mov [T+FRAME_ARGS],A
  mov [T+FRAME_CALLER],K
  mov [T+FRAME_RETURN],G
  mov [T+FRAME_BCP],R
  mov [T+FRAME_ARGC],D
  mov [T+FRAME_SP],SP
  mov A,[E+FNDESC_CONSTS]
  mov [T+FRAME_CONSTS],A
  mov K,T
  mov [S+INTERP_TOP],K
  mov J,[E+FNDESC_CODE]
  neg D
  jz Ljit_function
1:
  mov B,[G+D*8]
  mov [K+D*8],B
  inc D
  jnz 1b
  jmp Ljit_function
#endif

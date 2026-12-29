// Mark of the callee in the cache of a call that passes fewer arguments than
// it has parameters. Only the object tier reads such a callee. The leaf at the
// call site would take other slots for the missing arguments.
#define CALL_SHORT 1

// Bytes from K to the arguments of SaveArgs in frames that Ldispatch did not
// make: the frame, its handler record, the return address and a saved SP
#define FRAME_LINK 192

// Out: H = size of a frame of descriptor E with A arguments, see Linterp_run
// Clobbers: flags
.macro local_frame_size
  lea H,[A*8+15]
  and H,-16
  cmp H,[E+FNDESC_FRAME]
  cmovb H,[E+FNDESC_FRAME]
.endm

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
  cmp A,[E+FNDESC_NPARAMS]
  jb Ljit_call_short
  test byte ptr [E+FNDESC_DIRECT],1
  jnz Ljit_local
  mov T,[E+FNDESC_DIRECT]
  and T,-3
  cmp F,T
  jne 8f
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
  mov T,[K+FRAME_SP]
  lea SP,[T-16]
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
  reserve_cell 1f
2:
  lea D,[C+32]
  mov qword ptr [C],0
  mov qword ptr [C+8],4
  mov [C+16],D
  mov qword ptr [C+24],0
  tag_array A,C
  leave
1:
  call Lreserve
  jmp 2b

// A plain local constructor uses the same frame as a direct call.
// Keep the fresh receiver across the call for a primitive return.
Ljit_new:
  jit_callee [G+FRAME_CALLEE],Ljit_stage,,4f
3:
  test qword ptr [E+FLAGS],DERIVED
  jnz Ljit_new_derived
  test qword ptr [E+FLAGS],NEED_ARGS
  jnz 7f
  // Object code can run the constructor before it has its own code.
  cmp E,[S+HEAP_START]
  jae Ljit_new_direct
  mov T,E
  sub T,S
  mov [J+4],edi
Ljit_new_direct:
  test byte ptr [E+FNDESC_DIRECT],1
  jz Ljit_stage
  test qword ptr [E+FLAGS],METHOD+LEXICAL+GENERATOR+RETURNS_CALL
  jnz Ljit_stage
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
  reserve_cell Ljit_stage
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
  local_frame_size
  jmp Ljit_local_frame
4:
  // A base class starts like a function.
  lea T,[rip+Linterp_class_enter]
  cmp [E+ENTRY_PC],T
  je 3b
  jmp Ljit_stage
7:
  call Lflow_learn
  jmp Ljit_new_direct

// Guard the resolved builtin, so aliases and replacements behave the
// same as named calls. One argument already occupies the expected slot.
Ljit_native:
  mov C,[G+FRAME_CALLEE]
  mov T,Tag
  sub C,T
  cmp C,NativeCall
  je Ljit_native_call
  cmp C,NativeApply
  je Ljit_native_apply
  cmp C,NativeRef+RefApply
  je Ljit_native_reflect
  cmp A,2
  je Ljit_native_pair
  cmp A,1
  jne 1f
  cmp C,ArrayMethods
  je 2f
  cmp C,StringMethods+1 // charCodeAt
  je 4f
  cmp C,ArrayMethods+11
  je 2f
  cmp C,NativeRef+Big
  je Ljit_native_bigint
  cmp C,NativeRef+ToNumber
  je Ljit_native_number
  sub C,NativeRef
  lea B,[C-Abs]
  cmp B,Exp-Abs
  jbe 3f
  lea B,[C-MathBase-7]
  cmp B,Clz32-MathBase-7
  ja Ljit_stage
3:
  mov B,[G-8]
  cmp B,T
  jae Ljit_stage
  mov A,B
  call Lmath_number
  leave
4:
  mov B,[G+FRAME_THIS]
  mov H,B
  shr H,48
  cmp H,(StrTag>>48)&65535
  jne Ljit_stage
  mov F,A
  mov A,B
  lea D,[G+8]
  call Lstring_methods
  leave
1:
  test A,A
  jnz Ljit_stage
  cmp C,ArrayCtor
  je Ljit_empty
  cmp C,ArrayMethods+2
  jne Ljit_stage
2:
  // Generic receivers may need string flattening by the dispatcher.
  mov B,ArrTag
  xor B,[G+FRAME_THIS]
  sub B,S
  cmp B,SCRIPT_SIZE
  jae Ljit_stage
  mov F,A
  mov A,[G+FRAME_THIS]
  lea D,[G+8]
  call Larray_methods
  leave

// BigInt(number) and BigInt(BigInt)
Ljit_native_bigint:
  mov A,[G-8]
  cmp A,T
  jae 1f
  movq xmm0,A
  cvttsd2si A,xmm0
  cvtsi2sd xmm1,A
  ucomisd xmm0,xmm1
  jne Ljit_native_other
  jp Ljit_native_other
  mov E,A
  sar E,63
  mov C,E
  call Lbigint_cell
  leave
1:
  big_test A,D
  jne Ljit_native_other
  leave

// Number(BigInt) of 64 bits with a sign
Ljit_native_number:
  mov A,[G-8]
  cmp A,T
  jb 1f
  big_test A,D
  jne Ljit_native_other
  big_short E,F,A,Ljit_native_other
  mov D,E
  sar D,63
  cmp D,F
  jne Ljit_native_other
  cvtsi2sd xmm0,E
  movq A,xmm0
1:
  leave
Ljit_native_other:
  movsx T,word ptr [J]
  lea G,[K+T*8]
  mov eax,1
  jmp Ljit_stage

// BigInt.asIntN and BigInt.asUintN with 1 to 64 bits of a BigInt
Ljit_native_bits:
  mov E,C
  mov A,[G-16]
  big_test A,D
  jne 1f
  // Other values convert to INT64_MIN.
  movq xmm0,[G-8]
  cvttsd2si D,xmm0
  cvtsi2sd xmm1,D
  ucomisd xmm0,xmm1
  jne 1f
  jp 1f
  dec D
  cmp D,63
  ja 1f
  xor D,63
  call Lbigint_wrap
  leave
1:
  mov eax,2
  jmp Ljit_stage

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

// f.apply(receiver, list) and Reflect.apply(f, receiver, list) with a plain
// array or an unchanged arguments object. Stage the call like a call site
// below the frame and make it from there.
#define APPLY_LIMIT 256     // arguments that this copies
Ljit_native_reflect:
  cmp A,3
  jne Ljit_stage
  mov B,[G-8]
  mov D,[G-16]
  mov F,[G-24]
  jmp 1f
Ljit_native_apply:
  cmp A,2
  jne Ljit_stage
  mov B,[G+FRAME_THIS]
  mov D,[G-8]
  mov F,[G-16]
1:
  mov C,FnTag
  xor C,B
  sub C,S
  cmp C,SCRIPT_SIZE
  jae Ljit_stage
  // The largest list and its dispatch have to fit.
  lea T,[SP+TAIL_SPACE-APPLY_LIMIT*32]
  cmp T,BP
  jb Ljit_stage
  mov C,F
  mov T,ArrTag
  xor C,T
  mov T,C
  sub T,S
  cmp T,SCRIPT_SIZE
  jae 4f
  cmp qword ptr [C+ARR_BACKING],0
  jne Ljit_stage
  cmp qword ptr [S+INDEXED_PROTO],0
  jne Ljit_stage
  mov H,[C+ARR_LENGTH]
  cmp H,APPLY_LIMIT
  ja Ljit_stage
  mov C,[C+ARR_ELEMENTS]
  push B
  push D
  push D
  mov G,SP
  mov F,Tag+ArrayHole
  xor E,E
2:
  cmp E,H
  jae 7f
  mov B,[C+E*8]
  array_value B
  cmp B,F
  jne 3f
  mov B,Tag
3:
  push B
  inc E
  jmp 2b
4:
  mov C,F
  mov T,ObjTag
  xor C,T
  mov T,C
  sub T,S
  cmp T,SCRIPT_SIZE
  jae Ljit_stage
  cmp qword ptr [C+OBJ_KIND],Arguments
  jne Ljit_stage
  // An object with descriptors has no environment.
  mov F,[C+ARG_FRAME]
  test F,F
  jz Ljit_stage
  mov H,[C+ARG_COUNT]
  cmp H,APPLY_LIMIT
  ja Ljit_stage
  push B
  push D
  push D
  mov G,SP
  xor E,E
5:
  cmp E,H
  jae 7f
  mov B,[C+E*8+ARG_VALUES]
  cmp E,[C+ARG_MAPPED]
  cmovb B,[F+E*8+FIRST_SLOT]
  push B
  inc E
  jmp 5b
7:
  // G has the layout of the operands of OP_Call now.
  mov A,H
  and SP,-16
  call 8f
  mov T,[K+FRAME_SP]
  lea SP,[T-16]
  pop R
  ret
8:
  entry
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

// Math.min, max and imul of two numbers.
Ljit_native_pair:
  lea E,[C-BigIntN]
  cmp E,BigUintN-BigIntN
  jbe Ljit_native_bits
  movq xmm0,[G-8]
  movq xmm1,[G-16]
  cmp T,[G-8]
  jbe Ljit_stage
  cmp T,[G-16]
  jbe Ljit_stage
  sub C,NativeRef
  cmp C,Imul
  je 3f
  sub C,Min
  cmp C,Max-Min
  ja Ljit_stage
  ucomisd xmm0,xmm1
  jp 2f
  je 4f
  // C = 1 selects the larger number.
  seta al
  cmp al,wc
  je 1f
  movapd xmm0,xmm1
1:
  movq A,xmm0
  leave
2:
  mov A,NaNValue
  leave
4:
  // Equal numbers differ only in the sign of zero.
  movq A,xmm0
  movq B,xmm1
  test C,C
  jz 1f
  and A,B
  leave
1:
  or A,B
  leave
3:
  cvttsd2si A,xmm0
  cvttsd2si B,xmm1
  mov T,0x8000000000000000
  cmp A,T
  je Ljit_native_wide
  cmp B,T
  je Ljit_native_wide
  imul eax,esi
  movsxd A,eax
  to_double A
  leave
Ljit_native_wide:
  mov A,2
  jmp Ljit_stage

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
  call Lfield_other
  take(F,G)
  jne 6b
  mov D,ObjTag
  or C,D
  interp_field 6b,1,6b
  jmp 4b

// An ordinary local callee needs no separate dispatch environment.
// Copy its arguments once, keeping the interpreter's handler layout.
// In: A = argument count, B = closure, E = its descriptor, F = its code,
//     G = frame of the call, J = operands of the call
Ljit_call_short:
  cmp E,[S+HEAP_START]
  jae 1f
  lea T,[E+CALL_SHORT]
  mov [J+4],T
1:
  test byte ptr [E+FNDESC_DIRECT],1
  jz Ljit_stage
  jmp Ljit_local_ready
Ljit_local:
  cmp E,[S+HEAP_START]
  jae Ljit_local_ready
  mov [J+4],E
Ljit_local_ready:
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
  local_frame_size
  test dword ptr [E+FLAGS],RETURNS_CALL
  jz Ljit_local_frame
  // Below TAIL_SPACE its tail calls need a dispatch frame.
  lea T,[SP+TAIL_SPACE-TAIL_MARGIN]
  sub T,H
  cmp T,BP
  jb Ljit_stage
Ljit_local_frame:
  mov T,[E+FNDESC_CODE]
  cmp word ptr [T],OP_SaveArgs
  je Ljit_local_saved
Ljit_local_enter:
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
  mov [T+FRAME_BCP],A
  mov [T+FRAME_ARGC],D
  mov [T+FRAME_SP],SP
  mov A,[E+FNDESC_CONSTS]
  mov [T+FRAME_CONSTS],A
  mov K,T
  mov [S+INTERP_TOP],K
  mov J,[E+FNDESC_CODE]
  neg D
  // Missing parameters are undefined.
  mov A,[E+FNDESC_NPARAMS]
  neg A
  mov F,Tag
1:
  cmp A,D
  jge 2f
  mov [K+A*8],F
  inc A
  jmp 1b
2:
  test D,D
  jz 2f
1:
  mov B,[G+D*8]
  mov [K+D*8],B
  inc D
  jnz 1b
2:
  cmp word ptr [J],OP_SaveArgs
  je 3f
  test qword ptr [E+FLAGS],NEED_ARGS
  jz Ljit_function
  call Ljit_environment
  jmp Ljit_function
3:
  mov A,[K+FRAME_ARGC]
  shl A,4
  lea A,[K+A+FRAME_LINK]
  mov [K+FRAME_RETURN],A
  jmp Ljit_function

// Give a new frame the environment of a function with NEED_ARGS.
// In: E = descriptor, J = its bytecode, K = frame with its arguments
// Out: FRAME_CONTEXT and FRAME_ARGS
// Clobbers: A, B, C, D, F, G, H, T, flags
// Preserves: E, P, K, J, S, R
Ljit_environment:
  // No handler of this function covers its first instruction.
  mov [S+INTERP_PC],J
  call Linterp_environment
  mov [K+FRAME_CONTEXT],G
  mov [K+FRAME_ARGS],B
  mov D,F
  not D
1:
  cmp F,A
  jae 2f
  mov B,[K+D*8]
  mov [C+F*8+ARG_VALUES],B
  dec D
  inc F
  jmp 1b
2:
  ret

// A function that starts with SaveArgs expects its arguments in pairs above
// the frame. Each of them takes a word of its pair.
Ljit_local_saved:
  mov C,A
  shl C,4
  lea T,[SP+CALL_BUDGET-160]
  sub T,H
  sub T,C
  cmp T,BP
  jb Lcall_overflow
  mov T,SP
  xor C,C
1:
  dec C
  lea D,[A+C]
  test D,D
  js 2f
  sub SP,8
  push [G+C*8]
  jmp 1b
2:
  push T
  push T
  call 3f
  pop SP
  leave
3:
  entry
  jmp Ljit_local_enter
#endif

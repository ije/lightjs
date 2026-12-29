// Copy a frame in units of 16 bytes. Clobbers x16 and x17, or xmm0.
// In: \src, \dst, \end = end of the destination
.macro copy_frame src,dst,end
971:
#ifdef __aarch64__
  // Pairs, as the words of a frame were stored one by one.
  ldp x16,x17,[\src],16
  stp x16,x17,[\dst],16
#else
  movups xmm0,[\src]
  movups [\dst],xmm0
  add \src,16
  add \dst,16
#endif
  cmp \dst,\end
  lo 971b
.endm

// A generator saves one bytecode frame in a GC cell. The registers past
// those in use still hold what earlier calls left there. Clear them, or the
// saved frame keeps it alive.
Linterp_gen_start:
  ld16(b,J,0)
  plus(J,2)
  shlq(B,3)
  mov C,K
  minus(C,B)
  ld(D,K,FRAME_SP)
  imm(A,Tag)
  jump 2f
1:
  st(A,D,0)
  plus(D,8)
2:
  cmp D,C
  lo 1b
  ld(C,K,FRAME_CALLEE)
  ld(B,K,FRAME_CONSTS)
  ld(B,B,CODE_HDR_DESC)
  ld(B,B,FLAGS)
  mask(B,ASYNC_BODY)
  jz(B,1f)
  // An async function needs its object only if it awaits. The debugger
  // follows the function by this object from the start.
  ld(B,K,FRAME_CONSTS)
  ld(B,B,CODE_HDR_DESC)
  ld(B,B,FLAGS)
  mask(B,ASYNC_GEN)
  ld(D,S,DEBUG_STATE)
  bits(B,D)
  jnz(B,3f)
  invoke(Lasync_start)
  mov R,A
  jump Linterp_return
3:
  invoke(Lasync_create)
  jump 2f
1:
  invoke(Lgenerator_create)
2:
  mov R,A
  invoke(Linterp_gen_cell)
  imm(D,GENERATOR_NEW)
  invoke(Linterp_gen_save)
  ld(C,K,FRAME_CONSTS)
  ld(C,C,CODE_HDR_DESC)
  ld(C,C,FLAGS)
  mask(C,ASYNC_BODY)
  jz(C,Linterp_return)
  mov C,B
  mov A,R
  invoke(Lasync_begin)
  jump Linterp_return

Linterp_async_yield:
  ld(B,K,FRAME_CALLER)
  imm(D,1)
  st(D,B,GENERATOR_READY)
Linterp_gen_yield:
  invoke(Linterp_gen_owner)
  imm(D,GENERATOR_SUSPENDED)
  invoke(Linterp_gen_save)
  jump Linterp_return
Linterp_gen_save:
  st(D,B,GENERATOR_STATE)
  st(J,B,GENERATOR_PC)
  ld(D,K,FRAME_SP)
  ld(F,B,GENERATOR_STACK)
  ld(E,B,GENERATOR_SIZE)
  plus(E,F)
  copy_frame D,F,E
  ret

// Give the object C a cell for the frame K.
// Out: B = C
// Clobbers: A, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Linterp_gen_cell:
  entry
  mov B,C
  mov E,K
  plus(E,80)
  ld(D,K,FRAME_SP)
  minus(E,D)
  st(E,B,GENERATOR_SIZE)
  record_cell F,E
  st(F,B,GENERATOR_STACK)
  imm(D,0)
  st(D,B,GENERATOR_DELEGATED)
  leave

// The object of the suspending frame K. An async function gets it here at
// its first await, and Lasync_start finds it in ASYNC_OWNER.
// Out: B = raw object
// Clobbers: A, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Linterp_gen_owner:
  ld(B,K,FRAME_CALLER)
  jz(B,1f)
  ret
1:
  entry
  st(J,S,INTERP_PC)
  ld(C,K,FRAME_CALLEE)
  invoke(Lasync_create)
  invoke(Linterp_gen_cell)
  st(B,K,FRAME_CALLER)
  st(B,S,ASYNC_OWNER)
  leave

// Run the async function of the frame K in a copy of the frame that has no
// object yet.
// Out: as Linterp_gen_resume
Linterp_gen_first:
  imm(A,Tag)
  imm(B,0)
  ld(D,K,FRAME_SP)
  mov E,K
  plus(E,80)
  minus(E,D)
  jump 1f

// A = value, B = generator, C = next, throw or return. Install the same
// native entry and exception records as Linterp_run. The suspended frame
// always returns to this native caller, leaving FRAME_CALLER for its owner.
Linterp_gen_resume:
  ld(E,B,GENERATOR_SIZE)
  ld(D,B,GENERATOR_STACK)
1:
  mov T,SP
  minus(T,E)
  plus(T,STACK_BUDGET)
  cmp T,BP
  lo Lthrow_stack
  entry
  keep(K,J)
  ld(F,S,INTERP_TOP)
  ld(G,S,INTERP_PC)
  keep(F,G)
  mov F,B
  mov G,A
  mov T,D
  addr(A,Linterp_caught)
  protect
  mov H,SP
  mov K,SP
  minus(K,80)
  minus(SP,E)
  mov D,SP
  copy_frame T,D,H
  mov D,SP
  st(D,K,FRAME_SP)
  imm(D,0)
  st(D,K,FRAME_RETURN)
  st(F,K,FRAME_CALLER)
  st(K,S,INTERP_TOP)
  mov R,G
  jz(F,Linterp_gen_continue)
  ld(J,F,GENERATOR_PC)
  st(J,S,INTERP_PC)
  imm(D,GENERATOR_RUNNING)
  st(D,F,GENERATOR_STATE)
  mov A,G
  ld(B,F,GENERATOR_DELEGATED)
  jz(B,2f)
  imm(D,0)
  st(D,F,GENERATOR_DELEGATED)
  cmp B,GENERATOR_DISPOSING
  eq Linterp_resource_resume
  cmp B,4
  lo Linterp_gen_step
  // An awaited step rejected. Throw at the yield* expression.
  cmp C,NativeThrow
  ne Linterp_gen_step
  jump Lraise
2:
  cmp C,NativeThrow
  eq Lraise
  mov R,A
  cmp C,NativeReturn
  ne Linterp_gen_continue
  plus(J,GENERATOR_RETURN)
  jump Linterp_gen_continue

// A delegated yield stays on its register operand while suspended.
.macro interp_frame_slot
#ifdef __aarch64__
  ldrsh B,[J]
  add B,K,B,lsl 3
#else
  movsx B,word ptr [J]
  lea B,[K+B*8]
#endif
.endm
Linterp_gen_delegate:
  interp_frame_slot
  imm(A,0)
  st(A,B,0)
  st(A,B,8)
  st(R,B,16)
  st(A,B,24)
  ld(D,K,FRAME_CALLER)
  ld(D,D,8)
  addr(E,Lasync_gen_name)
  cmp D,E
  eq 1f
  invoke(Literation_open)
  jump 2f
1:
  invoke(Lasync_open)
2:
  imm(A,Tag)
  imm(C,NativeNext)
  imm(B,0)
Linterp_gen_step:
  mov F,B
  interp_frame_slot
  ld(D,K,FRAME_CALLER)
  keep(D,C)
  keep(A,B)
  mov R,SP
  ld(E,D,8)
  addr(G,Lasync_gen_name)
  cmp E,G
  eq 4f
  invoke(Lgenerator_step)
  jump 6f
4:
  mov E,B
  mov B,F
  cmp B,8
  lo 5f
  minus(B,8)
  jump 6f
5:
  invoke(Lasync_step)
6:
  plus(SP,16)
  take(D,C)
  mov R,A
  jz(B,1f)
  cmp B,3
  eq 2f
  st(B,D,GENERATOR_DELEGATED)
  cmp B,1
  ne Linterp_gen_yield
  ld(E,D,8)
  addr(F,Lasync_gen_name)
  cmp E,F
  eq Linterp_async_yield
  jump Linterp_gen_yield
1:
  cmp C,NativeReturn
  ne 3f
2:
  plus(J,6)
3:
  plus(J,2)
  jump Linterp_gen_continue

// Async iteration awaits the step object. A wrapped synchronous iterator
// settles with the value itself and marks exhaustion in its kind word.
Linterp_async_open:
  interp_frame_slot
  plus(J,2)
  imm(A,0)
  st(A,B,0)
  st(A,B,8)
  st(R,B,16)
  st(A,B,24)
  invoke(Lasync_open)
  jump Linterp_gen_next
Linterp_async_next:
  interp_frame_slot
  plus(J,2)
  invoke(Lasync_next)
  mov R,A
  jump Linterp_gen_yield
Linterp_async_value:
  interp_frame_slot
  plus(J,2)
  mov A,R
  invoke(Linterp_async_step)
  jz(B,Linterp_op_Jmp)
  mov R,A
  plus(J,4)
  jump Linterp_gen_next
// In: A = awaited step, B = record
// Out: A = value, B = 0 when the iterator is done
// Clobbers: C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Linterp_async_step:
  ld(C,B,24)
  cmp C,5
  eq Lasync_value
  minus(C,3)
  mov B,C
  ret
Linterp_async_close:
  interp_frame_slot
  plus(J,2)
  invoke(Lasync_close)
  jz(B,1f)
  mov R,A
  jump Linterp_gen_yield
1:
  plus(J,4)
  jump Linterp_gen_next
Linterp_async_closed:
  interp_frame_slot
  plus(J,2)
  ld(C,B,24)
  cmp C,5
  ne Linterp_gen_next
  mov A,R
  invoke(Lis_object)
  lo Lthrow_iterator_result
  jump Linterp_gen_next

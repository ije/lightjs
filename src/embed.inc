// Entries from C on the engine stack. embed.c owns the policy.

// In: T = saved host registers, BP = new stack, S = script
// Out: SP = entry frame, BP = base of the outermost entry on this stack
// Clobbers: C, D, E, F
.macro entry_open
  ld(D,S,INTERP_TOP)
  ld(E,S,INTERP_PC)
  keep(D,E)
  ld(F,S,HANDLER)
  keep(F,F)
  ld(D,S,REALM_ROOT)
  ld(E,D,ENTRY_FRAME)
  keep(E,S)
  jz(E,981f)
  ld(BP,E,ENTRY_BP)
981:
  mov F,BP
  keep(T,F)
  mov F,SP
  st(F,D,ENTRY_FRAME)
.endm

// long js_enter(script, long (*body)(script, data), data)
// In: arg0 = script, B = body, C = data
// Out: A = result of the body, LJS_THROWN with HOST_ERROR, or an engine status
.globl ext(js_enter)
ext(js_enter):
  start_engine 1,1
  mov R,B
  mov J,C
  entry_open
  mov P,S
  plus(P,GLOBALS)
  mov K,S
  plus(K,ROOT_ENV)
  addr(A,Lentry_caught)
  protect
  mov B,J
#ifdef __aarch64__
  mov A,S
#else
  mov T,S
#endif
  indirect(R)
  plus(SP,48)
  jump Lentry_exit

// SP is the entry frame, A the error. S can be another realm.
Lentry_caught:
  ld(S,SP,ENTRY_SCRIPT)
  st(A,S,HOST_ERROR)
  imm(A,ENTRY_THROWN)
Lentry_exit:
  ld(S,SP,ENTRY_SCRIPT)
  ld(B,SP,ENTRY_HANDLER)
  st(B,S,HANDLER)
  ld(B,SP,ENTRY_TOP)
  ld(C,SP,ENTRY_PC_SAVED)
  st(B,S,INTERP_TOP)
  st(C,S,INTERP_PC)
  imm(B,0)
  st(B,S,LIMIT_RAISED)
  ld(B,SP,ENTRY_PREVIOUS)
  ld(C,S,REALM_ROOT)
  st(B,C,ENTRY_FRAME)
  ld(T,SP,ENTRY_SP)
  mov SP,T
  jump Lexit_registers

// Run the main script on the current stack. The realm stays alive.
.globl ext(js_begin)
ext(js_begin):
  start_engine 0,1
  entry_open
  imm(B,0)
  jump Lrun_script

// uint64_t js_engine(script, routine, a, b, c)
// Call one of the routines below from a body or a host call. It can throw
// through the C frames.
// In: arg0 = script, B = routine, C, D, E = arguments
// Out: A = result
.globl ext(js_engine)
ext(js_engine):
  start_engine 1,1
  ld(R,S,REALM_ROOT)
  ld(R,R,ENTRY_FRAME)
  ld(BP,R,ENTRY_BP)
  mov P,S
  plus(P,GLOBALS)
  mov K,S
  plus(K,ROOT_ENV)
  mov R,B
  mov A,C
  indirect(R)
  ld(T,SP,0)
  mov SP,T
  jump Lexit_registers

// void js_switch(void **save, void *stack, void (*start)(void *), void *data)
// Leave the current stack. Continue on the other one where it called
// js_switch, or call START, which never returns. A new STACK is 64 bytes below
// the end of its area.
.globl ext(js_switch)
ext(js_switch):
#ifdef _WIN32
  stack_save
#endif
#ifdef __aarch64__
  stp x29,x30,[sp,-160]!
  stp x19,x20,[sp,16]
  stp x21,x22,[sp,32]
  stp x23,x24,[sp,48]
  stp x25,x26,[sp,64]
  stp x27,x28,[sp,80]
  stp d8,d9,[sp,96]
  stp d10,d11,[sp,112]
  stp d12,d13,[sp,128]
  stp d14,d15,[sp,144]
  mov x9,sp
  str x9,[x0]
  mov sp,x1
  cbz x2,1f
#ifdef _WIN32
  add x1,x1,64
  stack_limits x1,x9
#endif
  mov x0,x3
  mov x29,0
  mov x30,0
  br x2
1:
  b Lexit_registers
#else
  push rbp
  push rbx
  push r12
  push r13
  push r14
  push r15
  sub rsp,8
  mov [rdi],rsp
  mov rsp,rsi
  test rdx,rdx
  jz Lexit_registers
#ifdef _WIN32
  add rsi,64
  stack_limits rsi,rax
#endif
  mov rdi,rcx
  xor ebp,ebp
  push 0
  jmp rdx
#endif

// void js_outside(void **free, void *outside, void (*call)(void *), void *data)
// Run CALL on the stack that js_switch left with OUTSIDE, and come back by a normal
// return. The stack below *FREE is free meanwhile. The registers of the engine are
// above it, where the collector finds them.
.globl ext(js_outside)
ext(js_outside):
#ifdef _WIN32
  stack_save
#endif
#ifdef __aarch64__
  stp x29,x30,[sp,-64]!
  stp x19,x20,[sp,16]
  stp x21,x22,[sp,32]
  stp x23,x24,[sp,48]
  mov x29,sp
  str x29,[x0]
#ifdef _WIN32
  mov x19,x1
  ldp x16,x17,[x19,160]
  stp x16,x17,[x18,8]
#endif
  mov sp,x1
  mov x0,x3
  blr x2
#ifdef _WIN32
  // The stack of the host can have more pages now.
  ldp x16,x17,[x18,8]
  stp x16,x17,[x19,160]
#endif
  mov sp,x29
#ifdef _WIN32
  ldr x19,[sp,16]
  ldp x16,x17,[sp,64]
  stp x16,x17,[x18,8]
#endif
  ldp x29,x30,[sp],64
#ifdef _WIN32
  add sp,sp,16
#endif
  ret
#else
  push rbp
  push rbx
  push r12
  push r13
  push r14
  push r15
  sub rsp,8
  mov rbp,rsp
  mov [rdi],rsp
#ifdef _WIN32
  mov rbx,rsi
  mov rax,[rbx+56]
  mov gs:[16],rax
  mov rax,[rbx+64]
  mov gs:[8],rax
#endif
  mov rsp,rsi
  mov rdi,rcx
  call rdx
#ifdef _WIN32
  // The stack of the host can have more pages now.
  mov rax,gs:[16]
  mov [rbx+56],rax
#endif
  mov rsp,rbp
#ifdef _WIN32
  mov rbx,[rsp+40]
#endif
  add rsp,48
  pop rbp
#ifdef _WIN32
  pop qword ptr gs:[16]
  pop qword ptr gs:[8]
#endif
  ret
#endif

// The routines of js_engine. A, D and E hold the arguments.

// A = string. Return it flat.
wasm_entry js_op_flat
  jump Lflatten

// A = bytes. Return a raw cell.
wasm_entry js_op_alloc
  entry
  mov B,A
  // Smaller cells come from the linear heap, which is never collected.
  cmp B,32
  hs 1f
  imm(B,32)
1:
  ld(C,S,HEAP)
  plus(C,7)
  mask(C,-8)
  st(C,S,HEAP)
  reserve KIND_UNKNOWN
  mov A,C
  leave

// A = bytes. Return a raw cell without references.
wasm_entry js_op_text
  entry
  mov C,A
  invoke(Lallocate_text)
  mov A,C
  leave

// A = text of a cell with STR_HEAD bytes before it. Return the string.
wasm_entry js_op_seal
  entry
  invoke(Ltext_seal)
  jump Lreturn_string

// A = C string. Return a new string.
wasm_entry js_op_copy
  jump Lcopy_cstring

// A = argument count, D = last argument, before the function and receiver.
wasm_entry js_op_call
  mov B,D
  jump Ldispatch

// A = raw source of a later script.
// A = raw text, D = 0, SKELETON_ONLY to return the skeleton and run nothing, or
// the skeleton of a text that stays in place
wasm_entry js_op_eval
  imm(C,0)
  st(C,S,APPEND_OPEN)
  mov C,D
  imm(B,-3)
  jump Lcompile_global_eval

// A = raw source, D = record of a direct eval, E = frame that runs it.
wasm_entry js_op_frame
  entry
  keep(E,E)
  mov B,D
  invoke(Lcompile_eval)
  take(K,E)
  imm(D,0)
#ifdef __aarch64__
  mov x9,A
#else
  mov E,A
#endif
  imm(A,0)
  invoke(Linterp_run)
  leave

// A = tagged key, D = object.
wasm_entry js_op_get
  mov B,D
  imm(C,At)
  jump Lbinary

// A = raw JSON text.
wasm_entry js_op_json
  entry
  imm(R,JsonParse)
  imm(B,Tag)
  jump Ljson_parse

// A = tagged message, D = error constructor, E = caller's environment or 0.
wasm_entry js_op_raise
Lop_raise:
  jz(E,1f)
  mov K,E
1:
  mov C,D
  mov D,SP
  keep(A,A)
  imm(F,1)
  invoke(Lerror_new)
  jump Lraise

// The host wants to stop. Unwind through all handlers. Those of script code
// pass the error on while INTERRUPT is set.
// In: S, BP and SP. Other registers can have any value.
Linterrupted:
wasm_entry js_op_stop
#ifdef __aarch64__
  js_registers
#endif
  // A promise job can swallow the error, so tell the entry too.
  ld(B,S,REALM_ROOT)
  imm(A,INTERRUPTED)
  st32(a,B,INTERRUPT)
  mov P,S
  plus(P,GLOBALS)
  mov K,S
  plus(K,ROOT_ENV)
  addr(A,Linterrupted_text)
  imm(C,StrTag)
  bits(A,C)
  imm(D,Error)
  imm(E,0)
  jump Lop_raise
  js_text Linterrupted_text,"The host stopped the script"
.p2align 2

// A = error. Throw it again, without a second stop of the debugger.
wasm_entry js_op_throw
  mov T,0
  jump Lraise_status

// A = any value. Return String(A).
wasm_entry js_op_string
  entry
  invoke(Lis_symbol)
  eq 1f
  invoke(Lerror_string)
  leave
1:
  invoke(Lsymbol_string)
  leave

// A = length. Return an array of so many holes, which the caller fills at once.
wasm_entry js_op_array
  entry
  imm(D,DENSE_MAX)
  cmp A,D
  hs Lthrow_array_length
  mov D,A
  imm(G,0)
  jump Lmake_dense

// A = value, D = array.
wasm_entry js_op_push
  mov B,D
  imm(C,91)
  jump Lbinary

// A = length as a binary64 value. Return a new Uint8Array.
wasm_entry js_op_bytes
  entry
  mov D,SP
  keep(A,A)
  imm(F,1)
  imm(C,Uint8View)
  invoke(Ltyped_create)
  plus(SP,16)
  leave

// Return a new empty SharedArrayBuffer.
wasm_entry js_op_shared
  entry
  imm(A,0)
  imm(B,0)
  imm(C,0)
  imm(E,SharedMarker)
  invoke(Lbuffer_make)
  leave

// A = struct ljs_shared of a Wasm memory. Return a new WebAssembly.Memory.
wasm_entry js_op_wasm_memory
  entry
  keep(A,A)
  invoke(Lwasm_collect)
  take(C,D)
  mov A,S
  imm(B,0)
  system(js_shared_memory)
  cmp A,0
  eq Lthrow_buffer_failed
  invoke(Lwasm_memory_object)
  leave

// A = struct ljs_shared of a Wasm module. Return a new WebAssembly.Module.
wasm_entry js_op_wasm_module
  entry
  keep(A,A)
  invoke(Lwasm_collect)
  take(B,D)
  mov A,S
  system(js_shared_module)
  cmp A,0
  eq Lthrow_buffer_failed
  imm(B,WasmModule)
  invoke(Lwasm_wrap)
  leave

// Return a new empty ArrayBuffer.
wasm_entry js_op_buffer
  entry
  // The host waits for its external memory, so that counts too.
  invoke(Lwasm_collect)
  imm(A,0)
  imm(B,8)
  imm(C,0)
  invoke(Lbuffer_create)
  leave

// Return 1 if A is callable.
wasm_entry js_op_callable
  entry
  invoke(Lcallable)
  imm(A,1)
  eq 1f
  imm(A,0)
1:
  leave

wasm_entry js_op_drain
  jump Ldrain_jobs

// Process one event. Return zero if nothing can happen any more.
wasm_entry js_op_event
  ld(R,S,RUN_MODULE)
  jump Lhost_event

// Return 1 while the main module waits. Throw its error once.
wasm_entry js_op_module
  ld(R,S,RUN_MODULE)
  ld(B,R,MODREC_SEEN)
  imm(A,1)
  cmp B,MODREC_WAIT_DEPS
  hs 1f
  imm(A,0)
  st(A,S,RUN_MODULE)
  cmp B,MODREC_FAILED
  ne 1f
  ld(A,R,MODREC_ERROR)
  jump Lraise
1:
  ret

wasm_entry js_op_collect
  imm(A,POOL_IDLE)
  st(A,S,POOL_KEEP)
  jump Lcollect

// Mark the pool of S as a full budget does.
wasm_entry js_op_slack
  jump Lpool_collect

// A = first address of a released realm, D = its bytes. Drop its timers and
// charge the memory, which only a collection frees.
wasm_entry js_op_cancel
  entry
  keep(P,K)
  keep(D,D)
  mov P,A
1:
  imm(R,0)
2:
  ld(D,S,REALM_ROOT)
  ld(B,D,TIMERS_TAIL)
  cmp R,B
  hs 4f
  ld(C,D,TIMERS_HEAD)
  mov B,R
  shlq(B,3)
  plus(C,B)
  ld(C,C,16)
  plus(R,1)
  mov B,C
  minus(B,P)
  cmp B,SCRIPT_SIZE
  hs 2b
  mov K,C
  ld(A,C,TIMER_HANDLE)
  invoke(Ltimer_probe)
  imm(E,1)
  st(E,B,0)
  mov C,K
  invoke(Ltimer_remove)
  jump 1b
4:
  take(B,C)
  take(P,K)
  invoke(Lshadow_charge)
  leave

wasm_entry js_op_install
// Define the host function of the realm, if it has one.
Lhost_install:
  entry
  ld(A,S,HOST_NAME)
  jz(A,1f)
  invoke(Lcopy_cstring)
  mov B,A
  mov C,S
  plus(C,GLOBAL_THIS)
  imm(D,ObjTag)
  bits(C,D)
  tagged A,HostCall
  invoke(Lcreate_data_property)
  addr(B,Lhost_context_key)
  tagged A,HostContext
  invoke(Lhost_define)
  addr(B,Lhost_proxy_key)
  tagged A,HostIsProxy
  invoke(Lhost_define)
  addr(B,Lhost_stack_key)
  tagged A,HostStack
  invoke(Lhost_define)
  addr(B,Lhost_clone_key)
  tagged A,HostClone
  invoke(Lhost_define)
  addr(B,Lhost_decode_key)
  tagged A,HostDecode
  invoke(Lhost_define)
  addr(B,Lhost_encode_key)
  tagged A,HostEncode
  invoke(Lhost_define)
  addr(B,Lhost_watch_ref_key)
  tagged A,HostWatchRef
  invoke(Lhost_define)
1:
  leave

// Define A on the global object with the raw key B.
Lhost_define:
  imm(C,StrTag)
  bits(B,C)
  mov C,S
  plus(C,GLOBAL_THIS)
  imm(D,ObjTag)
  bits(C,D)
  jump Lcreate_data_property
  js_text Lhost_context_key,"__ljsAsyncContext"
  js_text Lhost_proxy_key,"__ljsIsProxy"
  js_text Lhost_stack_key,"__ljsStack"
  js_text Lhost_clone_key,"__ljsClone"
  js_text Lhost_decode_key,"__ljsDecode"
  js_text Lhost_encode_key,"__ljsEncode"
  js_text Lhost_watch_ref_key,"__ljsWatchRef"
.p2align 2

// Return the async context, and replace it if there is an argument.
Lhost_context:
  ld(E,S,REALM_ROOT)
  ld(A,E,TASK_CONTEXT)
  cmp F,0
  eq 1f
  ld(B,D,-16)
  imm(C,ArrTag)
  cmp B,C
  hs 2f
  imm(B,0)
2:
  st(B,E,TASK_CONTEXT)
1:
  cmp A,0
  ne Ldispatch_done
  imm(A,Tag)
  jump Ldispatch_done

Lhost_is_proxy:
  imm(A,Tag)
  cmp F,0
  eq 1f
  ld(A,D,-16)
1:
  if_proxy A,D,E,2f
  literal Tag+2
  jump Ldispatch_done
2:
  literal Tag+3
  jump Ldispatch_done

// Clone plain data, or return undefined for other values.
Lhost_clone:
  imm(A,Tag)
  jz(F,Ldispatch_done)
  ld(A,D,-16)
  invoke(Lclone_plain)
  tagged B,ArrayHole
  cmp A,B
  ne Ldispatch_done
  imm(A,Tag)
  jump Ldispatch_done

// The debugger records scopes during code generation, starting at any function.
// In: arg0 = starting function, B = owner
// Out: A = context hops, or 0 if the owner is outside the chain
// Clobbers: B, C, D, E
// Preserves: F, G, H, T, P, K, J, S, R
wasm_entry js_debug_depth
  entry
  mov C,arg0
  mov D,B
  invoke(Lgen_depth_from)
  mov A,B
  leave

#include "text_copy.inc"
#include "embed_text.inc"

// Give a WeakRef a number, or take the number of a watched one with a dead target.
Lhost_watch_ref:
  imm(E,Tag)
  cmp F,2
  lo 1f
  ld(B,D,-32)
  cmp B,E
  hs Lhost_watch_none
  ld(A,D,-16)
  imm(C,ObjTag)
  cmp A,C
  lo Lhost_watch_none
  untag A
  ld(C,A,OBJ_KIND)
  cmp C,WeakRefCtor
  ne Lhost_watch_none
  st(B,A,WEAK_NUMBER)
Lhost_watch_none:
  mov A,E
  jump Ldispatch_done
1:
  ld(B,S,WEAK_REPORTS)
  jz(B,Lhost_watch_none)
  ld(A,B,WEAK_REPORT)
  st(A,S,WEAK_REPORTS)
  ld(A,B,WEAK_NUMBER)
  st(E,B,WEAK_NUMBER)
  jump Ldispatch_done

// D points at the function, F counts the arguments before it.
Lhost_call:
  entry_frame A,B,1f
  mov A,S
  mov B,D
  minus(B,16)
  mov C,F
  mov D,K
  imm(E,-2)
  system(js_host_call)
  jump Ldispatch_done
1:
  jump Lthrow_type_error

#ifdef __aarch64__
// The direct entry, see native_direct. The registers of the caller are in its frame, so
// the host can run scripts like the general call.
Ldirect_host:
  entry_frame A,B,Ldirect_slow
  interp_save
  // js_frame_pairs looks for a return address below the frame of the caller. This
  // one of the interpreter ends the search, so the pc counts.
  far_addr x9,Linterp_native_result
  stp x9,x9,[sp,-16]!
  mov A,S
  sub B,x11,8
  mov C,x10
  mov D,K
  mov E,-1
  system(js_host_call)
  b Ldirect_done
#endif

// The guest heap reached its limit. arg0 = instance, B = end of its live
// operand stack. The JS collector finds the guest objects that JS dropped.
wasm_entry js_wasm_collect
  mov D,arg0
  mov arg0,B
  imm(C,-1)
  jump ext(js_wasm_import)

// Enter the calling JS environment. A nested Wasm call starts above the
// imported function's arguments, leaving the suspended guest frames live.
wasm_entry js_wasm_import
  entry
  keep(P,K)
  keep(J,S)
#ifdef __aarch64__
  keep(BP,x24)
  keep(x25,x26)
  keep(x27,x28)
  js_registers
#else
  keep(BP,BP)
#endif
  minus(SP,112)
  mov R,SP
  mov A,arg0
  st(D,R,0)
  st(A,R,8)
  st(A,R,TYPED_DATA)
  ld(S,D,VmScript)
  ld(F,D,VmCaller)
  st(F,R,96)
  ld(K,F,0)
  ld(P,F,8)
  ld(BP,F,16)
  ld(J,F,24)
  ld(B,D,VmNext)
  st(B,R,88)
  cmp C,MaxFuncs
  hs Lwasm_guest_call
  shlq(C,BindShift)
  plus_at C,D,AtBindings
  // Keep the arguments and the results alive while JS runs.
  ld32(e,C,BindBytes)
  plus(E,A)
  st(E,D,VmNext)
  mov G,C
  ld(C,C,BindTarget)
  cmp C,13
  ls Lwasm_string_builtin
  imm(B,Tag)
  cmp C,B
  lo Lwasm_guest_call
  ld(H,G,BindType)
  st(H,R,16)
  st(G,R,32)
  ld(E,G,BindOut)
  addr(A,Lwasm_callback_throw)
  protect
  imm(B,Tag)
  keep(C,B)
  ld32(b,H,8)
  st(B,R,24)
  jz(B,2f)
  shlq(B,4)
  minus(SP,B)
  addr(A,Lwasm_convert_out)
  st(A,R,WASM_CONVERT)
  ld(G,R,TYPED_DATA)
  mov H,SP
  indirect(E)
2:
  ld(A,R,24)
  mov B,SP
#ifdef __aarch64__
  // A bytecode function of this script needs no frame of Ldispatch.
  ldr E,[R,32]
  ldr w9,[E,BindLocal]
  cbz w9,1f
  ldr C,[E,BindTarget]
  eor E,C,FUNCTION_TAG
  ldr x9,[E,8]
  ldr F,[x9,ENTRY_PC]
  far_addr G,Linterp_enter
  cmp F,G
  b.NE 1f
  ldr G,[x9,FLAGS]
  mov F,BOUND+NEED_ARGS+NEED_TARGET+REST_PARAM+IS_CLASS
  tst G,F
  b.NE 1f
  check_stack 1
  ldr x12,[E,32]
  mov x13,JS_TAG
  tbnz G,1,2f
  tbnz G,14,3f
  ldr x13,[S,ROOT_ENV+RECEIVER]
  b 3f
2:
  ldr x13,[x12,RECEIVER]
3:
  add D,B,A,lsl 4
  bl Linterp_invoke
  b 4f
1:
#endif
  invoke(Ldispatch)
4:
  st(A,R,104)
  ld(B,R,16)
  ld32(c,B,24)
  cmp C,0
  eq Lwasm_import_returned
  // Value i is at [R+80] - 16 * i: the return value or a collected iterable.
  cmp C,1
  eq Lwasm_single
  minus(SP,32)
  imm(A,0)
  st(A,SP,0)
  st(A,SP,24)
  ld(A,R,104)
  st(A,SP,16)
  mov B,SP
  st(B,R,80)
  invoke(Literation_open)
1:
  ld(B,R,80)
  invoke(Literation_next)
  cmp B,0
  eq 2f
  keep(A,A)
  jump 1b
2:
  ld(B,R,80)
  mov A,SP
  mov C,B
  minus(C,A)
  shrq(C,4)
  ld(A,R,16)
  ld(A,A,24)
  low32 A
  cmp A,C
  ne Lthrow_type_error
  minus(B,16)
Lwasm_import_results:
  st(B,R,80)
  imm(A,1)
  st(A,R,TYPED_COUNT)
  imm(A,0)
4:
  keep(A,C)
  shlq(A,4)
  ld(B,R,80)
  minus(B,A)
  ld(A,B,0)
  keep(A,A)
  ld(A,R,16)
  ld(A,A,16)
  ld(B,SP,16)
  shlq(B,2)
  plus(A,B)
  ld(A,A,0)
  low32 A
  mov F,SP
  ld(D,R,0)
  invoke(Lwasm_store)
  take(B,D)
  take(A,C)
  ld(D,R,8)
  mov E,A
  shlq(E,3)
  plus(D,E)
  st(B,D,0)
  plus(A,1)
  cmp A,C
  lo 4b
Lwasm_import_returned:
  ld(B,R,-48)
  st(B,S,HANDLER)
  imm(A,0)
  jump Lwasm_callback_done
// Store the only result. Numbers need no conversion routine.
// In: A = value, B = type of the function
Lwasm_single:
  ld(B,B,16)
  ld32(c,B,0)
  ld(D,R,8)
  cmp C,0x7f
  ne 2f
#ifdef __aarch64__
  fmov d0,A
  fcvtzs E,d0
  scvtf d1,E
  fcmp d1,d0
  ccmn E,1,1,EQ
  b.vs 3f
  mov we,we
#else
  movq xmm0,A
  cvttsd2si E,xmm0
  pxor xmm1,xmm1
  cvtsi2sd xmm1,E
  ucomisd xmm0,xmm1
  jne 3f
  jp 3f
  mov r8d,r8d
#endif
1:
  st(E,D,0)
  jump Lwasm_import_returned
2:
  mov E,A
  imm(F,Tag)
  cmp A,F
  hs 3f
  cmp C,0x7c
  eq 1b
  cmp C,0x7d
  ne 3f
  argfp(A)
#ifdef __aarch64__
  fcvt s0,d0
  fmov we,s0
#else
  cvtsd2ss xmm0,xmm0
  movd r8d,xmm0
#endif
  jump 1b
3:
  cmp C,0x7e
  eq 4f
  cmp C,0x6f
  ne 5f
4:
  mov B,C
  invoke(Lwasm_convert_in)
  ld(D,R,8)
  mov E,A
  jnz(B,1b)
5:
  mov B,R
  plus(B,104)
  imm(C,1)
  jump Lwasm_import_results
// Pass guest slots directly between instances, including v128 and GC refs.
Lwasm_guest_call:
  cmp C,-1
  eq Lwasm_guest_collect
  ld(F,C,0)
  ld(C,C,8)
  st(F,R,16)
  st(C,R,24)
  ld(B,F,VmNext)
  ld(G,F,AtStackLimit)
  cmp B,G
  hi Lwasm_guest_overflow
  ld(G,F,Module)
  shlq(C,FuncShift)
  plus_at C,G,AtFuncs
  ld(G,C,0)
  ld(C,G,8)
  shrq(C,32)
  shlq(C,3)
  ld(G,G,24)
  shrq(G,32)
  shlq(G,3)
  st(G,R,32)
  mov G,A
  plus(G,C)
  st(G,D,VmNext)
  ld(G,F,VmCaller)
  st(G,R,40)
  ld(G,D,VmCaller)
  st(G,F,VmCaller)
  mov A,B
  ld(B,R,8)
  system(memcpy)
  ld(A,R,16)
  ld(B,R,24)
  system(js_wasm_invoke)
  ld(D,R,16)
  ld(B,R,40)
  st(B,D,VmCaller)
  cmp A,0
  ne 2f
  ld(A,R,8)
  ld(B,D,VmNext)
  ld(C,R,32)
  system(memcpy)
  jump Lwasm_callback_done
2:
  // A trap or stack overflow (1) in the callee also stops the caller.
  ld(B,D,Thrown)
  cmp B,1
  hi 3f
  imm(C,0)
  st(C,D,Thrown)
  cmp B,0
  eq Lwasm_guest_trap
Lwasm_guest_overflow:
  ld(D,R,0)
  imm(B,1)
  st(B,D,Thrown)
  jump Lwasm_guest_trap
3:
  addr(A,Lwasm_callback_throw)
  protect
  ld(A,R,16)
  jump Lwasm_thrown
Lwasm_guest_collect:
  st(A,D,VmNext)
  invoke(Lcollect)
  jump Lwasm_callback_done
Lwasm_guest_trap:
  imm(A,-2)
  jump Lwasm_callback_restore

Lwasm_callback_throw:
  // Guest code must not catch the stop.
  interrupted Lwasm_guest_trap
  ld(D,R,0)
  ld(G,R,8)
  imm(B,ObjTag)
  cmp A,B
  lo 4f
  mov B,A
  untag B
  ld(E,B,8)
  cmp E,RangeErr
  eq 6f
  cmp E,WasmRuntimeError
  eq 6f
  cmp E,WasmException
  ne 4f
  ld(B,B,32)
  ld(C,B,0)
  ld(E,D,Module)
  ld(E,E,TagCount)
  low32 E
  ld(D,D,AtTagObjects)
  imm(F,0)
1:
  cmp F,E
  eq 5f
  ld(H,D,0)
  plus(D,8)
  plus(F,1)
  cmp H,C
  ne 1b
  // The guest exception stands for this object, see Lwasm_thrown.
  ld(H,R,0)
  st(A,H,VmException)
  mov A,F
  untag C
  ld(C,C,32)
  ld(C,C,8)
  low32 C
  ld(B,B,8)
2:
  cmp C,0
  eq Lwasm_callback_restore
  ld(E,B,0)
  st(E,G,0)
  plus(B,8)
  plus(G,8)
  minus(C,1)
  jump 2b
6:
  ld(E,B,ERROR_TRAP)
  cmp E,0
  eq 4f
  // The trap goes on past the handlers of the guest, see Lwasm_thrown.
  st(A,D,Thrown)
  jump Lwasm_guest_trap
4:
  ld(B,D,VmJsTag)
  cmp B,0
  eq 5f
  keep(B,G)
  imm(B,0x6f)
  invoke(Lwasm_ref_in)
  take(B,G)
  st(A,G,0)
  mov A,B
  jump Lwasm_callback_restore
5:
  invoke(Lwasm_external_box)
  ld(G,R,8)
  st(A,G,0)
  imm(A,-1)
  jump Lwasm_callback_restore
Lwasm_callback_done:
  imm(A,0)
Lwasm_callback_restore:
  ld(B,R,8)
  mov SP,R
  ld(D,R,0)
  ld(C,R,88)
  st(C,D,VmNext)
  ld(C,R,96)
  st(C,D,VmCaller)
  plus(SP,112)
#ifdef __aarch64__
  take(x27,x28)
  take(x25,x26)
  take(BP,x24)
#else
  take(BP,C)
#endif
  take(J,S)
  take(P,K)
  leave

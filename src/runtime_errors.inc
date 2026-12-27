// Exits from a script run and the shared throw helpers.

Lok:
  imm(A,0)
  jump Lexit
Lpending:
  st(R,S,RUN_MODULE)
  imm(B,0)
  st(B,S,OUTPUT)
  imm(A,1) // LJS_PENDING
  jump Lexit
Lreport_syntax_error:
  ld(B,S,MODULE_CURRENT)
  cmp B,0
  eq 1f
  ld(C,S,MODULE_ROOT)
  cmp B,C
  ne Lresolution_failed
1:
  invoke(Lsyntax_report)
  imm(A,-1)
  jump Lexit
// Clobbers: A, B, C, D, E, F, G, H, T, R
Lsyntax_report:
  ld(A,S,SYNTAX_MESSAGE)
  jz(A,Lreturn_value)
  entry
  invoke(Lsyntax_message)
  mov B,A
  mov A,S
  system(js_stack_report)
  leave
Ltrap:
  imm(A,-2)
  jump Lexit
// P = message. Running code can catch a limit. Without room for a new error it
// gets the one that the first limit left.
Lraise_limit:
#ifdef __aarch64__
  str x30,[sp,-16]!
#endif
  ld(A,S,LIMIT_RAISED)
  cmp A,0
  ne 1f
  ld(A,S,HANDLER)
  jnz(A,2f)
  entry_frame A,B,1f
2:
  st(S,S,LIMIT_RAISED)
  ld(A,S,LIMIT_ERROR)
  jnz(A,3f)
  // Keep an error for a pool without room for another one.
  addr(A,Ltext_memory)
  imm(B,RangeErr)
  invoke(Lmake_error)
  st(S,C,ERROR_TRAP)
  st(A,S,LIMIT_ERROR)
3:
  mov A,P
  imm(B,RangeErr)
// Throw an error that Wasm code cannot catch.
// In: A = raw message, B = constructor ID
Lraise_trap:
  invoke(Lmake_error)
  st(S,C,ERROR_TRAP)
  imm(B,0)
  st(B,S,LIMIT_RAISED)
  jump Lraise
1:
  ld(A,S,LIMIT_ERROR)
  imm(B,0)
  st(B,S,LIMIT_RAISED)
  jnz(A,Lraise)
  imm(A,-3)
  jump Lexit
Lexit:
  entry_frame B,C,1f
  mov SP,B
  jump Lentry_exit
1:
  ld(T,BP,0)
  mov SP,T
Lexit_registers:
#ifdef __aarch64__
  ldp d14,d15,[sp,144]
  ldp d12,d13,[sp,128]
  ldp d10,d11,[sp,112]
  ldp d8,d9,[sp,96]
  ldp x27,x28,[sp,80]
  ldp x25,x26,[sp,64]
  ldp x23,x24,[sp,48]
  ldp x21,x22,[sp,32]
  ldp x19,x20,[sp,16]
  ldp x29,x30,[sp],160
#ifdef _WIN32
  ldp x16,x17,[sp],16
  stp x16,x17,[x18,8]
#endif
#else
  add rsp,8
  pop r15
  pop r14
  pop r13
  pop r12
  pop rbx
  pop rbp
#ifdef _WIN32
  pop qword ptr gs:[16]
  pop qword ptr gs:[8]
#endif
#endif
  ret

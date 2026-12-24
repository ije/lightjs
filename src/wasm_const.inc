// Decode a constant expression once. Each record holds an opcode, destination
// slot and immediate. Evaluate at instantiation so GC objects are never shared.
// Imported global reads use private opcodes for the extra indirection.
#define ExprImport 0x24
#define ExprImportV128 0x25

Lexpr:
  entry
  keep(G,H)
  keep(S,T)
  ld(S,J,TypePool)
  keep(A,S)
  imm(R,0)
  st(R,J,RefBase)
  imm(B,1)
  st32(b,J,RefStart)
Lexpr_next:
  read(a)
  cmp A,OpEnd
  eq Lexpr_end
  st32(a,S,0)
  cmp A,OpGlobalGet
  eq Lexpr_global
  cmp A,OpRefNull
  eq Lexpr_null
  cmp A,OpRefFunc
  eq Lexpr_func
  cmp A,OpGC
  eq Lexpr_constructor
  cmp A,OpSIMD
  eq Lexpr_vector
  cmp A,OpI32Const
  lo Lbad
  cmp A,OpF64Const
  hi Lexpr_binary
  imm(G,0xc0)
  minus(G,A)
  invoke(Lconstant)
  st(A,S,8)
  mov A,G
  jump Lexpr_push
Lexpr_global:
  invoke(Lu32)
  ld32(b,J,Globals)
  cmp A,B
  hs Lbad
  mov B,A
  shlq(B,GlobalShift)
  plus(B,VmGlobals)
  st(B,S,8)
  ld32(b,J,ImportGlobals)
  cmp A,B
  hs 1f
  imm(B,ExprImport)
  st32(b,S,0)
1:
  shlq(A,3)
  plus(A,GlobalTypes)
  plus(A,J)
  ld32(b,A,4)
  cmp B,0
  ne Lbad
  ld32(a,A,0)
  cmp A,V128
  ne Lexpr_push
  ld32(b,S,0)
  cmp B,ExprImport
  ne Lexpr_push
  imm(B,ExprImportV128)
  st32(b,S,0)
  jump Lexpr_push
Lexpr_null:
  invoke(Lheap_type)
  imm(B,0)
  st(B,S,8)
  jump Lexpr_push
Lexpr_func:
  invoke(Lu32)
  ld32(b,J,Funcs)
  cmp A,B
  hs Lbad
  invoke(Lfunction_ref)
  st(D,S,8)
  mov A,B
  jump Lexpr_push
Lexpr_constructor:
  mov G,P
  invoke(Lu32)
  cmp A,1
  ls 1f
  cmp A,6
  lo Lbad
  cmp A,8
  ls 1f
  cmp A,26
  lo Lbad
  cmp A,28
  hi Lbad
1:
  mov P,G
  imm(A,OpGC)
  jump Lref_compile
Lexpr_gc:
  ld32(b,J,RefOpcode)
  st32(b,S,0)
  ld(B,J,RefImm)
  st(B,S,8)
  jump Lexpr_push
Lexpr_vector:
  invoke(Lu32)
  cmp A,12
  ne Lbad
  st(P,S,8)
  plus(P,16)
  cmp P,K
  hi Lbad
  imm(A,V128)
  jump Lexpr_push
Lexpr_binary:
  imm(G,127)
  minus(A,0x6a)
  cmp A,2
  ls 1f
  minus(A,18)
  cmp A,2
  hi Lbad
  imm(G,126)
1:
  mov A,G
  invoke(Lref_pop)
  mov A,G
  invoke(Lref_pop)
  mov A,G
Lexpr_push:
  cmp R,4095
  hs Llimit
  st32(r,S,4)
  mov B,R
  shlq(B,2)
  plus(B,VmSlots)
  st32(a,J,B)
  cmp A,V128
  ne 1f
  plus(R,1)
  cmp R,4095
  hs Llimit
  plus(B,4)
  st32(a,J,B)
1:
  plus(R,1)
  plus(S,16)
  jump Lexpr_next
Lexpr_end:
  take(A,G)
  invoke(Lref_pop)
  cmp R,0
  ne Lbad
  st(R,S,0)
  st32(r,J,RefStart)
  plus(S,16)
  st(S,J,TypePool)
  mov A,G
  take(S,T)
  take(G,H)
  leave

// J is the instance. The guest stack is empty until start is called.
Lexpr_run:
  entry
  keep(P,K)
  mov K,A
  mov R,J
  plus(R,VmStack)
Lconst_eval_next:
  ld32(b,K,0)
  cmp B,0
  eq Lconst_eval_done
  ld32(a,K,4)
  shlq(A,3)
  plus(A,R)
  ld(C,K,8)
  plus(K,16)
  cmp B,RtGcBase
  lo 2f
  mov D,J
  mov arg0,A
  invoke(Lref_runtime)
  cmp A,0
  ne Ltrap
  jump Lconst_eval_next
2:
  cmp B,OpRefFunc
  ne 2f
  minus(C,1)
  shlq(C,5)
  plus(C,VmFuncRefs)
  plus(C,J)
  jump 8f
2:
  cmp B,ExprImport
  eq 7f
  cmp B,ExprImportV128
  ne 6f
  ld(C,J,C)
  jump 4f
7:
  ld(C,J,C)
  ld(C,C,0)
  jump 8f
6:
  cmp B,OpGlobalGet
  ne 3f
  plus(C,J)
  jump 4f
3:
  cmp B,OpSIMD
  ne 5f
4:
  ld(D,C,8)
  ld(C,C,0)
  st(D,A,8)
  jump 8f
5:
  cmp B,0x6a
  lo 8f
  cmp B,0x7e
  hi 8f
  ld(C,A,0)
  ld(D,A,8)
  mov E,B
  cmp B,0x7c
  lo 6f
  minus(B,18)
6:
  cmp B,0x6a
  ne 2f
  plus(C,D)
  jump 7f
2:
  cmp B,0x6b
  ne 3f
  minus(C,D)
  jump 7f
3:
#ifdef __aarch64__
  mul C,C,D
#else
  imul C,D
#endif
7:
  cmp E,0x7c
  hs 8f
  shlq(C,32)
  shrq(C,32)
8:
  st(C,A,0)
  jump Lconst_eval_next
Lconst_eval_done:
  ld(A,R,0)
  ld(B,R,8)
  take(P,K)
  leave

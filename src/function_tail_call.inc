// Proper tail calls.

Lcall_staged:
  mov B,SP
Ltail_target:
  mov D,A
  shlq(D,4)
  plus(D,B)
  ld(C,D,0)
  imm(E,FnTag)
  cmp C,E
  lo Ltail_native
  mov G,C
  untag G
  ld(E,G,8)
  mov T,E
  minus(T,S)
  cmp T,STRINGS
  lo Ltail_wrap
  cmp T,SCRIPT_SIZE
  hs Ltail_wrap
  if_lazy E,T,H,Ltail_copy
  // Small strict calls with no captures need only a fresh stack frame.
  // Read the receiver before the new frame overlaps the old callee slot.
  ld(T,E,FLAGS)
  mask(T,-1-RETURNS_CALL)
  imm(H,STRICT_FN+NEED_ENV)
  cmp T,H
  ne Ltail_copy
  ld(H,E,ARITY)
  cmp H,A
  ne Ltail_copy
  minus(H,1)
  cmp H,3
  hi Ltail_copy
  mask(H,-2)
  shlq(H,3)
  plus(H,FIRST_SLOT+16)
  ld(T,E,FRAME_SIZE)
  cmp T,H
  ne Ltail_copy
  ld(T,D,8)
  mov K,R
  minus(K,H)
  imm(H,Tag)
  cmp A,2
  ls 2f
  ld(F,D,-48)
  st(F,K,FIRST_SLOT+16)
  mov F,H
  cmp A,3
  eq 1f
  ld(F,D,-64)
1:
  st(F,K,FIRST_SLOT+24)
2:
  ld(F,D,-16)
  st(F,K,FIRST_SLOT)
  mov F,H
  cmp A,1
  eq 1f
  ld(F,D,-32)
1:
  st(F,K,FIRST_SLOT+8)
  st(H,K,ARGS)
  st(C,K,SELF)
  st(T,K,RECEIVER)
  ld(G,G,32)
  st(G,K,PARENT)
  mov SP,K
  ld(C,E,ENTRY_PC)
  indirect(C)
  jump Ldispatch_done
Ltail_copy:
  // Arguments can also be staged above R or in the script heap by apply.
  mov T,SP
  cmp B,T
  ne 3f
  mov F,D
  mov D,R
  minus(D,16)
  mov E,D
1:
  ld(C,F,0)
  ld(G,F,8)
  st(C,E,0)
  st(G,E,8)
  cmp F,B
  eq 2f
  minus(F,16)
  minus(E,16)
  jump 1b
2:
  mov B,E
  mov SP,B
  imm(H,IS_CLASS)
  jump Ldispatch_target
3:
  mov SP,R
  imm(H,IS_CLASS)
  jump Ldispatch_target
Ltail_native:
  mov E,C
  imm(F,Tag)
  minus(E,F)
  imm(F,NATIVE_COUNT)
  cmp E,F
  hs Ltail_wrap
  native_address F,Lnative_flags
  plus(F,E)
  byte(f,F,0)
  mask(F,TAIL_CALL)
  jnz(F,Lnative_method)
Ltail_wrap:
  // Wrapped and native calls may inspect the callee slot through R.
  invoke(Ldispatch)
  jump Ldispatch_done

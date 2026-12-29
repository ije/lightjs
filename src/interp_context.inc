// The iteration context points to cells. A new set of bindings gets a
// shallow copy so nested loops still share their outer cells.
Linterp_reset_iteration:
  st(J,S,INTERP_PC)
  ld16(a,J,0)
  ld16(b,J,2)
  mov T,A
  shrq(T,15)
  mask(A,32767)
// In: A = slot, T = 1 to copy the old value, B = context size to clone or 0
Linterp_reset_slot:
  plus(J,4)
  ld(D,K,FRAME_CONTEXT)
  jz(B,2f)
  mov H,B
  plus(B,1)
  shlq(B,3)
  record_cell F,B,KIND_CONTEXT
  st(F,K,FRAME_CONTEXT)
1:
  ld(G,D,0)
  st(G,F,0)
  plus(D,8)
  plus(F,8)
  minus(B,8)
  jnz(B,1b)
  ld(D,K,FRAME_CONTEXT)
  // A with object is stored directly in the fresh context.
  cmp A,H
  eq 4f
2:
  shlq(A,3)
  plus(D,A)
  tagged E,ArrayHole
  jz(T,3f)
  ld(E,D,8)
  imm(F,Tag)
  cmp E,F
  eq Lthrow_uninitialized
  ld(E,E,0)
3:
  imm(C,32)
  allocate KIND_CONTEXT
  st(E,C,0)
  st(C,D,8)
4:
  interp_next

Linterp_load_cell:
  imm(A,0)
  jump 1f
Linterp_store_cell:
  imm(A,1)
1:
  ld16(c,J,2)
// In: A = 0 load or 1 store, C = slot
Linterp_cell_slot:
  ld16(b,J,0)
  plus(J,4)
  ld(D,K,FRAME_CONTEXT)
2:
  jz(B,3f)
  ld(D,D,0)
  minus(B,1)
  jump 2b
3:
  shlq(C,3)
  plus(D,C)
  ld(D,D,8)
  imm(E,Tag)
  cmp D,E
  eq Lthrow_uninitialized
  jnz(A,4f)
  ld(R,D,0)
  interp_next
4:
  st(R,D,0)
  interp_next

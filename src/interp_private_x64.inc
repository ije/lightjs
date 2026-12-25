// Private fields through the offset that a site remembers.

// Find the entry at offset A of the private record of receiver C.
// Out: C = record. Clobbers: D, T and flags
.macro private_entry name,miss
  mov D,ObjTag
  xor C,D
  mov T,C
  sub T,S
  cmp T,SCRIPT_SIZE
  jae \miss
  mov C,[C+NONEXT]
  test C,C
  jns \miss
  untag C
  and C,-8
  cmp A,[C+PRIVATE_USED]
  jae \miss
  cmp \name,[C+A]
  jne \miss
.endm

// In: J = operands of GetPrivate, R = private name
// Out: ZF = 1 and R = value, or ZF = 0
// Clobbers: A, B, C, D, F, T. Preserves: E, G, H, P, K, J, S
Linterp_private_load:
  movsx T,word ptr [J]
  mov C,[K+T*8]
  movzx eax,word ptr [J+2]
  test eax,1
  jnz 1f
  private_entry R,9f
  mov R,[C+A+PRIVATE_VALUE]
  ret
1:
  // A method: the record holds the table of its class under the brand.
  mov F,R
  cell_ptr F
  mov B,[F+SYMBOL_BRAND]
  dec A
  private_entry B,9f
  mov D,[C+A+PRIVATE_VALUE]
  add D,[F+SYMBOL_METHOD]
  cmp qword ptr [D+PROP_FLAGS-PROP_VALUE],0
  jne 9f
  mov R,[D]
  ret
9:
  test S,S
  ret

// In: J = operands of SetPrivate, R = value
// Out: ZF = 1 if the value is stored
// Clobbers: A, B, C, D, T. Preserves: E-H, P, K, J, S, R
Linterp_private_store:
  movsx T,word ptr [J]
  mov C,[K+T*8]
  movsx T,word ptr [J+2]
  mov B,[K+T*8]
  movzx eax,word ptr [J+4]
  private_entry B,9b
  mov [C+A+PRIVATE_VALUE],R
  ret

Linterp_op_GetPrivate:
  call Linterp_private_load
  je 1f
  movsx T,word ptr [J]
  mov C,[K+T*8]
  mov B,R
  lea D,[J+2]
  call Lprivate_learn
  call Lprivate_get
  mov R,A
1:
  add J,4
  jmp Linterp_dispatch
Linterp_op_SetPrivate:
  call Linterp_private_store
  je 1f
  movsx T,word ptr [J]
  mov C,[K+T*8]
  movsx T,word ptr [J+2]
  mov B,[K+T*8]
  lea D,[J+4]
  call Lprivate_learn
  mov A,R
  call Lprivate_set
1:
  add J,6
  jmp Linterp_dispatch

// The same from native code with J at the opcode. A miss runs the bytecode.
Ljit_get_private:
  add J,2
  call Linterp_private_load
  lea J,[J-2]
  jne Ljit_step
  ret
Ljit_set_private:
  add J,2
  call Linterp_private_store
  lea J,[J-2]
  jne Ljit_step
  ret

// Private fields through the offset that a site remembers.

// Turn receiver C of the kind in offset A into the object with its record.
// Out: A = offset without the kind. Clobbers: D, T and flags
Linterp_private_holder:
  mov D,A
  and D,PRIVATE_KIND
  xor A,D
  mov T,D
  shl T,48
  xor C,T
  cmp D,PRIVATE_ARRAY
  jne 1f
  mov D,ObjTag
  xor D,C
  mov T,D
  sub T,S
  cmp T,SCRIPT_SIZE
  jae 1f
  mov C,[D+ARR_BACKING]
1:
  ret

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
  test eax,PRIVATE_KIND
  jz 2f
  call Linterp_private_holder
2:
  test eax,PRIVATE_METHOD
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
  test eax,PRIVATE_KIND
  jz 1f
  call Linterp_private_holder
1:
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

Linterp_op_DefinePrivate:
  movzx T,word ptr [J]
  mov B,[K+FRAME_CONSTS]
  mov B,[B+T*8]
  mov A,R
  mov C,OwnData
  mov E,[K+FRAME_THIS]
  call Lclass_private_install
  add J,6
  jmp Linterp_dispatch

// In: J = operand of HasPrivate, R = object
// Out: D as from Lprivate_test
Linterp_private_probe:
  movsx T,word ptr [J]
  mov B,[K+T*8]
  mov C,R
  jmp Lprivate_test
Linterp_op_HasPrivate:
  call Linterp_private_probe
  cmp D,1
  ja 1f
  add J,2
  mov R,Tag+2
  add R,D
  jmp Linterp_dispatch
1:
  interp_reg B
  mov C,InOp
  jmp Linterp_bin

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
Ljit_has_private:
  add J,2
  call Linterp_private_probe
  sub J,2
  cmp D,1
  ja Ljit_step
  mov R,Tag+2
  add R,D
  ret

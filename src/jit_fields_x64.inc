// Runtime code: B = value and C = key to raw array B and index T. Branch to
// 1f on another receiver or an index outside the dense elements.
.macro jit_array_index
  sub B,[S+JIT_AT_ARRAY]
  cmp B,SCRIPT_SIZE
  jae 1f
  add B,S
  movq xmm0,C
  cvttsd2si T,xmm0
  cmp T,[B+ARR_LENGTH]
  jae 1f
  pxor xmm1,xmm1
  cvtsi2sd xmm1,T
  ucomisd xmm0,xmm1
  jne 1f
.endm

Ljit_field:
  jit_template_begin
    mov C,[K+JIT_DISP32]
  jit_template_end
  jit_slot
  jit_pc K
  // Own fields read the cache in place. The rest share one routine.
  cmp dword ptr [K+6],0
  jg 3f
  cmp word ptr [K],OP_GetNamed
  jne 1f
  jit_runtime Ljit_get_field
  jmp Ljit_next
1:
  jit_runtime Ljit_set_field
  jmp Ljit_next
3:
  jit_template_begin
    sub C,[S+JIT_AT_OBJECT]
    cmp C,SCRIPT_SIZE
    jae 1f
Ljit_field_miss_1:
    add C,S
    mov D,[C+OBJ_KIND]
    cmp D,[J+10]
    jne 1f
Ljit_field_miss_2:
    mov eax,[J+6]
    test eax,eax
    jle 1f
Ljit_field_miss_3:
1:
  jit_template_end
  mov [R+JIT_MARK],J
  cmp qword ptr [K+18],0
  je 4f
  jit_template_begin
    mov H,[J+18]
    test H,H
    jz 2f
    cmp H,[C+A-8]
    jne 1f
2:
    mov R,[C+A]
    jmp 1f
1:
  jit_template_end
  jmp 5f
4:
  jit_template_begin
    cmp qword ptr [J+18],0
    jne 1f
    mov R,[C+A]
    jmp 1f
1:
  jit_template_end
5:
  cmp word ptr [K],OP_GetNamed
  je 6f
  mov byte ptr [J-5],0x89
6:
  // Point the short branches of the first template at the call.
  mov A,[R+JIT_MARK]
  mov B,J
  sub B,A
  add [A-1],sil
  .set Ljit_field_kind,Ljit_field_miss_2-Ljit_field_miss_3-1
  add [A+Ljit_field_kind],sil
  .set Ljit_field_tag,Ljit_field_miss_1-Ljit_field_miss_3-1
  add [A+Ljit_field_tag],sil
  mov byte ptr [J-1],JIT_RUNTIME_SIZE
  cmp word ptr [K],OP_GetNamed
  jne 7f
  jit_runtime Ljit_get_other
  jmp Ljit_next
7:
  jit_runtime Ljit_set_field
  jmp Ljit_next
Ljit_private:
  jit_pc K
  cmp word ptr [K],OP_GetPrivate
  jne 1f
  jit_runtime Ljit_get_private
  jmp Ljit_next
1:
  jit_runtime Ljit_set_private
  jmp Ljit_next
Ljit_element:
  jit_template_begin
    mov B,[K+JIT_DISP32]
  jit_template_end
  jit_slot
  cmp word ptr [K],OP_GetKeyed
  jne 2f
  jit_template_begin
    mov C,R
    jit_array_index
    mov B,[B+ARR_ELEMENTS]
    mov C,[B+T*8]
    cmp C,[S+JIT_AT_HOLE]
    je 1f
    mov R,C
    array_value R
    jmp 1f
1:
  jit_template_end
  mov byte ptr [J-1],JIT_STEP_SIZE
  jit_pc K
  jit_runtime Ljit_get_element
  jmp Ljit_next
2:
  jit_template_begin
    mov C,[K+JIT_DISP32]
  jit_template_end
  jit_slot 4
  jit_template_begin
    jit_array_index
    test dword ptr [B+ARR_CAPACITY],FROZEN_FLAG+INT_ELEMENTS
    jnz 1f
    cmp R,[S+JIT_AT_TAG]
    jb 2f
    and dword ptr [B+ARR_CAPACITY],~DOUBLE_ELEMENTS
2:
    mov B,[B+ARR_ELEMENTS]
    mov D,[S+JIT_AT_HOLE]
    cmp [B+T*8],D
    je 1f
    mov [B+T*8],R
    jmp 1f
1:
  jit_template_end
  mov byte ptr [J-1],JIT_STEP_SIZE
  jit_pc K
  jit_runtime Ljit_set_element
  jmp Ljit_next
Ljit_fast:
  // A successful access jumps past the interpreter call on a miss.
  mov byte ptr [J-1],JIT_STEP_SIZE
  jmp Ljit_generic

// Select the width and extension of an integer view element.
.macro jit_view_int out,out32,base,index,kind
  cmp \kind,5
  jae 971f
  jit_template_begin
    movsx \out,byte ptr [\base+\index]
  jit_template_end
  test \kind,\kind
  jz 973f
  cmp \kind,3
  jb 972f
  or byte ptr [J-1],0x40
  inc byte ptr [J-3]
  cmp \kind,3
  je 973f
972:
  and byte ptr [J-3],0xf7
  jmp 973f
971:
  cmp \kind,5
  jne 974f
  jit_template_begin
    movsxd \out,dword ptr [\base+\index*4]
  jit_template_end
  jmp 973f
974:
  jit_template_begin
    mov \out32,[\base+\index*4]
  jit_template_end
973:
.endm

Ljit_typed:
  jit_template_begin
    mov B,[K+JIT_DISP32]
  jit_template_end
  jit_slot
  mov E,[R+JIT_OP]
  sub E,OP_GetTyped
  cmp E,9
  jae 1f
  jit_template_begin
    mov C,R
  jit_template_end
  jmp 2f
1:
  sub E,9
  jit_template_begin
    mov C,[K+JIT_DISP32]
  jit_template_end
  jit_slot 4
2:
  jit_template_begin
    sub B,[S+JIT_AT_OBJECT]
    cmp B,SCRIPT_SIZE
    jae 1f
    add B,S
    cmp qword ptr [B+8],TypedMarker
    jne 1f
    cmp qword ptr [B+TYPED_KIND],TypedMarker
Ljit_view_end:
    jne 1f
    movq xmm0,C
    cvttsd2si T,xmm0
    cmp T,[B+TYPED_COUNT]
    jae 1f
    cvtsi2sd xmm1,T
    ucomisd xmm0,xmm1
    jne 1f
    mov D,[B+TYPED_DATA]
    jmp 1f
1:
  jit_template_end
  .set Ljit_kind,Ljit_view_end-999b-4
  add [J+Ljit_kind],de
  mov byte ptr [J-1],JIT_STEP_SIZE+2
  mov [R+JIT_MARK],J
  jit_step
  mov byte ptr [J],0xeb
  add J,2
  mov [R+JIT_TMP],J
  cmp qword ptr [R+JIT_OP],OP_SetTyped
  jae Ljit_typed_store
  cmp E,7
  jae Ljit_typed_float
  jit_view_int R,dr,D,T,E
  jit_template_begin
    to_double R
  jit_template_end
  jmp Ljit_join
Ljit_typed_float:
  cmp E,7
  jne 1f
  jit_template_begin
    cvtss2sd xmm0,dword ptr [D+T*4]
  jit_template_end
  jmp Ljit_nan
1:
  jit_template_begin
    movsd xmm0,qword ptr [D+T*8]
  jit_template_end
  jmp Ljit_nan

Ljit_typed_store:
  jit_template_begin
    test byte ptr [B+TYPED_FLAGS],TB_IMMUTABLE
    jnz 1f
    mov A,Tag
    cmp R,A
    jb 2f
1:
    jmp 2f
2:
  jit_template_end
  mov A,[R+JIT_MARK]
  sub A,J
  mov [J-1],al
  cmp E,7
  jae 4f
  jit_template_begin
    movq xmm0,R
    cvttsd2si A,xmm0
    mov B,0x8000000000000000
    cmp A,B
    je 1f
1:
  jit_template_end
  mov B,[R+JIT_MARK]
  sub B,J
  mov [J-1],sil
  cmp E,3
  jae 1f
  jit_template_begin
    mov [D+T],al
  jit_template_end
  jmp Ljit_join
1:
  cmp E,5
  jae 2f
  jit_template_begin
    mov [D+T*2],ax
  jit_template_end
  jmp Ljit_join
2:
  jit_template_begin
    mov [D+T*4],eax
  jit_template_end
  jmp Ljit_join
4:
  cmp E,7
  jne 5f
  jit_template_begin
    movq xmm0,R
    cvtsd2ss xmm0,xmm0
    movss dword ptr [D+T*4],xmm0
  jit_template_end
  jmp Ljit_join
5:
  jit_template_begin
    mov [D+T*8],R
  jit_template_end
  jmp Ljit_join

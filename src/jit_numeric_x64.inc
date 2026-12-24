Ljit_const:
  op_literal K,P
  jit_movabs JIT_MOV_R,A
  jmp Ljit_next
Ljit_load:
  jit_template_begin
    mov R,[K+JIT_DISP32]
  jit_template_end
  jit_slot
  jmp Ljit_next
Ljit_store:
  jit_template_begin
    mov [K+JIT_DISP32],R
  jit_template_end
  jit_slot
  jmp Ljit_next
Ljit_move:
  jit_template_begin
    mov A,[K+JIT_DISP32]
  jit_template_end
  jit_slot
  jit_template_begin
    mov [K+JIT_DISP32],A
  jit_template_end
  jit_slot 4
  jmp Ljit_next
Ljit_global:
  jit_template_begin
    mov R,[P+JIT_DISP32]
  jit_template_end
  cmp word ptr [K],OP_LdaGlobal
  je 1f
  mov byte ptr [J-7],0x89
1:
  mov eax,[K+2]
  shl eax,3
  mov [J-4],eax
  jmp Ljit_next

// Emit A = truth value of R. A boolean needs no call.
.macro jit_boolean
  jit_template_begin
    mov A,R
    sub A,[S+JIT_AT_FALSE]
    cmp A,1
    jbe 1f
1:
  jit_template_end
  mov byte ptr [J-1],JIT_RUNTIME_SIZE
  jit_runtime Ljit_truthy
.endm

Ljit_invert:
  jit_boolean
  jit_template_begin
    xor eax,1
    mov R,[S+JIT_AT_FALSE]
    add R,A
  jit_template_end
  jmp Ljit_next

Ljit_negate:
  jit_template_begin
    mov A,[S+JIT_AT_TAG]
    cmp R,A
    jae 1f
    btc R,63
    cmp R,A
    jb 2f
    mov R,[S+JIT_AT_NAN]
2:
    jmp 1f
1:
  jit_template_end
  jmp Ljit_fast
Ljit_increment:
  jit_template_begin
    cmp R,[S+JIT_AT_TAG]
    jb 1f
1:
  jit_template_end
  mov [R+JIT_MARK],J
  jit_step
  mov byte ptr [J],0xeb
  add J,2
  mov [R+JIT_TMP],J
  jit_template_begin
    movq xmm0,R
    mov A,One
    movq xmm1,A
  jit_template_end
  mov A,[R+JIT_MARK]
  mov B,[R+JIT_TMP]
  sub B,A
  mov [A-1],sil
  mov byte ptr [J+2],0x58
  cmp word ptr [K],OP_Inc
  je Ljit_math
  mov byte ptr [J+2],0x5c
  jmp Ljit_math

Ljit_binary:
  cmp A,OP_Mod
  je Ljit_modulo
  jit_template_begin
    mov B,[K+JIT_DISP32]
  jit_template_end
  jit_slot
  jit_template_begin
    mov A,[S+JIT_AT_TAG]
    cmp B,A
    jae 1f
    cmp R,A
    jb 2f
1:
2:
  jit_template_end
  mov [R+JIT_MARK],J
  jit_pc K
  mov A,[R+JIT_OP]
  cmp A,OP_TestEq
  jb 1f
  jit_runtime Ljit_equal
  jmp 2f
1:
  jit_runtime Ljit_operate
2:
  mov byte ptr [J],0xeb
  add J,2
  mov [R+JIT_TMP],J
  mov A,[R+JIT_MARK]
  mov B,J
  sub B,A
  mov [A-1],sil
  jit_template_begin
    movq xmm0,B
    movq xmm1,R
  jit_template_end
  mov A,[R+JIT_OP]
  cmp A,OP_BitOr
  jb 1f
  cmp A,OP_TestLt
  jb Ljit_bits
  jmp Ljit_compare
1:
  lea B,[rip+Ljit_math_ops-OP_Add]
  movzx eax,byte ptr [B+A]
  mov [J+2],al
Ljit_math:
  mov word ptr [J],0x0ff2
  mov byte ptr [J+3],0xc1
  add J,4
Ljit_nan:
  jit_template_begin
    ucomisd xmm0,xmm0
    movq R,xmm0
    jnp 1f
    mov R,[S+JIT_AT_NAN]
1:
  jit_template_end
Ljit_join:
  mov A,[R+JIT_TMP]
  mov B,J
  sub B,A
  mov [A-1],sil
  jmp Ljit_next
Ljit_math_ops:
  .byte 0x58,0x5c,0x59,0x5e
Ljit_bits:
  jit_template_begin
    cvttsd2si H,xmm0
    cvttsd2si D,xmm1
    mov T,0x8000000000000000
    cmp H,T
    je 1f
    cmp D,T
    jne 2f
1:
    jmp 3f
2:
3:
  jit_template_end
  mov A,[R+JIT_MARK]
  sub A,J
  mov [J-1],al
  jit_template_begin
    or r11d,ecx
  jit_template_end
  mov A,[R+JIT_OP]
  lea B,[rip+Ljit_bit_ops-2*OP_BitOr]
  movzx edx,word ptr [B+A*2]
  mov [J-2],dx
  cmp A,OP_Shr
  je 1f
  jit_template_begin
    movsxd R,r11d
  jit_template_end
  jmp 2f
1:
  jit_template_begin
    mov dr,r11d
  jit_template_end
2:
  jit_template_begin
    to_double R
  jit_template_end
  jmp Ljit_join
Ljit_bit_ops:
  .word 0xcb09,0xcb21,0xcb31,0xe3d3,0xfbd3,0xebd3
Ljit_compare:
  cmp A,OP_TestEq
  jae 2f
  jit_template_begin
    ucomisd xmm0,xmm1
  jit_template_end
  mov A,[R+JIT_OP]
  test A,1
  jz 1f
  mov byte ptr [J-1],0xc8
1:
  cmp A,OP_TestLe
  mov word ptr [J],0x970f
  jb 1f
  mov byte ptr [J+1],0x93
1:
  mov byte ptr [J+2],0xc2
  add J,3
  jmp 4f
2:
  test A,1
  jz 3f
  jit_template_begin
    ucomisd xmm0,xmm1
    sete dl
    setnp cl
    and dl,cl
  jit_template_end
  jmp 4f
3:
  jit_template_begin
    ucomisd xmm0,xmm1
    setne dl
    setp cl
    or dl,cl
  jit_template_end
4:
  jit_template_begin
    movzx eax,dl
    mov R,[S+JIT_AT_FALSE]
    add R,A
  jit_template_end
  jmp Ljit_join

// Integers up to 2^31 with a positive divisor use a division. A zero
// result keeps the sign of the dividend, so a negative one takes the call.
Ljit_modulo:
  jit_template_begin
    movq xmm0,[K+JIT_DISP32]
  jit_template_end
  jit_slot
  jit_template_begin
    movq xmm1,R
    cvttsd2si eax,xmm0
    cvttsd2si ecx,xmm1
    pxor xmm2,xmm2
    cvtsi2sd xmm2,eax
    pxor xmm3,xmm3
    cvtsi2sd xmm3,ecx
    ucomisd xmm0,xmm2
    jne 1f
    jp 1f
    ucomisd xmm1,xmm3
    jne 1f
    jp 1f
    test ecx,ecx
    jle 1f
    movq B,xmm0
    test B,B
    js 1f
    xor edx,edx
    div ecx
    mov R,C
    to_double R
    jmp 1f
1:
  jit_template_end
  mov byte ptr [J-1],JIT_STEP_SIZE
  jit_pc K
  jit_runtime Ljit_operate
  jmp Ljit_next

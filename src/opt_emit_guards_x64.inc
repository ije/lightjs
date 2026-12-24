// Allocation falls through here with R = arena and J = code start.
// Guard hoisted inputs before entering the body at Lopt_ready.
Lopt_emit_guards:
  lea K,[R+OPT_NODES+NODE_SIZE]
  jit_template_begin
    // The direct entry skips these two bytes and passes D = 1.
    xor ecx,ecx
  jit_template_end
  cmp qword ptr [R+OPT_CALLS],0
  je Lopt_inputs
  // A private call frame keeps the results alive across pure calls.
  // Returning here releases all of them, including on guard failure.
  jit_template_begin
    test D,D
    jnz 1f
    opt_jump_baseline
1:
  jit_template_end
  opt_fallback
  jit_template_begin
    push R
    sub SP,32
    call 1f
    add SP,32
    test A,A
    jnz 2f
    pop R
    ret
2:
    add SP,8
    ret
1:
  jit_template_end
  xor E,E
Lopt_invoke:
  mov F,[R+OPT_SITES+E*8]
  mov A,[F+NODE_IMM]
  add A,2
  jit_movabs JIT_MOV_B,A
  mov A,[P+FNDESC_CONSTS]
  jit_movabs JIT_MOV_H,A
  jit_runtime Ljit_invoke_this
  jit_template_begin
    test A,A
    jnz 1f
    ret
1:
    mov [SP+8],R
  jit_template_end
  mov al,[F+NODE_C]
  mov [J-1],al
  inc E
  cmp E,[R+OPT_CALLS]
  jb Lopt_invoke
  jit_template_begin
    mov D,1
  jit_template_end
Lopt_inputs:
  jit_template_begin
    mov T,Tag
  jit_template_end
  xor E,E
Lopt_array_guard:
  cmp E,[R+OPT_ARRAYS]
  jae Lopt_fields
  mov H,[R+OPT_ARRAY+E*8]
  mov A,[H+NODE_IMM]
  jit_template_begin
    mov A,[K+JIT_DISP32]
  jit_template_end
  mov [J-4],eax
  cmp byte ptr [R+OPT_DISJOINT],0
  je 3f
  xor F,F
1:
  cmp F,E
  jae 3f
  mov A,[R+OPT_ARRAY+F*8]
  mov A,[A+NODE_IMM]
  jit_template_begin
    cmp A,[K+JIT_DISP32]
  jit_template_end
  mov [J-4],eax
  jit_template_begin
    jne 2f
    opt_jump_baseline
2:
  jit_template_end
  opt_fallback
  inc F
  jmp 1b
3:
  cmp dword ptr [H+NODE_NEXT],0
  jne Lopt_view_guard
  jit_template_begin
    mov H,ArrTag
    xor A,H
    mov H,A
    sub H,S
    cmp H,SCRIPT_SIZE
    jae 3f
    cmp qword ptr [A+24],0
    jne 3f
    test dword ptr [A+8],FROZEN_FLAG
    jz 2f
3:
    opt_jump_baseline
2:
  jit_template_end
  opt_fallback
  cmp byte ptr [R+OPT_INTS],0
  je 4f
  jit_runtime Larray_ints
  jmp 6f
4:
  cmp qword ptr [R+OPT_TRIP],0
  je 5f
  jit_runtime Larray_doubles
6:
  jit_template_begin
    je 2f
    opt_jump_baseline
2:
  jit_template_end
  opt_fallback
5:
  test E,E
  jnz 3f
  jit_template_begin
    mov G,[A]
    mov F,[A+16]
  jit_template_end
  jmp 1f
3:
  cmp E,1
  jne 1f
  jit_template_begin
    mov C,[A]
    mov E,[A+16]
  jit_template_end
1:
  inc E
  jmp Lopt_array_guard
Lopt_view_guard:
  // Overlapping views need not have the same identity. A typed write
  // must be the only store and the last memory operation.
  cmp byte ptr [R+OPT_DISJOINT],0
  jne Ljit_fail
  cmp qword ptr [R+OPT_STORE],1
  ja Ljit_fail
  jit_template_begin
    mov H,ObjTag
    xor A,H
    mov H,A
    sub H,S
    cmp H,SCRIPT_SIZE
    jae 3f
    cmp qword ptr [A+8],TypedMarker
    jne 3f
    test byte ptr [A+TYPED_FLAGS],TB_IMMUTABLE
    jnz 3f
    cmp qword ptr [A+TYPED_KIND],TypedMarker-1
Lopt_view_end:
    je 2f
3:
    opt_jump_baseline
2:
  jit_template_end
  .set Lopt_kind_patch,Lopt_view_end-999b-4
  mov eax,[H+NODE_NEXT]
  add [J+Lopt_kind_patch],eax
  opt_fallback
  test E,E
  jnz 2f
  jit_template_begin
    mov G,[A+TYPED_COUNT]
    mov F,[A+TYPED_DATA]
  jit_template_end
  jmp 1b
2:
  jit_template_begin
    mov C,[A+TYPED_COUNT]
    mov E,[A+TYPED_DATA]
  jit_template_end
  jmp 1b
Lopt_fields:
  mov H,[R+OPT_FIELD]
  test H,H
  jz Lopt_preheader_node
  cmp qword ptr [R+OPT_PARENT],0
  cmovne H,[R+OPT_PARENT]
  jit_template_begin
    mov E,[K+JIT_DISP32]
  jit_template_end
  mov eax,[R+OPT_RECEIVER]
  mov [J-4],eax
  xor F,F
Lopt_field_guard:
  jit_template_begin
    mov A,ObjTag
    xor E,A
    mov A,E
    sub A,S
    cmp A,SCRIPT_SIZE
    jae 8f
    mov A,JIT_IMM64
Lopt_kind_end:
    cmp [E+8],A
    je 9f
8:
    opt_miss
9:
  jit_template_end
  .set Lopt_kind,Lopt_kind_end-999b-8
  opt_fallback
  mov A,[H+10]
  mov [J+Lopt_kind],A
Lopt_field_key:
  cmp qword ptr [H+18],0
  je 2f
  jit_template_begin
    mov A,JIT_IMM64
Lopt_key_end:
    cmp [E+JIT_DISP32],A
Lopt_offset_end:
    je 9f
    opt_miss
9:
  jit_template_end
  .set Lopt_offset,Lopt_offset_end-999b-4
  .set Lopt_key,Lopt_key_end-999b-8
  opt_fallback
  mov eax,[H+6]
  sub eax,8
  mov [J+Lopt_offset],eax
  mov A,[H+18]
  mov [J+Lopt_key],A
2:
  cmp H,[R+OPT_PARENT]
  jne Lopt_other_fields
  jit_template_begin
    mov E,[E+JIT_DISP32]
  jit_template_end
  mov eax,[H+6]
  mov [J-4],eax
  mov H,[R+OPT_FIELD]
  jmp Lopt_field_guard
Lopt_other_fields:
  inc F
  cmp F,[R+OPT_FIELDS]
  jae Lopt_preheader_node
  mov H,[R+OPT_FIELD+F*8]
  jmp Lopt_field_key
Lopt_preheader_node:
  test byte ptr [K+NODE_FLAGS],NODE_PRE
  jz Lopt_preheader_next
  cmp byte ptr [K+NODE_REP],REP_RAW
  je Lopt_preheader_next
  mov A,[K+NODE_IMM]
  cmp byte ptr [K+NODE_OP],SSAOP_LENGTH
  jne 5f
  mov B,10
  cmp dword ptr [A+NODE_C],0
  je 6f
  mov B,2
6:
  movzx eax,byte ptr [K+NODE_REG]
  mov C,SSE_CVTSI2SD
  call Lopt_xmm
  jmp Lopt_preheader_next
5:
  cmp byte ptr [K+NODE_OP],SSAOP_CONST
  jne 2f
  jit_movabs JIT_MOV_A,A
  jmp Lopt_preheader_result
2:
  // Guards precede every effect. The retained baseline code can
  // restart here with the original frame and accumulator.
  cmp byte ptr [K+NODE_OP],OP_LdaGlobal
  jne 2f
  jit_template_begin
    mov A,[P+JIT_DISP32]
  jit_template_end
  jmp 8f
2:
  cmp byte ptr [K+NODE_OP],OP_GetNamed
  jne 2f
  add A,2
  jit_movabs JIT_MOV_B,A
  mov eax,[K+NODE_A]
  test A,A
  jnz 6f
  jit_template_begin
    mov C,[K+JIT_DISP32]
  jit_template_end
  mov eax,[K+NODE_C]
  jmp 5f
6:
  shl A,NODE_SHIFT
  cmp byte ptr [R+OPT_NODES+A+NODE_OP],OP_Call
  jne 6f
  jit_template_begin
    mov C,[SP+JIT_DISP32]
  jit_template_end
  mov eax,[R+OPT_NODES+A+NODE_C]
  jmp 5f
6:
  jit_template_begin
    mov C,[P+JIT_DISP32]
  jit_template_end
  mov eax,[R+OPT_NODES+A+NODE_IMM]
5:
  mov [J-4],eax
  mov A,[K+NODE_IMM]
  cmp dword ptr [A+6],0
  jl 6f
  // Inline a numeric input from a second receiver. Keep the first
  // receiver in E and the direct-call flag in F across the lookup.
  jit_template_begin
    mov F,D
    interp_receiver 971f,971f
    mov eax,[B+4]
    test eax,eax
    jle 972f
    interp_inline_key 971f
    mov A,[C+A]
    jmp 973f
972:
    js 971f
    interp_descriptor 971f
    test qword ptr [D+24],~(WRITABLE+CONFIG+ENUMERABLE)
    jnz 971f
    mov A,[D+16]
973:
    mov D,F
    mov T,Tag
    cmp A,T
    jb 974f
971:
    opt_miss F
974:
  jit_template_end
  opt_fallback
  jmp Lopt_preheader_result
6:
  jit_runtime Ljit_read_field
  jmp Lopt_number
2:
  cmp byte ptr [K+NODE_OP],SSAOP_PICK
  je 7f
  cmp byte ptr [K+NODE_OP],OP_LdaContext
  jne 9f
  jit_template_begin
    mov H,[K+FRAME_CONTEXT]
  jit_template_end
  cmp byte ptr [R+OPT_LOOP],0
  jne 62f
  jit_template_begin
    test D,D
    jz 63f
    mov H,FnTag
    xor H,[K+FRAME_CALLEE]
    mov H,[H+32]
63:
  jit_template_end
62:
  shr A,32
  jz 61f
60:
  jit_template_begin
    mov H,[H]
  jit_template_end
  dec A
  jnz 60b
61:
  jit_template_begin
    mov A,[H+JIT_DISP32]
  jit_template_end
  mov eax,[K+NODE_IMM]
  jmp 8f
9:
  jit_template_begin
    mov A,[K+JIT_DISP32]
  jit_template_end
  jmp 8f
7:
  jit_template_begin
    mov A,[E+JIT_DISP32]
  jit_template_end
8:
  mov [J-4],eax
  test byte ptr [K+NODE_FLAGS],NODE_CHECKED
  jz 7f
  jit_template_begin
    movq xmm0,A
    cvttsd2si B,xmm0
    cmp B,0x7fffffff
    ja 6f
    cvtsi2sd xmm0,B
    movq H,xmm0
    cmp A,H
    je 5f
6:
    opt_jump_baseline
5:
  jit_template_end
  opt_fallback
  jmp Lopt_preheader_result
7:
Lopt_number:
  jit_template_begin
    cmp A,T
    jb 5f
    opt_miss
5:
  jit_template_end
  opt_fallback
Lopt_preheader_result:
  movzx eax,byte ptr [K+NODE_REG]
  cmp A,OPT_SPILL_BASE
  jae Lopt_preheader_next
  mov B,0
  mov C,SSE_MOVQ_TO_XMM
  call Lopt_xmm
Lopt_preheader_next:
  add K,NODE_SIZE
  cmp K,[R+OPT_END]
  jb Lopt_preheader_node
  jmp Lopt_stream_regs

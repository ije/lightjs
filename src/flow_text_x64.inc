// Text and other primitives in the object tier. The runtime runs no other
// code for them, so values keep their registers and all facts stay valid.
// FL_COLD marks a second guess at one instruction: numbers or arrays first,
// then text.


// Load operand value C into rdx and the accumulator value A into rax, call
// Lflow_run_text with the token B.
// Out: ZF = 0 if the result is known to be text, at compile time
// Clobbers: E, F, G
Lflow_text_operands:
  mov E,C
  mov F,A
  mov G,B
  call Lflow_guard_throw
  mov A,F
  mov B,RG_A
  call Lflow_tagged
  mov A,E
  mov B,RG_C
  call Lflow_tagged
  mov A,RG_D
  mov C,G
  call Lflow_const32
  flow_call Lflow_run_text
  flow_guard CC_NE
  flow_value C,E
  flow_value D,F
  mov al,[C+V_TYPE]
  cmp al,VT_STRING
  je 1f
  mov al,[D+V_TYPE]
  cmp al,VT_STRING
  je 1f
  cmp A,A
  ret
1:
  test SP,SP
  ret

// The result of a runtime call is in rcx. In: ZF = 0 if it is text
Lflow_text_result:
  setne al
  movzx eax,al
  mov E,A
  inc qword ptr [R+FL_ERA]
  call Lflow_result
  test E,E
  mov E,A
  jz 1f
  mov byte ptr [C+V_TYPE],VT_STRING
1:
  flow_reg FX_LOAD,B,RG_D
  mov A,E
  jmp Lflow_define

// a + b if one of them is text. In: E, F = values
Lflow_add_text:
  mov C,E
  mov A,F
  mov B,43
  call Lflow_text_operands
  jmp Lflow_text_result
// Out: ZF = 1 if value E or F is text. Clobbers: C
Lflow_has_text:
  flow_value C,E
  cmp byte ptr [C+V_TYPE],VT_STRING
  je 1f
  flow_value C,F
  cmp byte ptr [C+V_TYPE],VT_STRING
1:
  ret

Lflow_op_binary:
  call Lflow_nospec
  test A,A
  jnz Lflow_op_generic
  cmp word ptr [K+4],InOp
  je Lflow_op_in
  cmp word ptr [K+4],TOK_APPEND
  jne Lflow_op_generic
  flow_slot 2
  call Lflow_get
  mov E,A
  flow_acc
  mov C,E
  mov B,TOK_APPEND
  call Lflow_text_operands
  jmp Lflow_text_result

// key in object, for objects without a proxy
Lflow_op_in:
  call Lflow_guard_throw
  flow_slot 2
  call Lflow_get
  mov E,A
  flow_acc
  mov B,RG_C
  call Lflow_tagged
  mov A,E
  mov B,RG_A
  call Lflow_tagged
  flow_call Lflow_run_in
  flow_guard CC_NE
// The result of a runtime call is the boolean in rcx.
Lflow_boolean_in_rcx:
  inc qword ptr [R+FL_ERA]
  call Lflow_result
  mov E,A
  mov byte ptr [C+V_TYPE],VT_BOOL
  flow_reg FX_LOAD,B,RG_D
  mov A,E
  jmp Lflow_define

Lflow_op_unary:
  movzx eax,word ptr [K+2]
  cmp A,TOK_SEAL
  je Lflow_seal
  cmp A,Typeof
  je Lflow_typeof
  call Lflow_nospec
  cmp word ptr [K+2],126
  jne 1f
  call Lflow_try_bigint_unary
1:
  movzx edx,word ptr [K+2]
  test A,A
  jnz Lflow_op_generic
  cmp C,Template
  je Lflow_template
  cmp C,126
  jne Lflow_op_generic
  // ~a
  flow_acc
  flow_value C,A
  cmp byte ptr [C+V_TYPE],VT_NUMBER
  ja Lflow_op_generic
  mov G,RG_D
  call Lflow_integer
  flow_emit
    not ecx
    movsxd D,ecx
  flow_done
  call Lflow_result_number
  mov E,A
  mov F,B
  flow_reg FX_XORPD,F,F
  flow_reg FX_CVT,F,RG_D
  mov A,E
  jmp Lflow_define
// A read of a variable with an open append buffer
Lflow_seal:
  flow_acc
  flow_value C,A
  movzx ecx,byte ptr [C+V_TYPE]
  cmp D,VT_ANY
  je 1f
  cmp D,VT_STRING
  jne Lflow_advance
1:
  mov B,RG_A
  call Lflow_tagged
  flow_emit
    cmp A,[S+APPEND_OPEN]
    jne 1f
    mov qword ptr [S+APPEND_OPEN],0
1:
  flow_done
  jmp Lflow_advance
Lflow_typeof:
  flow_acc
  mov B,RG_A
  call Lflow_tagged
  flow_call Lflow_run_typeof
  test SP,SP
  jmp Lflow_text_result
Lflow_template:
  flow_acc
  mov E,A
  flow_value C,A
  cmp byte ptr [C+V_TYPE],VT_STRING
  je Lflow_advance
  call Lflow_guard_throw
  mov A,E
  mov B,RG_A
  call Lflow_tagged
  flow_call Lflow_run_template
  flow_guard CC_NE
  test SP,SP
  jmp Lflow_text_result

// s.length after the guess of an array failed. In: A = value
Lflow_text_length:
  mov E,A
  mov qword ptr [R+FL_COLD],1
  call Lflow_guard_throw
  mov A,E
  call Lflow_string
  mov A,E
  mov B,RG_A
  call Lflow_tagged
  flow_call Lflow_run_length
  inc qword ptr [R+FL_ERA]
  call Lflow_result_number
  mov E,A
  mov F,B
  flow_reg FX_TO_XMM,F,RG_D
  mov A,E
  jmp Lflow_define

// s[i]. In: A = value of s, F = value of i
Lflow_text_element:
  mov E,A
  mov qword ptr [R+FL_COLD],1
  call Lflow_guard_throw
  mov A,E
  call Lflow_string
  mov A,F
  call Lflow_number
  flow_reg FX_FROM_XMM,A,RG_D
  mov A,E
  mov B,RG_C
  call Lflow_tagged
  flow_call Lflow_run_element
  flow_guard CC_NE
  cmp A,A
  jmp Lflow_text_result

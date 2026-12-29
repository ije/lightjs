// BigInts in the object tier. A BigInt of up to 128 bits can be a word. Its low
// half is in a general register with V_RAW, and above 64 bits its high half in an
// XMM register. It gets a cell when it goes to a home, a call or an exit.
#define V_BITS      5       // range of a word, which includes the sign bit
#define V_SIGN      6       // 1 if the range has negative numbers
#define BIG_BITS    128
#define BIG_GUESS   65      // range of an unknown BigInt: 64 bits and a sign
#define BIG_FACTOR  55      // a longer factor leaves no room for that sign

// Of the operator at K. Only the first two last until Lflow_decide.
#define BG_BITS     FT_D    // range of the result or of both operands
#define BG_SIGN     FT_E
#define BG_LEFT     FT_A    // range of the operands, then their values
#define BG_LEFT_SIGN FT_B
#define BG_RIGHT    FT_C
#define BG_RIGHT_SIGN FT_F
#define BG_PLAIN    FT_G    // 1 to expect 64 bits without a sign
#define BG_FAILED   FT_H    // 1 if a guess failed here

#define FX_AND      (FX_W+0x23)
#define FX_XOR      (FX_W+0x33)
#define FX_ADC      (FX_W+0x13)
#define FX_SBB      (FX_W+0x1b)
#define FX_TEST     (FX_W+0x85)
#define FX_IMUL     (FX_W+FX_0F+0xaf)
#define FX_SHIFT    (FX_W+0xc1)
#define FX_SHLD     (FX_W+FX_0F+0xa4)
#define FX_SHRD     (FX_W+FX_0F+0xac)
#define FX_GROUP    (FX_W+0xf7)
#define SHIFT_LEFT  4
#define SHIFT_RIGHT 5
#define SHIFT_SIGNED 7
#define GROUP_MUL   4
#define GROUP_DIV   6
#define CC_L        12

// Compile the operator at K here if it had BigInts before or an operand is one.
// After a failed guess, an arithmetic operator calls the runtime.
// In: A and D from Lflow_nospec
// Out: returns with A and D if it is not for BigInts
// Clobbers: B, C, E, F, G, H, T, flags
Lflow_try_bigint:
  push A
  push D
  flow_slot 2
  call Lflow_get
  mov E,A
  flow_acc
  mov F,A
  jmp 1f
// The same for an operator with one operand
Lflow_try_bigint_unary:
  push A
  push D
  flow_acc
  mov F,A
  mov E,A
1:
  flow_value G,E
  flow_value H,F
  .irp record,G,H
    cmp byte ptr [\record+V_TYPE],VT_BIGINT
    je 2f
    cmp byte ptr [\record+V_TYPE],VT_ANY
    jne 9f
    test byte ptr [\record+V_FLAGS],VF_CONST
    jnz 9f
2:
  .endr
  xor C,C
  cmp byte ptr [G+V_TYPE],VT_BIGINT
  sete dl
  cmp byte ptr [H+V_TYPE],VT_BIGINT
  sete al
  or dl,al
  mov A,[SP+8]
  test A,A
  jnz 3f
  or C,[SP]
3:
  test C,C
  jz 9f
  add SP,24
  mov [R+BG_FAILED],A
  mov qword ptr [R+BG_PLAIN],0
  movzx eax,word ptr [K]
  lea C,[A-OP_TestLt]
  cmp C,OP_TestSne-OP_TestLt
  jbe Lflow_big_compare
  cmp A,OP_ToNumeric
  je Lflow_big_numeric
  cmp A,OP_Unary
  je Lflow_big_unary
  cmp A,OP_Inc
  je Lflow_big_unary
  cmp A,OP_Dec
  je Lflow_big_unary
  cmp A,OP_Neg
  je Lflow_big_unary
  cmp A,OP_Shr
  je Lflow_op_generic
  cmp qword ptr [R+BG_FAILED],0
  jne Lflow_big_run
  cmp A,OP_Mul
  je Lflow_big_multiply
  cmp A,OP_Shl
  je Lflow_big_left
  cmp A,OP_Sar
  je Lflow_big_right
  cmp A,OP_Div
  je Lflow_big_divide
  cmp A,OP_Mod
  je Lflow_big_divide
  jmp Lflow_big_linear
9:
  pop D
  pop A
  ret

// In: C = cell of at most four words
// Out: A = low half, C = high half, D = sign, 0 or -1
// Clobbers: B, T, flags
Lflow_big_halves:
  movsxd D,dword ptr [C+8]
  mov A,[C+24]
  shl A,32
  or A,[C+16]
  mov B,D
  mov T,[C]
  cmp T,16
  jbe 1f
  cmp T,24
  je 2f
  mov B,[C+40]
2:
  shl B,32
  or B,[C+32]
1:
  mov C,B
  ret

// The range of value A
// Out: A = bits, 0 if the code does not know it, D = 1 for a sign
// Clobbers: B, C, T, flags
Lflow_big_range:
  flow_value C,A
  test byte ptr [C+V_FLAGS],VF_CONST
  jnz 1f
  big_is_word C,2f
  movzx eax,byte ptr [C+V_BITS]
  movzx ecx,byte ptr [C+V_SIGN]
  ret
2:
  xor eax,eax
  xor ecx,ecx
  ret
1:
  mov C,[C+V_CONST]
  cell_ptr C
  mov eax,2*BIG_BITS
  xor ecx,ecx
  cmp qword ptr [C],BIG_CELL_MAX-16
  ja 9f
  call Lflow_big_halves
  xor A,D
  xor C,D
  neg D
  test C,C
  jz 3f
  bsr A,C
  add A,64
  jmp 4f
3:
  or A,1
  bsr A,A
4:
  lea A,[A+D+1]
9:
  ret

// The ranges of values E and F, or those that a guess gives them. The bytecode
// runs for longer constants.
// Clobbers: A, B, C, D, T, flags
Lflow_big_ranges:
  mov A,E
  call Lflow_big_expected
  mov [R+BG_LEFT],A
  mov [R+BG_LEFT_SIGN],D
  mov A,F
  call Lflow_big_expected
  mov [R+BG_RIGHT],A
  mov [R+BG_RIGHT_SIGN],D
  cmp A,BIG_BITS
  ja Lflow_op_generic
  cmp qword ptr [R+BG_LEFT],BIG_BITS
  ja Lflow_op_generic
  ret
Lflow_big_expected:
  call Lflow_big_range
  test A,A
  jnz 1f
  mov eax,64
  cmp qword ptr [R+BG_PLAIN],0
  jne 1f
  mov eax,BIG_GUESS
  mov ecx,1
1:
  ret

// Out: A = bits that hold both operands, D = 1 for a sign
// Clobbers: B, C, flags
Lflow_big_common:
  mov D,[R+BG_LEFT_SIGN]
  or D,[R+BG_RIGHT_SIGN]
  // A sign needs one more bit for the operand without one.
  mov A,[R+BG_LEFT]
  add A,D
  sub A,[R+BG_LEFT_SIGN]
  mov B,[R+BG_RIGHT]
  add B,D
  sub B,[R+BG_RIGHT_SIGN]
  cmp A,B
  cmovb A,B
  ret

// Leave if register rdx is no BigInt.
Lflow_big_guard:
  flow_emit
    mov A,C
    ror A,47
    and eax,0x7ffff
    cmp eax,((Tag>>47)&0x1ffff)+1
  flow_done
  flow_guard CC_NE
  ret

// In: A = value with a tag
// Emit code that loads the address of its cell into rdx after a guard.
Lflow_big_cell:
  keep(E,F)
  mov E,A
  mov B,RG_C
  call Lflow_tagged
  flow_value F,E
  cmp byte ptr [F+V_TYPE],VT_BIGINT
  je 1f
  call Lflow_big_guard
  mov byte ptr [F+V_TYPE],VT_BIGINT
1:
  flow_emit
    shl C,17
    shr C,17
  flow_done
  take(E,F)
  ret

// Make value A a word. One that does not fit leaves.
// Its registers are pinned.
Lflow_word:
  keep(E,F)
  keep(G,H)
  mov G,A
  flow_value E,A
  mov eax,[R+FL_STAMP]
  mov [E+V_STAMP],eax
  movzx ecx,byte ptr [E+V_REG]
  test D,D
  jz 1f
  dec D
  bts [R+FL_PIN],ecx
1:
  big_is_word E,2f
  movzx ecx,byte ptr [E+V_XMM]
  test D,D
  jz 9f
  add D,16
  bts [R+FL_PIN],ecx
  jmp 9f
2:
  mov A,G
  call Lflow_big_expected
  mov [E+V_BITS],al
  mov [E+V_SIGN],cl
  call Lflow_gpr
  mov H,A
  xor F,F
  cmp byte ptr [E+V_BITS],64
  jbe 3f
  call Lflow_xmm
  mov F,A
3:
  test byte ptr [E+V_FLAGS],VF_CONST
  jnz 6f
  mov A,G
  call Lflow_big_cell
  flow_emit
    cmp qword ptr [C],16
  flow_done
  flow_guard CC_A
  flow_emit
    movsxd D,dword ptr [C+8]
  flow_done
  test F,F
  jnz 4f
  flow_emit
    test D,D
  flow_done
  flow_guard CC_NE
4:
  flow_mem FX_LOAD,H,RG_C,24
  mov A,SHIFT_LEFT
  mov B,H
  mov C,32
  call Lflow_big_shift
  flow_mem FX_OR,H,RG_C,16
  test F,F
  jz 7f
  flow_reg FX_TO_XMM,F,RG_D
  jmp 7f
6:
  mov C,[E+V_CONST]
  cell_ptr C
  call Lflow_big_halves
  push C
  mov C,A
  mov A,H
  call Lflow_const
  pop C
  test F,F
  jz 7f
  mov A,RG_A
  call Lflow_const
  flow_reg FX_TO_XMM,F,RG_A
7:
  mov A,G
  mov C,H
  call Lflow_assign
  mov byte ptr [E+V_RAW],1
  mov byte ptr [E+V_TYPE],VT_BIGINT
  mov [E+V_XMM],wf
  test F,F
  jz 9f
  mov [R+FL_XMMS+F*4],dg
9:
  take(G,H)
  take(E,F)
  ret

// Take the registers from a word, which must have a home or no use.
// In: E = record
// Clobbers: A, flags
Lflow_unword:
  big_is_word E,1f
  movzx eax,byte ptr [E+V_REG]
  mov dword ptr [R+FL_REGS+A*4-4],0
  movzx eax,byte ptr [E+V_XMM]
  test A,A
  jz 2f
  mov dword ptr [R+FL_XMMS+A*4],0
2:
  mov word ptr [E+V_REG],0
  mov byte ptr [E+V_XMM],0
1:
  ret

// Shift register B by C bits. A = SHIFT_*
// Clobbers: A, B, D, T, flags
Lflow_big_shift:
  test C,C
  jz 1f
  mov D,FX_SHIFT
  call Lflow_reg
  mov [J],dl
  inc J
1:
  ret

// Emit code that loads half of the word A into register B.
// Clobbers: A, B, C, D, T, flags
Lflow_big_low:
  flow_value C,A
  movzx eax,byte ptr [C+V_REG]
  dec A
  xchg A,B
  mov D,FX_LOAD
  jmp Lflow_reg
Lflow_big_high:
  flow_value C,A
  movzx eax,byte ptr [C+V_XMM]
  test A,A
  jz 1f
  mov D,FX_FROM_XMM
  jmp Lflow_reg
1:
  cmp byte ptr [C+V_SIGN],0
  jne 2f
  mov A,B
  xor C,C
  jmp Lflow_const
2:
  push B
  movzx eax,byte ptr [C+V_REG]
  dec A
  xchg A,B
  mov D,FX_LOAD
  call Lflow_reg
  pop B
  mov A,SHIFT_SIGNED
  mov C,63
  jmp Lflow_big_shift

// Out: A = register of the low half of word A. Clobbers: C
Lflow_big_reg:
  flow_value C,A
  movzx eax,byte ptr [C+V_REG]
  dec A
  ret

// Emit op register A, low half of word C. D = encoding
Lflow_big_op:
  push A
  push D
  mov A,C
  call Lflow_big_reg
  mov B,A
  pop D
  pop A
  jmp Lflow_reg

// Out: E = value for a result of BG_BITS and BG_SIGN, F = its register, G = its
// XMM register, or 0
// Clobbers: A, B, C, D, T, flags
Lflow_big_result:
  call Lflow_result
  mov E,A
  mov F,B
  xor G,G
  mov byte ptr [C+V_TYPE],VT_BIGINT
  mov byte ptr [C+V_RAW],1
  mov al,[R+BG_SIGN]
  mov [C+V_SIGN],al
  mov eax,[R+BG_BITS]
  mov [C+V_BITS],al
  cmp A,64
  jbe 1f
  call Lflow_xmm
  mov G,A
  flow_value C,E
  mov [C+V_XMM],wg
  mov [R+FL_XMMS+G*4],de
1:
  ret
// The result is in rdx:rax.
Lflow_big_define:
  flow_reg FX_LOAD,F,RG_A
  test G,G
  jz Lflow_big_defined
  flow_reg FX_TO_XMM,G,RG_C
Lflow_big_defined:
  mov A,E
  jmp Lflow_define

// Make both operands words and choose the place of the result.
// In: A = its bits, D = its sign, E and F = operands
// Out: BG_LEFT and BG_RIGHT = operands, E, F and G as above
Lflow_big_operands:
  mov [R+BG_BITS],A
  mov [R+BG_SIGN],D
  mov A,E
  call Lflow_word
  mov A,F
  call Lflow_word
  mov [R+BG_LEFT],E
  mov [R+BG_RIGHT],F
  jmp Lflow_big_result

// a + b, a - b, a | b, a & b and a ^ b. In: E, F = values
Lflow_big_linear:
  call Lflow_big_ranges
  movzx eax,word ptr [K]
  cmp A,OP_BitAnd
  jne 2f
  // The result has no more bits than an operand without a sign.
  mov A,[R+BG_LEFT]
  mov B,[R+BG_RIGHT]
  mov D,[R+BG_LEFT_SIGN]
  cmp D,[R+BG_RIGHT_SIGN]
  jne 1f
  cmp A,B
  // The longer one with signs and the shorter one without
  seta dl
  cmp dl,cl
  cmovne A,B
  jmp 3f
1:
  test D,D
  cmovnz A,B
  xor D,D
  jmp 3f
2:
  call Lflow_big_common
  movzx edx,word ptr [K]
  cmp C,OP_BitOr
  je 3f
  cmp C,OP_BitXor
  je 3f
  inc A
  cmp C,OP_Sub
  jne 3f
  mov ecx,1
3:
  cmp A,BIG_BITS
  ja Lflow_big_run
  call Lflow_big_operands
  movzx dh,word ptr [K]
  lea A,[rip+Lflow_big_codes-2*OP_Add]
  movzx dh,word ptr [A+H*2]
  test G,G
  jnz 4f
  mov A,[R+BG_LEFT]
  mov B,F
  call Lflow_big_low
  mov A,F
  mov C,[R+BG_RIGHT]
  movzx ecx,wh
  or D,FX_W
  call Lflow_big_op
  jmp Lflow_big_defined
4:
  mov A,[R+BG_RIGHT]
  mov B,RG_T
  call Lflow_big_high
  mov A,[R+BG_LEFT]
  mov B,RG_C
  call Lflow_big_high
  mov A,[R+BG_LEFT]
  mov B,RG_A
  call Lflow_big_low
  mov A,RG_A
  mov C,[R+BG_RIGHT]
  movzx ecx,wh
  or D,FX_W
  call Lflow_big_op
  mov D,H
  shr D,8
  or D,FX_W
  mov A,RG_C
  mov B,RG_T
  call Lflow_reg
  jmp Lflow_big_define
// Instruction for the low half, then the one for the high half
.p2align 1
Lflow_big_codes:
.macro big_code op,low,high
  .rept (\op)-Lflow_big_code
    .2byte 0
  .endr
  .2byte (\low&255)|((\high&255)<<8)
  .set Lflow_big_code,(\op)+1
.endm
.set Lflow_big_code,OP_Add
  big_code OP_Add,FX_ADD,FX_ADC
  big_code OP_Sub,FX_SUB,FX_SBB
  big_code OP_BitOr,FX_OR,FX_OR
  big_code OP_BitAnd,FX_AND,FX_AND
  big_code OP_BitXor,FX_XOR,FX_XOR
.purgem big_code
.p2align 2

Lflow_big_multiply:
  mov A,E
  call Lflow_big_range
  mov H,A
  mov A,F
  call Lflow_big_range
  // Two unknown factors, or a long one, leave no room for a sign.
  mov C,H
  or C,A
  jz 1f
  cmp A,H
  cmovb A,H
  cmp A,BIG_FACTOR
  jbe 2f
1:
  mov qword ptr [R+BG_PLAIN],1
2:
  call Lflow_big_ranges
  mov A,[R+BG_LEFT]
  add A,[R+BG_RIGHT]
  mov D,[R+BG_LEFT_SIGN]
  or D,[R+BG_RIGHT_SIGN]
  cmp A,BIG_BITS
  ja Lflow_big_run
  call Lflow_big_operands
  test G,G
  jnz 3f
  mov A,[R+BG_LEFT]
  mov B,F
  call Lflow_big_low
  mov A,F
  mov C,[R+BG_RIGHT]
  mov D,FX_IMUL
  call Lflow_big_op
  jmp Lflow_big_defined
3:
  // The high half gets the products with the high halves of the factors.
  mov A,[R+BG_LEFT]
  mov B,[R+BG_RIGHT]
  mov H,RG_T
  call Lflow_big_cross
  push A
  mov A,[R+BG_RIGHT]
  mov B,[R+BG_LEFT]
  mov H,RG_D
  call Lflow_big_cross
  push A
  mov A,[R+BG_LEFT]
  mov B,RG_A
  call Lflow_big_low
  mov A,GROUP_MUL
  mov C,[R+BG_RIGHT]
  mov D,FX_GROUP
  call Lflow_big_op
  pop A
  test A,A
  jz 4f
  flow_reg FX_ADD,RG_C,RG_D
4:
  pop A
  test A,A
  jz Lflow_big_define
  flow_reg FX_ADD,RG_C,RG_T
  jmp Lflow_big_define
// Multiply the high half of word A by the low half of word B in register H.
// Out: A = 0 if that half is always zero
// Clobbers: B, C, D, T, flags
Lflow_big_cross:
  flow_value C,A
  movzx ecx,byte ptr [C+V_XMM]
  or cl,[C+V_SIGN]
  jz 1f
  push B
  mov B,H
  call Lflow_big_high
  pop C
  mov A,H
  mov D,FX_IMUL
  call Lflow_big_op
  mov eax,1
  ret
1:
  xor eax,eax
  ret

// Out: H = constant value F if it is below BIG_BITS. Others run the operator.
// Clobbers: A, B, C, D, T, flags
Lflow_big_count:
  flow_value C,F
  test byte ptr [C+V_FLAGS],VF_CONST
  jz Lflow_big_run
  mov C,[C+V_CONST]
  cell_ptr C
  cmp qword ptr [C],8
  ja Lflow_big_run
  cmp dword ptr [C+8],0
  jne Lflow_big_run
  mov H,[C+16]
  cmp H,BIG_BITS
  jae Lflow_big_run
  ret

// a << b
Lflow_big_left:
  call Lflow_big_count
  call Lflow_big_ranges
  mov A,[R+BG_LEFT]
  mov D,[R+BG_LEFT_SIGN]
  add A,H
  cmp A,BIG_BITS
  ja Lflow_big_run
  call Lflow_big_operand
  test G,G
  jnz 1f
  mov A,[R+BG_LEFT]
  mov B,F
  call Lflow_big_low
  mov A,SHIFT_LEFT
  mov B,F
  mov C,H
  call Lflow_big_shift
  jmp Lflow_big_defined
1:
  cmp H,64
  jae 2f
  mov A,[R+BG_LEFT]
  mov B,RG_C
  call Lflow_big_high
  mov A,[R+BG_LEFT]
  mov B,RG_A
  call Lflow_big_low
  mov D,FX_SHLD
  mov A,RG_A
  mov B,RG_C
  call Lflow_big_double
  mov A,SHIFT_LEFT
  mov B,RG_A
  mov C,H
  call Lflow_big_shift
  jmp Lflow_big_define
2:
  mov A,[R+BG_LEFT]
  mov B,RG_C
  call Lflow_big_low
  mov A,SHIFT_LEFT
  mov B,RG_C
  lea C,[H-64]
  call Lflow_big_shift
  mov A,RG_A
  xor C,C
  call Lflow_const
  jmp Lflow_big_define
// Shift register B by H bits, which come from register A.
Lflow_big_double:
  call Lflow_reg
  mov [J],wh
  inc J
  ret
// Like Lflow_big_operands for a constant right operand
Lflow_big_operand:
  mov [R+BG_BITS],A
  mov [R+BG_SIGN],D
  mov A,E
  call Lflow_word
  mov [R+BG_LEFT],E
  jmp Lflow_big_result

// a >> b
Lflow_big_right:
  call Lflow_big_count
  call Lflow_big_ranges
  mov A,[R+BG_LEFT]
  mov D,[R+BG_LEFT_SIGN]
  sub A,H
  mov C,1
  cmovle A,C
  call Lflow_big_operand
  // The kind of the shift
  mov A,[R+BG_SIGN]
  lea A,[A*2+SHIFT_RIGHT]
  push A
  cmp H,64
  jae 2f
  mov A,[R+BG_LEFT]
  flow_value C,A
  cmp byte ptr [C+V_XMM],0
  jne 1f
  mov B,RG_A
  call Lflow_big_low
  pop A
  mov B,RG_A
  mov C,H
  call Lflow_big_shift
  jmp Lflow_big_define
1:
  mov B,RG_C
  call Lflow_big_high
  mov A,[R+BG_LEFT]
  mov B,RG_A
  call Lflow_big_low
  mov D,FX_SHRD
  mov A,RG_C
  mov B,RG_A
  call Lflow_big_double
  pop A
  mov B,RG_C
  mov C,H
  call Lflow_big_shift
  jmp Lflow_big_define
2:
  mov A,[R+BG_LEFT]
  mov B,RG_A
  call Lflow_big_high
  pop A
  mov B,RG_A
  lea C,[H-64]
  call Lflow_big_shift
  jmp Lflow_big_define

// a / b and a % b of 64 bits without a sign
Lflow_big_divide:
  mov qword ptr [R+BG_PLAIN],1
  call Lflow_big_ranges
  call Lflow_big_common
  test D,D
  jnz Lflow_big_run
  cmp A,64
  ja Lflow_big_run
  mov A,[R+BG_LEFT]
  mov B,[R+BG_RIGHT]
  cmp A,B
  jbe 1f
  cmp word ptr [K],OP_Mod
  cmove A,B
1:
  call Lflow_big_operands
  mov A,[R+BG_RIGHT]
  call Lflow_big_reg
  mov B,A
  mov D,FX_TEST
  call Lflow_reg
  flow_guard CC_E
  mov A,[R+BG_LEFT]
  mov B,RG_A
  call Lflow_big_low
  flow_emit
    xor edx,edx
  flow_done
  mov A,GROUP_DIV
  mov C,[R+BG_RIGHT]
  mov D,FX_GROUP
  call Lflow_big_op
  cmp word ptr [K],OP_Mod
  jne Lflow_big_define
  flow_emit
    mov A,C
  flow_done
  jmp Lflow_big_define

// -a, ~a, a + 1 and a - 1. In: F = value
Lflow_big_unary:
  cmp qword ptr [R+BG_FAILED],0
  jne Lflow_op_generic
  mov A,F
  call Lflow_big_expected
  mov C,D
  mov ecx,1
  cmp word ptr [K],OP_Unary
  jne 1f
  sub A,C
1:
  inc A
  cmp word ptr [K],OP_Inc
  cmove D,C
  cmp A,BIG_BITS
  ja Lflow_op_generic
  mov E,F
  call Lflow_big_operand
  test G,G
  jz 2f
  mov A,[R+BG_LEFT]
  mov B,RG_C
  call Lflow_big_high
2:
  mov A,[R+BG_LEFT]
  mov B,RG_A
  call Lflow_big_low
  movzx eax,word ptr [K]
  cmp A,OP_Inc
  je 3f
  cmp A,OP_Dec
  je 4f
  cmp A,OP_Neg
  je 5f
  flow_emit
    not A
    not C
  flow_done
  jmp Lflow_big_define
3:
  flow_emit
    add A,1
    adc C,0
  flow_done
  jmp Lflow_big_define
4:
  flow_emit
    sub A,1
    sbb C,0
  flow_done
  jmp Lflow_big_define
5:
  flow_emit
    neg A
    adc C,0
    neg C
  flow_done
  jmp Lflow_big_define

// The operand of a++ or a--
Lflow_big_numeric:
  cmp qword ptr [R+BG_FAILED],0
  jne Lflow_op_generic
  mov A,F
  call Lflow_word
  jmp Lflow_advance

// Comparisons of two BigInts. In: E, F = values
Lflow_big_compare:
  cmp qword ptr [R+BG_FAILED],0
  jne Lflow_op_generic
  call Lflow_big_ranges
  call Lflow_big_common
  cmp A,BIG_BITS
  ja Lflow_op_generic
  mov [R+BG_BITS],A
  mov [R+BG_SIGN],D
  mov A,E
  call Lflow_word
  mov A,F
  call Lflow_word
  call Lflow_condition
  movzx dh,word ptr [K]
  cmp H,OP_TestEq
  jae 3f
  // a > b is b < a, and a <= b is its opposite.
  cmp H,OP_TestGt
  je 1f
  cmp H,OP_TestLe
  jne 2f
1:
  xchg E,F
2:
  mov G,FX_CMP
  mov H,FX_SBB
  call Lflow_big_flags
  cmp qword ptr [R+BG_SIGN],0
  mov eax,CC_B
  mov edx,CC_L
  cmovne eax,edx
  mov D,A
  xor D,1
  cmp word ptr [K],OP_TestLe
  cmovae A,D
  jmp Lflow_decide
3:
  mov G,FX_XOR
  mov H,FX_XOR
  call Lflow_big_flags
  cmp qword ptr [R+BG_BITS],64
  jbe 4f
  flow_emit
    or A,C
  flow_done
4:
  mov eax,CC_E
  mov edx,CC_NE
  test byte ptr [K],1
  cmovz eax,edx
  jmp Lflow_decide
// Emit G for the low halves of words E and F and H for the high halves.
Lflow_big_flags:
  cmp qword ptr [R+BG_BITS],64
  jbe 1f
  mov A,F
  mov B,RG_T
  call Lflow_big_high
  mov A,E
  mov B,RG_C
  call Lflow_big_high
1:
  mov A,E
  mov B,RG_A
  call Lflow_big_low
  mov A,RG_A
  mov C,F
  mov D,G
  call Lflow_big_op
  cmp qword ptr [R+BG_BITS],64
  jbe 2f
  mov A,RG_C
  mov B,RG_T
  mov D,H
  call Lflow_reg
2:
  ret
.if OP_TestGt != OP_TestLt+1 || OP_TestLe != OP_TestLt+2 || OP_TestGe != OP_TestLt+3 || OP_TestEq != OP_TestLt+4
  .error "order of the comparisons"
.endif

// Emit code that loads a value into rcx that is 0 for the word A = 0n.
Lflow_big_truth:
  push A
  mov B,RG_D
  call Lflow_big_low
  mov A,[SP]
  flow_value C,A
  cmp byte ptr [C+V_XMM],0
  je 1f
  mov B,RG_A
  call Lflow_big_high
  flow_emit
    or D,A
  flow_done
1:
  pop A
  ret

// An operator that needs the runtime. In: E, F = values
Lflow_big_run:
  mov SP,[R+FL_SP]
  call Lflow_guard_throw
  mov A,E
  mov B,RG_C
  call Lflow_tagged
  mov A,F
  mov B,RG_A
  call Lflow_tagged
  movzx eax,word ptr [K]
  lea C,[rip+Linterp_tokens-OP_Add]
  movzx edx,byte ptr [C+A]
  mov A,RG_D
  call Lflow_const32
  flow_call Lflow_run_bigint
  flow_guard CC_NE
  inc qword ptr [R+FL_ERA]
  call Lflow_result
  mov E,A
  mov byte ptr [C+V_TYPE],VT_BIGINT
  flow_reg FX_LOAD,B,RG_D
  mov A,E
  jmp Lflow_define

// BigInt.asIntN, BigInt.asUintN, BigInt and Number
// In: H = function, A = number of arguments
Lflow_big_native:
  mov qword ptr [R+BG_PLAIN],0
  cmp H,NativeRef+Big
  je Lflow_big_convert
  cmp H,NativeRef+ToNumber
  je Lflow_big_number
  cmp A,2
  jb Lflow_op_generic
  xor eax,eax
  native_argument
  flow_value C,A
  test byte ptr [C+V_FLAGS],VF_CONST
  jz Lflow_op_generic
  mov C,[C+V_CONST]
  movq xmm0,C
  cvttsd2si G,xmm0
  cvtsi2sd xmm1,G
  movq A,xmm1
  cmp A,C
  jne Lflow_op_generic
  lea A,[G-1]
  cmp A,63
  ja Lflow_op_generic
  mov eax,1
  native_argument
  mov F,A
  flow_value C,A
  cmp byte ptr [C+V_TYPE],VT_BIGINT
  je 1f
  cmp byte ptr [C+V_TYPE],VT_ANY
  jne Lflow_op_generic
  test byte ptr [C+V_FLAGS],VF_CONST
  jnz Lflow_op_generic
1:
  cmp H,BigIntN
  sete wh
  movzx dh,wh
  mov A,F
  call Lflow_big_range
  mov [R+BG_LEFT],F
  mov [R+BG_BITS],G
  mov [R+BG_SIGN],H
  mov [R+BG_RIGHT],G
  test A,A
  jz 3f
  cmp A,2*BIG_BITS
  jae Lflow_op_generic
  // The value stays if the new range has the old one.
  mov C,H
  sub C,D
  js 2f
  add C,A
  cmp C,G
  ja 2f
  mov [R+BG_BITS],A
  mov [R+BG_SIGN],D
  mov qword ptr [R+BG_RIGHT],64
2:
  mov A,F
  call Lflow_word
  call Lflow_big_result
  mov A,[R+BG_LEFT]
  mov B,F
  call Lflow_big_low
  jmp 4f
3:
  // Every cell has the two lowest words.
  call Lflow_big_result
  mov A,[R+BG_LEFT]
  call Lflow_big_cell
  flow_mem FX_LOAD,F,RG_C,24
  mov A,SHIFT_LEFT
  mov B,F
  mov C,32
  call Lflow_big_shift
  flow_mem FX_OR,F,RG_C,16
4:
  mov G,64
  sub G,[R+BG_RIGHT]
  mov A,SHIFT_LEFT
  mov B,F
  mov C,G
  call Lflow_big_shift
  mov A,[R+BG_SIGN]
  lea A,[A*2+SHIFT_RIGHT]
  mov B,F
  mov C,G
  call Lflow_big_shift
  jmp Lflow_big_defined

Lflow_big_convert:
  xor eax,eax
  native_argument
  flow_value C,A
  cmp byte ptr [C+V_TYPE],VT_BIGINT
  je Lflow_define
  cmp byte ptr [C+V_TYPE],VT_NUMBER
  ja Lflow_op_generic
  test byte ptr [C+V_TYPE],VT_NUMBER
  jnz 1f
  test byte ptr [C+V_FLAGS],VF_CONST
  jnz Lflow_op_generic
1:
  call Lflow_number
  mov H,A
  mov qword ptr [R+BG_BITS],64
  mov qword ptr [R+BG_SIGN],1
  call Lflow_big_result
  // Other numbers than integers do not convert back.
  flow_reg FX_CVTT,F,H
  flow_reg FX_XORPD,15,15
  flow_reg FX_CVT,15,F
  flow_reg FX_UCOMISD,15,H
  flow_guard CC_NE
  flow_guard CC_P
  jmp Lflow_big_defined

Lflow_big_number:
  xor eax,eax
  native_argument
  mov E,A
  flow_value C,A
  cmp byte ptr [C+V_TYPE],VT_NUMBER
  je Lflow_define
  cmp byte ptr [C+V_TYPE],VT_BIGINT
  jne Lflow_op_generic
  call Lflow_big_range
  // The conversion takes 64 bits with a sign.
  lea A,[A-1]
  add D,63
  cmp A,D
  jae Lflow_op_generic
  mov A,E
  call Lflow_word
  call Lflow_result_number
  mov F,B
  push A
  flow_reg FX_XORPD,F,F
  mov A,E
  call Lflow_big_reg
  mov B,A
  mov A,F
  mov D,FX_CVT
  call Lflow_reg
  pop A
  jmp Lflow_define

// Part of Lflow_tagged. In: E = record of the word G, H = its register, F =
// register for the tagged value
Lflow_box:
  mov A,G
  call Lflow_home
  jz 1f
  call Lflow_place
  mov D,FX_LOAD
  mov A,F
  call Lflow_mem
  jmp Lflow_tagged_done
1:
  inc qword ptr [R+FL_ERA]
  // Push the high half.
  mov C,H
  cmp byte ptr [E+V_XMM],0
  jne 2f
  cmp byte ptr [E+V_SIGN],0
  jne 3f
  flow_emit
    push 0
  flow_done
  jmp 4f
2:
  flow_emit
    lea SP,[SP-8]
  flow_done
  movzx eax,byte ptr [E+V_XMM]
  mov D,FX_STORESD
  mov B,RG_SP
  xor C,C
  call Lflow_mem
  jmp 4f
3:
  mov A,H
  mov C,0x50
  call Lflow_big_push
  flow_emit
    sar qword ptr [SP],63
  flow_done
4:
  mov A,H
  mov C,0x50
  call Lflow_big_push
  cmp byte ptr [E+V_SIGN],0
  jne 5f
  flow_call Lflow_box_unsigned
  jmp 6f
5:
  flow_call Lflow_box_signed
6:
  mov A,F
  mov C,0x58
  call Lflow_big_push
  jmp Lflow_tagged_done
// Emit push (C = 0x50) or pop (C = 0x58) of register A.
Lflow_big_push:
  test A,8
  jz 1f
  mov byte ptr [J],0x41
  inc J
1:
  and A,7
  or A,C
  mov [J],al
  inc J
  ret

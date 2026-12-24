// Other operations run a template on memory operands and leave rax.
Ltemplate_op:
  movzx ecx,byte ptr [r9+2]
  mov ebx,ecx
  lea eax,[r10+rcx]
  mov ecx,r10d
  call Lstore_slots
  lea eax,[r10+rbx+16]
  mov ecx,LeaQ
  mov edx,6
  call Lrm
  movzx edx,word ptr [r9+4]
  lea rsi,[rip+LTops]
  add rsi,rdx
  mov rdi,r15
  movzx ecx,byte ptr [r9+6]
  rep movsb
  mov r15,rdi
  movzx eax,byte ptr [r9+1]
  call Lpush_rax
  jmp Lop

// Indexed by opcode - 0x45. The last eight entries are trunc_sat.
.macro op id,input,output,arity,kind=0,param=0
  .byte \input,\output,\arity,\kind
  .if \kind
    .short 0
    .byte 0,\param
  .else
    .short LTop\id-LTops
    .byte LEnd\id-LTop\id,0
  .endif
.endm
.macro icompares id,type
  op \id,\type,127,1,3,0x14
  .irp cc,4,5,0xc,2,0xf,7,0xe,6,0xd,3
    op 0,\type,127,2,3,\cc
  .endr
.endm
.macro fcompares type
  .irp cc,0x10,0x11,0x27,7,0x23,3
    op 0,\type,127,2,5,\cc
  .endr
.endm
.macro ints type,c0,c1,c2,d0,d1,d2,d3
  op \c0,\type,\type,1
  op \c1,\type,\type,1
  op \c2,\type,\type,1
  op 0,\type,\type,2,1,0x03
  op 0,\type,\type,2,1,0x2b
  op 0,\type,\type,2,1,0xaf
  op \d0,\type,\type,2
  op \d1,\type,\type,2
  op \d2,\type,\type,2
  op \d3,\type,\type,2
  op 0,\type,\type,2,1,0x23
  op 0,\type,\type,2,1,0x0b
  op 0,\type,\type,2,1,0x33
  .irp n,4,7,5,0,1
    op 0,\type,\type,2,2,\n
  .endr
.endm
.macro floats type,u0,u1,b0,b1,b2
  op \u0,\type,\type,1
  op \u1,\type,\type,1
  .irp n,2,1,3,0
    op 0,\type,\type,1,6,\n
  .endr
  op 0,\type,\type,1,6,0x51
  .irp n,0x58,0x5c,0x59,0x5e
    op 0,\type,\type,2,4,\n
  .endr
  op \b0,\type,\type,2
  op \b1,\type,\type,2
  op \b2,\type,\type,2
.endm
Loperations:
  icompares 69,127
  icompares 80,126
  fcompares 125
  fcompares 124
  ints 127,103,104,105,109,110,111,112
  ints 126,121,122,123,127,128,129,130
  floats 125,139,140,150,151,152
  floats 124,153,154,164,165,166
  op 0,126,127,1,7,1
  op 168,125,127,1
  op 169,125,127,1
  op 170,124,127,1
  op 171,124,127,1
  op 0,127,126,1,7,0
  op 0,127,126,1,7,1
  op 174,125,126,1
  op 175,125,126,1
  op 176,124,126,1
  op 177,124,126,1
  op 0,127,125,1,7,2
  op 0,127,125,1,7,8
  op 0,126,125,1,7,3
  op 0,126,125,1,7,10
  op 0,124,125,1,7,4
  op 0,127,124,1,7,5
  op 0,127,124,1,7,9
  op 0,126,124,1,7,6
  op 0,126,124,1,7,11
  op 0,125,124,1,7,7
  op 0,125,127,1,8
  op 0,124,126,1,8
  op 0,127,125,1,8
  op 0,126,124,1,8
  op 192,127,127,1
  op 193,127,127,1
  op 194,126,126,1
  op 195,126,126,1
  op 196,126,126,1
  op 197,125,127,1
  op 198,125,127,1
  op 199,124,127,1
  op 200,124,127,1
  op 201,125,126,1
  op 202,125,126,1
  op 203,124,126,1
  op 204,124,126,1

LTops:


.macro count id,reg,n,op
LTop\id:
  sub rsi,8
  \op \reg,[rsi]
  .if \id == 103 || \id == 121
    mov ecx,-1
    cmovz eax,ecx
    neg eax
    add eax,\n-1
  .elseif \id == 104 || \id == 122
    mov ecx,\n
    cmovz eax,ecx
  .endif
LEnd\id:
.endm
count 103,eax,32,bsr
count 104,eax,32,bsf
count 105,eax,32,popcnt
count 121,rax,64,bsr
count 122,rax,64,bsf
count 123,rax,64,popcnt

.macro divide id,reg,other,signed,rem
LTop\id:
  sub rsi,16
  mov \reg,[rsi]
  mov \other,[rsi+8]
  test \other,\other
  jnz 1f
  jmp qword ptr [rbp+TrapAt]
1:
  .if \signed
    cmp \other,-1
    jne 2f
    .if \rem
      xor eax,eax
    .else
      neg \reg
      jno 3f
      jmp qword ptr [rbp+TrapAt]
    .endif
    jmp 3f
2:
    .if \id < 120
      cdq
    .else
      cqo
    .endif
    idiv \other
  .else
    xor edx,edx
    div \other
  .endif
  .if \rem
    mov rax,rdx
  .endif
3:
LEnd\id:
.endm
divide 109,eax,ecx,1,0
divide 110,eax,ecx,0,0
divide 111,eax,ecx,1,1
divide 112,eax,ecx,0,1
divide 127,rax,rcx,1,0
divide 128,rax,rcx,0,0
divide 129,rax,rcx,1,1
divide 130,rax,rcx,0,1

.macro signop id,bit,op
LTop\id:
  .if \op == 2
    sub rsi,16
    mov rax,[rsi]
    btr rax,\bit
    bt qword ptr [rsi+8],\bit
    jnc 1f
    bts rax,\bit
1:
  .else
    sub rsi,8
    mov rax,[rsi]
    .if \op
      btc rax,\bit
    .else
      btr rax,\bit
    .endif
  .endif
LEnd\id:
.endm
.macro minmax id,fmt,op,tie
LTop\id:
  sub rsi,16
  movq xmm0,[rsi]
  movq xmm1,[rsi+8]
  ucomi\fmt xmm0,xmm1
  jp 1f
  je 2f
  \op\fmt xmm0,xmm1
  jmp 3f
1:
  add\fmt xmm0,xmm1
  jmp 3f
2:
  \tie xmm0,xmm1
3:
  movq rax,xmm0
LEnd\id:
.endm
signop 139,31,0
signop 140,31,1
minmax 150,ss,min,por
minmax 151,ss,max,pand
signop 152,31,2
signop 153,63,0
signop 154,63,1
minmax 164,sd,min,por
minmax 165,sd,max,pand
signop 166,63,2

.macro truncate id,wide,n,signed,sat=0
LTop\id:
  sub rsi,8
  .if \wide
    movq xmm0,[rsi]
  .else
    cvtss2sd xmm0,[rsi]
  .endif
  roundsd xmm0,xmm0,3
  movabs rcx,(1023+\n-\signed)<<52
  movq xmm1,rcx
  .if \signed
    bts rcx,63
    movq xmm2,rcx
  .else
    pxor xmm2,xmm2
  .endif
  ucomisd xmm0,xmm2
  jb 2f
  ucomisd xmm0,xmm1
  jae 3f
  .if \n == 64 && !\signed
    movabs rcx,0x43e0000000000000
    movq xmm1,rcx
    ucomisd xmm0,xmm1
    jb 1f
    subsd xmm0,xmm1
    cvttsd2si rax,xmm0
    bts rax,63
    jmp 4f
  .endif
1:
  cvttsd2si rax,xmm0
  jmp 4f
2:
  .if \sat
    mov eax,0
    jp 4f
    .if \signed
      bts rax,\n-1
    .endif
    jmp 4f
3:
    mov rax,-1
    .if \signed
      btr rax,\n-1
    .endif
  .else
3:
    jmp qword ptr [rbp+TrapAt]
  .endif
4:
  .if \n == 32
    mov eax,eax
  .endif
LEnd\id:
.endm
truncate 168,0,32,1
truncate 169,0,32,0
truncate 170,1,32,1
truncate 171,1,32,0
truncate 174,0,64,1
truncate 175,0,64,0
truncate 176,1,64,1
truncate 177,1,64,0
truncate 197,0,32,1,1
truncate 198,0,32,0,1
truncate 199,1,32,1,1
truncate 200,1,32,0,1
truncate 201,0,64,1,1
truncate 202,0,64,0,1
truncate 203,1,64,1,1
truncate 204,1,64,0,1

.macro convert id,fmt,reg,unsigned=0
LTop\id:
  sub rsi,8
  mov \reg,[rsi]
  xorps xmm0,xmm0
  .if \unsigned == 2
    test rax,rax
    jns 1f
    mov rcx,rax
    shr rax,1
    and ecx,1
    or rax,rcx
    cvtsi2\fmt xmm0,rax
    add\fmt xmm0,xmm0
    jmp 2f
  .endif
1:
  .if \unsigned
    cvtsi2\fmt xmm0,rax
  .else
    cvtsi2\fmt xmm0,\reg
  .endif
2:
  movq rax,xmm0
LEnd\id:
.endm

.macro integer_cast id,op,dst,size
LTop\id:
  sub rsi,8
  \op \dst,\size ptr [rsi]
LEnd\id:
.endm
integer_cast 192,movsx,eax,byte
integer_cast 193,movsx,eax,word
integer_cast 194,movsx,rax,byte
integer_cast 195,movsx,rax,word
integer_cast 196,movsxd,rax,dword

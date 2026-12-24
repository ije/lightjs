#ifdef __APPLE__
#define VEC_SECTION .const
#else
#define VEC_SECTION .section .rodata
#endif
VEC_SECTION
.p2align 3
Lvector_table:
.text
Lvector_code:
.set VecNext,0
// Arity, last operand type (or memory alignment), result type, lane bytes.
.macro vec op,n=2,last=V128,out=V128,lane=0
989:
  VEC_SECTION
  .space 8*(\op-VecNext)
  .set VecNext,\op+1
  .byte \n,\last,\out,\lane
  .short 988f-Lvector_code,989f-988f
  .text
988:
.endm

  vec 0,1,4
  movdqu xmm0,[rdx]
  vec 1,1,3
  pmovsxbw xmm0,qword ptr [rdx]
  vec 2,1,3
  pmovzxbw xmm0,qword ptr [rdx]
  vec 3,1,3
  pmovsxwd xmm0,qword ptr [rdx]
  vec 4,1,3
  pmovzxwd xmm0,qword ptr [rdx]
  vec 5,1,3
  pmovsxdq xmm0,qword ptr [rdx]
  vec 6,1,3
  pmovzxdq xmm0,qword ptr [rdx]
  vec 7,1,0
  movzx eax,byte ptr [rdx]
  movd xmm0,eax
  pxor xmm1,xmm1
  pshufb xmm0,xmm1
  vec 8,1,1
  movzx eax,word ptr [rdx]
  movd xmm0,eax
  pshuflw xmm0,xmm0,0
  punpcklqdq xmm0,xmm0
  vec 9,1,2
  movd xmm0,[rdx]
  pshufd xmm0,xmm0,0
  vec 10,1,3
  movddup xmm0,[rdx]
  vec 11,2,4,0
  movdqu xmm0,[rsi+8]
  movdqu [rdx],xmm0
  vec 13
  movdqu xmm2,[rax]
  pcmpeqb xmm3,xmm3
  psrlw xmm3,12
  packuswb xmm3,xmm3
  movdqa xmm4,xmm2
  pcmpgtb xmm4,xmm3
  por xmm4,xmm2
  pshufb xmm0,xmm4
  pcmpeqb xmm4,xmm4
  psubb xmm3,xmm4
  psubb xmm2,xmm3
  pshufb xmm1,xmm2
  por xmm0,xmm1
  vec 14
  pcmpeqb xmm2,xmm2
  psrlw xmm2,12
  packuswb xmm2,xmm2
  movdqa xmm3,xmm1
  pcmpgtb xmm3,xmm2
  por xmm1,xmm3
  pshufb xmm0,xmm1
  vec 15,1,127
  pxor xmm1,xmm1
  pshufb xmm0,xmm1
  vec 16,1,127
  pshuflw xmm0,xmm0,0
  punpcklqdq xmm0,xmm0
  vec 17,1,127
  pshufd xmm0,xmm0,0
  vec 18,1,126
  punpcklqdq xmm0,xmm0
  vec 19,1,125
  pshufd xmm0,xmm0,0
  vec 20,1,124
  punpcklqdq xmm0,xmm0

.macro vreplace op,type,width,reg
  vec \op,2,\type,V128,\width
  mov rax,[rsi+16]
  mov [rsi+rcx],\reg
  movdqu xmm0,[rsi]
.endm
  vec 21,1,V128,127,1
  movsx eax,byte ptr [rsi+rcx]
  vec 22,1,V128,127,1
  movzx eax,byte ptr [rsi+rcx]
  vreplace 23,127,1,al
  vec 24,1,V128,127,2
  movsx eax,word ptr [rsi+rcx]
  vec 25,1,V128,127,2
  movzx eax,word ptr [rsi+rcx]
  vreplace 26,127,2,ax
  vec 27,1,V128,127,4
  mov eax,[rsi+rcx]
  vreplace 28,127,4,eax
  vec 29,1,V128,126,8
  mov rax,[rsi+rcx]
  vreplace 30,126,8,rax
  vec 31,1,V128,125,4
  mov eax,[rsi+rcx]
  vreplace 32,125,4,eax
  vec 33,1,V128,124,8
  mov rax,[rsi+rcx]
  vreplace 34,124,8,rax

.macro vinvert
  pcmpeqb xmm2,xmm2
  pxor xmm0,xmm2
.endm
.macro vcompare op,width
  vec \op
  pcmpeq\width xmm0,xmm1
  vec \op+1
  pcmpeq\width xmm0,xmm1
  vinvert
  vec \op+2
  pcmpgt\width xmm1,xmm0
  movdqa xmm0,xmm1
  vec \op+3
  pminu\width xmm0,xmm1
  pcmpeq\width xmm0,xmm1
  vinvert
  vec \op+4
  pcmpgt\width xmm0,xmm1
  vec \op+5
  pmaxu\width xmm0,xmm1
  pcmpeq\width xmm0,xmm1
  vinvert
  vec \op+6
  pcmpgt\width xmm0,xmm1
  vinvert
  vec \op+7
  pmaxu\width xmm0,xmm1
  pcmpeq\width xmm0,xmm1
  vec \op+8
  pcmpgt\width xmm1,xmm0
  movdqa xmm0,xmm1
  vinvert
  vec \op+9
  pminu\width xmm0,xmm1
  pcmpeq\width xmm0,xmm1
.endm
.macro vfcompare op,width
  vec \op
  cmpeq\width xmm0,xmm1
  vec \op+1
  cmpneq\width xmm0,xmm1
  vec \op+2
  cmplt\width xmm0,xmm1
  vec \op+3
  cmplt\width xmm1,xmm0
  movdqa xmm0,xmm1
  vec \op+4
  cmple\width xmm0,xmm1
  vec \op+5
  cmple\width xmm1,xmm0
  movdqa xmm0,xmm1
.endm
.macro vselect
  pand xmm0,xmm2
  pandn xmm2,xmm1
  por xmm0,xmm2
.endm
  vcompare 0x23,b
  vcompare 0x2d,w
  vcompare 0x37,d
  vfcompare 0x41,ps
  vfcompare 0x47,pd
  vec 0x4d,1
  vinvert
  vec 0x4e
  pand xmm0,xmm1
  vec 0x4f
  pandn xmm1,xmm0
  movdqa xmm0,xmm1
  vec 0x50
  por xmm0,xmm1
  vec 0x51
  pxor xmm0,xmm1
  vec 0x52,3
  vselect
  vec 0x53,1,V128,127
  xor eax,eax
  ptest xmm0,xmm0
  setnz al

.macro vlane op,align,reg
  .if \op < 88
    vec \op,2,\align,V128,1
    mov \reg,[rdx]
    mov [rsi+rcx+8],\reg
    movdqu xmm0,[rsi+8]
  .else
    vec \op,2,\align,0,1
    mov \reg,[rsi+rcx+8]
    mov [rdx],\reg
  .endif
.endm
  vlane 84,0,al
  vlane 85,1,ax
  vlane 86,2,eax
  vlane 87,3,rax
  vlane 88,0,al
  vlane 89,1,ax
  vlane 90,2,eax
  vlane 91,3,rax
  vec 92,1,2
  movd xmm0,[rdx]
  vec 93,1,3
  movq xmm0,[rdx]
  vec 94,1
  cvtpd2ps xmm0,xmm0
  vec 95,1
  cvtps2pd xmm0,xmm0

.macro vall op,width
  vec \op,1,V128,127
  pxor xmm1,xmm1
  pcmpeq\width xmm0,xmm1
  xor eax,eax
  ptest xmm0,xmm0
  setz al
.endm
.macro vneg op,width
  vec \op,1
  pxor xmm1,xmm1
  psub\width xmm1,xmm0
  movdqa xmm0,xmm1
.endm
.macro vshift op,width,limit
  vec \op,2,127
  and ecx,\limit
  movd xmm1,ecx
  psll\width xmm0,xmm1
  vec \op+1,2,127
  and ecx,\limit
  .if \limit == 63
    movq rax,xmm0
    sar rax,cl
    psrldq xmm0,8
    movq rdx,xmm0
    movq xmm0,rax
    mov rax,rdx
    sar rax,cl
    pinsrq xmm0,rax,1
  .else
    movd xmm1,ecx
    psra\width xmm0,xmm1
  .endif
  vec \op+2,2,127
  and ecx,\limit
  movd xmm1,ecx
  psrl\width xmm0,xmm1
.endm
.macro vaddsat op,width
  vec \op
  padd\width xmm0,xmm1
  vec \op+1
  padds\width xmm0,xmm1
  vec \op+2
  paddus\width xmm0,xmm1
  vec \op+3
  psub\width xmm0,xmm1
  vec \op+4
  psubs\width xmm0,xmm1
  vec \op+5
  psubus\width xmm0,xmm1
.endm
.macro vminmax op,width
  vec \op
  pmins\width xmm0,xmm1
  vec \op+1
  pminu\width xmm0,xmm1
  vec \op+2
  pmaxs\width xmm0,xmm1
  vec \op+3
  pmaxu\width xmm0,xmm1
.endm
.macro vwiden op,width
  vec \op,1
  pmovsx\width xmm0,xmm0
  vec \op+1,1
  psrldq xmm0,8
  pmovsx\width xmm0,xmm0
  vec \op+2,1
  pmovzx\width xmm0,xmm0
  vec \op+3,1
  psrldq xmm0,8
  pmovzx\width xmm0,xmm0
.endm
.macro vwmul op,width,mul
  vec \op
  pmovsx\width xmm0,xmm0
  pmovsx\width xmm1,xmm1
  \mul xmm0,xmm1
  vec \op+1
  psrldq xmm0,8
  psrldq xmm1,8
  pmovsx\width xmm0,xmm0
  pmovsx\width xmm1,xmm1
  \mul xmm0,xmm1
  vec \op+2
  pmovzx\width xmm0,xmm0
  pmovzx\width xmm1,xmm1
  \mul xmm0,xmm1
  vec \op+3
  psrldq xmm0,8
  psrldq xmm1,8
  pmovzx\width xmm0,xmm0
  pmovzx\width xmm1,xmm1
  \mul xmm0,xmm1
.endm

  vec 0x60,1
  pabsb xmm0,xmm0
  vneg 0x61,b
  vec 0x62,1
  pcmpeqb xmm2,xmm2
  pabsb xmm2,xmm2
  pxor xmm1,xmm1
  mov ecx,8
1:
  movdqa xmm3,xmm0
  pand xmm3,xmm2
  paddb xmm1,xmm3
  psrlw xmm0,1
  dec ecx
  jnz 1b
  movdqa xmm0,xmm1
  vall 0x63,b
  vec 0x64,1,V128,127
  pmovmskb eax,xmm0
  vec 0x65
  packsswb xmm0,xmm1
  vec 0x66
  packuswb xmm0,xmm1
  vec 0x67,1
  roundps xmm0,xmm0,2
  vec 0x68,1
  roundps xmm0,xmm0,1
  vec 0x69,1
  roundps xmm0,xmm0,3
  vec 0x6a,1
  roundps xmm0,xmm0,0
  vec 0x6b,2,127
  and ecx,7
  movd xmm1,ecx
  pcmpeqb xmm2,xmm2
  psrlw xmm2,8
  packuswb xmm2,xmm2
  psllw xmm0,xmm1
  pcmpeqb xmm2,xmm2
  psrlw xmm2,8
  psllw xmm2,xmm1
  psllw xmm2,8
  psrlw xmm2,8
  packuswb xmm2,xmm2
  pand xmm0,xmm2
  vec 0x6c,2,127
  and ecx,7
  add ecx,8
  movd xmm1,ecx
  movdqa xmm2,xmm0
  punpcklbw xmm0,xmm0
  punpckhbw xmm2,xmm2
  psraw xmm0,xmm1
  psraw xmm2,xmm1
  packsswb xmm0,xmm2
  vec 0x6d,2,127
  and ecx,7
  movd xmm1,ecx
  psrlw xmm0,xmm1
  pcmpeqb xmm2,xmm2
  psrlw xmm2,8
  psrlw xmm2,xmm1
  packuswb xmm2,xmm2
  pand xmm0,xmm2
  vaddsat 0x6e,b
  vec 0x74,1
  roundpd xmm0,xmm0,2
  vec 0x75,1
  roundpd xmm0,xmm0,1
  vminmax 0x76,b
  vec 0x7a,1
  roundpd xmm0,xmm0,3
  vec 0x7b
  pavgb xmm0,xmm1
  vec 0x7c,1
  pcmpeqb xmm1,xmm1
  pabsb xmm1,xmm1
  pmaddubsw xmm1,xmm0
  movdqa xmm0,xmm1
  vec 0x7d,1
  pcmpeqb xmm1,xmm1
  pabsb xmm1,xmm1
  pmaddubsw xmm0,xmm1
  vec 0x7e,1
  pcmpeqw xmm1,xmm1
  pabsw xmm1,xmm1
  pmaddwd xmm0,xmm1
  vec 0x7f,1
  pmovzxwd xmm1,xmm0
  psrldq xmm0,8
  pmovzxwd xmm0,xmm0
  phaddd xmm1,xmm0
  movdqa xmm0,xmm1
  vec 0x80,1
  pabsw xmm0,xmm0
  vneg 0x81,w
  vec 0x82
  pmulhrsw xmm0,xmm1
  pcmpeqw xmm1,xmm1
  psllw xmm1,15
  pcmpeqw xmm1,xmm0
  pxor xmm0,xmm1
  vall 0x83,w
  vec 0x84,1,V128,127
  packsswb xmm0,xmm0
  pmovmskb eax,xmm0
  and eax,255
  vec 0x85
  packssdw xmm0,xmm1
  vec 0x86
  packusdw xmm0,xmm1
  vwiden 0x87,bw
  vshift 0x8b,w,15
  vaddsat 0x8e,w
  vec 0x94,1
  roundpd xmm0,xmm0,0
  vec 0x95
  pmullw xmm0,xmm1
  vminmax 0x96,w
  vec 0x9b
  pavgw xmm0,xmm1
  vwmul 0x9c,bw,pmullw
  vec 0xa0,1
  pabsd xmm0,xmm0
  vneg 0xa1,d
  vall 0xa3,d
  vec 0xa4,1,V128,127
  movmskps eax,xmm0
  vwiden 0xa7,wd
  vshift 0xab,d,31
  vec 0xae
  paddd xmm0,xmm1
  vec 0xb1
  psubd xmm0,xmm1
  vec 0xb5
  pmulld xmm0,xmm1
  vminmax 0xb6,d
  vec 0xba
  pmaddwd xmm0,xmm1
  vwmul 0xbc,wd,pmulld
  vec 0xc0,1
  pxor xmm1,xmm1
  pcmpgtq xmm1,xmm0
  pxor xmm0,xmm1
  psubq xmm0,xmm1
  vneg 0xc1,q
  vall 0xc3,q
  vec 0xc4,1,V128,127
  movmskpd eax,xmm0
  vwiden 0xc7,dq
  vshift 0xcb,q,63
  vec 0xce
  paddq xmm0,xmm1
  vec 0xd1
  psubq xmm0,xmm1
  vec 0xd5
  movdqa xmm2,xmm0
  psrlq xmm2,32
  pmuludq xmm2,xmm1
  movdqa xmm3,xmm1
  psrlq xmm3,32
  pmuludq xmm3,xmm0
  paddq xmm2,xmm3
  psllq xmm2,32
  pmuludq xmm0,xmm1
  paddq xmm0,xmm2
  vec 0xd6
  pcmpeqq xmm0,xmm1
  vec 0xd7
  pcmpeqq xmm0,xmm1
  vinvert
  vec 0xd8
  pcmpgtq xmm1,xmm0
  movdqa xmm0,xmm1
  vec 0xd9
  pcmpgtq xmm0,xmm1
  vec 0xda
  pcmpgtq xmm0,xmm1
  vinvert
  vec 0xdb
  pcmpgtq xmm1,xmm0
  movdqa xmm0,xmm1
  vinvert
  vec 0xdc
  punpckldq xmm0,xmm0
  punpckldq xmm1,xmm1
  pmuldq xmm0,xmm1
  vec 0xdd
  punpckhdq xmm0,xmm0
  punpckhdq xmm1,xmm1
  pmuldq xmm0,xmm1
  vec 0xde
  punpckldq xmm0,xmm0
  punpckldq xmm1,xmm1
  pmuludq xmm0,xmm1
  vec 0xdf
  punpckhdq xmm0,xmm0
  punpckhdq xmm1,xmm1
  pmuludq xmm0,xmm1

// Unordered lanes produce a canonical quiet NaN. Keep the signed zero
// selected by the pair of ordered min/max instructions in the other lanes.
.macro vnan unit,shift
  movdqa xmm1,xmm3
  psll\unit xmm1,\shift
  pandn xmm3,xmm0
  por xmm1,xmm3
  movdqa xmm0,xmm1
.endm
.macro vfops op,width,unit,sign,shift
  vec \op,1
  pcmpeqb xmm1,xmm1
  psrl\unit xmm1,1
  pand xmm0,xmm1
  vec \op+1,1
  pcmpeqb xmm1,xmm1
  psll\unit xmm1,\sign
  pxor xmm0,xmm1
  vec \op+3,1
  sqrt\width xmm0,xmm0
  vec \op+4
  add\width xmm0,xmm1
  vec \op+5
  sub\width xmm0,xmm1
  vec \op+6
  mul\width xmm0,xmm1
  vec \op+7
  div\width xmm0,xmm1
  vec \op+8
  movdqa xmm2,xmm0
  movdqa xmm3,xmm0
  cmpunord\width xmm3,xmm1
  min\width xmm0,xmm1
  min\width xmm1,xmm2
  por xmm0,xmm1
  vnan \unit,\shift
  vec \op+9
  movdqa xmm2,xmm0
  movdqa xmm3,xmm0
  cmpunord\width xmm3,xmm1
  max\width xmm0,xmm1
  max\width xmm1,xmm2
  pand xmm0,xmm1
  vnan \unit,\shift
  vec \op+10
  min\width xmm1,xmm0
  movdqa xmm0,xmm1
  vec \op+11
  max\width xmm1,xmm0
  movdqa xmm0,xmm1
.endm
  vfops 0xe0,ps,d,31,22
  vfops 0xec,pd,q,63,51

.macro vfloat reg,number
  mov eax,\number
  movd \reg,eax
  pshufd \reg,\reg,0
.endm
.macro vtrunc unsigned
  .if \unsigned
    pxor xmm1,xmm1
    maxps xmm0,xmm1
    vfloat xmm1,0x4f800000
    cmpleps xmm1,xmm0
    vfloat xmm2,0x4f000000
    movdqa xmm3,xmm0
    subps xmm3,xmm2
    cvttps2dq xmm3,xmm3
    psrad xmm3,31
    movdqa xmm4,xmm0
    subps xmm4,xmm2
    cvttps2dq xmm4,xmm4
    pandn xmm3,xmm4
    cvttps2dq xmm0,xmm0
    por xmm0,xmm3
    por xmm0,xmm1
  .else
    movdqa xmm1,xmm0
    cmpordps xmm1,xmm0
    pand xmm0,xmm1
    vfloat xmm1,0x4f000000
    cmpleps xmm1,xmm0
    cvttps2dq xmm0,xmm0
    pxor xmm0,xmm1
  .endif
.endm
.macro vtrunc64 unsigned
  .if \unsigned
    pxor xmm1,xmm1
    maxpd xmm0,xmm1
    mov eax,0xffffffff
  .else
    movdqa xmm1,xmm0
    cmpordpd xmm1,xmm0
    pand xmm0,xmm1
    mov eax,0x80000000
    cvtsi2sd xmm1,eax
    unpcklpd xmm1,xmm1
    maxpd xmm0,xmm1
    mov eax,0x7fffffff
  .endif
  cvtsi2sd xmm1,rax
  unpcklpd xmm1,xmm1
  minpd xmm0,xmm1
  cvttsd2si rax,xmm0
  unpckhpd xmm0,xmm0
  cvttsd2si rcx,xmm0
  movd xmm0,eax
  pinsrd xmm0,ecx,1
.endm
  vec 0xf8,1
  vtrunc 0
  vec 0xf9,1
  vtrunc 1
  vec 0xfa,1
  cvtdq2ps xmm0,xmm0
  vec 0xfb,1
  movdqa xmm1,xmm0
  psrld xmm1,16
  pslld xmm0,16
  psrld xmm0,16
  cvtdq2ps xmm0,xmm0
  cvtdq2ps xmm1,xmm1
  vfloat xmm2,0x47800000
  mulps xmm1,xmm2
  addps xmm0,xmm1
  vec 0xfc,1
  vtrunc64 0
  vec 0xfd,1
  vtrunc64 1
  vec 0xfe,1
  cvtdq2pd xmm0,xmm0
  vec 0xff,1
  movq rcx,xmm0
  mov eax,ecx
  cvtsi2sd xmm0,rax
  shr rcx,32
  cvtsi2sd xmm1,rcx
  unpcklpd xmm0,xmm1

  vec 0x100
  pshufb xmm0,xmm1
  vec 0x101,1
  cvttps2dq xmm0,xmm0
  vec 0x102,1
  vtrunc 1
  vec 0x103,1
  cvttpd2dq xmm0,xmm0
  vec 0x104,1
  vtrunc64 1
  vec 0x105,3
  mulps xmm0,xmm1
  addps xmm0,xmm2
  vec 0x106,3
  mulps xmm0,xmm1
  subps xmm2,xmm0
  movdqa xmm0,xmm2
  vec 0x107,3
  mulpd xmm0,xmm1
  addpd xmm0,xmm2
  vec 0x108,3
  mulpd xmm0,xmm1
  subpd xmm2,xmm0
  movdqa xmm0,xmm2
  .irp op,0x109,0x10a,0x10b,0x10c
    vec \op,3
    vselect
  .endr
  vec 0x10d
  minps xmm0,xmm1
  vec 0x10e
  maxps xmm0,xmm1
  vec 0x10f
  minpd xmm0,xmm1
  vec 0x110
  maxpd xmm0,xmm1
  vec 0x111
  pmulhrsw xmm0,xmm1

.macro vdot
  pmovsxbw xmm3,xmm0
  pmovsxbw xmm4,xmm1
  psrldq xmm0,8
  psrldq xmm1,8
  pmovsxbw xmm0,xmm0
  pmovsxbw xmm1,xmm1
  pmullw xmm3,xmm4
  pmullw xmm0,xmm1
  phaddw xmm3,xmm0
  movdqa xmm0,xmm3
.endm
  vec 0x112
  vdot
  vec 0x113,3
  vdot
  pcmpeqw xmm1,xmm1
  pabsw xmm1,xmm1
  pmaddwd xmm0,xmm1
  paddd xmm0,xmm2
989:
#define wd cl

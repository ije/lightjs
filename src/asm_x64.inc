// Shared parser registers and two-operand instructions.
#ifdef __APPLE__
#define ext(name) _##name
#else
#define ext(name) name
#endif

// The calls of C functions that win32.c wraps for the registers used here
#ifdef _WIN32
.text
.irp name,acos,acosh,asin,asinh,atan,atan2,atanh,calloc,cbrt,cos,cosh,exp,expm1,fma,fmod,free,getentropy,hypot,log,log10,log1p,log2,memcmp
\name: jmp sysv_\name
.endr
.irp name,memcpy,memmove,memset,pow,sin,sinh,snprintf,strcasecmp,strchr,strcmp,strlen,strnlen,tan,tanh,trunc
\name: jmp sysv_\name
.endr
#endif

.intel_syntax noprefix
#define A rax
#define B rsi
#define C rdx
#define D rcx
#define E r8
#define F r9
#define G r10
#define H r11
#define T rdi
#define P r12
#define K r13
#define J r14
#define S r15
#define R rbx
#define BP rbp
#define SP rsp
#define arg0 rdi
#define addr(r,l) lea r,[rip+l]
#define imm(r,n) mov r,n
#define ld(r,b,n) mov r,qword ptr [b+n]
#define st(r,b,n) mov qword ptr [b+n],r
#define byte(r,b,n) movzx q##r,byte ptr [b+n]
#define read16(a,b) movzx q##a,word ptr [b]
#define put(r,b,n) mov byte ptr [b+n],w##r
#define plus(r,v) add r,v
#define minus(r,v) sub r,v
#define shlq(r,v) shl r,v
#define shrq(r,v) shr r,v
#define sarq(r,v) sar r,v
#define mask(r,v) and r,v
#define bits(r,v) or r,v
#define xorq(r,v) xor r,v
#define ld32(r,b,n) mov d##r,dword ptr [b+n]
#define st32(r,b,n) mov dword ptr [b+n],d##r
#define ld16(r,b,n) movzx q##r,word ptr [b+n]
#define st16(r,b,n) mov word ptr [b+n],x##r
// jz and jnz set flags with test. Like plus and minus, they overwrite
// earlier flags on x64 and preserve them on ARM64.
#define jz(r,l) test r,r ; jz l
#define jnz(r,l) test r,r ; jnz l
#define keep(a,b) push b ; push a
#define take(a,b) pop a ; pop b
#define entry push R
#define leave pop R ; ret
#define invoke(l) call l
#define system(l) mov rdi,rax ; call_c ext(l)
#define indirect(r) call r
#define goto(r) jmp r
#define jump jmp
#define eq je
#define ne jne
#define lo jb
#define hi ja
#define ls jbe
#define hs jae
#define negv jl
#define gev jge
#define argfp(r) movq xmm0,r
#define fpout(r) movq r,xmm0
#define qa A
#define qb B
#define qc C
#define qd D
#define qe E
#define qf F
#define qg G
#define qh H
#define qt T
#define qk K
#define qr R
#define qp P
#define qj J
#define da eax
#define db esi
#define dc edx
#define dd ecx
#define de r8d
#define df r9d
#define dg r10d
#define dh r11d
#define dt edi
#define dp r12d
#define dk r13d
#define dj r14d
#define dr ebx
#define xa ax
#define xb si
#define xc dx
#define xd cx
#define xe r8w
#define xf r9w
#define xg r10w
#define xh r11w
#define xt di
#define xp r12w
#define xk r13w
#define xj r14w
#define xr bx
#define wa al
#define wb sil
#define wc dl
#define wd cl
#define we r8b
#define wf r9b
#define wg r10b
#define wh r11b
#define wk r13b
#define wr bl

// Call a C function. The engine does not keep the stack aligned, so align it
// here. It is saved twice: one copy is at SP + 8 whatever the alignment was.
// LAST is the seventh argument.
.macro call_c name,last
  push SP
  push [SP]
  and SP,-16
.ifnb \last
  push \last
  push \last
.endif
  call \name
.ifnb \last
  mov SP,[SP+24]
.else
  mov SP,[SP+8]
.endif
.endm

// Clear xmm0 first: the conversion keeps its high half, which would make
// the result wait for the previous one.
// Set REG to any number below 2^32.
.macro imm32 reg,n
  mov \reg,\n
.endm
// As on ARM64, where adr has a short reach.
.macro far_addr reg,label
  lea \reg,[rip+\label]
.endm
// Add the word at BASE + OFFSET to REG.
.macro plus_at reg,base,offset
  add \reg,[\base+\offset]
.endm
.macro to_double r
  pxor xmm0,xmm0
  cvtsi2sd xmm0,\r
  movq \r,xmm0
.endm

.macro to_int r
  movq xmm0,\r
  cvttsd2si \r,xmm0
.endm

// A tagged constant: Tag in engine.h plus n.
.macro tagged reg,n
  imm(\reg,0xfff9000000000000+\n)
.endm

// reg = src tagged as an object or an array.
.macro tag_object reg,src
  imm(\reg,0xfffd000000000000)
  bits(\reg,\src)
.endm
.macro tag_array reg,src
  imm(\reg,0xfffb000000000000)
  bits(\reg,\src)
.endm

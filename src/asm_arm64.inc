// Shared parser registers and two-operand instructions.
#ifdef __APPLE__
#define ext(name) _##name
#else
#define ext(name) name
#endif

#define A x0
#define B x1
#define C x2
#define D x3
#define E x4
#define F x5
#define G x6
#define H x7
#define T x8
#define P x19
#define K x20
#define J x21
#define S x22
#define R x23
#define JS_TAG x25
#define ARRAY_TAG x26
#define OBJECT_TAG x27
#define FUNCTION_TAG x28
#define BP x29
#define SP sp
.text

// Use the instruction text as a local label. Emit its encoding once
// and load the same word in every compiler that needs it.
.macro instruction op:vararg
  .ifc "\op","b ."
    mov w0,0x14000000
    .exitm
  .endif
  .ifndef "Lopcode_\op"
    b 991f
"Lopcode_\op":
    \op
991:
  .endif
  ldr w0,"Lopcode_\op"
.endm
.macro output op:vararg
  instruction \op
  str w0,[J],4
.endm
// Every guard uses the same branch encoding with a different displacement.
.macro output_guard cond,target,tmp=x4
  sub \tmp,\target,J
  asr \tmp,\tmp,2
  instruction \cond .
  bfi x0,\tmp,5,19
  str w0,[J],4
.endm
// Copy a fixed sequence of instructions in groups of four. Uses v0.
.macro output_begin
  b 991f
990:
.endm
.macro output_end
991:
  .set Lemit_bytes\@,991b-990b
  .set Lemit_pos,0
  .rept Lemit_bytes\@/16
    ldr q0,990b+Lemit_pos
    str q0,[J],16
    .set Lemit_pos,Lemit_pos+16
  .endr
  .if Lemit_bytes\@ & 8
    ldr d0,990b+Lemit_pos
    str d0,[J],8
  .endif
  .if Lemit_bytes\@ & 4
    ldr s0,991b-4
    str s0,[J],4
  .endif
.endm
#define arg0 A
#define addr(r,l) adr r,l
// adr reaches 1 MiB. The JIT is further from the interpreter.
.macro far_addr reg,label
#ifdef __APPLE__
  adrp \reg,\label@PAGE
  add \reg,\reg,\label@PAGEOFF
#else
  adrp \reg,\label
  add \reg,\reg,:lo12:\label
#endif
.endm
#define imm(r,n) mov r,n
#define ld(r,b,n) ldr r,[b,n]
#define st(r,b,n) str r,[b,n]
#define byte(r,b,n) ldrb w##r,[b,n]
#define read16(a,b) ldrh w##a,[b]
#define put(r,b,n) strb w##r,[b,n]
#define plus(r,v) add r,r,v
#define minus(r,v) sub r,r,v
#define shlq(r,v) lsl r,r,v
#define shrq(r,v) lsr r,r,v
#define sarq(r,v) asr r,r,v
#define mask(r,v) and r,r,v
#define bits(r,v) orr r,r,v
#define xorq(r,v) eor r,r,v
#define ld32(r,b,n) ldr w##r,[b,n]
#define st32(r,b,n) str w##r,[b,n]
#define ld16(r,b,n) ldrh w##r,[b,n]
#define st16(r,b,n) strh w##r,[b,n]
// jz, jnz, plus and minus preserve NZCV here. Shared code must
// compare again before relying on flags because x64 changes them.
#define jz(r,l) cbz r,l
#define jnz(r,l) cbnz r,l
#define keep(a,b) stp a,b,[sp,-16]!
#define take(a,b) ldp a,b,[sp],16
#define entry keep(R,x30)
.macro leave
  take(R,x30)
  ret
.endm
// Set REG to any number below 2^32.
.macro imm32 reg,n
  mov \reg,(\n)&0xffff
  movk \reg,(\n)>>16,lsl 16
.endm
// Add the word at BASE + OFFSET to REG. Clobbers: x16
.macro plus_at reg,base,offset
  ldr x16,[\base,\offset]
  add \reg,\reg,x16
.endm
.macro to_double r
  ucvtf d0,\r
  fmov \r,d0
.endm
.macro to_int r
  fmov d0,\r
  fcvtzs \r,d0
.endm
#define invoke(l) bl l
#ifdef __linux__
// place_engine in host.c can run a copy of the text from js_NAME_start to js_NAME_end
// elsewhere. The copy needs the branches to C, which host_branch lists.
.macro host_branch op,target
.Lhost_branch\@:
  \op \target
.pushsection .text,3
  .long .Lhost_branch\@-.
.popsection
.endm
.macro image_end name
.pushsection .text,2
.p2align 2
wasm_entry js_\name\()_branches
.popsection
.pushsection .text,4
wasm_entry js_\name\()_end
.popsection
.endm
#else
.macro host_branch op,target
  \op \target
.endm
.macro image_end name
.endm
#endif
#define system(l) host_branch bl,ext(l)
#define indirect(r) blr r
#define goto(r) br r
#define jump b
#define eq b.eq
#define ne b.ne
#define lo b.lo
#define hi b.hi
#define ls b.ls
#define hs b.hs
#define negv b.lt
#define gev b.ge
#define argfp(r) fmov d0,r
#define fpout(r) fmov r,d0
#define wa w0
#define wb w1
#define wc w2
#define wd w3
#define we w4
#define wf w5
#define wg w6
#define wh w7
#define wt w8
#define wk w20
#define wr w23
#define wp w19
#define wj w21

// A tagged constant: Tag in engine.h plus n.
.macro tagged reg,n
.if (\n) < 4096
  add \reg,JS_TAG,\n
.elseif (\n) < 0x1000000
  add \reg,JS_TAG,(\n) & 0xfff000
.if (\n) & 0xfff
  add \reg,\reg,(\n) & 0xfff
.endif
.else
  ldr \reg,980f
  b 981f
980: .quad 0xfff9000000000000+\n
981:
.endif
.endm

// reg = src tagged as an object or an array.
.macro tag_object reg,src
  orr \reg,\src,OBJECT_TAG
.endm
.macro tag_array reg,src
  orr \reg,\src,ARRAY_TAG
.endm

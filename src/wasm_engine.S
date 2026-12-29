#include "engine.h"

#include "wasm_layout.inc"
#include "wasm_opcodes.inc"

.text
wasm_entry js_wasm_start
#ifdef __aarch64__
#include "wasm_context_arm64.inc"
#include "wasm_jit_arm64.inc"
#include "wasm_runtime_arm64.inc"
#include "asm_arm64.inc"
#define read(r) byte w##r
#define ShiftCount D
#else
#include "asm_x64.inc"
#define read(r) cmp P,K ; hs Lbad ; byte(r,P,0) ; plus(P,1)
#define ShiftCount cl
#include "wasm_runtime_x64.inc"
#include "wasm_jit_x64.inc"
#endif

#include "wasm_decode.inc"

// B = byte of Declared for function A, C = its bit. Clobbers D.
.macro declared_bit
  mov B,A
  shrq(B,3)
  plus(B,Declared)
  mov D,A
  mask(D,7)
  imm(C,1)
  shlq(C,ShiftCount)
.endm

// Section id indexes both tables. Lorder gives validation order, which
// differs from the binary id order for tags and data counts.
#define SectionStart 8
#define SectionDataCount 12
#define SectionTag 13
.p2align 3
Lmagic: .quad 0x16d736100
Lorder: .byte 0,1,2,3,4,5,7,8,9,10,12,13,11,6,0,0
Lsections:
  .long 0, Ltypes-Lsections, Limports-Lsections, Lfunctions-Lsections
  .long Ltables-Lsections, Lmemory-Lsections, Lglobals-Lsections, Lexports-Lsections
  .long Lstart_section-Lsections, Lelements-Lsections, Lcode-Lsections, Ldata-Lsections
  .long Ldata_count-Lsections, Ltags-Lsections
// The largest first operand of each section
Lsection_limits:
  .long 0, MaxTypes, MaxEntries, MaxEntries, MaxTables, MaxMemories, MaxEntries, MaxEntries
  .long MaxEntries, MaxElements, MaxEntries, MaxSegments, MaxSegments, MaxEntries

// arg0 = module, B = bytes, C = length, D = options. A returns status.
// P advances to K (section or body end), J holds the module and R the
// first section operand, usually a count. Section handlers clobber A-H, T, S.
wasm_entry js_wasm_parse
  enter_vm
  mov J,arg0
  // Modules of a script share one type table. Validation uses its own.
  ld(A,J,WASM_PREVIOUS)
  cmp A,0
  ne 1f
  mov A,J
  imm(E,TypeBuckets-(NewTypeBuckets))
  minus(A,E)
1:
  st(A,J,TypeRoot)
  st(D,J,Options)
  ld(A,J,Pool)
  imm(E,WASM_CODE_SIZE-CodeReserve)
  plus(A,E)
  st(A,J,WritableEnd)
  mov P,B
  plus(C,P)
  st(C,J,FileEnd)
  ld(A,P,0)
  addr(B,Lmagic)
  ld(B,B,0)
  cmp A,B
  ne Lbad
  plus(P,8)
Lnext_section:
  ld(K,J,FileEnd)
  cmp P,K
  eq Lready
  read(r)
  invoke(Lu32)
  plus(A,P)
  cmp A,K
  hi Lbad
  mov K,A
  cmp R,0
  ne Lstandard_section
  invoke(Lname)
  ld(C,J,TypePool)
  st(B,C,0)
  st(A,C,8)
  st(K,C,16)
  ld(D,J,CustomLast)
  cmp D,0
  ne Lcustom_append
  st(C,J,CustomFirst)
  jump Lcustom_finish
Lcustom_append:
  st(C,D,24)
Lcustom_finish:
  st(C,J,CustomLast)
  plus(C,32)
  st(C,J,TypePool)
  mov P,K
  jump Lnext_section
Lstandard_section:
  cmp R,SectionTag
  hi Lbad
  addr(A,Lorder)
  byte(b,A,R)
  ld32(c,J,LastSection)
  cmp B,C
  ls Lbad
  st32(b,J,LastSection)
  mov S,R
  invoke(Lu32)
  mov R,A
  shlq(S,2)
  addr(A,Lsection_limits)
  ld32(b,A,S)
  cmp R,B
  hi Llimit
  cmp S,SectionStart*4
  eq 1f
  cmp S,SectionDataCount*4
  eq 1f
  // Each entry takes at least one byte, so the tables have room.
  mov B,K
  minus(B,P)
  cmp R,B
  hi Lbad
1:
  addr(A,Lsections)
  ld32(b,A,S)
  plus(A,B)
#ifdef __aarch64__
  br A
#else
  jmp A
#endif
Lsection_end:
  cmp P,K
  ne Lbad
  jump Lnext_section

#include "wasm_types.inc"
#include "wasm_const.inc"

Lfunctions:
  ld32(a,J,Imports)
  mov S,A
  plus(A,R)
  imm32 B,MaxEntries
  cmp A,B
  hi Llimit
  st32(a,J,Funcs)
  cmp R,0
  eq Lsection_end
  shlq(S,FuncShift)
  plus_at S,J,AtFuncs
  ld32(g,J,Types)
1:
  invoke(Lu32)
  cmp A,G
  hs Lbad
  check_func_type
  shlq(A,5)
  plus(A,VmTypes)
  plus(A,J)
  st(A,S,FuncType)
  plus(S,FuncSize)
  minus(R,1)
  cmp R,0
  ne 1b
  jump Lsection_end

#include "wasm_imports.inc"
#include "wasm_sections.inc"

// G walks AtFuncs and S advances through the writable code pool.
// Lbody saves the section limit and count until the JIT reaches Lbody_end.
Lcode:
  ld32(a,J,Funcs)
  ld32(g,J,Imports)
  minus(A,G)
  cmp R,A
  ne Lbad
  plus(A,G)
  st32(a,J,Bodies)
  cmp R,0
  eq Lsection_end
  ld(A,J,TypePool)
  st(A,J,CatchCursor)
  ld(S,J,CodeEnd)
  shlq(G,FuncShift)
  plus_at G,J,AtFuncs
#ifdef __aarch64__
  mov x14,xzr
#endif
Lbody:
  invoke(Lu32)
  imm32 B,MaxBody
  cmp A,B
  hi Llimit
  plus(A,P)
  cmp A,K
  hi Lbad
  keep(K,R)
  mov K,A
  st(G,J,CurrentFunc)
  st(S,G,FuncEntry)
  jump Lcompile
Lbody_end:
  cmp P,K
  ne Lbad
  take(K,R)
  ld(G,J,CurrentFunc)
  plus(G,FuncSize)
  minus(R,1)
  cmp R,0
  ne Lbody
  ld(A,J,WritableEnd)
  cmp S,A
  hi Llimit
  st(S,J,CodeEnd)
  invoke(Lcatch_index)
  ld(A,J,CatchCursor)
  st(A,J,TypePool)
  jump Lsection_end

Lready:
  ld32(a,J,DataCount)
  cmp A,0
  eq 1f
  ld32(b,J,DataSeen)
  minus(A,1)
  cmp A,B
  ne Lbad
1:
  ld32(a,J,Funcs)
  ld32(b,J,Bodies)
  cmp A,B
  ne Lbad
  invoke(Lstubs)
Lsuccess:
  imm(A,0)
  jump Lreturn
Lunsupported:
Lbad:
  imm(A,-1)
  jump Lreturn
Ltrap:
  imm(A,-2)
  jump Lreturn
Llimit:
  imm(A,-3)
Lreturn:
  leave_vm

#ifdef __aarch64__
#include "wasm_stubs_arm64.inc"
#include "wasm_casts_arm64.inc"
#else
#include "wasm_stubs_x64.inc"
#include "wasm_casts_x64.inc"
#endif
#include "wasm_stubs.inc"
#include "wasm_exceptions.inc"
#include "wasm_tables.inc"
#include "wasm_ref.inc"
#include "wasm_ref_runtime.inc"
#include "wasm_table_runtime.inc"
#include "wasm_cast_runtime.inc"
#include "wasm_gc.inc"
#include "wasm_instance.inc"
#ifdef __aarch64__
image_end wasm
#endif
#ifdef __ELF__
.section .note.GNU-stack,"",%progbits
#endif

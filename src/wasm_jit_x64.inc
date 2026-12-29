// Compiler: r12 cursor, r13 end, r14 module, r15 code, r10 height, r11 control frame.
// Value slots [WindowBase, WindowBase + 8) live in r8..r15 (integers and
// references) or xmm8..xmm15 (floats, and vectors by their first slot). Other
// slots stay at [rbx + 8 * slot]. Direct calls pass the first eight parameter slots in these
// registers as if the window base were 0, and results return the same way.
// Copy [first,last) to r15 and advance it. Clobbers rsi, rcx, rdi and
// flags. Keeps the bytecode cursor, height and control frame.
.macro emit first,last
  lea rsi,[rip+\first]
  lea rcx,[rip+\last]
  sub rcx,rsi
  mov rdi,r15
  rep movsb
  mov r15,rdi
.endm

// Compiler frame at rbp. Guest code uses the frame in wasm_runtime_x64.inc.
.set WindowBase, -76
.set Cond, -80
#define FusedCond 0x100  // Lflags already emitted the comparison.
// The last integer constant in a register: code start and end, and value.
.set ConstStart, -88
.set ConstEnd, -96
.set ConstValue, -104
.set ConstAt, -112
// The last two local.get copies: code start and end, then destination and
// source locations.
.set GetStart, -128
.set GetEnd, -120
.set GetAt, -132
.set GetFrom, -136
.set PrevStart, -152
.set PrevEnd, -144
.set PrevAt, -156
.set PrevFrom, -160
// SIB byte of AtIndex locations.
.set IndexScale, -164
.set Window, 8
// Instruction forms for Lrm: opcode, mandatory prefix, REX.W, escape, imm8.
.set RexW, 0x10000
.set X0F, 0x20000
.set X3A, 0x60000
.set Imm8, 0x80000
.set P66, 0x6600
.set PF2, 0xf200
.set PF3, 0xf300
.set MovLoad, 0x8b|RexW
.set MovStore, 0x89|RexW
.set MovqLoad, 0x7e|X0F|PF3
.set MovqStore, 0xd6|X0F|P66
.set Movaps, 0x28|X0F
.set MovqTo, 0x6e|X0F|P66|RexW
.set MovqFrom, 0x7e|X0F|P66|RexW
.set MovdquLoad, 0x6f|X0F|PF3
.set MovdquStore, 0x7f|X0F|PF3
.set LeaQ, 0x8d|RexW
// Memory locations beside value slots.
.set AtRdi, 0x40000000
.set AtIndex, 0x20000000
// Force full-width fields that the compiler patches after emit.
#define Patch32 0x12345678
#define Patch64 0x123456789abcdef0

// Block boundaries invalidate peephole matches. Preserves registers and flags.
.macro reset_folds
  mov qword ptr [rbp+ConstEnd],0
  mov qword ptr [rbp+GetEnd],0
  mov qword ptr [rbp+PrevEnd],0
.endm

// Link the branch ending at rcx to the code cursor. Scratch rax and flags.
.macro patch_here
  mov rax,r15
  sub rax,rcx
  mov [rcx-4],eax
.endm

// Store eax in the 32-bit field that ends AFTER bytes before the code cursor.
// Clang 18 drops labels further down from an Intel displacement.
.macro stub_field after
  .att_syntax
  movl %eax,-4-(\after)(%r15)
  .intel_syntax noprefix
.endm

// Check the size of a template between two labels.
.macro size_is first,last,n
.if (\last-\first) != \n
.error "template size"
.endif
.endm
// eax = type. Update r10d and VmSlots. A v128 occupies two slots.
.macro push_type
  cmp eax,V128
  jne 990f
  mov [r14+r10*4+VmSlots],eax
  inc r10d
990:
  cmp r10d,MaxSlots
  jae Llimit
  mov [r14+r10*4+VmSlots],eax
  inc r10d
.endm
.macro pop_type
  cmp r10d,[r11+FrameHeight]
  ja 991f
  cmp byte ptr [r11+FrameUnreachable],0
  je Lbad
  jmp 992f
991:
  dec r10d
  cmp dword ptr [r14+r10*4+VmSlots],V128
  jne 993f
  dec r10d
993:
  cmp [r14+r10*4+VmSlots],eax
  je 992f
  push rsi
  mov esi,[r14+r10*4+VmSlots]
  call Lmatch_type
  pop rsi
992:
.endm
.macro space
  cmp r15,[r14+WritableEnd]
  ja Llimit
.endm

#include "wasm_values_x64.inc"
// Point the rel32 fields of chain rcx to address rdx.
Lpatch_chain:
  test rcx,rcx
  jz 2f
  mov eax,[rcx-4]
  mov esi,edx
  sub esi,ecx
  mov [rcx-4],esi
  test eax,eax
  jz 2f
  sub rcx,rax
  jmp Lpatch_chain
2:
  ret
// Emit a rel32 field linked to the chain whose head is at [rsi].
Llink:
  xor eax,eax
  mov rcx,[rsi]
  test rcx,rcx
  jz 1f
  lea rax,[r15+4]
  sub rax,rcx
1:
  mov [r15],eax
  add r15,4
  mov [rsi],r15
  ret

// r10 = function record, r12..r13 = body, r14 = module, r15 = code.
// Replace r10 with the slot count and r11 with the function frame.
// Lop consumes the body. Lend returns to Lbody_end with r15 advanced.
Lcompile:
  space
  mov rax,[r10+FuncType]
  mov [rbp+Signature],rax
  xor r10d,r10d
  xor r11d,r11d
  mov ecx,[rax+8]
  mov rsi,[rax]
  test ecx,ecx
  jz 2f
1:
  mov eax,[rsi]
  add rsi,4
  mov [r14+r11*2+LocalSlots],r10w
  mov byte ptr [r14+r10+InitFlags],1
  inc r11d
  push_type
  dec ecx
  jnz 1b
2:
  call Lu32
  cmp eax,65536
  ja Llimit
  mov ebx,eax
  test eax,eax
  jz 3f
1:
  call Lu32
  mov ecx,eax
  call Lnumeric
  test ecx,ecx
  jz 2f
4:
  mov [r14+r11*2+LocalSlots],r10w
  mov byte ptr [r14+r10+InitFlags],0
  inc r11d
  push_type
  dec ecx
  jnz 4b
2:
  dec ebx
  jnz 1b
3:
  cmp r11d,MaxLocals
  ja Llimit
  mov [r14+Locals],r11d
  mov dword ptr [r14+InitCount],0
  mov dword ptr [rbp+Cond],0
  reset_folds
  lea r11,[r14+VmBlocks]
  mov [r11+FrameHeight],r10
  mov qword ptr [r11+FrameKind],0
  mov qword ptr [r11+FrameJumps],0
  mov rcx,[rbp+Signature]
  movdqu xmm0,[rcx+16]
  movdqu [r11+FrameResult],xmm0
  // The memory entry calls a stub that loads register parameters and
  // falls through to the register entry. It stores results on return.
  // Runtime tail calls enter at the parameter stub.
  mov dword ptr [rbp+WindowBase],0
  emit LTenter,LTenter_end
  emit LTcall,LTcall_end
  push r15
  mov r9,[rbp+Signature]
  add r9,16
  mov ecx,MovStore
  call Lconvention
  emit LTreturn,LTreturn_end
  pop rcx
  patch_here
  emit LTswap,LTswap_end
  mov r9,[rbp+Signature]
  mov ecx,MovLoad
  call Lconvention
  emit LTswap,LTswap_end
  // Small frames keep locals in the window, larger ones only operands.
  xor eax,eax
  cmp r10d,Window-3
  cmova eax,r10d
  mov [rbp+WindowBase],eax
  mov rbx,[r14+CurrentFunc]
  mov rcx,[rbx+FuncCalls]
  mov rdx,r15
  call Lpatch_chain
  mov rax,r15
  sub rax,[rbx+FuncEntry]
  mov [rbx+FuncRegOffset],eax
  mov eax,[rbp+WindowBase]
  mov [rbx+FuncWindow],eax
  emit LTentry,LTentry_end
  mov rcx,[rbx+FuncTails]
  mov rdx,r15
  call Lpatch_chain
  mov [rbx+FuncTailEntry],r15
  cmp dword ptr [rbp+WindowBase],0
  je 1f
  mov dword ptr [rbp+WindowBase],0
  mov r9,[rbp+Signature]
  mov ecx,MovStore
  call Lconvention
  mov [rbp+WindowBase],r10d
1:
  // Clear declared locals.
  mov rax,[rbp+Signature]
  mov ebx,[rax+12]
  cmp ebx,r10d
  jae Lop
  cmp dword ptr [rbp+WindowBase],0
  jne Lzero_local_range
Lzero_local:
  mov eax,ebx
  call Lslot
  cmp eax,16
  jae 4f
  mov ecx,0x31
  sub edx,V128
  cmp edx,2
  ja 5f
  mov ecx,0x57|X0F
5:
  mov edx,eax
  call Lrm
  jmp 6f
4:
  mov ecx,0xc7|RexW
  xor edx,edx
  call Lrm
  mov dword ptr [r15],0
  add r15,4
6:
  inc ebx
  cmp ebx,r10d
  jb Lzero_local
  jmp Lop
Lzero_local_range:
  lea eax,[rbx+16]
  mov ecx,LeaQ
  xor edx,edx
  call Lrm
  mov byte ptr [r15],0xb9
  mov eax,r10d
  sub eax,ebx
  mov [r15+1],eax
  add r15,5
  emit LTzero,LTzero_end
Lop:
  space
  read(a)
  cmp eax,OpReturn
  jbe Lcontrol
  cmp eax,OpReturnCallRef
  jbe Lcall
  cmp eax,OpDrop
  je Ldrop
  cmp eax,OpSelect
  je Lselect
  cmp eax,OpSelectTyped
  je Lselect
  cmp eax,OpTryTable
  je Lblock
  cmp eax,OpLocalGet
  jb Lbad
  cmp eax,OpLocalTee
  jbe Llocal
  cmp eax,OpGlobalSet
  jbe Lglobal
  cmp eax,OpTableSet
  jbe Lreference
  cmp eax,OpI32Load
  jb Lbad
  cmp eax,OpI64Store32
  jbe Laccess
  cmp eax,OpMemoryGrow
  jbe Lmemory_size
  cmp eax,OpF64Const
  jbe Lconst
  cmp eax,OpRefNull
  jb Lbinary
  cmp eax,OpBrOnNonNull
  jbe Lreference
  cmp eax,OpGC
  je Lreference
  cmp eax,OpMisc
  je Lbulk
  cmp eax,OpSIMD
  je Lsimd
  cmp eax,OpAtomic
  je Latomic
  jmp Lbinary
Ldrop:
  cmp r10d,[r11+FrameHeight]
  ja 1f
  cmp byte ptr [r11+FrameUnreachable],0
  je Lbad
  jmp Lop
1:
  dec r10d
  cmp dword ptr [r14+r10*4+VmSlots],V128
  jne Lop
  dec r10d
  jmp Lop

LTenter:
  push rbx
  mov rbx,rsi
LTenter_end:
LTcall:
  .byte 0xe8
  .long 0
LTcall_end:
LTswap:
  xchg rsi,rbx
LTswap_end:
LTreturn:
  pop rbx
  ret
LTreturn_end:
// The host can stop a loop. It then leaves like an overflow.
LTstop:
  jmp 1f
2:
  jmp qword ptr [rbp+Overflow]
1:
LTstop_end:
LTpoll:
  mov rax,[rdi+VmScript]
  cmp dword ptr [rax+INTERRUPT],0
  jne 2b
LTpoll_end:
LTentry:
  mov rax,[rdi+VmScript]
  cmp dword ptr [rax+INTERRUPT],0
  jne 1f
  cmp rsi,[rdi+AtStackLimit]
  ja 1f
  cmp rsp,[rbp+StackFloor]
  ja 2f
1:
  jmp qword ptr [rbp+Overflow]
2:
  push rbx
  mov rbx,rsi
LTentry_end:
LTzero:
  xor edx,edx
1:
  mov [rax],rdx
  add rax,8
  dec ecx
  jnz 1b
LTzero_end:
LTimport:
  mov ecx,OpCall
  mov eax,Patch32
  jmp qword ptr [rbp+Runtime]
LTimport_end:
size_is LTimport,LTimport_end,13
LTruntime:
  mov ecx,Patch32
  movabs rax,Patch64
  call qword ptr [rbp+Runtime]
LTruntime_end:
size_is LTruntime,LTruntime_end,18

#include "wasm_locals_x64.inc"
#include "wasm_memory_x64.inc"
#include "wasm_simd_x64.inc"

#include "wasm_control_x64.inc"

Lreference:
  keep(G,H)
  mov ebx,r10d
  mov edx,[r11+FrameHeight]
  mov [r14+RefBase],edx
  movzx edx,byte ptr [r11+FrameUnreachable]
  mov [r14+RefDead],edx
  jmp Lref_compile
Lref_emit:
  take(G,H)
  mov edi,r10d
  sub edi,ebx
  shl edi,3
  mov r10d,ebx
  mov ebx,[r14+RefOpcode]
  mov rdx,[r14+RefImm]
  mov [rbp+MemImm],rdx
  mov dword ptr [rbp+MemIndex],0
  mov eax,[r14+RefResult]
  jmp Lhelper

// Emit a call of the runtime for the instruction in RefOpcode.
Lref_call:
  mov ebx,[r14+RefOpcode]
  mov rax,[r14+RefImm]
  mov [rbp+MemImm],rax
  jmp Lemit_runtime

// The type check has popped the operand into slot rbx.
Lemit_is_null:
  take(G,H)
  mov r10d,ebx
  lea r9,[rip+Loperations]
  add r9,(OpI64Eqz-OpI32Eqz)*8
  jmp Lnumeric_popped

// The index of type eax is in slot rbx.
Lemit_table_get:
  take(G,H)
  mov r10d,ebx
  mov edx,eax
  mov ecx,0x8b
  cmp eax,126
  jne 1f
  or ecx,RexW
1:
  push rcx
  mov eax,r10d
  call Lloc
  call Lfold_get
  pop rcx
  xor edx,edx
  call Lrm
  push r15
  emit LTentry_get,LTentry_get_end
  mov edi,[r14+RefImm]
  call Ltable_offset
  pop rcx
  mov [rcx+3],eax
  mov eax,[r14+RefResult]
  call Lpush_rax
  jmp Lop

// Access a struct field or array element that is not a vector, or read an array
// length. The object is in slot r10, then an index, then a value to store.
Lemit_access:
  take(G,H)
  mov r10d,ebx
  mov ebx,[r14+RefOpcode]
  lea ecx,[r10+1]
  cmp ebx,RtStructSet
  je 1f
  inc ecx
  cmp ebx,RtArraySet
  jne 2f
1:
  mov eax,ecx
  mov edx,[r14+RefField]
  call Lloc
  call Lfold_get
  mov r9d,eax
2:
  cmp ebx,RtArrayGet
  jb 3f
  cmp ebx,RtArrayLen
  je 3f
  lea eax,[r10+1]
  mov edx,127
  call Lloc
  call Lfold_get
  mov r8d,eax
3:
  mov eax,r10d
  mov edx,126
  call Lloc
  call Lfold_get
  mov ecx,MovLoad
  mov edx,1
  call Lrm
  test byte ptr [r14+RefObject],128
  jnz 4f
  emit LTobject,LTobject_end
4:
  cmp ebx,RtStructSet
  jne 2f
  call Lneeds_barrier
  je 2f
  emit LTbarrier,LTbarrier_end
2:
  cmp ebx,RtArrayLen
  jne 5f
  emit LTlength,LTlength_end
  mov eax,127
  call Lpush_rax
  jmp Lop
5:
  mov byte ptr [rbp+IndexScale],0x21
  sub ebx,RtArrayGet
  jae 6f
  add ebx,RtArrayGet-RtStructGet
  movzx eax,word ptr [r14+RefImm+6]
  lea edi,[rax*8+AtIndex+16]
  mov eax,[r14+RefField]
  jmp 7f
6:
  mov eax,r8d
  mov ecx,0x8b
  xor edx,edx
  call Lrm
  cmp ebx,RtArraySet-RtArrayGet
  jne 1f
  call Lneeds_barrier
  je 1f
  emit LTindex_store,LTindex_store_end
  jmp 2f
1:
  emit LTindex,LTindex_end
2:
  mov eax,[r14+RefField]
  xchg eax,r10d
  call Lelement_shift
  xchg eax,r10d
  shl ecx,6
  inc ecx
  mov [rbp+IndexScale],cl
  mov edi,AtIndex+16
7:
  // ebx = 0 for a plain get, 1 signed, 2 unsigned and 3 for a set.
  mov ecx,1
  mov edx,127
  sub edx,eax
  cmp edx,3
  cmovbe ecx,edx
  mov edx,0x78
  sub edx,eax
  cmp edx,1
  ja 8f
  lea ecx,[rdx+4]
  cmp ebx,3
  je 8f
  lea ecx,[rdx*2+rbx+3]
8:
  cmp ebx,3
  jne 9f
  add ecx,14
9:
  lea rsi,[rip+Lmem_forms]
  mov ecx,[rsi+rcx*4]
  xchg edi,ecx
  mov edx,eax
  xchg ebx,ecx
  mov eax,r9d
  cmp ecx,3
  je Lstore_indexed
  mov eax,[r14+RefResult]
  jmp Lload_indexed

// Out: NE if a store of the type RefField can make an old object refer to a new one
// Clobbers: rax
Lneeds_barrier:
  mov eax,[r14+RefField]
  sub eax,0x77
  cmp eax,127-0x77
  jbe 1f
  add eax,0x77
  or eax,128
  cmp eax,I31Ref|128
  ret
1:
  cmp eax,eax
  ret

LTentry_get:
  mov rcx,[rdi+Patch32]
  cmp rax,[rcx]
  jb 1f
  jmp qword ptr [rbp+TrapAt]
1:
  mov rcx,[rcx+TableData]
  mov rax,[rcx+rax*8]
LTentry_get_end:
LTflag:
  test eax,eax
LTflag_end:
LTobject:
  test rcx,rcx
  jnz 1f
  jmp qword ptr [rbp+TrapAt]
1:
LTobject_end:
// Remember the old object rcx before a store of a reference, as Lgc_remember does.
LTbarrier:
  test byte ptr [rcx-GcLink],GcOldBit
  jz 1f
  mov rax,[rcx]
  shr rax,TypeBits
  shl rax,4
  mov rax,[rax+GcOwner]
  mov rdx,[rax+GcOld]
  mov [rcx-GcLink],rdx
  mov [rax+GcOld],rcx
1:
LTbarrier_end:
// The bound for stores is 0 for an old array. Remember it and compare with the length.
LTindex_store:
  cmp eax,[rcx+GcOpen]
  jb 2f
  test byte ptr [rcx-GcLink],GcOldBit
  jz 1f
  push rax
  mov rax,[rcx]
  shr rax,TypeBits
  shl rax,4
  mov rax,[rax+GcOwner]
  mov rdx,[rax+GcOld]
  mov [rcx-GcLink],rdx
  mov [rax+GcOld],rcx
  mov eax,[rcx+GcLength]
  mov [rcx+GcOpen],eax
  pop rax
1:
  cmp eax,[rcx+GcLength]
  jb 2f
  jmp qword ptr [rbp+TrapAt]
2:
LTindex_store_end:
LTlength:
  mov eax,[rcx+8]
LTlength_end:
LTindex:
  cmp eax,[rcx+8]
  jb 1f
  jmp qword ptr [rbp+TrapAt]
1:
LTindex_end:

// The runtime stores the operand ref and a flag that selects the branch.
Lemit_ref_branch:
  take(G,H)
  cmp dword ptr [r14+RefForm],CAST_RUNTIME
  jne Lemit_test_branch
  mov eax,r10d
  call Lspill
  mov r10d,ebx
  push rbx
  call Lref_call
  lea eax,[r10+1]
  call Lreload
Lemit_flag_branch:
  mov eax,[r14+RefDepth]
  call Ltarget_depth
  call Llabel_types
  mov eax,[r14+RefTaken]
  test eax,eax
  jz 1f
  cmp dword ptr [r9+8],0
  je Lbad
  push_type
1:
  call Lpop_types
  cmp dword ptr [r14+RefForm],CAST_RUNTIME
  je 1f
  emit LTflag,LTflag_end
  jmp 2f
1:
  mov eax,[rsp]
  add eax,17
  mov ecx,0x83|RexW|Imm8
  mov edx,7
  call Lrm
2:
  mov word ptr [r15],0x840f
  mov dword ptr [r15+2],0
  add r15,6
  push r15
  call Ljump
  pop rcx
  patch_here
  call Lpush_types
  pop rax
  cmp dword ptr [r14+RefTaken],0
  je 3f
  dec r10d
3:
  mov eax,[r14+RefResult]
  test eax,eax
  jz Lop
  push_type
  jmp Lop

#include "wasm_new_x64.inc"
#include "wasm_calls_x64.inc"
#include "wasm_numeric_x64.inc"

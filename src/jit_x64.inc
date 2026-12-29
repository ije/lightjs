// x64 bytecode JIT. Native code uses the interpreter's frame and
// accumulator. Every bytecode starts with its inputs in their homes.
Ljit_function:
  lea C,[E+FNDESC_JIT]
  lea D,[E+FNDESC_COUNTER]
Ljit_entry:
  cmp dword ptr [S+DEBUG_ARMED],0
  jne Linterp_dispatch
  dec dword ptr [D]
  je Ljit_tier
  mov A,[C]
  test A,A
  jz Linterp_dispatch
  jmp A
Ljit_tier:
  call Ljit_compile
  test A,A
  jz Linterp_dispatch
  jmp A

// Machine code reaches constants and routines through S. A load or a call
// then takes 7 bytes and no register.
.macro jit_table constant,routine
  \constant TAG,Tag
  \constant FALSE,Tag+2
  \constant NAN,NaNValue
  \constant HOLE,Tag+ArrayHole
  \constant ARRAY,ArrTag
  \constant OBJECT,ObjTag
  \constant FUNCTION,FnTag
  .irp name,step,operate,equal,truthy,type_index,text_length,get_element,set_element,arg_length,arg_at,load_late,get_field,get_other,set_field,get_private,set_private,has_private,instance,iterate,pattern,enumerate,call,spread,super,super_base,bind_this,super_value
    \routine Ljit_\name
  .endr
  .irp name,Linterp_dispatch,Linterp_return,Lnew_shape,Lnew_object,Linterrupted
    \routine \name
  .endr
#ifndef LJS_VM_NOOPT
  .irp name,continue,read_field,array_forward,invoke_this,forward,loop_exit
    \routine Ljit_\name
  .endr
  .irp name,exit,deep,refresh,construct,literal,run_equal,run_truthy,run_late,run_forward,step_equal,run_math,run_extreme,run_char,run_get,run_has,run_set,run_add,run_delete,run_in,run_text,run_typeof,run_template,run_length,run_element,run_result,run_mapped,run_filtered,run_rest,run_push,run_pop,run_store,run_target,empty
    \routine Lflow_\name
  .endr
  .irp name,Larray_ints,Larray_doubles
    \routine \name
  .endr
#endif
.endm
.set Ljit_table_size,0
.macro jit_constant_offset name,value
  .set JIT_AT_\name,JIT_TABLE+Ljit_table_size
  .set Ljit_table_size,Ljit_table_size+8
.endm
.macro jit_routine_offset name
  jit_constant_offset \name
.endm
  jit_table jit_constant_offset,jit_routine_offset
.if JIT_TABLE+Ljit_table_size > SHAPE_ROOTS
  .error "JIT table overlaps the string views"
.endif

// The table is full. The BigInts of the object tier are apart.
.set JIT_AT_Lflow_run_bigint,JIT_BIGINTS
.set JIT_AT_Lflow_box_signed,JIT_BIGINTS+8
.set JIT_AT_Lflow_box_unsigned,JIT_BIGINTS+16

// Clobbers: A
Ljit_table_init:
.macro jit_constant_store name,value
  mov A,\value
  mov [S+JIT_AT_\name],A
.endm
.macro jit_routine_store name
  lea A,[rip+\name]
  mov [S+JIT_AT_\name],A
.endm
  jit_table jit_constant_store,jit_routine_store
#ifndef LJS_VM_NOOPT
  .irp name,run_bigint,box_signed,box_unsigned
    jit_routine_store Lflow_\name
  .endr
#endif
  mov A,ObjTag
  mov [S+JIT_TAGS],A
  mov A,ArrTag
  mov [S+JIT_TAGS+8],A
  mov A,FnTag
  mov [S+JIT_TAGS+16],A
  // Object tags include S, so one subtraction checks tag and range.
  add [S+JIT_AT_ARRAY],S
  add [S+JIT_AT_OBJECT],S
  add [S+JIT_AT_FUNCTION],S
  ret

// J points at the opcode. Push the expected next PC (J + 2 + operand
// bytes) above the native return address. Linterp_dispatch routes a pending
// step to Ljit_resume. Only a matching J returns to native code. A branch
// elsewhere drops the return address and a throw unwinds the step.
Ljit_step:
  movzx eax,word ptr [J]
  lea H,[rip+Lop_length]
  movzx edi,byte ptr [H+A]
  lea T,[J+T+2]
  push T
  jmp Linterp_fetch
Ljit_resume:
  pop T
  cmp J,T
  jne 1f
  ret
1:
  add SP,8
  jmp Linterp_fetch

#ifndef LJS_VM_NOOPT
// Pairs of byte offsets from FNDESC_CODE and FNDESC_JIT, ending with PC = -1.
#define JIT_RESUME_PC   0
#define JIT_RESUME_CODE 4
#define JIT_RESUME_SIZE 8

// A loop can outlive the native function it started in. Look up the
// continuation in the current function's table of relative offsets. Without
// code for the function, take the table of the last outer loop with inner
// loops. It is valid while the slot of that loop still has the same code.
Ljit_continue:
  mov E,[K+FRAME_CONSTS]
  mov E,[E+CODE_HDR_DESC]
  mov A,[E+FNDESC_JIT]
  test A,A
  jz Ljit_continue_loop
  mov C,[E+FNDESC_DIRECT]
  cmp C,1
  ja 1f
  // Code of the object tier continues in the baseline.
  mov C,[E+FNDESC_CONSTS]
  mov A,[C+CODE_HDR_BASE_JIT]
  test A,A
  jz Linterp_dispatch
  mov C,[C+CODE_HDR_BASE]
1:
  mov T,C
  and T,-3
  cmp T,A
  je Linterp_dispatch
  shr C,1
  jz Linterp_dispatch
  add C,A
  mov B,J
  sub B,[E+FNDESC_CODE]
Ljit_find_resume:
  cmp esi,[C+JIT_RESUME_PC]
  je Ljit_resume_found
  jb Linterp_dispatch
  add C,JIT_RESUME_SIZE
  jmp Ljit_find_resume
Ljit_resume_found:
  mov edx,[C+JIT_RESUME_CODE]
  add A,C
  jmp A
Ljit_continue_loop:
  mov D,[E+FNDESC_CONSTS]
  mov edx,[D+CODE_HDR_BASE+4]
  test C,C
  jz Linterp_dispatch
  mov A,[D+CODE_HDR_BASE_JIT]
  test A,A
  jz Linterp_dispatch
  add C,[E+FNDESC_CODE]
  cmp A,[C]
  jne Linterp_dispatch
  mov edx,[D+CODE_HDR_BASE]
  jmp 1b
#endif

#ifndef LJS_VM_NOOPT
.macro jit_callee callee,miss,native,class
  mov B,FnTag
  xor B,\callee
  mov T,B
  sub T,S
  cmp T,SCRIPT_SIZE
.ifb \native
  jae \miss
.else
  jae \native
.endif
  mov E,[B+8]
  mov T,E
  sub T,S
  cmp T,SCRIPT_SIZE
  jae \miss
  lea T,[rip+Linterp_enter]
  cmp [E+ENTRY_PC],T
.ifb \class
  jne \miss
.else
  jne \class
.endif
.endm
#endif

#include "jit_calls_x64.inc"
#include "jit_super_x64.inc"
#include "jit_stubs_x64.inc"

// Compiler registers: P descriptor, K bytecode, J output, R arena.
#define JIT_FIRST 0
#define JIT_END 8
#define JIT_SLOT 16
#define JIT_COUNTER 24
#define JIT_LIMIT 32
#define JIT_FIX 40
#define JIT_PLAN 48
#define JIT_OP 64
#define JIT_NEXT 72
#define JIT_TMP 80
#define JIT_MARK 88
#define JIT_LOCAL 96
#define JIT_FLOW 104  // the object tier compiles this region
#define JIT_SAVED_K 40 // stack offset of the frame during a compilation
#define JIT_MAP 0x2400
#define JIT_EDGES 0x200000
#define JIT_CODE 0x800000

// A zero patch address requests a resume table entry instead of a rel32.
#define JIT_EDGE_TARGET 0
#define JIT_EDGE_PATCH  8
#define JIT_EDGE_SIZE   16

// Force full-width fields in templates patched after jit_template_end.
#define JIT_DISP32 0x10000
#define JIT_IMM64  0x100000000

// REX and opcode for movabs into a runtime register.
#define JIT_MOV_A 0xb848
#define JIT_MOV_B 0xbe48
#define JIT_MOV_H 0xbb49
#define JIT_MOV_R 0xbb48
#define JIT_MOV_H 0xbb49
#define JIT_MOV_SIZE 10
// lea with a 32-bit offset from S, which reaches all bytecode.
#define JIT_LEA_A 0x878d49
#define JIT_LEA_B 0xb78d49
#define JIT_LEA_J 0xb78d4d
#define JIT_LEA_SIZE 7
// call and jmp through the table in S
#define JIT_CALL 0x97ff41
#define JIT_JUMP 0xa7ff41
#define JIT_RUNTIME_SIZE 7
#define JIT_STEP_SIZE (JIT_LEA_SIZE+JIT_RUNTIME_SIZE)

// Copy a template at the emission site. The assembler resolves branches
// inside each template. Bytecode branches are linked once at the end.
// The compiler skips [998,999) and copies it to J, advancing J by its
// length. The copy uses B (source), D (count), T (destination) and flags.
.macro jit_template_begin
  jmp 999f
998:
.endm
.macro jit_template_end
999:
  lea B,[rip+998b]
  lea D,[rip+999b]
  sub D,B
  mov T,J
  rep movsb
  mov J,T
.endm
// Copy value from a compiler register into the generated instruction.
// Advance J and clobber flags. At runtime J holds the bytecode PC.
.macro jit_movabs opcode,value
  mov word ptr [J],\opcode
  mov [J+2],\value
  add J,JIT_MOV_SIZE
.endm
// Emit lea of an address in the script. Advance J and clobber flags.
.macro jit_address opcode,value
  mov dword ptr [J],\opcode
  mov [J+3],\value
  sub [J+3],r15d
  add J,JIT_LEA_SIZE
.endm
.macro jit_pc pc
  jit_address JIT_LEA_J,\pc
.endm
// Emit a call or jump to a routine of jit_table. Advance J and clobber flags.
.macro jit_runtime target,op=JIT_CALL
  mov dword ptr [J],\op
  mov dword ptr [J+3],JIT_AT_\target
  add J,JIT_RUNTIME_SIZE
.endm
// Stop the script if the host asks for it. Clobbers flags at run time.
.macro jit_poll
  jit_template_begin
    cmp dword ptr [S+INTERRUPT],0
    je 1f
    .skip JIT_RUNTIME_SIZE
1:
  jit_template_end
  sub J,JIT_RUNTIME_SIZE
  jit_runtime Linterrupted,JIT_JUMP
.endm
.macro jit_leave pc
  jit_pc \pc
  jit_runtime Linterp_dispatch,JIT_JUMP
.endm
.macro jit_continue pc
#ifndef LJS_VM_NOOPT
  jit_pc \pc
  jit_runtime Ljit_continue,JIT_JUMP
#else
  jit_leave \pc
#endif
.endm
.macro jit_step
  jit_pc K
  jit_runtime Ljit_step
.endm
.macro jit_slot offset=2
  movsx eax,word ptr [K+\offset]
  shl eax,3
  mov [J-4],eax
.endm

// Append a fixup for bytecode address B. Clobbers A, B and flags.
.macro jit_edge patch
  sub B,[R+JIT_FIRST]
  mov A,[R+JIT_FIX]
  mov [A+JIT_EDGE_TARGET],B
  mov qword ptr [A+JIT_EDGE_PATCH],\patch
  add qword ptr [R+JIT_FIX],JIT_EDGE_SIZE
.endm

// C is the publication slot, D its counter, E the descriptor and J the
// start of the region. A loop ends with the JmpLoop containing its slot.
// A returns the entry or zero. On an optimizer miss it returns the old
// entry. Preserves P, K, J, R, S, BP and SP. Caller-saved registers and
// flags are scratch.
Ljit_compile:
  mov dword ptr [D],0x7fffffff
#ifndef LJS_VM_NOOPT
  // Return to an optimized loop some iterations after an exit.
  lea A,[E+FNDESC_JIT]
  cmp C,A
  je 1f
  mov A,[C]
  test A,A
  jz 1f
  cmp dword ptr [C+8],LOOP_MIXED
  jne 3f
  mov B,C
  push A
  call Ljit_start_profile
  pop A
  ret
3:
  cmp dword ptr [C+8],1
  jb 1f
  je 2f
  dec dword ptr [C+8]
2:
  ret
1:
#endif
  lea T,[SP+CALL_BUDGET]
  cmp T,BP
  jb Ljit_skip_compile
  lea A,[E+FNDESC_JIT]
  lea H,[C+JMPLOOP_SIZE-8]
  cmp C,A
  cmove H,[E+FNDESC_CODE_END]
  mov A,H
  sub A,J
  cmp A,(JIT_EDGES-JIT_MAP-8)/4
  ja Ljit_skip_compile
  entry
  keep(P,K)
  keep(J,C)
  keep(D,H)
  mov P,E
  mov K,J
  call_c ext(js_jit_arena)
  test A,A
  jz Ljit_restore
  mov R,A
  mov [R+JIT_FIRST],K
  call Ljit_log
  mov A,[SP+8]
  mov [R+JIT_END],A
  mov A,[SP+24]
  mov [R+JIT_SLOT],A
  mov A,[SP]
  mov [R+JIT_COUNTER],A
  lea J,[R+JIT_CODE]
  lea A,[J+JIT_CHUNK_SIZE-512]
  mov [R+JIT_LIMIT],A
  lea A,[R+JIT_EDGES]
  mov [R+JIT_FIX],A
  pxor xmm0,xmm0
  movdqu [R+JIT_PLAN],xmm0
#ifndef LJS_VM_NOOPT
  mov qword ptr [R+JIT_LOCAL],0
  mov qword ptr [R+JIT_FLOW],0
  mov A,[R+JIT_SLOT]
  cmp qword ptr [A],0
  je 1f
  // The numeric tier would leave at every BigInt.
  call Ljit_had_bigint
  jne Ljit_fail
  jmp Lopt_build
1:
  xor eax,eax
  test qword ptr [P+FLAGS],ESCAPES+BOUND+NEED_TARGET
  setz al
  mov [R+JIT_LOCAL],A
  // Record nested loop entries before the map holds machine addresses.
  // A compiled caller can then enter its hot loops on the first test.
  mov F,K
Ljit_scan_loop:
  cmp F,[R+JIT_END]
  jae Ljit_baseline
  mov C,F
  sub C,K
  mov qword ptr [R+C*4+JIT_MAP],0
  movzx eax,word ptr [F]
  // Tail evals, eval and lazy arguments need the dispatch frame.
  cmp A,OP_CallEval
  je 3f
  // Super in a function that shares this with an arrow function
  cmp A,OP_SuperPrepare
  je 3f
  cmp A,OP_SuperCall
  je 3f
  cmp A,OP_DerivedThis
  je 3f
  cmp A,OP_NewTarget
  jb 4f
  je 3f
  // Patterns and rest parameters only use the slots.
  cmp A,OP_IterOpen
  jb 3f
  cmp A,OP_RestArgs
  jbe 4f
  // Ljit_local_saved stores the arguments that these read.
  lea C,[A-OP_SaveArgs]
  cmp C,OP_ArgAt-OP_SaveArgs
  jbe 4f
  cmp A,OP_GetPrivate
  jae 4f
3:
  mov qword ptr [R+JIT_LOCAL],0
4:
  cmp A,OP_JmpLoop
  jne Ljit_scan_next
  lea H,[F+10]
  cmp H,[R+JIT_SLOT]
  je Ljit_scan_next
  movsxd T,dword ptr [F+2]
  lea T,[F+T*2+6]
  sub T,K
  cmp T,C
  jae Ljit_scan_next
  mov [R+T*4+JIT_MAP],H
Ljit_scan_next:
  lea C,[rip+Lop_length]
  movzx edx,byte ptr [C+A]
  lea F,[F+C+2]
  jmp Ljit_scan_loop
#endif
  jmp Ljit_baseline
// Clear the list of places. Clobbers: A
Ljit_log:
  mov A,1<<32
  mov [R+JIT_LOG],A
  mov [R+JIT_LOG+LOG_FRAME],P
  mov qword ptr [R+JIT_LOG+LOG_FRAME+8],0
  ret

Ljit_skip_compile:
  xor A,A
  ret

#include "jit_emit_x64.inc"
#include "jit_fields_x64.inc"
#include "jit_numeric_x64.inc"
#include "jit_control_x64.inc"

Ljit_finish:
  jit_continue K
  lea A,[R+JIT_EDGES]
Ljit_link_edge:
  cmp A,[R+JIT_FIX]
  jae Ljit_edges_done
  mov B,[A+JIT_EDGE_TARGET]
  mov B,[R+B*4+JIT_MAP]
  mov C,[A+JIT_EDGE_PATCH]
#ifndef LJS_VM_NOOPT
  test C,C
  jz Ljit_link_resume
#endif
  sub B,C
  sub B,4
  mov [C],esi
Ljit_next_edge:
  add A,JIT_EDGE_SIZE
  jmp Ljit_link_edge
#ifndef LJS_VM_NOOPT
Ljit_link_resume:
  cmp J,[R+JIT_LIMIT]
  ja Ljit_fail
  lea C,[R+JIT_CODE]
  sub B,C
  cmp qword ptr [R+JIT_LOCAL],1
  ja Ljit_write_resume
  neg C
  add C,J
  shl C,1
  or [R+JIT_LOCAL],C
Ljit_write_resume:
  mov C,[A+JIT_EDGE_TARGET]
  add C,[R+JIT_FIRST]
  sub C,[P+FNDESC_CODE]
  mov [J+JIT_RESUME_PC],edx
  mov [J+JIT_RESUME_CODE],esi
  add J,JIT_RESUME_SIZE
  jmp Ljit_next_edge
#endif
Ljit_edges_done:
#ifndef LJS_VM_NOOPT
  cmp qword ptr [R+JIT_LOCAL],1
  jbe Ljit_publish
  mov dword ptr [J+JIT_RESUME_PC],-1
  add J,4
#endif
Ljit_publish:
  mov T,S
  lea B,[R+JIT_CODE]
  mov C,J
  sub C,B
  mov D,[R+JIT_SLOT]
  mov E,SP
  lea F,[R+JIT_PLAN]
  mov A,[R+JIT_COUNTER]
  call_c ext(js_vm_publish),A
#ifndef LJS_VM_NOOPT
  cmp qword ptr [R+JIT_FLOW],0
  je 1f
  test A,A
  jz Lflow_give_up
  call Lflow_own_records
1:
#endif
  test A,A
  jz Ljit_fail
  mov B,[R+JIT_SLOT]
#ifndef LJS_VM_NOOPT
  lea D,[P+FNDESC_JIT]
  cmp B,D
  jne 3f
  mov C,[R+JIT_LOCAL]
  mov E,[P+FNDESC_CONSTS]
  mov qword ptr [E+CODE_HDR_BASE_JIT],0
  cmp qword ptr [B],0
  je 4f
  or C,A
  cmp qword ptr [R+JIT_FLOW],0
  je 4f
  mov D,[B]
  mov [E+CODE_HDR_BASE_JIT],D
  mov C,[P+FNDESC_DIRECT]
  mov [E+CODE_HDR_BASE],C
  and C,1
  lea D,[P+FNDESC_JIT]
4:
  mov [P+FNDESC_DIRECT],C
3:
  cmp qword ptr [B],0
  je Ljit_first_code
  cmp B,D
  je 1f
  mov dword ptr [B+8],LOOP_RETRIES
  cmp qword ptr [R+JIT_FLOW],0
  je 1f
  mov dword ptr [B+8],LOOP_FLOW
  jmp 1f
Ljit_first_code:
  cmp B,D
  je 2f
  // Keep the continuations of an outer loop, see Ljit_continue_loop.
  mov C,[R+JIT_LOCAL]
  cmp C,1
  jbe 3f
  cmp qword ptr [P+FNDESC_JIT],0
  jne 3f
  mov E,[P+FNDESC_CONSTS]
  mov [E+CODE_HDR_BASE_JIT],A
  mov [E+CODE_HDR_BASE],edx
  mov C,B
  sub C,[P+FNDESC_CODE]
  mov [E+CODE_HDR_BASE+4],edx
3:
  push A
  call Ljit_start_profile
  pop A
  jmp 1f
2:
  mov D,[R+JIT_COUNTER]
  mov dword ptr [D],OPT_CALL_THRESHOLD
1:
#endif
  mov [B],A
  push A
  push A
  mov T,S
  lea B,[R+JIT_LOG]
  mov C,A
  mov D,JIT_CHUNK_SIZE
  call_c ext(js_vm_places)
  pop A
  pop A
  jmp Ljit_done
Ljit_fail:
  mov A,[R+JIT_SLOT]
  mov A,[A]
#ifndef LJS_VM_NOOPT
  test A,A
  jz Ljit_done
  cmp qword ptr [R+JIT_FLOW],0
  je Lflow_build
#endif
Ljit_done:
  mov [SP],A
  mov T,R
  xor B,B
  mov C,R
  mov D,R
  mov E,R
  mov F,R
  call_c ext(js_jit_recycle)
  mov A,[SP]
Ljit_restore:
  add SP,16
  take(J,C)
  take(P,K)
  leave

#ifndef LJS_VM_NOOPT
#include "opt.inc"
#include "flow_x64.inc"
#include "flow_join_x64.inc"
#include "flow_ops_x64.inc"
#include "flow_fields_x64.inc"
#include "flow_native_x64.inc"
#include "flow_bigint_x64.inc"
#include "flow_each_x64.inc"
#include "flow_text_x64.inc"
#include "flow_pattern_x64.inc"
#include "flow_arguments_x64.inc"
#include "flow_ways_x64.inc"
#include "flow_calls_x64.inc"
#include "flow_super_x64.inc"
#include "flow_build_x64.inc"
#include "flow_exit_x64.inc"
#include "flow_date_x64.inc"
#endif

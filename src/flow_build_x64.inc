// Start and end of a compilation in the object tier, and its exits.
// An exit is a call of Lflow_exit followed by this data in 32-bit words:
// offset to the area size, PC, depth and flags, count, then an EF_*
// record for each inlined frame and an EX_* word for each slot. A constant
// follows its word. Addresses are relative to S.
#define EX_NEXT     0
#define EX_FIX      8
#define EX_DATA     16
#define EX_LENGTH   24
#define EX_SIZE     32

#define ED_INFO     0
#define ED_PC       4
#define ED_DEPTH    8
#define ED_COLD     9
#define ED_COUNT    10
#define ED_FRAMES   12
#define EF_DESC     0
#define EF_CALL     4
#define EF_HOME     8
#define EF_ARGC     12
#define EF_KIND     14
#define EF_SIZE     16
// Location of a value
#define EL_REG      0
#define EL_XMM      1
#define EL_CONST    2
#define EL_HOME     3
#define EL_RAW      4       // plus type - VT_OBJECT
#define EL_WORD     (EL_RAW+VT_BIGINT-VT_OBJECT) // plus V_SIGN, with V_XMM in bits 20-27

// The area, the address of the validity word
#define IN_AREA     0
#define IN_VALID    8
#define IN_SIZE     16

// Branch to the exit of the current state on condition A.
Lflow_guard:
  keep(E,F)
  keep(G,H)
  push A
  mov C,[R+FL_EXIT]
  test C,C
  jnz 1f
  call Lflow_exit_data
  mov [R+FL_EXIT],C
1:
  add C,EX_FIX
  pop A
  call Lflow_branch
  take(G,H)
  take(E,F)
  ret
// Describe the state before the instruction. Out: C = exit
Lflow_exit_data:
  mov B,EX_SIZE
  call Lflow_reserve
  mov E,C
  mov A,[R+FL_EXITS]
  mov [E+EX_NEXT],A
  mov [R+FL_EXITS],E
  // Write behind the free space and claim it at the end.
  mov T,[R+FL_BUMP]
  mov [E+EX_DATA],T
  lea A,[T+FLOW_DEPTH*(64*12+EF_SIZE)+ED_FRAMES]
  lea C,[R+FL_HEAP_END]
  cmp A,C
  ja Lflow_fail
  mov A,K
  sub A,S
  mov [T+ED_PC],eax
  mov A,[R+FL_DEPTH]
  mov [T+ED_DEPTH],al
  mov C,[R+FL_COLD]
  mov [T+ED_COLD],dl
  xor H,H                    // number of slots
  lea F,[T+ED_FRAMES]
  lea G,[R+FL_FRAMES]
1:
  test A,A
  jz 2f
  mov C,[G+FR_CALL]
  sub C,S
  mov [F+EF_CALL],edx
  add G,1<<FR_SHIFT
  mov C,[G+FR_DESC]
  sub C,S
  mov [F+EF_DESC],edx
  mov C,[G+FR_HOME]
  mov [F+EF_HOME],edx
  mov C,[G+FR_ARGC]
  mov [F+EF_ARGC],dx
  mov C,[G+FR_KIND]
  mov [F+EF_KIND],dx
  add F,EF_SIZE
  dec A
  jmp 1b
2:
  // G = the current frame
  mov C,K
  sub C,[G+FR_CODE]
  shl C,2
  add C,[G+FR_LIVE]
  mov C,[C]
  mov A,[R+FL_DEPTH]
  shl A,6
  jz 4f
  bts C,FS_THIS
  bts C,FS_CALLEE
4:
  // A = first slot of the frame, C = its live slots
  test C,C
  jz 7f
  bsf D,C
  lea B,[C-1]
  and C,B
  add D,A
  movzx esi,word ptr [R+FL_SLOTS+D*2]
  test B,B
  jz 4b
  cmp si,[R+FL_HOMES+D*2]
  jne 41f
  // The runtime takes the accumulator from here.
  mov T,D
  and T,63
  cmp T,FS_ACC
  jne 4b
41:
  push A
  push C
  call Lflow_locate
  pop C
  pop A
  jmp 4b
7:
  sub A,64
  js 8f
  sub G,1<<FR_SHIFT
  mov C,[G+FR_AFTER]
  jmp 4b
8:
  mov T,[E+EX_DATA]
  mov [T+ED_COUNT],xh
  sub F,T
  mov [E+EX_LENGTH],F
  lea A,[T+F+7]
  and A,-8
  mov [R+FL_BUMP],A
  mov C,E
  ret
// Append the location of value B for slot D to F, H. A word has the slot in
// bits 0-9, a register or source slot in bits 10-19 and EL_* from bit 28.
Lflow_locate:
  mov T,D
  flow_value C,B
  test byte ptr [C+V_FLAGS],VF_CONST
  jnz 3f
  movzx eax,byte ptr [C+V_REG]
  test A,A
  jz 1f
  dec A
  mov ecx,EL_REG
  cmp byte ptr [C+V_RAW],0
  je 5f
  movzx ecx,byte ptr [C+V_TYPE]
  add ecx,EL_RAW-VT_OBJECT
  cmp ecx,EL_WORD
  jne 5f
  flow_value D,B
  movzx ecx,byte ptr [D+V_XMM]
  shl ecx,10
  or eax,ecx
  flow_value C,B
  movzx ecx,byte ptr [C+V_SIGN]
  add ecx,EL_WORD
  jmp 5f
1:
  movzx eax,byte ptr [C+V_XMM]
  mov ecx,EL_XMM
  test A,A
  jnz 5f
  mov A,B
  push T
  call Lflow_home
  pop T
  jz Lflow_fail
  mov A,C
  mov ecx,EL_HOME
5:
  shl A,10
  or A,T
  shl ecx,28
  or eax,ecx
  mov [F],eax
  add F,4
  inc H
  ret
3:
  mov C,[C+V_CONST]
  or T,EL_CONST<<28
  mov [F],edi
  mov [F+4],C
  add F,12
  inc H
  ret

// The numeric tier rejected this region.
Lflow_build:
  mov qword ptr [R+JIT_FLOW],1
  mov qword ptr [R+FL_PAGES],0
  xor D,D
Lflow_start:
  mov [R+FT_H],D             // 1 on the second try, without calls
  mov [R+FL_SP],SP
  lea T,[R+0x100]
  mov ecx,(FL_VALUES-0x100)/8
  mov C,[R+FT_H]
  xor eax,eax
  rep stosq
  mov [R+FL_TRIED],C
  mov [R+FL_SP],SP
  mov A,[SP+JIT_SAVED_K]
  mov [R+FL_ENTRY],A
  lea J,[R+JIT_CODE]
  pxor xmm0,xmm0
  movdqu [R+JIT_PLAN],xmm0
  lea A,[R+FL_HEAP]
  mov [R+FL_BUMP],A
  mov qword ptr [R+FL_ERA],1
  mov qword ptr [R+FL_BUDGET],FLOW_BUDGET
  lea H,[R+FL_FRAMES]
  mov [R+FL_FRAME],H
  lea A,[R+FL_SLOTS]
  mov [R+FL_MAP],A
  mov E,P
  mov F,[P+FNDESC_CODE]
  mov G,[P+FNDESC_CODE_END]
  call Lflow_scan
  test A,A
  jz Lflow_give_up
  mov A,[P+FNDESC_CONSTS]
  mov A,[A+CODE_HDR_HANDLERS]
  mov [R+FL_TRY],A
  mov K,[R+JIT_FIRST]
  mov [H+FR_FIRST],K
  mov A,[R+JIT_END]
  mov [H+FR_END],A
  mov qword ptr [H+FR_AREA],0
  // A deep stack or an exit continues in the interpreter.
  flow_emit
    lea T,[SP+JIT_DISP32]
    cmp T,BP
    jae 1f
1:
  flow_done
  mov byte ptr [J-1],JIT_STEP_SIZE
  mov [R+FT_G],J
  jit_pc K
  jit_runtime Lflow_deep,JIT_JUMP
  flow_emit
    add SP,JIT_DISP32
  flow_done
  mov A,[R+FT_G]
  mov [R+FL_AREA_AT],A
  jit_poll
  // Unused words of the frame would keep alive what they refer to: those of
  // the inlined frames and of slots that are never written. A short call can
  // find the same old words on the stack every time.
  mov byte ptr [J],0xe9      // jmp to the end, where the area is known
  add J,5
  mov [R+FL_CLEAR],J
  flow_emit
    xor edx,edx
  flow_done
  mov E,[P+FNDESC_FRAME]
  shr E,3
  mov F,K
  sub F,[H+FR_CODE]
  shl F,2
  add F,[H+FR_LIVE]
  mov F,[F]
2:
  dec E
  js 3f
  cmp E,FS_ACC
  jae 2b
  bt F,E
  jc 2b
  mov C,E
  neg C
  lea C,[C*8-8]
  flow_mem FX_STORE,RG_C,RG_K,C
  jmp 2b
3:
  flow_emit
    mov [K+FRAME_SP],SP
    mov [SP+8],K
    mov [SP],R
  flow_done
  call Lflow_name_pc
  // The accumulator is only live at the start of a loop.
  call Lflow_new
  mov [R+FL_SLOTS+FS_ACC*2],ax
  mov [R+FL_HOMES+FS_ACC*2],ax
  jmp Lflow_next

Lflow_fail:
  mov SP,[R+FL_SP]
  call Lflow_drop_records
  call Ljit_log
  mov D,1
  cmp qword ptr [R+FL_TRIED],0
  je Lflow_start
Lflow_give_up:
  mov SP,[R+FL_SP]
  call Lflow_drop_records
  jmp Ljit_fail

Lflow_finish:
  // Code can only end in a jump, but the last one can be dead.
  cmp qword ptr [R+FL_DEAD],0
  jne 1f
  mov C,[R+FL_FRAME]
  mov D,K
  sub D,[C+FR_CODE]
  shl D,2
  add D,[C+FR_LIVE]
  mov C,[D]
  cmp K,[P+FNDESC_CODE_END]
  jae Lflow_fail
  mov A,K
  call Lflow_target
  mov G,A
  call Lflow_arrive
  mov A,CC_ALWAYS
  mov C,G
  call Lflow_jump
1:
  // Leave the loop with all values in their homes.
  mov E,[R+FL_OUTER]
2:
  test E,E
  jz 3f
  lea C,[E+LB_FIX]
  call Lflow_link
  flow_emit
    mov R,[SP]
    add SP,JIT_DISP32
  flow_done
  mov dword ptr [J-4],0
  mov A,[R+FL_INFO]
  cmp A,FLOW_PLACES
  jae Lflow_fail
  lea C,[J-4]
  sub C,R
  mov [R+FL_PLACES+A*4],edx
  inc qword ptr [R+FL_INFO]
  flow_emit
    mov [K+FRAME_SP],SP
  flow_done
  mov B,[E+LB_PC]
  jit_continue B
  mov E,[E+LB_NEXT]
  jmp 2b
3:
  mov F,[R+FL_CLEAR]
  test F,F
  jz 5f
  mov A,J
  sub A,F
  mov [F-4],eax
  mov G,[R+FL_AREA]
  lea A,[J+G+64]
  cmp A,[R+JIT_LIMIT]
  ja Lflow_fail
  flow_emit
    pxor xmm0,xmm0
  flow_done
4:
  test G,G
  jle 4f
  flow_emit
    movdqu [SP+JIT_DISP32],xmm0
  flow_done
  mov [J-4],r10d
  sub G,16
  jmp 4b
4:
  mov byte ptr [J],0xe9
  add J,5
  mov A,F
  sub A,J
  mov [J-4],eax
5:
  // Data for the exits
  mov H,J
  mov A,[R+FL_AREA]
  add A,FLOW_AREA
  mov F,A
  mov [J+IN_AREA],A
  mov qword ptr [J+IN_VALID],0
  add J,IN_SIZE
  lea A,[H+IN_VALID]
  lea C,[R+JIT_CODE]
  sub A,C
  mov [R+JIT_PLAN],A
  mov E,[R+FL_EXITS]
4:
  test E,E
  jz 6f
  mov A,J
  add A,[E+EX_LENGTH]
  add A,64
  cmp A,[R+JIT_LIMIT]
  ja Lflow_fail
  lea C,[E+EX_FIX]
  call Lflow_link
  flow_call Lflow_exit
  mov B,[E+EX_DATA]
  mov D,[E+EX_LENGTH]
  mov A,H
  sub A,J
  mov [B+ED_INFO],eax
  mov T,J
  rep movsb
  mov J,T
  mov E,[E+EX_NEXT]
  jmp 4b
6:
  // Every offset from the end of the area gets its size.
  mov D,[R+FL_INFO]
  lea T,[R+FL_PLACES]
7:
  dec D
  js 8f
  mov eax,[T+D*4]
  add [R+A],r9d
  jmp 7b
8:
  mov A,[R+FL_AREA_AT]
  // The prologue checks this much below its own area.
  call Lflow_stack
  sub ecx,r9d
  // cmp and jae follow the displacement.
  mov [A-9],ecx
  neg F
  mov [A+JIT_STEP_SIZE+3],r9d
  jmp Ljit_publish

// Frames of this code are not replaceable, so a region with a tail call
// stays above TAIL_SPACE.
// Out: D = bytes that the stack can use before the code starts
// Clobbers: C, E, H, T, flags
Lflow_stack:
  mov ecx,CALL_BUDGET
  test dword ptr [P+FLAGS],RETURNS_CALL
  jz 9f
  mov E,[R+JIT_FIRST]
1:
  cmp E,[R+JIT_END]
  jae 9f
  movzx edx,word ptr [E]
  cmp C,OP_Call
  jne 2f
  lea T,[E+FLOW_CALL_SIZE]
  mov H,P
  call Linterp_only_return
  je 3f
2:
  movzx edx,word ptr [E]
  lea H,[rip+Lop_length]
  movzx edx,byte ptr [H+C]
  lea E,[E+C+2]
  jmp 1b
3:
  mov ecx,TAIL_SPACE
9:
  ret

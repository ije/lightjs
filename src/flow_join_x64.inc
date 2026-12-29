// Labels, joins and the scan of a function before its code.

// Emit a branch and add it to a list of patches.
// In: A = CC_*, C = address of the list
Lflow_branch:
  cmp A,CC_ALWAYS
  je 2f
  jb 1f
  cmp A,CC_EQ
  jne 3f
  mov word ptr [J],0x067a    // jp over the next branch
  add J,2
  mov A,CC_E
  jmp 1f
3:
  mov A,CC_P
  call 1f
  mov A,CC_NE
1:
  mov byte ptr [J],0x0f
  add A,0x80
  mov [J+1],al
  add J,2
  jmp 4f
2:
  mov byte ptr [J],0xe9
  inc J
4:
  push C
  mov B,16
  call Lflow_reserve
  pop D
  mov A,[D]
  mov [C],A
  mov [C+8],J
  mov [D],C
  add J,4
  mov C,D
  ret
// Branch to label C, which Lflow_arrive has seen.
Lflow_jump:
  push C
  add C,LB_FIX
  call Lflow_branch
  pop C
  cmp qword ptr [C+LB_CODE],0
  je 1f
  push J
  mov J,[C+LB_CODE]
  add C,LB_FIX
  call Lflow_link
  pop J
1:
  ret
// Link the patches of list C to J. Clobbers A, C, D.
Lflow_link:
  mov C,[C]
1:
  test C,C
  jz 2f
  mov D,[C+8]
  mov A,J
  sub A,D
  sub A,4
  mov [D],eax
  mov C,[C]
  jmp 1b
2:
  ret

// A = label and C = live slots at the bytecode address A of this frame
Lflow_target:
  mov D,[R+FL_FRAME]
  mov C,A
  sub C,[D+FR_CODE]
  shl C,2
  add C,[D+FR_LIVE]
  push [C]
  cmp A,[D+FR_FIRST]
  jb 1f
  cmp A,[D+FR_END]
  jae 1f
  mov C,A
  sub C,[D+FR_CODE]
  shl C,2
  add C,[D+FR_LABELS]
  mov A,[C]
  pop C
  test A,A
  jz Lflow_fail
  ret
1:
  // A branch out of a loop.
  lea D,[R+FL_OUTER-LB_NEXT]
2:
  mov C,[D+LB_NEXT]
  test C,C
  jz 3f
  mov D,C
  cmp A,[D+LB_PC]
  jne 2b
  mov A,D
  pop C
  ret
3:
  push D
  push A
  mov B,LB_SIZE
  call Lflow_reserve
  pop qword ptr [C+LB_PC]
  pop D
  mov [D+LB_NEXT],C
  mov qword ptr [C+LB_PREDS],2
  mov A,C
  pop C
  ret

// Snapshot layout: maps, homes, registers, count and values with their id.
#define SN_MAPS   0
#define SN_HOMES  (FLOW_DEPTH*FLOW_MAP)
#define SN_REGS   (2*FLOW_DEPTH*FLOW_MAP)
#define SN_COUNT  (SN_REGS+128)
#define SN_LIST   (SN_COUNT+8)
#define SN_ENTRY  (V_SIZE+8)

// The state at the end of a path to label A. C = live slots there.
// The caller emits the branch afterwards, so load its operands before.
Lflow_arrive:
  keep(E,F)
  keep(G,H)
  mov E,A
  mov H,C
  cmp qword ptr [E+LB_PREDS],1
  jne 1f
  cmp qword ptr [E+LB_HEADER],0
  je 2f
1:
  mov C,H
  cmp qword ptr [R+FL_DEPTH],0
  je 1f
  bts C,FS_THIS
  bts C,FS_CALLEE
1:
  cmp qword ptr [E+LB_CODE],0
  jne Lflow_repeat
  call Lflow_sync
2:
  mov F,[E+LB_STATE]
  test F,F
  jnz Lflow_merge
  // Copy the live slots and their values.
  mov B,SN_LIST
  call Lflow_reserve
  mov F,C
  mov [E+LB_STATE],F
  .irp offset,0,16,32,48,64,80,96,112
    movdqu xmm0,[R+FL_REGS+\offset]
    movdqu [F+SN_REGS+\offset],xmm0
  .endr
  mov G,[R+FL_DEPTH]
  mov A,[R+FL_FRAME]
  push [A+FR_AFTER]
  mov [A+FR_AFTER],H
3:
  mov A,G
  shl A,FR_SHIFT
  mov H,[R+A+FL_FRAMES+FR_AFTER]
  test G,G
  jz 4f
  bts H,FS_THIS
  bts H,FS_CALLEE
4:
  test H,H
  jz 5f
  bsf C,H
  lea A,[H-1]
  and H,A
  mov A,G
  shl A,6
  add C,A
  movzx eax,word ptr [R+FL_SLOTS+C*2]
  test A,A
  jz 4b
  mov [F+SN_MAPS+C*2],ax
  mov si,[R+FL_HOMES+C*2]
  mov [F+SN_HOMES+C*2],si
  call Lflow_record
  jmp 4b
5:
  dec G
  jns 3b
  mov A,[R+FL_FRAME]
  pop qword ptr [A+FR_AFTER]
  cmp qword ptr [E+LB_PREDS],1
  jne 9f
  cmp qword ptr [E+LB_HEADER],0
  jne 9f
  // The registers stay, and so do the homes of slots that are not live.
  mov D,FLOW_DEPTH*FLOW_MAP/8
  lea B,[R+FL_HOMES]
  lea T,[F+SN_HOMES]
  rep movsq
9:
  take(G,H)
  take(E,F)
  ret

// The end of an iteration for Lflow_arrive. E = label, C = live slots
Lflow_repeat:
  mov G,C
  // Another type leaves, and the next compilation expects it.
  mov qword ptr [R+FL_COLD],1
  mov qword ptr [R+FL_EXIT],0
  mov F,[R+FL_PIN]
  mov H,[E+LB_NUMBERS]
1:
  test H,H
  jz 3f
  bsf D,H
  lea A,[H-1]
  and H,A
  // An unknown effect in the loop leaves the slot in its home.
  mov A,D
  push D
  call Lflow_get
  pop D
  bt [E+LB_XMMS],D
  jc 2f
  flow_value C,A
  cmp byte ptr [C+V_TYPE],VT_NUMBER
  je 1b
  call Lflow_number
  mov [R+FL_PIN],F
  jmp 1b
2:
  call Lflow_number
  // Keep this one in its register.
  add A,16
  bts F,A
  mov [R+FL_PIN],F
  jmp 1b
3:
  mov qword ptr [R+FL_COLD],0
  mov qword ptr [R+FL_EXIT],0
  mov C,[E+LB_XMMS]
  not C
  and C,G
  call Lflow_sync
  call Lflow_repeat_moves
  take(G,H)
  take(E,F)
  ret

// Move the numbers in LB_XMMS of label E to the registers that they have at
// the start of the loop.
Lflow_repeat_moves:
  keep(E,F)
  keep(G,H)
  sub SP,16
  // A byte for each has the register that it is in, or 0 when it is done.
  mov H,[E+LB_XMMS]
  xor G,G
1:
  test H,H
  jz 2f
  bsf D,H
  lea A,[H-1]
  and H,A
  mov A,[R+FL_MAP]
  movzx eax,word ptr [A+D*2]
  flow_value C,A
  movzx eax,byte ptr [C+V_XMM]
  mov [SP+G],al
  inc G
  jmp 1b
2:
  mov byte ptr [SP+G],0
  xor E,E                    // one that is left
  xor H,H
3:
  cmp H,G
  jae 6f
  movzx df,byte ptr [SP+H]
  inc H
  test F,F
  jz 3b
  mov C,LOOP_XMM+1
  sub C,H
  cmp F,C
  je 5f
  mov E,H
  // Wait while another one is in the target.
  xor A,A
4:
  cmp [SP+A],dl
  je 3b
  inc A
  cmp A,G
  jb 4b
  flow_reg FX_MOVAPD,C,F
5:
  mov byte ptr [SP+H-1],0
  jmp 2b
6:
  test E,E
  jz 9f
  // Only cycles are left. Move one register out of the way.
  movzx df,byte ptr [SP+E-1]
  flow_reg FX_MOVAPD,14,F
  xor A,A
7:
  cmp [SP+A],wf
  jne 8f
  mov byte ptr [SP+A],14
8:
  inc A
  cmp A,G
  jb 7b
  jmp 2b
9:
  add SP,16
  take(G,H)
  take(E,F)
  ret

// Out: D = entry of value A in snapshot F, a new copy if it has none.
// Clobbers B, C, T, xmm0. Entries are the last thing in the arena until the
// snapshot is complete, but a merge can add more. They are linked by index.
Lflow_record:
  call Lflow_find
  jz 1f
  ret
1:
  push A
  mov B,SN_ENTRY+8
  call Lflow_reserve
  mov A,[SP]
  // C = entry behind a link
  mov D,[F+SN_COUNT]
  mov [C],D
  mov [F+SN_COUNT],C
  add C,8
  mov [C],A
  flow_value B,A
  .irp offset,0,16,32
    movdqu xmm0,[B+\offset]
    movdqu [C+8+\offset],xmm0
  .endr
  mov D,C
  pop A
  ret
// Out: D = entry of value A in snapshot F. ZF = 1 if there is none.
Lflow_find:
  mov C,[F+SN_COUNT]
1:
  test C,C
  jz 2f
  lea D,[C+8]
  cmp eax,[D]
  je 3f
  mov C,[C]
  jmp 1b
3:
  test SP,SP
2:
  ret

// E = label with snapshot F. Keep only facts that hold on this path too.
Lflow_merge:
  mov G,[R+FL_DEPTH]
  shl G,6
  add G,63
1:
  movzx eax,word ptr [F+SN_MAPS+G*2]
  test A,A
  jz 5f
  movzx dh,word ptr [R+FL_SLOTS+G*2]
  test H,H
  jnz 2f
  mov [F+SN_MAPS+G*2],xh
  mov [F+SN_HOMES+G*2],xh
  jmp 5f
2:
  cmp A,H
  je 4f
  call Lflow_find
  jz Lflow_fail
  cmp dword ptr [D+4],0      // already different
  jne 3f
  push D
  call Lflow_new
  mov [F+SN_MAPS+G*2],ax
  mov [F+SN_HOMES+G*2],ax
  call Lflow_record
  mov dword ptr [D+4],1
  pop B
  .irp offset,0,16,32
    movdqu xmm0,[B+8+\offset]
    movdqu [D+8+\offset],xmm0
  .endr
  jmp 3f
4:
  call Lflow_find
  jz Lflow_fail
3:
  // D = entry, H = value on this path
  add D,8
  flow_value C,H
  mov al,[C+V_TYPE]
  cmp al,[D+V_TYPE]
  je 6f
  mov byte ptr [D+V_TYPE],VT_ANY
6:
  mov al,[C+V_FLAGS]
  and [D+V_FLAGS],al
  mov A,[C+V_KIND]
  cmp A,[D+V_KIND]
  je 6f
  and byte ptr [D+V_FLAGS],~VF_KIND
6:
  mov A,[C+V_PROTO]
  cmp A,[D+V_PROTO]
  je 6f
  and byte ptr [D+V_FLAGS],~VF_PROTO
6:
  mov A,[C+V_CONST]
  cmp A,[D+V_CONST]
  je 5f
  and byte ptr [D+V_FLAGS],~VF_CONST
5:
  dec G
  jns 1b
  take(G,H)
  take(E,F)
  ret

// Start the code of label A. The instruction before it can fall through.
Lflow_bind:
  keep(E,F)
  keep(G,H)
  mov E,A
  cmp qword ptr [R+FL_DEAD],0
  jne 1f
  mov C,K
  mov D,[R+FL_FRAME]
  sub C,[D+FR_CODE]
  shl C,2
  add C,[D+FR_LIVE]
  mov C,[C]
  call Lflow_arrive
  cmp qword ptr [E+LB_GRANT],0
  je 1f
  jit_template_begin
    add qword ptr [SP+FLOW_TRIPS],FLOW_GRANT
  jit_template_end
1:
  mov F,[E+LB_STATE]
  test F,F
  jz 9f
  mov [E+LB_CODE],J
  lea C,[E+LB_FIX]
  call Lflow_link
  call Lflow_clear
  // Another arm can have checked records since the branch.
  inc qword ptr [R+FL_ERA]
  // Restore the slots of all frames.
  mov C,[R+FL_DEPTH]
  inc C
  shl C,7
  xor D,D
2:
  movdqu xmm0,[F+SN_MAPS+D]
  movdqu [R+FL_SLOTS+D],xmm0
  movdqu xmm0,[F+SN_HOMES+D]
  movdqu [R+FL_HOMES+D],xmm0
  add D,16
  cmp D,C
  jb 2b
  mov G,[F+SN_COUNT]
3:
  test G,G
  jz 5f
  mov A,[G+8]
  mov eax,eax
  flow_value C,A
  .irp offset,0,16,32
    movdqu xmm0,[G+16+\offset]
    movdqu [C+\offset],xmm0
  .endr
  cmp qword ptr [E+LB_PREDS],1
  jne 4f
  cmp qword ptr [E+LB_HEADER],0
  jne 4f
  movzx ecx,byte ptr [C+V_REG]
  test D,D
  jz 31f
  mov [R+FL_REGS+D*4-4],eax
31:
  movzx ecx,byte ptr [C+V_XMM]
  test D,D
  jz 32f
  mov [R+FL_XMMS+D*4],eax
32:
  mov G,[G]
  jmp 3b
4:
  mov word ptr [C+V_REG],0
  mov byte ptr [C+V_XMM],0
  and byte ptr [C+V_FLAGS],~VF_NAN
  jmp 32b
5:
  mov qword ptr [R+FL_DEAD],0
  mov qword ptr [R+FL_EXIT],0
  cmp qword ptr [E+LB_HEADER],0
  je 9f
  // The loop can change slots and objects.
  call Lflow_forget
  call Lflow_nospec
  or [E+LB_MIXED],D
  call Lflow_entry_numbers
  mov H,[E+LB_WRITES]
6:
  test H,H
  jz 8f
  bsf G,H
  lea A,[H-1]
  and H,A
  mov F,[R+FL_MAP]
  lea F,[F+G*2]
  movzx eax,word ptr [F]
  test A,A
  jz 6b
  flow_value C,A
  push [C+V_TYPE]
  call Lflow_new
  mov [F],ax
  mov [F+FLOW_TO_HOMES],ax
  pop D
  // A number is probably one after each iteration.
  cmp cl,VT_NUMBER
  jne 6b
  cmp G,FS_ACC
  jae 6b
  cmp qword ptr [E+LB_MIXED],0
  jne 6b
  mov byte ptr [C+V_TYPE],VT_NUMBER
  bts [E+LB_NUMBERS],G
  call Lflow_loop_register
  jmp 6b
8:
  // The next iterations start here.
  mov [E+LB_CODE],J
9:
  take(G,H)
  take(E,F)
  ret

// Give value A, C = its record, of slot G a register in loop E. A path that
// joins another one or calls would only have to store it again.
Lflow_loop_register:
  cmp qword ptr [E+LB_JOINS],0
  jne 9f
  mov D,[E+LB_COUNT]
  cmp D,LOOP_XMMS
  jae 9f
  keep(E,F)
  keep(G,H)
  mov F,C
  mov H,LOOP_XMM
  sub H,D
  inc qword ptr [E+LB_COUNT]
  bts [E+LB_XMMS],G
  mov [R+FL_XMMS+H*4],eax
  mov [F+V_XMM],xh
  or byte ptr [F+V_FLAGS],VF_NAN
  mov E,[R+FL_MAP]
  mov word ptr [E+G*2+FLOW_TO_HOMES],0
  mov C,[R+FL_DEPTH]
  shl C,6
  add C,G
  call Lflow_place
  mov D,FX_LOADSD
  mov A,H
  call Lflow_mem
  take(G,H)
  take(E,F)
9:
  ret

// The region can start with a loop. The frame that ran into the compilation
// has examples of its slots. Check those that are numbers. E = label
Lflow_entry_numbers:
  keep(E,F)
  keep(G,H)
  mov A,[P+FNDESC_CODE]
  cmp A,[R+JIT_FIRST]
  je 9f
  cmp K,[R+JIT_FIRST]
  jne 9f
  cmp qword ptr [E+LB_MIXED],0
  jne 9f
  // An unknown effect also names slots behind the frame.
  mov C,[P+FNDESC_FRAME]
  shr C,3
  xor H,H
  bts H,C
  dec H
  and H,[E+LB_WRITES]
  mov A,[R+FL_FRAME]
  mov C,K
  sub C,[A+FR_CODE]
  shl C,2
  add C,[A+FR_LIVE]
  and H,[C]
  mov qword ptr [R+FL_COLD],1
1:
  test H,H
  jz 2f
  bsf G,H
  lea A,[H-1]
  and H,A
  mov C,G
  not C
  mov D,[R+FL_ENTRY]
  mov T,Tag
  cmp [D+C*8],T
  jae 1b
  mov A,G
  call Lflow_get
  call Lflow_number
  mov qword ptr [R+FL_PIN],0
  jmp 1b
2:
  call Lflow_clear
  mov qword ptr [R+FL_COLD],0
9:
  take(G,H)
  take(E,F)
  ret

// Uses and definitions of the instruction at K.
// In: A = opcode
// Out: C = uses, D = definitions, 0 in both for an unknown effect
// Clobbers: A, B, T, flags
Lflow_effects:
  push A
  call Lflow_operands
  pop A
  cmp C,-1
  jne Lflow_super_effects
  ret
// The debugger reads all variables.
Lflow_debug_operands:
  keep(E,F)
  keep(G,H)
  push 0
  mov esi,[K+2]
  mov A,S
  mov C,SP
  system(js_debug_live)
  pop C
  take(G,H)
  take(E,F)
  xor D,D
  ret
Lflow_operands:
  cmp A,OP_Debug
  je Lflow_debug_operands
  cmp A,OP_RestArgs
  je Lflow_rest_operands
  cmp A,OP_RequireObject
  je 1f
  lea B,[A-OP_IterOpen]
  cmp B,OP_BindRest-OP_IterOpen
  jbe Lflow_record_operands
1:
  lea B,[rip+Lflow_formats]
  movzx esi,byte ptr [B+A]
  mov T,A
  lea D,[rip+Lflow_classes]
  movzx ecx,byte ptr [D+A]
  cmp D,FC_UNKNOWN
  jae 8f
  test D,D
  jz 8f
  xor C,C
  xor D,D
  cmp A,OP_Jmp
  je 7f
  cmp A,OP_JmpLoop
  je 7f
  mov A,B
  shr A,4
  jz 2f
  cmp A,2
  je 1f
  bts C,FS_ACC
1:
  bts D,FS_ACC
  // Star, jumps and stores keep the accumulator.
  cmp T,OP_Star
  je 3f
  cmp T,OP_StaArg
  je 3f
  cmp T,OP_StaGlobal
  je 9f
  cmp T,OP_StaContext
  je 9f
  cmp T,OP_InitField
  je 9f
  cmp T,OP_SetNamed
  je 9f
  cmp T,OP_TDZ
  je 9f
  cmp T,OP_Jmp
  jb 2f
  cmp T,OP_JmpLoop
  jbe 9f
2:
  and B,15
  jz 7f
  cmp B,3
  je 4f
  cmp B,4
  je 5f
  cmp B,5
  je 7f
  flow_slot 2
  bts C,A
  cmp B,1
  je 7f
  cmp B,2
  jne 8f
  flow_slot 4
  cmp T,OP_Mov
  je 6f
  bts C,A
  jmp 7f
3:
  xor D,D
  flow_slot 2
6:
  bts D,A
7:
  ret
9:
  // The accumulator is unchanged.
  btr D,FS_ACC
  cmp T,OP_SetNamed
  je 2b
  cmp T,OP_InitField
  je 2b
  ret
4:
  // this, callee and arguments
  flow_slot 2
  sub A,2
  bts C,A
  inc A
  bts C,A
  inc A
  movzx esi,word ptr [K+4]
41:
  dec B
  js 7b
  inc A
  bts C,A
  jmp 41b
5:
  flow_slot 2
  movzx esi,word ptr [K+4]
  dec A
51:
  dec B
  js 7b
  inc A
  cmp T,OP_Undefs
  je 52f
  bts C,A
  jmp 51b
52:
  bts D,A
  jmp 51b
8:
  mov C,-1
  xor D,D
  ret

// Add the slots that the handlers of instruction K need to A.
// In: E = descriptor, F = code, H = FR_* record
// Clobbers: B, C, D, T
Lflow_handled:
  mov T,[E+FNDESC_CONSTS]
  mov T,[T+CODE_HDR_HANDLERS]
  test T,T
  jz 9f
  mov C,K
  sub C,F
1:
  mov ecx,[T+RANGE_START]
  cmp ecx,-1
  je 9f
  cmp edx,ecx
  jb 2f
  cmp edx,[T+RANGE_END]
  ja 2f
  mov ecx,[T+RANGE_HANDLER]
  shl D,2
  add D,[H+FR_LIVE]
  mov D,[D]
  btr D,FS_ACC
  or A,D
2:
  add T,RANGE_SIZE
  jmp 1b
9:
  ret

// In: K = OP_JmpLoop
// Out: CF = 1 if the loop has code of the numeric tier
// Clobbers: D, flags
Lflow_is_numeric:
  cmp qword ptr [K+10],1
  cmc
  jnc 1f
  mov ecx,[K+18]
  dec ecx
  cmp ecx,LOOP_RETRIES
1:
  ret

// Find the labels and the live slots of a function. A block that another
// function inlines may have no unknown effects.
// In: E = descriptor, F = start, G = end, H = FR_* record
// Out: A = 1, or 0 if this code cannot be compiled here
// Clobbers: B, C, D, T, xmm0, flags
// Preserves: E, F, G, H, P, K, J, R
#define SC_LIST   0     // instruction addresses
#define SC_COUNT  8
#define SC_OPEN   16    // the previous instruction can fall through
#define SC_NEXT   24
#define SC_TRIPS  32    // a loop must count its iterations
#define SC_MORE   40    // a path continues behind a return
#define SC_SIZE   48
Lflow_scan:
  entry
  keep(P,K)
  sub SP,SC_SIZE
  mov K,F
  mov B,G
  sub B,F
  cmp B,FLOW_BYTES
  ja Lflow_scan_no
  // An inlined function has no exception record of its own.
  lea T,[R+FL_FRAMES]
  cmp H,T
  je 1f
  mov T,[E+FNDESC_CONSTS]
  cmp qword ptr [T+CODE_HDR_HANDLERS],0
  jne Lflow_scan_no
1:
  mov A,[E+FNDESC_FRAME]
  cmp A,FS_ACC*8
  ja Lflow_scan_no
  mov [H+FR_DESC],E
  mov [H+FR_CODE],F
  mov [H+FR_FIRST],F
  mov [H+FR_END],G
  mov qword ptr [H+FR_RETURNS],0
  push B
  lea B,[B*4+8]
  call Lflow_reserve
  mov [H+FR_LIVE],C
  mov B,[SP]
  lea B,[B*4+8]
  call Lflow_reserve
  mov [H+FR_LABELS],C
  pop B
  lea B,[B*2]
  call Lflow_reserve
  mov [SP+SC_LIST],C
  mov qword ptr [SP+SC_COUNT],0
  mov qword ptr [SP+SC_OPEN],1
  mov qword ptr [SP+SC_TRIPS],0
  mov qword ptr [SP+SC_MORE],0
Lflow_scan_op:
  mov A,[SP+SC_COUNT]
  mov C,[SP+SC_LIST]
  mov ecx,r13d
  sub ecx,r9d
  mov [C+A*4],ecx
  inc qword ptr [SP+SC_COUNT]
  // Falling into a label counts as a path.
  shl D,2
  add D,[H+FR_LABELS]
  mov C,[D]
  test C,C
  jz 1f
  mov A,[SP+SC_OPEN]
  add [C+LB_PREDS],A
  mov qword ptr [SP+SC_OPEN],1
1:
  cmp qword ptr [H+FR_RETURNS],0
  je 1f
  mov A,[SP+SC_OPEN]
  or [SP+SC_MORE],A
1:
  movzx eax,word ptr [K]
  cmp A,OP_COUNT
  jae Lflow_scan_no
  lea C,[rip+Lflow_classes]
  movzx edx,byte ptr [C+A]
  lea T,[R+FL_FRAMES]
  cmp H,T
  jne 3f
  // The first frame can compile a loop in the middle of its function.
  cmp K,[R+JIT_FIRST]
  jb 2f
  jne 1f
  // The region starts here, also if no path of the scan leads to it, such as
  // to a loop in a handler. Labels with one path skip the join.
  mov qword ptr [SP+SC_OPEN],1
1:
  cmp K,[R+JIT_END]
  jae 2f
  // Nothing falls into a handler, and the runtime continues there.
  or C,[SP+SC_OPEN]
  jz Lflow_scan_no
  cmp A,OP_JmpLoop
  jne 2f
  // A numeric loop is faster in its own code.
  call Lflow_is_numeric
  jc Lflow_scan_no
  jmp 2f
3:
  cmp C,FC_LOOP
  jne 1f
  // A long function gains little, and its calls would use up the budget.
  mov D,G
  sub D,F
  cmp D,FLOW_LOOPED
  ja Lflow_scan_no
  // This only pays for an inlined function if the loop is short.
  call Lflow_is_numeric
  jnc 2f
  mov T,E
  call Lflow_failed
  test A,A
  jnz Lflow_scan_no
  mov qword ptr [SP+SC_TRIPS],1
  movzx eax,word ptr [K]
  jmp 2f
1:
  cmp C,FC_PLAIN
  jne Lflow_scan_no
  // An unusual index needs the pairs of a real call.
  cmp A,OP_ArgAt
  jne 4f
  mov T,E
  call Lflow_failed
  test A,A
  jnz Lflow_scan_no
  movzx eax,word ptr [K]
4:
  // Only Lflow_op_forward inlines a function that reads its arguments object.
  cmp A,OP_Ldar
  jne 2f
  cmp word ptr [K+2],FRAME_ARGS/8
  jne 2f
  test qword ptr [E+FLAGS],NEED_ARGS
  jz Lflow_scan_no
2:
  lea C,[rip+Lop_length]
  movzx edx,byte ptr [C+A]
  lea C,[K+C+2]
  mov [SP+SC_NEXT],C
  cmp A,OP_Return
  jne 3f
  mov A,[SP+SC_OPEN]
  add [H+FR_RETURNS],A
  mov qword ptr [SP+SC_OPEN],0
  jmp 9f
3:
  // Branch target in B, if any
  movsxd B,dword ptr [K+2]
  lea B,[K+B*2+6]
  cmp A,OP_Jmp
  je 4f
  cmp A,OP_JmpLoop
  je 4f
  cmp A,OP_JmpIfTrue
  je 5f
  cmp A,OP_JmpIfFalse
  je 5f
  cmp A,OP_JmpIfPresent
  je 5f
  cmp A,OP_JmpIfNullish
  je 5f
  cmp A,OP_JmpArrays
  je 5f
  cmp A,OP_JmpFused
  je 5f
  cmp A,OP_IterNext
  jne 31f
  mov T,E
  call Lflow_step_ways
  mov [SP+SC_NEXT],C
  test B,B
  jz 9f
  jmp 5f
31:
  movsxd B,dword ptr [K+4]
  lea B,[K+B*2+8]
  cmp A,OP_ForIn
  je 5f
  cmp A,OP_JmpIfNotSmi
  je 5f
  jmp 9f
4:
  mov A,[SP+SC_OPEN]
  mov qword ptr [SP+SC_OPEN],0
  jmp 6f
5:
  mov A,[SP+SC_OPEN]
6:
  cmp B,F
  jb 9f
  cmp B,G
  jae 9f
  push A
  push B
  sub B,F
  shl B,2
  add B,[H+FR_LABELS]
  mov C,[B]
  test C,C
  jnz 7f
  push B
  mov B,LB_SIZE
  call Lflow_reserve
  pop B
  mov [B],C
7:
  pop B
  pop A
  add [C+LB_PREDS],A
  cmp B,K
  ja 9f
  mov qword ptr [C+LB_HEADER],1
  mov B,C
  mov T,E
  call Lflow_failed
  or [B+LB_MIXED],D
  // Only a jump that is always taken can prepare registers.
  cmp word ptr [K],OP_Jmp
  je 9f
  cmp word ptr [K],OP_JmpLoop
  je 9f
  mov qword ptr [B+LB_MIXED],1
9:
  mov K,[SP+SC_NEXT]
  cmp K,G
  jb Lflow_scan_op
  jne Lflow_scan_no
// Walk backward until the live slots of loops are stable.
Lflow_scan_live:
  xor T,T                    // changed
  mov B,[SP+SC_COUNT]
Lflow_scan_back:
  dec B
  js Lflow_scan_done
  push T
  push B
  mov C,[SP+16+SC_LIST]
  mov eax,[C+B*4]
  lea K,[F+A]
  movzx eax,word ptr [K]
  lea C,[rip+Lop_length]
  movzx edx,byte ptr [C+A]
  lea C,[K+C+2]
  xor B,B
  cmp A,OP_IterNext
  jne 1f
  mov T,E
  call Lflow_step_ways
1:
  mov T,B                    // target of an IterNext
  // D = live after it
  xor D,D
  cmp A,OP_Return
  je 3f
  cmp A,OP_Jmp
  je 2f
  cmp A,OP_JmpLoop
  je 2f
  sub C,F
  shl C,2
  add C,[H+FR_LIVE]
  mov D,[C]
2:
  movsxd B,dword ptr [K+2]
  lea B,[K+B*2+6]
  cmp A,OP_Jmp
  jb 23f
  cmp A,OP_JmpLoop
  jbe 21f
  cmp A,OP_JmpIfPresent
  je 21f
  cmp A,OP_JmpIfNullish
  je 21f
  cmp A,OP_JmpArrays
  je 21f
  cmp A,OP_JmpFused
  je 21f
23:
  mov B,T
  cmp A,OP_IterNext
  je 24f
  movsxd B,dword ptr [K+4]
  lea B,[K+B*2+8]
  cmp A,OP_ForIn
  je 21f
  cmp A,OP_JmpIfNotSmi
  jne 3f
  jmp 21f
24:
  test B,B
  jz 3f
21:
  cmp B,F
  jb 22f
  cmp B,G
  jae 22f
  sub B,F
  shl B,2
  add B,[H+FR_LIVE]
  or D,[B]
  jmp 3f
22:
  mov D,-1
3:
  push D
  call Lflow_effects
  pop A
  not D
  and A,D
  or A,C
  call Lflow_handled
  mov C,K
  sub C,F
  shl C,2
  add C,[H+FR_LIVE]
  pop B
  pop T
  cmp A,[C]
  je Lflow_scan_back
  mov [C],A
  mov T,1
  jmp Lflow_scan_back
Lflow_scan_done:
  test T,T
  jnz Lflow_scan_live
  // Collect the slots that each loop assigns.
  mov B,[SP+SC_COUNT]
1:
  dec B
  js 5f
  mov C,[SP+SC_LIST]
  mov eax,[C+B*4]
  lea K,[F+A]
  movsxd C,dword ptr [K+2]
  lea C,[K+C*2+6]
  cmp word ptr [K],OP_JmpLoop
  je 2f
  cmp word ptr [K],OP_Jmp
  jb 1b
  cmp word ptr [K],OP_JmpIfFalse
  ja 1b
  cmp C,K
  ja 1b
2:
  cmp C,F
  jb 1b
  push B
  push C
  push K
  mov K,C
  xor A,A
  push A
3:
  movzx eax,word ptr [K]
  call Lflow_effects
  cmp C,-1
  jne 4f
  mov D,-1
4:
  or [SP],D
  movzx eax,word ptr [K]
  lea C,[rip+Lop_length]
  movzx edx,byte ptr [C+A]
  lea K,[K+C+2]
  cmp K,[SP+8]
  ja 6f
  mov C,K
  call Lflow_scan_label
  jz 3b
  cmp qword ptr [C+LB_PREDS],1
  jbe 3b
  mov C,[SP+16]
  call Lflow_scan_label
  mov qword ptr [C+LB_JOINS],1
  jmp 3b
6:
  pop A
  pop K
  pop C
  sub C,F
  shl C,2
  add C,[H+FR_LABELS]
  mov C,[C]
  or [C+LB_WRITES],A
  pop B
  jmp 1b
5:
  cmp qword ptr [SP+SC_MORE],0
  je 6f
  // The code behind the only return needs its frame, so do not end there.
  cmp qword ptr [H+FR_RETURNS],1
  jne 6f
  inc qword ptr [H+FR_RETURNS]
6:
  cmp qword ptr [SP+SC_TRIPS],0
  je 8f
  // The first loop is an outer one.
  mov T,[H+FR_LABELS]
7:
  mov C,[T]
  add T,8
  test C,C
  jz 7b
  cmp qword ptr [C+LB_HEADER],0
  je 7b
  mov qword ptr [C+LB_GRANT],1
8:
  mov eax,1
  jmp 9f
Lflow_scan_no:
  xor eax,eax
9:
  add SP,SC_SIZE
  take(P,K)
  leave
// Out: C = label at address C of the function of record H with the code F,
//      ZF = 1 if there is none
Lflow_scan_label:
  sub C,F
  shl C,2
  add C,[H+FR_LABELS]
  mov C,[C]
  test C,C
  ret

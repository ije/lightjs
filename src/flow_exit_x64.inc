// Runtime of the object tier. Code in this tier keeps values in registers
// over these calls, so each routine preserves all but A, C, D, T, xmm0,
// xmm14, xmm15 and flags.
.macro flow_save
  push B
  push E
  push F
  push G
  push H
  push R
  push J
  sub SP,104
  .irp n,1,2,3,4,5,6,7,8,9,10,11,12,13
    movsd [SP+\n*8-8],xmm\n
  .endr
.endm
// Preserves flags
.macro flow_restore
  .irp n,1,2,3,4,5,6,7,8,9,10,11,12,13
    movsd xmm\n,[SP+\n*8-8]
  .endr
  lea SP,[SP+104]
  pop J
  pop R
  pop H
  pop G
  pop F
  pop E
  pop B
.endm

// Leave the code. The data of the exit follows the call.
Lflow_exit:
  sub SP,256
  mov [SP],rax
  mov [SP+8],rcx
  mov [SP+16],rdx
  mov [SP+24],rbx
  mov [SP+48],rsi
  mov [SP+56],rdi
  mov [SP+64],r8
  mov [SP+72],r9
  mov [SP+80],r10
  mov [SP+88],r11
  mov [SP+112],r14
  .irp n,1,2,3,4,5,6,7,8,9,10,11,12,13
    movsd [SP+128+\n*8],xmm\n
  .endr
  mov J,[SP+256]
  lea E,[SP+264]
  movsxd C,dword ptr [J+ED_INFO]
  add C,J
  mov F,[C+IN_AREA]
  add F,E
  mov [K+FRAME_SP],F
  push [C+IN_VALID]
  push [K+FRAME_CONSTS]
  // Read all values before the first write.
  lea G,[SP+16]
  mov R,Tag
  movzx dh,word ptr [J+ED_COUNT]
  movzx eax,byte ptr [J+ED_DEPTH]
  shl A,4
  lea B,[J+A+ED_FRAMES]
  mov T,SP
1:
  dec H
  js 5f
  mov ecx,[B]
  add B,4
  mov eax,ecx
  mov edx,ecx
  and ecx,1023
  push D
  shr eax,10
  and eax,1023
  shr edx,28
  lea D,[rip+Lflow_tag_values]
  sub C,EL_CONST
  jb 2f
  je 3f
  dec C
  je 4f
  cmp C,EL_WORD-EL_HOME
  jae 41f
  mov D,[D+C*8-8]
  or D,[G+A*8]
  push D
  jmp 1b
2:
  // EL_REG is -2 now and EL_XMM -1.
  inc C
  js 21f
  movsd xmm0,[G+128+A*8]
  movq A,xmm0
  ucomisd xmm0,xmm0
  jnp 22f
  mov A,NaNValue
22:
  push A
  jmp 1b
21:
  push [G+A*8]
  jmp 1b
3:
  push [B]
  add B,8
  jmp 1b
4:
  call Lflow_address
  push [A]
  jmp 1b
41:
  // A BigInt in registers. C = EL_WORD, or one more for a sign, without EL_HOME
  .irp reg,B,E,F,G,T
    push \reg
  .endr
  sub C,EL_WORD-EL_HOME
  mov E,C
  mov A,[G+A*8]
  movzx esi,byte ptr [B-2]   // bits 16-23 of the location, a register below 16
  shr esi,4
  mov C,[G+128+B*8]
  jnz 42f
  mov C,A
  sar C,63
  neg E
  and C,E
  jmp 43f
42:
  neg E
43:
  mov D,C
  sar D,63
  and E,D
  call Lbigint_cell
  .irp reg,T,G,F,E,B
    pop \reg
  .endr
  push A
  jmp 1b
5:
  cmp SP,T
  je 7f
  pop H
  pop A
  mov C,A
  and C,63
  cmp C,FS_ACC
  je 6f
  call Lflow_address
  mov [A],H
  jmp 5b
6:
  mov R,H
  jmp 5b
7:
  // Turn the homes of inlined functions into frames.
  movzx dh,byte ptr [J+ED_DEPTH]
  lea B,[J+ED_FRAMES]
  test H,H
  jz 9f
8:
  movsxd T,dword ptr [B+EF_HOME]
  add T,F
  mov edx,[B+EF_DESC]
  add C,S
  mov A,[C+FNDESC_CONSTS]
  mov [T+FRAME_CONSTS],A
  // The size that Linterp_run gives this frame
  movzx eax,word ptr [B+EF_ARGC]
  lea A,[A*8+15]
  and A,-16
  cmp A,[C+FNDESC_FRAME]
  cmovb A,[C+FNDESC_FRAME]
  neg A
  add A,T
  mov [T+FRAME_SP],A
  mov A,[T+FRAME_CALLEE]
  sub A,[S+JIT_AT_FUNCTION]
  mov A,[S+A+32]
  mov [T+FRAME_CONTEXT],A
  mov A,Tag
  mov [T+FRAME_ARGS],A
  mov [T+FRAME_BCP],A
  mov [T+FRAME_CALLER],K
  mov [T+FRAME_RETURN],K
  movzx eax,word ptr [B+EF_ARGC]
  mov [T+FRAME_ARGC],A
  flow_saves_args C
  jne 82f
  shl A,4
  lea A,[T+A+FLOW_LINK]
  mov [T+FRAME_ARGS],A
  mov [T+FRAME_RETURN],A
82:
  // The same words as protect and Ljit_local_frame
  lea A,[K+80]
  mov [T+80],A
  lea A,[rip+Linterp_caught]
  mov [T+88],A
  mov [T+96],K
  mov qword ptr [T+104],0
  mov [T+112],P
  mov ecx,[B+EF_CALL]
  add D,S
  // An accessor returns behind its read or store.
  lea A,[D+FLOW_CALL_SIZE]
  lea C,[D+IC_GET+2]
  cmp word ptr [D],OP_GetNamed
  cmove A,C
  lea C,[D+IC_SET+2]
  cmp word ptr [D],OP_SetNamed
  cmove A,C
  mov [T+120],A
  mov [T+128],K
  add D,2
  mov [T+136],D
  mov [T+144],K
  mov [T+152],A
  mov qword ptr [T+160],0
  lea A,[rip+Lflow_each_returned]
  cmp word ptr [B+EF_KIND],FRAME_NEW
  ja 81f
  lea A,[rip+Lflow_returned]
  jb 81f
  lea A,[rip+Lflow_constructed]
  mov edx,[B+EF_DESC]
  test qword ptr [S+C+FLAGS],DERIVED
  jz 81f
  lea A,[rip+Lflow_derived]
81:
  mov [T+168],A
  mov A,[T+FRAME_THIS]
  mov [T+176],A
  mov qword ptr [T+184],0
  mov K,T
  add B,EF_SIZE
  dec H
  jnz 8b
  mov [S+INTERP_TOP],K
  lea A,[K+80]
  mov [S+HANDLER],A
9:
  pop F
  mov F,[F+CODE_HDR_DESC]
  pop A
  movzx edx,byte ptr [J+ED_COLD]
  mov dj,[J+ED_PC]
  add J,S
  cmp C,2
  je 1f
  call Lflow_count
  mov SP,[K+FRAME_SP]
  jmp Ljit_continue
1:
  // The debugger can stop.
  mov SP,[K+FRAME_SP]
  jmp Linterp_dispatch
.if 12+2 != FLOW_CALL_SIZE || IC_NEW != 12
  .error "size of a call"
.endif
.p2align 3
Lflow_tag_values:
  .quad ObjTag,ArrTag,FnTag

// The stack is too deep for the code. J = start of the region
Lflow_deep:
  mov E,[K+FRAME_CONSTS]
  // Without code for the function this can be the code of a loop.
  mov A,[E+CODE_HDR_DESC]
  cmp qword ptr [A+FNDESC_JIT],0
  je Linterp_dispatch
  mov A,[E+CODE_HDR_BASE_JIT]
  test A,A
  jz Linterp_dispatch
  cmp J,[E+CODE_HDR_CODE]
  jne Linterp_dispatch
  jmp A

// In: A = slot index over all frames, E = SP of the code, F = end of its
// area, J = exit data, K = first frame
// Out: A = address of its home
// Clobbers: C, flags
Lflow_address:
  mov C,A
  and C,63
  cmp C,FS_ACC
  je 3f
  shr A,6
  jz 1f
  shl A,4
  movsxd A,dword ptr [J+A+ED_FRAMES-EF_SIZE+EF_HOME]
  add A,F
  jmp 2f
1:
  mov A,K
2:
  cmp C,FS_CONTEXT
  jae 4f
  neg C
  lea A,[A+C*8-8]
  ret
4:
  lea A,[A+C*8-FS_CONTEXT*8]
  ret
3:
  mov A,E
  ret

// The same for the constructor of a derived class, which returns its this
// itself. A raw new.target is a this without an object.
Lflow_derived:
  mov T,ArrTag
  cmp A,T
  jae Lflow_returned
  call Lcallable
  je Lflow_returned
  mov SP,[K+FRAME_SP]
  mov [S+INTERP_PC],J
  sub A,S
  cmp A,SCRIPT_SIZE
  jb Lthrow_this_missing
  jmp Lthrow_derived_result
// An inlined function returned after an exit. K, J and P are those of the
// caller and SP points at its new object.
Lflow_constructed:
  mov T,ArrTag
  cmp A,T
  jae Lflow_returned
  call Lcallable
  cmovne A,[SP]
Lflow_returned:
  mov R,A
  mov SP,[K+FRAME_SP]
  jmp Ljit_continue

// Allocate the map of failed guesses of a function. It lives as long as the
// descriptor. The collector does not scan the compiled functions of the script.
// In: G = descriptor, D = size, a multiple of 8
// Out: A = zeroed memory, or 0
// Clobbers: B, C, D, T, flags
Lflow_feedback:
  cmp G,[S+POOL_START]
  jb 1f
  mov A,[S+HEAP]
  lea A,[A+D+64]
  sub A,S
  cmp A,SCRIPT_SIZE
  ja 2f
  mov B,D
  jmp Lzero_cell
1:
  mov T,[S+SHAPE_NEXT]
  lea B,[T+D]
  mov A,B
  sub A,[S+SHAPE_BASE]
  cmp A,0x1000000-16
  ja 2f
  mov [S+SHAPE_NEXT],B
  mov B,T
  mov C,D
  xor eax,eax
  rep stosb
  mov A,B
  ret
2:
  xor A,A
  ret

// Count an exit. Too many of them remove the code. The next compilation
// avoids the guesses that failed.
// In: A = address of JIT_BLOCK_VALID, C = 1 for a path without a cache,
//     F = descriptor of the code, K = frame and J = PC of the exit
// Clobbers: A-H, T, flags
Lflow_count:
  lea E,[A-JIT_BLOCK_VALID]
  push C
  mov G,[K+FRAME_CONSTS]
  mov G,[G+CODE_HDR_DESC]
  mov A,[G+FNDESC_CONSTS]
  mov A,[A+CODE_HDR_NOSPEC]
  test A,A
  jnz 1f
  flow_map_size
  add D,WAY_ROOM
  call Lflow_feedback
  test A,A
  jz 2f
  mov C,[G+FNDESC_CONSTS]
  mov [C+CODE_HDR_NOSPEC],A
1:
  call Lflow_remember
  mov C,J
  sub C,[G+FNDESC_CODE]
  shr C,1
  mov D,C
  and D,3
  add D,D
  shr C,2
  mov esi,1
  add esi,[SP]
  shl esi,cl
  or [A+C],sil
2:
  pop C
  inc dword ptr [E+JIT_BLOCK_EXITS]
  mov B,[E+JIT_BLOCK_SLOT]
  test B,B
  jz 9f
  mov A,[E+JIT_BLOCK_START]
  cmp A,[B]
  jne 9f
  mov H,[E+JIT_BLOCK_COUNTER]
  cmp dword ptr [E+JIT_BLOCK_EXITS],FLOW_EXITS
  jae 3f
  lea A,[B-4]
  cmp A,H
  jne 9f
  mov dword ptr [H],LOOP_RETRY
9:
  ret
3:
  xor eax,eax
  mov C,[E+JIT_BLOCK_FALLBACK]
  test C,C
  jz 4f
  mov A,[C+JIT_BLOCK_START]
4:
  mov [B],A
  inc dword ptr [F+FNDESC_RECOMPILES]
  lea C,[F+FNDESC_JIT]
  cmp B,C
  jne 5f
  mov C,[F+FNDESC_CONSTS]
  mov C,[C+CODE_HDR_BASE]
  mov [F+FNDESC_DIRECT],C
5:
  mov dword ptr [H],2
  test A,A
  jz 9b
  mov dword ptr [H],0x7fffffff
  lea C,[B-4]
  cmp C,H
  jne 6f
  mov dword ptr [B+8],0
6:
  cmp dword ptr [F+FNDESC_RECOMPILES],FLOW_TRIES
  jae 9b
  mov dword ptr [H],FLOW_AGAIN
  cmp C,H
  je Ljit_start_profile
  ret

// Find the entry of Lscan_prototype for key B and raw object C.
// In: E = MEMBER_TABLE. Out: F = valid entry, D = epoch. Clobbers: G, flags
.macro scan_entry miss
  mov F,C
  shr F,3
  xor F,B
  mov G,F
  shr G,12
  xor F,G
  and F,[S+CACHE_MASK]
  shl F,6
  lea F,[E+F-OWN_CACHE_OFFSET]
  cmp B,[F]
  jne \miss
  cmp C,[F+8]
  jne \miss
  mov D,[C]
  cmp D,[F+16]
  jne \miss
  mov D,[S+MEMBER_EPOCH]
  cmp D,[F+24]
  jne \miss
.endm

// Look up the property of a record again after MEMBER_EPOCH changed.
// In: A = offset of the record from S, C = raw receiver, D = RC_* type
// Out: ZF = 1 if the record is valid
Lflow_refresh:
  cmp D,RC_OWN
  jne 1f
  // The usual change is another dictionary that all sites know.
  keep(A,B)
  keep(E,F)
  push G
  lea A,[S+A]
  mov B,[A+RC_KEY]
  mov E,[S+MEMBER_TABLE]
  test E,E
  jz 2f
  scan_entry 2f
  mov G,[F+32]
  test G,G
  jz 2f
  mov [A+RC_EPOCH],D
  mov D,[C]
  mov [A+RC_HOLDER],D
  mov [A+RC_SLOT],G
  pop G
  take(E,F)
  take(A,B)
  cmp D,D
  ret
2:
  pop G
  take(E,F)
  take(A,B)
  mov D,RC_OWN
1:
  flow_save
  lea R,[S+A]
  mov B,[R+RC_KEY]
  cmp D,RC_ADD
  je 2f
  ja 1f
  mov C,[R+RC_HOLDER]
  untag C
  call Lscan_prototype
  test D,D
  jnz 3f
  // Linterp_grandparent learned it.
  lea C,[R+RC_HOLDER-PROTO]
  call Linterp_watch_plain
  test D,D
  jz 8f
  jmp 3f
1:
  push C
  push D
  call Lscan_prototype
  cmp dword ptr [SP],RC_OWN
  je 11f
  // Without the property in its own list, the receiver inherits it.
  test D,D
  mov D,0
  jnz 11f
  mov C,[SP+8]
  call Linterp_watch_plain
11:
  pop A
  pop C
  test D,D
  jz 8f
  mov A,[C+OBJ_HEAD]
  mov [R+RC_HOLDER],A
3:
  mov [R+RC_SLOT],D
  jmp 5f
2:
  // Linterp_watch_absent starts at the prototype of C.
  lea C,[R+RC_HOLDER-PROTO]
  call Linterp_watch_plain
  je 4f
  test D,D
  jz 8f
  mov A,[D+PROP_FLAGS]
  and A,ACCESSOR+WRITABLE
  cmp A,WRITABLE
  jne 9f
4:
  mov A,[S+OBJECT_PROTO]
  mov [R+RC_SLOT],A
5:
  mov A,[S+MEMBER_EPOCH]
  mov [R+RC_EPOCH],A
  cmp A,A
  jmp 9f
8:
  test SP,SP
9:
  flow_restore
  ret

// In: C = raw closure of a plain function
// Out: ZF = 1, C = raw new object, or ZF = 0
Lflow_construct:
  lea T,[rip+Lproto_key]
1:
  mov C,[C]
  test C,C
  jz 8f
  cmp [C+PROP_KEY],T
  jne 1b
  test qword ptr [C+PROP_FLAGS],~WRITABLE
  jnz 9f
  mov A,[C+PROP_VALUE]
  mov C,A
  sub C,[S+JIT_AT_OBJECT]
  cmp C,SCRIPT_SIZE
  jae 8f
// Allocate an empty object with prototype A.
Lflow_empty:
  push B
  fresh_layout A
  push D
  reserve_cell 3f
2:
  pop qword ptr [C+OBJ_KIND]
  pop B
  mov qword ptr [C+OBJ_HEAD],0
  mov [C+PROTO],A
  mov qword ptr [C+NONEXT],0
  cmp A,A
  ret
3:
  flow_save
  push A
  push A
  call Lreserve
  pop A
  pop A
  flow_restore
  jmp 2b
8:
  test SP,SP
9:
  ret

// Find the prototype for the object of a derived constructor before super().
// In: K = its frame
// Out: ZF = 1 and A = object, or ZF = 0. Clobbers: C, T, flags
Lflow_run_target:
  mov C,[K+FRAME_THIS]
  mov A,C
  shr A,48
  jnz 1f
  mov A,[C+CLASS_HOME]
  jmp 2f
1:
  cmp C,[S+JIT_AT_TAG]
  jne 9f
  // Lsuper_construct finds it in the same place.
  mov C,[K+FRAME_CALLER]
  mov T,[C+SELF]
  untag T
  mov T,[T+8]
  add C,[T+FRAME_SIZE]
  mov C,[C-8]
  untag C
  mov A,[C+PROTO]
2:
  mov C,A
  sub C,[S+JIT_AT_OBJECT]
  cmp C,SCRIPT_SIZE
  jae 9f
  cmp A,A
9:
  ret

// Branch to other if the raw key is not "apply". Two addresses can have the
// same text, and a symbol is not an address. Clobbers A.
.macro is_apply key,other
  mov A,\key
  shr A,48
  jnz \other
  cmp dword ptr [\key],0x6c707061
  jne \other
  cmp word ptr [\key+4],0x79
  jne \other
.endm
// Allocate the object of a forwarding constructor.
// In: A = offset of its RF_* record from S, C = raw closure
// Out: ZF = 1, C = raw object, D = raw closure of the method, or ZF = 0
Lflow_run_forward:
  lea T,[S+A]
  cmp C,[T+RF_CLOSURE]
  jne 5f
  mov D,[S+MEMBER_EPOCH]
  cmp D,[T+RC_EPOCH]
  jne 5f
1:
  mov A,[T+RC_SLOT]
  mov A,[A+PROP_VALUE]
  cmp A,[T+RC_HOLDER]
  jne 9f
  mov D,[T+RF_APPLY]
  mov C,Tag+NativeApply
  cmp C,[D+PROP_VALUE]
  jne 9f
  mov D,[T+RF_INIT]
  test qword ptr [D+PROP_FLAGS],~(WRITABLE+CONFIG+ENUMERABLE)
  jnz 9f
  mov D,[D+PROP_VALUE]
  sub D,[S+JIT_AT_FUNCTION]
  cmp D,SCRIPT_SIZE
  jae 8f
  add D,S
  mov C,[D+8]
  cmp C,[T+RF_TARGET]
  jne 9f
  // The method must still inherit apply.
  mov C,[D+PROTO]
  sub C,[S+JIT_AT_OBJECT]
  cmp C,FUNCTION_PROTO
  jne 9f
  push [T+RC_HOLDER]
  mov C,D
2:
  mov C,[C]
  test C,C
  jz 3f
  mov T,[C+PROP_KEY]
  is_apply T,2b
  pop A
8:
  test SP,SP
9:
  ret
3:
  pop A
  push D
  push D
  call Lflow_empty
  pop D
  pop D
  ret
5:
  flow_save
  push A
  push A
  mov R,T
  mov [R+RF_CLOSURE],C
  lea T,[rip+Lproto_key]
6:
  mov C,[C]
  test C,C
  jz 7f
  cmp [C+PROP_KEY],T
  jne 6b
  test qword ptr [C+PROP_FLAGS],~WRITABLE
  jnz 7f
  mov [R+RC_SLOT],C
  mov C,[C+PROP_VALUE]
  mov [R+RC_HOLDER],C
  mov A,C
  sub A,[S+JIT_AT_OBJECT]
  cmp A,SCRIPT_SIZE
  jae 7f
  untag C
  mov B,[R+RC_KEY]
  call Lscan_prototype
  test D,D
  jz 7f
  mov [R+RF_INIT],D
  lea B,[rip+Lapply_key]
  lea C,[S+FUNCTION_PROTO]
  call Lscan_prototype
  test D,D
  jz 7f
  mov [R+RF_APPLY],D
  mov A,[S+MEMBER_EPOCH]
  mov [R+RC_EPOCH],A
  cmp A,A
  jmp 71f
7:
  mov qword ptr [R+RF_CLOSURE],0
  test SP,SP
71:
  pop A
  pop A
  flow_restore
  jne 9b
  lea T,[S+A]
  jmp 1b

// Follow the bytecode of a function that only passes this and arguments on
// with this.name.apply(this, arguments).
// In: E = descriptor
// Out: A = its call or 0, C = raw key of the name
// Clobbers: B, D, T, flags
#define FW_THIS     1
#define FW_ARGS     2
#define FW_METHOD   3
#define FW_APPLY    4
Lflow_forwarder:
  keep(F,G)
  keep(H,K)
  sub SP,64
  pxor xmm0,xmm0
  .irp n,0,16,32,48
    movdqu [SP+\n],xmm0
  .endr
  mov byte ptr [SP+FS_THIS],FW_THIS
  mov byte ptr [SP+FS_THIS+2],FW_ARGS
  mov K,[E+FNDESC_CODE]
  xor F,F                    // key
  xor G,G                    // accumulator
  xor H,H                    // call
1:
  cmp K,[E+FNDESC_CODE_END]
  jae 8f
  movzx eax,word ptr [K]
  cmp A,OP_LdaUndefined
  je 2f
  cmp A,OP_Return
  je 8f
  test H,H
  jnz 7f
  cmp A,OP_Undefs
  je 21f
  flow_slot 2
  cmp A,FS_THIS+2
  ja 7f
  movzx edx,word ptr [K]
  cmp C,OP_Ldar
  je 3f
  cmp C,OP_Star
  je 4f
  cmp C,OP_GetNamed
  je 5f
  cmp C,OP_Call
  jne 7f
  // The callee and its this precede the arguments.
  cmp word ptr [K+4],2
  jne 7f
  cmp A,2
  jb 7f
  cmp A,FS_ACC-2
  ja 7f
  cmp byte ptr [SP+A-2],FW_APPLY
  jne 7f
  cmp byte ptr [SP+A-1],FW_METHOD
  jne 7f
  cmp byte ptr [SP+A+1],FW_THIS
  jne 7f
  cmp byte ptr [SP+A+2],FW_ARGS
  jne 7f
  mov H,K
  jmp 2f
21:
  flow_slot 2
  movzx edx,word ptr [K+4]
22:
  cmp A,FS_ACC
  jae 7f
  mov byte ptr [SP+A],0
  inc A
  dec C
  jnz 22b
2:
  xor G,G
6:
  movzx eax,word ptr [K]
  lea C,[rip+Lop_length]
  movzx eax,byte ptr [C+A]
  lea K,[K+A+2]
  jmp 1b
3:
  movzx dg,byte ptr [SP+A]
  jmp 6b
4:
  mov [SP+A],wg
  jmp 6b
5:
  movzx edx,byte ptr [SP+A]
  mov B,[E+FNDESC_CONSTS]
  movzx eax,word ptr [K+4]
  mov B,[B+A*8]
  untag B
  cmp C,FW_THIS
  je 51f
  cmp C,FW_METHOD
  jne 7f
  is_apply B,7f
  mov G,FW_APPLY
  jmp 6b
51:
  test F,F
  jnz 7f
  mov F,B
  mov G,FW_METHOD
  jmp 6b
7:
  xor H,H
8:
  mov A,H
  mov C,F
  add SP,64
  take(H,K)
  take(F,G)
  ret

// Store what a call site needs to inline a forwarding constructor. OP_New has
// two 32-bit offsets from S: its code and the code of the method.
// In: E = descriptor of the constructor, B = its raw closure, J = site + 2
// Clobbers: B, C, D, F, H, T, flags
Lflow_learn:
  cmp dword ptr [J+4],0
  jne 9f
  test qword ptr [E+FLAGS],NEED_ARGS
  jz 9f
  cmp E,[S+HEAP_START]
  jae 9f
  mov T,E
  sub T,S
  mov [J+4],edi
  keep(A,G)
  keep(E,B)
  call Lflow_forwarder
  mov B,C
  mov C,[SP+8]
  test A,A
  jz 8f
  lea T,[rip+Lproto_key]
1:
  mov C,[C]
  test C,C
  jz 8f
  cmp [C+PROP_KEY],T
  jne 1b
  mov C,[C+PROP_VALUE]
  mov A,C
  sub A,[S+JIT_AT_OBJECT]
  cmp A,SCRIPT_SIZE
  jae 8f
  untag C
  call Lscan_prototype
  test D,D
  jz 8f
  test qword ptr [D+PROP_FLAGS],~(WRITABLE+CONFIG+ENUMERABLE)
  jnz 8f
  mov C,[D+PROP_VALUE]
  sub C,[S+JIT_AT_FUNCTION]
  cmp C,SCRIPT_SIZE
  jae 8f
  add C,S
  mov C,[C+8]
  cmp C,[S+HEAP_START]
  jae 8f
  sub C,S
  mov [J+8],edx
8:
  take(E,B)
  take(A,G)
9:
  ret

// In: A = tagged shape, or 0 for a dictionary
// Out: C = raw object
Lflow_literal:
  test A,A
  jz 3f
  push B
  mov B,A
  untag B
  mov T,B
  sub T,[S+SHAPE_BASE]
  cmp T,0x1000000
  jb 1f
  // The literal has no tree yet.
  mov B,[B]
  jmp 4f
1:
  mov B,[B-24]
4:
  add B,OBJ_HEADER
  cmp B,1008
  ja 2f
  reserve_cell 2f
  pop B
  mov [C+OBJ_KIND],A
  root_proto D,T
  mov [C+PROTO],D
  mov qword ptr [C+OBJ_HEAD],0
  mov qword ptr [C+NONEXT],0
  ret
2:
  pop B
3:
  flow_save
  mov B,A
  test A,A
  jz 4f
  call Lnew_shape
  jmp 5f
4:
  call Lnew_object
5:
  flow_restore
  ret

// Run the equality test at J for any operands. In and Out: as Ljit_equal
Lflow_step_equal:
  movsx T,word ptr [J+2]
  mov B,[K+T*8]
  mov T,[S+JIT_AT_TAG]
  cmp B,T
  jae Ljit_equal
  cmp R,T
  jae Ljit_equal
  movq xmm0,B
  movq xmm14,R
  ucomisd xmm0,xmm14
  jp Ljit_differ
  je Ljit_same
  jmp Ljit_differ

// Compare C and D that are not both known to be numbers.
// In: C, D = values, A = 1 for ===
// Out: A = 1 if equal, 0 if not, 2 if the bytecode must decide
Lflow_run_equal:
  mov T,[S+JIT_AT_TAG]
  cmp C,T
  jae 1f
  cmp D,T
  jae 3f
  movq xmm0,C
  movq xmm14,D
  xor eax,eax
  ucomisd xmm0,xmm14
  jne 9f
  jp 9f
  mov eax,1
9:
  ret
1:
  cmp C,D
  je 7f
  cmp D,T
  jb 3f
  push B
  push E
  mov B,C
  sub B,T
  mov E,D
  sub E,T
  cmp B,3
  ja 2f
  cmp E,3
  ja 2f
  // undefined, null and booleans
  or B,E
  xor A,1
  cmp B,1
  ja 6f
  pop E
  pop B
  ret
2:
  test A,A
  jnz 21f
  cmp B,1
  jbe 25f
  cmp E,1
  jbe 25f
21:
  mov T,ArrTag
  cmp C,T
  jae 4f
  cmp D,T
  jae 5f
  // Flat text. A difference between ASCII bytes decides.
  mov B,StrTag
  sub C,B
  sub D,B
  mov B,C
  or B,D
  shr B,47
  jnz 8f
  mov A,16
22:
  movzx esi,byte ptr [C]
  movzx de,byte ptr [D]
  cmp B,E
  jne 23f
  test B,B
  jz 24f
  inc C
  inc D
  dec A
  jnz 22b
  jmp 8f
24:
  mov eax,1
  jmp 61f
23:
  or B,E
  test sil,sil
  jns 6f
  jmp 8f
25:
  // Only IsHTMLDDA is equal to null.
  cmp qword ptr [S+HAS_DDA],0
  je 6f
  jmp 8f
4:
  cmp D,T
  jae 6f
5:
  // An object can equal a primitive after a loose conversion.
  test A,A
  jz 8f
6:
  xor eax,eax
61:
  pop E
  pop B
  ret
8:
  mov eax,2
  jmp 61b
3:
  // One number
  xor eax,1
  add eax,eax
  ret
7:
  mov eax,1
  ret

// In: A = value
// Out: ZF = 0 if it is true
Lflow_run_truthy:
  mov T,[S+JIT_AT_TAG]
  cmp A,T
  jb 3f
  neg T
  add T,A
  cmp T,3
  ja 4f
  // undefined, null and booleans
  cmp T,3
  sete al
  test al,al
  ret
3:
  movq xmm0,A
  pxor xmm14,xmm14
  ucomisd xmm0,xmm14
  jp 5f
  ret
5:
  xor eax,eax
  ret
4:
  mov T,ArrTag
  cmp A,T
  jb 2f
  cmp qword ptr [S+HAS_DDA],0
  je 1f
2:
  push B
  push C
  push D
  push E
  push F
  push G
  push H
  call Lis_truthy
  pop H
  pop G
  pop F
  pop E
  pop D
  pop C
  pop B
1:
  test A,A
  ret

// In: A = reference record of a global name
// Out: ZF = 1, C = value, or ZF = 0
Lflow_run_late:
  mov D,[A+LATE_SLOT]
  mov T,[A+LATE_EPOCH]
  cmp T,[S+MEMBER_EPOCH]
  jne 2f
  test D,D
  jz 2f
1:
  mov T,[S+EVAL_BINDINGS]
  or T,[S+SCRIPT_BINDINGS]
  jnz 9f
  test qword ptr [D+PROP_FLAGS],~(WRITABLE+CONFIG+ENUMERABLE)
  jnz 9f
  mov C,[D+PROP_VALUE]
  cmp C,[S+JIT_AT_HOLE]
  je 8f
  cmp A,A
9:
  ret
8:
  test SP,SP
  ret
2:
  lea C,[S+GLOBAL_THIS]
  tag_object T,C
  cmp T,[S+ROOT_ENV+RECEIVER]
  jne 9b
  flow_save
  mov R,A
  mov B,[A+16]
  untag B
  call Lscan_prototype
  mov [R+LATE_SLOT],D
  mov A,[S+MEMBER_EPOCH]
  mov [R+LATE_EPOCH],A
  mov A,R
  flow_restore
  test D,D
  jz 8b
  jmp 1b

// Out: D = result of function C for the number A
Lflow_run_math:
  flow_save
  call Lmath_number
  mov D,A
  flow_restore
  ret
// Out: D = the smaller of the numbers in xmm0 and xmm14, or the larger one
// if C = 1. Clobbers A, flags
Lflow_run_extreme:
  movq A,xmm0
  movq D,xmm14
  ucomisd xmm0,xmm14
  jp 3f
  je 2f
  // The carry tells that A is smaller.
  sbb eax,eax
  xor eax,edx
  test al,1
  jz 1f
  movq D,xmm0
1:
  ret
2:
  // Equal numbers differ only in the sign of zero.
  test C,C
  jz 1f
  and D,A
  ret
1:
  or D,A
  ret
3:
  mov D,NaNValue
  ret

// In: C = string, D = index as a number
//     A = id of charAt, charCodeAt, codePointAt or at
// Out: D = result
Lflow_run_char:
  push A
  call Ltext_code
  jnc 2f
  pop T
  cmp edi,ID_CHAR_CODE
  jb 3f
  je 1f
  cmp edi,ID_CHAR_AT
  je 3f
  mov ecx,eax
  shr ecx,10
  cmp ecx,0xd800>>10
  je 5f
1:
  cvtsi2sd xmm0,eax
  movq D,xmm0
  ret
3:
  cmp eax,256
  jae 4f
  call Ltext_byte
  mov D,A
  ret
4:
  // The runtime needs the string and the index again.
  movq C,xmm14
  movq D,xmm0
  push T
  jmp 2f
5:
  // Join a high surrogate with the next unit.
  push T
  push A
  movq C,xmm14
  movq D,xmm0
  push C
  push D
  mov T,0x3ff0000000000000
  movq xmm14,T
  addsd xmm14,xmm0
  movq D,xmm14
  call Ltext_code
  pop D
  pop C
  pop T
  jnc 2f
  pop D
  mov ecx,eax
  shr ecx,10
  cmp ecx,0xdc00>>10
  je 6f
  mov eax,edi
  jmp 1b
6:
  and eax,1023
  and edi,1023
  shl edi,10
  lea eax,[rax+rdi+0x10000]
  jmp 1b
2:
  pop A
  flow_save
  mov E,D
  push E
  push E
  mov D,C
  mov C,A
  mov A,D
  lea D,[SP+16]
  mov F,1
  call Lstring_methods
  add SP,16
  mov D,A
  flow_restore
  ret

// Find a key that is an integer, an object or flat text.
// In: A = key, C = raw Map or Set
// Out: CF = 0 and T = entry or 0, or CF = 1 for the general lookup
// Clobbers: D, T, xmm0, xmm14, flags. A = canonical key if CF = 0
// Preserves: B, C, E, F, G, H, P, K, J, S, R
Lflow_run_find:
  mov T,[S+JIT_AT_TAG]
  cmp A,T
  jae 1f
  movq xmm0,A
  cvttsd2si ecx,xmm0
  cvtsi2sd xmm14,ecx
  ucomisd xmm0,xmm14
  jp 9f
  jne 9f
  test ecx,ecx
  jnz 11f
  xor eax,eax
11:
  mov edi,ecx
  shr edi,13
  xor ecx,edi
  jmp 5f
1:
  // A rope that was flattened keeps its text.
  mov T,A
  shr T,47
  cmp edi,((StrTag>>47)&0x1ffff)+1
  jne 1f
  mov T,A
  rope_node T
  cmp qword ptr [T+STR_COUNTS],0
  jl 9f
  mov T,[T+STR_DATA]
  test T,T
  jz 9f
  mov A,StrTag
  or A,T
  jmp 2f
1:
  mov D,A
  cmp edi,(StrTag>>47)&0x1ffff
  je 2f
  cmp edi,(ArrTag>>47)&0x1ffff
  jb 9f
  jmp 3f
2:
  call Lflow_run_hash
3:
  .irp bits,32,16,8,3
    mov T,D
    shr T,\bits
    xor D,T
  .endr
5:
  mov T,[C+COLLECTION_MASK]
  test T,T
  jz 81f
  and T,D
  shl T,3
  add T,[C+COLLECTION_TABLE]
  mov T,[T]
  jmp 7f
6:
  cmp D,[T+COLLECTION_HASH]
  je 1f
61:
  mov T,[T+COLLECTION_CHAIN]
7:
  test T,T
  jz 81f
  cmp A,[T+COLLECTION_KEY]
  jne 6b
8:
  clc
  ret
81:
  // The general lookup knows the seeded hashes. The test clears CF.
  cmp qword ptr [C+COLLECTION_SEEDED],0
  jne 9f
  ret
9:
  stc
  ret
1:
  // Two flat texts with the same bytes are the same key.
  push B
  push E
  push D
  mov B,StrTag
  mov D,[T+COLLECTION_KEY]
  xor D,B
  xor B,A
  mov E,B
  or E,D
  shr E,47
  jnz 3f
2:
  mov r8b,[B]
  cmp r8b,[D]
  jne 3f
  inc B
  inc D
  test r8b,r8b
  jnz 2b
  pop D
  pop E
  pop B
  jmp 8b
3:
  pop D
  pop E
  pop B
  jmp 9b

// In: A = tagged flat text
// Out: D = its hash_text
// Clobbers: T, flags
Lflow_run_hash:
  push A
  push F
  push H
  push B
  mov H,A
  untag H
  mov B,H
  shr esi,3
  and esi,TEXT_HASH_COUNT-1
  shl esi,4
  add B,[S+MEMBER_TABLE]
  sub B,TEXT_HASH_OFFSET
  mov T,H
  cmp H,[B]
  jne 3f
  mov ecx,[B+8]
  mov eax,[B+12]
  cmp eax,[S+REGEXP_EPOCH]
  je 9f
3:
  xor D,D
1:
  movzx eax,byte ptr [H]
  test eax,eax
  jz 2f
  imul D,D,33
  add D,A
  inc H
  jmp 1b
2:
  low32 D
  // Only sealed text of the pool keeps its contents.
  mov A,[SP+24]
  cmp A,[S+APPEND_OPEN]
  je 9f
  cmp T,[S+POOL_FRESH]
  jae 9f
  cmp T,[S+POOL_START]
  jb 9f
  mov [B],T
  mov [B+8],ecx
  mov eax,[S+REGEXP_EPOCH]
  mov [B+12],eax
9:
  pop B
  pop H
  pop F
  pop A
  ret

// Methods of a Map or a Set.
// In: A = key, C = raw receiver, D = value to set
// Out: D = result
// Clobbers: A, C, T, xmm0, xmm14, flags
Lflow_run_get:
  call Lflow_run_find
  jc 1f
  mov D,[S+JIT_AT_TAG]
  test T,T
  jz 9f
  mov D,[T+COLLECTION_VALUE]
9:
  ret
1:
  mov T,CollectionMethods+CALL_GET
  jmp Lflow_run_method
Lflow_run_has:
  call Lflow_run_find
  jc 1f
  mov D,[S+JIT_AT_FALSE]
  cmp T,1
  sbb D,-1
  ret
1:
  mov T,CollectionMethods+1
  jmp Lflow_run_method
Lflow_run_set:
  push D
  call Lflow_run_find
  pop D
  jc 1f
  test T,T
  jz 1f
  mov [T+COLLECTION_VALUE],D
  ret
Lflow_run_add:
  call Lflow_run_find
  jc 1f
  test T,T
  jnz 9b
1:
  mov T,CollectionMethods+CALL_ADD
  jmp Lflow_run_method
Lflow_run_delete:
  mov T,CollectionMethods+CALL_DELETE
// Call method T of a Set, or the same of a Map.
Lflow_run_method:
  flow_save
  mov B,[C+OBJ_KIND]
  sub B,SetCtor
  shl B,4
  add T,B
  add T,[S+JIT_AT_TAG]
  tag_object B,C
  push B
  push T
  push A
  push A
  push D
  push D
  lea B,[SP]
  mov A,2
  call Ldispatch
  mov D,A
  add SP,48
  flow_restore
  ret

// Look for key A in the object C.
// In: A, C = tagged values
// Out: ZF = 1 and D = boolean, or ZF = 0 if this could run other code
// Clobbers: A, C, T, xmm0, xmm14, flags
Lflow_run_in:
  mov T,C
  shr T,48
  cmp edi,(ArrTag>>48)&65535
  jne 2f
  cmp A,[S+JIT_AT_TAG]
  jae 4f
  mov D,C
  untag D
  movq xmm0,A
  cvttsd2si T,xmm0
  cvtsi2sd xmm14,T
  ucomisd xmm0,xmm14
  jne 4f
  jp 4f
  cmp T,[D+ARR_LENGTH]
  jae 4f
  mov D,[D+ARR_ELEMENTS]
  mov D,[D+T*8]
  cmp D,[S+JIT_AT_HOLE]
  je 4f
  mov D,[S+JIT_AT_FALSE]
  inc D
  cmp D,D
  ret
2:
  // Every object of the chain has its own list and prototype.
  mov D,C
3:
  mov T,D
  shr T,48
  or edi,2
  cmp edi,(FnTag>>48)&65535
  jne 5f
  untag D
  lea T,[rip+Lproxy_marker]
  cmp T,[D+OBJ_KIND]
  je 8f
  mov D,[D+PROTO]
  jmp 3b
5:
  // The end of the chain is null.
  cmp C,D
  je 8f
  mov T,[S+JIT_AT_TAG]
  inc T
  cmp D,T
  jne 8f
  jmp 6f
4:
  mov D,C
  untag D
  mov T,[D+ARR_BACKING]
  test T,T
  jnz 8f
6:
  cmp A,[S+JIT_AT_TAG]
  jb 7f
  mov T,A
  shr T,48
  cmp edi,(StrTag>>48)&65535
  jne 9f
7:
  flow_save
  push A
  push C
  call Lflow_has_name
  pop A
  pop B
  test D,D
  jnz 71f
  mov C,InOp
  call Lbinary
  mov D,A
71:
  cmp A,A
  flow_restore
  ret
8:
  test SP,SP
9:
  ret

// Look for a name that is no index in objects with shapes or lists.
// In: A = key, C = object, both tagged
// Out: D = boolean, or 0 if the general lookup must decide
// Clobbers: all but P, K, J, S
Lflow_has_name:
  mov R,C
  mov B,StrTag
  xor B,A
  mov T,B
  shr T,47
  jnz 9f
  cmp byte ptr [B],'A'
  jb 9f
1:
  mov T,R
  shr T,48
  cmp edi,(ObjTag>>48)&65535
  jne 5f
  mov C,R
  untag C
  mov D,[C+OBJ_KIND]
  test D,D
  jz 3f
  mov T,D
  shr T,48
  fold_attributes T
  cmp edi,SHAPE_KIND+1
  je 2f
  cmp edi,SHAPE_KIND
  jne 9f
  push B
  push C
  call Llayout_find
  pop C
  pop B
  test D,D
  jnz 6f
2:
  cmp qword ptr [C+OBJ_HEAD],0
  je 4f
3:
  push B
  push C
  call Lscan_prototype
  pop C
  pop B
  test D,D
  jnz 6f
  // Other built-in objects can lack names that they get on first use.
  mov T,C
  sub T,S
  cmp T,OBJECT_PROTO
  je 4f
  cmp T,COMPACT_SIZE
  jb 9f
4:
  mov R,[C+PROTO]
  jmp 1b
5:
  mov D,[S+JIT_AT_FALSE]
  lea A,[D-1]
  cmp A,R
  je 8f
9:
  xor ecx,ecx
8:
  ret
6:
  mov D,[S+JIT_AT_FALSE]
  inc D
  ret

// Test that A is a number, undefined, null, a boolean or text.
// Out: ZF. Clobbers: T
Lflow_is_plain:
  mov T,A
  sub T,[S+JIT_AT_TAG]
  jb 1f
  cmp T,3
  jbe 1f
  shr T,48
  cmp edi,(StrTag-Tag)>>48
  ret
1:
  cmp T,T
  ret

// Run operator D on two primitives.
// In: C = left operand, A = right operand
// Out: ZF = 1 and D = result, or ZF = 0
// Clobbers: A, C, T, xmm0, xmm14, xmm15, flags
Lflow_run_text:
  call Lflow_is_plain
  jne 9f
  xchg A,C
  call Lflow_is_plain
  jne 9f
  flow_save
  mov B,A
  mov A,C
  mov C,D
  call Lbinary
  jmp Lflow_run_end
Lflow_run_template:
  call Lflow_is_plain
  jne 9f
  flow_save
  mov C,Template
  call Lunary
  jmp Lflow_run_end
Lflow_run_typeof:
  flow_save
  mov C,Typeof
  call Lunary
Lflow_run_end:
  mov D,A
  cmp A,A
  flow_restore
9:
  ret
// In: A = string. Out: D = its length
Lflow_run_length:
  flow_save
  call Linterp_text_length
  jmp Lflow_run_end
// In: C = string, D = index as a number. Out: as above
Lflow_run_element:
  call Ltext_char
  jnc 1f
  mov D,A
  cmp A,A
  ret
1:
  cmp qword ptr [S+INDEXED_PROTO],0
  jne 9b
  movq xmm0,D
  cvttsd2si ecx,xmm0
  cvtsi2sd xmm14,ecx
  ucomisd xmm0,xmm14
  jne 9b
  jp 8f
  test ecx,ecx
  js 8f
  flow_save
  movq A,xmm0
  mov B,C
  mov C,At
  call Lbinary
  jmp Lflow_run_end
8:
  test SP,SP
  ret

// Branch if the array C can change without other code: it has no list, no
// object below it has an index, and no flag denies the change.
// Clobbers: T
.macro run_array_free where
  mov T,[C+ARR_BACKING]
  or T,[S+INDEXED_PROTO]
  jnz 981f
  test dword ptr [C+ARR_CAPACITY],FROZEN_FLAG+LENGTH_LOCK+SEALED_FLAG
  jz \where
981:
.endm

// In: C = raw array, A = value
// Out: ZF = 1 and D = new length as a number, or ZF = 0
// Clobbers: A, C, T, xmm0, flags
Lflow_run_push:
  run_array_free 1f
  ret
1:
  mov ecx,[C+ARR_CAPACITY]
  and ecx,~DOUBLE_ELEMENTS
  mov T,[C+ARR_LENGTH]
  cmp ecx,SEALED_FLAG
  jae 3f
  cmp T,D
  jae 3f
  cmp A,[S+JIT_AT_TAG]
  jb 2f
  and dword ptr [C+ARR_CAPACITY],~DOUBLE_ELEMENTS
2:
  mov D,[C+ARR_ELEMENTS]
  mov [D+T*8],A
  inc T
  mov [C+ARR_LENGTH],T
  xorpd xmm0,xmm0
  cvtsi2sd xmm0,T
  movq D,xmm0
  cmp A,A
  ret
3:
  mov D,1
  mov T,ID_PUSH
  jmp Lflow_run_array
// The same for pop. Out: D = element
Lflow_run_pop:
  run_array_free 1f
  ret
1:
  xor ecx,ecx
  mov T,ID_POP
// Call method T of the array C with D arguments, the first of which is A.
Lflow_run_array:
  flow_save
  add T,[S+JIT_AT_TAG]
  tag_array B,C
  push B
  push T
  push A
  push A
  mov A,D
  shl A,4
  neg A
  lea B,[SP+A+16]
  mov B,SP
  mov A,1
  test D,D
  jnz 1f
  add B,16
  xor eax,eax
1:
  call Ldispatch
  add SP,32
  jmp Lflow_run_end
// Store A at index D, a number, of the array C.
// Out: ZF = 1, or ZF = 0. Clobbers: A, C, D, T, xmm0, xmm14, flags
Lflow_run_store:
  run_array_free 1f
  ret
1:
  movq xmm0,D
  cvttsd2si T,xmm0
  cvtsi2sd xmm14,T
  ucomisd xmm0,xmm14
  jne 9f
  jp 8f
  cmp T,[C+ARR_LENGTH]
  ja 9f
  flow_save
  movq B,xmm0
  tag_array T,C
  mov C,T
  call Lset_index_value
  jmp Lflow_run_end
8:
  test SP,SP
9:
  ret

// Go to SLOW if the next cell needs more than the open run. Clobbers: D, flags
.macro big_room slow
  mov D,[S+POOL_TOP]
  add D,BIG_CELL_MAX
  cmp D,[S+POOL_END]
  ja \slow
.endm

// Make a BigInt from the two halves on the stack.
// In: [SP+8] = low half, [SP+16] = high half
// Out: the result replaces them
// Clobbers: flags
#define BOX_LOW   72
#define BOX_HIGH  80
Lflow_box_signed:
  push A
  mov A,[SP+24]
  sar A,63
  jmp 1f
Lflow_box_unsigned:
  push A
  xor eax,eax
1:
  .irp reg,B,C,D,E,F,G,T
    push \reg
  .endr
  mov E,A
  mov A,[SP+BOX_LOW]
  mov C,[SP+BOX_HIGH]
  big_room 3f
  call Lbigint_cell
2:
  mov [SP+BOX_HIGH],A
  .irp reg,T,G,F,E,D,C,B,A
    pop \reg
  .endr
  ret 8
3:
  sub SP,128
  .irp n,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15
    movsd [SP+\n*8],xmm\n
  .endr
  call Lbigint_cell
  .irp n,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15
    movsd xmm\n,[SP+\n*8]
  .endr
  add SP,128
  jmp 2b

// In: C = left operand, A = right operand, D = operator
// Out: ZF = 1 and D = result, or ZF = 0 if one is no BigInt
// Clobbers: A, C, T, xmm0, xmm14, xmm15, flags
Lflow_run_bigint:
  .irp reg,B,E,F,G,H,R
    push \reg
  .endr
  mov R,D
  mov B,C
  big_test A,D
  jne 8f
  big_test B,D
  jne 8f
  big_room 1f
  call Lbigint_short
  cmp T,SHORT_WORDS
  jb 1f
  ja 7f
  call Lbigint_cell
7:
  mov D,A
  cmp A,A
8:
  .irp reg,R,H,G,F,E,B
    pop \reg
  .endr
  ret
1:
  mov C,B
  mov D,R
  .irp reg,R,H,G,F,E,B
    pop \reg
  .endr
  flow_save
  mov B,C
  mov C,D
  call Lbinary
  jmp Lflow_run_end

// Tell the object tier that the instruction at INTERP_PC had BigInts.
// Clobbers: C, D, E, G, T, flags
Ljit_saw_bigint:
  mov G,[K+FRAME_CONSTS]
  mov G,[G+CODE_HDR_DESC]
  // The instruction can be of other code, like that of a fused class.
  mov T,[S+INTERP_PC]
  cmp T,[G+FNDESC_CODE]
  jbe 9f
  cmp T,[G+FNDESC_CODE_END]
  jae 9f
  mov E,[G+FNDESC_CONSTS]
  mov E,[E+CODE_HDR_NOSPEC]
  test E,E
  jz 2f
1:
  mov D,[S+INTERP_PC]
  sub D,[G+FNDESC_CODE]
  // INTERP_PC is behind the opcode.
  shr D,1
  dec D
  mov C,D
  and D,3
  add D,D
  shr C,2
  mov edi,2
  shl edi,cl
  or [E+C],dil
9:
  ret
2:
  keep(A,B)
  flow_map_size
  add D,WAY_ROOM
  call Lflow_feedback
  mov E,A
  take(A,B)
  test E,E
  jz 9b
  mov D,[G+FNDESC_CONSTS]
  mov [D+CODE_HDR_NOSPEC],E
  jmp 1b

// Out: ZF = 0 if an operator between JIT_FIRST and JIT_END had BigInts
// Clobbers: A, C, D, F, G, T, flags
Ljit_had_bigint:
  mov G,[P+FNDESC_CONSTS]
  mov G,[G+CODE_HDR_NOSPEC]
  test G,G
  jz 9f
  mov F,[R+JIT_FIRST]
1:
  cmp F,[R+JIT_END]
  jae 8f
  movzx eax,word ptr [F]
  // Other instructions use this bit for a path without a cache.
  lea C,[A-OP_Add]
  cmp C,OP_ToNumeric-OP_Add
  ja 3f
  mov T,F
  sub T,[P+FNDESC_CODE]
  shr T,1
  mov D,T
  and D,3
  add D,D
  shr T,2
  movzx edx,byte ptr [G+T]
  shr edx,cl
  test dl,2
  jnz 9f
3:
  lea C,[rip+Lop_length]
  movzx edx,byte ptr [C+A]
  lea F,[F+C+2]
  jmp 1b
8:
  cmp A,A
9:
  ret

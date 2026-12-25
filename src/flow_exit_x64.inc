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
  mov A,T
  sub A,[C+FNDESC_FRAME]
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
  // A getter returns behind its read.
  lea A,[D+FLOW_CALL_SIZE]
  lea C,[D+IC_GET+2]
  cmp word ptr [D],OP_GetNamed
  cmove A,C
  mov [T+120],A
  mov [T+128],K
  add D,2
  mov [T+136],D
  mov [T+144],K
  mov [T+152],A
  mov qword ptr [T+160],0
  lea A,[rip+Lflow_returned]
  cmp word ptr [B+EF_KIND],FRAME_NEW
  jne 81f
  lea A,[rip+Lflow_constructed]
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
  call Lflow_count
  mov SP,[K+FRAME_SP]
  jmp Ljit_continue
.if 12+2 != FLOW_CALL_SIZE || IC_NEW != 12
  .error "size of a call"
.endif
.p2align 3
Lflow_tag_values:
  .quad ObjTag,ArrTag,FnTag

// The stack is too deep for the code. J = start of the region
Lflow_deep:
  mov E,[K+FRAME_CONSTS]
  mov E,[E+CODE_HDR_DESC]
  mov A,[E+FNDESC_BASE_JIT]
  test A,A
  jz Linterp_dispatch
  cmp J,[E+FNDESC_CODE]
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
  mov A,[G+FNDESC_NOSPEC]
  test A,A
  jnz 1f
  mov D,[G+FNDESC_CODE_END]
  sub D,[G+FNDESC_CODE]
  shr D,3
  add D,8
  and D,-8
  call Lflow_feedback
  test A,A
  jz 2f
  mov [G+FNDESC_NOSPEC],A
1:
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
  mov C,[F+FNDESC_BASE]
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

// Look up the property of a record again after MEMBER_EPOCH changed.
// In: A = offset of the record from S, C = raw receiver, D = RC_* type
// Out: ZF = 1 if the record is valid
Lflow_refresh:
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
  pop [C+OBJ_KIND]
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
  mov B,[B]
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

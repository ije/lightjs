// Object code tier. One forward pass over the bytecode follows each value from
// its definition to its uses and calls small functions in place. Slots map to
// values. A value can be in a general register, an XMM register, the homes
// of slots, or a constant. Nothing is written to a home before a join, a call
// or a lack of registers. Before an operation with a failed guard, the exit
// writes the homes, builds the frames of inlined calls and continues in the
// interpreter.
//
// Compiler registers: P descriptor of the region, K bytecode, J output,
// R arena. At run time S, K, P and BP keep their meaning. A, C, D, T, xmm0,
// xmm14 and xmm15 are scratch. Lflow_pool lists the registers for values.
// Unless a contract says otherwise, Lflow_* routines preserve E, F, G, H, P,
// K and R, advance J and clobber A, B, C, D, T, xmm0 and flags.
#define FL_TRY      0xf8    // the first frame has try blocks
#define FL_DEPTH    0x100
#define FL_COUNT    0x108   // values
#define FL_BUMP     0x110   // free arena space
#define FL_EXIT     0x118   // exit of the current state, or 0
#define FL_EXITS    0x120   // all exits
#define FL_PIN      0x128   // registers of the current operation, XMM from bit 16
#define FL_STAMP    0x130
#define FL_DEAD     0x138   // no path reaches this instruction
#define FL_AREA     0x148   // stack bytes for inlined frames
#define FL_CLEAR    0x140   // after the jump that clears the area, or 0
#define FL_AREA_AT  0x158   // immediate in the prologue
#define FL_FRAME    0x160   // current FR_* record
#define FL_MAP      0x168   // its slots
#define FL_SP       0x170
#define FL_OUTER    0x178   // labels outside a loop
#define FL_BUDGET   0x188   // bytecode that can still be inlined
#define FL_TRIED    0x190   // 1: do not inline
#define FL_TEMP     0x1a0   // of the current operation
#define FL_COLD     0x1e0   // 1: this exit says nothing about the guess, 2: go on in the interpreter
#define FL_RECORDS  0x1e8   // number of RC_* records
#define FL_PAGES    0x180   // pages of the records
#define FL_RECORD   0x198   // free space in the last page
#define FL_RECORD_END 0x7f8
#define FL_ERA      0x1f0   // changes when descriptors can move
#define FL_INFO     0x1f8   // number of FL_PLACES
#define FL_REGS     0x200   // value in each general register, then in each XMM register
#define FL_XMMS     0x240
#define FL_ARGV     0x280   // values of the parameters of the next frame
#define FL_FRAMES   0x300
#define FL_KEEP     0x708   // more slots that the next frame leaves alone
#define FL_ENTRY    0x710   // frame that ran into this compilation
#define FL_CHAIN    0x720   // index of each frame in JIT_LOG
#define FL_WAYS     0x700   // WY_* record of the call that comes next, or 0
#define FL_SLOTS    0x800   // values of the slots, by frame
#define FL_HOMES    0xc00   // values in their homes
#define FL_VALUES   0x1000
#define FL_PLACED   0x3c800 // address of each record
#define FL_ERAS     0x3d000 // era of the last check of each record
#define FL_TYPES    0x3d800
#define FL_PLACES   0x3e000 // displacements from the end of the area
#define FL_HEAP     0x60000
#define FL_HEAP_END 0x780000
#define FLOW_VALUES 5000
#define FLOW_RECORDS 256
#define FLOW_PLACES 32768
#define FLOW_DEPTH  8
#define FLOW_MAP    128     // bytes per frame in FL_SLOTS and FL_HOMES
#define FLOW_TO_HOMES (FL_HOMES-FL_SLOTS)
#define FLOW_BYTES  40000   // bytecode of one region
#define FLOW_INLINE 1400    // bytecode of an inlined function
#define FLOW_LOOPED 512     // the same if it has loops
#define FLOW_BUDGET 9000
#define FLOW_AREA   32      // accumulator home, frame pointer, FLOW_PC and FLOW_TRIPS below the inlined frames
#define FLOW_TRIPS  24      // iterations left for inlined loops
#define FLOW_GRANT  7       // of them for each call, whose cost they may use up
#define FLOW_STACK  4096
#define FLOW_LINK   FRAME_LINK // bytes from the end of a frame to the K of its callee
#define FLOW_EXITS  24      // exits before a new compilation
#define FLOW_TRIES  8
#define FLOW_AGAIN  128     // calls or iterations before it
#define FLOW_CALL_SIZE 14   // bytes of OP_Call and OP_New
#define FLOW_NO_INLINE (ESCAPES+LEXICAL+NEED_ARGS+BOUND+NEED_TARGET+DERIVED+GENERATOR+IS_CLASS)

// Classes of opcodes in flow_list
#define FC_NONE     0       // keeps a region in the baseline
#define FC_PLAIN    1
#define FC_LOOP     2
#define FC_UNKNOWN  3       // can use and change any slot

// Slot -1-n of a frame has index n. The frame's own fields follow.
#define FS_ACC      59
#define FS_CONTEXT  60
#define FS_THIS     61
#define FS_CALLEE   62

#define FR_DESC     0
#define FR_CODE     8
#define FR_END      16
#define FR_LIVE     24      // live slots before each instruction
#define FR_LABELS   32      // label at each instruction, or 0
#define FR_HOME     40      // displacement of the frame from SP, unused in frame 0
#define FR_CALL     48      // running call in this frame
#define FR_AFTER    56      // live slots after it
#define FR_JOIN     64      // label after an inlined function, or 0
#define FR_RETURNS  72
#define FR_KIND     80
#define FR_WAYS     88      // WY_* record of other callees, or 0
#define FR_AREA     96      // stack offset below this frame
#define FR_OBJECT   104     // value of a new object
#define FR_ARGC     112
#define FR_FIRST    120     // start of the region, like FR_END for its end
#define FR_SIZE     128
#define FR_SHIFT    7
#define FRAME_CALL  0
#define FRAME_NEW   1       // a constructor in place
#define FRAME_EACH  2       // a callback in place, FR_OBJECT is its EA_* record

#define V_TYPE      0
#define V_REG       1       // register + 1, or 0
#define V_RAW       2       // the register has the address without the tag
#define V_XMM       3       // register, or 0
#define V_FLAGS     4
#define V_STAMP     8
#define V_KIND      16
#define V_PROTO     24
#define V_CONST     32
#define V_SIZE      48
#define VT_ANY      0
#define VT_NUMBER   1
#define VT_BOOL     2
#define VT_OBJECT   3
#define VT_ARRAY    4
#define VT_FUNCTION 5
#define VT_NIL      6       // undefined or null
#define VT_STRING   7
#define VT_BIGINT   8
#define VF_CONST    1
#define VF_KIND     2       // V_KIND is the shape or the descriptor
#define VF_PLAIN    4       // no property list and extensible
#define VF_PROTO    8       // V_PROTO is the prototype
#define VF_NAN      16      // the XMM register may hold another NaN than NaNValue
#define VF_HEAD     32      // no property list
#define VF_FACTS    (VF_KIND+VF_PLAIN+VF_PROTO+VF_HEAD)

#define LB_CODE     0
#define LB_FIX      8       // patches, linked
#define LB_STATE    16
#define LB_PREDS    24
#define LB_HEADER   32
#define LB_PC       40
#define LB_NEXT     48
#define LB_WRITES   56      // slots that a loop assigns
#define LB_GRANT    64      // 1: entering this loop adds FLOW_GRANT
#define LB_MIXED    72      // 1: a path back brought another type
#define LB_JOINS    80      // 1: paths meet in this loop
#define LB_NUMBERS  88      // slots with numbers at the start of each iteration
#define LB_XMMS     96      // those of them that are in XMM registers, from LOOP_XMM down
#define LB_COUNT    104     // of LB_XMMS
#define LB_SIZE     112
#define LOOP_XMM    13
#define LOOP_XMMS   6

// Encodings for Lflow_mem and Lflow_reg: opcode, 0F escape, REX.W, prefix.
#define FX_0F       0x100
#define FX_W        0x200
#define FX_BYTE     0x400
#define FX_LOAD     (FX_W+0x8b)
#define FX_STORE    (FX_W+0x89)
#define FX_CMP      (FX_W+0x3b)
#define FX_ADD      (FX_W+0x03)
#define FX_SUB      (FX_W+0x2b)
#define FX_OR       (FX_W+0x0b)
#define FX_LEA      (FX_W+0x8d)
#define FX_LOADSD   (0xf20000+FX_0F+0x10)
#define FX_STORESD  (0xf20000+FX_0F+0x11)
#define FX_TO_XMM   (0x660000+FX_W+FX_0F+0x6e)
#define FX_FROM_XMM (0x660000+FX_W+FX_0F+0x7e)
#define FX_MOVAPD   (0x660000+FX_0F+0x28)
#define FX_UCOMISD  (0x660000+FX_0F+0x2e)
#define FX_XORPD    (0x660000+FX_0F+0x57)
#define FX_ARITH    (0xf20000+FX_0F)
#define FX_CVT      (0xf20000+FX_W+FX_0F+0x2a)
#define FX_CVTT     (0xf20000+FX_W+FX_0F+0x2c)
#define FX_TO_FLOAT (0xf20000+FX_0F+0x5a)

// Machine register numbers
#define RG_A 0
#define RG_D 1
#define RG_C 2
#define RG_R 3
#define RG_SP 4
#define RG_T 7
#define RG_P 12
#define RG_K 13
#define RG_J 14
#define RG_S 15

.macro flow_value dst,id
  lea \dst,[\id+\id*2]
  shl \dst,4
  lea \dst,[R+\dst+FL_VALUES]
.endm
// Go to NO if the value of a record is no word, see flow_bigint. Clobbers: flags
.macro big_is_word record,no
  cmp byte ptr [\record+V_TYPE],VT_BIGINT
  jne \no
  cmp byte ptr [\record+V_REG],0
  je \no
  cmp byte ptr [\record+V_RAW],0
  je \no
.endm

// Operands from E-H, memory or immediates only. Clobbers A-D, T, flags.
.macro flow_mem op,reg,base,disp=0
  mov D,\op
  mov A,\reg
  mov B,\base
  mov C,\disp
  call Lflow_mem
.endm
.macro flow_reg op,reg,rm
  mov D,\op
  mov A,\reg
  mov B,\rm
  call Lflow_reg
.endm
// Branch to the exit of the current state. cc is the low opcode nibble.
.macro flow_guard cc
  mov A,\cc
  call Lflow_guard
.endm
#define CC_B  2
#define CC_AE 3
#define CC_E  4
#define CC_NE 5
#define CC_BE 6
#define CC_A  7
#define CC_S  8
#define CC_P  10
#define CC_L  12
#define CC_ALWAYS 16
#define CC_EQ 17        // equal and ordered
#define CC_DIFFER 18    // not equal or unordered

// A negative displacement from SP is relative to the end of the area. It
// gets the final size in Lflow_finish.
// In: A = register, B = base register, C = displacement, D = encoding
// Clobbers: A, B, D, T, flags
// Preserves: C and the others
Lflow_mem:
  call Lflow_prefix
  and A,7
  shl A,3
  mov T,B
  and T,7
  or A,T
  // mod 1 has an 8-bit displacement, mod 2 has 32 bits.
  movsx B,dl
  cmp B,C
  mov esi,0x40
  jne 1f
  cmp T,RG_SP
  jne 4f
  test C,C
  jns 4f
1:
  mov esi,0x80
4:
  or A,B
  mov [J],al
  inc J
  cmp T,RG_SP
  jne 2f
  mov byte ptr [J],0x24
  inc J
2:
  mov [J],edx
  inc J
  cmp B,0x40
  je 3f
  add J,3
  cmp T,RG_SP
  jne 3f
  test C,C
  jns 3f
  mov A,[R+FL_INFO]
  cmp A,FLOW_PLACES
  jae Lflow_fail
  lea T,[J-4]
  sub T,R
  mov [R+FL_PLACES+A*4],edi
  inc qword ptr [R+FL_INFO]
3:
  ret
// In: A = register, B = other register, D = encoding
// Clobbers: A, B, D, T, flags
Lflow_reg:
  call Lflow_prefix
  and A,7
  shl A,3
  and B,7
  lea A,[A+B+0xc0]
  mov [J],al
  inc J
  ret
Lflow_prefix:
  mov T,D
  shr T,16
  jz 1f
  mov [J],dil
  inc J
1:
  mov edi,0x40
  test ecx,FX_W
  jz 1f
  or edi,8
1:
  test A,8
  jz 1f
  or edi,4
1:
  test B,8
  jz 1f
  or edi,1
1:
  cmp edi,0x40
  jne 1f
  test ecx,FX_BYTE
  jz 2f
1:
  mov [J],dil
  inc J
2:
  test ecx,FX_0F
  jz 1f
  mov byte ptr [J],0x0f
  inc J
1:
  mov [J],cl
  inc J
  ret

// Load the constant C into register A. Clobbers A, B, D, T, flags.
Lflow_const:
  mov T,Tag
  mov D,C
  sub D,T
  jz 3f
  mov T,C
  shr T,32
  jz 2f
  // movabs
  mov B,A
  shr B,3
  or B,0x48
  mov [J],sil
  and A,7
  or A,0xb8
  mov [J+1],al
  mov [J+2],C
  add J,10
  ret
2:
  test A,8
  jz 1f
  mov byte ptr [J],0x41
  inc J
1:
  and A,7
  or A,0xb8
  mov [J],al
  mov [J+1],edx
  add J,5
  ret
3:
  mov D,FX_LOAD
  mov B,RG_S
  mov C,JIT_AT_TAG
  jmp Lflow_mem

// Reserve B zeroed bytes. Out: C = address. Clobbers A, B, D, T.
Lflow_reserve:
  mov C,[R+FL_BUMP]
  add B,7
  and B,-8
  lea A,[C+B]
  lea T,[R+FL_HEAP_END]
  cmp A,T
  ja Lflow_fail
  mov [R+FL_BUMP],A
  mov T,C
  mov D,B
  shr D,3
  xor eax,eax
  rep stosq
  ret

// Out: A = id of a new value, C = its record. Clobbers D.
Lflow_new:
  mov A,[R+FL_COUNT]
  inc A
  cmp A,FLOW_VALUES
  jae Lflow_fail
  mov [R+FL_COUNT],A
  flow_value C,A
  pxor xmm0,xmm0
  movdqu [C],xmm0
  movdqu [C+16],xmm0
  movdqu [C+32],xmm0
  mov ecx,[R+FL_STAMP]
  mov [C+V_STAMP],ecx
  ret

// ZF = 0 if a slot of a running frame has value A. Clobbers B, D, T, xmm0, xmm1.
Lflow_used:
  lea B,[R+FL_SLOTS]
  jmp 1f
// ZF = 0 if a home has value A.
Lflow_kept:
  lea B,[R+FL_HOMES]
1:
  movd xmm0,eax
  pshuflw xmm0,xmm0,0
  pshufd xmm0,xmm0,0
  mov T,[R+FL_DEPTH]
  inc T
  shl T,3
2:
  movdqu xmm1,[B]
  pcmpeqw xmm1,xmm0
  pmovmskb ecx,xmm1
  test ecx,ecx
  jnz 3f
  add B,16
  dec T
  jnz 2b
3:
  ret

// Find the home of value A. Out: C = index over all frames, ZF = 1 if none.
// Clobbers B, D, T, xmm0, xmm1.
Lflow_home:
  call Lflow_kept
  jz 1f
  bsf ecx,ecx
  lea C,[B+D]
  sub C,R
  sub C,FL_HOMES
  shr C,1
  test SP,SP
1:
  ret
// In: C = slot index over all frames. Out: B = base register, C = displacement.
// Clobbers A, flags.
Lflow_place:
  mov A,C
  and C,63
  cmp C,FS_ACC
  jne 1f
  mov B,RG_SP
  xor C,C
  ret
1:
  shr A,6
  jnz 2f
  mov B,RG_K
  jmp 3f
2:
  shl A,FR_SHIFT
  mov A,[R+A+FL_FRAMES+FR_HOME]
  mov B,RG_SP
3:
  cmp C,FS_CONTEXT
  jae 4f
  neg C
  lea C,[A+C*8-8]
  ret
4:
  lea C,[A+C*8-FS_CONTEXT*8]
  ret

// Emit code that loads value A with its tag into register B. A register
// outside the pool or a new one. Emitted code may change flags.
Lflow_tagged:
  keep(E,F)
  keep(G,H)
  mov F,B
  mov G,A
  flow_value E,A
  test byte ptr [E+V_FLAGS],VF_CONST
  jz 1f
  mov A,F
  mov C,[E+V_CONST]
  call Lflow_const
  jmp 9f
1:
  movzx dh,byte ptr [E+V_REG]
  test H,H
  jz 3f
  dec H
  cmp byte ptr [E+V_RAW],0
  jne 2f
  cmp H,F
  je 9f
  flow_reg FX_LOAD,F,H
  jmp 9f
2:
  cmp byte ptr [E+V_TYPE],VT_BIGINT
  je Lflow_box
  cmp H,F
  je 1f
  flow_reg FX_LOAD,F,H
1:
  movzx edx,byte ptr [E+V_TYPE]
  lea D,[rip+Lflow_tags-4*VT_OBJECT]
  mov edx,[D+C*4]
  mov D,FX_OR
  mov A,F
  mov B,RG_S
  call Lflow_mem
  jmp 9f
3:
  movzx dh,byte ptr [E+V_XMM]
  test H,H
  jz 5f
  flow_reg FX_FROM_XMM,H,F
  test byte ptr [E+V_FLAGS],VF_NAN
  jz 9f
  flow_reg FX_UCOMISD,H,H
  mov word ptr [J],0x077b    // jnp
  add J,2
  flow_mem FX_LOAD,F,RG_S,JIT_AT_NAN
  jmp 9f
5:
  mov A,G
  call Lflow_home
  jz Lflow_fail
  call Lflow_place
  mov D,FX_LOAD
  mov A,F
  call Lflow_mem
Lflow_tagged_done:
9:
  take(G,H)
  take(E,F)
  ret
.p2align 2
Lflow_tags:
  .long JIT_TAGS,JIT_TAGS+8,JIT_TAGS+16
Lflow_bases:
  .long JIT_AT_OBJECT,JIT_AT_ARRAY,JIT_AT_FUNCTION

// Give register A back. The pool register keeps no value.
Lflow_drop:
  mov dword ptr [R+FL_REGS+A*4],0
  mov qword ptr [R+FL_EXIT],0
  ret

// Empty the home with index F over all frames. A value that is still used
// and has no other place gets a register. Clobbers all but F-H, K, J, P, R, S.
Lflow_vacate:
  keep(G,H)
  movzx eax,word ptr [R+FL_HOMES+F*2]
  test A,A
  jz 1f
  mov word ptr [R+FL_HOMES+F*2],0
  flow_value E,A
  test byte ptr [E+V_FLAGS],VF_CONST
  jnz 1f
  cmp word ptr [E+V_REG],0
  jne 1f
  cmp byte ptr [E+V_XMM],0
  jne 1f
  mov H,A
  call Lflow_used
  jz 1f
  mov A,H
  call Lflow_kept
  jnz 1f
  // Load it before it is lost.
  mov [R+FL_HOMES+F*2],xh
  call Lflow_gpr
  mov E,A
  mov B,A
  mov A,H
  call Lflow_tagged
  mov A,H
  mov C,E
  call Lflow_assign
  mov word ptr [R+FL_HOMES+F*2],0
1:
  take(G,H)
  ret

// Write value C to the home with index A over all frames. Emitted code uses A.
Lflow_store:
  keep(E,F)
  keep(G,H)
  mov F,A
  mov G,C
  // Another slot can still need the old contents.
  movzx eax,word ptr [R+FL_HOMES+F*2]
  cmp A,G
  je 9f
  call Lflow_vacate
  flow_value E,G
  movzx dh,byte ptr [E+V_XMM]
  test byte ptr [E+V_FLAGS],VF_NAN+VF_CONST
  jnz 2f
  cmp byte ptr [E+V_REG],0
  jne 2f
  test H,H
  jz 2f
  mov C,F
  call Lflow_place
  mov D,FX_STORESD
  jmp 4f
2:
  xor H,H
  movzx ecx,byte ptr [E+V_REG]
  test D,D
  jz 3f
  cmp byte ptr [E+V_RAW],0
  jne 3f
  lea H,[D-1]
  jmp 5f
3:
  mov A,G
  mov B,RG_A
  call Lflow_tagged
5:
  mov C,F
  call Lflow_place
  mov D,FX_STORE
4:
  mov A,H
  call Lflow_mem
  mov A,F
  and A,63
  cmp A,FS_ACC
  jne 6f
  // All frames share the home of the accumulator.
  .irp frame,0,1,2,3,4,5,6,7
    mov word ptr [R+FL_HOMES+\frame*FLOW_MAP+FS_ACC*2],0
  .endr
6:
  mov [R+FL_HOMES+F*2],xg
  mov qword ptr [R+FL_EXIT],0
9:
  take(G,H)
  take(E,F)
  ret

// Register C now holds value A with its tag. Clobbers D, T, flags.
Lflow_assign:
  flow_value T,A
  movzx ecx,byte ptr [T+V_REG]
  test D,D
  jz 1f
  mov dword ptr [R+FL_REGS+D*4-4],0
1:
  mov [R+FL_REGS+C*4],eax
  lea D,[C+1]
  mov [T+V_REG],cl
  mov byte ptr [T+V_RAW],0
  mov qword ptr [R+FL_EXIT],0
  ret

// Allocate a pool register. Values without a use give theirs back first, then
// the value with the oldest use goes to a home.
// Out: A = pinned register without a value
Lflow_gpr:
  keep(E,F)
  keep(G,H)
  lea E,[rip+Lflow_pool]
1:
  movzx eax,byte ptr [E]
  inc E
  test A,A
  jz 2f
  cmp dword ptr [R+FL_REGS+A*4],0
  jne 1b
  bt [R+FL_PIN],eax
  jc 1b
  jmp 8f
2:
  xor G,G
  mov F,-1
  lea E,[rip+Lflow_pool]
3:
  movzx dh,byte ptr [E]
  inc E
  test H,H
  jz 5f
  bt [R+FL_PIN],dh
  jc 3b
  mov eax,[R+FL_REGS+H*4]
  test A,A
  jz 3b
  call Lflow_used
  jnz 4f
  flow_value C,A
  mov byte ptr [C+V_REG],0
  mov A,H
  call Lflow_drop
  jmp 8f
4:
  flow_value C,A
  mov edx,[C+V_STAMP]
  cmp C,F
  jae 3b
  mov F,C
  mov G,H
  jmp 3b
5:
  test G,G
  jz Lflow_fail
  mov eax,[R+FL_REGS+G*4]
  mov H,A
  flow_value E,A
  test byte ptr [E+V_FLAGS],VF_CONST
  jnz 6f
  // The XMM register of a BigInt has only half of it.
  cmp byte ptr [E+V_TYPE],VT_BIGINT
  je 51f
  cmp byte ptr [E+V_XMM],0
  jne 6f
51:
  call Lflow_spill
6:
  call Lflow_unword
  mov byte ptr [E+V_REG],0
  mov A,G
  call Lflow_drop
8:
  bts [R+FL_PIN],eax
  take(G,H)
  take(E,F)
  ret
Lflow_pool:
  .byte 6,8,9,10,11,14,3,0
.p2align 2

// Make sure that value A, which has a slot, also has a home.
Lflow_spill:
  push A
  call Lflow_kept
  pop A
  jnz 1f
  push A
  call Lflow_used
  bsf ecx,ecx
  lea A,[B+D]
  sub A,R
  sub A,FL_SLOTS
  shr A,1
  pop C
  jmp Lflow_store
1:
  ret

// Out: A = pinned XMM register without a value
Lflow_xmm:
  keep(E,F)
  keep(G,H)
  mov A,1
1:
  cmp dword ptr [R+FL_XMMS+A*4],0
  jne 2f
  lea D,[A+16]
  bt [R+FL_PIN],ecx
  jnc 8f
2:
  inc A
  cmp A,13
  jbe 1b
  xor G,G
  mov F,-1
  mov H,1
3:
  lea D,[H+16]
  bt [R+FL_PIN],ecx
  jc 5f
  mov eax,[R+FL_XMMS+H*4]
  call Lflow_used
  jnz 4f
  flow_value C,A
  mov byte ptr [C+V_XMM],0
  mov A,H
  jmp 7f
4:
  flow_value C,A
  mov edx,[C+V_STAMP]
  cmp C,F
  jae 5f
  mov F,C
  mov G,H
5:
  inc H
  cmp H,13
  jbe 3b
  test G,G
  jz Lflow_fail
  mov eax,[R+FL_XMMS+G*4]
  flow_value E,A
  test byte ptr [E+V_FLAGS],VF_CONST
  jnz 6f
  cmp byte ptr [E+V_TYPE],VT_BIGINT
  je 51f
  cmp byte ptr [E+V_REG],0
  jne 6f
51:
  call Lflow_spill
6:
  call Lflow_unword
  mov byte ptr [E+V_XMM],0
  mov A,G
7:
  mov dword ptr [R+FL_XMMS+A*4],0
  mov qword ptr [R+FL_EXIT],0
8:
  lea D,[A+16]
  bts [R+FL_PIN],ecx
  take(G,H)
  take(E,F)
  ret

// Load value A into an XMM register after a check for a number.
// Out: A = pinned register
Lflow_number:
  keep(E,F)
  keep(G,H)
  mov G,A
  flow_value E,A
  mov eax,[R+FL_STAMP]
  mov [E+V_STAMP],eax
  cmp byte ptr [E+V_TYPE],VT_BIGINT
  je Lflow_bail
  movzx eax,byte ptr [E+V_XMM]
  test A,A
  jz 1f
  lea D,[A+16]
  bts [R+FL_PIN],ecx
  jmp 9f
1:
  movzx dh,byte ptr [E+V_TYPE]
  cmp H,VT_NUMBER
  ja Lflow_bail
  // Pin the source so that the allocation cannot evict it.
  movzx ecx,byte ptr [E+V_REG]
  test D,D
  jz 1f
  dec D
  bts [R+FL_PIN],ecx
1:
  call Lflow_xmm
  mov F,A
  test byte ptr [E+V_FLAGS],VF_CONST
  jz 2f
  cmp H,VT_NUMBER
  jne Lflow_bail
  mov C,[E+V_CONST]
  test C,C
  jnz 1f
  flow_reg FX_XORPD,F,F
  jmp 8f
1:
  mov A,RG_A
  call Lflow_const
  flow_reg FX_TO_XMM,F,RG_A
  jmp 8f
2:
  movzx eax,byte ptr [E+V_REG]
  test A,A
  jnz 4f
  cmp H,VT_NUMBER
  jne 3f
  mov A,G
  call Lflow_home
  jz Lflow_fail
  call Lflow_place
  mov D,FX_LOADSD
  mov A,F
  call Lflow_mem
  jmp 8f
3:
  mov A,G
  mov B,RG_A
  call Lflow_tagged
  mov eax,1
4:
  dec A
  push A
  cmp H,VT_NUMBER
  je 5f
  mov D,FX_CMP
  mov B,RG_S
  mov C,JIT_AT_TAG
  call Lflow_mem
  flow_guard CC_AE
5:
  pop B
  mov A,F
  mov D,FX_TO_XMM
  call Lflow_reg
8:
  mov byte ptr [E+V_TYPE],VT_NUMBER
  mov [E+V_XMM],wf
  mov [R+FL_XMMS+F*4],dg
  mov qword ptr [R+FL_EXIT],0
  mov A,F
9:
  take(G,H)
  take(E,F)
  ret

// Load the address of value A after a check for type C (VT_OBJECT, VT_ARRAY
// or VT_FUNCTION). Out: A = pinned register, D = record
Lflow_raw:
  keep(E,F)
  keep(G,H)
  mov G,A
  mov F,C
  flow_value E,A
  mov eax,[R+FL_STAMP]
  mov [E+V_STAMP],eax
  test byte ptr [E+V_FLAGS],VF_CONST
  jnz Lflow_bail
  movzx eax,byte ptr [E+V_REG]
  test A,A
  jz 1f
  dec A
  bts [R+FL_PIN],eax
1:
  movzx dh,byte ptr [E+V_TYPE]
  cmp H,VT_ANY
  je 2f
  cmp H,F
  jne Lflow_bail
  cmp byte ptr [E+V_REG],0
  je 2f
  cmp byte ptr [E+V_RAW],0
  jne 9f
2:
  call Lflow_gpr
  push A
  mov B,A
  mov A,G
  call Lflow_tagged
  lea D,[rip+Lflow_bases-4*VT_OBJECT]
  mov edx,[D+F*4]
  mov A,[SP]
  mov B,RG_S
  mov D,FX_SUB
  call Lflow_mem
  cmp H,VT_ANY
  jne 3f
  // cmp reg,SCRIPT_SIZE
  mov A,[SP]
  mov B,A
  shr B,3
  or B,0x48
  mov [J],sil
  mov byte ptr [J+1],0x81
  and A,7
  or A,0xf8
  mov [J+2],al
  mov dword ptr [J+3],SCRIPT_SIZE
  add J,7
  flow_guard CC_AE
3:
  mov D,FX_ADD
  mov A,[SP]
  mov B,RG_S
  call Lflow_reg
  mov A,G
  mov C,[SP]
  call Lflow_assign
  mov byte ptr [E+V_RAW],1
  mov [E+V_TYPE],wf
  pop A
9:
  mov D,E
  take(G,H)
  take(E,F)
  ret

// Out: A = id of a value in a new general register, C = record, B = register
Lflow_result:
  call Lflow_gpr
  push A
  call Lflow_new
  mov B,[SP]
  mov [R+FL_REGS+B*4],eax
  inc B
  mov [C+V_REG],sil
  pop B
  ret
// Out: A = id of a number in a new XMM register, C = record, B = register
Lflow_result_number:
  call Lflow_xmm
  push A
  call Lflow_new
  pop B
  mov [R+FL_XMMS+B*4],eax
  mov [C+V_XMM],sil
  mov byte ptr [C+V_TYPE],VT_NUMBER
  ret

// Slot index of the signed operand at K + B in A. Clobbers flags.
.macro flow_slot offset
  movsx A,word ptr [K+\offset]
  not A
  test A,A
  jns 991f
  neg A
  add A,FS_ACC
991:
.endm
// A = value of slot A in the current frame
Lflow_get:
  mov C,[R+FL_MAP]
  lea D,[C+A*2]
  movzx eax,word ptr [D]
  test A,A
  jnz 2f
  // The homes of the first frame are valid at entry.
  cmp qword ptr [R+FL_DEPTH],0
  jne Lflow_fail
  push D
  call Lflow_new
  pop D
  mov [D],ax
  mov [D+FLOW_TO_HOMES],ax
2:
  ret
// Set slot C of the current frame to value A
Lflow_put:
  mov D,[R+FL_MAP]
  mov [D+C*2],ax
  mov qword ptr [R+FL_EXIT],0
  ret

// Write live slots to their homes. In: C = live slots of the current frame
Lflow_sync:
  keep(E,F)
  keep(G,H)
  mov H,C
  mov G,[R+FL_DEPTH]
1:
  mov F,G
  shl F,6
2:
  test H,H
  jz 4f
  bsf A,H
  lea C,[H-1]
  and H,C
  add A,F
  movzx edx,word ptr [R+FL_SLOTS+A*2]
  test C,C
  jz 2b
  cmp dx,[R+FL_HOMES+A*2]
  je 2b
  call Lflow_store
  jmp 2b
4:
  dec G
  js 5f
  mov A,G
  shl A,FR_SHIFT
  mov H,[R+A+FL_FRAMES+FR_AFTER]
  jmp 1b
5:
  take(G,H)
  take(E,F)
  ret

// A call or an unknown store can change any object.
Lflow_forget:
  inc qword ptr [R+FL_ERA]
  mov A,[R+FL_COUNT]
  lea C,[R+FL_VALUES+V_SIZE]
1:
  test byte ptr [C+V_FLAGS],VF_CONST
  jnz 2f
  cmp byte ptr [C+V_TYPE],VT_FUNCTION
  je 2f
  and byte ptr [C+V_FLAGS],~VF_FACTS
2:
  add C,V_SIZE
  dec A
  jns 1b
  ret
// The registers lost their contents.
Lflow_clear:
  mov D,1
1:
  mov eax,[R+FL_REGS+D*4]
  test A,A
  jz 2f
  flow_value C,A
  mov byte ptr [C+V_REG],0
  mov dword ptr [R+FL_REGS+D*4],0
2:
  mov eax,[R+FL_XMMS+D*4]
  test A,A
  jz 3f
  flow_value C,A
  mov byte ptr [C+V_XMM],0
  mov dword ptr [R+FL_XMMS+D*4],0
3:
  inc D
  cmp D,16
  jb 1b
  mov qword ptr [R+FL_EXIT],0
  mov qword ptr [R+FL_PIN],0
  ret

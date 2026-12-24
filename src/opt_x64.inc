// Numeric SSA regions. Slot versions refer to nodes, not frame locations.
// Record the last use of each definition, including exit snapshots,
// then assign XMM registers to nonoverlapping intervals.
#define OPT_COUNT   0x100
#define OPT_ACC     0x108
#define OPT_LOOP    0x110
#define OPT_EXIT    0x118
#define OPT_EDGE    0x120
#define OPT_FIX     0x128
#define OPT_BACK    0x130
#define OPT_END     0x138
#define OPT_FIELDS  0x140
#define OPT_WRITTEN 0x148
#define OPT_COMMIT  OPT_WRITTEN // final field offset in a function
#define OPT_ARRAYS  0x150
#define OPT_BAILS   0x158
#define OPT_DISJOINT 0x160
#define OPT_STORE   0x168
#define OPT_ONE     0x170
#define OPT_SPILL   0x178
#define OPT_STREAMS 0x180
#define OPT_TEST    0x188
#define OPT_SHORT   OPT_TEST  // shared return of two comparisons in a leaf
#define OPT_TRIP    0x190
#define OPT_COUNTER 0x198
#define OPT_PENDING 0x1a0
#define OPT_EFFECT  OPT_PENDING // final named write in a function
#define OPT_ACCESSED 0x1a8
#define OPT_ARRAY   0x1b0  // up to eight array inputs
#define OPT_ARRAY2  (OPT_ARRAY+8)
#define OPT_INTS    0x1f0
#define OPT_PROP    124    // final four slots hold own fields
#define OPT_MAX     127
#define OPT_SLOT_COUNT 128
#define OPT_UNDEFINED 255  // slot has no numeric definition
#define OPT_LIVE_OUT 255   // interval crosses a latch or exit
#define OPT_XMM_LAST 14    // xmm0 and xmm15 are scratch
#define OPT_SPILL_BASE 16  // spill location = base + id
#define OPT_REGS    0x200  // node to XMM register or spill number + 16
#define OPT_THIS    0x280
#define OPT_RECEIVER 0x288 // frame offset of the guarded object
#define OPT_PARENT 0x290   // optional first field of a read-only chain
#define OPT_PARENT_ID 0x298
#define OPT_FIELD   0x2a0  // up to four own field cache sites
#define OPT_RESULT  0x2c0  // tagged result of a direct field read
#define OPT_INDEX   0x2c8  // a leaf getter's subscript, or 1 for length
#define OPT_HEAD    0x2d0  // first instruction after optional instrumentation
#define OPT_METHOD  0x2d8  // call site of a forwarding method
#define OPT_PRED    0x2e0  // comparison used as a value
#define OPT_TRUE    0x2e8  // selected own field
#define OPT_PINNED  0x2f0  // invariant numeric inputs
#define OPT_CALLS   0x2f8  // pure zero-argument calls on this
#define OPT_BUSY    0x380  // last use of each register
#define OPT_BITS    0x390  // leaf with int32 conversion guards
#define OPT_PROFILE 0x398  // baseline runs of the current arm
#define OPT_INT     0x300  // integer index register, bit 4 means after increment
#define OPT_SLOTS   0x400  // current slot versions
#define OPT_PHI     0x480  // versions at loop entry
#define OPT_SNAP    0x500  // versions at the exit branch
#define OPT_WORD    0x580  // bitwise results used only by other bit operations
#define OPT_PATCH   0x600
#define OPT_SITES   OPT_PATCH // up to four call nodes outside loops
#define OPT_NODES   0xa00
#define OPT_LIVE    0x1a00 // possible references outside the region
#define OPT_INTERVAL 0x1b00
#define OPT_VIEWS   1024   // data pointer and length on the native stack
#define OPT_WRITES  1152   // up to four pending address/value pairs
#define OPT_STACK   1216
#define OPT_RANGE   NODE_WRITTEN  // the preheader checked this indexed access

// Exits per OPT_LOOP_THRESHOLD iterations that still pay off. An exit costs
// about as much as six optimized iterations of a small loop save.
#define OPT_COLD_LIMIT (OPT_LOOP_THRESHOLD/6)

// Lopt_xmm takes (opcode << 8) | mandatory prefix in C.
#define SSE_MOVQ_FROM_XMM 0x7e66
#define SSE_MOVQ_TO_XMM   0x6e66
#define SSE_UCOMISD       0x2e66
#define SSE_MOVAPD        0x2866
#define SSE_MOVSD         0x10f2
#define SSE_CVTTSD2SI     0x2cf2
#define SSE_CVTSI2SD      0x2af2
#define SSE_PXOR          0xef66

#if OPT_PATCH+8*(OPT_MAX+1) > OPT_NODES || OPT_NODES+NODE_SIZE*(OPT_MAX+1) > OPT_LIVE || \
    OPT_LIVE+OPT_SLOT_COUNT > OPT_INTERVAL || OPT_INTERVAL+INTERVAL_SIZE*(OPT_MAX+1) > JIT_MAP
#error "x64 SSA tables exceed the JIT scratch area"
#endif

// Return the node in dst. Clobbers id and flags, preserves R.
.macro opt_address dst,id
  shl \id,NODE_SHIFT
  lea \dst,[R+OPT_NODES+\id]
.endm

// R = cleared arena. Append an FP node and return A = id, C = node.
// Clobbers flags. Keep op outside A and C. J, K, P and R stay live.
.macro opt_node op
  ssa_append A,C,\op
  mov byte ptr [C+NODE_REP],REP_FP
.endm

// T = local slot from the signed operand at K + offset. Only T and
// flags change. Reject special slots and the reserved field range.
.macro opt_slot offset
  movsx T,word ptr [K+\offset]
  neg T
  jz Ljit_fail
  cmp T,OPT_PROP
  jae Ljit_fail
.endm

// A tagged result lives on the guarded receiver (E) or in a parameter (K).
.macro opt_tagged node
  cmp byte ptr [\node+NODE_OP],SSAOP_PICK
  je 991f
  mov byte ptr [J-5],0x9d
991:
  mov eax,[\node+NODE_IMM]
  mov [J-4],eax
.endm

// End a template with a movabs and a jump.
#define OPT_JUMP_SIZE (JIT_MOV_SIZE+3)
.macro opt_jump_baseline
  mov H,JIT_IMM64
  jmp H
.endm
// After jit_template_end, patch the immediate after the two opcode bytes. Clobbers A.
.macro opt_fallback
  mov A,[R+JIT_SLOT]
  mov A,[A]
  mov [J-OPT_JUMP_SIZE+2],A
.endm

// A failed direct call returns to the caller's argument slots. With a
// complete frame the guard can jump to the retained baseline instead.
// Inside jit_template_begin/end only. Runtime mode != 0 returns A = 0. Otherwise
// H holds the jump target patched by opt_fallback.
.macro opt_miss mode=D
  test \mode,\mode
  jz 990f
  xor eax,eax
  ret
990:
  opt_jump_baseline
.endm

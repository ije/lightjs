// Node ids start at 1. Zero means no input. Nodes and intervals use the
// same id even when NODE_NEXT schedules nodes in a different order.
// Register aliases come from asm_arm64.inc and asm_x64.inc. Macros
// preserve registers outside their outputs and listed scratch sets.
#define NODE_SHIFT    5
#define NODE_SIZE     (1 << NODE_SHIFT)
#define NODE_OP       0
#define NODE_REP      1
#define NODE_FLAGS    2
#define NODE_REG      3
#define NODE_A        4
#define NODE_B        8
#define NODE_C        12
#define NODE_IMM      16
// Upper word of NODE_IMM. ARM64 uses it for a checked index id and signed
// 16-bit offset or an SSAOP_BOOL edge. x64 uses it for a branch or bitwise flags.
#define NODE_BASE     20
#define NODE_SNAP     24
#define NODE_NEXT     28
#define INTERVAL_SHIFT    4
#define INTERVAL_SIZE     (1 << INTERVAL_SHIFT)
#define INTERVAL_END      0
#define INTERVAL_MOVE     4
#define INTERVAL_SPILL    8
#define INTERVAL_POS      12
#define REP_TAG      0
#define REP_INT      1
#define REP_FP       2
#define REP_RAW      3
#define REP_NONE     4
#define REP_WIDE     5   // exact integer sum, at most 53 bits
#define NODE_PRE      1
#define NODE_PHI      2
#define NODE_NUM      4
#define NODE_INDEX    8
#define NODE_LOW      16
#define NODE_FULL     32
#define NODE_CHECKED  64
#define NODE_WRITTEN  128
#define NODE_SMALL    128   // unsigned 15-bit factor on integer nodes
#define SSAOP_SLOT     208
#define SSAOP_CONST    209
#define SSAOP_OBJECT   210
#define SSAOP_ARRAY    211
#define SSAOP_LENGTH   212
#define SSAOP_DATA     213
#define SSAOP_LABEL    214
#define SSAOP_JUMP     215
#define SSAOP_TARGET   216
#define SSAOP_THIS     217
#define SSAOP_CACHED   218
#define SSAOP_SELECT   219
#define SSAOP_CASE     220
#define SSAOP_EDGE     221
#define SSAOP_JOIN     222
#define SSAOP_ARG      223
#define SSAOP_UNBOX    224
#define SSAOP_SUM3     225
#define SSAOP_ELSE     226
#define SSAOP_DYNOBJ   227
#define SSAOP_BOOL     228   // numeric comparison used as a value
#define SSAOP_PICK     229   // own field of two to four receiver shapes
#define SSAOP_CHAIN    230
#define SSAOP_NIL      231
#define SSAOP_COND     232
#define SSAOP_SKIP     233
#define SSAOP_MEETUP   234
#define SSAOP_DEFAULT  235   // falsy numeric argument becomes +0
#define SSAOP_FILTER   236   // skip a conditional effect for equal objects
#define SSAOP_DISJOINT 237   // resizing this array cannot change another's length
#define SSAOP_CTOR     238   // check a learned constructor before the loop
#define SSAOP_INIT     239   // store to a fresh object
#define SSAOP_BUILTIN  240   // guard the resolved callee, including aliases
#define SSAOP_INTRINSIC 241  // native operation without a call frame
#define SSAOP_SHAPES   242   // guarded receiver for fields with a common offset
#define SSAOP_DISPATCH 243   // polymorphic lookup with prototype guards
#define SSAOP_AT       244   // checked element of a changing array
#define SSAOP_LEAVE    245   // resume a cold arm in the interpreter
#define SSAOP_APPEND   246   // indexed store at a dense array's current length
#define SSAOP_INNER    247   // loop header in an inlinee
#define SSAOP_REPEAT   248   // latch and continuation of that loop
#define SSAOP_ROOT     249   // sloppy receiver of a direct call
#define SSAOP_EQUAL    250   // strict comparison used as a value
#define SSAOP_INT_BOOL 251   // numeric comparison masked with 1
#define SSAOP_FRESH_PROTO 252 // check the prototype of a virtual instance
#define SSAOP_FSELECT 253   // compare A and B, select B or C
#define SSAOP_SCOPE   254   // context at a depth from closure A or the frame
#if OP_UNOPTIMIZED > SSAOP_SLOT
#error "VM bytecodes overlap optimizer operations"
#endif

// NODE_IMM of SSAOP_LEAVE. Frequent exits retire the code. New feedback
// at the instruction is worth another build, an unknown form is not.
#define LEAVE_FEEDBACK 1
#define LEAVE_FORM     2

// Only dst and x64 flags change. Keep dst distinct from base on x64.
.macro ssa_address dst,base,id,shift=NODE_SHIFT
#ifdef __aarch64__
  add \dst,\base,\id,lsl \shift
#else
  mov \dst,\id
  shlq(\dst,\shift)
  plus(\dst,\base)
#endif
.endm

.macro ssa_interval dst,table,id
  ssa_address \dst,\table,\id,INTERVAL_SHIFT
.endm

// Clear op, inputs and snapshot. Keep node, NODE_NEXT and the payload.
// Clobbers A. REP_NONE occupies the second byte of the header.
.macro ssa_drop node
  imm(A,REP_NONE<<8)
  st32(a,\node,NODE_OP)
  imm(A,0)
  st32(a,\node,NODE_A)
  st(A,\node,NODE_B)
  st32(a,\node,NODE_SNAP)
.endm

// Add flags to a definition. Scratch G, H and x64 flags.
.macro ssa_mark base,id,flags
  ssa_address G,\base,\id
  byte(h,G,NODE_FLAGS)
  bits(H,\flags)
  put(h,G,NODE_FLAGS)
.endm

.macro ssa_mark_pair base,lhs,rhs,flags
  ssa_mark \base,\lhs,\flags
  ssa_mark \base,\rhs,\flags
.endm

// Compare the number in A with its signed 32-bit round trip. A bit
// comparison keeps negative zero, infinities and NaNs out of this form.
// Keeps A. EQ means exact, with the int32 in w1/esi. Scratch C and d0/xmm0.
.macro ssa_int32
#ifdef __aarch64__
  fmov d0,A
  fcvtzs w1,d0
  scvtf d0,w1
  fmov C,d0
#else
  movq xmm0,A
  cvttsd2si esi,xmm0
  cvtsi2sd xmm0,esi
  movq C,xmm0
#endif
  cmp A,C
.endm

// The three opcode tests below change only flags. JmpIfFalse falls through.
.macro ssa_branch on_true,other,op:vararg
  cmp \op,OP_JmpIfTrue
  eq \on_true
  cmp \op,OP_JmpIfFalse
  ne \other
.endm

// Strict and ordinary writes share the same guarded element store.
.macro ssa_keyed_store op,target
  cmp \op,OP_SetKeyed
  eq \target
  cmp \op,OP_SetKeyedStrict
  eq \target
.endm

// Match normalized element loads and stores in SSA.
.macro ssa_element op,target
  cmp \op,OP_GetKeyed
  eq \target
  cmp \op,OP_SetKeyed
  eq \target
.endm

#define SSA_TYPED_KINDS (OP_SetTyped-OP_GetTyped)
#define SSA_UINT8_CLAMPED 3

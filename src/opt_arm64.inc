// The optimizer uses the baseline's bytecode analysis, arena and linker.
// Each region has one entry, a preheader and a straight-line body. A branch
// out of the region resumes in the interpreter at its taken destination.
// CTX (x20) owns the arena. x26 and x27 index nodes and intervals by id.
// During construction STA (x19) maps slots to ids, BCP (x23) points at
// bytecode and w24 holds the accumulator id. See Lopt_lower for emission.
#define OPT_COUNT    0x1010
#define OPT_SNAPSHOT 0x1018
#define OPT_LOOP     0x1020  // 0 function, 1 OSR loop, 2 function with a final loop
#define OPT_HEAD     0x1028
#define OPT_BODY     0x1030
#define OPT_EXTRA    0x1038
#define OPT_SPILLS   0x1040
#define OPT_SAVED    0x1048
#define OPT_TRIP     0x1050
#define OPT_TEST     0x1058
#define OPT_RESTART  0x1060
#define OPT_DEC      0x1068
#define OPT_DEPTH    0x1070
#define OPT_DESC     0x1078
#define OPT_NREGS    0x1080
#define OPT_MEMORY   0x1088   // 1 prototype reads, 2 field writes
#define OPT_MCALL    0x1090  // polymorphic call with evaluated arguments
#define OPT_CALLBASE 0x1098  // stack slots for registers live across a call
#define OPT_MASKS    0x1e10  // call masks, field latches or invariant use counts
#define OPT_GP_COUNT 12      // x0-x11 in mutable regions
#define OPT_NGLOBALS 0x10a0
#define OPT_UNDEFINED 0x10a8  // protect the permanent global binding
#define OPT_GLOBALS  0x3700  // pairs of slot and guarded value
#define OPT_RECORD   0x10b0
#define OPT_LEFT     0x10b8
#define OPT_RESULT   0x10c0
#define OPT_RECV     0x10c8  // receiver node, then the prototype miss branch
#define OPT_RAW      0x10d0  // case receiver node, then its register during lowering
#define OPT_NMISS    0x10d8
#define OPT_MISSES   0x6000  // unresolved conditional jumps, outermost first
#define OPT_NEDGES   0x10e0
#define OPT_WRITTEN  0x10e8  // conservative mask of outer homes written by snapshots
#define OPT_EDGES    0x5000
#define OPT_TAIL     0x3320  // branch from the first receiver case
#define OPT_GETTER   0x10f0  // key index + 1 and last node of a zero-argument dispatch
#define OPT_REGS     0x1100
#define OPT_BLAME    0x1e00
#define OPT_AREA     0x3000  // outgoing frame including arguments
#define OPT_ADDING   0x3008  // a mixed store may change the receiver shape
#define OPT_CALL_MAP 0x1e08  // last call before each scheduled instruction
#define OPT_KEYS     0x8000  // property names by SSA value, or the source of inlined arithmetic
#define OPT_REUSED   0x3010
#define OPT_FRAME    0x3018
#define OPT_BRANCH   0x3020
#define OPT_SPLIT    0x3028
#define OPT_PLACES   0x3f00  // by node: the offset of its instruction and its frame, see JIT_LOG
#define OPT_CHAIN    0x3f10  // the frame at each depth
#define OPT_CHAIN_MAX 32
#define OPT_DIAMOND  0x3030
#define OPT_ENV      0x3038  // captured reads or local context stores
#define OPT_POLY     0x3040  // result shared by the receiver cases
#define OPT_NEXTCASE 0x3048
#define OPT_BEGIN    0x3050  // restart before the method lookup
#define OPT_STORES   0x3058
#define OPT_SHORT    0x3060  // value returned by a short-circuit edge
#define OPT_MUTABLE  0x3068  // calls and field writes prevent loop hoisting
#define OPT_ARMS     0x3070  // slot map at a conditional effect
#define OPT_SECOND   0x3078  // start of its second arm
#define OPT_MEET     0x3080  // both arms rejoin at the loop latch
#define OPT_PATCH    0x3088
#define OPT_PREPARED  0x3090  // node sharing a guard or load with the previous one
#define OPT_PATCH2   0x3098  // short-circuit edge into the second arm
#define OPT_RESIZE   0x30a0  // bit 0 push/pop, bit 1 invariant dense array length
#define OPT_FILTER_PC 0x30a8 // second jump in a short-circuit filter
#define OPT_ELEMENTS 0x30b0  // common dense element form of this loop
#define OPT_LIVE     0x30b8  // list of live sets of inlined functions
#define OPT_LIVESETS 0x30c0  // those of the most recent one with internal branches
#define LIVE_NEXT    0
#define LIVE_DESC    8
#define LIVE_WORDS   16      // per set, then the sets
#define LIVE_BYTES   32
#define OPT_LEAVING  0x3f08  // last comparison before an arm that always leaves
#define OPT_CONTEXT  0x30c8  // calls and writes can change captured bindings
#define OPT_DEBUGGED 0x3390  // snapshot of the last OP_Debug
#define OPT_BINDINGS 0x30f0  // hoist globals in a loop with no remaining calls
#define OPT_DICTIONARY 0x30f8 // hoisted dictionary load, negated after a store
#define DIAMOND_PARENT   0
#define DIAMOND_ELSE     8
#define DIAMOND_JOIN     16
#define DIAMOND_MERGE    24
#define DIAMOND_ARM      32
#define DIAMOND_DEPTH    40
#define DIAMOND_EDGE     48
#define DIAMOND_LIVE     56
#define DIAMOND_TESTS    64       // extra branches to the same arm
#define DIAMOND_STATE    72
#define DIAMOND_PHIS     8
#define EXIT_COUNTED 16
#define EXIT_EXPIRED 18
#define EXIT_LEAVING 20       // at a branch to an arm that always leaves
// NODE_IMM of SSAOP_EQUAL: bit 0 negates, bit 1 compares with the tag above.
#define EQUAL_NULLISH 16      // == null
#define EQUAL_LOOSE   32
#define LAST_SIMPLE_CONSTANT 255  // undefined, null, true and false lie below Tag plus this
#define EQUAL_ORDER   64      // a relational operator on strings, OP_TestLt plus bits 8 and 9
#define ORDER_OP_SHIFT 8
#define TEXT_ELEMENT (1<<32)  // in NODE_IMM of a read of a unit: count its exits
// NODE_IMM of SSAOP_NIL for a jump that keeps the value. Bit 0 is set if it
// jumps for null and undefined. Otherwise bit 1 selects one tag.
#define NIL_KEEP      16
#define NUMERIC_WORD  1       // NODE_IMM of OP_ToNumeric: leave unless the number A is an int32
#define TDZ_NULLISH   1       // NODE_IMM of OP_TDZ: guard against null and undefined
#define TDZ_DECLARED  2       // or against anything but undefined, for an object of eval
#define OPT_LIMIT    0x1e18
#define OPT_FORK     0x1e20  // first node that can start an arm or inner loop
#define OPT_USES     0x1e30  // node in each of x0-x11, then the last real use by id
#define USES_FIRST   48
#define INTERVAL_HOME 31      // bit of INTERVAL_SPILL: a register and a stack home
#define OPT_CELLS    0x1e28  // a byte per guard, set if its receiver is a known object
// NODE_REG values above the physical register banks. Keep the two
// rematerialized forms adjacent for the range check in Lopt_lower.
#define NODE_REG_TAG  253      // reload a tagged constant or slot
#define NODE_REG_INT  254      // integer literal
#define NODE_REG_SPILL 255     // stack offset in INTERVAL_SPILL
#define REP_CURSOR   6        // integer index in a post-indexed address register
#define OPT_SUM_LEVELS 20      // sums of sums that stay exact below 2^53
#define JS_WORD_BIAS (1<<31)   // x + bias < 2^33 for signed and unsigned words
#define NODE_UNSIGNED 128      // compare low words as unsigned
#define OPT_VIEW     10       // typed length before the first element access
#define OPT_MIXED    16       // checked view also accepts dense array elements

// The node types that can start an arm or inner loop, relative to SSAOP_SLOT.
#define OPT_FORK_BIT(op) (1<<(op-SSAOP_SLOT))
#define OPT_FORKS    (OPT_FORK_BIT(SSAOP_SELECT)|OPT_FORK_BIT(SSAOP_CASE)|OPT_FORK_BIT(SSAOP_COND)|OPT_FORK_BIT(SSAOP_FILTER)|OPT_FORK_BIT(SSAOP_DISPATCH)|OPT_FORK_BIT(SSAOP_INNER))
#define OPT_CASES    0x3600  // four method records, coldest first
#define OPT_HAS      0x35f8  // receiver of `key in receiver` while its element is read
#define OPT_AT       0x3528  // set while the element of array.at(index) is read from OPT_HAS
#define AT_ELEMENT    1
#define AT_STEP       2      // for a step of an iterator, with the length first
#define AT_STEP_KIND  8      // kind of the elements of a typed array in such a step
#define OPEN_KIND     1      // NODE_IMM of OP_IterOpen from here on: only check the kind of a record,
#define OPEN_TABLE    256    // or for an iterator of a map or set with the kind in the low byte
#define ARRAY_AT      9      // of ArrayMethods and TypedMethods
// NODE_IMM of SSAOP_AT: the kind of the elements, the id of an index that an
// earlier access has checked (NODE_BASE) and these fields above it.
#define AT_CHECKED_BITS 28
#define AT_ORDER      60     // bytes of a DataView: 1 is little and 2 big endian
#define AT_ORDER_BITS 2
#define AT_RELATIVE   62     // a negative index counts from the end
#define AT_WORD       10     // kinds of a BigInt64Array and, one higher, a BigUint64Array
#define AT_LENGTH_SHIFT 32   // node of a negative index, for which the length is read first
#define OPT_FIELDS   0x3400  // one value per inline field while building New
#define OPT_ALLOCS   0x30d0  // most recent allocation
#define OPT_COPY     0x30d8  // load in a forward typed array copy
#define OPT_RETRY    0x30e0  // built again: 1 for mutable fields, or the last call in OPT_SITES
#define OPT_CHILD    0x30e8  // single-latch loop in an inlined method
#define LOOP_START    0
#define LOOP_LATCH    8
#define LOOP_LEVEL    16
#define LOOP_HEADER   24
#define LOOP_PHIS     32       // installed OSR entry until the header is built
#define LOOP_EXIT     40
#define LOOP_NEXT     48       // where a loop over an iterator continues, or 0 behind the latch
#define LOOP_BYTES    64
#define OPT_NESTED   0x3358
#define OPT_STACK    0x3360  // bytes reserved below the incoming stack pointer
#define OPT_NSHAPES  0x3368
#define OPT_SHAPES_AT 0x3370  // four constants held in free registers across a loop
#define OPT_ARGS     0x33a0  // inline depth of a function that reads its arguments
#define OPT_ARGV     0x33a8  // their ids in the caller's slot map
#define OPT_ARGC     0x33b0
#define OPT_ARGS_END 0x33b8  // result of the final call
#define OPT_ARGS_TRIPS 0x33c0
#define OPT_NOARGS   0x33c8  // keep those calls out of line in this build
#define OPT_MAX_ARGS 8
#define OPT_STRAIGHT 0x3398  // bit 0: keep branches inside their joins, bit 1: the numeric tier is next
#define OPT_HEADER   0x33d0  // bytecode address of the last loop header of a function
#define OPT_COLD     0x33d8  // header of a loop to leave in its first iteration, it has no feedback yet
#define OPT_FRESH    0x33e8  // object and undefined for a constructor to inline
#define OPT_ACCESS   0x33f0  // getter to inline once its lookup is in the graph
#define OPT_NODEFER  0x33f8  // objects of constructors have to be real in this build
#define OPT_DEFER    0x3500  // record of the innermost constructor whose object waits
#define OPT_SCOPED   0x3508  // what the callee to inline does with contexts
#define SCOPED_FACTORY 1     // it makes some and has no other effect
#define SCOPED_KNOWN   2     // it is a closure of this region
#define OPT_HANDLED  0x3510  // a node can throw to a handler of this function
#define OPT_JOINED   0x3518  // list of layouts whose fact this code can change, -1 for all
#define OPT_BIGINTS  0x35f0  // 1 if there are nodes for BigInts, then what is known about each node, see opt_bigint_forms
#define OPT_PROOF    0x3520  // recursion depth of Lopt_proven
#define OPT_SITES    0x33e0  // list of address, next and length: calls to keep out of line
// The record of such a constructor, see opt_defer_arm64.inc.
#define CONTEXT_SLOTS_SHIFT 48  // slots of a NewContext node, above the address of its parent
#define DEFER_THIS     0     // node that stands for the object
#define DEFER_KIND     8     // shape of the fields so far
#define DEFER_SNAPSHOT 16    // exit in front of the New
#define DEFER_PLAN     24
#define DEFER_COUNT    32
#define DEFER_OUTER    40    // record of an enclosing constructor
#define DEFER_DEPTH    48
#define DEFER_DIAMOND  56    // OPT_DIAMOND, OPT_ARMS and OPT_BRANCH at the start
#define DEFER_ARMS     64
#define DEFER_BRANCH   72
#define DEFER_STORES   80    // list of next, context and offset: slots that get the object
#define DEFER_CONTEXT  88    // node of the context that the constructor has made, or 0
#define DEFER_BYTES    96
#define CONTEXT_CELL  31      // bit in NODE_IMM of a context access: the slot has a cell with the value
#define CONTEXT_MAX_SLOTS 32
#define DEFER_CHAIN    8     // most prototypes below Object.prototype
#define DEFER_REGS     64
#define OPT_MAX_SITES 6
#define OPT_RETURNS  0x3340  // result phi for each of six inline depths

// The record of a call or accessor with an arm per receiver. Calls have the
// fields up to ARM_CALLEE.
#define ARM_SITE      0     // address of the instruction and its inline depth
#define ARM_CASE      16    // place in OPT_CASES and the start of that list
#define ARM_SELECT    32
#define ARM_RECEIVER  40
#define ARM_SNAPSHOT  48
#define ARM_CALLEE    56    // ids of the function and the receiver
#define ARM_VALUE     68    // id of the value to store, the first argument
#define ARM_GUARD     72    // id of the case node
#define ARM_WAY       80    // case with the function
#define ARM_BYTES     96

// A snapshot is an arena offset. Header: resume position, entry count.
// The preceding word bounds the stores visible at this checkpoint.
// Each entry: slot (u16), kind (u16), payload (u32). Unchanged homes are
// implicit. Nested frames and virtual objects use an arena offset payload.
#define SNAP_VALUE    0
#define SNAP_FRAME    1
#define SNAP_OBJECT   2
#define SNAP_PC       0
#define SNAP_COUNT    4
#define SNAP_ENTRIES  8

// dst = &nodes[idx]. Allows dst == idx. Preserves flags and x26.
.macro opt_node dst,idx
  ssa_address \dst,x26,\idx
.endm
// Keep common reads on one straight-line path.
.macro opt_scan_end op,tmp,end
  cmp \op,OP_Call
  b.EQ \end
  // A short-circuit predicate skips the final operand on one edge.
  cmp \op,SSAOP_BOOL
  b.NE 981f
  ldr \tmp,[x5,NODE_BASE]
  cbnz \tmp,\end
981:
  cmp \op,SSAOP_EDGE
  b.EQ \end
  cmp \op,SSAOP_JOIN
  b.EQ \end
  cmp \op,SSAOP_ELSE
  b.EQ \end
  cmp \op,SSAOP_SKIP
  b.EQ \end
  cmp \op,SSAOP_MEETUP
  b.EQ \end
  sub \tmp,\op,SSAOP_INNER
  cmp \tmp,1
  b.LS \end
.endm
// Go to target if code that runs again makes the object or context x\id anew,
// so that no write to it has to keep an exit from going back that far.
.macro opt_restart_keeps id,tmp,target
  ldr \tmp,[CTX,OPT_RESTART]
  cbz \tmp,981f
  add \tmp,CTX,\tmp
  ldur \tmp,[\tmp,-8]
  cmp \id,\tmp
  b.HI \target
981:
.endm
// Record a use that is not only a snapshot. Clobbers x5.
.macro opt_real_use id,pos
  ldr x5,[CTX,OPT_USES]
  add x5,x5,\id,lsl 2
  str \pos,[x5,USES_FIRST]
.endm
.macro opt_mark idx,bits
  ssa_mark x26,\idx,\bits
.endm

// x\dst = size of the call or accessor at pc. Clobbers x\tmp and flags.
.macro opt_call_size dst,pc,tmp
  ldrh w\dst,[\pc]
  sub w\dst,w\dst,OP_GetNamed
  cmp w\dst,OP_SetNamed-OP_GetNamed
  mov w\dst,14
  mov w\tmp,IC_SET+2
  csel w\dst,w\tmp,w\dst,EQ
  mov w\tmp,IC_GET+2
  csel w\dst,w\tmp,w\dst,LO
.endm

// EQ if the instruction at pc calls its function through f.call.
// Clobbers register number tmp and flags.
.macro opt_forwarded pc,tmp
  ldur x\tmp,[\pc,6]
  sub x\tmp,x\tmp,JS_TAG
  cmp x\tmp,NativeCall
  ldrh w\tmp,[\pc]
  sub w\tmp,w\tmp,OP_Call
  ccmp w\tmp,0,0,EQ
.endm

// EQ if the GetNamed at BCP reads a property of super.
.macro opt_super_site t1,t2
  ldr \t2,[CTX,OPT_DESC]
  ldrsh \t1,[BCP,2]
  ldr \t2,[\t2,FNDESC_CONSTS]
  ldr \t2,[\t2,CODE_HDR_HOME]
  cmp \t2,\t1,sxtw
.endm

// Follow the path where an object passed to ! is truthy. Its kind
// check in the preheader must prove that choice before we emit code.
.macro opt_skip_not pc,op,tmp,fail
  ldrh \op,[\pc]
  ssa_branch 971f,972f,\op
  ldrsw \tmp,[\pc,2]
  tbnz \tmp,63,\fail
  add \pc,\pc,\tmp,lsl 1
971:
  add \pc,\pc,6
972:
.endm

// Apart from a short-circuit return, both arms in a whole function
// must lead directly to the same Return instruction.
.macro opt_return_arms dest,tmp,op,end,fail
  ldurh \op,[\dest,-6]
  cmp \op,OP_Jmp
  b.NE \fail
  ldur \op,[\dest,-4]
  add \tmp,\dest,\tmp,lsl 1
  cmp \tmp,\end
  b.HS \fail
  // A nested conditional needs a separate merge for its result. So does
  // an arm with a call or a keyed store, which cannot run twice.
  add x0,BCP,10
  ldr x1,[CTX,JIT_OPLEN]
970:
  cmp x0,\tmp
  b.HS 971f
  ldrh w2,[x0],2
  sub w3,w2,OP_JmpIfTrue
  cmp w3,1
  b.LS \fail
  cmp w2,OP_GetNamed
  b.NE 972f
  ldr x3,[x0,24]
  cbnz x3,\fail
972:
  cmp w2,OP_Call
  mov w3,OP_SetKeyed
  ccmp w2,w3,4,NE
  b.EQ \fail
  ldrb w2,[x1,x2]
  add x0,x0,x2
  b 970b
971:
  ldrh \op,[\tmp]
  cmp \op,OP_Return
  b.NE \fail
.endm

// EQ if this instruction only loads a value. A mark there comes from a guard
// that was hoisted to it.
.macro opt_no_guess op,tmp
  sub \tmp,\op,OP_LdaUndefined
  cmp \tmp,OP_Mov-OP_LdaUndefined
  mov \tmp,OP_Undefs
  ccmp \op,\tmp,4,HI
  mov \tmp,OP_LdaContext
  ccmp \op,\tmp,4,NE
.endm

// Set LS if NODE_IMM of a SSAOP_AT has the kind AT_WORD or AT_WORD+1.
.macro opt_word_kind imm,tmp
  sub \tmp,\imm,AT_WORD
  cmp \tmp,1
.endm

// Set EQ for an operator with one operand that has no Any form.
.macro opt_unary_operator op,tmp
  sub \tmp,\op,OP_Inc
  cmp \tmp,OP_Neg-OP_Inc
  mov \tmp,OP_ToNumeric
  ccmp \op,\tmp,4,HI
.endm

#define OPT_MAX_CODE 24576   // bytecode of a whole function

// x0 = first opcode, x1 = function end or JmpLoop. Returns w0 = 1
// if the region can be polled, w9 = 1 if it has calls and no global stores.
// Keeps x1 and CTX. Scratch x2-x10, x12 and flags.
Ljit_candidate:
  mov x12,x30
  // Only OSR loops have space for a wider graph.
  mov w10,0
  ldr x2,[CTX,JIT_END]
  cmp x1,x2
  b.NE 12f
  sub x2,x1,x0
  cmp x2,OPT_MAX_CODE
  b.HI Ljit_candidate_reject
  cmp x2,4096
  b.LS 13f
  mov x9,x0
  mov x10,x1
  bl Lnum_scan
  cbnz w0,Ljit_candidate_reject
  mov x0,x9
  mov x1,x10
  mov w10,0
  sub x2,x1,x0
13:
  // The optimized loop may have used the new cache cases already.
  ldr x2,[CTX,JIT_LOOPS]
  cbz x2,11f
  ldr x2,[x2,JIT_MARK_END]
  add x2,x2,x0
  ldur x2,[x2,10]
  cmp x2,0
  cset w10,NE
  b 11f
12:
  ldr x2,[CTX,JIT_CODE]
  sub x3,x0,x2
  ldr x2,[CTX,JIT_TARGETS]
  add x2,x2,x3,lsl 2
  ldr x2,[x2]
  cbz x2,10f
  ldr x2,[x2,JIT_MARK_NEXT]
  cbz x2,10f
  ldr x2,[x2,JIT_MARK_POS]
  cmp x2,x3
  cset w10,HI
10:
  sub x2,x1,x0
  cmp x2,24576
  b.HI Ljit_candidate_reject
  cbnz w10,11f
  cmp x2,8192
  b.HI Ljit_candidate_reject
11:
  ldr x2,[CTX,JIT_NREGS]
  cmp x2,128
  b.HI Ljit_candidate_reject
  ldr x2,[CTX,JIT_OPLEN]
  ldr x5,[CTX,JIT_DESC]
  ldr x5,[x5,FNDESC_CONSTS]
  ldr x5,[x5,CODE_HDR_NOSPEC]
  ldr x6,[CTX,JIT_CODE]
  mov x8,x0
  mov w9,0
Ljit_candidate_scan:
  cmp x0,x1
  b.HS Ljit_candidate_accept
  ldrh w3,[x0]
  cbz x5,3f
  // Match the arithmetic, string and polymorphic retries in Lopt_bytecode.
  sub x7,x0,x6
  lsr x4,x7,4
  lsl x4,x4,1
  ldrb w4,[x5,x4]
  ubfx x7,x7,1,3
  lsr w4,w4,w7
  tbz w4,0,3f
  cmp x0,x6
  b.EQ Ljit_candidate_reject
  // The guards of a loop failed before it. The builder does not hoist them.
  opt_no_guess w3,w4
  b.EQ 3f
  sub w4,w3,OP_AddAny
  cmp w4,OP_TestNeAny-OP_AddAny
  b.LS 3f
  sub w4,w3,OP_BitOrAny
  cmp w4,OP_ShrAny-OP_BitOrAny
  b.LS 3f
  sub w4,w3,OP_GetTyped
  cmp w4,5
  b.LS 3f
  sub w4,w3,OP_Add
  cmp w4,OP_Mul-OP_Add
  b.LS 3f
  // Operators that saw a BigInt.
  opt_unary_operator w3,w4
  mov w4,OP_Mod
  ccmp w3,w4,4,NE
  b.NE 31f
  sub x7,x0,x6
  lsr x4,x7,4
  lsl x4,x4,1
  add x4,x4,1
  ldrb w4,[x5,x4]
  ubfx x7,x7,1,3
  lsr w4,w4,w7
  tbnz w4,0,3f
31:
  // A call whose inlined body left stays out of line.
  cmp w3,OP_Call
  mov w7,OP_GetNamed
  ccmp w3,w7,4,NE
  mov w7,OP_Unary
  ccmp w3,w7,4,NE
  b.EQ 3f
  // These have no better code in the baseline.
  cmp w3,OP_JmpIfNullish
  b.EQ 3f
  cmp w3,OP_GetKeyed
  mov w7,OP_GetText
  ccmp w3,w7,4,NE
  mov w7,OP_SetKeyed
  ccmp w3,w7,4,NE
  mov w7,OP_GetNamedMega
  ccmp w3,w7,4,NE
  mov w7,OP_SetNamed
  ccmp w3,w7,4,NE
  b.EQ 3f
  cmp w3,OP_GetArrayLength
  b.EQ 3f
  cbnz w10,72f
  cmp w3,OP_SetNamedPoly
  b.NE 73f
  ldur w4,[x0,6]
  ldur w7,[x0,IC_SET_TRIED+2]
  b 74f
73:
  cmp w3,OP_GetNamedPoly
  b.NE Ljit_candidate_reject
  ldur x4,[x0,42]
  ldr x7,[x4,IC_POLY_TRIED]
  ldr x4,[x4]
74:
  add x4,x4,TRIED_LIMIT
  cmp x4,x7
  b.EQ Ljit_candidate_reject
  b 3f
72:
  cmp w3,OP_SetNamedPoly
  mov w7,OP_GetNamedPoly
  ccmp w3,w7,4,NE
  b.NE Ljit_candidate_reject
3:
  // Only the jump over the slow path can run in a region.
  cmp w3,OP_JmpArrays
  mov w7,OP_JmpFused
  ccmp w3,w7,4,NE
  b.NE 33f
  ldrsw x4,[x0,2]
  add x0,x0,x4,lsl 1
  add x0,x0,6
  b Ljit_candidate_scan
33:
  // The code between an IterNext and the body calls a next method.
  cmp w3,OP_IterNext
  b.NE 34f
  ldr x4,[x0,STEP_CALL]
  cbnz x4,Ljit_candidate_reject
  ldrsw x4,[x0,STEP_JUMP]
  add x0,x0,x4,lsl 1
  add x0,x0,STEP_JUMP+4
  b Ljit_candidate_scan
34:
  bl Lopt_supported
  cbnz w4,4f
  // An arm can leave the region at an unknown instruction.
  cmp x0,x8
  b.HS Ljit_candidate_reject
  add x0,x0,2
  b Ljit_candidate_next
4:
  add x0,x0,2
  cmp w3,OP_Not
  b.NE 4f
  opt_skip_not x0,w4,x7,Ljit_candidate_reject
  b Ljit_candidate_scan
4:
  sub w4,w3,OP_JmpIfPresent
  cmp w4,OP_JmpIfNullish-OP_JmpIfPresent
  b.LS 42f
  sub w4,w3,OP_Jmp
  cmp w4,OP_JmpIfFalse-OP_Jmp
  b.HI 5f
42:
  ldrsw x4,[x0]
  tbnz x4,63,Ljit_candidate_reject
  add x4,x0,x4,lsl 1
  add x4,x4,4
  // Only a jump at the end of an arm skips conditional code. Any other
  // one skips a handler.
  cmp w3,OP_Jmp
  ccmp x0,x8,0,EQ
  b.LS 41f
  cmp x4,x1
  b.HI Ljit_candidate_next
  mov x0,x4
  b Ljit_candidate_scan
41:
  cmp x4,x1
  b.HI Ljit_candidate_next
  cmp x4,x8
  csel x8,x4,x8,HI
  b Ljit_candidate_next
5:
  // A forward conditional can bypass an inner loop.
  cmp w3,OP_JmpLoop
  b.NE 6f
  cmp x0,x8
  b.LO Ljit_candidate_next
  cbnz w10,Ljit_candidate_next
  ldr x4,[CTX,JIT_END]
  cmp x1,x4
  b.EQ Ljit_candidate_next
  b Ljit_candidate_reject
6:
  cmp w3,OP_Return
  b.EQ Ljit_candidate_accept
  cmp w3,OP_StaGlobal
  b.NE 61f
  orr w9,w9,2
61:
  cmp w3,OP_Call
  b.NE Ljit_candidate_next
  // A call on an untaken path cannot save work by inlining.
  ldur x4,[x0,4]
  cbz x4,Ljit_candidate_next
  orr w9,w9,1
Ljit_candidate_next:
  ldrb w4,[x2,x3]
  add x0,x0,x4
  b Ljit_candidate_scan
Ljit_candidate_reject:
  mov w0,0
  ret x12
Ljit_candidate_accept:
  mov w0,1
  ret x12

// In:  x0 = opcode address
// Out: w4 = 0 if the builder has no form of this instruction, w3 = opcode
// Clobbers: x7 and flags
Lopt_supported:
  ldrh w3,[x0]
  adr x7,Lopt_inline_ops
  ldrb w4,[x7,x3]
  and w4,w4,2
  cmp w3,OP_Binary
  b.NE 1f
  ldrh w7,[x0,4]
  cmp w7,TOK_APPEND
  mov w3,InOp
  ccmp w7,w3,4,NE
  mov w3,OP_Binary
  csel w4,w4,wzr,EQ
1:
  cmp w3,OP_Unary
  b.NE 2f
  ldrh w7,[x0,2]
  cmp w7,126
  mov w3,43
  ccmp w7,w3,4,NE
  mov w3,OP_Unary
  b.EQ 2f
  cmp w7,Typeof
  mov w3,Template
  ccmp w7,w3,4,NE
  sub w3,w7,TOK_TEXT
  ccmp w3,TOK_ADDEND-TOK_TEXT,0,NE
  mov w3,OP_Unary
  csel w4,w4,wzr,LS
2:
  ret

Lopt_fail:
  // A callee can pass the opcode scan and still need a feature the
  // inliner cannot represent. Rebuild with a call at that site.
  ldr x0,[CTX,OPT_DEFER]
  cbnz x0,Lopt_undefer
  ldr x0,[CTX,OPT_RETRY]
  ldr x1,[CTX,OPT_ARGS]
  cbz x1,3f
  str x1,[CTX,OPT_NOARGS]
  b Lopt_restart
3:
  // The numeric tier comes next after the first excluded call.
  cmp x0,1
  b.LS 4f
  ldr x1,[CTX,OPT_STRAIGHT]
  tbnz x1,1,9f
4:
  ldr x1,[CTX,OPT_MCALL]
  cbz x1,1f
  ldr x9,[x1]
  b 5f
1:
  ldr x1,[CTX,OPT_DEPTH]
  cbz x1,9f
  ldr x9,[CTX,JIT_POS]
  ldr x1,[CTX,JIT_CODE]
  add x9,x9,x1
  // A store can still inline on a path without hoisted fields.
  ldr x1,[CTX,OPT_MUTABLE]
  orr x1,x1,x0
  cbnz x1,5f
  cmp w28,OP_SetNamedOwn
  b.EQ Lopt_mutate
5:
  mov x0,x9
  bl Lopt_excluded
  b.EQ 9f
  ldr x10,[CTX,OPT_SITES]
  mov w11,1
  cbz x10,6f
  ldr w11,[x10,16]
  add w11,w11,1
  cmp w11,OPT_MAX_SITES
  b.HI 9f
6:
  mov x0,24
  bl Ljit_alloc
  stp x9,x10,[x0]
  str x11,[x0,16]
  str x0,[CTX,OPT_SITES]
  mov x0,x9
  b Lopt_restart
// In: x0 = address of a call
// Out: EQ if it stays out of line. Clobbers: x1, x2
Lopt_excluded:
  ldr x1,[CTX,OPT_SITES]
1:
  cbz x1,2f
  ldp x2,x1,[x1]
  cmp x2,x0
  b.NE 1b
  ret
2:
  cmp x0,0
  ret
// A threaded branch left the join of an enclosing condition. Rebuild once
// with a value at each join, so that all conditions nest.
Lopt_straighten:
  ldr x0,[CTX,OPT_STRAIGHT]
  cbnz x0,Lopt_fail
  mov x0,1
  str x0,[CTX,OPT_STRAIGHT]
  ldr x0,[CTX,OPT_RETRY]
  b Lopt_restart
Lopt_mutate:
  ldr x0,[CTX,OPT_RETRY]
  cbnz x0,Lopt_fail
  mov x0,1
Lopt_restart:
  ldr x1,[CTX,OPT_LOOP]
  tbnz x1,1,9f
  str x0,[CTX,OPT_RETRY]
  ldr x1,[CTX,JIT_SP]
  mov sp,x1
  add x1,CTX,0x1000
  add x1,x1,OPT_COUNT-0x1000
  add x2,CTX,OPT_AREA
  mov x3,(OPT_RETRY-OPT_AREA)/16
1:
  stp xzr,xzr,[x1],16
  stp xzr,xzr,[x2],16
  subs x3,x3,1
  b.NE 1b
  ldr x0,[CTX,JIT_OPT]
  b Lopt_rebuild
9:
#ifdef LJS_VM_OPT_DEBUG
  ldr x0,[CTX,JIT_POS]
  ldr x3,[CTX,JIT_CODE]
  ldrh w1,[x3,x0]
  ldr x2,[CTX,OPT_COUNT]
  ldr x4,[CTX,JIT_END]
  ldr x5,[CTX,JIT_OPLEN]
  ldr x6,[CTX,OPT_DEPTH]
  cbz x6,1f
  ldr x6,[CTX,OPT_DESC]
  ldr x3,[x6,FNDESC_CODE]
  ldr x4,[x6,FNDESC_CODE_END]
  sub x6,BCP,x3
  add x6,x6,1
1:
  ldr x7,[CTX,JIT_DESC]
  ldr x7,[x7,FN_START]
  system(js_vm_opt_fail)
#endif
  b Ljit_fail

// Optimizer for numeric functions with any reducible control flow, such as
// compiled C code. It builds SSA for the whole function, picks a machine
// representation for each value and gives it one place for its lifetime.
//
// CTX (x20) owns the arena, x24 the record below and x26 the nodes. Node
// ids start at 1 and follow the emission order. STA (x19) maps the
// bytecode registers and the accumulator to node ids.
#define NUM_COUNT    0    // last node
#define NUM_USED     8    // occupied registers per point
#define NUM_NBLOCKS  16
#define NUM_INDEX    24   // block number per code unit
#define NUM_ENVS     32   // slot and value of each register write
#define NUM_NENV     40
#define NUM_ENVMAX   48
#define NUM_SP       56
#define NUM_BLOCK    64   // current block
#define NUM_CALLS    72
#define NUM_DEPTH    80
#define NUM_AREA     104  // bytes for the largest outgoing frame
#define NUM_STACK    112
#define NUM_HOLES    120  // last use per spill slot
#define NUM_NHOLES   128
#define NUM_APPLIED  136  // register writes seen by the emitter
#define NUM_STUB     144  // exit stub of the current node, or 0
#define NUM_COMMON   152
#define NUM_RECORDS  160
#define NUM_NEXT     168
#define NUM_RECMAX   176
#define NUM_PREVIOUS 184
#define NUM_CHAIN    192  // records since the last complete one
#define NUM_SHOWN    200  // last recorded place per slot
#define NUM_MOVES    208
#define NUM_NMOVES   216
#define NUM_NVIEWS   224
#define NUM_SAVES    232  // offset of the register save area
#define NUM_POOL     240  // free registers for values, one bit each
#define NUM_HIGH     248  // set if x24 or x26-x28 change
#define NUM_NSTORED  256
#define NUM_CHANGED  264
#define NUM_MAX_SPILLS 3072
#define NUM_FAIL     288  // where failed view checks go
#define NUM_VIEWS    320  // 8 views of NV_SIZE
#define NUM_OWNERS   832  // block that saved each register for its calls
#define NUM_STORED   1088 // 32 written bindings
#define NUM_CALLPOS  1344 // position of the call that is built inline, or 0
#define NUM_BASE     1352 // map of the caller there
#define NUM_INNER    1360 // 1 while the callee has the fields of NUM_OTHER
#define NUM_OTHER    1368 // JIT_DESC, JIT_CODE and its end, JIT_NREGS, JIT_ENTRY, NUM_INDEX and STA
#define NUM_BRANCHED 1424 // set after a branch in the callee
#define NUM_LEVELS   1432 // loops around each code unit
#define NUM_TREE     1440 // depth in the dominator tree and, 32 bits above, another ancestor of each block
#define NUM_DEBUGGED 1448 // block and calls at the last OP_Debug
#define NUM_SIZE     1464
#define NUM_MAX_STORED 32
#define NUM_MAX_VIEWS 3
#define NUM_WRAP 4095      // an index sum with a smaller constant has no overflow check

#define NV_KEY     0    // binding and element kind
#define NV_WEIGHT  8
#define NV_LENGTH  16   // register with the length in bytes
#define NV_DATA    17
#define NV_STORES  18
#define NV_LABEL   20
#define NV_NEXT    24   // next view that shares these registers
#define NV_LEADER  32   // first one of them
#define NV_MEMORY  40   // data and length when this code is made
#define NV_FAILED  56
#define NV_SHIFT   6
#define NV_SIZE    64

#define ND_OP      0
#define ND_TYPE    1
#define ND_FLAGS   2
#define ND_REG     3      // 0-31 general, 32-63 float, or below
#define ND_A       4
#define ND_B       8
#define ND_C       12
#define ND_POS     16
#define ND_END     20     // last node that needs the value
#define ND_SPILL   24
#define ND_WEIGHT  28
#define ND_IMM     32
#define ND_ENV     40
#define ND_HINT    44
#define ND_GROWTH  44     // bits that a sum can have above 32
#define ND_BLOCK   48
#define ND_USES    52
#define ND_CALLS   56
#define ND_RANGES  60
#define ND_CLASS   ND_SPILL  // while places are chosen
#define ND_LINK    ND_USES
#define ND_CHECK   ND_SPILL  // while types are chosen, see Lnum_last_checks
#define ND_SHIFT   6
#define ND_NONE    255
#define ND_SPILLED 254

#define NF_EXACT   1      // all bits of the number are used
#define NF_NOSPEC  2      // no exits for this result
#define NF_VIRTUAL 4      // a view replaces this load
#define NF_FUSED   8      // emitted by the next branch
#define NF_WHOLE   16     // the low 32 bits of this phi count, if it is a whole number
#define NF_FAILED  32     // this instruction has left before
#define NF_SAME    64     // the bits of ND_A with another type
#define NF_KNOWN   16     // the index of this access is in bounds
#define NF_SHIFTED 128    // only 32 - ND_GROWTH bits of an index are right

#define NT_NONE    0
#define NT_INT     1
#define NT_UINT    2
#define NT_BOOL    3
#define NT_WIDE    4      // int32 or uint32, exact in 64 bits
#define NT_DOUBLE  5
#define NT_TAGGED  6

#define NOP_CONST  1
#define NOP_PARAM  2
#define NOP_PHI    3
#define NOP_ADD    4
#define NOP_SUB    5
#define NOP_MUL    6
#define NOP_DIV    7
#define NOP_MOD    8
#define NOP_OR     9
#define NOP_AND    10
#define NOP_XOR    11
#define NOP_SHL    12
#define NOP_SAR    13
#define NOP_SHR    14
#define NOP_NEG    15
#define NOP_CMP    16     // ND_IMM: opcode of the comparison
#define NOP_NOT    17
#define NOP_LDCTX  18
#define NOP_LDGLOB 19
#define NOP_STCTX  20
#define NOP_STGLOB 21
#define NOP_LOAD   22     // ND_A array, ND_B index, ND_IMM kind, ND_C view + 1
#define NOP_STORE  23     // ND_HINT value
#define NOP_JUMP   24     // ND_IMM edge
#define NOP_BRANCH 25     // ND_B: 1 to jump if true
#define NOP_RET    26
#define NOP_CALL   27     // ND_IMM callee, this, arguments after the bytecode address, ND_B argc, ND_HINT live views
#define NOP_EXIT   28
#define NOP_COPY   29
#define NOP_NUMBER 30
#define NOP_FIELD  31     // ND_IMM: bitfield instruction of ND_A
#define NOP_INT    33     // ND_A if it is an int32, or leave
#define NOP_ELEMENT 34    // ND_B: index into the plain array ND_A
#define NOP_CALLEE 35     // leave if ND_A is not a closure of descriptor ND_IMM
#define NOP_LOOKUP 36     // leave if a lookup has another result. ND_HINT: its record
#define NOP_MATH   37     // function ND_IMM of ND_A and ND_B
#define NOP_DEBUG  38     // leave while the debugger can stop
#define NOP_ADDSH  32     // ND_IMM: ND_A plus or minus a shifted ND_B

#define BK_POS     0
#define BK_FIRST   4
#define BK_PHIS    8
#define BK_VIEWS   12     // views live on entry
#define BK_MAP     16
#define BK_EDGES   24
#define BK_LABEL   32     // output position + 1
#define BK_PATCHES 40
#define BK_DEPTH   48     // three per loop
#define BK_FORWARD 52     // where a block goes that does nothing
#define BK_IDOM    56     // last node on every path before the block
#define BK_ENV     60     // register writes before the block

#define EDGE_NEXT  0
#define EDGE_MAP   8
#define EDGE_BLOCK 16
#define EDGE_NODE  24
#define EDGE_VERSION 28
#define EDGE_SIZE  32

// A lifetime is a list of ranges, last one first. Point n lies after node
// n. A block starts at the point of the jump before it.
#define LIFE_NEXT  0      // offset from x24
#define LIFE_START 4
#define LIFE_END   8      // the last use
#define LIFE_SIZE  16

// Flags LS if \id is a function that Ljit_intrinsic or Ljit_libm knows.
.macro num_is_math id,tmp
  sub \tmp,\id,NativeRef+Abs
  cmp \tmp,Exp-Abs
  sub \tmp,\id,NativeRef+Pow
  ccmp \tmp,Max-Pow,0,HI
.endm

// dst = base + 64 * id. The upper half of an id register is clear.
.macro num_node dst,id,base=x26
  .irp n,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,27,28
  .ifc \id,w\n
  add \dst,\base,x\n,lsl ND_SHIFT
  .endif
  .endr
.endm
// The blocks follow the record.
.macro num_block dst,id
  num_node \dst,\id,x24
  add \dst,\dst,NUM_SIZE
.endm
// Follow copies to the value that has a place.
.macro num_resolve id,ptr,tmp
990:
  num_node \ptr,\id
  ldrb \tmp,[\ptr,ND_OP]
  cmp \tmp,NOP_COPY
  b.NE 991f
  ldr \id,[\ptr,ND_A]
  b 990b
991:
.endm

// x\n = binary logarithm of the element size of kind \kind.
.macro num_scale n,kind
  adr x\n,Lnum_scales
  ldrb w\n,[x\n,\kind]
.endm

// Returns w0 = 1 if this build enters at a loop. Clobbers x1.
Lnum_loop:
  ldr x0,[CTX,JIT_DESC]
  add x0,x0,FNDESC_JIT
  ldr x1,[CTX,JIT_OPT]
  cmp x0,x1
  cset w0,NE
  ret
// Returns w0 = 1 if the other optimizer takes this function or loop.
Lnum_region:
  str x30,[sp,-16]!
  bl Lnum_loop
  ldp x2,x3,[CTX,JIT_CODE]
  ldr x4,[CTX,JIT_ENTRY]
  sub x1,x1,10
  cmp w0,0
  csel x1,x1,x3,NE
  add x0,x2,x4
  ldr x30,[sp],16
  b Ljit_candidate
// Returns w0 = 1 if no loop encloses the one at position x0 and the code
// has only numeric instructions. Clobbers x0-x9.
Lnum_outer:
  ldr x9,[CTX,JIT_LOOPS]
1:
  cbz x9,Lnum_scan
  ldr x1,[x9,JIT_MARK_POS]
  ldr x2,[x9,JIT_MARK_END]
  ldr x9,[x9,JIT_MARK_NEXT]
  cmp x1,x0
  ccmp x2,x0,0,LO
  b.LS 1b
  mov w0,0
  ret

// Tier 2 entry. Falls back to Lopt_build before anything is emitted.
Lnum_build:
  // The code before a loop does not exist here, so the back edge of an
  // enclosing loop has no target.
  bl Lnum_loop
  ldr x1,[CTX,JIT_ENTRY]
  cmp w0,0
  csel x0,x1,xzr,NE
  bl Lnum_outer
  cbz w0,Lnum_decline
  mov x0,NUM_SIZE
  bl Ljit_alloc
  mov x24,x0
  // One block per jump target plus the entry.
  ldr x9,[CTX,JIT_TARGETS]
  ldp x10,x11,[CTX,JIT_CODE]
  sub x27,x11,x10
  add x10,x9,x27,lsl 2
  mov x28,2
1:
  ldr x11,[x9],8
  cmp x11,0
  cinc x28,x28,NE
  cmp x9,x10
  b.LO 1b
  // One more after each function that gets inlined.
  ldr x8,[CTX,JIT_CODE]
11:
  ldrh w0,[x8]
  cmp w0,OP_Call
  b.NE 12f
  mov x9,x8
  bl Lnum_leaf
  add x28,x28,x0
12:
  ldrh w0,[x8],2
  far_addr x9,Lop_length
  ldrb w0,[x9,x0]
  add x8,x8,x0
  ldr x9,[CTX,JIT_CODE+8]
  cmp x8,x9
  b.LO 11b
  lsl x0,x28,ND_SHIFT
  bl Ljit_alloc
  mov x9,sp
  str x9,[x24,NUM_SP]
  ldr x26,[CTX,JIT_VALUES]
  lsl x0,x27,1
  add x0,x0,8
  bl Ljit_alloc
  str x0,[x24,NUM_INDEX]
  lsl x0,x27,2
  add x0,x0,0x8000
  lsr x9,x0,3
  str x9,[x24,NUM_ENVMAX]
  bl Ljit_alloc
  str x0,[x24,NUM_ENVS]
  bl Lnum_levels
  mov x12,1
  mov x13,0
1:
  ldr x9,[CTX,JIT_TARGETS]
  add x9,x9,x13,lsl 2
  ldr x14,[x9]
  ldr x15,[x24,NUM_INDEX]
  add x15,x15,x13,lsl 1
  cbz x14,2f
  ldr w14,[x15]
  cbnz w14,2f
  add x12,x12,1
  str w12,[x15]
2:
  ldr x9,[CTX,JIT_CODE]
  add x9,x9,x13
  ldrh w14,[x9]
  far_addr x8,Lop_length
  ldrb w8,[x8,x14]
  add x8,x8,2
  add x13,x13,x8
  cmp w14,OP_Call
  b.NE 3f
  bl Lnum_leaf
  cbz w0,3f
  // The word after the one of the call has the first block of its callee.
  add w14,w12,1
  str w14,[x15,4]
  add x12,x12,x0
  add x15,x15,x8,lsl 1
  str w12,[x15]
3:
  cmp x13,x27
  b.LO 1b
  str x12,[x24,NUM_NBLOCKS]
  bl Lnum_map
  mov STA,x0
  // Values that are live on entry are in their homes.
  mov w0,1
  str x0,[x24,NUM_BLOCK]
  num_block x9,w0
  mov w10,1
  str w10,[x9,BK_FIRST]
  ldr x28,[CTX,JIT_ENTRY]
  mov x27,0
3:
  mov x0,x27
  mov x2,x28
  bl Ljit_live_at
  cbz w0,4f
  mov w0,NOP_PARAM
  bl Lnum_new
  mov w1,NT_TAGGED
  strb w1,[x9,ND_TYPE]
  str x27,[x9,ND_IMM]
  str w0,[STA,x27,lsl 2]
4:
  add x27,x27,1
  ldr x9,[CTX,JIT_NREGS]
  cmp x27,x9
  b.LS 3b
  bl Lnum_seal
  bl Lnum_loop
  cbz w0,7f
  // A loop starts with the types that its variables have now.
  mov x27,0
5:
  ldr w8,[STA,x27,lsl 2]
  cbz w8,6f
  mov x0,x27
  bl Ljit_homeoff
  ldr x9,[CTX,JIT_SP]
  ldr x9,[x9,8]
  ldr x10,[CTX,JIT_FRAME]
  sub x9,x9,x10
  ldr x10,[x9,x3]
  cmp x10,JS_TAG
  b.HS 6f
  fmov d0,x10
  fcvtzs w11,d0
  scvtf d1,w11
  fmov x11,d1
  cmp x10,x11
  mov w0,NOP_INT
  mov w9,NOP_NUMBER
  csel w0,w0,w9,EQ
  mov w1,w8
  mov w2,0
  bl Lnum_binary
  strb wzr,[x9,ND_FLAGS]
  ldrb w2,[x9,ND_OP]
  cmp w2,NOP_INT
  cset w2,EQ
  strb w2,[x9,ND_TYPE]
  mov w1,w0
  mov x0,x27
  bl Lnum_write
6:
  add x27,x27,1
  ldr x9,[CTX,JIT_NREGS]
  cmp x27,x9
  b.LS 5b
7:
  ldp BCP,x9,[CTX,JIT_CODE]
  ldr x9,[CTX,JIT_ENTRY]
  add BCP,BCP,x9
  mov w27,1
// w27 = 1 while the code at BCP can run.
Lnum_next:
  ldp x9,x10,[CTX,JIT_CODE]
  cmp BCP,x10
  b.HS 2f
  sub x28,BCP,x9
  ldr x11,[x24,NUM_INDEX]
  add x11,x11,x28,lsl 1
  ldr w12,[x11]
  cbz w12,1f
  bl Lnum_enter
1:
  cbz w27,Lnum_skip
  ldrh w12,[BCP]
  adr x9,Lnum_handlers
  ldrsw x10,[x9,x12,lsl 2]
  cbz x10,Lnum_reject
  add x9,x9,x10
  blr x9
Lnum_skip:
  ldrh w12,[BCP],2
  far_addr x9,Lop_length
  ldrb w10,[x9,x12]
  add BCP,BCP,x10
  b Lnum_next
2:
  ldr x9,[x24,NUM_INNER]
  cbz x9,Lnum_built
  b Lnum_outline

// Conditional branches do not reach the baseline from here.
Lnum_fail:
  b Ljit_fail

// Count the loops around each code unit: add one at a header, take it back
// after the latch and sum up. x27 = bytes of code. Clobbers x0-x3 and x9-x12.
Lnum_levels:
  str x30,[sp,-16]!
  lsl x0,x27,1
  add x0,x0,8
  bl Ljit_alloc
  str x0,[x24,NUM_LEVELS]
  ldr x9,[CTX,JIT_LOOPS]
1:
  cbz x9,2f
  ldr x10,[x9,JIT_MARK_POS]
  ldr x11,[x9,JIT_MARK_END]
  ldr x9,[x9,JIT_MARK_NEXT]
  add x10,x0,x10,lsl 1
  ldr w12,[x10]
  add w12,w12,1
  str w12,[x10]
  add x11,x0,x11,lsl 1
  ldr w12,[x11,4]
  sub w12,w12,1
  str w12,[x11,4]
  b 1b
2:
  mov w10,0
  add x11,x0,x27,lsl 1
3:
  ldr w12,[x0]
  add w10,w10,w12
  str w10,[x0],4
  cmp x0,x11
  b.LO 3b
  ldr x30,[sp],16
  ret

// Leave the shared context as Lopt_build expects it.
Lnum_reject:
  ldr x9,[x24,NUM_SP]
  mov sp,x9
  ldr x9,[CTX,JIT_VALUES]
  ldr x10,[CTX,JIT_NVAL]
1:
  stp xzr,xzr,[x9],16
  subs x10,x10,1
  b.NE 1b
  mov x10,1
  str x10,[CTX,JIT_NVAL]
Lnum_decline:
  ldr x9,[CTX,JIT_NUMERIC]
  cbnz x9,Lnum_fail
  bl Lnum_region
  cbz w0,Lnum_fail
  ldr x0,[CTX,JIT_OPT]
  b Lopt_build

// Returns w0 = 1 if the function has only numeric instructions and at
// least one element access. Clobbers x0-x8.
Lnum_candidate:
  ldr x0,[CTX,JIT_ENTRY]
  cbnz x0,Lnum_unfit
Lnum_scan:
  ldr x0,[CTX,JIT_TRY]
  ldr x1,[CTX,JIT_CAPTURE]
  orr x0,x0,x1
  cbnz x0,Lnum_unfit
  ldp x1,x2,[CTX,JIT_CODE]
  ldr x8,[CTX,JIT_DESC]
// The same for the code from x1 to x2 of the function with descriptor x8.
Lnum_scan_code:
  stp x30,x8,[sp,-32]!
  stp x2,xzr,[sp,16]
  adr x3,Lnum_handlers
  far_addr x4,Lop_length
  mov w0,0
1:
  cmp x1,x2
  b.HS 9f
  ldrh w5,[x1],2
  ldr w6,[x3,x5,lsl 2]
  cbz w6,8f
  cmp w5,OP_LdaLate
  b.EQ 2f
  sub w7,w5,OP_GetTyped
  cmp w7,17
  csinc w0,w0,wzr,HI
  ldrb w6,[x4,x5]
  add x1,x1,x6
  b 1b
2:
  // The function of Math has to be known. Go on after its lookup.
  stp x9,x10,[sp,-48]!
  stp x11,x12,[sp,16]
  stp x13,x0,[sp,32]
  ldr x9,[sp,56]
  sub x10,x1,2
  bl Lnum_lookup
  add x1,x10,10+IC_GET
  mov w5,w0
  ldp x13,x0,[sp,32]
  ldp x11,x12,[sp,16]
  ldp x9,x10,[sp],48
  ldr x2,[sp,16]
  adr x3,Lnum_handlers
  far_addr x4,Lop_length
  cbnz w5,1b
8:
  mov w0,0
9:
  ldr x30,[sp],32
  ret
Lnum_unfit:
  mov w0,0
  ret

// Returns a cleared map of the bytecode registers in x0.
Lnum_map:
  ldr x0,[CTX,JIT_NREGS]
  add x0,x0,1
  lsl x0,x0,2
  b Ljit_alloc
// Returns a copy of the current map in x0. Clobbers x1-x5.
Lnum_copy_map:
  mov x5,x30
  bl Lnum_map
  ldr x1,[CTX,JIT_NREGS]
1:
  ldr w2,[STA,x1,lsl 2]
  str w2,[x0,x1,lsl 2]
  subs x1,x1,1
  b.PL 1b
  ret x5

// w0 = operation. Returns the id in w0 and the node in x9.
// Clobbers x1-x5, x16 and x17.
Lnum_new:
  ldr x1,[x24,NUM_COUNT]
  add x1,x1,1
  str x1,[x24,NUM_COUNT]
  mov w2,0x3fff0
  cmp w1,w2
  b.HI Lnum_reject
  num_node x9,w1
  // An exit in an inlined function runs the call again.
  ldr x2,[x24,NUM_CALLPOS]
  cmp x2,0
  csel w2,w2,w28,NE
  str w2,[x9,ND_POS]
  add x2,x1,1
  lsl x2,x2,2
  str x2,[CTX,JIT_NVAL]
  mov w2,ND_NONE
  strb w0,[x9,ND_OP]
  strb w2,[x9,ND_REG]
  str w1,[x9,ND_END]
  ldr x2,[x24,NUM_NENV]
  str w2,[x9,ND_ENV]
  ldr x2,[x24,NUM_BLOCK]
  str w2,[x9,ND_BLOCK]
  ldr x2,[x24,NUM_CALLS]
  str w2,[x9,ND_CALLS]
  cmp w0,NOP_PHI
  mov w0,w1
  mov w2,w1
  mov w16,w1
  mov x3,x9
  b.NE Lnum_range
  // All joins of a block exist from its start.
  ldr x16,[x24,NUM_BLOCK]
  num_block x17,w16
  ldr w16,[x17,BK_FIRST]
  sub w16,w16,1
  b Lnum_range
// w1 = value that node or read w2 needs. Clobbers
// x3-x5, x16 and x17.
Lnum_use:
  num_node x3,w1
  ldr w4,[x3,ND_USES]
  add w4,w4,1
  str w4,[x3,ND_USES]
  ldr x5,[x24,NUM_DEPTH]
  mov w4,1
  lsl w4,w4,w5
  ldr w5,[x3,ND_WEIGHT]
  adds w4,w4,w5
  csinv w4,w4,wzr,CC
  str w4,[x3,ND_WEIGHT]
  b Lnum_touch
// Signed register operand x0. Returns the slot in x0 and its value in w1.
Lnum_read:
  jit_idx x0
  ldr x7,[CTX,JIT_NREGS]
  cmp x0,x7
  b.HS Lnum_reject
  ldr w1,[STA,x0,lsl 2]
  cbz w1,Lnum_reject
  ldr x2,[x24,NUM_COUNT]
  b Lnum_touch
// Write value w1 to the accumulator or to slot x0. Clobbers x2-x4.
Lnum_acc:
  ldr x0,[CTX,JIT_NREGS]
Lnum_write:
  str w1,[STA,x0,lsl 2]
  ldr x2,[x24,NUM_INNER]
  cbnz x2,1f
  ldp x2,x3,[x24,NUM_ENVS]
  ldr x4,[x24,NUM_ENVMAX]
  cmp x3,x4
  b.HS Lnum_reject
  add x2,x2,x3,lsl 3
  stp w0,w1,[x2]
  add x3,x3,1
  str x3,[x24,NUM_NENV]
1:
  ret
// w0 = operation, w1 and w2 = operands or 0. Returns like Lnum_new.
Lnum_binary:
  stp x30,x0,[sp,-32]!
  stp w1,w2,[sp,16]
  bl Lnum_new
  str w0,[sp,24]
  mov w2,w0
  ldr w1,[sp,16]
  str w1,[x9,ND_A]
  cbz w1,1f
  bl Lnum_use
1:
  ldr w1,[sp,20]
  str w1,[x9,ND_B]
  cbz w1,2f
  bl Lnum_use
2:
  str x28,[CTX,JIT_DPOS]
  bl Ljit_nospec
  mov w1,NF_NOSPEC|NF_FAILED
  mul w0,w0,w1
  strb w0,[x9,ND_FLAGS]
  ldr w0,[sp,24]
  ldr x30,[sp],32
  ret
// x0 = tagged constant. Returns its node in w0.
Lnum_const:
  stp x30,x0,[sp,-16]!
  mov w0,NOP_CONST
  bl Lnum_new
  ldr x1,[sp,8]
  str x1,[x9,ND_IMM]
  mov w2,NT_TAGGED
  sub x3,x1,JS_TAG
  cmp x1,JS_TAG
  b.HS 1f
  mov w2,NT_INT
  fmov d0,x1
  fcvtzs w3,d0
  scvtf d1,w3
  fmov x3,d1
  cmp x3,x1
  mov w3,NT_DOUBLE
  csel w2,w2,w3,EQ
  b 2f
1:
  sub x3,x3,2
  cmp x3,1
  mov w3,NT_BOOL
  csel w2,w3,w2,LS
2:
  strb w2,[x9,ND_TYPE]
  ldr x30,[sp],16
  ret

// A pending arithmetic node needs its exact value if it is live at a join,
// because a loop could add to it for ever. An exit can restore the wrapped
// one if the uses that follow need only its low bits, see num_before.
// x2 = position of the join.
// Clobbers x0-x3, x6-x8 and x10.
Lnum_commit:
  mov x10,x30
  mov x8,x2
  ldr x6,[CTX,JIT_NREGS]
1:
  ldr w7,[STA,x6,lsl 2]
  cbz w7,2f
  num_node x3,w7
  ldrb w0,[x3,ND_OP]
  sub w1,w0,NOP_ADD
  cmp w1,NOP_MOD-NOP_ADD
  ccmp w0,NOP_NEG,4,HI
  ccmp w0,NOP_LOAD,4,NE
  b.NE 2f
  mov x0,x6
  mov x2,x8
  bl Ljit_live_at
  cbz w0,2f
  num_node x3,w7
  ldrb w0,[x3,ND_FLAGS]
  orr w0,w0,NF_EXACT
  strb w0,[x3,ND_FLAGS]
2:
  subs x6,x6,1
  b.PL 1b
  ret x10
// Create an edge from node w0 to bytecode position x1. Returns it in x0.
Lnum_edge:
  stp x30,x1,[sp,-48]!
  str w0,[sp,16]
  // Code before the loop that this build enters does not exist.
  ldr x9,[CTX,JIT_ENTRY]
  cmp x1,x9
  b.LO Lnum_reject
  ldr x9,[x24,NUM_INDEX]
  add x9,x9,x1,lsl 1
  ldr w9,[x9]
  cbz w9,Lnum_reject
  str w9,[sp,20]
  mov x2,x1
  ldr x9,[x24,NUM_INNER]
  cbz x9,0f
  str x9,[x24,NUM_BRANCHED]
  b 1f
0:
  bl Lnum_commit
1:
  bl Lnum_hold
  bl Lnum_copy_map
  str x0,[sp,24]
  mov x0,EDGE_SIZE
  bl Ljit_alloc
  ldp w10,w9,[sp,16]
  num_block x11,w9
  // A back edge arrives at a known block. The entry must dominate it.
  ldr x12,[x11,BK_EDGES]
  ldr w13,[x11,BK_FIRST]
  cbz w13,1f
  cbz x12,Lnum_reject
1:
  str x12,[x0]
  str x0,[x11,BK_EDGES]
  ldr x12,[sp,24]
  stp x12,x9,[x0,EDGE_MAP]
  str w10,[x0,EDGE_NODE]
  str x0,[sp,32]
  // Everything live at the target must survive to this node.
  ldr x6,[CTX,JIT_NREGS]
2:
  ldr w8,[STA,x6,lsl 2]
  cbz w8,3f
  mov x0,x6
  ldr x2,[sp,8]
  bl Lnum_live_at
  cbz w0,3f
  // Staying alive is no reason to hold a register.
  num_node x3,w8
  ldr w4,[x3,ND_USES]
  add w4,w4,1
  str w4,[x3,ND_USES]
  mov w1,w8
  ldr w2,[sp,16]
  bl Lnum_touch
3:
  subs x6,x6,1
  b.PL 2b
  ldr x0,[sp,32]
  ldr x30,[sp],48
  ret

// Start block w12 at x28. Falls through from the code above if w27 is set.
Lnum_enter:
  stp x30,x12,[sp,-64]!
  cbz w27,1f
  mov w0,NOP_JUMP
  bl Lnum_new
  str x9,[sp,16]
  mov x1,x28
  bl Lnum_edge
  ldr x9,[sp,16]
  str x0,[x9,ND_IMM]
1:
  ldr w12,[sp,8]
  num_block x11,w12
  ldr x10,[x11,BK_EDGES]
  mov w27,0
  cbz x10,9f
  mov w27,1
  str x12,[x24,NUM_BLOCK]
  str x11,[sp,16]
  // The nesting level weighs the uses in this block.
  ldr x9,[x24,NUM_LEVELS]
  ldr x16,[x24,NUM_CALLPOS]
  cmp x16,0
  csel x16,x16,x28,NE
  add x9,x9,x16,lsl 1
  ldr w13,[x9]
  add w13,w13,w13,lsl 1
  mov w14,24
  cmp w13,w14
  csel w13,w13,w14,LO
  str x13,[x24,NUM_DEPTH]
  str w13,[x11,BK_DEPTH]
  // A loop header joins the registers that the loop writes.
  str xzr,[sp,24]
  ldr x9,[x24,NUM_INNER]
  cbnz x9,4f
  ldr x9,[CTX,JIT_TARGETS]
  add x9,x9,x28,lsl 2
  ldr x0,[x9]
  cbz x0,4f
  ldr x9,[x0,JIT_MARK_FLAGS]
  tbz x9,JIT_MARK_HEADER_BIT,4f
  bl Ljit_assigned
  str x0,[sp,24]
4:
  bl Lnum_map
  mov STA,x0
  ldr x11,[sp,16]
  str x0,[x11,BK_MAP]
  // The targets belong to the caller. An inlined block has the position of the call.
  ldr x9,[x24,NUM_CALLPOS]
  cmp x9,0
  csel w9,w9,w28,NE
  str w9,[x11,BK_POS]
  ldr x9,[x24,NUM_COUNT]
  add w9,w9,1
  str w9,[x11,BK_FIRST]
  mov x12,0
5:
  str x12,[sp,32]
  mov x0,x12
  mov x2,x28
  bl Lnum_live_at
  cbz w0,8f
  ldr x12,[sp,32]
  ldr x11,[sp,16]
  ldr x9,[x24,NUM_INNER]
  cbz x9,51f
  // A value that is missing on an edge has no use here.
  ldr x10,[x11,BK_EDGES]
50:
  ldr x9,[x10,EDGE_MAP]
  ldr w9,[x9,x12,lsl 2]
  cbz w9,8f
  ldr x10,[x10]
  cbnz x10,50b
51:
  ldr x10,[x11,BK_EDGES]
  ldr x9,[x10,EDGE_MAP]
  ldr w1,[x9,x12,lsl 2]
  cbz w1,Lnum_reject
  ldr x9,[sp,24]
  cbz x9,6f
  ldrb w9,[x9,x12]
  tbz w9,0,7f
  b 62f
6:
  ldr x10,[x10]
  cbz x10,7f
  ldr x9,[x10,EDGE_MAP]
  ldr w2,[x9,x12,lsl 2]
  cmp w1,w2
  b.EQ 6b
62:
  mov w0,NOP_PHI
  bl Lnum_new
  ldr x12,[sp,32]
  str x12,[x9,ND_IMM]
  ldr x11,[sp,16]
  ldr w1,[x11,BK_PHIS]
  add w1,w1,1
  str w1,[x11,BK_PHIS]
  mov w1,w0
7:
  str w1,[STA,x12,lsl 2]
8:
  ldr x12,[sp,32]
  add x12,x12,1
  ldr x9,[CTX,JIT_NREGS]
  cmp x12,x9
  b.LS 5b
  ldr x11,[sp,16]
  ldr x0,[x24,NUM_NENV]
  str w0,[x11,BK_ENV]
  // The block keeps its entry map. Writes go to a copy.
  bl Lnum_seal
  ldr x9,[x24,NUM_INNER]
  cbz x9,9f
  ldr x0,[x24,NUM_BASE]
  ldr x11,[sp,16]
  str x0,[x11,BK_MAP]
9:
  ldr x30,[sp],64
  ret
Lnum_seal:
  str x30,[sp,-16]!
  bl Lnum_copy_map
  ldr x9,[x24,NUM_BLOCK]
  num_block x9,w9
  str STA,[x9,BK_MAP]
  mov STA,x0
  ldr x30,[sp],16
  ret

// Handlers enter with BCP at the opcode and w12 = opcode.
.macro num_reads_acc dst
  ldr x9,[CTX,JIT_NREGS]
  ldr \dst,[STA,x9,lsl 2]
  cbz \dst,Lnum_reject
.endm
Lnum_op_literal:
  str x30,[sp,-16]!
  ldr x9,[CTX,JIT_DESC]
  op_literal BCP,x9
  bl Lnum_const
  mov w1,w0
  ldr x30,[sp],16
  b Lnum_acc
Lnum_op_Undefs:
  str x30,[sp,-32]!
  mov x0,JS_TAG
  bl Lnum_const
  str w0,[sp,16]
  ldrsh x0,[BCP,2]
  jit_idx x0
  ldrh w5,[BCP,4]
  add x5,x5,x0
  ldr x7,[CTX,JIT_NREGS]
  cmp x5,x7
  b.HI Lnum_reject
1:
  cmp x0,x5
  b.HS 2f
  ldr w1,[sp,16]
  bl Lnum_write
  add x0,x0,1
  b 1b
2:
  ldr x30,[sp],32
  ret
Lnum_op_Ldar:
  str x30,[sp,-16]!
  ldrsh x0,[BCP,2]
  bl Lnum_read
  ldr x30,[sp],16
  b Lnum_acc
Lnum_op_Star:
  ldrsh x0,[BCP,2]
  num_reads_acc w1
Lnum_store:
  jit_idx x0
  ldr x7,[CTX,JIT_NREGS]
  cmp x0,x7
  b.HS Lnum_reject
  b Lnum_write
Lnum_op_Mov:
  str x30,[sp,-16]!
  ldrsh x0,[BCP,2]
  bl Lnum_read
  ldrsh x0,[BCP,4]
  ldr x30,[sp],16
  b Lnum_store
Lnum_op_Global:
  mov w0,NOP_LDGLOB
  b 1f
Lnum_op_Context:
  mov w0,NOP_LDCTX
1:
  str x30,[sp,-16]!
  mov w1,0
  ldr w2,[BCP,2]
  bl Lnum_same
  cbnz w3,2f
  bl Lnum_new
  mov w1,NT_TAGGED
  strb w1,[x9,ND_TYPE]
  ldr w1,[BCP,2]
  str x1,[x9,ND_IMM]
  mov w3,w0
2:
  mov w1,w3
  ldr x30,[sp],16
  b Lnum_acc
Lnum_op_StaGlobal:
  mov w0,NOP_STGLOB
  mov x3,0x100000000
  b 1f
Lnum_op_StaContext:
  mov w0,NOP_STCTX
  mov x3,0
1:
  str x30,[sp,-16]!
  ldr w4,[BCP,2]
  orr x3,x3,x4
  ldr x5,[x24,NUM_NSTORED]
  cmp x5,NUM_MAX_STORED
  b.HS Lnum_reject
  add x6,x24,NUM_STORED
  str x3,[x6,x5,lsl 3]
  add x5,x5,1
  str x5,[x24,NUM_NSTORED]
  num_reads_acc w1
  mov w2,0
  bl Lnum_binary
  ldr w1,[BCP,2]
  str x1,[x9,ND_IMM]
  ldr x30,[sp],16
  ret
Lnum_op_Inc:
  mov w5,NOP_ADD
  b 1f
Lnum_op_Dec:
  mov w5,NOP_SUB
1:
  stp x30,x5,[sp,-16]!
  mov x0,0x3ff0000000000000
  bl Lnum_const
  mov w2,w0
  num_reads_acc w1
  ldr x0,[sp,8]
  b Lnum_arith
Lnum_op_Neg:
  stp x30,xzr,[sp,-16]!
  num_reads_acc w1
  num_node x3,w1
  ldrb w4,[x3,ND_OP]
  ldrb w5,[x3,ND_TYPE]
  cmp w4,NOP_CONST
  ccmp w5,NT_TAGGED,4,EQ
  ccmp w5,NT_BOOL,4,NE
  b.EQ 1f
  cmp w4,NOP_CONST
  b.NE 1f
  ldr d0,[x3,ND_IMM]
  fcmp d0,d0
  b.VS 1f
  fneg d0,d0
  fmov x0,d0
  bl Lnum_const
  mov w1,w0
  ldr x30,[sp],16
  b Lnum_acc
1:
  num_reads_acc w1
  mov w2,0
  mov w0,NOP_NEG
  b Lnum_arith
Lnum_op_Add:
  // The left operand is in a register, the right one in the accumulator.
  sub w5,w12,OP_Add-NOP_ADD
  stp x30,x5,[sp,-16]!
  ldrsh x0,[BCP,2]
  bl Lnum_read
  num_reads_acc w2
  ldr x0,[sp,8]
// w0 = operation, w1 and w2 = operands, [sp] = return address.
Lnum_arith:
  bl Lnum_binary
  mov w1,w0
  ldr x30,[sp],16
  b Lnum_acc
Lnum_op_Bit:
  sub w5,w12,OP_BitOr-NOP_OR
  sub w6,w12,OP_BitOrAny-NOP_OR
  cmp w12,OP_BitOrAny
  csel w5,w6,w5,HS
  stp x30,x5,[sp,-16]!
  ldrsh x0,[BCP,2]
  bl Lnum_read
  num_reads_acc w2
  ldr x0,[sp,8]
  bl Lnum_binary
  ldrh w12,[BCP]
  cmp w12,OP_BitOrAny
  cset x1,HS
  str x1,[x9,ND_IMM]
  mov w1,w0
  ldr x30,[sp],16
  b Lnum_acc
Lnum_op_Unary:
  ldrh w0,[BCP,2]
  cmp w0,43
  b.EQ Lnum_op_ToNumeric
  cmp w0,126
  b.NE Lnum_op_Cold
  // ~x is x ^ -1.
  mov x5,NOP_XOR
  stp x30,x5,[sp,-16]!
  fmov d0,-1.0
  fmov x0,d0
  bl Lnum_const
  mov w2,w0
  num_reads_acc w1
  ldr x0,[sp,8]
  b Lnum_arith
Lnum_op_Compare:
  str x30,[sp,-16]!
  ldrsh x0,[BCP,2]
  bl Lnum_read
  num_reads_acc w2
  bl Lnum_positive
  cbnz w0,1f
  mov w0,NOP_CMP
  bl Lnum_binary
  ldrh w12,[BCP]
  str x12,[x9,ND_IMM]
  mov w1,NT_BOOL
  strb w1,[x9,ND_TYPE]
2:
  mov w1,w0
  ldr x30,[sp],16
  b Lnum_acc
1:
  ldrh w12,[BCP]
  cmp w12,OP_TestGe
  mov x0,JS_TAG
  add x0,x0,2
  cinc x0,x0,EQ
  bl Lnum_const
  b 2b
// Returns w0 = 1 if the comparison at BCP of w1 with w2 asks for the sign
// of a value that has none. Clobbers: x3-x5, d0. Preserves: x1, x2
Lnum_positive:
  mov w0,0
  ldrh w12,[BCP]
  cmp w12,OP_TestLt
  ccmp w12,OP_TestGe,4,NE
  b.NE 9f
  num_node x3,w2
  ldrb w4,[x3,ND_OP]
  ldr x5,[x3,ND_IMM]
  cmp w4,NOP_CONST
  ccmp x5,0,0,EQ
  b.NE 9f
  num_node x3,w1
  ldrb w4,[x3,ND_OP]
  ldr x5,[x3,ND_IMM]
  cmp w4,NOP_LOAD
  b.NE 1f
  // An element of 8 or 16 bits without a sign that is there.
  ldrb w3,[x3,ND_FLAGS]
  tst w3,NF_NOSPEC
  ccmp x5,4,2,EQ
  b.HI 9f
  mov w3,0x16
  lsr w3,w3,w5
  and w0,w3,1
  ret
1:
  cmp w4,NOP_AND
  b.NE 9f
  ldr w5,[x3,ND_B]
  num_node x3,w5
  ldrb w4,[x3,ND_OP]
  ldr d0,[x3,ND_IMM]
  // The mask is an int32: from 2^31 on it has a sign.
  fcvtzs x5,d0
  lsr x5,x5,31
  cmp x5,0
  ccmp w4,NOP_CONST,0,EQ
  cset w0,EQ
9:
  ret
Lnum_op_Not:
  mov w5,NOP_NOT
  b 1f
Lnum_op_ToNumeric:
  mov w5,NOP_NUMBER
1:
  stp x30,x5,[sp,-16]!
  num_reads_acc w1
  mov w2,0
  ldr x0,[sp,8]
  bl Lnum_binary
  mov w1,w0
  ldr x30,[sp],16
  b Lnum_acc
// Node x9 needs all live registers. Clobbers x0-x8, x16 and x17.
Lnum_use_live:
  str x30,[sp,-16]!
  ldr x6,[CTX,JIT_NREGS]
1:
  ldr w8,[STA,x6,lsl 2]
  cbz w8,2f
  mov x0,x6
  ldr w2,[x9,ND_POS]
  bl Ljit_live_at
  cbz w0,2f
  mov w1,w8
  ldr x2,[x24,NUM_COUNT]
  bl Lnum_use
  // The code that follows can do anything with it.
  ldrb w4,[x3,ND_FLAGS]
  orr w4,w4,NF_EXACT
  strb w4,[x3,ND_FLAGS]
2:
  subs x6,x6,1
  b.PL 1b
  ldr x30,[sp],16
  ret
// Leave while the debugger can stop. One test is enough in straight code up
// to the next call. An exit in an inlined function would run the call again.
Lnum_op_Debug:
  ldr x0,[x24,NUM_INNER]
  cbnz x0,9f
  ldr x0,[x24,NUM_BLOCK]
  ldr x1,[x24,NUM_CALLS]
  add x4,x24,NUM_DEBUGGED
  ldp x2,x3,[x4]
  cmp x0,x2
  ccmp x1,x3,0,EQ
  b.EQ 9f
  stp x0,x1,[x4]
  str x30,[sp,-16]!
  mov w0,NOP_DEBUG
  bl Lnum_new
  bl Lnum_use_live
  ldr x30,[sp],16
9:
  ret
// Leave at an instruction that has not run yet.
Lnum_op_Cold:
  str x30,[sp,-16]!
  str x28,[CTX,JIT_DPOS]
  bl Ljit_nospec
  cbnz w0,Lnum_reject
  bl Lopt_cold_spent
  cbnz w0,Lnum_reject
  mov w0,NOP_EXIT
  bl Lnum_new
  bl Lnum_hold
  ldr x0,[x24,NUM_INNER]
  str x0,[x9,ND_IMM]
  cbz x0,11f
  bl Lnum_swap
11:
  bl Lnum_use_live
  mov w27,0
  ldr x0,[x9,ND_IMM]
  ldr x30,[sp],16
  cbnz x0,Lnum_swap
  ret
// In: x5 = binding: depth and slot, or a global in bit 32.
// Out: x10 = its value now. Clobbers: x5, x6 and x9.
Lnum_bound:
  ldr x9,[CTX,JIT_SP]
  ldp x10,x9,[x9]
  tbnz x5,32,3f
  ldr x10,[x9]
  and w6,w5,0xffff
1:
  cbz w6,2f
  ldr x10,[x10]
  sub w6,w6,1
  b 1b
2:
  lsr w5,w5,16
  add x10,x10,8
3:
  ldr x10,[x10,w5,uxtw 3]
  ret
// A read without a typed form: an array that a binding holds now, or cold.
Lnum_op_GetKeyed:
  ldrsh x0,[BCP,2]
  jit_idx x0
  ldr w1,[STA,x0,lsl 2]
  cbz w1,Lnum_reject
  num_node x3,w1
  ldrb w4,[x3,ND_OP]
  ldr w5,[x3,ND_IMM]
  sub w0,w4,NOP_LDCTX
  cmp w0,1
  b.HI Lnum_op_Cold
  orr x5,x5,x0,lsl 32
  stp x30,xzr,[sp,-16]!
  bl Lnum_bound
  ldr x30,[sp],16
  mov x0,ArrTag
  eor x10,x10,x0
  lsr x10,x10,48
  cbnz x10,Lnum_op_Cold
  str x30,[sp,-16]!
  str x28,[CTX,JIT_DPOS]
  bl Ljit_nospec
  cbnz w0,Lnum_reject
  ldrsh x0,[BCP,2]
  bl Lnum_read
  num_reads_acc w2
  mov w0,NOP_ELEMENT
  bl Lnum_binary
  mov w1,NT_TAGGED
  strb w1,[x9,ND_TYPE]
  mov w1,w0
  ldr x30,[sp],16
  b Lnum_acc
Lnum_op_GetTyped:
  str x30,[sp,-32]!
  ldrsh x0,[BCP,2]
  bl Lnum_read
  num_reads_acc w2
  mov w0,NOP_LOAD
  bl Lnum_binary
  ldrh w12,[BCP]
  sub x1,x12,OP_GetTyped
  str x1,[x9,ND_IMM]
  mov w2,NT_INT
  cmp w1,6
  cinc w2,w2,EQ
  mov w3,NT_DOUBLE
  csel w2,w2,w3,LS
  strb w2,[x9,ND_TYPE]
  // Out of bounds only an integer read has a usable result, and only
  // while no one needs its exact value.
  ldrb w3,[x9,ND_FLAGS]
  cmp w1,7
  ccmp w3,0,4,HS
  b.NE Lnum_reject
  mov w1,w0
  ldr x30,[sp],32
  b Lnum_acc
Lnum_op_SetTyped:
  str x30,[sp,-32]!
  ldrsh x0,[BCP,2]
  bl Lnum_read
  str w1,[sp,16]
  ldrsh x0,[BCP,4]
  bl Lnum_read
  mov w2,w1
  ldr w1,[sp,16]
  mov w0,NOP_STORE
  bl Lnum_binary
  mov w2,w0
  num_reads_acc w1
  num_node x9,w2
  str w1,[x9,ND_HINT]
  bl Lnum_use
  ldrh w12,[BCP]
  sub x1,x12,OP_SetTyped
  str x1,[x9,ND_IMM]
  ldr x30,[sp],32
  ret
Lnum_op_Return:
  num_reads_acc w1
  ldr x2,[x24,NUM_INNER]
  cbnz x2,Lnum_inline_return
  str x30,[sp,-16]!
  mov w2,0
  mov w0,NOP_RET
  bl Lnum_binary
  mov w27,0
  ldr x30,[sp],16
  ret
Lnum_op_Halt:
  b Lnum_reject
Lnum_op_Jmp:
  str x30,[sp,-32]!
  mov w0,NOP_JUMP
  bl Lnum_new
  str x9,[sp,16]
  str w0,[sp,24]
  add x0,BCP,2
  bl Ljit_jump_target
  mov x1,x0
  ldr w0,[sp,24]
  bl Lnum_edge
  ldr x9,[sp,16]
  str x0,[x9,ND_IMM]
  mov w27,0
  ldr x30,[sp],32
  ret
Lnum_op_JmpIf:
  num_reads_acc w1
  num_node x3,w1
  ldrb w4,[x3,ND_OP]
  cmp w4,NOP_CONST
  b.NE 2f
  // A constant condition.
  ldr x5,[x3,ND_IMM]
  sub x6,x5,JS_TAG
  cmp x5,JS_TAG
  b.HS 1f
  fmov d0,x5
  fcmp d0,0.0
  cset w7,NE
  csel w7,wzr,w7,VS
  b 11f
1:
  cmp x6,3
  b.HI Lnum_reject
  cset w7,EQ
11:
  cmp w12,OP_JmpIfTrue
  cset w8,EQ
  cmp w7,w8
  b.EQ Lnum_op_Jmp
  ret
2:
  str x30,[sp,-32]!
  num_reads_acc w1
  mov w2,0
  mov w0,NOP_BRANCH
  bl Lnum_binary
  ldrh w12,[BCP]
  cmp w12,OP_JmpIfTrue
  cset w1,EQ
  str w1,[x9,ND_B]
  str x9,[sp,16]
  str w0,[sp,24]
  add x0,BCP,2
  bl Ljit_jump_target
  mov x1,x0
  ldr w0,[sp,24]
  bl Lnum_edge
  ldr x9,[sp,16]
  str x0,[x9,ND_IMM]
  ldr x30,[sp],32
  ret
Lnum_op_Call:
  ldr x9,[x24,NUM_INDEX]
  add x9,x9,x28,lsl 1
  ldr w12,[x9,4]
  cbnz w12,Lnum_inline
  ldrsh w12,[BCP,2]
  mvn w12,w12
  sub w12,w12,2
  ldr x7,[CTX,JIT_NREGS]
  cmp x12,x7
  b.HS Lnum_reject
  ldr w0,[STA,x12,lsl 2]
  num_node x3,w0
  ldrb w1,[x3,ND_OP]
  ldr x0,[x3,ND_IMM]
  sub x0,x0,JS_TAG
  lsr x2,x0,12
  cmp w1,NOP_CONST
  ccmp x2,0,0,EQ
  b.NE 11f
  num_is_math w0,w2
  b.LS Lnum_math
11:
  ldur x10,[BCP,6]
  cbz x10,Lnum_op_Cold
  stp x30,x10,[sp,-48]!
  // An object in the code can be freed once the callee has invalidated the
  // code, so no exit behind the call may restore it.
  ldr x8,[CTX,JIT_NREGS]
12:
  ldr w0,[STA,x8,lsl 2]
  cbz w0,13f
  num_node x3,w0
  ldrb w1,[x3,ND_OP]
  cmp w1,NOP_CONST
  b.NE 13f
  ldr x0,[x3,ND_IMM]
  lsr x0,x0,48
  mov w1,ObjTag>>48&65535
  cmp w0,w1
  b.NE 13f
  mov x0,x8
  mov x2,x28
  bl Ljit_live_at
  cbnz w0,Lnum_reject
13:
  subs x8,x8,1
  b.PL 12b
  // Operands: callee, this, then the arguments.
  ldrh w0,[BCP,4]
  cmp w0,64
  b.HI Lnum_reject
  add x0,x0,4
  lsl x0,x0,2
  bl Ljit_alloc
  str BCP,[x0],8
  str x0,[sp,16]
  mov w0,NOP_CALL
  bl Lnum_new
  stp x9,x0,[sp,24]
  ldr x10,[sp,16]
  str x10,[x9,ND_IMM]
  mov w1,NT_TAGGED
  strb w1,[x9,ND_TYPE]
  ldrsh w1,[BCP,2]
  mvn w1,w1
  sub w1,w1,2
  str w1,[sp,40]
  mov w11,0
1:
  // Slots r-2, r-1 and from r + 1 on: r is the callee frame.
  ldrh w0,[BCP,4]
  add w0,w0,2
  cmp w11,w0
  b.HS 3f
  ldr w12,[sp,40]
  add w12,w12,w11
  cmp w11,2
  cinc w12,w12,HS
  ldr x7,[CTX,JIT_NREGS]
  cmp x12,x7
  b.HS Lnum_reject
  ldr w1,[STA,x12,lsl 2]
  cbz w1,Lnum_reject
  ldr x10,[sp,16]
  str w1,[x10,x11,lsl 2]
  ldr x2,[sp,32]
  bl Lnum_use
  add w11,w11,1
  b 1b
3:
  ldrh w0,[BCP,4]
  ldr x9,[sp,24]
  str w0,[x9,ND_B]
  lsl x0,x0,3
  add x0,x0,80+15
  and x0,x0,-16
  ldr x1,[x24,NUM_AREA]
  cmp x0,x1
  csel x0,x0,x1,HI
  str x0,[x24,NUM_AREA]
  ldr x0,[x24,NUM_CALLS]
  add x0,x0,1
  str x0,[x24,NUM_CALLS]
  ldr x1,[sp,32]
  ldr x30,[sp],48
  b Lnum_acc

.macro num_row id,len,fmt,acc,token,handler,inline
  op_check \id
  .set Lnum_target,0
  .if \id >= OP_LdaUndefined && \id <= OP_LdaConst
  .long Lnum_op_literal-Lnum_handlers
  .elseif \id == OP_Undefs
  .long Lnum_op_Undefs-Lnum_handlers
  .elseif \id == OP_Ldar
  .long Lnum_op_Ldar-Lnum_handlers
  .elseif \id == OP_Star
  .long Lnum_op_Star-Lnum_handlers
  .elseif \id == OP_Mov
  .long Lnum_op_Mov-Lnum_handlers
  .elseif \id == OP_LdaGlobal
  .long Lnum_op_Global-Lnum_handlers
  .elseif \id == OP_LdaContext
  .long Lnum_op_Context-Lnum_handlers
  .elseif \id == OP_LdaLate
  .long Lnum_op_LdaLate-Lnum_handlers
  .elseif \id == OP_StaGlobal
  .long Lnum_op_StaGlobal-Lnum_handlers
  .elseif \id == OP_StaContext
  .long Lnum_op_StaContext-Lnum_handlers
  .elseif \id >= OP_Add && \id <= OP_Mod
  .long Lnum_op_Add-Lnum_handlers
  .elseif \id >= OP_BitOr && \id <= OP_Shr
  .long Lnum_op_Bit-Lnum_handlers
  .elseif \id >= OP_BitOrAny && \id <= OP_BitOrAny+5
  .long Lnum_op_Bit-Lnum_handlers
  .elseif \id >= OP_TestLt && \id <= OP_TestSne
  .long Lnum_op_Compare-Lnum_handlers
  .elseif \id == OP_Inc
  .long Lnum_op_Inc-Lnum_handlers
  .elseif \id == OP_Dec
  .long Lnum_op_Dec-Lnum_handlers
  .elseif \id == OP_Neg
  .long Lnum_op_Neg-Lnum_handlers
  .elseif \id == OP_Not
  .long Lnum_op_Not-Lnum_handlers
  .elseif \id == OP_Unary
  .long Lnum_op_Unary-Lnum_handlers
  .elseif \id == OP_ToNumeric
  .long Lnum_op_ToNumeric-Lnum_handlers
  .elseif \id == OP_Jmp || \id == OP_JmpLoop
  .long Lnum_op_Jmp-Lnum_handlers
  .elseif \id == OP_JmpIfTrue || \id == OP_JmpIfFalse
  .long Lnum_op_JmpIf-Lnum_handlers
  .elseif \id == OP_Call
  .long Lnum_op_Call-Lnum_handlers
  .elseif \id == OP_Return
  .long Lnum_op_Return-Lnum_handlers
  .elseif \id == OP_Debug
  .long Lnum_op_Debug-Lnum_handlers
  .elseif \id == OP_Halt
  .long Lnum_op_Halt-Lnum_handlers
  .elseif \id == OP_GetKeyed
  .long Lnum_op_GetKeyed-Lnum_handlers
  .elseif \id == OP_SetKeyed
  .long Lnum_op_Cold-Lnum_handlers
  .elseif \id >= OP_GetTyped && \id <= OP_GetTyped+8
  .long Lnum_op_GetTyped-Lnum_handlers
  .elseif \id >= OP_SetTyped && \id <= OP_SetTyped+8
  .long Lnum_op_SetTyped-Lnum_handlers
  .else
  .long 0
  .endif
.endm
.p2align 2
Lnum_handlers:
  op_list num_row
.purgem num_row

#include "num_inline_arm64.inc"
#include "num_builtin_arm64.inc"

Lnum_built:
  cbnz w27,Lnum_reject
#include "num_types_arm64.inc"
#include "num_places_arm64.inc"
#include "num_emit_arm64.inc"

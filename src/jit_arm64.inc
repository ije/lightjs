// One-pass compiler from bytecode to ARM64.
//
// The machine code keeps the interpreter's frame. At every bytecode
// boundary it can store its values in the frame and continue in the
// interpreter, and the interpreter can enter it at the function start or
// at a loop header. x21 is the frame bottom, so the home of a register
// has a positive offset.
//
// The compiler tracks a value per bytecode register. A value can be in a
// general register (tagged), in a float register (a number), in the home
// of a register or be a constant. Values merge into new values at jump
// targets, and loop variables stay in machine registers around the loop.
//
// Bit 31 marks an unboxed int32 result in a general register.
// At joins, each incoming edge must supply the same representation.
#define INT_EXACT   0x80000000
//
// Compiler registers: CTX context, STA current state, BCP bytecode
// cursor, J output cursor. Small helpers use x0-x7 only. x24 belongs to
// the opcode handlers, x26-x27 to Ljit_sync and x28 to Ljit_conform.
#define CTX x20
#define STA x19
#define BCP x23
#define COLD_BIAS   0x08000000

#define JIT_DESC     0
#define JIT_CODE     8
#define JIT_END      16
#define JIT_NREGS    24
#define JIT_NSLOTS   32
#define JIT_FRAME    40
#define JIT_VALUES   48
#define JIT_NVAL     56
#define JIT_FIRST    64
#define JIT_LAST     72
#define JIT_TARGETS  80
#define JIT_OUT      88
#define JIT_COLD     96
#define JIT_COLDPOS  104
#define JIT_FIX      112
#define JIT_FIXPOS   120
#define JIT_PIN      128
#define JIT_FPIN     136
#define JIT_POS      144
#define JIT_DPOS     152   // position to leave at, and for liveness
#define JIT_LIVE     160
#define JIT_ARENA_PTR    168
#define JIT_LIMIT    176
#define JIT_SSIZE    184
#define JIT_ENTRY    192
#define JIT_LOOPS    200
#define JIT_SP       208
#define JIT_BASE     216
#define JIT_MODE     224   // 1 while the output goes to the cold buffer
#define JIT_MAINPOS  232
#define JIT_SKIP     240
#define JIT_EPOCH    248
#define JIT_CANON    256
#define JIT_MERGE    264
#define JIT_NMOVES   272
#define JIT_NPLAN    280
#define JIT_SAVEN    288
#define JIT_SYNC     296   // one pending frame write per bytecode register
#define JIT_STUB     304
#define JIT_CHAIN    312   // the words the last chain check compared: 4
#define JIT_LIT      344   // 64-bit constants: base, next
#define JIT_LITPOS   352
#define JIT_LIT_HASH 0xc000  // 1024 bucket heads in the cleared context
#define LIT_LINKS   0x800000 // next pointer for each word in the literal area
#define LIT_BIAS    0x0c000000
#define JIT_LWORDS   360   // words of a live set
#define JIT_LIVESETS 368   // a live set per code unit
#define JIT_FIXED    376   // bit 3: signed integer before any branch, never overwritten
#define ASSIGNED_NUMBER 16   // bit 4 of a slot in Ljit_assigned
#define JIT_CHECKED  392   // 1: a failed check takes a cold path instead of leaving
#define JIT_NEWFIX   400   // nonzero in a call that New checked: its branch over it
#define JIT_LEAVE    408   // 1: the next exit is the planned end of loop code
#define JIT_POLY     416   // last checked receiver value, epoch and shape list
#define JIT_OUTLINE  432   // receiver and epoch, shape, vector value and register
#define JIT_ARGS     0x1d8 // the code reads incoming arguments in slots that are not live
#define JIT_ESCAPE   0x1e0 // registers read directly, outside Ldar
#define JIT_CAPTURE  0x1e8 // the context can change or eval can inspect locals
#define JIT_LAZY     0x1f0 // a local may hold a deferred closure
#define JIT_NUMERIC  0x1f8 // 1 to use only the numeric tier
#define JIT_SAVEG    0x200
#define JIT_SCOPE    0x300 // epoch and depth, value and register for each cached context
#define JIT_MOVES    0x400
#define JIT_PLAN     0x800
#define JIT_OPT      0x1000  // entry word to replace on success
#define JIT_OPLEN    0x1008
#define JIT_ENTER    0x10f8
#define JIT_VALID    0x3a00  // literal reserved for the valid word's address
#define JIT_NDEPS    0x3a08
#define JIT_DEPS     0x3a10  // JIT_MAX_DEPS pairs of prototype object and key bits, see key_bit
#define JIT_TRY      0x3310  // innermost handler offset per bytecode unit, or zero
#ifdef YOUNG_BYTES
#define JIT_YOUNG    0x3318  // newest allocation in a nursery-eligible loop
#endif
#define JIT_WATCH    0x3328  // epoch of the last dominating validity check
#define JIT_RESUMES  0x3330  // loop exits and suspensions in descending bytecode order
#define JIT_LEAF     0x3338  // tagged direct entry offset, see FNDESC_RESUME
#define JIT_KEYS     0x3340  // innermost for-in loop: home of its record and its end in the bytecode, or 0
#define CALL_OPERANDS 12     // bytes behind the opcode of Call
#define JIT_TDZ      0x5000  // value numbers checked in the current epoch
#define JIT_BINDINGS 0x6000  // global and context reads in the current epoch
#define JIT_VIEWS    0x7000  // typed array checks by value number
#define JIT_VIEW_KEYS 0x7200 // binding and element kind for each bit in STATE_VIEWS

// State: the content of the machine registers, then a record per slot.
// Slots cover bytecode registers, the accumulator, this, the callee
// and the FRAME_ARGS temporary used by Forward.
#define STATE_FMAP     128
#define STATE_EPOCH    256
// Fields that the code knows on this path, while STATE_FEPOCH is the epoch:
// object value, key (aligned offset, bit 31 for outline, or an odd name
// index for a polymorphic read), value, flags.
#define STATE_FEPOCH   260
#define STATE_FIELDS   264
#define STATE_VIEWS    392   // guarded bindings, low 32 bits for reads, high 32 for writes
#define STATE_SLOTS    400
#define SLOT_VALUE    0
#define SLOT_HOME     4     // the value its home holds
#define SLOT_FLAGS    8
#define SLOT_KEPOCH   12    // the kind is known while this is the state's epoch
#define SLOT_KIND     16
#define SLOT_PROTO    24    // with SLOT_FLAG_CHAIN: the prototype that was checked
#define SLOT_SIZE     32
#if STATE_SLOTS % 32 != 16 || SLOT_SIZE != 32
#error "Ljit_state_copy needs 32-byte blocks followed by two words"
#endif
#define SLOT_FLAG_NUM      1
#define SLOT_FLAG_BOOL     2
#define SLOT_FLAG_ARRAY    8     // the value is an array
#define KEY_VIEW    0x7fffffe0  // length and data (+8) expire at a control-flow join
#define KEY_LEN     0x7ffffff0  // in STATE_FIELDS: raw length and elements of an array
#define KEY_ELEMS   0x7ffffff8
#define SLOT_FLAG_CHAIN    4     // the prototype chain was checked for adding fields
#define SLOT_FLAG_PLAIN    16    // while the kind is known: SLOT_PROTO is the prototype and there are no other own properties
#define JIT_VAL_BITS     0     // constant, or the slot of a merged value
#define JIT_VAL_FLAGS    8
#define JIT_VAL_HELD     11    // temporary mark in the high byte of JIT_VAL_FLAGS
#define JIT_VAL_MERGE    12
#define JIT_VAL_FLAG_CONST   1
#define JIT_VAL_FLAG_NUM     2
#define JIT_VAL_FLAG_BOOL    4
#define JIT_VAL_FLAG_PHI     8
#define JIT_VAL_FLAG_RAW     16    // array data or object storage
#define JIT_VAL_FLAG_NATIVE  32    // predicted method in JIT_VAL_BITS, checked at the call
#define JIT_VAL_FLAG_METHOD  64    // predicted bytecode closure in JIT_VAL_BITS
#define JIT_VAL_FLAG_CREATED 128   // New already returned its object
#define JIT_VAL_FLAG_BYTE    256   // one padded Latin-1 cell
#define JIT_VAL_FLAG_INT     512   // signed int32, even after a spill
#define JIT_VAL_FLAG_UINT    1024  // unsigned int32
#define JIT_VAL_FLAG_CLOSURE 2048  // deferred allocation, descriptor in JIT_VAL_BITS
#define JIT_VAL_FLAG_BINDING 4096  // binding and epoch in JIT_VAL_BITS

// Bit positions in the merge record at JIT_MARK_FLAGS.
#define JIT_MARK_HEADER_BIT 0
#define JIT_MARK_LISTED_BIT 1
#define JIT_MARK_RESUME_BIT 2
#define JIT_MARK_OUTER_BIT  3
#define JIT_MARK_NO_OSR_BIT 4
#define JIT_MARK_FIRST_BIT  5     // prefer the state of the first path
#define JIT_MARK_ACC_BIT    6
#define JIT_MARK_ENTRY_MASK ((1<<JIT_MARK_RESUME_BIT)|(1<<JIT_MARK_OUTER_BIT))

#define JIT_MARK_FLAGS    0
#define JIT_MARK_END      8
#define JIT_MARK_ARRIVALS 16
#define JIT_MARK_STATE    24
#define JIT_MARK_LABEL    32
#define JIT_MARK_NEXT     40
#define JIT_MARK_POS      48
#define JIT_MARK_LATCH    56   // position of an installed JmpLoop, or 0
#define JIT_MARK_SIZE     64
#define JA_NEXT     0
#define JA_SITE     8     // branch to patch, or -1 for the code above
#define JA_STATE    16
#define JA_SIZE     24

// The record of OP_EvalVar and its modes. Mode EVAL_THROUGH + r stores
// through the owner in register r, with EVAL_THROUGH_LOAD it loads.
#define EVAL_COUNT      8    // number of objects, or below
#define EVAL_OBJECTS    16   // context depth and slot of each object
#define EVAL_GLOBAL_REF -3
#define EVAL_STORE      1
#define EVAL_DECLARE    3    // a var, 4 for a function
#define EVAL_OWNER      5    // register for the object that has the name
#define EVAL_THROUGH    6
#define EVAL_THROUGH_LOAD 0x8000

// Branch if an EvalVar with this mode replaces the accumulator when it finds
// the name. Clobbers flags.
.macro jit_eval_loads mode,label
  cmp \mode,EVAL_THROUGH
  b.LO 981f
  tbnz \mode,15,\label
  b 982f
981:
  // 0 loads and 2 deletes.
  cmp \mode,EVAL_DECLARE
  b.HS 982f
  tbz \mode,0,\label
982:
.endm

// jit_ins loads w0 from a nearby instruction literal. jit_emit also advances
// J by four bytes. Registers in op belong to the generated code.
// Both preserve flags. jit_rrr and jit_mem call encoders and overwrite x30.
// A load reaches 1 MiB, so the optimizer has its own literals.
.set JIT_FAR,0
.macro jit_ins op:vararg
.if JIT_FAR
  jit_literal Loptop_,\op
.else
  jit_literal Ljitop_,\op
.endif
.endm
.macro jit_literal prefix,op:vararg
  .ifndef "\prefix\op"
    b 991f
"\prefix\op":
    \op
991:
  .endif
  ldr w0,"\prefix\op"
.endm
.macro jit_emit op:vararg
  jit_ins \op
  str w0,[J],4
.endm
// w1 = rd, w2 = rn, w3 = rm
.macro jit_rrr op:vararg
  jit_ins \op
  bl Ljit_put
.endm
// w1 = rt, w2 = base, x3 = byte offset. Clobbers x3.
.macro jit_mem op:vararg
  jit_ins \op
  bl Ljit_putm
.endm
.macro jit_add_imm op,value,slow
  cmp \op,OP_Sub
  cneg w2,\value,EQ
  cmp w2,0
  cneg w3,w2,LT
  cmp w3,4095
  b.HI \slow
  jit_ins adds w0,w0,0
  and w2,w2,0x80000000
  orr w0,w0,w2,lsr 1
  orr w0,w0,w3,lsl 10
.endm
// Convert signed operand r to a slot in place. Clobbers x7 and flags.
.macro jit_idx r
  ldr x7,[CTX,JIT_NREGS]
  cmp \r,0
  add x7,x7,\r
  csinv \r,x7,\r,GE
.endm
.macro jit_epoch keep
  ldr x1,[CTX,JIT_EPOCH]
  add x1,x1,1
  str x1,[CTX,JIT_EPOCH]
  str w1,[STA,STATE_EPOCH]
.ifb \keep
  str xzr,[STA,STATE_VIEWS]
.endif
.endm

// x0 = descriptor, x1 = bytecode pc, x2 = entry word in the descriptor
// or loop. Returns the machine code in x0, or 0.
// Preserves x19-x29 and SP. Treat caller-saved registers and flags as
// scratch. Ljit_fail unwinds nested helpers directly using JIT_SP.
Ljit_compile:
  mov x3,0
  b 1f
Lopt_compile:
  mov x3,x2
  b 1f
// The same for a function or loop that the other optimizer gave up on.
Lnum_compile:
  add x3,x2,1
1:
#ifdef LJS_VM_NOJIT
  mov x0,0
  ret
#endif
  // Reject large frames before acquiring an arena that needs recycling.
  ldr x9,[x0,FNDESC_FRAME]
  cmp x9,4000
  b.LO 1f
  mov x0,0
  ret
1:
#ifdef LJS_VM_DEBUG
  stp x0,x1,[sp,-48]!
  stp x2,x3,[sp,16]
  str x30,[sp,32]
  system(js_vm_debug_allow)
  mov x9,x0
  ldr x30,[sp,32]
  ldp x2,x3,[sp,16]
  ldp x0,x1,[sp],48
  cbnz x9,1f
  mov x0,0
  ret
1:
#endif
  sub sp,sp,112
  stp x19,x20,[sp]
  stp x21,x22,[sp,16]
  stp x23,x30,[sp,32]
  stp x24,x26,[sp,48]
  stp x27,x28,[sp,64]
  stp x0,x1,[sp,80]
  stp x2,x3,[sp,96]
  system(js_jit_arena)
  cbz x0,Ljit_return
  mov CTX,x0
  mov x9,sp
  str x9,[CTX,JIT_SP]
  str x0,[CTX,JIT_BASE]
  ldr x9,[sp,104]
  and x10,x9,1
  sub x9,x9,x10
  str x9,[CTX,JIT_OPT]
  str x10,[CTX,JIT_NUMERIC]
  ldp x1,x2,[sp,80]
  str x1,[CTX,JIT_DESC]
  ldr x3,[x1,FNDESC_CODE]
  ldr x4,[x1,FNDESC_CODE_END]
  stp x3,x4,[CTX,JIT_CODE]
  sub x2,x2,x3
  str x2,[CTX,JIT_ENTRY]
  ldr x5,[x1,FNDESC_FRAME]
  str x5,[CTX,JIT_FRAME]
  lsr x6,x5,3
  add x7,x6,FRAME_ARGS/8+1
  stp x6,x7,[CTX,JIT_NREGS]
  mov x8,SLOT_SIZE
  mul x8,x7,x8
  add x8,x8,STATE_SLOTS
  str x8,[CTX,JIT_SSIZE]
  add J,x0,0x10000
  str J,[CTX,JIT_OUT]
  mov x11,0x1010000
  add x9,x0,x11
  stp x9,x9,[CTX,JIT_COLD]
  mov x11,0x2010000
  add x9,x0,x11
  mov x10,1
  stp x9,x10,[CTX,JIT_VALUES]
  str x10,[CTX,JIT_EPOCH]
  mov x11,0x3010000
  add x9,x0,x11
  stp x9,x9,[CTX,JIT_FIX]
  mov x9,JIT_LOG
  add x9,x0,x9
  mov x10,1<<32
  stp x10,x1,[x9]
  str xzr,[x9,LOG_FRAME+8]
  mov x10,-1
  add x9,x9,LOG_ITEMS-16
  str x10,[x9]
  mov x11,0x4010000
  add x9,x0,x11
  mov x11,0xf000000
  add x10,x0,x11
  stp x9,x10,[CTX,JIT_ARENA_PTR]
  stp x10,x10,[CTX,JIT_LIT]
  mov x0,x1
  bl Ljit_handler_table
  str x0,[CTX,JIT_TRY]
  ldr x7,[CTX,JIT_NSLOTS]
  lsl x0,x7,2
  bl Ljit_alloc
  str x0,[CTX,JIT_FIRST]
  ldr x1,[CTX,JIT_NSLOTS]
  mov w2,-1
1:
  subs x1,x1,1
  str w2,[x0,x1,lsl 2]
  b.NE 1b
  ldr x1,[CTX,JIT_DESC]
  ldr x1,[x1,FNDESC_NPARAMS]
  cbz x1,2f
1:
  subs x1,x1,1
  str wzr,[x0,x1,lsl 2]
  b.NE 1b
2:
  ldr x0,[CTX,JIT_NSLOTS]
  lsl x0,x0,2
  bl Ljit_alloc
  str x0,[CTX,JIT_LAST]
  ldr x0,[CTX,JIT_NSLOTS]
  bl Ljit_alloc
  str x0,[CTX,JIT_ESCAPE]
  ldp x1,x2,[CTX,JIT_CODE]
  sub x0,x2,x1
  lsl x0,x0,2
  add x0,x0,16
  bl Ljit_alloc
  str x0,[CTX,JIT_TARGETS]
  bl Ljit_prepass
  adr x1,Lop_length
  str x1,[CTX,JIT_OPLEN]
  adr x1,Linterp_enter
  str x1,[CTX,JIT_ENTER]
  ldr x0,[CTX,JIT_OPT]
  cbz x0,1f
  b Lnum_build
1:
  // OSR needs the full function's live sets, but emits only the hot loop.
  ldr x9,[CTX,JIT_ENTRY]
  cbz x9,2f
  ldr x10,[CTX,JIT_TARGETS]
  lsr x9,x9,1
  ldr x10,[x10,x9,lsl 3]
  ldr x9,[x10,JIT_MARK_END]
  ldr x10,[CTX,JIT_CODE]
  add x9,x9,JMPLOOP_SIZE+2
  add x9,x10,x9
  str x9,[CTX,JIT_END]
2:
  ldr x0,[CTX,JIT_NREGS]
  lsl x0,x0,4
  bl Ljit_alloc
  str x0,[CTX,JIT_SYNC]
  // The first state: every value is in its home.
  ldr x0,[CTX,JIT_SSIZE]
  bl Ljit_alloc
  mov STA,x0
  mov w1,1
  str w1,[STA,STATE_EPOCH]
  str wzr,[STA,STATE_FEPOCH]
  mov x24,0
1:
  ldr x9,[CTX,JIT_NREGS]
  add x10,x9,3
  cmp x24,x10
  b.HS 3f
  cmp x24,x9
  b.EQ 2f
  b.HI 4f
  ldr x11,[CTX,JIT_ENTRY]
  cbnz x11,4f
  ldr x11,[CTX,JIT_DESC]
  ldr x11,[x11,FNDESC_NPARAMS]
  cmp x24,x11
  b.HS 2f
4:
  mov w0,0
  mov x1,0
  bl Ljit_newval
  mov x1,SLOT_SIZE
  madd x1,x24,x1,STA
  str w0,[x1,STATE_SLOTS+SLOT_VALUE]
  str w0,[x1,STATE_SLOTS+SLOT_HOME]
2:
  add x24,x24,1
  b 1b
3:
#ifndef LJS_VM_NOOPT
  ldr x9,[CTX,JIT_ENTRY]
  cbnz x9,4f
  ldr x0,[CTX,JIT_CODE]
  ldr x1,[CTX,JIT_END]
  bl Ljit_candidate
  cbnz w0,52f
51:
  bl Lnum_candidate
  cbz w0,4f
52:
  ldr x2,[CTX,JIT_DESC]
  add x2,x2,FNDESC_COUNTER
  mov w1,16
  bl Ljit_imm
  jit_emit ldr w17,[x16]
  jit_emit subs w17,w17,1
  jit_emit str w17,[x16]
  jit_emit b.NE .+16
  jit_emit mov x15,0
  jit_emit ldr x16,[x22,RT_OPT]
  jit_emit br x16
4:
#endif
  bl Ljit_base
  mov x9,1
  str x9,[CTX,JIT_LIVE]
  ldr x9,[CTX,JIT_CODE]
  ldr x10,[CTX,JIT_ENTRY]
  add BCP,x9,x10
Ljit_main:
  ldr x9,[CTX,JIT_END]
  cmp BCP,x9
  b.HS Ljit_finish
  ldr x10,[CTX,JIT_CODE]
  sub x10,BCP,x10
  str x10,[CTX,JIT_POS]
  str x10,[CTX,JIT_DPOS]
  mov w0,w10
  mov w1,0
  bl Ljit_place
  ldr x10,[CTX,JIT_POS]
  ldr x11,[CTX,JIT_TARGETS]
  lsr x12,x10,1
  ldr x0,[x11,x12,lsl 3]
  cbz x0,1f
  // A folded branch can leave only the fallthrough edge.
  ldr x9,[x0,JIT_MARK_FLAGS]
  tbnz x9,JIT_MARK_HEADER_BIT,4f
  tbnz x9,JIT_MARK_RESUME_BIT,4f
  ldr x9,[x0,JIT_MARK_ARRIVALS]
  cbz x9,1f
4:
#ifndef LJS_VM_NOOPT
  bl Ljit_loop_entry
#endif
  bl Ljit_merge
1:
  ldrh w12,[BCP],2
  ldr x9,[CTX,JIT_LIVE]
  cbz x9,3f
  ldr x9,[CTX,JIT_SKIP]
  cbz x9,5f
  sub x9,x9,1
  str x9,[CTX,JIT_SKIP]
  b 3f
5:
  str xzr,[CTX,JIT_PIN]
  str xzr,[CTX,JIT_FPIN]
  // Branches and constants reach 1 MiB.
  ldr x9,[CTX,JIT_OUT]
  sub x9,J,x9
  cmp x9,0x70000
  b.HS Ljit_fail
  ldp x9,x10,[CTX,JIT_COLD]
  sub x9,x10,x9
  cmp x9,0x70000
  b.HS Ljit_fail
  ldr x9,[CTX,JIT_TRY]
  cbz x9,2f
  // Operations that can call out on a cold path must materialize
  // handler inputs before the split. Direct calls already sync.
  cmp w12,OP_GetNamed
  b.HS 11f
  cmp w12,OP_Call
  b.NE 2f
  ldur x10,[BCP,4]
  tbnz x10,63,11f
  cbnz x10,2f
11:
  ldr x10,[CTX,JIT_POS]
  add x10,x9,x10,lsl 1
  ldr w10,[x10]
  cbz w10,2f
  mov w0,1
  bl Ljit_sync
  ldurh w12,[BCP,-2]
2:
  // Handlers enter with BCP at the operands and JIT_POS at the opcode
  // offset. They emit through J. Lop_length skips the operands on return.
  adr x9,Ljit_handlers
  ldrsw x10,[x9,x12,lsl 2]
  cbz x10,Ljit_fail
  add x9,x9,x10
  blr x9
3:
  ldurh w12,[BCP,-2]
  adr x9,Lop_length
  ldrb w10,[x9,x12]
  add BCP,BCP,x10
  b Ljit_main

// Put the cold code after the main code, link and publish.
Ljit_finish:
  ldr x9,[CTX,JIT_LIVE]
  cbz x9,1f
  jit_emit brk 5
1:
  ldr x9,[CTX,JIT_OUT]
  sub x10,J,x9
  ldp x11,x12,[CTX,JIT_COLD]
2:
  cmp x11,x12
  b.HS 3f
  ldr w0,[x11],4
  str w0,[J],4
  b 2b
3:
  str x10,[CTX,JIT_COLDPOS]
  // The constants follow the cold code.
  sub x15,J,x9
  ldp x11,x12,[CTX,JIT_LIT]
  ldr x13,[CTX,JIT_VALID]
  cbz x13,31f
  sub x13,x13,x11
  add x13,x13,x15
  str x13,[CTX,JIT_VALID]
31:
  cmp x11,x12
  b.HS 32f
  ldr x0,[x11],8
  str x0,[J],8
  b 31b
32:
  ldp x13,x14,[CTX,JIT_FIX]
4:
  cmp x13,x14
  b.HS 7f
  ldp x0,x1,[x13],16
  mov x2,COLD_BIAS
  cmp x0,x2
  b.LO 5f
  sub x0,x0,x2
  add x0,x0,x10
5:
  mov x3,LIT_BIAS
  cmp x1,x3
  b.LO 51f
  sub x1,x1,x3
  add x1,x1,x15
  b 6f
51:
  cmp x1,x2
  b.LO 6f
  sub x1,x1,x2
  add x1,x1,x10
6:
  sub x1,x1,x0
  asr x1,x1,2
  ldr w3,[x9,x0]
  and w4,w3,0x7c000000
  mov w5,0x14000000
  cmp w4,w5
  b.NE 61f
  and w1,w1,0x3ffffff
  orr w3,w3,w1
  b 62f
61:
  and w1,w1,0x7ffff
  orr w3,w3,w1,lsl 5
62:
  str w3,[x9,x0]
  b 4b
7:
  // Only a watched prototype can invalidate code with live frames.
  // Without one, skip the checks after calls.
  ldr x0,[CTX,JIT_OPT]
  cbz x0,70f
  add x1,CTX,0x3000
  add x1,x1,JIT_DEPS-0x3000
  ldr x2,[CTX,JIT_NDEPS]
64:
  cbz x2,65f
  ldr x0,[x1],16
  sub x2,x2,1
  lsr x0,x0,48
  cmp x0,SHAPE_KIND
  ccmp x0,0,4,NE
  b.NE 64b
  b 70f
65:
  jit_ins ldr w16,[x16]
  mov w1,w0
  jit_ins b .+12
  add x2,x9,4
  add x3,x9,x10
66:
  cmp x2,x3
  b.HS 70f
  ldr w4,[x2],4
  cmp w4,w1
  b.NE 66b
  // The word before loads the address of this block's valid word.
  ldur w4,[x2,-8]
  lsr w5,w4,24
  cmp w5,0x58
  b.NE 66b
  sbfx x5,x4,5,19
  sub x6,x2,8
  add x5,x6,x5,lsl 2
  sub x5,x5,x9
  ldr x6,[CTX,JIT_VALID]
  cmp x5,x6
  b.NE 66b
  str w0,[x2,-8]
  b 66b
70:
  // Keep the offsets with the code. A loop may outlive this baseline.
  ldr x10,[CTX,JIT_RESUMES]
  cbz x10,73f
  sub x11,J,x9
  str x11,[CTX,JIT_RESUMES]
71:
  ldr w11,[x10,JIT_MARK_POS]
  ldr w12,[x10,JIT_MARK_LABEL]
  stp w11,w12,[J],8
  ldr x10,[x10,JIT_MARK_NEXT]
  cbnz x10,71b
  str wzr,[J],4
73:
  mov x0,S
  mov x1,x9
  sub x2,J,x9
  ldr x3,[sp,96]
  mov x4,sp
  add x5,CTX,0x3000
  add x5,x5,JIT_VALID-0x3000
  ldr x6,[sp,80]
  add x7,x6,FNDESC_JIT
  cmp x3,x7
  add x6,x6,FNDESC_COUNTER
  sub x7,x3,4
  csel x6,x6,x7,EQ
  system(js_vm_publish)
  cbz x0,74f
  ldr x9,[sp,80]
  ldr x11,[sp,96]
  add x10,x9,FNDESC_JIT
  cmp x11,x10
  b.NE 74f
  ldr w10,[CTX,JIT_RESUMES]
  ldr w11,[CTX,JIT_LEAF]
  orr w10,w10,w11
  str w10,[x9,FNDESC_RESUME]
74:
  cbz x0,75f
  str x0,[sp,96]
  mov x2,x0
  mov x0,S
  mov x1,JIT_LOG
  add x1,x1,CTX
  ldr x3,[CTX,JIT_COLDPOS]
  system(js_vm_places)
  ldr x0,[sp,96]
75:
#ifdef LJS_VM_OPT_DEBUG
  ldr x1,[CTX,JIT_TRY]
  cbz x1,8f
  cbz x0,8f
  str x0,[sp,96]
  ldr x0,[CTX,JIT_ENTRY]
  ldr x1,[CTX,JIT_OPT]
  system(js_vm_try_code)
  ldr x0,[sp,96]
8:
#endif
#ifdef LJS_VM_DEBUG
  // A place for a debugger breakpoint: x0 = code, x1 = size.
  str x0,[sp,96]
  ldr x9,[CTX,JIT_OUT]
  sub x1,J,x9
  ldp x2,x3,[CTX,JIT_CODE]
  ldr x4,[CTX,JIT_ENTRY]
  ldr x5,[CTX,JIT_LIVESETS]
  ldr x6,[CTX,JIT_LWORDS]
  ldr x7,[CTX,JIT_NREGS]
  system(js_vm_debug_code)
  ldr x0,[sp,96]
#endif
  b Ljit_done
Ljit_fail:
#ifdef LJS_VM_DEBUG
  mov x0,x30
  ldr x1,[CTX,JIT_POS]
  ldr x2,[CTX,JIT_CODE]
  mov x3,x11
  // The rest in a record: end, live sets, their words, registers, the
  // state, the common state, the values, x28.
  sub sp,sp,64
  ldr x4,[CTX,JIT_END]
  ldr x5,[CTX,JIT_LIVESETS]
  stp x4,x5,[sp]
  ldr x4,[CTX,JIT_LWORDS]
  ldr x5,[CTX,JIT_NREGS]
  stp x4,x5,[sp,16]
  ldr x4,[CTX,JIT_CANON]
  stp STA,x4,[sp,32]
  ldr x4,[CTX,JIT_VALUES]
  stp x4,x28,[sp,48]
  mov x4,sp
  system(js_vm_debug_fail)
  add sp,sp,64
#endif
  ldr x9,[CTX,JIT_SP]
  mov sp,x9
  mov x0,0
Ljit_done:
  str x0,[sp,96]
  // Clear the record, the values and the arena for the next compile.
  ldr x0,[CTX,JIT_BASE]
  mov x1,0x10000
  mov x9,0x2010000
  add x2,x0,x9
  ldr x3,[CTX,JIT_NVAL]
  add x3,x2,x3,lsl 4
  mov x9,0x4010000
  add x4,x0,x9
  ldr x5,[CTX,JIT_ARENA_PTR]
  system(js_jit_recycle)
  ldr x0,[sp,96]
Ljit_return:
  ldp x19,x20,[sp]
  ldp x21,x22,[sp,16]
  ldp x23,x30,[sp,32]
  ldp x24,x26,[sp,48]
  ldp x27,x28,[sp,64]
  add sp,sp,112
  ret

// x0 = size. Returns an 8-byte aligned zeroed block in x0 or jumps to
// Ljit_fail. Clobbers x1-x3 and flags. Keeps CTX, STA, BCP and J.
Ljit_alloc:
  add x0,x0,7
  and x0,x0,-8
  ldp x1,x3,[CTX,JIT_ARENA_PTR]
  add x2,x1,x0
  cmp x2,x3
  b.HI Ljit_fail
  str x2,[CTX,JIT_ARENA_PTR]
  mov x0,x1
  ret

#include "jit_analysis_arm64.inc"
#include "jit_values_arm64.inc"
#include "jit_regalloc_arm64.inc"
#include "jit_exit_arm64.inc"
#include "jit_edges_arm64.inc"
#include "jit_merge_arm64.inc"

// Opcode handlers enter with BCP pointing at the operands.
#include "jit_slots_arm64.inc"
#include "jit_numeric_arm64.inc"
#include "jit_compare_arm64.inc"
#include "jit_unary_arm64.inc"
#include "jit_control_arm64.inc"
#include "jit_arguments_arm64.inc"
#include "jit_eval_arm64.inc"
#include "jit_construct_arm64.inc"
#include "jit_calls_arm64.inc"
#include "jit_native_arm64.inc"
#include "date_jit_arm64.inc"
#include "jit_dispatch_arm64.inc"
#include "jit_store_arm64.inc"
#include "jit_load_arm64.inc"
#include "jit_poly_arm64.inc"
#include "jit_fields_arm64.inc"
#include "jit_equality_arm64.inc"
#include "jit_field_cache_arm64.inc"
#include "jit_objects_arm64.inc"
#include "jit_private_arm64.inc"
#include "jit_elements_arm64.inc"
#include "jit_iteration_arm64.inc"
#include "jit_typed_arm64.inc"
#include "jit_view_arm64.inc"
#include "jit_element_store_arm64.inc"

// Register operands: 1 one, 2 two, 3 call, 4 range, 5 jump, 6 new,
// 7 iterator record, 8 iterator record and jump.
.macro jit_fmt id,len,fmt,acc,token,handler,inline
  op_check \id
  .byte \fmt
.endm
Ljit_opfmt:
  op_list jit_fmt
.purgem jit_fmt
// The accumulator: 1 read, 2 written without a read, 0 untouched.
.macro jit_acc id,len,fmt,acc,token,handler,inline
  op_check \id
  .byte \acc
.endm
Ljit_opacc:
  op_list jit_acc
.purgem jit_acc
// Operator tokens of the generic forms.
.macro jit_token id,len,fmt,acc,token,handler,inline
  op_check \id
  .byte \token
.endm
Ljit_optoken:
  op_list jit_token
.purgem jit_token
.p2align 2
.macro jit_handler id,len,fmt,acc,token,handler,inline
  op_check \id
  .ifc \handler,0
  .long 0
  .else
  .long \handler-Ljit_handlers
  .endif
.endm
Ljit_handlers:
  op_list jit_handler
.purgem jit_handler

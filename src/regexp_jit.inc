// Compile a matcher program to machine code. One emitter per instruction
// keeps the frame, the choices and the undo entries of the interpreter, but
// choices hold machine addresses. Code is traced from the start of the
// program. A program address can have two entries: state 0 knows nothing,
// state 1 has the ASCII unit at the input pointer in register A.
// A branch goes to the queue as {end of the branch, address, kind}. The kind
// is the state of the target or the emitter of a rare path. Paths that the
// queue asks for are emitted once, behind the code before them.
//
// Emitters: P = address after the pair, B = operand, J = output, K = header,
// R = the state below. They clobber A-H, T and end in Lrxj_trace to go on at
// P or in Lrxj_work.
// Machine code: P = input, K = match frame, R = end of the input, A = unit,
// D and E = first and shortest end of a run, F = count, G = limit of a run.
#define RXJ_BASE 0
#define RXJ_LIMIT 8
#define RXJ_PROG 16
#define RXJ_TAIL 24
#define RXJ_HEAD 32
#define RXJ_LOADED 40
#define RXJ_SETS 48     // number of sets in the tables
#define RXJ_FAIL 56     // take the newest choice
#define RXJ_OVER 64
#define RXJ_ENTRY 72
#define RXJ_SHAPE 80    // kind of the current set
#define RXJ_LOW 88      // first member or index in the tables
#define RXJ_SPAN 96     // last member minus the first
#define RXJ_INVERT 104  // test the complement
#define RXJ_TEMP 112
#define RXJ_TABLES 120
#define RXJ_SLOT 128    // slot of the stack pointer
#define RXJ_WIDE 136    // number of ranges below
#define RXJ_OTHERS 144  // the ranges are those outside the set
#define RXJ_MAP 152     // two code offsets for each 16 bytes of the program
#define RXJ_QUEUE_END 160
#define RXJ_ARENA 168
#define RXJ_ARENA_SIZE 176
#define RXJ_RANGES 184  // units above ASCII, first and last
// A scan passes the units in its ranges, or those outside of them. A range has a
// first unit and the distance of the last one. The first range fills the rest.
#define SCAN_RANGES 6
#define SCAN_FLIP 24    // 0 passes the units outside of the ranges, else -1
#define SCAN_COUNT 28   // number of ranges
#define SCAN_SIZE 32
#define SCAN_FEW 3      // ranges for the shorter loop
#define SCAN_ASCII 1    // results of Lrxj_scan_set
#define SCAN_WIDE 2
#define RXJ_SITES (RXJ_RANGES+RXJ_WIDE_MAX*16)
#define RXJ_WIDE_MAX 9
#define RXJ_SCAN (RXJ_SITES+RXJ_WIDE_MAX*8)  // units that a scan passes
#define RXJ_SET (RXJ_SCAN+SCAN_SIZE)
#define RXJ_MAX_TABLES 128
#define RXJ_LOCALS 0x5000  // the state above and the sets in the tables
.if RXJ_SET+RXJ_MAX_TABLES*8*16 > RXJ_LOCALS
.error "too many sets"
.endif
// One arena has the map, the queue and the code. Their sizes follow from that
// of the program. All branches and addresses in the code reach 1 MB on ARM64.
#define RXJ_PROGRAM 0x100000
#define RXJ_QUEUE_SPARE 0x4000
#define RXJ_CODE_SPARE 0x8000
#define RXJ_CODE_MAX 0xf0000
#define RXJ_STACK 0x30000  // largest arena on the stack
#define RXJ_CAPTURES 250
#define RXJ_FRAME 0x7000  // slots that one instruction can reach
#define SWITCH_SEARCH 4  // most arms without a table
#define SWITCH_ENTRY 32  // entry of the table for the first branch behind it
#define RXJ_REPEATS 0x100000
#define RXJ_LEAST 4  // longest minimum without a call
#define SHAPE_RANGE 0
#define SHAPE_TABLE 1
#define SHAPE_ANY 2
#define SHAPE_NONE 3
#define RXJ_SCALAR 16  // units of a run before vectors pay off
#define RXC_ALWAYS 16
#define RXC_NEVER 17
// Registers and conditions of the machine code.
#ifdef __aarch64__
#define RR_A 0
#define RR_B 1
#define RR_C 2
#define RR_D 3
#define RR_E 4
#define RR_F 5
#define RR_G 6
#define RR_T 8
#define RR_P 19
#define RR_K 20
#define RR_R 23
#define RXC_EQ 0
#define RXC_NE 1
#define RXC_HS 2
#define RXC_LO 3
#define RXC_HI 8
#define RXC_LS 9
#else
#define RR_A 0
#define RR_B 6
#define RR_C 2
#define RR_D 1
#define RR_E 8
#define RR_F 9
#define RR_G 10
#define RR_T 7
#define RR_P 12
#define RR_K 13
#define RR_R 3
#define RXC_LO 2
#define RXC_HS 3
#define RXC_EQ 4
#define RXC_NE 5
#define RXC_LS 6
#define RXC_HI 7
#endif

.macro rxj_out name,first,second
  imm(A,\first)
  imm(B,\second)
  invoke(Lrxo_\name)
.endm
// Branch on COND to a pc in a register or to a rare path of this pc.
.macro rxj_to cond,kind,pc
  imm(C,\cond)
  imm(A,\kind)
  mov B,\pc
  invoke(Lrxj_to)
.endm
.macro rxj_rare cond,name
  imm(C,\cond)
  addr(A,Lrxj_\name)
  mov B,P
  minus(B,16)
  invoke(Lrxj_to)
.endm
.macro rxj_fail cond
  imm(C,\cond)
  invoke(Lrxj_fail_if)
.endm
.macro rxj_call name,operand
  mov B,\operand
  addr(A,Lrx_native_\name)
  invoke(Lrxo_call)
.endm
// Leave the end of a forward branch in one stack pair for rxj_here.
.macro rxj_ahead cond
  imm(C,\cond)
  invoke(Lrxo_branch)
  keep(J,J)
.endm
.macro rxj_here
  take(A,B)
  mov B,J
  invoke(Lrxo_patch)
.endm
// Remember this place as an entry at PC. CLOBBERS A-C.
.macro rxj_entry state,pc
  mov A,\pc
  imm(B,\state)
  invoke(Lrxj_map)
  ld(C,R,RXJ_BASE)
  mov A,J
  minus(A,C)
  st32(a,B,0)
.endm
.macro rxj_plain
  imm(A,0)
  st(A,R,RXJ_LOADED)
.endm
.macro rxj_move bytes
  imm(A,RR_P)
  imm(B,RR_P)
  imm(C,\bytes)
  invoke(Lrxo_add)
.endm
.macro rxj_check_end
  rxj_out cmp,RR_P,RR_R
.endm

#ifdef __aarch64__
#include "regexp_jit_arm64.inc"
#else
#include "regexp_jit_x64.inc"
#endif

// In: A = header. Out: A = code word for [header,80], or zero
// Clobbers: B-H, T. Preserves: P, K, J, S, R
Lregexp_jit:
  entry
  keep(P,K)
  keep(J,J)
  mov K,A
  imm(A,0)
  ld(D,K,120)
  cmp D,RXJ_PROGRAM
  hi 9f
  ld(D,K,112)
  cmp D,RXJ_FRAME
  hi 9f
  ld(D,K,16)
  cmp D,RXJ_CAPTURES
  hi 9f
  invoke(Lregexp_follow)
  ld(D,K,16)
  imm(A,0)
  minus(SP,RXJ_LOCALS)
  mov R,SP
  st(A,R,RXJ_LOADED)
  st(A,R,RXJ_SETS)
  shlq(D,4)
  plus(D,96)
  st(D,R,RXJ_SLOT)
  invoke(Lrxj_sizes)
  imm(B,0)
  st(B,R,RXJ_ARENA)
  // Most programs are small enough for the stack.
  cmp A,RXJ_STACK
  hi 1f
  minus(SP,A)
  mov A,SP
  jump 2f
1:
  system(js_vm_arena)
  st(A,R,RXJ_ARENA)
  jz(A,8f)
2:
  invoke(Lrxj_place)
  ld(P,K,104)
  st(P,R,RXJ_PROG)
  invoke(Lrxo_start)
  // Every attempt starts here. The first choice ends it.
  rxj_entry 1,P
  rxj_out store,RR_P,80
  imm(A,0)
  mov B,P
  invoke(Lrxj_push)
  ld(B,R,RXJ_SLOT)
  invoke(Lrxo_save_sp)
  plus(P,16)

// Emit the instructions from P until this state of one exists.
Lrxj_trace:
  ld(A,R,RXJ_LIMIT)
  cmp J,A
  hi Lrxj_reject
  mov A,P
  ld(B,R,RXJ_LOADED)
  invoke(Lrxj_map)
  ld(C,R,RXJ_BASE)
  cmp A,0
  ne 1f
  mov A,J
  minus(A,C)
  st32(a,B,0)
  ld(A,P,0)
  ld(B,P,8)
  plus(P,16)
  ld32(c,A,-4)
  cmp C,0
  eq Lrxj_reject
  plus(A,C)
  goto(A)
1:
  plus(A,C)
  keep(A,A)
  imm(C,RXC_ALWAYS)
  invoke(Lrxo_branch)
  take(B,C)
  mov A,J
  invoke(Lrxo_patch)
Lrxj_work:
  ld(A,R,RXJ_HEAD)
  ld(B,R,RXJ_TAIL)
  cmp A,B
  eq Lrxj_done
  ld(P,A,8)
  ld(C,A,16)
  cmp C,1
  hi 2f
  st(C,R,RXJ_LOADED)
  mov B,C
  mov A,P
  invoke(Lrxj_map)
  cmp A,0
  eq Lrxj_trace
  ld(B,R,RXJ_BASE)
  plus(B,A)
  ld(C,R,RXJ_HEAD)
  ld(A,C,0)
  plus(C,24)
  st(C,R,RXJ_HEAD)
  invoke(Lrxo_patch)
  jump Lrxj_work
2:
  ld(B,R,RXJ_LIMIT)
  cmp J,B
  hi Lrxj_reject
  keep(C,C)
  mov C,A
  ld(A,C,0)
  plus(C,24)
  st(C,R,RXJ_HEAD)
  mov B,J
  invoke(Lrxo_patch)
  ld(B,P,8)
  plus(P,16)
  take(A,C)
  goto(A)

Lrxj_reject:
  mov SP,R
  imm(A,0)
  jump 7f
Lrxj_done:
  ld(B,R,RXJ_BASE)
  mov C,J
  minus(C,B)
  plus(C,15)
  mask(C,-16)
  mov A,S
  system(js_publish_regexp)
  mov SP,R
  cmp A,0
  eq 7f
  ld(B,R,RXJ_ENTRY)
  ld(C,R,RXJ_BASE)
  minus(B,C)
  plus(A,B)
7:
  ld(B,R,RXJ_ARENA)
  jz(B,8f)
  keep(A,A)
  mov A,B
  ld(B,R,RXJ_ARENA_SIZE)
  system(js_vm_release)
  take(A,B)
8:
  plus(SP,RXJ_LOCALS)
9:
  take(J,B)
  take(P,K)
  leave

// In: R = state, K = header
// Out: A = bytes of the arena for the program. The state has its parts as
//   offsets. Clobbers: B-D. Preserves: the rest
Lrxj_sizes:
  // A set needs 24 bytes of program, so these tables suffice up to the limit.
  ld(D,K,120)
  mov C,D
  shrq(C,7)
  plus(C,1)
  cmp C,RXJ_MAX_TABLES
  ls 1f
  imm(C,RXJ_MAX_TABLES)
1:
  st(C,R,RXJ_TABLES)
  // Queue entries have 24 bytes. An instruction adds at most four of them.
  mov B,D
  shrq(B,1)
  plus(B,15)
  mask(B,-16)
  st(B,R,RXJ_HEAD)
  mov A,D
  shlq(A,1)
  plus(D,A)
  shlq(D,1)
  plus(D,RXJ_QUEUE_SPARE)
  mask(D,-16)
  plus(D,B)
  st(D,R,RXJ_BASE)
  shlq(A,1)
  plus(A,RXJ_CODE_SPARE)
  imm(C,RXJ_CODE_MAX)
  cmp A,C
  ls 2f
  mov A,C
2:
  plus(A,D)
  mask(A,-16)
  st(A,R,RXJ_ARENA_SIZE)
  ret

// Use the arena at A. In: R = state after Lrxj_sizes
// Out: J = place of the first code. The map and the tables have zeros.
// Clobbers: A-D. Preserves: the rest
Lrxj_place:
  st(A,R,RXJ_MAP)
  ld(B,R,RXJ_HEAD)
  plus(B,A)
  st(B,R,RXJ_HEAD)
  st(B,R,RXJ_TAIL)
  ld(D,R,RXJ_ARENA_SIZE)
  plus(D,A)
  minus(D,2048)
  st(D,R,RXJ_LIMIT)
  imm(D,0)
1:
  st(D,A,0)
  st(D,A,8)
  plus(A,16)
  cmp A,B
  lo 1b
  ld(J,R,RXJ_BASE)
  ld(A,R,RXJ_MAP)
  plus(J,A)
  st(J,R,RXJ_BASE)
  mov B,J
  minus(B,24)
  st(B,R,RXJ_QUEUE_END)
  ld(C,R,RXJ_TABLES)
  shlq(C,7)
  plus(C,J)
2:
  st(D,J,0)
  st(D,J,8)
  plus(J,16)
  cmp J,C
  lo 2b
  ret

// In: A = program address, B = state
// Out: A = offset of its code or zero, B = map entry
// Clobbers: C
Lrxj_map:
  ld(C,R,RXJ_PROG)
  minus(A,C)
  shrq(A,1)
  shlq(B,2)
  plus(B,A)
  ld(C,R,RXJ_MAP)
  plus(B,C)
  ld32(a,B,0)
  ret

// In: A = kind, B = program address, C = condition
// Clobbers: A-H, T
Lrxj_to:
  cmp C,RXC_NEVER
  eq 1f
  entry
  keep(A,B)
  invoke(Lrxo_branch)
  take(A,B)
  invoke(Lrxj_queue)
  leave
1:
  ret
// Queue the branch or address that ends at J. CLOBBERS C, D.
Lrxj_queue:
  ld(C,R,RXJ_TAIL)
  ld(D,R,RXJ_QUEUE_END)
  cmp C,D
  hi Lrxj_reject
  st(J,C,0)
  st(B,C,8)
  st(A,C,16)
  plus(C,24)
  st(C,R,RXJ_TAIL)
  ret

Lrxj_fail_if:
  ld(B,R,RXJ_FAIL)
// Branch to the code at B on the condition C.
Lrxj_back:
  cmp C,RXC_NEVER
  eq 1f
  entry
  keep(B,B)
  invoke(Lrxo_branch)
  take(B,C)
  mov A,J
  invoke(Lrxo_patch)
  leave
1:
  ret

// Push a choice of the program address B in state A with the input.
Lrxj_push:
  imm(D,RR_P)
Lrxj_push_with:
  entry
  keep(D,D)
  keep(A,B)
  invoke(Lrxo_address)
  take(A,B)
  invoke(Lrxj_queue)
  imm(A,RR_T)
  take(B,C)
  invoke(Lrxo_push)
  leave

// Describe the set at A for Lrxo_test. A range excludes other than ASCII
// by itself. Everything else needs a test for ASCII first.
// Out: A = shape. Clobbers: B-H, T
Lrxj_shape:
  entry
  ld(E,A,0)
  ld(F,A,8)
  imm(A,0)
  st(A,R,RXJ_INVERT)
  invoke(Lrxj_range)
  imm(A,SHAPE_RANGE)
  cmp B,0
  ne 8f
  imm(A,SHAPE_NONE)
  mov B,E
  bits(B,F)
  cmp B,0
  eq 8f
  imm(G,-1)
  xorq(E,G)
  xorq(F,G)
  imm(A,SHAPE_ANY)
  mov B,E
  bits(B,F)
  cmp B,0
  eq 8f
  imm(A,1)
  st(A,R,RXJ_INVERT)
  invoke(Lrxj_range)
  imm(A,SHAPE_TABLE)
  cmp B,0
  ne 8f
  imm(B,0)
  st(B,R,RXJ_INVERT)
  xorq(E,G)
  xorq(F,G)
  // Find the set in the tables or add it.
  imm(D,0)
  ld(G,R,RXJ_SETS)
  mov C,R
  plus(C,RXJ_SET)
1:
  cmp D,G
  hs 2f
  ld(A,C,0)
  ld(B,C,8)
  plus(D,1)
  plus(C,16)
  cmp A,E
  ne 1b
  cmp B,F
  ne 1b
  minus(D,1)
  jump 7f
2:
  ld(A,R,RXJ_TABLES)
  shlq(A,3)
  cmp D,A
  hs Lrxj_reject
  st(E,C,0)
  st(F,C,8)
  plus(G,1)
  st(G,R,RXJ_SETS)
  // Eight sets share the 128 bytes of a table.
  mov A,D
  shrq(A,3)
  shlq(A,7)
  ld(B,R,RXJ_BASE)
  plus(B,A)
  mov H,D
  mask(H,7)
  imm(G,1)
3:
  cmp H,0
  eq 4f
  shlq(G,1)
  minus(H,1)
  jump 3b
4:
  imm(H,0)
5:
  cmp H,64
  ne 6f
  mov E,F
6:
  mov A,E
  mask(A,1)
  cmp A,0
  eq 6f
  byte(a,B,0)
  bits(A,G)
  put(a,B,0)
6:
  shrq(E,1)
  plus(B,1)
  plus(H,1)
  cmp H,128
  lo 5b
7:
  st(D,R,RXJ_LOW)
  imm(B,-1)
  st(B,R,RXJ_SPAN)
  imm(A,SHAPE_TABLE)
8:
  st(A,R,RXJ_SHAPE)
  leave

// Out: B = 1 if E and F are one range, with its limits stored
// Clobbers: C, D, H, T
Lrxj_range:
  imm(D,0)
  mov H,E
  mov T,F
  cmp H,0
  ne 1f
  imm(D,64)
  mov H,F
  imm(T,0)
  cmp H,0
  eq 8f
1:
  // D is the first member. H holds the members from there and T the rest.
  mov C,H
  mask(C,1)
  cmp C,0
  ne 2f
  shrq(H,1)
  plus(D,1)
  jump 1b
2:
  imm(C,-1)
3:
  plus(C,1)
  shrq(H,1)
  mov B,H
  mask(B,1)
  cmp B,0
  ne 3b
  cmp H,0
  ne 8f
  cmp T,0
  eq 5f
  // The range has to continue in the second word.
  mov B,D
  plus(B,C)
  cmp B,63
  ne 8f
4:
  mov B,T
  mask(B,1)
  cmp B,0
  eq 8f
  plus(C,1)
  shrq(T,1)
  cmp T,0
  ne 4b
5:
  st(D,R,RXJ_LOW)
  st(C,R,RXJ_SPAN)
  imm(B,1)
  ret
8:
  imm(B,0)
  ret

// Test register A for the set at A. Other than ASCII goes to B in state 0
// if B is not zero. The caller handles it otherwise.
// Out: C = condition of a member
Lrxj_test_set:
  entry
  keep(B,B)
  invoke(Lrxj_shape)
  take(B,C)
  cmp A,SHAPE_RANGE
  eq 1f
  cmp B,0
  eq 1f
  imm(A,0)
  invoke(Lrxj_ascii_to)
1:
  invoke(Lrxo_test)
  ld(A,R,RXJ_INVERT)
  xorq(C,A)
  leave
// Other than ASCII goes to B with the kind A.
Lrxj_ascii_to:
  entry
  keep(A,B)
  rxj_out compare,RR_A,128
  take(A,B)
  imm(C,RXC_HS)
  invoke(Lrxj_to)
  leave

Lrxj_unit:
  imm(D,16)
  jump 1f
Lrxj_units2:
  imm(D,32)
  jump 1f
Lrxj_units3:
  imm(D,48)
  jump 1f
Lrxj_units4:
  imm(D,64)
1:
  imm(H,0)
  jump 2f
Lrxj_letter:
  imm(D,16)
  imm(H,32)
2:
  mov E,B
  // Join the literals behind it, up to four units.
3:
  ld(A,P,0)
  imm(C,0)
  imm(G,16)
  addr(T,Lrx_unit)
  cmp A,T
  eq 4f
  imm(G,32)
  addr(T,Lrx_units2)
  cmp A,T
  eq 4f
  imm(G,48)
  addr(T,Lrx_units3)
  cmp A,T
  eq 4f
  imm(G,16)
  imm(C,32)
  addr(T,Lrx_letter)
  cmp A,T
  ne 5f
4:
  mov A,G
  plus(A,D)
  cmp A,64
  hi 5f
  ld(B,P,8)
  regexp_shift B
  regexp_shift C
  bits(E,B)
  bits(H,C)
  mov D,A
  plus(P,16)
  jump 3b
5:
  invoke(Lrxo_literal)
  rxj_plain
  jump Lrxj_trace

Lrxj_class:
  ld(A,R,RXJ_LOADED)
  cmp A,0
  ne 2f
  rxj_check_end
  rxj_fail RXC_HS
  imm(C,0)
  invoke(Lrxo_load)
  mov A,P
  invoke(Lrxj_shape)
  cmp A,SHAPE_RANGE
  eq 1f
  addr(A,Lrxj_class_slow)
  mov B,P
  minus(B,16)
  invoke(Lrxj_ascii_to)
  invoke(Lrxj_test_shape)
  xorq(C,1)
  invoke(Lrxj_fail_if)
  jump 3f
1:
  invoke(Lrxj_test_shape)
  xorq(C,1)
  addr(A,Lrxj_class_out)
  mov B,P
  minus(B,16)
  invoke(Lrxj_to)
  jump 3f
2:
  mov A,P
  imm(B,0)
  invoke(Lrxj_test_set)
  xorq(C,1)
  invoke(Lrxj_fail_if)
3:
  rxj_move 2
  plus(P,16)
  rxj_plain
  jump Lrxj_trace
Lrxj_class_out:
  keep(B,B)
  rxj_out compare,RR_A,128
  rxj_fail RXC_LO
  take(B,C)
Lrxj_class_slow:
  addr(D,Lrxj_class_call)
  imm(E,0)
  invoke(Lrxj_wide)
  cmp A,0
  eq Lrxj_class_call
  rxj_move 2
  jump 1f
Lrxj_class_call:
  ld(B,P,-8)
  rxj_call atom,B
  rxj_fail RXC_EQ
1:
  plus(P,16)
  rxj_to RXC_ALWAYS,0,P
  jump Lrxj_work

// Test the first unit of a class with strings. The end of the input passes.
Lrxj_guard:
  ld(A,R,RXJ_LOADED)
  jnz(A,1f)
  keep(B,B)
  rxj_check_end
  mov B,P
  plus(B,16)
  rxj_to RXC_HS,0,B
  imm(C,0)
  invoke(Lrxo_load)
  rxj_out compare,RR_A,128
  rxj_ahead RXC_LO
  ld(B,SP,16)
  invoke(Lrxo_block)
  xorq(C,1)
  invoke(Lrxj_fail_if)
  mov B,P
  plus(B,16)
  rxj_to RXC_ALWAYS,0,B
  rxj_here
  plus(SP,16)
1:
  imm(A,1)
  st(A,R,RXJ_LOADED)
  mov A,P
  invoke(Lrxj_shape)
  invoke(Lrxj_test_shape)
  xorq(C,1)
  invoke(Lrxj_fail_if)
  plus(P,16)
  jump Lrxj_trace

Lrxj_strings:
  rxj_call first_string,B
  plus(P,16)
  jump 1f
Lrxj_strings_retry:
  keep(B,B)
  rxj_out pop,RR_E,RR_E
  take(B,C)
  rxj_call next_string,B
1:
  rxj_fail RXC_EQ
  // Shorter strings are a choice at the instruction before P.
  rxj_out compare,RR_E,0
  rxj_ahead RXC_EQ
  rxj_out push,RR_E,RR_E
  imm(A,0)
  mov B,P
  minus(B,16)
  invoke(Lrxj_push)
  rxj_here
  imm(A,RR_P)
  imm(B,RR_D)
  imm(C,0)
  invoke(Lrxo_add)
  rxj_plain
  jump Lrxj_trace

Lrxj_test_shape:
  entry
  invoke(Lrxo_test)
  ld(A,R,RXJ_INVERT)
  xorq(C,A)
  leave

Lrxj_atom:
  ld(A,B,8)
  cmp A,REGEXP_NOTBOUND
  hi 9f
  cmp A,REGEXP_BOUND
  hs 5f
  cmp A,REGEXP_END
  eq 3f
  cmp A,REGEXP_START
  eq 2f
  cmp A,REGEXP_REF
  lo Lrxj_reverse
  ne 9f
  // Exact units of a capture compare as memory.
  ld(C,B,56)
  imm(D,REGEXP_I+REGEXP_U+REGEXP_V+REGEXP_REVERSE)
  mask(C,D)
  cmp C,0
  ne 9f
  ld(C,B,16)
  ld(D,B,48)
  cmp D,0
  eq 1f
  ld(C,D,24)
  cmp C,0
  ne 9f
  ld(C,D,16)
1:
  ld(D,K,16)
  cmp C,D
  hi 9f
  shlq(C,4)
  plus(C,80)
  imm(A,RR_C)
  imm(B,RR_D)
  invoke(Lrxo_load_pair)
  invoke(Lrxo_behind)
  rxj_fail RXC_HI
  invoke(Lrxo_copy)
  rxj_fail RXC_NE
  rxj_plain
  jump Lrxj_trace
2:
  // A line starts after a terminator. The rare ones need the full test.
  keep(B,B)
  rxj_out load_slot,RR_B,0
  rxj_out cmp,RR_P,RR_B
  rxj_to RXC_EQ,0,P
  imm(C,-2)
  jump 4f
3:
  keep(B,B)
  rxj_check_end
  rxj_to RXC_EQ,0,P
  imm(C,0)
4:
  invoke(Lrxo_load)
  rxj_out compare,RR_A,10
  rxj_to RXC_EQ,0,P
  rxj_out compare,RR_A,13
  rxj_to RXC_EQ,0,P
  rxj_out compare,RR_A,0x2000
  rxj_fail RXC_LO
  take(B,C)
  jump 9f
5:
  mov D,A
  mask(D,1)
  xorq(D,REGEXP_BOUND & 1)
  keep(D,D)
  addr(A,Lrxj_word)
  invoke(Lrxj_shape)
  invoke(Lrxo_bound)
  take(D,C)
  imm(C,RXC_EQ)
  xorq(C,D)
  invoke(Lrxj_fail_if)
  jump Lrxj_trace
Lrxj_atom_slow:
9:
  rxj_call atom,B
8:
  rxj_fail RXC_EQ
  rxj_plain
  jump Lrxj_trace
// Test the unit before the input for a character that matches backward.
Lrxj_reverse:
  ld(C,B,56)
  mask(C,REGEXP_REVERSE)
  jz(C,9b)
  // Strings in a class are not one character.
  ld(C,B,48)
  cmp C,0
  negv 1f
  ne 9b
1:
  keep(B,R)
  imm(A,0)
  keep(A,A)
  mov C,SP
  mov R,B
  ld(B,R,56)
  invoke(Lregexp_bitmap_add)
  ld(R,SP,24)
  rxj_out load_slot,RR_B,0
  rxj_out cmp,RR_P,RR_B
  rxj_fail RXC_LS
  imm(C,-2)
  invoke(Lrxo_load)
  addr(A,Lrxj_atom_slow)
  mov B,P
  minus(B,16)
  invoke(Lrxj_ascii_to)
  mov A,SP
  invoke(Lrxj_shape)
  invoke(Lrxj_test_shape)
  xorq(C,1)
  invoke(Lrxj_fail_if)
  rxj_move -2
  plus(SP,32)
  rxj_plain
  jump Lrxj_trace
.p2align 3
Lrxj_word: .quad 0x03ff000000000000,0x07fffffe87fffffe

Lrxj_start:
  rxj_out load_slot,RR_B,0
  rxj_out cmp,RR_P,RR_B
  jump 1f
Lrxj_end:
  rxj_check_end
1:
  rxj_fail RXC_NE
  jump Lrxj_trace

// Test the unit at an offset for the node B. The data has its ASCII members.
Lrxj_peek:
  imm(D,0)
  jump 1f
Lrxj_peek_next:
  imm(D,2)
1:
  keep(D,D)
  mov C,D
  plus(C,2)
  imm(A,RR_T)
  imm(B,RR_P)
  invoke(Lrxo_add)
  rxj_out cmp,RR_T,RR_R
  rxj_fail RXC_HI
  take(D,C)
  invoke(Lrxo_load)
  mov A,P
  invoke(Lrxj_shape)
  addr(A,Lrxj_peek_wide)
  mov B,P
  minus(B,16)
  invoke(Lrxj_ascii_to)
  invoke(Lrxj_test_shape)
  xorq(C,1)
  invoke(Lrxj_fail_if)
  plus(P,16)
  rxj_plain
  jump Lrxj_trace
Lrxj_peek_wide:
  // The matcher itself takes the units that ranges cannot describe.
  addr(D,Lrxj_peek_pass)
  imm(E,0)
  invoke(Lrxj_wide)
Lrxj_peek_pass:
  plus(P,16)
  rxj_to RXC_ALWAYS,0,P
  jump Lrxj_work

Lrxj_room:
  mov C,B
  imm(A,RR_T)
  imm(B,RR_P)
  invoke(Lrxo_add)
  rxj_out cmp,RR_T,RR_R
  rxj_fail RXC_HI
  jump Lrxj_trace

Lrxj_skip:
  plus(P,B)
  jump Lrxj_trace
Lrxj_drop:
  keep(B,B)
  imm(C,16)
  invoke(Lrxo_drop)
  take(B,C)
  plus(P,B)
  jump Lrxj_trace
Lrxj_fork:
  mov A,B
  plus(B,P)
  cmp A,0
  negv 1f
  jump 2f
1:
  keep(B,B)
  invoke(Lrxj_check_stack)
  take(B,C)
2:
  imm(A,0)
  invoke(Lrxj_push)
  jump Lrxj_trace
Lrxj_fork_back:
  plus(B,P)
  keep(B,B)
  invoke(Lrxj_check_stack)
  imm(A,0)
  mov B,P
  plus(B,32)
  invoke(Lrxj_push)
  take(P,C)
  jump Lrxj_trace
// Pushes between two jumps back are bounded, so only those test the stack.
// A lazy loop goes back when its exit fails, which keeps the undo entries.
Lrxj_check_stack:
  entry
  invoke(Lrxo_stack)
  imm(C,RXC_LO)
  ld(B,R,RXJ_OVER)
  invoke(Lrxj_back)
  leave

// Load the unit for a choice. The rare path keeps both ways.
.macro rxj_choice rare
  ld(A,R,RXJ_LOADED)
  cmp A,0
  ne 1f
  rxj_check_end
  rxj_rare RXC_HS,\rare
  imm(C,0)
  invoke(Lrxo_load)
  addr(A,Lrxj_\rare)
  mov B,P
  minus(B,16)
  invoke(Lrxj_ascii_to)
1:
.endm
// Compare the sets at P. Out: A = members of both, B = only in the first
.macro rxj_overlap
  ld(A,P,0)
  ld(B,P,8)
  ld(C,P,16)
  ld(D,P,24)
  mov E,A
  mov F,B
  mask(A,C)
  mask(B,D)
  xorq(E,A)
  xorq(F,B)
  bits(A,B)
  mov B,E
  bits(B,F)
.endm
Lrxj_choice:
  mov A,B
  plus(B,P)
  st(B,R,RXJ_TEMP)
  cmp A,0
  negv 1f
  jump 2f
1:
  invoke(Lrxj_check_stack)
2:
  rxj_choice choice_any
  // Units are ready from here on.
  ld(A,R,RXJ_LOADED)
  cmp A,0
  ne 1f
  mov A,P
  minus(A,16)
  imm(B,1)
  invoke(Lrxj_map)
  cmp A,0
  ne 1f
  ld(C,R,RXJ_BASE)
  mov A,J
  minus(A,C)
  st32(a,B,0)
1:
  imm(A,1)
  st(A,R,RXJ_LOADED)
  mov A,P
  imm(B,0)
  invoke(Lrxj_test_set)
  xorq(C,1)
  imm(A,1)
  ld(B,R,RXJ_TEMP)
  invoke(Lrxj_to)
  rxj_overlap
  cmp A,0
  eq 3f
  keep(B,B)
  cmp B,0
  eq 1f
  mov A,P
  plus(A,16)
  imm(B,0)
  invoke(Lrxj_test_set)
  xorq(C,1)
  invoke(Lrxo_branch)
1:
  take(A,B)
  keep(J,A)
  imm(A,0)
  ld(B,R,RXJ_TEMP)
  invoke(Lrxj_push)
  take(A,C)
  cmp C,0
  eq 3f
  mov B,J
  invoke(Lrxo_patch)
3:
  plus(P,32)
  jump Lrxj_trace
Lrxj_choice_any:
  plus(B,P)
  imm(A,0)
  invoke(Lrxj_push)
  plus(P,32)
  rxj_to RXC_ALWAYS,0,P
  jump Lrxj_work

Lrxj_loop:
  mov A,B
  plus(B,P)
  st(B,R,RXJ_TEMP)
  cmp A,0
  negv 1f
  jump 2f
1:
  invoke(Lrxj_check_stack)
2:
  rxj_choice loop_any
  imm(A,1)
  st(A,R,RXJ_LOADED)
  mov A,P
  imm(B,0)
  invoke(Lrxj_test_set)
  keep(C,C)
  rxj_overlap
  cmp A,0
  take(C,D)
  ne 1f
  imm(A,1)
  ld(B,R,RXJ_TEMP)
  invoke(Lrxj_to)
  jump 3f
1:
  xorq(C,1)
  keep(B,C)
  cmp C,RXC_NEVER
  eq 1f
  invoke(Lrxo_branch)
1:
  take(B,C)
  keep(J,C)
  cmp B,0
  eq 1f
  mov A,P
  plus(A,16)
  imm(B,0)
  invoke(Lrxj_test_set)
  xorq(C,1)
  imm(A,1)
  ld(B,R,RXJ_TEMP)
  invoke(Lrxj_to)
1:
  imm(A,0)
  mov B,P
  plus(B,32)
  invoke(Lrxj_push)
  ld(B,R,RXJ_TEMP)
  rxj_to RXC_ALWAYS,1,B
  take(A,C)
  cmp C,RXC_NEVER
  eq Lrxj_work
  mov B,J
  invoke(Lrxo_patch)
3:
  plus(P,32)
  jump Lrxj_trace
Lrxj_loop_any:
  plus(B,P)
  keep(B,B)
  plus(P,32)
  mov B,P
  imm(A,0)
  invoke(Lrxj_push)
  take(B,C)
  rxj_to RXC_ALWAYS,0,B
  jump Lrxj_work

Lrxj_arm:
  plus(B,P)
  st(B,R,RXJ_TEMP)
  rxj_choice arm_any
  imm(A,1)
  st(A,R,RXJ_LOADED)
  mov A,P
  imm(B,0)
  invoke(Lrxj_test_set)
  xorq(C,1)
  imm(A,1)
  ld(B,R,RXJ_TEMP)
  invoke(Lrxj_to)
  ld(B,R,RXJ_TEMP)
  imm(A,0)
  invoke(Lrxj_push)
  plus(P,16)
  jump Lrxj_trace
Lrxj_arm_any:
  plus(B,P)
  imm(A,0)
  invoke(Lrxj_push)
  plus(P,16)
  rxj_to RXC_ALWAYS,0,P
  jump Lrxj_work

// B pairs of a unit and an arm, with falling units. A table finds the arm of an
// ASCII unit. A few of them and all others take a binary search.
Lrxj_switch:
  shlq(B,4)
  plus(B,P)
  // Both kinds of units follow P. The ASCII units start at D.
  mov D,B
1:
  cmp D,P
  eq 2f
  ld(A,D,-16)
  cmp A,128
  hs 2f
  minus(D,16)
  jump 1b
2:
  keep(D,B)
  ld(A,R,RXJ_LOADED)
  jnz(A,4f)
  rxj_check_end
  rxj_fail RXC_HS
  imm(C,0)
  invoke(Lrxo_load)
  rxj_out compare,RR_A,128
  ld(D,SP,0)
  cmp D,P
  eq 3f
  rxj_rare RXC_HS,switch_wide
  jump 4f
3:
  rxj_fail RXC_HS
4:
  take(D,B)
  mov A,B
  minus(A,D)
  cmp A,SWITCH_SEARCH*16
  hi 5f
  invoke(Lrxj_search)
  jump Lrxj_work
5:
  keep(D,B)
  invoke(Lrxo_switch)
  // The table starts here. Units without an arm have the first branch.
  mov G,J
  imm(A,SWITCH_ENTRY)
  mov B,J
  plus(B,128)
6:
  put(a,B,-1)
  minus(B,1)
  cmp B,J
  ne 6b
  plus(J,128)
  rxj_fail RXC_ALWAYS
  take(D,B)
  mov E,D
  imm(A,SWITCH_ENTRY)
7:
  plus(A,1)
  ld(C,E,0)
  plus(C,G)
  put(a,C,0)
  plus(E,16)
  cmp E,B
  lo 7b
8:
  keep(D,B)
  ld(B,D,8)
  plus(B,P)
  rxj_to RXC_ALWAYS,1,B
  take(D,B)
  plus(D,16)
  cmp D,B
  lo 8b
  jump Lrxj_work
Lrxj_switch_wide:
  shlq(B,4)
  plus(B,P)
  mov D,P
1:
  ld(A,B,-16)
  cmp A,128
  hs 2f
  minus(B,16)
  jump 1b
2:
  invoke(Lrxj_search)
  jump Lrxj_work

// Compare the unit in register A with the pairs from D to B and go to an arm.
// In: P = first pair of the switch
// Clobbers: A-H, T
Lrxj_search:
  cmp D,B
  hs Lrxj_go_nowhere
  ld(A,R,RXJ_LIMIT)
  cmp J,A
  hi Lrxj_reject
  entry
  mov C,B
  minus(C,D)
  shrq(C,5)
  shlq(C,4)
  plus(C,D)
  keep(D,B)
  keep(C,C)
  ld(B,C,0)
  imm(A,RR_A)
  invoke(Lrxo_compare)
  ld(C,SP,0)
  ld(B,C,8)
  plus(B,P)
  // An arm knows the unit only if it is ASCII.
  ld(A,C,0)
  imm(D,1)
  cmp A,128
  lo 1f
  imm(D,0)
1:
  mov A,D
  imm(C,RXC_EQ)
  invoke(Lrxj_to)
  take(C,A)
  take(D,B)
  // Smaller units are behind this pair.
  cmp C,D
  eq 2f
  keep(D,C)
  keep(B,B)
  imm(C,RXC_HI)
  invoke(Lrxo_branch)
  ld(B,SP,0)
  ld(D,SP,24)
  st(J,SP,8)
  plus(D,16)
  invoke(Lrxj_search)
  take(B,A)
  mov B,J
  invoke(Lrxo_patch)
  take(D,B)
  invoke(Lrxj_search)
  leave
2:
  mov D,C
  plus(D,16)
  invoke(Lrxj_search)
  leave
Lrxj_go_nowhere:
  imm(C,RXC_ALWAYS)
  jump Lrxj_fail_if

Lrxj_open:
  imm(A,RR_P)
  invoke(Lrxo_store)
  jump Lrxj_trace
Lrxj_zero:
  invoke(Lrxo_zero)
  jump Lrxj_trace
Lrxj_mark:
  imm(D,1)
  jump 1f
Lrxj_zero_mark:
  imm(D,0)
1:
  keep(B,D)
  imm(A,RR_B)
  invoke(Lrxo_load_slot)
  imm(A,0)
  mov B,P
  imm(D,RR_B)
  invoke(Lrxj_push_with)
  take(B,D)
  plus(P,16)
  cmp D,0
  ne Lrxj_open
  jump Lrxj_zero
Lrxj_undo:
  imm(A,RR_P)
  invoke(Lrxo_store)
// An undo entry is no failure. Its own jump to the next one predicts better.
Lrxj_undone:
  invoke(Lrxo_next)
  jump Lrxj_work
Lrxj_go_fail:
  rxj_fail RXC_ALWAYS
  jump Lrxj_work
Lrxj_empty:
  imm(A,RR_B)
  invoke(Lrxo_load_slot)
  rxj_out cmp,RR_P,RR_B
  rxj_fail RXC_EQ
  jump Lrxj_trace
Lrxj_empty_counted:
  imm(A,RR_B)
  invoke(Lrxo_load_slot)
  rxj_out cmp,RR_P,RR_B
  rxj_ahead RXC_NE
  imm(A,RR_B)
  ld(B,P,0)
  invoke(Lrxo_load_slot)
  imm(A,RR_B)
  ld(B,P,8)
  invoke(Lrxo_compare)
  rxj_fail RXC_HS
  rxj_here
  plus(P,16)
  jump Lrxj_trace

Lrxj_count_lazy:
  imm(D,1)
  jump 1f
Lrxj_count:
  imm(D,0)
1:
  plus(B,P)
  st(B,R,RXJ_TEMP)
  keep(D,D)
  invoke(Lrxj_check_stack)
  imm(A,RR_D)
  ld(B,P,0)
  invoke(Lrxo_load_slot)
  imm(A,0)
  mov B,P
  plus(B,16)
  imm(D,RR_D)
  invoke(Lrxj_push_with)
  imm(A,RR_D)
  imm(B,RR_D)
  imm(C,1)
  invoke(Lrxo_add)
  imm(A,RR_D)
  ld(B,P,0)
  invoke(Lrxo_store)
  rxj_plain
  // Stay below the minimum and leave at the maximum.
  ld32(b,P,8)
  cmp B,RXJ_REPEATS
  hi Lrxj_reject
  cmp B,1
  ls 1f
  imm(A,RR_D)
  invoke(Lrxo_compare)
  ld(B,R,RXJ_TEMP)
  rxj_to RXC_LO,0,B
1:
  ld32(b,P,12)
  plus(P,32)
  imm(A,0x7fffffff)
  cmp B,A
  eq 1f
  cmp B,RXJ_REPEATS
  hi Lrxj_reject
  imm(A,RR_D)
  invoke(Lrxo_compare)
  rxj_to RXC_HS,0,P
1:
  take(D,C)
  imm(A,0)
  cmp D,0
  eq 1f
  ld(B,R,RXJ_TEMP)
  invoke(Lrxj_push)
  jump Lrxj_trace
1:
  mov B,P
  invoke(Lrxj_push)
  ld(P,R,RXJ_TEMP)
  jump Lrxj_trace

Lrxj_close:
  imm(D,0)
  jump 1f
Lrxj_close_reverse:
  imm(D,1)
  jump 1f
Lrxj_close_fixed:
  imm(D,2)
1:
  keep(B,D)
  invoke(Lrxj_push_capture)
  ld(D,SP,8)
  ld(C,P,8)
  cmp D,2
  eq 1f
  imm(A,RR_B)
  mov B,C
  invoke(Lrxo_load_slot)
  jump 2f
1:
  imm(A,0)
  minus(A,C)
  mov C,A
  imm(A,RR_B)
  imm(B,RR_P)
  invoke(Lrxo_add)
2:
  take(C,D)
  imm(A,RR_B)
  imm(B,RR_P)
  cmp D,1
  ne 1f
  imm(A,RR_P)
  imm(B,RR_B)
1:
  invoke(Lrxo_store_pair)
  plus(P,16)
  jump Lrxj_trace
Lrxj_begin:
  keep(B,B)
  ld(A,P,8)
  jnz(A,1f)
  invoke(Lrxo_address)
  imm(A,0)
  mov B,P
  invoke(Lrxj_queue)
  invoke(Lrxo_top)
  rxj_ahead RXC_EQ
  ld(B,SP,16)
  invoke(Lrxj_push_capture)
  rxj_here
  jump 2f
1:
  invoke(Lrxj_push_capture)
2:
  take(B,C)
  imm(A,RR_P)
  invoke(Lrxo_store)
  plus(P,16)
  jump Lrxj_trace
// Push the capture at B with its undo instruction at P, which finds the place
// of the capture in the instruction before it.
Lrxj_push_capture:
  entry
  mov C,B
  imm(A,RR_E)
  imm(B,RR_F)
  invoke(Lrxo_load_pair)
  rxj_out push,RR_F,RR_F
  imm(A,0)
  mov B,P
  imm(D,RR_E)
  invoke(Lrxj_push_with)
  leave
// The same for an instruction with several captures.
Lrxj_save_capture:
  entry
  keep(B,B)
  mov C,B
  imm(A,RR_E)
  imm(B,RR_F)
  invoke(Lrxo_load_pair)
  rxj_out push,RR_E,RR_F
  take(C,B)
  imm(A,RR_C)
  imm(B,RR_K)
  invoke(Lrxo_add)
  imm(A,0)
  mov B,P
  imm(D,RR_C)
  invoke(Lrxj_push_with)
  leave
Lrxj_capture_undo:
  ld(A,P,-32)
  addr(B,Lrx_begin)
  cmp A,B
  eq 1f
  addr(B,Lrx_close)
  cmp A,B
  eq 1f
  addr(B,Lrx_close_reverse)
  cmp A,B
  eq 1f
  addr(B,Lrx_close_fixed)
  cmp A,B
  eq 1f
  rxj_out pop,RR_E,RR_F
  invoke(Lrxo_restore)
  jump Lrxj_undone
1:
  rxj_out pop,RR_F,RR_F
  imm(A,RR_P)
  imm(B,RR_F)
  ld(C,P,-24)
  invoke(Lrxo_store_pair)
  jump Lrxj_undone
Lrxj_reset:
  ld(D,P,0)
  plus(P,16)
  cmp D,16
  hi Lrxj_reject
1:
  keep(B,D)
  imm(A,RR_E)
  invoke(Lrxo_load_slot)
  rxj_out compare,RR_E,0
  rxj_ahead RXC_EQ
  ld(B,SP,16)
  invoke(Lrxj_save_capture)
  ld(B,SP,16)
  invoke(Lrxo_zero)
  ld(B,SP,16)
  plus(B,8)
  invoke(Lrxo_zero)
  rxj_here
  take(B,D)
  plus(B,16)
  minus(D,1)
  cmp D,0
  ne 1b
  plus(P,16)
  jump Lrxj_trace

Lrxj_look:
  keep(B,B)
  invoke(Lrxo_save_sp)
  take(B,C)
  plus(B,8)
  jump Lrxj_open
Lrxj_look_end:
  keep(B,B)
  plus(B,8)
  imm(A,RR_P)
  invoke(Lrxo_load_slot)
  take(B,C)
  imm(C,0)
  invoke(Lrxo_load_sp)
  rxj_plain
  jump Lrxj_trace
Lrxj_look_fail:
  imm(C,0)
  invoke(Lrxo_load_sp)
  rxj_plain
  jump Lrxj_trace
Lrxj_push_clear:
  imm(A,0)
  mov B,P
  invoke(Lrxj_push)
  plus(P,32)
  jump Lrxj_trace
Lrxj_clear:
  ld(D,P,0)
  shlq(D,1)
  cmp D,64
  hi Lrxj_reject
1:
  keep(B,D)
  invoke(Lrxo_zero)
  take(B,D)
  plus(B,8)
  minus(D,1)
  cmp D,0
  ne 1b
  jump Lrxj_undone

Lrxj_match:
  imm(C,16)
  invoke(Lrxo_load_sp)
  imm(C,1)
  invoke(Lrxo_return)
  jump Lrxj_work

// In: P = first instruction
// Out: flags = eq if it repeats a unit without a limit. Clobbers: A, C
Lrxj_leading_run:
  ld(A,K,8)
  mask(A,REGEXP_U+REGEXP_V)
  cmp A,0
  ne 2f
  ld(A,P,0)
  addr(C,Lrx_greedy)
  cmp A,C
  eq 1f
  addr(C,Lrx_lazy)
  cmp A,C
  ne 2f
1:
  ld(A,P,40)
  imm(C,0x7fffffff)
  cmp A,C
2:
  ret

// If the pattern starts with any number of one unit, an attempt fails for each
// end of the run at its start. Later starts in this run have no other ends, so
// the next attempt is behind it. An empty run says nothing about other starts.
Lrxj_none_run:
  imm(C,0)
  invoke(Lrxo_load)
  mov A,P
  plus(A,16)
  invoke(Lrxj_shape)
  rxj_out compare,RR_A,128
  rxj_ahead RXC_HS
  invoke(Lrxj_test_shape)
  xorq(C,1)
  imm(A,0)
  cmp C,RXC_NEVER
  eq 1f
  invoke(Lrxo_branch)
  mov A,J
1:
  keep(A,J)
  rxj_move 2
  rxj_check_end
  mov B,P
  minus(B,16)
  rxj_to RXC_HS,1,B
  imm(C,0)
  invoke(Lrxo_load)
  mov A,P
  plus(A,16)
  invoke(Lrxj_shape)
  imm(A,1)
  mov B,P
  minus(B,16)
  invoke(Lrxj_ascii_to)
  invoke(Lrxj_test_shape)
  ld(B,SP,8)
  invoke(Lrxj_back)
  mov B,P
  minus(B,16)
  rxj_to RXC_ALWAYS,1,B
  take(A,B)
  jz(A,1f)
  mov B,J
  invoke(Lrxo_patch)
1:
  rxj_here
  rxj_move 2
  jump Lrxj_none_next

// The attempt has failed and P is its start again. Step to the next start.
Lrxj_none:
  ld(A,K,8)
  mask(A,REGEXP_Y)
  cmp A,0
  ne 8f
  // The caller skips to the arms that end with $.
  ld(A,K,REGEXP_TAIL)
  jz(A,2f)
  ld(A,A,8)
  jnz(A,8f)
2:
  // Only the start of the input can match an anchor.
  ld(A,K,40)
  cmp A,-1
  eq 8f
  rxj_check_end
  rxj_rare RXC_HS,lost
  invoke(Lrxj_leading_run)
  eq Lrxj_none_run
  rxj_move 2
  ld(A,K,8)
  mask(A,REGEXP_U+REGEXP_V)
  cmp A,0
  eq Lrxj_none_next
  imm(C,-2)
  invoke(Lrxo_load)
  rxj_out compare,RR_A,0xd800
  rxj_ahead RXC_LO
  rxj_call step,P
  rxj_here
Lrxj_none_next:
  ld(A,K,40)
  cmp A,0
  eq 7f
  cmp A,-2
  ne 5f
  // Skip units that cannot start a match.
  invoke(Lrxo_near)
  rxj_check_end
  imm(C,RXC_HS)
  invoke(Lrxj_start_if)
  keep(J,J)
  imm(C,0)
  invoke(Lrxo_load)
  rxj_out compare,RR_A,128
  rxj_ahead RXC_HS
  mov A,K
  plus(A,56)
  invoke(Lrxj_shape)
  invoke(Lrxj_test_shape)
  invoke(Lrxj_start_if)
  keep(J,J)
  rxj_move 2
  rxj_out cmp,RR_P,RR_G
  imm(C,RXC_LO)
  ld(B,SP,32)
  invoke(Lrxj_back)
  // The search is faster if the next start is far away.
  invoke(Lrxj_start_set)
#ifdef __aarch64__
  // The search tests any set of ASCII units, but others only in blocks.
  ldr B,[K,REGEXP_OTHERS]
  cmp B,0
  ccmp A,SCAN_WIDE,0,NE
  csel A,A,xzr,EQ
#endif
  keep(A,B)
  jnz(A,1f)
  invoke(Lrxj_search_on)
  jump 2f
1:
  rxj_rare RXC_ALWAYS,start_scan
2:
  // Test the other units here and go back.
  ld(A,SP,32)
  mov B,J
  invoke(Lrxo_patch)
  take(A,B)
  cmp A,SCAN_WIDE
  ne 3f
  invoke(Lrxj_first_node)
  jz(B,3f)
  imm(D,1)
  addr(E,Lrxj_start_scan)
  invoke(Lrxj_wide)
  imm(C,RXC_ALWAYS)
  invoke(Lrxj_start_if)
  plus(SP,48)
  jump Lrxj_work
3:
  ld(B,K,REGEXP_OTHERS)
  invoke(Lrxo_block)
  invoke(Lrxj_start_if)
  take(B,A)
  plus(SP,32)
  imm(C,RXC_ALWAYS)
  invoke(Lrxj_back)
  jump Lrxj_work
5:
  // Starts with a single unit are often close to each other.
  ld(A,K,96)
  shrq(A,32)
  jnz(A,6f)
  rxj_check_end
  rxj_ahead RXC_HS
  imm(C,0)
  invoke(Lrxo_load)
  ld(A,K,REGEXP_FOLDS)
  shrq(A,48)
  jz(A,51f)
  invoke(Lrxo_lower)
51:
  imm(A,RR_A)
  ld(B,K,REGEXP_LITERAL)
  shrq(B,48)
  invoke(Lrxo_compare)
  imm(C,RXC_EQ)
  invoke(Lrxj_start_if)
  rxj_here
6:
  invoke(Lrxj_search_on)
  jump Lrxj_work
7:
  imm(C,RXC_ALWAYS)
  invoke(Lrxj_start_if)
  jump Lrxj_work
Lrxj_lost:
8:
  imm(C,0)
  invoke(Lrxo_return)
  jump Lrxj_work
// Scan for the next unit that can start a match. The end can start an empty one.
Lrxj_start_scan:
  invoke(Lrxj_start_set)
  imm(B,0x7fffffff)
  invoke(Lrxo_limit)
  invoke(Lrxj_scan)
  imm(C,RXC_ALWAYS)
  invoke(Lrxj_start_if)
  jump Lrxj_work
// Describe the units that cannot start a match for a scan.
// In: P = second instruction. Out: A as from Lrxj_scan_set
// Clobbers: B-H, T
Lrxj_start_set:
  entry
  imm(B,0)
  imm(E,1)
  ld(A,K,REGEXP_OTHERS)
  jz(A,1f)
  invoke(Lrxj_first_node)
  imm(E,1)
  jnz(B,1f)
  imm(E,0)
1:
  ld(C,K,56)
  ld(D,K,64)
  imm(A,-1)
  xorq(C,A)
  xorq(D,A)
  invoke(Lrxj_scan_set)
  leave
// In: P = second instruction
// Out: B = character node that every match starts with, or 0
// Clobbers: A, C, D
Lrxj_first_node:
  mov D,P
1:
  ld(A,D,0)
  ld(B,D,8)
  addr(C,Lrx_class)
  cmp A,C
  eq 3f
  addr(C,Lrx_greedy)
  cmp A,C
  eq 2f
  addr(C,Lrx_lazy)
  cmp A,C
  eq 2f
  plus(D,16)
  addr(C,Lrx_open)
  cmp A,C
  eq 1b
  addr(C,Lrx_room)
  cmp A,C
  eq 1b
  imm(B,0)
  ret
2:
  ld(A,D,32)
  jnz(A,3f)
  imm(B,0)
3:
  ret
// Go to the next start that the search finds.
Lrxj_search_on:
  entry
  imm(B,0)
  rxj_call search,B
  rxj_rare RXC_EQ,lost
  imm(C,RXC_ALWAYS)
  invoke(Lrxj_start_if)
  leave
// Start an attempt on the condition C.
Lrxj_start_if:
  mov B,P
  minus(B,16)
  imm(A,1)
  jump Lrxj_to

// Repeat one character. The data at P is set, minimum and maximum, retry
// instruction and what can follow. P + 48 names the test of a shorter end:
// state 1 tests what follows the end and state 0 accepts it.
Lrxj_greedy:
  invoke(Lrxj_ahead)
  ld(A,P,16)
  imm(B,RXJ_REPEATS)
  cmp A,B
  hi Lrxj_reject
  ld(B,P,24)
  imm(D,RXJ_REPEATS)
  cmp B,D
  ls 1f
  imm(A,0x7fffffff)
  cmp B,A
  ne Lrxj_reject
1:
  cmp B,RXJ_SCALAR
  ls 1f
#ifndef __aarch64__
  invoke(Lrxj_run_set)
  ld(B,P,24)
  jz(A,1f)
#endif
  imm(B,RXJ_SCALAR)
1:
  invoke(Lrxo_run)
  rxj_entry 0,P
  keep(J,J)
  rxj_out cmp,RR_P,RR_G
  rxj_rare RXC_HS,greedy_long
  imm(C,0)
  invoke(Lrxo_load)
  rxj_move 2
  mov A,P
  invoke(Lrxj_shape)
  cmp A,SHAPE_RANGE
  eq 1f
  addr(A,Lrxj_greedy_over)
  mov B,P
  minus(B,16)
  invoke(Lrxj_ascii_to)
1:
  invoke(Lrxj_test_shape)
  take(B,D)
  invoke(Lrxj_back)
  rxj_move -2
  ld(A,R,RXJ_SHAPE)
  cmp A,SHAPE_RANGE
  ne 1f
  addr(A,Lrxj_greedy_other)
  mov B,P
  minus(B,16)
  invoke(Lrxj_ascii_to)
1:
  mov B,P
  plus(B,16)
  rxj_entry 0,B
  ld(A,P,16)
  ld(B,P,40)
  mask(B,2)
  shrq(B,1)
  cmp A,B
  lo 2f
  imm(A,RR_E)
  imm(B,RR_D)
  ld(C,P,16)
  shlq(C,1)
  invoke(Lrxo_add)
  ld(A,P,16)
  cmp A,0
  eq 1f
  rxj_out cmp,RR_P,RR_E
  rxj_fail RXC_LO
1:
  ld(A,P,40)
  mask(A,2)
  cmp A,0
  eq 1f
2:
  plus(P,RUN_DATA)
  rxj_plain
  jump Lrxj_trace
1:
  invoke(Lrxj_accept)
  jump Lrxj_trace
// Choose the end of a greedy run. P = its data. Out: P = what follows
Lrxj_accept:
  entry
  plus(P,48)
  rxj_entry 1,P
  invoke(Lrxj_follow_run)
  rxj_entry 0,P
  rxj_out cmp,RR_P,RR_E
  mov B,P
  plus(B,RUN_DATA-48)
  rxj_to RXC_EQ,0,B
  rxj_out push,RR_E,RR_E
  imm(A,0)
  mov B,P
  minus(B,16)
  invoke(Lrxj_push)
  plus(P,RUN_DATA-48)
  rxj_plain
  leave
// Describe the next units of a run when it is first compiled. P is the data
// of the run. The nodes of the first and the second unit at 64 give way to the
// set of the second one, and the word at 80 gets the blocks of the first.
// Clobbers: A-H, T. Preserves: P, K, J, S, R
Lrxj_ahead:
  ld(A,P,88)
  jz(A,3f)
  entry
  imm(A,0)
  st(A,P,88)
  ld(C,P,64)
  ld(D,P,72)
  invoke(Lrx_certain)
  st(D,P,72)
  mov R,C
  minus(SP,16)
  mov C,SP
  invoke(Lrxj_ahead_units)
  st(A,P,80)
  plus(SP,16)
  ld(R,P,72)
  mov C,P
  plus(C,64)
  invoke(Lrxj_ahead_units)
  leave
Lrxj_ahead_units:
  imm(A,-1)
  jz(R,2f)
  imm(A,0)
2:
  st(A,C,0)
  st(A,C,8)
  jnz(A,3f)
  jump Lregexp_start_units
3:
  ret
// Go to the retry instruction before P if the end of a run cannot be here.
Lrxj_follow_run:
  entry
  addr(A,Lrxj_follow_wide)
  invoke(Lrxj_follow)
  invoke(Lrxj_follow_no)
  invoke(Lrxj_second)
  invoke(Lrxj_follow_no)
  leave
Lrxj_follow_no:
  xorq(C,1)
  mov B,P
  minus(B,16)
  imm(A,1)
  jump Lrxj_to
// Test the block of a unit that is not ASCII.
Lrxj_follow_wide:
  ld(B,P,32)
  invoke(Lrxo_block)
  invoke(Lrxj_follow_no)
  rxj_to RXC_ALWAYS,0,P
  jump Lrxj_work
// Test the unit behind the next one. Out: C = condition of a member
// A place without this unit and other than ASCII are accepted.
Lrxj_second:
  imm(C,RXC_ALWAYS)
  ld(A,P,16)
  ld(B,P,24)
  mask(A,B)
  cmp A,-1
  eq 1f
  entry
  imm(A,RR_T)
  imm(B,RR_P)
  imm(C,4)
  invoke(Lrxo_add)
  rxj_out cmp,RR_T,RR_R
  rxj_to RXC_HI,0,P
  imm(C,2)
  invoke(Lrxo_load)
  imm(A,0)
  mov B,P
  invoke(Lrxj_ascii_to)
  mov A,P
  plus(A,16)
  imm(B,0)
  invoke(Lrxj_test_set)
  leave
1:
  ret
// Test the unit at the input for the set at P. The end is accepted. A is the
// rare path for other than ASCII if the blocks tell something about it.
// Out: C = condition of a member
Lrxj_follow:
  mov E,A
  imm(C,RXC_ALWAYS)
  ld(A,P,0)
  ld(B,P,8)
  mask(A,B)
  cmp A,-1
  eq 1f
  entry
  keep(E,E)
  rxj_check_end
  rxj_to RXC_HS,0,P
  imm(C,0)
  invoke(Lrxo_load)
  take(A,B)
  mov B,P
  minus(B,16)
  ld(C,P,32)
  cmp C,-1
  ne 2f
  imm(A,0)
  mov B,P
2:
  invoke(Lrxj_ascii_to)
  mov A,P
  imm(B,0)
  invoke(Lrxj_test_set)
  leave
1:
  ret
// Give one character back.
Lrxj_greedy_retry:
  mov B,P
  minus(B,16)
  rxj_entry 0,B
  rxj_out pop,RR_E,RR_E
  mov B,P
  minus(B,16)
  rxj_entry 1,B
  keep(J,J)
  rxj_out cmp,RR_P,RR_E
  rxj_fail RXC_EQ
  rxj_move -2
  ld(A,P,-8)
  mask(A,1)
  cmp A,0
  eq 1f
  // Only a low surrogate can be the end of a pair.
  imm(C,0)
  invoke(Lrxo_load)
  rxj_out compare,RR_A,0xdc00
  rxj_ahead RXC_LO
  rxj_call pair,P
  rxj_here
1:
  plus(SP,16)
  invoke(Lrxj_follow_run)
  rxj_to RXC_ALWAYS,0,P
  jump Lrxj_work
Lrxj_greedy_over:
  rxj_move -2
Lrxj_greedy_other:
  // Finish the run here if ranges describe the other members. State 1 of P
  // is the end of this loop and state 1 of P + 16 the test. A long run without
  // a limit goes on with a scan, and then at state 1 of P + 64.
  invoke(Lrxj_wide_run)
  jz(A,1f)
  invoke(Lrxo_near)
  // The runs of a negated class are often long.
  ld(A,R,RXJ_OTHERS)
  jz(A,2f)
  rxj_rare RXC_ALWAYS,greedy_scan
  jump 2f
1:
  ld(B,P,24)
  invoke(Lrxo_limit)
2:
  mov B,P
  plus(B,16)
  rxj_entry 1,B
  ld(B,P,-8)
  addr(D,Lrxj_greedy_call)
  imm(E,1)
  invoke(Lrxj_wide)
  cmp A,0
  eq Lrxj_greedy_call
  keep(J,J)
  rxj_move 2
  rxj_out cmp,RR_P,RR_G
  invoke(Lrxj_wide_run)
  jz(A,1f)
  rxj_rare RXC_HS,greedy_scan
  jump 2f
1:
  rxj_to RXC_HS,1,P
2:
  mov B,P
  plus(B,64)
  rxj_entry 1,B
  imm(C,0)
  invoke(Lrxo_load)
  imm(A,1)
  mov B,P
  plus(B,16)
  invoke(Lrxj_ascii_to)
  mov A,P
  imm(B,0)
  invoke(Lrxj_test_set)
  take(B,D)
  invoke(Lrxj_back)
  rxj_entry 1,P
  imm(A,RR_E)
  imm(B,RR_D)
  ld(C,P,16)
  shlq(C,1)
  invoke(Lrxo_add)
  rxj_out cmp,RR_P,RR_E
  rxj_fail RXC_LO
  jump 2f
Lrxj_greedy_call:
  rxj_call run,P
  rxj_fail RXC_EQ
2:
  ld(A,P,40)
  mask(A,2)
  cmp A,0
  eq 1f
  // The sets tell nothing about other than ASCII, so this run can give
  // characters back.
  invoke(Lrxj_accept)
  jump Lrxj_trace
1:
  plus(P,48)
  rxj_to RXC_ALWAYS,1,P
  jump Lrxj_work
Lrxj_greedy_scan:
  imm(B,0x7fffffff)
  invoke(Lrxo_limit)
  invoke(Lrxj_run_set)
  invoke(Lrxj_scan)
  rxj_out cmp,RR_P,RR_G
  mov B,P
  plus(B,64)
  rxj_to RXC_LO,1,B
  rxj_to RXC_ALWAYS,1,P
  jump Lrxj_work
Lrxj_greedy_long:
  ld(B,P,24)
  cmp B,RXJ_SCALAR
  ls 1f
#ifndef __aarch64__
  invoke(Lrxj_run_set)
  jz(A,1f)
  ld(B,P,24)
#endif
  invoke(Lrxo_limit)
  rxj_out cmp,RR_P,RR_G
  mov B,P
  plus(B,16)
  rxj_to RXC_HS,0,B
#ifdef __aarch64__
  rxj_call long,P
#else
  invoke(Lrxj_scan)
#endif
  rxj_out cmp,RR_P,RR_G
  rxj_to RXC_LO,0,P
1:
  plus(P,16)
  rxj_to RXC_ALWAYS,0,P
  jump Lrxj_work

// Out: A = nonzero if a scan passes the members of the run at P above ASCII
//   and the run has no limit
// Clobbers: B-H, T
Lrxj_wide_run:
  ld(B,P,24)
  imm(A,0x7fffffff)
  xorq(B,A)
  imm(A,0)
  jnz(B,1f)
  entry
  invoke(Lrxj_run_set)
  shrq(A,1)
  leave
1:
  ret
// Describe the members of the run at P for a scan. Out: A as below
Lrxj_run_set:
  ld(B,P,-8)
  ld(C,P,0)
  ld(D,P,8)
  imm(E,0)

// Describe the units that a scan passes. It can stop at one of them.
// In: C, D = bitmap of the ASCII units, B = character node or 0 for one without
//   members above ASCII, E = 0 to pass its members, 1 to pass others
// Out: A = SCAN_WIDE, SCAN_ASCII without the units above ASCII, or 0 if there
//   are too many ranges or none
// Clobbers: B-H, T. Preserves: P, K, J, S, R
Lrxj_scan_set:
  entry
  keep(C,D)
  keep(E,E)
  imm(A,0)
  st(A,R,RXJ_WIDE)
  st(A,R,RXJ_OTHERS)
  st32(a,R,RXJ_SCAN+SCAN_COUNT)
  imm(G,0)
  jz(B,1f)
  invoke(Lrxj_wide_ranges)
  jz(A,5f)
1:
  ld(C,SP,16)
  ld(D,SP,24)
  ld(E,SP,0)
  ld(A,R,RXJ_OTHERS)
  xorq(E,A)
  mov H,G
  imm(G,-1)
  jz(E,2f)
  // Scan for the listed units. Leave surrogates of Unicode mode to the test.
  xorq(C,G)
  xorq(D,G)
  imm(G,0)
  jz(H,2f)
  keep(C,D)
  imm(A,0xd800)
  imm(B,0xdfff)
  invoke(Lrxj_scan_add)
  take(C,D)
  imm(H,0)
2:
  st32(g,R,RXJ_SCAN+SCAN_FLIP)
  invoke(Lrxj_scan_bits)
  imm(E,0)
3:
  ld(A,R,RXJ_WIDE)
  cmp E,A
  hs 4f
  mov F,E
  shlq(F,4)
  plus(F,R)
  ld(A,F,RXJ_RANGES)
  ld(B,F,RXJ_RANGES+8)
  plus(E,1)
  jz(H,31f)
  imm(C,0xdfff)
  cmp A,C
  hi 31f
  imm(C,0xd800)
  cmp B,C
  hs 5f
31:
  invoke(Lrxj_scan_add)
  jump 3b
4:
  imm(G,SCAN_WIDE)
  ld32(a,R,RXJ_SCAN+SCAN_COUNT)
  cmp A,SCAN_RANGES
  hi 5f
  jnz(A,7f)
  ld32(b,R,RXJ_SCAN+SCAN_FLIP)
  jnz(B,5f)
  // Nothing stops the scan.
  imm(B,-1)
  st32(b,R,RXJ_SCAN+SCAN_FLIP)
  imm(A,0)
  imm(B,0xffff)
  invoke(Lrxj_scan_add)
  jump 7f
5:
  // Pass only the ASCII units.
  imm(A,0)
  st32(a,R,RXJ_SCAN+SCAN_COUNT)
  imm(A,-1)
  st32(a,R,RXJ_SCAN+SCAN_FLIP)
  ld(C,SP,16)
  ld(D,SP,24)
  invoke(Lrxj_scan_bits)
  imm(G,0)
  ld32(a,R,RXJ_SCAN+SCAN_COUNT)
  jz(A,9f)
  cmp A,SCAN_RANGES
  hi 9f
  imm(G,SCAN_ASCII)
7:
  // Fill the other ranges.
  ld32(a,R,RXJ_SCAN)
8:
  ld32(c,R,RXJ_SCAN+SCAN_COUNT)
  mov D,C
  imm(F,SCAN_RANGES)
81:
  cmp D,F
  hs 9f
  mov E,D
  shlq(E,2)
  plus(E,R)
  st32(a,E,RXJ_SCAN)
  plus(D,1)
  jump 81b
9:
  mov A,G
  plus(SP,32)
  leave
// Add the units from A to B to the scan. Clobbers: A-C, T
Lrxj_scan_add:
  minus(B,A)
  shlq(B,16)
  bits(B,A)
  ld32(c,R,RXJ_SCAN+SCAN_COUNT)
  mov T,C
  plus(C,1)
  st32(c,R,RXJ_SCAN+SCAN_COUNT)
  cmp T,SCAN_RANGES
  hs 1f
  shlq(T,2)
  plus(T,R)
  st32(b,T,RXJ_SCAN)
1:
  ret
// Add the ranges of the ASCII bitmap in C and D. Clobbers: A-F, T
Lrxj_scan_bits:
  entry
  imm(E,0)
1:
  // F is the first unit of a range.
  invoke(Lrxj_scan_bit)
  jz(A,3f)
  mov F,E
2:
  plus(E,1)
  cmp E,128
  hs 21f
  invoke(Lrxj_scan_bit)
  jnz(A,2b)
21:
  keep(C,D)
  mov A,F
  mov B,E
  minus(B,1)
  invoke(Lrxj_scan_add)
  take(C,D)
3:
  plus(E,1)
  cmp E,128
  lo 1b
  leave
// Take the lowest bit of the bitmap in C and D to A. Clobbers: B
Lrxj_scan_bit:
  mov A,C
  mask(A,1)
  shrq(C,1)
  mov B,D
  shlq(B,63)
  bits(C,B)
  shrq(D,1)
  ret
// Emit a scan from the input to the limit G for the units described last. It
// stops at the first other unit, or a few units before the limit.
Lrxj_scan:
  entry
  invoke(Lrxo_data)
  keep(J,J)
  addr(A,Lrx_native_scan)
  invoke(Lrxo_invoke)
  imm(C,RXC_ALWAYS)
  invoke(Lrxo_branch)
  ld(A,SP,0)
  st(J,SP,0)
  mov B,J
  invoke(Lrxo_patch)
  ld(A,R,RXJ_SCAN)
  ld(B,R,RXJ_SCAN+8)
  ld(C,R,RXJ_SCAN+16)
  ld(D,R,RXJ_SCAN+24)
  st(A,J,0)
  st(B,J,8)
  st(C,J,16)
  st(D,J,24)
  plus(J,SCAN_SIZE)
  rxj_here
  leave

// Test register A, which is not ASCII, for the character node B. Members
// fall through. Others fail if E is zero. Otherwise E is state 1 of P or a rare
// path.
// D is the rare path that takes over at a surrogate in Unicode mode.
// Out: A = 0 without code if ranges cannot describe the node
Lrxj_wide:
  entry
  keep(D,E)
  invoke(Lrxj_wide_ranges)
  cmp A,0
  eq 8f
  cmp G,0
  eq 1f
  imm(A,RR_B)
  imm(B,RR_A)
  imm(C,-0xd800)
  invoke(Lrxo_add)
  rxj_out compare,RR_B,0x7ff
  imm(C,RXC_LS)
  ld(A,SP,0)
  mov B,P
  minus(B,16)
  invoke(Lrxj_to)
1:
  imm(E,0)
2:
  ld(A,R,RXJ_WIDE)
  cmp E,A
  hs 5f
  keep(E,E)
  shlq(E,4)
  plus(E,R)
  ld(C,E,RXJ_RANGES)
  ld(D,E,RXJ_RANGES+8)
  cmp C,D
  ne 3f
  imm(A,RR_A)
  mov B,C
  invoke(Lrxo_compare)
  imm(C,RXC_EQ)
  jump 4f
3:
  minus(D,C)
  keep(D,D)
  imm(A,0)
  minus(A,C)
  mov C,A
  imm(A,RR_B)
  imm(B,RR_A)
  invoke(Lrxo_add)
  take(B,D)
  imm(A,RR_B)
  invoke(Lrxo_compare)
  imm(C,RXC_LS)
4:
  ld(A,R,RXJ_OTHERS)
  cmp A,0
  ne 6f
  invoke(Lrxo_branch)
  ld(E,SP,0)
  shlq(E,3)
  plus(E,R)
  st(J,E,RXJ_SITES)
  jump 7f
6:
  ld(E,SP,24)
  invoke(Lrxj_wide_no)
7:
  take(E,D)
  plus(E,1)
  jump 2b
5:
  ld(A,R,RXJ_OTHERS)
  cmp A,0
  ne 7f
  imm(C,RXC_ALWAYS)
  ld(E,SP,8)
  invoke(Lrxj_wide_no)
  imm(E,0)
6:
  ld(A,R,RXJ_WIDE)
  cmp E,A
  hs 7f
  mov A,E
  shlq(A,3)
  plus(A,R)
  ld(A,A,RXJ_SITES)
  mov B,J
  plus(E,1)
  keep(E,E)
  invoke(Lrxo_patch)
  take(E,D)
  jump 6b
7:
  imm(A,1)
8:
  take(D,E)
  leave
Lrxj_wide_no:
  cmp E,0
  eq Lrxj_fail_if
  mov A,E
  mov B,P
  cmp E,1
  eq Lrxj_to
  minus(B,16)
  jump Lrxj_to

// Collect the units above ASCII that the character node B matches.
// Out: A = 0 if it needs the matcher, G = nonzero in Unicode mode
// Clobbers: B-F, H, T
Lrxj_wide_ranges:
  entry
  imm(A,0)
  st(A,R,RXJ_WIDE)
  st(A,R,RXJ_OTHERS)
  ld(F,B,56)
  mov G,F
  mask(G,REGEXP_U+REGEXP_V)
  ld(D,B,8)
  cmp D,REGEXP_CHAR
  eq 1f
  cmp D,REGEXP_ANY
  eq 2f
  cmp D,REGEXP_NOTSET
  hi 3f
  // Strings in a class are not one character.
  ld(A,B,48)
  cmp A,0
  negv 4f
  ne 8f
4:
  mask(D,1)
  st(D,R,RXJ_OTHERS)
  ld(B,B,16)
5:
  cmp B,0
  eq 7f
  // Any operation below REGEXP_SET is a range here.
  ld(D,B,8)
  cmp D,REGEXP_SET
  hs 6f
  ld(C,B,16)
  ld(D,B,24)
  mov A,F
  mask(A,REGEXP_I)
  cmp A,0
  eq 4f
  // Without Unicode mode, other units never fold to ASCII.
  cmp G,0
  ne 8f
  cmp D,128
  hs 8f
4:
  invoke(Lrxj_wide_add)
  jump 4f
6:
  cmp D,REGEXP_DIGIT
  lo 8f
  cmp D,REGEXP_SPACE
  hi 8f
  invoke(Lrxj_wide_category)
  cmp A,0
  eq 8f
4:
  ld(B,B,0)
  jump 5b
1:
  mov A,F
  mask(A,REGEXP_I)
  cmp A,0
  ne 8f
  ld(C,B,16)
  mov D,C
  invoke(Lrxj_wide_add)
  jump 7f
2:
  imm(A,1)
  st(A,R,RXJ_OTHERS)
  mask(F,REGEXP_S)
  cmp F,0
  ne 7f
  imm(C,0x2028)
  imm(D,0x2029)
  invoke(Lrxj_wide_add)
  jump 7f
3:
  cmp D,REGEXP_SPACE+1
  ne 4f
  imm(A,1)
  st(A,R,RXJ_OTHERS)
  minus(D,1)
4:
  invoke(Lrxj_wide_category)
  cmp A,0
  eq 8f
7:
  ld(A,R,RXJ_WIDE)
  cmp A,RXJ_WIDE_MAX
  hi 8f
  imm(A,1)
  leave
8:
  imm(A,0)
  leave
// Add C to D without ASCII and astral characters. Clobbers: A, C, D, T
Lrxj_wide_add:
  imm(A,0xffff)
  cmp D,A
  ls 1f
  mov D,A
1:
  cmp C,128
  hs 1f
  imm(C,128)
1:
  cmp C,D
  hi 2f
  ld(A,R,RXJ_WIDE)
  mov T,A
  plus(A,1)
  st(A,R,RXJ_WIDE)
  cmp T,RXJ_WIDE_MAX
  hs 2f
  shlq(T,4)
  plus(T,R)
  st(C,T,RXJ_RANGES)
  st(D,T,RXJ_RANGES+8)
2:
  ret
// Add the category D. Out: A = 0 if it depends on folding
Lrxj_wide_category:
  cmp D,REGEXP_SPACE
  eq 2f
  hs 9f
  cmp D,REGEXP_WORD
  lo 1f
  mov A,F
  mask(A,REGEXP_I)
  cmp A,0
  eq 1f
  cmp G,0
  ne 9f
1:
  mask(D,1)
  cmp D,0
  eq 3f
  entry
  imm(C,128)
  imm(D,0xffff)
  invoke(Lrxj_wide_add)
  jump 4f
2:
  entry
  .irp unit,0x20292028,0x200a2000,0x00a000a0,0x16801680,0x202f202f,0x205f205f,0x30003000,0xfefffeff
  calendar_const C,\unit
  mov D,C
  shrq(D,16)
  mask(C,0xffff)
  invoke(Lrxj_wide_add)
  .endr
4:
  imm(A,1)
  leave
3:
  imm(A,1)
  ret
9:
  imm(A,0)
  ret

// F counts the characters that a run with a maximum can still take.
.macro rxj_lazy_limit data,no
  ld(A,P,\data+8)
  imm(B,0x7fffffff)
  cmp A,B
  eq \no
.endm
.macro rxj_lazy_count
  rxj_out compare,RR_F,0
  rxj_fail RXC_EQ
  imm(A,RR_F)
  imm(B,RR_F)
  imm(C,-1)
  invoke(Lrxo_add)
.endm
Lrxj_lazy:
  invoke(Lrxj_ahead)
  ld(A,P,16)
  imm(B,RXJ_REPEATS)
  cmp A,B
  hi Lrxj_reject
  cmp A,0
  eq 1f
  invoke(Lrxj_least)
1:
  rxj_lazy_limit 16,1f
  imm(B,RXJ_REPEATS)
  cmp A,B
  hi Lrxj_reject
  ld(B,P,16)
  minus(A,B)
  mov B,A
  imm(A,RR_F)
  invoke(Lrxo_imm)
1:
  plus(P,48)
  rxj_entry 1,P
  invoke(Lrxj_lazy_set)
  jz(A,1f)
  invoke(Lrxo_near)
1:
  keep(J,J)
  addr(A,Lrxj_lazy_wide)
  invoke(Lrxj_follow)
  cmp C,RXC_ALWAYS
  eq 2f
  ld(A,P,16)
  ld(B,P,24)
  mask(A,B)
  cmp A,-1
  eq 3f
  xorq(C,1)
  invoke(Lrxo_branch)
  keep(J,J)
  invoke(Lrxj_second)
  imm(A,0)
  mov B,P
  invoke(Lrxj_to)
  imm(C,0)
  invoke(Lrxo_load)
  rxj_here
  jump 4f
3:
  imm(A,0)
  mov B,P
  invoke(Lrxj_to)
4:
  rxj_lazy_limit -32,1f
  rxj_lazy_count
1:
  mov A,P
  minus(A,48)
  imm(B,0)
  invoke(Lrxj_test_set)
  xorq(C,1)
  invoke(Lrxj_fail_if)
  rxj_move 2
  invoke(Lrxj_lazy_set)
  imm(C,RXC_ALWAYS)
  jz(A,1f)
  rxj_out cmp,RR_P,RR_G
  imm(C,RXC_LO)
1:
  keep(C,C)
  ld(B,SP,16)
  invoke(Lrxj_back)
  take(C,D)
  cmp C,RXC_ALWAYS
  eq 2f
  invoke(Lrxj_lazy_scan)
  rxj_to RXC_ALWAYS,1,P
2:
  plus(SP,16)
  rxj_entry 0,P
  rxj_lazy_limit -32,1f
  rxj_out compare,RR_F,0
  mov B,P
  plus(B,RUN_DATA-48)
  rxj_to RXC_EQ,0,B
  rxj_out push,RR_F,RR_F
1:
  imm(A,0)
  mov B,P
  minus(B,16)
  invoke(Lrxj_push)
  plus(P,RUN_DATA-48)
  rxj_plain
  jump Lrxj_trace
// Take the minimum of a lazy run. A short one needs no call if it is ASCII.
Lrxj_least:
  entry
  ld(C,P,16)
  cmp C,RXJ_LEAST
  hi 8f
  shlq(C,1)
  imm(A,RR_T)
  imm(B,RR_P)
  invoke(Lrxo_add)
  rxj_out cmp,RR_T,RR_R
  rxj_fail RXC_HI
  imm(C,0)
1:
  keep(C,C)
  shlq(C,1)
  invoke(Lrxo_load)
  mov A,P
  invoke(Lrxj_shape)
  addr(A,Lrxj_least_slow)
  mov B,P
  minus(B,16)
  invoke(Lrxj_ascii_to)
  invoke(Lrxj_test_shape)
  xorq(C,1)
  invoke(Lrxj_fail_if)
  take(C,D)
  plus(C,1)
  ld(A,P,16)
  cmp C,A
  lo 1b
  shlq(C,1)
  imm(A,RR_P)
  imm(B,RR_P)
  invoke(Lrxo_add)
  jump 9f
8:
  rxj_call least,P
  rxj_fail RXC_EQ
9:
  rxj_entry 0,P
  leave
Lrxj_least_slow:
  rxj_call least,P
  rxj_fail RXC_EQ
  rxj_to RXC_ALWAYS,0,P
  jump Lrxj_work
Lrxj_lazy_scan:
  entry
  imm(B,0x7fffffff)
  invoke(Lrxo_limit)
  invoke(Lrxj_scan)
  leave
// Describe the members of a lazy run that cannot follow it for a scan.
// In: P = set of what can follow. Out: A as from Lrxj_scan_set, or 0 for a run
//   with a limit
// Clobbers: B-H, T
Lrxj_lazy_set:
  rxj_lazy_limit -32,1f
  imm(A,0)
  ret
1:
  imm(A,-1)
  ld(C,P,0)
  ld(D,P,8)
  xorq(C,A)
  xorq(D,A)
  ld(A,P,-48)
  ld(B,P,-40)
  mask(C,A)
  mask(D,B)
  imm(B,0)
  imm(E,0)
  ld(A,P,32)
  jnz(A,Lrxj_scan_set)
  ld(B,P,-56)
  jump Lrxj_scan_set
// Test the block of a unit that is not ASCII.
Lrxj_lazy_wide:
  ld(B,P,32)
  invoke(Lrxo_block)
  imm(A,0)
  mov B,P
  invoke(Lrxj_to)
  rxj_lazy_limit -32,3f
  jump 2f
3:
  invoke(Lrxj_lazy_set)
  cmp A,SCAN_WIDE
  ne 1f
  // The unit cannot follow. A single one between ASCII is not worth a scan.
  imm(A,RR_T)
  imm(B,RR_P)
  imm(C,2)
  invoke(Lrxo_add)
  rxj_out cmp,RR_T,RR_R
  imm(C,RXC_HS)
  invoke(Lrxj_lazy_one)
  imm(C,2)
  invoke(Lrxo_load)
  rxj_out compare,RR_A,128
  imm(C,RXC_LO)
  invoke(Lrxj_lazy_one)
  // Go to the first unit that stops the run or can follow it, and test it again.
  invoke(Lrxj_lazy_scan)
  rxj_check_end
  rxj_to RXC_HS,1,P
  imm(C,0)
  invoke(Lrxo_load)
  rxj_out compare,RR_A,128
  rxj_to RXC_LO,1,P
  jump 1f
// Take one more character on the condition C.
Lrxj_lazy_one:
  addr(A,Lrxj_lazy_retry)
  mov B,P
  minus(B,16)
  jump Lrxj_to
// Take one more character.
Lrxj_lazy_retry:
  rxj_lazy_limit -32,1f
  rxj_out pop,RR_F,RR_F
2:
  rxj_lazy_count
1:
  rxj_check_end
  rxj_fail RXC_HS
  imm(C,0)
  invoke(Lrxo_load)
  mov A,P
  minus(A,48)
  invoke(Lrxj_shape)
  cmp A,SHAPE_RANGE
  eq 1f
  addr(A,Lrxj_lazy_other)
  mov B,P
  minus(B,16)
  invoke(Lrxj_ascii_to)
  invoke(Lrxj_test_shape)
  xorq(C,1)
  invoke(Lrxj_fail_if)
  jump 2f
1:
  invoke(Lrxj_test_shape)
  xorq(C,1)
  addr(A,Lrxj_lazy_out)
  mov B,P
  minus(B,16)
  invoke(Lrxj_to)
2:
  rxj_move 2
  rxj_to RXC_ALWAYS,1,P
  jump Lrxj_work
Lrxj_lazy_out:
  rxj_out compare,RR_A,128
  rxj_fail RXC_LO
Lrxj_lazy_other:
  ld(B,P,-56)
  addr(D,Lrxj_lazy_call)
  imm(E,0)
  invoke(Lrxj_wide)
  cmp A,0
  eq Lrxj_lazy_call
  rxj_move 2
  jump 1f
Lrxj_lazy_call:
  ld(B,P,-56)
  rxj_call atom,B
  rxj_fail RXC_EQ
1:
  rxj_to RXC_ALWAYS,1,P
  jump Lrxj_work

// Helpers for machine code. A result goes to A, zero is a failure.
// Preserves: E, F, K, J, S, R. P advances over what matched.
Lrx_native_atom:
  entry
  keep(E,F)
  rx_simple B
  take(E,F)
  leave
// Find a string of the class B. The bound of a shorter one is in E.
Lrx_native_next_string:
  mov A,E
  jump Lregexp_next_string
Lrx_native_first_string:
  jump Lregexp_first_string
// Finish a greedy run that started at D. B is its data. Out: E = shortest end
Lrx_native_run:
  entry
  mov R,B
  ld(E,R,16)
  shlq(E,1)
  plus(E,D)
  invoke(Lrx_run_other)
  leave
// Take the minimum of a lazy run with the data B.
Lrx_native_least:
  entry
  mov R,B
  ld(E,R,16)
1:
  invoke(Lrx_member_at)
  cmp A,0
  eq 2f
  minus(E,1)
  cmp E,0
  ne 1b
2:
  leave
// P went back one unit in a run that starts at E. Step over a whole pair.
Lrx_native_pair:
  cmp P,E
  eq 1f
  mov D,P
  regexp_pair 1f
  mov P,D
1:
  ret
// P went forward from a high surrogate, whose unit is in A.
Lrx_native_step:
  cmp P,R
  hs 1f
  shrq(A,10)
  cmp A,54
  ne 1f
  rx_unit(a,P)
  shrq(A,10)
  cmp A,55
  ne 1f
  plus(P,2)
1:
  ret
// Go to the next start, or to the end if there is none.
Lrx_native_search:
  entry
  ld(B,K,8)
  ld(C,K,40)
  ld(A,C,40)
  invoke(Lregexp_next_start)
  jnz(A,1f)
  ld(P,K,8)
1:
  leave
#ifdef __aarch64__
Lrx_native_long:
  regexp_class_run P,G,B,0,1
  ret
#endif

// Add the units of a range to those found. x64 has the range N of the set in
// two registers from xmm4 on, ARM64 in v16 and v22 and the following ones.
.macro scan_range first,distance
#ifdef __aarch64__
  sub v2.8h,v0.8h,v\first\().8h
  sub v3.8h,v1.8h,v\first\().8h
  cmhs v2.8h,v\distance\().8h,v2.8h
  cmhs v3.8h,v\distance\().8h,v3.8h
  orr v4.16b,v4.16b,v2.16b
  orr v5.16b,v5.16b,v3.16b
#else
  movdqa xmm1,xmm0
  psubw xmm1,xmm\first
  psubusw xmm1,xmm\distance
  pcmpeqw xmm1,xmm3
  por xmm2,xmm1
#endif
.endm
.macro scan_load index,first,distance
#ifdef __aarch64__
  ld1r {v\first\().8h},[B],2
  ld1r {v\distance\().8h},[B],2
#else
  movd xmm\first,[B+4*\index]
  pshuflw xmm\distance,xmm\first,0x55
  pshuflw xmm\first,xmm\first,0
  punpcklqdq xmm\first,xmm\first
  punpcklqdq xmm\distance,xmm\distance
#endif
.endm
// Go to the next block while all units pass.
.macro scan_blocks all
1:
#ifdef __aarch64__
  sub A,G,P
  cmp A,32
  lo 3f
  ldp q0,q1,[P]
  movi v4.16b,0
  movi v5.16b,0
  scan_range 16,22
  scan_range 17,23
  scan_range 18,24
.if \all
  scan_range 19,25
  scan_range 20,26
  scan_range 21,27
.endif
  uzp1 v4.16b,v4.16b,v5.16b
  eor v4.16b,v4.16b,v6.16b
  shrn v4.8b,v4.8h,4
  fmov A,d4
  cbnz A,2f
  add P,P,32
  b 1b
2:
  rbit A,A
  clz A,A
  lsr A,A,2
  add P,P,A,lsl 1
#else
  lea A,[P+16]
  cmp A,G
  ja 3f
  movdqu xmm0,[P]
  pxor xmm2,xmm2
  scan_range 4,10
  scan_range 5,11
  scan_range 6,12
.if \all
  scan_range 7,13
  scan_range 8,14
  scan_range 9,15
.endif
  pmovmskb eax,xmm2
  xor eax,edx
  jnz 2f
  add P,16
  jmp 1b
2:
  bsf eax,eax
  add P,A
#endif
3:
  ret
.endm

// Pass units in blocks.
// In: P = input, G = end, B = units that pass, see SCAN_RANGES
// Out: P = first other unit, or a place with less than a block before the end
// Clobbers: A, B, C, v0-v6, v16-v27 or xmm0-xmm15. Preserves: D-H, T, K, J, S, R
Lrx_native_scan:
  ld32(a,B,SCAN_FLIP)
  ld32(c,B,SCAN_COUNT)
#ifdef __aarch64__
  dup v6.4s,wa
  scan_load 0,16,22
  scan_load 1,17,23
  scan_load 2,18,24
  scan_load 3,19,25
  scan_load 4,20,26
  scan_load 5,21,27
#else
  pxor xmm3,xmm3
  scan_load 0,4,10
  scan_load 1,5,11
  scan_load 2,6,12
  scan_load 3,7,13
  scan_load 4,8,14
  scan_load 5,9,15
#endif
  cmp C,SCAN_FEW
#ifndef __aarch64__
  // The flip for the mask of a block
  movzx edx,ax
#endif
  hi 5f
  scan_blocks 0
5:
  scan_blocks 1

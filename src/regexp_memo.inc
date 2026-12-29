// Backtracking can take exponential time, because different choices lead to the
// same place of the program at the same input. The rest of an attempt then only
// depends on that state, so it fails again. An attempt that fails too often starts
// again in a copy of the program that remembers states and enters each only once.
//
// A state is an instruction with a choice, the input position, and what the loops
// around it need: the count of iterations, and whether the current one is empty.
// Captures only matter for backreferences. No instruction that can still reach one
// remembers states.
//
// An assertion drops its choices when it matches, although what follows can fail.
// Inside of one, a choice below the others remembers the state once they failed.
//
// The memory does not help if the attempt rarely comes to a state again. It then
// goes back to machine code. Each change waits for a multiple of the failures
// before the last one, so all of them together cost little.

// Kinds of instructions, above the size of their data in the word at -8.
#define RXI_SIZE 0xffff
#define RXI_CHOICE 0x10000
#define RXI_COUNT 0x20000   // the end of a loop with a count, a choice too
#define RXI_BEGIN 0x30000   // sets a slot
#define RXI_EMPTY 0x40000   // compares the input with a slot
#define RXI_LOOKED 0x50000  // ends an assertion
#define RXI_ATOM 0x60000
#define RXI_SWITCH 0x70000  // as many pairs as the operand

// The memory: this header, a copy of the program, the address of a record at the
// same place of a second copy for each choice, the records and a bit for each
// state. All states of a position are next to each other.
#define MEMO_STATES 0    // number of states for each position
#define MEMO_BITS 8      // address of the bits
#define MEMO_REACH 16    // last input position with a state
#define MEMO_FAILED 24   // instruction that remembers a state
#define MEMO_MOVED 40    // distance of the copy from the program
#define MEMO_HITS 48     // failures in this window at a remembered state
#define MEMO_HEADER 64
#define MEMO_PAYS 16     // smallest part of the steps that are hits
#define MEMO_WINDOWS 32  // number of windows before the memory has to pay
#define MEMO_GROWTH 2    // binary logarithm of the factor between two limits
#define MEMO_BYTES 0x1000000
#define MEMO_PROGRAM 0x40000   // largest program
// Record of a choice: its own handler and what its state depends on.
#define STATE_HANDLER 0
#define STATE_ARENA 8
#define STATE_FIRST 16   // number of its first state
#define STATE_TERMS 24   // number of pairs of a slot and a limit behind it
#define STATE_INSIDE 32  // set inside an assertion
#define STATE_SIZE 48
#define STATE_MAX_TERMS 8
#define STATE_MAX 0x10000
// Range of instructions that depend on a slot, while the memory is built.
#define DEPEND_SLOT 0
#define DEPEND_BEGIN 8
#define DEPEND_END 16     // zero for the start of a capture
#define DEPEND_LIMIT 24   // 0 tests the position, DEPEND_LOOK is an assertion
#define DEPEND_SIZE 32
#define DEPEND_LOOK 0xffffffff
#define DEPEND_MAX 64

// DEST = address of the words above.
.macro match_words dest
  ld(\dest,K,32)
  shlq(\dest,4)
  plus(\dest,K)
  plus(\dest,96)
.endm

// Clear all captures and set the start of the match to P. Clobbers: A, C, D
.macro match_clear
  mov C,K
  plus(C,80)
  ld(D,K,32)
  shlq(D,4)
  plus(D,K)
  plus(D,96)
  imm(A,0)
991:
  st(A,C,0)
  st(A,C,8)
  plus(C,16)
  cmp C,D
  lo 991b
  st(P,K,80)
.endm

// Find the bit A of the memory H. Out: F = the word at C, E = its bit
.macro memo_bit
  mov D,A
  mask(D,63)
  mov C,A
  shrq(C,6)
  shlq(C,3)
  ld(E,H,MEMO_BITS)
  plus(C,E)
  ld(F,C,0)
  imm(E,1)
  regexp_shift E
.endm
// The instruction at P: A = handler, B = operand, C = kind, D = bytes of data
.macro memo_instruction
  ld(A,P,0)
  ld(B,P,8)
  ld32(c,A,-8)
  mov D,C
  mask(D,RXI_SIZE)
  minus(C,D)
  cmp C,RXI_SWITCH
  ne 991f
  mov D,B
  shlq(D,4)
991:
.endm

// Machine code has counted a whole window of failures, or the interpreter one of
// failures and steps. Return to go on, or start the attempt again in machine
// code or with a memory.
// In: K = match frame. Clobbers: A-H, T. Preserves: P, K, S, R
Lregexp_tired:
  entry
  interrupted Lregexp_stopped
  match_words B
  ld(A,B,MATCH_NEEDS)
  jnz(A,6f)
  // Give up if the rest of the input is too short or lacks a unit that every
  // match has.
  imm(A,1)
  st(A,B,MATCH_NEEDS)
  // Skip this near the end of the stack, where the attempt can still go on.
  mov T,SP
  plus(T,STACK_BUDGET-NEED_STACK)
  cmp T,BP
  lo 5f
  keep(P,P)
  ld(P,K,80)
  ld(R,K,40)
  ld(R,R,0)
  mov A,R
  invoke(Lregexp_least)
  shlq(A,1)
  plus(A,P)
  ld(B,K,8)
  cmp A,B
  hi 7f
  mov A,R
  imm(J,NEED_NODES)
  invoke(Lregexp_needs)
  jz(A,7f)
  take(P,C)
5:
  imm(J,MATCH_WINDOW)
  leave
7:
#ifdef __aarch64__
  mov ARRAY_TAG,ArrTag
  mov FUNCTION_TAG,FnTag
#endif
  match_words B
  ld(C,B,MATCH_SP)
  mov SP,C
  plus(SP,16)
  ld(P,K,8)
  invoke(Lregexp_forget)
  imm(A,0)
  leave
6:
  imm(J,MATCH_WINDOW)
  ld(C,K,80)
  ld(A,B,MATCH_MEMO)
  jnz(A,2f)
  // Compile a pattern that the interpreter works on for this long.
  ld(R,K,40)
  ld(D,R,80)
  imm(A,REGEXP_INTERPRET)
  cmp D,A
  eq 4f
  shrq(D,32)
  jz(D,3f)
4:
  imm(A,0)
  ld(D,B,MATCH_START)
  cmp C,D
  eq 1f
  st(C,B,MATCH_START)
  ld(C,B,MATCH_FAILS)
  cmp C,0
  negv 9f
  st(A,B,MATCH_FAILS)
9:
  leave
1:
  // An attempt that fails a few times for each unit can still be linear.
  ld(A,B,MATCH_FAILS)
  plus(A,MATCH_WINDOW)
  st(A,B,MATCH_FAILS)
  ld(D,K,8)
  minus(D,C)
  shlq(D,1)
  cmp A,D
  negv 9b
  ld(D,B,MATCH_LIMIT)
  cmp A,D
  negv 9b
  invoke(Lregexp_memo)
  imm(J,MATCH_WINDOW)
  jnz(A,1f)
  // Do not try again.
  match_words B
  imm(A,1)
  shlq(A,63)
  st(A,B,MATCH_FAILS)
  leave
1:
#ifdef __aarch64__
  mov ARRAY_TAG,ArrTag
  mov FUNCTION_TAG,FnTag
#endif
  match_words B
  imm(A,0)
  st(A,B,MATCH_FAILS)
  ld(C,B,MATCH_SP)
  mov SP,C
  plus(SP,16)
  ld(P,K,80)
  jump Lregexp_memo_attempt
2:
  // Stay while the memory pays, and at least for the first pass over the input.
  imm(E,0)
  ld(F,A,MEMO_HITS)
  st(E,A,MEMO_HITS)
  ld(A,B,MATCH_FAILS)
  plus(A,MATCH_WINDOW)
  st(A,B,MATCH_FAILS)
  cmp F,(MATCH_WINDOW+MEMO_PAYS-1)/MEMO_PAYS
  hs 9b
  cmp A,MEMO_WINDOWS*MATCH_WINDOW
  lo 9b
  ld(D,B,MATCH_LIMIT)
  cmp A,D
  lo 9b
  ld(D,K,8)
  minus(D,C)
  cmp A,D
  lo 9b
  st(E,B,MATCH_FAILS)
  shlq(A,MEMO_GROWTH)
  st(A,B,MATCH_LIMIT)
  st(C,B,MATCH_START)
  invoke(Lregexp_forget)
  match_words B
  jump 5f
3:
  imm(A,REGEXP_RUNS)
  st(A,R,80)
5:
  ld(C,B,MATCH_SP)
  mov SP,C
  plus(SP,16)
  ld(P,K,80)
  jump Lregexp_restart

Lregexp_memo_attempt:
  match_clear
  match_words B
  ld(R,B,MATCH_MEMO)
  plus(R,MEMO_HEADER)
  keep(R,P)
  mov A,SP
  st(A,B,MATCH_SP)
  plus(R,16)
  rx_next

// No match starts at P. The next starts reach the same states, so stay here until
// they are behind them. The conditions are those of Lrxj_none.
Lrx_memo_none:
  ld(A,K,8)
  cmp P,A
  hs 9f
  ld(C,K,40)
  ld(A,C,8)
  mov D,A
  mask(D,REGEXP_Y)
  jnz(D,9f)
  ld(D,C,40)
  cmp D,-1
  eq 9f
  ld(D,C,REGEXP_TAIL)
  jz(D,1f)
  ld(D,D,8)
  jnz(D,9f)
1:
  match_words B
  ld(B,B,MATCH_MEMO)
  ld(B,B,MEMO_REACH)
  cmp P,B
  hs 9f
  mov D,A
  rx_unit(a,P)
  plus(P,2)
  mask(D,REGEXP_U+REGEXP_V)
  jz(D,Lregexp_memo_attempt)
  ld(R,K,8)
  invoke(Lrx_native_step)
  jump Lregexp_memo_attempt
9:
  invoke(Lregexp_forget)
  imm(A,0)
  leave

// Give the memory of states back and restore J.
// Clobbers: A-H, T. Preserves: P, K, S, R
Lregexp_forget:
  match_words B
  ld(J,B,MATCH_SAVED)
  ld(A,B,MATCH_MEMO)
  jz(A,1f)
  imm(C,0)
  st(C,B,MATCH_MEMO)
  entry
  imm(B,MEMO_BYTES)
  system(js_vm_release)
  leave
1:
  ret

// Enter the state of a choice, or fail if it has failed before. This counts like
// a failure, since an assertion can enter many states without one.
Lrx_memo:
  rx_step
  mov G,R
  plus(G,MEMO_PROGRAM)
  ld(G,G,-16)
  ld(F,G,STATE_TERMS)
  mov E,G
  imm(A,0)
1:
  jz(F,4f)
  ld(C,E,STATE_SIZE)
  plus(C,K)
  ld(C,C,0)
  ld(D,E,STATE_SIZE+8)
  jnz(D,2f)
  imm(D,1)
  cmp C,P
  imm(C,1)
  eq 3f
  imm(C,0)
  jump 3f
2:
  cmp C,D
  ls 3f
  mov C,D
3:
  plus(D,1)
  product A,D
  plus(A,C)
  plus(E,16)
  minus(F,1)
  jump 1b
4:
  ld(C,G,STATE_FIRST)
  plus(A,C)
  ld(H,G,STATE_ARENA)
  ld(D,K,0)
  mov C,P
  minus(C,D)
  shrq(C,1)
  ld(D,H,MEMO_STATES)
  product C,D
  plus(A,C)
  ld(C,H,MEMO_REACH)
  cmp P,C
  ls 5f
  st(P,H,MEMO_REACH)
5:
  memo_bit
  mov T,F
  mask(T,E)
  jz(T,5f)
  ld(A,H,MEMO_HITS)
  plus(A,1)
  st(A,H,MEMO_HITS)
  jump Lrx_fail
5:
  ld(T,G,STATE_INSIDE)
  jnz(T,6f)
  bits(F,E)
  st(F,C,0)
  jump 7f
6:
  plus(H,MEMO_FAILED)
  rx_push H,A
7:
  ld(B,R,-8)
  ld(A,G,STATE_HANDLER)
  goto(A)
// All choices of the state B have failed.
Lrx_memo_failed:
  mov H,B
  mov A,P
  memo_bit
  bits(F,E)
  st(F,C,0)
  jump Lrx_fail

// Build the memory of states for the pattern of a match frame.
// In: K = match frame
// Out: A = 1 if it is in the frame, or 0 if no choice can use it
// Clobbers: B-H, T, J. Preserves: P, K, S, R
Lregexp_memo:
  entry
  keep(P,K)
  minus(SP,DEPEND_MAX*DEPEND_SIZE)
  ld(C,K,40)
  ld(P,C,104)
  ld(J,C,120)
  imm(A,MEMO_PROGRAM)
  cmp J,A
  hi 8f
  plus(J,P)
  mov R,SP
  invoke(Lregexp_state_ranges)
  jz(A,8f)
  keep(H,T)
  imm(A,MEMO_BYTES)
  system(js_vm_arena)
  take(H,T)
  jz(A,8f)
  ld(C,K,40)
  ld(P,C,104)
  mov K,A
  plus(A,MEMO_HEADER)
  mov B,A
  minus(B,P)
  st(B,K,MEMO_MOVED)
  ld(C,C,120)
  mov B,A
  plus(B,MEMO_PROGRAM)
  plus(B,C)
  st(B,K,MEMO_BITS)
  mov B,P
  keep(H,T)
  system(memcpy)
  take(H,T)
  addr(A,Lrx_memo_none)
  st(A,K,MEMO_HEADER)
  addr(A,Lrx_memo_failed)
  st(A,K,MEMO_FAILED)
  st(K,K,MEMO_FAILED+8)
  invoke(Lregexp_state_records)
  // Is there a bit for each state of each position, the end included?
  mov D,K
  ld(K,SP,DEPEND_MAX*DEPEND_SIZE+8)
  ld(A,K,8)
  ld(B,K,0)
  minus(A,B)
  shrq(A,1)
  plus(A,1)
  ld(B,D,MEMO_STATES)
  product A,B
  imm(C,MEMO_BYTES)
  plus(C,D)
  ld(E,D,MEMO_BITS)
  minus(C,E)
  shlq(C,3)
  jz(A,7f)
  cmp A,C
  hi 7f
  match_words B
  st(D,B,MATCH_MEMO)
  imm(A,1)
  jump 9f
7:
  mov A,D
  imm(B,MEMO_BYTES)
  system(js_vm_release)
8:
  imm(A,0)
9:
  plus(SP,DEPEND_MAX*DEPEND_SIZE)
  take(P,K)
  leave

// Find the slots that states depend on.
// In: P = program, J = its end, R = room for DEPEND_MAX ranges
// Out: H = end of the ranges, T = last instruction that can reach a
//   backreference or zero, A = 0 if there are too many ranges or if no choice
//   follows T
// Clobbers: B-G, P. Preserves: K, J, S, R
Lregexp_state_ranges:
  mov H,R
  imm(T,0)
  keep(T,T)
1:
  cmp P,J
  hs 9f
  memo_instruction
  mov E,P
  plus(P,16)
  cmp C,RXI_COUNT
  hi 3f
  jz(C,8f)
  st(E,SP,0)
  // A loop that contains a backreference reaches it from everywhere.
  cmp B,0
  gev 2f
  plus(B,P)
  cmp B,T
  hi 2f
  mov T,E
2:
  cmp C,RXI_COUNT
  ne 8f
  // Counts from the minimum on are equal if there is no maximum.
  ld(B,P,0)
  ld32(f,P,12)
  imm(A,0x7fffffff)
  cmp F,A
  ne 7f
  ld32(f,P,8)
  jump 7f
3:
  imm(F,0)
  cmp C,RXI_EMPTY
  eq 7f
  cmp C,RXI_BEGIN
  eq 5f
  imm(F,DEPEND_LOOK)
  cmp C,RXI_LOOKED
  eq 7f
  cmp C,RXI_ATOM
  ne 8f
  ld(A,B,8)
  cmp A,REGEXP_REF
  ne 8f
  mov T,E
  jump 8f
5:
  mov A,H
  minus(A,R)
  cmp A,DEPEND_MAX*DEPEND_SIZE
  hs 6f
  imm(A,0)
  st(B,H,DEPEND_SLOT)
  st(E,H,DEPEND_BEGIN)
  st(A,H,DEPEND_END)
  plus(H,DEPEND_SIZE)
  jump 8f
7:
  // The range of slot B ends here.
  mov G,H
71:
  cmp G,R
  eq 6f
  minus(G,DEPEND_SIZE)
  ld(A,G,DEPEND_SLOT)
  cmp A,B
  ne 71b
  st(E,G,DEPEND_END)
  st(F,G,DEPEND_LIMIT)
8:
  plus(P,D)
  jump 1b
6:
  mov T,J
9:
  take(B,C)
  imm(A,0)
  cmp B,T
  ls 1f
  imm(A,1)
1:
  ret

// Write a record for each choice that can remember states. The copy of the
// instruction refers to it.
// In: P = program, J = its end, R to H = ranges, T = last instruction that can
//   reach a backreference, K = memory with the place of the records in MEMO_BITS
// Out: the place behind the records there. Clobbers: A-G, P. Preserves: the rest
Lregexp_state_records:
1:
  cmp P,J
  hs 9f
  memo_instruction
  jz(C,8f)
  cmp C,RXI_COUNT
  hi 8f
  cmp P,T
  ls 8f
  ld(G,K,MEMO_BITS)
  st(A,G,STATE_HANDLER)
  st(K,G,STATE_ARENA)
  ld(A,K,MEMO_STATES)
  st(A,G,STATE_FIRST)
  // B = number of terms, F = product of their values
  imm(B,0)
  st(B,G,STATE_INSIDE)
  imm(F,1)
  mov E,R
2:
  cmp E,H
  hs 6f
  ld(A,E,DEPEND_BEGIN)
  cmp P,A
  ls 5f
  ld(A,E,DEPEND_END)
  cmp P,A
  hi 5f
  ld(A,E,DEPEND_LIMIT)
  imm(C,DEPEND_LOOK)
  cmp A,C
  ne 3f
  st(C,G,STATE_INSIDE)
  jump 5f
3:
  cmp B,STATE_MAX_TERMS
  hs 8f
  mov C,B
  shlq(C,4)
  plus(C,G)
  st(A,C,STATE_SIZE+8)
  ld(A,E,DEPEND_SLOT)
  st(A,C,STATE_SIZE)
  plus(B,1)
  ld(A,C,STATE_SIZE+8)
  jnz(A,4f)
  imm(A,1)
4:
  plus(A,1)
  cmp A,STATE_MAX
  hi 8f
  product F,A
  cmp F,STATE_MAX
  hi 8f
5:
  plus(E,DEPEND_SIZE)
  jump 2b
6:
  st(B,G,STATE_TERMS)
  ld(A,K,MEMO_STATES)
  plus(A,F)
  st(A,K,MEMO_STATES)
  ld(A,K,MEMO_MOVED)
  plus(A,P)
  addr(C,Lrx_memo)
  st(C,A,0)
  plus(A,MEMO_PROGRAM)
  st(G,A,0)
  shlq(B,4)
  plus(G,B)
  plus(G,STATE_SIZE)
  st(G,K,MEMO_BITS)
8:
  plus(P,D)
  plus(P,16)
  jump 1b
9:
  ret

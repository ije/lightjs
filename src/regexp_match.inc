// P is the current UTF-16 input pointer. K owns the search range, flags,
// capture pairs and the slots of the program. R is the program counter.
// Choices live on the native stack as pairs of an instruction and an input
// pointer. Failing takes the newest pair and continues there. An undo
// instruction restores a value in the frame and fails again, so going back
// costs only what the abandoned path has changed.
#ifdef __aarch64__
// Index the 16 bitmap bytes with the high bits of each ASCII code.
.macro regexp_class_bits
  ushr v1.16b,v0.16b,3
  and v2.16b,v0.16b,v5.16b
  tbl v1.16b,{v3.16b},v1.16b
  ushl v2.16b,v4.16b,v2.16b
  cmtst v1.16b,v1.16b,v2.16b
.endm

// Skip members of the class, or units outside it when members is empty.
// Leave the first exception, non-ASCII unit or short tail to the matcher.
.macro regexp_class_run ptr,end,base,offset,members=
  sub x13,\end,\ptr
  cmp x13,32
  lo 983f
  ldur q3,[\base,\offset]
  movi v4.16b,1
  movi v5.16b,7
981:
  ldp q0,q1,[\ptr]
  uqxtn v0.8b,v0.8h
  uqxtn2 v0.16b,v1.8h
  regexp_class_bits
.ifnb \members
  mvn v1.16b,v1.16b
.else
  orr v1.16b,v1.16b,v0.16b
  cmlt v1.16b,v1.16b,0
.endif
  shrn v1.8b,v1.8h,4
  fmov x13,d1
  cbnz x13,982f
  add \ptr,\ptr,32
  sub x13,\end,\ptr
  cmp x13,32
  hs 981b
  b 983f
982:
  rbit x13,x13
  clz x13,x13
  lsr x13,x13,2
  add \ptr,\ptr,x13,lsl 1
983:
.endm
#endif
.macro regexp_number reg
#ifdef __aarch64__
  ucvtf d0,\reg
#else
  cvtsi2sd xmm0,\reg
#endif
  fpout(A)
.endm

// D is strictly between the input bounds. Find the lead unit of a pair.
.macro regexp_pair no
  rx_unit(b,D)
  shrq(B,10)
  cmp B,55
  ne \no
  minus(D,2)
  rx_unit(b,D)
  shrq(B,10)
  cmp B,54
  ne \no
.endm

// The word before a handler leads to its emitter in regexp_jit.
.macro rx_handler name,emitter
.ifb \emitter
  .long Lrxj_\name-Lrx_\name
.else
  .long Lrxj_\emitter-Lrx_\name
.endif
Lrx_\name:
.endm
// Attempts before a pattern is compiled, and bytes of input that are worth
// it at once.
#ifndef REGEXP_RUNS
#ifdef __aarch64__
#define REGEXP_RUNS 32
#else
#define REGEXP_RUNS 1024  // new code costs more, most of all under Rosetta
#endif
#endif
#ifndef REGEXP_LONG
#define REGEXP_LONG 2048
#endif
#define REGEXP_INTERPRET 0x40000000
// Handlers receive their operand in B and the address after it in R.
.macro rx_next
#ifdef __aarch64__
  ldp A,B,[R],16
  br A
#else
  mov A,[R]
  mov B,[R+8]
  add R,16
  jmp A
#endif
.endm
.macro rx_push target,input
  keep(\target,\input)
  check_stack fail=Lregexp_overflow
.endm

// Load the unit at P. Branch at the end of the input or outside ASCII.
.macro rx_ascii other
  ld(C,K,8)
  cmp P,C
  hs \other
  rx_unit(a,P)
  cmp A,128
  hs \other
.endm

// Branch if the ASCII unit in A is not in the set at R. CLOBBERS C.
.macro rx_member offset,no
  mov C,A
  shrq(C,6)
#ifdef __aarch64__
  add C,R,C,lsl 3
  ldr C,[C,\offset]
  lsr C,C,A
  tbz C,0,\no
#else
  mov C,[R+C*8+\offset]
  bt C,A
  jnc \no
#endif
.endm

// Test the character at P with a node. Its flags can differ from the pattern.
.macro rx_simple node
  mov R,\node
  ld(A,R,56)
  st(A,K,16)
  invoke(Lregexp_simple)
.endm

// In: P = start
// Out: A = 1 with the end in P, or 0
// Clobbers: B-H, T. Preserves: K, J, S, R
Lregexp_execute:
  entry
  ld(R,K,40)
  // A code word has the generation of its area above the offset. Without
  // one the word counts attempts.
  ld(A,R,80)
  mov B,A
  shrq(B,32)
  cmp B,0
  eq 2f
1:
  mov C,S
  plus(C,CACHE_PAGE)
  ld(B,C,REGEXP_CODE+8-CACHE_PAGE)
  xorq(B,A)
  shrq(B,32)
  cmp B,0
  ne 3f
  ld(B,C,REGEXP_CODE-CACHE_PAGE)
  low32 A
  plus(A,B)
  goto(A)
3:
  // The area was reused or belongs to another realm.
  imm(A,0)
2:
  imm(B,REGEXP_INTERPRET)
  cmp A,B
  eq 4f
  // Compile a hot pattern, or a cold one for a long input. Nested loops
  // can take long on a short one.
  plus(A,1)
  st(A,R,80)
  mov C,A
  shrq(C,31)
  shlq(A,33)
  shrq(A,33)
  imm(B,REGEXP_RUNS)
  cmp A,B
  hs 5f
  ld(B,K,8)
  minus(B,P)
  cmp C,0
  eq 6f
  shlq(B,6)
6:
  imm(A,REGEXP_LONG)
  cmp B,A
  lo 4f
5:
  mov A,R
  invoke(Lregexp_jit)
  st(A,R,80)
  cmp A,0
  ne 1b
  imm(A,REGEXP_INTERPRET)
  st(A,R,80)
4:
  ld(R,R,104)
  ld(A,K,32)
  shlq(A,4)
  plus(A,K)
  plus(A,96)
  // The first instruction ends the match once every choice has failed.
  keep(R,P)
  mov B,SP
  st(B,A,0)
  plus(R,16)
  rx_next

rx_handler none
  imm(A,0)
  leave
rx_handler match
  plus(B,K)
  ld(A,B,0)
  mov SP,A
  plus(SP,16)
  imm(A,1)
  leave
rx_handler fail,go_fail
  interrupted Lregexp_stopped
  take(R,P)
  rx_next

// Literals of one to four units.
.macro rx_literal bytes
  ld(C,K,8)
  minus(C,P)
  cmp C,\bytes
  lo Lrx_fail
.if \bytes == 2
  rx_unit(a,P)
.elseif \bytes == 8
  ld(A,P,0)
.else
  ld32(a,P,0)
.endif
.if \bytes == 6
  ld16(c,P,4)
  shlq(C,32)
  bits(A,C)
.endif
  cmp A,B
  ne Lrx_fail
  plus(P,\bytes)
  rx_next
.endm
rx_handler unit
  rx_literal 2
rx_handler units2
  rx_literal 4
rx_handler units3
  rx_literal 6
rx_handler units4
  rx_literal 8
// B is a lower case ASCII letter and matches both cases.
rx_handler letter
  ld(C,K,8)
  cmp P,C
  hs Lrx_fail
  rx_unit(a,P)
  bits(A,32)
  cmp A,B
  ne Lrx_fail
  plus(P,2)
  rx_next
rx_handler class
  ld(C,K,8)
  cmp P,C
  hs Lrx_fail
  rx_unit(a,P)
  cmp A,128
  hs 1f
  rx_member 0,Lrx_fail
  plus(P,2)
  plus(R,16)
  rx_next
1:
  plus(R,16)
  jump Lrx_atom
rx_handler atom
  keep(R,R)
  rx_simple B
  take(R,C)
  cmp A,0
  eq Lrx_fail
  rx_next
rx_handler start
  ld(A,K,0)
  cmp P,A
  ne Lrx_fail
  rx_next
rx_handler end
  ld(A,K,8)
  cmp P,A
  ne Lrx_fail
  rx_next

rx_handler skip
  plus(R,B)
  rx_next
rx_handler drop
  plus(SP,16)
  plus(R,B)
  rx_next
// Continue here and keep a choice at B, or the other way around.
rx_handler fork
  plus(B,R)
  rx_push B,P
  rx_next
rx_handler fork_back
  plus(B,R)
  plus(R,32)
  rx_push R,P
  mov R,B
  rx_next
// Skip a choice if the next character already decides. The first set is
// for the preferred path. Other than ASCII is left to the paths.
rx_handler choice
  plus(B,R)
  rx_ascii 1f
  rx_member 0,3f
  rx_member 16,2f
1:
  rx_push B,P
2:
  plus(R,32)
  rx_next
3:
  rx_member 16,Lrx_fail
  mov R,B
  rx_next
rx_handler loop
  plus(B,R)
  rx_ascii 1f
  rx_member 0,3f
  rx_member 16,2f
1:
  plus(R,32)
  rx_push R,P
2:
  mov R,B
  rx_next
3:
  rx_member 16,Lrx_fail
  plus(R,32)
  rx_next
// The end of this arm drops the choice, so always make one.
rx_handler arm
  plus(B,R)
  rx_ascii 1f
  rx_member 0,2f
1:
  rx_push B,P
  plus(R,16)
  rx_next
2:
  mov R,B
  rx_next

// Slots at offset B. The undo instruction follows if one is needed.
rx_handler open
  plus(B,K)
  st(P,B,0)
  rx_next
rx_handler zero
  plus(B,K)
  imm(A,0)
  st(A,B,0)
  rx_next
rx_handler mark
  mov D,P
  jump 1f
rx_handler zero_mark
  imm(D,0)
1:
  plus(B,K)
  ld(A,B,0)
  st(D,B,0)
  rx_push R,A
  plus(R,16)
  rx_next
rx_handler undo
  plus(B,K)
  st(P,B,0)
  jump Lrx_fail
rx_handler empty
  plus(B,K)
  ld(A,B,0)
  cmp P,A
  eq Lrx_fail
  rx_next
rx_handler empty_counted
  plus(B,K)
  ld(A,B,0)
  cmp P,A
  ne 1f
  ld(C,R,0)
  plus(C,K)
  ld(C,C,0)
  ld(D,R,8)
  cmp C,D
  hs Lrx_fail
1:
  plus(R,16)
  rx_next

// Count an iteration and leave the loop, repeat it or do both.
.macro rx_count lazy
  plus(B,R)
  ld(C,R,0)
  plus(C,K)
  ld(D,C,0)
  mov E,R
  plus(E,16)
  rx_push E,D
  plus(D,1)
  st(D,C,0)
  ld32(e,R,8)
  ld32(f,R,12)
  plus(R,32)
  cmp D,E
  lo 1f
  cmp D,F
  hs 2f
.if \lazy
  keep(B,P)
2:
  rx_next
1:
  mov R,B
  rx_next
.else
  keep(R,P)
1:
  mov R,B
2:
  rx_next
.endif
.endm
rx_handler count
  rx_count 0
rx_handler count_lazy
  rx_count 1

// Set the capture at offset B. The next pair undoes it and holds the slot
// of the other end, or the width.
.macro rx_close kind
  plus(B,K)
  ld(E,B,0)
  ld(F,B,8)
  keep(E,F)
  rx_push R,B
  ld(C,R,8)
.ifc \kind,fixed
  mov D,P
  minus(D,C)
  st(D,B,0)
  st(P,B,8)
.else
  plus(C,K)
  ld(C,C,0)
.ifc \kind,reverse
  st(P,B,0)
  st(C,B,8)
.else
  st(C,B,0)
  st(P,B,8)
.endif
.endif
  plus(R,16)
  rx_next
.endm
rx_handler close
  rx_close forward
rx_handler close_reverse
  rx_close reverse
rx_handler close_fixed
  rx_close fixed
rx_handler capture_undo
  take(E,F)
  st(E,P,0)
  st(F,P,8)
  jump Lrx_fail
rx_handler reset
  plus(B,K)
  ld(D,R,0)
  imm(A,0)
  plus(R,16)
1:
  ld(E,B,0)
  cmp E,0
  eq 2f
  ld(F,B,8)
  st(A,B,0)
  st(A,B,8)
  keep(E,F)
  rx_push R,B
2:
  plus(B,16)
  minus(D,1)
  cmp D,0
  ne 1b
  plus(R,16)
  rx_next

// Assertions save the stack and the position in two slots.
rx_handler look
  plus(B,K)
  mov A,SP
  st(A,B,0)
  st(P,B,8)
  rx_next
rx_handler look_end
  plus(B,K)
  ld(A,B,0)
  ld(P,B,8)
  mov SP,A
  rx_next
rx_handler look_fail
  plus(B,K)
  ld(A,B,0)
  mov SP,A
  rx_next
rx_handler push_clear
  rx_push R,P
  plus(R,32)
  rx_next
rx_handler clear
  plus(B,K)
  ld(D,R,0)
  imm(A,0)
1:
  st(A,B,0)
  st(A,B,8)
  plus(B,16)
  minus(D,1)
  cmp D,0
  ne 1b
  jump Lrx_fail

// Repeat one character: node, set, minimum and maximum, then the retry
// instruction with its flags and the set of what can follow. A choice
// holds the shortest end next to the current one.
rx_handler greedy
  ld(E,R,16)
  shlq(E,1)
  plus(E,P)
  ld(F,R,24)
  shlq(F,1)
  plus(F,P)
  ld(G,K,8)
  cmp F,G
  ls 1f
  mov F,G
1:
  mov D,P
#ifdef __aarch64__
  regexp_class_run P,F,R,0,1
#endif
2:
  cmp P,F
  hs 3f
  rx_unit(a,P)
  cmp A,128
  hs Lrx_greedy_other
  rx_member 0,3f
  plus(P,2)
  jump 2b
3:
  cmp P,E
  lo Lrx_fail
  ld(C,R,40)
  mask(C,2)
  cmp C,0
  ne 6f
// Keep the longest run that what follows accepts.
Lrx_greedy_end:
  cmp P,G
  hs 5f
  rx_unit(a,P)
  cmp A,128
  hs 5f
  rx_member 48,Lrx_greedy_step
5:
  cmp P,E
  eq 6f
  keep(E,E)
  mov C,R
  plus(C,32)
  rx_push C,P
6:
  plus(R,64)
  rx_next
rx_handler greedy_retry
  take(E,C)
  minus(R,48)
  ld(G,K,8)
Lrx_greedy_step:
  cmp P,E
  eq Lrx_fail
  minus(P,2)
  ld(B,R,40)
  mask(B,1)
  cmp B,0
  eq Lrx_greedy_end
  cmp P,E
  eq Lrx_greedy_end
  mov D,P
  regexp_pair Lrx_greedy_end
  mov P,D
  jump Lrx_greedy_end

// Count from the start D, since a character can have two units.
Lrx_greedy_other:
  invoke(Lrx_run_other)
  cmp A,0
  eq Lrx_fail
  ld(G,K,8)
  jump Lrx_greedy_end

// In: R = data of a run that started at D, P = input, E = shortest end if
//   the run has reached its minimum
// Out: A = 1 and P = end, or 0 below the minimum. E = shortest end
// Clobbers: B-D, F-H, T. Preserves: K, J, S, R
Lrx_run_other:
  entry
  mov A,P
  minus(A,D)
  shrq(A,1)
  keep(A,E)
1:
  ld(D,SP,0)
  ld(C,R,16)
  cmp D,C
  ne 2f
  st(P,SP,8)
2:
  ld(C,R,24)
  cmp D,C
  hs 5f
  ld(C,K,8)
  cmp P,C
  hs 5f
  rx_unit(a,P)
  cmp A,128
  hs 3f
  rx_member 0,5f
  plus(P,2)
  jump 4f
3:
  ld(B,R,-8)
  keep(R,R)
  rx_simple B
  take(R,B)
  cmp A,0
  eq 5f
4:
  ld(D,SP,0)
  plus(D,1)
  st(D,SP,0)
  jump 1b
5:
  take(D,E)
  ld(C,R,16)
  imm(A,0)
  cmp D,C
  lo 6f
  imm(A,1)
6:
  leave

// F counts the characters that the run can still take.
rx_handler lazy
  ld(E,R,16)
  ld(F,R,24)
  minus(F,E)
1:
  cmp E,0
  eq Lrx_lazy_end
  minus(E,1)
  invoke(Lrx_member_at)
  cmp A,0
  eq Lrx_fail
  jump 1b
rx_handler lazy_retry
  take(F,C)
  minus(R,48)
2:
  minus(F,1)
  invoke(Lrx_member_at)
  cmp A,0
  eq Lrx_fail
// Take the shortest run that what follows accepts.
Lrx_lazy_end:
  ld(G,K,8)
  cmp P,G
  hs 4f
  rx_unit(a,P)
  cmp A,128
  hs 4f
  rx_member 48,3f
4:
  cmp F,0
  eq 5f
  keep(F,F)
  mov C,R
  plus(C,32)
  rx_push C,P
5:
  plus(R,64)
  rx_next
3:
  cmp F,0
  eq Lrx_fail
  minus(F,1)
  rx_member 0,Lrx_fail
  plus(P,2)
  jump Lrx_lazy_end

// In: R = data of a repeated character, P = input
// Out: A = 1 after a member, or 0
// Clobbers: B-D, G, H, T. Preserves: E, F, K, J, S, R
Lrx_member_at:
  rx_ascii 2f
  rx_member 0,1f
  plus(P,2)
  imm(A,1)
  ret
1:
  imm(A,0)
  ret
2:
  entry
  keep(E,F)
  ld(B,R,-8)
  rx_simple B
  take(E,F)
  leave

#include "regexp_jit.inc"
#include "regexp_match_atom.inc"
#include "regexp_match_run.inc"
#include "regexp_match_result.inc"

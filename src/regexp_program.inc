// Compile the node tree to a linear program for the matcher. An
// instruction is a handler and its operand, sometimes followed by data.
// Programs are emitted backward from the match, so the address and the
// first characters of whatever follows a node are known when it is emitted.
// Jumps are relative to the end of the first pair, so programs can move.
// P points to the state below, J to the last instruction, K to the header.
#define RX_FIRST 0      // ASCII units that can come next, as two words
#define RX_LOOP 16      // set inside a loop
#define RX_DEFINITE 24  // captures that every path has set
#define RX_SLOTS 32     // offset of the next free slot in the match frame
#define RX_REFS 40      // a bit for each capture that is read before its end
#define RX_CLASS 48     // ASCII members of the current character
#define RX_SIZE 64      // upper bound of the program size
#define RX_BRANCH 72    // depth of loops, alternatives and assertions
#define RX_NESTED 80    // a loop has another loop inside
#define RX_LEAST 88     // units that every match of what follows has
#define RX_CLOSED 96    // a bit for each capture that Lrx_measure has left
#define RX_READS 104    // number of backreferences in the program
#define RX_AHEAD 112    // the next two character nodes, or zero for others
#define RX_STATE 128
#define RX_CAPTURE_BITS 63  // captures from here on share the last bit
// Locals of Lrx_emit_loop.
#define RX_LOOP_NEXT 0
#define RX_LOOP_FIRST 8
#define RX_LOOP_OUTER 24
#define RX_LOOP_DEFINITE 32
#define RX_LOOP_KIND 40
#define RX_LOOP_START 48
#define RX_LOOP_COUNT 56
#define RX_LOOP_END 64
#define RX_LOOP_LEAST 72
#define RX_LOOP_READS 80
#define RX_LOOP_LOCALS 96
#define RX_ROOM 1024      // most bytes to check
#define RX_LONG 0x10000   // limit of RX_LEAST for a loop
#define KIND_REPEAT 1
#define KIND_COUNT 2
#define KIND_EMPTY 4
#define KIND_CAPTURE 8

.macro rx_data first,second
  minus(J,16)
  st(\first,J,0)
  st(\second,J,8)
.endm
.macro rx_emit name,operand
  addr(A,Lrx_\name)
  rx_data A,\operand
.endm
.macro rx_slots dest,bytes
  ld(\dest,P,RX_SLOTS)
  mov A,\dest
  plus(A,\bytes)
  st(A,P,RX_SLOTS)
.endm
.macro rx_ahead_none
  imm(A,0)
  st(A,P,RX_AHEAD)
  st(A,P,RX_AHEAD+8)
.endm
.macro rx_branch step
  ld(A,P,RX_BRANCH)
  plus(A,\step)
  st(A,P,RX_BRANCH)
.endm
// Any character can follow.
.macro rx_first_any
  imm(A,-1)
  st(A,P,RX_FIRST)
  st(A,P,RX_FIRST+8)
.endm

// In: K = pattern header. Out: its program and frame size are set
// Clobbers: A-H, T. Preserves: P, K, J, S, R
Lregexp_program:
  entry
  keep(P,J)
  minus(SP,RX_STATE)
  mov P,SP
  rx_first_any
  imm(A,0)
  st(A,P,RX_LOOP)
  st(A,P,RX_DEFINITE)
  st(A,P,RX_REFS)
  st(A,P,RX_CLOSED)
  st(A,P,RX_READS)
  st(A,P,RX_BRANCH)
  st(A,P,RX_NESTED)
  st(A,P,RX_LEAST)
  st(A,P,RX_AHEAD)
  st(A,P,RX_AHEAD+8)
  imm(A,32)
  st(A,P,RX_SIZE)
  ld(A,K,16)
  shlq(A,4)
  plus(A,96)
  st(A,P,RX_SLOTS)
  ld(A,K,0)
  invoke(Lrx_measure)
  ld(A,S,HEAP)
  plus(A,7)
  mask(A,-8)
  ld(J,P,RX_SIZE)
  plus(J,A)
  mov B,S
  plus(B,SCRIPT_SIZE)
  cmp J,B
  hi Lthrow_limit
  keep(J,A)
  rx_slots B,MATCH_WORDS
  rx_emit match,B
  ld(R,K,0)
  invoke(Lrx_emit_list)
  imm(B,0)
  rx_emit none,B
  take(C,A)
  minus(C,J)
  st(C,K,120)
  ld(B,P,RX_NESTED)
  st(B,K,80)
  mov B,A
  plus(B,C)
  st(B,S,HEAP)
  keep(A,A)
  mov B,J
  system(memmove)
  take(A,B)
  invoke(Lpool_string)
  st(A,K,104)
  ld(B,P,RX_SLOTS)
  plus(B,8)
  mask(B,-16)
  st(B,K,112)
  plus(SP,RX_STATE)
  take(P,J)
  leave

// In: A = first node, P = state
// Out: A = width in units if the list is fixed, has no captures and leaves
//   no choice, else -1. B = 1 if it can match without input.
// Groups keep bit 1 of [40] if they can match without input, and bit 2 if
// their width is not fixed or they leave a choice. A fixed
// capture has its width plus one from bit 8. An alternative sets [40]
// if both arms have the same fixed width.
// Clobbers: A-H, T. Preserves: P, K, J, S, R
Lrx_measure:
  entry
  check_stack
  mov R,A
  imm(A,0)
  imm(B,1)
  keep(A,B)
Lrx_measure_node:
  cmp R,0
  eq 9f
  ld(D,R,8)
  ld(A,R,56)
  // References, strings and reverse characters repeat like groups.
  imm(C,384)
  cmp D,REGEXP_REF
  hs 2f
  mask(A,REGEXP_REVERSE)
  jnz(A,2f)
  imm(C,128)
  cmp D,REGEXP_SET
  ne 2f
  ld(A,R,48)
  cmp A,0
  negv 2f
  eq 2f
  imm(C,384)
2:
  ld(A,P,RX_SIZE)
  plus(A,C)
  st(A,P,RX_SIZE)
  cmp D,REGEXP_OR
  eq 6f
  cmp D,REGEXP_GROUP
  hs 4f
  cmp D,REGEXP_REF
  hi 8f
  eq 3f
  cmp D,REGEXP_SET
  ne 2f
  ld(A,R,48)
  cmp A,0
  negv 2f
  ne 7f
2:
  ld(E,R,24)
  ld(F,R,32)
  cmp E,0
  eq 2f
  imm(A,0)
  st(A,SP,8)
2:
  cmp E,F
  ne 7f
  ld(A,R,56)
  mov B,A
  mask(A,REGEXP_U+REGEXP_V)
  cmp A,0
  eq 2f
  cmp D,REGEXP_CHAR
  ne 7f
  mask(B,REGEXP_I)
  cmp B,0
  ne 7f
  ld(A,R,16)
  shrq(A,11)
  cmp A,27
  eq 7f
  cmp A,31
  hi 7f
2:
  ld(A,SP,0)
  cmp A,0
  negv 8f
  plus(A,E)
  st(A,SP,0)
  jump 8f
3:
  // Several groups can have the name.
  imm(A,-1)
  mov D,R
  ld(C,R,48)
  jz(C,30f)
  mov D,C
  ld(C,D,24)
  jnz(C,31f)
30:
  ld(C,D,16)
  minus(C,1)
  invoke(Lrx_capture_bit)
  ld(C,P,RX_CLOSED)
  mask(C,A)
  jnz(C,7f)
31:
  ld(C,P,RX_REFS)
  bits(A,C)
  st(A,P,RX_REFS)
  jump 7f
4:
  ld(A,R,16)
  invoke(Lrx_measure)
  ld(C,R,48)
  minus(C,1)
  ld(D,R,8)
  cmp D,REGEXP_FIXED_CAPTURE
  eq 40f
  cmp D,REGEXP_GROUP
  ne 41f
  mov D,C
  mask(D,1)
  jnz(D,41f)
  low32 C
  shrq(C,1)
40:
  cmp C,RX_CAPTURE_BITS
  hs 41f
  keep(A,B)
  invoke(Lrx_capture_bit)
  ld(C,P,RX_CLOSED)
  bits(C,A)
  st(C,P,RX_CLOSED)
  take(A,B)
41:
  ld(D,R,8)
  cmp D,REGEXP_FIXED_CAPTURE
  eq 5f
  cmp D,REGEXP_GROUP
  ne 7f
  ld(C,R,40)
  shlq(B,1)
  bits(C,B)
  cmp A,0
  gev 42f
  bits(C,4)
42:
  st(C,R,40)
  ld(E,R,24)
  cmp E,0
  eq 7f
  cmp B,0
  ne 4f
  st(B,SP,8)
4:
  cmp E,1
  ne 7f
  ld(E,R,32)
  cmp E,1
  ne 7f
  ld(E,R,48)
  mask(E,1)
  cmp E,0
  ne 7f
  cmp A,0
  negv 7f
  mov E,A
  jump 2b
5:
  plus(A,1)
  shlq(A,8)
  st(A,R,40)
  cmp B,0
  ne 7f
  st(B,SP,8)
  jump 7f
6:
  // Visit the arms from the last one. Reverse the links meanwhile.
  imm(T,0)
61:
  ld(C,R,48)
  st(T,R,48)
  mov T,R
  mov R,C
  jz(R,62f)
  ld(C,R,8)
  cmp C,REGEXP_OR
  ne 62f
  ld(A,P,RX_SIZE)
  plus(A,384)
  st(A,P,RX_SIZE)
  jump 61b
62:
  keep(T,R)
  mov A,R
  invoke(Lrx_measure)
  st(A,SP,16)
  st(B,SP,24)
63:
  ld(R,SP,0)
  ld(A,R,16)
  invoke(Lrx_measure)
  ld(C,SP,24)
  bits(C,B)
  st(C,SP,24)
  ld(C,SP,16)
  cmp A,C
  ne 64f
  cmp A,0
  negv 64f
  imm(B,1)
  st(B,R,40)
  jump 65f
64:
  imm(A,-1)
  st(A,SP,16)
65:
  ld(C,R,48)
  ld(B,SP,8)
  st(B,R,48)
  st(C,SP,0)
  st(R,SP,8)
  jnz(C,63b)
  plus(SP,16)
  jump 8f
7:
  imm(A,-1)
  st(A,SP,0)
8:
  ld(R,R,0)
  jump Lrx_measure_node
9:
  take(A,B)
  leave

// In: C = number of a capture, from zero. Out: A = its bit. Clobbers: C
Lrx_capture_bit:
  cmp C,RX_CAPTURE_BITS
  ls 1f
  imm(C,RX_CAPTURE_BITS)
1:
  imm(A,1)
2:
  jz(C,3f)
  shlq(A,1)
  minus(C,1)
  jump 2b
3:
  ret

// In: R = first node
// Clobbers: A-H, T. Preserves: P, K, S, R
Lrx_emit_list:
  entry
  check_stack
  // Reverse the links to walk the list backward and restore them on the way.
  imm(A,0)
1:
  cmp R,0
  eq 2f
  ld(B,R,0)
  st(A,R,0)
  mov A,R
  mov R,B
  jump 1b
2:
  mov R,A
  imm(A,0)
  keep(A,A)
3:
  cmp R,0
  eq 4f
  ld(A,SP,8)
  invoke(Lrx_emit_node)
  st(A,SP,8)
  ld(B,R,0)
  ld(C,SP,0)
  st(C,R,0)
  st(R,SP,0)
  mov R,B
  jump 3b
4:
  plus(SP,16)
  leave

// In: R = node, A = units in the literal at J that belong to its list
// Out: A = the same for the node before it
// Clobbers: B-H, T. Preserves: P, K, S, R
Lrx_emit_node:
  entry
  ld(D,R,8)
  cmp D,REGEXP_GROUP
  hs Lrx_emit_complex
  ld(C,R,32)
  cmp C,0
  eq Lrx_emitted
  cmp D,REGEXP_REF
  eq Lrx_emit_loop
  hi Lrx_emit_assertion
  ld(B,R,56)
  mask(B,REGEXP_REVERSE)
  cmp B,0
  ne Lrx_emit_loop
  cmp D,REGEXP_SET
  ne 1f
  ld(B,R,48)
  cmp B,0
  negv 1f
  ne Lrx_emit_loop
1:
  ld(B,P,RX_LEAST)
  ld(E,R,24)
  plus(B,E)
  st(B,P,RX_LEAST)
  mov B,R
  cmp C,1
  ne Lrx_emit_repeat
  ld(C,R,24)
  cmp C,1
  ne Lrx_emit_repeat
  keep(A,D)
  invoke(Lrx_put_ahead)
  invoke(Lrx_emit_class)
  ld(E,P,RX_CLASS)
  ld(F,P,RX_CLASS+8)
  st(E,P,RX_FIRST)
  st(F,P,RX_FIRST+8)
  take(G,D)
  cmp D,REGEXP_CHAR
  ne 5f
  ld(B,R,16)
  ld(C,R,56)
  mov D,C
  mask(C,REGEXP_U+REGEXP_V)
  mask(D,REGEXP_I)
  cmp C,0
  eq 1f
  cmp D,0
  ne 5f
  mov C,B
  shrq(C,11)
  cmp C,27
  eq 5f
  cmp C,31
  hi 5f
1:
  cmp D,0
  eq 2f
  cmp B,128
  hs 5f
  mov C,B
  bits(C,32)
  mov D,C
  minus(D,97)
  cmp D,25
  hi 2f
  rx_emit letter,C
  jump Lrx_emitted
2:
  // Join up to four literal units.
  minus(G,1)
  cmp G,3
  hs 4f
  ld(C,J,8)
  shlq(C,16)
  bits(C,B)
  addr(A,Lrx_units2)
  cmp G,1
  lo 3f
  addr(A,Lrx_units3)
  eq 3f
  addr(A,Lrx_units4)
3:
  st(A,J,0)
  st(C,J,8)
  mov A,G
  plus(A,2)
  leave
4:
  rx_emit unit,B
  imm(A,1)
  leave
5:
  ld(E,P,RX_CLASS)
  ld(F,P,RX_CLASS+8)
  rx_data E,F
  rx_emit class,R
Lrx_emitted:
  imm(A,0)
  leave

// Remember the character node B unless it repeats with the counts of the group R.
// Clobbers: A, C. Preserves: the rest
Lrx_put_ahead:
  imm(A,0)
  cmp B,R
  ne 1f
  mov A,B
1:
  ld(C,P,RX_AHEAD)
  st(A,P,RX_AHEAD)
  st(C,P,RX_AHEAD+8)
  ret

// In: C, D = character nodes that follow each other, or zero
// Out: C, D = nodes that certainly match the next unit and the one after it,
//   or zero
// Clobbers: A, E, F. Preserves: the rest
Lrx_certain:
  jz(C,8f)
  ld(E,C,24)
  jz(E,8f)
  ld(F,C,32)
  cmp E,1
  ne 1f
  cmp F,1
  ne 9f
  jz(D,9f)
  ld(E,D,24)
  jz(E,9f)
  jump 2f
1:
  mov D,C
2:
  // In Unicode mode the node can match two units, but not an ASCII character.
  ld(A,C,56)
  mask(A,REGEXP_U+REGEXP_V)
  jz(A,3f)
  ld(A,C,8)
  cmp A,REGEXP_CHAR
  ne 9f
  ld(A,C,16)
  cmp A,128
  hs 9f
3:
  ret
8:
  imm(C,0)
9:
  imm(D,0)
  ret

// Put the ASCII members of the character node B in RX_CLASS.
Lrx_emit_class:
  entry
  mov R,B
  mov C,P
  plus(C,RX_CLASS)
  imm(A,0)
  st(A,C,0)
  st(A,C,8)
  ld(B,R,56)
  invoke(Lregexp_bitmap_add)
  leave

// Repeat the character node B with the counts of R.
Lrx_emit_repeat:
  ld(A,P,RX_LOOP)
  cmp A,0
  eq 1f
  ld(C,R,32)
  cmp C,1
  ls 1f
  invoke(Lrx_nested)
1:
  keep(B,B)
  // Machine code looks at the next two units. Lrxj_ahead describes them.
  imm(A,0)
  imm(C,1)
  rx_data A,C
  ld(A,P,RX_AHEAD)
  ld(C,P,RX_AHEAD+8)
  rx_data A,C
  invoke(Lrx_put_ahead)
  invoke(Lrx_emit_class)
  ld(C,P,RX_FIRST)
  ld(D,P,RX_FIRST+8)
  ld(E,P,RX_CLASS)
  ld(F,P,RX_CLASS+8)
  rx_data C,D
  // Bit 0 steps over whole characters. Bit 1 means that nothing which
  // follows can start with a member, so a run never gives any back.
  ld(G,R,56)
  mask(G,REGEXP_U+REGEXP_V)
  cmp G,0
  eq 1f
  imm(G,1)
1:
  mov A,C
  mask(A,E)
  mov B,D
  mask(B,F)
  bits(A,B)
  cmp A,0
  ne 1f
  bits(G,2)
1:
  take(B,H)
  ld(H,R,40)
  mask(H,1)
  cmp H,0
  ne 2f
  rx_emit greedy_retry,G
  jump 3f
2:
  rx_emit lazy_retry,G
3:
  ld(G,R,24)
  ld(T,R,32)
  rx_data G,T
  rx_data E,F
  addr(A,Lrx_greedy)
  cmp H,0
  eq 3f
  addr(A,Lrx_lazy)
3:
  rx_data A,B
  cmp G,0
  ne 4f
  bits(E,C)
  bits(F,D)
4:
  st(E,P,RX_FIRST)
  st(F,P,RX_FIRST+8)
  jump Lrx_emitted

Lrx_nested:
  imm(A,1)
  shlq(A,31)
  st(A,P,RX_NESTED)
  ret

Lrx_emit_assertion:
  ld(C,R,56)
  mask(C,REGEXP_M)
  cmp C,0
  ne 2f
  cmp D,REGEXP_END
  hi 2f
  eq 1f
  rx_emit start,R
  jump Lrx_emitted
1:
  // No character is left at the end.
  imm(B,0)
  st(B,P,RX_FIRST)
  st(B,P,RX_FIRST+8)
  rx_emit end,R
  jump Lrx_emitted
2:
  rx_emit atom,R
  jump Lrx_emitted

Lrx_emit_complex:
  cmp D,REGEXP_OR
  eq Lrx_emit_or
  cmp D,REGEXP_FIXED_CAPTURE
  eq Lrx_emit_fixed
  cmp D,REGEXP_GROUP
  ne Lrx_emit_look
  ld(C,R,32)
  cmp C,0
  eq Lrx_emitted
  ld(B,R,48)
  mask(B,1)
  cmp B,0
  ne Lrx_emit_loop
  cmp C,1
  ne 1f
  ld(C,R,24)
  cmp C,1
  ne 1f
  ld(R,R,16)
  invoke(Lrx_emit_list)
  jump Lrx_emitted
1:
  // A group around one character repeats like the character.
  ld(B,R,16)
  cmp B,0
  eq Lrx_emit_loop
  ld(C,B,0)
  cmp C,0
  ne Lrx_emit_loop
  ld(C,B,8)
  cmp C,REGEXP_REF
  hs Lrx_emit_loop
  ld(C,B,56)
  mask(C,REGEXP_REVERSE)
  cmp C,0
  ne Lrx_emit_loop
  regexp_fixed_atom B,2f
  jump Lrx_emit_repeat
2:
  // A bitmap also marks the node, but only a string class is a loop here.
  ld(C,B,48)
  cmp C,0
  negv 3f
  jump Lrx_emit_loop
3:
  ld(C,B,24)
  cmp C,1
  ne Lrx_emit_loop
  ld(C,B,32)
  cmp C,1
  ne Lrx_emit_loop
  jump Lrx_emit_repeat

// Emit the arms from the last one. The links are reversed meanwhile.
Lrx_emit_or:
  ld(A,R,ALTERNATIVE_COUNT)
  jnz(A,Lrx_emit_switch)
  ld(A,P,RX_FIRST)
  ld(B,P,RX_FIRST+8)
  keep(A,B)
  ld(C,P,RX_DEFINITE)
  keep(J,C)
  ld(C,P,RX_LEAST)
  keep(C,C)
  rx_branch 1
  imm(T,0)
1:
  ld(C,R,48)
  st(T,R,48)
  mov T,R
  mov R,C
  jz(R,2f)
  ld(C,R,8)
  cmp C,REGEXP_OR
  eq 1b
2:
  // Keep the alternative to emit next and what its link was.
  keep(T,R)
  rx_ahead_none
  invoke(Lrx_emit_list)
  ld(A,P,RX_LEAST)
  st(A,SP,24)
3:
  rx_ahead_none
  // Restore what follows the alternative and keep the other arms.
  ld(R,SP,0)
  ld(C,P,RX_FIRST)
  ld(D,P,RX_FIRST+8)
  keep(C,D)
  keep(J,J)
  ld(A,SP,80)
  ld(B,SP,88)
  st(A,P,RX_FIRST)
  st(B,P,RX_FIRST+8)
  ld(A,SP,48)
  st(A,P,RX_LEAST)
  ld(B,SP,64)
  minus(B,J)
  ld(C,R,40)
  cmp C,0
  ne 4f
  cmp B,0
  eq 5f
  rx_emit skip,B
  jump 5f
4:
  // Arms of the same width end at the same place. One match is enough.
  rx_emit drop,B
5:
  ld(R,R,16)
  invoke(Lrx_emit_list)
  ld(A,P,RX_LEAST)
  ld(B,SP,56)
  cmp A,B
  hs 51f
  st(A,SP,56)
51:
  take(B,A)
  take(C,D)
  ld(E,P,RX_FIRST)
  ld(F,P,RX_FIRST+8)
  mov G,E
  mov H,F
  bits(G,C)
  bits(H,D)
  st(G,P,RX_FIRST)
  st(H,P,RX_FIRST+8)
  ld(R,SP,0)
  ld(G,R,40)
  jz(G,6f)
  // The next unit excludes one of them if they start differently. Then there
  // is no choice to drop.
  mov G,E
  mov H,F
  mask(G,C)
  mask(H,D)
  bits(G,H)
  jnz(G,8f)
  addr(A,Lrx_skip)
  st(A,B,-16)
  jump 6f
8:
  rx_data E,F
  minus(B,J)
  rx_emit arm,B
  jump 7f
6:
  invoke(Lrx_emit_choice)
7:
  ld(C,R,48)
  ld(B,SP,8)
  st(B,R,48)
  st(C,SP,0)
  st(R,SP,8)
  rx_ahead_none
  jnz(C,3b)
  plus(SP,16)
  rx_branch -1
  take(B,A)
  st(A,P,RX_LEAST)
  take(B,A)
  st(A,P,RX_DEFINITE)
  plus(SP,16)
  jump Lrx_emitted

// Emit the arms like Lrx_emit_or. The first unit selects one, so there is no
// choice. The first node of each arm keeps the address of the arm meanwhile.
#define SWITCH_ARM 0     // alternative to emit next
#define SWITCH_LINK 8    // what its link was
#define SWITCH_HEAD 16
#define SWITCH_COUNT 24  // number of pairs of a unit and an address
#define SWITCH_FIRST 32
#define SWITCH_END 48
#define SWITCH_DEFINITE 56
#define SWITCH_NEXT 64   // what can follow the arms
#define SWITCH_LEAST 80  // RX_LEAST behind the arms
#define SWITCH_SHORT 88  // the least of all arms
#define SWITCH_LOCALS 96
Lrx_emit_switch:
  minus(SP,SWITCH_LOCALS)
  st(R,SP,SWITCH_HEAD)
  st(J,SP,SWITCH_END)
  ld(A,P,RX_FIRST)
  ld(B,P,RX_FIRST+8)
  st(A,SP,SWITCH_NEXT)
  st(B,SP,SWITCH_NEXT+8)
  ld(A,P,RX_DEFINITE)
  st(A,SP,SWITCH_DEFINITE)
  ld(A,P,RX_LEAST)
  st(A,SP,SWITCH_LEAST)
  imm(A,-1)
  st(A,SP,SWITCH_SHORT)
  imm(A,0)
  st(A,SP,SWITCH_COUNT)
  st(A,SP,SWITCH_FIRST)
  st(A,SP,SWITCH_FIRST+8)
  rx_branch 1
  rx_ahead_none
  imm(T,0)
1:
  ld(C,R,ALTERNATIVE_NEXT)
  st(T,R,ALTERNATIVE_NEXT)
  mov T,R
  mov R,C
  ld(C,R,8)
  cmp C,REGEXP_OR
  eq 1b
  st(T,SP,SWITCH_ARM)
  st(R,SP,SWITCH_LINK)
2:
  ld(A,SP,SWITCH_NEXT)
  ld(B,SP,SWITCH_NEXT+8)
  st(A,P,RX_FIRST)
  st(B,P,RX_FIRST+8)
  ld(A,SP,SWITCH_LEAST)
  st(A,P,RX_LEAST)
  ld(B,SP,SWITCH_END)
  minus(B,J)
  cmp B,0
  eq 3f
  rx_emit skip,B
3:
  invoke(Lrx_emit_list)
  rx_ahead_none
  st(J,R,48)
  ld(A,P,RX_LEAST)
  ld(B,SP,SWITCH_SHORT)
  cmp A,B
  hs 31f
  st(A,SP,SWITCH_SHORT)
31:
  ld(A,P,RX_FIRST)
  ld(B,P,RX_FIRST+8)
  ld(C,SP,SWITCH_FIRST)
  ld(D,SP,SWITCH_FIRST+8)
  bits(A,C)
  bits(B,D)
  st(A,SP,SWITCH_FIRST)
  st(B,SP,SWITCH_FIRST+8)
  ld(R,SP,SWITCH_ARM)
  jz(R,4f)
  ld(C,R,ALTERNATIVE_NEXT)
  ld(B,SP,SWITCH_LINK)
  st(B,R,ALTERNATIVE_NEXT)
  st(C,SP,SWITCH_ARM)
  st(R,SP,SWITCH_LINK)
  ld(R,R,ALTERNATIVE_ARM)
  jump 2b
4:
  ld(R,SP,SWITCH_HEAD)
5:
  mov B,R
  ld(A,R,8)
  cmp A,REGEXP_OR
  ne 6f
  ld(B,R,ALTERNATIVE_ARM)
6:
  invoke(Lrx_emit_units)
  ld(B,SP,SWITCH_COUNT)
  plus(B,A)
  st(B,SP,SWITCH_COUNT)
  ld(A,R,8)
  cmp A,REGEXP_OR
  ld(R,R,ALTERNATIVE_NEXT)
  eq 5b
  invoke(Lrx_sort_units)
  rx_emit switch,B
  ld(A,SP,SWITCH_FIRST)
  ld(B,SP,SWITCH_FIRST+8)
  st(A,P,RX_FIRST)
  st(B,P,RX_FIRST+8)
  ld(A,SP,SWITCH_DEFINITE)
  st(A,P,RX_DEFINITE)
  ld(A,SP,SWITCH_SHORT)
  st(A,P,RX_LEAST)
  rx_branch -1
  plus(SP,SWITCH_LOCALS)
  jump Lrx_emitted

// Emit pairs of a unit that the character node B matches and the address of
// its arm. Out: A = number of pairs
// Clobbers: B-H, T. Preserves: P, K, S, R
Lrx_emit_units:
  entry
  minus(SP,REGEXP_FORMS*8)
  mov R,B
  ld(A,R,16)
  ld(B,R,56)
  mov C,SP
  invoke(Lregexp_case_forms)
  ld(B,R,48)
  imm(C,0)
  st(C,R,48)
  mov C,SP
  mov D,A
1:
  ld(E,C,0)
  rx_data E,B
  plus(C,8)
  minus(D,1)
  jnz(D,1b)
  plus(SP,REGEXP_FORMS*8)
  leave

// Sort B pairs at J by falling units and make their addresses relative to J.
// They are in this order already unless a character has several forms.
// Clobbers: A, C-H. Preserves: B, T, P, K, J, S, R
Lrx_sort_units:
  mov C,J
  mov H,B
  shlq(H,4)
  plus(H,J)
1:
  cmp C,H
  hs 4f
  ld(D,C,0)
  ld(E,C,8)
  minus(E,J)
  mov F,C
2:
  cmp F,J
  eq 3f
  ld(G,F,-16)
  cmp G,D
  hs 3f
  ld(A,F,-8)
  st(G,F,0)
  st(A,F,8)
  minus(F,16)
  jump 2b
3:
  st(D,F,0)
  st(E,F,8)
  plus(C,16)
  jump 1b
4:
  ret

// Continue below J on a character in E and F or at B on one in C and D.
Lrx_emit_choice:
  mov G,E
  mask(G,F)
  mask(G,C)
  mask(G,D)
  cmp G,-1
  eq 1f
  rx_data C,D
  rx_data E,F
  minus(B,J)
  rx_emit choice,B
  ret
1:
  minus(B,J)
  rx_emit fork,B
  ret

// Captures inside an assertion lose their choices with it, so going
// back clears them. They are always unset before it starts.
Lrx_emit_look:
  ld(C,R,24)
  cmp C,0
  eq Lrx_emitted
  ld(A,P,RX_FIRST)
  ld(B,P,RX_FIRST+8)
  keep(A,B)
  ld(A,P,RX_LOOP)
  ld(B,P,RX_DEFINITE)
  keep(A,B)
  rx_slots C,16
  keep(J,C)
  mov G,D
  ld(B,R,48)
  mov E,B
  shrq(E,32)
  low32 B
  shrq(B,1)
  shlq(B,4)
  plus(B,96)
  imm(F,0)
  cmp E,0
  eq 1f
  rx_data E,F
  rx_emit clear,B
  jump 2f
1:
  cmp G,REGEXP_NEGATIVE
  eq 1f
  cmp G,REGEXP_NOTBEHIND
  ne 3f
1:
  rx_emit fail,F
2:
  cmp G,REGEXP_NEGATIVE
  eq 4f
  cmp G,REGEXP_NOTBEHIND
  eq 4f
  rx_emit push_clear,F
3:
  rx_emit look_end,C
  jump 5f
4:
  rx_emit look_fail,C
5:
  // The assertion can look back, and nothing follows it.
  ld(A,P,RX_AHEAD)
  ld(B,P,RX_AHEAD+8)
  keep(A,B)
  rx_ahead_none
  ld(B,P,RX_LEAST)
  keep(B,B)
  imm(A,0)
  st(A,P,RX_LEAST)
  st(A,P,RX_LOOP)
  rx_first_any
  rx_branch 1
  keep(G,R)
  ld(R,R,16)
  invoke(Lrx_emit_list)
  rx_branch -1
  take(G,R)
  take(A,B)
  st(A,P,RX_LEAST)
  take(A,B)
  st(A,P,RX_AHEAD)
  st(B,P,RX_AHEAD+8)
  take(B,C)
  cmp G,REGEXP_NEGATIVE
  eq 6f
  cmp G,REGEXP_NOTBEHIND
  ne 7f
6:
  minus(B,J)
  rx_emit fork,B
7:
  rx_emit look,C
  // The next units are often faster to test than the assertion.
  ld(C,P,RX_AHEAD)
  ld(D,P,RX_AHEAD+8)
  invoke(Lrx_certain)
  keep(C,C)
  mov R,D
  jz(R,8f)
  invoke(Lrx_emit_peek)
  rx_emit peek_next,R
8:
  take(R,A)
  jz(R,8f)
  invoke(Lrx_emit_peek)
  rx_emit peek,R
8:
  take(A,B)
  st(A,P,RX_LOOP)
  st(B,P,RX_DEFINITE)
  take(A,B)
  st(A,P,RX_FIRST)
  st(B,P,RX_FIRST+8)
  jump Lrx_emitted

// Emit the ASCII members of the node R. Clobbers: A-H, T
Lrx_emit_peek:
  mov B,R
  entry
  invoke(Lrx_emit_class)
  ld(E,P,RX_CLASS)
  ld(F,P,RX_CLASS+8)
  rx_data E,F
  leave

// The body leaves no choice, so its start needs no undo entry.
Lrx_emit_fixed:
  ld(A,P,RX_DEFINITE)
  plus(A,1)
  st(A,P,RX_DEFINITE)
  // The number of the capture starts at one here.
  ld(C,R,48)
  minus(C,1)
  invoke(Lrx_capture_bit)
  ld(G,P,RX_REFS)
  mask(G,A)
  ld(B,R,48)
  shlq(B,4)
  plus(B,80)
  addr(D,Lrx_capture_undo)
  ld(C,R,56)
  mask(C,REGEXP_REVERSE)
  ld(E,R,40)
  shrq(E,8)
  cmp C,0
  ne 1f
  ld(F,P,RX_BRANCH)
  bits(F,G)
  cmp F,0
  eq 2f
  cmp E,0
  eq 1f
  minus(E,1)
  shlq(E,1)
  rx_data D,E
  rx_emit close_fixed,B
  ld(R,R,16)
  invoke(Lrx_emit_list)
  jump Lrx_emitted
1:
  rx_slots E,8
  keep(E,E)
  invoke(Lrx_emit_close)
  ld(R,R,16)
  invoke(Lrx_emit_list)
  take(B,C)
  rx_emit open,B
  jump Lrx_emitted
2:
  // Every match sets this capture once and nothing reads it earlier. Write
  // its ends directly, without undo entries.
  keep(B,B)
  plus(B,8)
  rx_emit open,B
  ld(R,R,16)
  invoke(Lrx_emit_list)
  take(B,C)
  rx_emit open,B
  jump Lrx_emitted

// Close the capture at offset B. E is the slot of its start, C the direction.
Lrx_emit_close:
  addr(D,Lrx_capture_undo)
  rx_data D,E
  cmp C,0
  ne 1f
  rx_emit close,B
  ret
1:
  rx_emit close_reverse,B
  ret

// Emit a group, reference, string class or reverse character with choices.
//   [zero] [choice] [reset] [mark] body [close] [empty] [room] [loop]
Lrx_emit_loop:
  minus(SP,RX_LOOP_LOCALS)
  st(J,SP,RX_LOOP_NEXT)
  ld(A,P,RX_FIRST)
  ld(B,P,RX_FIRST+8)
  st(A,SP,RX_LOOP_FIRST)
  st(B,SP,RX_LOOP_FIRST+8)
  ld(A,P,RX_LOOP)
  ld(B,P,RX_DEFINITE)
  st(A,SP,RX_LOOP_OUTER)
  st(B,SP,RX_LOOP_DEFINITE)
  ld(A,P,RX_LEAST)
  st(A,SP,RX_LOOP_LEAST)
  ld(A,P,RX_READS)
  st(A,SP,RX_LOOP_READS)
  imm(A,0)
  st(A,P,RX_DEFINITE)
  ld(E,R,24)
  ld(F,R,32)
  imm(G,0)
  // H is set if the body can match without input.
  ld(H,R,40)
  mask(H,2)
  cmp D,REGEXP_GROUP
  ne 1f
  ld(A,R,48)
  mask(A,1)
  cmp A,0
  eq 2f
  bits(G,KIND_CAPTURE)
  jump 2f
1:
  imm(H,1)
  cmp D,REGEXP_REF
  eq 2f
  cmp D,REGEXP_SET
  ne 1f
  ld(A,R,48)
  cmp A,0
  negv 1f
  ne 2f
1:
  imm(H,0)
2:
  cmp F,1
  ls 4f
  bits(G,KIND_REPEAT)
  imm(A,0x7fffffff)
  cmp F,A
  ne 3f
  cmp E,1
  hi 3f
  lo 4f
  cmp H,0
  eq 4f
3:
  bits(G,KIND_COUNT)
4:
  // Only an iteration past the minimum has to consume input.
  cmp H,0
  eq 6f
  cmp E,F
  eq 6f
  bits(G,KIND_EMPTY)
6:
  st(G,SP,RX_LOOP_KIND)
  mov A,G
  mask(A,KIND_EMPTY+KIND_CAPTURE)
  cmp A,0
  eq 1f
  rx_slots B,8
  // A capture that nothing reads before its end starts in place.
  mov A,G
  mask(A,KIND_CAPTURE)
  jz(A,2f)
  ld(C,R,48)
  low32 C
  shrq(C,1)
  invoke(Lrx_capture_bit)
  ld(C,P,RX_REFS)
  mask(C,A)
  jnz(C,2f)
  ld(C,R,56)
  mask(C,REGEXP_REVERSE)
  jnz(C,2f)
  ld(B,R,48)
  low32 B
  shrq(B,1)
  shlq(B,4)
  plus(B,96)
2:
  st(B,SP,RX_LOOP_START)
1:
  mov A,G
  mask(A,KIND_COUNT)
  cmp A,0
  eq 1f
  rx_slots B,8
  st(B,SP,RX_LOOP_COUNT)
1:
  mov A,G
  mask(A,KIND_REPEAT)
  cmp A,0
  eq 1f
  ld(A,P,RX_LOOP)
  cmp A,0
  eq 2f
  invoke(Lrx_nested)
2:
  minus(J,48)
  st(J,SP,RX_LOOP_END)
  rx_ahead_none
  imm(A,1)
  st(A,P,RX_LOOP)
  rx_first_any
  // Each iteration of a loop with many ways to repeat checks the length of
  // what has to follow.
  ld(B,P,RX_LEAST)
  jz(B,1f)
  mov A,G
  mask(A,KIND_COUNT+KIND_EMPTY)
  ld(C,SP,RX_LOOP_OUTER)
  bits(A,C)
  ld(C,R,40)
  mask(C,4)
  bits(A,C)
  jz(A,1f)
  shlq(B,1)
  cmp B,RX_ROOM
  ls 3f
  imm(B,RX_ROOM)
3:
  rx_emit room,B
1:
  // An iteration that matched nothing fails once the minimum is reached.
  mov A,G
  mask(A,KIND_EMPTY)
  cmp A,0
  eq 2f
  ld(B,SP,RX_LOOP_START)
  mov A,G
  mask(A,KIND_COUNT)
  cmp A,0
  eq 1f
  cmp E,0
  eq 1f
  ld(C,SP,RX_LOOP_COUNT)
  rx_data C,E
  rx_emit empty_counted,B
  jump 2f
1:
  rx_emit empty,B
2:
  ld(D,R,8)
  cmp D,REGEXP_GROUP
  ne 2f
  mask(G,KIND_CAPTURE)
  cmp G,0
  eq 1f
  ld(A,P,RX_DEFINITE)
  plus(A,1)
  st(A,P,RX_DEFINITE)
  ld(B,R,48)
  low32 B
  shrq(B,1)
  shlq(B,4)
  plus(B,96)
  ld(E,SP,RX_LOOP_START)
  ld(C,R,56)
  mask(C,REGEXP_REVERSE)
  cmp E,B
  ne 5f
  plus(B,8)
  rx_emit open,B
  jump 1f
5:
  invoke(Lrx_emit_close)
1:
  // Only a plain group is certain to run exactly once.
  ld(A,SP,RX_LOOP_KIND)
  mask(A,KIND_REPEAT)
  ld(B,R,24)
  xorq(B,1)
  bits(A,B)
  keep(R,A)
  cmp A,0
  eq 1f
  rx_branch 1
1:
  ld(R,R,16)
  invoke(Lrx_emit_list)
  take(R,B)
  cmp B,0
  eq 4f
  rx_branch -1
  jump 4f
2:
  cmp D,REGEXP_SET
  ne 3f
  ld(A,R,48)
  cmp A,0
  negv 3f
  eq 3f
  rx_emit strings_retry,R
  rx_emit strings,R
  ld(A,R,56)
  mask(A,REGEXP_REVERSE)
  jnz(A,5f)
  imm(A,0)
  st(A,P,RX_FIRST)
  st(A,P,RX_FIRST+8)
  mov C,P
  plus(C,RX_FIRST)
  invoke(Lregexp_start_units)
  mov B,A
  ld(E,P,RX_FIRST)
  ld(F,P,RX_FIRST+8)
  rx_data E,F
  rx_emit guard,B
  jump 4f
3:
  cmp D,REGEXP_REF
  ne 3f
  ld(A,P,RX_READS)
  plus(A,1)
  st(A,P,RX_READS)
3:
  rx_emit atom,R
5:
  rx_first_any
4:
  ld(D,R,8)
  cmp D,REGEXP_GROUP
  ne 7f
  ld(A,R,24)
  jnz(A,8f)
7:
  rx_ahead_none
8:
  ld(G,SP,RX_LOOP_KIND)
  mov A,G
  mask(A,KIND_EMPTY+KIND_CAPTURE)
  cmp A,0
  eq 2f
  ld(B,SP,RX_LOOP_START)
  mask(A,KIND_CAPTURE)
  jz(A,5f)
  ld(C,R,48)
  low32 C
  shrq(C,1)
  shlq(C,4)
  plus(C,96)
  cmp B,C
  ne 5f
  // See Lrx_emit_fixed. One undo entry has both ends, so the end needs none.
  ld(C,P,RX_BRANCH)
  xorq(A,G)
  bits(C,A)
  ld(A,R,24)
  xorq(A,1)
  bits(C,A)
  jz(C,1f)
  // Without choices in the body, the entries of iterations can meet.
  ld(D,R,40)
  mask(D,4)
  rx_emit capture_undo,D
  rx_emit begin,B
  jump 2f
5:
  ld(A,P,RX_LOOP)
  cmp A,0
  eq 1f
  rx_emit undo,B
  rx_emit mark,B
  jump 2f
1:
  rx_emit open,B
2:
  // Each repetition clears its captures. Skip this if all of them are
  // set again before anything can read them.
  mov A,G
  mask(A,KIND_REPEAT)
  cmp A,0
  eq 6f
  ld(D,R,8)
  cmp D,REGEXP_GROUP
  ne 2f
  ld(B,R,48)
  mov C,B
  shrq(C,32)
  cmp C,0
  eq 2f
  ld(A,P,RX_READS)
  ld(D,SP,RX_LOOP_READS)
  cmp A,D
  ne 1f
  ld(A,P,RX_DEFINITE)
  cmp A,C
  eq 2f
1:
  low32 B
  shrq(B,1)
  shlq(B,4)
  plus(B,96)
  imm(D,0)
  rx_emit capture_undo,D
  rx_data C,D
  rx_emit reset,B
2:
  // Now the end of the loop can test how the body starts.
  mov B,J
  ld(J,SP,RX_LOOP_END)
  keep(B,B)
  mov C,B
  minus(C,J)
  minus(C,16)
  ld(H,R,40)
  mask(H,1)
  mov A,G
  mask(A,KIND_COUNT)
  cmp A,0
  eq 3f
  ld(D,SP,RX_LOOP_COUNT+16)
  ld(E,R,24)
  ld(F,R,32)
  shlq(F,32)
  bits(E,F)
  addr(A,Lrx_undo)
  st(D,J,16)
  st(E,J,24)
  st(A,J,32)
  st(D,J,40)
  addr(A,Lrx_count)
  cmp H,0
  eq 5f
  addr(A,Lrx_count_lazy)
  jump 5f
3:
  ld(E,P,RX_FIRST)
  ld(F,P,RX_FIRST+8)
  ld(D,SP,RX_LOOP_FIRST+16)
  ld(B,SP,RX_LOOP_FIRST+24)
  addr(A,Lrx_choice)
  cmp H,0
  eq 4f
  st(D,J,16)
  st(B,J,24)
  st(E,J,32)
  st(F,J,40)
  jump 5f
4:
  st(E,J,16)
  st(F,J,24)
  st(D,J,32)
  st(B,J,40)
  addr(A,Lrx_loop)
  mask(E,F)
  mask(E,D)
  mask(E,B)
  cmp E,-1
  ne 5f
  addr(A,Lrx_fork_back)
5:
  st(A,J,0)
  st(C,J,8)
  take(J,B)
6:
  // Try the body or what follows, depending on the preference.
  ld(E,R,24)
  cmp E,0
  ne 3f
  ld(E,P,RX_FIRST)
  ld(F,P,RX_FIRST+8)
  ld(C,SP,RX_LOOP_FIRST)
  ld(D,SP,RX_LOOP_FIRST+8)
  ld(B,SP,RX_LOOP_NEXT)
  mov G,E
  mov H,F
  bits(G,C)
  bits(H,D)
  st(G,P,RX_FIRST)
  st(H,P,RX_FIRST+8)
  ld(H,R,40)
  mask(H,1)
  cmp H,0
  ne 1f
  invoke(Lrx_emit_choice)
  jump 2f
1:
  rx_data E,F
  rx_data C,D
  minus(B,J)
  rx_emit loop,B
2:
  imm(A,0)
  st(A,P,RX_DEFINITE)
3:
  // The body counts as often as it has to match.
  ld(C,SP,RX_LOOP_LEAST)
  ld(A,P,RX_LEAST)
  minus(A,C)
  imm(B,RX_LONG)
  cmp A,B
  ls 31f
  mov A,B
31:
  ld(D,R,24)
  product A,D
  cmp A,B
  ls 32f
  mov A,B
32:
  plus(A,C)
  st(A,P,RX_LEAST)
  ld(A,SP,RX_LOOP_OUTER)
  st(A,P,RX_LOOP)
  ld(G,SP,RX_LOOP_KIND)
  mask(G,KIND_COUNT)
  cmp G,0
  eq 2f
  ld(B,SP,RX_LOOP_COUNT)
  cmp A,0
  eq 1f
  rx_emit undo,B
  rx_emit zero_mark,B
  jump 2f
1:
  rx_emit zero,B
2:
  ld(A,P,RX_DEFINITE)
  ld(B,SP,RX_LOOP_DEFINITE)
  plus(A,B)
  st(A,P,RX_DEFINITE)
  plus(SP,RX_LOOP_LOCALS)
  jump Lrx_emitted

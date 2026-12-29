// ARM64 output of the regexp compiler. x26 holds the stack limit and x28 the
// tables while machine code runs.
// In: A = end of the branch or adr, B = target. Clobbers: A, C, D
Lrxo_patch:
  sub A,A,4
  sub C,B,A
  asr C,C,2
  ldr w3,[A]
  lsr w9,w3,26
  cmp w9,5
  eq 1f
  bfi w3,w2,5,19
  str w3,[A]
  ret
1:
  bfi w3,w2,0,26
  str w3,[A]
  ret
// In: C = condition. Clobbers: A
Lrxo_branch:
  mov w0,0x14000000
  tbnz C,4,1f
  mov w0,0x54000000
  orr w0,w0,w2
1:
  str w0,[J],4
  ret
Lrxo_address:
  instruction adr x8,.
  str w0,[J],4
  ret

// In: A = register, B = value. Clobbers: C, D, E
Lrxo_imm:
  mov w3,0xd2800000
  orr w3,w3,w0
  mov E,0
1:
  ands C,B,65535
  ne 2f
  orr D,B,E
  cbnz D,3f
  mov w3,0xd2800000
  orr w3,w3,w0
2:
  mov w3,0xd2800000
  cbz E,2f
  tbz E,8,2f
  mov w3,0xf2800000
2:
  orr w3,w3,w0
  orr w3,w3,w2,lsl 5
  and x9,E,3
  orr w3,w3,w9,lsl 21
  str w3,[J],4
  orr E,E,256
3:
  add E,E,1
  lsr B,B,16
  cbnz B,1b
  tbz E,8,1b
  ret

// In: A = register, B = frame offset
Lrxo_store:
  // str x0,[K]
  mov w9,0x0280
  movk w9,0xf900,lsl 16
  b 1f
Lrxo_load_slot:
  mov w9,0x0280
  movk w9,0xf940,lsl 16
1:
  orr w9,w9,w0
  orr w9,w9,w1,lsl 7
  str w9,[J],4
  ret
// In: A, B = registers, C = frame offset of the first one
Lrxo_store_pair:
  mov w9,0x0280
  movk w9,0xa900,lsl 16
  b 1f
Lrxo_load_pair:
  mov w9,0x0280
  movk w9,0xa940,lsl 16
1:
  cmp C,504
  hi 1f
  orr w9,w9,w0
  orr w9,w9,w1,lsl 10
  orr w9,w9,w2,lsl 12
  str w9,[J],4
  ret
1:
  mov x11,x30
  tst w9,0x400000
  mov w10,w1
  mov B,C
  ne 1f
  bl Lrxo_store
  mov w0,w10
  add B,C,8
  mov x30,x11
  b Lrxo_store
1:
  bl Lrxo_load_slot
  mov w0,w10
  add B,C,8
  mov x30,x11
  b Lrxo_load_slot
Lrxo_zero:
  mov A,31
  b Lrxo_store
Lrxo_restore:
  output stp E,F,[P]
  ret
// In: A, B = registers
Lrxo_cmp:
  mov w9,0xeb000000
  orr w9,w9,31
  orr w9,w9,w0,lsl 5
  orr w9,w9,w1,lsl 16
  str w9,[J],4
  ret
// Compare the end of a copy of the text from C to D with that of the input.
Lrxo_behind:
  output sub x8,D,C
  output add x8,x8,P
  output cmp x8,R
  ret
// Compare the text from C to D with the input, which has room for it. The last
// comparison is equal if all units are.
Lrxo_copy:
  output cmp C,D
  output hs .+20
  output ldrh wa,[C],2
  output ldrh wb,[P],2
  output cmp wa,wb
  output eq .-20
  ret
Lrxo_push:
  // stp x0,x0,[sp,-16]!
  mov w9,0x03e0
  movk w9,0xa9bf,lsl 16
  b 1f
Lrxo_pop:
  // ldp x0,x0,[sp],16
  mov w9,0x03e0
  movk w9,0xa8c1,lsl 16
1:
  orr w9,w9,w0
  cmp A,B
  ne 2f
  // The second word of a single value is not used.
  mov B,31
2:
  orr w9,w9,w1,lsl 10
  str w9,[J],4
  ret
// In: A = register, B = number
Lrxo_compare:
  cmp B,4095
  hi 1f
  mov w9,0xf1000000
  orr w9,w9,31
  orr w9,w9,w0,lsl 5
  orr w9,w9,w1,lsl 10
  str w9,[J],4
  ret
1:
  keep(A,x30)
  mov A,17
  bl Lrxo_imm
  take(A,x30)
  mov B,17
  b Lrxo_cmp
// In: A = destination, B = source, C = signed number
Lrxo_add:
  mov w9,0x91000000
  tbz C,63,1f
  mov w9,0xd1000000
  neg C,C
1:
  orr w9,w9,w0
  orr w9,w9,w1,lsl 5
  cmp C,4095
  hi 1f
  orr w9,w9,w2,lsl 10
  str w9,[J],4
  ret
1:
  // Use the form with register x17.
  mov w10,0x1a110000
  eor w9,w9,w10
  keep(x9,x30)
  mov A,17
  mov B,C
  bl Lrxo_imm
  take(x9,x30)
  str w9,[J],4
  ret

// In: C = signed offset of the unit
Lrxo_load:
  instruction ldurh wa,[P]
  bfi w0,w2,12,9
  str w0,[J],4
  ret
// Ignore the case of the letter in register A.
Lrxo_lower:
  output orr wa,wa,32
  ret
// Load the address of table B, which can be behind the reach of an add from x28.
// Clobbers: A-D, x9
Lrxo_table:
  output adr x1,.
  mov A,J
  ldr D,[R,RXJ_BASE]
  add B,D,B,lsl 7
  b Lrxo_patch

// Test register A for the described set. Out: C = condition of a member
Lrxo_test:
  ldr A,[R,RXJ_SHAPE]
  mov C,RXC_ALWAYS
  cmp A,SHAPE_ANY
  eq 9f
  mov C,RXC_NEVER
  hi 9f
  ldp D,E,[R,RXJ_LOW]
  tbnz E,63,3f
  cbnz E,1f
  instruction cmp wa,0
  orr w0,w0,w3,lsl 10
  str w0,[J],4
  mov C,RXC_EQ
  ret
1:
  instruction cmp wa,0
  cbz D,2f
  instruction sub wb,wa,0
  orr w0,w0,w3,lsl 10
  str w0,[J],4
  instruction cmp wb,0
2:
  orr w0,w0,w4,lsl 10
  str w0,[J],4
  mov C,RXC_LS
  ret
3:
  lsr B,D,3
  cbz B,4f
  mov x10,x30
  bl Lrxo_table
  mov x30,x10
  output ldrb wb,[B,A]
  b 5f
4:
  output ldrb wb,[x28,A]
5:
// Test one bit of the table entry in register B.
Lrxo_test_bit:
  ldr D,[R,RXJ_LOW]
  and D,D,7
  neg w3,w3
  and w3,w3,31
  instruction tst wb,1
  bfi w0,w3,16,6
  str w0,[J],4
  mov C,RXC_NE
9:
  ret

// Test the block of register A. In: B = bitmap of blocks. Out: C = condition of
// a member
Lrxo_block:
  mov C,RXC_NEVER
  cbz B,9f
  mov C,RXC_ALWAYS
  cmn B,1
  eq 9f
  entry
  mov A,RR_B
  bl Lrxo_imm
  output lsr x2,x0,START_BLOCK
  output lsr x1,x1,x2
  output tst x1,1
  mov C,RXC_NE
  leave
9:
  ret

// Compare up to four units. E = units, D = their bits, H = bits that every
// unit gets first. The unit of state 1 is already in register A.
Lrxo_literal:
  entry
  cmp D,16
  ne 2f
  keep(E,H)
  ldr A,[R,RXJ_LOADED]
  cbnz A,1f
  rxj_check_end
  rxj_fail RXC_HS
  output ldrh wa,[P]
1:
  take(B,H)
  cbz H,1f
  bl Lrxo_lower
1:
  mov A,RR_A
  bl Lrxo_compare
  rxj_fail RXC_NE
  rxj_move 2
  leave
2:
  keep(E,H)
  keep(D,D)
  mov A,RR_T
  mov B,RR_P
  lsr C,D,3
  bl Lrxo_add
  rxj_out cmp,RR_T,RR_R
  rxj_fail RXC_HI
  take(D,B)
  cmp D,48
  hi 1f
  output ldr wa,[P]
  lo 2f
  output ldrh wc,[P,4]
  output orr A,A,C,lsl 32
  b 2f
1:
  output ldr A,[P]
2:
  ldr B,[sp,8]
  cbz B,3f
  mov A,RR_B
  bl Lrxo_imm
  output orr A,A,B
3:
  take(B,A)
  mov A,RR_B
  bl Lrxo_imm
  rxj_out cmp,RR_A,RR_B
  rxj_fail RXC_NE
  output mov P,x8
  leave

// Call the helper A with B in register B. Compare its result with zero.
Lrxo_call:
  entry
  keep(A,A)
  mov A,RR_B
  bl Lrxo_imm
  take(B,A)
1:
  mov A,16
  bl Lrxo_imm
  output blr x16
  output cmp A,0
  leave
// The same with register B as it is.
Lrxo_invoke:
  entry
  mov B,A
  b 1b
// Load the address of data that follows. Patch it like a branch.
Lrxo_data:
  output adr x1,.
  ret

// Slot B keeps the stack pointer.
Lrxo_save_sp:
  output mov x9,sp
  mov A,9
  b Lrxo_store
// Restore it and drop C bytes.
Lrxo_load_sp:
  keep(C,x30)
  mov A,9
  bl Lrxo_load_slot
  take(C,x30)
  instruction add sp,x9,0
  orr w0,w0,w2,lsl 10
  str w0,[J],4
  ret
Lrxo_drop:
  instruction add sp,sp,0
  orr w0,w0,w2,lsl 10
  str w0,[J],4
  ret
// Compare the address from Lrxo_address with that of the newest entry.
Lrxo_top:
  output ldr x9,[sp]
  output cmp x8,x9
  ret
Lrxo_stack:
  output cmp sp,x26
  ret

// Start a run at the input. B is its maximum, which sets the limit G.
Lrxo_run:
  output mov D,P
Lrxo_limit:
  mov C,0x7fffffff
  cmp B,C
  ne 1f
  output mov G,R
  ret
1:
  entry
  lsl C,B,1
  mov A,RR_G
  mov B,RR_D
  bl Lrxo_add
  output cmp G,R
  output csel G,G,R,LO
  leave

// Set the limit G to a few units behind the input.
Lrxo_near:
  output add G,P,RXJ_SCALAR*2
  output cmp G,R
  output csel G,G,R,LO
  ret

// Compare the word bits of the units around the input. They differ at a
// boundary. The described set has the word characters.
Lrxo_bound:
  entry
  ldr A,[R,RXJ_LOW]
  lsr B,A,3
  bl Lrxo_table
  output mov x5,x1
  output ldr B,[K]
  output mov wc,0
  output cmp P,B
  rxj_ahead RXC_EQ
  output ldurh wd,[P,-2]
  output cmp wd,128
  rxj_rare RXC_HS,atom_slow
  output ldrb wc,[x5,D]
  rxj_here
  ldr A,[R,RXJ_LOADED]
  cbnz A,1f
  output mov wd,0
  rxj_check_end
  rxj_ahead RXC_HS
  output ldrh wa,[P]
  output cmp wa,128
  rxj_rare RXC_HS,atom_slow
  output ldrb wd,[x5,A]
  rxj_here
  b 2f
1:
  output ldrb wd,[x5,A]
2:
  output eor wb,wc,wd
  bl Lrxo_test_bit
  leave

// Go to one of the branches behind the table of 128 bytes that comes next.
Lrxo_switch:
  output adr x1,.+16
  output ldrb wc,[x1,A]
  output add x1,x1,x2,lsl 2
  output br x1
  ret

// Take the newest choice.
Lrxo_next:
  output ldp x8,P,[sp],16
  output br x8
  ret

// The shared exits and the entry of the code.
Lrxo_start:
  entry
  // Endless backtracking comes here again and again.
  str J,[R,RXJ_FAIL]
  output subs J,J,1
  output eq .+12
  bl Lrxo_next
  adr B,Lregexp_tired
  mov A,16
  bl Lrxo_imm
  output blr x16
  bl Lrxo_next
  str J,[R,RXJ_OVER]
  adr B,Lregexp_overflow
  mov A,16
  bl Lrxo_imm
  output br x16
  str J,[R,RXJ_ENTRY]
  output ldr R,[K,8]
  output mov x9,STACK_BUDGET
  output sub x26,BP,x9
  output adr x28,.
  mov A,J
  ldr B,[R,RXJ_BASE]
  bl Lrxo_patch
  leave
// Return C from Lregexp_execute.
Lrxo_return:
  keep(C,x30)
  mov A,21
  ldr B,[R,RXJ_SLOT]
  add B,B,MATCH_SAVED
  bl Lrxo_load_slot
  take(C,x30)
  instruction mov wa,0
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  output mov x26,ArrTag
  output mov x28,FnTag
  output ldp x23,x30,[sp],16
  output ret
  ret

// The step of a loop over a plain array or a typed array. The record has the
// values that the interpreter keeps there, so an exit before the next index is
// stored repeats this step. The body can change the array: its length and
// elements are read in each step like those of any other index loop.
Lopt_iter_next:
  ldr x0,[BCP,STEP_CALL]
  cbnz x0,Lopt_fail
  bl Lopt_step_kind
  bl Lopt_record
  ldur w0,[x9,-8]
  cbz w0,Lopt_fail
  cmp w10,2
  b.EQ Lopt_step_table
  ldr w24,[x9]
  cbz w24,Lopt_fail
  opt_mark x24,NODE_NUM|NODE_INDEX
  str x0,[sp,-16]!
  bl Lopt_checkpoint
  ldr x0,[sp],16
  str x0,[CTX,OPT_HAS]
  cbnz w10,Lopt_step_view
  mov w0,AT_STEP
  str x0,[CTX,OPT_AT]
  mov w28,OP_GetArrayLength
  b Lopt_array

// Guess the kind of the elements. Each step checks it with the length, and
// leaves if the view has no bytes any more.
// In: x0 = node of the typed array
Lopt_step_view:
  bl Lopt_typed_now
  cbz w0,Lopt_fail
  mov x4,x0
  lsl x0,x0,AT_STEP_KIND
  orr x0,x0,AT_STEP
  str x0,[CTX,OPT_AT]
  // The guard needs the tag registers in the loop body.
  mov w0,1
  str x0,[CTX,OPT_MUTABLE]
  ldr x1,[CTX,OPT_HAS]
  mov w0,OP_GetTypedField
  bl Lopt_unary
  mov w9,AT_STEP

// In: x0 = node of the length, or of the element if x9 has AT_ELEMENT
Lopt_step_result:
  tbnz x9,0,2f
  mov x24,x0
  bl Lopt_step_end
  mov w0,OP_TestLt
  mov x1,x9
  mov x2,x24
  ssa_mark_pair x26,x1,x2,NODE_NUM
  mov w4,OP_JmpIfFalse
  bl Lopt_binary
  bl Lopt_checkpoint
  bl Lopt_record
  ldr w24,[x9]
  ldr x4,[CTX,OPT_AT]
  lsr x4,x4,AT_STEP_KIND
  cbnz x4,3f
  mov w0,AT_STEP|AT_ELEMENT
  str x0,[CTX,OPT_AT]
  mov w28,OP_GetKeyed
  b Lopt_array
3:
  ldr x1,[CTX,OPT_HAS]
  mov x2,x24
  mov w0,SSAOP_AT
  bl Lopt_binary
2:
  str xzr,[CTX,OPT_AT]
  str xzr,[CTX,OPT_HAS]
  mov x24,x0
  bl Lopt_record
  ldr w1,[x9]
  mov w0,OP_Inc
  mov x4,0
  bl Lopt_unary
  str w0,[x9]
  bl Lopt_step_body
  b Lopt_bytecode

// Go to the body of the loop, which takes the value in the accumulator.
// Clobbers: x0, x1
Lopt_step_body:
  ldrsw x0,[BCP,STEP_JUMP]
  add BCP,BCP,x0,lsl 1
  add BCP,BCP,STEP_JUMP+4
// Continue at BCP after an effect. An exit from here on must not repeat it.
Lopt_step_place:
  str xzr,[CTX,OPT_RESTART]
  ldr x0,[CTX,OPT_DEPTH]
  cbnz x0,1f
  ldr x1,[CTX,JIT_CODE]
  sub x1,BCP,x1
  str x1,[CTX,JIT_POS]
1:
  ret

// The step of an iterator of a map or set. The record never changes, so its
// next method and the kind of its iterator are checked once. The step stores
// the entry in the iterator and gives its place, or zero at the end. Nothing
// after that repeats it: the loads of the entry cannot leave.
// In: x0 = node of the iterator, x9 = record
Lopt_step_table:
  stp x0,xzr,[sp,-16]!
  ldur w8,[x9,-4]
  cbz w8,Lopt_fail
  opt_node x1,x8
  bl Lopt_guess_value
  b.NE Lopt_fail
  add x4,JS_TAG,CollectionNext
  cmp x3,x4
  b.NE Lopt_fail
  bl Lopt_step_guard
  ldr x0,[sp]
  bl Lopt_value_now
  mov x1,ObjTag
  eor x0,x0,x1
  sub x1,x0,S
  mov x2,SCRIPT_BYTES
  cmp x1,x2
  b.HS Lopt_fail
  ldr x1,[x0,OBJ_KIND]
  far_addr x2,Lcollection_next
  cmp x1,x2
  b.NE Lopt_fail
  ldr x4,[x0,TABLE_ITERATOR_KIND]
  str x4,[sp,8]
  orr x4,x4,OPEN_TABLE
  ldr x8,[sp]
  bl Lopt_step_guard
  bl Lopt_checkpoint
  ldr x4,[sp,8]
  and w4,w4,15
  cmp w4,TABLE_ENTRIES
  b.NE 1f
  // The pattern that takes the pair apart iterates it like any array.
  ldr x0,[S,ITERATION_CHANGED]
  cbnz x0,Lopt_fail
  mov w0,OP_JmpArrays
  mov x4,0
  bl Lopt_input
1:
  mov w0,1
  str x0,[CTX,OPT_MUTABLE]
  mov w0,OP_IterNext
  ldr x1,[sp]
  mov x4,0
  bl Lopt_unary
  mov x24,x0
  mov x4,0
  bl Lopt_new_constant
  str x0,[sp]
  bl Lopt_step_end
  mov w0,OP_TestLt
  ldr x1,[sp]
  mov x2,x24
  ssa_mark_pair x26,x1,x2,NODE_NUM
  mov w4,OP_JmpIfFalse
  bl Lopt_binary
  str xzr,[CTX,OPT_SNAPSHOT]
  bl Lopt_step_body
  ldr x4,[sp,8]
  add sp,sp,16
  and w1,w4,15
  cmp w1,TABLE_ENTRIES
  b.NE 2f
  // An array of the key and the value exists only for the pattern.
  mov w0,OP_BindRest
  mov x1,x24
  bl Lopt_unary
  mov x24,x0
  b Lopt_bytecode
2:
  cmp w4,TABLE_KEYS
  mov w1,TABLE_SET
  ccmp w4,w1,2,NE
  mov w1,COLLECTION_KEY
  mov w4,COLLECTION_VALUE
  csel w4,w1,w4,HS
  mov w0,OP_BindNext
  mov x1,x24
  bl Lopt_unary
  mov x24,x0
  bl Lopt_checkpoint
  bl Lopt_step_check
  mov x24,x0
  b Lopt_bytecode

// Check x24 for its uses with the current state.
// Out: x0 = id. Clobbers: x1-x7 and flags
Lopt_step_check:
  mov w0,SSAOP_UNBOX
  mov x1,x24
  mov x4,0
  b Lopt_unary

// Take a virtual pair apart. In: x24 = OP_BindRest
Lopt_pair_open:
  mov x4,0
  bl Lopt_new_constant
  bl Lopt_record
  stp w0,w24,[x9,-12]
  stp w0,w0,[x9,-4]
  b Lopt_next

// In: x5 = OP_BindRest, d0 = index, x24 = node of the next index, x9 = record
Lopt_pair_next:
  fcvtzs w0,d0
  cmp w0,1
  b.HI Lopt_fail
  str w24,[x9]
  ldr x1,[x5,NODE_IMM]
  mov w4,COLLECTION_KEY
  mov w2,COLLECTION_VALUE
  cmp w1,TABLE_SET
  ccmp w0,1,0,LO
  csel w4,w2,w4,EQ
  ldr w1,[x5,NODE_A]
  str xzr,[CTX,OPT_SNAPSHOT]
  mov w0,OP_BindNext
  bl Lopt_unary
  b Lopt_result

// The pattern is complete. Skip the read of its value, the pair. Then no
// register needs the pair, and the state can check the loaded values.
Lopt_pair_close:
  ldrh w0,[BCP],4
  ldrh w0,[BCP]
  cmp w0,OP_Ldar
  b.NE 1f
  bl Lopt_operand
  opt_node x1,x0
  ldrb w1,[x1,NODE_OP]
  cmp w1,OP_BindRest
  b.NE Lopt_fail
  mov x24,x0
  add BCP,BCP,4
1:
  bl Lopt_step_place
  bl Lopt_checkpoint
  ldr x10,[CTX,OPT_NREGS]
2:
  cbz x10,Lopt_bytecode
  sub x10,x10,1
  ldr w1,[STA,x10,lsl 2]
  cbz w1,2b
  opt_node x2,x1
  ldrb w2,[x2,NODE_OP]
  cmp w2,OP_BindNext
  b.NE 2b
  mov w0,SSAOP_UNBOX
  mov x4,0
  bl Lopt_unary
  str w0,[STA,x10,lsl 2]
  b 2b

// Save the state after the last element. This has to be the test of the
// innermost loop, or of the region itself.
// In:  BCP = IterNext
// Out: x9 = node of the index, OPT_SNAPSHOT = the state for the test
// Clobbers: x0-x15 and flags. Preserves: x24
Lopt_step_end:
  str x30,[sp,-16]!
  ldrsw x10,[BCP,STEP_END]
  add x10,BCP,x10,lsl 1
  add x10,x10,STEP_END+4
  ldr x11,[CTX,OPT_CHILD]
  cbz x11,1f
  ldr x0,[CTX,OPT_HEADER]
  cmp x0,BCP
  b.NE 1f
  ldr x0,[x11,LOOP_LEVEL]
  ldr x1,[CTX,OPT_DEPTH]
  cmp x0,x1
  b.NE Lopt_fail
  ldr x0,[x11,LOOP_HEADER]
  cbz x0,Lopt_fail
  str xzr,[CTX,OPT_SNAPSHOT]
  str x10,[x11,LOOP_NEXT]
  ldr x12,[CTX,OPT_NREGS]
  add x12,x12,3
  lsl x0,x12,2
  bl Ljit_alloc
  ldr x11,[CTX,OPT_CHILD]
  str x0,[x11,LOOP_EXIT]
2:
  sub x12,x12,1
  ldr w1,[STA,x12,lsl 2]
  str w1,[x0,x12,lsl 2]
  cbnz x12,2b
  b 3f
1:
  ldr x0,[CTX,OPT_DEPTH]
  cbnz x0,Lopt_fail
  ldr x0,[CTX,OPT_LOOP]
  cbz x0,Lopt_fail
  ldr x1,[CTX,JIT_CODE]
  ldr x2,[CTX,JIT_ENTRY]
  add x2,x2,x1
  cmp x2,BCP
  b.NE Lopt_fail
  sub x10,x10,x1
  ldr x0,[CTX,JIT_NREGS]
  mov x2,x10
  bl Ljit_live_at
  cbnz w0,Lopt_fail
  mov x0,x10
  bl Lopt_snapshot
3:
  bl Lopt_record
  ldr w9,[x9]
  ldr x30,[sp],16
  ret

// Find the kind of the record at BCP. The graph has it if it opens the record,
// for a plain array. Else guess it from the current one and check it once before
// the region.
// Out: w10 = 0 for a plain array, 2 for a next method, 4 for a typed array
// Clobbers: x0-x9 and flags
Lopt_step_kind:
  str x30,[sp,-16]!
  bl Lopt_record
  ldur w8,[x9,-12]
  mov w1,w8
  bl Lopt_raw
  cbz x10,1f
  cbz w8,Lopt_fail
  opt_node x1,x8
  bl Lopt_guess_value
  b.NE Lopt_fail
  tst x3,-7
  b.NE Lopt_fail
  str x3,[sp,8]
  add x4,x3,OPEN_KIND
  bl Lopt_step_guard
  ldr x10,[sp,8]
1:
  ldr x30,[sp],16
  ret

// Check a register of the record before the region.
// In: x8 = node, which has to be a register that the region does not change,
//     x4 = what OP_IterOpen checks
// Clobbers: x0-x7 and flags
Lopt_step_guard:
  opt_node x1,x8
  ldrb w0,[x1,NODE_OP]
  ldrb w2,[x1,NODE_FLAGS]
  and w2,w2,NODE_PRE|NODE_PHI
  cmp w0,SSAOP_SLOT
  ccmp w2,NODE_PRE,0,EQ
  b.NE Lopt_fail
  str x30,[sp,-16]!
  mov w0,OP_IterOpen
  mov x1,x8
  bl Lopt_unary
  mov w1,NODE_PRE
  strb w1,[x5,NODE_FLAGS]
  str wzr,[x5,NODE_SNAP]
  ldr x30,[sp],16
  ret

// A loop header that is an IterNext changes the first register of its record
// and keeps the others.
// In:  BCP = loop header, x0 = assigned slots
// Clobbers: x1, x2 and flags. Preserves: all others
Lopt_assigned_step:
  ldrh w1,[BCP]
  cmp w1,OP_IterNext
  b.NE 1f
  ldrsh x1,[BCP,2]
  mvn x1,x1
  mov w2,1
  strb w2,[x0,x1]
1:
  ret

// In:  BCP = loop header, x11 = slot
// Out: EQ if it is a register of the record that this loop does not change
// Clobbers: x0
Lopt_keeps_record:
  ldrh w0,[BCP]
  cmp w0,OP_IterNext
  b.NE 1f
  ldrsh x0,[BCP,2]
  mvn x0,x0
  sub x0,x0,x11
  sub x0,x0,1
  cmp x0,2
  cset w0,LS
  cmp w0,1
1:
  ret

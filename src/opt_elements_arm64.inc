// `index in array` reads the element, whose guard rejects holes. The caller
// mostly reads it next and shares this read. Other operators run out of line.
Lopt_operator:
  ldrh w0,[BCP,4]
  cmp w0,TOK_APPEND
  b.EQ Lopt_append_char
  cbz x24,Lopt_fail
  cmp w0,InOp
  b.NE Lopt_invoke
  bl Lopt_marked
  cbnz w0,Lopt_invoke
  bl Lopt_operand
  opt_node x1,x0
  ldrb w2,[x1,NODE_OP]
  ldr x1,[x1,NODE_IMM]
  cmp w2,SSAOP_CONST
  b.NE 3f
  lsr x0,x1,48
  mov x2,StrTag>>48&65535
  cmp x0,x2
  b.EQ Lopt_has_name
3:
  // Guess from the current value of a variable that this is an array.
  opt_node x1,x24
  ldrb w2,[x1,NODE_OP]
  cmp w2,SSAOP_SLOT
  b.NE 2f
  bl Lopt_guess_number
  b.LO Lopt_invoke
  ldr x2,[x1,NODE_IMM]
  ldr x4,[CTX,JIT_NREGS]
  cmp x2,x4
  b.HS 2f
  lsr x2,x3,48
  mov x3,ArrTag>>48&65535
  cmp x2,x3
  b.NE Lopt_invoke
2:
  bl Lopt_operand
  opt_node x1,x0
  ldrb w2,[x1,NODE_OP]
  cmp w2,SSAOP_CONST
  b.NE 1f
  ldr x2,[x1,NODE_IMM]
  cmp x2,JS_TAG
  b.HS Lopt_invoke
1:
  str x0,[sp,-16]!
  bl Lopt_checkpoint
  str x24,[CTX,OPT_HAS]
  ldr x24,[sp],16
  mov w28,OP_GetKeyed
  b Lopt_array

// Out: w0 = 1 if a guard of this instruction failed before
// Clobbers: x1-x3
Lopt_marked:
  mov w3,0
  b 1f
// The same for the counted exits of its last form.
Lopt_spent:
  mov w3,1
1:
  ldr x1,[CTX,OPT_DESC]
  ldr x2,[x1,FNDESC_CODE]
  sub x2,BCP,x2
  b Ljit_marked_at

// Counted exits have to resume at BCP itself, where they leave their mark.
// Out: OPT_SNAPSHOT. Clobbers: as Lopt_checkpoint
Lopt_own_checkpoint:
  ldr x0,[CTX,OPT_DEFER]
  cbnz x0,Lopt_undefer
  ldr x0,[CTX,OPT_DEPTH]
  cbnz x0,1f
  ldr x0,[CTX,JIT_CODE]
  sub x0,BCP,x0
  stp x0,x0,[CTX,JIT_POS]
1:
  str xzr,[CTX,OPT_RESTART]
  b Lopt_checkpoint

// In: x1 = node. Out: LS if nothing tells that it is a number
// Clobbers: x2, x3
Lopt_may_be_text:
  ldrb w2,[x1,NODE_OP]
  cmp w2,SSAOP_CONST
  b.EQ 1f
  str x30,[sp,-16]!
  bl Lopt_guess_number
  ldr x30,[sp],16
  cset w2,LO
  cmp w2,0
  ret
1:
  cmp x1,xzr
  ret

// An operator that saw other values than numbers. Guess numbers until a
// guard fails, then leave the operation to the runtime.
Lopt_loose:
  cbz x24,Lopt_fail
  sub w0,w28,OP_TestLtAny
  cmp w0,OP_TestGeAny-OP_TestLtAny
  b.HI 2f
  bl Lopt_operand
  opt_node x1,x0
  bl Lopt_is_text
  b.EQ Lopt_order
  opt_node x1,x24
  bl Lopt_is_text
  b.EQ Lopt_order
  // Try strings first if neither operand looks like a number, as the guards
  // of numbers can fail far from here.
  bl Lopt_may_be_text
  b.HI 4f
  bl Lopt_operand
  opt_node x1,x0
  bl Lopt_may_be_text
  b.HI 4f
  bl Lopt_spent
  cbz w0,Lopt_order
4:
  bl Lopt_marked
  cbz w0,3f
// Compare strings until too many exits show other values.
Lopt_order:
  bl Lopt_spent
  cbnz w0,Lopt_invoke
  bl Lopt_own_checkpoint
  bl Lopt_operand
  mov x1,x0
  mov x2,x24
  sub w4,w28,OP_TestLtAny
  lsl w4,w4,ORDER_OP_SHIFT
  orr w4,w4,EQUAL_ORDER
  mov w0,SSAOP_EQUAL
  bl Lopt_binary
  b Lopt_result
2:
  bl Lopt_marked
  cbnz w0,Lopt_invoke
3:
  bl Lopt_checkpoint
  sub w0,w28,OP_SubAny
  adr x1,Lopt_strict_ops
  cmp w0,OP_TestGeAny-OP_SubAny
  b.LS 1f
  sub w0,w28,OP_BitOrAny-(OP_TestGeAny-OP_SubAny+1)
1:
  ldrb w28,[x1,x0]
  sub w0,w28,OP_TestLt
  cmp w0,OP_TestGe-OP_TestLt
  b.LS Lopt_test
  b Lopt_math
Lopt_strict_ops:
  .byte OP_Sub,OP_Mul,OP_Div,OP_TestLt,OP_TestGt,OP_TestLe,OP_TestGe
  .byte OP_BitOr,OP_BitAnd,OP_BitXor,OP_Shl,OP_Sar,OP_Shr
  .balign 4

// In: w4 = native id of at of an array or a typed array
Lopt_at_native:
  bl Lopt_spent
  cbnz w0,Lopt_invoke
  cmp w4,ArrayMethods+ARRAY_AT
  b.EQ Lopt_native_here
  // The method of typed arrays throws for any other receiver.
  str x4,[sp,-16]!
  bl Lopt_at_kind
  ldr x4,[sp],16
  cbz w0,Lopt_invoke
// Resume at the call itself after an exit, so that it is marked.
Lopt_native_here:
  str x4,[sp,-16]!
  bl Lopt_own_checkpoint
  ldr x4,[sp],16
  b Lopt_native_target

// In:  BCP = call
// Out: EQ if it has called a method at of an array, a typed array or a string.
//      Their other forms can take an index that failed before.
// Clobbers: x0, x1
Lopt_calls_at:
  ldur x0,[BCP,6]
  mov x1,Tag
  sub x0,x0,x1
  cmp x0,ArrayMethods+ARRAY_AT
  .irp id,StringMethods+3,NativeRef+TypedMethods+ARRAY_AT
    mov x1,\id
    ccmp x0,x1,4,NE
  .endr
  ret

// Out: w0 = kind of the elements of the receiver of this call now, or 0
// Clobbers: x1-x9, x11, x13-x17 and flags
Lopt_at_kind:
  ldrsh x9,[BCP,2]
  neg x9,x9
  add x9,STA,x9,lsl 2
  ldur w0,[x9,-8]
  cbz w0,Lopt_fail
  b Lopt_typed_now

// array.at(index) reads the element. Another receiver, a hole or an index out
// of range leaves before the call.
// In: x9 = arguments in STA, OPT_SNAPSHOT = before the call
Lopt_at_element:
  ldur w0,[x9,-8]
  ldr w24,[x9]
  cbz w0,Lopt_fail
  cbz w24,Lopt_fail
  str x0,[CTX,OPT_HAS]
  bl Lopt_at_kind
  mov w28,OP_GetKeyed
  add w1,w0,OP_GetTyped-1
  cmp w0,0
  csel w28,w28,w1,EQ
  mov x4,x0
  bl Lopt_marked
  cbnz w0,Lopt_at_relative
  mov w1,AT_ELEMENT
  mov w0,w24
  bl Lopt_is_negative
  b.NE 1f
  cbnz w4,Lopt_at_relative
  orr x1,x1,x24,lsl AT_LENGTH_SHIFT
  mov w28,OP_GetArrayLength
1:
  str x1,[CTX,OPT_AT]
  b Lopt_array

// Check the receiver, and add its length to a negative index, at each read.
// In: w4 = kind of the elements or 0 for an array, x24 = index
Lopt_at_relative:
  orr x4,x4,1<<AT_RELATIVE
  ldr x1,[CTX,OPT_HAS]
  str xzr,[CTX,OPT_HAS]
  mov x2,x24
  opt_mark x2,NODE_NUM|NODE_INDEX
  mov w0,SSAOP_AT
  bl Lopt_binary
  b Lopt_result

// In:  w0 = id
// Out: EQ if it is a negative constant
// Clobbers: x2, x5
Lopt_is_negative:
  opt_node x5,x0
  ldrb w2,[x5,NODE_OP]
  cmp w2,SSAOP_CONST
  b.NE 1f
  ldr x2,[x5,NODE_IMM]
  cmp x2,JS_TAG
  b.HS 2f
  lsr x2,x2,63
  cmp x2,1
1:
  ret
2:
  cmp x2,0
  ret

// In: w4 = native id of codePointAt or at of a string
Lopt_text_native:
  bl Lopt_spent
  cbz w0,Lopt_native_here
  b Lopt_invoke

// text.at(index) is charAt for an index in the text. A constant shows that it
// counts from the end, as does an exit of the simple form.
// In: x1 = index, x2 = text
Lopt_text_at:
  stp x1,x2,[sp,-32]!
  opt_mark x1,NODE_NUM|NODE_INDEX
  mov w0,w1
  bl Lopt_is_negative
  cset w0,EQ
  b.EQ 1f
  bl Lopt_marked
  mov x4,0
  cbz w0,3f
  mov w0,0
1:
  str x0,[sp,16]
  ldr x1,[sp,8]
  bl Lopt_text_units
  opt_mark x0,NODE_NUM
  mov x2,x0
  ldr x0,[sp,16]
  cbnz x0,2f
  // index + (length & (index >> 31))
  str x2,[sp,24]
  mov x4,31
  ucvtf d0,x4
  fmov x4,d0
  bl Lopt_new_constant
  mov x2,x0
  ldr x1,[sp]
  mov x4,0
  mov w0,OP_Sar
  bl Lopt_binary
  mov x2,x0
  ldr x1,[sp,24]
  mov x4,0
  mov w0,OP_BitAnd
  bl Lopt_binary
  mov x2,x0
2:
  ldr x1,[sp]
  mov x4,0
  mov w0,OP_Add
  bl Lopt_binary
  opt_mark x0,NODE_NUM|NODE_INDEX
  str x0,[sp]
  mov x4,TEXT_ELEMENT
3:
  ldp x1,x2,[sp],32
  add x4,x4,StringMethods
  mov w0,SSAOP_INTRINSIC
  bl Lopt_binary
  b Lopt_result

// In: x0 = node of the element or the length
Lopt_at_result:
  lsr x2,x9,AT_LENGTH_SHIFT
  cbz x2,1f
  mov w9,AT_ELEMENT
  str x9,[CTX,OPT_AT]
  mov x1,x0
  mov x4,0
  mov w0,OP_Add
  bl Lopt_binary
  mov x24,x0
  mov w28,OP_GetKeyed
  b Lopt_array
1:
  str xzr,[CTX,OPT_AT]
  str xzr,[CTX,OPT_HAS]
  b Lopt_result

Lopt_has_element:
  ldr x9,[CTX,OPT_AT]
  tbnz x9,1,Lopt_step_result
  cbnz x9,Lopt_at_result
  str xzr,[CTX,OPT_HAS]
  add x4,JS_TAG,3
  bl Lopt_new_constant
  b Lopt_result

// A boolean key names a property, but its number form would read an element.
// In: w28 = opcode, x24 = accumulator, BCP
// Clobbers: x0-x9 and flags
Lopt_element_key:
  mov x9,x24
  cmp w28,OP_GetArrayLength
  mov w0,OP_GetTypedField
  ccmp w28,w0,4,NE
  b.EQ 9f
  cmp w28,OP_GetKeyed
  b.EQ 1f
  sub w0,w28,OP_GetTyped
  cmp w0,SSA_TYPED_KINDS
  b.LO 1f
  ldrsh x0,[BCP,4]
  mov x8,x30
  bl Lopt_slot
  mov x30,x8
  mov x9,x0
1:
  cbz x9,Lopt_fail
  mov w8,3
// Fail if node x9, or an arm of up to w8 nested merges, is a boolean.
Lopt_reject_truth:
  stp x30,x9,[sp,-32]!
  opt_node x1,x9
  bl Lopt_is_truth
  b.EQ Lopt_fail
  ldr w3,[x1,NODE_A]
  cmp w2,SSAOP_SELECT
  ccmp w3,0,0,EQ
  b.NE 3f
  cbz w8,3f
  sub w8,w8,1
  ldr x4,[CTX,OPT_COUNT]
2:
  opt_node x1,x4
  ldrb w2,[x1,NODE_OP]
  ldp w3,w9,[x1,NODE_A]
  ldr x5,[sp,8]
  cmp w2,SSAOP_EDGE
  ccmp w3,w5,0,EQ
  b.NE 21f
  str x4,[sp,16]
  bl Lopt_reject_truth
  ldr x4,[sp,16]
21:
  subs x4,x4,1
  b.NE 2b
  add w8,w8,1
3:
  ldp x30,x9,[sp],32
9:
  ret

// Receiver of an element access. Uses the registers of Lopt_operand.
Lopt_element_receiver:
  ldr x0,[CTX,OPT_HAS]
  cbz x0,Lopt_operand
  ret
Lopt_element_checkpoint:
  ldr x0,[CTX,OPT_HAS]
  cbz x0,Lopt_checkpoint
  ret

// A discarded append of one guarded Latin-1 character. Re-enter the
// interpreter at the append for the first character and buffer growth.
Lopt_append_char:
  ldr x0,[CTX,OPT_LOOP]
  cbz x0,Lopt_fail
  ldr x0,[CTX,OPT_DEPTH]
  cbnz x0,Lopt_fail
  cbz x24,Lopt_fail
  opt_node x5,x24
  ldrb w0,[x5,NODE_OP]
  cmp w0,SSAOP_INTRINSIC
  b.NE Lopt_fail
  ldr w0,[x5,NODE_IMM]
  cmp w0,NativeRef+FromChar
  mov w1,StringMethods
  ccmp w0,w1,4,NE
  b.NE Lopt_fail
  str xzr,[CTX,OPT_RESTART]
  bl Lopt_checkpoint
  bl Lopt_operand
  mov x1,x0
  mov x2,x24
  mov x4,0
  mov w0,OP_Binary
  bl Lopt_binary
  str xzr,[CTX,OPT_RESTART]
  b Lopt_result

// Join a string and another primitive. Other operands can run user code.
// They leave before the operation. A result that is too long throws, so
// the exit also has the state for a handler.
Lopt_concat:
  cbz x24,Lopt_fail
  ldr x0,[CTX,OPT_MUTABLE]
  cbz x0,Lopt_mutate
  bl Lopt_throws
  ldr x0,[CTX,JIT_TRY]
  cbz x0,1f
  ldr x0,[CTX,OPT_DEPTH]
  cbnz x0,Lopt_fail
  mov w0,1
  str x0,[CTX,OPT_HANDLED]
  ldr x0,[CTX,JIT_CODE]
  sub x0,BCP,x0
  stp x0,x0,[CTX,JIT_POS]
  str xzr,[CTX,OPT_RESTART]
1:
  bl Lopt_checkpoint
  sub w0,w28,OP_Concat
  cmp w0,OP_Append-OP_Concat
  b.LS 2f
  bl Lopt_operand
  mov x1,x0
  mov x2,x24
  mov x4,0
  b 4f
2:
  // The parts go to the outgoing area.
  ldrh w9,[BCP,4]
  cmp w9,24
  b.HI Lopt_fail
  add x0,x9,11
  and x0,x0,-2
  lsl x0,x0,3
  ldr x1,[CTX,OPT_AREA]
  cmp x0,x1
  csel x0,x0,x1,HS
  str x0,[CTX,OPT_AREA]
  str x0,[CTX,OPT_SPILLS]
  mov x10,0
3:
  ldrsh x0,[BCP,2]
  sub x0,x0,x10
  bl Lopt_slot
  mov x1,x0
  add x10,x10,1
  lsl x4,x10,3
  mov w0,SSAOP_ARG
  bl Lopt_unary
  cmp x10,x9
  b.LO 3b
  mov w1,0
  mov w2,0
  sub w4,w28,OP_Concat
  orr w4,w9,w4,lsl 8
4:
  mov w0,OP_AddAny
  bl Lopt_binary
  str x0,[CTX,OPT_ALLOCS]
  // An exit must not repeat an append.
  cmp w28,OP_Append
  b.NE Lopt_result
  str xzr,[CTX,OPT_RESTART]
  b Lopt_result

// An out-of-bounds store in a loop can be a sequential append. Do not
// reuse dense lengths or element pointers across a possible resize.
Lopt_append:
  bl Lopt_element_key
  cbz x24,Lopt_fail
  ldr x0,[CTX,OPT_LOOP]
  cbz x0,Lopt_fail
  ldr x0,[CTX,OPT_RESIZE]
  tst x0,2
  b.NE Lopt_mutate
  mov x0,1
  str x0,[CTX,OPT_MUTABLE]
  str x0,[CTX,OPT_RESIZE]
  str xzr,[CTX,OPT_RESTART]
  bl Lopt_checkpoint
  bl Lopt_operand
  mov x9,x0
  ldrsh x0,[BCP,4]
  bl Lopt_slot
  mov x3,x0
  opt_mark x3,NODE_NUM|NODE_INDEX
  mov x1,x9
  mov x2,x24
  mov x4,ArrayMethods
  mov w0,SSAOP_APPEND
  bl Lopt_node
  str xzr,[CTX,OPT_RESTART]
  b Lopt_next

// Find the current value of a constant or a variable.
// In:  x1 = node
// Out: EQ and x3 = value, HI for another node, LO for an argument out of range
// Clobbers: x2, x4
Lopt_guess_value:
  ldrb w2,[x1,NODE_OP]
  ldr x3,[x1,NODE_IMM]
  cmp w2,SSAOP_CONST
  b.EQ 3f
  cmp w2,OP_LdaGlobal
  b.EQ 1f
  cmp w2,SSAOP_SLOT
  b.EQ 2f
  cmp x30,0
  ret
1:
  ldr x3,[S,x3,lsl 3]
  ret
2:
  ldr x4,[CTX,JIT_NREGS]
  cmp x3,x4
  b.LO 4f
  cmp xzr,x30
  ret
4:
  mvn x3,x3
  ldr x4,[CTX,JIT_SP]
  ldr x4,[x4,8]
  ldr x3,[x4,x3,lsl 3]
  cmp x4,x4
3:
  ret

// Guess whether an indexed read has a string as its receiver: from the current
// value of a variable, or if the guard of an array has failed here.
// In:  BCP = GetKeyed, x24 = key
// Out: EQ if so
// Clobbers: x0-x7
Lopt_reads_text:
  str x30,[sp,-16]!
  ldr x0,[CTX,OPT_HAS]
  cbnz x0,3f
  cbz x24,3f
  bl Lopt_spent
  cbnz w0,3f
  bl Lopt_operand
  opt_node x1,x0
  bl Lopt_guess_value
  b.HI 4f
  b.NE 3f
  lsr x3,x3,48
  mov x2,StrTag>>48&65535
  cmp x3,x2
  b 5f
4:
  bl Lopt_marked
  cbz w0,3f
  opt_node x1,x24
  bl Lopt_guess_number
  cset w0,HS
  cmp w0,0
  b 5f
3:
  cmp x30,0
5:
  ldr x30,[sp],16
  ret

// Guess whether an indexed write has an object as its receiver, which can have
// slots: from its current value, or if the guard of an array failed too often.
// In:  BCP = SetKeyed
// Out: EQ if so
// Clobbers: x0-x7
Lopt_writes_object:
  str x30,[sp,-16]!
  bl Lopt_spent
  cmp w0,1
  b.EQ 3f
  bl Lopt_operand
  opt_node x1,x0
  bl Lopt_guess_value
  b.NE 3f
  lsr x3,x3,48
  mov x2,ObjTag>>48&65535
  cmp x3,x2
3:
  ldr x30,[sp],16
  ret

// A read of one character of a string can use guarded charAt.
// On a miss, resume at the property read, including inherited indices.
Lopt_text_index:
  bl Lopt_element_key
  bl Lopt_own_checkpoint
  bl Lopt_operand
  mov x2,x0
  mov x1,x24
  opt_mark x1,NODE_NUM|NODE_INDEX
  mov x4,StringMethods
  orr x4,x4,TEXT_ELEMENT
  mov w0,SSAOP_INTRINSIC
  bl Lopt_binary
  b Lopt_result

// A previous array guard failed. Specialize this site for strings.
Lopt_text_length:
  bl Lopt_checkpoint
  bl Lopt_operand
  mov x1,x0
  bl Lopt_text_units
  b Lopt_result

// The unit count of a string stays constant for an invariant input.
// In:  x1 = text
// Out: x0 = id
Lopt_text_units:
  str x30,[sp,-16]!
  mov x4,1
  mov w0,OP_GetArrayLength
  bl Lopt_unary
  ldr x1,[CTX,OPT_LOOP]
  cbz x1,1f
  ldr w1,[x5,NODE_A]
  opt_node x1,x1
  ldrb w2,[x1,NODE_OP]
  cmp w2,SSAOP_SLOT
  b.NE 1f
  ldrb w1,[x1,NODE_FLAGS]
  and w1,w1,NODE_PRE|NODE_PHI
  cmp w1,NODE_PRE
  b.NE 1f
  strb w1,[x5,NODE_FLAGS]
1:
  ldr x30,[sp],16
  ret
Lssa_typed:
Lssa_element:
Lopt_array:
  bl Lopt_element_key
  cmp w28,OP_GetKeyed
  b.NE 1f
  bl Lopt_reads_text
  b.EQ Lopt_text_index
1:
  bl Lopt_element_receiver
  mov x1,x0
  opt_node x5,x1
  ldrb w0,[x5,NODE_OP]
  cmp w0,OP_CloneArray
  mov w0,OP_GetArrayLength
  ccmp w28,w0,0,EQ
  b.EQ Lopt_literal_length
Lopt_array_any:
  cmp w28,OP_GetKeyed
  b.NE 7f
  ldr x0,[CTX,OPT_DEPTH]
  cbnz x0,7f
  ldr x10,[CTX,OPT_DIAMOND]
  cbz x10,7f
  ldr x0,[CTX,OPT_AT]
  cbnz x0,7f
  // An untrained site can use a typed view already guarded at entry.
  ldr x0,[CTX,OPT_BINDINGS]
  cbz x0,7f
  ldr x9,[CTX,OPT_COUNT]
71:
  opt_node x5,x9
  ldrb w0,[x5,NODE_OP]
  ldr w2,[x5,NODE_A]
  cmp w0,SSAOP_ARRAY
  ccmp w2,w1,0,EQ
  b.NE 72f
  ldr w0,[x5,NODE_IMM]
  sub w0,w0,1
  cmp w0,SSA_TYPED_KINDS
  b.LO Lopt_view_access
72:
  subs x9,x9,1
  b.NE 71b
  b Lopt_cold_arm
7:
  opt_node x5,x1
  ldrb w0,[x5,NODE_FLAGS]
  and w0,w0,NODE_PRE|NODE_PHI
  cmp w0,NODE_PRE
  b.NE 8f
  ldr x0,[CTX,OPT_MUTABLE]
  cbz x0,9f
  // A call can resize an array or detach a view. Recheck both reads
  // and writes in the loop when retrying after a failed hoist.
  ldr x0,[CTX,OPT_RETRY]
  cbnz x0,8f
  cmp w28,OP_GetKeyed
  mov w0,OP_GetArrayLength
  ccmp w28,w0,4,NE
  b.NE 9f
  // A join invalidates fields, but invariant arrays are still dense.
  // The effects pass rejects a call or resize anywhere in this loop.
  ldr x0,[CTX,OPT_RESIZE]
  tbz x0,1,8f
  ldr x0,[CTX,OPT_DIAMOND]
  cbz x0,9f
8:
  // An array read from a field may be different on every iteration.
  bl Lopt_element_checkpoint
  bl Lopt_element_receiver
  mov x1,x0
  mov x4,0
  cmp w28,OP_GetArrayLength
  b.EQ 81f
  cmp w28,OP_GetTypedField
  b.NE 82f
  ldur w0,[BCP,10]
  cmp w0,364
  b.NE Lopt_fail
  // The getter guard needs the tag registers in the loop body.
  mov w0,1
  str x0,[CTX,OPT_MUTABLE]
  add x4,BCP,2
81:
  mov w0,w28
  bl Lopt_unary
  b Lopt_result
82:
  cbz x24,Lopt_fail
  cmp w28,OP_GetKeyed
  b.EQ Lopt_at_read
  sub w4,w28,OP_GetTyped-1
  cmp w4,SSA_TYPED_KINDS
  b.LS Lopt_at_read
  ldrsh x0,[BCP,4]
  bl Lopt_slot
  mov x2,x0
  opt_mark x2,NODE_NUM|NODE_INDEX
  mov x3,x24
  sub w4,w28,OP_SetTyped-1
  cmp w28,OP_SetTyped
  csel w4,wzr,w4,LO
  cbz w4,83f
  opt_mark x3,NODE_NUM
83:
  mov w0,SSAOP_AT
  bl Lopt_node
  str xzr,[CTX,OPT_RESTART]
  b Lopt_next
Lopt_read_element:
  bl Lopt_element_key
  bl Lopt_element_checkpoint
  bl Lopt_element_receiver
  mov x1,x0
  cbz x24,Lopt_fail
  sub w4,w28,OP_GetTyped-1-OPT_MIXED
Lopt_at_read:
  mov x2,x24
  opt_mark x2,NODE_NUM|NODE_INDEX
  // Fold a repeated dense read in the same effect-free region.
  cbnz x4,3f
  ldr x0,[CTX,OPT_COUNT]
  ldr w8,[CTX,OPT_SNAPSHOT]
1:
  cbz x0,3f
  opt_node x5,x0
  ldrb w6,[x5,NODE_OP]
  cmp w6,SSAOP_AT
  b.EQ 2f
  cmp w6,OP_GetNamedOwn
  b.EQ 11f
  cmp w6,SSAOP_CONST
  b.EQ 11f
  sub w6,w6,OP_Add
  cmp w6,OP_Shr-OP_Add
  b.HI 3f
11:
  sub x0,x0,1
  b 1b
2:
  ldr w6,[x5,NODE_SNAP]
  cmp w6,w8
  b.NE 3f
  ldp w6,w7,[x5,NODE_A]
  ldr w8,[x5,NODE_C]
  ldr x9,[x5,NODE_IMM]
  orr x8,x8,x9
  cmp w6,w1
  ccmp w7,w2,0,EQ
  ccmp x8,0,0,EQ
  b.EQ Lopt_result
3:
  mov w0,SSAOP_AT
  bl Lopt_binary
  b Lopt_result
9:
  mov w0,SSAOP_ARRAY
  cmp w28,OP_GetTypedField
  b.NE 10f
  ldur w4,[BCP,10]
  cmp w4,364
  b.NE Lopt_fail
  mov w4,OPT_VIEW
  b 11f
10:
  mov w4,0
  cmp w28,OP_GetTyped
  b.LO 1f
  sub w4,w28,OP_GetTyped-1
  ssa_typed_kind w4,1f
1:
  cbnz w4,11f
  ldr x6,[CTX,OPT_RESIZE]
  tst x6,1
  b.NE Lopt_fail
  mov x6,2
  str x6,[CTX,OPT_RESIZE]
11:
  bl Lopt_receiver
  mov x9,x0
  ldr x7,[CTX,OPT_COUNT]
  cmp x7,x9
  b.NE 2f
  mov x1,x9
  mov w0,SSAOP_LENGTH
  bl Lopt_unary
  mov w2,NODE_PRE
  strb w2,[x5,NODE_FLAGS]
  mov x1,x9
  mov w0,SSAOP_DATA
  bl Lopt_unary
  mov w2,NODE_PRE
  strb w2,[x5,NODE_FLAGS]
2:
Lopt_view_access:
  add x0,x9,1
  cmp w28,OP_GetArrayLength
  b.EQ Lopt_result
  cmp w28,OP_GetTypedField
  b.NE 20f
  // Keep the getter cache with the length, separate from the kind.
  opt_node x5,x0
  ldr x1,[x5,NODE_IMM]
  cmp x1,OPT_VIEW
  b.HI Lopt_fail
  add x1,BCP,2
  str x1,[x5,NODE_IMM]
  b Lopt_result
20:
  opt_mark x9,NODE_INDEX
  cbz x24,Lopt_fail
  // Exit at the store with its finished value, so a reduction can reuse
  // its previous register before committing the result.
  cmp w28,OP_SetKeyed
  b.NE 21f
  ldr x0,[CTX,OPT_DEPTH]
  cbnz x0,21f
  str xzr,[CTX,OPT_RESTART]
21:
  bl Lopt_element_checkpoint
  add x1,x9,2
  // Count uses of the data pointer until register allocation.
  ssa_interval x5,x27,x1
  ldr w4,[x5,INTERVAL_SPILL]
  add w4,w4,1
  str w4,[x5,INTERVAL_SPILL]
  opt_node x5,x1
  ldr x4,[x5,NODE_IMM]
  cmp w28,OP_GetKeyed
  b.EQ 3f
  sub w0,w28,OP_GetTyped
  cmp w0,SSA_TYPED_KINDS
  b.LO 3f
  ldrsh x0,[BCP,4]
  bl Lopt_slot
  mov x2,x0
  opt_mark x2,NODE_NUM|NODE_INDEX
  mov x3,x24
  cbnz w4,31f
  // A tagged copy would exit immediately on a packed integer destination.
  // Use the live loop input as a hint. Entry guards check both arrays.
  ldr x5,[CTX,JIT_ENTRY]
  cbz x5,4f
  opt_node x5,x3
  ldrb w6,[x5,NODE_OP]
  cmp w6,OP_GetKeyed
  b.NE 4f
  ldr w6,[x5,NODE_IMM]
  cbnz w6,4f
  opt_node x5,x9
  ldr w5,[x5,NODE_A]
  opt_node x5,x5
  ldrb w6,[x5,NODE_OP]
  cmp w6,SSAOP_SLOT
  b.NE 4f
  ldr x5,[x5,NODE_IMM]
  ldr x6,[CTX,JIT_NREGS]
  cmp x5,x6
  b.HS 4f
  ldr x6,[CTX,JIT_SP]
  ldr x6,[x6,8]
  mvn x5,x5
  ldr x5,[x6,x5,lsl 3]
  mov x6,ArrTag
  eor x5,x5,x6
  sub x6,x5,S
  mov x7,SCRIPT_BYTES
  cmp x6,x7
  b.HS 4f
  ldr x5,[x5,8]
  tbz x5,30,4f
  opt_mark x3,NODE_NUM|NODE_INDEX
  b 4f
31:
  opt_mark x3,NODE_NUM
4:
  opt_mark x9,NODE_WRITTEN
  str xzr,[CTX,OPT_RESTART]
  mov w0,OP_SetKeyed
  bl Lopt_node
  mov x10,x0
  b 6f
3:
  mov x2,x24
  opt_mark x2,NODE_NUM|NODE_INDEX
  mov w0,OP_GetKeyed
  bl Lopt_binary
  mov x10,x0
6:
  // An intervening store can reach this element through another view.
  sub x11,x10,1
7:
  cmp x11,x9
  b.LS 9f
  opt_node x12,x11
  ldrb w13,[x12,NODE_OP]
  cmp w13,OP_SetKeyed
  b.EQ 9f
  cmp w13,SSAOP_AT
  b.NE 70f
  ldr w14,[x12,NODE_C]
  cbnz w14,9f
70:
  cmp w13,SSAOP_ELSE
  b.EQ 9f
  cmp w13,SSAOP_JOIN
  b.EQ 9f
  cmp w13,SSAOP_MEETUP
  b.EQ 9f
  // A later store in an inner loop reaches its next iteration.
  cmp w13,SSAOP_INNER
  b.EQ 9f
  cmp w13,SSAOP_REPEAT
  b.EQ 9f
  cmp w13,OP_GetKeyed
  b.NE 8f
  ldp w13,w14,[x12,NODE_A]
  cmp w13,w1
  ccmp w14,w2,0,EQ
  b.NE 8f
  ldrb w13,[x5,NODE_OP]
  cmp w13,OP_SetKeyed
  b.NE 71f
  opt_mark x10,NODE_CHECKED
  b Lopt_next
71:
  sub x10,x10,1
  str x10,[CTX,OPT_COUNT]
  stp xzr,xzr,[x5]
  stp xzr,xzr,[x5,16]
  mov x0,x11
  b Lopt_result
8:
  sub x11,x11,1
  b 7b
9:
  ldrb w13,[x5,NODE_OP]
  cmp w13,OP_SetKeyed
  b.EQ Lopt_next
  b Lopt_result

// The same from machine code in the baseline: PC = next instruction.
Linterp_jit_tail:
  ldr x12,[x11,FRAME_CALLEE]
// A tail call can overwrite the current frame after evaluating all its
// arguments. Keep the return link and copy from the highest address down.
Linterp_tail_call:
  ldr x9,[K,FRAME_RETURN]
  cbz x9,Linterp_call_target
  eor x13,x12,FUNCTION_TAG
  sub x14,x13,S
  cmp x14,x24
  b.HS Linterp_call_generic
  ldr x14,[x13,8]
  ldr x15,[x14,ENTRY_PC]
  adr x16,Linterp_enter
  cmp x15,x16
  b.EQ 1f
  ldr x15,[x14,FLAGS]
  tst x15,BOUND
  b.EQ Linterp_call_wasm
  bl Linterp_bind_frame
  b Linterp_tail_call
1:
  ldr x15,[x11,FRAME_THIS]
  cmp x15,ARRAY_TAG
  b.HS 1f
  ldr x16,[x14,FLAGS]
  tbnz x16,14,1f
  sub x16,x15,JS_TAG
  cmp x16,1
  b.HI Linterp_call_generic
1:
  stp x15,x12,[K,FRAME_THIS]
  mov x0,K
  mov x1,x10
  cbz x1,3f
2:
  ldr x9,[x11,-8]!
  str x9,[x0,-8]!
  subs x1,x1,1
  b.NE 2b
3:
  mov x11,K
  b Linterp_call_body

Linterp_call_bound:
  ldr x15,[x14,FLAGS]
  tst x15,BOUND
  b.EQ Linterp_call_wasm
  bl Linterp_bind_frame
  b Linterp_call_target

// Compile a function for its first call from the interpreter.
// In: x10 = argc, x11 = callee frame, x12 = callee, x14 = descriptor
Linterp_call_lazy:
  interp_save
  stp x10,x11,[sp,-32]!
  str x12,[sp,16]
  mov E,x14
  bl Lcompile_lazy
  ldr x12,[sp,16]
  ldp x10,x11,[sp],32
  b Linterp_call_target

// In: x10 = argc, x11 = callee frame, x13 = closure, x14 = descriptor
Linterp_call_wasm:
  if_lazy x14,x15,x16,Linterp_call_lazy
  adr x16,Lwasm_call
  cmp x15,x16
  b.NE Linterp_call_generic
  mov x16,sp
  add x16,x16,CALL_BUDGET
  cmp x16,BP
  b.LO Linterp_call_generic
  interp_save
  ldr F,[x13,32]
  ldr E,[x14,WASM_PLAIN]
  cbz E,3f
  // Numbers need no root, frame or conversion routine.
  ldr C,[x14,ARITY]
  cmp x10,C
  b.LO Linterp_call_generic
  ldr H,[F,VmNext]
  ldr x16,[F,AtStackLimit]
  cmp H,x16
  b.HI Linterp_call_generic
  stp x10,x11,[sp,-32]!
  stp F,x14,[sp,16]
  mov G,x11
  blr E
  cbz A,4f
  ldp A,x14,[sp,16]
  ldr B,[x14,WASM_ENTRY]
  // As VmCaller expects them
  stp BP,J,[sp,-16]!
  stp K,P,[sp,-16]!
  mov C,sp
  str C,[A,VmCaller]
  bl ext(js_wasm_call)
  ldp F,x14,[sp,48]
  add sp,sp,64
  cbnz A,5f
  ldr B,[F,VmNext]
  ldr x15,[x14,WASM_RESULT]
  cbz x15,2f
  cmp x15,0x7f
  b.EQ 1f
  sub x9,x15,0x7c
  cmp x9,1
  b.HI 7f
  ldr d0,[B]
  cmp x15,0x7c
  b.EQ 6f
  fcvt d0,s0
6:
  // A NaN of the guest could look like a tagged value.
  mov x9,NaNValue
  fcmp d0,d0
  fmov A,d0
  csel A,A,x9,VC
  b Linterp_native_result
1:
  ldr w9,[B]
  scvtf d0,w9
  fmov A,d0
  b Linterp_native_result
2:
  mov A,JS_TAG
  b Linterp_native_result
7:
  ldr A,[B]
  mov B,x15
  mov D,F
  bl Lwasm_result
  b Linterp_native_result
4:
  ldp x10,x11,[sp],32
  b Linterp_call_generic
5:
  mov A,F
  b Lwasm_thrown
3:
  stp x10,x11,[sp,-16]!
  mov A,x10
  mov D,x11
  mov E,x14
  bl Lwasm_fast_call
  ldp x10,x11,[sp],16
  cbz B,Linterp_call_generic
  b Linterp_native_result

// Change the outgoing frame of a bound function into a call of its target.
// In: x10 = argc, x11 = callee frame, x14 = descriptor
// Out: x10 = argc, x12 = target, both also in the frame
// Clobbers: x0-x5, x15
Linterp_bind_frame:
  ldr x15,[x14,80]
  add x0,x10,x15
  cmp x0,255
  b.HI Linterp_call_generic
  sub x1,x11,x0,lsl 3
  and x1,x1,-16
  add x2,x1,STACK_BUDGET
  cmp x2,BP
  b.LO Linterp_call_generic
  mov x2,sp
  cmp x1,x2
  csel x1,x1,x2,LO
  mov sp,x1
  // The last argument has the lowest address. Move it first.
  sub x1,x11,x10,lsl 3
  sub x2,x1,x15,lsl 3
  cbz x15,3f
1:
  cmp x1,x11
  b.HS 2f
  ldr x3,[x1],8
  str x3,[x2],8
  b 1b
2:
  add x1,x14,BOUND_ARGS
  mov x2,x11
21:
  ldr x3,[x1],8
  str x3,[x2,-8]!
  subs x15,x15,1
  b.NE 21b
3:
  mov x10,x0
  ldp x12,x0,[x14,64]
  stp x0,x12,[x11,FRAME_THIS]
  ret

// From machine code: x9 = register of the function, x10 = register of this.
Linterp_jit_spread_call:
  ldr x12,[K,x9,lsl 3]
  ldr x13,[K,x10,lsl 3]
  adr x15,Ldispatch
// Call or construct with a private dense array of arguments.
// In: x12 = function, x13 = this, x15 = Ldispatch or Lconstruct,
//     ACC = array, INTERP_PC
// Out: ACC = x0 = result
// Clobbers: every register not preserved. Preserves: P, K, J, S, x24-x29
Linterp_spread_call:
  eor x3,ACC,ARRAY_TAG
  ldr x10,[x3,ARR_LENGTH]
  cmp x10,ARRAY_CALL_MAX
  b.HI 1f
  adr x14,Ldispatch
  cmp x15,x14
  b.NE 1f
  // A short array goes to a local closure without a native frame.
  eor x9,x12,FUNCTION_TAG
  sub x14,x9,S
  cmp x14,x24
  b.HS 1f
  ldr x9,[x9,8]
  ldr x9,[x9,ENTRY_PC]
  adr x16,Linterp_enter
  cmp x9,x16
  b.NE 1f
  str x30,[sp,-16]!
  mov x0,x13
  bl Linterp_call_array
  mov x0,ACC
  ldr x30,[sp],16
  ret
1:
  stp PC,x30,[sp,-16]!
  mov PC,sp
  ldr x14,[x3,ARR_ELEMENTS]
  sub x9,sp,x10,lsl 4
  add x9,x9,STACK_BUDGET
  cmp x9,BP
  b.LO Lthrow_stack
  mov x0,x10
  stp x12,x13,[sp,-16]!
  cbz x10,3f
2:
  ldr x11,[x14],8
  stp x11,x11,[sp,-16]!
  subs x10,x10,1
  b.NE 2b
3:
  mov x1,sp
  blr x15
  mov sp,PC
  mov ACC,x0
  ldp PC,x30,[sp],16
  ret

// Append an iterable to a private array, which is undefined before the first
// one. A plain array is then copied into an array of the exact size.
// In: x9 = register of the private array, ACC = iterable, INTERP_PC
// Out: ACC = x0 = private array
// Clobbers: every register not preserved. Preserves: P, K, J, S, x24-x29
Linterp_spread_append:
  stp x30,x9,[sp,-48]!
  ldr x1,[K,x9,lsl 3]
  cmp x1,JS_TAG
  b.NE 1f
  mov x16,ACC
  add x17,sp,16
  bl Linterp_jit_iter_open
  b.NE 1f
  add B,sp,16
  bl Ldestructure_collect
  b 2f
1:
  ldr x9,[sp,8]
  ldr x1,[K,x9,lsl 3]
  mov A,ACC
  bl Lspread_append
2:
  ldr x30,[sp],48
  mov ACC,x0
  ret

// A remainder has no form for other values than numbers.
// x0 = left, acc = right
Linterp_mod_slow:
  big_test x0,x9
  b.NE 1f
  sub x15,PC,4
  bl Linterp_saw_bigint
1:
  mov x2,37
  b Linterp_binary_slow
// The same when the operator gets the form for other values than numbers.
Linterp_binary_first:
  big_test x0,x9
  b.NE Linterp_binary_slow
  big_test ACC,x9
  b.NE Linterp_binary_slow
  sub x15,PC,4
  bl Linterp_saw_bigint
// x0 = left, acc = right, x2 = operator.
Linterp_binary_slow:
  interp_save
  mov x1,x0
  mov x0,ACC
  bl Lbinary
  mov ACC,x0
  interp_next
.macro interp_slow name,token,any
Linterp_slow_\name:
  mov w9,\any
  sturh w9,[PC,-4]
  mov x2,\token
  b Linterp_binary_first
.endm
interp_slow BitOr,124,OP_BitOrAny
interp_slow BitAnd,38,OP_BitAndAny
interp_slow BitXor,94,OP_BitXorAny
interp_slow Shl,168,OP_ShlAny
interp_slow Sar,169,OP_SarAny
interp_slow Shr,170,OP_ShrAny
Linterp_slow_TestLt:
  mov w9,OP_TestLtAny
  sturh w9,[PC,-4]
  mov x2,60
  b Linterp_binary_first
Linterp_slow_TestGt:
  mov w9,OP_TestGtAny
  sturh w9,[PC,-4]
  mov x2,62
  b Linterp_binary_first
Linterp_slow_TestLe:
  mov w9,OP_TestLeAny
  sturh w9,[PC,-4]
  mov x2,165
  b Linterp_binary_first
Linterp_slow_TestGe:
  mov w9,OP_TestGeAny
  sturh w9,[PC,-4]
  mov x2,166
  b Linterp_binary_first
Linterp_slow_TestEq:
  mov w9,OP_TestEqAny
  sturh w9,[PC,-4]
  mov x2,161
  b Linterp_binary_first
Linterp_slow_TestNe:
  mov w9,OP_TestNeAny
  sturh w9,[PC,-4]
  mov x2,162
  b Linterp_binary_first
Linterp_slow_TestSeq:
  mov w9,OP_TestSeqAny
  sturh w9,[PC,-4]
  mov x2,163
  b Linterp_binary_first
Linterp_slow_TestSne:
  mov w9,OP_TestSneAny
  sturh w9,[PC,-4]
  mov x2,164
  b Linterp_binary_first
// acc = operator C on acc.
Linterp_unary:
  cmp C,Typeof
  b.EQ Linterp_typeof
  interp_save
  big_test ACC,x9
  b.EQ 2f
1:
  mov A,ACC
  bl Lunary_code
  mov ACC,A
  interp_next
2:
  // Only ~ is an operand of OP_Unary here, the others are opcodes.
  sub x15,PC,2
  sub x9,PC,4
  cmp C,126
  csel x15,x9,x15,EQ
  bl Linterp_saw_bigint
  b 1b
Linterp_typeof:
  mov x16,ACC
  bl Linterp_jit_typeof
  mov ACC,x16
  interp_next

// In: x0 = constant index of a closure, PC = depth and slot
// Out: x11 = its context, x9 = depth, x10 = slot, PC behind them
// Clobbers: x0. Preserves: all others
Linterp_outer_context:
  ldr x11,[K,FRAME_CONSTS]
  ldr x11,[x11,x0,lsl 3]
  and x11,x11,0xffffffffffff
  ldr x11,[x11,32]
  ldrh w9,[PC],2
  ldrh w10,[PC],2
  ret

// Both tiers call this without saving registers.
// In: x16 = value
// Out: x17 = TYPE_*
// Clobbers: x30 and flags. Preserves: x16 and all others
Linterp_jit_type:
  cmp x16,JS_TAG
  b.LO 2f
  stp x0,x1,[sp,-32]!
  lsr x0,x16,48
  mov x1,StrTag>>48&65535
  sub x0,x0,x1
  adr x1,Linterp_tag_types
  cmp x0,(FnTag-StrTag)>>48
  b.HI 3f
  ldrb w17,[x1,x0]
  cmp x0,(ObjTag-StrTag)>>48
  b.EQ 4f
1:
  ldp x0,x1,[sp],32
  ret
2:
  mov x17,TYPE_NUMBER
  ret
4:
  // Function.prototype is callable and document.all is undefined.
  and x0,x16,0xffffffffffff
  ldr x0,[x0,OBJ_KIND]
  cmp x0,FnPrototype
  mov x1,HostDDA
  ccmp x0,x1,4,NE
  b.NE 1b
3:
  stp x8,x30,[sp,16]
  mov A,x16
  bl Ltype_index
  mov x17,B
  ldp x8,x30,[sp,16]
  b 1b
Linterp_tag_types:
  // Strings, arrays, errors, objects, boxes and functions.
  .byte TYPE_STRING,TYPE_OBJECT,TYPE_OBJECT,TYPE_OBJECT,TYPE_OBJECT,TYPE_FUNCTION
.p2align 2
// In: x16 = value
// Out: x16 = tagged name
// Clobbers: x17, x30 and flags. Preserves: all others
Linterp_jit_typeof:
  str x30,[sp,-16]!
  bl Linterp_jit_type
  ldr x30,[sp],16
  mov x16,StrTag
  orr x17,x16,x17,lsl TEXT_ROW_SHIFT
  adr x16,Ltype_names
  add x16,x16,x17
  ret

Linterp_inc_slow:
  mov C,Inc
  b Linterp_unary
Linterp_dec_slow:
  mov C,Dec
  b Linterp_unary
Linterp_not_slow:
  mov A,ACC
  bl Lis_truthy
  eor x9,A,1
  add x9,x9,2
  add ACC,JS_TAG,x9
  interp_next
Linterp_jump_true_slow:
  mov A,ACC
  bl Lis_truthy
  cbz A,1f
  ldursw x11,[PC,-4]
  add PC,PC,x11,lsl 1
1:
  interp_next
Linterp_jump_false_slow:
  mov A,ACC
  bl Lis_truthy
  cbnz A,1f
  ldursw x11,[PC,-4]
  add PC,PC,x11,lsl 1
1:
  interp_next

// The instruction after a prefix takes its operand from the prefix.
Linterp_wide:
  ldr w10,[PC],4
  ldrh w9,[PC],2
  cmp w9,OP_Ldar
  b.EQ 1f
  cmp w9,OP_CreateArguments
  b.EQ 2f
  cmp w9,OP_RestArgs
  b.EQ 7f
  cmp w9,OP_LdaContext
  b.LO 6f
  cmp w9,OP_PushContext
  b.LO 3f
  b.EQ 4f
  cmp w9,OP_ResetIteration
  b.EQ 5f
  sub w0,w9,OP_LdaCell
  mov C,x10
  cmp w0,OP_StaCell-OP_LdaCell
  b.LS Linterp_cell_slot
  b 6f
1:
  add PC,PC,2
  mvn x10,x10
  ldr ACC,[K,x10,lsl 3]
  interp_next
7:
  add PC,PC,2
  mvn x9,x10
  b Linterp_rest_args
2:
  mov w0,w10
  ldr w1,[PC],4
  b Linterp_create_arguments_wide
3:
  cmp w9,OP_StaContext
  ldrh w9,[PC],4
  b.EQ Linterp_store_context
  b Linterp_load_context
4:
  add PC,PC,2
  mov w0,w10
  b Linterp_push_context
5:
  interp_save
  lsr w8,w10,31
  and x0,x10,0x7fffffff
  ldr w1,[PC]
  b Linterp_reset_slot
6:
  ldr x11,[K,FRAME_CONSTS]
  ldr A,[x11,x10,lsl 3]
  cmp w9,OP_EvalVar
  b.EQ 7f
  add PC,PC,2
  cmp w9,OP_StaLate
  b.LO Linterp_load_late
  b.EQ Linterp_store_late
  cmp w9,OP_RegExp
  b.EQ Linterp_new_regexp
  // A direct eval reads the prefix itself.
  sub PC,PC,4
  interp_next
7:
  interp_save
  mov F,A
  b Linterp_eval_record

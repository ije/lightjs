// Bytecode interpreter. K (x20) is the frame, x21 the bytecode pc and
// x23 the accumulator. Each handler has a 128-byte slot at Linterp_ops, so the
// opcode is the handler's slot number. Longer handlers branch out.
// interp_next leaves PC at the operands (opcode at PC-2).
// Values live in frame memory or in x23 across calls: the collector scans
// the stack and the registers saved by the allocator, not x9-x17.
#define PC x21
#define ACC x23
// Enter machine code of the function in the frame K. All such code wants the
// bottom of the frame in x21.
// Clobbers: x10
.macro enter_code code
  ldr x10,[K,FRAME_CONSTS]
  ldr x10,[x10,CODE_HDR_DESC]
  ldr x10,[x10,FNDESC_FRAME]
  sub PC,K,x10
  br \code
.endm

.macro interp_next
  ldrh w9,[PC],2
  adr x10,Linterp_ops
  add x10,x10,x9,lsl INTERP_SLOT_SHIFT
  br x10
.endm
.set Linterp_seq,0
.macro interp_op name,number
  .if (\number) != Linterp_seq
  .error "opcode order"
  .endif
  .set Linterp_seq,Linterp_seq+1
  .p2align INTERP_SLOT_SHIFT
Linterp_op_\name:
.endm
// r: load a register operand. The operand is a slot relative to K.
.macro interp_reg dst
  ldrsh x9,[PC],2
  ldr \dst,[K,x9,lsl 3]
.endm
// Find the entry of an object's private record. The receiver, name and offset
// are live again on a miss.
// Out: x3 = entry. Clobbers: x1, x2, x4 and flags
// Store the bytecode PC for an exception from a callee. Machine code that runs
// one instruction in the interpreter has a copy of it and stores its own PC.
.macro interp_throw_pc pc,tmp,tmp2
  ldr \tmp,[K,FRAME_CONSTS]
  ldr \tmp,[\tmp,CODE_HDR_DESC]
  ldr \tmp2,[\tmp,FNDESC_CODE]
  ldr \tmp,[\tmp,FNDESC_CODE_END]
  cmp \pc,\tmp2
  ccmp \pc,\tmp,2,HS
  b.HI .+8
  str \pc,[K,FRAME_BCP]
.endm
.macro private_entry receiver,name,offset,miss
  eor x1,\receiver,OBJECT_TAG
  sub x2,x1,S
  cmp x2,x24
  b.HS \miss
  ldr x3,[x1,NONEXT]
  tbz x3,63,\miss
  and x3,x3,0xfffffffffff8
  ldr x4,[x3,PRIVATE_USED]
  cmp \offset,x4
  b.HS \miss
  add x3,x3,\offset
  ldr x4,[x3]
  cmp x4,\name
  b.NE \miss
.endm
// Test a private site with one layout. The name is live again on a miss.
// In: x0 = receiver. Out: x1 = raw receiver, x5 = offset of the field.
// Clobbers: x2-x4 and flags
.macro private_field name,miss
  ldur x3,[PC,PRIVATE_SITE_KIND]
  ldur x4,[PC,PRIVATE_SITE_NAME]
  eor x1,x0,OBJECT_TAG
  sub x2,x1,S
  cmp x2,x24
  b.HS \miss
  ldr x2,[x1,OBJ_KIND]
  cmp x2,x3
  ccmp x4,\name,0,EQ
  b.NE \miss
  ldr w5,[PC,PRIVATE_SITE_OFFSET]
.endm
// Compare the name at the offset of the site in the layout of raw object x1.
// name = raw name. Out: x5 = offset. Clobbers: x3, x4 and flags
.macro private_layout name,miss
  ldr x3,[x1,OBJ_KIND]
  lsr x4,x3,48
  cmp x4,SHAPE_KIND
  b.NE \miss
  and x3,x3,0xffffffffffff
  ldr w5,[PC,PRIVATE_SITE_OFFSET]
  ldr x4,[x3]
  add x3,x3,x5
  sub x5,x5,OBJ_HEADER
  cmp x5,x4
  b.HS \miss
  ldur x4,[x3,8-OBJ_HEADER]
  add x5,x5,OBJ_HEADER
  sub x4,x4,\name
  cmp x4,PRIVATE_TEXT
  b.NE \miss
.endm
// Zeroed memory for what the instruction at PC learns. Machine code passes the
// instruction of an inlined function with the frame of another one.
.macro interp_pool dst,size,t1,fail
  function_record \dst,\size,\t1,PC,\fail
.endm
// The same for the holder of the address: see Lfunction_record.
.macro function_record dst,size,t1,owner,fail
  mov \t1,\size
  stp \t1,\owner,[sp,-32]!
  str x30,[sp,16]
  bl Lfunction_record
  ldr x30,[sp,16]
  ldr \dst,[sp],32
  cbz \dst,\fail
.endm
// Before a call that can throw.
.macro interp_save
  str PC,[S,INTERP_PC]
.endm
.macro interp_const dst
  ldrh w9,[PC],2
  ldr x10,[K,FRAME_CONSTS]
  ldr \dst,[x10,x9,lsl 3]
.endm
.macro interp_bool cond
  cset w9,\cond
  add x9,x9,2
  add ACC,JS_TAG,x9
.endm

// Run the prelude before the script's global declarations.
wasm_entry js_interp_start
Linterp_main:
  ldr x9,[S,PRELUDE_DESC]
  cbz x9,1f
  entry
  mov A,0
  bl Linterp_run
  bl Lscript_globals
  take(R,x30)
1:
  ldr x9,[S,SCRIPT_DESC]
  mov A,0
  b Linterp_run
// Entry of every bytecode function. Ldispatch built K with the receiver
// and the callee. A = argc and D = the callee pair, with argument i at
// [D-16-16i].
// Direct calls must use Ldispatch to reject class constructors.
Linterp_class_enter:
  ldr x12,[K,SELF]
  and x9,x12,0xffffffffffff
  ldr x9,[x9,8]
  ldr x10,[x9,FLAGS]
  tst x10,FUSED_TARGET
  b.EQ Linterp_run
  ldr x10,[x9,FRAME_SIZE]
  add x10,K,x10
  ldur x10,[x10,-16]
  cmp x10,x12
  b.EQ Linterp_run
  ldr x9,[x9,FNDESC_FUSED]
  b Linterp_run
Linterp_enter:
  ldr x9,[K,SELF]
  and x9,x9,0xffffffffffff
  ldr x9,[x9,8]
Linterp_run:
  ldp x12,x13,[K,PARENT]
  ldr C,[K,SELF]
// In: x9 = descriptor, x12 = parent, x13 = receiver, C = callee,
//     A = argument count, D = callee pair
// Out: A = result
// Clobbers: B-H, T, x9-x17
// Preserves: P, K, J, S, R
Linterp_invoke:
  ldr x15,[x9,FNDESC_FRAME]
  // The frame also holds the arguments past the parameters.
  lsl x10,A,3
  add x10,x10,15
  and x10,x10,-16
  cmp x10,x15
  csel x15,x10,x15,HI
  sub x10,sp,x15
  sub x10,x10,256
  add x10,x10,STACK_BUDGET
  cmp x10,BP
  b.LO Lthrow_stack
  ldr w10,[S,INTERRUPT]
  cbnz w10,Linterp_stop
  stp R,x30,[sp,-16]!
  stp K,J,[sp,-16]!
  ldr x10,[S,INTERP_TOP]
  ldr x11,[S,INTERP_PC]
  stp x10,x11,[sp,-16]!
  // An exception from a helper or a callee comes back to Linterp_caught.
  stp P,J,[sp,-16]!
  stp K,R,[sp,-16]!
  ldr x10,[S,HANDLER]
  adr x11,Linterp_caught
  stp x10,x11,[sp,-16]!
  mov x10,sp
  str x10,[S,HANDLER]
  sub x17,sp,80
  sub x10,x17,x15
  mov sp,x10
  ldr x14,[x9,FNDESC_NPARAMS]
  ldr x16,[x9,FNDESC_CONSTS]
  stp x12,x13,[x17,FRAME_CONTEXT]
  stp C,xzr,[x17,FRAME_CALLEE]
  stp xzr,K,[x17,FRAME_RETURN]
  str A,[x17,FRAME_ARGC]
  str x16,[x17,FRAME_CONSTS]
  mov x11,D
  mov x12,x17
  mov x13,A
1:
  cbz x13,2f
  ldr x16,[x11,-16]!
  str x16,[x12,-8]!
  sub x13,x13,1
  b 1b
2:
  // Missing parameters are undefined.
  cmp A,x14
  b.HS 2f
  str JS_TAG,[x12,-8]!
  add A,A,1
  b 2b
2:
  str x10,[x17,FRAME_SP]
  mov K,x17
  str K,[S,INTERP_TOP]
  mov x14,x9
  b Linterp_jit_enter
// Return to native code with the result in the accumulator.
Linterp_leave:
  // A function retaining its arguments can have moved its register frame.
  ldr x9,[S,HANDLER]
  mov sp,x9
  ldp x10,x11,[sp],16
  str x10,[S,HANDLER]
  add sp,sp,32
  ldp x10,x11,[sp],16
  str x10,[S,INTERP_TOP]
  str x11,[S,INTERP_PC]
  mov A,ACC
  ldp K,J,[sp],16
  ldp R,x30,[sp],16
  ret
// Lraise popped this entry's record and restored K, R, P and J. A = the
// exception. Look for a try range around the pc of each frame of this
// entry, innermost first. The innermost pc is INTERP_PC, saved before the
// call that threw. A caller's pc is its callee's return pc.
// In: A = thrown value, T = status, D = the record, which stays in HANDLER.
//     sp is below the frames.
wasm_entry js_op_caught
Linterp_caught:
  ldp K,R,[D,16]
  ldp P,J,[D,32]
  ldr w9,[S,INTERRUPT]
  cbnz w9,Linterp_caught_rethrow
  ldr x11,[S,INTERP_TOP]
  ldr x12,[S,INTERP_PC]
  mov C,0
Linterp_caught_frame:
  ldr x13,[x11,FRAME_CONSTS]
  // The dispatch frame of a derived constructor has no code.
  cbz x13,Linterp_caught_caller
  ldp x14,x15,[x13,CODE_HDR_CODE]
  cbz x15,Linterp_caught_caller
  // A native return address or the copied operands of JitResume point
  // into machine code. Use the bytecode PC saved by that frame instead.
  ldr x16,[x13,CODE_HDR_DESC]
  ldr x16,[x16,FNDESC_CODE_END]
  cmp x12,x14
  ccmp x12,x16,2,HS
  b.LS Linterp_caught_offset
  ldr x12,[x11,FRAME_BCP]
Linterp_caught_offset:
  sub x12,x12,x14
Linterp_caught_range:
  ldp w16,w17,[x15,RANGE_START]
  cmn w16,1
  b.EQ Linterp_caught_caller
  cmp x12,x16
  b.LS Linterp_caught_next
  cmp x12,x17
  b.HI Linterp_caught_next
  ldr w16,[x15,RANGE_HANDLER]
  add PC,x14,x16
  mov K,x11
  // An optimized caller keeps spills below its register frame while
  // waiting for a return. Discard them when entering the interpreter.
  ldr x9,[K,FRAME_ARGC]
  add x9,x9,1
  and x9,x9,-2
  lsl x9,x9,3
  ldr x10,[x13,CODE_HDR_DESC]
  ldr x10,[x10,FNDESC_FRAME]
  cmp x9,x10
  csel x9,x9,x10,HI
  sub x9,K,x9
  str x9,[K,FRAME_SP]
  mov sp,x9
  str K,[S,INTERP_TOP]
  // The frames of callees overlap the register window of this frame.
  add x10,C,FRAME_BYTES
  cmp C,0
  csel C,x9,x10,EQ
  clear_unwound
  mov ACC,A
  interp_next
Linterp_caught_next:
  add x15,x15,RANGE_SIZE
  b Linterp_caught_range
Linterp_caught_caller:
  ldr x12,[x11,FRAME_RETURN]
  cbz x12,Linterp_caught_rethrow
  mov C,x11
  ldr x11,[x11,FRAME_CALLER]
  b Linterp_caught_frame
Linterp_caught_rethrow:
  // No catch here. Pass the original host status in x8 to the next entry.
  mov sp,D
  ldp x10,x9,[sp],16
  str x10,[S,HANDLER]
  add sp,sp,32
  ldp x10,x9,[sp],16
  str x10,[S,INTERP_TOP]
  str x9,[S,INTERP_PC]
  ldp K,J,[sp],16
  ldp R,x30,[sp],16
  b Lraise_status

#include "interp_ops_core_arm64.inc"
#include "interp_ops_access_arm64.inc"
#include "interp_ops_specialized_arm64.inc"
#include "interp_ops_objects_arm64.inc"
#include "interp_slow_arm64.inc"
#include "interp_call_arm64.inc"
#include "interp_native_arm64.inc"
#include "native_quick_arm64.inc"
#include "interp_new_arm64.inc"
#include "interp_super_arm64.inc"
#include "interp_elements_arm64.inc"
#include "interp_get_arm64.inc"
#include "interp_exit_arm64.inc"
#include "interp_set_arm64.inc"
#include "interp_private_arm64.inc"
#include "interp_eval_arm64.inc"
#include "interp_context.inc"
#include "interp_class.inc"
#include "interp_eval.inc"
#include "interp_debug.inc"

// A strict write that did nothing.
// A strict store failed. The bytecode has its receiver and key.
Linterp_named_failed:
  sub PC,PC,IC_SET
  interp_reg C
  interp_const B
  add PC,PC,IC_SET-4
  b Lthrow_denied
Linterp_keyed_failed:
  sub PC,PC,4
  interp_reg C
  interp_reg B
  b Lthrow_denied

#include "interp_args_arm64.inc"
wasm_entry js_interp_end

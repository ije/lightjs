// x22 output cursor, w23 stack height including locals, x24 slot types,
// x25 innermost control frame, w26 opcode, x27-x28 scratch, x14 bounds trap.

// template loads the instruction into w16. emit also advances x22 by
// four bytes. Both preserve the other compiler registers and flags.
.macro template inst:vararg
  ldr w16, 980f
  b 981f
980: \inst
981:
.endm
.macro emit inst:vararg
  template \inst
  str w16, [x22], #4
.endm
.macro trap
  emit mov w1, #0
  emit br x20
.endm
// Conditional branches reach up to 1 MiB back from the current instruction.
.macro branch_back target, fallback
  sub x1, \target, x22
  cmn x1, #256, lsl #12
  b.lo \fallback
  lsr w1, w1, #2
  bfi w16, w1, #5, #19
  str w16, [x22], #4
.endm

// w15 is the first slot held in registers: integers in x3..x17, floats and
// vectors in v16..v30. Other slots use the value stack.
.set SlotRegs, 15
.macro load_slot dest, slot, tmp
  sub w17, \slot, w15
  cmp w17, #SlotRegs
  b.hs 982f
  add \dest, w17, #3
  b 983f
982:
  template ldr x0, [x19]
  orr w16, w16, #\tmp
  mov w17, \slot
  bl Lslot_mem
  mov \dest, #\tmp
983:
.endm
.macro save_slot slot, src
  sub w17, \slot, w15
  cmp w17, #SlotRegs
  b.hs 984f
  template mov x0, x0
  add w17, w17, #3
  orr w16, w16, \src, lsl #16
  orr w16, w16, w17
  str w16, [x22], #4
  b 985f
984:
  template str x0, [x19]
  orr w16, w16, \src
  mov w17, \slot
  bl Lslot_mem
985:
.endm
.macro space_check
  ldr x16, [x21, #WritableEnd]
  cmp x22, x16
  b.hs Llimit
.endm

// x6 = function record, x19..x20 = body, x21 = module, x22 = code.
// Lop consumes the body. Lend returns to Lbody_end with x22 advanced.
Lcompile:
  mov x28, x6
  space_check
  ldr x11, [x28, #FuncCalls]
  add x24, x21, #VmSlots
  mov x25, #VmBlocks
  add x25, x21, x25
  ldr x1, [x28, #FuncType]
  ldp x2, x3, [x1, #16]
  stp x2, x3, [x25, #FrameResult]
  ldr w6, [x1, #8]
  ldr x7, [x1]
  add x8, x21, #LocalSlots
  mov w23, #0
  mov w9, #0
  cbz w6, 2f
1:
  ldr w0, [x7], #4
  tbz w0, #7, 3f
  add x1, x21, #InitFlags
  strb w0, [x1, x23]         // Parameters are initialized by the caller.
3:
  strh w23, [x8, x9, lsl #1]
  add w9, w9, #1
  bl Lpush
  subs w6, w6, #1
  b.ne 1b
2:
  bounded
  mov w27, w0
  cbz w27, 5f
3:
  bl Lu32
  mov w6, w0
  bl Lnumeric
  cbz w6, 4f
6:
  tbz w0, #7, 7f
  add x1, x21, #InitFlags
  strb wzr, [x1, x23]
7:
  strh w23, [x8, x9, lsl #1]
  add w9, w9, #1
  bl Lpush
  subs w6, w6, #1
  b.ne 6b
4:
  subs w27, w27, #1
  b.ne 3b
5:
  mov w0, #MaxLocals
  cmp w9, w0
  b.hi Llimit
  str w9, [x21, #Locals]
  str wzr, [x21, #InitCount]
  stp w23, wzr, [x25, #FrameHeight]
  str xzr, [x25, #FrameKind]
  stp xzr, xzr, [x25, #FrameJumps]
  // Reserve three operand registers. In larger frames the parameters
  // stay in place and all registers hold operands.
  mov w6, w23
  cmp w23, #SlotRegs-3
  csel w15, w23, wzr, hi
  ldr x1, [x28, #FuncType]
  ldr w23, [x1, #12]
  // Direct calls pass up to 12 parameter slots in registers. The memory entry
  // at FuncEntry serves other callers. x1 is the incoming frame.
  mov x10, x22
  mov w8, #1 << 5
  cbnz w15, 1f
  mov w9, #0x400000
  bl Lmove_window
  mov x10, x22
  bl Lentry_check
  b 2f
1:
  bl Lentry_check
  cbz w23, 2f
  cmp w23, #SlotRegs-3
  b.hi 2f
  mov w15, #0
  mov w9, #0
  bl Lmove_window
  mov w15, w6
  mov x0, x22
  str wzr, [x22], #4
  str x22, [x28, #FuncEntry]
  bl Lentry_check
  bl Lpatch
2:
  ldr x0, [x28, #FuncEntry]
  sub x0, x10, x0
  stp w15, w0, [x28, #FuncWindow]
  mov x0, x11
  mov x9, x22
  mov x22, x10
  mov w3, #0x94000000
  bl Lpatch_chain
  mov x22, x9
  emit stp x19, x30, [sp, #-16]!
  emit mov x19, x1
  // Forward tails pass up to 12 slots in registers before locals are known.
  // Only a large frame needs to move these parameters back to the stack.
  ldr x0, [x28, #FuncTails]
  cbz x0, 3f
  cbz w15, 2f
  cbz w23, 2f
  cmp w23, #SlotRegs-3
  b.hi 2f
  mov x10, x22
  str wzr, [x22], #4
  bl Lpatch
  mov w15, #0
  bl Lspill
  mov w15, w6
  mov x0, x10
2:
  bl Lpatch
3:
  str x22, [x28, #FuncTailEntry]
  mov w5, #31                // xzr
1:
  cmp w23, w6
  b.hs Lop
  cmp w23, #32
  b.hs Lzero_local_range
  ldr w1, [x24, x23, lsl #2]
  sub w2, w1, #V128
  cmp w2, #2
  b.hi 3f
  sub w2, w23, w15
  cmp w2, #SlotRegs
  b.hs 3f
  template movi v16.16b, #0
  orr w16, w16, w2
  str w16, [x22], #4
  add w23, w23, #1
  cmp w1, #V128
  cinc w23, w23, eq
  b 1b
3:
  save_slot w23, w5
  add w23, w23, #1
  b 1b
Lzero_local_range:
  template movz w0, #0
  orr w16, w16, w6, lsl #5
  str w16, [x22], #4
  emit sub w0, w0, #1
  emit str xzr, [x19, x0, lsl #3]
  template cmp w0, #0
  orr w16, w16, w23, lsl #10
  str w16, [x22], #4
  emit b.hi .-12
  mov w23, w6

Lop:
  mov w27, #-1               // No local.tee immediately before this opcode.
Lnext_op:
  space_check
  byte w26
  cmp w26, #OpReturnCallRef
  b.ls Lcontrol
  cmp w26, #OpDrop
  b.lo Lunsupported
  cmp w26, #OpSelectTyped
  b.ls Lselect
  cmp w26, #OpTryTable
  b.eq Lblock
  cmp w26, #OpLocalGet
  b.lo Lbad
  cmp w26, #OpLocalTee
  b.ls Llocal
  cmp w26, #OpGlobalSet
  b.ls Lglobal
  cmp w26, #OpTableSet
  b.ls Lcore_op
  cmp w26, #OpI32Load
  b.lo Lunsupported
  cmp w26, #OpMemoryGrow
  b.ls Lmemory_op
  cmp w26, #OpF64Const
  b.ls Lconst
  b Lnumeric_op

#include "wasm_stack_arm64.inc"
#include "wasm_values_arm64.inc"
#include "wasm_control_arm64.inc"
#include "wasm_loop_arm64.inc"
#include "wasm_calls_arm64.inc"
#include "wasm_memory_arm64.inc"
#include "wasm_new_arm64.inc"

Lcore_op:
  mov w28, w23
  ldr w1, [x25, #FrameHeight]
  ldr w2, [x25, #FrameUnreachable]
  stp w1, w2, [x21, #RefBase]
  mov w0, w26
  b Lref_compile
// Store the operands, which end at slot w28.
Lref_spill:
  mov x11, x30
  mov w6, w23
  mov w23, w28
  bl Lspill
  mov w23, w6
  ret x11
Lref_emit:
  bl Lref_spill
  ldr w26, [x21, #RefOpcode]
  ldr x27, [x21, #RefImm]
  ldr w28, [x21, #RefResult]
  b Lhelper_result

// Emit a call of the runtime for the instruction in RefOpcode.
// Clobbers: x0, x1, x8, x16, w26, x27
Lref_call:
  frame_addr x0
  ldr w26, [x21, #RefOpcode]
  ldr x27, [x21, #RefImm]
  template movz w1, #0
  orr w16, w16, w26, lsl #5
  str w16, [x22], #4
  emit_offset 2
  emit blr x20
  ret

// The type check has popped the operand into slot w23.
Lemit_is_null:
  mov w6, #0                 // i64.eqz
  mov w7, #126
  b Lcompare_popped

// The index of type w0 is in slot w23.
Lemit_table_get:
  mov w13, w0
  load_slot w5, w23, 1
  ldr w0, [x21, #RefImm]
  bl Ltable_bounds
  cbnz w1, Lref_emit
  emit b.hi .+12
  trap
  emit ldr x0, [x0, #TableData]
  bl Ltable_load
  str w16, [x22], #4
  ldr w28, [x21, #RefResult]
  b Lsave_x0

// Access a struct field or array element that is not a vector, or read an array
// length. The object is in slot w23, then an index, then a value to store.
Lemit_access:
  ldr w26, [x21, #RefOpcode]
  ldr w28, [x21, #RefResult]
  load_slot w5, w23, 1
  ldr w0, [x21, #RefObject]
  tbnz w0, #7, 1f
  template cbnz x0, .+12
  orr w16, w16, w5
  str w16, [x22], #4
  trap
1:
  bl Lneeds_barrier
  cset w13, ne
  cmp w26, #RtStructSet
  ccmp w13, #1, #0, eq
  b.ne 8f
  bl Lemit_barrier
8:
  template ldr w0, [x0, #GcLength]
  orr w16, w16, w5, lsl #5
  cmp w26, #RtArrayLen
  b.eq Lslot_result
  // x7 collects a load or store with an unsigned offset. w12 is its kind.
  ldr w6, [x21, #RefField]
  bl Lelement_shift
  mov w7, #0x39000000
  orr w7, w7, w3, lsl #30
  add w8, w23, #1
  sub w12, w26, #RtArrayGet
  cmp w26, #RtArrayGet
  b.hs 2f
  sub w12, w26, #RtStructGet
  ldrh w27, [x21, #RefImm+6]
  lsl w27, w27, #3
  add w27, w27, #16
  lsr w1, w27, #12
  cbz w1, 3f
  template add x0, x0, #0, lsl #12
  orr w16, w16, w5, lsl #5
  orr w16, w16, w1, lsl #10
  str w16, [x22], #4
  and w27, w27, #4095
  mov w5, #0
  b 3f
2:
  load_slot w4, w8, 2
  cmp w26, #RtArraySet
  ccmp w13, #1, #0, eq
  b.ne 9f
  // The bound is 0 for an old array. Remember it and compare with the length then.
  mov w1, #GcOpen
  bl Lemit_index_check
  mov x9, x22
  str wzr, [x22], #4
  bl Lemit_barrier
9:
  mov w1, #GcLength
  bl Lemit_index_check
  emit b.lo .+12
  trap
  cmp w26, #RtArraySet
  ccmp w13, #1, #0, eq
  b.ne 9f
  sub x0, x22, x9
  template b.lo .
  orr w16, w16, w0, lsl #3
  str w16, [x9]
9:
  template add x0, x0, w0, uxtw
  orr w16, w16, w5, lsl #5
  orr w16, w16, w4, lsl #16
  orr w16, w16, w3, lsl #10
  str w16, [x22], #4
  mov w5, #0
  mov w27, #16
  add w8, w8, #1
3:
  orr w7, w7, w5, lsl #5
  lsr w27, w27, w3
  orr w7, w7, w27, lsl #10
  sub w13, w6, #V128
  cmp w13, #2
  cset w13, ls
  orr w7, w7, w13, lsl #26
  cmp w12, #RtStructSet-RtStructGet
  b.eq 4f
  orr w16, w7, #0x400000
  cmp w12, #1
  b.ne 5f
  orr w16, w16, #0x800000
5:
  cbz w13, Lslot_result
  b Lfp_result
4:
  cbnz w13, 6f
  load_slot w2, w8, 2
  b 7f
6:
  mov w17, w8
  mov w2, #2
  bl Lfload
7:
  orr w16, w7, w2
  str w16, [x22], #4
  b Lop

// Emit a comparison of the index in the register w4 with the bound at w1 in the object w5.
// Clobbers: w16
Lemit_index_check:
  template ldr w0, [x0]
  orr w16, w16, w5, lsl #5
  orr w16, w16, w1, lsl #8
  str w16, [x22], #4
  template cmp w0, w0
  orr w16, w16, w4, lsl #5
  str w16, [x22], #4
  ret

// Out: NE if a store of the type RefField can make an old object refer to a new one
// Clobbers: x0, x1
Lneeds_barrier:
  ldr w0, [x21, #RefField]
  sub w1, w0, #0x77
  cmp w1, #127-0x77
  orr w0, w0, #128
  mov w1, #I31Ref|128
  ccmp w0, w1, #4, hi
  ret

// Emit code that remembers the old object in the register w5 before a store into it,
// as Lgc_remember does.
// In: w5 = register
// Clobbers: x0, x16. The code clobbers x0 and x30.
Lemit_barrier:
  template ldur x0, [x0, #-GcLink]
  orr w16, w16, w5, lsl #5
  str w16, [x22], #4
  emit tbz w0, #0, .+40
  template ldr x0, [x0]
  orr w16, w16, w5, lsl #5
  str w16, [x22], #4
  emit lsr x0, x0, #TypeBits
  emit lsl x0, x0, #4
  emit ldr x0, [x0, #GcOwner]
  emit ldr x30, [x0, #GcOld]
  template stur x30, [x0, #-GcLink]
  orr w16, w16, w5, lsl #5
  str w16, [x22], #4
  template str x0, [x0, #GcOld]
  orr w16, w16, w5
  str w16, [x22], #4
  template ldr w0, [x0, #GcLength]
  orr w16, w16, w5, lsl #5
  str w16, [x22], #4
  template str w0, [x0, #GcOpen]
  orr w16, w16, w5, lsl #5
  str w16, [x22], #4
  ret

Lemit_ref_branch:
  ldr w0, [x21, #RefForm]
  cbnz w0, Lemit_test_branch
  bl Lref_spill
  bl Lref_call
  ldr w0, [x21, #RefTaken]
  cbnz w0, 1f
  ldr w0, [x21, #RefResult]
1:
  bl Lpush
  bl Lreload
  template ldr x0, [x19]
  mov w17, w23
  bl Lslot_mem
Lemit_flag_branch:
  mov x12, x22
  emit cbz x0, .
  ldr w0, [x21, #RefDepth]
  mov x1, #VmBlocks
  sub x1, x25, x1
  sub x1, x1, x21
  cmp x1, x0, lsl #FrameShift
  b.lo Lbad
  sub x10, x25, x0, lsl #FrameShift
  ldr w0, [x10, #FrameKind]
  add x9, x10, #FrameResult
  cmp w0, #OpLoop
  b.ne 2f
  sub x9, x9, #16
2:
  ldr w0, [x21, #RefTaken]
  cbnz w0, 3f
  sub w23, w23, #1
  b 4f
3:
  ldr w0, [x9, #8]
  cbz w0, Lbad
4:
  mov x2, x9
  bl Lpop_types
  ldr w11, [x9, #12]
  ldr w13, [x10, #FrameHeight]
  cbz w11, 5f
  cmp w13, w23
  b.eq 5f
  bl Lmove_slots
5:
  bl Ljump
  sub x1, x22, x12
  ldr w0, [x12]
  orr w0, w0, w1, lsl #3
  str w0, [x12]
  mov x2, x9
  bl Lpush_types
  ldr w0, [x21, #RefTaken]
  cmp w0, #0
  cinc w0, wzr, ne
  sub w23, w23, w0
  ldr w0, [x21, #RefResult]
  cbz w0, Lop
  b Lpush_next

#include "wasm_numeric_arm64.inc"
#include "wasm_simd_arm64.inc"
#include "wasm_atomic_arm64.inc"

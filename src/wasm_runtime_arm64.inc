// Call a function from JS.
// In: x0 = instance, x1 = entry address, x29 = BP of JS. VmCaller is set.
// Out: x0 = 0, or not zero after a trap or an exception
wasm_entry js_wasm_call
  sub x9, x29, #CALL_BUDGET >> 12, lsl #12
  enter_vm
  mov x27, x9
  mov x21, x0
  mov x2, x1
  ldr x19, [x21, #VmNext]
  ldr x23, [x21, #MemStates]
  cbz x23, 1f
  ldr x22, [x23, #Memory]
  add x23, x23, #Pages
  ldar w23, [x23]
  add x23, x22, x23, lsl #16
1:
  adr x20, Lruntime
  adr x24, Lcheck_bounds
  add x25, x21, #VmGlobals
  ldr x26, [x21, #AtStackLimit]
  adr x28, Loverflow
  mov x1, x19
  blr x2
  mov x0, #0
  leave_vm

wasm_entry js_wasm_invoke
  enter_vm
Lcall_index:
  mov x21, x0
  mov w0, w1
  ldr x19, [x21, #VmNext]
  addr x20, Lruntime
  ldr x22, [x21, #MemStates]
  cbz x22, 1f
  ldr x22, [x22, #Memory]
1:
  memory_end
  addr x24, Lcheck_bounds
  add x25, x21, #VmGlobals
  ldr x26, [x21, #AtStackLimit]
  ldr x27, [x21, #VmCaller]
  ldr x27, [x27, #16]
  sub x27, x27, #CALL_BUDGET >> 12, lsl #12
  addr x28, Loverflow
  mov x1, x19
  bl Linvoke
  b Lsuccess

Loverflow:
  mov x0, #1
  str x0, [x21, #Thrown]
  b Ltrap

Lcheck_bounds:
  memory_end
  cmp x0, x23
  b.hi Ltrap
  ret

// Generated functions share x19 (value frame), x20 (runtime), x21 (instance).
// x22 memory base, x23 memory end, x24 bounds trap, x25 globals.
// x26 last valid frame base, x27 native stack limit, x28 stack overflow trap.
Linvoke:
  ldr x2, [x21, #Module]
  ldr x2, [x2, #AtFuncs]
  add x2, x2, x0, lsl #FuncShift
  ldr x2, [x2, #FuncEntry]
  br x2

// Indirect guest calls share this jump at x20 - 100, which predicts better
// than a BLR at each call site. Bounds of trapping truncations follow.
.p2align 3
  .long 0
  br x2
  .quad 0xc1e0000000200000, 0x41e0000000000000, 0xbff0000000000000, 0x41f0000000000000
  .quad 0xc3e0000000000001, 0x43e0000000000000, 0xbff0000000000000, 0x43f0000000000000
  .long 0xcf000001, 0x4f000000, 0xbf800000, 0x4f800000
  .long 0xdf000001, 0x5f000000, 0xbf800000, 0x5f800000
// x0 points to operands, w1 is the opcode and x2 is its immediate.
Lruntime:
  cbz w1, Ltrap
  cmp w1, #RtThrow
  b.eq Lraise_wasm
  cmp w1, #OpCall
  b.ne 4f
Lcall_js:
  stp x0,x30,[sp,#-16]!
7:
  mov x3,x21
  bl ext(js_wasm_import)
  cmn x0,#2
  b.eq Ltrap
  ldp x2,x30,[sp],#16
  cbnz x0,2f
  tbnz x2,#0,6f
  memory_end
  ret
6:
  and x2,x2,#-2
  mov x1,x30
  b Lload_window
2:
  mov x2,x0
  mov x0,x1
  b Lraise_wasm
4:
  sub w5, w1, #OpCall
  cmp w5, #OpReturnCallIndirect-OpCall
  b.hi 1f
  // Bit 0 of x0 marks a tail call. Its caller may read results from registers.
  orr x0, x0, x5, lsr #1
  tbz w1, #0, 3f
  stp x0, x30, [sp, #-16]!
  and x0, x0, #-2
  mov x3, x21
  bl Lresolve
  ldp x1, x30, [sp], #16
  cbnz x0, 5f
  mov x0,x1
3:
  stp x0,x30,[sp,#-16]!
  and x0,x0,#-2
  b 7b
5:
  and x1, x1, #-2
  br x0
1:
  stp x29, x30, [sp, #-16]!
  mov x3, x21
  and w4, w1, #RtOpcodeMask
  cmp w4, #RtGcBase
  b.lo 2f
  bl Lref_runtime
  b 3f
2:
  bl ext(js_wasm_memory)
3:
  ldp x29, x30, [sp], #16
  cbnz w0, Ltrap
  memory_end
  ret

Lraise_wasm:
  stp x19, x30, [sp, #-16]!
  mov x3, x21
  bl Lmake_exception
  cbz x0, Ltrap
  cmn x0, #2
  b.eq Ltrap
1:
  ldp x19, x1, [sp], #16
  mov x2, x21
  mov x3, x19
  bl Lfind_catch
  cbnz x1, 2f
  add x1, sp, #16
  cmp x1, x29
  b.lo 1b
  str x0, [x21, #Thrown]
  b Ltrap
2:
  add x2, x19, x3, lsl #3
// Load the register window from slots at x2 and continue at x1.
Lload_window:
  memory_end
  ldp x3, x4, [x2]
  ldp x5, x6, [x2, #16]
  ldp x7, x8, [x2, #32]
  ldp x9, x10, [x2, #48]
  ldp x11, x12, [x2, #64]
  ldp x13, x14, [x2, #80]
  ldp x15, x16, [x2, #96]
  ldr x17, [x2, #112]
  .irp n,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30
    ldur q\n, [x2, #(\n - 16) * 8]
  .endr
  ret x1

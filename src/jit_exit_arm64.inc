// Positions in the output: the cold buffer follows the main code later.
Ljit_here:
  ldr x1,[CTX,JIT_MODE]
  cbnz x1,1f
  ldr x0,[CTX,JIT_OUT]
  sub x0,J,x0
  ret
1:
  ldr x0,[CTX,JIT_COLD]
  sub x0,J,x0
  mov x1,COLD_BIAS
  add x0,x0,x1
  ret
// x0 = branch position, x1 = target position.
Ljit_fix:
  ldr x2,[CTX,JIT_FIXPOS]
  stp x0,x1,[x2],16
  str x2,[CTX,JIT_FIXPOS]
  ret
// x0 = address of a branch in this buffer: point it here.
Ljit_patch:
  sub x1,J,x0
  lsr x1,x1,2
  ldr w2,[x0]
  and w3,w2,0x7c000000
  mov w4,0x14000000
  cmp w3,w4
  b.EQ 1f
  lsl w1,w1,5
1:
  orr w2,w2,w1
  str w2,[x0]
  ret
// The code from here on belongs to the instruction at offset w0 in frame w1.
// Clobbers: x2-x6
Ljit_place:
  ldr x2,[CTX,JIT_OUT]
  sub x2,J,x2
  ldp x3,x4,[CTX,JIT_COLD]
  sub x3,x4,x3
  mov x4,JIT_LOG
  add x4,x4,CTX
  ldr w5,[x4]
  add x6,x4,x5,lsl 4
  add x6,x6,LOG_ITEMS
  add w5,w5,1
  str w5,[x4]
  stp w2,w3,[x6]
  stp w0,w1,[x6,8]
  // An instruction without code gives its item to the next one.
  ldp w0,w1,[x6,-16]
  cmp w0,w2
  ccmp w1,w3,0,EQ
  b.NE 1f
  ldp x2,x3,[x6]
  stp x2,x3,[x6,-16]
  sub w5,w5,1
  str w5,[x4]
1:
  ret
// Switch J to the cold buffer and back. Never nest these pairs.
// Begin clobbers x0. Both keep CTX, STA, BCP and flags.
Ljit_cold_begin:
  str J,[CTX,JIT_MAINPOS]
  ldr J,[CTX,JIT_COLDPOS]
  mov x0,1
  str x0,[CTX,JIT_MODE]
  ret
Ljit_cold_end:
  str J,[CTX,JIT_COLDPOS]
  ldr J,[CTX,JIT_MAINPOS]
  str xzr,[CTX,JIT_MODE]
  ret
// w0 = branch word: branch to the stub that JIT_STUB names.
Ljit_bcold:
  str x30,[sp,-16]!
  str x0,[sp,8]
  bl Ljit_here
  ldr x1,[CTX,JIT_STUB]
  bl Ljit_fix
  ldr x0,[sp,8]
  str w0,[J],4
  ldr x30,[sp],16
  ret
// Reserve a single literal for publication and load it into x16.
Ljit_word:
  ldr x3,[CTX,JIT_VALID]
  cbnz x3,1f
  ldr x3,[CTX,JIT_LITPOS]
  ldr x4,[CTX,JIT_LIT]
  sub x4,x3,x4
  cmp x4,LIT_LINKS
  b.HS Ljit_fail
  str x3,[CTX,JIT_VALID]
  str xzr,[x3]
  add x4,x3,8
  str x4,[CTX,JIT_LITPOS]
1:
  mov w1,16
  ldr x4,[CTX,JIT_LIT]
  b Ljit_literal
// The optimizer checks after every call. Baseline cold paths also
// invalidate the proof, so only share it within a straight-line block.
Ljit_watch_guard:
  ldr x0,[CTX,JIT_OPT]
  cbnz x0,1f
  ldr w0,[STA,STATE_EPOCH]
  ldr w1,[CTX,JIT_WATCH]
  cmp w0,w1
  b.NE Ljit_valid
1:
  ret
// Leave through the current stub when a prototype invalidated this code.
Ljit_valid:
  str x30,[sp,-16]!
  bl Ljit_word
  jit_emit ldr w16,[x16]
  ldr x30,[sp],16
  mov w0,0x34000000
  add w0,w0,16
  b Ljit_bcold
// Emit a test that stops the script if the host asks for it.
// Runtime clobbers: x17. Keeps the current stub.
Ljit_poll:
  ldr x0,[CTX,JIT_STUB]
  stp x30,x0,[sp,-16]!
  jit_emit ldr w17,[x22,INTERRUPT]
  bl Ljit_next_stub
  jit_ins cbnz w17,.
  bl Ljit_bcold
  bl Ljit_cold_begin
  jit_emit ldr x16,[x22,RT_STOP]
  jit_emit br x16
  bl Ljit_cold_end
  ldp x30,x0,[sp],16
  str x0,[CTX,JIT_STUB]
  ret
// Position the next cold stub will have.
Ljit_next_stub:
  ldp x0,x1,[CTX,JIT_COLD]
  sub x0,x1,x0
  mov x1,COLD_BIAS
  add x0,x0,x1
  str x0,[CTX,JIT_STUB]
  ret

// Store every live value that is not in its home. w0 = 1 to record it.
// Copy a home directly unless a preceding move could overwrite it.
Ljit_sync:
  stp x30,x0,[sp,-16]!
  str xzr,[CTX,JIT_NPLAN]
  ldr x27,[CTX,JIT_SYNC]
  mov x26,0
1:
  ldr x1,[CTX,JIT_NREGS]
  cmp x26,x1
  b.HS 5f
  mov x1,SLOT_SIZE
  madd x8,x26,x1,STA
  add x8,x8,STATE_SLOTS
  ldp w4,w5,[x8,SLOT_VALUE]
  cbz w4,4f
  cmp w4,w5
  b.EQ 4f
  mov x0,x26
  bl Ljit_live
  cbz w0,4f
  mov w0,w4
  mov w2,0
  bl Ljit_locate
  tbnz w4,31,Ljit_fail
  // Undefined is already in x25.
  cmp w4,2
  b.NE 11f
  ldr x2,[CTX,JIT_VALUES]
  add x2,x2,w5,uxtw 4
  ldr w3,[x2,JIT_VAL_FLAGS]
  tbz w3,11,16f
  // A normal call cannot see the private local.
  ldr x1,[sp,8]
  cbnz x1,4f
  b 11f
16:
  ldr x2,[x2,JIT_VAL_BITS]
  cmp x2,JS_TAG
  mov w1,25
  csel w4,wzr,w4,EQ
  csel w5,w1,w5,EQ
11:
  // Locate each source once before changing any homes.
  stp w26,w4,[x27],8
  str w5,[x27],8
  cmp w4,3
  b.NE 4f
  cmp w5,w26
  b.HS 4f
  mov x4,SLOT_SIZE
  madd x4,x5,x4,STA
  add x4,x4,STATE_SLOTS
  ldp w1,w2,[x4,SLOT_VALUE]
  cmp w1,w2
  b.EQ 4f
  mov w4,-1
  stur w4,[x27,-12]
  mov w0,w5
  bl Ljit_homeoff
  mov w1,16
  mov w2,21
  jit_mem ldr x0,[x0]
  jit_emit str x16,[sp,-16]!
  ldr x9,[CTX,JIT_NPLAN]
  add x10,CTX,JIT_PLAN
  str w26,[x10,x9,lsl 2]
  add x9,x9,1
  str x9,[CTX,JIT_NPLAN]
4:
  add x26,x26,1
  b 1b
5:
  ldr x0,[sp,8]
  bl Ljit_commit
  ldr x30,[sp],16
  b Ljit_pops
// Commit non-overlapping writes before a parallel register move.
Ljit_commit:
  stp x30,x0,[sp,-16]!
  ldr x26,[CTX,JIT_SYNC]
2:
  cmp x26,x27
  b.HS 6f
  ldp w8,w4,[x26],8
  ldr w5,[x26],8
  ldr x0,[sp,8]
  cbz x0,21f
  mov x1,SLOT_SIZE
  madd x1,x8,x1,STA
  ldr w0,[x1,STATE_SLOTS+SLOT_VALUE]
  str w0,[x1,STATE_SLOTS+SLOT_HOME]
21:
  tbnz w4,31,2b
  sub w0,w4,2
  cmp w0,1
  b.HI 3f
  mov w1,16
  bl Ljit_load_g
  mov w4,0
  mov w5,16
3:
  cmp w4,4
  b.LO 30f
  jit_box_int scvtf d30,w0
  orr w0,w0,w5,lsl 5
  str w0,[J],4
  mov w4,1
  mov w5,30
30:
  mov w9,w4
  mov w10,w5
  mov w0,w8
  bl Ljit_homeoff
  // Adjacent slots run down the frame. One pair can commit both.
  cmp x26,x27
  b.HS 32f
  sub x1,x3,8
  cmp x1,504
  b.HI 32f
  ldp w4,w5,[x26]
  add w0,w8,1
  cmp w4,w0
  ccmp w5,w9,0,EQ
  b.NE 32f
  ldr x0,[sp,8]
  cbz x0,33f
  mov x2,SLOT_SIZE
  madd x2,x4,x2,STA
  ldr w0,[x2,STATE_SLOTS+SLOT_VALUE]
  str w0,[x2,STATE_SLOTS+SLOT_HOME]
33:
  ldr w2,[x26,8]
  add x26,x26,16
  jit_ins stp x0,x0,[x21]
  cbz w9,34f
  jit_ins stp d0,d0,[x21]
34:
  orr w0,w0,w2
  orr w0,w0,w10,lsl 10
  orr w0,w0,w1,lsl 12
  str w0,[J],4
  b 2b
32:
  mov w1,w10
  mov w2,21
  cbnz w9,31f
  jit_mem str x0,[x0]
  b 2b
31:
  jit_mem str d0,[x0]
  b 2b
6:
  ldr x30,[sp],16
  ret
// Pop the planned values into their homes, last first.
Ljit_pops:
  str x30,[sp,-16]!
1:
  ldr x9,[CTX,JIT_NPLAN]
  cbz x9,2f
  sub x9,x9,1
  str x9,[CTX,JIT_NPLAN]
  jit_emit ldr x16,[sp],16
  ldr x9,[CTX,JIT_NPLAN]
  add x10,CTX,JIT_PLAN
  ldr w0,[x10,x9,lsl 2]
  bl Ljit_homeoff
  mov w1,16
  mov w2,21
  jit_mem str x0,[x0]
  b 1b
2:
  ldr x30,[sp],16
  ret
// A frame write can overwrite the accumulator's only copy.
Ljit_sync_acc:
  stp x30,x0,[sp,-16]!
  ldr x2,[CTX,JIT_NREGS]
  mov x3,SLOT_SIZE
  madd x2,x2,x3,STA
  ldr w0,[x2,STATE_SLOTS+SLOT_VALUE]
  cbz w0,1f
  mov w2,0
  bl Ljit_locate
  tbnz w4,31,1f
  mov w1,23
  bl Ljit_load_g
1:
  ldp x30,x0,[sp],16
  b Ljit_sync
// Emit frame writes and restore a live accumulator in x23. Generated x21
// switches from frame bottom to resume PC (JIT_CODE + JIT_DPOS) before
// the jump to deopt, loop continuation or tier selection.
Ljit_exit_body:
  str x30,[sp,-16]!
  mov w0,0
  bl Ljit_sync_acc
  ldr x2,[CTX,JIT_CODE]
  ldr x3,[CTX,JIT_DPOS]
  add x2,x2,x3
  mov w1,21
  bl Ljit_imm
#ifdef LJS_VM_DEBUG
  // x17 tells a debugger which exit this is.
  jit_emit adr x17,.
#endif
  ldr x9,[CTX,JIT_LEAVE]
  cbz x9,2f
  str xzr,[CTX,JIT_LEAVE]
  cmp x9,2
  b.LO 1f
  b.EQ 11f
  mov x2,x9
  mov w1,15
  bl Ljit_imm
  jit_emit ldr x16,[x22,RT_OPT]
  b 3f
11:
  jit_emit ldr x16,[x22,RT_DISPATCH]
  b 3f
1:
  jit_emit ldr x16,[x22,RT_LEAVE]
  b 3f
2:
  ldr x9,[CTX,JIT_CODE]
  ldr x3,[CTX,JIT_DPOS]
  ldrh w9,[x9,x3]
  cmp w9,OP_GetKeyed
  mov w3,OP_SetKeyed
  ccmp w9,w3,4,NE
  b.NE 21f
  adr x2,Linterp_deopt_keyed
  mov w1,16
  bl Ljit_lit64
  b 3f
21:
  jit_emit ldr x16,[x22,RT_DEOPT]
3:
  jit_emit br x16
  ldr x30,[sp],16
  ret
// w0 = condition that fails: leave to the interpreter on it.
Ljit_guard:
  str x30,[sp,-32]!
  ldr x9,[CTX,JIT_MODE]
  cbnz x9,5f
  mov w1,0x54000000
  orr w0,w0,w1
  str x0,[sp,8]
  bl Ljit_here
  str x0,[sp,16]
  ldr x0,[sp,8]
  str w0,[J],4
  bl Ljit_cold_begin
  bl Ljit_here
  mov x1,x0
  ldr x0,[sp,16]
  bl Ljit_fix
  bl Ljit_exit_body
  bl Ljit_cold_end
  ldr x30,[sp],32
  ret
5:
  eor w0,w0,1
  mov w1,0x54000000
  orr w0,w0,w1
  str J,[sp,16]
  str w0,[J],4
  bl Ljit_exit_body
  ldr x0,[sp,16]
  bl Ljit_patch
  ldr x30,[sp],32
  ret

// Record the source instruction before leaving native code. A nested
// call can replace INTERP_PC, so keep the caller's copy in its own frame.
Ljit_try_pc:
  ldr x1,[CTX,JIT_TRY]
  cbz x1,1f
  mov x2,BCP
Ljit_throw_pc:
  str x30,[sp,-16]!
  mov w1,16
  bl Ljit_imm
  jit_emit str x16,[x20,FRAME_BCP]
  jit_emit str x16,[x22,INTERP_PC]
  ldr x30,[sp],16
1:
  ret
// Calls of runtime helpers keep the machine registers on the stack, which
// the collector scans.
Ljit_save:
  str x30,[sp,-16]!
  bl Ljit_try_pc
  bl Ljit_gc
  mov x8,0
  mov x9,0
1:
  ldr w0,[STA,x8,lsl 2]
  add x1,CTX,JIT_SAVEG
  mov w2,-1
  cbz w0,2f
  mov w2,w9
  add x9,x9,8
2:
  str w2,[x1,x8,lsl 2]
  add x8,x8,1
  cmp x8,64
  b.LO 1b
  add x9,x9,15
  and x9,x9,-16
  str x9,[CTX,JIT_SAVEN]
  cbz x9,9f
  jit_ins sub sp,sp,0
  orr w0,w0,w9,lsl 10
  str w0,[J],4
  mov x8,0
3:
  add x1,CTX,JIT_SAVEG
  ldr w3,[x1,x8,lsl 2]
  tbnz w3,31,4f
  mov w2,31
  cmp x8,32
  b.HS 5f
  mov w1,w8
  jit_mem str x0,[x0]
  b 4f
5:
  sub w1,w8,32
  jit_mem str d0,[x0]
4:
  add x8,x8,1
  cmp x8,64
  b.LO 3b
9:
  ldr x30,[sp],16
  ret
// w0 = slot, w1 = argument register: load the slot's value.
Ljit_argslot:
  str x30,[sp,-32]!
  str x1,[sp,16]
  mov x1,SLOT_SIZE
  madd x1,x0,x1,STA
  ldr w0,[x1,STATE_SLOTS+SLOT_VALUE]
  cbz w0,Ljit_fail
  mov w2,0
  bl Ljit_locate
  tbnz w4,31,Ljit_fail
  ldr x1,[sp,16]
  cmp w4,1
  b.HI 2f
  add x6,CTX,JIT_SAVEG
  add w5,w5,w4,lsl 5
  ldr w3,[x6,x5,lsl 2]
  mov w2,31
  jit_mem ldr x0,[x0]
  b 9f
2:
  cmp w4,4
  b.LO 3f
  // An integer that lives only in a register uses its saved copy.
  add x6,CTX,JIT_SAVEG
  ldr w3,[x6,x5,lsl 2]
  mov w1,16
  mov w2,31
  jit_mem ldr x0,[x0]
  jit_box_int scvtf d30,w16
  str w0,[J],4
  ldr x1,[sp,16]
  jit_ins fmov x0,d30
  orr w0,w0,w1
  str w0,[J],4
  b 9f
3:
  bl Ljit_load_g
9:
  ldr x30,[sp],32
  ret
// Leaves the helper's result in x16.
Ljit_restore:
  str x30,[sp,-16]!
  jit_emit mov x16,x0
  ldr x9,[CTX,JIT_SAVEN]
  cbz x9,9f
  mov x8,0
3:
  add x1,CTX,JIT_SAVEG
  ldr w3,[x1,x8,lsl 2]
  tbnz w3,31,4f
  mov w2,31
  cmp x8,32
  b.HS 5f
  mov w1,w8
  jit_mem ldr x0,[x0]
  b 4f
5:
  sub w1,w8,32
  jit_mem ldr d0,[x0]
4:
  add x8,x8,1
  cmp x8,64
  b.LO 3b
  ldr x9,[CTX,JIT_SAVEN]
  jit_ins add sp,sp,0
  orr w0,w0,w9,lsl 10
  str w0,[J],4
9:
  ldr x30,[sp],16
  ret
// x16 is the new accumulator. w0 = value flags.
Ljit_result16:
  jit_epoch
// The same after code that changes nothing the code knows.
Ljit_result_kept:
  stp x30,x0,[sp,-16]!
  bl Ljit_allocg
  mov w24,w0
  mov w1,w24
  mov w2,0
  mov w3,16
  jit_rrr mov x0,x0
  ldr x0,[sp,8]
  bl Ljit_def_g
  ldr x30,[sp],16
  ret

Ljit_op_Jmp:
  str x30,[sp,-16]!
  bl Ljit_here
  str x0,[sp,8]
  mov w0,0x14000000
  str w0,[J],4
  mov x0,BCP
  bl Ljit_jump_target
  mov x1,x0
  ldr x0,[sp,8]
  bl Ljit_arrive
  str xzr,[CTX,JIT_LIVE]
  ldr x30,[sp],16
  ret
// Dispatch a finally completion token without changing the accumulator.
Ljit_op_ForIn:
  stp x30,x24,[sp,-32]!
  sub x0,BCP,2
  str x0,[CTX,JIT_FORIN]
  mov w0,1
  bl Ljit_sync
  bl Ljit_try_pc
  ldrsh x2,[BCP]
  neg x2,x2
  jit_ins sub x0,x20,0
  orr w0,w0,w2,lsl 13
  str w0,[J],4
  bl Ljit_next_stub
  // The next key that the layout of the object lends, as in Lfor_in_next
  // A pair would wait for the store of the last cursor.
  jit_emit ldr x1,[x0]
  jit_emit ldr x2,[x0,8]
  jit_emit ldp x3,x4,[x0,16]
  jit_emit cmp x1,x2
  jit_emit ccmp x4,x25,2,NE
  jit_ins b.HS .
  bl Ljit_bcold
  jit_emit and x3,x3,0xffffffffffff
  jit_emit ldr x5,[x3,OBJ_KIND]
  jit_emit cmp x5,x4
  jit_ins b.NE .
  bl Ljit_bcold
  jit_emit ldr x23,[x1],8
  jit_emit cmp x23,x25
  jit_ins b.HS .
  bl Ljit_bcold
  jit_emit str x1,[x0]
  jit_emit mov x16,StrTag
  jit_emit orr x23,x23,x16
  bl Ljit_here
  str x0,[sp,16]
  bl Ljit_cold_begin
  mov w1,16
  adr x2,Lfor_in_next
  bl Ljit_imm
  jit_emit blr x16
  jit_emit mov x23,x0
  bl Ljit_here
  ldr x1,[sp,16]
  bl Ljit_fix
  jit_emit b .
  bl Ljit_cold_end
  // The step can replace any of the four slots in the enumeration record.
  mov x10,4
  bl Ljit_new_homes
  bl Ljit_resumed
  jit_emit cmp x23,x25
  jit_ins b.EQ .
  mov w9,w0
  mov w24,OP_ForIn
  b Ljit_cond_jump
// The slot of a string in a table of names among the constants
Ljit_op_CaseIndex:
  str x30,[sp,-32]!
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  mov w3,w0
  mov w1,23
  mov w2,0
  jit_rrr mov x0,x0
  bl Ljit_case_table
  mov w1,17
  bl Ljit_imm
  adr x2,Linterp_case_quick
  mov w1,16
  bl Ljit_imm
  bl Ljit_next_stub
  jit_emit blr x16
  jit_ins b.NE .
  bl Ljit_bcold
  jit_emit mov x16,x23
  bl Ljit_here
  str x0,[sp,16]
  bl Ljit_cold_begin
  bl Ljit_save
  ldr x0,[CTX,JIT_NREGS]
  mov w1,0
  bl Ljit_argslot
  bl Ljit_case_table
  mov w1,1
  bl Ljit_imm
  adr x2,Lcase_index
  mov w1,16
  bl Ljit_imm
  jit_emit blr x16
  bl Ljit_restore
  bl Ljit_here
  ldr x1,[sp,16]
  bl Ljit_fix
  jit_emit b .
  bl Ljit_cold_end
  mov w0,0
  ldr x30,[sp],32
  b Ljit_result16
Ljit_case_table:
  ldr x2,[CTX,JIT_DESC]
  ldr x2,[x2,FNDESC_CONSTS]
  ldrh w1,[BCP]
  add x2,x2,x1,lsl 3
  ret
// Tell if a site in a for-in loop probably uses the object and the key of the loop.
// The code before ForIn copies the object from its variable, and the one behind it
// stores the key. This is only a guess: Ljit_forin_key tests both.
// In: x0 = slot of the object, x1 = slot of the key or -1
// Out: w0 = 1 or 0
// Clobbers: x1-x6, x7, flags
// Preserves: other registers
Ljit_forin_site:
  ldr x2,[CTX,JIT_FORIN]
  cbz x2,9f
  ldur w3,[x2,4]
  add x3,x2,w3,sxtw 1
  add x3,x3,8
  cmp BCP,x2
  ccmp BCP,x3,2,HI
  b.HS 9f
  ldurh w3,[x2,-24]
  ldurh w4,[x2,-20]
  ldrh w5,[x2,8]
  cmp w3,OP_Ldar
  mov w3,OP_Star
  ccmp w4,w3,0,EQ
  ccmp w5,w3,0,EQ
  b.NE 9f
  // Values tell more than slots, as calls copy their operands.
  add x4,STA,STATE_SLOTS
  ldursh x3,[x2,-22]
  jit_idx x3
  add x3,x4,x3,lsl 5
  add x0,x4,x0,lsl 5
  ldr w3,[x3,SLOT_VALUE]
  ldr w0,[x0,SLOT_VALUE]
  cbz w0,9f
  cmp w0,w3
  b.NE 9f
  mov w0,1
  tbnz x1,63,8f
  ldrsh x3,[x2,10]
  jit_idx x3
  add x3,x4,x3,lsl 5
  add x1,x4,x1,lsl 5
  ldr w3,[x3,SLOT_VALUE]
  ldr w1,[x1,SLOT_VALUE]
  cbz w1,9f
  cmp w1,w3
  cset w0,EQ
8:
  ret
9:
  mov w0,0
  ret
// Test for the object of the loop with its key while the layout lends the keys.
// In: x0 = register of the object, x1 = register of the key, or -1 for any key
// Runtime out: EQ if so, with x16 = raw object, x17 = its kind word and
//   x30 = the record
// Clobbers: x0-x9, flags
// Runtime clobbers: x23
Ljit_forin_key:
  stp x30,x0,[sp,-32]!
  str x1,[sp,16]
  ldr x2,[CTX,JIT_FORIN]
  ldrsh x2,[x2,2]
  neg x2,x2
  jit_ins sub x30,x20,0
  orr w0,w0,w2,lsl 13
  str w0,[J],4
  ldr x1,[sp,16]
  tbnz x1,63,1f
  jit_emit ldr x16,[x30]
  jit_emit ldur x16,[x16,-8]
  jit_emit mov x17,StrTag
  jit_emit orr x16,x16,x17
  jit_ins cmp x16,x0
  ldr w1,[sp,16]
  orr w0,w0,w1,lsl 16
  str w0,[J],4
  jit_emit ldr x16,[x30,16]
  jit_ins ccmp x16,x0,0,EQ
  b 2f
1:
  jit_emit ldr x16,[x30,16]
  jit_ins cmp x16,x0
2:
  ldr w1,[sp,8]
  orr w0,w0,w1,lsl 16
  str w0,[J],4
  // Below the tags, the mode is a kind word.
  jit_emit ldr x17,[x30,24]
  jit_emit ccmp x17,x25,2,EQ
  jit_emit b.HS .+16
  jit_emit and x16,x16,0xffffffffffff
  jit_emit ldr x23,[x16,OBJ_KIND]
  jit_emit cmp x23,x17
  ldp x30,x0,[sp],32
  ret
// The homes of x10 slots, down from the one that the first operand names,
// have new contents. Clobbers x0-x11 and flags.
Ljit_new_homes:
  ldrsh x9,[BCP]
  mvn x9,x9
Ljit_new_slots:
  str x30,[sp,-16]!
  mov x11,SLOT_SIZE
  madd x11,x9,x11,STA
  add x11,x11,STATE_SLOTS
1:
  mov w0,0
  mov x1,0
  bl Ljit_newval
  stp w0,w0,[x11,SLOT_VALUE]
  str xzr,[x11,SLOT_FLAGS]
  sub x11,x11,SLOT_SIZE
  subs x10,x10,1
  b.NE 1b
  ldr x30,[sp],16
  ret
Ljit_op_JmpIfNotSmi:
  stp x30,x24,[sp,-32]!
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  mov w24,w0
  ldrsh x2,[BCP]
  scvtf d0,x2
  fmov x2,d0
  mov w1,16
  bl Ljit_imm
  jit_ins cmp x0,x16
  orr w0,w0,w24,lsl 5
  str w0,[J],4
  jit_ins b.NE .
  mov w9,w0
  mov w24,OP_JmpIfNotSmi
  b Ljit_cond_jump
Ljit_op_JmpNullish:
  stp x30,x24,[sp,-32]!
  ldurh w24,[BCP,-2]
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  mov w2,w0
  mov w1,0
  mov w3,0
  jit_rrr sub x16,x0,x25
  jit_emit cmp x16,1
  mov w9,0x54000000
  add w9,w9,8
  cmp w24,OP_JmpIfPresent
  b.EQ Ljit_cond_jump
  add w9,w9,1
  b Ljit_cond_jump
Ljit_op_JmpArrays:
  stp x30,x24,[sp,-32]!
  mov w24,OP_JmpArrays
  jit_emit ldr x16,[x22,ITERATION_CHANGED]
  jit_emit cmp x16,0
  mov w9,0x54000000
  b Ljit_cond_jump
Ljit_op_JmpFused:
  stp x30,x24,[sp,-32]!
  mov w24,OP_JmpFused
  mov w1,16
  ldr x2,[CTX,JIT_DESC]
  ldr x2,[x2,FNDESC_CONSTS]
  add x2,x2,CODE_HDR_UNFUSED
  bl Ljit_imm
  jit_emit ldr x16,[x16]
  jit_emit cmp x16,0
  mov w9,0x54000000
  b Ljit_cond_jump
// Jump on the truth of the accumulator, which stays.
Ljit_op_JmpIf:
  stp x30,x24,[sp,-32]!
  ldurh w24,[BCP,-2]
  ldr x2,[CTX,JIT_NREGS]
  mov x3,SLOT_SIZE
  madd x2,x2,x3,STA
  ldr w0,[x2,STATE_SLOTS+SLOT_VALUE]
  cbz w0,Ljit_fail
  ldr x3,[CTX,JIT_VALUES]
  add x3,x3,x0,lsl 4
  ldr w4,[x3,JIT_VAL_FLAGS]
  tbz w4,0,3f
  // A constant.
  ldr x5,[x3,JIT_VAL_BITS]
  sub x6,x5,JS_TAG
  cmp x6,3
  b.HI 1f
  cset w7,EQ
  b 2f
1:
  tbz w4,1,5f
  fmov d0,x5
  fcmp d0,0.0
  cset w7,NE
  csel w7,wzr,w7,VS
2:
  cmp w24,OP_JmpIfTrue
  cset w8,EQ
  cmp w7,w8
  b.NE 9f
  ldp x30,x24,[sp],32
  b Ljit_op_Jmp
3:
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_isbool
  cbz w0,4f
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  mov w2,w0
  mov w1,0
  mov w3,0
  jit_rrr tst x0,1
6:
  mov w9,0x54000000
  add w9,w9,1
  cmp w24,OP_JmpIfTrue
  b.EQ 7f
  mov w9,0x54000000
  b 7f
4:
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_isnum
  cbz w0,5f
  tst w3,JIT_VAL_FLAG_INT|JIT_VAL_FLAG_UINT
  b.EQ 41f
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_intreg
  tbnz w0,31,41f
  mov w2,w0
  jit_ins cmp w0,0
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  b 6b
41:
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_freg
  mov w2,w0
  jit_ins fcmp d0,0.0
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  jit_emit cset w16,NE
  jit_emit ccmp w16,0,4,VC
  b 6b
5:
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  bl Ljit_truth
  b 6b
7:
Ljit_cond_jump:
  str x9,[sp,16]
  bl Ljit_here
  str x0,[sp,24]
  ldr x9,[sp,16]
  str w9,[J],4
  // The offset is the last operand.
  adr x0,Lop_length
  ldrb w0,[x0,x24]
  add x0,x0,BCP
  sub x0,x0,4
  bl Ljit_jump_target
  mov x1,x0
  ldr x0,[sp,24]
  bl Ljit_arrive
9:
  ldp x30,x24,[sp],32
  ret
// w0 is a register holding any value. NE means truthy.
Ljit_truth:
  str x30,[sp,-32]!
  str x0,[sp,8]
  bl Ljit_next_stub
  ldr x2,[sp,8]
  mov w1,0
  mov w3,0
  // Keep booleans, null and undefined on the main path.
  jit_rrr sub x16,x0,x25
  jit_emit cmp x16,3
  jit_emit b.HI .+12
  jit_emit ccmp x16,0,4,EQ
  str J,[sp,24]
  jit_emit b .
  jit_rrr cmp x0,x26
  jit_ins b.LO .
  bl Ljit_bcold
  ldr x0,[S,REALM_ROOT]
  ldr x0,[x0,HAS_DDA]
  cbz x0,3f
  ldr x2,[sp,8]
  mov w1,0
  mov w3,0
  jit_rrr eor x17,x0,x27
  jit_emit tst x17,0xffff000000000000
  jit_emit b.NE .+12
  jit_emit ldr x17,[x17,8]
  jit_emit cmp x17,HostDDA
3:
  ldr x0,[sp,24]
  bl Ljit_patch
  bl Ljit_here
  str x0,[sp,16]
  bl Ljit_cold_begin
  ldr x2,[sp,8]
  mov w1,0
  mov w3,0
  jit_rrr cmp x0,x25
  jit_emit b.HS .+24
  jit_ins fmov d31,x0
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  jit_emit fcmp d31,0.0
  jit_emit cset w16,NE
  jit_emit ccmp w16,0,4,VC
  bl Ljit_here
  ldr x1,[sp,16]
  bl Ljit_fix
  jit_emit b .
  // After subtracting Tag, bit 48 identifies a string in this range.
  // Header strings are nonempty. For raw text check its first byte.
  jit_emit tbz x16,48,.+24
  jit_emit tbnz x16,47,.+16
  jit_emit and x17,x16,0xffffffffffff
  jit_emit ldrb w17,[x17]
  jit_emit cmp w17,0
  bl Ljit_here
  ldr x1,[sp,16]
  bl Ljit_fix
  jit_emit b .
  // Primitive cells use bit 47. Symbols are truthy. A zero BigInt has
  // neither a digit count nor a low word.
  output_begin
    tbz x16,47,1f
    tst x16,3
    b.NE 1f
    and x16,x16,0x7ffffffffff8
    ldp x16,x17,[x16]
    orr x16,x16,x17
    cmp x16,0
  1:
  output_end
  bl Ljit_here
  ldr x1,[sp,16]
  bl Ljit_fix
  jit_emit b .
  bl Ljit_cold_end
  ldr x30,[sp],32
  ret
Ljit_op_JmpLoop:
  str x30,[sp,-32]!
  mov x0,BCP
  bl Ljit_jump_target
  str x0,[sp,8]
  ldr x9,[CTX,JIT_TARGETS]
  lsr x10,x0,1
  ldr x1,[x9,x10,lsl 3]
  str x1,[sp,16]
  ldr x9,[x1,JIT_MARK_STATE]
  cbnz x9,1f
  // The header is not in this code.
  str x0,[CTX,JIT_DPOS]
  mov x9,1
  str x9,[CTX,JIT_LEAVE]
  bl Ljit_exit_body
  b 2f
1:
#ifndef LJS_VM_NOOPT
  ldr x10,[x1,JIT_MARK_FLAGS]
  tbnz x10,JIT_MARK_NO_OSR_BIT,3f
  ldr x10,[CTX,JIT_CODE]
  add x0,x10,x0
  sub x1,BCP,2
  bl Ljit_candidate
  cbnz w0,11f
  ldr x0,[sp,8]
  bl Lnum_outer
  cbz w0,3f
11:
  ldr x9,[sp,8]
  str x9,[CTX,JIT_DPOS]
  bl Ljit_nospec
  cbnz w0,3f
  // Until here the interpreter counted for the baseline.
  ldr x10,[CTX,JIT_DESC]
  mov x12,BCP
  bl Linterp_loop_count
  ldr w9,[BCP,4]
  cmp w10,OPT_LOOP_THRESHOLD
  ccmp w9,1,8,HI
  ccmp w9,w10,0,GE
  b.GE 12f
  str w10,[BCP,4]
12:
  mov w1,16
  add x2,BCP,4
  bl Ljit_imm
  jit_emit ldr w17,[x16]
  jit_emit subs w17,w17,1
  jit_emit str w17,[x16]
  bl Ljit_next_stub
  jit_ins b.LE .
  bl Ljit_bcold
  bl Ljit_cold_begin
  add x9,BCP,8
  str x9,[CTX,JIT_LEAVE]
  bl Ljit_exit_body
  bl Ljit_cold_end
3:
  ldr x1,[sp,16]
  ldr x9,[x1,JIT_MARK_STATE]
  ldr x10,[CTX,JIT_POS]
  str x10,[CTX,JIT_DPOS]
#endif
  mov x0,x9
  bl Ljit_conform
  bl Ljit_poll
  bl Ljit_here
  ldr x9,[sp,16]
  ldr x1,[x9,JIT_MARK_LABEL]
  bl Ljit_fix
  mov w0,0x14000000
  str w0,[J],4
2:
  ldr x9,[CTX,JIT_POS]
  str x9,[CTX,JIT_DPOS]
  str xzr,[CTX,JIT_LIVE]
  ldr x30,[sp],32
  ret
// Continuations and returns both receive the accumulator in x23.
Ljit_copy_acc:
  str x30,[sp,-16]!
  ldr x2,[CTX,JIT_NREGS]
  mov x3,SLOT_SIZE
  madd x2,x2,x3,STA
  ldr w0,[x2,STATE_SLOTS+SLOT_VALUE]
  cbz w0,Ljit_fail
  mov w2,0
  bl Ljit_locate
  tbnz w4,31,Ljit_fail
  mov w1,23
  ldr x30,[sp],16
  b Ljit_load_g
Ljit_op_Return:
  str x30,[sp,-16]!
  bl Ljit_copy_acc
  ldr x30,[sp],16
  // Back to machine code directly, or through the interpreter.
Ljit_return_acc:
  jit_emit ldp x9,x10,[x20,FRAME_RETURN]
  jit_emit tbz x9,0,.+28
  jit_emit mov x20,x10
  jit_emit ldr x10,[x20,FRAME_SP]
  jit_emit str x20,[x22,INTERP_TOP]
  jit_emit mov sp,x10
  jit_emit sub x30,x9,1
  jit_emit ret
  jit_emit ldr x16,[x22,RT_RETURN]
  jit_emit br x16
  str xzr,[CTX,JIT_LIVE]
  ret
Ljit_op_Undefs:
  str x30,[sp,-16]!
  mov w0,JIT_VAL_FLAG_CONST
  mov x1,JS_TAG
  bl Ljit_newval
  ldrsh x9,[BCP]
  jit_idx x9
  ldrh w10,[BCP,2]
  mov x11,SLOT_SIZE
  madd x11,x9,x11,STA
  add x11,x11,STATE_SLOTS
1:
  cbz w10,2f
  str w0,[x11,SLOT_VALUE]
  str xzr,[x11,SLOT_FLAGS]
  add x11,x11,SLOT_SIZE
  sub w10,w10,1
  b 1b
2:
  ldr x30,[sp],16
  ret
// Let the interpreter run this one instruction: a copy of it in the code
// ends with JitResume, which comes back here.
Ljit_op_interp:
  str x30,[sp,-16]!
  mov w0,1
  bl Ljit_sync_acc
  bl Ljit_try_pc
  jit_emit adr x21,.+12
  jit_emit ldr x16,[x22,RT_DISPATCH]
  jit_emit br x16
  ldurh w9,[BCP,-2]
  strh w9,[J],2
  adr x10,Lop_length
  ldrb w10,[x10,x9]
  mov x11,0
2:
  cmp x11,x10
  b.HS 3f
  ldrh w12,[BCP,x11]
  strh w12,[J],2
  add x11,x11,2
  b 2b
3:
  mov w9,OP_JitResume
  strh w9,[J],2
  tst J,2
  b.EQ 4f
  strh wzr,[J],2
4:
  ldurh w9,[BCP,-2]
  cmp w9,OP_SuperSpread
  sub w9,w9,OP_SuperNew
  ccmp w9,OP_SuperForward-OP_SuperNew,0,NE
  b.HI 5f
  bl Ljit_forget_frame
5:
  ldr x30,[sp],16
// The frame is current and x23 is the accumulator: start again with all
// values in their homes.
Ljit_resumed:
  str x30,[sp,-16]!
  bl Ljit_base
  mov x1,0
5:
  str wzr,[STA,x1,lsl 2]
  add x1,x1,1
  cmp x1,64
  b.LO 5b
  // SuperRef writes its two registers behind the compiler's back.
  ldurh w0,[BCP,-2]
  cmp w0,OP_SuperRef
  b.NE 6f
  ldrsh x0,[BCP]
  mvn x0,x0
  mov x1,SLOT_SIZE
  madd x1,x0,x1,STA
  add x1,x1,STATE_SLOTS
  str wzr,[x1,SLOT_VALUE]
  str wzr,[x1,SLOT_HOME]
  str wzr,[x1,SLOT_SIZE+SLOT_VALUE]
  str wzr,[x1,SLOT_SIZE+SLOT_HOME]
6:
  jit_epoch
  bl Ljit_allocg
  mov w24,w0
  mov w1,w24
  mov w2,0
  mov w3,23
  jit_rrr mov x0,x0
  mov w0,0
  bl Ljit_def_g
  ldr x30,[sp],16
  ret

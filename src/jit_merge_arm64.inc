// The states that reach a jump target become one state. A slot whose
// values differ gets a new value in a register of its own. Each arriving
// path gets the moves that bring it to the common state.
Ljit_merge:
  sub sp,sp,96
  str x30,[sp]
  str x0,[sp,8]
  ldr x9,[CTX,JIT_LIVE]
  cbz x9,1f
  mov x0,-1
  ldr x1,[CTX,JIT_POS]
  bl Ljit_arrive
1:
  ldr x9,[sp,8]
  ldr x10,[x9,JIT_MARK_ARRIVALS]
  cbnz x10,2f
  str xzr,[CTX,JIT_LIVE]
  b Ljit_merge_done
2:
  ldr x11,[x9,JIT_MARK_FLAGS]
  tst x11,JIT_MARK_ENTRY_MASK
  b.EQ Ljit_merge_copy
  bl Ljit_acc_live
  cbz w0,Ljit_merge_resume
  tbz x11,JIT_MARK_RESUME_BIT,Ljit_merge_cancel_entry
  orr x11,x11,(1<<JIT_MARK_ACC_BIT)
  str x11,[x9,JIT_MARK_FLAGS]
Ljit_merge_resume:
  tbz x11,JIT_MARK_RESUME_BIT,Ljit_merge_fixed
  // The incoming machine code has materialized all live frame homes.
  // Merge baseline edges into this same state, without register facts.
  ldr x11,[CTX,JIT_RESUMES]
  str x11,[x9,JIT_MARK_NEXT]
  str x9,[CTX,JIT_RESUMES]
Ljit_merge_fixed:
  ldr x0,[CTX,JIT_FIXED]
  cbnz x0,Ljit_merge_alloc
  bl Ljit_assigned
  ldr x9,[sp,8]
Ljit_merge_alloc:
  ldr x0,[CTX,JIT_SSIZE]
  bl Ljit_alloc
  str x0,[sp,16]
  mov STA,x0
  jit_epoch
  ldr x10,[CTX,JIT_NSLOTS]
  ldr x11,[CTX,JIT_NREGS]
Ljit_merge_home:
  sub x10,x10,1
  cmp x10,x11
  b.EQ Ljit_merge_next_home
  mov x0,x10
  bl Ljit_live
  cbz w0,Ljit_merge_next_home
  ldr x1,[CTX,JIT_FIXED]
  ldrb w1,[x1,x10]
  mov w0,JIT_VAL_FLAG_PHI
  tbz w1,3,Ljit_merge_phi
  mov w0,JIT_VAL_FLAG_PHI|JIT_VAL_FLAG_NUM|JIT_VAL_FLAG_INT
Ljit_merge_phi:
  mov x1,x10
  bl Ljit_newval
  str w9,[x4,JIT_VAL_MERGE]
  mov x1,SLOT_SIZE
  madd x1,x10,x1,STA
  add x1,x1,STATE_SLOTS
  stp w0,w0,[x1,SLOT_VALUE]
Ljit_merge_next_home:
  cbnz x10,Ljit_merge_home
  ldr x9,[sp,8]
  ldr x9,[x9,JIT_MARK_FLAGS]
  tbz x9,JIT_MARK_ACC_BIT,Ljit_merge_paths
  mov w0,0
  mov x1,0
  bl Ljit_newval
  str w0,[STA]
  mov w1,0
  bl Ljit_setacc
  b Ljit_merge_paths
Ljit_merge_cancel_entry:
  bic x11,x11,JIT_MARK_ENTRY_MASK
  str x11,[x9,JIT_MARK_FLAGS]
Ljit_merge_copy:
  tbz x11,JIT_MARK_FIRST_BIT,3f
  // The path that arrived first has more values in registers.
2:
  ldr x0,[x10,JA_NEXT]
  cbz x0,3f
  mov x10,x0
  b 2b
3:
  ldr x0,[x10,JA_STATE]
  bl Ljit_state_copy
  str x0,[sp,16]
  mov STA,x0
  bl Ljit_acc_live
  cbnz w0,3f
  ldr x2,[CTX,JIT_NREGS]
  mov x3,SLOT_SIZE
  madd x2,x2,x3,STA
  str wzr,[x2,STATE_SLOTS+SLOT_VALUE]
3:
  // The raw data of an array stay where every path has them in the same
  // register. Jumps back to a loop header load them again if needed.
  ldr w9,[STA,STATE_EPOCH]
  ldr w10,[STA,STATE_FEPOCH]
  cmp w9,w10
  cset w17,EQ
  mov x1,0
300:
  add x2,STA,STATE_FIELDS
  add x2,x2,x1,lsl 4
  cbz w17,305f
  ldp w3,w4,[x2]
  ldr w5,[x2,8]
  cbz w3,305f
  mov w16,KEY_LEN
  cmp w4,w16
  mov w16,KEY_ELEMS
  ccmp w4,w16,4,NE
  b.NE 305f
  mov x6,0
301:
  ldr w7,[STA,x6,lsl 2]
  cmp w7,w5
  b.EQ 302f
  add x6,x6,1
  cmp x6,16
  b.LO 301b
  b 305f
302:
  ldr x7,[sp,8]
  ldr x7,[x7,JIT_MARK_ARRIVALS]
303:
  cbz x7,306f
  ldr x8,[x7,JA_STATE]
  ldr x7,[x7,JA_NEXT]
  ldr w9,[x8,STATE_EPOCH]
  ldr w10,[x8,STATE_FEPOCH]
  cmp w9,w10
  b.NE 305f
  ldr w9,[x8,x6,lsl 2]
  cbz w9,305f
  add x10,x8,STATE_FIELDS
  mov w11,8
304:
  ldp w12,w13,[x10]
  ldr w14,[x10,8]
  cmp w12,w3
  ccmp w13,w4,0,EQ
  ccmp w14,w9,0,EQ
  b.EQ 303b
  add x10,x10,16
  subs w11,w11,1
  b.NE 304b
305:
  stp xzr,xzr,[x2]
306:
  add x1,x1,1
  cmp x1,8
  b.LO 300b
  str xzr,[sp,32]
  ldr x0,[sp,8]
  ldr x10,[x0,JIT_MARK_FLAGS]
  mov x13,-1
  tbz x10,JIT_MARK_HEADER_BIT,4f
  // Move values needed only after the loop to their homes on entry.
  bl Ljit_assigned
  str x0,[sp,32]
  mov x13,x17
4:
  bl Ljit_gc_slots
  jit_epoch keep
  // Only forward edges have a complete set of predecessors.
  ldr x9,[sp,8]
  ldr x10,[x9,JIT_MARK_FLAGS]
  mov x11,0
  tbnz x10,JIT_MARK_HEADER_BIT,308f
  ldr x10,[x9,JIT_MARK_ARRIVALS]
  ldr x11,[STA,STATE_VIEWS]
307:
  cbz x11,308f
  ldr x10,[x10,JA_NEXT]
  cbz x10,308f
  ldr x12,[x10,JA_STATE]
  ldr x12,[x12,STATE_VIEWS]
  and x11,x11,x12
  b 307b
308:
  str x11,[STA,STATE_VIEWS]
  ldr w1,[STA,STATE_EPOCH]
  str w1,[STA,STATE_FEPOCH]
  str xzr,[sp,24]
Ljit_merge_slot:
  ldr x9,[sp,24]
  ldr x10,[CTX,JIT_NSLOTS]
  cmp x9,x10
  b.HS Ljit_merge_registers
  mov x0,x9
  bl Ljit_live
  ldr x9,[sp,24]
  mov x11,SLOT_SIZE
  madd x11,x9,x11,STA
  add x11,x11,STATE_SLOTS
  cbnz w0,51f
  // A dead register holds nothing: its home differs between the paths.
  str xzr,[x11,SLOT_VALUE]
  b Ljit_merge_next_slot
51:
  // What a home held before is not kept: the other paths need not have it.
  ldr w12,[x11,SLOT_VALUE]
  ldr w13,[x11,SLOT_HOME]
  cmp w13,w12
  b.EQ 52f
  str wzr,[x11,SLOT_HOME]
52:
  cbz w12,Ljit_merge_next_slot
  mov w13,0
  ldr x14,[sp,32]
  cbz x14,6f
  ldrb w13,[x14,x9]
  // A lazy value entering another loop must be made once on entry.
  ldr x1,[CTX,JIT_VALUES]
  add x1,x1,x12,lsl 4
  ldr w1,[x1,JIT_VAL_FLAGS]
  tbz w1,11,6f
  mov w13,1
6:
  ldr w15,[x11,SLOT_FLAGS]
  mov w16,SLOT_FLAG_NUM|SLOT_FLAG_BOOL
  mov w6,JIT_VAL_FLAG_INT
  ubfx w17,w13,1,2
  mov w8,1
  ldr x1,[sp,8]
  ldr x1,[x1,JIT_MARK_ARRIVALS]
7:
  cbz x1,8f
  ldr x2,[x1,JA_STATE]
  ldr w10,[x2,STATE_EPOCH]
  mov x3,SLOT_SIZE
  madd x2,x9,x3,x2
  add x2,x2,STATE_SLOTS
  // w8: every path knows the same kind of object here.
  ldr w14,[x2,SLOT_KEPOCH]
  cmp w14,w10
  ldr x14,[x2,SLOT_KIND]
  ldr x10,[x11,SLOT_KIND]
  ccmp x14,x10,0,EQ
  ldr x14,[x2,SLOT_PROTO]
  ldr x10,[x11,SLOT_PROTO]
  ccmp x14,x10,0,EQ
  csel w8,w8,wzr,EQ
  ldr w3,[x2,SLOT_VALUE]
  cmp w3,w12
  csinc w13,w13,wzr,EQ
  ldr w4,[x2,SLOT_FLAGS]
  and w15,w15,w4
  ldr x5,[CTX,JIT_VALUES]
  add x5,x5,x3,lsl 4
  ldr w5,[x5,JIT_VAL_FLAGS]
  and w6,w6,w5
  orr w4,w4,w5,lsr 1
  and w16,w16,w4
  ldr x1,[x1,JA_NEXT]
  b 7b
8:
  str wzr,[x11,SLOT_KEPOCH]
  // A loop variable that only takes results of arithmetic is a number,
  // unless that failed here before.
  bl Ljit_nospec
  cmp w0,0
  csel w17,w17,wzr,EQ
  and w1,w17,1
  orr w16,w16,w1
  // A known kind stays with a value that is the same on every path. The
  // jumps back to a loop header check it again, unless that failed before.
  cmp w13,0
  csel w8,w8,wzr,EQ
  ldr x1,[sp,8]
  ldr x1,[x1,JIT_MARK_FLAGS]
  tbz x1,JIT_MARK_HEADER_BIT,82f
  // A number on entry tells little about a variable that takes other results
  // than those of arithmetic in the loop.
  ldr x1,[sp,32]
  ldr x3,[sp,24]
  ldrb w1,[x1,x3]
  and w1,w1,ASSIGNED_NUMBER
  cmp w0,0
  ccmp w1,0,0,NE
  csel w16,wzr,w16,EQ
  cmp w17,0
  csel w6,w6,wzr,NE
  // Ljit_conform guards the initial value before moving it to an integer register.
  orr w6,w6,w17,lsr 1
  bic w15,w15,SLOT_FLAG_CHAIN
  bic w15,w15,SLOT_FLAG_PLAIN
  cmp w0,0
  csel w8,w8,wzr,EQ
82:
  str w15,[x11,SLOT_FLAGS]
  cbz w8,83f
  ldr w1,[STA,STATE_EPOCH]
  str w1,[x11,SLOT_KEPOCH]
83:
  cbz w13,Ljit_merge_next_slot
  // The jumps back to a loop header can bring other values than the entry.
  ldr x1,[sp,32]
  cbz x1,831f
  bic w15,w15,SLOT_FLAG_NUM|SLOT_FLAG_BOOL
  str w15,[x11,SLOT_FLAGS]
831:
  // All incoming edges of a forward join are known. Preserve a boolean
  // through short-circuit expressions when both arms produce one.
  mov w0,JIT_VAL_FLAG_PHI
  ldr x1,[sp,32]
  cbnz x1,84f
  and w1,w16,SLOT_FLAG_BOOL
  orr w0,w0,w1,lsl 1
84:
  and w16,w16,SLOT_FLAG_NUM
  cbz w6,85f
  mov w16,2
85:
  str x16,[sp,72]
  str x12,[sp,64]
  cbz w16,9f
  mov w0,JIT_VAL_FLAG_PHI|JIT_VAL_FLAG_NUM
9:
  ldr x1,[sp,24]
  bl Ljit_newval
  str x0,[sp,48]
  ldr x1,[CTX,JIT_VALUES]
  add x1,x1,x0,lsl 4
  ldr x2,[sp,8]
  str w2,[x1,JIT_VAL_MERGE]
  // Take the register of the old value if nothing else holds it.
  ldr x9,[sp,24]
  mov x11,SLOT_SIZE
  madd x11,x9,x11,STA
  str wzr,[x11,STATE_SLOTS+SLOT_VALUE]
  ldr x0,[sp,64]
  bl Ljit_held
  ldr x16,[sp,72]
  ldr x12,[sp,64]
  ldr x13,[sp,48]
  mov x14,STA
  mov x15,16
  cmp w16,2
  b.NE 91f
  orr w13,w13,INT_EXACT
  b 10f
91:
  cbz w16,10f
  add x14,STA,STATE_FMAP
  mov x15,30
10:
  mov w7,0
  // Header slots already hold the merged values on every path.
  ldr x1,[CTX,JIT_NREGS]
  ldr x9,[sp,24]
  cmp x9,x1
  b.HI 15f
  cbnz w0,13f
  mov x1,0
11:
  ldr w2,[x14,x1,lsl 2]
  and w2,w2,0x7fffffff
  cmp w2,w12
  b.NE 12f
  str w13,[x14,x1,lsl 2]
  mov w7,1
12:
  add x1,x1,1
  cmp x1,x15
  b.LO 11b
  // The old value is dead: free its other registers.
  mov x1,0
121:
  ldr w2,[STA,x1,lsl 2]
  and w2,w2,0x7fffffff
  cmp w2,w12
  b.NE 122f
  str wzr,[STA,x1,lsl 2]
122:
  add x1,x1,1
  cmp x1,64
  b.LO 121b
  cbnz w7,15f
13:
  // Leave x12–x15 for temporaries when assigning new registers at a
  // join. The accumulator has no frame home and needs a register.
  ldr x1,[CTX,JIT_NREGS]
  cmp x9,x1
  ccmp x15,16,0,NE
  mov x1,12
  csel x15,x1,x15,EQ
  mov x1,0
14:
  ldr w2,[x14,x1,lsl 2]
  cbnz w2,141f
  str w13,[x14,x1,lsl 2]
  mov w7,1
  b 15f
141:
  add x1,x1,1
  cmp x1,x15
  b.LO 14b
15:
  tbz w13,31,151f
  and w13,w13,0x7fffffff
  cbz w7,151f
  ldr x1,[CTX,JIT_VALUES]
  add x1,x1,x13,lsl 4
  mov w2,JIT_VAL_FLAG_PHI|JIT_VAL_FLAG_NUM|JIT_VAL_FLAG_INT
  str w2,[x1,JIT_VAL_FLAGS]
151:
  ldr x9,[sp,24]
  mov x11,SLOT_SIZE
  madd x11,x9,x11,STA
  add x11,x11,STATE_SLOTS
  str w13,[x11,SLOT_VALUE]
  mov w1,0
  cbz w16,16f
  mov w1,SLOT_FLAG_NUM
16:
  ldr w2,[x11,SLOT_FLAGS]
  bic w2,w2,SLOT_FLAG_ARRAY
  orr w1,w1,w2
  str w1,[x11,SLOT_FLAGS]
  str wzr,[x11,SLOT_HOME]
  cbnz w7,Ljit_merge_next_slot
  // Only the accumulator lacks a home. Frame header slots are
  // immutable or written through. A home has no back-edge guard.
  ldr x1,[CTX,JIT_NREGS]
  cmp x9,x1
  b.NE 152f
  ldr x1,[sp,32]
  cbnz x1,Ljit_fail
  b Ljit_merge_next_slot
152:
  str w13,[x11,SLOT_HOME]
  ldr x1,[sp,32]
  cbz x1,Ljit_merge_next_slot
  str wzr,[x11,SLOT_FLAGS]
  ldr x1,[CTX,JIT_VALUES]
  add x1,x1,x13,lsl 4
  mov w2,JIT_VAL_FLAG_PHI
  str w2,[x1,JIT_VAL_FLAGS]
Ljit_merge_next_slot:
  ldr x9,[sp,24]
  add x9,x9,1
  str x9,[sp,24]
  b Ljit_merge_slot
Ljit_merge_registers:
  bl Ljit_gc
  // A float register is kept only if every path knows a number.
  str xzr,[sp,24]
21:
  ldr x9,[sp,24]
  cmp x9,30
  b.HS 30f
  add x10,STA,STATE_FMAP
  ldr w12,[x10,x9,lsl 2]
  cbz w12,29f
  ldr x1,[CTX,JIT_VALUES]
  add x1,x1,x12,lsl 4
  ldr w2,[x1,JIT_VAL_FLAGS]
  tbnz w2,1,29f
  add x1,STA,STATE_SLOTS
  ldr x2,[CTX,JIT_NSLOTS]
22:
  ldr w3,[x1,SLOT_VALUE]
  cmp w3,w12
  b.NE 23f
  ldr w3,[x1,SLOT_FLAGS]
  tbnz w3,0,29f
23:
  add x1,x1,SLOT_SIZE
  subs x2,x2,1
  b.NE 22b
  str wzr,[x10,x9,lsl 2]
  mov w0,w12
  mov w2,0
  bl Ljit_locate
  tbz w4,31,29f
  mov x1,0
24:
  ldr w2,[STA,x1,lsl 2]
  cbnz w2,25f
  str w12,[STA,x1,lsl 2]
  b 29f
25:
  add x1,x1,1
  cmp x1,16
  b.LO 24b
29:
  ldr x9,[sp,24]
  add x9,x9,1
  str x9,[sp,24]
  b 21b
30:
  // Only the accumulator has no frame home. If it lost its register,
  // free a tagged register before assigning the remaining homes.
  ldr x9,[CTX,JIT_NREGS]
  mov x11,SLOT_SIZE
  madd x11,x9,x11,STA
  ldr w0,[x11,STATE_SLOTS+SLOT_VALUE]
  cbz w0,33f
  mov w2,0
  bl Ljit_locate
  tbz w4,31,33f
  ldr x2,[CTX,JIT_VALUES]
  mov x3,0
31:
  ldr w4,[STA,x3,lsl 2]
  tbnz w4,31,32f
  add x5,x2,x4,lsl 4
  ldr w4,[x5,JIT_VAL_FLAGS]
  tbz w4,4,34f
32:
  add x3,x3,1
  cmp x3,16
  b.LO 31b
  b Ljit_fail
34:
  str w0,[STA,x3,lsl 2]
33:
  // A live register whose value has no place left in the common state
  // (it was in the home of a register that is dead here) takes its own home.
  str xzr,[sp,24]
301:
  ldr x9,[sp,24]
  ldr x10,[CTX,JIT_NREGS]
  cmp x9,x10
  b.HS 304f
  mov x0,x9
  bl Ljit_live
  cbz w0,303f
  ldr x9,[sp,24]
  mov x11,SLOT_SIZE
  madd x11,x9,x11,STA
  add x11,x11,STATE_SLOTS
  ldp w0,w1,[x11,SLOT_VALUE]
  cbz w0,303f
  cmp w0,w1
  b.EQ 303f
  mov w2,0
  bl Ljit_locate
  tbz w4,31,303f
  str w0,[x11,SLOT_HOME]
303:
  ldr x9,[sp,24]
  add x9,x9,1
  str x9,[sp,24]
  b 301b
304:
Ljit_merge_paths:
  // The path from above first, then the label, then the jumps.
  ldr x9,[sp,8]
  ldr x10,[x9,JIT_MARK_ARRIVALS]
  ldr x11,[x10,JA_SITE]
  cmn x11,1
  b.NE 31f
  ldr STA,[x10,JA_STATE]
  ldr x0,[sp,16]
  mov x1,x9
  bl Ljit_conform
  ldr x0,[sp,16]
  ldr x1,[sp,8]
  bl Ljit_clear_homes
31:
  bl Ljit_here
  str x0,[sp,56]
  ldr x9,[sp,8]
  str x0,[x9,JIT_MARK_LABEL]
  ldr x10,[x9,JIT_MARK_FLAGS]
  tbz x10,JIT_MARK_ACC_BIT,311f
  jit_emit mov x0,x23
311:
  ldr x10,[x9,JIT_MARK_ARRIVALS]
32:
  cbz x10,40f
  str x10,[sp,40]
  ldr x11,[x10,JA_SITE]
  cmn x11,1
  b.EQ 39f
  bl Ljit_cold_begin
  bl Ljit_here
  str x0,[sp,64]
  str J,[sp,80]
  ldr x10,[sp,40]
  ldr STA,[x10,JA_STATE]
  ldr x0,[sp,16]
  ldr x1,[sp,8]
  bl Ljit_conform
  ldr x9,[sp,80]
  cmp J,x9
  b.NE 33f
  bl Ljit_cold_end
  ldr x10,[sp,40]
  ldr x0,[x10,JA_SITE]
  ldr x1,[sp,56]
  bl Ljit_fix
  b 39f
33:
  bl Ljit_here
  ldr x1,[sp,56]
  bl Ljit_fix
  mov w0,0x14000000
  str w0,[J],4
  bl Ljit_cold_end
  ldr x10,[sp,40]
  ldr x0,[x10,JA_SITE]
  ldr x1,[sp,64]
  bl Ljit_fix
39:
  ldr x10,[sp,40]
  ldr x10,[x10,JA_NEXT]
  b 32b
40:
  ldr x9,[sp,8]
  ldr x0,[sp,16]
  str x0,[x9,JIT_MARK_STATE]
  str xzr,[x9,JIT_MARK_ARRIVALS]
  mov STA,x0
  ldr x10,[x9,JIT_MARK_FLAGS]
  tbz x10,JIT_MARK_HEADER_BIT,41f
  bl Ljit_state_copy
  mov STA,x0
41:
  mov x9,1
  str x9,[CTX,JIT_LIVE]
  ldr x9,[CTX,JIT_POS]
  str x9,[CTX,JIT_DPOS]
Ljit_merge_done:
  ldr x30,[sp]
  add sp,sp,96
  ret

// Clear the frame homes that a loop does not keep up to date. They would keep
// old values alive for as long as it runs, such as the start of a growing
// list. An inner loop clears only its variables, since it can start often.
// In: x0 = common state, x1 = its merge record
// Clobbers: x0-x7, x9-x13 and flags
Ljit_clear_homes:
  ldr x9,[x1,JIT_MARK_FLAGS]
  tbz x9,JIT_MARK_HEADER_BIT,9f
  stp x30,x0,[sp,-16]!
  ldr x12,[x1,JIT_MARK_POS]
  ldr x13,[x1,JIT_MARK_END]
  ldr x9,[CTX,JIT_LOOPS]
  mov w10,0
1:
  // x10 = 1 inside another loop
  cbz x9,2f
  ldr x1,[x9,JIT_MARK_POS]
  ldr x2,[x9,JIT_MARK_END]
  cmp x1,x12
  ccmp x2,x13,0,LO
  cinc w10,w10,HI
  ldr x9,[x9,JIT_MARK_NEXT]
  b 1b
2:
  // Dead slots can hold incoming arguments.
  ldr x9,[CTX,JIT_ARGS]
  orr x10,x10,x9
  mov x11,0
  // The end of the last store of a single home
  mov x12,0
3:
  ldr x9,[CTX,JIT_NREGS]
  cmp x11,x9
  b.HS 8f
  ldr x9,[sp,8]
  mov x0,SLOT_SIZE
  madd x9,x11,x0,x9
  add x9,x9,STATE_SLOTS
  ldp w0,w1,[x9,SLOT_VALUE]
  cbnz w1,7f
  cbz w0,4f
  ldr x1,[CTX,JIT_VALUES]
  add x1,x1,x0,lsl 4
  ldr w1,[x1,JIT_VAL_FLAGS]
  mov w2,JIT_VAL_FLAG_NUM|JIT_VAL_FLAG_BOOL|JIT_VAL_FLAG_CONST
  tst w1,w2
  b.NE 7f
  b 5f
4:
  cbnz x10,7f
  mov x0,x11
  bl Ljit_live
  cbnz w0,7f
5:
  mov x0,x11
  bl Ljit_homeoff
  cmp x12,J
  b.NE 6f
  cmp x3,504
  b.HI 6f
  // The slot before this one has the next home.
  jit_ins str xzr,[x21]
  lsr x1,x3,3
  add x1,x1,1
  ldur w2,[J,-4]
  orr w1,w0,w1,lsl 10
  cmp w1,w2
  b.NE 6f
  jit_ins stp xzr,xzr,[x21]
  orr w0,w0,w3,lsl 12
  stur w0,[J,-4]
  b 7f
6:
  mov w1,31
  mov w2,21
  jit_mem str x0,[x0]
  mov x12,J
7:
  add x11,x11,1
  b 3b
8:
  ldp x30,x0,[sp],16
9:
  ret

#include "jit_merge_moves_arm64.inc"

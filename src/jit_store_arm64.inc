// Add a field. The first add to an object checks its kind and its
// prototypes; adds that follow only store.
Ljit_op_SetNamedAdd:
  str x30,[sp,-32]!
  bl Ljit_nospec
  str x0,[CTX,JIT_CHECKED]
  cbz w0,0f
  bl Ljit_set_begin
  b 1f
0:
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  mov w24,w0
  bl Ljit_receiver
  ldrsh x0,[BCP]
  jit_idx x0
  str x0,[sp,16]
  mov x1,SLOT_SIZE
  madd x1,x0,x1,STA
  add x1,x1,STATE_SLOTS
  ldr w3,[x1,SLOT_FLAGS]
  tbz w3,2,1f
  ldr x4,[x1,SLOT_PROTO]
  ldr x5,[BCP,24]
  cmp x4,x5
  b.NE 1f
  add x6,CTX,JIT_CHAIN
  ldp x4,x5,[x6]
  ldp x2,x3,[BCP,32]
  cmp x4,x2
  ccmp x5,x3,0,EQ
  b.NE 1f
  ldp x4,x5,[x6,16]
  ldp x2,x3,[BCP,48]
  cmp x4,x2
  ccmp x5,x3,0,EQ
  b.EQ 2f
1:
  bl Ljit_add_field
  b 20f
2:
  bl Ljit_transition
20:
  ldr x9,[CTX,JIT_CHECKED]
  cbz x9,21f
  str xzr,[CTX,JIT_CHECKED]
  bl Ljit_set_cold
  ldr x30,[sp],32
  ret
21:
  // Only this object keeps what is known.
  jit_epoch
  ldr x0,[sp,16]
  mov x1,SLOT_SIZE
  madd x1,x0,x1,STA
  ldr w0,[x1,STATE_SLOTS+SLOT_VALUE]
  ldr w4,[STA,STATE_EPOCH]
  ldr x2,[BCP,16]
  ldr x6,[BCP,24]
  add x1,STA,STATE_SLOTS
  ldr x5,[CTX,JIT_NSLOTS]
3:
  ldr w3,[x1,SLOT_VALUE]
  cmp w3,w0
  b.NE 4f
  str w4,[x1,SLOT_KEPOCH]
  str x2,[x1,SLOT_KIND]
  str x6,[x1,SLOT_PROTO]
  ldr w3,[x1,SLOT_FLAGS]
  orr w3,w3,SLOT_FLAG_CHAIN
  str w3,[x1,SLOT_FLAGS]
4:
  add x1,x1,SLOT_SIZE
  subs x5,x5,1
  b.NE 3b
  add x6,CTX,JIT_CHAIN
  ldp x2,x3,[BCP,32]
  stp x2,x3,[x6]
  ldp x2,x3,[BCP,48]
  stp x2,x3,[x6,16]
  ldr x30,[sp],32
  ret
// Register a transition's prototypes as dependencies of the code.
// In:  BCP = record, x8 = 1 if the caller can guard the kind of the
//      immediate prototype, which a shaped one needs
// Out: x0 = 0 if the record cannot be watched, x8 = 2 if that guard is needed
// Clobbers: x1, x2, x9-x15 and flags
Ljit_watch_add:
  mov x8,0
Ljit_watch_shaped:
  // Deep transitions include GC in their epoch. Only a current record
  // can be used to register every dictionary up to Object.prototype.
  ldr x0,[CTX,JIT_OPT]
  cbz x0,14f
  ldr x2,[BCP,56]
  and x1,x2,0x7fffffffffffffff
  tbnz x2,63,10f
  // Only an instruction has the full epoch, a record of a mixed store
  // does not.
  ldr x0,[S,SHAPE_BASE]
  sub x0,BCP,x0
  lsr x0,x0,24
  cbz x0,14f
  ldr w1,[BCP,IC_SET_EPOCH]
10:
  ldr x0,[S,MEMBER_EPOCH]
  cmp x0,x1
  b.NE 14f
  ldr x0,[S,OBJECT_PROTO]
  ldr x1,[BCP,48]
  cmp x0,x1
  b.NE 14f
  add x9,S,OBJECT_PROTO
  ldr x10,[BCP,24]
  and x10,x10,0xffffffffffff
  cmp x10,x9
  b.EQ 15f
  sub x0,x10,S
  cmp x0,COMPACT_SIZE
  b.LO 14f
  ldr x0,[x10]
  ldr x1,[BCP,32]
  cmp x0,x1
  b.NE 14f
  // For polymorphic stores keep short chains on the refreshable
  // transition path. Only a deep chain needs the extra dependencies.
  ldr x0,[x10,PROTO]
  mov x1,ObjTag
  eor x0,x0,x1
  cmp x0,x9
  cset x0,NE
  cmp x0,x2,lsr 63
  b.NE 14f
  ldr x0,[x10]
  cbnz x0,11f
  cbz x8,14f
  ldr x0,[x10,8]
  cbz x0,14f
  ldr x1,[BCP,40]
  cmp x0,x1
  b.NE 14f
  mov x8,2
  b 13f
11:
  bic x8,x8,1
12:
  ldp x0,x1,[x10]
  cbz x0,14f
  cbnz x1,14f
13:
  mov x11,0
  str x30,[sp,-16]!
  bl Ljit_depend
  ldr x30,[sp],16
  cbz x0,14f
  ldr x10,[x10,PROTO]
  mov x1,ObjTag
  eor x10,x10,x1
  sub x0,x10,S
  cmp x0,OBJECT_PROTO
  b.EQ 15f
  cmp x0,COMPACT_SIZE
  b.LO 14f
  mov x1,SCRIPT_BYTES
  cmp x0,x1
  b.LO 12b
  b 14f
15:
  mov x11,0
  b Ljit_depend
14:
  mov x0,0
  ret
Ljit_add_field:
  str x30,[sp,-16]!
  mov w1,30
  ldr x2,[BCP,24]
  bl Ljit_imm
  jit_emit ldr x17,[x16,16]
  jit_emit cmp x17,x30
  b 1f
Ljit_add_checked:
  str x30,[sp,-16]!
1:
  jit_emit ldr x17,[x16]
  jit_emit ccmp x17,0,0,EQ
  jit_emit ldr x17,[x16,24]
  jit_emit and x17,x17,1
  jit_emit ccmp x17,0,0,EQ
  bl Ljit_guard_ne
  mov x8,1
  bl Ljit_watch_shaped
  cbz x0,2f
  tbz x8,1,1f
  // Changes of a shaped prototype do not reach the code.
  mov w1,30
  ldr x2,[BCP,24]
  and x2,x2,0xffffffffffff
  bl Ljit_imm
  jit_emit ldr x17,[x30,8]
  mov w1,30
  ldr x2,[BCP,40]
  bl Ljit_imm
  jit_emit cmp x17,x30
  bl Ljit_guard_ne
  b 1f
2:
  jit_emit and x30,x30,0xffffffffffff
  ldr x2,[BCP,56]
  tbnz x2,63,13f
  ldr x2,[BCP,24]
  and x2,x2,0xffffffffffff
  sub x2,x2,S
  cmp x2,OBJECT_PROTO
  b.EQ 13f
  jit_emit ldr x17,[x30,PROTO]
  add x2,S,OBJECT_PROTO
  mov x3,ObjTag
  orr x2,x2,x3
  mov w1,23
  bl Ljit_imm
  jit_emit cmp x17,x23
13:
  jit_emit ldp x17,x23,[x30]
  // Without a cold path the adds that follow rely on this check, so it is
  // for the record as it is now.
  ldr x0,[CTX,JIT_OPT]
  ldr x1,[CTX,JIT_CHECKED]
  cmp x0,0
  ccmp x1,0,4,EQ
  b.EQ 14f
  // The record is data: when a lookup renews it, the code goes on with it.
  // Its kind and prototype stay.
  mov x2,BCP
  mov w1,30
  bl Ljit_imm
  jit_emit ldr x21,[x30,32]
  jit_emit ccmp x17,x21,0,EQ
  jit_emit ldp x21,x17,[x30,40]
  jit_emit ccmp x23,x21,0,EQ
  jit_emit ldr x23,[x22,OBJECT_PROTO]
  jit_emit ccmp x23,x17,0,EQ
  jit_emit ldr x17,[x22,MEMBER_EPOCH]
  ldr x2,[BCP,56]
  tbnz x2,63,131f
  jit_emit ldr x23,[x22,GC_COUNT]
  jit_emit sub x17,x17,x23
  b 132f
131:
  jit_emit orr x17,x17,0x8000000000000000
132:
  jit_emit ldr x23,[x30,56]
  jit_emit ccmp x17,x23,0,EQ
  bl Ljit_base
  bl Ljit_guard_ne
  b 1f
14:
  mov w1,30
  ldr x2,[BCP,32]
  bl Ljit_imm
  jit_emit ccmp x17,x30,0,EQ
  mov w1,30
  ldr x2,[BCP,40]
  bl Ljit_imm
  jit_emit ccmp x23,x30,0,EQ
  jit_emit ldr x17,[x22,OBJECT_PROTO]
  mov w1,30
  ldr x2,[BCP,48]
  bl Ljit_imm
  jit_emit ccmp x17,x30,0,EQ
  jit_emit ldr x17,[x22,MEMBER_EPOCH]
  ldr x2,[BCP,56]
  tbnz x2,63,11f
  jit_emit ldr x30,[x22,GC_COUNT]
  jit_emit sub x17,x17,x30
  mov w1,30
  ldr x0,[S,SHAPE_BASE]
  sub x0,BCP,x0
  lsr x0,x0,24
  cbz x0,10f
  bl Ljit_imm
  b 12f
10:
  mov x2,BCP
  bl Ljit_imm
  jit_emit ldr x30,[x30,56]
  b 12f
11:
  // A checked transition is never reassigned to another receiver.
  // It can refresh its guards after GC without recompiling the site.
  mov x2,BCP
  mov w1,30
  bl Ljit_imm
  jit_emit ldr x30,[x30,56]
  jit_emit orr x17,x17,0x8000000000000000
12:
  jit_emit ccmp x17,x30,0,EQ
  bl Ljit_guard_ne
  b 1f
Ljit_transition:
  str x30,[sp,-16]!
1:
  mov w1,17
  ldr x2,[BCP,16]
  bl Ljit_imm
  jit_ins str x17,[x16,8]
  bl Ljit_heap_store
  ldr w3,[BCP,4]
  mov w1,w24
  mov w2,16
  bl Ljit_heap_field
  ldr x2,[BCP,16]
  ldr x30,[sp],16
  // The guard of an empty record never passes.
  ands x3,x2,0xffffffffffff
  b.EQ 9f
  ldr x3,[x3]
  sub x3,x3,8
  mov w1,w24
  b Ljit_fact
9:
  ret
// Join the value in w24 at an own store with a single kind.
Ljit_fact_site:
  ldr x2,[BCP,8]
  ldr w3,[BCP,4]
// The same for kind x2 and offset w3 of the store.
Ljit_fact_kind:
  sub w4,w3,OBJ_HEADER
  mov w5,OUTLINE_KIND
  cmp x5,x2,lsr 48
  csel w3,w3,w4,EQ
  mov w1,w24
  b Ljit_fact
// Leave, or take the cold path of a checked store, on NE.
Ljit_guard_ne:
  ldr x1,[CTX,JIT_CHECKED]
  mov w0,1
  cbz x1,Ljit_guard
  mov w0,0x54000000
  add w0,w0,1
  b Ljit_bcold
Ljit_set_begin:
  str x30,[sp,-16]!
  bl Ljit_set_receiver
  ldr x2,[BCP,8]
  ldr x30,[sp],16
  b Ljit_chain_cmp
// The value and the receiver of a checked store: w24 and x16, which has
// no tag. Its kind is in x17. Other values take the cold path.
Ljit_set_receiver:
  str x30,[sp,-16]!
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  mov w24,w0
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_greg
  str x0,[sp,8]
  bl Ljit_next_stub
  ldr x2,[sp,8]
  mov w1,0
  mov w3,0
  jit_rrr eor x16,x0,x27
  jit_emit sub x17,x16,x22
  jit_emit cmp x17,x24
  mov w0,0x54000000
  add w0,w0,2
  bl Ljit_bcold
  jit_emit ldr x17,[x16,8]
  ldr x30,[sp],16
  ret
// Check each kind before storing to its field. A miss in an inlined
// setter leaves at the call, like a miss in an inlined getter.
Ljit_op_SetNamedPoly:
  str x30,[sp,-16]!
  bl Ljit_set_receiver
  bl Ljit_poly_store
  ldr x30,[sp],16
  b Ljit_set_cold
Ljit_poly_store:
  str x30,[sp,-112]!
  ldr w9,[BCP,4]
  cmp w9,2
  b.NE 90f
  ldp x8,x9,[BCP,IC_SET_KINDS]
  lsr x10,x8,48
  lsr x11,x9,48
  cmp x10,SHAPE_KIND
  ccmp x11,x10,0,EQ
  b.NE 90f
  // The merged store does not know its layout.
  .irp slot,0,1
    ldr x2,[BCP,IC_SET_KINDS+8*\slot]
    ldr w3,[BCP,IC_SET_OFFSETS+4*\slot]
    sub w3,w3,OBJ_HEADER
    bl Lfact_find
    tbz x4,FACT_ANY_BIT,90f
  .endr
  ldp w10,w11,[BCP,IC_SET_OFFSETS]
  ldr x12,[BCP,IC_SET_ADD]
  bl Ljit_pair
  bl Ljit_heap_field
  cbz x12,9f
  str J,[sp,24]
  jit_emit b .
  mov x0,x12
  bl Ljit_patch
  ldr x9,[BCP,IC_SET_ADD]
  mov x10,1
  b 42f
9:
  ldr x30,[sp],112
  ret
90:
  mov x10,0
  ldr w11,[BCP,4]
  cbz w11,41f
1:
  add x11,BCP,IC_SET_KINDS
  ldr x2,[x11,x10,lsl 3]
  lsr x12,x2,48
  mov w1,30
  bl Ljit_imm
  jit_emit cmp x17,x30
  ldr w11,[BCP,4]
  add x13,x10,1
  ldr x9,[BCP,IC_SET_ADD]
  cmp x13,x11
  ccmp x9,0,0,EQ
  b.NE 11f
  // After four own shapes, baseline can reuse the shared key cache.
  // Inlined setters use the callee's constants and must exit here.
  cmp x11,4
  b.NE 2f
  ldr x9,[CTX,JIT_OPT]
  cbnz x9,2f
11:
  str J,[sp,8]
  jit_emit b.NE .
  b 3f
2:
  stp x10,x12,[sp,8]
  mov w0,0x54000000
  add w0,w0,1
  bl Ljit_bcold
  ldp x10,x12,[sp,8]
  str xzr,[sp,8]
3:
  cmp x12,OUTLINE_KIND
  b.NE 4f
  jit_emit ldr x16,[x16,32]
4:
  add x11,BCP,IC_SET_OFFSETS
  ldr w3,[x11,x10,lsl 2]
  mov w1,w24
  mov w2,16
  bl Ljit_heap_field
  add x11,BCP,IC_SET_KINDS
  ldr x2,[x11,x10,lsl 3]
  add x11,BCP,IC_SET_OFFSETS
  ldr w3,[x11,x10,lsl 2]
  bl Ljit_fact_kind
  ldr x9,[sp,8]
  cbz x9,5f
  add x11,sp,24
  str J,[x11,x10,lsl 3]
  jit_emit b .
  mov x0,x9
  bl Ljit_patch
  add x10,x10,1
  ldr w11,[BCP,4]
  cmp x10,x11
  b.LO 1b
41:
  ldr x9,[BCP,IC_SET_ADD]
  cbnz x9,42f
  str x10,[sp,16]
  bl Ljit_mega_store
  jit_ins str x0,[x16,x23]
  orr w0,w0,w24
  bl Ljit_heap_store
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_greg
  mov w2,w0
  mov w1,17
  mov w3,0
  jit_rrr eor x0,x0,x27
  mov w1,w24
  adr x2,Lfact_stub_slot
  bl Ljit_fact_call
  ldr x10,[sp,16]
  b 5f
42:
  // Guard the receiver shape and prototype before applying a transition.
  ldr x9,[CTX,JIT_CHECKED]
  stp x9,x10,[sp,8]
  str BCP,[CTX,JIT_CHECKED]
  str BCP,[sp,80]
  ldr BCP,[BCP,IC_SET_ADD]
  // Hash entries are replaced on collisions. Check the record before
  // reading the prototype and load the transition from that same slot.
  tbz BCP,0,70f
  sub x2,BCP,1
  mov w1,30
  bl Ljit_imm
  output_begin
    ldr x23,[x16,PROTO]
    interp_transition_index x23,x23,x17
  output_end
  jit_emit add x30,x30,x23,lsl 6
  jit_emit ldr x23,[x30,8]
  jit_emit cmp x17,x23
  jit_emit ldr x17,[x16,PROTO]
  jit_emit ldr x23,[x30,24]
  jit_emit ccmp x17,x23,0,EQ
  jit_emit ldr x23,[x30,56]
  jit_emit ldr x17,[x22,MEMBER_EPOCH]
  jit_emit orr x17,x17,0x8000000000000000
  jit_emit ccmp x17,x23,0,EQ
  bl Ljit_guard_ne
  jit_emit ldr x17,[x16,PROTO]
  jit_emit eor x17,x17,x27
  jit_emit ldr x23,[x30,40]
  jit_emit ldr x17,[x17,8]
  jit_emit cmp x17,x23
  jit_emit ldr x17,[x16,PROTO]
  jit_emit eor x17,x17,x27
  jit_emit ldr x17,[x17]
  jit_emit ldr x23,[x30,32]
  jit_emit ccmp x17,x23,0,EQ
  jit_emit ldr x23,[x30,48]
  jit_emit ldr x17,[x22,OBJECT_PROTO]
  jit_emit ccmp x17,x23,0,EQ
  jit_emit ldr x17,[x16]
  jit_emit ccmp x17,0,0,EQ
  jit_emit ldr x17,[x16,24]
  jit_emit and x17,x17,1
  jit_emit ccmp x17,0,0,EQ
  bl Ljit_guard_ne
  jit_emit ldr x17,[x30,16]
  jit_ins str x17,[x16,8]
  bl Ljit_heap_store
  jit_emit ldr w23,[x30,4]
  jit_ins str x0,[x16,x23]
  orr w0,w0,w24
  bl Ljit_heap_store
  jit_emit ldr x17,[x30,16]
  mov w1,w24
  bl Ljit_fact_loaded
  b 69f
70:
  ldr w9,[BCP]
71:
  subs w9,w9,1
  b.EQ 7f
  str w9,[sp,88]
  ldr x2,[BCP,8]
  mov w1,30
  bl Ljit_imm
  jit_emit cmp x17,x30
  jit_emit ldr x23,[x16,PROTO]
  ldr x2,[BCP,24]
  mov w1,30
  bl Ljit_imm
  jit_emit ccmp x23,x30,0,EQ
  str J,[sp,16]
  jit_emit b.NE .
  str x10,[sp,96]
  bl Ljit_add_checked
  ldr x10,[sp,96]
  add x11,sp,24
  str J,[x11,x10,lsl 3]
  jit_emit b .
  add x10,x10,1
  ldr x0,[sp,16]
  bl Ljit_patch
  add BCP,BCP,64
  ldr w9,[sp,88]
  b 71b
7:
  str x10,[sp,16]
  ldr x2,[BCP,8]
  bl Ljit_chain_cmp
  bl Ljit_add_field
69:
  ldr BCP,[sp,80]
  ldp x9,x10,[sp,8]
  str x9,[CTX,JIT_CHECKED]
5:
  cbz x10,8f
  add x11,sp,24
6:
  sub x10,x10,1
  ldr x0,[x11,x10,lsl 3]
  bl Ljit_patch
  cbnz x10,6b
8:
  ldr x30,[sp],112
  ret
// The cold path of a checked store: the generic store, then back.
Ljit_set_cold:
  str x30,[sp,-16]!
  bl Ljit_here
  str x0,[sp,8]
  bl Ljit_cold_begin
  bl Ljit_set_generic
  bl Ljit_here
  ldr x1,[sp,8]
  bl Ljit_fix
  mov w0,0x14000000
  str w0,[J],4
  bl Ljit_cold_end
  ldr x30,[sp],16
  ret
// A store to a field at a site that left the function before.
Ljit_set_checked:
  str x30,[sp,-16]!
  bl Ljit_set_begin
  ldurh w9,[BCP,-2]
  cmp w9,OP_SetNamedOutline
  b.NE 1f
  jit_emit ldr x16,[x16,32]
1:
  ldr w3,[BCP,4]
  mov w1,w24
  mov w2,16
  bl Ljit_heap_field
  bl Ljit_fact_site
  bl Ljit_set_cold
  ldr x30,[sp],16
  ret
// x2 = constant: leave unless x17 equals it.
Ljit_cmp_imm:
  ldr x1,[CTX,JIT_CHECKED]
  cbnz x1,Ljit_chain_cmp
  str x30,[sp,-16]!
  mov w1,30
  bl Ljit_imm
  jit_emit cmp x17,x30
  mov w0,1
  bl Ljit_guard
  ldr x30,[sp],16
  ret

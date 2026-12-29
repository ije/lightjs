// The receiver of a named load without its tag in x16 and its kind in
// x17, the result register in w24. Values that are no local objects take
// the cold path.
Ljit_get_begin:
  str x30,[sp,-16]!
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_greg
  str x0,[sp,8]
  bl Ljit_allocg
  mov w24,w0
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
// The cold path of a named load and its result.
Ljit_get_end:
  str x30,[sp,-16]!
  bl Ljit_here
  str x0,[sp,8]
  bl Ljit_cold_begin
  bl Ljit_save
  ldrsh x0,[BCP]
  jit_idx x0
  ldurh w9,[BCP,-2]
  cmp w9,OP_InstanceOf
  b.NE 11f
  mov w1,1
  bl Ljit_argslot
  ldr x0,[CTX,JIT_NREGS]
  mov w1,0
  bl Ljit_argslot
  mov w1,2
  mov x2,BCP
  bl Ljit_imm
  jit_emit ldr x16,[x22,RT_INSTANCE]
  jit_emit blr x16
  bl Ljit_restore
  jit_emit add x17,x25,3
  jit_emit cmp x16,x17
  b 3f
11:
  mov w1,0
  bl Ljit_argslot
  mov w1,1
  mov x2,BCP
  ldurh w9,[BCP,-2]
  cmp w9,OP_GetNamedMega
  b.NE 1f
  ldrh w9,[BCP,2]
  ldr x2,[CTX,JIT_DESC]
  ldr x2,[x2,FNDESC_CONSTS]
  add x2,x2,x9,lsl 3
  bl Ljit_imm
  jit_emit ldr x16,[x22,RT_MEGA]
  b 2f
1:
  bl Ljit_imm
  jit_emit ldr x16,[x22,RT_GET]
2:
  jit_emit blr x16
  bl Ljit_restore
  mov w1,w24
  mov w2,0
  mov w3,16
  jit_rrr mov x0,x0
3:
  bl Ljit_here
  ldr x1,[sp,8]
  bl Ljit_fix
  mov w0,0x14000000
  str w0,[J],4
  bl Ljit_cold_end
  jit_epoch
0:
  ldurh w9,[BCP,-2]
  cmp w9,OP_InstanceOf
  b.EQ 4f
  mov w0,0
  bl Ljit_def_g
4:
  ldr x30,[sp],16
  ret
// BCP = a case with a field of the prototype. The kind is checked.
Ljit_get_proto:
  str x30,[sp,-16]!
  jit_emit ldr x17,[x16,16]
  ldr x2,[BCP,16]
  bl Ljit_chain_cmp
  b 1f
Ljit_matched_proto:
  str x30,[sp,-16]!
1:
  jit_emit ldr x17,[x16]
  mov x2,0
  bl Ljit_chain_cmp
  mov w1,16
  ldr x2,[BCP,16]
  and x2,x2,0xffffffffffff
  bl Ljit_imm
  jit_emit ldr x17,[x16,8]
  ldr x2,[BCP,24]
  bl Ljit_chain_cmp
  ldr w3,[BCP,4]
  mov w1,w24
  mov w2,16
  jit_mem ldr x0,[x0]
  ldr x30,[sp],16
  ret
// The value slot of the descriptor whose value, getter or setter a record reads.
.macro chain_value dst,rec,tmp
  ldr \dst,[\rec]
  ldr \tmp,[\rec,IC_CHAIN_TRACKED]
  tbz \tmp,1,981f
  sub \dst,\dst,PROP_SETTER-PROP_VALUE
981:
.endm
Ljit_watch_chain:
  // A nonempty plain dictionary keeps a stable descriptor address.
  // Register its owner and any intervening dictionaries. Invalidation
  // covers structural changes and replacement of function values.
  ldr x9,[BCP,32]
  ldr x10,[x9,IC_CHAIN_OWNER]
  cbz x10,90f
  ldr w11,[BCP,4]
  ldr w12,[S,MEMBER_EPOCH]
  cmp w11,w12
  b.NE 90f
  sub x11,x10,S
  // These prototypes live in the header and own regular descriptor lists.
  cmp x11,ARRAY_PROTO
  b.EQ 89f
  cmp x11,STRING_PROTO
  b.EQ 89f
  cmp x11,FUNCTION_PROTO
  b.NE 88f
  // GetNamedFn checks its own properties on every read. GetNamedOne
  // checks identity, so watch the function too if its head still matches.
  ldr x11,[x9,8]
  cbz x11,91f
  cmp x11,1
  b.NE 90f
  ldp x12,x13,[x9,16]
  ldr x14,[BCP,16]
  eor x14,x14,FnTag
  cmp x12,x14
  b.NE 90f
  ldr x14,[x12]
  cmp x13,x14
  b.NE 90f
  b 91f
88:
  cmp x11,COMPACT_SIZE
  b.LO 90f
  ldp x11,x12,[x10]
  cbz x11,90f
  cbnz x12,90f
89:
  ldr x11,[x9,8]
  cbz x11,91f
  ldr w12,[x9,IC_CHAIN_TRACKED]
  cbnz w12,91f
  // Lookups can materialize intermediate shapes after a cache fills.
  // Recheck the key in each dictionary. If the owner was itself a
  // shape, its address is the last guard and its slot is not a descriptor.
  add x13,x11,x11,lsl 1
  add x13,x9,x13,lsl 3
  ldur x2,[x13,-8]
  cmp x2,x10
  b.EQ 90f
  ldr x1,[x9]
  ldur x1,[x1,-8]
  mov x14,x30
  add x13,x9,16
  mov x12,x11
80:
  ldr x2,[x13],24
  sub x3,x2,S
  cmp x3,COMPACT_SIZE
  b.LO 81f
  ldp x3,x4,[x2]
  cbz x3,81f
  cbnz x4,81f
  bl Lscan_linear
  cbnz x3,81f
  subs x12,x12,1
  b.NE 80b
81:
  mov x30,x14
  cbnz x12,90f
91:
  // The slot belongs to a descriptor. Other keys do not matter.
  chain_value x0,x9,w12
  ldur x0,[x0,PROP_KEY-PROP_VALUE]
// Watch prototypes for changes of one key.
// In:  x0 = raw key, x10 = object, x11 = number of further objects in the
//      chain record x9
// Out: x0 = 0 if one cannot be watched
// Clobbers: x9-x15 and flags
Ljit_depend_key:
  key_bit 14,x0,15
  mov x0,x14
  b 1f
// The same for changes of any key.
Ljit_depend:
  mov x0,-1
1:
  add x12,CTX,0x3000
  add x12,x12,JIT_DEPS-0x3000
  ldr x13,[CTX,JIT_NDEPS]
  add x14,x13,x11
  cmp x14,JIT_MAX_DEPS
  b.HS 90f
  add x9,x9,16
92:
  // Code for a prototype that keeps changing checks the epoch instead.
  stp x16,x17,[sp,-16]!
  proto_cell x14,x10,x15,x16
  cbz x14,1f
  ldr w14,[x14,PROTO_CELL_CHANGES]
1:
  ldp x16,x17,[sp],16
  cmp x14,PROTO_CHANGES
  b.HS 90f
  mov x14,0
93:
  add x15,x12,x14,lsl 4
  cmp x14,x13
  b.EQ 94f
  ldr x15,[x15]
  cmp x15,x10
  b.EQ 95f
  add x14,x14,1
  b 93b
94:
  stp x10,x0,[x15]
  add x13,x13,1
  b 951f
95:
  add x15,x12,x14,lsl 4
  ldr x14,[x15,8]
  orr x14,x14,x0
  str x14,[x15,8]
951:
  cbz x11,96f
  ldr x10,[x9],24
  sub x11,x11,1
  // New keys in the global object do not invalidate code.
  add x15,S,GLOBAL_THIS
  cmp x10,x15
  b.EQ 90f
  b 92b
96:
  str x13,[CTX,JIT_NDEPS]
  mov x0,x13
  ret
90:
  mov x0,0
  ret
// BCP = a case with a chain record. The kind is checked.
Ljit_get_chain:
  str x30,[sp,-32]!
  jit_emit ldr x17,[x16,16]
  ldr x2,[BCP,16]
  bl Ljit_chain_cmp
  b 1f
Ljit_matched_chain:
  str x30,[sp,-32]!
1:
  jit_emit ldr x17,[x16]
  mov x2,0
  bl Ljit_chain_cmp
  b 0f
// The epoch and the guard objects of the record, then the value.
// Return nonzero when only the code validity check can fail.
Ljit_get_guards:
  str x30,[sp,-32]!
0:
  bl Ljit_watch_chain
  cbz x0,90f
  str x0,[sp,8]
  bl Ljit_watch_guard
  ldr x9,[BCP,32]
  chain_value x2,x9,w3
  // Pinned prototypes keep their frozen values alive too.
  ldr w3,[x2,PROP_FLAGS-PROP_VALUE]
  ldr x2,[x9]
  mov w4,WRITABLE+CONFIG
  tst w3,w4
  b.NE 21f
  mov w1,w24
  ldr x2,[x2]
  bl Ljit_imm
  mov w0,1
  ldr x30,[sp],32
  ret
90:
  str xzr,[sp,8]
  // The code holds a copy of the record: it must be the version copied.
  // The interpreter renews the epoch of the instruction.
  ldr x9,[BCP,32]
#ifndef LJS_VM_NOOPT
  // The record of a setter ends with the compilation.
  ldr w17,[x9,IC_CHAIN_TRACKED]
  tbz w17,1,901f
  b Lopt_fail
901:
#endif
  add x2,x9,IC_CHAIN_VERSION
  mov w1,16
  bl Ljit_imm
  jit_emit ldr w17,[x16]
  ldr x9,[BCP,32]
  ldr w2,[x9,IC_CHAIN_VERSION]
  mov w1,30
  bl Ljit_imm
  jit_emit cmp w17,w30
  mov w0,0x54000000
  add w0,w0,1
  bl Ljit_bcold
  mov w1,16
  add x2,BCP,4
  bl Ljit_imm
  jit_emit ldr w17,[x16]
  jit_emit ldr w30,[x22,MEMBER_EPOCH]
  jit_emit cmp w17,w30
  mov w0,0x54000000
  add w0,w0,1
  ldr x1,[CTX,JIT_OPT]
  cbz x1,3f
  bl Lopt_expired
  b 4f
3:
  bl Ljit_bcold
4:
  ldr x9,[BCP,32]
  ldr w10,[x9,IC_CHAIN_TRACKED]
  cbnz w10,2f
  ldr x10,[x9,8]
  add x9,x9,16
1:
  cbz x10,2f
  stp x9,x10,[sp,16]
  mov w1,16
  ldr x2,[x9]
  bl Ljit_imm
  jit_emit ldr x17,[x16]
  ldr x9,[sp,16]
  ldr x2,[x9,8]
  bl Ljit_chain_cmp
  jit_emit ldr x17,[x16,8]
  ldr x9,[sp,16]
  ldr x2,[x9,16]
  bl Ljit_chain_cmp
  ldp x9,x10,[sp,16]
  add x9,x9,24
  sub x10,x10,1
  b 1b
2:
  ldr x9,[BCP,32]
  ldr x2,[x9]
21:
  mov w1,16
  bl Ljit_imm
  mov w1,w24
  mov w2,0
  mov w3,0
  jit_rrr ldr x0,[x16]
  ldr x0,[sp,8]
  ldr x30,[sp],32
  ret
// w0 = slot. Return its bits in x0 and w1 = 1 for undefined, null,
// true or false, 2 for a flat string constant, 0 otherwise.
Ljit_small_const:
  mov x1,SLOT_SIZE
  madd x1,x0,x1,STA
  ldr w0,[x1,STATE_SLOTS+SLOT_VALUE]
  mov w1,0
  cbz w0,9f
  ldr x3,[CTX,JIT_VALUES]
  add x3,x3,x0,lsl 4
  ldr w4,[x3,JIT_VAL_FLAGS]
  tbz w4,0,9f
  ldr x0,[x3,JIT_VAL_BITS]
  sub x4,x0,JS_TAG
  cmp x4,3
  cset w1,LS
  b.LS 9f
  mov x4,StrTag
  eor x4,x4,x0
  tst x4,0xffff800000000000
  mov w4,2
  csel w1,w4,w1,EQ
9:
  ret
// x2 = constant: take the cold path unless x17 equals it.
Ljit_chain_cmp:
  cbnz x2,1f
  jit_ins cbnz x17,.
  b Ljit_bcold
1:
  str x30,[sp,-16]!
  mov w1,30
  bl Ljit_imm
  jit_emit cmp x17,x30
  mov w0,0x54000000
  add w0,w0,1
  bl Ljit_bcold
  ldr x30,[sp],16
  ret

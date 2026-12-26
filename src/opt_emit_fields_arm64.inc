// The interpreter renews an expired record when it runs the instruction. Such
// an exit keeps the code, unless there are too many of them.
// In: w0 = branch to emit, STA = node. Clobbers: x0-x7, x10-x15, x17
Lopt_expired:
  ldr x1,[CTX,JIT_STUB]
  stp x30,x1,[sp,-32]!
  stp x0,BCP,[sp,16]
  ldr w0,[STA,NODE_SNAP]
  cbz w0,1f
  // The exit wants the node id, but BCP can be the record.
  sub BCP,STA,x26
  lsr BCP,BCP,5
  mov w1,EXIT_EXPIRED
  bl Lopt_exit
  ldr BCP,[sp,24]
1:
  ldr x0,[sp,16]
  bl Ljit_bcold
  ldp x30,x1,[sp],32
  str x1,[CTX,JIT_STUB]
  ret

Lopt_load_same:
  ldr w0,[STA,NODE_SNAP]
  cbz w0,1f
  mov w1,0
  bl Lopt_exit
1:
  ldr w0,[STA,NODE_A]
  opt_node x1,x0
  ldrb w2,[x1,NODE_REP]
  cbnz w2,Lopt_fail
  mov w1,12
  bl Lopt_src
  mov w8,w0
  ldr x9,[STA,NODE_IMM]
  bl Ljit_watch_same
  ldrb w1,[STA,NODE_FLAGS]
  tbz w1,1,3f
  cbz x0,Lopt_fail
  opt_emit ldr x16,[x17,8]
  opt_emit bic x16,x16,ENUMERABLE+CONFIG
  opt_emit cmp x16,WRITABLE
  opt_guard NE
  b 2f
3:
  cbnz x0,2f
  mov w1,16
  ldr x2,[STA,NODE_IMM]
  bl Ljit_imm
  opt_emit ldr w17,[x16,4]
  opt_emit ldr w13,[x22,MEMBER_EPOCH]
  opt_emit cmp w17,w13
  opt_ins b.NE .
  bl Lopt_expired
  mov w2,w8
  jit_same x13,w13
2:
  opt_emit ldr x16,[x17]
  b Lopt_tagged

Lopt_load_private:
  ldr w0,[STA,NODE_SNAP]
  mov w1,0
  bl Lopt_exit
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_src
  cbnz w1,Lopt_fail
  mov w8,w0
  ldr w0,[STA,NODE_B]
  mov w1,13
  bl Lopt_src
  cbnz w1,Lopt_fail
  mov w1,w0
  mov w2,w8
  ldr w3,[STA,NODE_IMM]
  bl Ljit_private_entry
  ldr w3,[STA,NODE_IMM]
  bic w3,w3,PRIVATE_KIND
  add w3,w3,PRIVATE_VALUE
  mov w1,16
  mov w2,16
  opt_mem ldr x0,[x0]
  b Lopt_tagged

Lopt_load_method:
  ldr w0,[STA,NODE_SNAP]
  cbz w0,9f
  mov w1,0
  bl Lopt_exit
  cmp w28,SSAOP_CHAIN
  b.NE 9f
  ldrb w0,[STA,NODE_REP]
  cbnz w0,Lopt_fail
  ldrb w0,[STA,NODE_FLAGS]
  tbz w0,6,9f
  str BCP,[sp,-16]!
  ldr BCP,[STA,NODE_IMM]
  bl Ljit_get_guards
  b 2f
9:
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_src
  str BCP,[sp,-16]!
  ldr BCP,[STA,NODE_IMM]
  sub w2,w28,OP_GetNamedArray
  cmp w2,OP_GetNamedFn-OP_GetNamedArray
  mov w2,OP_GetNamedStr
  ccmp w28,w2,4,HI
  mov w2,OP_GetNamedKind
  ccmp w28,w2,4,NE
  b.NE 91f
  cbnz w1,Lopt_fail
  mov w2,w0
  cmp w28,OP_GetNamedFn
  b.NE 90f
  bl Ljit_get_fn
  b 72f
90:
  cmp w28,OP_GetNamedOne
  b.NE 91f
  opt_ins mov x17,x0
  orr w0,w0,w2,lsl 16
  str w0,[J],4
  ldr x2,[BCP,16]
  bl Ljit_chain_cmp
  b 72f
91:
  mov w3,w0
  mov w1,16
  mov w2,0
  opt_rrr mov x0,x0
  cmp w28,OP_GetNamedArray
  b.NE 7f
  ldr x0,[CTX,OPT_CELLS]
  cbz x0,1f
  ldr x1,[sp]
  ldrb w0,[x0,x1]
  cbnz w0,72f
1:
  opt_emit eor x16,x16,x26
  opt_emit sub x17,x16,x22
  opt_emit cmp x17,x24
  opt_guard HS
  opt_emit ldr x17,[x16,24]
  opt_emit cmp x17,0
  opt_guard NE
72:
  ldrb w0,[STA,NODE_FLAGS]
  tbz w0,6,71f
  ldr x0,[sp]
  ssa_interval x0,x27,x0
  ldr w0,[x0,INTERVAL_END]
  cbz w0,2f
  ldr x2,[BCP,32]
  ldr x2,[x2]
  ldr x2,[x2]
  mov w1,w24
  bl Ljit_imm
  b 2f
71:
  bl Ljit_get_guards
  b 2f
7:
  cmp w28,OP_GetNamedKind
  b.NE 73f
  opt_emit eor x16,x16,x27
  opt_emit sub x17,x16,x22
  opt_emit cmp x17,x24
  opt_guard HS
  bl Ljit_get_kind
  b 72b
73:
  cmp w28,OP_GetNamedStr
  b.NE 8f
  opt_emit lsr x17,x16,48
  opt_emit mov w12,0xfffa
  opt_emit cmp w17,w12
  opt_guard NE
  bl Ljit_get_guards
  b 2f
8:
  cmp w28,OP_GetNamedProto
  b.EQ 1f
  bl Ljit_get_chain
  b 2f
1:
  opt_emit ldr x17,[x16,16]
  ldr x2,[BCP,16]
  bl Ljit_chain_cmp
  opt_emit ldr x17,[x16]
  mov x2,0
  bl Ljit_chain_cmp
  ldr x2,[BCP,16]
  and x2,x2,0xffffffffffff
  mov w1,16
  bl Ljit_imm
  opt_emit ldr x17,[x16,8]
  ldr x2,[BCP,24]
  bl Ljit_chain_cmp
  mov w1,w24
  mov w2,16
  ldr w3,[BCP,4]
  opt_mem ldr x0,[x0]
2:
  ldr BCP,[sp],16
  b Lopt_done

// x0 = getter cache. On an epoch change, let the interpreter renew
// the cache from this read's snapshot without retiring the loop.
// Clobbers x0-x17 and preserves the exit for other guard failures.
Lopt_typed_field:
  stp x30,BCP,[sp,-16]!
  mov BCP,x0
  bl Ljit_typed_field
  ldp x30,BCP,[sp],16
  ldr x1,[CTX,OPT_LOOP]
  cbz x1,1f
  ldr x1,[CTX,JIT_STUB]
  stp x30,x1,[sp,-16]!
  ldr w0,[STA,NODE_SNAP]
  cmp w28,SSAOP_ARRAY
  csel w0,wzr,w0,EQ
  mov w1,5
  bl Lopt_exit
  opt_guard NE
  ldp x30,x1,[sp],16
  str x1,[CTX,JIT_STUB]
  ret
1:
  opt_ins b.NE .
  b Ljit_bcold

Lopt_check_object:
  ldr w0,[STA,NODE_SNAP]
  cbz w0,9f
  mov w1,0
  bl Lopt_exit
9:
  ldr w0,[STA,NODE_A]
  opt_node x1,x0
  // A check before the loop cannot use a loop variable.
  ldrb w2,[x1,NODE_FLAGS]
  and w2,w2,NODE_PHI
  ldr w3,[STA,NODE_SNAP]
  cmp w3,0
  ccmp w2,0,4,EQ
  b.NE Lopt_fail
  ldrb w1,[x1,NODE_REP]
  cbnz w1,Lopt_fail
  mov w1,12
  bl Lopt_src
  mov w2,w0
  mov w3,27
  cmp w28,SSAOP_THIS
  b.NE 0f
  // A shape guard in this preheader also proves a nonprimitive this.
  ldr w4,[STA,NODE_A]
  ldr x3,[CTX,OPT_COUNT]
7:
  opt_node x1,x3
  ldrb w0,[x1,NODE_OP]
  cmp w0,SSAOP_OBJECT
  b.NE 71f
  ldr w0,[x1,NODE_A]
  cmp w0,w4
  b.NE 71f
  ldr x0,[x1,NODE_IMM]
  cmp x0,HostDDA
  b.NE Lopt_advance
71:
  subs x3,x3,1
  b.NE 7b
  ldrb w1,[STA,NODE_FLAGS]
  tst w1,NODE_CHECKED
  b.NE Lopt_fail
  mov w1,0
  mov w3,26
  opt_rrr cmp x0,x0
  opt_guard LO
  b Lopt_advance
0:
  cmp w28,SSAOP_TARGET
  b.NE 70f
  mov w8,w2
  ldr w0,[STA,NODE_A]
  ldr x1,[STA,NODE_IMM]
  // A private name has to be the same.
  mov x3,x0
  mov x0,x1
  lsr x2,x1,48
  cbnz x2,69f
  mov x0,x3
  bl Lopt_method_target
69:
  mov w2,w8
  mov w3,28
  cbz x0,1f
  mov x2,x0
  mov w1,30
  bl Ljit_imm
  mov w2,w8
  mov w1,0
  mov w3,0
  opt_rrr cmp x0,x30
  opt_guard NE
  b Lopt_advance
70:
  cmp w28,SSAOP_ARRAY
  b.NE 1f
  ldr x0,[STA,NODE_IMM]
  cbnz x0,1f
  mov w3,26
1:
  mov w1,16
  opt_rrr eor x0,x0,x0
  opt_emit sub x17,x16,x22
  opt_emit cmp x17,x24
  // A changed receiver can use a checked element read on the next
  // compile. Resume at the header and mark only the failed read.
  cmp w28,SSAOP_ARRAY
  b.NE 71f
  ldr x0,[CTX,OPT_LOOP]
  cbz x0,71f
  ldrb w0,[STA,NODE_FLAGS]
  tbnz w0,7,71f
  ldr x1,[CTX,OPT_BLAME]
  ldr w1,[x1,BCP,lsl 2]
  ldr x2,[CTX,JIT_CODE]
  ldrh w0,[x2,x1]
  sub w0,w0,OP_GetTyped
  cmp w0,5
  b.HI 71f
  ldr x1,[CTX,JIT_STUB]
  str x1,[sp,-16]!
  mov w0,0
  mov w1,4
  bl Lopt_exit
  opt_guard HS
  ldr x1,[sp],16
  str x1,[CTX,JIT_STUB]
  b 72f
71:
  opt_guard HS
72:
  ldr x2,[STA,NODE_IMM]
  cmp w28,SSAOP_ARRAY
  b.EQ 2f
  cmp w28,SSAOP_OBJECT
  b.NE 73f
  ldrb w0,[STA,NODE_FLAGS]
  tbnz w0,6,Lopt_match_proto
73:
  mov w1,30
  bl Ljit_imm
  opt_emit ldr x17,[x16,8]
  opt_emit cmp x17,x30
  opt_guard NE
  cmp w28,SSAOP_TARGET
  b.EQ Lopt_advance
  b 4f
2:
  cbz x2,3f
  opt_emit ldr x17,[x16,8]
  ldr x0,[STA,NODE_SIZE+NODE_IMM]
  cmp x0,OPT_VIEW
  b.LS 22f
  bl Lopt_typed_field
  ldr w0,[STA,NODE_IMM]
  cmp w0,OPT_VIEW
  b.EQ 4f
  b 23f
22:
  opt_emit cmp x17,TypedMarker
  opt_guard NE
23:
  opt_emit ldr x17,[x16,TYPED_KIND]
  ldr x2,[STA,NODE_IMM]
  sub x2,x2,1
  opt_ins cmp x17,TypedMarker
  add w0,w0,w2,lsl 10
  str w0,[J],4
  opt_guard NE
  ldr x0,[CTX,OPT_COPY]
  cbz x0,21f
  opt_emit ldr x17,[x16,TYPED_BUFFER]
  opt_emit and x17,x17,0xffffffffffff
  opt_emit ldr x17,[x17,8]
  opt_emit cmp x17,BufferMarker
  opt_guard NE
21:
  ldrb w0,[STA,NODE_FLAGS]
  tbz w0,7,4f
  opt_emit ldr x17,[x16,TYPED_FLAGS]
  opt_emit tst x17,TB_IMMUTABLE
  opt_guard NE
  b 4f
3:
  // A backing object can extend the logical length past the dense
  // elements. Its length cannot serve as an upper bound for raw loads.
  opt_emit ldr x17,[x16,24]
  ldrb w0,[STA,NODE_FLAGS]
  tbnz w0,7,35f
  opt_emit cbz x17,.+24
  opt_emit and x17,x17,0xffffffffffff
  opt_emit ldr x17,[x17,32]
  opt_emit ldr x15,[x16]
  opt_emit cmp x17,x15
  opt_guard HI
  b 36f
35:
  opt_emit cmp x17,0
  opt_guard NE
36:
  ldrb w0,[STA,NODE_FLAGS]
  tbz w0,3,4f
  opt_emit ldr x17,[x16,8]
  ldrb w0,[STA,NODE_FLAGS]
  ldr w1,[CTX,OPT_ELEMENTS]
  cbnz w1,31f
  tbz w0,7,30f
  // The loops of sort alternate between known doubles and any values.
  ldr x0,[CTX,OPT_DESC]
  ldr x0,[x0,FLAGS]
  tbz x0,HOSTED_SHIFT,37f
  opt_emit and x17,x17,~DOUBLE_ELEMENTS
  opt_emit str x17,[x16,8]
37:
  // Stores in the loop can then fill holes without a check.
  opt_emit tst x17,-SEALED_FLAG
  opt_guard NE
  opt_emit ldr x17,[x22,INDEXED_PROTO]
  opt_emit ldr x15,[x22,REALM_NEXT]
  opt_emit orr x17,x17,x15
  opt_emit cmp x17,0
  opt_guard NE
  b 4f
30:
  opt_emit tst x17,INT_ELEMENTS
  opt_guard NE
  b 4f
31:
  tbz w0,7,32f
  opt_emit orr x15,x17,x17,lsr 3
  opt_emit tst x15,FROZEN_FLAG
  opt_guard NE
32:
  ldr w1,[CTX,OPT_ELEMENTS]
  cmp w1,REP_INT
  b.NE 33f
  opt_emit tbnz x17,30,.+16
  opt_emit ldr x30,[x22,RT_INTS]
  b 34f
33:
  opt_emit tbnz x17,31,.+16
  opt_emit ldr x30,[x22,RT_DOUBLES]
34:
  opt_emit blr x30
  opt_guard NE
4:
  mov w1,w24
  mov w2,0
  mov w3,16
  opt_rrr mov x0,x0
  b Lopt_done

Lopt_raw_load:
  ldr w0,[STA,NODE_B]
  cbz w0,30f
  ldr x1,[CTX,JIT_STUB]
  str x1,[sp,-16]!
  mov x0,0
  mov w1,2
  bl Lopt_exit
  ldr w9,[STA,NODE_BASE]
  // Unsigned widening rejects negative inputs and signed wrap. The
  // right shift discards low base bits even for unaligned positions.
  ldr w0,[STA,NODE_B]
  mov w1,13
  bl Lopt_src
  mov w3,w0
  mov w2,0
  mov w1,17
  opt_rrr mov w0,w0
  ldr w0,[STA,NODE_C]
  mov w1,13
  bl Lopt_src
  mov w1,w0
  opt_ins add x16,x17,w0,uxtw
  orr w0,w0,w1,lsl 16
  orr w0,w0,w9,lsl 10
  str w0,[J],4
  opt_emit tst x16,0xffffffff80000000
  opt_guard NE
  sub w0,w23,1
  mov w1,13
  bl Lopt_src
  mov w1,w0
  opt_ins cmp w0,w16,lsr 0
  orr w0,w0,w1,lsl 5
  orr w0,w0,w9,lsl 10
  str w0,[J],4
  opt_guard LS
  opt_ins lsr w17,w17,0
  orr w0,w0,w9,lsl 16
  str w0,[J],4
  ldr x1,[sp],16
  str x1,[CTX,JIT_STUB]
30:
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_src
  mov w2,w0
  mov w1,w24
  ldr x3,[STA,NODE_IMM]
  cbz x3,1f
  mov w3,TYPED_DATA
  cmp w28,SSAOP_DATA
  b.EQ 2f
  mov w3,TYPED_COUNT
  b 2f
1:
  mov w3,16
  cmp w28,SSAOP_DATA
  csel w3,w3,wzr,EQ
2:
  opt_mem ldr x0,[x0]
  ldr w0,[STA,NODE_B]
  cbz w0,31f
  opt_ins add x0,x0,x17
  orr w0,w0,w24
  orr w0,w0,w24,lsl 5
  orr w0,w0,w9,lsl 10
  str w0,[J],4
31:
  cmp w28,SSAOP_LENGTH
  b.NE Lopt_done

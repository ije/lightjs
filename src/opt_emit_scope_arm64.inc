// x12 keeps a live value of x30 over the allocation.
Lopt_emit_closure:
  ldr x8,[STA,NODE_IMM]
  ldr x0,[x8,FLAGS]
  tst x0,METHOD
  mov x9,48
  mov x0,56
  csel x9,x9,x0,EQ
  opt_emit mov x12,x30
  bl Ljit_bump
  opt_emit mov x30,x12
  mov w1,12
  mov x2,x8
  bl Ljit_imm
  mov w1,17
  far_addr x2,Lclosure_lazy
  bl Ljit_imm
  opt_emit stp x17,x12,[x16]
  opt_emit add x17,x22,FUNCTION_PROTO
  opt_emit mov x13,ObjTag
  opt_emit orr x17,x17,x13
  opt_ins stp x17,xzr,[x16,PROTO]
  bl Ljit_heap_store
  ldr w0,[STA,NODE_A]
  cbz w0,4f
  mov w1,13
  bl Lopt_src
  mov w1,17
  mov w2,0
  mov w3,w0
  opt_rrr mov x0,x0
  b 5f
4:
  opt_emit ldr x17,[x20,FRAME_CONTEXT]
5:
  ldr x9,[x8,FNDESC_SKIP]
1:
  cbz x9,2f
  opt_emit ldr x17,[x17]
  sub x9,x9,1
  b 1b
2:
  opt_emit ldr x12,[x12,FAST_ONE]
  opt_ins stp x17,x12,[x16,32]
  bl Ljit_heap_store
  ldr x0,[x8,FLAGS]
  tst x0,METHOD
  b.EQ 3f
  opt_emit str xzr,[x16,HOME_OBJECT]
3:
  opt_emit mov x17,FnTag
  b Lopt_tag_new

// x12 keeps a live value of x30 over the allocation.
Lopt_emit_array:
  ldr x8,[STA,NODE_IMM]
  ldr x10,[x8,8]
  add x9,x10,ARR_HEADER/8
  lsl x9,x9,3
  opt_emit mov x12,x30
  bl Ljit_bump
  opt_emit mov x30,x12
  mov w1,12
  mov x2,x10
  bl Ljit_imm
  opt_emit stp x12,x12,[x16,ARR_LENGTH]
  cbz x10,3f
  opt_emit add x13,x16,ARR_HEADER
  b 4f
3:
  // See inline_elements.
  opt_emit add x13,x16,ARR_HEADER-8
4:
  opt_emit stp x13,xzr,[x16,ARR_ELEMENTS]
  cbz x10,2f
  mov w1,17
  add x2,x8,16
  bl Ljit_imm
  mov x9,0
1:
  opt_ins ldr x13,[x17]
  orr w0,w0,w9,lsl 10
  str w0,[J],4
  opt_ins str x13,[x16,ARR_HEADER]
  add w0,w0,w9,lsl 10
  bl Ljit_heap_store
  add x9,x9,1
  cmp x9,x10
  b.LO 1b
2:
  opt_emit mov x17,x26
  b Lopt_tag_new

// Slots that the next instructions write start without a value. The
// allocator returns cleared memory and nothing can observe it before then.
Lopt_emit_scope:
  ldr x8,[STA,NODE_IMM]
  add x9,x8,1
  lsl x9,x9,3
  mov x0,32
  cmp x9,x0
  csel x9,x9,x0,HS
  opt_emit mov x12,x30
  bl Ljit_bump
  opt_emit mov x30,x12
  opt_emit ldr x17,[x20,FRAME_CONTEXT]
  opt_ins str x17,[x16]
  bl Ljit_heap_store
  opt_emit str x16,[x20,FRAME_CONTEXT]
  mov x11,0
  mov x9,STA
1:
  ldr w0,[x9,NODE_NEXT]
  cbz w0,3f
  opt_node x9,x0
  ldrb w0,[x9,NODE_OP]
  cbz w0,1b
  cmp w0,SSAOP_SLOT
  mov w1,SSAOP_CONST
  ccmp w0,w1,4,NE
  b.EQ 1b
  cmp w0,OP_StaContext
  b.NE 3f
  ldr w0,[x9,NODE_A]
  ldrh w1,[x9,NODE_IMM]
  orr w0,w0,w1
  cbnz w0,3f
  ldrh w0,[x9,NODE_IMM+2]
  mov x1,1
  lsl x1,x1,x0
  orr x11,x11,x1
  b 1b
3:
  mov x9,1
4:
  cmp x9,x8
  b.HI 6f
  tbnz x11,0,5f
  opt_ins str x25,[x16]
  orr w0,w0,w9,lsl 10
  bl Ljit_heap_store
5:
  lsr x11,x11,1
  add x9,x9,1
  b 4b
6:
  mov w1,w24
  mov w2,0
  mov w3,16
  opt_rrr mov x0,x0
  b Lopt_done

// Slots that the next instructions write need no first value.
Lopt_emit_new_context:
  ldr x8,[STA,NODE_IMM]
  and x2,x8,0xffffffffffff
  lsr x8,x8,CONTEXT_SLOTS_SHIFT
  mov w1,w24
  cbnz x8,1f
  bl Ljit_imm
  b Lopt_done
1:
  add x9,x8,1
  lsl x9,x9,3
  mov x0,32
  cmp x9,x0
  csel x9,x9,x0,HS
  opt_emit mov x12,x30
  bl Ljit_bump
  opt_emit mov x30,x12
  ldr w0,[STA,NODE_A]
  cbz w0,11f
  mov w1,13
  bl Lopt_src
  mov w1,17
  mov w2,0
  mov w3,w0
  opt_rrr mov x0,x0
  b 12f
11:
  mov w1,17
  ldr x2,[STA,NODE_IMM]
  and x2,x2,0xffffffffffff
  bl Ljit_imm
12:
  opt_ins str x17,[x16]
  bl Ljit_heap_store
  mov x11,0
  mov x9,STA
2:
  ldr w0,[x9,NODE_NEXT]
  cbz w0,3f
  opt_node x9,x0
  ldrb w0,[x9,NODE_OP]
  cbz w0,2b
  cmp w0,OP_StaIn
  b.NE 3f
  ldr w0,[x9,NODE_A]
  cmp w0,w23
  b.NE 3f
  ldr x0,[x9,NODE_IMM]
  lsr x0,x0,3
  sub x0,x0,1
  mov x1,1
  lsl x1,x1,x0
  orr x11,x11,x1
  b 2b
3:
  mov x9,1
4:
  cmp x9,x8
  b.HI 6f
  tbnz x11,0,5f
  opt_ins str x25,[x16]
  orr w0,w0,w9,lsl 10
  bl Ljit_heap_store
5:
  lsr x11,x11,1
  add x9,x9,1
  b 4b
6:
  mov w1,w24
  mov w2,0
  mov w3,16
  opt_rrr mov x0,x0
  b Lopt_done

Lopt_emit_store_in:
  ldr w0,[STA,NODE_B]
  bl Lopt_store_value
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_src
  mov w2,w0
  ldr w3,[STA,NODE_IMM]
  b Lopt_write_value
Lopt_emit_load_in:
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_src
  mov w2,w0
  ldr w3,[STA,NODE_IMM]
  b Lopt_memory_form

// Load the prototype of the home object of the closure in node A.
Lopt_emit_super:
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_src
  mov w1,16
  mov w2,w0
  mov w3,28
  opt_rrr eor x0,x0,x0
  opt_emit ldr x16,[x16,HOME_OBJECT]
  opt_emit and x16,x16,0xffffffffffff
  mov w1,w24
  mov w2,16
  mov w3,PROTO
  opt_mem ldr x0,[x0]
  b Lopt_done

// Load a context through the nearest one that is in a register.
Lopt_emit_context:
  ldrh w8,[STA,NODE_IMM+2]
  ldr w0,[STA,NODE_B]
  cbz w0,1f
  mov w1,16
  bl Lopt_src
  mov w2,w0
  b 3f
1:
  ldr w0,[STA,NODE_A]
  bl Lopt_context_base
  mov w2,16
3:
  cbz w8,4f
31:
  sub w8,w8,1
  cmp w8,0
  mov w1,16
  csel w1,w24,w1,EQ
  mov w3,0
  opt_mem ldr x0,[x0]
  mov w2,16
  cbnz w8,31b
  b Lopt_done
4:
  mov w1,w24
  mov w3,w2
  mov w2,0
  opt_rrr mov x0,x0
  b Lopt_done

// Load the context of the closure in node w0, or of this frame if zero.
// Out: generated x16. Clobbers: x0-x7 and flags
Lopt_context_base:
  str x30,[sp,-16]!
  cbz w0,1f
  mov w1,12
  bl Lopt_src
  mov w1,16
  mov w2,w0
  mov w3,28
  opt_rrr eor x0,x0,x0
  opt_emit ldr x16,[x16,32]
  b 3f
1:
  ldr w1,[CTX,JIT_LEAF]
  tbz w1,1,2f
  // The direct entry has the closure but no saved context.
  opt_emit cbz x11,.+20
  ldr x3,[CTX,JIT_FRAME]
  add x3,x3,FRAME_CALLEE
  mov w1,16
  mov w2,21
  opt_mem ldr x0,[x0]
  opt_emit eor x16,x16,x28
  opt_emit ldr x16,[x16,32]
  opt_emit b .+8
2:
  opt_emit ldr x16,[x20,FRAME_CONTEXT]
3:
  ldr x30,[sp],16
  ret

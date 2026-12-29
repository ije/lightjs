Lopt_check_fresh:
  // A private plan embeds the exact prototype at allocation.
  ldr x0,[STA,NODE_IMM]
  ldr x0,[x0]
  cbz x0,Lopt_advance
  ldr w0,[STA,NODE_SNAP]
  mov w1,0
  bl Lopt_exit
  mov w1,16
  ldr x2,[STA,NODE_IMM]
  bl Ljit_imm
  opt_emit ldr x17,[x16,24]
  ldr x2,[STA,NODE_IMM]
  ldr x2,[x2,24]
  bl Ljit_chain_cmp
  b Lopt_advance

// Invariants use the baseline to refresh an expired plan. A guard
// after an effect must revalidate without repeating the effect.
Lopt_check_ctor:
  ldr w0,[STA,NODE_SNAP]
  cbz w0,9f
  mov w1,0
  bl Lopt_exit
9:
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_src
  cbnz w1,Lopt_fail
  mov w8,w0
  // Watch the constructor, its prototype and Object.prototype.
  ldr x9,[STA,NODE_IMM]
  ldr x0,[x9]
  cbz x0,Lopt_check_closure
  ldp x2,x0,[x9]
  cbz x2,7f
  ldr x1,[S,MEMBER_EPOCH]
  cmp x0,x1
  b.NE 7f
  ldp x0,x1,[x9,16]
  ldr x2,[x0,16]
  cmp x1,x2
  b.NE 7f
  and x10,x1,0xffffffffffff
  sub x0,x10,S
  cmp x0,COMPACT_SIZE
  b.LO 7f
  ldp x0,x1,[x10]
  ldr x2,[x9,IC_FIELDS_KIND]
  cmp x1,x2
  b.NE 7f
  mov x11,0
  ldr x2,[x9,48]
  ldr x3,[x9,72]
  cmp x2,x3
  b.NE 2f
  cbnz x1,7f
  cbz x0,7f
  b 3f
2:
  // Watch the initializer and its inherited Function.prototype.apply.
  ldp x2,x3,[x9,96]
  ldr x2,[x2]
  cmp x2,x3
  b.NE 7f
  ldr x0,[x9,IC_FIELDS_APPLY]
  ldr x0,[x0,16]
  add x2,JS_TAG,NativeApply
  cmp x0,x2
  b.NE 7f
  and x10,x3,0xffffffffffff
  bl Ljit_depend
  cbz x0,7f
  add x10,S,FUNCTION_PROTO
  bl Ljit_depend
  cbz x0,7f
  ldr x10,[STA,NODE_IMM]
  ldr x10,[x10,24]
  and x10,x10,0xffffffffffff
3:
  // The plan checked that the chain ends in Object.prototype.
  bl Ljit_depend
  cbz x0,7f
  add x0,S,OBJECT_PROTO
  cmp x10,x0
  b.EQ 4f
  ldr x10,[x10,PROTO]
  and x10,x10,0xffffffffffff
  sub x0,x10,S
  mov x1,SCRIPT_BYTES
  cmp x0,x1
  b.LO 3b
  b 7f
4:
  ldr x10,[STA,NODE_IMM]
  ldr x10,[x10]
  and x10,x10,0xffffffffffff
  bl Ljit_depend
  cbz x0,7f
  // A different closure can refresh the same plan between calls.
  mov w1,16
  ldr x2,[STA,NODE_IMM]
  bl Ljit_imm
  opt_emit ldr x16,[x16]
  mov w1,17
  ldr x2,[STA,NODE_IMM]
  ldr x2,[x2]
  bl Ljit_imm
  mov w2,w8
  mov w1,0
  mov w3,0
  opt_rrr cmp x0,x17
  opt_emit ccmp x16,x17,0,EQ
  opt_guard NE
  ldr x9,[STA,NODE_IMM]
  ldr x0,[x9,IC_FIELDS_KIND]
  cbz x0,Lopt_advance
  // Shaped writes can move or replace the initializer in place.
  ldr x2,[x9,24]
  and x2,x2,0xffffffffffff
  ldr x8,[x9,96]
  sub x8,x8,x2
  mov w1,16
  bl Ljit_imm
  opt_emit ldr x15,[x16,8]
  opt_ins ldr x16,[x16]
  orr w0,w0,w8,lsl 7
  str w0,[J],4
  mov w1,17
  ldr x2,[x9,IC_FIELDS_KIND]
  bl Ljit_imm
  opt_emit cmp x15,x17
  mov w1,17
  ldr x2,[x9,104]
  bl Ljit_imm
  opt_emit ccmp x16,x17,0,EQ
  opt_guard NE
  b Lopt_advance
7:
  mov w3,w8
  mov w1,12
  mov w2,0
  opt_rrr mov x0,x0
  mov w1,13
  ldr x2,[STA,NODE_IMM]
  bl Ljit_imm
  opt_emit ldp x14,x15,[x13]
  opt_emit ldr x16,[x22,MEMBER_EPOCH]
  opt_emit cmp x12,x14
  ldr w0,[STA,NODE_SNAP]
  cbz w0,81f
  opt_guard NE
  opt_emit cmp x15,x16
  opt_emit b.EQ .+12
  opt_emit ldr x17,[x22,RT_REPLAN]
  opt_emit blr x17
  b 8f
81:
  opt_emit ccmp x15,x16,0,EQ
8:
  opt_guard NE
  opt_emit ldp x14,x15,[x13,16]
  opt_emit ldr x16,[x14,16]
  opt_emit cmp x16,x15
  opt_emit and x14,x15,0xffffffffffff
  opt_emit ldr x14,[x14,8]
  opt_emit ldr x16,[x13,IC_FIELDS_KIND]
  opt_emit ccmp x14,x16,0,EQ
  ldr w0,[STA,NODE_SNAP]
  cbnz w0,1f
  // Keep the no-alias proof from Lopt_forms after a baseline refresh.
  ldr x0,[CTX,OPT_MEMORY]
  ldr x1,[CTX,OPT_STORES]
  cmp x0,2
  ccmp x1,0,0,NE
  b.EQ 1f
  opt_emit ccmp x16,xzr,0,EQ
1:
  opt_guard NE
  ldr x9,[STA,NODE_IMM]
  ldr x10,[x9,48]
  ldr x11,[x9,72]
  cmp x10,x11
  b.EQ Lopt_advance
  opt_emit ldp x14,x15,[x13,96]
  opt_emit ldr x17,[x13,IC_FIELDS_APPLY]
  opt_emit ldr x14,[x14]
  opt_emit cmp x14,x15
  opt_emit ldr x15,[x17,16]
  opt_emit add x17,x25,NativeApply
  opt_emit ccmp x15,x17,0,EQ
  opt_guard NE
  b Lopt_advance

// w8 = callee, x9 = private plan of a constructor to inline
Lopt_check_closure:
  mov w1,16
  ldr x2,[x9,8]
  bl Ljit_imm
  mov w1,0
  mov w2,w8
  mov w3,16
  opt_rrr cmp x0,x0
  opt_guard NE
  mov w1,16
  ldr x2,[x9,16]
  bl Ljit_imm
  opt_emit ldr x16,[x16,16]
  mov w1,17
  ldr x2,[x9,24]
  bl Ljit_imm
  opt_emit cmp x16,x17
  opt_guard NE
  b Lopt_advance

Lopt_emit_new:
  ldr x2,[STA,NODE_IMM]
  ldr w10,[STA,NODE_C]
  cbz w10,1f
  opt_ins add x16,x16,0
  orr w0,w0,w10,lsl 10
  str w0,[J],4
  b 4f
1:
  // Reserve adjacent objects together. Initializers and tagged global
  // reads preserve x16 and cannot call, branch or leave the region.
  ldr x0,[CTX,OPT_LOOP]
  cbnz x0,3f
  mov x0,STA
2:
  ldr w0,[x0,NODE_NEXT]
  cbz w0,3f
  opt_node x0,x0
  ldrb w1,[x0,NODE_OP]
  cmp w1,SSAOP_INIT
  b.NE 21f
  ldr w1,[x0,NODE_A]
  cmp w1,w23
  b.EQ 2b
  b 3f
21:
  ldrh w1,[x0,NODE_OP]
  cmp w1,OP_LdaGlobal
  b.EQ 2b
  cmp w1,OP_New
  b.NE 3f
  ldr x1,[x0,NODE_IMM]
  cmp x1,x2
  b.NE 3f
  ldr x1,[x2,64]
  cmp x1,488
  b.HI 3f
  mov x10,x1
  str w10,[x0,NODE_C]
3:
  stp x2,x10,[sp,-16]!
  bl Lopt_handler_state
  ldp x2,x10,[sp],16
  bl Lopt_allocate
4:
  opt_emit mov x17,ObjTag
Lopt_tag_new:
  opt_ins orr x0,x16,x17
  orr w0,w0,w24
  str w0,[J],4
  b Lopt_done

// x2 = plan, x10 = extra bytes for a second object. Result in x16.
Lopt_allocate:
  str x30,[sp,-16]!
  ldr x9,[x2,64]
  add x9,x9,x10
  // x30 can hold a live SSA value. The refill also preserves x12.
  opt_emit mov x12,x30
  cbz x10,31f
  bl Ljit_bump_pair
  b 4f
31:
  bl Ljit_bump
4:
  opt_emit mov x30,x12
  ldr x0,[x2]
  cbnz x0,1f
  ldr x9,[x2,24]
  mov w1,12
  ldr x2,[x2,56]
  bl Ljit_imm
  cbz x9,3f
  mov w1,17
  mov x2,x9
  bl Ljit_imm
  b 2f
3:
  opt_emit add x17,x22,OBJECT_PROTO
  opt_emit mov x13,ObjTag
  opt_emit orr x17,x17,x13
  b 2f
1:
  mov w1,17
  bl Ljit_imm
  opt_emit ldr x12,[x17,56]
  opt_emit ldr x17,[x17,24]
2:
  opt_emit stp xzr,x12,[x16]
  opt_emit stp x17,xzr,[x16,PROTO]
  cbz x10,6f
  opt_ins stp xzr,x12,[x16]
  orr w0,w0,w10,lsl 12
  str w0,[J],4
  opt_ins stp x17,xzr,[x16,PROTO]
  add w0,w0,w10,lsl 12
  str w0,[J],4
6:
  ldr x30,[sp],16
  ret
Lopt_default:
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_double
  mov w2,w0
  mov w1,w24
  bl Ljit_default
  b Lopt_done

Lopt_init:
  ldr w0,[STA,NODE_B]
  bl Lopt_store_value
  ldr w0,[STA,NODE_A]
  // A fresh allocation and adjacent field writes keep x16 untagged.
  ldur w1,[STA,NODE_NEXT-NODE_SIZE]
  cmp w1,w23
  b.NE 1f
  ldurb w1,[STA,NODE_OP-NODE_SIZE]
  cmp w1,OP_New
  b.NE 2f
  add w2,w0,1
  cmp w2,w23
  b.EQ 3f
  b 1f
2:
  ldur w2,[STA,NODE_A-NODE_SIZE]
  cmp w1,SSAOP_INIT
  ccmp w2,w0,0,EQ
  b.EQ 3f
1:
  mov w1,12
  bl Lopt_src
  mov w2,w0
  opt_ins and x16,x0,0xffffffffffff
  orr w0,w0,w2,lsl 5
  str w0,[J],4
3:
  mov w2,16
  ldr w3,[STA,NODE_IMM]
  b Lopt_write_value

Lopt_load_late:
  ldr w0,[STA,NODE_SNAP]
  cbz w0,2f
  mov w1,0
  bl Lopt_exit
2:
  // Watch a plain global's descriptor. A bucket eviction or collection
  // alone must not retire a function after a call.
  ldr x1,[STA,NODE_IMM]
  mov x0,StrTag
  eor x1,x1,x0
  tst x1,0xffff800000000000
  b.NE 1f
  add x2,S,GLOBAL_THIS
  bl Lscan_prototype
  cbz x3,1f
  ldr x0,[x3,24]
  tst x0,-1-WRITABLE-ENUMERABLE-CONFIG
  b.NE 1f
  ldr x1,[x3,16]
  add x2,JS_TAG,ArrayHole
  cmp x1,x2
  b.EQ 1f
  add x10,S,GLOBAL_THIS
  mov x11,0
  ldr x0,[x3,PROP_KEY]
  bl Ljit_depend_key
  cbz x0,1f
  str x3,[sp,-16]!
  output_begin
    jit_scope
  output_end
  opt_guard NE
  ldr x2,[sp],16
  mov w1,16
  bl Ljit_imm
  opt_emit ldr x16,[x16,16]
  b Lopt_tagged
1:
  mov w1,16
  ldr x2,[STA,NODE_IMM]
  bl Ljit_imm
  output_begin
    jit_late x12,x13,x14
  output_end
  opt_guard NE
  b Lopt_tagged

Lopt_check_builtin:
  ldr w0,[STA,NODE_SNAP]
  cbz w0,1f
  mov w1,0
  bl Lopt_exit
1:
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_src
  cbnz w1,Lopt_fail
  mov w2,w0
  ldr w3,[STA,NODE_IMM]
  opt_ins add x16,x25,0
  orr w0,w0,w3,lsl 10
  str w0,[J],4
  mov w1,0
  mov w3,16
  opt_rrr cmp x0,x0
  opt_guard NE
  b Lopt_advance

Lopt_intrinsic:
  ldr w0,[STA,NODE_IMM]
  cmp w0,ArrayCtor
  b.NE 9f
  opt_emit mov x12,x30
  bl Ljit_empty_array
  opt_emit mov x30,x12
  opt_emit mov x17,ArrTag
  b Lopt_tag_new
9:
  cmp w0,ArrayMethods+11
  b.LS Lopt_array_call
  cmp w0,StringMethods+STRING_METHOD_at
  b.LS Lopt_char_code
  cmp w0,NativeRef+FromChar
  b.EQ Lopt_from_char
  cmp w0,NativeRef+Clz32
  b.HS Lopt_int_call
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_double
  mov w10,w0
  ldr w0,[STA,NODE_B]
  cbz w0,1f
  mov w1,13
  bl Lopt_double
  mov w3,w0
1:
  ldr w0,[STA,NODE_IMM]
  jit_is_libm w0,w4
  b.NE 5f
  str w3,[sp,-16]!
  opt_ins str x0,[sp]
  bl Lopt_call_regs
  ldr w3,[sp],16
  ldr w0,[STA,NODE_IMM]
  mov w2,w10
  bl Ljit_libm
  opt_emit fmov d30,d0
  opt_ins ldr x0,[sp]
  bl Lopt_call_regs
  mov w1,w24
  mov w2,30
  mov w3,0
  opt_rrr fmov d0,d0
  b Lopt_done
5:
  mov w1,w24
  mov w2,w10
  bl Ljit_intrinsic
  b Lopt_done

Lopt_int_call:
  cmp w0,NativeRef+ParseInt
  b.NE 2f
  ldr w0,[STA,NODE_SNAP]
  mov w1,0
  bl Lopt_exit
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_src
  mov w3,w0
  cmp w1,REP_INT
  b.EQ 3f
  cmp w1,REP_FP
  b.NE Lopt_fail
  mov w2,w0
  bl Ljit_parse_int
  opt_guard NE
  mov w3,16
3:
  mov w1,w24
  mov w2,0
  opt_rrr mov w0,w0
  b Lopt_done
2:
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_int
  mov w10,w0
  ldr w0,[STA,NODE_B]
  cbz w0,1f
  mov w1,13
  bl Lopt_int
  mov w3,w0
  mov w2,w10
  mov w1,w24
  opt_rrr mul w0,w0,w0
  b Lopt_done
1:
  mov w1,w24
  mov w2,w10
  mov w3,0
  opt_rrr clz w0,w0
  b Lopt_done

// All exits precede the element and length writes, including the guard
// on a pop used as a number. Only plain dense arrays can grow here.
Lopt_array_call:
  ldr w0,[STA,NODE_SNAP]
  mov w1,0
  bl Lopt_exit
  ldr w0,[STA,NODE_B]
  cbz w0,1f
  mov w1,12
  bl Lopt_box
  cmp w0,12
  b.EQ 1f
  mov w3,w0
  mov w1,12
  mov w2,0
  opt_rrr mov x0,x0
1:
  ldr w0,[STA,NODE_A]
  mov w1,13
  bl Lopt_src
  cbnz w1,Lopt_fail
  mov w2,w0
  cmp w28,SSAOP_APPEND
  b.NE 11f
  mov w1,16
  mov w3,26
  opt_rrr eor x0,x0,x0
  opt_emit sub x15,x16,x22
  opt_emit cmp x15,x24
  opt_guard HS
  opt_emit ldr x17,[x16,24]
  opt_emit cmp x17,0
  opt_guard NE
  ldr w0,[STA,NODE_C]
  mov w1,14
  bl Lopt_src
  cmp w1,REP_INT
  b.NE Lopt_fail
  ldr w8,[STA,NODE_BASE]
  cbnz w8,10f
  mov w3,w0
  mov w1,0
  mov w2,0
  opt_emit ldr x13,[x16]
  opt_rrr cmp x13,w0,sxtw
  opt_guard NE
  opt_emit ldr x14,[x16,8]
  ldr w0,[STA,NODE_B]
  opt_node x0,x0
  ldrb w0,[x0,NODE_REP]
  cmp w0,REP_INT
  b.EQ 13f
  b 12f
10:
  cmp w0,12
  b.HS Lopt_fail
  mov w2,w0
  mov w1,13
  mov w3,0
  opt_rrr sxtw x0,w0
  opt_emit ldp x15,x14,[x16]
13:
  // A new integer slot needs its tag as well as its low word.
  opt_emit tbz x14,30,.+20
  opt_emit fmov d31,x12
  opt_emit fcvtzs w12,d31
  opt_emit orr x12,x12,IntTag-Tag
  opt_emit orr x12,x12,x25
  opt_emit bic x14,x14,ELEMENT_KIND
  cbz w8,12f
  opt_emit cmp x15,x14
  opt_guard HI
  b 12f
11:
  mov w8,0
  opt_ins and x16,x0,0xffffffffffff
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  // A first push into new Array() has four inline slots. Only cross
  // other initializers and guards that cannot call or change the array.
  ldr w0,[STA,NODE_IMM]
  cmp w0,ArrayMethods
  b.NE 114f
  ldr w0,[STA,NODE_A]
  opt_node x0,x0
  ldrb w1,[x0,NODE_OP]
  cmp w1,SSAOP_INTRINSIC
  b.NE 114f
  ldr w1,[x0,NODE_IMM]
  cmp w1,ArrayCtor
  b.NE 114f
112:
  ldr w0,[x0,NODE_NEXT]
  cbz w0,114f
  cmp w0,w23
  b.EQ 113f
  opt_node x0,x0
  ldrb w1,[x0,NODE_OP]
  cbz w1,112b
  .irp op,OP_New,SSAOP_INIT,SSAOP_FRESH_PROTO,OP_GetNamedArray
    cmp w1,\op
    b.EQ 112b
  .endr
  b 114f
113:
  opt_emit ldr x15,[x22,INDEXED_PROTO]
  opt_emit cmp x15,0
  opt_guard NE
  opt_ins str x12,[x16,32]
  bl Ljit_heap_store
  opt_ins mov x0,1
  orr w0,w0,w24
  str w0,[J],4
  opt_ins str x0,[x16]
  orr w0,w0,w24
  str w0,[J],4
  b Lopt_done
114:
  opt_emit ldp x13,x14,[x16]
12:
  ldr w9,[STA,NODE_IMM]
  cmp w9,ArrayMethods+11
  b.EQ 5f
  opt_emit tst x14,-SEALED_FLAG
  opt_guard NE
  ldr w9,[STA,NODE_IMM]
  cmp w9,ArrayMethods+2
  b.EQ 2f
  cbz w8,103f
  opt_emit cmp x13,SPARSE_MIN
  opt_guard HS
  opt_emit sub x15,x13,x15
  opt_emit cmp x15,SPARSE_GAP
  opt_guard GT
103:
  opt_emit ldr x15,[x22,INDEXED_PROTO]
  opt_emit cmp x15,0
  opt_guard NE
  opt_emit cmp x13,x14
  ldr x0,[CTX,JIT_TRY]
  cbnz x0,6f
  cbnz w8,61f
  // Only growth can reach the limit of dense storage.
  opt_guard HI
  opt_emit b.LO .+40
  opt_emit mov x17,DENSE_MAX
  opt_emit cmp x13,x17
  opt_guard HS
  b 62f
61:
  opt_emit b.LO .+28
62:
  opt_emit stp x12,x13,[sp,-32]!
  opt_emit str x30,[sp,16]
  opt_emit ldr x17,[x22,RT_GROW]
  opt_emit blr x17
  opt_emit ldr x30,[sp,16]
  opt_emit ldp x12,x13,[sp],32
  b 7f
6:
  opt_guard HS
7:
  opt_emit ldr x14,[x16,16]
  cbz w8,71f
  opt_node x0,x8
  ldrb w1,[x0,NODE_REG]
  // Extend the length only when needed. Re-enter the loop test with
  // zero so the normal exit observes the final decrement.
  output_begin
    ldr x15,[x16]
    add x13,x13,1
    cmp x13,x15
    b.LS 72f
    str x13,[x16]
72:
    dup v31.2d,x12
    cmp x13,4
    b.LO 73f
74:
    stp q31,q31,[x14],32
    sub x13,x13,4
    cmp x13,4
    b.HS 74b
73:
    tbz x13,1,75f
    stp x12,x12,[x14],16
75:
    tbz x13,0,76f
    str x12,[x14]
76:
  output_end
  mov w2,0
  mov w3,0
  opt_rrr mov w0,0
  b Lopt_advance
71:
  opt_ins str x12,[x14,x13,lsl 3]
  bl Ljit_heap_store
  opt_emit add x13,x13,1
  opt_emit str x13,[x16]
  cmp w28,SSAOP_APPEND
  b.EQ Lopt_advance
  mov w1,w24
  mov w2,0
  mov w3,13
  opt_rrr mov w0,w0
  b Lopt_done
2:
  opt_emit cmp x13,0
  opt_guard EQ
  opt_emit sub x13,x13,1
  opt_emit ldr x14,[x16,16]
  opt_emit ldr x12,[x14,x13,lsl 3]
  opt_emit add x17,x25,ArrayHole
  opt_emit cmp x12,x17
  opt_guard EQ
  ldrb w9,[STA,NODE_REP]
  cbz w9,3f
  opt_emit cmp x12,x25
  opt_guard HS
3:
  opt_ins str x17,[x14,x13,lsl 3]
  bl Ljit_heap_store
  opt_emit str x13,[x16]
  mov w1,w24
  ldrb w9,[STA,NODE_REP]
  cbz w9,4f
  mov w2,12
  mov w3,0
  opt_rrr fmov d0,x0
  b Lopt_done
4:
  mov w2,0
  mov w3,12
  opt_rrr mov x0,x0
  b Lopt_done
5:
  opt_emit tst x14,INT_ELEMENTS
  opt_guard NE
  opt_emit ldr x14,[x22,INDEXED_PROTO]
  opt_emit cmp x14,0
  opt_guard NE
  opt_emit mov x17,ArrTag
  opt_emit cmp x12,x25
  opt_emit ccmp x12,x17,2,HS
  opt_guard LO
  opt_emit ldr x14,[x16,16]
  output_begin
    interp_indexof x12,x14,x13,x16,x17
  output_end
  mov w1,w24
  mov w2,31
  mov w3,0
  opt_rrr fmov d0,d0
  b Lopt_done

Lopt_emit_append:
  ldr w0,[STA,NODE_SNAP]
  mov w1,1
  bl Lopt_exit
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_src
  cbnz w1,Lopt_fail
  mov w2,w0
  mov w1,0
  mov w3,0
  opt_emit ldr x16,[x22,APPEND_OPEN]
  opt_rrr cmp x0,x16
  opt_emit ccmp x16,0,4,EQ
  opt_guard EQ
  ldr w0,[STA,NODE_B]
  mov w1,13
  bl Lopt_src
  cbnz w1,Lopt_fail
  mov w2,w0
  mov w1,0
  mov w3,0
  opt_rrr and x17,x0,0xffffffffffff
  output_begin
    interp_append_byte x16,x17,x12,x13,w13,x14,w14,4f
    b .+8
4:
  output_end
  opt_ins b .
  bl Ljit_bcold
  b Lopt_tagged

Lopt_emit_concat:
  ldr w0,[STA,NODE_SNAP]
  mov w1,0
  bl Lopt_exit
  bl Lopt_handler_state
  ldr w0,[STA,NODE_A]
  cbz w0,1f
  mov w1,12
  bl Lopt_box
  mov w3,w0
  mov w1,17
  mov w2,0
  opt_rrr mov x0,x0
  ldr w0,[STA,NODE_B]
  mov w1,13
  bl Lopt_box
  mov w3,w0
  mov w1,13
  mov w2,0
  opt_rrr mov x0,x0
  opt_emit mov x12,x17
  mov x2,Lopt_stub_concat-Lopt_stub_join
  b 2f
1:
  ldr x1,[CTX,OPT_AREA]
  sub x1,x1,8
  opt_ins add x12,sp,0
  orr w0,w0,w1,lsl 10
  str w0,[J],4
  mov w1,13
  ldr x2,[STA,NODE_IMM]
  bl Ljit_imm
  mov x2,0
2:
  far_addr x0,Lopt_stub_join
  add x2,x2,x0
  str x2,[sp,-16]!
  opt_ins str x0,[sp]
  bl Lopt_call_regs
  ldr x2,[sp],16
  mov w1,17
  bl Ljit_imm
  opt_emit blr x17
  opt_ins ldr x0,[sp]
  bl Lopt_call_regs
  opt_emit cmp x16,0
  opt_guard EQ
  b Lopt_tagged

Lopt_from_char:
  ldr w0,[STA,NODE_SNAP]
  mov w1,0
  bl Lopt_exit
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_int
  mov w2,w0
  mov w3,0
  mov w1,16
  opt_rrr uxth w0,w0
Lopt_byte_char:
  opt_emit cmp w16,256
  opt_guard HS
  mov w1,17
  adr x2,Lbyte_strings
  mov x0,StrTag
  orr x2,x2,x0
  bl Ljit_imm
  opt_emit add x16,x17,x16,lsl CHAR_SHIFT
  b Lopt_tagged

// Join the high surrogate in w16 with the next unit.
// In: STA = node of codePointAt
Lopt_code_point:
  str x30,[sp,-16]!
  opt_emit lsr w12,w16,10
  opt_emit cmp w12,0xd800>>10
  str J,[sp,8]
  opt_emit b.NE .
  opt_emit mov w15,w16
  // The read of the unit can have changed x17.
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_src
  mov w3,w0
  mov w1,17
  mov w2,0
  opt_rrr mov w0,w0
  ldr w0,[STA,NODE_B]
  mov w1,13
  bl Lopt_src
  mov w3,w0
  mov w1,16
  mov w2,0
  opt_rrr mov x0,x0
  opt_emit str x30,[sp,-16]!
  far_addr x2,Linterp_pair_code
  mov w1,30
  bl Ljit_imm
  opt_emit blr x30
  opt_emit ldr x30,[sp],16
  opt_guard HS
  ldr x0,[sp,8]
  bl Ljit_patch
  ldr x30,[sp],16
  ret

Lopt_char_code:
  ldp w0,w1,[STA,NODE_IMM]
  ldr w0,[STA,NODE_SNAP]
  // An index can be past the end, or a unit have no string yet.
  cmp w1,0
  mov w1,EXIT_COUNTED+1
  csel w1,w1,wzr,NE
  bl Lopt_exit
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_src
  cmp w1,REP_INT
  b.NE Lopt_fail
  mov w3,w0
  mov w1,17
  mov w2,0
  opt_rrr mov w0,w0
  ldr w0,[STA,NODE_B]
  mov w1,13
  bl Lopt_src
  cbnz w1,Lopt_fail
  mov w3,w0
  mov w1,16
  mov w2,0
  opt_rrr mov x0,x0
  ldr w0,[STA,NODE_IMM]
  cmp w0,StringMethods+STRING_METHOD_at
  b.NE 1f
  opt_emit sxtw x17,w17
  jit_chars x12,x13,w13,x14,1
  b 2f
1:
  jit_chars x12,x13,w13,x14
2:
  opt_guard HS
  ldr w0,[STA,NODE_IMM]
  cmp w0,StringMethods
  mov w1,StringMethods+STRING_METHOD_at
  ccmp w0,w1,4,NE
  b.EQ Lopt_byte_char
  cmp w0,StringMethods+STRING_METHOD_codePointAt
  b.NE 3f
  bl Lopt_code_point
3:
  mov w1,w24
  mov w2,0
  mov w3,16
  opt_rrr mov w0,w0
  b Lopt_done

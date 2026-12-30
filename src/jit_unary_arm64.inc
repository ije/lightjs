Ljit_op_IsNumber:
  str x30,[sp,-48]!
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  mov w2,w0
  mov w1,0
  mov w3,0
  jit_rrr cmp x0,x25
  mov x0,3
  str x0,[sp,8]
  mov x9,BCP
  b Ljit_branch_result
Ljit_op_IsType:
  str x30,[sp,-48]!
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  ldrh w9,[BCP]
  bl Ljit_type_test
  str xzr,[sp,8]
  add x9,BCP,2
  b Ljit_branch_result
// Compare the type of a value. Both tiers use this.
// In: w0 = value register, w9 = TYPE_*
// Out: EQ in the code for a match. The code clobbers x16, x17 and x30.
// Clobbers: x0-x4 and x9. Preserves: x5-x8 and x10-x29 except J
Ljit_type_test:
  stp x30,x9,[sp,-48]!
  str x0,[sp,16]
  mov w2,w0
  mov w1,0
  mov w3,0
  cmp w9,TYPE_STRING
  b.EQ 1f
  cmp w9,TYPE_BOOLEAN
  b.EQ 2f
  cbnz w9,3f
  ldr x4,[S,REALM_ROOT]
  ldr x4,[x4,HAS_DDA]
  cbnz x4,3f
  jit_rrr cmp x0,x25
  b 9f
1:
  jit_ins lsr x16,x0,48
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  jit_emit mov w17,0xfffa
  jit_emit cmp w16,w17
  b 9f
2:
  // Only the low bit differs between false and true.
  jit_rrr sub x16,x0,x25
  jit_emit and x16,x16,-2
  jit_emit cmp x16,2
  b 9f
3:
  // Only a built-in without a cell needs the call, or document.all.
  cbz w9,7f
  cmp w9,TYPE_FUNCTION
  b.EQ 5f
  cmp w9,TYPE_OBJECT
  b.EQ 4f
  jit_rrr sub x16,x0,x25
  jit_emit lsr x17,x16,47
  ldr x9,[sp,8]
  cmp w9,TYPE_BIGINT
  b.NE 6f
  jit_emit bfi x17,x16,17,2
  jit_emit cmp x17,1
  b 9f
4:
  // Function.prototype is an object with a kind of its own, and so is document.all.
  jit_rrr eor x16,x0,OBJECT_TAG
  output_begin
    lsr x17,x16,48
    cbnz x17,.+32
    ldr x16,[x16,OBJ_KIND]
    mov w17,HostDDA
    cmp x16,FnPrototype
    ccmp x16,x17,4,NE
    cset w17,NE
    cmp w17,1
    b .+28
  output_end
  // null, or a tag from ArrTag to BoxTag
  ldr w2,[sp,16]
  mov w1,0
  jit_rrr sub x16,x0,x25
  output_begin
    cmp x16,1
    b.EQ .+16
    lsr x17,x16,48
    sub w17,w17,(ArrTag-Tag)>>48
    tst w17,-1-((BoxTag-ArrTag)>>48)
  output_end
  b 9f
5:
  jit_rrr eor x16,x0,OBJECT_TAG
  jit_emit lsr x17,x16,48
  jit_emit cbnz x17,.+16
  jit_emit ldr x16,[x16,OBJ_KIND]
  jit_emit cmp x16,FnPrototype
  str J,[sp,24]
  jit_emit b .
  jit_emit cmp x17,(Tag^ObjTag)>>48
  jit_emit b.EQ .+12
  jit_emit cmp x17,(FnTag^ObjTag)>>48
  str J,[sp,32]
  jit_emit b .
  // Built-ins start at Error. Cells of symbols and BigInts have bit 47.
  jit_emit eor x16,x16,Tag^ObjTag
  jit_emit sub x16,x16,Error
  jit_emit lsr x17,x16,47
  jit_emit cmp x17,0
  str J,[sp,40]
  jit_emit b.NE .
  b 8f
6:
  jit_emit cbz x17,.+20
  jit_emit and x16,x16,3
  jit_emit cmp x17,1
  jit_emit ccmp x16,SymbolCell,0,EQ
  str J,[sp,24]
  jit_emit b .
  // The symbols of the language have numbers like built-ins.
  jit_emit cmp x16,Primitive
  str J,[sp,32]
  jit_emit b.LO .
  str xzr,[sp,40]
  b 8f
7:
  stp xzr,xzr,[sp,24]
  str xzr,[sp,40]
8:
  mov w1,16
  mov w2,0
  ldr w3,[sp,16]
  jit_rrr mov x0,x0
  adr x2,Linterp_jit_type
  mov w1,17
  bl Ljit_imm
  jit_emit blr x17
  jit_ins cmp x17,0
  ldr x9,[sp,8]
  orr w0,w0,w9,lsl 10
  str w0,[J],4
  .irp at,24,32,40
    ldr x0,[sp,\at]
    cbz x0,9f
    bl Ljit_patch
  .endr
9:
  ldp x30,x9,[sp],48
  ret
Ljit_op_InstanceOf:
  str x30,[sp,-48]!
  ldrsh x0,[BCP]
  jit_idx x0
  bl Ljit_greg
  str x0,[sp,8]
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  str x0,[sp,16]
  bl Ljit_next_stub
  ldp x9,x10,[sp,8]
  mov x2,BCP
  bl Ljit_instance
  bl Ljit_get_end
  str xzr,[sp,8]
  add x9,BCP,IC_INSTANCE
  b Ljit_branch_result
// x2 = cache, w9 = value register, w10 = constructor register.
// Emits EQ on success and LO for a primitive. x8 holds the match branch.
Ljit_instance:
  str x30,[sp,-16]!
  // Watch the descriptor list of a function that inherits directly from
  // Function.prototype. Reload the writable prototype for every test.
  ldr x1,[x2,24]
  cbz x1,3f
  ldr x0,[x2,16]
  ldr x3,[S,MEMBER_EPOCH]
  cmp x0,x3
  b.NE 3f
  ldr x0,[x2,8]
  mov x3,FnTag
  cmp x0,x3
  b.LO 3f
  and x0,x0,0xffffffffffff
  ldr x3,[x0,PROTO]
  add x4,S,FUNCTION_PROTO
  mov x5,ObjTag
  orr x4,x4,x5
  cmp x3,x4
  b.NE 3f
  stp x9,x10,[sp,-32]!
  str x2,[sp,16]
  mov x10,x0
  mov x11,0
  bl Ljit_depend
  ldr x2,[sp,16]
  ldp x9,x10,[sp],32
  cbz x0,3f
  str x2,[sp,8]
  bl Ljit_watch_guard
  mov w1,16
  ldr x2,[sp,8]
  ldr x2,[x2,8]
  bl Ljit_imm
  mov w2,w10
  mov w1,0
  mov w3,0
  jit_rrr cmp x0,x16
  mov w1,16
  ldr x2,[sp,8]
  ldr x2,[x2,24]
  bl Ljit_imm
  jit_emit ldr x17,[x16,16]
  b 4f
3:
  mov w1,16
  bl Ljit_imm
  jit_emit ldp x17,x30,[x16,8]
  jit_emit ldr x23,[x22,MEMBER_EPOCH]
  mov w2,w10
  mov w1,0
  mov w3,0
  jit_rrr cmp x0,x17
  jit_emit ccmp x23,x30,0,EQ
  jit_emit ldr x30,[x16,24]
  jit_ins b.NE .
  bl Ljit_bcold
  jit_ins cbz x30,.
  bl Ljit_bcold
  jit_emit ldr x17,[x30,16]
4:
  jit_emit ccmp x17,x27,0,EQ
  jit_ins b.LO .
  bl Ljit_bcold
  // Walk ordinary objects. Keep EQ for a match, LO for a primitive.
  mov w3,w9
  mov w1,0
  mov w2,0
  jit_rrr mov x30,x0
  jit_emit eor x16,x30,x27
  jit_emit sub x23,x16,x22
  jit_emit cmp x23,x24
  jit_emit b.HS .+36
  jit_emit ldp x23,x30,[x16,8]
  mov w1,16
  adr x2,Lproxy_marker
  bl Ljit_lit64
  jit_emit cmp x23,x16
  // A direct match skips both the proxy exit and the next iteration.
  jit_emit ccmp x30,x17,0,NE
  mov x8,J
  jit_emit b.EQ .+44
  jit_emit cmp x23,x16
  jit_ins b.EQ .
  bl Ljit_bcold
  jit_emit b .-44
  jit_emit cmp x30,x26
  jit_ins b.HS .
  bl Ljit_bcold
  jit_emit mov x16,StrTag
  jit_emit cmp x30,x16
  jit_emit add x16,x25,4
  jit_emit ccmp x30,x16,0,LO
  jit_ins b.HS .
  bl Ljit_bcold
  ldr x30,[sp],16
  ret
Ljit_op_Inc:
  jit_ins fadd d0,d0,d0
  b Ljit_step
Ljit_op_Dec:
  jit_ins fsub d0,d0,d0
Ljit_step:
  stp x30,x0,[sp,-48]!
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_numable
  cbz w0,8f
  // An int32 steps as an int32 until that overflows here once.
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_intreg
  tbnz w0,31,1f
  tbnz w3,10,1f
  str x0,[sp,32]
  bl Ljit_nospec
  cbnz w0,1f
  bl Ljit_allocg
  str x0,[sp,24]
  ldurh w9,[BCP,-2]
  cmp w9,OP_Inc
  b.NE 70f
  jit_ins adds w0,w0,1
  b 71f
70:
  jit_ins subs w0,w0,1
71:
  ldp x4,x2,[sp,24]
  orr w0,w0,w4
  orr w0,w0,w2,lsl 5
  str w0,[J],4
  mov w0,6
  bl Ljit_guard
  ldr x24,[sp,24]
  bl Ljit_def_i
  ldr x30,[sp],48
  ret
1:
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_freg
  str x0,[sp,16]
  bl Ljit_allocf
  mov w24,w0
  jit_emit fmov d31,1.0
  ldr x2,[sp,16]
  ldr x0,[sp,8]
  mov w1,w24
  mov w3,31
  bl Ljit_put
  bl Ljit_def_f
  ldr x30,[sp],48
  ret
8:
  ldr x30,[sp],48
  b Ljit_op_interp
Ljit_step_interp:
  ldr x30,[sp],16
  b Ljit_op_interp
Ljit_op_Neg:
  ldr x1,[CTX,JIT_NREGS]
  add x1,STA,x1,lsl 5
  ldr w1,[x1,STATE_SLOTS+SLOT_VALUE]
  ldr x2,[CTX,JIT_VALUES]
  add x2,x2,x1,lsl 4
  ldr w0,[x2,JIT_VAL_FLAGS]
  bic w0,w0,JIT_VAL_FLAG_INT
  cmp w0,JIT_VAL_FLAG_CONST|JIT_VAL_FLAG_NUM
  b.NE 1f
  ldr x1,[x2,JIT_VAL_BITS]
  eor x1,x1,0x8000000000000000
  b Ljit_const_acc
1:
  str x30,[sp,-16]!
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_numable
  cbz w0,Ljit_step_interp
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_freg
  mov w2,w0
  str x2,[sp,-16]!
  bl Ljit_allocf
  mov w24,w0
  ldr x2,[sp],16
  mov w1,w24
  mov w3,0
  jit_rrr fneg d0,d0
  bl Ljit_def_f
  ldr x30,[sp],16
  ret
// A part of a text stays as it is unless it is an object or a symbol.
Ljit_text:
  stp x30,xzr,[sp,-32]!
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_isnum
  ldr x1,[CTX,JIT_TRY]
  cbz w0,1f
  ldr x30,[sp],32
  ret
1:
  cbz x1,2f
  ldr x30,[sp],32
  b Ljit_op_interp
2:
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  mov w3,w0
  mov w2,0
  mov w1,16
  jit_rrr mov x0,x0
  jit_emit lsr x17,x16,48
  jit_emit add x17,x17,6
  jit_emit cmp x17,0x10000
  jit_emit ccmp x16,x25,0,NE
  bl Ljit_next_stub
  jit_ins b.HS .
  bl Ljit_bcold
  bl Ljit_here
  str x0,[sp,8]
  bl Ljit_cold_begin
  bl Ljit_save
  ldr x0,[CTX,JIT_NREGS]
  mov w1,0
  bl Ljit_argslot
  mov w1,2
  ldrh w2,[BCP]
  bl Ljit_imm
  jit_emit ldr x16,[x22,UNARY]
  jit_emit blr x16
  b Ljit_text_end
Ljit_op_Unary:
  ldrh w9,[BCP]
  cmp w9,126
  b.NE 3f
  str x30,[sp,-16]!
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_bit_source
  cmn x0,1
  b.EQ Ljit_step_interp
  str x0,[sp,8]
  bl Ljit_allocg
  mov w24,w0
  ldr x0,[sp,8]
  mov w1,16
  bl Ljit_iemit
  mov w3,w0
  mov w2,0
  mov w1,w24
  jit_rrr mvn w0,w0
  ldr x30,[sp],16
  b Ljit_def_i
3:
  cmp w9,Typeof
  b.NE 1f
  // Typed loads and arithmetic have a known typeof after their guards.
  str x30,[sp,-16]!
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_isnum
  adr x1,Lnumber_type
  cbnz w0,2f
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_isbool
  cbz w0,4f
  adr x1,Lbool_type
2:
  mov x0,StrTag
  orr x1,x1,x0
  mov w0,JIT_VAL_FLAG_CONST
  ldr x30,[sp],16
  b Ljit_const_acc
4:
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  mov w3,w0
  mov w1,16
  mov w2,0
  jit_rrr mov x0,x0
  adr x2,Linterp_jit_typeof
  mov w1,17
  bl Ljit_imm
  jit_emit blr x17
  bl Ljit_allocg
  mov w24,w0
  mov w1,w0
  mov w2,0
  mov w3,16
  jit_rrr mov x0,x0
  mov w0,0
  ldr x30,[sp],16
  b Ljit_def_g
1:
  cmp w9,43
  b.EQ Ljit_op_ToNumeric
  sub w10,w9,TOK_TEXT
  cmp w10,TOK_ADDEND-TOK_TEXT
  b.LS Ljit_text
  cmp w9,TOK_SEAL
  b.NE Ljit_op_interp
  str x30,[sp,-16]!
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_isnum
  cbnz w0,2f
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  mov w2,w0
  mov w1,0
  mov w3,0
  jit_emit ldr x16,[x22,APPEND_OPEN]
  jit_rrr cmp x0,x16
  jit_emit csel x16,xzr,x16,EQ
  jit_emit str x16,[x22,APPEND_OPEN]
2:
  ldr x30,[sp],16
  ret
// Numbers and booleans are already primitive keys.
Ljit_op_KeyPrimitive:
  str x30,[sp,-16]!
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_isbool
  cbz w0,Ljit_number_operand
  ldr x30,[sp],16
  ret
Ljit_op_ToNumeric:
  str x30,[sp,-16]!
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_isbool
  cbz w0,1f
  // The low bit of a boolean is its number.
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  str x0,[sp,8]
  bl Ljit_allocg
  mov w24,w0
  ldr x2,[sp,8]
  mov w1,w24
  mov w3,0
  jit_rrr and w0,w0,1
  ldr x30,[sp],16
  b Ljit_def_i
Ljit_number_operand:
1:
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_numable
  cbz w0,Ljit_step_interp
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_freg
  ldr x30,[sp],16
  ret
// The interpreter goes on while the debugger can stop.
Ljit_op_Debug:
  jit_emit ldr w16,[x22,DEBUG_ARMED]
  jit_emit cmp w16,0
  mov x0,2
  str x0,[CTX,JIT_LEAVE]
  mov w0,1
  b Ljit_guard
Ljit_op_TDZ:
  str x30,[sp,-16]!
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_isnum
  cbnz w0,1f
  tbnz w3,2,1f
  tbz w3,0,2f
  ldr x1,[CTX,JIT_VALUES]
  add x1,x1,x2,lsl 4
  ldr x1,[x1,JIT_VAL_BITS]
  add x4,JS_TAG,ArrayHole
  cmp x1,x4
  b.NE 1f
2:
  // Copies share the check, but another path can skip it.
  ldr w1,[STA,STATE_EPOCH]
  orr x1,x2,x1,lsl 32
  and x2,x2,31
  add x3,CTX,JIT_TDZ
  ldr x4,[x3,x2,lsl 3]
  cmp x1,x4
  b.EQ 1f
  str x1,[x3,x2,lsl 3]
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  mov w2,w0
  mov w1,0
  mov w3,0
  jit_emit add x16,x25,ArrayHole
  jit_rrr cmp x0,x16
  mov w0,0
  bl Ljit_guard
1:
  ldr x30,[sp],16
  ret
Ljit_op_Require:
  str x30,[sp,-16]!
  bl Ljit_nospec
  cbnz w0,Ljit_step_interp
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  mov w2,w0
  mov w1,0
  mov w3,0
  ldrh w9,[BCP]
  cbnz w9,1f
  jit_rrr cmp x0,x26
  b 2f
1:
  jit_rrr cmp x0,x28
2:
  // Native functions and proxies leave here once, then use the interpreter.
  mov w0,3
  bl Ljit_guard
  ldr x30,[sp],16
  ret
Ljit_op_Not:
  str x30,[sp,-48]!
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_isbool
  cbz w0,1f
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  mov w2,w0
  str x2,[sp,-16]!
  bl Ljit_allocg
  mov w24,w0
  ldr x2,[sp],16
  mov w1,w24
  mov w3,0
  jit_rrr eor x0,x0,1
  mov w0,JIT_VAL_FLAG_BOOL
  bl Ljit_def_g
  ldr x30,[sp],48
  ret
1:
  ldr x0,[CTX,JIT_NREGS]
  bl Ljit_greg
  bl Ljit_truth
  str xzr,[sp,8]
  mov x9,BCP
  b Ljit_branch_result
// w0 = slot. Returns 1 if its value is known to be a boolean.
Ljit_isbool:
  mov x1,SLOT_SIZE
  madd x1,x0,x1,STA
  ldr w2,[x1,STATE_SLOTS+SLOT_VALUE]
  ldr w0,[x1,STATE_SLOTS+SLOT_FLAGS]
  ldr x3,[CTX,JIT_VALUES]
  add x3,x3,x2,lsl 4
  ldr w3,[x3,JIT_VAL_FLAGS]
  lsr w0,w0,1
  orr w0,w0,w3,lsr 2
  and w0,w0,1
  ret

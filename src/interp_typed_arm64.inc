// Typed array feedback and slow paths.

// x1 = receiver of the keyed instruction that ends at PC, w12 = its plain
// opcode, w13 = its first typed form. Keeps x1.
Linterp_typed_form:
  // A string gives a read its own form too.
  asr x9,x1,47
  add x9,x9,12
  cmp x9,1
  mov w14,OP_GetKeyed
  ccmp w12,w14,0,LS
  b.NE 6f
  mov w12,OP_GetText
  sturh w12,[PC,-4]
  ret
6:
  ldurh w14,[PC,-2]
  cmp w12,OP_SetKeyed
  b.NE 1f
  ldurh w14,[PC,-4]
1:
  eor x9,x1,OBJECT_TAG
  sub x10,x9,S
  cmp x10,x24
  b.HS 2f
  ldr x10,[x9,8]
  cmp x10,TypedMarker
  b.NE 2f
  ldr x10,[x9,TYPED_KIND]
  sub x10,x10,TypedMarker
  cmp x10,9
  b.HS 2f
  add w12,w13,w10
2:
  sub x10,PC,2
  cmp w12,OP_SetKeyed
  b.EQ 3f
  cmp w12,OP_SetTyped
  b.LO 4f
3:
  sub x10,PC,4
4:
  ldurh w9,[x10,-2]
  cmp w9,w12
  b.EQ 5f
  sturh w12,[x10,-2]
5:
  ret
// w12 = kind. Returns the index in x9 and the first byte in x11 for the
// receiver in the operand and the key in the accumulator.
Linterp_typed_get:
  ldrsh x9,[PC]
  ldr x0,[K,x9,lsl 3]
  eor x1,x0,OBJECT_TAG
  sub x2,x1,S
  cmp x2,x24
  // An array at a mixed site can still use the dense read. Retain
  // the observed view kind for the next call and for optimized code.
  b.HS Linterp_op_GetKeyed
  ldr x10,[x1,8]
  ldr x11,[x1,TYPED_KIND]
  cmp x10,TypedMarker
  ccmp x11,x12,0,EQ
  b.NE Linterp_get_keyed
  fmov d0,ACC
  fcvtzu x9,d0
  ucvtf d1,x9
  fcmp d0,d1
  b.NE Linterp_get_keyed
  ldr x10,[x1,TYPED_COUNT]
  cmp x9,x10
  b.HS Linterp_get_keyed
  ldr x11,[x1,TYPED_DATA]
  ret
// The same for a store of a number: the value comes in d0.
Linterp_typed_set:
  ldrsh x9,[PC]
  ldrsh x10,[PC,2]
  ldr x0,[K,x9,lsl 3]
  ldr x3,[K,x10,lsl 3]
  eor x1,x0,OBJECT_TAG
  sub x2,x1,S
  cmp x2,x24
  b.HS Linterp_set_keyed
  ldr x10,[x1,8]
  ldr x11,[x1,TYPED_KIND]
  cmp x10,TypedMarker
  ccmp x11,x12,0,EQ
  ccmp ACC,JS_TAG,2,EQ
  b.HS Linterp_set_keyed
  fmov d0,x3
  fcvtzu x9,d0
  ucvtf d1,x9
  fcmp d0,d1
  b.NE Linterp_set_keyed
  ldr x10,[x1,TYPED_COUNT]
  ldr x13,[x1,TYPED_FLAGS]
  cmp x9,x10
  b.HS Linterp_set_keyed
  tst x13,TB_IMMUTABLE
  b.NE Linterp_set_keyed
  ldr x11,[x1,TYPED_DATA]
  fmov d0,ACC
  ret

// Read data through the property cache.
// In: x0 = receiver, x1 = raw key
// Out: EQ with x0 = value and x16 = its address, or zero if it is absent, NE
//      with x0 unchanged
// Clobbers: x9-x17 and flags. Preserves: all others
Linterp_inherited:
  str x30,[sp,-16]!
  bl Lproperty_place
  ldr x30,[sp],16
  b.NE 9f
  cbz x16,1f
  tbnz x16,0,8f
  and x16,x16,-8
  ldr x0,[x16]
  ret
1:
  mov x0,JS_TAG
  ret
8:
  cmp sp,0
9:
  ret

// Try the shared entries before a site learns. A site keeps what suits its
// own form: only absent names and numbers go past a new site.
// In: x0 = receiver, PC = operands
// Out: EQ with x0 = value, NE with x0 unchanged
// Clobbers: x1, x2, x9-x17, d0 and flags. Preserves: all others
Linterp_get_shared:
  ldurh w9,[PC,-2]
  lsr x10,x0,48
  mov w11,ObjTag>>48&65535
  cmp w10,w11
  b.EQ 5f
  ldrh w12,[PC,2]
  ldr x11,[K,FRAME_CONSTS]
  ldr x1,[x11,x12,lsl 3]
  untag_key x1
  cmp x0,JS_TAG
  b.LO 3f
  cmp w9,OP_GetNamed
  b.EQ 4f
  mov w11,StrTag>>48&65535
  cmp w10,w11
  mov w12,OP_GetNamedStr
  b.EQ 1f
  mov w11,ArrTag>>48&65535
  cmp w10,w11
  mov w12,OP_GetNamedArray
  b.EQ 1f
  cmp w9,OP_GetNamedFn
  mov w12,OP_GetNamedOne
  ccmp w9,w12,4,NE
  mov w12,OP_GetNamedSame
  ccmp w9,w12,4,NE
  b.EQ 8f
  b Linterp_inherited
1:
  cmp w9,w12
  b.EQ 8f
  cmp x1,JS_TAG
  b.HS Linterp_inherited
  // The length needs no lookup.
  ldr x11,[x1]
  and x11,x11,0xffffffffffffff
  mov x12,0x656c
  movk x12,0x676e,lsl 16
  movk x12,0x6874,lsl 32
  cmp x11,x12
  b.NE Linterp_inherited
  and x1,x0,0xffffffffffff
  mov w11,StrTag>>48&65535
  cmp w10,w11
  b.NE 2f
  str x30,[sp,-16]!
  bl Lstring_length
  ldr x30,[sp],16
  cmp x0,x0
  ret
2:
  array_length x9,x1,x10
  ucvtf d0,x9
  fmov x0,d0
  cmp x0,x0
  ret
3:
  // The form for strings also records that it has seen a number.
  cmp w9,OP_GetNamedStr
  b.NE Linterp_inherited
  ldr x11,[PC,8]
  cmp x11,JS_TAG
  b.NE 9f
  b Linterp_inherited
4:
  stp x30,x0,[sp,-16]!
  bl Linterp_inherited
  ldp x30,x1,[sp],16
  b.NE 9f
  cmp x16,0
  csel x0,x0,x1,EQ
  ret
5:
  // A site keeps its dictionary while other ones pass. It would learn a new
  // one on each read otherwise.
  cmp w9,OP_GetNamedSame
  b.NE 8f
  ldr w11,[PC,4]
  ldr x12,[PC,8]
  ldr w14,[S,MEMBER_EPOCH]
  eor x9,x0,OBJECT_TAG
  ldr x9,[x9,OBJ_KIND]
  cmp x9,0
  ccmp x12,0,0,EQ
  ccmp w11,w14,0,EQ
  b.NE 9f
  ldrh w12,[PC,2]
  ldr x11,[K,FRAME_CONSTS]
  ldr x1,[x11,x12,lsl 3]
  untag_key x1
  b Linterp_inherited
8:
  cmp sp,0
9:
  ret

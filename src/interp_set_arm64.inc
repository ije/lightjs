// Recheck the shape, link and descriptor lifetime of a cached setter.
// In: PC = operands, x2 = receiver
// Out: x11 = setter and HS, or LO. Clobbers: x9, x10, x12-x16
Linterp_cached_setter:
  ldurh w9,[PC,-2]
  cmp w9,OP_SetNamed
  b.NE 1f
  eor x10,x2,OBJECT_TAG
  sub x9,x10,S
  cmp x9,x24
  b.HS 1f
  ldr x15,[PC,WAYS_SET]
  cbnz x15,4f
  ldp x9,x11,[PC,8]
  lsr x13,x9,48
  compare_shape x13
  b.NE 2f
  ldr x13,[x10]
  cbnz x13,1f
  ldp x13,x14,[x10,8]
  ldr w15,[PC,4]
  ldr x16,[S,MEMBER_EPOCH]
  cmp x9,x13
  ccmp x11,x14,0,EQ
  ccmp x15,x16,0,EQ
  b.NE 1f
  ldr x11,[PC,24]
  ldr x13,[x11,24]
  tbz x13,0,1f
  ldr x11,[x11,32]
  cmp x11,FUNCTION_TAG
  ret
2:
  // The setter of the object itself, see Linterp_own_setter.
  ldr x13,[x10,OBJ_KIND]
  ldr x14,[PC,24]
  cmp x9,x13
  ccmp x14,0,0,EQ
  b.NE 1f
  tbz x9,ATTR_KIND_BIT,1f
  ldr x13,[x10,OBJ_HEADER]
  tst x9,1<<OUTLINE_KIND_BIT
  csel x13,x10,x13,EQ
  ldr x11,[x13,x11]
  // The setter had no code before its first call.
  ldr w13,[PC,4]
  cbnz w13,3f
  own_accessor_code x13,x11,x9,x14
  str w13,[PC,4]
3:
  cmp x11,FUNCTION_TAG
  ret
4:
  ldr x12,[x10,OBJ_KIND]
  b Linterp_set_way
1:
  tst xzr,xzr
  ret
// From machine code: x0 = value, x1 = operands, x2 = receiver.
Linterp_jit_set:
  stp PC,x30,[sp,-16]!
  mov PC,x1
  interp_save
  bl Linterp_cached_setter
  b.LO 1f
// In: x0 = value, x2 = receiver, x11 = setter. PC and x30 are saved.
Linterp_jit_setter:
  // Call the setter on this stack, with the frame of the caller extended.
  // js_frame_pairs reads the old end of that frame at the new one.
  ldr x9,[K,FRAME_SP]
  stp P,ACC,[sp,-16]!
  stp x9,x0,[sp,-16]!
  mov x9,sp
  sub sp,sp,96
  str x9,[K,FRAME_SP]
  str PC,[K,FRAME_BCP]
  mov x12,x11
  add x11,sp,16
  stp x2,x12,[x11,FRAME_THIS]
  str x0,[x11,-8]
  mov x10,1
  bl Linterp_jit_call
  ldp x9,x0,[sp],16
  ldp P,ACC,[sp],16
  str x9,[K,FRAME_SP]
  ldp PC,x30,[sp],16
  ret
1:
  bl Linterp_set_learn
  tbnz w15,0,Linterp_jit_setter
  bl Linterp_exit_any
  ldp PC,x30,[sp],16
  ret
Linterp_set_miss:
  interp_save
  ldrsh x9,[PC]
  ldr x2,[K,x9,lsl 3]
  mov x0,ACC
  bl Linterp_set_learn
  tbnz w15,0,1f
  bl Linterp_code_stale
  add PC,PC,IC_SET
  interp_next
1:
  stp x11,x2,[sp,-16]!
  stp x0,x0,[sp,-16]!
  mov x0,1
  mov x1,sp
  bl Ldispatch
  add sp,sp,32
  add PC,PC,IC_SET
  interp_next
// Write once, or give the setter x11 for the caller to call if w15 is 1.
// A new case sets bit 31 in w15 for Linterp_exit_any.
Linterp_set_learn:
  ldrh w10,[PC,2]
  ldr x11,[K,FRAME_CONSTS]
  ldr x1,[x11,x10,lsl 3]
  ldr w9,[PC,IC_SET-8]
  cmp w9,FIELD_STORE
  b.EQ Linterp_set_field
  mov x12,0
  cmp x2,FUNCTION_TAG
  b.HS Linterp_set_static
  eor x10,x2,OBJECT_TAG
  sub x11,x10,S
  cmp x11,x24
  b.HS 1f
  ldr x12,[x10,8]
  cbnz x12,3f
  ldurh w11,[PC,-2]
  cmp w11,OP_SetNamed
  b.NE 1f
  str x30,[sp,-16]!
  bl Linterp_set_scan
  ldr x30,[sp],16
  b.NE 1f
  ldr x11,[x4,24]
  tbnz x11,0,4f
  orr x11,x11,ENUMERABLE+CONFIG
  cmp x11,WRITABLE+ENUMERABLE+CONFIG
  b.NE 1f
  invalidate_method_write x10,x4
Linterp_set_record:
  mov x3,x4
  str x30,[sp,-16]!
  bl Lnote_property
  ldr x30,[sp],16
  str x0,[x4,16]
  ldr x11,[PC,8]
  ldr x15,[S,MEMBER_EPOCH]
  stp x2,x4,[PC,8]
  str x15,[PC,24]
  // Only the first dictionary hit needs new machine code.
  mov w15,0
  tbnz x11,63,2f
  mov w15,0x80000000
  ret
4:
  ldr x11,[x4,PROP_SETTER]
  cmp x11,FUNCTION_TAG
  b.LO 5f
  mov w15,1
  ret
3:
  ldurh w11,[PC,-2]
  cmp w11,OP_SetNamed
  b.NE 32f
  ldr x15,[PC,WAYS_SET]
  cbz x15,32f
  str x30,[sp,-16]!
  bl Linterp_set_way
  ldr x30,[sp],16
  mov w15,1
  b.LO 32f
  ret
32:
  if_attributes x12,x11,Linterp_own_setter
Linterp_set_other:
  cmp x12,RegExpCtor
  b.EQ 3f
  // Misses of a site with many layouts are fields of others.
  ldurh w11,[PC,-2]
  cmp w11,OP_SetNamed
  b.EQ 31f
  cmp w11,OP_SetNamedPoly
  ldr w11,[PC,4]
  ccmp w11,4,0,EQ
  b.HS 1f
  // The oldest of the last kinds, see below.
  ldurh w11,[PC,-2]
  cmp w11,OP_SetNamedPoly
  b.EQ 31f
  ldr x11,[PC,32]
  cbnz x11,1f
31:
  stp x0,x1,[sp,-32]!
  str x30,[sp,16]
  mov x0,x2
  untag_key x1
  bl Lproperty_place
  ldr x30,[sp,16]
  ldp x0,x1,[sp],32
  b.NE 5f
  tbz x16,0,5f
  and x4,x16,-8
  sub x4,x4,PROP_VALUE
  // The other forms cache fields.
  ldurh w9,[PC,-2]
  cmp w9,OP_SetNamed
  b.NE 4b
  stp x4,x30,[sp,-16]!
  bl Linterp_record_accessor
  ldp x4,x30,[sp],16
  b 4b
5:
  eor x10,x2,OBJECT_TAG
  ldr x12,[x10,8]
  b 1f
3:
  // lastIndex is an own data property for the lifetime of the RegExp.
  and x11,x1,0xffffffffffff
  adr x13,Lregexp_last_key
  ldr x14,[x11]
  ldr x15,[x13]
  cmp x14,x15
  b.NE 1f
  ldrh w14,[x11,8]
  cmp w14,120
  b.NE 1f
  ldr x10,[x10,40]
  ldr x11,[x10,24]
  cmp x11,WRITABLE
  b.NE 1f
  str x0,[x10,16]
  ldurh w11,[PC,-2]
  cmp w11,OP_SetNamed
  b.NE 2f
  str x12,[PC,8]
2:
  mov w15,0
  ret
// Find an own property of a dictionary or a function for a store.
// In: x1 = key, x10 = raw object
// Out: EQ with x4 = property, or NE
// Clobbers: x3-x7, x9, x11, x13 and flags
// Preserves: all others
Linterp_set_scan:
  stp x1,x2,[sp,-32]!
  stp x10,x30,[sp,16]
  untag_key x1
  mov x2,x10
  bl Lscan_short
  ldp x10,x30,[sp,16]
  ldp x1,x2,[sp],32
  mov x4,x3
  sub x3,x3,1
  cmn x3,3
  cset x3,HS
  cmp x3,0
  ret

// A property of a function, like a static field. Caches depend on its
// prototype and on its methods.
Linterp_set_static:
  ldurh w11,[PC,-2]
  cmp w11,OP_SetNamed
  b.NE 1f
  eor x10,x2,FUNCTION_TAG
  sub x11,x10,S
  cmp x11,x24
  b.HS 1f
  str x30,[sp,-16]!
  bl Linterp_set_scan
  ldr x30,[sp],16
  b.NE 1f
  ldr x11,[x4,PROP_KEY]
  adr x13,Lproto_key
  cmp x11,x13
  b.EQ 1f
  ldp x13,x11,[x4,PROP_VALUE]
  orr x11,x11,ENUMERABLE+CONFIG
  cmp x11,WRITABLE+ENUMERABLE+CONFIG
  ccmp x13,OBJECT_TAG,2,EQ
  b.LO Linterp_set_record
  b 1f
Linterp_set_field:
  mov x12,0
  eor x10,x2,OBJECT_TAG
  sub x11,x10,S
  cmp x11,x24
  b.HS 11f
  ldr x12,[x10,8]
11:
  stp x12,x30,[sp,-32]!
  stp x1,x2,[sp,16]
  and x9,x1,0xffffffffffff
  str x9,[S,NAMED_STORE]
  bl Ldefine_field
  str xzr,[S,NAMED_STORE]
  ldr x12,[sp]
  b 0f
1:
  stp x12,x30,[sp,-32]!
  stp x1,x2,[sp,16]
  and x9,x1,0xffffffffffff
  str x9,[S,NAMED_STORE]
  bl Lset_index_value
  str xzr,[S,NAMED_STORE]
  ldr x12,[sp]
  cmn x3,1
  b.NE 0f
  ldr w9,[PC,IC_SET-8]
  cbz w9,Linterp_set_learn_done
  ldp B,C,[sp,16]
  b Lthrow_denied
0:
  cbz x12,Linterp_set_learn_done
  ldp x1,x2,[sp,16]
  and x1,x1,0xffffffffffff
  eor x2,x2,OBJECT_TAG
  ldr x13,[x2,8]
  lsr x9,x13,48
  fold_attributes x9
  cmp x9,SHAPE_KIND
  b.EQ 2f
  cmp x9,OUTLINE_KIND
  ccmp x12,x13,0,EQ
  b.NE Linterp_set_learn_done
2:
  and x14,x13,0xffffffffffff
  ldr x15,[x14]
  cmp x12,x13
  b.NE Linterp_set_learn_transition
  // Saturated sites also populate the shared shape cache for native stores.
  mov x3,x13
  bl Lshape_find
  cbnz x3,20f
  tbnz x13,ATTR_KIND_BIT,Linterp_set_learn_attribute
  ldurh w10,[PC,-2]
  cmp w10,OP_SetNamed
  b.NE Linterp_set_learn_done
  add x2,x2,OBJECT_TAG
  bl Linterp_record_accessor
  b Linterp_set_learn_done
20:
Linterp_set_learn_own:
  ldurh w10,[PC,-2]
  cmp w10,OP_SetNamedPoly
  b.NE 21f
  ldr w12,[PC,4]
  cmp w12,4
  b.HS Linterp_set_learn_done
21:
  bl Linterp_field_offset
  mov w11,OP_SetNamedOwn
  mov w12,OP_SetNamedOutline
  csel w11,w11,w12,EQ
  ldurh w10,[PC,-2]
  cmp w10,OP_SetNamedPoly
  b.EQ 32f
  cmp w10,OP_SetNamedOwn
  mov w12,OP_SetNamedOutline
  ccmp w10,w12,4,NE
  b.NE 33f
  ldr x12,[PC,8]
  cmp x12,x9
  b.EQ Linterp_set_learn_done
  // Keep specializing for one-off shapes during initialization. Only
  // promote when one of the previous three shapes comes back.
  ldp x13,x14,[PC,16]
  ldr x15,[PC,32]
  cmp x13,x9
  ccmp x14,x9,4,NE
  ccmp x15,x9,4,NE
  b.EQ 37f
  stp x12,x13,[PC,16]
  str x14,[PC,32]
  b 33f
37:
  // Keep the first kind in place and move its offset past the kinds.
  ldr w12,[PC,4]
  str w12,[PC,IC_SET_OFFSETS]
  str xzr,[PC,IC_SET_ADD]
  str wzr,[PC,IC_SET_TRIED]
  mov w10,OP_SetNamedPoly
  sturh w10,[PC,-2]
  mov x12,1
  b 34f
32:
  ldr w12,[PC,4]
  // The current machine code may be older than the cache.
  cbz x12,34f
  add x10,PC,IC_SET_KINDS
  mov x11,x12
35:
  ldr x13,[x10],8
  cmp x13,x9
  b.EQ Linterp_set_learn_done
  subs x11,x11,1
  b.NE 35b
34:
  add x10,PC,IC_SET_KINDS
  str x9,[x10,x12,lsl 3]
  add x10,PC,IC_SET_OFFSETS
  str w3,[x10,x12,lsl 2]
  add w12,w12,1
  str w12,[PC,4]
  b Linterp_set_learn_changed
33:
  str w3,[PC,4]
  str x9,[PC,8]
  sturh w11,[PC,-2]
Linterp_set_learn_changed:
  mov w15,0x80000000
  ldr x30,[sp,8]
  add sp,sp,32
  ret
Linterp_set_learn_done:
  mov w15,0
  ldr x30,[sp,8]
  add sp,sp,32
  ret

// The store changed a property that the layout x13 has with attributes.
Linterp_set_learn_attribute:
  ldr x3,[x2,OBJ_KIND]
  bl Lattr_find
  cbz x3,Linterp_set_learn_done
  ldr x9,[x3]
  ldur x9,[x9,ATTR_FLAGS]
  tbz x9,1,Linterp_set_learn_done
  b Linterp_set_learn_own

// Look for a setter of the object itself. A SetNamed keeps its place like
// Linterp_own_getter.
// In: as Linterp_set_learn, x10 = raw object with attributes, x12 = its kind
// Out: x11 = setter and w15 = 1 if there is one
Linterp_own_setter:
  ldurh w9,[PC,-2]
  ldp x11,x13,[PC,8]
  ldr x14,[PC,24]
  cmp w9,OP_SetNamed
  ccmp x11,x12,0,EQ
  ccmp x14,0,0,EQ
  b.NE 1f
  ldr x11,[x10,OBJ_HEADER]
  tst x12,1<<OUTLINE_KIND_BIT
  csel x11,x10,x11,EQ
  ldr x11,[x11,x13]
  b 3f
1:
  stp x0,x1,[sp,-48]!
  stp x2,x30,[sp,16]
  stp x10,x12,[sp,32]
  untag_key x1
  mov x2,x10
  bl Lattr_slot
  ldp x10,x12,[sp,32]
  ldp x2,x30,[sp,16]
  ldp x0,x1,[sp],48
  cbz x3,Linterp_set_other
  tbz T,0,Linterp_set_other
  ldr x11,[x3,8]!
  cmp x11,FUNCTION_TAG
  b.LO Linterp_set_other
  ldurh w9,[PC,-2]
  cmp w9,OP_SetNamed
  b.NE 3f
  stp x30,x10,[sp,-32]!
  str x12,[sp,16]
  mov x13,x12
  add x17,PC,WAYS_SET
  bl Linterp_learn_own
  ldr x12,[sp,16]
  ldp x30,x10,[sp],32
3:
  cmp x11,FUNCTION_TAG
  b.LO Linterp_set_other
  mov w15,1
  ret

// Cache the setter that an object with a shape inherits, unless the site has it.
// In:  PC = operands of SetNamed, x1 = tagged key, x2 = tagged receiver
// Clobbers: x3-x17 and flags. Preserves: x0-x2
Linterp_record_accessor:
  stp x30,x0,[sp,-32]!
  stp x1,x2,[sp,16]
  eor x2,x2,OBJECT_TAG
  ldp x12,x13,[x2,8]
  lsr x10,x12,48
  sub x10,x10,SHAPE_KIND
  cmp x10,OUTLINE_KIND-SHAPE_KIND
  b.HI 1f
  ldr x15,[PC,WAYS_SET]
  cbnz x15,2f
  ldp x9,x10,[PC,WAY_KIND]
  ldr w11,[PC,WAY_EPOCH]
  ldr w14,[S,MEMBER_EPOCH]
  cmp w11,w14
  b.NE 3f
  cmp x9,x12
  ccmp x10,x13,0,EQ
  b.EQ 1f
  way_layout x9,x10
  b.HI 3f
  add x17,PC,WAYS_SET
  bl Linterp_start_ways
  cbz x15,1f
2:
  mov x11,x15
  find_way x15,x12,x13,w9,x14,x16
  b.NE 21f
  ldr w9,[x15,WAY_EPOCH]
  ldr w14,[S,MEMBER_EPOCH]
  cmp w9,w14
  b.EQ 1f
  b 3f
21:
  mov x15,x11
  bl Linterp_spare_way
  cbz x15,1f
  ldr w9,[x11,WAYS_MISSES]
  cmp w9,WAYS_ATTEMPTS
  b.HS 1f
  add w9,w9,1
  str w9,[x11,WAYS_MISSES]
3:
  and x1,x1,0xffffffffffff
  bl Linterp_inherited_accessor
  cbz x3,1f
  add x17,PC,WAYS_SET
  bl Linterp_new_way
  cbz x10,1f
  ldr w14,[S,MEMBER_EPOCH]
  str w14,[x10,WAY_EPOCH]
  stp x12,x13,[x10,WAY_KIND]
  str x3,[x10,WAY_CELL]
  ldr x15,[PC,WAYS_SET]
  cbz x15,1f
  str wzr,[x15,WAYS_MISSES]
1:
  ldp x1,x2,[sp,16]
  ldp x30,x0,[sp],32
  ret

// Find an accessor in the dictionaries that an object inherits from. The epoch
// covers those that do not have the key.
// In:  x1 = raw key, x13 = tagged prototype of the object
// Out: x3 = descriptor or 0
// Clobbers: x0, x2, x4-x11, x16, x17 and flags
Linterp_inherited_accessor:
  str x30,[sp,-32]!
  mov x2,x13
  mov x14,IC_CHAIN_GUARDS
1:
  eor x2,x2,OBJECT_TAG
  sub x10,x2,S
  cmp x10,x24
  b.HS 8f
  ldr x10,[x2,8]
  cbnz x10,8f
  stp x13,x14,[sp,16]
  bl Lscan_prototype
  ldp x13,x14,[sp,16]
  cbnz x3,2f
  sub x10,x2,S
  cmp x10,COMPACT_SIZE
  b.LO 8f
  ldr x10,[x2]
  cbz x10,8f
  ldp x11,x10,[x2,PROTO]
  orr x10,x10,WATCHED_PROTO
  str x10,[x2,NONEXT]
  mov x2,x11
  subs x14,x14,1
  b.NE 1b
8:
  mov x3,0
  b 9f
2:
  ldr x10,[x3,PROP_FLAGS]
  tst x10,1
  csel x3,x3,xzr,NE
9:
  ldr x30,[sp],32
  ret

Linterp_set_learn_transition:
  cmp x15,MAX_SHAPE_FIELDS*8
  b.HI Linterp_set_learn_done
  // A setter can have added the field and frozen the object.
  ldr x9,[x2,NONEXT]
  tbnz x9,0,Linterp_set_learn_done
5:
  // The write added the last field of the new shape.
  lsr x9,x12,48
  fold_attributes x9
  sub x9,x9,SHAPE_KIND
  cmp x9,1
  b.HI Linterp_set_learn_done
  ldr x16,[x14,x15]
  cmp x16,x1
  b.NE Linterp_set_learn_done
  ands x9,x12,0xffffffffffff
  b.EQ 1f
  ldr x9,[x9]
1:
  add x9,x9,8
  cmp x9,x15
  b.NE Linterp_set_learn_done
  ldr x4,[x2,PROTO]
  // Refresh a matching fixed record or learn a new transition.
  ldurh w9,[PC,-2]
  cmp w9,OP_SetNamedPoly
  b.NE 45f
  ldr x0,[PC,IC_SET_ADD]
  cbz x0,45f
  tbnz x0,0,45f
  ldr w2,[x0]
  mov x3,x2
  cbz x3,44f
41:
  ldp x5,x7,[x0,8]
  ldr x6,[x0,24]
  cmp x5,x12
  ccmp x6,x4,0,EQ
  b.NE 42f
  cmp x7,x13
  b.NE Linterp_set_learn_done
  mov x2,-1
  b 44f
42:
  add x0,x0,64
  subs x3,x3,1
  b.NE 41b
44:
  stp x0,x2,[sp,16]
45:
  // Guard the immediate prototype and Object.prototype directly.
  eor x9,x4,OBJECT_TAG
  sub x10,x9,S
  cmp x10,x24
  b.HS Linterp_set_learn_done
  add x10,S,OBJECT_PROTO
  mov x14,0
  mov x2,x9
  cmp x9,x10
  b.EQ 1f
  ldr x11,[x9,PROTO]
  eor x11,x11,OBJECT_TAG
  cmp x11,x10
  b.NE 2f
  ldr x11,[x9,8]
  cbz x11,1f
  lsr x11,x11,48
  sub x11,x11,SHAPE_KIND
  cmp x11,OUTLINE_KIND-SHAPE_KIND
  b.HI Linterp_set_learn_done
  b 31f
1:
  bl Lscan_prototype
  cbz x3,31f
  // A writable data property can be shadowed. A change to its
  // attributes invalidates this transition through MEMBER_EPOCH.
  ldr x3,[x3,24]
  orr x3,x3,ENUMERABLE+CONFIG
  cmp x3,WRITABLE+ENUMERABLE+CONFIG
  b.NE Linterp_set_learn_done
31:
  // Apply the same shadowing rule to Object.prototype.
  cmp x2,x10
  b.EQ 4f
  mov x2,x10
  b 1b
2:
  // Watch nonempty dictionaries above the receiver. A collection can
  // recycle their addresses, so deep chains use the full member epoch.
  // A shaped immediate prototype is guarded by its head and kind.
  mov x14,PLAN_CHAIN
  sub x0,x2,S
  cmp x0,COMPACT_SIZE
  b.LO Linterp_set_learn_done
  ldp x0,x11,[x2]
  cbz x11,3f
  cbnz x0,Linterp_set_learn_done
  lsr x11,x11,48
  sub x11,x11,SHAPE_KIND
  cmp x11,OUTLINE_KIND-SHAPE_KIND
  b.HI Linterp_set_learn_done
  ldr x0,[x2,PROTO]
  eor x2,x0,OBJECT_TAG
3:
  sub x0,x2,S
  cmp x0,x24
  b.HS Linterp_set_learn_done
  cmp x0,COMPACT_SIZE
  b.LO Linterp_set_learn_done
  ldp x0,x11,[x2]
  cbz x0,Linterp_set_learn_done
  cbnz x11,Linterp_set_learn_done
  bl Lscan_prototype
  cbnz x3,Linterp_set_learn_done
  ldp x0,x11,[x2,PROTO]
  orr x11,x11,WATCHED_PROTO
  str x11,[x2,NONEXT]
  eor x2,x0,OBJECT_TAG
  cmp x2,x10
  b.EQ 1b
  subs x14,x14,1
  b.NE 3b
  b Linterp_set_learn_done
4:
  orr x4,x9,OBJECT_TAG
  ldr x17,[S,MEMBER_EPOCH]
  ldp x10,x11,[x9]
  ldr x16,[S,OBJECT_PROTO]
  add x15,x15,24
  mov x0,PC
  ldurh w1,[PC,-2]
  cmp w1,OP_SetNamedPoly
  b.EQ 7f
  cmp w1,OP_SetNamedOwn
  mov w2,OP_SetNamedOutline
  ccmp w1,w2,4,NE
  cset w2,EQ
  orr w3,w2,w14
  cbnz w3,61f
  // The same field can be added after different initialization paths.
  ldr x3,[PC,8]
  cmp w1,OP_SetNamedAdd
  ccmp x3,x12,4,EQ
  b.NE 61f
  // The JIT rejects a record from before a collection. Count its refresh as
  // new feedback, or code compiled in between would miss here for good.
  ldr w3,[PC,IC_SET_EPOCH]
  cmp w3,w17
  mov w3,OP_SetNamed
  csel w1,w1,w3,EQ
  str w17,[PC,IC_SET_EPOCH]
  ldr x14,[S,GC_COUNT]
  sub x17,x17,x14
  mov w9,OP_SetNamedAdd
  sturh w9,[PC,-2]
  b 6f
61:
  // Mixed stores keep their updates and learn up to four additions.
  interp_pool x0,256,x3,x5,Linterp_set_learn_done
  ldr w3,[PC,4]
  str w3,[PC,IC_SET_OFFSETS]
  str w2,[PC,4]
  str x0,[PC,IC_SET_ADD]
  mov w1,OP_SetNamedPoly
  sturh w1,[PC,-2]
  b 71f
7:
  ldr x0,[PC,IC_SET_ADD]
  cbnz x0,72f
  interp_pool x0,256,x2,x3,Linterp_set_learn_done
  str x0,[PC,IC_SET_ADD]
71:
  mov x2,0
  b 74f
72:
  tbnz x0,0,76f
  ldp x0,x2,[sp,16]
  tbnz x2,63,73f
  cmp x2,4
  b.LO 74f
  // Keep fixed records alive for existing code. New code probes a
  // table by prototype and input shape. Zero epochs mark empty slots.
  interp_pool x0,IC_SET_HASH_BYTES,x3,x5,Linterp_set_learn_done
  mov x3,IC_SET_HASH_BYTES
77:
  sub x3,x3,64
  add x5,x0,x3
  str xzr,[x5,56]
  cbnz x3,77b
  orr x0,x0,1
  str x0,[PC,IC_SET_ADD]
  mov w1,OP_SetNamed
  mov w3,-1
  str w3,[PC,IC_SET_TRIED]
76:
  interp_transition_index x3,x4,x12
  sub x0,x0,1
  add x0,x0,x3,lsl 6
  b 75f
74:
  add x2,x2,1
  ldr x3,[PC,IC_SET_ADD]
  str w2,[x3]
  mov w2,-1
  str w2,[PC,IC_SET_TRIED]
  mov w1,OP_SetNamed
73:
  // As for a single transition, collections do not expire short chains.
  cbnz x14,75f
  ldr x3,[S,GC_COUNT]
  sub x17,x17,x3
  b 6f
75:
  orr x17,x17,0x8000000000000000
6:
  str w15,[x0,4]
  stp x12,x13,[x0,8]
  stp x4,x10,[x0,24]
  stp x11,x16,[x0,40]
  str x17,[x0,56]
  cmp w1,OP_SetNamed
  b.EQ Linterp_set_learn_changed
  b Linterp_set_learn_done

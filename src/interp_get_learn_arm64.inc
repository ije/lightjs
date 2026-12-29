// Turn a GetNamed miss into inline cache feedback.

// The end of the frame of Linterp_get_learn
#define SITE_DICTS      8    // plain dictionaries before a site stops to learn them
#define SITE_READ       (1<<16)  // one read of the last dictionary, counted above their number
#define SITE_READS_BIT  18   // set after four reads
#define LEARN_GUARDS    112  // of the chain that it builds
#define LEARN_ACCESSOR  (LEARN_GUARDS+24*IC_CHAIN_GUARDS)
#define LEARN_FRAME     (LEARN_ACCESSOR+16)

// Another kind of case replaces the chain at \ic. Its new epoch or offset
// must not revive machine code that holds a copy of the chain record.
.macro interp_retire_chain ic
  ldr x16,[\ic,32]
  cbz x16,99f
  ldr w17,[x16,IC_CHAIN_VERSION]
  add w17,w17,1
  str w17,[x16,IC_CHAIN_VERSION]
99:
.endm

// Test if the GetNamed with the operands PC reads a property of super, whose
// getter gets this of the frame.
.macro super_site t1,t2
  ldr \t2,[K,FRAME_CONSTS]
  ldr \t2,[\t2,CODE_HDR_DESC]
  ldrsh \t1,[PC]
  ldr \t2,[\t2,FNDESC_HOME]
  cmp \t1,\t2
.endm

// \cell = own properties of a dictionary. Clear it if there are only a few and
// all have symbols, which cannot hide a string.
.macro skip_symbols cell,t1,t2
  mov \t1,4
971:
  cbz \cell,972f
  ldr \t2,[\cell,PROP_KEY]
  tbz \t2,63,972f
  cbz \t1,972f
  sub \t1,\t1,1
  ldr \cell,[\cell,PROP_NEXT]
  b 971b
972:
.endm

// Call the getter that a GetNamed has cached. Its operands hold the epoch,
// the kind and prototype of receivers without own strings, the
// accessor and a chain record whose slot is the getter. After the kind
// ACCESSOR_ONE the next word is the only receiver, as in GetNamedOne. More
// layouts at the site find their accessor in the member cache.
// In: x0 = receiver, PC = operands
// The length of an arguments object without descriptors needs no cache.
// Out: EQ with x0 = value; can run user code. NE keeps x0 on a miss.
Linterp_get_accessor:
  eor x10,x0,OBJECT_TAG
  sub x13,x10,S
  cmp x13,x24
  b.HS 1f
  ldr x13,[x10,OBJ_KIND]
  if_attributes x13,x9,Linterp_own_getter
  cmp x13,Arguments
  b.NE 1f
  ldrh w9,[PC,2]
  ldr x11,[K,FRAME_CONSTS]
  ldr x9,[x11,x9,lsl 3]
  tbnz x9,49,Linterp_arguments_length
1:
Linterp_cached_getter:
  ldurh w9,[PC,-2]
  cmp w9,OP_GetNamed
  b.NE 9f
  ldr w15,[PC,4]
  ldr x16,[S,MEMBER_EPOCH]
  cmp x15,x16
  ldr x11,[PC,24]
  ccmp x11,0,4,EQ
  b.EQ 8f
  ldp x9,x12,[PC,8]
  sub x10,x9,ACCESSOR_ONE
  cmp x10,ACCESSOR_HOME-ACCESSOR_ONE
  b.LS 1f
  eor x10,x0,OBJECT_TAG
  sub x13,x10,S
  cmp x13,x24
  b.HS 8f
  ldp x13,x14,[x10]
  ldr x16,[x10,PROTO]
  // A regular expression starts with its lastIndex.
  sub x15,x13,x10
  sub x15,x15,REGEXP_LAST
  cmp x14,RegExpCtor
  ccmp x15,0,0,EQ
  csel x13,xzr,x13,EQ
  orr x15,x14,x9
  cbnz x15,11f
  skip_symbols x13,x15,x17
11:
  cmp x14,x9
  ccmp x16,x12,0,EQ
  ccmp x13,0,0,EQ
  b.NE 9f
  b 2f
1:
  cmp x0,x12
  b.NE 9f
2:
  ldr x12,[PC,32]
  ldr x13,[x12,8]
  cbz x13,4f
  add x12,x12,16
3:
  ldr x14,[x12],24
  ldp x15,x16,[x12,-16]
  ldp x9,x10,[x14]
  cmp x9,x15
  ccmp x10,x16,0,EQ
  b.NE 9f
  subs x13,x13,1
  b.NE 3b
4:
  mov x12,x0
  super_site x13,x14
  b.NE Linterp_call_getter
  ldr x12,[K,FRAME_THIS]
// In: x0 = object of the lookup, x11 = descriptor, x12 = receiver
// Out: as above
Linterp_call_getter:
  // The descriptor can hold data or another getter by now.
  ldr x13,[x11,24]
  tbz x13,0,8f
  ldr x11,[x11,16]
// The same with x11 = getter.
Linterp_call_function:
  add x13,JS_TAG,NativeTypeThrow
  cmp x11,JS_TAG
  ccmp x11,x13,4,NE
  b.EQ 8f
  mov x0,x12
  add x13,JS_TAG,NativeRef
  sub C,x11,x13
  sub x14,C,RegExpSource
  cmp x14,RegExpMatch-RegExpSource
  b.LO 6f
5:
  eor x13,x11,FUNCTION_TAG
  sub x14,x13,S
  cmp x14,x24
  b.HS 51f
  ldr x14,[x13,8]
  ldr x15,[x14,ENTRY_PC]
  adr x16,Linterp_enter
  cmp x15,x16
  b.EQ Linterp_enter_getter
51:
  stp x30,xzr,[sp,-16]!
  stp x11,x0,[sp,-16]!
  mov x0,0
  mov x1,sp
  bl Ldispatch
  ldr x30,[sp,16]
  add sp,sp,32
  cmp x0,x0
  ret
6:
  // Read the pattern without a native frame.
  eor x9,x0,OBJECT_TAG
  sub x10,x9,S
  cmp x10,x24
  b.HS 5b
  ldr x10,[x9,8]
  cmp x10,RegExpCtor
  b.NE 5b
  str x30,[sp,-16]!
  bl Lregexp_method
  ldr x30,[sp],16
  cmp x0,x0
  ret
9:
  mov B,x0
  ldrh w10,[PC,2]
  ldr x11,[K,FRAME_CONSTS]
  ldr A,[x11,x10,lsl 3]
  member_slot 7f
  mov x11,D
  mov x0,B
  b 4b
7:
  mov x0,B
8:
  cmp sp,0
  ret

// The offset of the code of function \fn in the script, for the optimizer.
// \dst = 0 if it can go or isn't bytecode. Clobbers: flags
.macro own_accessor_code dst,fn,t1,t2
  mov \dst,0
  eor \t1,\fn,FUNCTION_TAG
  sub \t2,\t1,S
  cmp \t2,x24
  b.HS 977f
  ldr \t1,[\t1,8]
  ldr \t2,[S,POOL_START]
  cmp \t1,\t2
  b.HS 977f
  ldr \t2,[\t1,ENTRY_PC]
  adr \dst,Linterp_enter
  cmp \t2,\dst
  sub \dst,\t1,S
  csel \dst,\dst,xzr,EQ
977:
.endm

// A GetNamed that caches no accessor of a prototype keeps the kind of the last
// object, the offset of the getter in it or in its vector, and its code in the
// place of the epoch.
// In: x0 = object with attributes, x10 = its address, x13 = its kind,
//     PC = operands
// Out: as Linterp_get_accessor
Linterp_own_getter:
  ldurh w9,[PC,-2]
  ldp x11,x12,[PC,8]
  ldr x14,[PC,24]
  cmp x11,x13
  mov w11,OP_GetNamed
  ccmp w9,w11,0,EQ
  b.NE 1f
  cbnz x14,Linterp_cached_getter
  ldr x11,[x10,OBJ_HEADER]
  tst x13,1<<OUTLINE_KIND_BIT
  csel x10,x10,x11,EQ
  ldr x11,[x10,x12]
  mov x12,x0
  b Linterp_call_function
1:
  stp x30,x0,[sp,-32]!
  stp x10,x13,[sp,16]
  ldrh w9,[PC,2]
  ldr x11,[K,FRAME_CONSTS]
  ldr B,[x11,x9,lsl 3]
  untag_key B
  mov C,x10
  bl Lattr_slot
  ldp x10,x13,[sp,16]
  ldp x30,x0,[sp],32
  cbz D,Linterp_cached_getter
  super_site x9,x11
  b.EQ 8b
  ldurh w9,[PC,-2]
  tbz T,0,3f
  ldr x11,[D]
  mov x12,x0
  cmp w9,OP_GetNamed
  b.NE Linterp_call_function
  // The getter of a single object can go.
  ldr x9,[PC,24]
  ldr x14,[PC,8]
  cmp x9,0
  ccmp x14,ACCESSOR_ONE,4,NE
  b.NE Linterp_call_function
  str xzr,[PC,24]
  tbz x13,OUTLINE_KIND_BIT,2f
  ldr x10,[x10,OBJ_HEADER]
2:
  sub D,D,x10
  stp x13,D,[PC,8]
  own_accessor_code x9,x11,x10,x14
  str w9,[PC,4]
  b Linterp_call_function
3:
  // The shared entries have only ordinary fields.
  cmp w9,OP_GetNamedMega
  b.NE 8b
  ldr x0,[D]
  ret

// In: x0 = arguments object, x10 = its address, PC = operands
// Out: as Linterp_get_accessor
Linterp_arguments_length:
  ldp x13,x14,[x10,ARG_FRAME]
  cbz x13,8b
  ldrh w9,[PC,2]
  ldr x11,[K,FRAME_CONSTS]
  ldr x9,[x11,x9,lsl 3]
  and x9,x9,0xffffffffffff
  ldr x9,[x9]
  and x9,x9,0xffffffffffffff
  mov x11,0x656c
  movk x11,0x676e,lsl 16
  movk x11,0x6874,lsl 32
  cmp x9,x11
  b.NE 8b
  ucvtf d0,x14
  fmov x0,d0
  ldurh w9,[PC,-2]
  cmp w9,OP_GetNamed
  b.NE 1f
  mov w9,OP_GetArrayLength
  sturh w9,[PC,-2]
  interp_retire_chain PC
  str xzr,[PC,32]
Linterp_arguments_learned:
  mov x9,Arguments
  str x9,[PC,IC_LENGTH_KIND]
  str x30,[sp,-16]!
  sub x15,PC,2
  bl Linterp_nospec_mark
  ldr x30,[sp],16
1:
  cmp x0,x0
  ret

// Run a bytecode getter in a frame below everything on the stack. The caller
// keeps its stack in FRAME_SP until the return, like machine code does. An
// exception finds the instruction of the read in FRAME_BCP.
// In:  x0 = receiver, x11 = getter, x13 = closure, x14 = descriptor
// Out: EQ and x0 = value
// Clobbers: every register not preserved
// Preserves: P, K, J, S, R, x24-x29
Linterp_enter_getter:
  ldr x9,[K,FRAME_SP]
  ldr x10,[S,INTERP_PC]
  stp x30,P,[sp,-16]!
  stp PC,ACC,[sp,-16]!
  stp x9,xzr,[sp,-16]!
  mov x9,sp
  str x9,[K,FRAME_SP]
  interp_throw_pc x10,x9,x12
  sub sp,sp,80
  mov x10,0
  stp x0,x11,[sp,FRAME_THIS]
  mov x11,sp
  // The return of the getter pairs with this call.
  bl 1f
  mov x0,ACC
  ldr x9,[sp],16
  str x9,[K,FRAME_SP]
  ldp PC,ACC,[sp],16
  ldp x30,P,[sp],16
  cmp x0,x0
  ret
1:
  orr PC,x30,1
  b Linterp_call

// Read a property of super in the frame K without a cache.
// In: x0 = key, x1 = object of the lookup
// Out: x0 = value; runs user code
Linterp_super_value:
  add x9,JS_TAG,1
  cmp x1,x9
  b.EQ Lthrow_super_value
  mov C,x1
  mov B,x0
  ldr A,[K,FRAME_THIS]
  b Llookup_receiver

// Objects made later can get wide layouts of another transition chain for
// good. Let each site drop its older cases once, and make a guess there
// again. PC+24 marks a site that did. Layouts of one chain share their
// key vector.
// In:  x3 = new kind, x17 = old wide kind, PC = operands
// Out: EQ if the old cases go
// Clobbers: x15-x17
// Preserves: x0-x14
Linterp_get_generation:
  ldr x15,[PC,24]
  cbnz x15,1f
  and x15,x3,0xffffffffffff
  and x17,x17,0xffffffffffff
  ldr x15,[x15,8]
  ldr x17,[x17,8]
  cmp x15,x17
  b.EQ 1f
  mov w15,1
  str x15,[PC,24]
  ldr x15,[K,FRAME_CONSTS]
  ldr x15,[x15,CODE_HDR_DESC]
  ldr x17,[x15,FNDESC_NOSPEC]
  cbz x17,2f
  ldr x15,[x15,FNDESC_CODE]
  sub x15,PC,x15
  sub x15,x15,2
  lsr x16,x15,4
  add x17,x17,x16,lsl 1
  ubfx x15,x15,1,3
  mov w16,1
  lsl w15,w16,w15
  ldrb w16,[x17]
  bic w16,w16,w15
  strb w16,[x17]
2:
  cmp x0,x0
  ret
1:
  cmp sp,0
  ret

// x0 = receiver, PC = the operands of a named load. Reads the property,
// teaches the cache of the instruction and returns the value.
Linterp_get_learn:
  sub sp,sp,LEARN_FRAME
  stp x0,x30,[sp]
  ldrh w10,[PC,2]
  ldr x11,[K,FRAME_CONSTS]
  mov x1,x0
  ldr x0,[x11,x10,lsl 3]
  str x0,[sp,24]
  // Share the lookup once this site has seen another getter.
  ldurh w9,[PC,-2]
  ldr x10,[PC,24]
  cmp w9,OP_GetNamed
  ccmp x10,0,4,EQ
  and x9,x0,0xffffffffffff
  csel x9,x9,xzr,NE
  str x9,[S,SITE_KEY]
#ifdef LJS_VM_PROF
  str x1,[sp,32]
  and x0,x0,0xffffffffffff
  mov x2,PC
  ldr x3,[K,FRAME_CONSTS]
  ldr x3,[x3,CODE_HDR_DESC]
  system(js_vm_debug_miss)
  ldr x1,[sp,32]
  ldr x0,[sp,24]
#endif
  super_site x9,x10
  b.EQ 1f
  mov x2,At
  bl Lbinary
  b 2f
1:
  bl Linterp_super_value
2:
  str x0,[sp,16]
  ldr x0,[sp]
  ldr x1,[sp,24]
  untag_key x1
  eor x2,x0,OBJECT_TAG
  sub x9,x2,S
  cmp x9,x24
  b.HS Linterp_get_learn_function
  // Slots can gain an index without a change that a guard would see.
  cmp x1,JS_TAG
  b.HS 3f
  ldrb w9,[x1]
  sub w9,w9,48
  cmp w9,9
  b.LS Linterp_get_learn_done
3:
  ldr x3,[x2,8]
  lsr x9,x3,48
  fold_attributes x9
  sub x9,x9,SHAPE_KIND
  cmp x9,2
  b.HI Linterp_get_learn_dictionary
  // The case goes into the instruction. An instruction that has seen
  // another kind or prototype keeps its cases in a record instead.
  ldr x5,[x2,PROTO]
  sub x10,PC,2
  mov x11,PC
  ldrh w12,[x10]
  cmp w12,OP_GetNamed
  b.EQ Linterp_get_learn_shape
  cmp w12,OP_GetNamedSame
  b.EQ Linterp_get_learn_shape
  cmp w12,OP_GetNamedArray
  b.EQ Linterp_get_learn_shape
  cmp w12,OP_GetNamedOne
  b.EQ Linterp_get_learn_shape
  cmp w12,OP_GetNamedFn
  b.EQ Linterp_get_learn_shape
  cmp w12,OP_GetArrayLength
  b.EQ Linterp_get_learn_shape
  cmp w12,OP_GetTypedField
  b.EQ Linterp_get_learn_shape
  cmp w12,OP_GetNamedStr
  b.EQ Linterp_get_learn_shape
  cmp w12,OP_GetNamedKind
  b.EQ Linterp_get_learn_shape
  cmp w12,OP_GetNamedPoly
  b.EQ 21f
  cmp w12,OP_GetNamedMega
  b.EQ Linterp_get_learn_done
  ldr x13,[PC,8]
  cmp x13,x3
  b.EQ 27f
  // Later instances may start with more inline space. Keep one case
  // while that capacity grows. A return to an older layout needs both.
  cmp w12,OP_GetNamedOutline
  ccmp x9,2,0,EQ
  b.NE 29f
  and x14,x13,0xffffffffffff
  and x15,x3,0xffffffffffff
  ldr x14,[x14,-24]
  ldr x15,[x15,-24]
  ldr x14,[x14,-16]
  ldr x15,[x15,-16]
  cmp x15,x14
  b.HI Linterp_get_learn_shape
  mov x17,x13
  bl Linterp_get_generation
  b.EQ Linterp_get_learn_shape
  b 29f
27:
  cmp w12,OP_GetNamedOwn
  b.EQ Linterp_get_learn_shape
  cmp w12,OP_GetNamedOutline
  b.EQ Linterp_get_learn_shape
  ldr x13,[PC,16]
  cmp x13,x5
  b.EQ Linterp_get_learn_shape
29:
  ldr x14,[PC,40]
  cbnz x14,22f
  interp_pool x14,IC_POLY_SIZE,x15,x16,Linterp_get_learn_done
  stp xzr,xzr,[x14,IC_POLY_TRIED]
  str x14,[PC,40]
22:
  // The site can be polymorphic for the second time.
  add x15,x14,8
  interp_retire_chain x15
  mov x15,1
  str x15,[x14]
  ldr x15,[PC]
  ldp x16,x17,[PC,8]
  stp x15,x16,[x14,8]
  ldp x15,x16,[PC,24]
  stp x17,x15,[x14,24]
  str x16,[x14,40]
  str w12,[x14,8]
21:
  ldr x14,[PC,40]
  ldr x15,[x14]
  add x11,x14,8
  mov x16,0
23:
  cmp x16,x15
  b.HS 24f
  ldr x17,[x11,8]
  cmp x17,x3
  b.NE 231f
  ldrh w17,[x11]
  cmp w17,OP_GetNamedOwn
  b.EQ 25f
  cmp w17,OP_GetNamedOutline
  b.EQ 25f
  ldr x17,[x11,16]
  cmp x17,x5
  b.EQ 25f
231:
  add x11,x11,40
  add x16,x16,1
  b 23b
24:
  // The other cases can belong to an older generation of objects.
  cmp x9,2
  b.NE 241f
  ldr x17,[x14,16]
  lsr x16,x17,48
  cmp x16,OUTLINE_KIND
  b.NE 241f
  bl Linterp_get_generation
  b.NE 241f
  str xzr,[x14,IC_POLY_TRIED]
  mov x11,PC
  b Linterp_get_learn_shape
241:
  ldr x15,[x14]
  cmp x15,4
  b.LO 26f
  // The shared lookup has no other receiver for a getter of super.
  super_site x15,x16
  b.EQ Linterp_get_learn_done
  mov w12,OP_GetNamedMega
  strh w12,[x10]
  b Linterp_get_learn_done
26:
  // A failed lookup must not leave an uninitialized case for the JIT. Keep
  // the chain record of a dropped case, which machine code can still check.
  str wzr,[x11]
  interp_retire_chain x11
25:
  mov x10,x11
Linterp_get_learn_shape:
  stp x11,x10,[sp,64]
  lsr x9,x3,48
  cmp x9,SHAPE_KIND+1
  b.EQ Linterp_get_learn_proto
  bl Lshape_find
  cbz x3,Linterp_get_learn_attribute
Linterp_get_learn_own:
  bl Linterp_field_offset
  ldp x13,x14,[sp,64]
  mov w12,OP_GetNamedOwn
  mov w15,OP_GetNamedOutline
  csel w12,w12,w15,EQ
  // Own fields reuse the prototype word for a numeric hint.
  ldr x15,[sp,16]
  cmp x15,JS_TAG
  cset x15,LO
  interp_retire_chain x13
  str w3,[x13,4]
  stp x9,x15,[x13,8]
Linterp_get_commit:
  ldrh w15,[x14]
  strh w12,[x14]
  cbnz w15,Linterp_get_learn_done
  ldr x11,[PC,40]
  ldr x12,[x11]
  add x12,x12,1
  str x12,[x11]
  mov w12,OP_GetNamedPoly
  sturh w12,[PC,-2]
Linterp_get_learn_done:
  ldr x30,[sp,8]
  ldr x0,[sp,16]
  add sp,sp,LEARN_FRAME
  ret
// The object has no ordinary field with the name.
Linterp_get_learn_attribute:
  ldr x3,[x2,OBJ_KIND]
  tbz x3,ATTR_KIND_BIT,Linterp_get_learn_proto
  bl Lattr_find
  cbz x3,Linterp_get_learn_proto
  ldr x9,[x3]
  ldur x9,[x9,ATTR_FLAGS]
  tbnz x9,0,Linterp_get_learn_done
  b Linterp_get_learn_own
Linterp_get_learn_dictionary:
  // An own data property of a dictionary or a function: the cache holds
  // the address of its value while MEMBER_EPOCH stays.
  ldurh w12,[PC,-2]
  cmp w12,OP_GetNamed
  b.EQ 33f
  cmp w12,OP_GetNamedOne
  b.EQ 33f
  cmp w12,OP_GetNamedFn
  b.EQ 33f
  cmp w12,OP_GetNamedSame
  b.EQ 33f
  cmp w12,OP_GetTypedField
  b.EQ 33f
  cmp w12,OP_GetNamedKind
  b.EQ 33f
  cmp w12,OP_GetNamedStr
  b.NE Linterp_get_learn_done
33:
  str x9,[sp,88]
  cmp x3,TypedMarker
  b.NE 330f
  // Cache only an unshadowed built-in getter. The getter identity also
  // covers an accessor installed under a different key.
  ldr x14,[x2]
  cbnz x14,Linterp_get_learn_done
  ldr x14,[x2,PROTO]
  mov w16,4
331:
  eor x15,x14,OBJECT_TAG
  sub x9,x15,S
  cmp x9,x24
  b.HS Linterp_get_learn_done
  ldr x9,[x15,8]
  lsr x10,x9,48
  mov w11,0xfff9
  cmp x9,0
  ccmp w10,w11,4,NE
  b.NE Linterp_get_learn_done
  mov x17,x2
  mov x2,x15
  bl Lscan_prototype
  mov x2,x17
  cbz x3,335f
  ldp x9,x10,[x3,16]
  tbz x10,0,336f
  add x11,JS_TAG,NativeRef
  sub x9,x9,x11
  sub x10,x9,361
  cmp x10,3
  b.HI Linterp_get_learn_done
  ldr x11,[S,MEMBER_EPOCH]
  interp_retire_chain PC
  str w11,[PC,4]
  ldr x10,[x2,PROTO]
  stp x9,x10,[PC,8]
  mov w12,OP_GetTypedField
  sturh w12,[PC,-2]
  b Linterp_get_learn_done
335:
  ldr x14,[x15,PROTO]
  subs w16,w16,1
  b.NE 331b
  b Linterp_get_learn_done
336:
  // A method. A name that can be a number never reaches the prototype.
  tbnz x1,63,Linterp_get_learn_done
  ldrb w9,[x1]
  sub w10,w9,'0'
  cmp w10,9
  mov w10,'-'
  ccmp w9,w10,4,HI
  mov w10,'I'
  ccmp w9,w10,4,NE
  mov w10,'N'
  ccmp w9,w10,4,NE
  b.EQ Linterp_get_learn_done
  b 34f
330:
  cmp x9,1
  b.EQ 34f
  // A dictionary, a regular expression, or a built-in object such as Math.
  cbz x3,34f
  ldr x14,[x2]
  cbnz x14,331f
  // Built-in kinds that store everything but ordinary properties.
  .irp kind,DateCtor,ViewMarker,BufferMarker
    cmp x3,\kind
    b.EQ 34f
  .endr
  adr x14,Lgenerator_name
  cmp x3,x14
  b.EQ 34f
  sub x14,x3,SetCtor
  cmp x14,PromiseCtor-SetCtor
  b.LS 34f
331:
  cmp x3,RegExpCtor
  b.EQ 34f
  lsr x14,x3,48
  mov w15,0xfff9
  cmp w14,w15
  b.NE Linterp_get_learn_done
34:
  bl Lscan_prototype
  cbz x3,39f
  mov x14,x3
  ldr x3,[x2,8]
  ldr x15,[x14,24]
  mov x16,-(WRITABLE+ENUMERABLE+CONFIG)-1
  tst x15,x16
  b.EQ 340f
  tbz x15,0,Linterp_get_learn_done
  mov x16,x14
  mov x9,x2
  mov x11,0
  b 207f
340:
  ldr x13,[x14,16]
  add x15,JS_TAG,ArrayHole
  cmp x13,x15
  b.EQ Linterp_get_learn_done
  add x14,x14,16
  cbz x3,341f
342:
  ldr x11,[S,MEMBER_EPOCH]
  interp_retire_chain PC
  str w11,[PC,4]
  stp x3,x0,[PC,8]
  str x14,[PC,24]
  mov w12,OP_GetNamedSame
  sturh w12,[PC,-2]
  b Linterp_get_learn_done
341:
  // A site that keeps reading other plain dictionaries looks up each one. From
  // the second one, cache a dictionary only after a run of reads, so that a
  // site with long runs stays direct. An epoch of zero shows every read here.
  ldurh w12,[PC,-2]
  ldr x11,[PC,16]
  ldr w15,[PC,4]
  cmp w12,OP_GetNamedSame
  ccmp x11,x0,0,EQ
  ccmp w15,0,4,EQ
  b.NE 342b
  ldr x12,[PC,40]
  cbnz x12,343f
  interp_pool x12,IC_POLY_SIZE,x15,x16,Linterp_get_learn_done
  str xzr,[x12]
  stp xzr,xzr,[x12,IC_POLY_TRIED]
  str x12,[PC,40]
343:
  ldp w11,w15,[x12,IC_POLY_DICTS]
  cmp w15,w0
  b.NE 344f
  add w11,w11,SITE_READ
  str w11,[x12,IC_POLY_DICTS]
  tbz w11,SITE_READS_BIT,Linterp_get_learn_done
  str xzr,[x12,IC_POLY_DICTS]
  b 342b
344:
  and w11,w11,SITE_READ-1
  add w11,w11,1
  cmp w11,SITE_DICTS
  b.HS 345f
  stp w11,w0,[x12,IC_POLY_DICTS]
  cmp w11,2
  b.LO 342b
  ldurh w12,[PC,-2]
  cmp w12,OP_GetNamedSame
  b.NE Linterp_get_learn_done
  str wzr,[PC,4]
  b Linterp_get_learn_done
345:
  super_site x15,x16
  b.EQ 342b
  mov w12,OP_GetNamedMega
  sturh w12,[PC,-2]
  b Linterp_get_learn_done
39:
  // Not an own property: the receiver is the first guard of a chain.
  sub x10,PC,2
  stp PC,x10,[sp,64]
  ldr x14,[sp,88]
  ldr x15,[x2]
  cmp x14,3
  ccmp x15,0,0,HI
  b.NE 38f
  // Objects of one kind without own properties share a case. A plain
  // dictionary gets it when the site sees a second receiver.
  ldr x9,[x2,8]
  cbnz x9,393f
  ldurh w12,[PC,-2]
  ldp x10,x11,[PC,16]
  cmp w12,OP_GetNamedKind
  b.EQ 393f
  cmp w12,OP_GetNamed
  b.NE 37f
  cbnz x11,393f
37:
  cmp w12,OP_GetNamedOne
  b.NE 392f
  ldr x11,[sp]
  cmp x10,x11
  b.NE 393f
  b 392f
38:
  sub x15,x15,x2
  cmp x14,1
  b.NE 391f
  // A function with only its first own properties stands for all such,
  // but some lack a prototype or had their name or length deleted.
  ldr x13,[x2]
  cbz x13,392f
  ldr x13,[x13,PROP_SETTER]
  cmp x13,FIRST_OWN
  b.NE 392f
  bl Lfirst_key
  cbnz D,392f
  mov x9,3
  str x9,[sp,80]
  ldr x9,[x2,PROTO]
  b Linterp_get_build_chain
391:
  // So does a regular expression. Its lastIndex sits inside it.
  ldr x9,[x2,8]
  cmp x9,RegExpCtor
  b.NE 392f
  cmp x15,REGEXP_LAST
  b.NE 392f
393:
  mov x9,5
  str x9,[sp,80]
  ldr x9,[x2,PROTO]
  b Linterp_get_build_chain
392:
  mov x9,2
  str x9,[sp,80]
  orr x9,x2,OBJECT_TAG
  b Linterp_get_build_chain
Linterp_get_learn_function:
  eor x2,x0,FUNCTION_TAG
  sub x9,x2,S
  cmp x9,x24
  b.HS 31f
  ldr x3,[x2,8]
  mov x9,1
  b Linterp_get_learn_dictionary
31:
  // A string owns its length and its indices. A property it inherits
  // has its guards start at String.prototype.
  lsr x9,x0,48
  mov w10,0xfffa
  cmp w9,w10
  b.NE 310f
  ldurh w12,[PC,-2]
  cmp w12,OP_GetNamed
  mov w13,OP_GetNamedStr
  ccmp w12,w13,4,NE
  b.NE Linterp_get_learn_done
  ldr x9,[x1]
  and x9,x9,0xffffffffffffff
  mov x10,0x656c
  movk x10,0x676e,lsl 16
  movk x10,0x6874,lsl 32
  cmp x9,x10
  b.NE 3105f
  cmp w12,OP_GetNamed
  b.NE Linterp_get_learn_done
  mov w12,OP_GetArrayLength
  sturh w12,[PC,-2]
  b Linterp_get_learn_done
3105:
  ldrb w9,[x1]
  sub w9,w9,48
  cmp w9,10
  b.LO Linterp_get_learn_done
  mov x9,4
  str x9,[sp,80]
  sub x10,PC,2
  stp PC,x10,[sp,64]
  add x2,S,STRING_PROTO
  add x9,S,STRING_PROTO
  orr x9,x9,OBJECT_TAG
  b Linterp_get_build_chain
310:
  // Record that a string property was also probed on a number.
  cmp x0,JS_TAG
  b.HS 3103f
  ldurh w9,[PC,-2]
  cmp w9,OP_GetNamedStr
  b.NE Linterp_get_learn_done
  str JS_TAG,[PC,8]
  b Linterp_get_learn_done
3103:
  // A native function or namespace keeps its properties in an object of
  // its own: the cache is that of one dictionary.
  lsr x9,x0,48
  mov w10,0xfff9
  cmp w9,w10
  b.NE 3100f
  ldr x2,[S,NATIVE_CACHE]
3101:
  cbz x2,Linterp_get_learn_done
  ldr x9,[x2,8]
  cmp x9,x0
  b.EQ 3102f
  ldr x2,[x2,32]
  b 3101b
3102:
  ldr x3,[x2,8]
  mov x9,3
  b Linterp_get_learn_dictionary
3100:
  // The length of an array. A symbol has no text to compare.
  tbnz x1,63,Linterp_get_learn_done
  eor x2,x0,ARRAY_TAG
  sub x9,x2,S
  cmp x9,x24
  b.HS Linterp_get_learn_done
  ldr x9,[x1]
  and x9,x9,0xffffffffffffff
  mov x10,0x656c
  movk x10,0x676e,lsl 16
  movk x10,0x6874,lsl 32
  cmp x9,x10
  b.NE 311f
  ldurh w12,[PC,-2]
  cmp w12,OP_GetNamed
  b.NE Linterp_get_learn_done
  mov w12,OP_GetArrayLength
  sturh w12,[PC,-2]
  b Linterp_get_learn_done
311:
  // An array without own properties: the guards start at Array.prototype.
  ldurh w12,[PC,-2]
  cmp w12,OP_GetNamed
  b.EQ 312f
  cmp w12,OP_GetNamedArray
  b.NE Linterp_get_learn_done
312:
  ldr x9,[x2,24]
  cbnz x9,Linterp_get_learn_done
  mov x9,1
  str x9,[sp,80]
  sub x10,PC,2
  stp PC,x10,[sp,64]
  add x9,S,ARRAY_PROTO
  orr x9,x9,OBJECT_TAG
  b Linterp_get_build_chain
Linterp_get_learn_proto:
  // A field of the prototype.
  ldr x9,[x2]
  cbnz x9,Linterp_get_learn_done
  ldr x4,[x2,PROTO]
  eor x9,x4,OBJECT_TAG
  sub x10,x9,S
  cmp x10,x24
  b.HS 7f
  ldr x3,[x9,8]
  lsr x10,x3,48
  cmp x10,SHAPE_KIND
  b.NE 7f
  bl Lshape_find
  cbz x3,7f
  ldr x4,[x2,PROTO]
  eor x9,x4,OBJECT_TAG
  ldr x10,[x9,8]
  and x11,x10,0xffffffffffff
  ldr x12,[x11]
  cmp x12,MAX_SHAPE_FIELDS*8
  b.LS 61f
  ldr x11,[x11,8]
61:
  sub x3,x3,x11
  add x3,x3,24
  ldr x12,[x2,8]
  ldp x13,x14,[sp,64]
  interp_retire_chain x13
  str w3,[x13,4]
  stp x12,x4,[x13,8]
  str x10,[x13,24]
  mov w12,OP_GetNamedProto
  b Linterp_get_commit
7:
  // A data property further up, or of a dictionary: record its address
  // and the first two words of each object below its owner. Those words
  // change when a property is added; MEMBER_EPOCH covers the rest.
  str xzr,[sp,80]
  ldr x9,[x2,PROTO]
Linterp_get_build_chain:
  // Build the chain on the stack. Allocate its record only on success.
  add x10,sp,LEARN_GUARDS
  mov x11,0
Linterp_get_chain_next:
  eor x9,x9,OBJECT_TAG
  sub x13,x9,S
  cmp x13,x24
  b.LO 72f
  // A shaped receiver with no match through null can reuse the same
  // chain guards. The slot is constant and has no descriptor owner.
  eor x9,x9,OBJECT_TAG
  add x13,JS_TAG,1
  cmp x9,x13
  b.NE Linterp_get_learn_done
  ldr x13,[sp,80]
  cbnz x13,Linterp_get_learn_done
  mov x9,0
  adr x16,Linterp_absent_slot
  b Linterp_get_chain_value
  .p2align 3
Linterp_absent_slot:
  .quad Tag
72:
  ldp x13,x3,[x9]
  stp x9,x10,[sp,32]
  str x11,[sp,48]
  // The receiver of GetNamedOne has no such own property.
  ldr x14,[sp,80]
  cmp x14,2
  ccmp x11,0,0,EQ
  b.EQ 5f
  lsr x14,x3,48
  cmp x14,SHAPE_KIND
  b.EQ 3f
  cmp x14,SHAPE_KIND+1
  b.NE 73f
  cbnz x13,Linterp_get_learn_done
  b 5f
73:
  // Array.prototype and Function.prototype are dictionaries too.
  cmp x3,ArrayProto
  mov x14,FnPrototype
  ccmp x3,x14,4,NE
  mov x14,StringProto
  ccmp x3,x14,4,NE
  ccmp x3,0,4,NE
  b.EQ 205f
  add x14,S,REGEXP_PROTO
  cmp x9,x14
  b.NE Linterp_get_learn_done
205:
  mov x17,x2
  mov x2,x9
  bl Lscan_prototype
  mov x2,x17
  cbz x3,5f
  ldr x15,[x3,24]
  tbnz x15,0,206f
  mov x16,-(WRITABLE+ENUMERABLE+CONFIG)-1
  tst x15,x16
  b.NE Linterp_get_learn_done
  add x16,x3,16
  b Linterp_get_chain_value
206:
  mov x16,x3
  ldp x12,x13,[x2,8]
  super_site x14,x15
  ldr x14,[sp,80]
  b.EQ 2061f
  cbz x14,Linterp_get_learn_accessor
  cmp x14,5
  b.EQ Linterp_get_learn_accessor
  cmp x14,2
  b.NE Linterp_get_learn_done
  // Dictionaries with only symbols share a case like those without own
  // properties. The first guard is the receiver.
  ldr x15,[sp,24]
  tbz x15,49,207f
  ldp x15,x13,[x2]
  cbnz x13,207f
  skip_symbols x15,x10,x13
  cbnz x15,207f
  sub x11,x11,1
  add x15,sp,LEARN_GUARDS
  mov x10,x11
2062:
  cbz x10,2063f
  ldp x12,x13,[x15,24]
  stp x12,x13,[x15]
  ldr x12,[x15,40]
  str x12,[x15,16]
  add x15,x15,24
  sub x10,x10,1
  b 2062b
2063:
  mov x12,0
  ldr x13,[x2,PROTO]
  b Linterp_get_learn_accessor
2061:
  cmp x14,2
  b.NE Linterp_get_learn_done
207:
  mov x12,ACCESSOR_ONE
  ldr x13,[sp]
  super_site x14,x15
  cinc x12,x12,EQ
// x16 = accessor of object x9, x11 = guards on the stack, x12 and x13 = the
// kind and prototype words for Linterp_get_accessor.
Linterp_get_learn_accessor:
  ldurh w14,[PC,-2]
  cmp w14,OP_GetNamed
  b.NE Linterp_get_learn_done
  add x10,sp,LEARN_ACCESSOR
  stp x12,x13,[x10]
  str x16,[sp,88]
  add x16,x16,16
  mov x10,x9
  mov x13,PC
  bl Linterp_fill_chain
  ldr w14,[S,MEMBER_EPOCH]
  str w14,[PC,4]
  add x16,sp,LEARN_ACCESSOR
  ldp x12,x13,[x16]
  ldr x16,[sp,88]
  stp x12,x13,[PC,8]
  str x16,[PC,24]
  b Linterp_get_learn_done
3:
  cbnz x13,Linterp_get_learn_done
  bl Lshape_find
  ldp x9,x10,[sp,32]
  ldr x11,[sp,48]
  cbz x3,5f
  ldr x14,[x9,8]
  and x15,x14,0xffffffffffff
  ldr x17,[x15]
  cmp x17,MAX_SHAPE_FIELDS*8
  b.LS 32f
  ldr x15,[x15,8]
32:
  sub x3,x3,x15
  add x3,x3,24
  add x16,x9,x3
  cmp x11,IC_CHAIN_GUARDS
  b.HS Linterp_get_long_chain
  ldp x13,x14,[x9]
  str x9,[x10]
  stp x13,x14,[x10,8]
  add x11,x11,1
  b Linterp_get_chain_value
5:
  cmp x11,IC_CHAIN_GUARDS
  b.HS Linterp_get_long_chain
  ldp x13,x14,[x9]
  str x9,[x10],24
  stp x13,x14,[x10,-16]
  add x11,x11,1
  ldr x9,[x9,PROTO]
  b Linterp_get_chain_next
Linterp_get_long_chain:
  // The shared entries of inherited names have no limit.
  ldr x14,[sp,80]
  cbnz x14,Linterp_get_learn_done
  super_site x14,x15
  b.EQ Linterp_get_learn_done
  mov w14,OP_GetNamedMega
  sturh w14,[PC,-2]
  b Linterp_get_learn_done
Linterp_get_chain_value:
  ldr x13,[x16]
  add x14,JS_TAG,ArrayHole
  cmp x13,x14
  b.EQ Linterp_get_learn_done
  // A key at another address may hide it: it must be the value read.
  ldr x14,[sp,16]
  cmp x13,x14
  b.NE Linterp_get_learn_done
  ldr x10,[sp,80]
  cmp x10,1  // ordinary object or array
  ccmp x10,4,4,HI  // primitive string
  add x13,S,FUNCTION_PROTO
  ccmp x9,x13,4,NE
  csel x10,x9,xzr,EQ
  ldr x13,[sp,64]
  bl Linterp_fill_chain
  ldr x11,[S,MEMBER_EPOCH]
  ldp x13,x14,[sp,64]
  str w11,[x13,4]
  ldr x15,[sp,80]
  cbnz x15,81f
  ldr x9,[x2,8]
  ldr x10,[x2,PROTO]
  stp x9,x10,[x13,8]
  mov w12,OP_GetNamedChain
  b Linterp_get_commit
// Store the guards of Linterp_get_learn in the chain record of a case. A new
// record comes from the pool, or the lookup ends without one.
// In:  x10 = owner or 0, x11 = number of guards at sp+LEARN_GUARDS, x13 = case,
//      x16 = slot
// Out: the record at x13+32
// Clobbers: x9-x15, x17, sp+56, sp+96 and sp+104
// Preserves: x0-x8 and x16
Linterp_fill_chain:
  ldr x12,[x13,32]
  cbz x12,82f
  ldr x14,[x12,IC_CHAIN_ROOM]
  cmp x11,x14
  b.LS 84f
  // Machine code can still check the version of the short record.
  mov x15,x16
  interp_retire_chain x13
  mov x16,x15
82:
  mov x9,IC_CHAIN_SHORT
  mov x14,IC_CHAIN_MEDIUM
  cmp x11,x9
  csel x9,x9,x14,LS
  mov x14,IC_CHAIN_GUARDS
  cmp x11,x9
  csel x9,x9,x14,LS
  add x12,x9,x9,lsl 1
  lsl x12,x12,3
  add x12,x12,IC_CHAIN_HEADER+IC_CHAIN_SLOTS
  interp_pool x12,x12,x14,x15,Linterp_get_learn_done
  add x12,x12,IC_CHAIN_HEADER
  str x9,[x12,IC_CHAIN_ROOM]
  str x12,[x13,32]
84:
  str x12,[sp,56]
  str x10,[x12,IC_CHAIN_OWNER]
  stp x16,x11,[sp,96]
  add x9,x11,x11,lsl 1
  add x9,x9,2
  add x10,sp,96
  mov w15,0
80:
  ldr x13,[x10],8
  ldr x14,[x12]
  cmp x13,x14
  cinc w15,w15,NE
  str x13,[x12],8
  subs x9,x9,1
  b.NE 80b
  ldr x12,[sp,56]
  // Plain, nonempty dictionaries add keys through Lproperty_init. Other
  // prototypes, including shaped objects, keep the explicit checks.
  mov w13,0
  cbz x11,803f
  ldr x9,[sp,80]
  cbnz x9,803f
  add x9,x12,16
802:
  ldp x10,x14,[x9]
  cbz x14,803f
  ldr x14,[x9,16]
  cbnz x14,803f
  sub x14,x10,S
  cmp x14,COMPACT_SIZE
  b.LO 803f
  ldr x14,[x10,NONEXT]
  orr x14,x14,WATCHED_PROTO
  str x14,[x10,NONEXT]
  add x9,x9,24
  subs x11,x11,1
  b.NE 802b
  mov w13,1
803:
  ldr w14,[x12,IC_CHAIN_TRACKED]
  cmp w14,w13
  str w13,[x12,IC_CHAIN_TRACKED]
  cinc w15,w15,NE
  cbz w15,801f
  ldr w13,[x12,IC_CHAIN_VERSION]
  add w13,w13,1
  str w13,[x12,IC_CHAIN_VERSION]
801:
  ret
81:
  ldr x10,[sp]
  cmp x15,4
  b.NE 810f
  mov w9,OP_GetNamedStr
  strh w9,[x14]
  b Linterp_get_learn_done
810:
  cmp x15,5
  b.NE 811f
  ldr x10,[x2,PROTO]
  ldr x15,[x2]
  cbz x15,812f
  sub x15,x15,x2
812:
  stp x15,x10,[x13,8]
  ldr x15,[x2,8]
  str x15,[x13,24]
  mov w9,OP_GetNamedKind
  strh w9,[x14]
  b Linterp_get_learn_done
811:
  // Only GetNamedOne needs the receiver. Do not keep other objects alive.
  mov w9,OP_GetNamedArray
  cmp x15,1
  csel x10,xzr,x10,EQ
  b.EQ 82f
  mov w9,OP_GetNamedOne
  cmp x15,2
  b.EQ 82f
  ldr x10,[x2,PROTO]
  stp xzr,x10,[x13,8]
  mov w9,OP_GetNamedFn
  strh w9,[x14]
  b Linterp_get_learn_done
82:
  stp xzr,x10,[x13,8]
  strh w9,[x14]
  b Linterp_get_learn_done

// Quick entries: built-in functions that machine code of both tiers calls without a frame. A
// site knows the function when it is compiled, so each function has its own entry.
// In:  x16 = receiver ^ OBJECT_TAG (any value for a static function), x17 = first argument,
//      x23 = second argument
// Out: EQ and x16 = result, or NE if the general call has to run (see Lquick_general)
// Clobbers: x16, x17, x21, x23, x30, d30 and d31
// Preserves: all others
// A site that has checked the class of the receiver (Lquick_class) starts QUICK_CHECKED bytes behind the entry.
#define QUICK_CHECKED 20

// Id, count of arguments and entry.
.macro native_quick_list row
  \row CollectionMethods,1,Lquick_set_add
  \row CollectionMethods+1,1,Lquick_set_has
  \row CollectionMethods+2,1,Lquick_set_delete
  \row CollectionMethods+16,2,Lquick_map_set
  \row CollectionMethods+17,1,Lquick_map_has
  \row CollectionMethods+18,1,Lquick_map_delete
  \row CollectionMethods+24,1,Lquick_map_get
  \row CollectionMethods+32,1,Lquick_weak_set_add
  \row CollectionMethods+33,1,Lquick_weak_set_has
  \row CollectionMethods+34,1,Lquick_weak_set_delete
  \row CollectionMethods+48,2,Lquick_weak_map_set
  \row CollectionMethods+49,1,Lquick_weak_map_has
  \row CollectionMethods+50,1,Lquick_weak_map_delete
  \row CollectionMethods+56,1,Lquick_weak_map_get
  \row NativeDeref,0,Lquick_deref
  \row NativeRef+ArrayIs,1,Lquick_is_array
  \row NativeRef+Is,2,Lquick_is
  \row ARRAY_METHOD_includes,1,Lquick_includes
.endm

// In:  w0 = id of a built-in function, w1 = count of arguments
// Out: x2 = quick entry, or 0
// Clobbers: flags
Lquick_entry:
  .macro quick_entry_row id,count,label
    cmp w0,\id
    ccmp w1,\count,0,EQ
    b.NE 1f
    adr x2,\label
    ret
  1:
  .endm
  native_quick_list quick_entry_row
  .purgem quick_entry_row
  mov x2,0
  ret

// In:  x0 = id of a built-in function
// Out: x2 = class of the receivers its quick entry serves, or 0
// Clobbers: flags
Lquick_class:
  mov x2,WeakRefCtor
  cmp x0,NativeDeref
  b.EQ 3f
  sub x2,x0,CollectionMethods
  cmp x2,64
  b.HS 1f
  stp x1,x30,[sp,-16]!
  // Only set has two arguments.
  and w2,w2,31
  cmp w2,16
  cset w1,EQ
  add w1,w1,1
  bl Lquick_entry
  cbz x2,2f
  sub x2,x0,CollectionMethods
  lsr x2,x2,4
  add x2,x2,SetCtor
2:
  ldp x1,x30,[sp],16
  ret
1:
  mov x2,0
3:
  ret

// Go to Lquick_slow if the receiver has another class. This code has QUICK_CHECKED bytes.
.macro quick_receiver class
  lsr x21,x16,48
  cbnz x21,Lquick_slow
  ldr x21,[x16,OBJ_KIND]
  cmp x21,\class
  b.NE Lquick_slow
.endm
// The lookups are the same for three results.
#define QUICK_HAS   0  // a boolean
#define QUICK_GET   1  // the value or undefined
#define QUICK_FIND  2  // the entry or 0
.macro quick_found get
.if \get == QUICK_GET
  ldr x16,[x21,COLLECTION_VALUE]
.elseif \get == QUICK_FIND
  mov x16,x21
.else
  add x16,JS_TAG,3
.endif
  ret
.endm
.macro quick_missed get
.if \get == QUICK_GET
  mov x16,JS_TAG
.elseif \get == QUICK_FIND
  mov x16,0
.else
  add x16,JS_TAG,2
.endif
  cmp x16,x16
  ret
.endm
// Find the key x17, which is equal only to itself, in the collection x16.
// Out: x21 = entry and EQ, or go to \miss
// Clobbers: x16, x23
.macro quick_identity miss
  ldp x21,x23,[x16,COLLECTION_TABLE]
  cbz x23,\miss
  eor x16,x17,x17,lsr 32
  .irp bits,16,8,3
    eor x16,x16,x16,lsr \bits
  .endr
  and x23,x16,x23
  ldr x21,[x21,x23,lsl 3]
981:
  cbz x21,\miss
  ldr x23,[x21,COLLECTION_KEY]
  cmp x23,x17
  b.EQ 982f
  ldr x21,[x21,COLLECTION_CHAIN]
  b 981b
982:
.endm

// A weak collection has only objects and symbols as keys.
.macro quick_weak label,class,get
\label:
  quick_receiver \class
  cmp x17,ARRAY_TAG
  b.LO 1f
  quick_identity 2f
  quick_found \get
1:
  sub x21,x17,JS_TAG
  cmp x21,3
  b.LS 2f
  cmp x17,JS_TAG
  b.LO 2f
  lsr x21,x17,48
  mov w23,StrTag>>48&65535
  cmp w21,w23
  b.NE Lquick_slow
2:
  quick_missed \get
.endm

.macro quick_strong label,class,get
\label:
  quick_receiver \class
  cmp x17,ARRAY_TAG
  b.LO 1f
9:
  quick_identity 8f
  quick_found \get
8:
  quick_missed \get
1:
  mov x21,StrTag
  eor x21,x21,x17
  lsr x23,x21,47
  cbnz x23,4f
  // The weak row of a flat string has its hash, see Lcollection_hash.
  fmov d31,x30
  calendar_const w23,0x9e3779b1
  mul x23,x21,x23
  ldr x30,[S,TEXT_HASH_MASK]
  and x23,x30,x23,lsr 20
  ldr x30,[S,MEMBER_TABLE]
  add x23,x30,x23,lsl 4
  sub x23,x23,TEXT_HASH_OFFSET
  ldp x30,x23,[x23]
  cmp x30,x21
  b.NE 7f
  ldr x30,[S,REGEXP_EPOCH]
  cmp x30,x23,lsr 32
  b.NE 7f
  .irp bits,16,8,3
    eor w23,w23,w23,lsr \bits
  .endr
  ldp x21,x30,[x16,COLLECTION_TABLE]
  cbz x30,3f
  and x30,x30,x23
  ldr x21,[x21,x30,lsl 3]
2:
  cbz x21,3f
  ldr x30,[x21,COLLECTION_KEY]
  cmp x30,x17
  b.EQ 6f
  ldr x30,[x21,COLLECTION_HASH]
  cmp x30,x23
  b.EQ 21f
  ldr x21,[x21,COLLECTION_CHAIN]
  b 2b
21:
  // Compare the text of two flat strings from its end. The last step can read a part of the counts.
  ldr x30,[x21,COLLECTION_KEY]
  fmov d30,x21
  mov x21,StrTag
  eor x17,x17,x21
  eor x30,x30,x21
  lsr x21,x30,47
  cbnz x21,7f
  ldr x16,[x17,STR_COUNTS]
  ldr x21,[x30,STR_COUNTS]
  cmp x16,x21
  b.NE 7f
  add x17,x17,w16,uxtw
  add x30,x30,w16,uxtw
22:
  ldr x23,[x17,-8]!
  ldr x21,[x30,-8]!
  cmp x23,x21
  b.NE 7f
  subs w16,w16,8
  b.HI 22b
  fmov x21,d30
  cmp x21,x21
  b 6f
3:
  // The key can have a seeded hash.
  ldr x23,[x16,COLLECTION_SEEDED]
  cbnz x23,7f
  fmov x30,d31
  b 8b
6:
  fmov x30,d31
  quick_found \get
7:
  fmov x30,d31
  b Lquick_slow
4:
  cmp x17,JS_TAG
  b.LO 5f
  // Undefined, null and booleans are equal only to themselves.
  sub x21,x17,JS_TAG
  cmp x21,3
  b.LS 9b
  b Lquick_slow
5:
  // An integer. The key of -0 is 0.
  fmov d30,x17
  fcvtzs w23,d30
  scvtf d31,w23
  fcmp d30,d31
  b.NE Lquick_slow
  fmov x17,d31
  eor w23,w23,w23,lsr 13
  ldr x21,[x16,COLLECTION_MASK]
  cbz x21,8b
  and x23,x23,x21
  ldr x21,[x16,COLLECTION_TABLE]
  ldr x21,[x21,x23,lsl 3]
51:
  cbz x21,52f
  ldr x23,[x21,COLLECTION_KEY]
  cmp x23,x17
  b.EQ 53f
  ldr x21,[x21,COLLECTION_CHAIN]
  b 51b
52:
  ldr x23,[x16,COLLECTION_SEEDED]
  cbz x23,8b
  b Lquick_slow
53:
  quick_found \get
.endm

// The value of a key that is present, or a member that is present. A new entry takes the
// general call. The result is the receiver.
.macro quick_put label,class,find,value
\label:
  quick_receiver \class
  stp x16,x30,[sp,-32]!
  str x23,[sp,16]
  bl \find+QUICK_CHECKED
  ldr x23,[sp,16]
  ldp x17,x30,[sp],32
  b.NE Lquick_slow
  cbz x16,Lquick_slow
.if \value
  str x23,[x16,COLLECTION_VALUE]
.endif
  eor x16,x17,OBJECT_TAG
  cmp x16,x16
  ret
.endm

.macro quick_delete label,class,find,value
\label:
  quick_receiver \class
  stp x16,x30,[sp,-16]!
  bl \find+QUICK_CHECKED
  ldp x17,x30,[sp],16
  b.NE Lquick_slow
  cbz x16,Lquick_false
  // The value goes first: the links need the registers.
.if \value
  add x23,JS_TAG,ArrayHole
  str x23,[x16,COLLECTION_VALUE]
.endif
  b Lquick_unlink
.endm

  quick_strong Lquick_set_has,SetCtor,QUICK_HAS
  quick_strong Lquick_set_find,SetCtor,QUICK_FIND
  quick_strong Lquick_map_has,MapCtor,QUICK_HAS
  quick_strong Lquick_map_get,MapCtor,QUICK_GET
  quick_strong Lquick_map_find,MapCtor,QUICK_FIND
  quick_weak Lquick_weak_set_has,WeakSetCtor,QUICK_HAS
  quick_weak Lquick_weak_map_has,WeakMapCtor,QUICK_HAS
  quick_weak Lquick_weak_map_get,WeakMapCtor,QUICK_GET
  quick_weak Lquick_weak_find,WeakMapCtor,QUICK_FIND
  quick_put Lquick_set_add,SetCtor,Lquick_set_find,0
  quick_put Lquick_map_set,MapCtor,Lquick_map_find,1
  quick_put Lquick_weak_set_add,WeakSetCtor,Lquick_weak_find,0
  quick_put Lquick_weak_map_set,WeakMapCtor,Lquick_weak_find,1
  quick_delete Lquick_set_delete,SetCtor,Lquick_set_find,0
  quick_delete Lquick_map_delete,MapCtor,Lquick_map_find,1
  quick_delete Lquick_weak_set_delete,WeakSetCtor,Lquick_weak_find,1
  quick_delete Lquick_weak_map_delete,WeakMapCtor,Lquick_weak_find,1

// Take the entry x16 out of the collection x17, like Lcollection_hit. Every entry is in the
// bucket of its hash.
Lquick_unlink:
  ldp x21,x23,[x17,COLLECTION_TABLE]
  fmov d30,x17
  ldr x17,[x16,COLLECTION_HASH]
  and x23,x23,x17
  add x21,x21,x23,lsl 3
1:
  ldr x23,[x21]
  cmp x23,x16
  b.EQ 2f
  add x21,x23,COLLECTION_CHAIN
  b 1b
2:
  ldr x23,[x16,COLLECTION_CHAIN]
  str x23,[x21]
  add x23,JS_TAG,ArrayHole
  str x23,[x16,COLLECTION_KEY]
  // An iterator may keep this entry. Drop its links to later entries.
  ldr x21,[x16,COLLECTION_PREV]
  ldr x23,[x16,COLLECTION_NEXT]
  stp xzr,xzr,[x16,COLLECTION_NEXT]
  fmov x17,d30
  str x23,[x21,COLLECTION_NEXT]
  add x16,x17,COLLECTION_TAIL
  cmp x23,0
  add x23,x23,COLLECTION_PREV
  csel x16,x16,x23,EQ
  str x21,[x16]
  ldr x21,[x17,COLLECTION_SIZE]
  sub x21,x21,1
  str x21,[x17,COLLECTION_SIZE]
  b Lquick_true

// WeakRef.prototype.deref. The epoch keeps the target until the end of the task.
Lquick_deref:
  quick_receiver WeakRefCtor
  ldr x21,[S,REALM_ROOT]
  ldr x21,[x21,WEAK_EPOCH]
  str x21,[x16,40]
  ldr x16,[x16,32]
  cmp x16,x16
  ret

// Array.isArray
Lquick_is_array:
  cmp x17,ARRAY_TAG
  b.LO Lquick_false
  cmp x17,OBJECT_TAG
  b.HS 1f
  mov x16,ErrorTag
  cmp x17,x16
  b.LO Lquick_true
  b Lquick_false
1:
  // A proxy, or the prototype of arrays
  and x16,x17,0xffffffffffff
  ldr x17,[x16,OBJ_KIND]
  far_addr x21,Lproxy_marker
  cmp x17,x21
  b.EQ Lquick_slow
  sub x16,x16,S
  cmp x16,ARRAY_PROTO
  b.NE Lquick_false
Lquick_true:
  add x16,JS_TAG,3
  cmp x16,x16
  ret
Lquick_false:
  add x16,JS_TAG,2
  cmp x16,x16
  ret

// Object.is. Two strings or two BigInts that are not the same cell need the general call.
Lquick_is:
  cmp x17,x23
  b.EQ Lquick_true
  eor x16,x17,x23
  lsr x16,x16,48
  cbnz x16,1f
  cmp x17,JS_TAG
  b.LO 1f
  lsr x16,x17,47
  tbnz x16,0,Lquick_slow
  sub x16,x17,JS_TAG
  lsr x16,x16,48
  cmp x16,(StrTag-Tag)>>48
  b.EQ Lquick_slow
  b Lquick_false
1:
  // Only NaN has more than one value.
  cmp x17,JS_TAG
  b.HS Lquick_false
  cmp x23,JS_TAG
  b.HS Lquick_false
  fmov d30,x17
  fmov d31,x23
  fcmp d30,d30
  b.VC Lquick_false
  fcmp d31,d31
  b.VC Lquick_false
  b Lquick_true

// Array.prototype.includes of a dense array. A hole counts as undefined.
Lquick_includes:
  eor x16,x16,x26
  eor x16,x16,x27
  sub x21,x16,S
  cmp x21,x24
  b.HS Lquick_slow
  ldr x21,[x16,8]
  tbnz x21,30,Lquick_slow
  ldr x21,[x16,24]
  ldr x23,[S,INDEXED_PROTO]
  orr x21,x21,x23
  cbnz x21,Lquick_slow
  // x16 = next element, x21 = end
  ldr x21,[x16]
  ldr x16,[x16,16]
  add x21,x16,x21,lsl 3
  cmp x17,JS_TAG
  b.LO 3f
  b.EQ 6f
  lsr x23,x17,47
  tbnz x23,0,Lquick_slow
  sub x23,x17,JS_TAG
  lsr x23,x23,48
  cmp x23,(StrTag-Tag)>>48
  b.EQ 7f
1:
  cmp x16,x21
  b.HS Lquick_false
  ldr x23,[x16],8
  cmp x23,x17
  b.NE 1b
  b Lquick_true
3:
  fmov d30,x17
  fcmp d30,d30
  b.VS 5f
4:
  cmp x16,x21
  b.HS Lquick_false
  ldr d31,[x16],8
  fcmp d30,d31
  b.NE 4b
  b Lquick_true
5:
  // A number that is not equal to itself. All other tagged values are above.
  cmp x16,x21
  b.HS Lquick_false
  ldr x23,[x16],8
  cmp x23,JS_TAG
  b.HS 5b
  fmov d31,x23
  fcmp d31,d31
  b.VC 5b
  b Lquick_true
6:
  cmp x16,x21
  b.HS Lquick_false
  ldr x23,[x16],8
  subs x23,x23,JS_TAG
  b.EQ Lquick_true
  cmp x23,ArrayHole
  b.NE 6b
  b Lquick_true
7:
  // A flat string: the same cell, or another one with the same counts and text.
  stp x0,x1,[sp,-48]!
  stp x2,x3,[sp,16]
  str x30,[sp,32]
  mov x0,StrTag
  eor x1,x17,x0
  ldur x2,[x1,STR_COUNTS]
8:
  cmp x16,x21
  b.HS 13f
  ldr x23,[x16],8
  cmp x23,x17
  b.EQ 12f
  eor x23,x23,x0
  lsr x3,x23,47
  cbz x3,9f
  // The text of a rope is not in one place.
  cmp x3,1
  b.NE 8b
  b 14f
9:
  ldur x3,[x23,STR_COUNTS]
  cmp x3,x2
  b.NE 8b
  // From the end. The last step can read a part of the counts.
  add x23,x23,w2,uxtw
  add x17,x1,w2,uxtw
  fmov d30,x21
  mov w3,w2
10:
  cmp w3,0
  b.LE 12f
  ldr d31,[x23,-8]!
  fmov x30,d31
  ldr x21,[x17,-8]!
  sub w3,w3,8
  cmp x21,x30
  b.EQ 10b
  fmov x21,d30
  eor x17,x1,x0
  b 8b
12:
  mov x16,3
  b 15f
13:
  mov x16,2
  b 15f
14:
  ldr x30,[sp,32]
  ldp x2,x3,[sp,16]
  ldp x0,x1,[sp],48
  b Lquick_slow
15:
  add x16,x16,JS_TAG
  ldr x30,[sp,32]
  ldp x2,x3,[sp,16]
  ldp x0,x1,[sp],48
  cmp x16,x16
  ret
Lquick_slow:
  cmp JS_TAG,0
  ret

// The call for all other cases. The site keeps its live registers on the stack.
// In:  A = receiver, B = first argument, C = second argument, D = id, E = count of arguments
// Out: A = result
// Clobbers: x0-x17, x23 and x30
// Preserves: x18-x22 and x24-x29
Lquick_general:
  str x30,[sp,-16]!
  // A lookup needs no frame, also for a key that has no quick way.
  sub x17,D,CollectionMethods
  cmp x17,64
  b.HS 1f
  and x9,x17,15
  cmp x9,1
  ccmp x9,8,4,NE
  b.NE 1f
  stp A,B,[sp,-32]!
  stp D,E,[sp,16]
  mov x12,A
  mov x13,B
  bl Lopt_stub_lookup
  ldp D,E,[sp,16]
  ldp A,B,[sp],32
  b.NE 1f
  mov A,x16
  b 2f
1:
  mov R,sp
  add D,D,JS_TAG
  stp D,A,[sp,-16]!
  cbz E,3f
  stp B,B,[sp,-16]!
  cmp E,1
  b.EQ 3f
  stp C,C,[sp,-16]!
3:
  mov A,E
  mov B,sp
  bl Ldispatch
  mov sp,R
2:
  ldr x30,[sp],16
  ret

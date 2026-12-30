// Quick entries: built-in functions that machine code of both tiers calls without a frame. A
// site knows the function when it is compiled, so each function has its own entry.
// In:  x16 = receiver ^ OBJECT_TAG, x17 = first argument
// Out: EQ and x16 = result, or NE if the general call has to run (see Lquick_general)
// Clobbers: x16, x17, x21, x23, x30, d30 and d31
// Preserves: all others
// A site that has checked the class of the receiver starts QUICK_CHECKED bytes behind the entry.
#define QUICK_CHECKED 20

// Id, count of arguments and entry.
.macro native_quick_list row
  \row CollectionMethods+1,1,Lquick_set_has
  \row CollectionMethods+17,1,Lquick_map_has
  \row CollectionMethods+24,1,Lquick_map_get
  \row CollectionMethods+33,1,Lquick_weak_set_has
  \row CollectionMethods+49,1,Lquick_weak_map_has
  \row CollectionMethods+56,1,Lquick_weak_map_get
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
  sub x2,x0,CollectionMethods
  cmp x2,64
  b.HS 1f
  stp x1,x30,[sp,-16]!
  mov w1,1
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
  ret

// Go to Lquick_slow if the receiver has another class. This code has QUICK_CHECKED bytes.
.macro quick_receiver class
  lsr x21,x16,48
  cbnz x21,Lquick_slow
  ldr x21,[x16,OBJ_KIND]
  cmp x21,\class
  b.NE Lquick_slow
.endm
.macro quick_found get
.if \get
  ldr x16,[x21,COLLECTION_VALUE]
.else
  add x16,JS_TAG,3
.endif
  ret
.endm
.macro quick_missed get
.if \get
  mov x16,JS_TAG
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

  quick_strong Lquick_set_has,SetCtor,0
  quick_strong Lquick_map_has,MapCtor,0
  quick_strong Lquick_map_get,MapCtor,1
  quick_weak Lquick_weak_set_has,WeakSetCtor,0
  quick_weak Lquick_weak_map_has,WeakMapCtor,0
  quick_weak Lquick_weak_map_get,WeakMapCtor,1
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

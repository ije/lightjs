// Load the slots of an ordinary or built-in object, see object_slots.inc.
// In: \object = raw cell of a value with ObjTag
// Out: \table = address of the slots. Branch to \none if there are none
// Clobbers: flags
.macro object_slots table,object,none
#ifdef __aarch64__
  ldr \table,[\object,NONEXT]
  tbz \table,SLOTS_BIT,\none
  eor \table,\table,SLOTS_TAG
  tst \table,0xffff000000000000
  b.NE \none
  and \table,\table,-8
#else
  cmp word ptr [\object+NONEXT+6],SLOTS_MARK
  jne \none
  mov \table,[\object+NONEXT]
  untag \table
  and \table,-8
#endif
.endm

// In: \object = raw ordinary object
// Out: branch to \where if it has slots
// Clobbers: x16 and flags
.macro if_slots object,where
#ifdef __aarch64__
  ldr x16,[\object,NONEXT]
  tbnz x16,SLOTS_BIT,\where
#else
  cmp word ptr [\object+NONEXT+6],SLOTS_MARK
  je \where
#endif
.endm

// Find the property index above the flag bits of NONEXT or beside the slots.
// In: \object = raw object
// Out: \index = its address. Branch to \none if there is none
// Clobbers: flags
.macro property_index index,object,none
  ld(\index,\object,NONEXT)
  cmp \index,8
  negv \none
#ifdef __aarch64__
  tbz \index,SLOTS_BIT,984f
#else
  bt \index,SLOTS_BIT
  jnc 984f
#endif
  untag \index
  mask(\index,-8)
  ld(\index,\index,SLOTS_ASIDE)
  jz(\index,\none)
984:
  mask(\index,-8)
.endm

.macro compare_shape reg
  cmp \reg,SHAPE_KIND
#ifdef __aarch64__
  eq 987f
  cmp \reg,OUTLINE_KIND
987:
#endif
.endm

// Turn the upper bits of the kind of an object with attributes into those of
// another object with a layout. Clobbers: flags
.macro fold_attributes reg
#ifdef __aarch64__
  bic \reg,\reg,ATTR_KIND-SHAPE_KIND
#else
  and \reg,-(ATTR_KIND-SHAPE_KIND)-1
#endif
.endm

// Branch if a kind word belongs to a layout with attributes. Clobbers: \tmp, flags
.macro if_attributes kind,tmp,where
  mov \tmp,\kind
  shrq(\tmp,48)
#ifdef __aarch64__
  bic \tmp,\tmp,OUTLINE_KIND-SHAPE_KIND
#endif
  cmp \tmp,ATTR_KIND
  eq \where
.endm

// Mark a new kind word of a raw object like its present one. Clobbers: \tmp, flags
.macro keep_attributes kind,object,tmp
  ld(\tmp,\object,OBJ_KIND)
#ifdef __aarch64__
  and \tmp,\tmp,1<<ATTR_KIND_BIT
#else
  shr \tmp,ATTR_KIND_BIT
  and \tmp,1
  shl \tmp,ATTR_KIND_BIT
#endif
  bits(\kind,\tmp)
.endm

// The integrity level of a raw layout, which an object with bit 0 of NONEXT has.
.macro fixed_level dst,layout
  ld(\dst,\layout,0)
#ifdef __aarch64__
  cmp \dst,MAX_SHAPE_FIELDS*8
  b.LS 984f
  // The keys are in a vector.
  mov \dst,8
984:
#endif
  plus(\dst,\layout)
  ld(\dst,\dst,8)
.endm

// Turn the kind word of raw object obj into that of a new object with the same
// fields. Clobbers: tmp and flags
.macro plain_layout kind,obj,tmp
  ld(\tmp,\obj,NONEXT)
  mask(\tmp,1)
  jz(\tmp,986f)
  mov \tmp,\kind
  untag \tmp
  xorq(\kind,\tmp)
  ld(\tmp,\tmp,FIXED_PLAIN)
  bits(\kind,\tmp)
986:
.endm

// Find the note of a property in the root realm, which all realms share.
// Out: \row = address of the epoch in which a cache last remembered it,
//      \epoch = current epoch. Branch to \none without the table of caches.
// Clobbers: \tmp and flags
.macro property_note row,epoch,tmp,none
  ld(\tmp,S,REALM_ROOT)
  ld(\row,\tmp,MEMBER_TABLE)
  ld(\epoch,\tmp,MEMBER_EPOCH)
  jz(\row,\none)
  mov \tmp,D
  shrq(\tmp,11)
  xorq(\tmp,D)
  shrq(\tmp,3)
  mask(\tmp,(1<<NOTE_BITS)-1)
  shlq(\tmp,3)
  plus(\row,\tmp)
  minus(\row,NOTE_OFFSET)
.endm

// Go on if a tagged object has no properties. It can still have indexes.
// Clobbers: \tmp and flags
.macro bare_object object,tmp,miss
  mov \tmp,\object
  untag \tmp
  ld(\tmp,\tmp,OBJ_HEAD)
  jnz(\tmp,\miss)
  mov \tmp,\object
  untag \tmp
  ld(\tmp,\tmp,OBJ_KIND)
  // The kind of an empty layout has no address.
  shlq(\tmp,16)
  jnz(\tmp,\miss)
.endm

#ifdef __aarch64__
// Go on if no prototype of a raw object has an index. The first one can be
// null, Object.prototype or one like it that Lslots_bare has searched last.
// Clobbers: \object, \t1, \t2 and flags
.macro bare_proto object,t1,t2,miss
  ldr \t1,[S,INDEXED_PROTO]
  cbnz \t1,\miss
  ldr \object,[\object,PROTO]
  sub \t2,\object,JS_TAG
  cmp \t2,1
  b.EQ 988f
  mov \t2,ObjTag
  eor \object,\object,\t2
  add \t1,S,OBJECT_PROTO
  cmp \object,\t1
  b.EQ 988f
  sub \t2,\object,S
  lsr \t2,\t2,24
  cmp \t2,SCRIPT_BYTES>>24
  b.HS \miss
  ldp \t1,\t2,[\object,PROTO]
  tbnz \t2,SLOTS_BIT,\miss
  mov \t2,ObjTag
  eor \t1,\t1,\t2
  add \t2,S,OBJECT_PROTO
  cmp \t1,\t2
  b.NE \miss
  ldp \t1,\t2,[\object]
  cmp \t2,0
  csel \t1,\t1,\t2,EQ
  ldr \t2,[S,SLOTS_BARE]
  cmp \t1,\t2
  b.NE \miss
988:
.endm

// NE if private name \name has no key. Out: \key = its key. Clobbers: \tmp
.macro private_text key,name,tmp
  and \key,\name,0x7ffffffffff8
  ldr \tmp,[S,SHAPE_BASE]
  sub \tmp,\key,\tmp
  add \key,\key,PRIVATE_TEXT
  tst \tmp,0xffffffffff000000
.endm

// Turn a hidden key into its private name.
.macro private_name key,tmp
  movz \tmp,Tag>>48&65535,lsl 48
  movk \tmp,CellBase>>32,lsl 32
  sub \key,\key,PRIVATE_TEXT-(SymbolCell+PrivateBase)
  orr \key,\key,\tmp
.endm

.macro shape_keys base,size
  cmp \size,MAX_SHAPE_FIELDS*8
  ls 985f
  ldr \base,[\base,8]
985:
.endm

// Large layouts share an append-only key vector. A shape sees its
// prefix only. The preceding hash table holds one-based byte offsets.
.macro shape_hash key
  eor x14,\key,\key,lsr 9
  eor x14,x14,x14,lsr 17
.endm
.macro shape_probe base,size,key,miss
  ldr x12,[\base,8]
  sub x13,x12,VECTOR_FIELDS*4
  shape_hash \key
975:
  and x14,x14,VECTOR_FIELDS*2-1
  ldrh w16,[x13,x14,lsl 1]
  cbz x16,\miss
  cmp x16,\size
  hi \miss
  ldr x15,[x12,x16]
  add x14,x14,1
  cmp x15,\key
  ne 975b
.endm

// Failed evals can rewind the heap. Share names only within a compilation.
.macro begin_dynamic_keys
  ldr x9,[S,MEMBER_TABLE]
  sub x9,x9,0x630000
  ldr x10,[x9,-8]
  add x10,x10,1
  str x10,[x9,-8]
.endm

// Allocation feedback is only a size hint. A new layout has its own
// transition tree, so a cached addition always fits its receiver.
.macro shape_hint dst,proto,tmp
  ldr \dst,[S,MEMBER_TABLE]
  ubfx \tmp,\proto,3,12
  sub \dst,\dst,0x210000
  add \dst,\dst,\tmp,lsl 4
.endm

// LO if raw key is a compiled name, whose address never changes.
.macro permanent_name key,tmp
  sub \tmp,\key,S
  cmp \tmp,COMPACT_SIZE
  ldr \tmp,[S,HEAP_START]
  ccmp \key,S,0,HS
  ccmp \key,\tmp,2,HS
.endm

// A primitive cell as a key, like a symbol: the sign bits of Tag+CellBase,
// negated. The cache keeps a symbol with the bits of StrTag too, as this is
// how it makes its keys from raw names.
#define CELL_SIGN 13

.macro member_bucket dst,tmp,key,owner,proto
  eor \dst,\key,\owner,lsr 3
  eor \dst,\dst,\proto,lsr 1
  eor \dst,\dst,\dst,lsr 12
  and \dst,\dst,4095
  ldr \tmp,[S,MEMBER_TABLE]
  add \dst,\tmp,\dst,lsl 6
.endm

// For shared shapes the prototype supplies the descriptor. Other
// receivers must match the exact object that owns the descriptor.
// In: A = tagged key, B = receiver
// Out: D = cached descriptor, data or accessor
// Clobbers: C, E, F, G, H, x12-x17
.macro member_slot miss
  cmp B,OBJECT_TAG
  lo \miss
  and C,B,0xffffffffffff
  sub D,C,S
  cmp D,SCRIPT_SIZE
  hs \miss
  ldp D,E,[C,8]
  lsr F,D,48
  fold_attributes F
  compare_shape F
  eq 981f
  cmp F,SHAPE_KIND+1
  ne 982f
  ldr F,[C]
  cbz F,981f
982:
  mov D,B
  mov E,0
981:
  member_bucket F,G,A,D,E
  ldp G,H,[F]
  cmp G,A
  ccmp H,D,0,EQ
  ne \miss
  ldp G,H,[F,16]
  ldr C,[S,MEMBER_EPOCH]
  cmp G,E
  ccmp H,C,0,EQ
  ne \miss
  ldp D,H,[F,32]
  cbz H,983f
  // An intermediate prototype may shadow the cached property.
  cbnz E,984f
  and E,B,0xffffffffffff
  ldr G,[E]
  b 985f
984:
  and E,E,0xffffffffffff
  ldp G,x12,[E]
  prototype_state G,x12,\miss
  and G,G,0xffffffffffff
985:
  ldr C,[F,48]
  ldr E,[E,PROTO]
  cmp G,C
  ccmp E,H,0,EQ
  eq 983f
  // A deeper chain records the number of bytes of parent guards in C.
  lsr x17,C,48
  cbz x17,\miss
  and C,C,0xffffffffffff
  cmp G,C
  ne \miss
  check_parents E,H,F,x12,\miss
983:
.endm

// Look for the same key in the first properties of a list.
// In: \key = symbol or address of a name, D = first property
// Out: D = property and EQ, or NE
// Clobbers: E, F
.macro first_property key
  mov F,4
974:
  cbz D,975f
  ldr E,[D,PROP_KEY]
  cmp E,\key
  eq 976f
  ldr D,[D,PROP_NEXT]
  subs F,F,1
  ne 974b
975:
  cmp S,0
976:
.endm

// Look for a symbol in the first properties of a local plain object.
// In: \key = symbol, \object = tagged object
// Out: D = property and EQ, or NE
// Clobbers: C, E, F
.macro first_symbol key,object
  eor C,\object,OBJECT_TAG
  sub D,C,S
  cmp D,SCRIPT_SIZE
  hs 977f
  ldp D,E,[C]
  cbnz E,977f
  first_property \key
  b 978f
977:
  cmp S,0
978:
.endm

// Look for a key in a local object with a layout, or for a symbol in the
// first properties of a plain one. Can branch to \miss after changing D.
// In: \object = value, \key = value, not in B, C, D, E, F or G except \key in B
// Out: D = nonzero if present, 0 if absent
// Clobbers: C, E, F, G, H, T
.macro own_key object,key,miss
  asr E,\key,47
  cmn E,CELL_SIGN
  ne 971f
  eor C,\object,OBJECT_TAG
  sub D,C,S
  cmp D,SCRIPT_SIZE
  hs \miss
  ldr D,[C,OBJ_KIND]
  lsr E,D,48
  compare_shape E
  eq 970f
  first_symbol \key,\object
  ne \miss
  b 972f
970:
  and E,\key,7
  cmp E,SymbolCell
  ne \miss
  stp \object,\key,[sp,-16]!
  mov B,\key
  bl Lsymbol_slot
  ldp \object,\key,[sp],16
  b 972f
971:
  mov F,StrTag
  eor F,F,\key
  lsr E,F,47
  cbnz E,\miss
  eor C,\object,OBJECT_TAG
  sub D,C,S
  cmp D,SCRIPT_SIZE
  hs \miss
  ldr D,[C,NONEXT]
  tbnz D,SLOTS_BIT,\miss
  ldr D,[C,OBJ_KIND]
  lsr E,D,48
  fold_attributes E
  compare_shape E
  ne \miss
  stp \object,\key,[sp,-16]!
  mov B,F
  bl Llayout_find
  ldp \object,\key,[sp],16
972:
.endm

// Load the data property of B with key A into A.
.macro member_load miss
  member_slot \miss
  ldp E,H,[D,16]
  orr H,H,ENUMERABLE+CONFIG
  cmp H,WRITABLE+ENUMERABLE+CONFIG
  ne \miss
  mov A,E
.endm

// A dictionary changes its head on insertion. A prototype with a layout,
// also an empty one, changes its kind and has no separate descriptors.
.macro prototype_state head,kind,miss
  cbz \kind,976f
  cbnz \head,\miss
  lsr \head,\kind,48
  sub \head,\head,SHAPE_KIND
  cmp \head,OUTLINE_KIND-SHAPE_KIND
  hi \miss
  mov \head,\kind
976:
.endm

// Store up to four extra guards. Stores reserve bits 48..59 for
// the first shape kind and put the count in bits 60..62.
.macro cache_parents stop,head,miss,shift=48
  str xzr,[T]
  sub x13,T,PARENT_TABLE_OFFSET
  add x14,x13,64
975:
  cmp x13,x14
  hs \miss
  eor x15,x12,OBJECT_TAG
  sub x16,x15,S
  cmp x16,SCRIPT_SIZE
  hs \miss
  ldp x16,x17,[x15]
  prototype_state x16,x17,\miss
  stp x12,x16,[x13],16
  ldr x12,[x15,PROTO]
  cmp x12,\stop
  ne 975b
  sub x13,x13,x14
  add x13,x13,64
  orr \head,\head,x13,lsl \shift
.endm

.macro check_parents link,stop,slot,ptr,miss
  sub \ptr,\slot,PARENT_TABLE_OFFSET
975:
  ldp x13,x14,[\ptr],16
  cmp \link,x13
  ne \miss
  and x13,x13,0xffffffffffff
  ldp x15,x16,[x13]
  prototype_state x15,x16,\miss
  cmp x14,x15
  ne \miss
  ldr \link,[x13,PROTO]
  subs x17,x17,16
  ne 975b
  cmp \link,\stop
  ne \miss
.endm

// D is the array or string prototype. Reload writable method values.
.macro builtin_slot key,miss
  member_bucket F,G,\key,D,xzr
  ldp G,H,[F]
  cmp G,\key
  ccmp H,D,0,EQ
  ne \miss
  ldr E,[S,MEMBER_EPOCH]
  ldp G,H,[F,24]
  cmp G,E
  ne \miss
  ldp D,E,[H,16]
  cmp E,WRITABLE+CONFIG
  ne \miss
.endm

// Return a cached own descriptor for key B and receiver C in E.
.macro own_member miss
  member_bucket T,F,B,C,xzr
  ldp E,F,[T]
  cmp E,B
  ccmp F,C,0,EQ
  ne \miss
  ldp E,F,[T,16]
  ldr G,[S,MEMBER_EPOCH]
  cmp E,0
  ccmp F,G,0,EQ
  ne \miss
  ldp E,G,[T,32]
  cbnz G,\miss
.endm
#endif

#ifndef __aarch64__
// Constructor layouts start with room for SHAPE_FIELDS. When an object
// outgrows it, new objects of the same prototype get a wider root.
#define LAYOUT_ROOT    48
Llayout_none: .asciz "\377"  // no key has this text
.p2align 2
#define LAYOUT_HINTS   (3*LAYOUT_ROOT)  // prototype plus 1 or 2 for the root
#define LAYOUT_SYMBOLS (LAYOUT_HINTS+256*8)
#define LAYOUT_WIDE    (24*8)
#define LAYOUT_WIDEST  (MAX_SHAPE_FIELDS*8)
.macro layout_hint dst,proto
  mov \dst,\proto
  shr \dst,4
  and \dst,255
  shl \dst,3
  add \dst,[S+SHAPE_BASE]
.endm
// Out: B = cell size and D = first kind for an object of a tagged
// prototype. Clobbers: T, flags
.macro fresh_layout proto
  layout_hint T,\proto
  mov D,[T+LAYOUT_HINTS]
  xor D,\proto
  dec D
  cmp D,1
  ja 981f
  imul B,D,LAYOUT_WIDEST-LAYOUT_WIDE
  add B,OBJ_HEADER+LAYOUT_WIDE
  lea D,[D+D*2]
  shl D,4  // LAYOUT_ROOT
  add D,[S+SHAPE_BASE]
  add D,LAYOUT_ROOT
  movabs T,SHAPE_TAG
  or D,T
  jmp 982f
981:
  mov B,OBJ_HEADER+SHAPE_FIELDS*8
  movabs D,EMPTY_KIND
982:
.endm
#endif

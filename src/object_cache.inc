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

// LO if raw KEY is a name in the engine itself, which never changes.
.macro engine_name key,tmp,tmp2
  native_address \tmp,Lengine_start
  mov \tmp2,\key
  minus(\tmp2,\tmp)
  native_address \tmp,Lengine_end
  minus(\tmp,\key)
  plus(\tmp,\tmp2)
  cmp \tmp2,\tmp
.endm

// Set ROW to the row of raw KEY and LAYOUT. The table exists.
.macro field_row row,key,layout,tmp
#ifdef __aarch64__
  eor \row,\key,\layout,lsr 3
  eor \row,\row,\row,lsr 12
  ldr \tmp,[S,CACHE_MASK]
  and \row,\row,\tmp
  ldr \tmp,[S,MEMBER_TABLE]
  add \row,\tmp,\row,lsl 5
#else
  mov \row,\layout
  shrq(\row,3)
  xorq(\row,\key)
  mov \tmp,\row
  shrq(\tmp,12)
  xorq(\row,\tmp)
  ld(\tmp,S,CACHE_MASK)
  mask(\row,\tmp)
  shlq(\row,5)
  ld(\tmp,S,MEMBER_TABLE)
  plus(\row,\tmp)
#endif
  minus(\row,SHAPE_CACHE_OFFSET)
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
  sub x9,x9,EVAL_KEYS_OFFSET
  ldr x10,[x9,-8]
  add x10,x10,1
  str x10,[x9,-8]
.endm

// Allocation feedback is only a size hint. A new layout has its own
// transition tree, so a cached addition always fits its receiver.
.macro shape_hint dst,proto,tmp
  ldr \dst,[S,MEMBER_TABLE]
  ubfx \tmp,\proto,3,10
  sub \dst,\dst,SHAPE_HINT_OFFSET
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
// negated.
#define CELL_SIGN 13

.macro member_bucket dst,tmp,key,owner,proto
  eor \dst,\key,\owner,lsr 3
  eor \dst,\dst,\proto,lsr 1
  eor \dst,\dst,\dst,lsr 12
  ldr \tmp,[S,CACHE_MASK]
  and \dst,\dst,\tmp
  ldr \tmp,[S,MEMBER_TABLE]
  add \dst,\tmp,\dst,lsl 6
.endm

// Set ROW to the row of Lscan_prototype for raw KEY in raw OBJECT.
.macro own_row row,key,object,tmp
  member_bucket \row,\tmp,\key,\object,xzr
  sub \row,\row,OWN_CACHE_OFFSET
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

// Let a site that shares lookups learn again from time to time.
#define SHARE_COUNT 17  // a prime, so that no loop always picks the same site
.macro share_step miss
  dec dword ptr [S+SHARED_READS]
  jns 989f
  mov dword ptr [S+SHARED_READS],SHARE_COUNT-1
  jmp \miss
989:
.endm

// Set DST to the row of an added property. Rows hold the raw key, the layout,
// the prototype and the next layout, which never changes.
// In: F = raw key. Clobbers: T
#define ADD_KEY   0
#define ADD_FROM  8
#define ADD_PROTO 16
#define ADD_TO    24
.macro add_row dst,kind,proto
  mov \dst,\kind
  shr \dst,3
  xor \dst,F
  mov T,\proto
  shr T,1
  xor \dst,T
  mov T,\dst
  shr T,12
  xor \dst,T
  and \dst,[S+CACHE_MASK]
  shl \dst,6
  add \dst,[S+MEMBER_TABLE]
  sub \dst,ADD_CACHE_OFFSET
.endm
#endif

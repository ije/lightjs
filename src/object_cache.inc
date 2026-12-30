.macro compare_shape reg
  cmp \reg,SHAPE_KIND
#ifdef __aarch64__
  eq 987f
  cmp \reg,OUTLINE_KIND
987:
#endif
.endm

// Branch to YES if the raw name KEY is hasOwnProperty.
// Clobbers: KEY, tmp, c1, c2, flags
.macro if_own_key key,tmp,c1,c2,yes
  adr \tmp,Lown_key
986:
  ldrb \c1,[\key],1
  ldrb \c2,[\tmp],1
  cmp \c1,\c2
  b.NE 985f
  cbnz \c1,986b
  b \yes
985:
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

#ifdef __aarch64__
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

// Set ROW to the row of the run-time KEY, see NAME_ROW_BITS. The table exists.
.macro name_row row,key,tmp
  eor \row,\key,\key,lsr NAME_ROW_BITS
  ubfx \row,\row,4,NAME_ROW_BITS
  ldr \tmp,[S,MEMBER_TABLE]
  add \row,\tmp,\row,lsl 4
  mov \tmp,NAME_ROW_OFFSET&0xffff
  movk \tmp,NAME_ROW_OFFSET>>16,lsl 16
  sub \row,\row,\tmp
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
  first_symbol \key,\object
  ne \miss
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
  ldr D,[C,OBJ_KIND]
  lsr E,D,48
  compare_shape E
  ne \miss
  stp \object,\key,[sp,-16]!
  mov B,F
  bl Lshape_find
  ldp \object,\key,[sp],16
972:
.endm

#endif

#ifndef __aarch64__
// Constructor layouts start with room for SHAPE_FIELDS. When an object
// outgrows it, new objects of the same prototype get a wider root.
#define LAYOUT_ROOT    40
Llayout_none: .asciz "\377"  // no key has this text
.p2align 2
#define LAYOUT_HINTS   (3*LAYOUT_ROOT)  // prototype plus 1 or 2 for the root
#define LAYOUT_WIDE    (24*8)
#define LAYOUT_WIDEST  (MAX_SHAPE_FIELDS*8)
.macro layout_hint dst,proto
  // Prototypes often have the same place in different pages, so use all bits.
  imul \dst,\proto,0x61c88647
  shr \dst,24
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
  lea D,[D+D*4]
  shl D,3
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

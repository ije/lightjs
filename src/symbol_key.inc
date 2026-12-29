// Symbols as keys of layouts. The area of the layouts starts with a table of
// symbols. A layout refers to one by a text in the table that no string can have,
// so that it can be compared and hashed like a name. The table keeps its symbols
// alive. Only @@iterator and symbols of scripts get a key: the engine asks for the
// others without looking at layouts.

// The first word of the table counts its entries.
.macro symbol_table dst
  ld(\dst,S,SHAPE_BASE)
#ifndef __aarch64__
  plus(\dst,LAYOUT_SYMBOLS)
#endif
.endm

// Out: \cell = address of a symbol that a script has made. Branch to \miss for
// any other value. Clobbers: \tmp and flags
.macro symbol_cell cell,value,tmp,miss
  mov \cell,\value
  imm(\tmp,Tag)
  xorq(\cell,\tmp)
  imm(\tmp,CellBase)
  xorq(\cell,\tmp)
  xorq(\cell,SymbolCell)
  mov \tmp,\cell
  shrq(\tmp,47)
  jnz(\tmp,\miss)
  mov \tmp,\cell
  mask(\tmp,7)
  jnz(\tmp,\miss)
.endm

// Find the key of a symbol.
// In: B = symbol
// Out: D = its key in the layouts of this realm, or 0
// Clobbers: E, F and flags
// Preserves: all others
Lsymbol_key:
  tagged D,IteratorSymbol
  cmp B,D
  ne 1f
  symbol_table D
  plus(D,SYMBOL_ENTRY+SYMBOL_TEXT)
  ret
1:
  symbol_cell E,B,D,9f
  ld(D,E,SYMBOL_KEY)
  jz(D,2f)
  // The key can belong to another realm, even to one that is gone.
  symbol_table F
  mov E,D
  minus(E,F)
  cmp E,SYMBOL_TABLE_BYTES
  hs 9f
  ld(E,D,-SYMBOL_TEXT)
  cmp E,B
  ne 9f
2:
  ret
9:
  imm(D,0)
  ret

// The same, but give a symbol without a key one while there is room.
// In: B = symbol
// Out: D = key, or 0
// Clobbers: E, F and flags
// Preserves: all others
Lsymbol_name:
  entry
  invoke(Lsymbol_key)
  jnz(D,Lreturn_value)
  symbol_cell E,B,D,9f
  ld(D,E,SYMBOL_KEY)
  jnz(D,9f)
  symbol_table R
  ld(D,R,0)
  cmp D,MAX_SYMBOL_KEYS
  hs 9f
  plus(D,1)
  st(D,R,0)
  symbol_text F,D
  shlq(D,SYMBOL_ENTRY_SHIFT)
  plus(D,R)
  st(B,D,0)
  st(F,D,SYMBOL_TEXT)
  plus(D,SYMBOL_TEXT)
  st(D,E,SYMBOL_KEY)
#ifdef YOUNG_BYTES
  str xzr,[S,YOUNG_CLEAN]
#endif
  leave
9:
  imm(D,0)
  leave

// Find a symbol among the keys of a layout. A layout of this realm has the key
// that Lsymbol_key finds.
// In: B = symbol, D = kind of an object with a layout
// Out: D = address of the key, or 0
// Clobbers: E, F, G, H and flags
// Preserves: all others
Lshape_symbol:
  entry
  mov R,D
  untag R
  keep(B,D)
  mov E,R
  minus(E,S)
  cmp E,SCRIPT_SIZE
  hs 2f
  invoke(Lsymbol_key)
  jz(D,1f)
  mov B,D
  ld(D,SP,8)
  ld(E,S,MEMBER_TABLE)
  jz(E,3f)
  invoke(Lshape_find_cached)
1:
  take(B,E)
  leave
3:
  invoke(Lshape_find_keys)
  jump 1b
2:
  ld(E,R,0)
#ifdef __aarch64__
  shape_keys R,E
#endif
  plus(E,R)
3:
  imm(D,0)
  cmp R,E
  eq 1b
  plus(R,8)
  mov D,R
  ld(F,R,0)
  byte(g,F,0)
  cmp G,SYMBOL_NAME
  ne 3b
  ld(F,F,-SYMBOL_TEXT)
  cmp F,B
  ne 3b
  jump 1b

#ifdef __aarch64__
// Look for a symbol in the cache of Lshape_find. Branch to \none if the layout
// does not have it and to \miss if the cache does not know.
// In: B = symbol, D = raw layout with the keys of an object
// Out: G = place of the value, counted in bytes from 8
// Clobbers: E, F, H and flags
.macro symbol_cached none,miss
  eor F,B,JS_TAG
  eor F,F,CellBase
  lsr E,F,47
  cbnz E,\miss
  ldr F,[F,SYMBOL_KEY-SymbolCell]
  cbz F,\none
  ldr E,[S,MEMBER_TABLE]
  cbz E,\miss
  eor G,F,D,lsr 3
  eor G,G,G,lsr 12
  and G,G,4095
  add E,E,G,lsl 5
  sub E,E,SHAPE_CACHE_OFFSET
  ldp G,H,[E]
  cmp G,F
  ccmp H,D,0,EQ
  ne \miss
  // Only a key of this realm is in the cache. Its table can have taken the
  // place of the one that the symbol has its key from.
  ldr F,[F,-SYMBOL_TEXT]
  ldp G,E,[E,16]
  ldr H,[S,MEMBER_EPOCH]
  cmp F,B
  ccmp E,H,0,EQ
  ne \miss
  cbz G,\none
  sub G,G,D
  // The keys of large layouts are elsewhere.
  cmp G,MAX_SHAPE_FIELDS*8
  hi \miss
.endm

// The same as Lshape_slot for a symbol, usually with only a look at the cache.
// In: B = symbol, C = raw object, D = its kind with a layout
// Out: D = address of the value, or zero
// Clobbers: E, F, G, H
// Preserves: all others
Lsymbol_slot:
  and D,D,0xffffffffffff
  symbol_cached 9f,Lshape_slot
  add E,C,OBJ_HEADER
  ldr F,[C,OBJ_KIND]
  tbz F,OUTLINE_KIND_BIT,1f
  ldr E,[E]
1:
  add D,E,G
  sub D,D,8
  ret
9:
  mov D,0
  ret

// Update the field of a symbol. The registers are those of Lset_index_value.
Lset_own_symbol:
  and D,B,7
  cmp D,SymbolCell
  ne 9f
  eor T,C,OBJECT_TAG
  sub D,T,S
  cmp D,SCRIPT_SIZE
  hs 9f
  ldr x9,[T,OBJ_KIND]
  lsr D,x9,48
  and D,D,~(OUTLINE_KIND-SHAPE_KIND)
  cmp D,SHAPE_KIND
  ne 9f
  // A frozen object needs a look at its level.
  ldr D,[T,NONEXT]
  tbnz D,0,9f
  and D,x9,0xffffffffffff
  symbol_cached 9f,9f
  add T,T,OBJ_HEADER
  tbz x9,OUTLINE_KIND_BIT,1f
  ldr T,[T]
1:
  sub x10,G,8
  str A,[T,x10]
  mov x9,D
  mov D,0
  b Lfact_store
9:
  b Lset_value
#endif

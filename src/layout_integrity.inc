// A sealed or frozen object keeps its layout form. Its layout is a child of the
// former one with the same keys, then its level and the former layout. Like
// the layouts with another key, it is found again by all objects that take the
// same step. The object also has bit 0 of NONEXT. No object leaves such a layout
// but to a descriptor list, so nothing depends on it but the kind word.

// Answer or apply an integrity operation without leaving the layout.
// In: C = raw object with a layout, R = IsExtensible to IsFrozen
// Out: EQ if it is done, with A = result, or NE without an effect
// Clobbers: B, D, E, F, G, H, T, x9-x17
// Preserves: C, P, K, J, S, R. A on a miss.
Llayout_integrity:
  entry
  ld(D,C,NONEXT)
  mov E,D
  mask(E,1)
  imm(F,LEVEL_PREVENT)
  cmp R,IsExtensible
  eq 8f
  cmp R,Prevent
  eq 1f
  imm(F,LEVEL_SEAL)
  cmp R,Seal
  eq 1f
  cmp R,IsSealed
  eq 1f
  imm(F,LEVEL_FREEZE)
1:
  jz(E,2f)
  ld(G,C,OBJ_KIND)
  untag G
  layout_level B,G,H
  jz(B,9f)
  cmp R,IsSealed
  hs 4f
  // A higher level needs the list.
  cmp B,F
  lo 9f
  jump 7f
4:
  // A lower level needs the list: an object without public names is frozen.
  cmp B,F
  lo 9f
  tagged A,3
  jump 7f
2:
  cmp R,IsSealed
  lo 3f
  tagged A,2
  jump 7f
3:
  mov G,C
  minus(G,S)
  cmp G,SCRIPT_SIZE
  hs 9f
  // Code can depend on a prototype.
  mask(D,WATCHED_PROTO+PROTO_CELL)
  jnz(D,9f)
  ld(D,C,OBJ_KIND)
  invoke(Llayout_fix)
  jz(G,9f)
  st(G,C,OBJ_KIND)
  seal_object C,D
7:
  cmp S,S
  leave
8:
  tagged A,3
  minus(A,E)
  cmp S,S
  leave
9:
  cmp S,0
  leave

// Find or create the layout for objects of a layout that get an integrity level.
// In: D = kind word, F = level
// Out: G = new kind word, or zero if there is none
// Clobbers: B, D, E, F, H, T, x9-x17
// Preserves: A, C, P, K, J, S, R
Llayout_fix:
  entry
  keep(A,C)
  mov R,F
  mov E,D
  untag E
  xorq(D,E)
  keep(D,D)
  ld(F,E,0)
  imm(G,0)
  jz(F,9f)
  // The children of a layout with all its fields have another form.
  imm(H,MAX_SHAPE_FIELDS*8)
  cmp F,H
  hs 9f
  ld(H,S,SHAPE_BASE)
  mov D,E
  minus(D,H)
  imm(H,0x1000000-4096)
  cmp D,H
  lo 2f
  // A literal has its layout in the code. Take the same one from the trees.
  mov D,E
  minus(D,S)
  cmp D,COMPACT_SIZE
  lo 9f
  ld(D,S,HEAP_START)
  cmp E,D
  hs 9f
  mov D,E
#ifdef __aarch64__
  add x9,S,SHAPE_ROOTS
  add x9,x9,24
1:
  ldr x10,[x9,-16]
  cmp x10,F
  hs 11f
  add x9,x9,32
  b 1b
11:
  bl Lshape_rebase
#else
  mov G,[S+SHAPE_BASE]
  cmp F,[G-24]
  jbe 1f
  add G,LAYOUT_ROOT
  cmp F,[G-24]
  jbe 1f
  add G,LAYOUT_ROOT
1:
  mov C,D
  xor F,F
11:
  cmp F,[C]
  jae 12f
  mov E,G
  mov B,[C+F+8]
  call Lshape_child
  add F,8
  test G,G
  jnz 11b
12:
#endif
  jz(G,9f)
  mov E,G
  ld(F,E,0)
2:
  // E = layout in a tree, F = its bytes, R = level
  ld(G,E,-8)
3:
  jz(G,5f)
  mov H,G
  plus(H,F)
  ld(H,H,8)
  cmp H,R
  eq 8f
  ld(G,G,-16)
  jump 3b
5:
  ld(G,S,SHAPE_NEXT)
  ld(H,S,SHAPE_BASE)
  mov D,G
  minus(D,H)
  imm(G,0)
  imm(H,0x1000000-8192)
  cmp D,H
  hs 9f
#ifdef __aarch64__
  mov x9,E
  bl Lfact_unstable
#endif
  ld(G,S,SHAPE_NEXT)
  ld(H,E,-8)
#ifdef __aarch64__
  // Such a layout is its own root and has no facts.
  add G,G,48
  mov x10,-1
  mov x11,FACT_ANY|FACT_UNSTABLE|FACT_FIXED
  stp x10,E,[G,SHAPE_GIVEN]
  stp x11,G,[G,SHAPE_FACT]
#else
  add G,24
  mov qword ptr [G-24],0
#endif
  st(H,G,-16)
  imm(H,0)
  st(H,G,-8)
  st(G,E,-8)
  mov H,F
6:
  mov D,E
  plus(D,H)
  ld(B,D,0)
  mov D,G
  plus(D,H)
  st(B,D,0)
  minus(H,8)
  cmp H,0
  gev 6b
  mov D,G
  plus(D,F)
  st(R,D,8)
  st(E,D,16)
  plus(D,24)
  st(D,S,SHAPE_NEXT)
8:
  ld(D,SP,0)
  bits(G,D)
9:
  plus(SP,16)
  take(A,C)
  leave

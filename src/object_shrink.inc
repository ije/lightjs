// Layouts of objects that lose a field. The object goes to the layout that it
// would have if it had never got the field, in a tree with the same capacity.
// Objects with a limited number of such layouts benefit. Maps do not.

// In: B = key, C = tagged object with a layout
// Out: D = 1 if the field is gone, or 0 if the general way has to find out
// Clobbers: A, E, F, G, H, T, x9-x15
// Preserves: all others
Ldelete_field:
  entry
  keep(B,C)
  mov R,C
  untag R
  mov D,R
  minus(D,S)
  cmp D,SCRIPT_SIZE
  hs 9f
  // Integrity levels stay, and caches can depend on a prototype.
  ld(D,R,NONEXT)
  mask(D,7)
  jnz(D,9f)
  imm(E,StrTag)
  mov D,B
  xorq(D,E)
  mov E,D
  shrq(E,47)
  jnz(E,1f)
  mov B,D
  jump 2f
1:
  imm(E,Tag)
  cmp B,E
  lo 9f
2:
  ld(D,R,OBJ_KIND)
  invoke(Lshape_find)
  jz(D,9f)
  // An object with a runtime name is more likely a map.
  ld(A,D,0)
  ld(E,S,HEAP_START)
  cmp A,E
  lo 1f
  ld(E,S,SHAPE_BASE)
  minus(A,E)
  cmp A,0x1000000-4096
  hs 9f
1:
  ld(A,R,OBJ_KIND)
  untag A
  ld(C,A,0)
  cmp C,8
  eq 9f
  cmp C,MAX_SHAPE_FIELDS*8
  hi 9f
  plus(C,A)
  invoke(Lshrink_root)
  jz(E,9f)
  invoke(Lshrink_layout)
  jz(E,9f)
#ifdef __aarch64__
  bl Lshrink_vector
#endif
  // Close the gap between the values.
  ld(A,R,OBJ_KIND)
  mov B,A
  untag B
  xorq(A,B)
  bits(A,E)
  st(A,R,OBJ_KIND)
  minus(D,B)
  mov A,R
  plus(A,OBJ_HEADER)
#ifdef __aarch64__
  ldr F,[R,OBJ_KIND]
  lsr F,F,48
  cmp F,OUTLINE_KIND
  ne 1f
  ldr A,[A]
1:
#endif
  minus(C,B)
  plus(C,A)
  plus(D,A)
  minus(C,8)
  minus(D,8)
1:
  cmp D,C
  hs 2f
  ld(E,D,8)
  st(E,D,0)
  plus(D,8)
  jump 1b
2:
  imm(E,0)
  st(E,C,0)
#ifdef __aarch64__
  // C = end of the values
  mov B,A
3:
  cmp C,B
  eq 4f
  sub C,C,8
  mov D,C
  ldr A,[C]
  mov E,C
  mov C,R
  bl Lfact_slot
  mov C,E
  b 3b
4:
#endif
  mov C,R
  invoke(Lplace_changed)
  imm(D,1)
  take(B,C)
  leave
9:
  imm(D,0)
  take(B,C)
  leave

#ifdef __aarch64__
// Move the values of a literal to a vector if its new layout has more capacity.
// In: A = old layout, C = its last key, E = new layout, R = raw object
// Clobbers: B, F, G, H, T
// Preserves: all others
Lshrink_vector:
  ldr F,[S,SHAPE_BASE]
  cmp A,F
  hs 2f
  ldr B,[E,-24]
  ldr B,[B,-16]
  ldr F,[A]
  cmp B,F
  ls 2f
  entry
  keep(C,D)
  bl Lreserve
  mov G,C
  take(C,D)
  add H,R,OBJ_HEADER
1:
  sub F,F,8
  ldr T,[H,F]
  str T,[G,F]
  str xzr,[H,F]
  cbnz F,1b
  str G,[R,OBJ_HEADER]
  mov T,OUTLINE_TAG
  orr T,T,A
  str T,[R,OBJ_KIND]
  leave
2:
  ret
#endif

// Find a tree without names that has the capacity of a layout. The layout of a
// literal gets a tree of its own for later instances if it cannot lose a field.
// In: A = layout
// Out: E = root, or 0
// Clobbers: F, G, H, T, x9-x12
// Preserves: all others
Lshrink_root:
  ld(E,S,SHAPE_BASE)
  mov F,A
  minus(F,E)
#ifdef __aarch64__
  add E,S,SHAPE_ROOTS
  add E,E,24
  cmp F,0x1000000-4096
  hs 2f
  ldr F,[A,-24]
  ldr F,[F,-16]
1:
  ldr G,[E,-16]
  cmp G,F
  hs 3f
  add E,E,32
  b 1b
2:
  sub F,A,S
  cmp F,COMPACT_SIZE
  lo 4f
  ldr F,[S,HEAP_START]
  cmp A,F
  hs 4f
  ldr F,[A]
  sub F,F,8
  ldr G,[A,-8]
  cbnz G,1b
  // The object has the capacity of its fields.
  mov G,E
21:
  ldr H,[G,-16]
  add G,G,32
  cmp H,F
  lo 21b
  ldr G,[A]
  cmp H,G
  ls 1b
  mov x10,A
  mov x11,32
  keep(F,x30)
  bl Lshape_grow
  take(F,x30)
  b 1b
#else
  cmp F,0x1000000
  jae 2f
  mov F,[A-24]
  mov G,3
1:
  cmp F,[E-24]
  je 3f
  add E,LAYOUT_ROOT
  dec G
  jnz 1b
  jmp 4f
2:
  mov F,A
  sub F,S
  cmp F,COMPACT_SIZE
  jb 4f
  cmp A,[S+HEAP_START]
  jae 4f
  cmp qword ptr [A-8],0
  jne 4f
  mov T,A
  mov H,[A]
  add H,8
  call Lshape_grow
#endif
4:
  imm(E,0)
3:
  ret

// Find or create the layout without one of the keys of another layout.
// In: A = layout, C = its last key, D = the key to leave out, E = root
// Out: E = new layout, or 0 if there are too many
// Clobbers: B, F, G, H, T, x9-x15
// Preserves: all others
Lshrink_layout:
  entry
  keep(A,D)
  symbol_table R
  ld(F,R,SHAPE_DELETES)
  cmp F,MAX_SHAPE_DELETES
  hs 9f
  ld(F,S,SHAPE_NEXT)
  keep(F,H)
#ifdef __aarch64__
  mov x9,E
#endif
  imm(F,0)
1:
  cmp A,C
  eq 3f
  plus(A,8)
  cmp A,D
  eq 1b
  ld(B,A,0)
  invoke(Lshape_child)
  mov E,G
  plus(F,8)
  jnz(G,1b)
3:
  take(F,H)
  ld(G,S,SHAPE_NEXT)
  cmp F,G
  eq 4f
  ld(F,R,SHAPE_DELETES)
  plus(F,1)
  st(F,R,SHAPE_DELETES)
4:
  take(A,D)
  leave
9:
  imm(E,0)
  jump 4b

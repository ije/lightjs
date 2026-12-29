// Private names as hidden keys of layouts. Such a name lives with the layouts,
// so that they can refer to it. Its key is a text that no string can have.

// Make a private name. Once there are too many, further ones are ordinary
// symbols, which only a private record can hold.
// In: A = description as a tagged string
// Out: A = name
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lprivate_new:
  and B,A,0xffffffffffff
  permanent_name B,D
  hs 1f
  ldr D,[S,PRIVATE_NAMES]
  cmp D,MAX_PRIVATE_NAMES
  hs 1f
// The same for a description outside of the heap and without the limit.
Lprivate_permanent:
  // Permanent memory from the pool of the layouts.
  ldr C,[S,SHAPE_NEXT]
  ldr E,[S,SHAPE_BASE]
  sub E,C,E
  mov F,0x1000000-4096
  cmp E,F
  hs 1f
  add E,C,PRIVATE_TEXT+8
  str E,[S,SHAPE_NEXT]
  ldr D,[S,PRIVATE_NAMES]
  add E,D,1
  str E,[S,PRIVATE_NAMES]
  stp A,xzr,[C]
  stp xzr,xzr,[C,SYMBOL_BRAND]
  // The first byte, then the number in units of seven bits.
  mov E,HIDDEN_NAME
  movk E,0x80,lsl 16
  orr E,E,0x8000
  and F,D,127
  orr E,E,F,lsl 8
  lsr F,D,7
  orr E,E,F,lsl 16
  str E,[C,PRIVATE_TEXT]
  add A,C,PRIVATE_TEXT
  private_name A,D
  ret
1:
  entry
  mov C,SymbolFn
  bl Lunary
  orr A,A,PrivateBase
  leave

// Make the brand of a class for its method name B.
// Out: A = brand
// Clobbers and preserves the same as Lprivate_new
Lprivate_brand:
  private_text C,B,D
  adr A,Lempty
  mov C,StrTag
  orr A,A,C
  ne 1b
  entry
  bl Lprivate_permanent
  // A method name with a key must not refer to a brand in the heap.
  private_text B,A,D
  ne Lthrow_limit
  leave

// Find a private field among the fields of a layout.
// In: B = private name, C = raw object
// Out: D = address of its value, or 0
// Clobbers: E, F, x16, x17 and flags
// Preserves: all others
Lprivate_slot:
  private_text F,B,E
  ne 9f
  ldr D,[C,OBJ_KIND]
  lsr E,D,48
  compare_shape E
  ne 9f
  and D,D,0xffffffffffff
  ldr x16,[D]
  cbz x16,9f
  shape_keys D,x16
  add x16,D,x16
  mov E,D
1:
  ldr x17,[E,8]!
  cmp x17,F
  eq 2f
  cmp E,x16
  lo 1b
9:
  mov D,0
  ret
2:
  sub D,E,D
  sub D,D,8
  add E,C,OBJ_HEADER
  ldr F,[C,OBJ_KIND]
  lsr F,F,48
  cmp F,OUTLINE_KIND
  ne 3f
  ldr E,[E]
3:
  add D,E,D
  ret

// Add a private field to an object with a layout, or to its record.
// In: A = value, B = private name that it lacks, C = raw object
// Clobbers: D, E, F, G, H, T, x9-x17
// Preserves: A, P, K, J, S, R
Lprivate_add:
  sub D,C,S
  cmp D,SCRIPT_SIZE
  hs Lprivate_append
  ldp D,E,[C]
  lsr F,E,48
  sub F,F,SHAPE_KIND
  cmp F,OUTLINE_KIND-SHAPE_KIND
  ccmp D,0,0,LS
  ne Lprivate_append
  ldr D,[C,NONEXT]
  tbnz D,0,Lprivate_append
  private_text D,B,E
  ne Lprivate_append
  mov B,D
  str x30,[sp,-16]!
  str B,[S,NAMED_STORE]
  bl 1f
  str xzr,[S,NAMED_STORE]
  ldr x30,[sp],16
  ret
1:
  entry
  orr R,C,OBJECT_TAG
  mov D,-1
  ldr E,[C,OBJ_KIND]
  b Lshape_extend_permanent
// The layout cannot grow. The frame of Lshape_extend is open.
Lprivate_refused:
  private_name B,D
  bl Lprivate_append
  leave

// Move a hidden field of a former layout to the record.
// In: A = value, B = hidden key, C = raw object
// Clobbers: B, D, E, F, T
// Preserves: A, C, G, H, P, K, J, S, R
Lprivate_expand:
  entry
  keep(G,H)
  private_name B,D
  bl Lprivate_append
  take(G,H)
  leave

// In: B = raw name or symbol, D = tagged prototype
// Out: E = row of PLACE_KEY. Clobbers: F
.macro place_row
  mov E,D
  shr E,3
  xor E,B
  mov F,E
  shr F,12
  xor E,F
  and E,[S+CACHE_MASK]
  shl E,PLACE_SHIFT
  mov F,[S+MEMBER_TABLE]
  test F,F
  jz Lplace_unknown
  lea E,[F+E-PLACE_OFFSET]
.endm

// Find where a receiver gets a property from, see object_place.
// In: B = raw name or symbol, C = receiver
// Out: ZF = 1 and D = place, or ZF = 0 if only the full lookup can tell
// Clobbers: A, D-H, T
// Preserves: B, C, P, K, J, S, R
Lproperty_place:
  mov D,ObjTag
  mov E,C
  xor E,D
  mov F,E
  sub F,S
  cmp F,SCRIPT_SIZE
  jae 5f
  mov D,[E+OBJ_KIND]
  mov F,D
  shr F,48
  cmp F,SHAPE_KIND+1
  je 2f
  cmp F,SHAPE_KIND
  jne 3f
  // Lshape_find knows the keys of symbols.
  mov F,Tag
  cmp B,F
  jae 1f
  cmp qword ptr [S+MEMBER_TABLE],0
  je 1f
  field_row F,B,D,T
  cmp [F+FIELD_KEY],B
  jne 1f
  cmp [F+FIELD_LAYOUT],D
  jne 1f
  mov T,[F+FIELD_AT]
11:
  test T,T
  jz 2f
  and T,-8
  lea D,[E+T]
  cmp A,A
  ret
1:
  push E
  call Lshape_find
  mov T,E
  pop E
  jmp 11b
2:
  mov D,[E+PROTO]
  jmp Lchain_place
3:
  cmp F,ATTR_KIND
  je Lattr_place
  test D,D
  jnz 31f
  cmp qword ptr [E+OBJ_HEAD],0
  je 2b
  jmp 4f
31:
  // Not an object of pairs or a layout with attributes.
  cmp D,INLINE_BASE
  jb 4f
  mov F,Tag
  cmp D,F
  jae 4f
  lea F,[rip+Lcollection_next]
  cmp D,F
  je 4f
  lea F,[rip+Lgenerator_name]
  cmp D,F
  jne Lplace_unknown
4:
  push C
  call Lplace_own
  pop C
  test D,D
  js Lplace_unknown
  jz 41f
  cmp A,A
  ret
41:
  mov E,C
  untag E
  jmp 2b
5:
  mov E,C
  untag E
  mov F,C
  shr F,48
  cmp F,(FnTag>>48)&65535
  je 9f
  cmp F,(StrTag>>48)&65535
  je 7f
  cmp F,(ArrTag>>48)&65535
  je 8f
  mov D,Tag
  cmp C,D
  jb 6f
  // The booleans.
  mov F,C
  sub F,D
  sub F,2
  cmp F,1
  ja Lplace_unknown
  mov D,[S+BOOL_PROTO]
  jmp 61f
6:
  mov D,[S+NUMBER_PROTO]
61:
  test D,D
  jz Lplace_unknown
  jmp Lchain_place
7:
  lea E,[S+STRING_PROTO]
  mov D,ObjTag
  or D,E
  jmp Lchain_place
8:
  mov F,E
  sub F,S
  cmp F,SCRIPT_SIZE
  jae Lplace_unknown
  cmp qword ptr [E+ARR_BACKING],0
  jne Lplace_unknown
  lea E,[S+ARRAY_PROTO]
  mov D,ObjTag
  or D,E
  jmp Lchain_place
9:
  mov F,E
  sub F,S
  cmp F,SCRIPT_SIZE
  jb 4b
Lplace_unknown:
  test SP,SP
  ret

// The same for E = raw object with D = the kind of a layout with attributes.
Lattr_place:
  push E
  call Llayout_find
  mov G,D
  mov D,E
  pop E
  test G,G
  jz 3f
  and D,-8
  add D,E
  mov G,[G]
  cmp byte ptr [G],ATTR_NAME
  jne 2f
  mov G,[G+ATTR_FLAGS]
  test G,ACCESSOR
  jnz 1f
  test G,WRITABLE
  jnz 2f
  or D,PLACE_FIXED
  jmp 2f
1:
  or D,PLACE_ACCESSOR
2:
  cmp A,A
  ret
3:
  mov D,[E+PROTO]

// The same for the objects from D = tagged prototype on.
Lchain_place:
  place_row
  cmp [E+PLACE_KEY],B
  jne 3f
  cmp [E+PLACE_START],D
  jne 3f
  mov eax,[S+PROPERTY_EPOCH]
  cmp [E+PLACE_EPOCH],eax
  jne 3f
Lplace_guards:
  mov eax,[E+PLACE_COUNT]
  lea F,[E+PLACE_GUARDS]
  add A,F
1:
  cmp F,A
  jae 2f
  mov G,[F]
  mov H,[G]
  cmp H,[F+8]
  jne 3f
  mov H,[G+8]
  cmp H,[F+16]
  jne 3f
  add F,PLACE_GUARD
  jmp 1b
2:
  movsxd D,dword ptr [E+PLACE_AT]
  test D,D
  jz 5f
  js Lplace_unknown
  add D,S
  cmp A,A
5:
  ret
3:
  place_key B,A,F,Lplace_unknown
  push C
  mov T,E
  call Lplace_fill
  pop C
  test D,D
  js Lplace_unknown
  cmp A,A
  ret

// The same for a site that reads methods: ask the row of the prototype first.
Lmethod_place:
  mov D,ObjTag
  mov E,C
  xor E,D
  mov F,E
  sub F,S
  cmp F,SCRIPT_SIZE
  jae Lproperty_place
  mov H,[E+OBJ_KIND]
  mov F,H
  shr F,48
  cmp F,SHAPE_KIND
  jne Lproperty_place
  mov D,[E+PROTO]
  place_row
  cmp [E+PLACE_LAYOUT],r11d
  jne 1f
  cmp [E+PLACE_KEY],B
  jne 1f
  cmp [E+PLACE_START],D
  jne 1f
  mov eax,[S+PROPERTY_EPOCH]
  cmp [E+PLACE_EPOCH],eax
  je Lplace_guards
1:
  push E
  push H
  mov D,H
  call Lshape_find
  mov F,C
  untag F
  test E,E
  jnz 2f
  mov D,[F+PROTO]
  call Lchain_place
  pop H
  pop E
  jne 3f
  mov [E+PLACE_LAYOUT],r11d
  cmp A,A
3:
  ret
2:
  add SP,16
  and E,-8
  lea D,[F+E]
  cmp A,A
  ret

// Read plain data through the cache.
// In: A = key, B = receiver
// Out: ZF = 1 and A = value, or ZF = 0
// Clobbers: D-H, T
// Preserves: B, C, P, K, J, S, R. A on a miss.
// Lplace_read takes a raw name that never changes.
Lplace_read:
  push C
  push B
  push A
  mov C,B
  mov B,A
  jmp 2f
Lplace_load:
  push C
  push B
  push A
  mov C,B
  mov B,A
  mov D,A
  shr D,48
  cmp D,(StrTag>>48)&65535
  jne 1f
  untag B
  cmp B,[S+HEAP_START]
  jae 3f
  jmp 2f
1:
  cell_test B,D,SymbolCell
  jne 3f
2:
  call Lproperty_place
  jne 3f
  mov T,Tag
  test D,D
  jz 4f
  test cl,PLACE_ACCESSOR
  jnz 3f
  and D,-8
  mov T,[D]
4:
  add SP,8
  mov A,T
  cmp A,A
  jmp 5f
3:
  pop A
  test SP,SP
5:
  pop B
  pop C
  ret

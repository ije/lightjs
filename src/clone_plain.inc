// Clone plain data: primitives, arrays, ordinary objects, maps, sets, dates and
// regular expressions. All others give up before any user code runs, so the
// caller can start again in another way.
#define PLAIN_TABLE 0   // pairs of a source and its clone, open addressing
#define PLAIN_MASK  8
#define PLAIN_LEFT  16  // free pairs until the table grows
#define PLAIN_SP    24  // stack to give up
#define PLAIN_BYTES 32
#define PLAIN_PAIRS 16

// In: A = value
// Out: A = clone, or tagged ArrayHole if the value is not plain
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lclone_plain:
  entry
  keep(J,A)
  imm(B,PLAIN_BYTES)
  invoke(Lzero_cell)
  mov J,A
  imm(B,PLAIN_PAIRS)
  invoke(Lplain_table)
  mov A,SP
  st(A,J,PLAIN_SP)
  ld(A,SP,8)
  invoke(Lplain_value)
1:
  take(J,B)
  leave
Lplain_give_up:
  ld(A,J,PLAIN_SP)
  mov SP,A
  tagged A,ArrayHole
  jump 1b

// Make an empty table with B pairs.
// Clobbers: A, B, C, D
Lplain_table:
  entry
  mov A,B
  minus(A,1)
  st(A,J,PLAIN_MASK)
  shrq(A,1)
  st(A,J,PLAIN_LEFT)
  shlq(B,4)
  invoke(Lzero_cell)
  st(A,J,PLAIN_TABLE)
  leave

// Out: B = pair of R or a free one, A = its source or 0
// Clobbers: C, D, E
Lplain_pair:
  mov C,R
  shrq(C,4)
  mov B,C
  shrq(B,11)
  xorq(C,B)
  ld(D,J,PLAIN_MASK)
  ld(E,J,PLAIN_TABLE)
1:
  mask(C,D)
  mov B,C
  shlq(B,4)
  plus(B,E)
  ld(A,B,0)
  cmp A,0
  eq 2f
  cmp A,R
  eq 2f
  plus(C,1)
  jump 1b
2:
  ret

// Remember clone A of R.
// Clobbers: B, C, D, E, F, G
// Preserves: A, H, T, P, K, J, S, R
Lplain_record:
  entry
  keep(A,R)
  ld(B,J,PLAIN_LEFT)
  jnz(B,3f)
  ld(F,J,PLAIN_TABLE)
  ld(G,J,PLAIN_MASK)
  mov B,G
  plus(B,1)
  shlq(B,2)
  invoke(Lplain_table)
1:
  ld(R,F,0)
  jz(R,2f)
  invoke(Lplain_pair)
  st(R,B,0)
  ld(A,F,8)
  st(A,B,8)
  ld(B,J,PLAIN_LEFT)
  minus(B,1)
  st(B,J,PLAIN_LEFT)
2:
  plus(F,16)
  minus(G,1)
  cmp G,-1
  ne 1b
  ld(R,SP,8)
  ld(B,J,PLAIN_LEFT)
3:
  minus(B,1)
  st(B,J,PLAIN_LEFT)
  invoke(Lplain_pair)
  st(R,B,0)
  take(A,R)
  st(A,B,8)
  leave

// In: A = value, J = state
// Out: A = clone
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lplain_value:
  tagged B,3
  cmp A,B
  ls 1f
  imm(B,ArrTag)
  cmp A,B
  hs 2f
  imm(B,StrTag)
  cmp A,B
  hs 1f
  big_test A,B
  ne Lplain_give_up
1:
  ret
2:
  imm(B,FnTag)
  cmp A,B
  hs Lplain_give_up
  entry
  check_stack 1
  mov R,A
  invoke(Lplain_pair)
  cmp A,0
  eq 1f
  ld(A,B,8)
  leave
1:
  mov C,R
  untag C
  mov D,C
  minus(D,S)
  cmp D,SCRIPT_SIZE
  hs Lplain_give_up
  imm(D,ErrorTag)
  cmp R,D
  lo Lplain_array
  imm(D,ObjTag)
  cmp R,D
  lo Lplain_give_up
  imm(D,BoxTag)
  cmp R,D
  hs Lplain_give_up
  ld(D,C,OBJ_KIND)
  cmp D,MapCtor
  eq Lplain_collection
  cmp D,SetCtor
  eq Lplain_collection
  cmp D,DateCtor
  ne 1f
  ld(A,C,32)
  mov C,D
  invoke(Lunary)
  jump Lplain_leaf
1:
  cmp D,RegExpCtor
  ne 1f
  ld(A,C,32)
  invoke(Lregexp_new)
  jump Lplain_leaf
1:
  // An ordinary object of this realm or one without a prototype.
  root_proto A,E
  ld(E,C,PROTO)
  cmp E,A
  eq 1f
  jnz(E,Lplain_give_up)
1:
  mov E,D
  shrq(E,48)
  ld(F,C,OBJ_HEAD)
  jnz(F,Lplain_listed)
  cmp E,SHAPE_KIND
  ne Lplain_other
  // The clone has no symbols, and private fields need the general way.
  mov E,D
  untag E
  ld(F,E,0)
  plus(F,E)
4:
  cmp E,F
  eq 5f
  plus(E,8)
  ld(T,E,0)
  if_hidden T,T,wt,Lplain_hidden
  jump 4b
5:
  object_slots E,C,6f
  jump Lplain_keys
6:
  plain_layout D,C,E
#ifdef __aarch64__
  // Layouts outside the trees of this realm have no spare slots.
  mov G,D
  untag D
  ldr B,[D]
  ldr F,[S,SHAPE_BASE]
  sub F,D,F
  cmp F,0x1000000-4096
  hs 1f
  ldr F,[D,-24]
  ldr B,[F,-16]
1:
  add B,B,OBJ_HEADER
  bl Lallocate_object
  str G,[C,OBJ_KIND]
#else
  mov B,D
  invoke(Lnew_shape)
#endif
  // A collection can run before all fields have their values.
  ld(D,C,OBJ_KIND)
  untag D
  ld(D,D,0)
  imm(E,0)
  jz(D,2f)
1:
  st(E,C,OBJ_HEADER)
  plus(C,8)
  minus(D,8)
  jnz(D,1b)
2:
  invoke(Lplain_record)
  keep(A,R)
  mov C,R
  untag C
  invoke(Lfield_rows)
  // D = end and E = place of the keys, F = place of the values, G = target
  mov G,A
  untag G
  plus(G,OBJ_HEADER)
  imm(H,ArrTag)
  jz(D,3f)
1:
  cmp E,D
  hs 3f
  ld(A,F,0)
  cmp A,H
  hs 2f
  // Symbols and big integers are between the literals and the strings.
  tagged T,3
  cmp A,T
  ls 11f
  imm(T,StrTag)
  cmp A,T
  hs 11f
2:
  keep(D,E)
  keep(F,G)
  invoke(Lplain_value)
  take(F,G)
  take(D,E)
  imm(H,ArrTag)
11:
  st(A,G,0)
#ifdef __aarch64__
  ldr C,[sp]
  mov x15,D
  mov D,G
  bl Lfact_slot
  mov D,x15
#endif
  plus(E,8)
  plus(F,8)
  plus(G,8)
  jump 1b
3:
  take(A,R)
  leave

// The list holds accessors too.
Lplain_listed:
  ld(E,F,PROP_FLAGS)
  mask(E,ACCESSOR)
  jnz(E,Lplain_give_up)
  ld(F,F,PROP_NEXT)
  jnz(F,Lplain_listed)
  jump 1f
Lplain_hidden:
  ld(T,E,0)
  if_private_key T,T,wt,Lplain_give_up
  jump Lplain_keys
Lplain_other:
  jz(D,1f)
  cmp E,(EMPTY_KIND>>48)
  eq 1f
  compare_shape E
  eq 1f
  minus(D,INLINE_BASE)
  cmp D,INLINE_BYTES
  hi Lplain_give_up
1:
Lplain_keys:
  invoke(Lnew_fields)
  invoke(Lplain_record)
  keep(A,R)
  mov A,R
  imm(C,Keys)
  invoke(Lunary)
  untag A
  ld(B,A,ARR_ELEMENTS)
  ld(D,A,ARR_LENGTH)
1:
  jz(D,3f)
  ld(A,B,0)
  plus(B,8)
  minus(D,1)
  keep(B,D)
  keep(A,A)
  mov B,R
  imm(C,At)
  invoke(Lbinary)
  invoke(Lplain_value)
  take(B,C)
  ld(C,SP,16)
  invoke(Lput_data)
  take(B,D)
  jump 1b
3:
  take(A,R)
  leave

Lplain_array:
  ld(D,C,ARR_BACKING)
  jnz(D,Lplain_give_up)
  ld(A,C,ARR_LENGTH)
  invoke(Larray_new)
  mov C,A
  untag C
  ld(D,C,ARR_BACKING)
  jnz(D,Lplain_give_up)
  invoke(Lplain_record)
  keep(A,R)
  mov C,A
  untag C
  mov B,R
  untag B
  ld(D,B,ARR_LENGTH)
  ld(E,B,ARR_ELEMENTS)
  ld(F,C,ARR_ELEMENTS)
  tagged G,3
  imm(H,StrTag)
1:
  jz(D,3f)
  ld(A,E,0)
  array_value A
  cmp A,G
  ls 2f
  cmp A,H
  lo 10f
  imm(T,ArrTag)
  cmp A,T
  lo 2f
  jump 11f
10:
  tagged T,ArrayHole
  cmp A,T
  eq 2f
11:
  keep(D,E)
  keep(F,F)
  invoke(Lplain_value)
  take(F,C)
  take(D,E)
  tagged G,3
  imm(H,StrTag)
2:
  st(A,F,0)
  plus(E,8)
  plus(F,8)
  minus(D,1)
  jump 1b
3:
  take(A,R)
  leave

Lplain_collection:
  tagged A,NativeRef
  plus(A,D)
  keep(A,A)
  mov B,SP
  imm(A,0)
  invoke(Lconstruct)
  plus(SP,16)
  invoke(Lplain_record)
  mov B,R
  untag B
  ld(H,B,COLLECTION_HEAD)
  keep(A,R)
1:
  jz(H,3f)
  ld(A,H,COLLECTION_KEY)
  keep(H,H)
  invoke(Lplain_value)
  keep(A,A)
  mov B,R
  untag B
  ld(C,B,OBJ_KIND)
  cmp C,SetCtor
  eq 2f
  ld(H,SP,16)
  ld(A,H,COLLECTION_VALUE)
  invoke(Lplain_value)
2:
  mov G,A
  take(E,F)
  ld(B,SP,16)
  untag B
  invoke(Lcollection_put)
  take(H,C)
  ld(H,H,COLLECTION_NEXT)
  jump 1b
3:
  take(A,R)
  leave
Lplain_leaf:
  invoke(Lplain_record)
  leave

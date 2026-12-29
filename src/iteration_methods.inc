// Remember where objects of one layout and prototype have @@iterator, next or
// return. A row has the place of the last answer:
//   below METHOD_OWN   offset of the value in the object, or 0 if it is missing
//   else               address of the property of a prototype
// The epoch ends when that property goes or gets other attributes, when a
// prototype before its owner gets a key (WATCHED_PROTO), when any prototype
// changes and at a collection.
#define METHOD_KEY    0   // tagged
#define METHOD_KIND   8   // OBJ_KIND of the object
#define METHOD_PROTO  16
#define METHOD_EPOCH  24  // MEMBER_EPOCH
#define METHOD_PLACE  32
#define METHOD_HEAD   40  // OBJ_HEAD of Object.prototype, for a missing one
#define METHOD_BARE   48  // 1 if the direct prototype has no properties
#define METHOD_OWN    4096

// In: A = tagged @@iterator or name, C = value
// Out: B = 1, A = value of the property and D = 0 if it is missing, or
//   B = 0 if the caller must look it up
// Clobbers: E, F, G, H, T
// Preserves: C, P, K, J, S, R
Literation_recall:
  imm(F,ObjTag)
  xorq(F,C)
  mov D,F
  shrq(D,48)
  jnz(D,9f)
  ld(E,S,MEMBER_TABLE)
  jz(E,9f)
  ld(B,F,OBJ_HEAD)
  jnz(B,9f)
  ld(G,F,OBJ_KIND)
  ld(H,F,PROTO)
  mov D,G
  xorq(D,H)
  shrq(D,4)
  mov B,D
  shrq(B,METHOD_BITS)
  xorq(D,B)
  xorq(D,A)
  mask(D,(1<<METHOD_BITS)-1)
  shlq(D,METHOD_SHIFT)
  plus(E,D)
  minus(E,METHODS_OFFSET)
  ld(D,E,METHOD_KEY)
  cmp D,A
  ne Literation_learn_method
  ld(D,E,METHOD_KIND)
  cmp D,G
  ne Literation_learn_method
  ld(D,E,METHOD_PROTO)
  cmp D,H
  ne Literation_learn_method
  ld(D,E,METHOD_EPOCH)
  ld(B,S,MEMBER_EPOCH)
  cmp D,B
  ne Literation_learn_method
  ld(B,E,METHOD_BARE)
  jz(B,1f)
  bare_object H,B,Literation_learn_method
1:
  ld(D,E,METHOD_PLACE)
  jz(D,3f)
  cmp D,METHOD_OWN
  hs 2f
  plus(F,D)
  ld(A,F,0)
  imm(B,1)
  ret
2:
  ld(B,D,PROP_FLAGS)
  mask(B,ACCESSOR)
  jnz(B,9f)
  ld(B,D,PROP_VALUE)
  tagged E,ArrayHole
  cmp B,E
  eq 9f
  mov A,B
  imm(B,1)
  ret
3:
  ld(B,E,METHOD_HEAD)
  ld(D,S,OBJECT_PROTO)
  cmp B,D
  ne Literation_learn_method
  imm(D,0)
  imm(A,Tag)
  imm(B,1)
  ret
9:
  imm(B,0)
  ret

// Fill the row and answer from it.
// In: as above, E = row
// Out, Clobbers, Preserves: as above
Literation_learn_method:
  entry
  keep(A,C)
  mov R,E
  imm(B,0)
  st(B,R,METHOD_KEY)
  st(B,R,METHOD_BARE)
  mov B,A
  untag C
  mov D,C
  minus(D,S)
  cmp D,SCRIPT_SIZE
  hs 9f
  imm(D,StrTag)
  cmp B,D
  lo 1f
  untag B
1:
  ld(D,C,OBJ_KIND)
  mov E,D
  shrq(E,48)
  compare_shape E
  ne 2f
  invoke(Lshape_slot)
  jz(D,3f)
  minus(D,C)
  cmp D,METHOD_OWN
  lo 8f
  jump 9f
2:
  // These have no properties beside their list, which is empty.
  mov E,D
  minus(E,SetCtor)
  cmp E,WeakMapCtor-SetCtor
  ls 3f
  addr(E,Lcollection_next)
  cmp D,E
  eq 3f
  addr(E,Lgenerator_name)
  cmp D,E
  ne 9f
3:
  ld(A,C,PROTO)
4:
  imm(D,0)
  tagged E,1
  cmp A,E
  eq 8f
  imm(C,ObjTag)
  xorq(C,A)
  mov D,C
  minus(D,S)
  cmp D,SCRIPT_SIZE
  hs 9f
  ld(D,C,OBJ_HEAD)
  jz(D,6f)
  ld(D,C,OBJ_KIND)
  jnz(D,9f)
  invoke(Lscan_own)
  jnz(D,7f)
  mov E,C
  minus(E,S)
  cmp E,OBJECT_PROTO
  eq 8f
  cmp E,COMPACT_SIZE
  lo 9f
  ld(E,C,NONEXT)
  bits(E,WATCHED_PROTO)
  st(E,C,NONEXT)
5:
  ld(A,C,PROTO)
  jump 4b
6:
  // An empty object can get a layout, which nothing watches.
  ld(E,SP,8)
  untag E
  ld(E,E,PROTO)
  cmp A,E
  ne 9f
  bare_object A,E,9f
  imm(E,1)
  st(E,R,METHOD_BARE)
  jump 5b
7:
  invoke(Lnote_property)
8:
  st(D,R,METHOD_PLACE)
  ld(A,SP,0)
  ld(C,SP,8)
  untag C
  ld(D,C,OBJ_KIND)
  st(D,R,METHOD_KIND)
  ld(D,C,PROTO)
  st(D,R,METHOD_PROTO)
  ld(D,S,MEMBER_EPOCH)
  st(D,R,METHOD_EPOCH)
  ld(D,S,OBJECT_PROTO)
  st(D,R,METHOD_HEAD)
  st(A,R,METHOD_KEY)
  take(A,C)
  invoke(Literation_recall)
  leave
9:
  take(A,C)
  imm(B,0)
  leave

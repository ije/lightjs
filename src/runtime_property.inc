#ifndef __aarch64__
// A = receiver, B = raw key. Clobbers A..H and T.
// Return the slot address in A (zero on miss) and prototype depth in C.
Ldata_slot:
  imm(D,0)
  entry
  keep(D,C)
  imm(R,0)
Ldata_slot_object:
  imm(C,ObjTag)
  xorq(C,A)
  mov A,C
  minus(A,S)
  cmp A,SCRIPT_SIZE
  hs 10f
  ld(D,C,OBJ_KIND)
  object_slots A,C,12f
  jump 11f
12:
  cmp D,0
  eq 4f
  mov A,D
  shrq(A,48)
  imm(E,0xffff)
  cmp A,E
  eq 4f
  fold_attributes A
  cmp A,SHAPE_KIND
  ne 3f
  invoke(Lshape_find)
  jz(D,13f)
  ld(E,C,OBJ_KIND)
  untag E
  minus(D,E)
  plus(D,C)
  // The shape's first key follows its size word.
  plus(D,OBJ_HEADER-8)
  jump 6f
13:
  ld(D,C,OBJ_KIND)
  if_attributes D,E,9f
  jump 5f
10:
  // Ordinary functions keep their own data descriptors in the same
  // list. A callable proxy must still go through the runtime.
  imm(A,FnTag-ObjTag)
  xorq(C,A)
  mov A,C
  minus(A,S)
  cmp A,SCRIPT_SIZE
  hs 9f
  ld(A,C,8)
  addr(D,Lproxy_marker)
  cmp A,D
  eq 9f
  invoke(Lscan_named)
  jump 8f
11:
  // An index can be in the slots.
  imm(A,Tag)
  cmp B,A
  hs 12b
  byte(a,B,0)
  minus(A,48)
  cmp A,9
  hi 12b
  jump 9f
3:
  minus(D,INLINE_BASE)
  cmp D,INLINE_BYTES
  hi 9f
  invoke(Linline_find)
  cmp D,E
  eq 5f
  plus(D,8)
  jump 6f
4:
  cmp R,0
  ne 7f
  invoke(Lscan_plain)
  jump 8f
7:
  invoke(Lscan_prototype)
8:
  cmp D,0
  eq 5f
  ld(A,D,PROP_FLAGS)
  bits(A,WRITABLE+ENUMERABLE+CONFIG)
  cmp A,WRITABLE+ENUMERABLE+CONFIG
  ne 9f
  plus(D,PROP_VALUE)
  jump 6f
5:
  cmp R,8
  hs 9f
  plus(R,1)
  ld(A,C,PROTO)
  ld(D,SP,0)
  cmp A,D
  ne Ldata_slot_object
  jump 8f
6:
  mov A,D
  ld(C,D,0)
  tagged E,ArrayHole
  cmp C,E
  eq 9f
8:
  mov C,R
  jump 8f
9:
  imm(A,0)
8:
  plus(SP,16)
  leave
#endif

Lget_property:
#ifndef __aarch64__
  // Lget_keyed has already flattened the key.
  mov C,A
  shr C,48
  cmp C,0xfffa
  jne 1f
  keep(A,B)
  xchg A,B
  untag B
  invoke(Ldata_slot)
  test A,A
  jz 2f
  plus(SP,16)
  ld(A,A,0)
  leave
2:
  take(A,B)
1:
#endif
  mov C,B
  mov B,A
  invoke(Llookup)
  leave

// Reuse each element's temporary formatting buffer for the joined text.
Larray_to_text:
  entry
  check_stack
  keep(P,K)
  keep(J,A)
  untag A
  ld(J,A,ARR_ELEMENTS)
  ld(K,A,ARR_LENGTH)
  keep(A,K)
  imm(B,0)
  st(B,A,ARR_LENGTH)
  ld(R,S,HEAP)
  mov P,R
1:
  cmp K,0
  eq 5f
  ld(A,J,0)
  plus(J,8)
  imm(B,Tag)
  cmp A,B
  eq 3f
  plus(B,1)
  cmp A,B
  eq 3f
  plus(B,ArrayHole-1)
  cmp A,B
  eq 3f
  st(P,S,HEAP)
  keep(A,A)
  invoke(Lto_text)
  take(C,D)
  // A flattened rope or a nested array can leave text in use here. Move
  // the output behind it.
  imm(D,StrTag)
  cmp C,D
  lo 2f
  imm(D,ErrorTag)
  cmp C,D
  hs 2f
  ld(D,S,HEAP)
  cmp D,P
  eq 2f
  mov C,P
  minus(C,R)
  plus(C,D)
  mov E,S
  plus(E,SCRIPT_SIZE)
  cmp C,E
  hs Lthrow_limit
  mov B,R
  mov R,D
  mov P,C
  minus(C,D)
  st(P,S,HEAP)
  keep(A,A)
  mov A,D
  system(memcpy)
  take(A,B)
2:
  mov C,S
  plus(C,SCRIPT_SIZE)
2:
  byte(b,A,0)
  cmp B,0
  eq 3f
  cmp P,C
  hs Lthrow_limit
  put(b,P,0)
  plus(A,1)
  plus(P,1)
  jump 2b
3:
  minus(K,1)
  cmp K,0
  eq 5f
  mov C,S
  plus(C,SCRIPT_SIZE)
  cmp P,C
  hs Lthrow_limit
  imm(B,44)
  put(b,P,0)
  plus(P,1)
  jump 1b
5:
  mov C,S
  plus(C,SCRIPT_SIZE)
  cmp P,C
  hs Lthrow_limit
  imm(B,0)
  put(b,P,0)
  plus(P,1)
  st(P,S,HEAP)
  take(A,K)
  st(K,A,ARR_LENGTH)
  take(J,A)
  take(P,K)
  mov A,R
  invoke(Lpool_string)
  leave

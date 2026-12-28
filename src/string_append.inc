// Append in place. The open string has room behind its text. Only the variable
// that grows refers to it: any other read of it closes the string.
// In: A = text to append, B = the string that grows, any primitives
// Out: A = tagged string
// Clobbers: B, C, D, E, F, G, H, T, vector registers
// Preserves: P, K, J, S, R
Lappend_string:
  mov C,A
  shrq(C,47)
  calendar_const D,StrTag>>47&0x1ffff
  minus(C,D)
  cmp C,1
  hi Lappend_other
  mov C,B
  shrq(C,47)
  minus(C,D)
  cmp C,1
  hi Lappend_other
  eq Lconcat_swapped
  entry
  mov R,A
  mov H,A
  rope_node H
  ld(H,H,STR_COUNTS)
  forget_span H
  mov F,H
  low32 F
  mov A,B
  jz(F,Lreturn_value)
  mov T,B
  untag T
  ld(G,T,STR_COUNTS)
  ld32(d,T,STR_COUNTS)
  mov C,D
  plus(C,F)
  ld(E,S,APPEND_OPEN)
  cmp E,B
  ne 2f
  mov E,T
  plus(E,C)
  ld(B,S,APPEND_END)
  cmp E,B
  hs 3f
1:
  // Write behind the text at T, which has the counts G.
  mov A,R
  invoke(Ltext_span)
  ld32(c,T,STR_COUNTS)
  plus(C,T)
  mov E,G
  shrq(E,61)
  mov D,H
  shrq(D,62)
  mask(E,D)
  jnz(E,5f)
  join_counts E,G,H,D
  st(E,T,STR_COUNTS)
  mov D,H
  low32 D
  mov G,C
  plus(G,D)
  invoke(Lbytes_copy)
  imm(A,0)
  put(a,G,0)
4:
  mov A,T
  jump Lreturn_string
5:
  // The first unit makes a pair with the last one.
  invoke(Ltext_decode)
  keep(A,G)
  mov D,C
  plus(C,8)
  mov R,T
  mov A,E
  invoke(Lencode_utf8)
  take(A,G)
  join_counts E,G,H,C
  minus(E,2)
  st(E,T,STR_COUNTS)
  mov C,D
  mov D,H
  low32 D
  minus(D,3)
  mov G,C
  plus(G,D)
  invoke(Lbytes_copy)
  imm(A,0)
  put(a,G,0)
  jump 4b
2:
  // Long text that was read since the last append grows as a rope.
  jz(D,6f)
  cmp C,ROPE_MIN
  lo 3f
  mov A,B
  mov B,R
  invoke(Lconcat_pair)
  leave
6:
  mov A,R
  leave
3:
  // C has the bytes of the result. Give it a larger cell.
  imm(E,POOL_LIMIT)
  cmp C,E
  hs Lthrow_string_length
  plus(C,STR_HEAD+4)
  imm(E,32)
31:
  cmp E,C
  hs 32f
  shlq(E,1)
  jump 31b
32:
  mov C,E
  invoke(Lallocate_cell)
  plus(E,C)
  plus(C,STR_HEAD)
  st(E,S,APPEND_END)
  mov A,T
  mov T,C
  mov D,G
  low32 D
  invoke(Lbytes_copy)
  st(G,T,STR_COUNTS)
  imm(A,StrTag)
  bits(A,T)
  st(A,S,APPEND_OPEN)
  jump 1b

Lconcat_swapped:
  mov C,A
  mov A,B
  mov B,C
  jump Lconcat_pair
Lappend_other:
  mov C,B
  shrq(C,48)
  imm(D,StrTag>>48&65535)
  cmp C,D
  ne 1f
  imm(C,Tag)
  cmp A,C
  hs 1f
  entry
  imm(C,JOIN_APPEND)
  jump Ljoin_pair
1:
  imm(C,43)
  jump Lbinary

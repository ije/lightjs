// Ropes: flatten, count and find the edges.

// A view points to raw parent text or to a flat node with decoded units.
// Raw views keep the parent byte count above the offset in [8].
// Replace a rope in A with its flat string. Keep the other registers.
// In: A = tagged string or rope
// Out: A = flat string
// Clobbers: none
// Preserves: B, C, D, E, F, G, H, T, P, K, J, S, R
Lflatten:
#ifdef __aarch64__
  rope_test A,x16
  ne 9f
  and x16,A,0x7fffffffffff
  ldr x16,[x16,STR_DATA]
  cbz x16,1f
  mov A,StrTag
  orr A,A,x16
  ret
#else
  push C
  rope_test A,C
  jne 8f
  mov C,A
  rope_node C
  ld(C,C,STR_DATA)
  jz(C,7f)
  imm(A,StrTag)
  bits(A,C)
8:
  pop C
  ret
7:
  pop C
#endif
1:
  entry
  keep(A,B)
  keep(C,D)
  keep(E,F)
  keep(G,H)
  keep(T,T)
  mov R,A
  rope_node R
  // A view that ends with its text is flat already.
  ld(A,R,STR_LEFT)
  cmp A,0
  negv 1f
  ld(B,R,STR_RIGHT)
  view_bytes A,B
  ld(B,R,STR_COUNTS)
  low32 B
  plus(B,A)
  byte(b,B,0)
  cmp B,0
  ne 1f
  imm(C,0)
  jump 7f
1:
  ld(B,R,STR_COUNTS)
  low32 B
  plus(B,1)
  cmp B,32
  hs 1f
  imm(B,32)
1:
  invoke(Lreserve)
  ld(D,R,STR_COUNTS)
  low32 D
  plus(D,C)
  imm(E,0)
  put(e,D,0)
  keep(C,C)
  ld(A,SP,80)
  invoke(Lrope_fill)
  take(A,B)
  ld(C,R,STR_COUNTS)
  shrq(C,63)
  cmp C,0
  eq 3f
  // Join each high surrogate that meets a low one.
  mov B,A
  mov D,A
  imm(C,-1)
1:
  byte(e,A,0)
  cmp E,237
  ne 2f
  mov H,A
  invoke(Lstring_boundary)
  cmp A,H
  ne 1b
  imm(E,237)
2:
  put(e,D,0)
  plus(A,1)
  plus(D,1)
  cmp E,0
  ne 1b
  mov A,B
  jump 4f
3:
  // A large child can share the flat bytes instead of walking its tree
  // again. Keep a view only when it retains at most twice its own size.
  ld(D,S,POOL_MARK)
  cmp A,D
  hs 3f
  ld(B,R,STR_LEFT)
  cmp B,0
  negv 31f
  jump 3f
31:
  ld(F,R,STR_COUNTS)
  low32 F
  imm(G,0)
32:
  rope_test B,D
  ne 35f
  rope_node B
  ld(D,B,STR_LEFT)
  cmp D,0
  negv 33f
  jump 35f
33:
  ld(D,B,STR_COUNTS)
  low32 D
  mov E,F
  minus(E,D)
  cmp E,D
  hi 35f
  jnz(G,34f)
  st(A,B,STR_LEFT)
  shlq(F,32)
  st(F,B,STR_RIGHT)
  jump 3f
34:
  // The right child already ends at the terminator.
  plus(E,A)
  st(C,B,STR_LEFT)
  st(C,B,STR_RIGHT)
  st(E,B,STR_DATA)
  jump 3f
35:
  jnz(G,3f)
  ld(B,R,STR_RIGHT)
  imm(G,1)
  jump 32b
3:
7:
  st(C,R,STR_LEFT)
  st(C,R,STR_RIGHT)
4:
  st(A,R,STR_DATA)
  imm(B,StrTag)
  bits(A,B)
  take(T,B)
  take(G,H)
  take(E,F)
  take(C,D)
  ld(B,SP,8)
  plus(SP,16)
  leave
9:
  ret

// Write the bytes of string A so that they end at D.
Lrope_fill:
  entry
  keep(D,A)
1:
  ld(A,SP,8)
  rope_test A,B
  ne 5f
  mov E,A
  rope_node E
  // A flat rope has no left side. A view has a parent on the left.
  ld(B,E,STR_LEFT)
  cmp B,0
  negv 2f
  ld(A,E,STR_COUNTS)
  low32 A
  jz(B,8f)
  ld(C,E,STR_RIGHT)
  view_bytes B,C
  jump 7f
8:
  ld(B,E,STR_DATA)
  jump 7f
2:
  ld(A,E,STR_RIGHT)
  rope_test A,B
  ne 2f
  rope_node A
  ld(A,A,STR_COUNTS)
  low32 A
  jump 3f
2:
  untag A
  // Consume a one-character suffix without recursing or measuring it.
  addr(F,Lbyte_strings)
  mov G,A
  minus(G,F)
  cmp G,1024
  hs 2f
  mask(G,3)
  jnz(G,2f)
  ld(D,SP,0)
  byte(c,A,0)
  cmp C,128
  lo 6f
  byte(f,A,1)
  minus(D,1)
  put(f,D,0)
6:
  minus(D,1)
  put(c,D,0)
  st(D,SP,0)
  ld(A,E,STR_LEFT)
  st(A,SP,8)
  jump 1b
2:
  system(strlen)
3:
  // Recurse into the shorter side and continue with the longer one.
  ld(E,SP,8)
  rope_node E
  ld(C,E,STR_COUNTS)
  low32 C
  minus(C,A)
  ld(D,SP,0)
  cmp A,C
  hi 4f
  keep(A,A)
  ld(A,E,STR_RIGHT)
  invoke(Lrope_fill)
  take(A,B)
  ld(D,SP,0)
  minus(D,A)
  st(D,SP,0)
  ld(E,SP,8)
  rope_node E
  ld(A,E,STR_LEFT)
  st(A,SP,8)
  jump 1b
4:
  minus(D,A)
  ld(A,E,STR_LEFT)
  invoke(Lrope_fill)
  ld(E,SP,8)
  rope_node E
  ld(A,E,STR_RIGHT)
  st(A,SP,8)
  jump 1b
5:
  untag A
6:
  keep(A,A)
  system(strlen)
  take(B,C)
7:
  ld(D,SP,0)
  minus(D,A)
  mov C,A
  mov A,D
  system(memcpy)
  take(D,A)
  leave

// Return the byte count with the UTF-16 count above it in B and the
// surrogate flags in C for a rope or a flat string pointer in A.
Lrope_info:
  rope_test A,C
  ne 1f
  mov C,A
  rope_node C
  ld(B,C,STR_COUNTS)
  mov C,B
  shrq(C,61)
  shlq(B,3)
  shrq(B,3)
  ret
1:
  entry
  keep(A,A)
  system(strlen)
  mov B,A
  take(A,C)
  invoke(Lstring_edges)
  leave
Lstring_edges:
  imm(C,0)
  byte(d,A,0)
  cmp D,237
  ne 2f
  byte(d,A,1)
  minus(D,0xb0)
  cmp D,15
  hi 2f
  imm(C,2)
2:
  mov D,B
  low32 D
  cmp D,3
  lo 3f
  plus(D,A)
  byte(e,D,-3)
  cmp E,237
  ne 3f
  byte(e,D,-2)
  minus(E,0xa0)
  cmp E,15
  hi 3f
  bits(C,1)
3:
  ret
// Add the UTF-16 count of flat text A above the byte count in D.
Lunits_of:
  rope_test A,B
  eq 1f
  entry
  keep(A,D)
  imm(B,StrTag)
  bits(A,B)
  invoke(Lunits_count)
#ifdef __aarch64__
  fmov d0,A
  fcvtzu A,d0
#else
  movq xmm0,A
  cvttsd2si A,xmm0
#endif
  shlq(A,32)
  take(B,D)
  plus(D,A)
  mov A,B
  leave
1:
  ret
Lunits_count:
  entry
  jump Lget_length

// Own a known ASCII result without scanning the bytes again.
Lown_ascii:
  ld(C,S,HEAP)
  minus(C,A)
  cmp C,STR_NODE_MIN
  ls Lreturn_pooled_string
  ld(B,S,POOL_AT)
  cmp A,B
  lo Lreturn_pooled_string
  plus(C,32)
  imm(B,POOL_LIMIT)
  cmp C,B
  hi Lreturn_pooled_string
  // Release the scratch only if the cell does not follow it.
  mov D,A
  ld(F,S,HEAP)
  invoke(Lallocate_cell)
  cmp C,F
  hs 1f
  st(A,S,HEAP)
1:
  mov G,F
  minus(G,D)
  minus(G,1)
  jump Lcopy_ascii_cell

// D points to the bytes. C includes the header and the terminator.
Lcopy_ascii:
  entry
  mov G,C
  minus(G,33)
  invoke(Lallocate_cell)
Lcopy_ascii_cell:
  mov A,C
  plus(A,STR_NODE)
  plus(C,STR_HEAD)
  mov R,C
  imm(E,0)
  st(E,C,STR_LEFT)
  st(E,C,STR_RIGHT)
  mov F,G
  shlq(F,32)
  bits(F,G)
  st(F,C,STR_COUNTS)
  st(A,C,STR_DATA)
  plus(C,G)
  put(e,C,STR_NODE-STR_HEAD)
  mov B,D
  mov C,G
  system(memcpy)
  jump Lbox_node

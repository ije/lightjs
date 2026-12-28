#include "string_flatten.inc"

// A flat node keeps the WTF-8 address for C strings and interned keys.
// Equal byte and unit counts mean one-byte data. Other strings store
// UTF-16 units after the header. B selects a literal or a runtime result.
Lstring_node:
  entry
  untag A
  // Use the same immutable cells for literals and indexed characters.
  byte(d,A,0)
  jz(D,1f)
  byte(e,A,1)
  jz(E,2f)
  minus(D,192)
  cmp D,3
  hi 1f
  byte(f,A,2)
  jnz(F,1f)
  shlq(D,6)
  mask(E,63)
  bits(D,E)
2:
  mov A,D
  jump Lascii_char
1:
  keep(A,B)
  invoke(Lrope_info)
  cmp B,STR_NODE_MIN
  hs Lnode_result
  take(A,C)
  imm(B,StrTag)
  bits(A,B)
  leave
Lnode_result:
  mov D,B
  keep(A,C)
  invoke(Lunits_of)
  take(A,C)
// D holds both lengths. The source on the stack can provide the units
// directly, or select a literal (1) or runtime (0) allocation.
Lnode_counted:
  mov A,D
  shrq(A,32)
  mov E,D
  low32 E
  cmp A,E
  eq 1f
  shlq(A,1)
  plus(A,8)
  jump 2f
1:
  imm(A,0)
2:
  shlq(C,61)
  bits(D,C)
  keep(A,D)
  ld(B,SP,24)
  plus(A,39)
  mask(A,-8)
  cmp B,1
  ne 2f
  invoke(Lgen_heap)
  mov R,A
  jump 3f
2:
  mov C,A
  invoke(Lallocate_cell)
  mov R,C
3:
  plus(R,STR_HEAD)
  take(E,F)
  take(B,D)
  imm(A,0)
  st(A,R,STR_LEFT)
  st(A,R,STR_RIGHT)
  st(F,R,STR_COUNTS)
  st(B,R,STR_DATA)
  jz(E,4f)
  cmp D,1
  hi 5f
  mov D,R
  plus(D,STR_NODE-STR_HEAD)
  st(D,R,STR_RIGHT)
  mov H,D
  mov C,D
  plus(C,E)
  invoke(Lstring_decode_bytes)
  jz(A,Lthrow_limit)
  jump 4f
5:
  mov A,R
  plus(A,STR_NODE-STR_HEAD)
  st(A,R,STR_RIGHT)
  mov B,D
  mov C,E
  minus(C,8)
  system(memcpy)
4:
Lbox_node:
  imm(A,StrTag)
  imm(B,0x800000000000)
  bits(A,B)
  bits(A,R)
  leave

// Return flat data in A and its UTF-16 length in B. EQ means ASCII.
// A rope only materializes its unit array on the first indexed read.
// In: A = tagged string node or rope
// Out: A = raw data, B = UTF-16 length, EQ if one-byte data
// Clobbers: C-H, T
// Preserves: P, K, J, S, R
Lstring_data:
  entry
  mov R,A
  rope_node R
  ld(B,R,STR_COUNTS)
  mov C,B
  low32 C
  shlq(B,3)
  shrq(B,35)
  ld(A,R,STR_DATA)
  cmp B,C
  eq 1f
  ld(A,R,STR_RIGHT)
  jnz(A,1f)
  keep(B,C)
  ld(A,R,STR_DATA)
  invoke(Lshared_units)
  jnz(A,2f)
  // The count is known, so decode directly into the saved unit array.
  ld(B,SP,0)
  mov C,B
  shlq(C,1)
  plus(C,4)
  mov D,C
  invoke(Lallocate_cell)
  mov H,C
  plus(C,D)
  mov D,H
  ld(B,R,STR_DATA)
  invoke(Lstring_decode_bytes)
  jz(A,Lthrow_limit)
  cmp B,256
  lo 2f
  ld(F,R,STR_DATA)
  invoke(Lshare_units)
2:
  st(A,R,STR_RIGHT)
  take(B,C)
1:
  cmp B,C
  leave

#ifdef __aarch64__
// Return the terminator in E. Keep the last complete block in q0.
Lappend_end:
  and G,E,4095
  cmp G,4080
  hi 2f
  ldr q0,[E]
  cmeq v1.16b,v0.16b,0
  shrn v1.8b,v1.8h,4
  fmov G,d1
  cbnz G,1f
  add E,E,16
  b Lappend_end
1:
  rbit G,G
  clz G,G
  add E,E,G,lsr 2
  ret
2:
  ldrb wg,[E]
  cbz G,3f
  add E,E,1
  b Lappend_end
3:
  ret
#endif

// Only primitive strings enter this path. Capacity is checked before
// overwriting a terminator, so fallback never exposes a partial result.
Lappend_string:
  // charAt and fromCharCode share four-byte, zero-padded Latin-1 cells.
  // An open pool buffer can consume one without scanning either string.
  imm(C,StrTag)
  xorq(C,A)
  addr(D,Lbyte_strings)
#ifdef __aarch64__
  sub D,C,D
  cmp D,1024
  hs 1f
  tst D,3
  ne 1f
#else
  mov F,C
  sub F,D
  cmp F,1024
  jae 1f
  test F,3
  jnz 1f
#endif
  ld(E,S,APPEND_OPEN)
  jz(E,Lappend_start)
  cmp E,B
  ne Lappend_start
#ifdef __aarch64__
  interp_append_byte B,C,D,F,wf,1f
#else
  mov D,[S+APPEND_TOP]
  lea F,[D+3]
  cmp F,[S+APPEND_END]
  ja 1f
  lea F,[S+SCRIPT_SIZE]
  cmp D,F
  jae 1f
  cmp B,[S+UNITS_SOURCE]
  je 1f
  cmp B,[S+VIEW_SOURCE]
  je 1f
  mov r8d,[C]
  mov [D-1],r8d
  shr r8d,7
  and r8d,1
  lea D,[D+E+1]
  mov [S+APPEND_TOP],D
  cmp B,[S+LENGTH_SOURCE]
  jne 2f
  inc qword ptr [S+LENGTH_UNITS]
2:
#endif
  mov A,B
  ret
1:
Lappend_general:
  cmp A,B
  eq Lappend_other
  mov C,A
  shrq(C,48)
  imm(D,0xfffa)
  cmp C,D
  ne Lappend_other
  mov C,B
  shrq(C,48)
  cmp C,D
  ne Lappend_other
  mov C,A
  bits(C,B)
  if_rope C,Lappend_rope
  entry
  keep(A,B)
  mov R,A
  untag R
  mov E,R
#ifdef __aarch64__
  bl Lappend_end
  add E,E,1
#else
1:
  byte(g,E,0)
  plus(E,1)
  cmp G,0
  ne 1b
#endif
  mov F,E
  minus(F,R)
  ld(E,S,APPEND_OPEN)
  mov A,B
  untag A
  cmp B,E
  ne 2f
  ld(D,S,APPEND_TOP)
  ld(C,S,APPEND_END)
#ifdef __aarch64__
  and C,C,0x7fffffffffffffff
#endif
  mov G,S
  plus(G,SCRIPT_SIZE)
  cmp D,G
  lo 1f
  // Large strings can extend the tail until another result occupies it.
  ld(G,S,CONCAT_TOP)
  cmp D,G
  ne 2f
1:
  minus(D,1)
#ifdef __aarch64__
  // Reuse a short input already read by the length scan. A leading
  // surrogate must still be joined with the last unit of the prefix.
  cmp F,16
  hi 9f
  and H,R,4095
  cmp H,4080
  hi 9f
  add H,D,16
  cmp H,C
  hi 9f
  ldrb wh,[R]
  cmp H,237
  eq 9f
  str q0,[D]
  add D,D,F
  mov B,A
  b 8f
9:
#endif
  plus(F,D)
  cmp F,C
  hi 3f
  mov B,A
  mov A,D
  jump 7f
2:
  mov E,A
#ifdef __aarch64__
  bl Lappend_end
#else
2:
  byte(g,E,0)
  jz(G,9f)
  plus(E,1)
  jump 2b
9:
#endif
  mov G,E
  minus(G,A)
  cmp G,ROPE_MIN
  lo 9f
  // Give a single snapshot another flat buffer. Switch to a rope if
  // it was sealed again before growing, or another string is open.
  ld(H,S,APPEND_OPEN)
  jnz(H,81f)
  ld(H,S,APPEND_RETRY)
  minus(E,S)
  plus(E,1)
  minus(E,H)
  cmp E,G
  hs 9f
81:
  imm(E,0)
  st(E,S,APPEND_OPEN)
  ld(E,S,HEAP)
  invoke(Lconcat_pair)
  plus(SP,16)
  leave
9:
  plus(F,G)
  jump 4f
3:
  minus(F,A)
  mov G,D
  minus(G,A)
4:
  // Grow geometrically within the pool. Each sealed string owns its
  // buffer and can be collected independently of the next append.
  imm(E,32)
4:
  cmp E,F
  hs 5f
  shlq(E,1)
  jump 4b
5:
  imm(D,POOL_LIMIT)
  cmp E,D
  hi 5f
  mov B,E
  invoke(Lreserve)
  mov B,C
  plus(C,E)
  jump 6f
5:
  ld(B,S,CONCAT_TOP)
  imm(C,SCRIPT_MAPPING)
  plus(C,S)
6:
  mov D,B
  // Copy a long prefix by its known size. Only the suffix can join
  // a split surrogate at the boundary.
  cmp G,ROPE_MIN
  lo 7f
  mov H,D
  plus(H,G)
  cmp H,C
  hs 7f
  keep(B,C)
  keep(H,R)
  mov B,A
  mov A,D
  mov C,G
  system(memcpy)
  take(D,A)
  take(B,C)
  imm(R,0)
  byte(e,A,0)
  cmp E,237
  ne 7f
  invoke(Lstring_boundary)
7:
  invoke(Lconcat_copy)
8:
  ld(H,S,APPEND_OPEN)
  jnz(H,6f)
  mov H,D
  minus(H,S)
  st(H,S,APPEND_RETRY)
6:
  mov E,S
  plus(E,SCRIPT_SIZE)
  cmp B,E
  lo 7f
  st(D,S,CONCAT_TOP)
#ifdef __aarch64__
  orr C,C,0x8000000000000000
#endif
7:
  st(C,S,APPEND_END)
  st(D,S,APPEND_TOP)
  imm(A,StrTag)
  bits(A,B)
  st(A,S,APPEND_OPEN)
  // The result may extend the input in place. Keep its cached length.
  take(C,E)
  imm(G,0)
  ld(F,S,UNITS_SOURCE)
  cmp F,A
  ne 1f
  st(G,S,UNITS_SOURCE)
1:
  ld(F,S,VIEW_SOURCE)
  cmp F,E
  eq 1f
  cmp F,A
  ne 2f
1:
  st(G,S,VIEW_SOURCE)
2:
  ld(F,S,LENGTH_SOURCE)
  cmp F,E
  eq 2f
  cmp F,A
  ne 4f
  st(G,S,LENGTH_SOURCE)
  leave
2:
  st(A,S,LENGTH_SOURCE)
  ld(F,S,LENGTH_UNITS)
  untag C
3:
  byte(d,C,0)
  cmp D,0
  eq 3f
  plus(C,1)
  mov G,D
  mask(G,0xc0)
  cmp G,0x80
  eq 3b
  plus(F,1)
  cmp D,240
  lo 3b
  plus(F,1)
  jump 3b
3:
  st(F,S,LENGTH_UNITS)
4:
  leave

// Start a fresh buffer with a short prefix and a Latin-1 character.
Lappend_start:
  imm(E,StrTag)
  xorq(E,B)
  mov D,E
  shrq(D,47)
  jnz(D,Lappend_general)
  // A shared character needs no buffer until the next append.
  byte(d,E,0)
  jnz(D,9f)
  st(D,S,APPEND_OPEN)
  ret
9:
  mov D,E
  mask(D,4095)
  cmp D,4080
  hi Lappend_general
#ifdef __aarch64__
  ldr q0,[E]
  cmeq v1.16b,v0.16b,0
  shrn v1.8b,v1.8h,4
  fmov F,d1
  cbz F,Lappend_general
  rbit F,F
  clz F,F
  lsr F,F,2
#else
  movdqu xmm0,[E]
  pxor xmm1,xmm1
  pcmpeqb xmm1,xmm0
  pmovmskb F,xmm1
  bsf F,F
  jz Lappend_general
#endif
  ld32(g,C,0)
  imm(B,32)
  reserve_cell 1f
2:
#ifdef __aarch64__
  str q0,[C]
  str wg,[C,F]
#else
  movdqu [C],xmm0
  mov [C+F],r10d
#endif
  mov D,C
  plus(D,32)
  st(D,S,APPEND_END)
  shrq(G,7)
  mask(G,1)
  plus(F,C)
  plus(F,G)
  plus(F,2)
  st(F,S,APPEND_TOP)
  imm(A,StrTag)
  bits(A,C)
  st(A,S,APPEND_OPEN)
  ret
1:
  // A pool refill can overwrite the vector, but keeps E, F and G.
  entry
  invoke(Lreserve)
#ifdef __aarch64__
  take(R,x30)
  ldr q0,[E]
#else
  pop R
  movdqu xmm0,[E]
#endif
  jump 2b
Lappend_other:
  mov C,B
  shrq(C,48)
  imm(D,0xfffa)
  cmp C,D
  ne 1f
  imm(C,Tag)
  cmp A,C
  hs 1f
  entry
  imm(C,JOIN_APPEND)
  jump Ljoin_pair
1:
Lappend_rope:
  imm(C,43)
  jump Lbinary

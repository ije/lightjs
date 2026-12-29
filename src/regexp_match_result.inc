// Branch if the place REG of the input is inside of a pair. Clobbers: E, H
.macro range_splits reg,label
  read16(e,\reg)
  shrq(E,10)
  cmp E,55
  ne 981f
  mov H,\reg
  minus(H,2)
  read16(e,H)
  shrq(E,10)
  cmp E,54
  eq \label
981:
.endm

Lregexp_set_last:
  ld(B,K,16)
  imm(C,REGEXP_G+REGEXP_Y)
  mask(B,C)
  cmp B,0
  eq 1f
  ld(B,K,72)
  ld(C,B,24)
  mask(C,WRITABLE)
  cmp C,0
  eq Lthrow_last_index
  st(A,B,16)
1:
  ret

// Branch if a part of an input is empty, or short and far from the last one.
// Encoding it again costs less than the way to its text.
// In: A = first unit, B = number of units, K = match frame
// Out: F = distance of the first unit from the start in bytes, D = REGEXP_PART
//   before this part
// Clobbers: E, G, H
#define PIECE_FAR 3     // binary logarithm of the units to skip for each one
.macro part_far label
  ld(E,K,0)
  ld(H,K,40)
#ifdef __aarch64__
  sub F,A,E
  add G,F,B,lsl 1
#else
  mov F,A
  sub F,E
  lea G,[F+B*2]
#endif
  ld(D,H,REGEXP_PART)
  st(G,H,REGEXP_PART)
#ifdef __aarch64__
  distance wd
#else
  distance ecx
#endif
  shrq(E,PIECE_FAR+1)
  plus(E,1)
  cmp E,B
  hs \label
.endm
// Set E to the distance between the low halves of LEFT and F. Clobbers: G on x64
.macro distance left
#ifdef __aarch64__
  subs we,\left,wf
  cneg we,we,MI
#else
  mov r8d,\left
  sub r8d,r9d
  mov r10d,r8d
  sar r10d,31
  xor r8d,r10d
  sub r8d,r10d
#endif
.endm

// Get the string of a part of the input from the text of the subject.
// In: A = first unit, B = number of units, K = match frame
// Out: A = tagged string
// Clobbers: B-H, x16, vector registers. Preserves: T, P, K, J, S, R
Lregexp_piece:
  part_far 1f
  entry
  keep(A,B)
  invoke(Lregexp_range)
  jz(A,2f)
  plus(SP,16)
  jump Ltext_sliced
2:
  take(A,B)
  invoke(Lstring_text)
  leave
1:
  jump Lstring_text

// Find the text of a part of the input. The row of the text keeps the end of
// the last part, since the next one is often close to it.
// In: A = first unit, B = number of units, at least 1, K = match frame, D and F
//   from part_far
// Out: A = text, B = its counts, or A = 0 if the part starts or ends inside of
//   a pair, or if the way to it does not pay yet
// Clobbers: C-H, x16, vector registers. Preserves: T, P, K, J, S, R
#define PIECE_NEAR 512  // units to count from the last place
#define PIECE_PAYS 4    // binary logarithm of the units of a way that each part pays for
#define PIECE_ENOUGH 64 // parts that pay for any way
Lregexp_range:
  shrq(F,1)
  ld(C,K,48)
  untag C
  ld(E,C,STR_COUNTS)
  text_wide E,G,1f
  mov A,C
  plus(A,F)
  mov C,B
  shlq(C,32)
  bits(B,C)
  ret
1:
  imm(H,0)
  text_units G,E
  cmp G,STRING_CURSOR_MIN
  lo 13f
  text_row H,C,G
#ifdef __aarch64__
  ldr we,[H,8]
  distance we
#else
  distance [H+8]
#endif
  // The start of the text can be closer.
  mov G,E
  cmp F,G
  hs 12f
  mov G,F
12:
  mov E,G
  shrq(E,PIECE_FAR)
  cmp E,B
  lo 13f
  // The row lost its place, or it is behind a gap. Count the parts that follow
  // each other closely until they pay for the way there.
  shrq(D,32)
  plus(D,1)
  cmp D,PIECE_ENOUGH
  hs 13f
  shrq(G,PIECE_PAYS)
  cmp G,D
  ls 13f
  ld(G,K,40)
  ld(E,G,REGEXP_PART)
  low32 E
  shlq(D,32)
  bits(E,D)
  st(E,G,REGEXP_PART)
  imm(A,0)
  ret
13:
  entry
  mov R,H
  range_splits A,9f
  mov G,B
  shlq(G,1)
  plus(G,A)
  range_splits G,9f
  mov B,G
  keep(A,B)
  keep(F,T)
  imm(H,0)
  jz(R,2f)
  ld(H,R,8)
2:
  // G = bytes and H = units before the last place
  mov G,H
  shrq(G,32)
  low32 H
  mov E,F
  minus(E,H)
  cmp E,0
  gev 21f
  mov E,H
  minus(E,F)
  cmp F,E
  hs 21f
  imm(G,0)
  imm(H,0)
  mov E,F
21:
  cmp E,PIECE_NEAR
  hs 5f
  ld(B,K,0)
  shlq(H,1)
  plus(B,H)
  cmp A,B
  hs 3f
  invoke(Lunits_bytes)
  minus(G,C)
  jump 4f
3:
  mov E,A
  mov A,B
  mov B,E
  invoke(Lunits_bytes)
  plus(G,C)
4:
  ld(A,SP,16)
  ld(B,SP,24)
  invoke(Lunits_bytes)
  take(F,T)
  take(A,B)
  minus(B,A)
  shrq(B,1)
  // C = bytes and B = units of the part, G = bytes and F = units before it
  ld(A,K,48)
  untag A
  jz(R,6f)
  plus(F,B)
  ld(D,A,STR_COUNTS)
  text_units E,D
  // An append can change the character at the end of the text.
  cmp F,E
  hs 6f
  mov E,G
  plus(E,C)
  shlq(E,32)
  bits(F,E)
  st(F,R,8)
6:
  plus(A,G)
  shlq(B,32)
  bits(B,C)
  invoke(Lstring_edges)
  shlq(C,61)
  bits(B,C)
  leave
5:
  mov A,C
  ld(B,C,STR_COUNTS)
  mov D,F
  invoke(Ltext_seek)
  ld(C,K,48)
  untag C
  mov G,A
  minus(G,C)
  jump 4b
9:
  imm(A,0)
  leave
8:
  imm(A,0)
  ret

// Classify the eight units at A, which also looks at the unit behind them. A unit
// has one more byte above ASCII and for NUL, two from U+0800. A pair has four bytes,
// two less than its halves.
// In: the constants of Lunits_bytes
// Out: on ARM64 the additional bytes of each unit in v2, on x64 two less these in xmm3
.macro units_block
#ifdef __aarch64__
  ldr q0,[A]
  ldur q1,[A,2]
  sub v2.8h,v0.8h,v4.8h
  cmhi v2.8h,v2.8h,v5.8h
  cmhs v3.8h,v0.8h,v6.8h
  add v2.8h,v2.8h,v3.8h
  ushr v0.8h,v0.8h,10
  ushr v1.8h,v1.8h,10
  movi v3.8h,54
  cmeq v0.8h,v0.8h,v3.8h
  movi v3.8h,55
  cmeq v1.8h,v1.8h,v3.8h
  and v0.16b,v0.16b,v1.16b
  sub v2.8h,v2.8h,v0.8h
  sub v2.8h,v2.8h,v0.8h
  neg v2.8h,v2.8h
#else
  movdqu xmm0,[A]
  movdqu xmm1,[A+2]
  movdqa xmm2,xmm0
  paddw xmm2,xmm4
  psubusw xmm2,xmm5
  pxor xmm3,xmm3
  pcmpeqw xmm2,xmm3
  movdqa xmm3,xmm0
  psubusw xmm3,xmm6
  psrlw xmm0,10
  psrlw xmm1,10
  pcmpeqw xmm3,[rip+Lunits_zero]
  paddw xmm2,xmm3
  pcmpeqw xmm0,[rip+Lunits_high]
  pcmpeqw xmm1,[rip+Lunits_low]
  pand xmm0,xmm1
  paddw xmm2,xmm0
  paddw xmm2,xmm0
  pxor xmm3,xmm3
  psubw xmm3,xmm2
#endif
.endm

// Count the bytes of units as text.
// In: A = first unit, B = their end. No pair is only partly between them.
// Out: C = bytes
// Clobbers: A, D, E, F, v0-v7. Preserves: B, G, H, T, P, K, J, S, R
Lunits_bytes:
  mov C,B
  minus(C,A)
  shrq(C,1)
#ifdef __aarch64__
  movi v4.8h,1
  movi v5.8h,126
  movi v6.8h,8,lsl 8
#else
  pcmpeqw xmm4,xmm4
  movdqa xmm5,xmm4
  psrlw xmm5,9
  paddw xmm5,xmm4
  movdqa xmm6,xmm4
  psrlw xmm6,5
#endif
  // Each block also looks at the unit behind it.
  mov D,A
  plus(D,18)
  cmp D,B
  hi 3f
#ifdef __aarch64__
  movi v7.4s,0
1:
  units_block
  add A,A,16
  sadalp v7.4s,v2.8h
  add D,A,18
  cmp D,B
  ls 1b
  addv s0,v7.4s
  smov D,v0.s[0]
  add C,C,D
#else
  pxor xmm7,xmm7
1:
  units_block
  add A,16
  pxor xmm2,xmm2
  psadbw xmm3,xmm2
  paddq xmm7,xmm3
  add C,16
  lea D,[A+18]
  cmp D,B
  jbe 1b
  pshufd xmm0,xmm7,0x4e
  paddq xmm0,xmm7
  movq D,xmm0
  sub C,D
#endif
3:
  mov D,B
  minus(D,A)
  cmp D,0
  eq 5f
  // Take only the first of eight units from the sum, if they are in one page.
  mov E,A
  mask(E,4095)
  cmp E,4096-18
  hi 4f
  units_block
#ifdef __aarch64__
  xtn v2.8b,v2.8h
  fmov E,d2
  mov F,64
  sub F,F,D,lsl 2
  lsl E,E,F
  mov F,0x0101010101010101
  mul E,E,F
  add C,C,E,lsr 56
#else
  packuswb xmm3,xmm3
  movq E,xmm3
  add C,D
  shl D,2
  neg D
  add D,64
  shl E,cl
  mov F,0x0101010101010101
  imul E,F
  shr E,56
  sub C,E
#endif
  ret
4:
  read16(d,A)
  plus(A,2)
  mov E,D
  minus(E,1)
  cmp E,127
  lo 41f
  plus(C,1)
  cmp D,2048
  lo 41f
  plus(C,1)
  shrq(D,10)
  cmp D,54
  ne 41f
  cmp A,B
  hs 5f
  read16(e,A)
  shrq(E,10)
  cmp E,55
  ne 41f
  minus(C,2)
41:
  cmp A,B
  lo 4b
5:
  ret
#ifndef __aarch64__
  .p2align 4
Lunits_zero: .fill 8,2,0
Lunits_high: .fill 8,2,54
Lunits_low: .fill 8,2,55
#endif

Lregexp_collect:
  ld(A,R,8)
  imm(B,ArrTag)
  cmp A,B
  hs 1f
  imm(C,91)
  invoke(Lunary)
  st(A,R,8)
1:
  ld(A,K,80)
  mov B,P
  minus(B,A)
  shrq(B,1)
#ifdef __aarch64__
  // Copy a short match from an ASCII subject without looking at its length.
  ldr F,[K,56]
  cbz F,1f
  cbz B,1f
  ldr D,[K]
  sub A,A,D
  add A,F,A,lsr 1
  orr B,B,B,lsl 32
  bl Ltext_view
  b 3f
1:
#endif
  invoke(Lregexp_piece)
3:
  ld(B,R,8)
  // Append in place while the plain array has room.
  mov C,B
  untag C
  ld(D,C,ARR_LENGTH)
  ld(E,C,ARR_CAPACITY)
  cmp D,E
  hs 1f
  imm(F,DENSE_MAX)
  cmp E,F
  hi 1f
  ld(E,C,ARR_ELEMENTS)
  mov F,D
  shlq(F,3)
  plus(F,E)
  st(A,F,0)
  plus(D,1)
  st(D,C,ARR_LENGTH)
  jump 2f
1:
  imm(C,91)
  invoke(Lbinary)
2:
  ld(A,K,80)
  cmp P,A
  eq Lregexp_step_input
  jump Lregexp_seek

Lregexp_captures:
  imm(A,0)
  st(A,K,64)
  invoke(Lregexp_capture_array)
#ifdef __aarch64__
  ldr H,[R]
  cbz H,1f
  ldp C,D,[K,40]
  stp D,C,[H]
  ldr F,[S,REGEXP_EPOCH]
  str F,[H,16]
  mov x9,A
  ldr A,[S,REGEXP_STATE]
  add A,A,24
  add B,H,24
  and C,x9,0xffffffffffff
  ldr C,[C,16]
  add D,H,128
  ldr E,[K,32]
  bl Lregexp_pack_captures
  mov A,x9
  b Lregexp_return
1:
#endif
  ld(B,K,16)
  mask(B,REGEXP_D)
  cmp B,0
  eq 1f
  st(B,K,64)
  mov C,A
  untag C
  ld(C,C,24)
  untag C
  keep(A,R)
  keep(C,R)
  invoke(Lregexp_capture_array)
  take(C,R)
  addr(B,Lregexp_indices_key)
  invoke(Ladd_property)
  take(A,R)
1:
  jump Lregexp_return

#ifdef __aarch64__
// Make a fresh result. The cache never retains the array or its properties.
Lregexp_cached_array:
  entry
  add E,C,32
  stp G,G,[C]
  stp E,xzr,[C,16]
  add F,E,G,lsl 3
  keep(C,F)
  ldr B,[S,REGEXP_STATE]
  ldr A,[H]
  stp A,A,[B]
  sub D,G,1
  str D,[B,16]
  stp xzr,xzr,[K]
  str xzr,[K,64]
  ldp wf,wg,[H,24]
  stp F,G,[K,80]
  add A,H,24
  add B,B,24
  add C,H,128
  mov D,E
  ldr E,[K,32]
  bl Lregexp_copy_captures
  ldr B,[K,88]
  lsr B,B,1
  regexp_number B
  bl Lregexp_set_last
  b Lregexp_capture_done

// Byte offsets into a UTF-16 subject fit in 32 bits. Save the first
// ten spans and the last capture for the legacy RegExp properties.
.macro regexp_capture_spans write
  mov F,10
  cmp E,F
  csel F,E,F,LO
  sub F,F,1
1:
.if \write
  ldp q0,q1,[A],32
  uzp1 v0.4s,v0.4s,v1.4s
  str q0,[B],16
.else
  ldr q1,[A],16
  uxtl v0.2d,v1.2s
  uxtl2 v1.2d,v1.4s
  stp q0,q1,[B],32
.endif
  subs F,F,2
  hs 1b
  tbz F,0,2f
.if \write
  ldr q0,[A]
  xtn v0.2s,v0.2d
  str d0,[B]
.else
  ldr d0,[A]
  uxtl v0.2d,v0.2s
  str q0,[B]
.endif
2:
.endm
Lregexp_pack_captures:
  regexp_capture_spans 1
  b Lregexp_copy_strings
Lregexp_copy_captures:
  regexp_capture_spans 0
Lregexp_copy_strings:
  ldr q0,[C],16
  str q0,[D],16
  subs E,E,2
  hi 2b
  ne 3f
  ldr E,[C]
  str E,[D]
3:
  ret
#endif

Lregexp_capture_array:
  entry
  // Allocate the backing object and its descriptors after the elements.
  // Both arrays have groups. Only the string array has index and input.
  imm(F,80)
  ld(B,K,64)
  cmp B,0
  ne 1f
  plus(F,80)
1:
  ld(D,K,32)
  plus(D,1)
  dense_array F
  keep(C,E)
#ifdef __aarch64__
  ldp G,H,[K,56]
  cbnz H,1f
  cbz G,1f
  tbz G,63,Lregexp_ascii_spans
  // A single-character match already has a boxed string.
  str G,[E],8
  str E,[sp,8]
  b Lregexp_capture_done
1:
#endif
Lregexp_slow_spans:
  imm(R,0)
1:
  mov E,R
  shlq(E,4)
  plus(E,K)
  ld(A,E,80)
  ld(B,E,88)
  cmp A,0
  ne 2f
  imm(A,Tag)
  jump 3f
2:
  ld(C,K,64)
  cmp C,0
  ne 2f
  // A full-span capture already has an immutable string.
  ld(C,K,0)
  ld(D,K,8)
  cmp A,C
  ne 4f
  cmp B,D
  ne 4f
  ld(A,K,48)
  jump 3f
4:
  minus(B,A)
  shrq(B,1)
  invoke(Lregexp_piece)
  jump 3f
2:
  ld(C,K,0)
  minus(A,C)
  minus(B,C)
  shrq(A,1)
  shrq(B,1)
  regexp_number A
  keep(A,A)
  regexp_number B
  keep(A,A)
  mov B,SP
  imm(A,2)
  imm(C,ArrayOf)
  invoke(Lunary)
  plus(SP,32)
3:
  ld(B,SP,8)
  st(A,B,0)
  plus(B,8)
  st(B,SP,8)
  plus(R,1)
  ld(C,K,32)
  cmp R,C
  ls 1b
Lregexp_capture_done:
  take(C,E)
  tag_array R,C
  ld(A,S,ARRAY_PROTO+8)
  cmp A,0
  eq 1f
  mov A,S
  plus(A,ARRAY_PROTO)
  imm(D,ObjTag)
  bits(A,D)
  jump 2f
1:
  keep(C,E)
  mov A,C
  invoke(Lrealm_array_proto)
  take(C,E)
2:
  tag_object D,E
  st(D,C,24)
  mov C,E
#ifdef __aarch64__
  // Materialize the fixed index, input and groups descriptors together.
  ldr B,[K,64]
  cbnz B,8f
  ldr B,[K,40]
  ldr B,[B,72]
  cbnz B,8f
  ldr F,[K,80]
  ldr G,[K]
  sub F,F,G
  ucvtf d0,F,1
  ldr H,[K,48]
  mov F,WRITABLE+ENUMERABLE+CONFIG
  adr D,Lregexp_index_key
  adr E,Lregexp_input_key
  adr B,Lregexp_groups_key
  add G,C,120
  stp G,xzr,[C]
  stp A,xzr,[C,16]
  stp xzr,xzr,[C,32]
  fmov A,d0
  stp D,A,[C,48]
  stp F,JS_TAG,[C,64]
  add G,C,40
  stp G,E,[C,80]
  stp H,F,[C,96]
  add G,C,80
  stp JS_TAG,G,[C,112]
  stp B,JS_TAG,[C,128]
  stp F,JS_TAG,[C,144]
  mov A,R
  leave
8:
#endif
  imm(D,0)
  st(D,C,0)
  st(D,C,8)
  st(A,C,PROTO)
  st(D,C,NONEXT)
  st(D,C,32)
  mov D,C
  plus(D,40)
  ld(B,K,64)
  cmp B,0
  ne 4f
  ld(B,K,80)
  ld(E,K,0)
  minus(B,E)
  shrq(B,1)
  regexp_number B
  addr(B,Lregexp_index_key)
  invoke(Lproperty_fresh)
  plus(D,40)
  ld(A,K,48)
  addr(B,Lregexp_input_key)
  invoke(Lproperty_fresh)
  plus(D,40)
4:
  ld(B,K,40)
  ld(B,B,72)
  imm(A,Tag)
  cmp B,0
  eq 5f
  keep(C,D)
  keep(B,R)
  invoke(Lnew_object)
  take(B,R)
  tagged E,1
  st(E,C,PROTO)
  mov D,R
  untag D
  ld(G,D,16)
4:
  // Read the values. A cached result does not restore the capture spans.
  mov E,B
6:
  ld(D,E,16)
  shlq(D,3)
  plus(D,G)
  ld(A,D,0)
  ld(E,E,24)
  imm(D,Tag)
  cmp A,D
  ne 7f
  cmp E,0
  ne 6b
7:
  ld(H,B,0)
  ld(B,B,8)
  untag B
  invoke(Ladd_property)
  mov B,H
  cmp B,0
  ne 4b
  tag_object A,C
  take(C,D)
5:
  addr(B,Lregexp_groups_key)
  invoke(Lproperty_fresh)
  mov A,R
  leave

#ifdef __aarch64__
// Make the captures of ASCII text G. D is their number.
Lregexp_ascii_spans:
  add R,K,80
  add T,R,D,lsl 4
1:
  ldp A,B,[R],16
  cbz A,2f
  ldp F,H,[K]
  cmp A,F
  ccmp B,H,0,EQ
  eq 3f
  sub B,B,A
  lsr B,B,1
  orr B,B,B,lsl 32
  sub A,A,F
  add A,G,A,lsr 1
  bl Ltext_view
  ldr G,[K,56]
  b 4f
2:
  mov A,JS_TAG
  b 4f
3:
  ldr A,[K,48]
4:
  ldr E,[sp,8]
  str A,[E],8
  str E,[sp,8]
  cmp R,T
  lo 1b
  b Lregexp_capture_done
#endif

Lregexp_split_part:
  ld(A,K,80)
  ld(B,K,8)
  cmp A,B
  eq Lregexp_split_done
  ld(B,K,56)
  cmp B,P
  eq Lregexp_step_input
  minus(A,B)
  shrq(A,1)
  mov C,B
  mov B,A
  mov A,C
  invoke(Lregexp_piece)
  invoke(Lregexp_split_push)
  cmp A,0
  eq Lregexp_split_done
  st(P,K,56)
  imm(E,0)
1:
  plus(E,1)
  ld(D,K,32)
  cmp E,D
  hi Lregexp_seek
  keep(E,R)
  shlq(E,4)
  plus(E,K)
  ld(A,E,80)
  ld(B,E,88)
  cmp A,0
  ne 2f
  imm(A,Tag)
  jump 3f
2:
  minus(B,A)
  shrq(B,1)
  invoke(Lregexp_piece)
3:
  invoke(Lregexp_split_push)
  take(E,R)
  cmp A,0
  ne 1b
  jump Lregexp_split_done

Lregexp_split_end:
  ld(A,K,56)
  ld(B,K,8)
  minus(B,A)
  shrq(B,1)
  invoke(Lregexp_piece)
  invoke(Lregexp_split_push)
Lregexp_split_done:
  ld(A,R,8)
  jump Lregexp_return

Lregexp_split_push:
  entry
  ld(B,R,8)
  imm(C,91)
  invoke(Lbinary)
  ld(A,K,72)
  minus(A,1)
  st(A,K,72)
  leave

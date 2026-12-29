// Order values by their text without calls. A record holds a key and the
// offset of its value. The key has the next eight bytes after the common
// prefix of all texts, or the digits of an integer. Its low byte is zero if
// the text ends there, so equal keys are equal texts.
#define SORT_TEXTS   ARRAY_METHOD_SRC   // text of each value, then the result
#define SORT_RECORDS ARRAY_METHOD_EXTRA
#define SORT_MERGED  ARRAY_METHOD_POS   // records after this pass
#define SORT_WIDTH   ARRAY_METHOD_COUNT // bytes in a run
#define SORT_DIGITS  0x80000000000      // a sign and 13 digits leave the low byte free

// Copy 16 bytes from SRC to DST. Clobbers: v0. Preserves flags.
.macro copy_record dst,src
#ifdef __aarch64__
  ldr q0,[\src]
  str q0,[\dst]
#else
  movups xmm0,[\src]
  movups [\dst],xmm0
#endif
.endm

// In: R = frame, ARRAY_METHOD_DEST = values, ARRAY_METHOD_AUX = their bytes,
//     ARRAY_METHOD_ITEM = largest bits of a value
Larray_sort_text:
  ld(A,R,ARRAY_METHOD_OUT)
  untag A
  ld(A,A,ARR_LENGTH)
  shlq(A,3)
  record_cell B,A,KIND_STORAGE
  st(B,R,SORT_TEXTS)
  // The merge reads one key past the end.
  .irp slot,SORT_RECORDS,SORT_MERGED
    ld(A,R,ARRAY_METHOD_AUX)
    shlq(A,1)
    plus(A,16)
    record_cell B,A,KIND_STORAGE
    st(B,R,\slot)
  .endr
  ld(A,R,ARRAY_METHOD_ITEM)
  imm(B,Tag)
  cmp A,B
  hs Lsort_texts
  ld(D,R,ARRAY_METHOD_DEST)
  ld(E,R,ARRAY_METHOD_AUX)
  plus(E,D)
  ld(F,R,SORT_RECORDS)
  imm(G,0)
1:
  // Digits are 2 to 11 and the sign is 1, so the end comes first.
#ifdef __aarch64__
  ldr d0,[D],8
  fcvtzs T,d0
  scvtf d1,T
  fcmp d0,d1
#else
  movsd xmm0,[D]
  add D,8
  cvttsd2si T,xmm0
  cvtsi2sd xmm1,T
  ucomisd xmm0,xmm1
#endif
  ne Lsort_texts
  mov H,T
  imm(A,SORT_DIGITS)
  imm(B,0)
  cmp T,0
  gev 2f
  minus(B,T)
  mov T,B
  imm(B,0)
2:
  cmp T,A
  hs Lsort_texts
#ifdef __aarch64__
  mov A,0xcccccccccccccccc
  add A,A,1
3:
  umulh C,T,A
  lsr C,C,3
  add x9,C,C,lsl 2
  sub T,T,x9,lsl 1
  add T,T,2
  extr B,T,B,4
#else
3:
  imm(A,0xcccccccccccccccd)
  mul T
  shr C,3
  lea A,[C+C*4]
  add A,A
  sub T,A
  add T,2
  shrd B,T,4
#endif
  mov T,C
  jnz(T,3b)
  cmp H,0
  gev 4f
  shrq(B,4)
  imm(A,0x1000000000000000)
  bits(B,A)
4:
  st(B,F,0)
  st(G,F,8)
  plus(F,16)
  plus(G,8)
  cmp D,E
  lo 1b
  jump Lsort_records

Lsort_texts:
  imm(D,0)
1:
  ld(A,R,ARRAY_METHOD_DEST)
  ld(A,A,D)
  imm(B,StrTag)
  xorq(A,B)
  mov B,A
  shrq(B,47)
  jz(B,2f)
  st(D,R,ARRAY_METHOD_I)
  ld(A,R,ARRAY_METHOD_DEST)
  ld(A,A,D)
  invoke(Larray_string)
  ld(D,R,ARRAY_METHOD_I)
2:
  ld(B,R,SORT_TEXTS)
  st(A,B,D)
  plus(D,8)
  ld(E,R,ARRAY_METHOD_AUX)
  cmp D,E
  lo 1b
  // C is the length of the common prefix.
  ld(D,R,SORT_TEXTS)
  plus(E,D)
  ld(B,D,0)
  imm(C,-1)
1:
  ld(A,D,0)
  plus(D,8)
  imm(F,0)
2:
  cmp F,C
  hs 3f
  byte(g,A,F)
  byte(h,B,F)
  cmp G,H
  ne 3f
  jz(G,3f)
  plus(F,1)
  jump 2b
3:
  mov C,F
  cmp D,E
  lo 1b
  ld(D,R,SORT_TEXTS)
  ld(F,R,SORT_RECORDS)
  imm(G,0)
  imm(H,0)
1:
  ld(A,D,0)
  plus(A,C)
  mov B,A
  mask(B,4095)
  cmp B,4088
  hi 7f
  ld(A,A,0)
2:
  // Clear the bytes after the end.
#ifdef __aarch64__
  mov B,0x0101010101010101
  sub B,A,B
  bic B,B,A
  ands B,B,0x8080808080808080
  b.EQ 3f
  sub T,B,1
  eor B,B,T
  and A,A,B,lsr 8
3:
  tst A,0x8080808080808080
  rev B,A
#else
  imm(T,0x0101010101010101)
  mov B,A
  sub B,T
  mov T,A
  not T
  and B,T
  imm(T,0x8080808080808080)
  and B,T
  jz 3f
  lea T,[B-1]
  xor B,T
  shr B,8
  and A,B
  imm(T,0x8080808080808080)
3:
  mov B,A
  bswap B
  test A,T
#endif
  eq 6f
  // Encoded NUL and supplementary characters do not have the order of
  // their bytes.
4:
  mov T,A
  mask(T,255)
  cmp T,192
  eq 5f
  cmp T,240
  lo 51f
5:
  imm(H,1)
51:
  shrq(A,8)
  jnz(A,4b)
6:
  st(B,F,0)
  st(G,F,8)
  plus(F,16)
  plus(G,8)
  plus(D,8)
  cmp D,E
  lo 1b
  jz(H,Lsort_records)
  // Compare whole texts then.
  imm(A,-1)
1:
  minus(F,16)
  st(A,F,0)
  minus(G,8)
  jnz(G,1b)
  jump Lsort_records
7:
  // This key could cross a page.
  keep(D,D)
  imm(B,0)
  imm(T,8)
1:
  byte(d,A,0)
  bits(B,D)
#ifdef __aarch64__
  ror B,B,8
#else
  ror B,8
#endif
  jz(D,8f)
  plus(A,1)
8:
  minus(T,1)
  jnz(T,1b)
  mov A,B
  take(D,B)
  jump 2b

Lsort_records:
  imm(B,16)
Lsort_text_pass:
  ld(E,R,ARRAY_METHOD_AUX)
  shlq(E,1)
  cmp B,E
  hs Lsort_text_end
  st(B,R,SORT_WIDTH)
  ld(A,R,SORT_RECORDS)
  plus(E,A)
  st(E,R,ARRAY_METHOD_STOP)
  ld(F,R,SORT_MERGED)
1:
  // Merge A to B and C to D into F, G and H are the next keys.
  ld(E,R,SORT_WIDTH)
  ld(T,R,ARRAY_METHOD_STOP)
  mov B,A
  plus(B,E)
  cmp B,T
  ls 2f
  mov B,T
2:
  mov C,B
  mov D,B
  plus(D,E)
  cmp D,T
  ls 2f
  mov D,T
2:
  cmp C,D
  hs 6f
  ld(G,B,-16)
  ld(H,C,0)
  cmp G,H
  lo 6f
  ld(G,A,0)
3:
  cmp G,H
  eq 8f
4:
#ifdef __aarch64__
  ldr x9,[A,16]
  ldr x10,[C,16]
  csel E,C,A,HI
  ldr q0,[E]
  str q0,[F],16
  csel G,G,x9,HI
  csel H,x10,H,HI
  cset T,HI
  add C,C,T,lsl 4
  add A,A,16
  sub A,A,T,lsl 4
  cmp A,B
  ccmp C,D,2,LO
#else
  mov E,A
  cmova E,C
  copy_record F,E
  cmovbe G,[A+16]
  cmova H,[C+16]
  mov T,0
  seta dil
  shl T,4
  add C,T
  add A,16
  sub A,T
  add F,16
  cmp A,B
  jae 6f
  cmp C,D
#endif
  lo 3b
  jump 6f
5:
  copy_record F,A
  plus(A,16)
  plus(F,16)
6:
  cmp A,B
  lo 5b
  mov A,C
  mov B,D
  mov C,D
  cmp A,B
  lo 5b
  ld(E,R,ARRAY_METHOD_STOP)
  cmp A,E
  lo 1b
  ld(A,R,SORT_RECORDS)
  ld(B,R,SORT_MERGED)
  st(A,R,SORT_MERGED)
  st(B,R,SORT_RECORDS)
  ld(B,R,SORT_WIDTH)
  shlq(B,1)
  jump Lsort_text_pass
8:
  // Equal keys. The left one wins if the texts are equal too.
  mov E,G
  mask(E,255)
  cmp E,0
  eq 4b
  keep(A,B)
  keep(C,D)
  keep(F,G)
  ld(E,R,SORT_TEXTS)
  imm(T,StrTag)
  ld(B,A,8)
  ld(B,B,E)
  bits(B,T)
  ld(A,C,8)
  ld(A,A,E)
  bits(A,T)
  invoke(Lstring_compare)
  mov E,A
  plus(E,1)
  take(F,G)
  take(C,D)
  take(A,B)
  mov H,G
  cmp E,1
  jump 4b

Lsort_text_end:
  ld(A,R,SORT_RECORDS)
  plus(E,A)
  ld(B,R,SORT_TEXTS)
  ld(D,R,ARRAY_METHOD_DEST)
  st(B,R,ARRAY_METHOD_DEST)
1:
  ld(F,A,8)
  ld(F,D,F)
  st(F,B,0)
  plus(A,16)
  plus(B,8)
  cmp A,E
  lo 1b
  jump Larray_sort_end

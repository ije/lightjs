// Dense arrays have a length, capacity and pointer to the current element buffer.
Lnew_array:
  imm(A,0)
  jump Lmake_array
#ifdef __aarch64__
// UTF-16 units per UTF-8 byte, indexed by its high nibble.
Lunit_weights:
  .byte 1,1,1,1,1,1,1,1,0,0,0,0,1,1,1,2
Lunit_lanes:
  .byte 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15
#endif
.macro length_row source,row
  mov \row,\source
  shrq(\row,7)
  xorq(\row,\source)
  mask(\row,0x1f0)
  plus(\row,S)
.endm
// In: A = receiver
// Out: A = its length property
// Clobbers: B, C, D, E
// Preserves: F, G, H, T, P, K, J, S
// Frame: branch here with an entry frame open. The exit restores R.
Lget_length:
#ifdef __aarch64__
  mov B,StrTag
  eor B,A,B
  tst B,0xffff000000000000
  ne Llength_array
  take(R,x30)
Lstring_length:
  rope_test A,C
  eq Lrope_length
  ldr C,[S,UNITS_SOURCE]
  cmp A,C
  ne 3f
  ldr A,[S,UNITS_COUNT]
  b Lstring_count
3:
  ldr C,[S,LENGTH_SOURCE]
  cmp A,C
  ne 3f
  ldr A,[S,LENGTH_UNITS]
  b Lstring_count
3:
  mov E,A
#else
  ld(B,S,UNITS_SOURCE)
  cmp A,B
  ne 3f
  ld(A,S,UNITS_COUNT)
  jump Llength_number
3:
  ld(B,S,LENGTH_SOURCE)
  cmp A,B
  ne 3f
  ld(A,S,LENGTH_UNITS)
  jump Llength_number
3:
  imm(B,ErrorTag)
  cmp A,B
  hs Lthrow_read_length
  imm(B,StrTag)
  cmp A,B
  lo Lthrow_read_length
  imm(B,ArrTag)
  cmp A,B
  hs Llength_array
  if_rope A,Lrope_length
  mov E,A
  untag A
  mov B,A
#endif
  length_row E,C
  ld(D,C,STRING_LENGTHS)
  cmp D,E
  ne 3f
  ld(A,C,STRING_LENGTHS+8)
  jump Llength_cached
3:
  imm(A,0)
Llength_scan:
  // Find the first zero or non-ASCII byte without crossing a page.
#ifdef __aarch64__
  and C,B,4095
  cmp C,4080
  hi Llength_byte
  ldr q0,[B]
  cmle v1.16b,v0.16b,0
  shrn v1.8b,v1.8h,4
  fmov C,d1
  cbnz C,6f
#else
  mov edx,esi
  and edx,4095
  cmp edx,4080
  ja Llength_byte
  movdqu xmm0,[B]
  pxor xmm1,xmm1
  pcmpeqb xmm1,xmm0
  por xmm1,xmm0
  pmovmskb edx,xmm1
  test edx,edx
  jnz 6f
#endif
  plus(B,16)
  plus(A,16)
  jump Llength_scan
6:
#ifdef __aarch64__
  rbit C,C
  clz C,C
  lsr C,C,2
  ldrb wd,[B,C]
  cbnz D,7f
  add A,A,C
  b Llength_done
7:
  ldr q2,Lunit_weights
7:
  cmeq v1.16b,v0.16b,0
  ushr v0.16b,v0.16b,4
  shrn v1.8b,v1.8h,4
  tbl v0.16b,{v2.16b},v0.16b
  fmov C,d1
  cbnz C,8f
  addv b0,v0.16b
  umov wc,v0.b[0]
  add A,A,C
  add B,B,16
  and C,B,4095
  cmp C,4080
  hi Llength_byte
  ldr q0,[B]
  b 7b
8:
  // Exclude the terminator and any bytes after it.
  rbit C,C
  clz C,C
  lsr C,C,2
  ldr q2,Lunit_lanes
  dup v1.16b,wc
  cmhi v1.16b,v1.16b,v2.16b
  and v0.16b,v0.16b,v1.16b
  addv b0,v0.16b
  umov wc,v0.b[0]
  add A,A,C
  b Llength_done
#else
  bsf edx,edx
  plus(A,C)
  plus(B,C)
#endif
Llength_byte:
  byte(c,B,0)
  cmp C,0
#ifdef __aarch64__
  ne 6f
Llength_done:
  cmp A,32
  hs Llength_store
Lstring_count:
  ucvtf d0,A
  fmov A,d0
  ret
6:
#else
  ne 6f
  cmp A,32
  lo Llength_number
  jump Llength_store
6:
#endif
  plus(B,1)
  cmp C,128
  lo 4f
  cmp C,192
  lo Llength_byte
  cmp C,240
  lo 4f
  plus(A,1)
4:
  plus(A,1)
  jump Llength_scan
Llength_array:
#ifdef __aarch64__
  mov B,ArrTag
  eor B,A,B
  tst B,0xffff000000000000
  ne Lthrow_read_length
#endif
  untag A
  array_length A,A,C
  jump Llength_number
// Only immutable pool allocations survive a rewind of the linear heap.
Llength_store:
  mov B,E
  untag B
  ld(C,S,POOL_START)
  cmp B,C
  lo Llength_cached
  ld(C,S,POOL_FRESH)
  cmp B,C
  hs Llength_cached
  ld(C,S,APPEND_OPEN)
  cmp C,E
  eq Llength_cached
  length_row E,C
  st(E,C,STRING_LENGTHS)
  st(A,C,STRING_LENGTHS+8)
Llength_cached:
  st(E,S,LENGTH_SOURCE)
  st(A,S,LENGTH_UNITS)
#ifdef __aarch64__
  b Lstring_count
#else
  jump Llength_number
#endif
Lrope_length:
  rope_node A
  ld(A,A,STR_COUNTS)
  shlq(A,3)
  shrq(A,35)
#ifdef __aarch64__
  b Lstring_count
#endif
Llength_number:
#ifdef __aarch64__
  ucvtf d0,A
#else
  cvtsi2sd xmm0,A
#endif
  jump Lfloat_result

// Convert between integer, double and tagged element arrays.

#ifdef __aarch64__
// In: x16 = array. Out: dst = its row in SCAN_TIMES
.macro scan_row dst
  ubfx \dst,x16,6,2
  add \dst,S,\dst,lsl 4
  add \dst,\dst,SCAN_TIMES&0xf000
  add \dst,\dst,SCAN_TIMES&0xfff
.endm
// In: x16 array, x14 its length. Branch to miss if the last scan was too
// recent. Clobbers x12, x15, x17 and flags.
.macro scan_budget miss
  cmp x14,SCAN_TIMED_MIN
  b.LO 992f
  scan_row x12
  ldr x15,[x12,8]
  mrs x17,cntvct_el0
  subs x17,x17,x15
  b.LT \miss
  ldr x15,[x12]
  cmp x15,x16
  b.NE 991f
  mrs x15,cntfrq_el0
  mul x15,x15,x14
  cmp x17,x15,lsr 31
  b.LO \miss
991:
  mrs x15,cntvct_el0
  stp x16,x15,[x12]
992:
.endm
// x16 is a dense array. Keep the data address and stride stable. Check
// every slot before changing the representation. Return EQ on success.
Larray_ints:
  tst x17,SHARED_ELEMENTS
  b.NE 4f
  ldp x13,x14,[x16,ARR_ELEMENTS]
  cmp x14,0
  b.NE 4f
  ldr x14,[x16,ARR_LENGTH]
  cbz x14,2f
  scan_budget 4f
1:
  ldr x15,[x13],8
  fmov d31,x15
  fcvtzs w17,d31
  scvtf d31,w17
  fmov x17,d31
  cmp x15,x17
  b.NE 4f
  subs x14,x14,1
  b.NE 1b
  ldr x14,[x16,ARR_LENGTH]
  mov w15,Tag>>32
  add w15,w15,(IntTag-Tag)>>32
1:
  ldr d31,[x13,-8]!
  fcvtzs w17,d31
  stp w17,w15,[x13]
  subs x14,x14,1
  b.NE 1b
2:
  ldr x17,[x16,ARR_CAPACITY]
  bic x17,x17,DOUBLE_ELEMENTS
  orr x17,x17,INT_ELEMENTS
  str x17,[x16,ARR_CAPACITY]
4:
  ret

Larray_doubles:
  ldp x13,x14,[x16,ARR_ELEMENTS]
  cmp x14,0
  b.NE 4f
  mov x15,DOUBLE_ELEMENTS
  tbnz x17,30,2f
  ldr x14,[x16,ARR_LENGTH]
  cbz x14,3f
  scan_budget 4f
  ldr x17,[x16,ARR_CAPACITY]
  mov x15,DOUBLE_ELEMENTS
  // Only the top halfword distinguishes tagged values from numbers.
  cmp x14,8
  b.LO 1f
6:
  ld4 {v26.8h-v29.8h},[x13],64
  umaxv h29,v29.8h
  umov w12,v29.h[0]
  cmp JS_TAG,x12,lsl 48
  b.LS 5f
  subs x14,x14,8
  b.EQ 3f
  cmp x14,8
  b.HS 6b
1:
  ldr x12,[x13],8
  cmp x12,JS_TAG
  b.HS 5f
  subs x14,x14,1
  b.NE 1b
  b 3f
5:
  cmp x12,0
4:
  ret
Larray_tagged:
  tbnz x17,32,Larray_private
  mov x15,0
  tbz x17,30,3f
2:
  ldr x13,[x16,ARR_ELEMENTS]
  ldr x14,[x16,ARR_LENGTH]
  cbz x14,3f
  mrs x17,cntvct_el0
  stp x17,x15,[sp,-16]!
1:
  ldr w17,[x13]
  scvtf d31,w17
  str d31,[x13],8
  subs x14,x14,1
  b.NE 1b
  ldp x17,x15,[sp],16
  ldr x14,[x16,ARR_LENGTH]
  cmp x14,SCAN_TIMED_MIN
  b.LO 1f
  scan_row x13
  mrs x14,cntvct_el0
  sub x17,x14,x17
  add x14,x14,x17,lsl SCAN_HOLD
  ldr x17,[x13,8]
  cmp x14,x17
  csel x14,x14,x17,GT
  stp x16,x14,[x13]
1:
  ldr x17,[x16,ARR_CAPACITY]
3:
  bic x17,x17,ELEMENT_KIND
  orr x17,x17,x15
  str x17,[x16,ARR_CAPACITY]
  ret

// Materialize the literal before any slot can change. A truncation
// can have reduced the length since the shared array was created.
Larray_private:
  stp x12,x30,[sp,-64]!
  stp C,x16,[sp,16]
  stp x9,x10,[sp,32]
  str x11,[sp,48]
  and C,x17,SEALED_FLAG-1
  lsl C,C,3
  allocate KIND_STORAGE
  mov x15,C
  ldr x11,[sp,48]
  ldp x9,x10,[sp,32]
  ldp C,x16,[sp,16]
  ldp x12,x30,[sp],64
  ldp x13,x17,[x16,ARR_LENGTH]
  ldr x14,[x16,ARR_ELEMENTS]
  bic x17,x17,SHARED_ELEMENTS+ELEMENT_KIND
  stp x17,x15,[x16,ARR_CAPACITY]
  cbz x13,2f
1:
  ldr x17,[x14],8
  str x17,[x15],8
  subs x13,x13,1
  b.NE 1b
2:
  ret

Lclone_array:
  ldr E,[A,8]
  array_bytes B,E
  cmp B,1008
  hi 4f
  reserve_cell 4f,KIND_OBJECT
5:
  mov D,E
  inline_elements E,C,D
  stp D,D,[C,ARR_LENGTH]
  stp E,xzr,[C,ARR_ELEMENTS]
  add A,A,16
  copy_elements A,E
  orr A,ARRAY_TAG,C
  ret
4:
  ldr D,[S,HEAP]
  add D,D,7
  and D,D,-8
  str D,[S,HEAP]
  keep(A,x30)
  reserve KIND_OBJECT
  take(A,x30)
  ldr E,[A,8]
  b 5b
#else
// A is a local dense array. The optimizer checks the whole buffer
// before packing any elements and resumes baseline on a failed scan.
// A failed scan leaves its index in a row picked by the address. The next
// scan starts there, so a loop over a mixed array fails at once. Any index is
// safe, because the slot is read again.
.macro array_hint miss
  mov D,A
  shr D,4
  and D,SCAN_HINT_COUNT-1
  mov dh,[S+D*4+SCAN_HINTS]
  cmp H,[A+ARR_LENGTH]
  jae \miss
.endm
// In: C = array. Out: H + SCAN_TIMES = its row
.macro scan_row
  mov H,C
  shr H,2
  and H,48
  add H,S
.endm
// In: A array, D its length. Jump to miss if the last scan was too recent.
// Clobbers H and flags.
.macro scan_budget miss
  cmp D,SCAN_TIMED_MIN
  jb 992f
  push A
  push C
  mark_ticks A
  mov C,[SP+8]
  scan_row
  cmp A,[H+SCAN_TIMES+8]
  jl 993f
  cmp C,[H+SCAN_TIMES]
  mov [H+SCAN_TIMES],C
  jne 991f
  mov C,A
  sub C,[H+SCAN_TIMES+8]
  cmp C,D
  jb 993f
991:
  mov [H+SCAN_TIMES+8],A
  pop C
  pop A
  jmp 992f
993:
  pop C
  pop A
  jmp \miss
992:
.endm
Larray_ints:
  test dword ptr [A+ARR_CAPACITY],INT_ELEMENTS
  jnz Larray_numeric
  mov B,[A+ARR_ELEMENTS]
  array_hint 4f
  cvttsd2si dd,qword ptr [B+H*8]
  cvtsi2sd xmm0,dd
  movq D,xmm0
  cmp D,[B+H*8]
  jne Larray_not_numeric
4:
  mov D,[A+ARR_LENGTH]
  test D,D
  jz 3f
  scan_budget Larray_not_numeric
1:
  cvttsd2si dh,qword ptr [B+D*8-8]
  cvtsi2sd xmm0,dh
  movq H,xmm0
  cmp H,[B+D*8-8]
  jne Larray_mixed
  dec D
  jnz 1b
  mov D,[A+ARR_LENGTH]
2:
  cvttsd2si dh,qword ptr [B+D*8-8]
  mov [B+D*8-8],dh
  mov dword ptr [B+D*8-4],IntTag>>32
  dec D
  jnz 2b
3:
  and dword ptr [A+ARR_CAPACITY],~DOUBLE_ELEMENTS
  or dword ptr [A+ARR_CAPACITY],INT_ELEMENTS
Larray_numeric:
  xor ecx,ecx
  ret
Larray_mixed:
  dec D
  mov H,A
  shr H,4
  and H,SCAN_HINT_COUNT-1
  mov [S+H*4+SCAN_HINTS],dd
Larray_not_numeric:
  test A,A
  ret

Larray_doubles:
  test dword ptr [A+ARR_CAPACITY],DOUBLE_ELEMENTS
  jnz Larray_numeric
  test dword ptr [A+ARR_CAPACITY],INT_ELEMENTS
  jnz Larray_unpack
  mov B,[A+ARR_ELEMENTS]
  array_hint 4f
  cmp [B+H*8],T
  jae Larray_not_numeric
4:
  mov D,[A+ARR_LENGTH]
  test D,D
  jz 3f
  scan_budget Larray_not_numeric
1:
  cmp [B+D*8-8],T
  jae Larray_mixed
  dec D
  jnz 1b
3:
  or dword ptr [A+ARR_CAPACITY],DOUBLE_ELEMENTS
  cmp A,A
  ret

// Turn the packed integers of raw array A into doubles.
// Out: ZF = 1. Preserves the other registers except xmm15.
Larray_unpack:
  keep(B,D)
  keep(C,H)
  mov D,A
  mark_ticks A
  push A
  mov A,D
  mov B,[A+ARR_ELEMENTS]
  mov D,[A+ARR_LENGTH]
  test D,D
  jz 2f
1:
  cvtsi2sd xmm15,dword ptr [B+D*8-8]
  movsd qword ptr [B+D*8-8],xmm15
  dec D
  jnz 1b
2:
  pop B
  cmp qword ptr [A+ARR_LENGTH],SCAN_TIMED_MIN
  jb 3f
  push A
  mark_ticks A
  mov D,A
  sub D,B
  shl D,SCAN_HOLD
  add D,A
  pop A
  mov C,A
  scan_row
  mov [H+SCAN_TIMES],A
  cmp D,[H+SCAN_TIMES+8]
  jl 3f
  mov [H+SCAN_TIMES+8],D
3:
  take(C,H)
  take(B,D)
  and dword ptr [A+ARR_CAPACITY],~INT_ELEMENTS
  or dword ptr [A+ARR_CAPACITY],DOUBLE_ELEMENTS
  cmp A,A
  ret

Lclone_array:
  mov B,[A+8]
  array_bytes B,B
  cmp B,1008
  ja 1f
  reserve_cell 1f,KIND_OBJECT
2:
  mov D,[A+8]
  mov [C+ARR_LENGTH],D
  mov [C+ARR_CAPACITY],D
  inline_elements T,C,D
  mov [C+ARR_ELEMENTS],T
  mov qword ptr [C+ARR_BACKING],0
  lea B,[A+16]
  rep movsq
  mov A,ArrTag
  or A,C
  ret
1:
  mov C,B
  push A
  allocate KIND_OBJECT
  pop A
  jmp 2b
#endif

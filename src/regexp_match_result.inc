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
  eq Lthrow_type_error
  st(A,B,16)
1:
  ret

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
  sub D,B,1
  cmp D,30
  ccmp F,0,4,LS
  eq 1f
  ldr D,[K]
  sub A,A,D
  add E,F,A,lsr 1
  sub D,E,S
  cmp D,SCRIPT_SIZE
  hs 2f
  ldr D,[S,HEAP]
  ldr C,[S,POOL_AT]
  cmp D,C
  lo 2f
  mov H,B
  mov B,32
  bl Lreserve
  ldp q0,q1,[E]
  stp q0,q1,[C]
  strb wzr,[C,H]
  mov A,StrTag
  orr A,A,C
  b 3f
2:
  ldr A,[K,80]
1:
#endif
  invoke(Lstring_capture)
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
  jump Lregexp_attempt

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
  invoke(Lstring_capture)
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
// Pack short ASCII captures in one allocation. Keep them separate from
// the mutable result array so retaining a string cannot pin its elements.
Lregexp_ascii_spans:
  ldp F,H,[K]
  add E,K,80
  add T,E,D,lsl 4
  // If even the longest possible captures fit in the open run, copy
  // once and commit the exact size after writing the last string.
  sub B,H,F
  lsr B,B,1
  add B,B,1
  mul B,B,D
  cmp B,32
  mov A,32
  csel B,B,A,HS
  ldr x14,[S,POOL_TOP]
  ldr C,[S,POOL_END]
  add A,x14,B
  cmp B,1008
  ccmp A,C,2,LS
  mov D,x14
  ls Lregexp_copy_spans
  mov B,0
1:
  ldp A,C,[E],16
  cmp A,F
  ccmp C,H,0,EQ
  eq 2f
  subs C,C,A
  eq 2f
  add B,B,C,lsr 1
  add B,B,1
2:
  cmp E,T
  lo 1b
  cmp B,4096
  hi Lregexp_slow_spans
  cbz B,1f
  cmp B,32
  mov D,32
  csel B,B,D,HS
  bl Lreserve
1:
  mov x14,0
  mov D,C
Lregexp_copy_spans:
  ldr x9,[sp,8]
  add x10,K,80
  mov x11,StrTag
2:
  ldp A,B,[x10],16
  cbz A,6f
  cmp A,F
  ccmp B,H,0,EQ
  eq 7f
  sub B,B,A
  cbz B,8f
  sub A,A,F
  add C,G,A,lsr 1
  orr A,D,x11
  lsr B,B,1
  // Overlap the first and last word to avoid a scalar tail.
  cmp B,8
  lo 4f
3:
  cmp B,16
  ls 3f
  ldr x12,[C],8
  str x12,[D],8
  sub B,B,8
  b 3b
3:
  sub B,B,8
  ldr x12,[C]
  ldr x13,[C,B]
  str x12,[D]
  str x13,[D,B]
  add D,D,B
  add D,D,8
  b 5f
4:
  tbz B,2,4f
  ldr w12,[C],4
  str w12,[D],4
4:
  tbz B,1,4f
  ldrh w12,[C],2
  strh w12,[D],2
4:
  tbz B,0,5f
  ldrb w12,[C]
  strb w12,[D],1
5:
  strb wzr,[D],1
  b 9f
6:
  mov A,JS_TAG
  b 9f
7:
  ldr A,[K,48]
  b 9f
8:
  adr A,Lempty
  orr A,A,x11
9:
  str A,[x9],8
  cmp x10,T
  lo 2b
  str x9,[sp,8]
  cbz x14,Lregexp_capture_done
  cmp x14,D
  eq Lregexp_capture_done
  add D,D,7
  and D,D,-8
  add A,x14,32
  cmp D,A
  csel D,D,A,HS
  str D,[S,POOL_TOP]
  sub B,D,x14
  lsr B,B,3
  ldr C,[S,POOL_TAG_BASE]
  add C,C,x14,lsr 3
  strb wb,[C]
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
  invoke(Lstring_capture)
  invoke(Lregexp_split_push)
  cmp A,0
  eq Lregexp_split_done
  st(P,K,56)
  imm(E,0)
1:
  plus(E,1)
  ld(D,K,32)
  cmp E,D
  hi Lregexp_attempt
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
  invoke(Lstring_capture)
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
  invoke(Lstring_capture)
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

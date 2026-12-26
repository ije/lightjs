// Split and balance durations.

// Split an exact binary64 integer into seconds and the remaining
// units. Divide the significand before shifting to avoid overflow.
Lduration_split:
  imm(F,1)
  cmp A,0
  negv 1f
  jump 2f
1:
  imm(F,-1)
  imm(B,0)
  minus(B,A)
  mov A,B
2:
  imm(B,0x20000000000000)
  cmp A,B
  lo 4f
  cmp A,H
  hs Lthrow_temporal_range
  mov B,A
  shrq(B,52)
  minus(B,1075)
  shlq(A,12)
  shrq(A,12)
  imm(T,0x10000000000000)
  bits(A,T)
#ifdef __aarch64__
  udiv T,A,D
  msub C,T,D,A
  lsl H,T,B
  lsl A,C,B
#else
  xor C,C
  div D
  xchg B,D
  shl A,cl
  shl C,cl
  mov H,A
  mov A,C
  mov D,B
#endif
  jump 5f
4:
  imm(H,0)
5:
#ifdef __aarch64__
  udiv T,A,D
  msub C,T,D,A
  mov A,T
#else
  xor C,C
  div D
#endif
  plus(A,H)
  product A,F
  product C,F
  ret

// Cache the exact subsecond sum separately from the original fields.
Lduration_fraction:
  ld(A,R,88)
  ld(C,R,96)
  bits(A,C)
  ld(C,R,104)
  bits(A,C)
  jnz(A,1f)
  st(A,R,120)
  st(A,R,128)
  ret
1:
  entry
  literal 0x451dcd6500000000
  mov H,A
  ld(A,R,104)
  calendar_const D,1000000000
  invoke(Lduration_split)
  mov E,A
  mov G,C
  literal 0x447e848000000000
  mov H,A
  ld(A,R,96)
  calendar_const D,1000000
  invoke(Lduration_split)
  plus(E,A)
  calendar_mul C,1000
  plus(G,C)
  literal 0x43df400000000000
  mov H,A
  ld(A,R,88)
  imm(D,1000)
  invoke(Lduration_split)
  plus(E,A)
  calendar_mul C,1000000
  plus(G,C)
  mov A,G
  calendar_div 1000000000
  plus(A,E)
  st(A,R,120)
  st(C,R,128)
  leave

Lduration_seconds:
  ld(E,H,120)
  ld(G,H,128)
  literal 104249991375
  mov F,A
  ld(A,H,56)
  plus(A,F)
  shlq(F,1)
  cmp A,F
  hi Lthrow_temporal_range
  ld(A,H,56)
  calendar_mul A,24
  ld(B,H,64)
  plus(A,B)
  mov F,A
  literal 2501999792983
  mov B,A
  plus(A,F)
  shlq(B,1)
  cmp A,B
  hi Lthrow_temporal_range
  mov A,F
  calendar_mul A,60
  ld(B,H,72)
  plus(A,B)
  mov F,A
  literal 150119987579016
  mov B,A
  plus(A,F)
  shlq(B,1)
  cmp A,B
  hi Lthrow_temporal_range
  mov A,F
  calendar_mul A,60
  ld(B,H,80)
  plus(A,B)
  plus(A,E)
  mov E,A
  imm(B,0x1fffffffffffff)
  plus(A,B)
  shlq(B,1)
  cmp A,B
  hi Lthrow_temporal_range
  mov A,E
  ret

Lduration_add:
  mov D,R
  imm(E,0)
1:
  ld(B,D,32)
  mov C,H
  plus(C,E)
  ld(C,C,32)
  bits(B,C)
  cmp B,0
  ne 2f
  plus(D,8)
  plus(E,8)
  cmp E,72
  lo 1b
2:
  cmp E,24
  lo Lthrow_temporal_range
  keep(H,E)
  mov H,R
  invoke(Lduration_seconds)
  ld(H,SP,0)
  keep(A,G)
  invoke(Lduration_seconds)
  take(B,C)
  plus(G,C)
  plus(A,B)
  mov B,A
  mov A,G
  calendar_div 1000000000
  plus(A,B)
  mov B,C
  take(D,H)
  jump Lduration_balance

// A is whole seconds, B is the fractional nanoseconds. H is the byte
// offset of the largest unit relative to the first duration field.
Lduration_balance:
  cmp A,0
  eq 3f
  negv 1f
  cmp B,0
  negv 2f
  jump 3f
1:
  cmp B,0
  eq 3f
  negv 3f
  plus(A,1)
  calendar_const D,1000000000
  minus(B,D)
  jump 3f
2:
  minus(A,1)
  calendar_const D,1000000000
  plus(B,D)
3:
  keep(A,B)
  keep(H,H)
  imm(C,TmDuration)
  invoke(Ltemporal_new)
  mov R,C
  take(H,F)
  take(B,A)
  cmp H,56
  lo 2f
  mov G,A
  cmp H,72
  eq 3f
  calendar_div 1000
  st(C,R,104)
  cmp H,64
  eq 4f
  calendar_div 1000
  st(C,R,96)
  calendar_mul A,1000000
  mov G,A
  jump 3f
4:
  calendar_mul A,1000
  mov G,A
3:
  keep(H,H)
  mov A,B
  addr(C,Ltemporal_unit_ns)
  plus(C,H)
  ld(H,C,0)
  invoke(Lduration_unit_value)
  take(H,B)
  plus(H,R)
  st(A,H,32)
  jump Lduration_validate
2:
  calendar_div 1000
  st(C,R,104)
  calendar_div 1000
  st(C,R,96)
1:
  st(A,R,88)
  mov A,B
  cmp H,48
  hs 4f
  calendar_div 60
  st(C,R,80)
  cmp H,40
  hs 4f
  calendar_div 60
  st(C,R,72)
  cmp H,32
  hs 4f
  calendar_div 24
  st(C,R,64)
  cmp H,16
  ne 1f
  calendar_div 7
  st(C,R,56)
  jump 4f
1:
  imm(H,24)
4:
  plus(H,R)
  st(A,H,32)
  jump Lduration_validate

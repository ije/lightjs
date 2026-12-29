// Values are binary64 or a negative quiet NaN with a 48-bit payload.
// In: A = value
// Out: A = 1 if truthy, else 0
// Clobbers: B, T
// Preserves: C, D, E, F, G, H, P, K, J, S, R
Lis_truthy:
  imm(B,Tag)
  cmp A,B
  hs 1f
  shlq(A,1)
  cmp A,0
  eq 3f
  imm(B,0xffe0000000000000)
  cmp A,B
  hi 3f
  jump 2f
1:
  plus(B,3)
  cmp A,B
  lo 3f
  imm(B,StrTag)
  cmp A,B
  hs 1f
  big_test A,B
  ne 2f
  cell_ptr A
  ld(B,A,8)
  ld(A,A,0)
  bits(A,B)
  cmp A,0
  eq 3f
  jump 2f
1:
  imm(B,ArrTag)
  cmp A,B
  lo 4f
  imm(B,ObjTag)
  cmp A,B
  lo 2f
  imm(B,BoxTag)
  cmp A,B
  hs 2f
  untag A
  ld(B,A,8)
  cmp B,HostDDA
  eq 3f
  jump 2f
4:
  if_rope A,2f
  untag A
  byte(a,A,0)
  cmp A,0
  eq 3f
2:
  imm(A,1)
  ret
3:
  imm(A,0)
  ret

  js_text Lnative_source,"function () { [native code] }"
.p2align 2
// In: A = value
// Out: A = raw NUL-terminated text without a tag
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lto_text:
  imm(B,FnTag)
  cmp A,B
  lo 1f
  entry
  untag A
  ld(A,A,8)
  addr(B,Lproxy_marker)
  cmp A,B
  eq 8f
  mov B,S
  plus(B,REVOKER)
  cmp A,B
  eq 8f
  ld(C,A,FLAGS)
  mask(C,BOUND)
  cmp C,0
  eq 7f
8:
  addr(A,Lnative_source)
  leave
7:
  ld(C,A,FN_SIZE)
  cmp C,0
  eq 8b
  ld(B,A,FN_START)
  imm(D,StrTag)
  cmp B,D
  lo 2f
  untag B
  jump 3f
2:
  ld(D,S,SOURCE_COPY)
  plus(B,D)
3:
  ld(A,S,HEAP)
  mov D,A
  plus(D,C)
  mov E,S
  plus(E,SCRIPT_SIZE)
  cmp D,E
  hs Lthrow_limit
  imm(E,0)
  put(e,D,0)
  plus(D,1)
  st(D,S,HEAP)
  system(memcpy)
  // The linear heap is never collected. Hand the copy to the pool.
  invoke(Lpool_string)
  leave
1:
  imm(B,BoxTag)
  cmp A,B
  lo 1f
  untag A
  ld(A,A,BOX_VALUE)
1:
  imm(B,Tag)
  cmp A,B
  lo Lprimitive_text
  imm(C,StrTag)
  cmp A,C
  hs 1f
  big_test A,C
  eq Lbigint_text
  entry
  invoke(Lcallable)
  ne 7f
  // Use the intrinsic name even after the public name property changes.
  mov C,A
  invoke(Lnative_object)
  untag C
  ld(A,C,48)
  cmp A,0
  eq 8b
  addr(R,Lnative_source)
  ld(B,S,HEAP)
  mov D,B
  plus(D,9)
  mov C,S
  plus(C,SCRIPT_SIZE)
  cmp D,C
  hs Lthrow_limit
  ld(E,R,0)
  st(E,B,0)
  imm(E,32)
  put(e,B,8)
  plus(R,9)
  invoke(Lconcat_copy)
  st(D,S,HEAP)
  mov A,B
  invoke(Lpool_string)
  leave
7:
  invoke(Lis_symbol)
  ne 8f
  invoke(Lsymbol_string)
  untag A
  leave
8:
  minus(A,B)
  addr(B,Lundefined)
  cmp A,0
  eq 2f
  addr(B,Lnull)
  cmp A,1
  eq 2f
  addr(B,Lfalse)
  cmp A,2
  eq 2f
  addr(B,Ltrue)
2:
  mov A,B
  leave
1:
  imm(B,ObjTag)
  cmp A,B
  lo 2f
  untag A
  ld(B,A,8)
  cmp B,FnPrototype
  ne 1f
  addr(A,Lnative_source)
  ret
1:
  cmp B,DateCtor
  ne 1f
  entry
  ld(A,A,32)
  imm(B,DateLocalString)
  invoke(Ldate_local_text)
  untag A
  leave
1:
  addr(A,Lobject_text)
  ret
2:
  imm(B,ErrorTag)
  cmp A,B
  lo 4f
  untag A
  ld(A,A,8)
  ret
4:
  imm(B,ArrTag)
  cmp A,B
  hs Larray_to_text
  if_rope A,Lflatten_text
3:
  untag A
  ret
Lflatten_text:
  entry
  invoke(Lflatten)
  untag A
  leave
// Flatten a rope in B. Keep the other registers.
// In: B = tagged string or rope
// Out: B = flat string
// Clobbers: none
// Preserves: A, C, D, E, F, G, H, T, P, K, J, S, R
Lflatten_b:
  entry
  mov R,A
  mov A,B
  invoke(Lflatten)
  mov B,A
  mov A,R
  leave
// Like Lto_text for a primitive, but the collector can free the digits.
// In: A = primitive other than a symbol
// Out: A = raw text
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lprimitive_text:
  imm(B,Tag)
  cmp A,B
  hs Lto_text
  entry
  invoke(Lformat_number)
  invoke(Lpool_string)
  leave

// In: A = binary64
// Out: A = raw decimal text on the linear heap
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lformat_number:
  entry
  mov B,A
  ld(R,S,HEAP)
  mov A,R
  plus(A,48)
  mov C,S
  plus(C,SCRIPT_SIZE)
  cmp A,C
  hi Lthrow_limit
  mov A,R
  invoke(Lwrite_number)
  st(A,S,HEAP)
  mov A,R
  leave

// In: A = value
// Out: A = number; symbols and BigInts throw
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lto_number:
  imm(B,ArrTag)
  cmp A,B
  hs 2f
  imm(C,Tag)
  xorq(C,A)
  cmp C,HostLast
  hi 1f
  cmp C,Error
  lo 1f
  entry
  invoke(Lcallable)
  ne Lthrow_value_callback
  jump 3f
2:
  entry
3:
  imm(B,1)
  invoke(Lto_primitive)
  invoke(Lto_number)
  leave
1:
  imm(B,Tag)
  cmp A,B
  lo 3f
  imm(C,StrTag)
  cmp A,C
  hs 4f
  minus(A,B)
  cmp A,Primitive
  hs Lthrow_to_number
  cmp A,0
  eq 2f
  cmp A,3
  ne 1f
  imm(A,One)
  ret
1:
  imm(A,0)
  ret
2:
  imm(A,NaNValue)
3:
  ret
4:
  entry
  invoke(Lflatten)
  untag A
  imm(R,ToNumber)
  jump Lparse_number

// Truncate to the low 32 bits even for values outside the signed 64-bit range.
// In: A = binary64
// Out: A = low 32 bits of the integer part
// Clobbers: B, C, D
// Preserves: E, F, G, H, T, P, K, J, S, R
Lto_int32:
#ifdef __ARM_FEATURE_JCVT
  fmov d0,A
  fjcvtzs wa,d0
  ret
#else
  mov D,A
  shrq(D,52)
  mask(D,2047)
  minus(D,1023)
  cmp D,84
  hs 3f
  mov B,A
  shlq(A,12)
  shrq(A,12)
  imm(C,0x10000000000000)
  bits(A,C)
  cmp D,52
  hs 1f
  imm(C,52)
  minus(C,D)
#ifdef __aarch64__
  lsr A,A,C
#else
  mov D,C
  shr A,cl
#endif
  jump 2f
1:
  minus(D,52)
#ifdef __aarch64__
  lsl A,A,D
#else
  shl A,cl
#endif
2:
  shrq(B,63)
  cmp B,0
  eq 4f
  imm(B,0)
  minus(B,A)
  mov A,B
4:
  ret
3:
  imm(A,0)
  ret
#endif
